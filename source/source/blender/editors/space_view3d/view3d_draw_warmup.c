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
 *
 * The Original Code is Copyright (C) 2008 Blender Foundation.
 * All rights reserved.
 */

/** \file blender/editors/space_view3d/view3d_draw.c
 *  \ingroup spview3d
 */

#include <string.h>
#include <stdio.h>
#include <math.h>

#include "PIL_time.h"

#include "DNA_armature_types.h"
#include "DNA_camera_types.h"
#include "DNA_customdata_types.h"
#include "DNA_object_types.h"
#include "DNA_group_types.h"
#include "DNA_mesh_types.h"
#include "DNA_key_types.h"
#include "DNA_lamp_types.h"
#include "DNA_material_types.h"
#include "DNA_node_types.h"
#include "DNA_texture_types.h"
#include "DNA_image_types.h"
#include "DNA_scene_types.h"
#include "DNA_world_types.h"
#include "DNA_brush_types.h"

#include "MEM_guardedalloc.h"

#include "BLI_blenlib.h"
#include "BLI_math.h"
#include "BLI_jitter_2d.h"
#include "BLI_utildefines.h"
#include "BLI_endian_switch.h"
#include "BLI_threads.h"
#include "BLI_string.h"
#include "BLI_ghash.h"

#include "BKE_anim.h"
#include "BKE_camera.h"
#include "BKE_context.h"
#include "BKE_customdata.h"
#include "BKE_DerivedMesh.h"
#include "BKE_image.h"
#include "BKE_key.h"
#include "BKE_library.h"
#include "BKE_main.h"
#include "BKE_node.h"
#include "BKE_material.h"
#include "BKE_object.h"
#include "BKE_global.h"
#include "BKE_paint.h"
#include "BKE_scene.h"
#include "BKE_screen.h"
#include "BKE_unit.h"
#include "BKE_movieclip.h"

#include "RE_engine.h"

#include "IMB_imbuf_types.h"
#include "IMB_imbuf.h"
#include "IMB_colormanagement.h"

#include "BIF_gl.h"
#include "BIF_glutil.h"

#include "WM_api.h"
#include "WM_types.h"

#include "BLF_api.h"
#include "BLT_translation.h"

#include "ED_armature.h"
#include "ED_keyframing.h"
#include "ED_gpencil.h"
#include "ED_screen.h"
#include "ED_space_api.h"
#include "ED_screen_types.h"
#include "ED_transform.h"
#include "ED_view3d.h"

#include "RNA_access.h"
#include "RNA_enum_types.h"

#include "UI_interface.h"
#include "UI_interface_icons.h"
#include "UI_resources.h"

#include "GPU_draw.h"
#include "GPU_framebuffer.h"
#include "GPU_shader.h"
#include "GPU_material.h"
#include "GPU_compositing.h"
#include "GPU_extensions.h"
#include "GPU_select.h"
#include "GPU_init_exit.h"

#include "view3d_intern.h"  /* own include */

/* Layer switch profile/prefetch and hidden-layer shader warm-up (moved from view3d_draw.c). */

/* RANGE_SHADER_LOG on: timings of a layer switch, from the operator to the end of the next viewport draw.
 * The gap between them is the scene update (derived meshes of the objects shown for the first time). */
static struct {
	bool pending;
	unsigned int lay;
	double t_begin, t_exec_end, dag_seconds;
	double buffer_seconds, shader_seconds, image_seconds;
	int shaders, images;
} layer_profile;

void view3d_layer_profile_begin(unsigned int lay, double t_begin, double dag_seconds)
{
	if (!GPU_profile_log_enabled())
		return;
	layer_profile.pending = true;
	layer_profile.lay = lay;
	layer_profile.t_begin = t_begin;
	layer_profile.t_exec_end = PIL_check_seconds_timer();
	layer_profile.dag_seconds = dag_seconds;
	layer_profile.buffer_seconds = GPU_profile_buffer_seconds;
	layer_profile.shader_seconds = GPU_profile_shader_seconds;
	layer_profile.image_seconds = GPU_profile_image_seconds;
	layer_profile.shaders = GPU_profile_counters[GPU_PROFILE_SHADERS];
	layer_profile.images = GPU_profile_counters[GPU_PROFILE_IMAGE_UPLOADS];
}

static void view3d_layer_profile_end(double t_draw_begin)
{
	char text[512];
	const double t_end = PIL_check_seconds_timer();
	layer_profile.pending = false;
	BLI_snprintf(text, sizeof(text),
	             "layer_switch lay=0x%x total_ms=%.1f dag_ms=%.1f update_ms=%.1f draw_ms=%.1f "
	             "shader_ms=%.1f shaders=%d image_ms=%.1f images=%d buffer_ms=%.1f",
	             layer_profile.lay, (t_end - layer_profile.t_begin) * 1000.0, layer_profile.dag_seconds * 1000.0,
	             (t_draw_begin - layer_profile.t_exec_end) * 1000.0, (t_end - t_draw_begin) * 1000.0,
	             (GPU_profile_shader_seconds - layer_profile.shader_seconds) * 1000.0,
	             GPU_profile_counters[GPU_PROFILE_SHADERS] - layer_profile.shaders,
	             (GPU_profile_image_seconds - layer_profile.image_seconds) * 1000.0,
	             GPU_profile_counters[GPU_PROFILE_IMAGE_UPLOADS] - layer_profile.images,
	             (GPU_profile_buffer_seconds - layer_profile.buffer_seconds) * 1000.0);
	GPU_profile_log_line(text);
}

/* Sends the materials of the objects in the layers lay to the driver (GL_ARB_parallel_shader_compile), skipping
 * the ones in sent (pointers used only as keys), until the time budget ends. Returns true when all were sent
 * (or there is nothing to send this way). On AMD the send itself can take a second per shader on this thread.
 * Same objects as the loading draw loop (view3d_draw.c): scene bases on lay, not hidden. Programs nobody takes
 * stay pending until the next loading starts: deleting one the AMD driver still compiles freezes for seconds. */
static bool view3d_loading_prefetch_step(Main *UNUSED(bmain), Scene *scene, View3D *v3d, unsigned int lay,
                                         GSet *sent_set, double budget)
{
	static int disabled = -1;
	if (disabled == -1) {
		disabled = getenv("RANGE_NO_PARALLEL_SHADERS") != NULL;
	}
	if (disabled || !lay || !GPU_shader_prefetch_begin()) {
		return true;
	}
	const double t_begin = PIL_check_seconds_timer();
	int sent = 0;
	bool done = true;
	for (Base *base = scene->base.first; base; base = base->next) {
		Object *ob = base->object;
		if (!(base->lay & lay) || (ob->restrictflag & OB_RESTRICT_VIEW) ||
		    !ELEM(ob->type, OB_MESH, OB_CURVE, OB_SURF, OB_FONT, OB_MBALL))
		{
			continue;
		}
		/* Same test as the draw (draw_glsl_material), with the object draw type the viewport limits it to. */
		if (!draw_glsl_material(scene, ob, v3d, MIN2(ob->dt, v3d->drawtype))) {
			continue;
		}
		for (int i = 1; i <= ob->totcol && done; i++) {
			Material *ma = give_current_material(ob, i);
			if (ma && BLI_gset_add(sent_set, ma)) {
				sent += GPU_material_prefetch_viewport(scene, ma) ? 1 : 0;
				if (PIL_check_seconds_timer() - t_begin >= budget) {
					done = false;
				}
			}
		}
		if (!done) {
			break;
		}
	}
	GPU_shader_prefetch_end();
	if (GPU_profile_log_enabled() && sent > 0) {
		char text[96];
		BLI_snprintf(text, sizeof(text), "prefetch materials=%d programs=%d ms=%.1f%s", sent,
		             GPU_shader_prefetch_pending_count(), (PIL_check_seconds_timer() - t_begin) * 1000.0,
		             done ? " done" : "");
		GPU_profile_log_line(text);
	}
	return done;
}

/* Start of a viewport draw: timestamp only when a layer switch is being profiled. */
double view3d_layer_profile_draw_begin(void)
{
	return layer_profile.pending ? PIL_check_seconds_timer() : 0.0;
}

/* End of a viewport draw: closes the layer switch profile. */
void view3d_layer_profile_draw_end(double t_draw_begin)
{
	if (layer_profile.pending)
		view3d_layer_profile_end(t_draw_begin);
}


/* -------------------------------------------------------------------- */
/* Warmup of hidden layers: after a file opens or the scene changes, the objects of the layers this view doesn't
 * show are drawn a few per frame with color and depth writes off. Their materials, buffers and images get built
 * and drivers that compile on the first real draw (AMD) do it now, so showing those layers later doesn't freeze.
 * A job only shows the progress bar (and cancel button) in the Info header. RANGE_NO_SHADER_WARMUP=1 turns it off. */

static struct {
	Main *bmain;
	Scene *scene;
	unsigned int lay;   /* layers visible when it started: the others are warmed */
	int index, done, total;
	bool active;
	double start_time;  /* draws begin WARMUP_DELAY_SECONDS after this, so the interface shows up first */
	short *stop;
} warmup = {NULL};

#define WARMUP_DELAY_SECONDS 3.0

/* Time per frame spent drawing hidden objects (one slow driver compile can still take longer). */
#define WARMUP_FRAME_SECONDS 0.03

void ED_view3d_shader_warmup_reset(void)
{
	GPU_profile_log_line("warmup_reset");
	warmup.bmain = NULL;
	warmup.scene = NULL;
	warmup.active = false;
}

static bool warmup_candidate(Scene *scene, View3D *v3d, Base *base)
{
	Object *ob = base->object;
	return !(base->lay & warmup.lay) && (ob->restrictflag & OB_RESTRICT_VIEW) == 0 &&
	       ELEM(ob->type, OB_MESH, OB_CURVE, OB_SURF, OB_FONT, OB_MBALL) &&
	       draw_glsl_material(scene, ob, v3d, MIN2(ob->dt, v3d->drawtype));
}

static void warmup_job_free(void *customdata)
{
	MEM_freeN(customdata);
}

/* Thread: only mirrors the progress made by the draws until they finish or the job is canceled. */
static void warmup_job_start(void *UNUSED(customdata), short *stop, short *do_update, float *progress)
{
	warmup.stop = stop;
	while (!*stop && warmup.active) {
		*progress = warmup.total ? (float)warmup.done / (float)warmup.total : 1.0f;
		/* The job timer then sends the 3D View redraw note that runs the next step. */
		*do_update = true;
		PIL_sleep_ms(30);
	}
	warmup.stop = NULL;
	*progress = 1.0f;
}

void view3d_warmup_step(const bContext *C, Main *bmain, Scene *scene, ARegion *ar, View3D *v3d)
{
	static int disabled = -1;
	if (disabled == -1) {
		disabled = getenv("RANGE_NO_SHADER_WARMUP") != NULL;
	}
	if (disabled || G.f & G_PICKSEL) {
		return;
	}
	wmWindowManager *wm = CTX_wm_manager(C);

	if (bmain != warmup.bmain || scene != warmup.scene) {
		/* New file or scene: count what the other layers would draw. */
		warmup.bmain = bmain;
		warmup.scene = scene;
		warmup.lay = v3d->lay;
		warmup.index = warmup.done = warmup.total = 0;
		Scene *sce_iter;
		Base *base;
		for (SETLOOPER(scene, sce_iter, base)) {
			warmup.total += warmup_candidate(scene, v3d, base) ? 1 : 0;
		}
		warmup.active = warmup.total > 0 && !WM_jobs_test(wm, scene, WM_JOB_TYPE_ANY);
		warmup.start_time = PIL_check_seconds_timer();
		if (GPU_profile_log_enabled()) {
			char text[200];
			BLI_snprintf(text, sizeof(text), "warmup_start file=%s scene=%s objects=%d drawtype=%d lay=0x%x",
			             BLI_path_basename(bmain->name), scene->id.name + 2, warmup.total, v3d->drawtype, v3d->lay);
			GPU_profile_log_line(text);
		}
		if (warmup.active) {
			wmJob *wm_job = WM_jobs_get(wm, CTX_wm_window(C), scene, "Preparing Layers", WM_JOB_PROGRESS,
			                            WM_JOB_TYPE_SHADER_WARMUP);
			WM_jobs_customdata_set(wm_job, MEM_callocN(sizeof(int), "warmup job"), warmup_job_free);
			WM_jobs_timer(wm_job, 0.05, NC_SPACE | ND_SPACE_VIEW3D, NC_SPACE | ND_SPACE_VIEW3D);
			WM_jobs_callbacks(wm_job, warmup_job_start, NULL, NULL, NULL);
			WM_jobs_start(wm, wm_job);
		}
	}
	if (!warmup.active) {
		return;
	}
	if (warmup.stop && *warmup.stop) {
		warmup.active = false;
		return;
	}
	if (PIL_check_seconds_timer() - warmup.start_time < WARMUP_DELAY_SECONDS) {
		return;
	}
	/* The visible scene first: hidden objects would take the driver while the shown ones still wait. */
	if (view3d_loading_active()) {
		return;
	}

	const double t_begin = PIL_check_seconds_timer();
	RegionView3D *rv3d = ar->regiondata;
	GLboolean color_mask[4], depth_mask;
	glGetBooleanv(GL_COLOR_WRITEMASK, color_mask);
	glGetBooleanv(GL_DEPTH_WRITEMASK, &depth_mask);
	glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
	glDepthMask(GL_FALSE);
	glMatrixMode(GL_PROJECTION);
	glLoadMatrixf(rv3d->winmat);
	glMatrixMode(GL_MODELVIEW);
	glLoadMatrixf(rv3d->viewmat);

	int index = 0;
	Scene *sce_iter;
	Base *base;
	for (SETLOOPER(scene, sce_iter, base)) {
		if (index++ < warmup.index) {
			continue;
		}
		warmup.index = index;
		if (!warmup_candidate(scene, v3d, base)) {
			continue;
		}
		const double t0 = PIL_check_seconds_timer();
		draw_object(bmain, scene, ar, v3d, base, 0);
		warmup.done++;
		if (GPU_profile_log_enabled() && PIL_check_seconds_timer() - t0 >= 0.01) {
			char text[160];
			BLI_snprintf(text, sizeof(text), "warmup %s ms=%.1f", base->object->id.name + 2,
			             (PIL_check_seconds_timer() - t0) * 1000.0);
			GPU_profile_log_line(text);
		}
		if (PIL_check_seconds_timer() - t_begin >= WARMUP_FRAME_SECONDS) {
			break;
		}
	}
	if (base == NULL || warmup.done >= warmup.total) {
		warmup.active = false;
		/* Kept even if the editor closes badly later. */
		GPU_shader_editor_cache_save();
	}

	/* Transparent / x-ray objects queue themselves for a later pass: the hidden ones must not be drawn by it. */
	BLI_freelistN(&v3d->afterdraw_transp);
	BLI_freelistN(&v3d->afterdraw_xray);
	BLI_freelistN(&v3d->afterdraw_xraytransp);
	glColorMask(color_mask[0], color_mask[1], color_mask[2], color_mask[3]);
	glDepthMask(depth_mask);
}


/* -------------------------------------------------------------------- */
/* Progressive loading: after a file opens or the scene changes, the first draws build buffers, shaders and
 * images, so one frame can take seconds and freezes the editor. While this "loading" state is active, the
 * objects drawn for the first time share a time budget per frame; the ones over budget wait for the next
 * frame, so the scene fills in and the interface stays alive. A notice ("Please Wait / Loading scene...") is
 * shown while any object waits. Objects already built always draw. Nothing waits when the frames are fast. */

#define LOADING_FRAME_BUDGET_SECONDS 0.06

/* RANGE_LOADING_BUDGET_MS=n overrides the per-frame budget (tests: a tiny value keeps the notice up). */
static double loading_budget_seconds(void)
{
	static double budget = -1.0;
	if (budget < 0.0) {
		const char *env = getenv("RANGE_LOADING_BUDGET_MS");
		budget = env ? atof(env) * 0.001 : LOADING_FRAME_BUDGET_SECONDS;
	}
	return budget;
}

static struct {
	Main *bmain;
	Scene *scene;
	GSet *ready;     /* objects drawn at least once since the change */
	GSet *sent;      /* materials already sent to the driver by the parallel prefetch */
	bool prefetching;  /* materials still being sent: new objects wait, so none compiles alone */
	bool active;
	bool shown;      /* the notice was visible in the last frame */
	int total;       /* objects of the visible layers */
	int deferred;    /* waiting in the frame being drawn */
	int fallbacks;   /* waiting objects drawn in Solid in the frame being drawn */
	double frame_build;
	double frame_fallback;
	int frames;
} loading;

void ED_view3d_loading_reset(void)
{
	/* NULL pointers make the next frame start the loading state again with an empty set */
	loading.bmain = NULL;
	loading.scene = NULL;
	if (loading.ready) {
		BLI_gset_free(loading.ready, NULL);
		loading.ready = NULL;
	}
	if (loading.sent) {
		BLI_gset_free(loading.sent, NULL);
		loading.sent = NULL;
	}
	loading.prefetching = false;
	loading.active = false;
	loading.shown = false;
}

bool view3d_loading_active(void)
{
	return loading.active;
}

/* Pauses or restores the realtime viewport timer when the loading state changes. */
static void loading_realtime_update(void)
{
	wmWindowManager *wm = G_MAIN ? G_MAIN->wm.first : NULL;
	if (wm) {
		ED_view3d_realtime_viewport_update(wm);
	}
}

static void loading_collect_node_images(bNodeTree *ntree, GSet *images, GSet *visited)
{
	if (!ntree || !BLI_gset_add(visited, ntree)) {
		return;
	}
	for (bNode *node = ntree->nodes.first; node; node = node->next) {
		if (node->type == NODE_GROUP) {
			loading_collect_node_images((bNodeTree *)node->id, images, visited);
		}
		else if (node->id && GS(node->id->name) == ID_IM) {
			BLI_gset_add(images, node->id);
		}
		else if (node->id && GS(node->id->name) == ID_TE && ((Tex *)node->id)->ima) {
			BLI_gset_add(images, ((Tex *)node->id)->ima);
		}
	}
}

/* The images of the materials about to be drawn, decoded in all cores (BKE_image_prefetch, as the game does)
 * and put in their caches; otherwise each one is decoded alone while its material is built.
 * RANGE_NO_IMAGE_PREFETCH=1 turns it off. */
static void loading_prefetch_images(Scene *scene, View3D *v3d)
{
	if (getenv("RANGE_NO_IMAGE_PREFETCH")) {
		return;
	}
	GSet *images = BLI_gset_ptr_new("loading images");
	GSet *visited = BLI_gset_ptr_new("loading node trees");
	for (Base *base = scene->base.first; base; base = base->next) {
		Object *ob = base->object;
		if (!(base->lay & v3d->lay) || (ob->restrictflag & OB_RESTRICT_VIEW) ||
		    !ELEM(ob->type, OB_MESH, OB_CURVE, OB_SURF, OB_FONT, OB_MBALL) ||
		    !draw_glsl_material(scene, ob, v3d, MIN2(ob->dt, v3d->drawtype)))
		{
			continue;
		}
		for (int i = 1; i <= ob->totcol; i++) {
			Material *ma = give_current_material(ob, i);
			if (!ma) {
				continue;
			}
			for (int t = 0; t < MAX_MTEX; t++) {
				if (ma->mtex[t] && ma->mtex[t]->tex && ma->mtex[t]->tex->type == TEX_IMAGE && ma->mtex[t]->tex->ima) {
					BLI_gset_add(images, ma->mtex[t]->tex->ima);
				}
			}
			if (ma->use_nodes) {
				loading_collect_node_images(ma->nodetree, images, visited);
			}
		}
	}

	const int count = (int)BLI_gset_len(images);
	if (count > 1) {
		const double t_begin = PIL_check_seconds_timer();
		Image **list = MEM_mallocN(sizeof(*list) * count, __func__);
		GSetIterator iter;
		int i = 0;
		GSET_ITER (iter, images) {
			list[i++] = BLI_gsetIterator_getKey(&iter);
		}
		BKE_image_prefetch(list, count);
		for (i = 0; i < count; i++) {
			if (list[i]->source == IMA_SRC_FILE && list[i]->type == IMA_TYPE_IMAGE) {
				BKE_image_release_ibuf(list[i], BKE_image_acquire_ibuf_compressed(list[i], NULL, NULL), NULL);
			}
		}
		BKE_image_prefetch_clear();
		MEM_freeN(list);
		if (GPU_profile_log_enabled()) {
			char text[96];
			BLI_snprintf(text, sizeof(text), "prefetch images=%d ms=%.1f", count,
			             (PIL_check_seconds_timer() - t_begin) * 1000.0);
			GPU_profile_log_line(text);
		}
	}
	BLI_gset_free(images, NULL);
	BLI_gset_free(visited, NULL);
}

void view3d_loading_begin_frame(Main *bmain, Scene *scene, View3D *v3d)
{
	static int disabled = -1;
	if (disabled == -1) {
		disabled = getenv("RANGE_NO_PROGRESSIVE_LOAD") != NULL;
	}
	if (disabled) {
		loading.active = false;
		return;
	}
	if (G.f & G_PICKSEL) {
		return;  /* a selection click must not end the loading */
	}
	if (bmain != loading.bmain || scene != loading.scene) {
		loading.bmain = bmain;
		loading.scene = scene;
		if (loading.ready) {
			BLI_gset_free(loading.ready, NULL);
		}
		loading.ready = BLI_gset_ptr_new("loading ready");
		loading.total = 0;
		for (Base *base = scene->base.first; base; base = base->next) {
			loading.total += (v3d->lay & base->lay) ? 1 : 0;
		}
		loading.active = loading.total > 0;
		loading.shown = false;
		loading.frames = 0;
		loading_realtime_update();
		if (loading.sent) {
			BLI_gset_free(loading.sent, NULL);
		}
		loading.sent = BLI_gset_ptr_new("loading sent");
		loading.prefetching = loading.active;
		if (loading.active) {
			loading_prefetch_images(scene, v3d);
		}
		/* Leftovers of the last loading: compiled long ago, deleting them doesn't wait for the driver. */
		if (loading.active && GPU_shader_prefetch_pending_count() > 0) {
			if (GPU_profile_log_enabled()) {
				char text[64];
				BLI_snprintf(text, sizeof(text), "prefetch unused=%d", GPU_shader_prefetch_pending_count());
				GPU_profile_log_line(text);
			}
			GPU_shader_prefetch_clear();
		}
	}
	loading.frame_build = 0.0;
	loading.frame_fallback = 0.0;
	loading.deferred = 0;
	loading.fallbacks = 0;
	/* First the materials of the visible objects go to the driver, a budget per frame, and compile on its
	 * threads at the same time; then each object takes its program on its first draw. Only what is drawn next
	 * is sent: deleting a program the AMD driver is still compiling freezes, so leftovers wait for the end. */
	if (loading.active && loading.prefetching) {
		loading.prefetching = !view3d_loading_prefetch_step(bmain, scene, v3d, v3d->lay, loading.sent,
		                                                     loading_budget_seconds());
	}
}

bool view3d_loading_skip(Object *ob)
{
	if (!loading.active || BLI_gset_haskey(loading.ready, ob)) {
		return false;
	}
	if (loading.prefetching || loading.frame_build >= loading_budget_seconds()) {
		loading.deferred++;
		return true;
	}
	return false;
}

/* Deferred in this loading (the selected and edited objects are drawn by a second loop, which skips these). */
bool view3d_loading_waiting(Object *ob)
{
	return loading.active && !BLI_gset_haskey(loading.ready, ob);
}

/* Off unless RANGE_LOADING_FALLBACK=1 (objects in Solid before their textures looked broken): a waiting object
 * is drawn in Solid (material color, no texture) instead of missing; the solid shader is already compiled and the mesh is already evaluated, so only its plain buffers are built. Meshes only, without
 * particles or duplis (grass in Solid costs as much as the real draw); a budget of its own per frame. */
bool view3d_loading_fallback_allowed(Object *ob)
{
	static int disabled = -1;
	if (disabled == -1) {
		disabled = getenv("RANGE_LOADING_FALLBACK") == NULL;
	}
	if (disabled || !view3d_loading_waiting(ob)) {
		return false;
	}
	if (ob->type != OB_MESH || ob->derivedFinal == NULL || ob->dt <= OB_SOLID ||
	    (ob->transflag & OB_DUPLI) || !BLI_listbase_is_empty(&ob->particlesystem))
	{
		return false;
	}
	return loading.frame_fallback < loading_budget_seconds();
}

void view3d_loading_fallback_done(double seconds)
{
	loading.fallbacks++;
	loading.frame_fallback += seconds;
}

void view3d_loading_done(Object *ob, double seconds)
{
	if (loading.active) {
		BLI_gset_add(loading.ready, ob);
		loading.frame_build += seconds;
	}
}

/* A notifier, not ED_region_tag_redraw: tags made while the region is drawing are ignored. */
void view3d_loading_end_frame(ARegion *UNUSED(ar))
{
	if (!loading.active) {
		return;
	}
	loading.frames++;
	if (GPU_profile_log_enabled()) {
		char text[160];
		BLI_snprintf(text, sizeof(text), "loading frame=%d deferred=%d built_ms=%.1f solid=%d solid_ms=%.1f ready=%d/%d",
		             loading.frames, loading.deferred, loading.frame_build * 1000.0, loading.fallbacks,
		             loading.frame_fallback * 1000.0, (int)BLI_gset_len(loading.ready), loading.total);
		GPU_profile_log_line(text);
	}
	if (loading.deferred > 0 || loading.prefetching) {
		loading.shown = true;
		WM_main_add_notifier(NC_SPACE | ND_SPACE_VIEW3D, NULL);   /* next frame builds the next objects */
	}
	else {
		loading.active = false;
		loading_realtime_update();
		if (loading.shown) {
			loading.shown = false;
			WM_main_add_notifier(NC_SPACE | ND_SPACE_VIEW3D, NULL);   /* once more, without the notice */
		}
	}
}

/* Pixel space of the region; centered box in the style of the Range 1.8 loading dialog. */
void view3d_draw_loading_notice(const rcti *rect)
{
	if (!loading.active || !loading.shown) {
		return;
	}
	const char *title = IFACE_("Please Wait");
	const char *text = IFACE_("Loading scene...");
	const float w = 14.0f * U.widget_unit, h = 4.6f * U.widget_unit;
	const float x = 0.5f * (rect->xmin + rect->xmax) - 0.5f * w;
	const float y = 0.5f * (rect->ymin + rect->ymax) - 0.5f * h;
	const int count = loading.ready ? (int)BLI_gset_len(loading.ready) : 0;
	const float frac = loading.total > 0 ? CLAMPIS((float)count / (float)loading.total, 0.0f, 1.0f) : 0.0f;

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	/* The corner set is a global left by whatever the interface drew last. */
	UI_draw_roundbox_corner_set(UI_CNR_ALL);
	glColor4f(0.06f, 0.06f, 0.06f, 0.96f);
	UI_draw_roundbox(x, y, x + w, y + h, 0.4f * U.widget_unit);
	glColor4f(0.3f, 0.3f, 0.3f, 1.0f);
	UI_draw_roundbox_unfilled(x, y, x + w, y + h, 0.4f * U.widget_unit);

	UI_ThemeColor(TH_TEXT_HI);
	BLF_draw_default(x + 0.8f * U.widget_unit, y + h - 1.4f * U.widget_unit, 0.0f, title, 64);
	UI_ThemeColor(TH_TEXT);
	BLF_draw_default(x + 0.8f * U.widget_unit, y + h - 2.4f * U.widget_unit, 0.0f, text, 64);

	const float bx = x + 0.8f * U.widget_unit, bw = w - 1.6f * U.widget_unit;
	const float by = y + 0.7f * U.widget_unit, bh = 0.5f * U.widget_unit;
	glColor4f(0.18f, 0.18f, 0.18f, 1.0f);
	UI_draw_roundbox(bx, by, bx + bw, by + bh, 0.15f * U.widget_unit);
	if (frac > 0.0f) {
		glColor4f(0.91f, 0.71f, 0.29f, 1.0f);  /* engine gold */
		UI_draw_roundbox(bx, by, bx + MAX2(bw * frac, 0.3f * U.widget_unit), by + bh, 0.15f * U.widget_unit);
	}
	glDisable(GL_BLEND);
}
