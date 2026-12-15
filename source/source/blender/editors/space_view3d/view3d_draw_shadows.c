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
#include "DNA_property_types.h"
#include "DNA_gpu_types.h"
#include "DNA_view3d_types.h"
#include "BKE_property.h"
#include "DNA_material_types.h"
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

#include "BKE_anim.h"
#include "BKE_camera.h"
#include "BKE_context.h"
#include "BKE_customdata.h"
#include "BKE_DerivedMesh.h"
#include "BKE_image.h"
#include "BKE_key.h"
#include "BKE_library.h"
#include "BKE_main.h"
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
#include "GPU_env_preview.h"
#include "GPU_framebuffer.h"
#include "GPU_shader.h"
#include "GPU_material.h"
#include "GPU_compositing.h"
#include "GPU_extensions.h"
#include "GPU_select.h"
#include "GPU_init_exit.h"

#include "view3d_intern.h"  /* own include */

/* Lamp shadow buffers and CSM cascades for the viewport (moved from view3d_draw.c). */


typedef struct View3DShadow {
	struct View3DShadow *next, *prev;
	GPULamp *lamp;
	Lamp *la;
	float obmat[4][4];
} View3DShadow;

/* Same smooth noise as KX_FlickerNoise (KX_LightObject.cpp). */
static float flicker_noise(double x)
{
	const double i = floor(x);
	const float f = (float)(x - i);
	const double h0 = fmod(sin(i * 127.1) * 43758.5453, 1.0) * 0.5 + 0.5;
	const double h1 = fmod(sin((i + 1.0) * 127.1) * 43758.5453, 1.0) * 0.5 + 0.5;
	const float u = f * f * (3.0f - 2.0f * f);
	return (float)h0 + (float)(h1 - h0) * u;
}

/* Game Preview > Particles: a lamp with the "light_flicker" game property (0..2) wanders in energy,
 * color and position as in the game (KX_LightObject::UpdateFlicker), around the values it has in the
 * scene. Nothing is written back: only the GPU lamp and the matrix used for this draw change. */
static bool lamp_flicker(View3D *v3d, Object *ob, float r_col[3], float *r_energy, float offset[3])
{
	bProperty *prop;
	double time, seed;
	float amount, n, t, reach;
	const Lamp *la = (const Lamp *)ob->data;

	if (!(v3d->fx_settings.fx_flag2 & GPU_FX2_PARTICLES) || !(prop = BKE_bproperty_object_get(ob, "light_flicker"))) {
		return false;
	}
	switch (prop->type) {
		case GPROP_FLOAT:
		case GPROP_TIME:
			amount = *((float *)&prop->data);
			break;
		case GPROP_BOOL:
		case GPROP_INT:
			amount = (float)prop->data;
			break;
		default:
			return false;
	}
	CLAMP(amount, 0.0f, 2.0f);
	time = PIL_check_seconds_timer();
	seed = (double)(((uintptr_t)ob >> 4) % 1000) * 3.17;
	n = flicker_noise(time * 2.3 + seed) * 0.5f + flicker_noise(time * 7.9 + seed * 1.7) * 0.32f +
	    flicker_noise(time * 19.0 + seed * 2.3) * 0.18f;
	t = (n - 0.5f) * 2.0f;
	*r_energy = la->energy * MAX2(0.0f, 1.0f + 0.35f * amount * t);
	r_col[0] = la->r;
	r_col[1] = la->g * MAX2(0.0f, 1.0f + 0.06f * amount * t);
	r_col[2] = la->b * MAX2(0.0f, 1.0f + 0.12f * amount * t);
	reach = 0.06f * amount;
	offset[0] = (flicker_noise(time * 5.1 + seed + 11.0) - 0.5f) * 2.0f * reach;
	offset[1] = (flicker_noise(time * 4.7 + seed + 23.0) - 0.5f) * 2.0f * reach;
	offset[2] = (flicker_noise(time * 6.3 + seed + 37.0) - 0.5f) * 1.2f * reach;
	return true;
}

static void gpu_render_lamp_update(Scene *scene, View3D *v3d,
                                   Object *ob, Object *par,
                                   float obmat_in[4][4], unsigned int lay,
                                   ListBase *shadows, SceneRenderLayer *srl)
{
	GPULamp *lamp;
	Lamp *la = (Lamp *)ob->data;
	View3DShadow *shadow;
	unsigned int layers;
	float obmat[4][4], fcol[3], fenergy, foffset[3];
	const bool flicker = lamp_flicker(v3d, ob, fcol, &fenergy, foffset);

	copy_m4_m4(obmat, obmat_in);
	if (flicker) {
		add_v3_v3(obmat[3], foffset);
	}
	lamp = GPU_lamp_from_blender(scene, ob, par);

	if (lamp) {
		/* Before GPU_lamp_update: the shadow projection reads the spot size. */
		GPU_lamp_update_spot(lamp, la->spotsize, la->spotblend);
		GPU_lamp_update(lamp, lay, (ob->restrictflag & OB_RESTRICT_RENDER), obmat);
		if (flicker) {
			GPU_lamp_update_colors(lamp, fcol[0], fcol[1], fcol[2], fenergy);
		}
		else {
			GPU_lamp_update_colors(lamp, la->r, la->g, la->b, la->energy);
		}
		/* Live values: editing them only redraws (rna_Lamp_value_update), no GLSL rebuild. */
		GPU_lamp_update_distance(lamp, la->dist, la->att1, la->att2,
		                         la->coeff_const, la->coeff_lin, la->coeff_quad);
		GPU_lamp_update_sphere(lamp, la->mode);
		GPU_lamp_update_area_gamma(lamp, la->k);
		GPU_lamp_update_shadow_values(lamp);

		layers = lay & v3d->lay;
		if (srl)
			layers &= srl->lay;

		if (layers &&
		    GPU_lamp_has_shadow_buffer(lamp) &&
		    /* keep last, may do string lookup */
		    GPU_lamp_visible(lamp, srl, NULL))
		{
			shadow = MEM_callocN(sizeof(View3DShadow), "View3DShadow");
			shadow->lamp = lamp;
			shadow->la = la;
			copy_m4_m4(shadow->obmat, obmat);
			BLI_addtail(shadows, shadow);
		}
	}
}

/* Computes a camera-frustum-fit orthographic view/projection matrix pair for one CSM cascade,
 * mirroring KX_ShadowRenderer::ComputeCascadeShadowMatrices (used by the game engine) but using
 * Blender's float[4][4]/BLI_math types and the viewport's RegionView3D as the stand-in "viewer
 * camera" instead of a KX_Camera. cascadeIndex: 0=Near, 1=Medium, 2=Low -- this matches the game
 * engine's numbering, NOT GPU_lamp_get_cascade()'s 0=Medium/1=Low. */
static void view3d_compute_cascade_shadow_matrix(
        RegionView3D *rv3d, float light_obmat[4][4],
        float clipsta, float clipend, float propNear, float propMiddle,
        short cascadeIndex,
        float r_viewmat[4][4], float r_winmat[4][4], float *r_splitFar)
{
	const float cliprange = clipend - clipsta;
	float splitNear, splitFar;

	switch (cascadeIndex) {
		case 0: /* Near */
			splitNear = clipsta;
			splitFar = clipsta + propNear * cliprange;
			break;
		case 1: /* Medium */
			splitNear = clipsta + propNear * cliprange;
			splitFar = splitNear + propMiddle * cliprange;
			break;
		default: /* Low */
			splitNear = clipsta + (propNear + propMiddle) * cliprange;
			splitFar = clipend;
			break;
	}
	*r_splitFar = splitFar;

	const float p00 = rv3d->winmat[0][0];
	const float p11 = rv3d->winmat[1][1];

	/* 8 corners of the viewport camera's frustum slice [splitNear, splitFar], in view space. */
	float corners[8][3];
	int idx = 0;
	const float dists[2] = {splitNear, splitFar};
	for (int s = 0; s < 2; s++) {
		const float d = dists[s];
		float hw, hh;
		if (rv3d->is_persp) {
			hw = d / p00;
			hh = d / p11;
		}
		else {
			/* Orthographic: extents don't scale with depth. */
			hw = 1.0f / p00;
			hh = 1.0f / p11;
		}
		corners[idx][0] = -hw; corners[idx][1] = -hh; corners[idx][2] = -d; idx++;
		corners[idx][0] =  hw; corners[idx][1] = -hh; corners[idx][2] = -d; idx++;
		corners[idx][0] = -hw; corners[idx][1] =  hh; corners[idx][2] = -d; idx++;
		corners[idx][0] =  hw; corners[idx][1] =  hh; corners[idx][2] = -d; idx++;
	}

	float lightWorldInv[4][4];
	invert_m4_m4(lightWorldInv, light_obmat);

	float minX = FLT_MAX, maxX = -FLT_MAX;
	float minY = FLT_MAX, maxY = -FLT_MAX;
	float minZ = FLT_MAX, maxZ = -FLT_MAX;

	for (int i = 0; i < 8; i++) {
		float world_co[3], light_co[3];
		mul_v3_m4v3(world_co, rv3d->viewinv, corners[i]);
		mul_v3_m4v3(light_co, lightWorldInv, world_co);
		minX = min_ff(minX, light_co[0]); maxX = max_ff(maxX, light_co[0]);
		minY = min_ff(minY, light_co[1]); maxY = max_ff(maxY, light_co[1]);
		minZ = min_ff(minZ, light_co[2]); maxZ = max_ff(maxZ, light_co[2]);
	}

	/* Light shines down its local -Z axis (Blender convention), so distance-from-light
	 * increases as local Z decreases: near = -maxZ (closest), far = -minZ (farthest). */
	const float lightNear = -maxZ;
	const float lightFar = -minZ;

	orthographic_m4(r_winmat, minX, maxX, minY, maxY, lightNear, lightFar);

	/* Strip any lamp object scale, matching what GPU_lamp_update_buffer_mats does for the
	 * non-CSM path so the Near cascade's own buffer stays consistent with Medium/Low. */
	copy_m4_m4(r_viewmat, lightWorldInv);
	normalize_v3(r_viewmat[0]);
	normalize_v3(r_viewmat[1]);
	normalize_v3(r_viewmat[2]);
}

/* KX_ShadowRenderer: after a lamp's depth map, its Colored Shadows casters multiply their
 * transmittance into the lamp's color target (left white otherwise), with the same matrices.
 * Called while the lamp's shadow framebuffer is still bound. */
static bool view3d_shadow_color_pass(Main *bmain, Scene *scene, View3D *v3d, GPULamp *lamp,
                                     float viewmat[4][4], float winmat[4][4])
{
	/* as the game: with no caster the pass only runs to leave a tinted target white again */
	bool casters = false;
	Scene *sce_iter;
	Base *base;
	for (SETLOOPER(scene, sce_iter, base)) {
		Object *ob = base->object;
		if (ob->type == OB_MESH && (base->lay & v3d->lay)) {
			for (int i = 1; i <= ob->totcol && !casters; i++) {
				casters = GPU_material_casts_colored_shadow(give_current_material(ob, i));
			}
		}
		if (casters) {
			break;
		}
	}
	/* the lamp was made before the first Colored Shadows material: no target yet */
	const bool created = casters && GPU_lamp_shadow_color_ensure(lamp);
	const int size = GPU_lamp_shadow_color_size(lamp);
	if (!size || (!casters && !GPU_lamp_shadow_color_dirty(lamp)) || !GPU_lamp_shadow_color_begin(lamp)) {
		return created;
	}
	if (!casters) {
		GPU_lamp_shadow_color_end(lamp, false);
		return created;
	}
	ARegion ar = {NULL};
	RegionView3D rv3d = {{{0}}};
	ar.regiondata = &rv3d;
	ar.regiontype = RGN_TYPE_WINDOW;
	rv3d.persp = RV3D_CAMOB;
	copy_m4_m4(rv3d.winmat, winmat);
	copy_m4_m4(rv3d.viewmat, viewmat);
	invert_m4_m4(rv3d.viewinv, rv3d.viewmat);
	mul_m4_m4m4(rv3d.persmat, rv3d.winmat, rv3d.viewmat);
	invert_m4_m4(rv3d.persinv, rv3d.viewinv);
	glViewport(0, 0, size, size);
	ED_view3d_draw_offscreen(bmain, scene, v3d, &ar, size, size, viewmat, winmat, false, false, true,
	                         NULL, NULL, NULL, NULL);
	GPU_lamp_shadow_color_end(lamp, true);
	return created;
}

void gpu_update_lamps_shadows_world(Main *bmain, Scene *scene, View3D *v3d, RegionView3D *viewer_rv3d)
{
	ListBase shadows;
	View3DShadow *shadow;
	Scene *sce_iter;
	Base *base;
	Object *ob;
	World *world = GPU_env_preview_world(scene);
	SceneRenderLayer *srl = v3d->scenelock ? BLI_findlink(&scene->r.layers, scene->r.actlay) : NULL;
	bool rebuild_materials = false;

	BLI_listbase_clear(&shadows);

	/* update lamp transform and gather shadow lamps */
	for (SETLOOPER(scene, sce_iter, base)) {
		ob = base->object;

		if (ob->type == OB_LAMP)
			gpu_render_lamp_update(scene, v3d, ob, NULL, ob->obmat, ob->lay, &shadows, srl);

		if (ob->transflag & OB_DUPLI) {
			DupliObject *dob;
			ListBase *lb = object_duplilist(bmain, bmain->eval_ctx, scene, ob);

			for (dob = lb->first; dob; dob = dob->next)
				if (dob->ob->type == OB_LAMP)
					gpu_render_lamp_update(scene, v3d, dob->ob, ob, dob->mat, ob->lay, &shadows, srl);

			free_object_duplilist(lb);
		}
	}

	/* render shadows after updating all lamps, nested object_duplilist
	 * don't work correct since it's replacing object matrices */
	for (shadow = shadows.first; shadow; shadow = shadow->next) {
		/* this needs to be done better .. */
		float viewmat[4][4], winmat[4][4];
		int drawtype, lay, winsize, flag2 = v3d->flag2;
		ARegion ar = {NULL};
		RegionView3D rv3d = {{{0}}};
		bool vsm = GPU_lamp_shadow_buffer_type(shadow->lamp) == LA_SHADMAP_VARIANCE;

		drawtype = v3d->drawtype;
		lay = v3d->lay;

		v3d->drawtype = OB_SOLID;
		v3d->lay &= GPU_lamp_shadow_layer(shadow->lamp);
		v3d->flag2 &= ~(V3D_SOLID_TEX | V3D_SHOW_SOLID_MATCAP);
		v3d->flag2 |= V3D_RENDER_OVERRIDE | V3D_RENDER_SHADOW;

		if (GPU_lamp_has_point_shadow(shadow->lamp)) {
			/* Point: the 6 cube faces, each into its tile of the 3x2 atlas. */
			for (int face = 0; face < 6; face++) {
				int viewport[4];
				GPU_lamp_shadow_point_face_bind(shadow->lamp, face, viewmat, winmat, viewport);

				ar.regiondata = &rv3d;
				ar.regiontype = RGN_TYPE_WINDOW;
				rv3d.persp = RV3D_CAMOB;
				copy_m4_m4(rv3d.winmat, winmat);
				copy_m4_m4(rv3d.viewmat, viewmat);
				invert_m4_m4(rv3d.viewinv, rv3d.viewmat);
				mul_m4_m4m4(rv3d.persmat, rv3d.winmat, rv3d.viewmat);
				invert_m4_m4(rv3d.persinv, rv3d.viewinv);

				/* Depth pass too: Billboard/wind materials cast with their shader (draw_mesh_object). */
				GPU_shadow_depth_pass_set(true);
				ED_view3d_draw_offscreen(
				            bmain, scene, v3d, &ar, viewport[2], viewport[3], viewmat, winmat,
				            false, false, true,
				            NULL, NULL, NULL, NULL);
				GPU_shadow_depth_pass_set(false);
				GPU_lamp_shadow_buffer_unbind(shadow->lamp);
			}

			v3d->drawtype = drawtype;
			v3d->lay = lay;
			v3d->flag2 = flag2;
			continue;
		}

		if (vsm) {
			GPU_shader_bind(GPU_shader_get_builtin_shader(GPU_SHADER_VSM_STORE));
		}
		GPU_lamp_shadow_buffer_bind(shadow->lamp, viewmat, &winsize, winmat);

		ar.regiondata = &rv3d;
		ar.regiontype = RGN_TYPE_WINDOW;
		rv3d.persp = RV3D_CAMOB;
		copy_m4_m4(rv3d.winmat, winmat);
		copy_m4_m4(rv3d.viewmat, viewmat);
		invert_m4_m4(rv3d.viewinv, rv3d.viewmat);
		mul_m4_m4m4(rv3d.persmat, rv3d.winmat, rv3d.viewmat);
		invert_m4_m4(rv3d.persinv, rv3d.viewinv);

		/* no need to call ED_view3d_draw_offscreen_init since shadow buffers were already updated */
		GPU_shadow_depth_pass_set(!vsm);
		ED_view3d_draw_offscreen(
		            bmain, scene, v3d, &ar, winsize, winsize, viewmat, winmat,
		            false, false, true,
		            NULL, NULL, NULL, NULL);
		GPU_shadow_depth_pass_set(false);

		if (vsm) {
			GPU_shader_unbind();
		}
		else {
			rebuild_materials |= view3d_shadow_color_pass(bmain, scene, v3d, shadow->lamp, viewmat, winmat);
		}
		GPU_lamp_shadow_buffer_unbind(shadow->lamp);

		if (viewer_rv3d != NULL && GPU_lamp_has_cascaded_shadow(shadow->lamp)) {
			float split0, split1;
			/* Two cascades: Medium reaches the clip end and the Low map is never drawn. */
			const bool twoCascades = (shadow->la->csm_flag & LA_CSM_TWO_CASCADES) != 0;
			const float propMiddle = twoCascades ? max_ff(1.0f - shadow->la->shadow_cascade_proportion_near, 0.01f) :
			                                       shadow->la->shadow_cascade_proportion_middle;
			float dummyView[4][4], dummyWin[4][4];

			view3d_compute_cascade_shadow_matrix(
			        viewer_rv3d, shadow->obmat, shadow->la->clipsta, shadow->la->clipend,
			        shadow->la->shadow_cascade_proportion_near, propMiddle,
			        0, dummyView, dummyWin, &split0);
			view3d_compute_cascade_shadow_matrix(
			        viewer_rv3d, shadow->obmat, shadow->la->clipsta, shadow->la->clipend,
			        shadow->la->shadow_cascade_proportion_near, propMiddle,
			        1, dummyView, dummyWin, &split1);
			GPU_lamp_set_cascade_splits(shadow->lamp, split0, twoCascades ? 1.0e30f : split1);

			/* Medium = game cascade index 1 -> GPU_lamp_get_cascade(.., 0).
			 * Low    = game cascade index 2 -> GPU_lamp_get_cascade(.., 1). */
			const short gameCascadeIdx[2] = {1, 2};
			for (int c = 0; c < 2; c++) {
				GPULamp *cascadeLamp = GPU_lamp_get_cascade(shadow->lamp, c);
				if (cascadeLamp == NULL)
					continue;

				float cViewIn[4][4], cWinIn[4][4], cViewOut[4][4], cWinOut[4][4];
				float splitFarUnused;
				int cWinsize;

				view3d_compute_cascade_shadow_matrix(
				        viewer_rv3d, shadow->obmat, shadow->la->clipsta, shadow->la->clipend,
				        shadow->la->shadow_cascade_proportion_near, propMiddle,
				        (twoCascades && c == 1) ? 1 : gameCascadeIdx[c], cViewIn, cWinIn, &splitFarUnused);

				if (twoCascades && c == 1) {
					/* Low mirrors Medium's matrices (outer coverage) without a draw. */
					GPU_lamp_shadow_set_matrices(cascadeLamp, cViewIn, cWinIn);
					continue;
				}

				bool cvsm = GPU_lamp_shadow_buffer_type(cascadeLamp) == LA_SHADMAP_VARIANCE;
				if (cvsm) {
					GPU_shader_bind(GPU_shader_get_builtin_shader(GPU_SHADER_VSM_STORE));
				}

				GPU_lamp_shadow_buffer_bind_matrices(cascadeLamp, cViewIn, cWinIn, &cWinsize, cViewOut, cWinOut);

				ARegion car = {NULL};
				RegionView3D crv3d = {{{0}}};
				car.regiondata = &crv3d;
				car.regiontype = RGN_TYPE_WINDOW;
				crv3d.persp = RV3D_CAMOB;
				copy_m4_m4(crv3d.winmat, cWinOut);
				copy_m4_m4(crv3d.viewmat, cViewOut);
				invert_m4_m4(crv3d.viewinv, crv3d.viewmat);
				mul_m4_m4m4(crv3d.persmat, crv3d.winmat, crv3d.viewmat);
				invert_m4_m4(crv3d.persinv, crv3d.viewinv);

				GPU_shadow_depth_pass_set(!cvsm);
				ED_view3d_draw_offscreen(
				            bmain, scene, v3d, &car, cWinsize, cWinsize, cViewOut, cWinOut,
				            false, false, true,
				            NULL, NULL, NULL, NULL);
				GPU_shadow_depth_pass_set(false);

				if (cvsm) {
					GPU_shader_unbind();
				}
				else {
					rebuild_materials |= view3d_shadow_color_pass(bmain, scene, v3d, cascadeLamp, cViewOut, cWinOut);
				}
				GPU_lamp_shadow_buffer_unbind(cascadeLamp);
			}
		}

		v3d->drawtype = drawtype;
		v3d->lay = lay;
		v3d->flag2 = flag2;
	}

	BLI_freelistN(&shadows);
	/* a lamp got its shadow color target: the materials are linked to it when built */
	if (rebuild_materials) {
		/* not GPU_materials_free: it frees the lamps (and the maps just drawn) too */
		for (Material *ma = bmain->mat.first; ma; ma = ma->id.next) {
			GPU_material_free(&ma->gpumaterial);
			GPU_material_free(&ma->gpumaterialinstancing);
			GPU_material_free(&ma->gpumaterialskinning);
		}
		for (World *wo = bmain->world.first; wo; wo = wo->id.next) {
			GPU_material_free(&wo->gpumaterial);
		}
		extern Material defmaterial;
		GPU_material_free(&defmaterial.gpumaterial);
		GPU_material_free(&defmaterial.gpumaterialinstancing);
		GPU_material_free(&defmaterial.gpumaterialskinning);
	}

	/* update world values */
	if (world) {
		GPU_mist_update_enable(world->mode & WO_MIST && v3d->flag2 & V3D_SHOW_MIST &&
		                       !(world->weather_editor_hide & WO_WEATHER_FOG));
		GPU_mist_update_values(world->mistype, world->miststa, world->mistdist, world->mistheight, world->mistdensity, world->misi, &world->horr);
		GPU_horizon_update_color(&world->horr);
		GPU_ambient_update_color(&world->ambr);
		GPU_zenith_update_color(&world->zenr);
		GPU_update_exposure_range(world->exp, world->range);
		GPU_update_envlight_energy(world->ao_env_energy);
	}
}
