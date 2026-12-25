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

#include "DNA_actuator_types.h"
#include "DNA_armature_types.h"
#include "DNA_camera_types.h"
#include "DNA_customdata_types.h"
#include "DNA_object_types.h"
#include "DNA_property_types.h"
#include "DNA_text_types.h"
#include "DNA_group_types.h"
#include "DNA_mesh_types.h"
#include "DNA_key_types.h"
#include "DNA_lamp_types.h"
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
#include "BKE_mesh.h"
#include "BKE_object.h"
#include "BKE_global.h"
#include "BKE_paint.h"
#include "BKE_scene.h"
#include "BKE_idprop.h"
#include "BKE_property.h"
#include "BKE_screen.h"
#include "BKE_text.h"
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
#include "ED_info.h"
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

/* prototypes */
static bool view3d_stereo3d_active(wmWindow *win, Scene *scene, View3D *v3d, RegionView3D *rv3d);
static void view3d_stereo3d_setup(Scene *scene, View3D *v3d, ARegion *ar, const rcti *rect);
static void view3d_stereo3d_setup_offscreen(Scene *scene, View3D *v3d, ARegion *ar,
                                            float winmat[4][4], const char *viewname);

/* handy utility for drawing shapes in the viewport for arbitrary code.
 * could add lines and points too */
// #define DEBUG_DRAW
#ifdef DEBUG_DRAW
static void bl_debug_draw(void);
/* add these locally when using these functions for testing */
extern void bl_debug_draw_quad_clear(void);
extern void bl_debug_draw_quad_add(const float v0[3], const float v1[3], const float v2[3], const float v3[3]);
extern void bl_debug_draw_edge_add(const float v0[3], const float v1[3]);
extern void bl_debug_color_set(const unsigned int col);
#endif

//void circf(float x, float y, float rad) /* Deprecated Range 1.0 */
//{
//	GLUquadricObj *qobj = gluNewQuadric();
//
//	gluQuadricDrawStyle(qobj, GLU_FILL);
//
//	glPushMatrix();
//
//	glTranslatef(x, y, 0.0);
//
//	gluDisk(qobj, 0.0,  rad, 32, 1);
//
//	glPopMatrix();
//
//	gluDeleteQuadric(qobj);
//}

void circ(float x, float y, float rad)
{
	glBegin(GL_LINE_LOOP);
	const int segments = 32;
	for (int i = 0; i < segments; ++i) {
		float angle = 2 * M_PI * ((float)i / (float)segments);
		glVertex2f(x + rad * cosf(angle),
			y + rad * sinf(angle));
	}
	glEnd();
}


/* ********* custom clipping *********** */

static void view3d_draw_clipping(RegionView3D *rv3d)
{
	BoundBox *bb = rv3d->clipbb;

	if (bb) {
		const unsigned int clipping_index[6][4] = {
			{0, 1, 2, 3},
			{0, 4, 5, 1},
			{4, 7, 6, 5},
			{7, 3, 2, 6},
			{1, 5, 6, 2},
			{7, 4, 0, 3}
		};

		/* fill in zero alpha for rendering & re-projection [#31530] */
		unsigned char col[4];
		UI_GetThemeColor4ubv(TH_V3D_CLIPPING_BORDER, col);
		glColor4ubv(col);

		glEnable(GL_BLEND);
		glEnableClientState(GL_VERTEX_ARRAY);
		glVertexPointer(3, GL_FLOAT, 0, bb->vec);
		glDrawElements(GL_QUADS, sizeof(clipping_index) / sizeof(unsigned int), GL_UNSIGNED_INT, clipping_index);
		glDisableClientState(GL_VERTEX_ARRAY);
		glDisable(GL_BLEND);
	}
}

void ED_view3d_clipping_set(RegionView3D *rv3d)
{
	double plane[4];
	const unsigned int tot = (rv3d->viewlock & RV3D_BOXCLIP) ? 4 : 6;
	unsigned int a;

	for (a = 0; a < tot; a++) {
		copy_v4db_v4fl(plane, rv3d->clip[a]);
		glClipPlane(GL_CLIP_PLANE0 + a, plane);
		glEnable(GL_CLIP_PLANE0 + a);
	}
}

/* use these to temp disable/enable clipping when 'rv3d->rflag & RV3D_CLIPPING' is set */
void ED_view3d_clipping_disable(void)
{
	unsigned int a;

	for (a = 0; a < 6; a++) {
		glDisable(GL_CLIP_PLANE0 + a);
	}
}
void ED_view3d_clipping_enable(void)
{
	unsigned int a;

	for (a = 0; a < 6; a++) {
		glEnable(GL_CLIP_PLANE0 + a);
	}
}

static bool view3d_clipping_test(const float co[3], const float clip[6][4])
{
	if (plane_point_side_v3(clip[0], co) > 0.0f)
		if (plane_point_side_v3(clip[1], co) > 0.0f)
			if (plane_point_side_v3(clip[2], co) > 0.0f)
				if (plane_point_side_v3(clip[3], co) > 0.0f)
					return false;

	return true;
}

/* for 'local' ED_view3d_clipping_local must run first
 * then all comparisons can be done in localspace */
bool ED_view3d_clipping_test(const RegionView3D *rv3d, const float co[3], const bool is_local)
{
	return view3d_clipping_test(co, is_local ? rv3d->clip_local : rv3d->clip);
}

/* ********* end custom clipping *********** */


static void drawgrid_draw(ARegion *ar, double wx, double wy, double x, double y, double dx)
{
	double verts[2][2];

	x += (wx);
	y += (wy);

	/* set fixed 'Y' */
	verts[0][1] = 0.0f;
	verts[1][1] = (double)ar->winy;

	/* iter over 'X' */
	verts[0][0] = verts[1][0] = x - dx * floor(x / dx);
	glEnableClientState(GL_VERTEX_ARRAY);
	glVertexPointer(2, GL_DOUBLE, 0, verts);

	while (verts[0][0] < ar->winx) {
		glDrawArrays(GL_LINES, 0, 2);
		verts[0][0] = verts[1][0] = verts[0][0] + dx;
	}

	/* set fixed 'X' */
	verts[0][0] = 0.0f;
	verts[1][0] = (double)ar->winx;

	/* iter over 'Y' */
	verts[0][1] = verts[1][1] = y - dx * floor(y / dx);
	while (verts[0][1] < ar->winy) {
		glDrawArrays(GL_LINES, 0, 2);
		verts[0][1] = verts[1][1] = verts[0][1] + dx;
	}

	glDisableClientState(GL_VERTEX_ARRAY);
}

#define GRID_MIN_PX_D   6.0
#define GRID_MIN_PX_F 6.0f

static void drawgrid(UnitSettings *unit, ARegion *ar, View3D *v3d, const char **grid_unit)
{
	/* extern short bgpicmode; */
	RegionView3D *rv3d = ar->regiondata;
	double wx, wy, x, y, fw, fx, fy, dx;
	double vec4[4];
	unsigned char col[3], col2[3];

	fx = rv3d->persmat[3][0];
	fy = rv3d->persmat[3][1];
	fw = rv3d->persmat[3][3];

	wx = (ar->winx / 2.0); /* because of rounding errors, grid at wrong location */
	wy = (ar->winy / 2.0);

	x = (wx) * fx / fw;
	y = (wy) * fy / fw;

	vec4[0] = vec4[1] = v3d->grid;

	vec4[2] = 0.0;
	vec4[3] = 1.0;
	mul_m4_v4d(rv3d->persmat, vec4);
	fx = vec4[0];
	fy = vec4[1];
	fw = vec4[3];

	dx = fabs(x - (wx) * fx / fw);
	if (dx == 0) dx = fabs(y - (wy) * fy / fw);

	glLineWidth(1.0f);

	glDepthMask(GL_FALSE);     /* disable write in zbuffer */

	/* check zoom out */
	UI_ThemeColor(TH_GRID);

	if (unit->system) {
		/* Use GRID_MIN_PX * 2 for units because very very small grid
		 * items are less useful when dealing with units */
		const void *usys;
		int len, i;
		double dx_scalar;
		float blend_fac;

		bUnit_GetSystem(unit->system, B_UNIT_LENGTH, &usys, &len);

		if (usys) {
			i = len;
			while (i--) {
				double scalar = bUnit_GetScaler(usys, i);

				dx_scalar = dx * scalar / (double)unit->scale_length;
				if (dx_scalar < (GRID_MIN_PX_D * 2.0))
					continue;

				/* Store the smallest drawn grid size units name so users know how big each grid cell is */
				if (*grid_unit == NULL) {
					*grid_unit = bUnit_GetNameDisplay(usys, i);
					rv3d->gridview = (float)((scalar * (double)v3d->grid) / (double)unit->scale_length);
				}
				blend_fac = 1.0f - ((GRID_MIN_PX_F * 2.0f) / (float)dx_scalar);

				/* tweak to have the fade a bit nicer */
				blend_fac = (blend_fac * blend_fac) * 2.0f;
				CLAMP(blend_fac, 0.3f, 1.0f);


				UI_ThemeColorBlend(TH_HIGH_GRAD, TH_GRID, blend_fac);

				drawgrid_draw(ar, wx, wy, x, y, dx_scalar);
			}
		}
	}
	else {
		const double sublines    = v3d->gridsubdiv;
		const float  sublines_fl = v3d->gridsubdiv;

		if (dx < GRID_MIN_PX_D) {
			rv3d->gridview *= sublines_fl;
			dx *= sublines;

			if (dx < GRID_MIN_PX_D) {
				rv3d->gridview *= sublines_fl;
				dx *= sublines;

				if (dx < GRID_MIN_PX_D) {
					rv3d->gridview *= sublines_fl;
					dx *= sublines;
					if (dx < GRID_MIN_PX_D) {
						/* pass */
					}
					else {
						UI_ThemeColor(TH_GRID);
						drawgrid_draw(ar, wx, wy, x, y, dx);
					}
				}
				else {  /* start blending out */
					UI_ThemeColorBlend(TH_HIGH_GRAD, TH_GRID, dx / (GRID_MIN_PX_D * 6.0));
					drawgrid_draw(ar, wx, wy, x, y, dx);

					UI_ThemeColor(TH_GRID);
					drawgrid_draw(ar, wx, wy, x, y, sublines * dx);
				}
			}
			else {  /* start blending out (GRID_MIN_PX < dx < (GRID_MIN_PX * 10)) */
				UI_ThemeColorBlend(TH_HIGH_GRAD, TH_GRID, dx / (GRID_MIN_PX_D * 6.0));
				drawgrid_draw(ar, wx, wy, x, y, dx);

				UI_ThemeColor(TH_GRID);
				drawgrid_draw(ar, wx, wy, x, y, sublines * dx);
			}
		}
		else {
			if (dx > (GRID_MIN_PX_D * 10.0)) {  /* start blending in */
				rv3d->gridview /= sublines_fl;
				dx /= sublines;
				if (dx > (GRID_MIN_PX_D * 10.0)) {  /* start blending in */
					rv3d->gridview /= sublines_fl;
					dx /= sublines;
					if (dx > (GRID_MIN_PX_D * 10.0)) {
						UI_ThemeColor(TH_GRID);
						drawgrid_draw(ar, wx, wy, x, y, dx);
					}
					else {
						UI_ThemeColorBlend(TH_HIGH_GRAD, TH_GRID, dx / (GRID_MIN_PX_D * 6.0));
						drawgrid_draw(ar, wx, wy, x, y, dx);
						UI_ThemeColor(TH_GRID);
						drawgrid_draw(ar, wx, wy, x, y, dx * sublines);
					}
				}
				else {
					UI_ThemeColorBlend(TH_HIGH_GRAD, TH_GRID, dx / (GRID_MIN_PX_D * 6.0));
					drawgrid_draw(ar, wx, wy, x, y, dx);
					UI_ThemeColor(TH_GRID);
					drawgrid_draw(ar, wx, wy, x, y, dx * sublines);
				}
			}
			else {
				UI_ThemeColorBlend(TH_HIGH_GRAD, TH_GRID, dx / (GRID_MIN_PX_D * 6.0));
				drawgrid_draw(ar, wx, wy, x, y, dx);
				UI_ThemeColor(TH_GRID);
				drawgrid_draw(ar, wx, wy, x, y, dx * sublines);
			}
		}
	}


	x += (wx);
	y += (wy);
	UI_GetThemeColor3ubv(TH_GRID, col);

	setlinestyle(0);

	/* center cross */
	/* horizontal line */
	if (ELEM(rv3d->view, RV3D_VIEW_RIGHT, RV3D_VIEW_LEFT))
		UI_make_axis_color(col, col2, 'Y');
	else UI_make_axis_color(col, col2, 'X');
	glColor3ubv(col2);

	fdrawline(0.0,  y,  (float)ar->winx,  y);

	/* vertical line */
	if (ELEM(rv3d->view, RV3D_VIEW_TOP, RV3D_VIEW_BOTTOM))
		UI_make_axis_color(col, col2, 'Y');
	else UI_make_axis_color(col, col2, 'Z');
	glColor3ubv(col2);

	fdrawline(x, 0.0, x, (float)ar->winy);

	glDepthMask(GL_TRUE);  /* enable write in zbuffer */
}
#undef GRID_MIN_PX

/** could move this elsewhere, but tied into #ED_view3d_grid_scale */
float ED_scene_grid_scale(Scene *scene, const char **grid_unit)
{
	/* apply units */
	if (scene->unit.system) {
		const void *usys;
		int len;

		bUnit_GetSystem(scene->unit.system, B_UNIT_LENGTH, &usys, &len);

		if (usys) {
			int i = bUnit_GetBaseUnit(usys);
			if (grid_unit)
				*grid_unit = bUnit_GetNameDisplay(usys, i);
			return (float)bUnit_GetScaler(usys, i) / scene->unit.scale_length;
		}
	}

	return 1.0f;
}

float ED_view3d_grid_scale(Scene *scene, View3D *v3d, const char **grid_unit)
{
	return v3d->grid * ED_scene_grid_scale(scene, grid_unit);
}

/* Infinite floor in the style of Blender 2.8+: a camera-centered plane on Z=0 whose
 * lines are drawn per pixel with anti-aliasing, subdivision levels that blend
 * with the zoom, a distance fade and the X/Y axes in color. */
static const char *floor_vert =
	"out vec3 v_pos;\n"
	"void main() {\n"
	"	v_pos = gl_Vertex.xyz;\n"
	"	gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n"
	"}\n";

static const char *floor_frag =
	"in vec3 v_pos;\n"
	"uniform mat4 u_persinv;\n"
	"uniform vec4 u_viewport;\n"
	"uniform vec3 u_camera;\n"
	"uniform float u_scale;\n"
	"uniform float u_subdiv;\n"
	"uniform float u_fadeDist;\n"
	"uniform float u_showFloor;\n"
	"uniform vec4 u_colGrid;\n"
	"uniform vec4 u_colEmph;\n"
	"uniform vec4 u_colX;\n"
	"uniform vec4 u_colY;\n"
	"float grid_line(vec2 p, vec2 fw, float size) {\n"
	"	vec2 q = p / size;\n"
	"	vec2 d = abs(fract(q - 0.5) - 0.5) / max(fw / size, vec2(1e-8));\n"
	"	return 1.0 - clamp(min(d.x, d.y) - 0.25, 0.0, 1.0);\n"
	"}\n"
	"float axis_line(float c, float fw) {\n"
	"	return 1.0 - clamp(abs(c) / max(fw, 1e-8) - 0.5, 0.0, 1.0);\n"
	"}\n"
	"void main() {\n"
	/* Rebuild the point on Z=0 from the pixel's ray instead of using the interpolated
	 * v_pos: across the huge quad that interpolation loses precision and the lines
	 * come out broken at some angles. */
	"	vec2 ndc = (gl_FragCoord.xy - u_viewport.xy) / u_viewport.zw * 2.0 - 1.0;\n"
	"	vec4 ra = u_persinv * vec4(ndc, -1.0, 1.0);\n"
	"	vec4 rb = u_persinv * vec4(ndc, 1.0, 1.0);\n"
	"	vec3 pa = ra.xyz / ra.w;\n"
	"	vec3 pb = rb.xyz / rb.w;\n"
	"	float dz = pb.z - pa.z;\n"
	"	vec3 wp = (abs(dz) > 1e-12) ? mix(pa, pb, -pa.z / dz) : v_pos;\n"
	"	vec2 p = wp.xy;\n"
	"	vec2 fw = fwidth(p);\n"
	"	vec3 view = vec3(p, 0.0) - u_camera;\n"
	"	float dist = length(view);\n"
	"	float fade = 1.0 - smoothstep(0.0, u_fadeDist, dist - u_fadeDist * 0.25);\n"
	"	fade *= smoothstep(0.0, 0.2, abs(view.z) / max(dist, 1e-8));\n"
	/* Level whose cells are at least ~10 px wide, with the fraction used to fade it in. */
	"	float px = max(fw.x, fw.y) * 10.0;\n"
	"	float lod = max(log(px / u_scale) / log(u_subdiv), 0.0);\n"
	"	float level = floor(lod);\n"
	"	float blend = fract(lod);\n"
	"	float s0 = u_scale * pow(u_subdiv, level);\n"
	"	float s1 = s0 * u_subdiv;\n"
	"	float s2 = s1 * u_subdiv;\n"
	"	vec4 col = vec4(0.0);\n"
	"	if (u_showFloor > 0.5) {\n"
	"		float g0 = grid_line(p, fw, s0) * (1.0 - blend);\n"
	"		float g1 = grid_line(p, fw, s1);\n"
	"		float g2 = grid_line(p, fw, s2);\n"
	"		col = vec4(u_colGrid.rgb, max(g0, g1) * u_colGrid.a);\n"
	"		col = mix(col, u_colEmph, g2);\n"
	"	}\n"
	"	float ax = axis_line(p.y, fw.y) * u_colX.a;\n"
	"	float ay = axis_line(p.x, fw.x) * u_colY.a;\n"
	"	col = mix(col, vec4(u_colX.rgb, 1.0), ax);\n"
	"	col = mix(col, vec4(u_colY.rgb, 1.0), ay);\n"
	"	col.a *= fade;\n"
	"	if (col.a < 0.002) discard;\n"
	"	gl_FragColor = col;\n"
	/* Depth from the rebuilt point, nudged toward the eye: the interpolated depth of the
	 * huge quad is too imprecise and z-fights or cuts through planes at Z=0. */
	"	vec4 dc = gl_ModelViewProjectionMatrix * vec4(mix(wp, pa, 1e-4), 1.0);\n"
	"	gl_FragDepth = clamp((dc.z / dc.w) * 0.5 + 0.5, 0.0, 1.0);\n"
	"}\n";

static GPUShader *floor_shader = NULL;
static bool floor_shader_failed = false;

void ED_view3d_shaders_free(void)
{
	if (floor_shader) {
		GPU_shader_free(floor_shader);
		floor_shader = NULL;
	}
	floor_shader_failed = false;
	view3d_rain_shaders_free();
	view3d_gpu_particles_free();
	view3d_reflections_free();
	view3d_probe_volumes_free();
}

/* Returns false when the shader is unavailable, so the caller falls back to the line grid. */
static bool drawfloor_shader(RegionView3D *rv3d, View3D *v3d, float grid_scale,
                             const unsigned char col_grid[3], const unsigned char col_emph[3])
{
	const bool show_floor = (v3d->gridflag & V3D_SHOW_FLOOR) != 0;
	const bool show_x = (v3d->gridflag & V3D_SHOW_X) != 0;
	const bool show_y = (v3d->gridflag & V3D_SHOW_Y) != 0;

	if (!floor_shader && !floor_shader_failed) {
		floor_shader = GPU_shader_create(floor_vert, floor_frag, NULL, NULL, NULL, 0, 0, 0);
		floor_shader_failed = (floor_shader == NULL);
	}
	if (!floor_shader) {
		return false;
	}
	if (!show_floor && !show_x && !show_y) {
		return true;
	}

	const float *cam = rv3d->viewinv[3];
	/* Half of the clip range, like the fade distance of the Blender 2.8 grid. */
	const float extent = max_ff(v3d->far, 1.0f);
	const float fade_dist = rv3d->is_persp ? extent * 0.5f : extent;
	float col[4], colx[4], coly[4], cole[4];
	unsigned char tcol[3];

	rgb_uchar_to_float(col, col_grid);
	col[3] = 0.5f;
	rgb_uchar_to_float(cole, col_emph);
	cole[3] = 0.8f;
	UI_make_axis_color(col_grid, tcol, 'X');
	rgb_uchar_to_float(colx, tcol);
	colx[3] = show_x ? 1.0f : 0.0f;
	UI_make_axis_color(col_grid, tcol, 'Y');
	rgb_uchar_to_float(coly, tcol);
	coly[3] = show_y ? 1.0f : 0.0f;

	GPU_shader_bind(floor_shader);
	{
		int vp[4];
		float viewport[4];
		glGetIntegerv(GL_VIEWPORT, vp);
		viewport[0] = (float)vp[0];
		viewport[1] = (float)vp[1];
		viewport[2] = (float)max_ii(vp[2], 1);
		viewport[3] = (float)max_ii(vp[3], 1);
		GPU_shader_uniform_vector(floor_shader, GPU_shader_get_uniform(floor_shader, "u_persinv"), 16, 1,
		                          (float *)rv3d->persinv);
		GPU_shader_uniform_vector(floor_shader, GPU_shader_get_uniform(floor_shader, "u_viewport"), 4, 1, viewport);
	}
	GPU_shader_uniform_vector(floor_shader, GPU_shader_get_uniform(floor_shader, "u_camera"), 3, 1, cam);
	GPU_shader_uniform_float(floor_shader, GPU_shader_get_uniform(floor_shader, "u_scale"), grid_scale);
	GPU_shader_uniform_float(floor_shader, GPU_shader_get_uniform(floor_shader, "u_subdiv"),
	                         (float)max_ii(v3d->gridsubdiv, 2));
	GPU_shader_uniform_float(floor_shader, GPU_shader_get_uniform(floor_shader, "u_fadeDist"), fade_dist);
	GPU_shader_uniform_float(floor_shader, GPU_shader_get_uniform(floor_shader, "u_showFloor"),
	                         show_floor ? 1.0f : 0.0f);
	GPU_shader_uniform_vector(floor_shader, GPU_shader_get_uniform(floor_shader, "u_colGrid"), 4, 1, col);
	GPU_shader_uniform_vector(floor_shader, GPU_shader_get_uniform(floor_shader, "u_colEmph"), 4, 1, cole);
	GPU_shader_uniform_vector(floor_shader, GPU_shader_get_uniform(floor_shader, "u_colX"), 4, 1, colx);
	GPU_shader_uniform_vector(floor_shader, GPU_shader_get_uniform(floor_shader, "u_colY"), 4, 1, coly);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);

	glBegin(GL_QUADS);
	glVertex3f(cam[0] - extent, cam[1] - extent, 0.0f);
	glVertex3f(cam[0] + extent, cam[1] - extent, 0.0f);
	glVertex3f(cam[0] + extent, cam[1] + extent, 0.0f);
	glVertex3f(cam[0] - extent, cam[1] + extent, 0.0f);
	glEnd();

	GPU_shader_unbind();
	glDisable(GL_BLEND);
	return true;
}

static void drawfloor(Scene *scene, RegionView3D *rv3d, View3D *v3d, const char **grid_unit, bool write_depth)
{
	float grid, grid_scale;
	unsigned char col_grid[3];
	const int gridlines = v3d->gridlines / 2;

	if (v3d->gridlines < 3) return;

	/* use 'grid_scale' instead of 'v3d->grid' from now on */
	grid_scale = ED_view3d_grid_scale(scene, v3d, grid_unit);
	grid = gridlines * grid_scale;

	if (!write_depth)
		glDepthMask(GL_FALSE);

	UI_GetThemeColor3ubv(TH_GRID, col_grid);

	glLineWidth(1.0f);

	int axis_flags = V3D_SHOW_X | V3D_SHOW_Y | V3D_SHOW_Z;
	bool use_shader;
	{
		unsigned char col_bg[3], col_emph[3];
		UI_GetThemeColor3ubv(TH_BACK, col_bg);
		UI_GetColorPtrShade3ubv(col_grid, col_emph,
		                        (((col_grid[0] + col_grid[1] + col_grid[2]) + 30) >
		                         (col_bg[0] + col_bg[1] + col_bg[2])) ? 20 : -10);
		use_shader = drawfloor_shader(rv3d, v3d, grid_scale, col_grid, col_emph);
		if (use_shader) {
			/* The shader draws the floor and the X/Y axes; only Z stays a line. */
			axis_flags = V3D_SHOW_Z;
		}
	}

	/* draw the Y axis and/or grid lines */
	if (!use_shader && (v3d->gridflag & V3D_SHOW_FLOOR)) {
		const int sublines = v3d->gridsubdiv;
		float vert[4][3] = {{0.0f}};
		unsigned char col_bg[3];
		unsigned char col_grid_emphasise[3], col_grid_light[3];
		int a;
		int prev_emphasise = -1;

		UI_GetThemeColor3ubv(TH_BACK, col_bg);

		/* emphasise division lines lighter instead of darker, if background is darker than grid */
		UI_GetColorPtrShade3ubv(col_grid, col_grid_light, 10);
		UI_GetColorPtrShade3ubv(col_grid, col_grid_emphasise,
		                        (((col_grid[0] + col_grid[1] + col_grid[2]) + 30) >
		                         (col_bg[0] + col_bg[1] + col_bg[2])) ? 20 : -10);

		/* set fixed axis */
		vert[0][0] = vert[2][1] = grid;
		vert[1][0] = vert[3][1] = -grid;

		glEnableClientState(GL_VERTEX_ARRAY);
		glVertexPointer(3, GL_FLOAT, 0, vert);

		for (a = -gridlines; a <= gridlines; a++) {
			const float line = a * grid_scale;
			const int is_emphasise = (a % sublines) == 0;

			if (is_emphasise != prev_emphasise) {
				glColor3ubv(is_emphasise ? col_grid_emphasise : col_grid_light);
				prev_emphasise = is_emphasise;
			}

			/* set variable axis */
			vert[0][1] = vert[1][1] = vert[2][0] = vert[3][0] = line;

			glDrawArrays(GL_LINES, 0, 4);
		}

		glDisableClientState(GL_VERTEX_ARRAY);
	}

	/* draw the Z axis line */
	/* check for the 'show Z axis' preference */
	if (v3d->gridflag & axis_flags) {
		/* thin anti-aliased axis line, matching the shader-drawn X/Y axes */
		const bool had_blend = glIsEnabled(GL_BLEND);
		glEnable(GL_LINE_SMOOTH);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glLineWidth(1.5f * U.pixelsize);
		glBegin(GL_LINES);
		int axis;
		for (axis = 0; axis < 3; axis++) {
			if (v3d->gridflag & axis_flags & (V3D_SHOW_X << axis)) {
				float vert[3];
				unsigned char tcol[3];

				UI_make_axis_color(col_grid, tcol, 'X' + axis);
				glColor3ubv(tcol);

				zero_v3(vert);
				vert[axis] = grid;
				glVertex3fv(vert);
				vert[axis] = -grid;
				glVertex3fv(vert);
			}
		}
		glEnd();
		if (!had_blend) glDisable(GL_BLEND);
		glDisable(GL_LINE_SMOOTH);
	}

	glLineWidth(1.0f);
	glDepthMask(GL_TRUE);
}


static void drawcursor(Scene *scene, ARegion *ar, View3D *v3d)
{
	int co[2];

	/* we don't want the clipping for cursor */
	if (ED_view3d_project_int_global(ar, ED_view3d_cursor3d_get(scene, v3d), co, V3D_PROJ_TEST_NOP) == V3D_PROJ_RET_OK) {
		const float f5 = 0.25f * U.widget_unit;
		const float f10 = 0.5f * U.widget_unit;
		const float f20 = U.widget_unit;

		/* Blender 5 style: ring of solid red/white dashes over a faint dark halo,
		 * and a crosshair with a gap in the middle, all anti-aliased. */
		const int segments = 64;
		const int dashes = 8;
		const float cross[8][2] = {
			{co[0] - f20, co[1]}, {co[0] - f5, co[1]}, {co[0] + f5, co[1]}, {co[0] + f20, co[1]},
			{co[0], co[1] - f20}, {co[0], co[1] - f5}, {co[0], co[1] + f5}, {co[0], co[1] + f20},
		};

		glEnable(GL_LINE_SMOOTH);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glShadeModel(GL_FLAT);

		/* halo, so the cursor reads on light and dark backgrounds */
		glLineWidth(3.0f * U.pixelsize);
		glColor4ub(0, 0, 0, 70);
		glBegin(GL_LINE_LOOP);
		for (int i = 0; i < segments; i++) {
			const float angle = 2.0f * (float)M_PI * ((float)i / (float)segments);
			glVertex2f(co[0] + f10 * cosf(angle), co[1] + f10 * sinf(angle));
		}
		glEnd();
		glBegin(GL_LINES);
		for (int i = 0; i < 8; i++) {
			glVertex2fv(cross[i]);
		}
		glEnd();

		/* dashed ring: each dash is its own strip so colors don't bleed */
		glLineWidth(1.5f * U.pixelsize);
		for (int d = 0; d < dashes; d++) {
			const int per_dash = segments / dashes;
			if (d % 2 == 0)
				glColor4ub(255, 40, 40, 255);
			else
				glColor4ub(255, 255, 255, 255);
			glBegin(GL_LINE_STRIP);
			for (int i = 0; i <= per_dash; i++) {
				const float angle = 2.0f * (float)M_PI * ((float)(d * per_dash + i) / (float)segments);
				glVertex2f(co[0] + f10 * cosf(angle), co[1] + f10 * sinf(angle));
			}
			glEnd();
		}

		glLineWidth(U.pixelsize);
		UI_ThemeColor(TH_VIEW_OVERLAY);
		glBegin(GL_LINES);
		for (int i = 0; i < 8; i++) {
			glVertex2fv(cross[i]);
		}
		glEnd();

		glLineWidth(1.0f);
		glDisable(GL_BLEND);
		glDisable(GL_LINE_SMOOTH);
		glShadeModel(GL_SMOOTH);
	}
}

static void view_axis_disc(float x, float y, float radius, const uchar col[4], bool outline)
{
	const int segments = 32;

	glColor4ubv(col);
	glBegin(GL_TRIANGLE_FAN);
	glVertex2f(x, y);
	for (int i = 0; i <= segments; i++) {
		const float ang = 2.0f * (float)M_PI * (float)i / (float)segments;
		glVertex2f(x + cosf(ang) * radius, y + sinf(ang) * radius);
	}
	glEnd();

	/* anti-aliased rim: smooths the polygon edge (and draws the ring of negative axes) */
	if (!outline) {
		glColor4ub(col[0], col[1], col[2], 255);
	}
	glBegin(GL_LINE_LOOP);
	for (int i = 0; i < segments; i++) {
		const float ang = 2.0f * (float)M_PI * (float)i / (float)segments;
		glVertex2f(x + cosf(ang) * radius, y + sinf(ang) * radius);
	}
	glEnd();
}

/* Draw the compact navigation gizmo used by the newer Range editor, styled after Blender 5:
 * a colored disc with its letter on each positive axis end, a faded ring on each negative end,
 * and lines from the center to the positive discs, all sorted back to front.
 *
 * It deliberately stays in the legacy OpenGL overlay path: this editor still
 * uses the Blender 2.79 drawing API, so importing a modern Blender gizmo would
 * pull in an incompatible GPU/UI subsystem. */
static void draw_view_axis(RegionView3D *rv3d, rcti *rect)
{
	/* Proportions of Blender 5's navigation gizmo: 80px wide, axis discs of 0.2 radius placed
	 * at 0.8 of the radius, 2px lines that end at the disc edge. */
	/* Size 25 (default) keeps the 80px gizmo. */
	const float radius = 40.0f * ((float)U.rvisize / 25.0f) * U.pixelsize;
	const float disc_radius = radius * 0.20f;
	const float axis_length = radius - disc_radius;
	const float startx = rect->xmax - (radius + 0.5f * UI_UNIT_X);
	const float starty = rect->ymax - (radius + 0.5f * UI_UNIT_Y);
	/* Blender 5 default theme axis colors */
	const uchar axis_col[3][3] = {
		{255, 51, 82}, {139, 220, 0}, {40, 144, 255}
	};
	const uiStyle *style = UI_style_get();
	const int fontid = style->widget.uifont_id;
	float axis_vec[3][3];
	/* the six ends: index = axis * 2 + (negative ? 1 : 0) */
	int order[6] = {0, 1, 2, 3, 4, 5};
	float depth[6];

	for (int i = 0; i < 3; i++) {
		zero_v3(axis_vec[i]);
		axis_vec[i][i] = 1.0f;
		mul_qt_v3(rv3d->viewquat, axis_vec[i]);
		depth[i * 2] = axis_vec[i][2];
		depth[i * 2 + 1] = -axis_vec[i][2];
	}

	/* back to front (lowest view-space z first) */
	for (int i = 1; i < 6; i++) {
		for (int j = i; j > 0 && depth[order[j]] < depth[order[j - 1]]; j--) {
			SWAP(int, order[j], order[j - 1]);
		}
	}

	BLF_size(fontid, 12 * U.pixelsize, 72);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_LINE_SMOOTH);

	for (int n = 0; n < 6; n++) {
		const int end = order[n];
		const int axis = end / 2;
		const bool negative = (end & 1) != 0;
		const float sign = negative ? -1.0f : 1.0f;
		const float dx = axis_vec[axis][0] * sign;
		const float dy = axis_vec[axis][1] * sign;
		const float x = startx + dx * axis_length;
		const float y = starty + dy * axis_length;
		/* ends pointing away from the viewer are slightly dimmer */
		const float fade = 0.80f + 0.20f * (depth[end] * 0.5f + 0.5f);
		uchar col[4] = {
			(uchar)(axis_col[axis][0] * fade),
			(uchar)(axis_col[axis][1] * fade),
			(uchar)(axis_col[axis][2] * fade),
			255
		};

		if (negative) {
			/* translucent fill with a solid colored rim */
			uchar fill[4] = {col[0], col[1], col[2], 64};
			glLineWidth(1.5f * U.pixelsize);
			view_axis_disc(x, y, disc_radius - 0.75f * U.pixelsize, fill, false);
		}
		else {
			const char axis_text[2] = {'X' + axis, '\0'};
			const float line_len = max_ff(0.0f, axis_length - disc_radius);
			const float tx = x - BLF_width(fontid, axis_text, 1) * 0.5f;
			const float ty = y - BLF_height(fontid, axis_text, 1) * 0.5f;

			if (line_len > 0.5f) {
				glLineWidth(2.0f * U.pixelsize);
				glColor4ubv(col);
				glBegin(GL_LINES);
				glVertex2f(startx, starty);
				glVertex2f(startx + dx * line_len, starty + dy * line_len);
				glEnd();
			}

			glLineWidth(1.0f);
			view_axis_disc(x, y, disc_radius, col, true);

			/* dark letter, drawn twice with a sub-pixel offset to read as bold */
			glColor4ub(0, 0, 0, 230);
			BLF_position(fontid, tx, ty, 0.0f);
			BLF_draw(fontid, axis_text, 1);
			BLF_position(fontid, tx + 0.6f * U.pixelsize, ty, 0.0f);
			BLF_draw(fontid, axis_text, 1);
			glEnable(GL_BLEND); /* BLF changes the OpenGL blend state. */
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		}
	}

	glDisable(GL_LINE_SMOOTH);
	glLineWidth(1.0f);
	glDisable(GL_BLEND);
}

#ifdef WITH_INPUT_NDOF
/* draw center and axis of rotation for ongoing 3D mouse navigation */
static void draw_rotation_guide(RegionView3D *rv3d)
{
	float o[3];    /* center of rotation */
	float end[3];  /* endpoints for drawing */

	float color[4] = {0.0f, 0.4235f, 1.0f, 1.0f};  /* bright blue so it matches device LEDs */

	negate_v3_v3(o, rv3d->ofs);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glPointSize(5);
	glEnable(GL_POINT_SMOOTH);
	glDepthMask(0);  /* don't overwrite zbuf */

	if (rv3d->rot_angle != 0.0f) {
		/* -- draw rotation axis -- */
		float scaled_axis[3];
		const float scale = rv3d->dist;
		mul_v3_v3fl(scaled_axis, rv3d->rot_axis, scale);


		glBegin(GL_LINE_STRIP);
		color[3] = 0.0f;  /* more transparent toward the ends */
		glColor4fv(color);
		add_v3_v3v3(end, o, scaled_axis);
		glVertex3fv(end);

#if 0
		color[3] = 0.2f + fabsf(rv3d->rot_angle);  /* modulate opacity with angle */
		/* ^^ neat idea, but angle is frame-rate dependent, so it's usually close to 0.2 */
#endif

		color[3] = 0.5f;  /* more opaque toward the center */
		glColor4fv(color);
		glVertex3fv(o);

		color[3] = 0.0f;
		glColor4fv(color);
		sub_v3_v3v3(end, o, scaled_axis);
		glVertex3fv(end);
		glEnd();

		/* -- draw ring around rotation center -- */
		{
#define     ROT_AXIS_DETAIL 13

			const float s = 0.05f * scale;
			const float step = 2.0f * (float)(M_PI / ROT_AXIS_DETAIL);
			float angle;
			int i;

			float q[4];  /* rotate ring so it's perpendicular to axis */
			const int upright = fabsf(rv3d->rot_axis[2]) >= 0.95f;
			if (!upright) {
				const float up[3] = {0.0f, 0.0f, 1.0f};
				float vis_angle, vis_axis[3];

				cross_v3_v3v3(vis_axis, up, rv3d->rot_axis);
				vis_angle = acosf(dot_v3v3(up, rv3d->rot_axis));
				axis_angle_to_quat(q, vis_axis, vis_angle);
			}

			color[3] = 0.25f;  /* somewhat faint */
			glColor4fv(color);
			glBegin(GL_LINE_LOOP);
			for (i = 0, angle = 0.0f; i < ROT_AXIS_DETAIL; ++i, angle += step) {
				float p[3] = {s * cosf(angle), s * sinf(angle), 0.0f};

				if (!upright) {
					mul_qt_v3(q, p);
				}

				add_v3_v3(p, o);
				glVertex3fv(p);
			}
			glEnd();

#undef      ROT_AXIS_DETAIL
		}

		color[3] = 1.0f;  /* solid dot */
	}
	else
		color[3] = 0.5f;  /* see-through dot */

	/* -- draw rotation center -- */
	glColor4fv(color);
	glBegin(GL_POINTS);
	glVertex3fv(o);
	glEnd();

#if 0
	/* find screen coordinates for rotation center, then draw pretty icon */
	mul_m4_v3(rv3d->persinv, rot_center);
	UI_icon_draw(rot_center[0], rot_center[1], ICON_NDOF_TURN);
	/* ^^ just playing around, does not work */
#endif

	glDisable(GL_BLEND);
	glDisable(GL_POINT_SMOOTH);
	glDepthMask(1);
}
#endif /* WITH_INPUT_NDOF */

static void draw_view_icon(RegionView3D *rv3d, rcti *rect)
{
	BIFIconID icon;

	if (ELEM(rv3d->view, RV3D_VIEW_TOP, RV3D_VIEW_BOTTOM))
		icon = ICON_AXIS_TOP;
	else if (ELEM(rv3d->view, RV3D_VIEW_FRONT, RV3D_VIEW_BACK))
		icon = ICON_AXIS_FRONT;
	else if (ELEM(rv3d->view, RV3D_VIEW_RIGHT, RV3D_VIEW_LEFT))
		icon = ICON_AXIS_SIDE;
	else return;

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA,  GL_ONE_MINUS_SRC_ALPHA);

	UI_icon_draw(5.0 + rect->xmin, 5.0 + rect->ymin, icon);

	glDisable(GL_BLEND);
}

static const char *view3d_get_name(View3D *v3d, RegionView3D *rv3d)
{
	const char *name = NULL;

	switch (rv3d->view) {
		case RV3D_VIEW_FRONT:
			if (rv3d->persp == RV3D_ORTHO) name = IFACE_("Front Ortho");
			else name = IFACE_("Front Persp");
			break;
		case RV3D_VIEW_BACK:
			if (rv3d->persp == RV3D_ORTHO) name = IFACE_("Back Ortho");
			else name = IFACE_("Back Persp");
			break;
		case RV3D_VIEW_TOP:
			if (rv3d->persp == RV3D_ORTHO) name = IFACE_("Top Ortho");
			else name = IFACE_("Top Persp");
			break;
		case RV3D_VIEW_BOTTOM:
			if (rv3d->persp == RV3D_ORTHO) name = IFACE_("Bottom Ortho");
			else name = IFACE_("Bottom Persp");
			break;
		case RV3D_VIEW_RIGHT:
			if (rv3d->persp == RV3D_ORTHO) name = IFACE_("Right Ortho");
			else name = IFACE_("Right Persp");
			break;
		case RV3D_VIEW_LEFT:
			if (rv3d->persp == RV3D_ORTHO) name = IFACE_("Left Ortho");
			else name = IFACE_("Left Persp");
			break;

		default:
			if (rv3d->persp == RV3D_CAMOB) {
				if ((v3d->camera) && (v3d->camera->type == OB_CAMERA)) {
					Camera *cam;
					cam = v3d->camera->data;
					if (cam->type == CAM_PERSP) {
						name = IFACE_("Camera Persp");
					}
					else if (cam->type == CAM_ORTHO) {
						name = IFACE_("Camera Ortho");
					}
					else {
						BLI_assert(cam->type == CAM_PANO);
						name = IFACE_("Camera Pano");
					}
				}
				else {
					name = IFACE_("Object as Camera");
				}
			}
			else {
				name = (rv3d->persp == RV3D_ORTHO) ? IFACE_("User Ortho") : IFACE_("User Persp");
			}
			break;
	}

	return name;
}

/* Blender 5 style: overlay text gets a soft dark shadow so it reads over any scene */
static void view3d_overlay_text_shadow(bool enable)
{
	if (enable) {
		BLF_enable_default(BLF_SHADOW);
		BLF_shadow_default(3, (const float[4]){0.0f, 0.0f, 0.0f, 0.6f}, 1, -1);
	}
	else {
		BLF_disable_default(BLF_SHADOW);
	}
}

static void draw_viewport_name(ARegion *ar, View3D *v3d, rcti *rect)
{
	RegionView3D *rv3d = ar->regiondata;
	const char *name = view3d_get_name(v3d, rv3d);
	/* increase size for unicode languages (Chinese in utf-8...) */
#ifdef WITH_INTERNATIONAL
	char tmpstr[96];
#else
	char tmpstr[32];
#endif

	if (v3d->localvd) {
		BLI_snprintf(tmpstr, sizeof(tmpstr), IFACE_("%s (Local)"), name);
		name = tmpstr;
	}

	UI_ThemeColor(TH_TEXT_HI);
	view3d_overlay_text_shadow(true);
#ifdef WITH_INTERNATIONAL
	BLF_draw_default(U.widget_unit + rect->xmin,  rect->ymax - U.widget_unit, 0.0f, name, sizeof(tmpstr));
#else
	BLF_draw_default_ascii(U.widget_unit + rect->xmin,  rect->ymax - U.widget_unit, 0.0f, name, sizeof(tmpstr));
#endif
	view3d_overlay_text_shadow(false);
}

/* Overlay de estatísticas (Blender 5): o mesmo texto da barra de info, um item por
 * linha, abaixo do nome da vista. Pula o prefixo "RanGE <versão>". */
static void draw_viewport_stats(Scene *scene, const rcti *rect, int first_line)
{
	const char *info = ED_info_stats_string(scene);
	const char *p = strstr(info, " | ");
	char line[128];
	int y = rect->ymax - first_line * U.widget_unit;

	p = p ? p + 3 : info;
	UI_ThemeColor(TH_TEXT_HI);
	view3d_overlay_text_shadow(true);
	while (*p) {
		const char *sep = strstr(p, " | ");
		size_t len = sep ? (size_t)(sep - p) : strlen(p);
		BLI_strncpy(line, p, MIN2(len + 1, sizeof(line)));
		BLF_draw_default(rect->xmin + U.widget_unit, y, 0.0f, line, sizeof(line));
		y -= (int)(0.9f * U.widget_unit);
		if (!sep) {
			break;
		}
		p = sep + 3;
	}
	view3d_overlay_text_shadow(false);
}

/* draw info beside axes in bottom left-corner:
 * framenum, object name, bone name (if available), marker name (if available)
 */

static void draw_selected_name(Scene *scene, Object *ob, const rcti *rect)
{
	const int cfra = CFRA;
	const char *msg_pin = " (Pinned)";
	const char *msg_sep = " : ";

	char info[300];
	const char *markern;
	char *s = info;
	short offset = 1.5f * UI_UNIT_X + rect->xmin;

	s += sprintf(s, "(%d)", cfra);

	/*
	 * info can contain:
	 * - a frame (7 + 2)
	 * - 3 object names (MAX_NAME)
	 * - 2 BREAD_CRUMB_SEPARATORs (6)
	 * - a SHAPE_KEY_PINNED marker and a trailing '\0' (9+1) - translated, so give some room!
	 * - a marker name (MAX_NAME + 3)
	 */

	/* get name of marker on current frame (if available) */
	markern = BKE_scene_find_marker_name(scene, cfra);

	/* check if there is an object */
	if (ob) {
		*s++ = ' ';
		s += BLI_strcpy_rlen(s, ob->id.name + 2);

		/* name(s) to display depends on type of object */
		if (ob->type == OB_ARMATURE) {
			bArmature *arm = ob->data;

			/* show name of active bone too (if possible) */
			if (arm->edbo) {
				if (arm->act_edbone) {
					s += BLI_strcpy_rlen(s, msg_sep);
					s += BLI_strcpy_rlen(s, arm->act_edbone->name);
				}
			}
			else if (ob->mode & OB_MODE_POSE) {
				if (arm->act_bone) {

					if (arm->act_bone->layer & arm->layer) {
						s += BLI_strcpy_rlen(s, msg_sep);
						s += BLI_strcpy_rlen(s, arm->act_bone->name);
					}
				}
			}
		}
		else if (ELEM(ob->type, OB_MESH, OB_LATTICE, OB_CURVE)) {
			Key *key = NULL;
			KeyBlock *kb = NULL;

			/* try to display active bone and active shapekey too (if they exist) */

			if (ob->type == OB_MESH && ob->mode & OB_MODE_WEIGHT_PAINT) {
				Object *armobj = BKE_object_pose_armature_get(ob);
				if (armobj  && armobj->mode & OB_MODE_POSE) {
					bArmature *arm = armobj->data;
					if (arm->act_bone) {
						if (arm->act_bone->layer & arm->layer) {
							s += BLI_strcpy_rlen(s, msg_sep);
							s += BLI_strcpy_rlen(s, arm->act_bone->name);
						}
					}
				}
			}

			key = BKE_key_from_object(ob);
			if (key) {
				kb = BLI_findlink(&key->block, ob->shapenr - 1);
				if (kb) {
					s += BLI_strcpy_rlen(s, msg_sep);
					s += BLI_strcpy_rlen(s, kb->name);
					if (ob->shapeflag & OB_SHAPE_LOCK) {
						s += BLI_strcpy_rlen(s, IFACE_(msg_pin));
					}
				}
			}
		}

		/* color depends on whether there is a keyframe */
		if (id_frame_has_keyframe((ID *)ob, /* BKE_scene_frame_get(scene) */ (float)cfra, ANIMFILTER_KEYS_LOCAL))
			UI_ThemeColor(TH_TIME_KEYFRAME);
		else if (ED_gpencil_has_keyframe_v3d(scene, ob, cfra))
			UI_ThemeColor(TH_TIME_GP_KEYFRAME);
		else
			UI_ThemeColor(TH_TEXT_HI);
	}
	else {
		/* no object */
		if (ED_gpencil_has_keyframe_v3d(scene, NULL, cfra))
			UI_ThemeColor(TH_TIME_GP_KEYFRAME);
		else
			UI_ThemeColor(TH_TEXT_HI);
	}

	if (markern) {
		s += sprintf(s, " <%s>", markern);
	}

	if (U.uiflag & USER_SHOW_ROTVIEWICON)
		offset = (U.rvisize) + rect->xmin;

	view3d_overlay_text_shadow(true);
	BLF_draw_default(offset, 0.5f * U.widget_unit, 0.0f, info, sizeof(info));
	view3d_overlay_text_shadow(false);
}

static void view3d_camera_border(
        const Scene *scene, const ARegion *ar, const View3D *v3d, const RegionView3D *rv3d,
        rctf *r_viewborder, const bool no_shift, const bool no_zoom)
{
	CameraParams params;
	rctf rect_view, rect_camera;

	/* get viewport viewplane */
	BKE_camera_params_init(&params);
	BKE_camera_params_from_view3d(&params, v3d, rv3d);
	if (no_zoom)
		params.zoom = 1.0f;
	BKE_camera_params_compute_viewplane(&params, ar->winx, ar->winy, 1.0f, 1.0f);
	rect_view = params.viewplane;

	/* get camera viewplane */
	BKE_camera_params_init(&params);
	/* fallback for non camera objects */
	params.clipsta = v3d->near;
	params.clipend = v3d->far;
	BKE_camera_params_from_object(&params, v3d->camera);
	if (no_shift) {
		params.shiftx = 0.0f;
		params.shifty = 0.0f;
	}
	BKE_camera_params_compute_viewplane(&params, scene->r.xsch, scene->r.ysch, scene->r.xasp, scene->r.yasp);
	rect_camera = params.viewplane;

	/* get camera border within viewport */
	r_viewborder->xmin = ((rect_camera.xmin - rect_view.xmin) / BLI_rctf_size_x(&rect_view)) * ar->winx;
	r_viewborder->xmax = ((rect_camera.xmax - rect_view.xmin) / BLI_rctf_size_x(&rect_view)) * ar->winx;
	r_viewborder->ymin = ((rect_camera.ymin - rect_view.ymin) / BLI_rctf_size_y(&rect_view)) * ar->winy;
	r_viewborder->ymax = ((rect_camera.ymax - rect_view.ymin) / BLI_rctf_size_y(&rect_view)) * ar->winy;
}

void ED_view3d_calc_camera_border_size(
        const Scene *scene, const ARegion *ar, const View3D *v3d, const RegionView3D *rv3d,
        float r_size[2])
{
	rctf viewborder;

	view3d_camera_border(scene, ar, v3d, rv3d, &viewborder, true, true);
	r_size[0] = BLI_rctf_size_x(&viewborder);
	r_size[1] = BLI_rctf_size_y(&viewborder);
}

void ED_view3d_calc_camera_border(
        const Scene *scene, const ARegion *ar, const View3D *v3d, const RegionView3D *rv3d,
        rctf *r_viewborder, const bool no_shift)
{
	view3d_camera_border(scene, ar, v3d, rv3d, r_viewborder, no_shift, false);
}

static void drawviewborder_grid3(float x1, float x2, float y1, float y2, float fac)
{
	float x3, y3, x4, y4;

	x3 = x1 + fac * (x2 - x1);
	y3 = y1 + fac * (y2 - y1);
	x4 = x1 + (1.0f - fac) * (x2 - x1);
	y4 = y1 + (1.0f - fac) * (y2 - y1);

	glBegin(GL_LINES);
	glVertex2f(x1, y3);
	glVertex2f(x2, y3);

	glVertex2f(x1, y4);
	glVertex2f(x2, y4);

	glVertex2f(x3, y1);
	glVertex2f(x3, y2);

	glVertex2f(x4, y1);
	glVertex2f(x4, y2);
	glEnd();
}

/* harmonious triangle */
static void drawviewborder_triangle(float x1, float x2, float y1, float y2, const char golden, const char dir)
{
	float ofs;
	float w = x2 - x1;
	float h = y2 - y1;

	glBegin(GL_LINES);
	if (w > h) {
		if (golden) {
			ofs = w * (1.0f - (1.0f / 1.61803399f));
		}
		else {
			ofs = h * (h / w);
		}
		if (dir == 'B') SWAP(float, y1, y2);

		glVertex2f(x1, y1);
		glVertex2f(x2, y2);

		glVertex2f(x2, y1);
		glVertex2f(x1 + (w - ofs), y2);

		glVertex2f(x1, y2);
		glVertex2f(x1 + ofs, y1);
	}
	else {
		if (golden) {
			ofs = h * (1.0f - (1.0f / 1.61803399f));
		}
		else {
			ofs = w * (w / h);
		}
		if (dir == 'B') SWAP(float, x1, x2);

		glVertex2f(x1, y1);
		glVertex2f(x2, y2);

		glVertex2f(x2, y1);
		glVertex2f(x1, y1 + ofs);

		glVertex2f(x1, y2);
		glVertex2f(x2, y1 + (h - ofs));
	}
	glEnd();
}

static void drawviewborder(Scene *scene, ARegion *ar, View3D *v3d)
{
	float x1, x2, y1, y2;
	float x1i, x2i, y1i, y2i;

	rctf viewborder;
	Camera *ca = NULL;
	RegionView3D *rv3d = ar->regiondata;

	if (v3d->camera == NULL)
		return;
	if (v3d->camera->type == OB_CAMERA)
		ca = v3d->camera->data;

	ED_view3d_calc_camera_border(scene, ar, v3d, rv3d, &viewborder, false);
	/* the offsets */
	x1 = viewborder.xmin;
	y1 = viewborder.ymin;
	x2 = viewborder.xmax;
	y2 = viewborder.ymax;

	glLineWidth(1.0f);

	/* apply offsets so the real 3D camera shows through */

	/* note: quite un-scientific but without this bit extra
	 * 0.0001 on the lower left the 2D border sometimes
	 * obscures the 3D camera border */
	/* note: with VIEW3D_CAMERA_BORDER_HACK defined this error isn't noticeable
	 * but keep it here in case we need to remove the workaround */
	x1i = (int)(x1 - 1.0001f);
	y1i = (int)(y1 - 1.0001f);
	x2i = (int)(x2 + (1.0f - 0.0001f));
	y2i = (int)(y2 + (1.0f - 0.0001f));

	/* passepartout, specified in camera edit buttons */
	if (ca && (ca->flag & CAM_SHOWPASSEPARTOUT) && ca->passepartalpha > 0.000001f) {
		const float winx = (ar->winx + 1);
		const float winy = (ar->winy + 1);

		if (ca->passepartalpha == 1.0f) {
			glColor3f(0, 0, 0);
		}
		else {
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glEnable(GL_BLEND);
			glColor4f(0, 0, 0, ca->passepartalpha);
		}

		if (x1i > 0.0f)
			glRectf(0.0, winy, x1i, 0.0);
		if (x2i < winx)
			glRectf(x2i, winy, winx, 0.0);
		if (y2i < winy)
			glRectf(x1i, winy, x2i, y2i);
		if (y2i > 0.0f)
			glRectf(x1i, y1i, x2i, 0.0);

		glDisable(GL_BLEND);
	}

	setlinestyle(0);

	UI_ThemeColor(TH_BACK);

	fdrawbox(x1i, y1i, x2i, y2i);

#ifdef VIEW3D_CAMERA_BORDER_HACK
	if (view3d_camera_border_hack_test == true) {
		glColor3ubv(view3d_camera_border_hack_col);
		fdrawbox(x1i + 1, y1i + 1, x2i - 1, y2i - 1);
		view3d_camera_border_hack_test = false;
	}
#endif

	setlinestyle(3);

	/* outer line not to confuse with object selecton */
	if (v3d->flag2 & V3D_LOCK_CAMERA) {
		UI_ThemeColor(TH_REDALERT);
		fdrawbox(x1i - 1, y1i - 1, x2i + 1, y2i + 1);
	}

	UI_ThemeColor(TH_VIEW_OVERLAY);
	fdrawbox(x1i, y1i, x2i, y2i);

	/* border */
	if (scene->r.mode & R_BORDER) {
		float x3, y3, x4, y4;

		x3 = floorf(x1 + (scene->r.border.xmin * (x2 - x1))) - 1;
		y3 = floorf(y1 + (scene->r.border.ymin * (y2 - y1))) - 1;
		x4 = floorf(x1 + (scene->r.border.xmax * (x2 - x1))) + (U.pixelsize - 1);
		y4 = floorf(y1 + (scene->r.border.ymax * (y2 - y1))) + (U.pixelsize - 1);

		cpack(0x4040FF);
		sdrawbox(x3,  y3,  x4,  y4);
	}

	/* safety border */
	if (ca) {
		if (ca->dtx & CAM_DTX_CENTER) {
			float x3, y3;

			UI_ThemeColorBlendShade(TH_VIEW_OVERLAY, TH_BACK, 0.25, 0);

			x3 = x1 + 0.5f * (x2 - x1);
			y3 = y1 + 0.5f * (y2 - y1);

			glBegin(GL_LINES);
			glVertex2f(x1, y3);
			glVertex2f(x2, y3);

			glVertex2f(x3, y1);
			glVertex2f(x3, y2);
			glEnd();
		}

		if (ca->dtx & CAM_DTX_CENTER_DIAG) {
			UI_ThemeColorBlendShade(TH_VIEW_OVERLAY, TH_BACK, 0.25, 0);

			glBegin(GL_LINES);
			glVertex2f(x1, y1);
			glVertex2f(x2, y2);

			glVertex2f(x1, y2);
			glVertex2f(x2, y1);
			glEnd();
		}

		if (ca->dtx & CAM_DTX_THIRDS) {
			UI_ThemeColorBlendShade(TH_VIEW_OVERLAY, TH_BACK, 0.25, 0);
			drawviewborder_grid3(x1, x2, y1, y2, 1.0f / 3.0f);
		}

		if (ca->dtx & CAM_DTX_GOLDEN) {
			UI_ThemeColorBlendShade(TH_VIEW_OVERLAY, TH_BACK, 0.25, 0);
			drawviewborder_grid3(x1, x2, y1, y2, 1.0f - (1.0f / 1.61803399f));
		}

		if (ca->dtx & CAM_DTX_GOLDEN_TRI_A) {
			UI_ThemeColorBlendShade(TH_VIEW_OVERLAY, TH_BACK, 0.25, 0);
			drawviewborder_triangle(x1, x2, y1, y2, 0, 'A');
		}

		if (ca->dtx & CAM_DTX_GOLDEN_TRI_B) {
			UI_ThemeColorBlendShade(TH_VIEW_OVERLAY, TH_BACK, 0.25, 0);
			drawviewborder_triangle(x1, x2, y1, y2, 0, 'B');
		}

		if (ca->dtx & CAM_DTX_HARMONY_TRI_A) {
			UI_ThemeColorBlendShade(TH_VIEW_OVERLAY, TH_BACK, 0.25, 0);
			drawviewborder_triangle(x1, x2, y1, y2, 1, 'A');
		}

		if (ca->dtx & CAM_DTX_HARMONY_TRI_B) {
			UI_ThemeColorBlendShade(TH_VIEW_OVERLAY, TH_BACK, 0.25, 0);
			drawviewborder_triangle(x1, x2, y1, y2, 1, 'B');
		}

		if (ca->flag & CAM_SHOW_SAFE_MARGINS) {
			UI_draw_safe_areas(
			        x1, x2, y1, y2,
			        scene->safe_areas.title,
			        scene->safe_areas.action);

			if (ca->flag & CAM_SHOW_SAFE_CENTER) {
				UI_draw_safe_areas(
				        x1, x2, y1, y2,
				        scene->safe_areas.title_center,
				        scene->safe_areas.action_center);
			}
		}

		if (ca->flag & CAM_SHOWSENSOR) {
			/* determine sensor fit, and get sensor x/y, for auto fit we
			 * assume and square sensor and only use sensor_x */
			float sizex = scene->r.xsch * scene->r.xasp;
			float sizey = scene->r.ysch * scene->r.yasp;
			int sensor_fit = BKE_camera_sensor_fit(ca->sensor_fit, sizex, sizey);
			float sensor_x = ca->sensor_x;
			float sensor_y = (ca->sensor_fit == CAMERA_SENSOR_FIT_AUTO) ? ca->sensor_x : ca->sensor_y;

			/* determine sensor plane */
			rctf rect;

			if (sensor_fit == CAMERA_SENSOR_FIT_HOR) {
				float sensor_scale = (x2i - x1i) / sensor_x;
				float sensor_height = sensor_scale * sensor_y;

				rect.xmin = x1i;
				rect.xmax = x2i;
				rect.ymin = (y1i + y2i) * 0.5f - sensor_height * 0.5f;
				rect.ymax = rect.ymin + sensor_height;
			}
			else {
				float sensor_scale = (y2i - y1i) / sensor_y;
				float sensor_width = sensor_scale * sensor_x;

				rect.xmin = (x1i + x2i) * 0.5f - sensor_width * 0.5f;
				rect.xmax = rect.xmin + sensor_width;
				rect.ymin = y1i;
				rect.ymax = y2i;
			}

			/* draw */
			UI_ThemeColorShade(TH_VIEW_OVERLAY, 100);
			UI_draw_roundbox_gl_mode(GL_LINE_LOOP, rect.xmin, rect.ymin, rect.xmax, rect.ymax, 2.0f);
		}
	}

	setlinestyle(0);

	/* camera name - draw in highlighted text color */
	if (ca && (ca->flag & CAM_SHOWNAME)) {
		UI_ThemeColor(TH_TEXT_HI);
		BLF_draw_default(
		        x1i, y1i - (0.7f * U.widget_unit), 0.0f,
		        v3d->camera->id.name + 2, sizeof(v3d->camera->id.name) - 2);
	}
}

/* *********************** backdraw for selection *************** */

static void backdrawview3d(Scene *scene, wmWindow *win, ARegion *ar, View3D *v3d, Object *obact, Object *obedit)
{
	RegionView3D *rv3d = ar->regiondata;
	int multisample_enabled;

	BLI_assert(ar->regiontype == RGN_TYPE_WINDOW);

	if (obact && (obact->mode & (OB_MODE_VERTEX_PAINT | OB_MODE_WEIGHT_PAINT) ||
	             BKE_paint_select_face_test(obact)))
	{
		/* do nothing */
	}
	/* texture paint mode sampling */
	else if (obact && (obact->mode & OB_MODE_TEXTURE_PAINT) &&
	         (v3d->drawtype > OB_WIRE))
	{
		/* do nothing */
	}
	else if ((obact && (obact->mode & OB_MODE_PARTICLE_EDIT)) &&
	         V3D_IS_ZBUF(v3d))
	{
		/* do nothing */
	}
	else if (obedit &&
	         V3D_IS_ZBUF(v3d))
	{
		/* do nothing */
	}
	else {
		v3d->flag &= ~V3D_INVALID_BACKBUF;
		return;
	}

	if (!(v3d->flag & V3D_INVALID_BACKBUF))
		return;

#if 0
	if (test) {
		if (qtest()) {
			addafterqueue(ar->win, BACKBUFDRAW, 1);
			return;
		}
	}
#endif

	if (v3d->drawtype > OB_WIRE) v3d->zbuf = true;

	/* dithering and AA break color coding, so disable */
	glDisable(GL_DITHER);

	multisample_enabled = glIsEnabled(GL_MULTISAMPLE);
	if (multisample_enabled)
		glDisable(GL_MULTISAMPLE);

	if (win->multisamples != USER_MULTISAMPLE_NONE) {
		/* for multisample we use an offscreen FBO. multisample drawing can fail
		 * with color coded selection drawing, and reading back depths from such
		 * a buffer can also cause a few seconds freeze on OS X / NVidia. */
		int w = BLI_rcti_size_x(&ar->winrct);
		int h = BLI_rcti_size_y(&ar->winrct);
		char error[256];

		if (rv3d->gpuoffscreen) {
			if (GPU_offscreen_width(rv3d->gpuoffscreen)  != w ||
			    GPU_offscreen_height(rv3d->gpuoffscreen) != h)
			{
				GPU_offscreen_free(rv3d->gpuoffscreen);
				rv3d->gpuoffscreen = NULL;
			}
		}

		if (!rv3d->gpuoffscreen) {
			rv3d->gpuoffscreen = GPU_offscreen_create(w, h, 0, error);

			if (!rv3d->gpuoffscreen)
				fprintf(stderr, "Failed to create offscreen selection buffer for multisample: %s\n", error);
		}
	}

	if (rv3d->gpuoffscreen)
		GPU_offscreen_bind(rv3d->gpuoffscreen, true);
	else
		glScissor(ar->winrct.xmin, ar->winrct.ymin, BLI_rcti_size_x(&ar->winrct), BLI_rcti_size_y(&ar->winrct));

	glClearColor(0.0, 0.0, 0.0, 0.0);
	if (v3d->zbuf) {
		glEnable(GL_DEPTH_TEST);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	}
	else {
		glClear(GL_COLOR_BUFFER_BIT);
		glDisable(GL_DEPTH_TEST);
	}

	if (rv3d->rflag & RV3D_CLIPPING)
		ED_view3d_clipping_set(rv3d);

	G.f |= G_BACKBUFSEL;

	if (obact && (obact->lay & v3d->lay)) {
		draw_object_backbufsel(scene, v3d, rv3d, obact);
	}

	if (rv3d->gpuoffscreen)
		GPU_offscreen_unbind(rv3d->gpuoffscreen, true);
	else
		ar->swap = 0; /* mark invalid backbuf for wm draw */

	v3d->flag &= ~V3D_INVALID_BACKBUF;

	G.f &= ~G_BACKBUFSEL;
	v3d->zbuf = false;
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_DITHER);
	if (multisample_enabled)
		glEnable(GL_MULTISAMPLE);

	if (rv3d->rflag & RV3D_CLIPPING)
		ED_view3d_clipping_disable();
}

void view3d_opengl_read_pixels(ARegion *ar, int x, int y, int w, int h, int format, int type, void *data)
{
	RegionView3D *rv3d = ar->regiondata;

	if (rv3d->gpuoffscreen) {
		GPU_offscreen_bind(rv3d->gpuoffscreen, true);
		glReadBuffer(GL_COLOR_ATTACHMENT0_EXT);
		glReadPixels(x, y, w, h, format, type, data);
		GPU_offscreen_unbind(rv3d->gpuoffscreen, true);
	}
	else {
		glReadPixels(ar->winrct.xmin + x, ar->winrct.ymin + y, w, h, format, type, data);
	}
}

/* XXX depth reading exception, for code not using gpu offscreen */
static void view3d_opengl_read_Z_pixels(ARegion *ar, int x, int y, int w, int h, int format, int type, void *data)
{

	glReadPixels(ar->winrct.xmin + x, ar->winrct.ymin + y, w, h, format, type, data);
}

void ED_view3d_backbuf_validate(ViewContext *vc)
{
	if (vc->v3d->flag & V3D_INVALID_BACKBUF) {
		backdrawview3d(vc->scene, vc->win, vc->ar, vc->v3d, vc->obact, vc->obedit);
	}
}

/**
 * allow for small values [0.5 - 2.5],
 * and large values, FLT_MAX by clamping by the area size
 */
int ED_view3d_backbuf_sample_size_clamp(ARegion *ar, const float dist)
{
	return (int)min_ff(ceilf(dist), (float)max_ii(ar->winx, ar->winx));
}

/* samples a single pixel (copied from vpaint) */
unsigned int ED_view3d_backbuf_sample(ViewContext *vc, int x, int y)
{
	unsigned int col;

	if (x >= vc->ar->winx || y >= vc->ar->winy) {
		return 0;
	}

	ED_view3d_backbuf_validate(vc);

	view3d_opengl_read_pixels(vc->ar, x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &col);
	glReadBuffer(GL_BACK);

	if (ENDIAN_ORDER == B_ENDIAN) {
		BLI_endian_switch_uint32(&col);
	}

	return GPU_select_to_index(col);
}

/* reads full rect, converts indices */
ImBuf *ED_view3d_backbuf_read(ViewContext *vc, int xmin, int ymin, int xmax, int ymax)
{
	struct ImBuf *ibuf_clip;
	/* clip */
	const rcti clip = {
	    max_ii(xmin, 0), min_ii(xmax, vc->ar->winx - 1),
	    max_ii(ymin, 0), min_ii(ymax, vc->ar->winy - 1)};
	const int size_clip[2] = {
	    BLI_rcti_size_x(&clip) + 1,
	    BLI_rcti_size_y(&clip) + 1};

	if (UNLIKELY((clip.xmin > clip.xmax) ||
	             (clip.ymin > clip.ymax)))
	{
		return NULL;
	}

	ibuf_clip = IMB_allocImBuf(size_clip[0], size_clip[1], 32, IB_rect);

	ED_view3d_backbuf_validate(vc);

	view3d_opengl_read_pixels(vc->ar, clip.xmin, clip.ymin, size_clip[0], size_clip[1], GL_RGBA, GL_UNSIGNED_BYTE, ibuf_clip->rect);

	glReadBuffer(GL_BACK);

	if (ENDIAN_ORDER == B_ENDIAN) {
		IMB_convert_rgba_to_abgr(ibuf_clip);
	}

	GPU_select_to_index_array(ibuf_clip->rect, size_clip[0] * size_clip[1]);

	if ((clip.xmin == xmin) &&
	    (clip.xmax == xmax) &&
	    (clip.ymin == ymin) &&
	    (clip.ymax == ymax))
	{
		return ibuf_clip;
	}
	else {
		/* put clipped result into a non-clipped buffer */
		struct ImBuf *ibuf_full;
		const int size[2] = {
		    (xmax - xmin + 1),
		    (ymax - ymin + 1)};

		ibuf_full = IMB_allocImBuf(size[0], size[1], 32, IB_rect);

		IMB_rectcpy(
		        ibuf_full, ibuf_clip,
		        clip.xmin - xmin, clip.ymin - ymin,
		        0, 0,
		        size_clip[0], size_clip[1]);
		IMB_freeImBuf(ibuf_clip);
		return ibuf_full;
	}
}

/**
 * Smart function to sample a rectangle spiral ling outside, nice for backbuf selection
 */
uint ED_view3d_backbuf_sample_rect(
        ViewContext *vc, const int mval[2], int size,
        unsigned int min, unsigned int max, float *r_dist)
{
	struct ImBuf *buf;
	const unsigned int *bufmin, *bufmax, *tbuf;
	int minx, miny;
	int a, b, rc, nr, amount, dirvec[4][2];
	unsigned int index = 0;

	amount = (size - 1) / 2;

	minx = mval[0] - (amount + 1);
	miny = mval[1] - (amount + 1);
	buf = ED_view3d_backbuf_read(vc, minx, miny, minx + size - 1, miny + size - 1);
	if (!buf) return 0;

	rc = 0;

	dirvec[0][0] = 1; dirvec[0][1] = 0;
	dirvec[1][0] = 0; dirvec[1][1] = -size;
	dirvec[2][0] = -1; dirvec[2][1] = 0;
	dirvec[3][0] = 0; dirvec[3][1] = size;

	bufmin = buf->rect;
	tbuf = buf->rect;
	bufmax = buf->rect + size * size;
	tbuf += amount * size + amount;

	for (nr = 1; nr <= size; nr++) {

		for (a = 0; a < 2; a++) {
			for (b = 0; b < nr; b++) {
				if (*tbuf && *tbuf >= min && *tbuf < max) {
					/* we got a hit */

					/* get x,y pixel coords from the offset
					 * (manhatten distance in keeping with other screen-based selection) */
					*r_dist = (float)(
					        abs(((int)(tbuf - buf->rect) % size) - (size / 2)) +
					        abs(((int)(tbuf - buf->rect) / size) - (size / 2)));

					/* indices start at 1 here */
					index = (*tbuf - min) + 1;
					goto exit;
				}

				tbuf += (dirvec[rc][0] + dirvec[rc][1]);

				if (tbuf < bufmin || tbuf >= bufmax) {
					goto exit;
				}
			}
			rc++;
			rc &= 3;
		}
	}

exit:
	IMB_freeImBuf(buf);
	return index;
}


/* ************************************************************* */

static void view3d_stereo_bgpic_setup(Scene *scene, View3D *v3d, Image *ima, ImageUser *iuser)
{
	if (BKE_image_is_stereo(ima)) {
		iuser->flag |= IMA_SHOW_STEREO;

		if ((scene->r.scemode & R_MULTIVIEW) == 0) {
			iuser->multiview_eye = STEREO_LEFT_ID;
		}
		else if (v3d->stereo3d_camera != STEREO_3D_ID) {
			/* show only left or right camera */
			iuser->multiview_eye = v3d->stereo3d_camera;
		}

		BKE_image_multiview_index(ima, iuser);
	}
	else {
		iuser->flag &= ~IMA_SHOW_STEREO;
	}
}

static void view3d_draw_bgpic(Scene *scene, ARegion *ar, View3D *v3d,
                              const bool do_foreground, const bool do_camera_frame)
{
	RegionView3D *rv3d = ar->regiondata;
	BGpic *bgpic;
	int fg_flag = do_foreground ? V3D_BGPIC_FOREGROUND : 0;

	for (bgpic = v3d->bgpicbase.first; bgpic; bgpic = bgpic->next) {
		bgpic->iuser.scene = scene;  /* Needed for render results. */

		if ((bgpic->flag & V3D_BGPIC_FOREGROUND) != fg_flag)
			continue;

		if ((bgpic->view == 0) || /* zero for any */
		    (bgpic->view & (1 << rv3d->view)) || /* check agaist flags */
		    (rv3d->persp == RV3D_CAMOB && bgpic->view == (1 << RV3D_VIEW_CAMERA)))
		{
			float image_aspect[2];
			float fac, asp, zoomx, zoomy;
			float x1, y1, x2, y2, centx, centy;

			ImBuf *ibuf = NULL, *freeibuf, *releaseibuf;
			void *lock;
			rctf clip_rect;

			Image *ima = NULL;
			MovieClip *clip = NULL;

			/* disable individual images */
			if ((bgpic->flag & V3D_BGPIC_DISABLED))
				continue;

			freeibuf = NULL;
			releaseibuf = NULL;
			if (bgpic->source == V3D_BGPIC_IMAGE) {
				ima = bgpic->ima;
				if (ima == NULL)
					continue;
				BKE_image_user_frame_calc(&bgpic->iuser, CFRA, 0);
				if (ima->source == IMA_SRC_SEQUENCE && !(bgpic->iuser.flag & IMA_USER_FRAME_IN_RANGE)) {
					ibuf = NULL; /* frame is out of range, dont show */
				}
				else {
					view3d_stereo_bgpic_setup(scene, v3d, ima, &bgpic->iuser);
					ibuf = BKE_image_acquire_ibuf(ima, &bgpic->iuser, &lock);
					releaseibuf = ibuf;
				}

				image_aspect[0] = ima->aspx;
				image_aspect[1] = ima->aspy;
			}
			else if (bgpic->source == V3D_BGPIC_MOVIE) {
				/* TODO: skip drawing when out of frame range (as image sequences do above) */

				if (bgpic->flag & V3D_BGPIC_CAMERACLIP) {
					if (scene->camera)
						clip = BKE_object_movieclip_get(scene, scene->camera, true);
				}
				else {
					clip = bgpic->clip;
				}

				if (clip == NULL)
					continue;

				BKE_movieclip_user_set_frame(&bgpic->cuser, CFRA);
				ibuf = BKE_movieclip_get_ibuf(clip, &bgpic->cuser);

				image_aspect[0] = clip->aspx;
				image_aspect[1] = clip->aspy;

				/* working with ibuf from image and clip has got different workflow now.
				 * ibuf acquired from clip is referenced by cache system and should
				 * be dereferenced after usage. */
				freeibuf = ibuf;
			}
			else {
				/* perhaps when loading future files... */
				BLI_assert(0);
				copy_v2_fl(image_aspect, 1.0f);
			}

			if (ibuf == NULL)
				continue;

			if ((ibuf->rect == NULL && ibuf->rect_float == NULL) || ibuf->channels != 4) { /* invalid image format */
				if (freeibuf)
					IMB_freeImBuf(freeibuf);
				if (releaseibuf)
					BKE_image_release_ibuf(ima, releaseibuf, lock);

				continue;
			}

			if (ibuf->rect == NULL)
				IMB_rect_from_float(ibuf);

			if (rv3d->persp == RV3D_CAMOB) {

				if (do_camera_frame) {
					rctf vb;
					ED_view3d_calc_camera_border(scene, ar, v3d, rv3d, &vb, false);
					x1 = vb.xmin;
					y1 = vb.ymin;
					x2 = vb.xmax;
					y2 = vb.ymax;
				}
				else {
					x1 = ar->winrct.xmin;
					y1 = ar->winrct.ymin;
					x2 = ar->winrct.xmax;
					y2 = ar->winrct.ymax;
				}

				/* apply offset last - camera offset is different to offset in blender units */
				/* so this has some sane way of working - this matches camera's shift _exactly_ */
				{
					const float max_dim = max_ff(x2 - x1, y2 - y1);
					const float xof_scale = bgpic->xof * max_dim;
					const float yof_scale = bgpic->yof * max_dim;

					x1 += xof_scale;
					y1 += yof_scale;
					x2 += xof_scale;
					y2 += yof_scale;
				}

				centx = (x1 + x2) / 2.0f;
				centy = (y1 + y2) / 2.0f;

				/* aspect correction */
				if (bgpic->flag & V3D_BGPIC_CAMERA_ASPECT) {
					/* apply aspect from clip */
					const float w_src = ibuf->x * image_aspect[0];
					const float h_src = ibuf->y * image_aspect[1];

					/* destination aspect is already applied from the camera frame */
					const float w_dst = x1 - x2;
					const float h_dst = y1 - y2;

					const float asp_src = w_src / h_src;
					const float asp_dst = w_dst / h_dst;

					if (fabsf(asp_src - asp_dst) >= FLT_EPSILON) {
						if ((asp_src > asp_dst) == ((bgpic->flag & V3D_BGPIC_CAMERA_CROP) != 0)) {
							/* fit X */
							const float div = asp_src / asp_dst;
							x1 = ((x1 - centx) * div) + centx;
							x2 = ((x2 - centx) * div) + centx;
						}
						else {
							/* fit Y */
							const float div = asp_dst / asp_src;
							y1 = ((y1 - centy) * div) + centy;
							y2 = ((y2 - centy) * div) + centy;
						}
					}
				}
			}
			else {
				float tvec[3];
				float sco[2];
				const float mval_f[2] = {1.0f, 0.0f};
				const float co_zero[3] = {0};
				float zfac;

				/* calc window coord */
				zfac = ED_view3d_calc_zfac(rv3d, co_zero, NULL);
				ED_view3d_win_to_delta(ar, mval_f, tvec, zfac);
				fac = max_ff(fabsf(tvec[0]), max_ff(fabsf(tvec[1]), fabsf(tvec[2]))); /* largest abs axis */
				fac = 1.0f / fac;

				asp = (float)ibuf->y / (float)ibuf->x;

				zero_v3(tvec);
				ED_view3d_project_float_v2_m4(ar, tvec, sco, rv3d->persmat);

				x1 =  sco[0] + fac * (bgpic->xof - bgpic->size);
				y1 =  sco[1] + asp * fac * (bgpic->yof - bgpic->size);
				x2 =  sco[0] + fac * (bgpic->xof + bgpic->size);
				y2 =  sco[1] + asp * fac * (bgpic->yof + bgpic->size);

				centx = (x1 + x2) / 2.0f;
				centy = (y1 + y2) / 2.0f;
			}

			/* complete clip? */
			BLI_rctf_init(&clip_rect, x1, x2, y1, y2);
			if (bgpic->rotation) {
				BLI_rctf_rotate_expand(&clip_rect, &clip_rect, bgpic->rotation);
			}

			if (clip_rect.xmax < 0 || clip_rect.ymax < 0 || clip_rect.xmin > ar->winx || clip_rect.ymin > ar->winy) {
				if (freeibuf)
					IMB_freeImBuf(freeibuf);
				if (releaseibuf)
					BKE_image_release_ibuf(ima, releaseibuf, lock);

				continue;
			}

			zoomx = (x2 - x1) / ibuf->x;
			zoomy = (y2 - y1) / ibuf->y;

			/* for some reason; zoomlevels down refuses to use GL_ALPHA_SCALE */
			if (zoomx < 1.0f || zoomy < 1.0f) {
				float tzoom = min_ff(zoomx, zoomy);
				int mip = 0;

				if ((ibuf->userflags & IB_MIPMAP_INVALID) != 0) {
					IMB_remakemipmap(ibuf, 0);
					ibuf->userflags &= ~IB_MIPMAP_INVALID;
				}
				else if (ibuf->mipmap[0] == NULL)
					IMB_makemipmap(ibuf, 0);

				while (tzoom < 1.0f && mip < 8 && ibuf->mipmap[mip]) {
					tzoom *= 2.0f;
					zoomx *= 2.0f;
					zoomy *= 2.0f;
					mip++;
				}
				if (mip > 0)
					ibuf = ibuf->mipmap[mip - 1];
			}

			if (v3d->zbuf) glDisable(GL_DEPTH_TEST);
			glDepthMask(0);

			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA,  GL_ONE_MINUS_SRC_ALPHA);

			glMatrixMode(GL_PROJECTION);
			glPushMatrix();
			glMatrixMode(GL_MODELVIEW);
			glPushMatrix();
			ED_region_pixelspace(ar);

			glTranslatef(centx, centy, 0.0);
			glRotatef(RAD2DEGF(-bgpic->rotation), 0.0f, 0.0f, 1.0f);

			if (bgpic->flag & V3D_BGPIC_FLIP_X) {
				zoomx *= -1.0f;
				x1 = x2;
			}
			if (bgpic->flag & V3D_BGPIC_FLIP_Y) {
				zoomy *= -1.0f;
				y1 = y2;
			}
			glPixelZoom(zoomx, zoomy);
			glColor4f(1.0f, 1.0f, 1.0f, 1.0f - bgpic->blend);

			/* could not use glaDrawPixelsAuto because it could fallback to
			 * glaDrawPixelsSafe in some cases, which will end up in missing
			 * alpha transparency for the background image (sergey)
			 */
			glaDrawPixelsTex(x1 - centx, y1 - centy, ibuf->x, ibuf->y, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR, ibuf->rect);

			glPixelZoom(1.0, 1.0);
			glPixelTransferf(GL_ALPHA_SCALE, 1.0f);

			glMatrixMode(GL_PROJECTION);
			glPopMatrix();
			glMatrixMode(GL_MODELVIEW);
			glPopMatrix();

			glDisable(GL_BLEND);

			glDepthMask(1);
			if (v3d->zbuf) glEnable(GL_DEPTH_TEST);

			if (freeibuf)
				IMB_freeImBuf(freeibuf);
			if (releaseibuf)
				BKE_image_release_ibuf(ima, releaseibuf, lock);
		}
	}
}

static void view3d_draw_bgpic_test(Scene *scene, ARegion *ar, View3D *v3d,
                                   const bool do_foreground, const bool do_camera_frame)
{
	RegionView3D *rv3d = ar->regiondata;

	if ((v3d->flag & V3D_DISPBGPICS) == 0)
		return;

	/* disabled - mango request, since footage /w only render is quite useful
	 * and this option is easy to disable all background images at once */
#if 0
	if (v3d->flag2 & V3D_RENDER_OVERRIDE)
		return;
#endif

	if ((rv3d->view == RV3D_VIEW_USER) || (rv3d->persp != RV3D_ORTHO)) {
		if (rv3d->persp == RV3D_CAMOB) {
			view3d_draw_bgpic(scene, ar, v3d, do_foreground, do_camera_frame);
		}
	}
	else {
		view3d_draw_bgpic(scene, ar, v3d, do_foreground, do_camera_frame);
	}
}

/* ****************** View3d afterdraw *************** */

typedef struct View3DAfter {
	struct View3DAfter *next, *prev;
	struct Base *base;
	short dflag;
	bool loading_solid;  /* queued by the loading fallback: drawn in Solid as well */
} View3DAfter;

/* Set while the loading fallback draws an object, so its transparent pass also stays in Solid. */
static bool after_add_loading_solid = false;

/* temp storage of Objects that need to be drawn as last */
void ED_view3d_after_add(ListBase *lb, Base *base, const short dflag)
{
	View3DAfter *v3da = MEM_callocN(sizeof(View3DAfter), "View 3d after");
	BLI_assert((base->flag & OB_FROMDUPLI) == 0);
	BLI_addtail(lb, v3da);
	v3da->base = base;
	v3da->dflag = dflag;
	v3da->loading_solid = after_add_loading_solid;
}

static void draw_object_after(Main *bmain, Scene *scene, ARegion *ar, View3D *v3d, View3DAfter *v3da)
{
	Object *ob = v3da->base->object;
	const char dt = ob->dt;
	if (v3da->loading_solid) {
		ob->dt = MIN2(dt, OB_SOLID);
	}
	/* the x-ray pass can queue it once more (xray + transp): that entry stays in Solid too */
	after_add_loading_solid = v3da->loading_solid;
	draw_object(bmain, scene, ar, v3d, v3da->base, v3da->dflag);
	after_add_loading_solid = false;
	ob->dt = dt;
}

/* disables write in zbuffer and draws it over */
static void view3d_draw_transp(Main *bmain, Scene *scene, ARegion *ar, View3D *v3d)
{
	View3DAfter *v3da;

	glDepthMask(GL_FALSE);
	v3d->transp = true;

	while ((v3da = BLI_pophead(&v3d->afterdraw_transp))) {
		draw_object_after(bmain, scene, ar, v3d, v3da);
		MEM_freeN(v3da);
	}
	v3d->transp = false;

	glDepthMask(GL_TRUE);

}

/* clears zbuffer and draws it over */
static void view3d_draw_xray(Main *bmain, Scene *scene, ARegion *ar, View3D *v3d, bool *clear)
{
	View3DAfter *v3da;

	if (*clear && v3d->zbuf) {
		glClear(GL_DEPTH_BUFFER_BIT);
		*clear = false;
	}

	v3d->xray = true;
	while ((v3da = BLI_pophead(&v3d->afterdraw_xray))) {
		draw_object_after(bmain, scene, ar, v3d, v3da);
		MEM_freeN(v3da);
	}
	v3d->xray = false;
}


/* clears zbuffer and draws it over */
static void view3d_draw_xraytransp(Main *bmain, Scene *scene, ARegion *ar, View3D *v3d, const bool clear)
{
	View3DAfter *v3da;

	if (clear && v3d->zbuf)
		glClear(GL_DEPTH_BUFFER_BIT);

	v3d->xray = true;
	v3d->transp = true;

	glDepthMask(GL_FALSE);

	while ((v3da = BLI_pophead(&v3d->afterdraw_xraytransp))) {
		draw_object_after(bmain, scene, ar, v3d, v3da);
		MEM_freeN(v3da);
	}

	v3d->transp = false;
	v3d->xray = false;

	glDepthMask(GL_TRUE);
}

/* clears zbuffer and draws it over,
 * note that in the select version we don't care about transparent flag as with regular drawing */
static void view3d_draw_xray_select(Main *bmain, Scene *scene, ARegion *ar, View3D *v3d, bool *clear)
{
	/* Not ideal, but we need to read from the previous depths before clearing
	 * otherwise we could have a function to load the depths after drawing.
	 *
	 * Clearing the depth buffer isn't all that common between drawing objects so accept this for now.
	 */
	if (U.gpu_select_pick_deph) {
		GPU_select_load_id(-1);
	}

	View3DAfter *v3da;
	if (*clear && v3d->zbuf) {
		glClear(GL_DEPTH_BUFFER_BIT);
		*clear = false;
	}

	v3d->xray = true;
	while ((v3da = BLI_pophead(&v3d->afterdraw_xray))) {
		if (GPU_select_load_id(v3da->base->selcol)) {
			draw_object_select(bmain, scene, ar, v3d, v3da->base, v3da->dflag);
		}
		MEM_freeN(v3da);
	}
	v3d->xray = false;
}

/* *********************** */

/*
 * In most cases call draw_dupli_objects,
 * draw_dupli_objects_color was added because when drawing set dupli's
 * we need to force the color
 */

#if 0
int dupli_ob_sort(void *arg1, void *arg2)
{
	void *p1 = ((DupliObject *)arg1)->ob;
	void *p2 = ((DupliObject *)arg2)->ob;
	int val = 0;
	if (p1 < p2) val = -1;
	else if (p1 > p2) val = 1;
	return val;
}
#endif


static DupliObject *dupli_step(DupliObject *dob)
{
	while (dob && dob->no_draw)
		dob = dob->next;
	return dob;
}


#ifdef WITH_GAMEENGINE
/* LoD distance factor of the camera the game would render with: the camera of a camera view, else the
 * scene camera (Camera.lod_factor, see KX_Camera::GetLodDistanceFactor). */
static float view3d_lod_camera_factor(Scene *scene, View3D *v3d, RegionView3D *rv3d)
{
	Object *camob = (rv3d->persp == RV3D_CAMOB && v3d->camera) ? v3d->camera : scene->camera;
	if (camob && camob->type == OB_CAMERA && camob->data) {
		return ((Camera *)camob->data)->lodfactor;
	}
	return 1.0f;
}
#endif

static void draw_dupli_objects_color(
        Main *bmain, Scene *scene, ARegion *ar, View3D *v3d, Base *base,
        const short dflag, const int color)
{
	RegionView3D *rv3d = ar->regiondata;
	ListBase *lb;
	LodLevel *savedlod;
	DupliObject *dob_prev = NULL, *dob, *dob_next = NULL;
	Base tbase = {NULL};
	BoundBox bb, *bb_tmp; /* use a copy because draw_object, calls clear_mesh_caches */
	GLuint displist = 0;
	unsigned char color_rgb[3];
	const short dflag_dupli = dflag | DRAW_CONSTCOLOR;
	short transflag;
	bool use_displist = false;  /* -1 is initialize */
	char dt;
	short dtx;
	DupliApplyData *apply_data;

	if (base->object->restrictflag & OB_RESTRICT_VIEW) return;
	if ((base->object->restrictflag & OB_RESTRICT_RENDER) && (v3d->flag2 & V3D_RENDER_OVERRIDE)) return;

	if (dflag & DRAW_CONSTCOLOR) {
		BLI_assert(color == TH_UNDEFINED);
	}
	else {
		UI_GetThemeColorBlend3ubv(color, TH_BACK, 0.5f, color_rgb);
	}

	const bool profile = GPU_profile_log_enabled();
	const double t_list0 = profile ? PIL_check_seconds_timer() : 0.0;
	const double bind0 = GPU_profile_bind_seconds, begin0 = GPU_profile_begin_seconds;
	int profile_count = 0;

	tbase.flag = OB_FROMDUPLI | base->flag;
	lb = object_duplilist(bmain, bmain->eval_ctx, scene, base->object);
	// BLI_listbase_sort(lb, dupli_ob_sort); /* might be nice to have if we have a dupli list with mixed objects. */

	apply_data = duplilist_apply(base->object, scene, lb);
	const double t_list1 = profile ? PIL_check_seconds_timer() : 0.0;

	dob = dupli_step(lb->first);
	if (dob) dob_next = dupli_step(dob->next);

	for (; dob; dob_prev = dob, dob = dob_next, dob_next = dob_next ? dupli_step(dob_next->next) : NULL) {
		bool testbb = false;

		tbase.object = dob->ob;

		/* Make sure lod is updated from dupli's position */
		savedlod = dob->ob->currentlod;

#ifdef WITH_GAMEENGINE
		if (rv3d->rflag & RV3D_IS_GAME_ENGINE) {
			BKE_object_lod_update_ex(dob->ob, scene, rv3d->viewinv[3], view3d_lod_camera_factor(scene, v3d, rv3d));
		}
#endif

		/* extra service: draw the duplicator in drawtype of parent, minimum taken
		 * to allow e.g. boundbox box objects in groups for LOD */
		dt = tbase.object->dt;
		tbase.object->dt = MIN2(tbase.object->dt, base->object->dt);

		/* inherit draw extra, but not if a boundbox under the assumption that this
		 * is intended to speed up drawing, and drawing extra (especially wire) can
		 * slow it down too much */
		dtx = tbase.object->dtx;
		if (tbase.object->dt != OB_BOUNDBOX)
			tbase.object->dtx = base->object->dtx;

		/* negative scale flag has to propagate */
		transflag = tbase.object->transflag;

		if (is_negative_m4(dob->mat))
			tbase.object->transflag |= OB_NEG_SCALE;
		else
			tbase.object->transflag &= ~OB_NEG_SCALE;

		/* should move outside the loop but possible color is set in draw_object still */
		if ((dflag & DRAW_CONSTCOLOR) == 0) {
			glColor3ubv(color_rgb);
		}

		/* generate displist, test for new object */
		if (dob_prev && dob_prev->ob != dob->ob) {
			if (use_displist == true)
				glDeleteLists(displist, 1);

			use_displist = false;
		}

		if ((bb_tmp = BKE_object_boundbox_get(dob->ob))) {
			bb = *bb_tmp; /* must make a copy  */
			testbb = true;
		}

		if (!testbb || ED_view3d_boundbox_clip_ex(rv3d, &bb, dob->mat)) {
			/* generate displist */
			if (use_displist == false) {

				/* note, since this was added, its checked (dob->type == OB_DUPLIGROUP)
				 * however this is very slow, it was probably needed for the NLA
				 * offset feature (used in group-duplicate.blend but no longer works in 2.5)
				 * so for now it should be ok to - campbell */

				if ( /* if this is the last no need  to make a displist */
				     (dob_next == NULL || dob_next->ob != dob->ob) ||
				     /* lamp drawing messes with matrices, could be handled smarter... but this works */
				     (dob->ob->type == OB_LAMP) ||
				     (dob->type == OB_DUPLIGROUP && dob->animated) ||
				     !bb_tmp ||
				     draw_glsl_material(scene, dob->ob, v3d, dt) ||
				     check_object_draw_texture(scene, v3d, dt) ||
				     (v3d->flag2 & V3D_SOLID_MATCAP) != 0)
				{
					// printf("draw_dupli_objects_color: skipping displist for %s\n", dob->ob->id.name + 2);
					use_displist = false;
				}
				else {
					// printf("draw_dupli_objects_color: using displist for %s\n", dob->ob->id.name + 2);

					/* disable boundbox check for list creation */
					BKE_object_boundbox_flag(dob->ob, BOUNDBOX_DISABLED, 1);
					/* need this for next part of code */
					unit_m4(dob->ob->obmat);    /* obmat gets restored */

					displist = glGenLists(1);
					glNewList(displist, GL_COMPILE);
					draw_object(bmain, scene, ar, v3d, &tbase, dflag_dupli);
					glEndList();

					use_displist = true;
					BKE_object_boundbox_flag(dob->ob, BOUNDBOX_DISABLED, 0);
				}
			}

			if (use_displist) {
				glPushMatrix();
				glMultMatrixf(dob->mat);
				glCallList(displist);
				glPopMatrix();
			}
			else {
				copy_m4_m4(dob->ob->obmat, dob->mat);
				GPU_begin_dupli_object(dob);
				draw_object(bmain, scene, ar, v3d, &tbase, dflag_dupli);
				GPU_end_dupli_object();
			}
			profile_count++;
		}

		tbase.object->dt = dt;
		tbase.object->dtx = dtx;
		tbase.object->transflag = transflag;
		tbase.object->currentlod = savedlod;
	}

	if (apply_data) {
		duplilist_restore(lb, apply_data);
		duplilist_free_apply_data(apply_data);
	}

	free_object_duplilist(lb);

	if (use_displist)
		glDeleteLists(displist, 1);

	if (profile) {
		const double t_end = PIL_check_seconds_timer();
		char text[160];
		BLI_snprintf(text, sizeof(text), "dupli %s drawn=%d list_ms=%.2f draw_ms=%.2f begin_ms=%.2f bind_ms=%.2f",
		             base->object->id.name + 2, profile_count, (t_list1 - t_list0) * 1000.0, (t_end - t_list1) * 1000.0,
		             (GPU_profile_begin_seconds - begin0) * 1000.0, (GPU_profile_bind_seconds - bind0) * 1000.0);
		GPU_profile_log_line(text);
	}
}

static void draw_dupli_objects(Main *bmain, Scene *scene, ARegion *ar, View3D *v3d, Base *base)
{
	/* define the color here so draw_dupli_objects_color can be called
	 * from the set loop */

	int color = (base->flag & SELECT) ? TH_SELECT : TH_WIRE;
	/* debug */
	if (base->object->dup_group && base->object->dup_group->id.us < 1)
		color = TH_REDALERT;

	draw_dupli_objects_color(bmain, scene, ar, v3d, base, 0, color);
}

/* XXX warning, not using gpu offscreen here */
void view3d_update_depths_rect(ARegion *ar, ViewDepths *d, rcti *rect)
{
	int x, y, w, h;
	rcti r;
	/* clamp rect by region */

	r.xmin = 0;
	r.xmax = ar->winx - 1;
	r.ymin = 0;
	r.ymax = ar->winy - 1;

	/* Constrain rect to depth bounds */
	BLI_rcti_isect(&r, rect, rect);

	/* assign values to compare with the ViewDepths */
	x = rect->xmin;
	y = rect->ymin;

	w = BLI_rcti_size_x(rect);
	h = BLI_rcti_size_y(rect);

	if (w <= 0 || h <= 0) {
		if (d->depths)
			MEM_freeN(d->depths);
		d->depths = NULL;

		d->damaged = false;
	}
	else if (d->w != w ||
	         d->h != h ||
	         d->x != x ||
	         d->y != y ||
	         d->depths == NULL
	         )
	{
		d->x = x;
		d->y = y;
		d->w = w;
		d->h = h;

		if (d->depths)
			MEM_freeN(d->depths);

		d->depths = MEM_mallocN(sizeof(float) * d->w * d->h, "View depths Subset");

		d->damaged = true;
	}

	if (d->damaged) {
		/* XXX using special function here, it doesn't use the gpu offscreen system */
		view3d_opengl_read_Z_pixels(ar, d->x, d->y, d->w, d->h, GL_DEPTH_COMPONENT, GL_FLOAT, d->depths);
		glGetDoublev(GL_DEPTH_RANGE, d->depth_range);
		d->damaged = false;
	}
}

/* note, with nouveau drivers the glReadPixels() is very slow. [#24339] */
void ED_view3d_depth_update(ARegion *ar)
{
	RegionView3D *rv3d = ar->regiondata;

	/* Create storage for, and, if necessary, copy depth buffer */
	if (!rv3d->depths) rv3d->depths = MEM_callocN(sizeof(ViewDepths), "ViewDepths");
	if (rv3d->depths) {
		ViewDepths *d = rv3d->depths;
		if (d->w != ar->winx ||
		    d->h != ar->winy ||
		    !d->depths)
		{
			d->w = ar->winx;
			d->h = ar->winy;
			if (d->depths)
				MEM_freeN(d->depths);
			d->depths = MEM_mallocN(sizeof(float) * d->w * d->h, "View depths");
			d->damaged = true;
		}

		if (d->damaged) {
			view3d_opengl_read_pixels(ar, 0, 0, d->w, d->h, GL_DEPTH_COMPONENT, GL_FLOAT, d->depths);
			glGetDoublev(GL_DEPTH_RANGE, d->depth_range);

			d->damaged = false;
		}
	}
}

/* utility function to find the closest Z value, use for autodepth */
float view3d_depth_near(ViewDepths *d)
{
	/* convert to float for comparisons */
	const float near = (float)d->depth_range[0];
	const float far_real = (float)d->depth_range[1];
	float far = far_real;

	const float *depths = d->depths;
	float depth = FLT_MAX;
	int i = (int)d->w * (int)d->h; /* cast to avoid short overflow */

	/* far is both the starting 'far' value
	 * and the closest value found. */
	while (i--) {
		depth = *depths++;
		if ((depth < far) && (depth > near)) {
			far = depth;
		}
	}

	return far == far_real ? FLT_MAX : far;
}

void ED_view3d_draw_depth_gpencil(Scene *scene, ARegion *ar, View3D *v3d)
{
	short zbuf = v3d->zbuf;
	RegionView3D *rv3d = ar->regiondata;

	/* Setup view matrix. */
	ED_view3d_draw_setup_view(NULL, scene, ar, v3d, rv3d->viewmat, rv3d->winmat, NULL);

	glClear(GL_DEPTH_BUFFER_BIT);

	v3d->zbuf = true;
	glEnable(GL_DEPTH_TEST);

	if (v3d->flag2 & V3D_SHOW_GPENCIL) {
		ED_gpencil_draw_view3d(NULL, scene, v3d, ar, true);
	}

	v3d->zbuf = zbuf;
}

static void view3d_draw_depth_loop(Main *bmain, Scene *scene, ARegion *ar, View3D *v3d)
{
	Base *base;

	/* no need for color when drawing depth buffer */
	const short dflag_depth = DRAW_CONSTCOLOR;

	/* draw set first */
	if (scene->set) {
		Scene *sce_iter;
		for (SETLOOPER(scene->set, sce_iter, base)) {
			if (v3d->lay & base->lay) {
				draw_object(bmain, scene, ar, v3d, base, 0);
				if (base->object->transflag & OB_DUPLI) {
					draw_dupli_objects_color(bmain, scene, ar, v3d, base, dflag_depth, TH_UNDEFINED);
				}
			}
		}
	}

	for (base = scene->base.first; base; base = base->next) {
		if (v3d->lay & base->lay) {
			/* dupli drawing */
			if (base->object->transflag & OB_DUPLI) {
				draw_dupli_objects_color(bmain, scene, ar, v3d, base, dflag_depth, TH_UNDEFINED);
			}
			draw_object(bmain, scene, ar, v3d, base, dflag_depth);
		}
	}

	/* this isn't that nice, draw xray objects as if they are normal */
	if (v3d->afterdraw_transp.first ||
	    v3d->afterdraw_xray.first ||
	    v3d->afterdraw_xraytransp.first)
	{
		View3DAfter *v3da;
		int mask_orig;

		v3d->xray = true;

		/* transp materials can change the depth mask, see #21388 */
		glGetIntegerv(GL_DEPTH_WRITEMASK, &mask_orig);


		if (v3d->afterdraw_xray.first || v3d->afterdraw_xraytransp.first) {
			glDepthFunc(GL_ALWAYS); /* always write into the depth bufer, overwriting front z values */
			for (v3da = v3d->afterdraw_xray.first; v3da; v3da = v3da->next) {
				draw_object(bmain, scene, ar, v3d, v3da->base, dflag_depth);
			}
			glDepthFunc(GL_LEQUAL); /* Now write the depth buffer normally */
		}

		/* draw 3 passes, transp/xray/xraytransp */
		v3d->xray = false;
		v3d->transp = true;
		while ((v3da = BLI_pophead(&v3d->afterdraw_transp))) {
			draw_object(bmain, scene, ar, v3d, v3da->base, dflag_depth);
			MEM_freeN(v3da);
		}

		v3d->xray = true;
		v3d->transp = false;
		while ((v3da = BLI_pophead(&v3d->afterdraw_xray))) {
			draw_object(bmain, scene, ar, v3d, v3da->base, dflag_depth);
			MEM_freeN(v3da);
		}

		v3d->xray = true;
		v3d->transp = true;
		while ((v3da = BLI_pophead(&v3d->afterdraw_xraytransp))) {
			draw_object(bmain, scene, ar, v3d, v3da->base, dflag_depth);
			MEM_freeN(v3da);
		}


		v3d->xray = false;
		v3d->transp = false;

		glDepthMask(mask_orig);
	}
}

void ED_view3d_draw_depth(Main *bmain, Scene *scene, ARegion *ar, View3D *v3d, bool alphaoverride)
{
	struct bThemeState theme_state;
	RegionView3D *rv3d = ar->regiondata;
	short zbuf = v3d->zbuf;
	short flag = v3d->flag;
	float glalphaclip = U.glalphaclip;
	int obcenter_dia = U.obcenter_dia;
	/* temp set drawtype to solid */

	/* Setting these temporarily is not nice */
	v3d->flag &= ~V3D_SELECT_OUTLINE;
	U.glalphaclip = alphaoverride ? 0.5f : glalphaclip; /* not that nice but means we wont zoom into billboards */
	U.obcenter_dia = 0;

	/* Tools may request depth outside of regular drawing code. */
	UI_Theme_Store(&theme_state);
	UI_SetTheme(SPACE_VIEW3D, RGN_TYPE_WINDOW);

	/* Setup view matrix. */
	ED_view3d_draw_setup_view(NULL, scene, ar, v3d, rv3d->viewmat, rv3d->winmat, NULL);

	glClear(GL_DEPTH_BUFFER_BIT);

	if (rv3d->rflag & RV3D_CLIPPING) {
		ED_view3d_clipping_set(rv3d);
	}
	/* get surface depth without bias */
	rv3d->rflag |= RV3D_ZOFFSET_DISABLED;

	v3d->zbuf = true;
	glEnable(GL_DEPTH_TEST);

	view3d_draw_depth_loop(bmain, scene, ar, v3d);

	if (rv3d->rflag & RV3D_CLIPPING) {
		ED_view3d_clipping_disable();
	}
	rv3d->rflag &= ~RV3D_ZOFFSET_DISABLED;

	v3d->zbuf = zbuf;
	if (!v3d->zbuf) glDisable(GL_DEPTH_TEST);

	U.glalphaclip = glalphaclip;
	v3d->flag = flag;
	U.obcenter_dia = obcenter_dia;

	UI_Theme_Restore(&theme_state);
}

void ED_view3d_draw_select_loop(
        ViewContext *vc, Scene *scene, View3D *v3d, ARegion *ar,
        bool use_obedit_skip, bool use_nearest)
{
	short code = 1;
	const short dflag = DRAW_PICKING | DRAW_CONSTCOLOR;

	if (vc->obedit && vc->obedit->type == OB_MBALL) {
		draw_object(vc->bmain, scene, ar, v3d, BASACT, dflag);
	}
	else if ((vc->obedit && vc->obedit->type == OB_ARMATURE)) {
		/* if not drawing sketch, draw bones */
		if (!BDR_drawSketchNames(vc)) {
			draw_object(vc->bmain, scene, ar, v3d, BASACT, dflag);
		}
	}
	else {
		Base *base;

		for (base = scene->base.first; base; base = base->next) {
			if (base->lay & v3d->lay) {

				if ((base->object->restrictflag & OB_RESTRICT_SELECT) ||
				    (use_obedit_skip && (scene->obedit->data == base->object->data)))
				{
					base->selcol = 0;
				}
				else {
					base->selcol = code;

					if (use_nearest && (base->object->dtx & OB_DRAWXRAY)) {
						ED_view3d_after_add(&v3d->afterdraw_xray, base, dflag);
					}
					else {
						if (GPU_select_load_id(code)) {
							draw_object_select(vc->bmain, scene, ar, v3d, base, dflag);
						}
					}
					code++;
				}
			}
		}

		if (use_nearest) {
			bool xrayclear = true;
			if (v3d->afterdraw_xray.first) {
				view3d_draw_xray_select(vc->bmain, scene, ar, v3d, &xrayclear);
			}
		}
	}
}
/* *********************** customdata **************** */

CustomDataMask ED_view3d_datamask(const Scene *scene, const View3D *v3d)
{
	CustomDataMask mask = 0;
	const int drawtype = view3d_effective_drawtype(v3d);

	if (ELEM(drawtype, OB_TEXTURE, OB_MATERIAL) ||
	    ((drawtype == OB_SOLID) && (v3d->flag2 & V3D_SOLID_TEX)))
	{
		mask |= CD_MASK_MTEXPOLY | CD_MASK_MLOOPUV | CD_MASK_MLOOPCOL;

		if (BKE_scene_use_new_shading_nodes(scene)) {
			if (drawtype == OB_MATERIAL)
				mask |= CD_MASK_ORCO;
		}
		else {
			if ((drawtype == OB_TEXTURE) || 
			    (drawtype == OB_MATERIAL))
			{
				mask |= CD_MASK_ORCO;
			}
		}
	}

	return mask;
}

/* goes over all modes and view3d settings */
CustomDataMask ED_view3d_screen_datamask(const bScreen *screen)
{
	const Scene *scene = screen->scene;
	CustomDataMask mask = CD_MASK_BAREMESH;
	const ScrArea *sa;

	/* check if we need tfaces & mcols due to view mode */
	for (sa = screen->areabase.first; sa; sa = sa->next) {
		if (sa->spacetype == SPACE_VIEW3D) {
			mask |= ED_view3d_datamask(scene, sa->spacedata.first);
		}
	}

	return mask;
}

/**
 * \note keep this synced with #ED_view3d_mats_rv3d_backup/#ED_view3d_mats_rv3d_restore
 */
void ED_view3d_update_viewmat(
        Scene *scene, View3D *v3d, ARegion *ar, float viewmat[4][4], float winmat[4][4], const rcti *rect)
{
	RegionView3D *rv3d = ar->regiondata;

	/* setup window matrices */
	if (winmat)
		copy_m4_m4(rv3d->winmat, winmat);
	else
		view3d_winmatrix_set(ar, v3d, rect);

	/* setup view matrix */
	if (viewmat) {
		copy_m4_m4(rv3d->viewmat, viewmat);
	}
	else {
		float rect_scale[2];
		if (rect) {
			rect_scale[0] = (float)BLI_rcti_size_x(rect) / (float)ar->winx;
			rect_scale[1] = (float)BLI_rcti_size_y(rect) / (float)ar->winy;
		}
		view3d_viewmatrix_set(scene, v3d, rv3d, rect ? rect_scale : NULL);  /* note: calls BKE_object_where_is_calc for camera... */
	}

	/* update utility matrices */
	mul_m4_m4m4(rv3d->persmat, rv3d->winmat, rv3d->viewmat);
	invert_m4_m4(rv3d->persinv, rv3d->persmat);
	invert_m4_m4(rv3d->viewinv, rv3d->viewmat);

	/* calculate GLSL view dependent values */

	/* store window coordinates scaling/offset */
	if (rv3d->persp == RV3D_CAMOB && v3d->camera) {
		rctf cameraborder;
		ED_view3d_calc_camera_border(scene, ar, v3d, rv3d, &cameraborder, false);
		rv3d->viewcamtexcofac[0] = (float)ar->winx / BLI_rctf_size_x(&cameraborder);
		rv3d->viewcamtexcofac[1] = (float)ar->winy / BLI_rctf_size_y(&cameraborder);

		rv3d->viewcamtexcofac[2] = -rv3d->viewcamtexcofac[0] * cameraborder.xmin / (float)ar->winx;
		rv3d->viewcamtexcofac[3] = -rv3d->viewcamtexcofac[1] * cameraborder.ymin / (float)ar->winy;
	}
	else {
		rv3d->viewcamtexcofac[0] = rv3d->viewcamtexcofac[1] = 1.0f;
		rv3d->viewcamtexcofac[2] = rv3d->viewcamtexcofac[3] = 0.0f;
	}

	/**
	 * Calculate pixel-size factor once, is used for lamps and object centers.
	 * Used by #ED_view3d_pixel_size and typically not accessed directly.
	 *
	 * \note #BKE_camera_params_compute_viewplane' also calculates a pixel-size value,
	 * passed to #RE_SetPixelSize, in ortho mode this is compatible with this value,
	 * but in perspective mode its offset by the near-clip.
	 *
	 * 'RegionView3D.pixsize' is used for viewport drawing, not rendering.
	 */
	{
		/* note:  '1.0f / len_v3(v1)'  replaced  'len_v3(rv3d->viewmat[0])'
		 * because of float point precision problems at large values [#23908] */
		float v1[3], v2[3];
		float len_px, len_sc;

		v1[0] = rv3d->persmat[0][0];
		v1[1] = rv3d->persmat[1][0];
		v1[2] = rv3d->persmat[2][0];

		v2[0] = rv3d->persmat[0][1];
		v2[1] = rv3d->persmat[1][1];
		v2[2] = rv3d->persmat[2][1];

		len_px = 2.0f / sqrtf(min_ff(len_squared_v3(v1), len_squared_v3(v2)));
		len_sc = (float)MAX2(ar->winx, ar->winy);

		rv3d->pixsize = len_px / len_sc;
	}
}

/* Object still waiting for its shader in the progressive loading: drawn in Solid meanwhile, the same as its
 * Maximum Draw Type set to Solid (see view3d_loading_fallback_allowed). */
static void draw_object_loading_fallback(Main *bmain, Scene *scene, ARegion *ar, View3D *v3d, Base *base)
{
	Object *ob = base->object;
	if (!view3d_loading_fallback_allowed(ob)) {
		return;
	}
	const double t = PIL_check_seconds_timer();
	const char dt = ob->dt;
	ob->dt = OB_SOLID;
	after_add_loading_solid = true;
	draw_object(bmain, scene, ar, v3d, base, 0);
	after_add_loading_solid = false;
	ob->dt = dt;
	view3d_loading_fallback_done(PIL_check_seconds_timer() - t);
}

/**
 * Shared by #ED_view3d_draw_offscreen and #view3d_main_region_draw_objects
 *
 * \note \a C and \a grid_unit will be NULL when \a draw_offscreen is set.
 * \note Drawing lamps and opengl render uses this, so dont do grease pencil or view widgets here.
 */
static void view3d_draw_objects(
        const bContext *C,
        Main *bmain,
        Scene *scene, View3D *v3d, ARegion *ar,
        const char **grid_unit,
        const bool do_bgpic, const bool draw_offscreen, GPUFX *fx)
{
	if (bmain == NULL) {
		bmain = CTX_data_main(C);
	}
	RegionView3D *rv3d = ar->regiondata;
	Base *base;
	const bool do_camera_frame = !draw_offscreen;
	const bool draw_grids = !draw_offscreen && (v3d->flag2 & V3D_RENDER_OVERRIDE) == 0;
	const bool draw_floor = (rv3d->view == RV3D_VIEW_USER) || (rv3d->persp != RV3D_ORTHO);
	/* only draw grids after in solid modes, else it hovers over mesh wires */
	const bool draw_grids_after = draw_grids && draw_floor && (v3d->drawtype > OB_WIRE) && fx;
	bool do_composite_xray = false;
	bool xrayclear = true;

	if (!draw_offscreen) {
		ED_region_draw_cb_draw(C, ar, REGION_DRAW_PRE_VIEW);
	}

	if (rv3d->rflag & RV3D_CLIPPING)
		view3d_draw_clipping(rv3d);

	/* set zbuffer after we draw clipping region */
	if (v3d->drawtype > OB_WIRE) {
		v3d->zbuf = true;
	}
	else {
		v3d->zbuf = false;
	}

	/* special case (depth for wire color) */
	if (v3d->drawtype <= OB_WIRE) {
		if (scene->obedit && scene->obedit->type == OB_MESH) {
			Mesh *me = scene->obedit->data;
			if (me->drawflag & ME_DRAWEIGHT) {
				v3d->zbuf = true;
			}
		}
	}

	if (v3d->zbuf) {
		glEnable(GL_DEPTH_TEST);
	}

	/* ortho grid goes first, does not write to depth buffer and doesn't need depth test so it will override
	 * objects if done last */
	if (draw_grids) {
		/* needs to be done always, gridview is adjusted in drawgrid() now, but only for ortho views. */
		rv3d->gridview = ED_view3d_grid_scale(scene, v3d, grid_unit);

		if (!draw_floor) {
			ED_region_pixelspace(ar);
			*grid_unit = NULL;  /* drawgrid need this to detect/affect smallest valid unit... */
			drawgrid(&scene->unit, ar, v3d, grid_unit);
			/* XXX make function? replaces persp(1) */
			glMatrixMode(GL_PROJECTION);
			glLoadMatrixf(rv3d->winmat);
			glMatrixMode(GL_MODELVIEW);
			glLoadMatrixf(rv3d->viewmat);
		}
		else if (!draw_grids_after) {
			drawfloor(scene, rv3d, v3d, grid_unit, true);
		}
	}

	/* important to do before clipping */
	if (do_bgpic) {
		view3d_draw_bgpic_test(scene, ar, v3d, false, do_camera_frame);
	}

	if (rv3d->rflag & RV3D_CLIPPING) {
		ED_view3d_clipping_set(rv3d);
	}

	/* the scene's objects write the SSGI material buffers (overlays drawn after them do not) */
	if (fx) {
		GPU_fx_compositor_ssgi_targets(fx, true);
	}

	/* draw set first */
	if (scene->set) {
		const short dflag = DRAW_CONSTCOLOR | DRAW_SCENESET;
		Scene *sce_iter;
		for (SETLOOPER(scene->set, sce_iter, base)) {
			if (v3d->lay & base->lay) {
				UI_ThemeColorBlend(TH_WIRE, TH_BACK, 0.6f);
				draw_object(bmain, scene, ar, v3d, base, dflag);

				if (base->object->transflag & OB_DUPLI) {
					draw_dupli_objects_color(bmain, scene, ar, v3d, base, dflag, TH_UNDEFINED);
				}
			}
		}

		/* Transp and X-ray afterdraw stuff for sets is done later */
	}


	if (draw_offscreen) {
		for (base = scene->base.first; base; base = base->next) {
			if (v3d->lay & base->lay) {
				/* dupli drawing */
				if (base->object->transflag & OB_DUPLI)
					draw_dupli_objects(bmain, scene, ar, v3d, base);

				draw_object(bmain, scene, ar, v3d, base, 0);
			}
		}
	}
	else {
		unsigned int lay_used = 0;

		/* then draw not selected and the duplis, but skip editmode object */
		view3d_loading_begin_frame(bmain, scene, v3d);
		for (base = scene->base.first; base; base = base->next) {
			lay_used |= base->lay;

			if (v3d->lay & base->lay) {
				if (view3d_loading_skip(base->object)) {
					/* builds in a later frame, see view3d_draw_warmup.c; the selected ones go in the loop below */
					if ((base->flag & SELECT) == 0 && base->object != scene->obedit) {
						draw_object_loading_fallback(bmain, scene, ar, v3d, base);
					}
					continue;
				}
				const double t_loading = PIL_check_seconds_timer();

				/* dupli drawing */
				if (base->object->transflag & OB_DUPLI) {
					draw_dupli_objects(bmain, scene, ar, v3d, base);
				}
				if ((base->flag & SELECT) == 0) {
					if (base->object != scene->obedit)
						draw_object(bmain, scene, ar, v3d, base, 0);
				}
				view3d_loading_done(base->object, PIL_check_seconds_timer() - t_loading);
			}
		}
		view3d_loading_end_frame(ar);

		/* mask out localview */
		v3d->lay_used = lay_used & ((1 << 20) - 1);

		/* draw selected and editmode */
		for (base = scene->base.first; base; base = base->next) {
			if (v3d->lay & base->lay) {
				if (base->object == scene->obedit || (base->flag & SELECT)) {
					if (!view3d_loading_waiting(base->object)) {
						draw_object(bmain, scene, ar, v3d, base, 0);
					}
					else if (base->object != scene->obedit) {
						draw_object_loading_fallback(bmain, scene, ar, v3d, base);
					}
				}
			}
		}
	}

	if (fx) {
		GPU_fx_compositor_ssgi_targets(fx, false);
	}

	/* perspective floor goes last to use scene depth and avoid writing to depth buffer */
	if (draw_grids_after) {
		drawfloor(scene, rv3d, v3d, grid_unit, false);
	}

	/* must be before xray draw which clears the depth buffer */
	if (v3d->flag2 & V3D_SHOW_GPENCIL) {
		wmWindowManager *wm = (C != NULL) ? CTX_wm_manager(C) : NULL;

		/* must be before xray draw which clears the depth buffer */
		if (v3d->zbuf) glDisable(GL_DEPTH_TEST);
		ED_gpencil_draw_view3d(wm, scene, v3d, ar, true);
		if (v3d->zbuf) glEnable(GL_DEPTH_TEST);
	}

	/* transp and X-ray afterdraw stuff */
	if (v3d->afterdraw_transp.first)     view3d_draw_transp(bmain, scene, ar, v3d);

	/* World > Rain aura and lightning bolt, before X-ray clears the depth */
	view3d_draw_rain_effects(scene, v3d, rv3d);
	view3d_draw_gpu_particles(scene, v3d, rv3d);

	/* always do that here to cleanup depth buffers if none needed */
	if (fx) {
		do_composite_xray = v3d->zbuf && (v3d->afterdraw_xray.first || v3d->afterdraw_xraytransp.first);
		GPU_fx_compositor_setup_XRay_pass(fx, do_composite_xray);
	}

	if (v3d->afterdraw_xray.first)       view3d_draw_xray(bmain, scene, ar, v3d, &xrayclear);
	if (v3d->afterdraw_xraytransp.first) view3d_draw_xraytransp(bmain, scene, ar, v3d, xrayclear);

	if (fx && do_composite_xray) {
		GPU_fx_compositor_XRay_resolve(fx);
	}

	if (!draw_offscreen) {
		ED_region_draw_cb_draw(C, ar, REGION_DRAW_POST_VIEW);
	}

	if (rv3d->rflag & RV3D_CLIPPING)
		ED_view3d_clipping_disable();

	/* important to do after clipping */
	if (do_bgpic) {
		view3d_draw_bgpic_test(scene, ar, v3d, true, do_camera_frame);
	}

	if (!draw_offscreen) {
		BIF_draw_manipulator(C);
	}

	/* cleanup */
	if (v3d->zbuf) {
		v3d->zbuf = false;
		glDisable(GL_DEPTH_TEST);
	}

	if ((v3d->flag2 & V3D_RENDER_SHADOW) == 0) {
		GPU_free_images_old(bmain);
	}
	draw_object_profile_flush();
}

static void view3d_main_region_setup_view(
        Scene *scene, View3D *v3d, ARegion *ar, float viewmat[4][4], float winmat[4][4], const rcti *rect)
{
	RegionView3D *rv3d = ar->regiondata;

	ED_view3d_update_viewmat(scene, v3d, ar, viewmat, winmat, rect);

	/* set for opengl */
	glMatrixMode(GL_PROJECTION);
	glLoadMatrixf(rv3d->winmat);
	glMatrixMode(GL_MODELVIEW);
	glLoadMatrixf(rv3d->viewmat);
}

/**
 * Store values from #RegionView3D, set when drawing.
 * This is needed when we draw with to a viewport using a different matrix (offscreen drawing for example).
 *
 * Values set by #ED_view3d_update_viewmat should be handled here.
 */
struct RV3DMatrixStore {
	float winmat[4][4];
	float viewmat[4][4];
	float viewinv[4][4];
	float persmat[4][4];
	float persinv[4][4];
	float viewcamtexcofac[4];
	float pixsize;
};

struct RV3DMatrixStore *ED_view3d_mats_rv3d_backup(struct RegionView3D *rv3d)
{
	struct RV3DMatrixStore *rv3dmat = MEM_mallocN(sizeof(*rv3dmat), __func__);
	copy_m4_m4(rv3dmat->winmat, rv3d->winmat);
	copy_m4_m4(rv3dmat->viewmat, rv3d->viewmat);
	copy_m4_m4(rv3dmat->persmat, rv3d->persmat);
	copy_m4_m4(rv3dmat->persinv, rv3d->persinv);
	copy_m4_m4(rv3dmat->viewinv, rv3d->viewinv);
	copy_v4_v4(rv3dmat->viewcamtexcofac, rv3d->viewcamtexcofac);
	rv3dmat->pixsize = rv3d->pixsize;
	return (void *)rv3dmat;
}

void ED_view3d_mats_rv3d_restore(struct RegionView3D *rv3d, struct RV3DMatrixStore *rv3dmat)
{
	copy_m4_m4(rv3d->winmat, rv3dmat->winmat);
	copy_m4_m4(rv3d->viewmat, rv3dmat->viewmat);
	copy_m4_m4(rv3d->persmat, rv3dmat->persmat);
	copy_m4_m4(rv3d->persinv, rv3dmat->persinv);
	copy_m4_m4(rv3d->viewinv, rv3dmat->viewinv);
	copy_v4_v4(rv3d->viewcamtexcofac, rv3dmat->viewcamtexcofac);
	rv3d->pixsize = rv3dmat->pixsize;
}

void ED_view3d_draw_offscreen_init(Main *bmain, Scene *scene, View3D *v3d)
{
	/* shadow buffers, before we setup matrices */
	GPU_env_preview_begin(v3d);
	if (draw_glsl_material(scene, NULL, v3d, v3d->drawtype))
		gpu_update_lamps_shadows_world(bmain, scene, v3d, NULL);
	GPU_env_preview_end();
}

/*
 * Function to clear the view
 */
static void view3d_main_region_clear(Scene *scene, View3D *v3d, ARegion *ar)
{
	World *preview = GPU_env_preview_active();
	if (preview || (scene->world && (v3d->flag2 & V3D_SHOW_WORLD))) {
		RegionView3D *rv3d = ar->regiondata;
		GPUMaterial *gpumat = GPU_material_world(scene, preview ? preview : scene->world);

		/* calculate full shader for background */
		GPU_material_bind(gpumat, 1, fmod(PIL_check_seconds_timer(), 3600.0), true, rv3d->viewmat, rv3d->viewinv, rv3d->viewcamtexcofac, (v3d->scenelock != 0), rv3d->winmat);

		bool material_not_bound = !GPU_material_bound(gpumat);

		if (material_not_bound) {
			glMatrixMode(GL_PROJECTION);
			glPushMatrix();
			glLoadIdentity();
			glMatrixMode(GL_MODELVIEW);
			glPushMatrix();
			glLoadIdentity();
			glColor4f(0.0f, 0.0f, 0.0f, 1.0f);
		}

		/* Draw world */
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_ALWAYS);
		glBegin(GL_TRIANGLE_STRIP);
		glVertex3f(-1.0, -1.0, 1.0);
		glVertex3f(1.0, -1.0, 1.0);
		glVertex3f(-1.0, 1.0, 1.0);
		glVertex3f(1.0, 1.0, 1.0);
		glEnd();

		if (material_not_bound) {
			glMatrixMode(GL_PROJECTION);
			glPopMatrix();
			glMatrixMode(GL_MODELVIEW);
			glPopMatrix();
		}

		GPU_material_unbind(gpumat);

		/* World Opacity: the theme background over the preview environment */
		if (preview && v3d->env_fade > 0.0f) {
			float col[3];
			UI_GetThemeColor3fv(TH_HIGH_GRAD, col);
			glMatrixMode(GL_PROJECTION);
			glPushMatrix();
			glLoadIdentity();
			glMatrixMode(GL_MODELVIEW);
			glPushMatrix();
			glLoadIdentity();
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			/* color only: the objects are drawn afterwards over the cleared depth */
			glDisable(GL_DEPTH_TEST);
			glColor4f(col[0], col[1], col[2], v3d->env_fade);
			glRectf(-1.0f, -1.0f, 1.0f, 1.0f);
			glDisable(GL_BLEND);
			glMatrixMode(GL_PROJECTION);
			glPopMatrix();
			glMatrixMode(GL_MODELVIEW);
			glPopMatrix();
		}

		glDepthFunc(GL_LEQUAL);
		glDisable(GL_DEPTH_TEST);
	}
	else {
		if (UI_GetThemeValue(TH_SHOW_BACK_GRAD)) {
			glMatrixMode(GL_PROJECTION);
			glPushMatrix();
			glLoadIdentity();
			glMatrixMode(GL_MODELVIEW);
			glPushMatrix();
			glLoadIdentity();

			glEnable(GL_DEPTH_TEST);
			glDepthFunc(GL_ALWAYS);
			glBegin(GL_QUADS);
			UI_ThemeColor(TH_LOW_GRAD);
			glVertex3f(-1.0, -1.0, 1.0);
			glVertex3f(1.0, -1.0, 1.0);
			UI_ThemeColor(TH_HIGH_GRAD);
			glVertex3f(1.0, 1.0, 1.0);
			glVertex3f(-1.0, 1.0, 1.0);
			glEnd();
			glDepthFunc(GL_LEQUAL);
			glDisable(GL_DEPTH_TEST);

			glMatrixMode(GL_PROJECTION);
			glPopMatrix();

			glMatrixMode(GL_MODELVIEW);
			glPopMatrix();
		}
		else {
			UI_ThemeClearColorAlpha(TH_HIGH_GRAD, 1.0f);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		}
	}
}

/* Camera > Game FX lens preview (View3D > Game Preview > Camera Lens): only in camera view,
 * like the depth of field preview. */
#ifdef WITH_GAMEENGINE
/* KX_CompositorFilter.cpp: the game's compositor shaders as C structs (MEM_ allocated). */
extern int KX_CompositorBuildPreviewStages(Scene *scene, GPUFXNodeStage **r_stages);
#endif

/* Game Preview > Compositing: the scene's compositor nodes as the game runs them, rebuilt every
 * redraw (cheap text generation; the compositor only recompiles when a shader text changes). */
static void view3d_fx_node_compositor(GPUFX *fx, Scene *scene, const GPUFXSettings *fx_settings)
{
	GPUFXNodeStage *stages = NULL;
	int num = 0;
#ifdef WITH_GAMEENGINE
	if (fx_settings && (fx_settings->fx_flag & GPU_FX_FLAG_NODE_COMPOSITOR)) {
		num = KX_CompositorBuildPreviewStages(scene, &stages);
	}
#else
	UNUSED_VARS(scene, fx_settings);
#endif
	GPU_fx_compositor_set_node_stages(fx, stages, num);
}

/* RAS_2DFilterManager.h FILTERPASS_CAMERA_LENS: custom passes below it run before the lens. */
#define VIEW3D_FX_FILTERPASS_CAMERA_LENS 23
#define VIEW3D_FX_FILTERPASS_CAMERA_DOF 22

typedef struct View3DFxFilter {
	bActuator *act;
	Object *ob;
	int pass;
	int fixed;  /* act NULL: index of the game's own stage (DOF, then motion blur) */
} View3DFxFilter;

static int view3d_fx_filter_cmp(const void *a, const void *b)
{
	const View3DFxFilter *fa = a, *fb = b;
	if (fa->pass != fb->pass) {
		return (fa->pass > fb->pass) - (fa->pass < fb->pass);
	}
	return (fa->fixed > fb->fixed) - (fa->fixed < fb->fixed);
}

/* Game Preview > 2D Filters: the Custom Filter actuators of the scene's objects (a Text with the
 * shader) by pass number, with the owner's int/float/bool properties as uniforms at their start
 * values, like KX_2DFilter at the first frame. Filters added from Python are not known here. */
static void view3d_fx_2d_filters(GPUFX *fx, Scene *scene, const GPUFXSettings *fx_settings,
                                 GPUFXNodeStage *fixed, int num_fixed)
{
	View3DFxFilter found[GPU_FX_FILTER_MAX * 2];
	int num_found = 0;

	/* the game's own passes (act NULL): its DOF at FILTERPASS_CAMERA_DOF, then the motion blur of
	 * its lens pass, between the custom passes and the lens */
	for (int k = 0; k < num_fixed; k++) {
		found[k].act = NULL;
		found[k].ob = NULL;
		found[k].pass = VIEW3D_FX_FILTERPASS_CAMERA_DOF;
		found[k].fixed = k;
		num_found++;
	}

	if (fx_settings && (fx_settings->fx_flag & GPU_FX_FLAG_2D_FILTERS)) {
		for (Base *base = scene->base.first; base; base = base->next) {
			for (bActuator *act = base->object->actuators.first; act; act = act->next) {
				const bTwoDFilterActuator *f = act->data;
				if (act->type != ACT_2DFILTER || !f || f->type != ACT_2DFILTER_CUSTOMFILTER || !f->text) {
					continue;
				}
				/* the game keeps one filter per pass: the last one converted wins */
				int k;
				for (k = 0; k < num_found && found[k].pass != f->int_arg; k++) {}
				if (k < num_found && !found[k].act) {
					/* reserved for the DOF */
					continue;
				}
				if (k == num_found) {
					if (num_found == ARRAY_SIZE(found)) {
						continue;
					}
					num_found++;
				}
				found[k].act = act;
				found[k].ob = base->object;
				found[k].pass = f->int_arg;
				found[k].fixed = 0;
			}
		}
		qsort(found, num_found, sizeof(*found), view3d_fx_filter_cmp);
	}

	GPUFXNodeStage *stages = num_found ? MEM_callocN(sizeof(*stages) * num_found, __func__) : NULL;
	int num_before = 0;
	for (int i = 0; i < num_found; i++) {
		GPUFXNodeStage *st = &stages[i];
		if (!found[i].act) {
			*st = fixed[found[i].fixed];
			num_before++;
			continue;
		}
		const bTwoDFilterActuator *f = found[i].act->data;
		st->shader = txt_to_buf(f->text);
		if (!st->shader) {
			st->shader = BLI_strdup("");
		}
		int num_props = 0;
		for (bProperty *prop = found[i].ob->prop.first; prop; prop = prop->next) {
			num_props += ELEM(prop->type, GPROP_BOOL, GPROP_INT, GPROP_FLOAT);
		}
		if (num_props) {
			st->uniforms = MEM_callocN(sizeof(*st->uniforms) * num_props, __func__);
			for (bProperty *prop = found[i].ob->prop.first; prop; prop = prop->next) {
				GPUFXNodeUniform *u;
				if (!ELEM(prop->type, GPROP_BOOL, GPROP_INT, GPROP_FLOAT)) {
					continue;
				}
				u = &st->uniforms[st->num_uniforms++];
				BLI_strncpy(u->name, prop->name, sizeof(u->name));
				u->size = 1;
				u->is_int = prop->type != GPROP_FLOAT;
				if (prop->type == GPROP_FLOAT) {
					u->value[0] = *(float *)&prop->data;
				}
				else {
					u->ivalue = prop->data;
				}
			}
		}
		if (found[i].pass < VIEW3D_FX_FILTERPASS_CAMERA_LENS) {
			num_before++;
		}
	}
	GPU_fx_compositor_set_filter_stages(fx, stages, num_found, num_before);
}

#ifdef WITH_GAMEENGINE
/* KX_2DFilterManager.cpp: the text of the game's DOF pass (RAS_CameraDof2DFilter.glsl). */
extern const char *KX_CameraDofPreviewShader(void);
#endif

/* Distance along the camera axis to the nearest object (not the camera) whose bool/int/float
 * property `name` is not zero, like KX_Camera::FindPropertyFocus; false when there is none. */
static bool view3d_fx_dof_property_focus(Scene *scene, Object *camera, const char *name, const float fwd[3],
                                         float *r_dist, float r_pos[3])
{
	float best = FLT_MAX;
	bool found = false;
	for (Base *base = scene->base.first; base; base = base->next) {
		Object *ob = base->object;
		/* the game searches the active objects: those on the scene's visible layers */
		bProperty *prop = (ob != camera && (base->lay & scene->lay)) ? BKE_bproperty_object_get(ob, name) : NULL;
		if (!prop || !ELEM(prop->type, GPROP_BOOL, GPROP_INT, GPROP_FLOAT) ||
		    (prop->type == GPROP_FLOAT ? *(float *)&prop->data == 0.0f : prop->data == 0))
		{
			continue;
		}
		const float d2 = len_squared_v3v3(ob->obmat[3], camera->obmat[3]);
		if (d2 < best) {
			float rel[3];
			best = d2;
			sub_v3_v3v3(rel, ob->obmat[3], camera->obmat[3]);
			*r_dist = dot_v3v3(rel, fwd);
			copy_v3_v3(r_pos, ob->obmat[3]);
			found = true;
		}
	}
	return found;
}

/* The game's focus at rest (KX_Camera::UpdateGameFX): distance along the view axis and the point
 * it is taken from. Manual and Auto (no physics ray here) use the manual distance. */
static float view3d_fx_camera_focus(Scene *scene, Object *ob, float r_pos[3])
{
	const Camera *ca = ob->data;
	const CameraGameFX *gfx = &ca->gamefx;
	float fwd[3], focus = ca->gpu_dof.focus_distance;
	bool found = false;
	normalize_v3_v3(fwd, ob->obmat[2]);
	negate_v3(fwd);
	if (gfx->focus_mode == CAM_FOCUS_OBJECT && ca->dof_ob) {
		float rel[3];
		sub_v3_v3v3(rel, ca->dof_ob->obmat[3], ob->obmat[3]);
		focus = dot_v3v3(rel, fwd);
		copy_v3_v3(r_pos, ca->dof_ob->obmat[3]);
		found = true;
	}
	else if (gfx->focus_mode == CAM_FOCUS_PROPERTY && gfx->focus_prop[0]) {
		found = view3d_fx_dof_property_focus(scene, ob, gfx->focus_prop, fwd, &focus, r_pos);
	}
	if (!found) {
		madd_v3_v3v3fl(r_pos, ob->obmat[3], fwd, focus);
	}
	return max_ff(focus, ca->clipsta);
}

/* Game Preview > Camera DOF: the game's DOF pass (KX_2DFilterManager::UpdateCameraFX) with the
 * camera at rest. The focus is Manual's distance, the DOF Object or the Property object's; Auto
 * has no physics ray here and uses the manual distance, as the game does before its first hit.
 * The full resolution gather of the web build (no half resolution passes). Camera view only. */
static bool view3d_fx_camera_dof(Scene *scene, ARegion *ar, View3D *v3d, RegionView3D *rv3d, bool offscreen,
                                 GPUFXNodeStage *r_stage)
{
#ifdef WITH_GAMEENGINE
	Object *ob = v3d->camera;
	if (rv3d->persp != RV3D_CAMOB || !ob || ob->type != OB_CAMERA) {
		return false;
	}
	const Camera *ca = ob->data;
	const CameraGameFX *gfx = &ca->gamefx;
	if (!(gfx->flag & CAM_GFX_DOF) || gfx->dof_blur <= 0.0f) {
		return false;
	}

	float focus_pos[3];
	const float focus = view3d_fx_camera_focus(scene, ob, focus_pos);

	/* The blur radius is in game pixels: scale it to the camera frame on screen. */
	float scale = 1.0f;
	float frame[4] = {0.0f, 0.0f, 1.0f, 1.0f};
	if (!offscreen) {
		rctf border;
		const float res_x = (float)(scene->r.xsch * scene->r.size) / 100.0f;
		const float reg_x = max_ff((float)ar->winx, 1.0f), reg_y = max_ff((float)ar->winy, 1.0f);
		ED_view3d_calc_camera_border(scene, ar, v3d, rv3d, &border, false);
		if (res_x > 0.0f) {
			scale = BLI_rctf_size_x(&border) / res_x;
		}
		/* the camera frame in the region, in uv: the cat eye centers on it, not on the region */
		frame[0] = border.xmin / reg_x;
		frame[1] = border.ymin / reg_y;
		frame[2] = max_ff(BLI_rctf_size_x(&border) / reg_x, 1e-3f);
		frame[3] = max_ff(BLI_rctf_size_y(&border) / reg_y, 1e-3f);
	}

	static const float rings[3] = {2.0f, 3.0f, 5.0f};
	float fx[24] = {0.0f};
	fx[0] = focus;
	fx[1] = gfx->focus_range;
	fx[2] = ca->clipsta;
	fx[3] = ca->clipend;
	fx[4] = gfx->dof_blur * scale;
	fx[5] = rings[CLAMPIS(gfx->dof_quality, 0, 2)];
	fx[6] = (gfx->flag & CAM_GFX_CATEYE_BOKEH) ? gfx->cateye_strength : 0.0f;
	fx[7] = (ca->type == CAM_ORTHO) ? 0.0f : 1.0f;
	fx[9] = 0.5f;
	fx[10] = 0.5f;
	fx[20] = (float)ca->gpu_dof.num_blades;

	memset(r_stage, 0, sizeof(*r_stage));
	/* GLSL 1.20 here (the game compiles it as 3.30) */
	r_stage->shader = BLI_sprintfN("#define texture texture2D\n#define DOF_PREVIEW_FRAME\n%s",
	                               KX_CameraDofPreviewShader());
	r_stage->uniforms = MEM_callocN(sizeof(*r_stage->uniforms) * 7, __func__);
	r_stage->num_uniforms = 7;
	BLI_strncpy(r_stage->uniforms[6].name, "dof_frame", sizeof(r_stage->uniforms[6].name));
	r_stage->uniforms[6].size = 4;
	copy_v4_v4(r_stage->uniforms[6].value, frame);
	for (int k = 0; k < 6; k++) {
		GPUFXNodeUniform *u = &r_stage->uniforms[k];
		BLI_snprintf(u->name, sizeof(u->name), "ge_CameraFX[%d]", k);
		u->size = 4;
		copy_v4_v4(u->value, &fx[k * 4]);
	}
	return true;
#else
	UNUSED_VARS(scene, ar, v3d, rv3d, offscreen, r_stage);
	return false;
#endif
}

#ifdef WITH_GAMEENGINE
/* KX_2DFilterManager.cpp: the game's lens pass (lens library + RAS_CameraLens2DFilter.glsl). */
extern const char *KX_CameraLensPreviewShader(void);
#endif

/* What the last draw of a view saw, like KX_2DFilterManager::m_prevViewProj and KX_Camera's motion:
 * per region and per on screen / offscreen (their matrices differ). */
typedef struct View3DFxMotion {
	const RegionView3D *rv3d;
	bool offscreen;
	const Object *camera;
	float persmat[4][4];
	float campos[3];
	double time;
	float speed;
	bool settling;  /* on screen, its last draw still showed a trail */
} View3DFxMotion;

static View3DFxMotion view3d_fx_motion[8];
static int view3d_fx_motion_next;
static wmTimer *view3d_fx_motion_timer;
#define VIEW3D_FX_MOTION_STEP 0.04

/* Game Preview > TAA, per region on screen: the history of RAS_2DFilterManager::PrepareTaaHistory /
 * CommitTaaHistory (the texture itself lives in the region's compositor). */
typedef struct View3DFxTaa {
	const RegionView3D *rv3d;
	const GPUFX *fx;
	int size[2];
	int frame;                /* Halton index of this draw */
	float jitter[2];          /* of this draw, in pixels */
	float prev_jitter[2];     /* of the history */
	float prev_persmat[4][4]; /* jittered view-projection the history was drawn with */
	float base_persmat[4][4]; /* without jitter, last draw: notices a still view */
	float winmat[4][4];       /* this draw's jittered projection */
	bool valid;               /* the history holds the last draw */
	bool active;              /* this draw jitters */
	bool was_active;
	int settle;               /* redraws left to converge */
	double time;
} View3DFxTaa;

static View3DFxTaa view3d_fx_taa[8];
static int view3d_fx_taa_next;
/* game: RAS_2DFilterManager m_taaPhases; redraws to converge with the still weight 0.08 */
#define VIEW3D_FX_TAA_PHASES 8
#define VIEW3D_FX_TAA_SETTLE 24

/* Game Preview > SSGI: the temporal resolve averages the rotated rays of the redraws (the game's
 * frames, weight 0.1); with the view still a few more redraws let it converge. */
typedef struct View3DFxSSGI {
	const RegionView3D *rv3d;
	float persmat[4][4];
	int settle;
	double time;
	bool active;
} View3DFxSSGI;

static View3DFxSSGI view3d_fx_ssgi_state[8];
static int view3d_fx_ssgi_next;
#define VIEW3D_FX_SSGI_SETTLE 32

static void view3d_fx_ssgi_settle(RegionView3D *rv3d, bool active)
{
	View3DFxSSGI *s = NULL;
	if (!rv3d) {
		return;
	}
	for (int i = 0; i < ARRAY_SIZE(view3d_fx_ssgi_state) && !s; i++) {
		if (view3d_fx_ssgi_state[i].rv3d == rv3d) {
			s = &view3d_fx_ssgi_state[i];
		}
	}
	if (!s) {
		if (!active) {
			return;
		}
		s = &view3d_fx_ssgi_state[view3d_fx_ssgi_next];
		view3d_fx_ssgi_next = (view3d_fx_ssgi_next + 1) % ARRAY_SIZE(view3d_fx_ssgi_state);
		memset(s, 0, sizeof(*s));
		s->rv3d = rv3d;
	}
	const double now = PIL_check_seconds_timer();
	/* as the TAA: again after the view moved or an edit after it rested, never endless */
	if (!s->active || !equals_m4m4(s->persmat, rv3d->persmat) || (s->settle == 0 && now - s->time > 0.25)) {
		s->settle = VIEW3D_FX_SSGI_SETTLE;
	}
	else if (s->settle > 0) {
		s->settle--;
	}
	copy_m4_m4(s->persmat, rv3d->persmat);
	s->time = now;
	s->active = active;
}

/* The view stopped but its last draw still shows the trail (or the TAA still converges): a few
 * redraws let it settle like the game's next frames. The window manager is replaced on file load
 * (its timers with it). */
static void view3d_fx_motion_redraw(void)
{
	/* one timer for every view: on while any of them, drawn lately, still settles */
	const double now = PIL_check_seconds_timer();
	bool settling = false;
	for (int i = 0; i < ARRAY_SIZE(view3d_fx_motion); i++) {
		const View3DFxMotion *m = &view3d_fx_motion[i];
		settling |= m->rv3d && m->settling && now - m->time < 1.0;
	}
	for (int i = 0; i < ARRAY_SIZE(view3d_fx_taa); i++) {
		const View3DFxTaa *a = &view3d_fx_taa[i];
		settling |= a->rv3d && a->active && a->settle > 0 && now - a->time < 1.0;
	}
	for (int i = 0; i < ARRAY_SIZE(view3d_fx_ssgi_state); i++) {
		const View3DFxSSGI *s = &view3d_fx_ssgi_state[i];
		settling |= s->rv3d && s->active && s->settle > 0 && now - s->time < 1.0;
	}
	wmWindowManager *wm = G_MAIN ? G_MAIN->wm.first : NULL;
	wmTimer *wt = view3d_fx_motion_timer;
	const bool ours = wt && wm && BLI_findindex(&wm->timers, wt) != -1 && wt->event_type == TIMERNOTIFIER &&
	                  POINTER_AS_UINT(wt->customdata) == (NC_SPACE | ND_SPACE_VIEW3D) &&
	                  wt->timestep == VIEW3D_FX_MOTION_STEP;
	if (!ours) {
		view3d_fx_motion_timer = NULL;
	}
	if (settling && !view3d_fx_motion_timer && wm) {
		view3d_fx_motion_timer = WM_event_add_timer_notifier(wm, NULL, NC_SPACE | ND_SPACE_VIEW3D,
		                                                     VIEW3D_FX_MOTION_STEP);
	}
	else if (!settling && view3d_fx_motion_timer) {
		WM_event_remove_timer_notifier(wm, NULL, view3d_fx_motion_timer);
		view3d_fx_motion_timer = NULL;
	}
}

/* A view drawn without the effect (off, out of camera view) settles no more; it is set again below. */
static void view3d_fx_motion_forget(const RegionView3D *rv3d)
{
	for (int i = 0; i < ARRAY_SIZE(view3d_fx_taa); i++) {
		if (view3d_fx_taa[i].rv3d == rv3d) {
			view3d_fx_taa[i].was_active = view3d_fx_taa[i].active;
			view3d_fx_taa[i].active = false;
		}
	}
	for (int i = 0; i < ARRAY_SIZE(view3d_fx_motion); i++) {
		if (view3d_fx_motion[i].rv3d == rv3d && !view3d_fx_motion[i].offscreen) {
			view3d_fx_motion[i].settling = false;
		}
	}
}

/* Game Preview > Camera Motion Blur: Directional Blur (reprojection from this draw's matrices to the
 * last draw's, KX_2DFilterManager::UpdateCameraFX) and Speed Blur (the camera object's speed) of the
 * game's lens pass, as a stage before the lens (which draws the chromatic aberration, vignette and
 * fisheye of that same pass). Camera view only; the view's own redraws are the frames. */
static bool view3d_fx_camera_motion(Scene *scene, View3D *v3d, RegionView3D *rv3d, bool offscreen,
                                    GPUFXNodeStage *r_stage)
{
#ifdef WITH_GAMEENGINE
	Object *ob = v3d->camera;
	if (rv3d->persp != RV3D_CAMOB || !ob || ob->type != OB_CAMERA) {
		return false;
	}
	const Camera *ca = ob->data;
	const CameraGameFX *gfx = &ca->gamefx;
	const bool use_dir = (gfx->flag & CAM_GFX_DIRBLUR) && gfx->dirblur_strength > 0.0f;
	const bool use_speed = (gfx->flag & CAM_GFX_SPEEDBLUR) && gfx->speedblur_strength > 0.0f;
	if (!use_dir && !use_speed) {
		return false;
	}

	View3DFxMotion *m = NULL;
	for (int i = 0; i < ARRAY_SIZE(view3d_fx_motion) && !m; i++) {
		if (view3d_fx_motion[i].rv3d == rv3d && view3d_fx_motion[i].offscreen == offscreen) {
			m = &view3d_fx_motion[i];
		}
	}
	const double now = PIL_check_seconds_timer();
	const bool history = m && m->camera == ob;
	if (!m) {
		m = &view3d_fx_motion[view3d_fx_motion_next];
		view3d_fx_motion_next = (view3d_fx_motion_next + 1) % ARRAY_SIZE(view3d_fx_motion);
		m->rv3d = rv3d;
		m->offscreen = offscreen;
	}

	bool moved = false;
	float reproject[4][4];
	unit_m4(reproject);
	float fps_scale = 1.0f;
	if (history) {
		for (int i = 0; i < 16 && !moved; i++) {
			moved = fabsf((&rv3d->persmat[0][0])[i] - (&m->persmat[0][0])[i]) > 1e-6f;
		}
		float inv[4][4];
		if (invert_m4_m4(inv, rv3d->persmat)) {
			mul_m4_m4m4(reproject, m->persmat, inv);
		}
		const double delta = now - m->time;
		if (delta > 0.0) {
			fps_scale = CLAMPIS((float)((1.0 / 60.0) / delta), 0.25f, 2.0f);
		}
		/* KX_Camera::UpdateMotion: speed smoothed over ~0.1 s */
		const float dt = min_ff(max_ff((float)delta, 0.0f), 0.25f);
		if (dt > 0.0f) {
			const float speed = len_v3v3(ob->obmat[3], m->campos) / dt;
			const float k = min_ff(1.0f, dt * 10.0f);
			m->speed += (speed - m->speed) * k;
		}
	}
	else {
		m->speed = 0.0f;
	}
	copy_m4_m4(m->persmat, rv3d->persmat);
	copy_v3_v3(m->campos, ob->obmat[3]);
	m->camera = ob;
	m->time = now;

	const float speed_factor = min_ff(m->speed / max_ff(gfx->speedblur_max_speed, 0.1f), 1.0f);
	const bool dir_blur = use_dir && moved;
	const bool speed_blur = use_speed && speed_factor > 1e-3f;
	if (!offscreen) {
		m->settling = dir_blur || speed_blur;
	}
	if (!dir_blur && !speed_blur) {
		return false;
	}

	/* the focus point on screen (bottom-up uv of this buffer), as KX_Camera::m_focusScreen */
	float focus_pos[3], focus_uv[2] = {0.5f, 0.5f};
	const float focus = view3d_fx_camera_focus(scene, ob, focus_pos);
	float clip[4];
	copy_v3_v3(clip, focus_pos);
	clip[3] = 1.0f;
	mul_m4_v4(rv3d->persmat, clip);
	if (clip[3] > 1e-4f) {
		focus_uv[0] = clip[0] / clip[3] * 0.5f + 0.5f;
		focus_uv[1] = clip[1] / clip[3] * 0.5f + 0.5f;
	}

	float fx[40] = {0.0f};
	fx[0] = focus;
	fx[1] = gfx->focus_range;
	fx[2] = ca->clipsta;
	fx[3] = ca->clipend;
	fx[7] = (ca->type == CAM_ORTHO) ? 0.0f : 1.0f;
	fx[8] = speed_blur ? gfx->speedblur_strength * speed_factor : 0.0f;
	fx[9] = focus_uv[0];
	fx[10] = focus_uv[1];
	fx[11] = (gfx->flag & CAM_GFX_BLUR_PROTECT) ? 1.0f : 0.0f;
	if (dir_blur) {
		fx[12] = gfx->dirblur_strength * 2.0f * fps_scale;
		fx[13] = gfx->dirblur_max;
		for (int c = 0; c < 4; c++) {
			copy_v4_v4(&fx[24 + c * 4], reproject[c]);
		}
	}
	/* chromatic aberration, vignette, fisheye and grain stay 0: the lens draws them */

	memset(r_stage, 0, sizeof(*r_stage));
	/* GLSL 1.20 here (the game compiles it as 3.30) */
	r_stage->shader = BLI_sprintfN("#define texture texture2D\n%s", KX_CameraLensPreviewShader());
	r_stage->uniforms = MEM_callocN(sizeof(*r_stage->uniforms) * 10, __func__);
	r_stage->num_uniforms = 10;
	for (int k = 0; k < 10; k++) {
		GPUFXNodeUniform *u = &r_stage->uniforms[k];
		BLI_snprintf(u->name, sizeof(u->name), "ge_CameraFX[%d]", k);
		u->size = 4;
		copy_v4_v4(u->value, &fx[k * 4]);
	}
	return true;
#else
	UNUSED_VARS(scene, v3d, rv3d, offscreen, r_stage);
	return false;
#endif
}

#ifdef WITH_GAMEENGINE
/* KX_2DFilterManager.cpp: the text of the game's TAA pass (RAS_TAA2DFilter.glsl). */
extern const char *KX_TAAPreviewShader(void);
#endif

/* RAS_2DFilterManager::TaaJitterOfFrame: Halton (2, 3) from index 1, in pixels around 0. */
static void view3d_fx_taa_jitter(int frame, float r_jitter[2])
{
	const int index = (frame % VIEW3D_FX_TAA_PHASES) + 1;
	const int bases[2] = {2, 3};
	for (int axis = 0; axis < 2; axis++) {
		float f = 1.0f, r = 0.0f;
		for (int i = index; i > 0; i /= bases[axis]) {
			f /= (float)bases[axis];
			r += f * (float)(i % bases[axis]);
		}
		r_jitter[axis] = r - 0.5f;
	}
}

/* Game Preview > TAA (on screen, scene's TAA on): the game's TAA pass between its DOF and its lens
 * pass. This draw is jittered (view3d_fx_taa_begin) and blends into the region's history. */
static bool view3d_fx_taa_stage(Scene *scene, ARegion *ar, RegionView3D *rv3d, const GPUFX *fx,
                                GPUFXNodeStage *r_stage)
{
#ifdef WITH_GAMEENGINE
	if (!scene->scenefx_settings.use_taa || ar->winx < 2 || ar->winy < 2) {
		return false;
	}
	View3DFxTaa *a = NULL;
	for (int i = 0; i < ARRAY_SIZE(view3d_fx_taa) && !a; i++) {
		if (view3d_fx_taa[i].rv3d == rv3d) {
			a = &view3d_fx_taa[i];
		}
	}
	if (!a) {
		a = &view3d_fx_taa[view3d_fx_taa_next];
		view3d_fx_taa_next = (view3d_fx_taa_next + 1) % ARRAY_SIZE(view3d_fx_taa);
		memset(a, 0, sizeof(*a));
		a->rv3d = rv3d;
	}
	/* history of another compositor or size, or a draw without TAA in between */
	if (!a->was_active || a->fx != fx || a->size[0] != ar->winx || a->size[1] != ar->winy) {
		a->valid = false;
	}
	a->fx = fx;
	a->size[0] = ar->winx;
	a->size[1] = ar->winy;

	/* converge again after the view moved, or on a redraw (an edit) after it converged and rested;
	 * a pause while converging (slow draws) does not restart it, so the redraws always end */
	const double now = PIL_check_seconds_timer();
	if (!a->valid || !equals_m4m4(a->base_persmat, rv3d->persmat) || (a->settle == 0 && now - a->time > 0.25)) {
		a->settle = VIEW3D_FX_TAA_SETTLE;
	}
	else if (a->settle > 0) {
		a->settle--;
	}
	copy_m4_m4(a->base_persmat, rv3d->persmat);
	a->time = now;

	/* KX_RenderPipeline: offset(0, 3) = 2 jx / width on the left of the projection */
	view3d_fx_taa_jitter(a->frame, a->jitter);
	copy_m4_m4(a->winmat, rv3d->winmat);
	const float tx = 2.0f * a->jitter[0] / (float)ar->winx, ty = 2.0f * a->jitter[1] / (float)ar->winy;
	for (int c = 0; c < 4; c++) {
		a->winmat[c][0] += tx * a->winmat[c][3];
		a->winmat[c][1] += ty * a->winmat[c][3];
	}
	a->active = true;

	float invproj[4][4];
	invert_m4_m4(invproj, a->winmat);
	/* RAS_2DFilter.cpp: {valid, sharpen, weight still, weight moving} */
	const float params[4] = {a->valid ? 1.0f : 0.0f, scene->scenefx_settings.taa_sharpen, 0.08f, 0.25f};
	const float jitter[4] = {a->jitter[0], a->jitter[1], a->prev_jitter[0], a->prev_jitter[1]};

	memset(r_stage, 0, sizeof(*r_stage));
	r_stage->shader = BLI_sprintfN("uniform vec2 ge_FragOrigin;\n"
	                               "#define TAA_FRAG_COORD (gl_FragCoord.xy - ge_FragOrigin)\n%s",
	                               KX_TAAPreviewShader());
	r_stage->history = true;
	r_stage->num_uniforms = 5;
	r_stage->uniforms = MEM_callocN(sizeof(*r_stage->uniforms) * r_stage->num_uniforms, __func__);
	GPUFXNodeUniform *u = r_stage->uniforms;
	BLI_strncpy(u[0].name, "ge_TAAJitter", sizeof(u[0].name));
	u[0].size = 4;
	copy_v4_v4(u[0].value, jitter);
	BLI_strncpy(u[1].name, "ge_TAAParams", sizeof(u[1].name));
	u[1].size = 4;
	copy_v4_v4(u[1].value, params);
	BLI_strncpy(u[2].name, "ge_TAAHistoryViewProj", sizeof(u[2].name));
	u[2].size = 16;
	memcpy(u[2].value, a->valid ? a->prev_persmat : rv3d->persmat, sizeof(float[16]));
	BLI_strncpy(u[3].name, "unfinvviewmat", sizeof(u[3].name));
	u[3].size = 16;
	memcpy(u[3].value, rv3d->viewinv, sizeof(float[16]));
	BLI_strncpy(u[4].name, "unfinvprojmat", sizeof(u[4].name));
	u[4].size = 16;
	memcpy(u[4].value, invproj, sizeof(float[16]));
	return true;
#else
	UNUSED_VARS(scene, ar, rv3d, fx, r_stage);
	return false;
#endif
}

static View3DFxTaa *view3d_fx_taa_find_active(const RegionView3D *rv3d)
{
	for (int i = 0; i < ARRAY_SIZE(view3d_fx_taa); i++) {
		if (view3d_fx_taa[i].rv3d == rv3d && view3d_fx_taa[i].active) {
			return &view3d_fx_taa[i];
		}
	}
	return NULL;
}

/* After the compositor is set up: the objects and the post process of this draw use the jittered
 * projection; view3d_fx_taa_end gives the plain one back to what is drawn after the composite. */
static void view3d_fx_taa_begin(wmWindow *win, Scene *scene, ARegion *ar, View3D *v3d)
{
	View3DFxTaa *a = view3d_fx_taa_find_active(ar->regiondata);
	if (a) {
		ED_view3d_draw_setup_view(win, scene, ar, v3d, NULL, a->winmat, NULL);
	}
}

static void view3d_fx_taa_end(wmWindow *win, Scene *scene, ARegion *ar, View3D *v3d, const GPUFX *fx)
{
	RegionView3D *rv3d = ar->regiondata;
	View3DFxTaa *a = view3d_fx_taa_find_active(rv3d);
	if (!a) {
		return;
	}
	/* the history now holds this draw, if the compositor kept it */
	a->valid = GPU_fx_compositor_history_kept(fx);
	copy_m4_m4(a->prev_persmat, rv3d->persmat);
	copy_v2_v2(a->prev_jitter, a->jitter);
	a->frame++;
	ED_view3d_draw_setup_view(win, scene, ar, v3d, NULL, NULL, NULL);
}

#ifdef WITH_GAMEENGINE
/* KX_2DFilterManager.cpp: the game's Native SSGI passes (RAS_SSGI2DFilter / RAS_SSGIImage2DFilter). */
extern void KX_SSGIPreviewShaders(const char **r_trace, const char **r_image, const char **r_resolve);
#endif

/* KX_Scene: an "ae_ssgi_*" scene setting, any number type. */
static float view3d_fx_ssgi_setting(Scene *scene, const char *name, float fallback)
{
	IDProperty *prop = IDP_GetPropertyFromGroup(scene->id.properties, name);
	float value = fallback;
	if (prop) {
		value = prop->type == IDP_FLOAT ? IDP_Float(prop) : prop->type == IDP_DOUBLE ? (float)IDP_Double(prop) :
		        prop->type == IDP_INT ? (float)IDP_Int(prop) : fallback;
	}
	return isfinite(value) ? value : fallback;
}

/* Game Preview > SSGI: the scene's Native SSGI with the values KX_Scene gives the game's filter.
 * Only Material shading: the materials write the SSGI buffers there (Solid writes none). */
static void view3d_fx_ssgi(GPUFX *fx, Scene *scene, View3D *v3d, RegionView3D *rv3d,
                           const GPUFXSettings *fx_settings)
{
#ifdef WITH_GAMEENGINE
	const int slot = (fx_settings && (fx_settings->fx_flag & GPU_FX_FLAG_SSGI) && v3d->drawtype == OB_MATERIAL) ?
	                 GPU_material_ssgi_slot(scene) : 0;
	view3d_fx_ssgi_settle(rv3d, slot != 0);
	if (!slot) {
		GPU_fx_compositor_set_ssgi(fx, NULL);
		return;
	}
	GPUFXSSGISettings s;
	KX_SSGIPreviewShaders(&s.trace_shader, &s.image_shader, &s.resolve_shader);
	s.slot = slot;
	s.divisor = (int)CLAMPIS(view3d_fx_ssgi_setting(scene, "ae_ssgi_divisor", 2), 1, 4);
	s.params[0] = CLAMPIS(view3d_fx_ssgi_setting(scene, "ae_ssgi_radius", 3), 0.01f, 100.0f);
	s.params[1] = CLAMPIS(view3d_fx_ssgi_setting(scene, "ae_ssgi_strength", 1), 0.0f, 4.0f);
	s.params[2] = CLAMPIS(view3d_fx_ssgi_setting(scene, "ae_ssgi_thickness", 0.1f), 0.001f, 10.0f);
	s.params[3] = (float)(int)CLAMPIS(view3d_fx_ssgi_setting(scene, "ae_ssgi_rays", 4), 1, 16);
	s.params[4] = (float)(int)CLAMPIS(view3d_fx_ssgi_setting(scene, "ae_ssgi_steps", 8), 2, 32);
	s.params[5] = (float)(slot - 1);
	s.params[6] = (float)s.divisor;
	s.params[7] = (float)(int)CLAMPIS(view3d_fx_ssgi_setting(scene, "ae_ssgi_denoise", 1), 0, 2);
	s.display[0] = scene->view_settings.exposure;
	s.display[1] = scene->view_settings.gamma;
	s.display[2] = 0.0f;
	s.display[3] = BKE_scene_check_color_management_enabled(scene) ? 1.0f : 0.0f;
	if (STREQ(scene->view_settings.view_transform, "Filmic")) {
		const char *look = scene->view_settings.look;
		s.display[2] = strstr(look, "Very Low Contrast") ? 1.10f : strstr(look, "Medium Low Contrast") ? 1.45f :
		               strstr(look, "Low Contrast") ? 1.30f : strstr(look, "Very High Contrast") ? 2.25f :
		               strstr(look, "Medium High Contrast") ? 1.80f : strstr(look, "High Contrast") ? 2.00f : 1.60f;
	}
	GPU_fx_compositor_set_ssgi(fx, &s);
#else
	UNUSED_VARS(scene, v3d, fx_settings);
	GPU_fx_compositor_set_ssgi(fx, NULL);
#endif
}

/* Camera or editor view inside a water volume (Water + Underwater material, Object > Water Volume Depth):
 * fills the 8 vec4 of the Underwater filter (layout in RAS_Underwater2DFilter.glsl). The surface is the flat
 * top of the box, the waves only widen the crest limit. Lens drops are a game only effect. */
static bool view3d_underwater_data(Scene *scene, View3D *v3d, RegionView3D *rv3d, float data[8][4])
{
	if (!STREQ(scene->r.engine, RE_engine_id_BLENDER_GAME) || !draw_glsl_material(scene, NULL, v3d, v3d->drawtype)) {
		return false;
	}
	const float *cam = rv3d->viewinv[3];
	Material *found = NULL;
	float best_level = 0.0f, best_slope[2] = {0.0f, 0.0f};

	for (Base *base = scene->base.first; base; base = base->next) {
		Object *ob = base->object;
		if (!(base->lay & v3d->lay) || ob->type != OB_MESH || (ob->restrictflag & OB_RESTRICT_VIEW)) {
			continue;
		}
		Material *water = NULL;
		for (short i = 1; i <= ob->totcol && !water; i++) {
			Material *ma = give_current_material(ob, i);
			if (ma && (ma->game.flag & GEMAT_WATER) && (ma->game.flag & GEMAT_UNDERWATER)) {
				water = ma;
			}
		}
		const BoundBox *bb = water ? BKE_mesh_boundbox_get(ob) : NULL;
		if (!bb) {
			continue;
		}
		float imat[4][4], local[3];
		invert_m4_m4(imat, ob->obmat);
		mul_v3_m4v3(local, imat, cam);
		const float top = bb->vec[6][2];
		if (local[0] < bb->vec[0][0] || local[0] > bb->vec[6][0] || local[1] < bb->vec[0][1] ||
		    local[1] > bb->vec[6][1] || local[2] < top - ob->water_volume_depth)
		{
			continue;
		}
		float point[3] = {local[0], local[1], top}, normal[3];
		mul_m4_v3(ob->obmat, point);
		cross_v3_v3v3(normal, ob->obmat[0], ob->obmat[1]);
		if (fabsf(normal[2]) < 1e-6f || cam[2] > point[2] + water->game.water_wave_height + 0.5f) {
			continue;
		}
		if (!found || point[2] > best_level) {
			found = water;
			best_level = point[2];
			best_slope[0] = -normal[0] / normal[2];
			best_slope[1] = -normal[1] / normal[2];
		}
	}
	if (!found) {
		return false;
	}

	const GameSettings *game = &found->game;
	memset(data, 0, sizeof(float) * 32);
	memcpy(data, rv3d->viewinv, sizeof(float) * 16);
	data[4][0] = best_slope[0];
	data[4][1] = best_slope[1];
	data[4][2] = best_level;
	data[4][3] = best_level + game->water_wave_height;
	copy_v3_v3(data[5], (game->flag & GEMAT_WATER_FOG) ? game->water_fog_color : game->water_depth_color);
	data[5][3] = max_ff(game->water_visibility_distance, 0.1f);
	data[6][0] = game->water_distortion;
	data[6][1] = (float)fmod(PIL_check_seconds_timer(), 10000.0);
	data[6][2] = cam[0];
	data[6][3] = cam[1];
	data[7][0] = game->water_caustics_strength;
	data[7][1] = game->water_caustics_scale;
	data[7][2] = game->water_dust;
	return true;
}

static void view3d_fx_camera_lens(GPUFX *fx, Scene *scene, ARegion *ar, View3D *v3d, RegionView3D *rv3d,
                                  const GPUFXSettings *fx_settings, bool offscreen)
{
	float params[4];
	if (!fx) {
		return;
	}
	view3d_fx_node_compositor(fx, scene, fx_settings);
	GPUFXNodeStage fixed[3];
	view3d_fx_ssgi(fx, scene, v3d, offscreen ? NULL : rv3d, fx_settings);
	int num_fixed = 0;
	if (fx_settings && (fx_settings->fx_flag & GPU_FX_FLAG_CAMERA_DOF) &&
	    view3d_fx_camera_dof(scene, ar, v3d, rv3d, offscreen, &fixed[num_fixed]))
	{
		num_fixed++;
	}
	if (!offscreen) {
		view3d_fx_motion_forget(rv3d);
		/* the game's order: DOF, TAA, then its lens pass (motion blur) */
		if (fx_settings && (fx_settings->fx_flag & GPU_FX_FLAG_TAA) &&
		    view3d_fx_taa_stage(scene, ar, rv3d, fx, &fixed[num_fixed]))
		{
			num_fixed++;
		}
	}
	if (fx_settings && (fx_settings->fx_flag & GPU_FX_FLAG_CAMERA_MOTION) &&
	    view3d_fx_camera_motion(scene, v3d, rv3d, offscreen, &fixed[num_fixed]))
	{
		num_fixed++;
	}
	if (!offscreen) {
		view3d_fx_motion_redraw();
	}
	view3d_fx_2d_filters(fx, scene, fx_settings, fixed, num_fixed);
	if (fx_settings && (fx_settings->fx_flag & GPU_FX_FLAG_CAMERA_LENS) &&
	    rv3d->persp == RV3D_CAMOB && BKE_camera_lens_preview_params(v3d->camera, params))
	{
		/* On screen the lens is centered and sized on the camera frame; an offscreen render
		 * from the camera is the frame itself. */
		if (offscreen) {
			GPU_fx_compositor_set_camera_lens(fx, params, NULL);
		}
		else {
			/* In region pixels; the compositor divides by its buffer size. */
			rctf border;
			ED_view3d_calc_camera_border(scene, ar, v3d, rv3d, &border, false);
			const float frame[4] = {border.xmin, border.ymin, BLI_rctf_size_x(&border), BLI_rctf_size_y(&border)};
			GPU_fx_compositor_set_camera_lens(fx, params, frame);
		}
	}
	else {
		GPU_fx_compositor_set_camera_lens(fx, NULL, NULL);
	}
}

/* ED_view3d_draw_offscreen_init should be called before this to initialize
 * stuff like shadow buffers
 */
void ED_view3d_draw_offscreen(
        Main *bmain, Scene *scene, View3D *v3d, ARegion *ar, int winx, int winy,
        float viewmat[4][4], float winmat[4][4],
        bool do_bgpic, bool do_sky, bool is_persp, const char *viewname,
        GPUFX *fx, GPUFXSettings *fx_settings,
        GPUOffScreen *ofs)
{
	struct bThemeState theme_state;
	int bwinx, bwiny;
	rcti brect;
	bool do_compositing = false;
	RegionView3D *rv3d = ar->regiondata;

	GPU_env_preview_begin(v3d);

	glPushMatrix();

	/* set temporary new size */
	bwinx = ar->winx;
	bwiny = ar->winy;
	brect = ar->winrct;

	ar->winx = winx;
	ar->winy = winy;
	ar->winrct.xmin = 0;
	ar->winrct.ymin = 0;
	ar->winrct.xmax = winx;
	ar->winrct.ymax = winy;

	UI_Theme_Store(&theme_state);
	UI_SetTheme(SPACE_VIEW3D, RGN_TYPE_WINDOW);

	/* set flags */
	G.f |= G_RENDER_OGL;

	if ((v3d->flag2 & V3D_RENDER_SHADOW) == 0) {
		/* free images which can have changed on frame-change
		 * warning! can be slow so only free animated images - campbell */
		GPU_free_images_anim(bmain);
	}

	/* setup view matrices before fx or unbinding the offscreen buffers will cause issues */
	if ((viewname != NULL && viewname[0] != '\0') && (viewmat == NULL) && rv3d->persp == RV3D_CAMOB && v3d->camera)
		view3d_stereo3d_setup_offscreen(scene, v3d, ar, winmat, viewname);
	else
		view3d_main_region_setup_view(scene, v3d, ar, viewmat, winmat, NULL);

	/* framebuffer fx needed, we need to draw offscreen first */
	if (v3d->fx_settings.fx_flag && fx) {
		GPUSSAOSettings *ssao = NULL;
		GPUBLOOMSettings *bloom = NULL;
		GPUTONEMAPSettings *tonemap = NULL;
		GPULIGHTSCATTERSettings *scatter = NULL;
		GPUSSRSettings *ssr = NULL;
		GPUVOLUMETRICSettings *volumetric = NULL;

		if (v3d->drawtype < OB_SOLID) {
			ssao = scene->scenefx_settings.ssao;
			scene->scenefx_settings.ssao = NULL;
			
			bloom = scene->scenefx_settings.bloom;
			scene->scenefx_settings.bloom = NULL;

			tonemap = scene->scenefx_settings.tonemap;
			scene->scenefx_settings.tonemap = NULL;

			scatter = scene->scenefx_settings.scatter;
			scene->scenefx_settings.scatter = NULL;

			ssr = scene->scenefx_settings.ssr;
			scene->scenefx_settings.ssr = NULL;

			volumetric = scene->scenefx_settings.volumetric;
			scene->scenefx_settings.volumetric = NULL;
		}

		view3d_fx_camera_lens(fx, scene, ar, v3d, rv3d, fx_settings, true);
		do_compositing = GPU_fx_compositor_initialize_passes(scene, fx, &ar->winrct, NULL, fx_settings);

		if (ssao)
			scene->scenefx_settings.ssao = ssao;
		if (bloom)
			scene->scenefx_settings.bloom = bloom;
		if (tonemap)
			scene->scenefx_settings.tonemap = tonemap;
		if (scatter)
			scene->scenefx_settings.scatter = scatter;
		if (ssr)
			scene->scenefx_settings.ssr = ssr;
		if (volumetric)
			scene->scenefx_settings.volumetric = volumetric;
	}

	/* clear opengl buffers */
	if (do_sky) {
		view3d_main_region_clear(scene, v3d, ar);
	}
	else if (!GPU_shadow_color_pass_get()) {
		/* (the shadow color target starts white, GPU_lamp_shadow_color_begin) */
		glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	}

	/* main drawing call */
	view3d_draw_objects(NULL, bmain, scene, v3d, ar, NULL, do_bgpic, true, do_compositing ? fx : NULL);

	/* post process */
	if (do_compositing) {
		if (!winmat)
			is_persp = rv3d->is_persp;
		GPU_fx_do_composite_pass(fx, viewmat ? viewmat : rv3d->viewmat, winmat ? winmat : rv3d->winmat, is_persp, scene, ofs);
	}

	if ((v3d->flag2 & V3D_RENDER_SHADOW) == 0) {
		/* draw grease-pencil stuff */
		ED_region_pixelspace(ar);


		if (v3d->flag2 & V3D_SHOW_GPENCIL) {
			/* draw grease-pencil stuff - needed to get paint-buffer shown too (since it's 2D) */
			ED_gpencil_draw_view3d(NULL, scene, v3d, ar, false);
		}

		/* freeing the images again here could be done after the operator runs, leaving for now */
		GPU_free_images_anim(bmain);
	}

	/* restore size */
	ar->winx = bwinx;
	ar->winy = bwiny;
	ar->winrct = brect;

	glPopMatrix();

	UI_Theme_Restore(&theme_state);

	G.f &= ~G_RENDER_OGL;

	GPU_env_preview_end();
}

/**
 * Set the correct matrices
 */
void ED_view3d_draw_setup_view(
        wmWindow *win, Scene *scene, ARegion *ar, View3D *v3d, float viewmat[4][4], float winmat[4][4], const rcti *rect)
{
	RegionView3D *rv3d = ar->regiondata;

	/* Setup the view matrix. */
	if (view3d_stereo3d_active(win, scene, v3d, rv3d)) {
		view3d_stereo3d_setup(scene, v3d, ar, rect);
	}
	else {
		view3d_main_region_setup_view(scene, v3d, ar, viewmat, winmat, rect);
	}
}

/**
 * Utility func for ED_view3d_draw_offscreen
 *
 * \param ofs: Optional off-screen buffer, can be NULL.
 * (avoids re-creating when doing multiple GL renders).
 */
ImBuf *ED_view3d_draw_offscreen_imbuf(
        Main *bmain, Scene *scene,
        View3D *v3d, ARegion *ar, int sizex, int sizey,
        unsigned int flag, unsigned int draw_flags,
        int alpha_mode, int samples, const char *viewname,
        /* output vars */
        GPUFX *fx, GPUOffScreen *ofs, char err_out[256])
{
	RegionView3D *rv3d = ar->regiondata;
	ImBuf *ibuf;
	const bool draw_sky = (alpha_mode == R_ADDSKY);
	const bool draw_background = (draw_flags & V3D_OFSDRAW_USE_BACKGROUND);
	const bool use_full_sample = (draw_flags & V3D_OFSDRAW_USE_FULL_SAMPLE);

	/* view state */
	GPUFXSettings fx_settings = v3d->fx_settings;
	bool is_ortho = false;
	float winmat[4][4];

	if (ofs && ((GPU_offscreen_width(ofs) != sizex) || (GPU_offscreen_height(ofs) != sizey))) {
		/* sizes differ, can't reuse */
		ofs = NULL;
	}

	const bool own_ofs = (ofs == NULL);

	if (own_ofs) {
		/* bind */
		ofs = GPU_offscreen_create(sizex, sizey, use_full_sample ? 0 : samples, err_out);
		if (ofs == NULL) {
			return NULL;
		}
	}

	ED_view3d_draw_offscreen_init(bmain, scene, v3d);

	GPU_offscreen_bind(ofs, true);

	/* read in pixels & stamp */
	ibuf = IMB_allocImBuf(sizex, sizey, 32, flag);

	/* render 3d view */
	if (rv3d->persp == RV3D_CAMOB && v3d->camera) {
		CameraParams params;
		Object *camera = BKE_camera_multiview_render(scene, v3d->camera, viewname);

		BKE_camera_params_init(&params);
		/* fallback for non camera objects */
		params.clipsta = v3d->near;
		params.clipend = v3d->far;
		BKE_camera_params_from_object(&params, camera);
		BKE_camera_multiview_params(&scene->r, &params, camera, viewname);
		BKE_camera_params_compute_viewplane(&params, sizex, sizey, scene->r.xasp, scene->r.yasp);
		BKE_camera_params_compute_matrix(&params);

		BKE_camera_to_gpu_dof(camera, &fx_settings);

		is_ortho = params.is_ortho;
		copy_m4_m4(winmat, params.winmat);
	}
	else {
		rctf viewplane;
		float clipsta, clipend;

		is_ortho = ED_view3d_viewplane_get(v3d, rv3d, sizex, sizey, &viewplane, &clipsta, &clipend, NULL);
		if (is_ortho) {
			orthographic_m4(winmat, viewplane.xmin, viewplane.xmax, viewplane.ymin, viewplane.ymax, -clipend, clipend);
		}
		else {
			perspective_m4(winmat, viewplane.xmin, viewplane.xmax, viewplane.ymin, viewplane.ymax, clipsta, clipend);
		}
	}

	if ((samples && use_full_sample) == 0) {
		/* Single-pass render, common case */
		ED_view3d_draw_offscreen(
		        bmain, scene, v3d, ar, sizex, sizey, NULL, winmat,
		        draw_background, draw_sky, !is_ortho, viewname,
		        fx, &fx_settings, ofs);

		if (ibuf->rect_float) {
			GPU_offscreen_read_pixels(ofs, GL_FLOAT, ibuf->rect_float);
		}
		else if (ibuf->rect) {
			GPU_offscreen_read_pixels(ofs, GL_UNSIGNED_BYTE, ibuf->rect);
		}
	}
	else {
		/* Multi-pass render, use accumulation buffer & jitter for 'full' oversampling.
		 * Use because OpenGL may use a lower quality MSAA, and only over-sample edges. */
		static float jit_ofs[32][2];
		float winmat_jitter[4][4];
		/* use imbuf as temp storage, before writing into it from accumulation buffer */
		unsigned char *rect_temp = ibuf->rect ? (void *)ibuf->rect : (void *)ibuf->rect_float;
		unsigned int *accum_buffer = MEM_mallocN(sizex * sizey * sizeof(int[4]), "accum1");
		unsigned int i;
		int j;

		BLI_jitter_init(jit_ofs, samples);

		/* first sample buffer, also initializes 'rv3d->persmat' */
		ED_view3d_draw_offscreen(
		        bmain, scene, v3d, ar, sizex, sizey, NULL, winmat,
		        draw_background, draw_sky, !is_ortho, viewname,
		        fx, &fx_settings, ofs);
		GPU_offscreen_read_pixels(ofs, GL_UNSIGNED_BYTE, rect_temp);

		i = sizex * sizey * 4;
		while (i--) {
			accum_buffer[i] = rect_temp[i];
		}

		/* skip the first sample */
		for (j = 1; j < samples; j++) {
			copy_m4_m4(winmat_jitter, winmat);
			window_translate_m4(
			        winmat_jitter, rv3d->persmat,
			        (jit_ofs[j][0] * 2.0f) / sizex,
			        (jit_ofs[j][1] * 2.0f) / sizey);

			ED_view3d_draw_offscreen(
			        bmain, scene, v3d, ar, sizex, sizey, NULL, winmat_jitter,
			        draw_background, draw_sky, !is_ortho, viewname,
			        fx, &fx_settings, ofs);
			GPU_offscreen_read_pixels(ofs, GL_UNSIGNED_BYTE, rect_temp);

			i = sizex * sizey * 4;
			while (i--) {
				accum_buffer[i] += rect_temp[i];
			}
		}

		if (ibuf->rect_float) {
			float *rect_float = ibuf->rect_float;
			i = sizex * sizey * 4;
			while (i--) {
				rect_float[i] = (float)(accum_buffer[i] / samples) * (1.0f / 255.0f);
			}
		}
		else {
			unsigned char *rect_ub = (unsigned char *)ibuf->rect;
			i = sizex * sizey * 4;
			while (i--) {
				rect_ub[i] = accum_buffer[i] / samples;
			}
		}

		MEM_freeN(accum_buffer);
	}

	/* unbind */
	GPU_offscreen_unbind(ofs, true);

	if (own_ofs) {
		GPU_offscreen_free(ofs);
	}

	if (ibuf->rect_float && ibuf->rect)
		IMB_rect_from_float(ibuf);

	return ibuf;
}

/**
 * Creates own fake 3d views (wrapping #ED_view3d_draw_offscreen_imbuf)
 *
 * \param ofs: Optional off-screen buffer can be NULL.
 * (avoids re-creating when doing multiple GL renders).
 *
 * \note used by the sequencer
 */
ImBuf *ED_view3d_draw_offscreen_imbuf_simple(
        Main *bmain, Scene *scene,
        Object *camera, int width, int height,
        unsigned int flag, unsigned int draw_flags, int drawtype,
        int alpha_mode, int samples, const char *viewname,
        GPUFX *fx, GPUOffScreen *ofs, char err_out[256])
{
	View3D v3d = {NULL};
	ARegion ar = {NULL};
	RegionView3D rv3d = {{{0}}};

	/* connect data */
	v3d.regionbase.first = v3d.regionbase.last = &ar;
	ar.regiondata = &rv3d;
	ar.regiontype = RGN_TYPE_WINDOW;

	v3d.camera = camera;
	v3d.lay = scene->lay;
	v3d.drawtype = drawtype;
	v3d.flag2 = V3D_RENDER_OVERRIDE;

	if (draw_flags & V3D_OFSDRAW_USE_GPENCIL) {
		v3d.flag2 |= V3D_SHOW_GPENCIL;
	}
	if (draw_flags & V3D_OFSDRAW_USE_SOLID_TEX) {
		v3d.flag2 |= V3D_SOLID_TEX;
	}
	if (draw_flags & V3D_OFSDRAW_USE_BACKGROUND) {
		v3d.flag2 |= V3D_SHOW_WORLD;
	}
	if (draw_flags & V3D_OFSDRAW_USE_CAMERA_DOF) {
		if (camera->type == OB_CAMERA) {
			v3d.fx_settings.dof = &((Camera *)camera->data)->gpu_dof;
			v3d.fx_settings.fx_flag |= GPU_FX_FLAG_DOF;
		}
	}

	rv3d.persp = RV3D_CAMOB;

	copy_m4_m4(rv3d.viewinv, v3d.camera->obmat);
	normalize_m4(rv3d.viewinv);
	invert_m4_m4(rv3d.viewmat, rv3d.viewinv);

	{
		CameraParams params;
		Object *view_camera = BKE_camera_multiview_render(scene, v3d.camera, viewname);

		BKE_camera_params_init(&params);
		BKE_camera_params_from_object(&params, view_camera);
		BKE_camera_multiview_params(&scene->r, &params, view_camera, viewname);
		BKE_camera_params_compute_viewplane(&params, width, height, scene->r.xasp, scene->r.yasp);
		BKE_camera_params_compute_matrix(&params);

		copy_m4_m4(rv3d.winmat, params.winmat);
		v3d.near = params.clipsta;
		v3d.far = params.clipend;
		v3d.lens = params.lens;
	}

	mul_m4_m4m4(rv3d.persmat, rv3d.winmat, rv3d.viewmat);
	invert_m4_m4(rv3d.persinv, rv3d.viewinv);

	return ED_view3d_draw_offscreen_imbuf(
	        bmain, scene, &v3d, &ar, width, height, flag, draw_flags,
	        alpha_mode, samples, viewname, fx, ofs, err_out);
}


/**
 * \note The info that this uses is updated in #ED_refresh_viewport_fps,
 * which currently gets called during #SCREEN_OT_animation_step.
 */
void ED_scene_draw_fps(Scene *scene, const rcti *rect)
{
	ScreenFrameRateInfo *fpsi = scene->fps_info;
	float fps;
	char printable[16];
	int i, tot;

	if (!fpsi || !fpsi->lredrawtime || !fpsi->redrawtime)
		return;

	printable[0] = '\0';

#if 0
	/* this is too simple, better do an average */
	fps = (float)(1.0 / (fpsi->lredrawtime - fpsi->redrawtime))
#else
	fpsi->redrawtimes_fps[fpsi->redrawtime_index] = (float)(1.0 / (fpsi->lredrawtime - fpsi->redrawtime));

	for (i = 0, tot = 0, fps = 0.0f; i < REDRAW_FRAME_AVERAGE; i++) {
		if (fpsi->redrawtimes_fps[i]) {
			fps += fpsi->redrawtimes_fps[i];
			tot++;
		}
	}
	if (tot) {
		fpsi->redrawtime_index = (fpsi->redrawtime_index + 1) % REDRAW_FRAME_AVERAGE;

		//fpsi->redrawtime_index++;
		//if (fpsi->redrawtime >= REDRAW_FRAME_AVERAGE)
		//	fpsi->redrawtime = 0;

		fps = fps / tot;
	}
#endif

	/* is this more than half a frame behind? */
	if (fps + 0.5f < (float)(FPS)) {
		UI_ThemeColor(TH_REDALERT);
		BLI_snprintf(printable, sizeof(printable), IFACE_("fps: %.2f"), fps);
	}
	else {
		UI_ThemeColor(TH_TEXT_HI);
		BLI_snprintf(printable, sizeof(printable), IFACE_("fps: %i"), (int)(fps + 0.5f));
	}

#ifdef WITH_INTERNATIONAL
	BLF_draw_default(rect->xmin + U.widget_unit,  rect->ymax - U.widget_unit, 0.0f, printable, sizeof(printable));
#else
	BLF_draw_default_ascii(rect->xmin + U.widget_unit,  rect->ymax - U.widget_unit, 0.0f, printable, sizeof(printable));
#endif
}

static bool view3d_main_region_do_render_draw(const Scene *scene)
{
	RenderEngineType *type = RE_engines_find(scene->r.engine);

	return (type && type->view_update && type->view_draw);
}

bool ED_view3d_calc_render_border(
        const Scene *scene, const View3D *v3d, const ARegion *ar,
        rcti *rect)
{
	RegionView3D *rv3d = ar->regiondata;
	rctf viewborder;
	bool use_border;

	/* test if there is a 3d view rendering */
	if (v3d->drawtype != OB_RENDER || !view3d_main_region_do_render_draw(scene))
		return false;

	/* test if there is a border render */
	if (rv3d->persp == RV3D_CAMOB)
		use_border = (scene->r.mode & R_BORDER) != 0;
	else
		use_border = (v3d->flag2 & V3D_RENDER_BORDER) != 0;

	if (!use_border)
		return false;

	/* compute border */
	if (rv3d->persp == RV3D_CAMOB) {
		ED_view3d_calc_camera_border(scene, ar, v3d, rv3d, &viewborder, false);

		rect->xmin = viewborder.xmin + scene->r.border.xmin * BLI_rctf_size_x(&viewborder);
		rect->ymin = viewborder.ymin + scene->r.border.ymin * BLI_rctf_size_y(&viewborder);
		rect->xmax = viewborder.xmin + scene->r.border.xmax * BLI_rctf_size_x(&viewborder);
		rect->ymax = viewborder.ymin + scene->r.border.ymax * BLI_rctf_size_y(&viewborder);
	}
	else {
		rect->xmin = v3d->render_border.xmin * ar->winx;
		rect->xmax = v3d->render_border.xmax * ar->winx;
		rect->ymin = v3d->render_border.ymin * ar->winy;
		rect->ymax = v3d->render_border.ymax * ar->winy;
	}

	BLI_rcti_translate(rect, ar->winrct.xmin, ar->winrct.ymin);
	BLI_rcti_isect(&ar->winrct, rect, rect);

	return true;
}

static bool view3d_main_region_draw_engine(const bContext *C, Scene *scene,
                                         ARegion *ar, View3D *v3d,
                                         bool clip_border, const rcti *border_rect)
{
	RegionView3D *rv3d = ar->regiondata;
	RenderEngineType *type;
	GLint scissor[4];

	/* create render engine */
	if (!rv3d->render_engine) {
		RenderEngine *engine;

		type = RE_engines_find(scene->r.engine);

		if (!(type->view_update && type->view_draw))
			return false;

		engine = RE_engine_create_ex(type, true);

		engine->tile_x = scene->r.tilex;
		engine->tile_y = scene->r.tiley;

		type->view_update(engine, C);

		rv3d->render_engine = engine;
	}

	/* setup view matrices */
	view3d_main_region_setup_view(scene, v3d, ar, NULL, NULL, NULL);

	/* background draw */
	ED_region_pixelspace(ar);

	if (clip_border) {
		/* for border draw, we only need to clear a subset of the 3d view */
		if (border_rect->xmax > border_rect->xmin && border_rect->ymax > border_rect->ymin) {
			glGetIntegerv(GL_SCISSOR_BOX, scissor);
			glScissor(border_rect->xmin, border_rect->ymin,
			          BLI_rcti_size_x(border_rect), BLI_rcti_size_y(border_rect));
		}
		else {
			return false;
		}
	}

	glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	if (v3d->flag & V3D_DISPBGPICS)
		view3d_draw_bgpic_test(scene, ar, v3d, false, true);
	else
		fdrawcheckerboard(0, 0, ar->winx, ar->winy);

	/* render result draw */
	type = rv3d->render_engine->type;
	type->view_draw(rv3d->render_engine, C);

	if (v3d->flag & V3D_DISPBGPICS)
		view3d_draw_bgpic_test(scene, ar, v3d, true, true);

	if (clip_border) {
		/* restore scissor as it was before */
		glScissor(scissor[0], scissor[1], scissor[2], scissor[3]);
	}

	return true;
}

static void view3d_main_region_draw_engine_info(View3D *v3d, RegionView3D *rv3d, ARegion *ar, bool render_border)
{
	float fill_color[4] = {0.0f, 0.0f, 0.0f, 0.25f};

	if (!rv3d->render_engine || !rv3d->render_engine->text[0])
		return;

	if (render_border) {
		/* draw darkened background color. no alpha because border render does
		 * partial redraw and will not redraw the region behind this info bar */
		float alpha = 1.0f - fill_color[3];
		Camera *camera = ED_view3d_camera_data_get(v3d, rv3d);

		if (camera) {
			if (camera->flag & CAM_SHOWPASSEPARTOUT) {
				alpha *= (1.0f - camera->passepartalpha);
			}
		}

		UI_GetThemeColor3fv(TH_HIGH_GRAD, fill_color);
		mul_v3_fl(fill_color, alpha);
		fill_color[3] = 1.0f;
	}

	ED_region_info_draw(ar, rv3d->render_engine->text, fill_color, true);
}

static bool view3d_stereo3d_active(wmWindow *win, Scene *scene, View3D *v3d, RegionView3D *rv3d)
{
	if ((scene->r.scemode & R_MULTIVIEW) == 0) {
		return false;
	}

	if ((v3d->camera == NULL) || (v3d->camera->type != OB_CAMERA) || rv3d->persp != RV3D_CAMOB) {
		return false;
	}

	switch (v3d->stereo3d_camera) {
		case STEREO_MONO_ID:
			return false;
			break;
		case STEREO_3D_ID:
			/* win will be NULL when calling this from the selection or draw loop. */
			if ((win == NULL) || (WM_stereo3d_enabled(win, true) == false)) {
				return false;
			}
			if (((scene->r.views_format & SCE_VIEWS_FORMAT_MULTIVIEW) != 0) &&
			    !BKE_scene_multiview_is_stereo3d(&scene->r))
			{
				return false;
			}
			break;
		/* We always need the stereo calculation for left and right cameras. */
		case STEREO_LEFT_ID:
		case STEREO_RIGHT_ID:
		default:
			break;
	}
	return true;
}

/* setup the view and win matrices for the multiview cameras
 *
 * unlike view3d_stereo3d_setup_offscreen, when view3d_stereo3d_setup is called
 * we have no winmatrix (i.e., projection matrix) defined at that time.
 * Since the camera and the camera shift are needed for the winmat calculation
 * we do a small hack to replace it temporarily so we don't need to change the
 * view3d)main_region_setup_view() code to account for that.
 */
static void view3d_stereo3d_setup(Scene *scene, View3D *v3d, ARegion *ar, const rcti *rect)
{
	bool is_left;
	const char *names[2] = {STEREO_LEFT_NAME, STEREO_RIGHT_NAME};
	const char *viewname;

	/* show only left or right camera */
	if (v3d->stereo3d_camera != STEREO_3D_ID)
		v3d->multiview_eye = v3d->stereo3d_camera;

	is_left = v3d->multiview_eye == STEREO_LEFT_ID;
	viewname = names[is_left ? STEREO_LEFT_ID : STEREO_RIGHT_ID];

	/* update the viewport matrices with the new camera */
	if (scene->r.views_format == SCE_VIEWS_FORMAT_STEREO_3D) {
		Camera *data;
		float viewmat[4][4];
		float shiftx;

		data = (Camera *)v3d->camera->data;
		shiftx = data->shiftx;

		BLI_thread_lock(LOCK_VIEW3D);
		data->shiftx = BKE_camera_multiview_shift_x(&scene->r, v3d->camera, viewname);

		BKE_camera_multiview_view_matrix(&scene->r, v3d->camera, is_left, viewmat);
		view3d_main_region_setup_view(scene, v3d, ar, viewmat, NULL, rect);

		data->shiftx = shiftx;
		BLI_thread_unlock(LOCK_VIEW3D);
	}
	else { /* SCE_VIEWS_FORMAT_MULTIVIEW */
		float viewmat[4][4];
		Object *view_ob = v3d->camera;
		Object *camera = BKE_camera_multiview_render(scene, v3d->camera, viewname);

		BLI_thread_lock(LOCK_VIEW3D);
		v3d->camera = camera;

		BKE_camera_multiview_view_matrix(&scene->r, camera, false, viewmat);
		view3d_main_region_setup_view(scene, v3d, ar, viewmat, NULL, rect);

		v3d->camera = view_ob;
		BLI_thread_unlock(LOCK_VIEW3D);
	}
}

static void view3d_stereo3d_setup_offscreen(Scene *scene, View3D *v3d, ARegion *ar,
                                            float winmat[4][4], const char *viewname)
{
	/* update the viewport matrices with the new camera */
	if (scene->r.views_format == SCE_VIEWS_FORMAT_STEREO_3D) {
		float viewmat[4][4];
		const bool is_left = STREQ(viewname, STEREO_LEFT_NAME);

		BKE_camera_multiview_view_matrix(&scene->r, v3d->camera, is_left, viewmat);
		view3d_main_region_setup_view(scene, v3d, ar, viewmat, winmat, NULL);
	}
	else { /* SCE_VIEWS_FORMAT_MULTIVIEW */
		float viewmat[4][4];
		Object *camera = BKE_camera_multiview_render(scene, v3d->camera, viewname);

		BKE_camera_multiview_view_matrix(&scene->r, camera, false, viewmat);
		view3d_main_region_setup_view(scene, v3d, ar, viewmat, winmat, NULL);
	}
}

#ifdef WITH_GAMEENGINE
static void update_lods(Scene *scene, float camera_pos[3], float camera_lodfactor)
{
	Scene *sce_iter;
	Base *base;
	Object *ob;

	for (SETLOOPER(scene, sce_iter, base)) {
		ob = base->object;
		BKE_object_lod_update_ex(ob, scene, camera_pos, camera_lodfactor);
	}
}
#endif

/* A sculpt/paint stroke is running: every brush step redraws the view, so keep it
 * light. Lamps and the camera don't move during a stroke, so the shadow buffers
 * from the last full redraw are reused, and the FX compositor is skipped. The
 * stroke end sends a redraw that brings both back. */
static bool view3d_paint_stroke_active(Scene *scene)
{
	Object *ob = OBACT;

	return (scene->toolsettings && scene->toolsettings->unified_paint_settings.stroke_active &&
	        ob && (ob->mode & OB_MODE_ALL_PAINT));
}


/* Adaptive quality: while the view is being navigated and frames take longer than ADAPTIVE_SLOW_SECONDS,
 * the environment lighting uses one sky sample instead of three (GPU_set_env_cheap). Full quality returns
 * with the first frame after the navigation ends. Offscreen passes never use it. One navigation is active
 * at a time, so a single state is enough. */
#define ADAPTIVE_SLOW_SECONDS 0.045
#define ADAPTIVE_GAP_SECONDS 0.5

static bool view3d_adaptive_quality_cheap(const View3D *v3d, const RegionView3D *rv3d)
{
	static double last_draw = 0.0;
	static bool cheap = false;
	const double now = PIL_check_seconds_timer();

	static int force = -1; /* RANGE_VIEWPORT_FORCE_CHEAP=1: for measuring the cheap path without navigating */
	if (force < 0) {
		force = getenv("RANGE_VIEWPORT_FORCE_CHEAP") != NULL;
	}
	if (force && (v3d->flag2 & V3D_QUALITY_ADAPTIVE)) {
		return true;
	}
	if (!(v3d->flag2 & V3D_QUALITY_ADAPTIVE) || !(rv3d->rflag & RV3D_NAVIGATING)) {
		cheap = false;
		last_draw = now;
		return false;
	}
	const double dt = now - last_draw;
	last_draw = now;
	if (dt > ADAPTIVE_SLOW_SECONDS && dt < ADAPTIVE_GAP_SECONDS) {
		cheap = true;
	}
	return cheap;
}

static void view3d_main_region_draw_objects(const bContext *C, Scene *scene, View3D *v3d,
                                          ARegion *ar, const char **grid_unit)
{
	Main *bmain = CTX_data_main(C);
	wmWindow *win = CTX_wm_window(C);
	RegionView3D *rv3d = ar->regiondata;
	unsigned int lay_used = v3d->lay_used;

	/* post processing */
	bool do_compositing = false;
	const bool paint_stroke = view3d_paint_stroke_active(scene);

	/* The tessellation level follows this view's camera, in the shadow maps too. */
	ED_view3d_update_viewmat(scene, v3d, ar, NULL, NULL, NULL);
	GPU_material_set_tessellation_camera(rv3d->viewinv[3]);

	/* Environment preview of this viewport, until the end of its draw */
	GPU_env_preview_begin(v3d);

	/* shadow buffers, before we setup matrices */
	if (draw_glsl_material(scene, NULL, v3d, v3d->drawtype) && !paint_stroke)
		gpu_update_lamps_shadows_world(bmain, scene, v3d, rv3d);

	/* reset default OpenGL lights if needed (i.e. after preferences have been altered) */
	if (rv3d->rflag & RV3D_GPULIGHT_UPDATE) {
		rv3d->rflag &= ~RV3D_GPULIGHT_UPDATE;
		GPU_default_lights();
	}

	/* Setup the view matrix. */
	ED_view3d_draw_setup_view(CTX_wm_window(C), scene, ar, v3d, NULL, NULL, NULL);

	/* Realtime Environment Maps (preview of KX_PlanarMap): needs this view's matrices and runs
	 * before the compositor binds its buffers; the offscreen pass leaves its own GL matrices. */
	if (draw_glsl_material(scene, NULL, v3d, v3d->drawtype) && !paint_stroke) {
		/* Probe Volume GI: the saved light of the grids, before the reflections draw the scene too. */
		view3d_probe_volumes_update(bmain, scene);
		if (view3d_reflections_update(bmain, scene, v3d, ar)) {
			ED_view3d_draw_setup_view(CTX_wm_window(C), scene, ar, v3d, NULL, NULL, NULL);
		}
	}

	rv3d->rflag &= ~RV3D_IS_GAME_ENGINE;
#ifdef WITH_GAMEENGINE
	if (STREQ(scene->r.engine, RE_engine_id_BLENDER_GAME)) {
		rv3d->rflag |= RV3D_IS_GAME_ENGINE;

		/* Make sure LoDs are up to date */
		update_lods(scene, rv3d->viewinv[3], view3d_lod_camera_factor(scene, v3d, rv3d));
	}
#endif

	float underwater_data[8][4];
	const bool underwater = view3d_underwater_data(scene, v3d, rv3d, underwater_data);

	/* framebuffer fx needed, we need to draw offscreen first.
	 * Lens Flare/Rain/Clouds have no scenefx_flag bit of their own (they mirror
	 * World > Weather directly), so they need their own check here to enter the
	 * compositor path at all when one of them is the only effect turned on. */
	const bool want_compositing =
	        ((v3d->fx_settings.fx_flag || scene->scenefx_settings.scenefx_flag || underwater ||
	          (scene->scenefx_settings.volumetric_flag & (SCENE_VOLUMETRIC_USE | SCENE_VOLUMETRIC_EDITOR)) ==
	              (SCENE_VOLUMETRIC_USE | SCENE_VOLUMETRIC_EDITOR) ||
	          (scene->world && (scene->world->weather_flag & ~scene->world->weather_editor_hide &
	                             (WO_WEATHER_LENSFLARE | WO_WEATHER_RAIN | WO_WEATHER_CLOUDS))) ||
	          (scene->world && (scene->world->sky_layer_flag & (WO_SKY_LAYERS_ENABLE | WO_SKY_LAYERS_EDITOR_HIDE)) ==
	                               WO_SKY_LAYERS_ENABLE) ||
	          (scene->world && (scene->world->vcloud_flag & (WO_VCLOUDS_ENABLE | WO_VCLOUDS_EDITOR_HIDE)) ==
	                               WO_VCLOUDS_ENABLE) ||
	          (scene->world && (scene->world->vfog_flag & (WO_VFOG_ENABLE | WO_VFOG_EDITOR_HIDE)) ==
	                               WO_VFOG_ENABLE)) &&
	         v3d->drawtype >= OB_SOLID);

	if (want_compositing) {
		GPUFXSettings fx_settings;
		BKE_screen_gpu_fx_validate(&v3d->fx_settings);
		BKE_scene_fx_validate(scene);
		fx_settings = v3d->fx_settings;
		if (!rv3d->compositor)
			rv3d->compositor = GPU_fx_compositor_create();

		if (rv3d->persp == RV3D_CAMOB && v3d->camera)
			BKE_camera_to_gpu_dof(v3d->camera, &fx_settings);
		else {
			fx_settings.dof = NULL;
		}
		view3d_fx_camera_lens(rv3d->compositor, scene, ar, v3d, rv3d, &fx_settings, false);
		GPU_fx_compositor_set_underwater(rv3d->compositor, underwater ? (const float (*)[4])underwater_data : NULL);

		do_compositing = GPU_fx_compositor_initialize_passes(scene, rv3d->compositor, &ar->winrct, &ar->drawrct, &fx_settings);
	}

	/* No effect is active anymore: fully tear down the compositor instead of
	 * keeping a "zombie" GPUFX around, which forced this branch (and its GL
	 * framebuffer/attribute bookkeeping) to re-run every single frame even
	 * with every filter off. */
	if (!do_compositing && rv3d->compositor) {
		view3d_fx_motion_forget(rv3d);
		view3d_fx_ssgi_settle(rv3d, false);
		view3d_fx_motion_redraw();
		GPU_fx_compositor_destroy(rv3d->compositor);
		rv3d->compositor = NULL;
	}

	/* clear the background */
	view3d_main_region_clear(scene, v3d, ar);

	/* enables anti-aliasing for 3D view drawing */
	if (win->multisamples != USER_MULTISAMPLE_NONE) {
		glEnable(GL_MULTISAMPLE);
	}

	/* frameTime node */
	if (v3d->flag2 & V3D_REATIME_VIEWPORT) {
		v3d->ftime += 0.01f;
		
		const float FTIME_LIMIT = 1000.0f;
		if (v3d->ftime > FTIME_LIMIT)
			v3d->ftime = 0.0f;
	}

	if (do_compositing) {
		view3d_fx_taa_begin(win, scene, ar, v3d);
	}

	/* main drawing call */
	GPU_set_env_cheap(view3d_adaptive_quality_cheap(v3d, rv3d));
	view3d_world_cube_begin(scene, v3d);
	view3d_draw_objects(C, bmain, scene, v3d, ar, grid_unit, true, false, do_compositing ? rv3d->compositor : NULL);
	view3d_world_cube_end();
	GPU_set_env_cheap(false);
	/* the grids belong to this view: other draws (offscreen, other scenes) bind none */
	GPU_viewport_probe_volumes_set(NULL, 0);
	GPU_env_preview_end();

	/* Hidden layers of a new file or scene, a few objects per frame (after the visible ones). */
	view3d_warmup_step(C, bmain, scene, ar, v3d);

	/* post process */
	if (do_compositing) {
		GPU_fx_do_composite_pass(rv3d->compositor, rv3d->viewmat, rv3d->winmat, rv3d->is_persp, scene, NULL);
		view3d_fx_taa_end(win, scene, ar, v3d, rv3d->compositor);
	}

	/* Disable back anti-aliasing */
	if (win->multisamples != USER_MULTISAMPLE_NONE) {
		glDisable(GL_MULTISAMPLE);
	}

	if (v3d->lay_used != lay_used) { /* happens when loading old files or loading with UI load */
		/* find header and force tag redraw */
		ScrArea *sa = CTX_wm_area(C);
		ARegion *ar_header = BKE_area_find_region_type(sa, RGN_TYPE_HEADER);
		ED_region_tag_redraw(ar_header); /* can be NULL */
	}

	if ((v3d->flag2 & V3D_RENDER_OVERRIDE) == 0) {
		BDR_drawSketch(C);
	}

#ifdef WITH_INPUT_NDOF
	if ((U.ndof_flag & NDOF_SHOW_GUIDE) && ((rv3d->viewlock & RV3D_LOCKED) == 0) && (rv3d->persp != RV3D_CAMOB))
		/* TODO: draw something else (but not this) during fly mode */
		draw_rotation_guide(rv3d);
#endif
}

static bool is_cursor_visible(Scene *scene)
{
	if (U.app_flag & USER_APP_VIEW3D_HIDE_CURSOR) {
		return false;
	}

	Object *ob = OBACT;

	/* don't draw cursor in paint modes, but with a few exceptions */
	if (ob && ob->mode & OB_MODE_ALL_PAINT) {
		/* exception: object is in weight paint and has deforming armature in pose mode */
		if (ob->mode & OB_MODE_WEIGHT_PAINT) {
			if (BKE_object_pose_armature_get(ob) != NULL) {
				return true;
			}
		}
		/* exception: object in texture paint mode, clone brush, use_clone_layer disabled */
		else if (ob->mode & OB_MODE_TEXTURE_PAINT) {
			const Paint *p = BKE_paint_get_active(scene);

			if (p && p->brush && p->brush->imagepaint_tool == PAINT_TOOL_CLONE) {
				if ((scene->toolsettings->imapaint.flag & IMAGEPAINT_PROJECT_LAYER_CLONE) == 0) {
					return true;
				}
			}
		}

		/* no exception met? then don't draw cursor! */
		return false;
	}

	return true;
}


/* Dicas de atalho dos modos de pintura/sculpt no rodapé da viewport (a 2.79 não tem Status Bar).
 * Textos em inglês passam por IFACE_ e seguem a tradução das preferências. */
typedef struct PaintHint {
	const char *key;
	const char *label;
} PaintHint;

#define PAINT_HINTS_MAX 16

static int paint_hints_collect(Scene *scene, int mode, PaintHint hints[PAINT_HINTS_MAX])
{
	const Paint *p = BKE_paint_get_active(scene);
	const Brush *br = p ? BKE_paint_brush((Paint *)p) : NULL;
	int n = 0;

#define HINT(k, l) { hints[n].key = k; hints[n].label = l; n++; } (void)0

	if (br && (br->flag & BRUSH_LINE)) {
		HINT(N_("Drag + release"), N_("Draw line"));
		HINT(N_("Alt"), N_("Snap angle"));
	}
	else if (br && (br->flag & BRUSH_CURVE)) {
		/* curva de pintura: só os atalhos dela, os do pincel confundem aqui */
		HINT(N_("Ctrl LMB"), N_("Add point"));
		HINT(N_("LMB drag"), N_("Move point"));
		HINT(N_("RMB"), N_("Select"));
		HINT("X", N_("Delete point"));
		HINT(N_("Enter"), N_("Paint along curve"));
		HINT("F", N_("Size"));
		HINT(N_("Ctrl Z"), N_("Undo"));
		return n;
	}
	else if (mode == OB_MODE_TEXTURE_PAINT && br &&
	         br->imagepaint_tool == PAINT_TOOL_FILL && (br->flag & BRUSH_USE_GRADIENT))
	{
		HINT(N_("Drag"), N_("Gradient direction"));
	}
	else {
		HINT(N_("LMB"), mode == OB_MODE_SCULPT ? N_("Sculpt") : N_("Paint"));
	}
	HINT("F", N_("Size"));
	HINT(N_("Shift F"), N_("Strength"));

	switch (mode) {
		case OB_MODE_SCULPT:
			HINT(N_("Ctrl LMB"), N_("Invert"));
			HINT(N_("Shift LMB"), N_("Smooth"));
			HINT("E", N_("Stroke type"));
			HINT("X", N_("Draw"));
			HINT("G", N_("Grab"));
			HINT("C", N_("Clay"));
			HINT("M", N_("Mask"));
			break;
		case OB_MODE_VERTEX_PAINT:
			HINT(N_("Ctrl F"), N_("Rotate"));
			HINT("E", N_("Stroke type"));
			HINT("S", N_("Pick color"));
			HINT("X", N_("Swap colors"));
			HINT(N_("Shift K"), N_("Fill color"));
			HINT("M", N_("Face mask"));
			break;
		case OB_MODE_WEIGHT_PAINT:
			HINT("W", N_("Weight"));
			HINT(N_("Ctrl LMB"), N_("Sample weight"));
			HINT(N_("Alt LMB"), N_("Gradient"));
			HINT(N_("Shift K"), N_("Fill weight"));
			HINT("M", N_("Face mask"));
			HINT("V", N_("Vertex mask"));
			break;
		default: /* OB_MODE_TEXTURE_PAINT */
			HINT(N_("Ctrl F"), N_("Rotate"));
			HINT("E", N_("Stroke type"));
			HINT("S", N_("Pick color"));
			HINT("X", N_("Swap colors"));
			HINT(N_("Ctrl LMB"), N_("Invert"));
			break;
	}
	HINT(N_("Ctrl Z"), N_("Undo"));

#undef HINT
	return n;
}

static void draw_paint_hints(Scene *scene, int mode, ARegion *ar, View3D *v3d, const rcti *rect)
{
	PaintHint hints[PAINT_HINTS_MAX];
	const uiStyle *style = UI_style_get();
	const uiFontStyle *fs = &style->widgetlabel;
	const int n = paint_hints_collect(scene, mode, hints);
	const int pad = U.widget_unit / 4;
	const int gap = U.widget_unit;
	const int line_h = UI_UNIT_Y;
	int widths[PAINT_HINTS_MAX], key_w[PAINT_HINTS_MAX];
	int line_start[PAINT_HINTS_MAX + 1];
	int lines = 0, cur = 0, i;

	/* Rodapé, alinhado à esquerda, acima da barra flutuante (Play/Standalone). */
	const int x0 = rect->xmin + U.widget_unit;
	const int base_y = rect->ymin + pad +
	        ((V3D_GAME_IN_HEADER(v3d) && V3D_TOOL_IN_HEADER(v3d)) ? 0 : (UI_UNIT_Y / 2) + 20 + pad);
	const int max_w = rect->xmax - U.widget_unit - x0;

	(void)ar;
	if (n == 0 || max_w <= 0) {
		return;
	}

	line_start[0] = 0;
	for (i = 0; i < n; i++) {
		key_w[i] = UI_fontstyle_string_width(fs, IFACE_(hints[i].key));
		widths[i] = key_w[i] + 2 * pad + pad + UI_fontstyle_string_width(fs, IFACE_(hints[i].label));
		if (cur > 0 && cur + gap + widths[i] > max_w) {
			line_start[++lines] = i;
			cur = 0;
		}
		cur += (cur > 0 ? gap : 0) + widths[i];
	}
	line_start[++lines] = n;

	glEnable(GL_BLEND);
	for (int l = 0; l < lines; l++) {
		/* última linha fica embaixo */
		const int y = base_y + (lines - 1 - l) * (line_h + pad);
		int x = x0;
		int w = 0;

		for (i = line_start[l]; i < line_start[l + 1]; i++) {
			w += (w > 0 ? gap : 0) + widths[i];
		}
		glEnable(GL_BLEND);
		glColor4f(0.0f, 0.0f, 0.0f, 0.55f);
		glRecti(x - pad, y, x + w + pad, y + line_h);

		for (i = line_start[l]; i < line_start[l + 1]; i++) {
			const int ty = y + (line_h - (int)(fs->points * U.pixelsize)) / 2 + 1;

			/* tecla com moldura clara, rótulo ao lado; o BLF desliga o blend a cada texto */
			glEnable(GL_BLEND);
			glColor4f(1.0f, 1.0f, 1.0f, 0.18f);
			glRecti(x, y + 2, x + key_w[i] + 2 * pad, y + line_h - 2);
			UI_ThemeColor(TH_TEXT_HI);
			UI_fontstyle_draw_simple(fs, x + pad, ty, IFACE_(hints[i].key));
			UI_ThemeColorShade(TH_TEXT_HI, -15);
			UI_fontstyle_draw_simple(fs, x + key_w[i] + 3 * pad, ty, IFACE_(hints[i].label));
			x += widths[i] + gap;
		}
	}
	glDisable(GL_BLEND);
}

static void view3d_main_region_draw_info(const bContext *C, Scene *scene,
                                       ARegion *ar, View3D *v3d,
                                       const char *grid_unit, bool render_border)
{
	wmWindowManager *wm = CTX_wm_manager(C);
	RegionView3D *rv3d = ar->regiondata;
	rcti rect;

	/* local coordinate visible rect inside region, to accomodate overlapping ui */
	ED_region_visible_rect(ar, &rect);

	if (rv3d->persp == RV3D_CAMOB) {
		drawviewborder(scene, ar, v3d);
	}
	else if (v3d->flag2 & V3D_RENDER_BORDER) {
		glLineWidth(1.0f);
		setlinestyle(3);
		cpack(0x4040FF);

		sdrawbox(v3d->render_border.xmin * ar->winx, v3d->render_border.ymin * ar->winy,
		         v3d->render_border.xmax * ar->winx, v3d->render_border.ymax * ar->winy);

		setlinestyle(0);
	}

	if (v3d->flag2 & V3D_SHOW_GPENCIL) {
		/* draw grease-pencil stuff - needed to get paint-buffer shown too (since it's 2D) */
		ED_gpencil_draw_view3d(wm, scene, v3d, ar, false);
	}

	if ((v3d->flag2 & V3D_RENDER_OVERRIDE) == 0) {
		Object *ob;

		/* 3d cursor */
		if (is_cursor_visible(scene)) {
			drawcursor(scene, ar, v3d);
		}

		if (U.uiflag & USER_SHOW_ROTVIEWICON)
			draw_view_axis(rv3d, &rect);
		else
			draw_view_icon(rv3d, &rect);

		/* environment preview: the grey and the chrome ball in the bottom right corner */
		if (v3d->env_preview) {
			GPU_env_preview_draw_balls(v3d, (const float (*)[4])rv3d->viewinv, rect.xmax - UI_UNIT_X,
			                           rect.ymin + UI_UNIT_Y, 3 * UI_UNIT_Y);
		}

		ob = OBACT;
		if (U.uiflag & USER_DRAWVIEWINFO)
			draw_selected_name(scene, ob, &rect);

		if (ob && !(U.uiflag2 & USER_HIDE_PAINT_HINTS)) {
			const int paint_modes[] = {OB_MODE_TEXTURE_PAINT, OB_MODE_SCULPT,
			                           OB_MODE_VERTEX_PAINT, OB_MODE_WEIGHT_PAINT};
			for (int m = 0; m < ARRAY_SIZE(paint_modes); m++) {
				if (ob->mode & paint_modes[m]) {
					draw_paint_hints(scene, paint_modes[m], ar, v3d, &rect);
					break;
				}
			}
		}
	}

	if (rv3d->render_engine) {
		view3d_main_region_draw_engine_info(v3d, rv3d, ar, render_border);
		return;
	}

	view3d_draw_loading_notice(&rect);

	if ((v3d->flag2 & V3D_RENDER_OVERRIDE) == 0) {
		if ((U.uiflag & USER_SHOW_FPS) && ED_screen_animation_no_scrub(wm)) {
			ED_scene_draw_fps(scene, &rect);
		}
		else if (U.uiflag & USER_SHOW_VIEWPORTNAME) {
			draw_viewport_name(ar, v3d, &rect);
		}

		if (grid_unit) { /* draw below the viewport name */
			char numstr[32] = "";

			UI_ThemeColor(TH_TEXT_HI);
			if (v3d->grid != 1.0f) {
				BLI_snprintf(numstr, sizeof(numstr), "%s x %.4g", grid_unit, v3d->grid);
			}

			BLF_draw_default_ascii(rect.xmin + U.widget_unit,
			                       rect.ymax - (USER_SHOW_VIEWPORTNAME ? 2 * U.widget_unit : U.widget_unit), 0.0f,
			                       numstr[0] ? numstr : grid_unit, sizeof(numstr));
		}

		if (v3d->flag2 & V3D_SHOW_STATS) {
			draw_viewport_stats(scene, &rect, grid_unit ? 3 : 2);
		}
	}
}

static void view3d_draw_floating_controls(const bContext *C, ARegion *ar, View3D *v3d, Scene *scene)
{
	if (V3D_GAME_IN_HEADER(v3d) && V3D_TOOL_IN_HEADER(v3d)) {
		return;
	}

	bScreen *screen = CTX_wm_screen(C);
	PointerRNA v3dptr;
	PointerRNA gameptr;
	PointerRNA toolptr;
	uiBlock *block;
	uiLayout *layout;
	uiLayout *row;
	rcti rect;
	int x, y;

	/* The Rec Studio has its own big buttons. */
	if (ED_screen_is_rec_studio(screen)) {
		return;
	}

	/* Start at the visible part of the region, so the side panels (T/N)
	 * with region overlap don't cover the buttons. */
	ED_region_visible_rect(ar, &rect);
	x = rect.xmin + UI_UNIT_X / 2;
	y = rect.ymin + (UI_UNIT_Y / 2) + 20;

	RNA_pointer_create(&screen->id, &RNA_SpaceView3D, v3d, &v3dptr);
	RNA_pointer_create(&scene->id, &RNA_SceneGameData, &scene->gm, &gameptr);
	RNA_pointer_create(&scene->id, &RNA_ToolSettings, scene->toolsettings, &toolptr);

	/* Grupo do jogo (Play, Standalone, cadeado, console) em bloco próprio: fora do
	 * Object Mode todos ficam desabilitados juntos, como o Play (game_engine_poll).
	 * Botão desabilitado (o grupo fora do Object Mode, ou o Cook sem .blend salvo) é desenhado
	 * com alpha 0.5, então sempre pinta um fundo opaco antes
	 * para o texto da viewport (ex.: "(1) Armature") não vazar por trás.
	 * Com "Game Controls in Header" o grupo vai para o cabeçalho: o bloco só é medido e
	 * descartado, para o resto da barra continuar no mesmo lugar. */
	{
		const bool game_in_header = V3D_GAME_IN_HEADER(v3d);
		const bool game_ok = (CTX_data_mode_enum(C) == CTX_MODE_OBJECT);
		int end_x = x, end_y = y;

		block = UI_block_begin(C, ar, "view3d_floating_game_controls", UI_EMBOSS);
		layout = UI_block_layout(
		        block, UI_LAYOUT_HORIZONTAL, UI_LAYOUT_HEADER, x, y, UI_UNIT_Y, 1, 0, UI_style_get());
		row = uiLayoutRow(layout, true);
		uiLayoutSetEnabled(row, game_ok);

		/* Cook (convert everything once into the .cooked file) right before Play; Clear Cooked lives in the Cook panel. */
		uiItemO(row, IFACE_("Cook"), ICON_COOK, "GAME_OT_cook");
		uiItemO(row, CTX_IFACE_("Game", "Play"), ICON_PLAY, "VIEW3D_OT_game_start");
		uiItemO(row, "Standalone", ICON_GHOST_ENABLED, "wm.blenderplayer_start");
		uiItemO(row, "Rec Play", ICON_REC_PLAY, "VIEW3D_OT_game_record");
		uiItemR(row, &gameptr, "use_live_ui", UI_ITEM_R_TOGGLE, "",
		        (scene->gm.flag & GAME_LIVE_UI) ? ICON_UNLOCKED : ICON_LOCKED);
		uiItemR(row, &gameptr, "show_console", UI_ITEM_R_TOGGLE, "", ICON_CONSOLE);

		UI_block_layout_resolve(block, &end_x, &end_y);
		UI_block_end(C, block);

		if (game_in_header) {
			BLI_remlink(&ar->uiblocks, block);
			UI_block_free(C, block);
		}
		else if (end_x > x) {
			bTheme *btheme = UI_GetTheme();
			unsigned char col[4];

			copy_v4_v4_uchar(col, (unsigned char *)btheme->tui.wcol_tool.inner);
			col[3] = 255;
			glEnable(GL_BLEND);
			glColor4ubv(col);
			UI_draw_roundbox_corner_set(UI_CNR_ALL);
			UI_draw_roundbox_gl_mode(GL_POLYGON, (float)x, (float)(y - UI_UNIT_Y), (float)end_x, (float)y,
			                         0.2f * U.widget_unit);
			glDisable(GL_BLEND);
		}
		if (!game_in_header) {
			UI_block_draw(C, block);
		}

		x = end_x + UI_UNIT_X / 3;
	}

	if (V3D_TOOL_IN_HEADER(v3d)) {
		return;
	}

	block = UI_block_begin(C, ar, "view3d_floating_controls", UI_EMBOSS);
	layout = UI_block_layout(
	        block, UI_LAYOUT_HORIZONTAL, UI_LAYOUT_HEADER, x, y, UI_UNIT_Y, 1, 0, UI_style_get());
	row = uiLayoutRow(layout, true);

	view3d_header_tool_controls(row, (bContext *)C);

	{
		/* Fundo opaco atrás da barra, como no grupo do jogo: botões não marcados
		 * são translúcidos e somem sobre o céu/chão claro. */
		int end_x = x, end_y = y;
		UI_block_layout_resolve(block, &end_x, &end_y);
		{
			/* Centraliza a barra na viewport, como o Blender 5; se não couber
			 * no centro (janela estreita), fica colada no grupo do jogo. */
			const int center_x = (rect.xmin + rect.xmax) / 2 - (end_x - x) / 2;
			if (center_x > x) {
				UI_block_translate(block, center_x - x, 0);
				end_x += center_x - x;
				x = center_x;
			}
		}
		UI_block_end(C, block);
		{
			/* Um fundo por grupo: os espaços entre grupos ficam transparentes. */
			bTheme *btheme = UI_GetTheme();
			unsigned char col[4];

			copy_v4_v4_uchar(col, (unsigned char *)btheme->tui.wcol_tool.inner);
			col[3] = 255;
			UI_block_draw_group_backgrounds(block, col, 0.2f * U.widget_unit);
		}
	}
	UI_block_draw(C, block);
}

/* Atalhos de debug do jogo no canto superior esquerdo, logo à direita do nome da vista
 * (draw_viewport_name; os mesmos do menu Game > Overlays/Debug). Só ícones; o nome aparece na dica. */
static void view3d_draw_floating_debug_controls(const bContext *C, ARegion *ar, View3D *v3d, Scene *scene)
{
	if (v3d->flag2 & V3D_HIDE_FLOATING_DEBUG_CONTROLS) {
		return;
	}

	PointerRNA gameptr;
	uiBlock *block;
	uiLayout *layout;
	uiLayout *row;
	rcti rect;

	ED_region_visible_rect(ar, &rect);
	RNA_pointer_create(&scene->id, &RNA_SceneGameData, &scene->gm, &gameptr);

	const char *name = view3d_get_name(v3d, ar->regiondata);
	int name_width = (int)BLF_width_default(name, BLF_DRAW_STR_DUMMY_MAX);
	if (v3d->localvd) {
		name_width += (int)BLF_width_default(IFACE_(" (Local)"), BLF_DRAW_STR_DUMMY_MAX);
	}
	const int x = rect.xmin + U.widget_unit + name_width + UI_UNIT_X / 2;
	/* Linha de base do nome em ymax - widget_unit; centraliza os botões nela. */
	const int y = rect.ymax - U.widget_unit + (UI_UNIT_Y * 3) / 4;

	block = UI_block_begin(C, ar, "view3d_floating_debug_controls", UI_EMBOSS);
	layout = UI_block_layout(
	        block, UI_LAYOUT_HORIZONTAL, UI_LAYOUT_HEADER, x, y, UI_UNIT_Y, 1, 0, UI_style_get());
	row = uiLayoutRow(layout, true);
	uiItemR(row, &gameptr, "show_framerate_profile", UI_ITEM_R_TOGGLE | UI_ITEM_R_ICON_ONLY, "", ICON_TIME);
	uiItemR(row, &gameptr, "show_debug_mode", UI_ITEM_R_TOGGLE | UI_ITEM_R_ICON_ONLY, "", ICON_VIEWZOOM);

	UI_block_layout_resolve(block, NULL, NULL);
	UI_block_end(C, block);
	UI_block_draw(C, block);
}

/* Cor do selo atrás do ícone de cada botão dos HUDs; NULL (nome do objeto) fica sem selo. */
static const float *view3d_hud_chip_color(int icon)
{
	static const float blue[3] = {0.22f, 0.48f, 0.82f};
	static const float green[3] = {0.22f, 0.60f, 0.38f};
	static const float purple[3] = {0.54f, 0.36f, 0.76f};
	static const float gray[3] = {0.42f, 0.47f, 0.55f};
	static const float teal[3] = {0.12f, 0.58f, 0.62f};
	static const float orange[3] = {0.86f, 0.55f, 0.14f};
	static const float pink[3] = {0.76f, 0.32f, 0.52f};

	switch (icon) {
		case ICON_CAMERA_DATA: return blue;
		case ICON_RESTRICT_VIEW_OFF: return green;
		case ICON_SEQUENCE: return purple;
		case ICON_SETTINGS: return gray;
		case ICON_SCREEN_BACK: return teal;
		case ICON_LAMP_DATA: return orange;
		case ICON_MATCUBE: return purple;
		case ICON_EMPTY_DATA: return blue;
		case ICON_SOUND: return pink;
		case ICON_FORCE_LENNARDJONES: return orange;
		default: return NULL;
	}
}

/* Fecha e desenha um HUD: barra única arredondada, botões e selos coloridos. */
static void view3d_hud_end(const bContext *C, ARegion *ar, uiBlock *block)
{
	unsigned char col[4];

	UI_block_end(C, block);
	copy_v4_v4_uchar(col, (unsigned char *)UI_GetTheme()->tui.wcol_menu_back.inner);
	col[3] = 225;
	UI_block_draw_bar_background(block, col, 0.22f * U.widget_unit, 0.4f * U.widget_unit);
	UI_block_draw(C, block);
	UI_block_icon_chips_draw(ar, block, view3d_hud_chip_color);
}

/* Barra de ajustes da câmera no topo da viewport, só olhando por uma câmera. Cada botão
 * abre um popover (VIEW3D_PT_camera_hud_*, em space_view3d.py). Liga/desliga em
 * Overlay > Camera HUD (show_camera_hud). */
static void view3d_draw_camera_hud(const bContext *C, ARegion *ar, View3D *v3d)
{
	RegionView3D *rv3d = ar->regiondata;

	if ((v3d->flag2 & V3D_HIDE_CAMERA_HUD) || (v3d->flag2 & V3D_RENDER_OVERRIDE) ||
	    rv3d == NULL || rv3d->persp != RV3D_CAMOB ||
	    v3d->camera == NULL || v3d->camera->type != OB_CAMERA)
	{
		return;
	}
	if (ED_screen_is_rec_studio(CTX_wm_screen(C))) {
		return;
	}

	rcti rect;
	ED_region_visible_rect(ar, &rect);

	const int x = rect.xmin + UI_UNIT_X / 2;
	const int y = rect.ymax - UI_UNIT_Y - (UI_UNIT_Y / 2);

	uiBlock *block = UI_block_begin(C, ar, "view3d_camera_hud", UI_EMBOSS);
	uiLayout *layout = UI_block_layout(
	        block, UI_LAYOUT_HORIZONTAL, UI_LAYOUT_HEADER, x, y, UI_UNIT_Y, 1, 0, UI_style_get());
	uiLayout *row = uiLayoutRow(layout, false);

	uiItemL(row, v3d->camera->id.name + 2, ICON_OUTLINER_OB_CAMERA);
	if ((v3d->camera_hud_hide & V3D_CAMERA_HUD_HIDE_LENS) == 0) {
		uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_camera_hud_lens", "  Lens   ", ICON_CAMERA_DATA);
	}
	if ((v3d->camera_hud_hide & V3D_CAMERA_HUD_HIDE_FOCUS) == 0) {
		uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_camera_hud_focus", "  Focus   ", ICON_RESTRICT_VIEW_OFF);
	}
	if ((v3d->camera_hud_hide & V3D_CAMERA_HUD_HIDE_EFFECTS) == 0) {
		uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_camera_hud_effects", "  Effects   ", ICON_SEQUENCE);
	}
	if ((v3d->camera_hud_hide & V3D_CAMERA_HUD_HIDE_DISPLAY) == 0) {
		uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_camera_hud_display", "  Display   ", ICON_SETTINGS);
	}
	if ((v3d->camera_hud_hide & V3D_CAMERA_HUD_HIDE_VIEWPORT) == 0) {
		uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_camera_hud_viewport", "  Viewport   ", ICON_SCREEN_BACK);
	}

	int end_x = x, end_y = y;
	UI_block_layout_resolve(block, &end_x, &end_y);
	/* Centraliza no topo; se não couber, fica à esquerda. */
	const int center_x = (rect.xmin + rect.xmax) / 2 - (end_x - x) / 2;
	if (center_x > x) {
		UI_block_translate(block, center_x - x, 0);
	}
	view3d_hud_end(C, ar, block);
}

/* Barra de ajustes da luz no topo da viewport, quando o objeto ativo é uma luz. Mesmo esquema
 * do Camera HUD (popovers VIEW3D_PT_light_hud_*). Se o Camera HUD também está na tela, fica
 * logo abaixo dele. Liga/desliga em Overlay > Light HUD (show_light_hud). */
static void view3d_draw_light_hud(const bContext *C, ARegion *ar, View3D *v3d)
{
	RegionView3D *rv3d = ar->regiondata;
	Object *ob = CTX_data_active_object(C);

	if ((v3d->flag2 & V3D_RENDER_OVERRIDE) || rv3d == NULL || ob == NULL ||
	    (ob->type != OB_LAMP && ob->type != OB_EMPTY))
	{
		return;
	}
	const bool is_empty = (ob->type == OB_EMPTY);
	if (is_empty ? (v3d->camera_hud_hide & V3D_EMPTY_HUD_HIDE_ALL) : (v3d->flag2 & V3D_HIDE_LIGHT_HUD)) {
		return;
	}
	if (ED_screen_is_rec_studio(CTX_wm_screen(C))) {
		return;
	}

	const bool camera_hud_on =
	        (v3d->flag2 & V3D_HIDE_CAMERA_HUD) == 0 && rv3d->persp == RV3D_CAMOB &&
	        v3d->camera != NULL && v3d->camera->type == OB_CAMERA;

	rcti rect;
	ED_region_visible_rect(ar, &rect);

	const int x = rect.xmin + UI_UNIT_X / 2;
	const int y = rect.ymax - UI_UNIT_Y - (UI_UNIT_Y / 2) - (camera_hud_on ? UI_UNIT_Y + UI_UNIT_Y / 2 : 0);

	uiBlock *block = UI_block_begin(C, ar, is_empty ? "view3d_empty_hud" : "view3d_light_hud", UI_EMBOSS);
	uiLayout *layout = UI_block_layout(
	        block, UI_LAYOUT_HORIZONTAL, UI_LAYOUT_HEADER, x, y, UI_UNIT_Y, 1, 0, UI_style_get());
	uiLayout *row = uiLayoutRow(layout, false);

	if (is_empty) {
		uiItemL(row, ob->id.name + 2, ICON_OUTLINER_OB_EMPTY);
		if ((v3d->camera_hud_hide & V3D_EMPTY_HUD_HIDE_EMPTY) == 0) {
			uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_empty_hud_empty", "  Empty   ", ICON_EMPTY_DATA);
		}
		if ((v3d->camera_hud_hide & V3D_EMPTY_HUD_HIDE_REVERB) == 0) {
			uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_empty_hud_reverb", "  Reverb   ", ICON_SOUND);
		}
		if ((v3d->camera_hud_hide & V3D_EMPTY_HUD_HIDE_LIGHTNING) == 0) {
			uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_empty_hud_lightning", "  Lightning   ", ICON_FORCE_LENNARDJONES);
		}
	}
	else {
		uiItemL(row, ob->id.name + 2, ICON_OUTLINER_OB_LAMP);
		if ((v3d->camera_hud_hide & V3D_LIGHT_HUD_HIDE_LIGHT) == 0) {
			uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_light_hud_light", "  Light   ", ICON_LAMP_DATA);
		}
		if ((v3d->camera_hud_hide & V3D_LIGHT_HUD_HIDE_SHADOW) == 0) {
			uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_light_hud_shadow", "  Shadow   ", ICON_MATCUBE);
		}
		if ((v3d->camera_hud_hide & V3D_LIGHT_HUD_HIDE_DISPLAY) == 0) {
			uiItemPopoverPanel(row, (bContext *)C, "VIEW3D_PT_light_hud_display", "  Display   ", ICON_SETTINGS);
		}
	}

	int end_x = x, end_y = y;
	UI_block_layout_resolve(block, &end_x, &end_y);
	const int center_x = (rect.xmin + rect.xmax) / 2 - (end_x - x) / 2;
	if (center_x > x) {
		UI_block_translate(block, center_x - x, 0);
	}
	view3d_hud_end(C, ar, block);
}

void view3d_main_region_draw(const bContext *C, ARegion *ar)
{
	const double t_draw_begin = view3d_layer_profile_draw_begin();
	Scene *scene = CTX_data_scene(C);
	View3D *v3d = CTX_wm_view3d(C);
	const char *grid_unit = NULL;
	rcti border_rect;
	bool render_border, clip_border;

	/* if we only redraw render border area, skip opengl draw and also
	 * don't do scissor because it's already set */
	render_border = ED_view3d_calc_render_border(scene, v3d, ar, &border_rect);
	clip_border = (render_border && !BLI_rcti_compare(&ar->drawrct, &border_rect));

	/* draw viewport using opengl */
	if (v3d->drawtype != OB_RENDER || !view3d_main_region_do_render_draw(scene) || clip_border) {
		view3d_main_region_draw_objects(C, scene, v3d, ar, &grid_unit);

#ifdef DEBUG_DRAW
		bl_debug_draw();
#endif
		if (G.debug & G_DEBUG_SIMDATA)
			draw_sim_debug_data(scene, v3d, ar);

		ED_region_pixelspace(ar);
	}

	/* draw viewport using external renderer */
	if (v3d->drawtype == OB_RENDER)
		view3d_main_region_draw_engine(C, scene, ar, v3d, clip_border, &border_rect);

	view3d_main_region_draw_info(C, scene, ar, v3d, grid_unit, render_border);
	view3d_draw_floating_controls(C, ar, v3d, scene);
	view3d_draw_floating_debug_controls(C, ar, v3d, scene);
	view3d_draw_camera_hud(C, ar, v3d);
	view3d_draw_light_hud(C, ar, v3d);

	v3d->flag |= V3D_INVALID_BACKBUF;

	BLI_assert(BLI_listbase_is_empty(&v3d->afterdraw_transp));
	BLI_assert(BLI_listbase_is_empty(&v3d->afterdraw_xray));
	BLI_assert(BLI_listbase_is_empty(&v3d->afterdraw_xraytransp));

	view3d_layer_profile_draw_end(t_draw_begin);
}

#ifdef DEBUG_DRAW
/* debug drawing */
#define _DEBUG_DRAW_QUAD_TOT 1024
#define _DEBUG_DRAW_EDGE_TOT 1024
static float _bl_debug_draw_quads[_DEBUG_DRAW_QUAD_TOT][4][3];
static int   _bl_debug_draw_quads_tot = 0;
static float _bl_debug_draw_edges[_DEBUG_DRAW_QUAD_TOT][2][3];
static int   _bl_debug_draw_edges_tot = 0;
static unsigned int _bl_debug_draw_quads_color[_DEBUG_DRAW_QUAD_TOT];
static unsigned int _bl_debug_draw_edges_color[_DEBUG_DRAW_EDGE_TOT];
static unsigned int _bl_debug_draw_color;

void bl_debug_draw_quad_clear(void)
{
	_bl_debug_draw_quads_tot = 0;
	_bl_debug_draw_edges_tot = 0;
	_bl_debug_draw_color = 0x00FF0000;
}
void bl_debug_color_set(const unsigned int color)
{
	_bl_debug_draw_color = color;
}
void bl_debug_draw_quad_add(const float v0[3], const float v1[3], const float v2[3], const float v3[3])
{
	if (_bl_debug_draw_quads_tot >= _DEBUG_DRAW_QUAD_TOT) {
		printf("%s: max quad count hit %d!", __func__, _bl_debug_draw_quads_tot);
	}
	else {
		float *pt = &_bl_debug_draw_quads[_bl_debug_draw_quads_tot][0][0];
		copy_v3_v3(pt, v0); pt += 3;
		copy_v3_v3(pt, v1); pt += 3;
		copy_v3_v3(pt, v2); pt += 3;
		copy_v3_v3(pt, v3); pt += 3;
		_bl_debug_draw_quads_color[_bl_debug_draw_quads_tot] = _bl_debug_draw_color;
		_bl_debug_draw_quads_tot++;
	}
}
void bl_debug_draw_edge_add(const float v0[3], const float v1[3])
{
	if (_bl_debug_draw_quads_tot >= _DEBUG_DRAW_EDGE_TOT) {
		printf("%s: max edge count hit %d!", __func__, _bl_debug_draw_edges_tot);
	}
	else {
		float *pt = &_bl_debug_draw_edges[_bl_debug_draw_edges_tot][0][0];
		copy_v3_v3(pt, v0); pt += 3;
		copy_v3_v3(pt, v1); pt += 3;
		_bl_debug_draw_edges_color[_bl_debug_draw_edges_tot] = _bl_debug_draw_color;
		_bl_debug_draw_edges_tot++;
	}
}
static void bl_debug_draw(void)
{
	unsigned int color;
	if (_bl_debug_draw_quads_tot) {
		int i;
		color = _bl_debug_draw_quads_color[0];
		cpack(color);
		for (i = 0; i < _bl_debug_draw_quads_tot; i ++) {
			if (_bl_debug_draw_quads_color[i] != color) {
				color = _bl_debug_draw_quads_color[i];
				cpack(color);
			}
			glBegin(GL_LINE_LOOP);
			glVertex3fv(_bl_debug_draw_quads[i][0]);
			glVertex3fv(_bl_debug_draw_quads[i][1]);
			glVertex3fv(_bl_debug_draw_quads[i][2]);
			glVertex3fv(_bl_debug_draw_quads[i][3]);
			glEnd();
		}
	}
	if (_bl_debug_draw_edges_tot) {
		int i;
		color = _bl_debug_draw_edges_color[0];
		cpack(color);
		glBegin(GL_LINES);
		for (i = 0; i < _bl_debug_draw_edges_tot; i ++) {
			if (_bl_debug_draw_edges_color[i] != color) {
				color = _bl_debug_draw_edges_color[i];
				cpack(color);
			}
			glVertex3fv(_bl_debug_draw_edges[i][0]);
			glVertex3fv(_bl_debug_draw_edges[i][1]);
		}
		glEnd();
		color = _bl_debug_draw_edges_color[0];
		cpack(color);
		glPointSize(4.0);
		glBegin(GL_POINTS);
		for (i = 0; i < _bl_debug_draw_edges_tot; i ++) {
			if (_bl_debug_draw_edges_color[i] != color) {
				color = _bl_debug_draw_edges_color[i];
				cpack(color);
			}
			glVertex3fv(_bl_debug_draw_edges[i][0]);
			glVertex3fv(_bl_debug_draw_edges[i][1]);
		}
		glEnd();
	}
}
#endif
