/*
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

/** \file blender/gpu/intern/gpu_env_preview.c
 *  \ingroup gpu
 */

#include <stddef.h>

#include "DNA_image_types.h"
#include "DNA_object_types.h"
#include "DNA_scene_types.h"
#include "DNA_texture_types.h"
#include "DNA_view3d_types.h"
#include "DNA_world_types.h"

#include "MEM_guardedalloc.h"

#include "BLI_fileops.h"
#include "BLI_math.h"
#include "BLI_path_util.h"
#include "BLI_string.h"
#include "BLI_utildefines.h"

#include "BKE_appdir.h"
#include "BKE_global.h"
#include "BKE_image.h"
#include "BKE_library.h"
#include "BKE_main.h"
#include "BKE_texture.h"
#include "BKE_world.h"

#include "IMB_imbuf.h"
#include "IMB_imbuf_types.h"

#include "GPU_env_preview.h"
#include "GPU_glew.h"
#include "GPU_material.h"

/* same order as the env_preview items of rna_space.c, starting at 1 */
static const char *env_names[] = {
	"forest", "city", "courtyard", "interior", "night", "studio", "sunrise", "sunset",
	/* game backgrounds (.jpg) */
	"desert", "snow", "space", "underwater", "volcano", "neon", "fantasy", "toon", "city_night",
	"mountain_city",
	"custom", /* last: the image chosen by the user */
};
#define ENV_COUNT ((int)ARRAY_SIZE(env_names))
#define ENV_CUSTOM (ENV_COUNT - 1)

static char custom_path[FILE_MAX] = "";

static struct {
	Main *bmain;
	World *worlds[ENV_COUNT];
	bool failed[ENV_COUNT];
	World *active;
	bool no_lights;
	/* draws nest (reflection passes inside the viewport draw): each end restores the outer one */
	struct {
		World *active;
		bool no_lights;
		float rotation, gain, lodbias;
	} stack[8];
	int depth;
} env = {NULL};

/* Copy of the pixels of the image in linear float (the .jpg backgrounds are loaded as bytes, and the
 * image itself must stay as it is for the texture of the GPU). */
static ImBuf *env_linear_pixels(Image *ima)
{
	ImBuf *ibuf = BKE_image_acquire_ibuf(ima, NULL, NULL);
	ImBuf *copy = ibuf ? IMB_dupImBuf(ibuf) : NULL;
	BKE_image_release_ibuf(ima, ibuf, NULL);
	if (copy && !copy->rect_float) {
		IMB_float_from_rect(copy);
	}
	if (copy && (!copy->rect_float || (copy->channels && copy->channels < 3))) {
		IMB_freeImBuf(copy);
		copy = NULL;
	}
	return copy;
}

/* The horizon color is the flat ambient of the materials without nodes: the average of the image. */
static void env_average_color(const ImBuf *ibuf, World *wo)
{
	const int channels = ibuf->channels ? ibuf->channels : 4;
	double sum[3] = {0.0, 0.0, 0.0};
	const size_t total = (size_t)ibuf->x * ibuf->y;
	for (size_t i = 0; i < total; i++) {
		const float *px = ibuf->rect_float + i * channels;
		for (int c = 0; c < 3; c++) {
			sum[c] += min_ff(px[c], 4.0f);
		}
	}
	wo->horr = (float)(sum[0] / total);
	wo->horg = (float)(sum[1] / total);
	wo->horb = (float)(sum[2] / total);
}

static World *env_world(int index);

/* The two reference balls (grey matte and chrome) of the corner of the view, drawn on the CPU:
 * a small copy of each image and of its diffuse light is enough for them. */
#define ENV_W 256
#define ENV_H 128
#define IRR_W 32
#define IRR_H 16
#define BALL_MAX 128

static struct {
	float map[ENV_H][ENV_W][3];
	float irr[IRR_H][IRR_W][3];
} *balls[ENV_COUNT];

static void equirect_dir(float u, float v, float r_dir[3])
{
	/* inverse of uv_equirectangular() of the shaders */
	const float lon = (0.5f - u) * 2.0f * (float)M_PI, lat = (v - 0.5f) * (float)M_PI;
	r_dir[0] = cosf(lat) * cosf(lon);
	r_dir[1] = cosf(lat) * sinf(lon);
	r_dir[2] = sinf(lat);
}

static void balls_build(int index, const ImBuf *ibuf)
{
	const int channels = ibuf->channels ? ibuf->channels : 4;
	balls[index] = MEM_callocN(sizeof(*balls[index]), __func__);
	for (int y = 0; y < ENV_H; y++) {
		for (int x = 0; x < ENV_W; x++) {
			const size_t px = (size_t)(y * ibuf->y / ENV_H) * ibuf->x + x * ibuf->x / ENV_W;
			for (int c = 0; c < 3; c++) {
				balls[index]->map[y][x][c] = min_ff(ibuf->rect_float[px * channels + c], 16.0f);
			}
		}
	}

	for (int y = 0; y < IRR_H; y++) {
		for (int x = 0; x < IRR_W; x++) {
			float n[3], sum[3] = {0.0f, 0.0f, 0.0f}, total = 0.0f;
			equirect_dir((x + 0.5f) / IRR_W, (y + 0.5f) / IRR_H, n);
			for (int j = 2; j < ENV_H; j += 4) {
				for (int i = 2; i < ENV_W; i += 4) {
					float l[3];
					equirect_dir((i + 0.5f) / ENV_W, (j + 0.5f) / ENV_H, l);
					const float solid = cosf(((j + 0.5f) / ENV_H - 0.5f) * (float)M_PI);
					const float w = max_ff(dot_v3v3(n, l), 0.0f) * solid;
					madd_v3_v3fl(sum, balls[index]->map[j][i], w);
					total += w;
				}
			}
			mul_v3_v3fl(balls[index]->irr[y][x], sum, 1.0f / max_ff(total, 1e-6f));
		}
	}
}

static void equirect_lookup(const float *map, int w, int h, const float dir[3], float r_col[3])
{
	float u = -atan2f(dir[1], dir[0]) / (2.0f * (float)M_PI) + 0.5f;
	float v = atan2f(dir[2], hypotf(dir[0], dir[1])) / (float)M_PI + 0.5f;
	float fx = u * w - 0.5f, fy = v * h - 0.5f;
	const int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
	fx -= x0;
	fy -= y0;
	zero_v3(r_col);
	for (int j = 0; j < 2; j++) {
		for (int i = 0; i < 2; i++) {
			const int x = mod_i(x0 + i, w), y = CLAMPIS(y0 + j, 0, h - 1);
			const float weight = (i ? fx : 1.0f - fx) * (j ? fy : 1.0f - fy);
			madd_v3_v3fl(r_col, map + (y * w + x) * 3, weight);
		}
	}
}

void GPU_env_preview_draw_balls(const View3D *v3d, const float viewinv[4][4], int right, int bottom, int size)
{
	const int index = v3d->env_preview - 1;
	if (v3d->drawtype != OB_MATERIAL || index < 0 || index >= ENV_COUNT || !env_world(index) || !balls[index]) {
		return;
	}
	size = CLAMPIS(size, 16, BALL_MAX);
	static unsigned char pixels[BALL_MAX * BALL_MAX * 4];
	const float c = cosf(v3d->env_rotation), s = sinf(v3d->env_rotation);
	const float gain = max_ff(1.0f + v3d->env_gain, 0.0f);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	for (int ball = 0; ball < 2; ball++) { /* 0 = chrome (rightmost), 1 = matte */
		for (int y = 0; y < size; y++) {
			for (int x = 0; x < size; x++) {
				unsigned char *out = pixels + (y * size + x) * 4;
				float n[3] = {(x + 0.5f) / size * 2.0f - 1.0f, (y + 0.5f) / size * 2.0f - 1.0f, 0.0f};
				const float r = len_v2(n);
				const float alpha = CLAMPIS((1.0f - r) * size * 0.5f + 0.5f, 0.0f, 1.0f);
				if (alpha <= 0.0f) {
					out[3] = 0;
					continue;
				}
				n[2] = sqrtf(max_ff(1.0f - r * r, 0.0f));
				float dir[3], col[3];
				if (ball == 0) {
					/* view vector reflected on the ball */
					mul_v3_v3fl(dir, n, 2.0f * n[2]);
					dir[2] -= 1.0f;
				}
				else {
					copy_v3_v3(dir, n);
				}
				mul_mat3_m4_v3((float (*)[4])viewinv, dir);
				const float turned[3] = {c * dir[0] - s * dir[1], s * dir[0] + c * dir[1], dir[2]};
				if (ball == 0) {
					equirect_lookup(&balls[index]->map[0][0][0], ENV_W, ENV_H, turned, col);
				}
				else {
					equirect_lookup(&balls[index]->irr[0][0][0], IRR_W, IRR_H, turned, col);
					mul_v3_fl(col, 0.2f); /* grey material */
				}
				for (int k = 0; k < 3; k++) {
					out[k] = unit_float_to_uchar_clamp(linearrgb_to_srgb(col[k] * gain));
				}
				out[3] = unit_float_to_uchar_clamp(alpha);
			}
		}
		glRasterPos2i(right - size - ball * (size + size / 3), bottom);
		glDrawPixels(size, size, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	}
	glDisable(GL_BLEND);
}

static World *env_world(int index)
{
	if (env.worlds[index] || env.failed[index]) {
		return env.worlds[index];
	}
	env.failed[index] = true;

	const char *dir = BKE_appdir_folder_id(BLENDER_SYSTEM_DATAFILES, "studiolights");
	if (!dir) {
		return NULL;
	}
	char filename[64], path[FILE_MAX];
	if (index == ENV_CUSTOM) {
		BLI_strncpy(path, custom_path, sizeof(path));
	}
	else {
		BLI_snprintf(filename, sizeof(filename), "%s.exr", env_names[index]);
		BLI_join_dirfile(path, sizeof(path), dir, filename);
		if (!BLI_exists(path)) {
			BLI_snprintf(filename, sizeof(filename), "%s.jpg", env_names[index]);
			BLI_join_dirfile(path, sizeof(path), dir, filename);
		}
	}
	if (!path[0] || !BLI_exists(path)) {
		return NULL;
	}
	if (!env.bmain) {
		env.bmain = BKE_main_new();
	}
	Image *ima = BKE_image_load(env.bmain, path);
	if (!ima) {
		return NULL;
	}

	ImBuf *pixels = env_linear_pixels(ima);
	if (!pixels) {
		return NULL;
	}

	World *wo = BKE_world_add(env.bmain, env_names[index]);
	Tex *tex = BKE_texture_add(env.bmain, env_names[index]);
	tex->type = TEX_IMAGE;
	tex->ima = ima;
	MTex *mtex = BKE_texture_mtex_add_id(&wo->id, 0);
	mtex->tex = tex;
	mtex->texco = TEXCO_EQUIRECTMAP;
	mtex->mapto = WOMAP_HORIZ;

	wo->skytype = WO_SKYREAL | WO_SKYTEX;
	wo->mode |= WO_ENV_LIGHT;
	wo->aocolor = WO_AOSKYTEX;
	env_average_color(pixels, wo);
	balls_build(index, pixels);
	IMB_freeImBuf(pixels);

	env.worlds[index] = wo;
	env.failed[index] = false;
	return wo;
}

void GPU_env_preview_begin(const View3D *v3d)
{
	if (env.depth < (int)ARRAY_SIZE(env.stack)) {
		env.stack[env.depth].active = env.active;
		env.stack[env.depth].no_lights = env.no_lights;
		if (env.active) {
			/* an inner draw with the same HDRI overwrites these */
			env.stack[env.depth].rotation = env.active->env_rotation;
			env.stack[env.depth].gain = env.active->env_gain;
			env.stack[env.depth].lodbias = env.active->mtex[0]->lodbias;
		}
	}
	env.depth++;

	env.active = NULL;
	env.no_lights = false;
	if (v3d->drawtype != OB_MATERIAL || v3d->env_preview < 1 || v3d->env_preview > ENV_COUNT) {
		return;
	}
	World *wo = env_world(v3d->env_preview - 1);
	if (!wo) {
		return;
	}
	/* read by the shaders when they are bound, so dragging a slider does not rebuild them */
	wo->env_rotation = v3d->env_rotation;
	wo->env_gain = v3d->env_gain;
	wo->mtex[0]->lodbias = max_ff(v3d->env_blur_ofs, 0.0f) * 8.0f + (float)CLAMPIS(v3d->env_quality, 0, 2);

	env.active = wo;
	env.no_lights = (v3d->env_flag & V3D_ENV_SCENE_LIGHTS) == 0;
}

void GPU_env_preview_end(void)
{
	BLI_assert(env.depth > 0);
	env.depth--;
	if (env.depth < (int)ARRAY_SIZE(env.stack)) {
		env.active = env.stack[env.depth].active;
		env.no_lights = env.stack[env.depth].no_lights;
		if (env.active) {
			env.active->env_rotation = env.stack[env.depth].rotation;
			env.active->env_gain = env.stack[env.depth].gain;
			env.active->mtex[0]->lodbias = env.stack[env.depth].lodbias;
		}
	}
}

World *GPU_env_preview_active(void)
{
	return env.active;
}

bool GPU_env_preview_no_lights(void)
{
	return env.no_lights;
}

World *GPU_env_preview_world(const Scene *scene)
{
	return env.active ? env.active : scene->world;
}

const char *GPU_env_preview_custom_path(void)
{
	return custom_path;
}

static void env_free_world(int index)
{
	World *wo = env.worlds[index];
	if (wo) {
		Tex *tex = wo->mtex[0] ? wo->mtex[0]->tex : NULL;
		Image *ima = tex ? tex->ima : NULL;
		GPU_material_free(&wo->gpumaterial);
		if (ima) {
			GPU_world_sh9_purge(ima);
		}
		BKE_libblock_free(env.bmain, wo);
		if (tex) {
			BKE_libblock_free(env.bmain, tex);
		}
		if (ima) {
			BKE_libblock_free(env.bmain, ima);
		}
		env.worlds[index] = NULL;
	}
	MEM_SAFE_FREE(balls[index]);
	env.failed[index] = false;
	if (env.active == wo) {
		env.active = NULL;
	}
}

void GPU_env_preview_set_custom_path(const char *path)
{
	if (STREQ(path, custom_path)) {
		return;
	}
	BLI_strncpy(custom_path, path, sizeof(custom_path));
	/* the active world is only used while a viewport draws, and this runs from the UI */
	if (env.bmain && env.depth == 0) {
		env_free_world(ENV_CUSTOM);
		/* the variants of the materials are keyed by the address of the world, which gets reused */
		GPU_materials_free(G.main);
	}
}

void GPU_env_preview_materials_free(void)
{
	for (int i = 0; i < ENV_COUNT; i++) {
		if (env.worlds[i]) {
			GPU_material_free(&env.worlds[i]->gpumaterial);
		}
	}
}

void GPU_env_preview_free_scene(Scene *scene)
{
	for (int i = 0; i < ENV_COUNT; i++) {
		if (env.worlds[i]) {
			GPU_material_free_scene(&env.worlds[i]->gpumaterial, scene);
		}
	}
}

void GPU_env_preview_exit(void)
{
	if (env.bmain) {
		GPU_env_preview_materials_free();
		BKE_main_free(env.bmain);
		env.bmain = NULL;
		for (int i = 0; i < ENV_COUNT; i++) {
			env.worlds[i] = NULL;
			env.failed[i] = false;
			MEM_SAFE_FREE(balls[i]);
		}
	}
}
