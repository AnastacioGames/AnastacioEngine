/*
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

/** \file blender/editors/space_view3d/view3d_draw_worldcube.c
 *  \ingroup spview3d
 *
 * Cached sky lighting for the viewport. The World's sky was evaluated per pixel in every material
 * (reflection, diffuse and refraction samples: about 30 ms of the Textured demo scene). Here the sky is
 * drawn once into a cube map with the world background shader, and bound to the materials as the probe cube
 * the game already uses (GPU_viewport_world_cube_set); the shader then skips its sky samples. The cube is
 * redrawn only when the World, the sun or the scene change.
 */

#include <math.h>
#include <string.h>
#include <stdio.h>

#include "PIL_time.h"

#include "DNA_lamp_types.h"
#include "DNA_object_types.h"
#include "DNA_scene_types.h"
#include "DNA_screen_types.h"
#include "DNA_space_types.h"
#include "DNA_view3d_types.h"
#include "DNA_world_types.h"

#include "BLI_math.h"
#include "BLI_hash_mm2a.h"

#include "BIF_gl.h"

#include "GPU_draw.h"
#include "GPU_env_preview.h"
#include "GPU_extensions.h"
#include "GPU_glew.h"
#include "GPU_material.h"
#include "GPU_shader.h"
#include "GPU_texture.h"

#include "ED_view3d.h"

#include "view3d_intern.h"

#define WORLD_CUBE_SIZE 128
#define WORLD_CUBE_REFRESH_SECONDS 5.0

/* KX_CubeMap::faceViewMatrices3x3 (camera orientation, rows) and RAS_Texture::GetCubeMapTargets: the faces
 * the game captures, so the same lookup direction picks the same texel. */
static const float face_orientation[6][3][3] = {
	{{1, 0, 0}, {0, -1, 0}, {0, 0, -1}},   /* +Z */
	{{-1, 0, 0}, {0, -1, 0}, {0, 0, 1}},   /* -Z */
	{{0, 0, -1}, {0, -1, 0}, {-1, 0, 0}},  /* +X */
	{{0, 0, 1}, {0, -1, 0}, {1, 0, 0}},    /* -X */
	{{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},    /* +Y */
	{{1, 0, 0}, {0, 0, 1}, {0, -1, 0}},    /* -Y */
};

static struct {
	GPUTexture *cube;
	GLuint fbo;
	unsigned int hash;
	double time;
	bool valid;
	bool bound;
} world_cube;

static unsigned int world_cube_hash(Scene *scene)
{
	BLI_HashMurmur2A mm2;
	BLI_hash_mm2a_init(&mm2, 0x5C1);
	BLI_hash_mm2a_add(&mm2, (const unsigned char *)GPU_env_preview_world(scene), sizeof(World));
	BLI_hash_mm2a_add(&mm2, (const unsigned char *)&scene->gm.flag, sizeof(scene->gm.flag));
	BLI_hash_mm2a_add(&mm2, (const unsigned char *)&scene, sizeof(scene));
	if (scene->world_sun) {
		BLI_hash_mm2a_add(&mm2, (const unsigned char *)scene->world_sun->obmat, sizeof(scene->world_sun->obmat));
		if (scene->world_sun->data) {
			BLI_hash_mm2a_add(&mm2, (const unsigned char *)scene->world_sun->data, sizeof(Lamp));
		}
	}
	return BLI_hash_mm2a_end(&mm2);
}

static bool world_cube_capture(Scene *scene)
{
	GPUMaterial *gpumat = GPU_material_world(scene, GPU_env_preview_world(scene));
	if (!gpumat) {
		return false;
	}
	if (!world_cube.cube) {
		char err[256];
		world_cube.cube = GPU_texture_create_cube(WORLD_CUBE_SIZE, GPU_HDR_HALF_FLOAT, err);
		if (!world_cube.cube) {
			return false;
		}
	}
	if (!world_cube.fbo) {
		glGenFramebuffers(1, &world_cube.fbo);
	}

	GLint fbo_prev, viewport[4];
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo_prev);
	glGetIntegerv(GL_VIEWPORT, viewport);
	glBindFramebuffer(GL_FRAMEBUFFER, world_cube.fbo);
	glViewport(0, 0, WORLD_CUBE_SIZE, WORLD_CUBE_SIZE);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);

	static const GLenum targets[6] = {
		GL_TEXTURE_CUBE_MAP_POSITIVE_Z, GL_TEXTURE_CUBE_MAP_NEGATIVE_Z,
		GL_TEXTURE_CUBE_MAP_POSITIVE_X, GL_TEXTURE_CUBE_MAP_NEGATIVE_X,
		GL_TEXTURE_CUBE_MAP_POSITIVE_Y, GL_TEXTURE_CUBE_MAP_NEGATIVE_Y,
	};
	float winmat[4][4];
	perspective_m4(winmat, -0.1f, 0.1f, -0.1f, 0.1f, 0.1f, 100.0f);
	float camtexcofac[4] = {1.0f, 1.0f, 0.0f, 0.0f};
	bool ok = true;

	for (int face = 0; face < 6 && ok; face++) {
		/* camera orientation (rows as in the game) to Blender's column storage, then the view matrix */
		float orient[3][3], view3[3][3];
		for (int r = 0; r < 3; r++) {
			for (int c = 0; c < 3; c++) {
				orient[c][r] = face_orientation[face][r][c];
			}
		}
		transpose_m3_m3(view3, orient);
		float viewmat[4][4], viewinv[4][4];
		unit_m4(viewmat);
		copy_m4_m3(viewmat, view3);
		invert_m4_m4(viewinv, viewmat);

		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, targets[face],
		                       GPU_texture_opengl_bindcode(world_cube.cube), 0);
		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
			ok = false;
			break;
		}
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);

		/* The world shader reads the fixed function matrices: without this each face showed the
		 * view of the 3D View camera, and the ambient light changed as the view turned. */
		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
		glLoadMatrixf(&winmat[0][0]);
		glMatrixMode(GL_MODELVIEW);
		glPushMatrix();
		glLoadMatrixf(&viewmat[0][0]);

		GPU_material_bind(gpumat, 1, fmod(PIL_check_seconds_timer(), 3600.0), true, viewmat, viewinv,
		                  camtexcofac, false, winmat);
		if (!GPU_material_bound(gpumat)) {
			ok = false;
		}
		else {
			glBegin(GL_TRIANGLE_STRIP);
			glVertex3f(-1.0, -1.0, 1.0);
			glVertex3f(1.0, -1.0, 1.0);
			glVertex3f(-1.0, 1.0, 1.0);
			glVertex3f(1.0, 1.0, 1.0);
			glEnd();
		}
		GPU_material_unbind(gpumat);

		glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
		glPopMatrix();
	}

	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fbo_prev);
	glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
	if (ok) {
		/* Only works on a bound texture; without the mips the ambient light reads black. */
		GPU_texture_bind(world_cube.cube, 0);
		GPU_texture_generate_mipmap(world_cube.cube);
		GPU_texture_unbind(world_cube.cube);
	}
	return ok;
}

/* Before the main pass: binds the cached sky cube to the viewport materials when the option is on. */
void view3d_world_cube_begin(Scene *scene, View3D *v3d)
{
	static int disabled = -1;
	if (disabled == -1) {
		disabled = getenv("RANGE_NO_WORLD_CUBE") != NULL;
	}
	world_cube.bound = false;
	World *world = GPU_env_preview_world(scene);
	if (disabled || !(v3d->flag2 & V3D_WORLD_CUBE) || !world || !(v3d->flag2 & V3D_SHOW_WORLD) ||
	    (scene->gm.flag & GAME_GLSL_NO_ENV_LIGHTING) || !(world->mode & WO_ENV_LIGHT) ||
	    !draw_glsl_material(scene, NULL, v3d, v3d->drawtype))
	{
		return;
	}

	const unsigned int hash = world_cube_hash(scene);
	const double now = PIL_check_seconds_timer();
	if (!world_cube.valid || hash != world_cube.hash || now - world_cube.time > WORLD_CUBE_REFRESH_SECONDS) {
		world_cube.valid = world_cube_capture(scene);
		world_cube.hash = hash;
		world_cube.time = now;
	}
	if (world_cube.valid) {
		GPU_viewport_world_cube_set(world_cube.cube, (float)(log(WORLD_CUBE_SIZE) / log(2.0)));
		world_cube.bound = true;
	}
}

void view3d_world_cube_end(void)
{
	if (world_cube.bound) {
		GPU_viewport_world_cube_set(NULL, 0.0f);
		world_cube.bound = false;
	}
}
