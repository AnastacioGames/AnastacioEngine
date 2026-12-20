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
 * The Original Code is Copyright (C) 2001-2002 by NaN Holding BV.
 * All rights reserved.
 */

/** \file blender/editors/interface/resources.c
 *  \ingroup edinterface
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "MEM_guardedalloc.h"

#include "DNA_screen_types.h"
#include "DNA_space_types.h"
#include "DNA_userdef_types.h"

#include "BLI_blenlib.h"
#include "BLI_utildefines.h"
#include "BLI_math.h"

#include "BKE_addon.h"
#include "BKE_appdir.h"
#include "BKE_DerivedMesh.h"
#include "BKE_global.h"
#include "BKE_main.h"

#include "BIF_gl.h"
#include "BLO_readfile.h"  /* for UserDef version patching. */

#include "IMB_imbuf.h"
#include "IMB_imbuf_types.h"

#include "UI_interface.h"
#include "UI_interface_icons.h"

#include "interface_intern.h"

/* global for themes */
typedef void (*VectorDrawFunc)(int x, int y, int w, int h, float alpha);

/* be sure to keep 'bThemeState' in sync */
static struct bThemeState g_theme_state = {
    NULL,
    SPACE_VIEW3D,
    RGN_TYPE_WINDOW,
};

#define theme_active g_theme_state.theme
#define theme_spacetype g_theme_state.spacetype
#define theme_regionid g_theme_state.regionid

static void ui_bg_tile_free(void);

void ui_resources_init(void)
{
	UI_icons_init(BIFICONID_LAST);
}

void ui_resources_free(void)
{
	ui_bg_tile_free();
	UI_icons_free();
}


/* ******************************************************** */
/*    THEMES */
/* ******************************************************** */

const uchar *UI_ThemeGetColorPtr(bTheme *btheme, int spacetype, int colorid)
{
	ThemeSpace *ts = NULL;
	static char error[4] = {240, 0, 240, 255};
	static char alert[4] = {240, 60, 60, 255};
	static char headerdesel[4] = {0, 0, 0, 255};
	static char setting = 0;
	const char *cp = error;

	/* ensure we're not getting a color after running BKE_blender_userdef_free */
	BLI_assert(BLI_findindex(&U.themes, theme_active) != -1);
	BLI_assert(colorid != TH_UNDEFINED);

	if (btheme) {

		/* first check for ui buttons theme */
		if (colorid < TH_THEMEUI) {

			switch (colorid) {

				case TH_REDALERT:
					cp = alert; break;
			}
		}
		else {

			switch (spacetype) {
				case SPACE_BUTS:
					ts = g_theme_state.video_properties ? &btheme->tvideo : &btheme->tbuts;
					break;
				case SPACE_VIEW3D:
					ts = &btheme->tv3d;
					break;
				case SPACE_IPO:
					ts = &btheme->tipo;
					break;
				case SPACE_FILE:
					ts = &btheme->tfile;
					break;
				case SPACE_NLA:
					ts = &btheme->tnla;
					break;
				case SPACE_ACTION:
					ts = &btheme->tact;
					break;
				case SPACE_SEQ:
					ts = &btheme->tseq;
					break;
				case SPACE_IMAGE:
					ts = &btheme->tima;
					break;
				case SPACE_TEXT:
					ts = &btheme->text;
					break;
				case SPACE_OUTLINER:
					ts = &btheme->toops;
					break;
				case SPACE_INFO:
					ts = &btheme->tinfo;
					break;
				case SPACE_USERPREF:
					ts = &btheme->tuserpref;
					break;
				case SPACE_CONSOLE:
					ts = &btheme->tconsole;
					break;
				case SPACE_TIME:
					ts = &btheme->ttime;
					break;
				case SPACE_NODE:
					ts = &btheme->tnode;
					break;
				case SPACE_LOGIC:
					ts = &btheme->tlogic;
					break;
				case SPACE_MINDMAP:
					ts = &btheme->tmindmap;
					break;
				case SPACE_CLIP:
					ts = &btheme->tclip;
					break;
				default:
					ts = &btheme->tv3d;
					break;
			}

			switch (colorid) {
				case TH_BACK:
					if (ELEM(theme_regionid, RGN_TYPE_WINDOW, RGN_TYPE_PREVIEW))
						cp = ts->back;
					else if (theme_regionid == RGN_TYPE_CHANNELS)
						cp = ts->list;
					else if (theme_regionid == RGN_TYPE_HEADER)
						cp = ts->header;
					else if (theme_regionid == RGN_TYPE_NAV_BAR)
						cp = ts->navigation_bar;
					else
						cp = ts->button;
					break;
				case TH_LOW_GRAD:
					cp = ts->gradients.gradient;
					break;
				case TH_HIGH_GRAD:
					cp = ts->gradients.high_gradient;
					break;
				case TH_SHOW_BACK_GRAD:
					cp = &setting;
					setting = ts->gradients.show_grad;
					break;
				case TH_TEXT:
					if (theme_regionid == RGN_TYPE_WINDOW)
						cp = ts->text;
					else if (theme_regionid == RGN_TYPE_CHANNELS)
						cp = ts->list_text;
					else if (theme_regionid == RGN_TYPE_HEADER)
						cp = ts->header_text;
					else
						cp = ts->button_text;
					break;
				case TH_TEXT_HI:
					if (theme_regionid == RGN_TYPE_WINDOW)
						cp = ts->text_hi;
					else if (theme_regionid == RGN_TYPE_CHANNELS)
						cp = ts->list_text_hi;
					else if (theme_regionid == RGN_TYPE_HEADER)
						cp = ts->header_text_hi;
					else
						cp = ts->button_text_hi;
					break;
				case TH_TITLE:
					if (theme_regionid == RGN_TYPE_WINDOW)
						cp = ts->title;
					else if (theme_regionid == RGN_TYPE_CHANNELS)
						cp = ts->list_title;
					else if (theme_regionid == RGN_TYPE_HEADER)
						cp = ts->header_title;
					else
						cp = ts->button_title;
					break;

				case TH_HEADER:
					cp = ts->header; break;
				case TH_HEADERDESEL:
					/* we calculate a dynamic builtin header deselect color,
					 * also for pulldowns... */
					cp = ts->header;
					headerdesel[0] = cp[0] > 10 ? cp[0] - 10 : 0;
					headerdesel[1] = cp[1] > 10 ? cp[1] - 10 : 0;
					headerdesel[2] = cp[2] > 10 ? cp[2] - 10 : 0;
					cp = headerdesel;
					break;
				case TH_HEADER_TEXT:
					cp = ts->header_text; break;
				case TH_HEADER_TEXT_HI:
					cp = ts->header_text_hi; break;

				case TH_PANEL_HEADER:
					cp = ts->panelcolors.header; break;
				case TH_PANEL_BACK:
					cp = ts->panelcolors.back; break;
				case TH_PANEL_SUB_BACK:
					cp = ts->panelcolors.sub_back; break;
				case TH_PANEL_SHOW_HEADER:
					cp = &setting;
					setting = ts->panelcolors.show_header;
					break;
				case TH_PANEL_SHOW_BACK:
					cp = &setting;
					setting = ts->panelcolors.show_back;
					break;

				case TH_BUTBACK:
					cp = ts->button; break;
				case TH_BUTBACK_TEXT:
					cp = ts->button_text; break;
				case TH_BUTBACK_TEXT_HI:
					cp = ts->button_text_hi; break;

				case TH_TAB_ACTIVE:
					cp = ts->tab_active; break;
				case TH_TAB_INACTIVE:
					cp = ts->tab_inactive; break;
				case TH_TAB_BACK:
					cp = ts->tab_back; break;
				case TH_TAB_OUTLINE:
					cp = ts->tab_outline; break;

				case TH_SHADE1:
					cp = ts->shade1; break;
				case TH_SHADE2:
					cp = ts->shade2; break;
				case TH_HILITE:
					cp = ts->hilite; break;

				case TH_GRID:
					cp = ts->grid; break;
				case TH_VIEW_OVERLAY:
					cp = ts->view_overlay; break;
				case TH_WIRE:
					cp = ts->wire; break;
				case TH_WIRE_INNER:
					cp = ts->syntaxr; break;
				case TH_WIRE_EDIT:
					cp = ts->wire_edit; break;
				case TH_LAMP:
					cp = ts->lamp; break;
				case TH_SPEAKER:
					cp = ts->speaker; break;
				case TH_CAMERA:
					cp = ts->camera; break;
				case TH_EMPTY:
					cp = ts->empty; break;
				case TH_SELECT:
					cp = ts->select; break;
				case TH_ACTIVE:
					cp = ts->active; break;
				case TH_GROUP:
					cp = ts->group; break;
				case TH_GROUP_ACTIVE:
					cp = ts->group_active; break;
				case TH_TRANSFORM:
					cp = ts->transform; break;
				case TH_VERTEX:
					cp = ts->vertex; break;
				case TH_VERTEX_SELECT:
					cp = ts->vertex_select; break;
				case TH_VERTEX_BEVEL:
					cp = ts->vertex_bevel; break;
				case TH_VERTEX_UNREFERENCED:
					cp = ts->vertex_unreferenced; break;
				case TH_VERTEX_SIZE:
					cp = &ts->vertex_size; break;
				case TH_OUTLINE_WIDTH:
					cp = &ts->outline_width; break;
				case TH_EDGE:
					cp = ts->edge; break;
				case TH_EDGE_SELECT:
					cp = ts->edge_select; break;
				case TH_EDGE_SEAM:
					cp = ts->edge_seam; break;
				case TH_EDGE_SHARP:
					cp = ts->edge_sharp; break;
				case TH_EDGE_CREASE:
					cp = ts->edge_crease; break;
				case TH_EDGE_BEVEL:
					cp = ts->edge_bevel; break;
				case TH_EDITMESH_ACTIVE:
					cp = ts->editmesh_active; break;
				case TH_EDGE_FACESEL:
					cp = ts->edge_facesel; break;
				case TH_FACE:
					cp = ts->face; break;
				case TH_FACE_SELECT:
					cp = ts->face_select; break;
				case TH_FACE_DOT:
					cp = ts->face_dot; break;
				case TH_FACEDOT_SIZE:
					cp = &ts->facedot_size; break;
				case TH_DRAWEXTRA_EDGELEN:
					cp = ts->extra_edge_len; break;
				case TH_DRAWEXTRA_EDGEANG:
					cp = ts->extra_edge_angle; break;
				case TH_DRAWEXTRA_FACEAREA:
					cp = ts->extra_face_area; break;
				case TH_DRAWEXTRA_FACEANG:
					cp = ts->extra_face_angle; break;
				case TH_NORMAL:
					cp = ts->normal; break;
				case TH_VNORMAL:
					cp = ts->vertex_normal; break;
				case TH_LNORMAL:
					cp = ts->loop_normal; break;
				case TH_BONE_SOLID:
					cp = ts->bone_solid; break;
				case TH_BONE_POSE:
					cp = ts->bone_pose; break;
				case TH_BONE_POSE_ACTIVE:
					cp = ts->bone_pose_active; break;
				case TH_STRIP:
					cp = ts->strip; break;
				case TH_STRIP_SELECT:
					cp = ts->strip_select; break;
				case TH_KEYTYPE_KEYFRAME:
					cp = ts->keytype_keyframe; break;
				case TH_KEYTYPE_KEYFRAME_SELECT:
					cp = ts->keytype_keyframe_select; break;
				case TH_KEYTYPE_EXTREME:
					cp = ts->keytype_extreme; break;
				case TH_KEYTYPE_EXTREME_SELECT:
					cp = ts->keytype_extreme_select; break;
				case TH_KEYTYPE_BREAKDOWN:
					cp = ts->keytype_breakdown; break;
				case TH_KEYTYPE_BREAKDOWN_SELECT:
					cp = ts->keytype_breakdown_select; break;
				case TH_KEYTYPE_JITTER:
					cp = ts->keytype_jitter; break;
				case TH_KEYTYPE_JITTER_SELECT:
					cp = ts->keytype_jitter_select; break;
				case TH_KEYBORDER:
					cp = ts->keyborder; break;
				case TH_KEYBORDER_SELECT:
					cp = ts->keyborder_select; break;
				case TH_CFRAME:
					cp = ts->cframe; break;
				case TH_TIME_KEYFRAME:
					cp = ts->time_keyframe; break;
				case TH_TIME_GP_KEYFRAME:
					cp = ts->time_gp_keyframe; break;
				case TH_NURB_ULINE:
					cp = ts->nurb_uline; break;
				case TH_NURB_VLINE:
					cp = ts->nurb_vline; break;
				case TH_NURB_SEL_ULINE:
					cp = ts->nurb_sel_uline; break;
				case TH_NURB_SEL_VLINE:
					cp = ts->nurb_sel_vline; break;
				case TH_ACTIVE_SPLINE:
					cp = ts->act_spline; break;
				case TH_ACTIVE_VERT:
					cp = ts->lastsel_point; break;
				case TH_HANDLE_FREE:
					cp = ts->handle_free; break;
				case TH_HANDLE_AUTO:
					cp = ts->handle_auto; break;
				case TH_HANDLE_AUTOCLAMP:
					cp = ts->handle_auto_clamped; break;
				case TH_HANDLE_VECT:
					cp = ts->handle_vect; break;
				case TH_HANDLE_ALIGN:
					cp = ts->handle_align; break;
				case TH_HANDLE_SEL_FREE:
					cp = ts->handle_sel_free; break;
				case TH_HANDLE_SEL_AUTO:
					cp = ts->handle_sel_auto; break;
				case TH_HANDLE_SEL_AUTOCLAMP:
					cp = ts->handle_sel_auto_clamped; break;
				case TH_HANDLE_SEL_VECT:
					cp = ts->handle_sel_vect; break;
				case TH_HANDLE_SEL_ALIGN:
					cp = ts->handle_sel_align; break;
				case TH_FREESTYLE_EDGE_MARK:
					cp = ts->freestyle_edge_mark; break;
				case TH_FREESTYLE_FACE_MARK:
					cp = ts->freestyle_face_mark; break;

				case TH_SYNTAX_B:
					cp = ts->syntaxb; break;
				case TH_SYNTAX_V:
					cp = ts->syntaxv; break;
				case TH_SYNTAX_C:
					cp = ts->syntaxc; break;
				case TH_SYNTAX_L:
					cp = ts->syntaxl; break;
				case TH_SYNTAX_D:
					cp = ts->syntaxd; break;
				case TH_SYNTAX_R:
					cp = ts->syntaxr; break;
				case TH_SYNTAX_N:
					cp = ts->syntaxn; break;
				case TH_SYNTAX_S:
					cp = ts->syntaxs; break;

				case TH_NODE:
					cp = ts->syntaxl; break;
				case TH_NODE_INPUT:
					cp = ts->syntaxn; break;
				case TH_NODE_OUTPUT:
					cp = ts->nodeclass_output; break;
				case TH_NODE_COLOR:
					cp = ts->syntaxb; break;
				case TH_NODE_FILTER:
					cp = ts->nodeclass_filter; break;
				case TH_NODE_VECTOR:
					cp = ts->nodeclass_vector; break;
				case TH_NODE_TEXTURE:
					cp = ts->nodeclass_texture; break;
				case TH_NODE_PATTERN:
					cp = ts->nodeclass_pattern; break;
				case TH_NODE_SCRIPT:
					cp = ts->nodeclass_script; break;
				case TH_NODE_LAYOUT:
					cp = ts->nodeclass_layout; break;
				case TH_NODE_SHADER:
					cp = ts->nodeclass_shader; break;
				case TH_NODE_CONVERTOR:
					cp = ts->syntaxv; break;
				case TH_NODE_GROUP:
					cp = ts->syntaxc; break;
				case TH_NODE_INTERFACE:
					cp = ts->console_output; break;
				case TH_NODE_FRAME:
					cp = ts->movie; break;
				case TH_NODE_MATTE:
					cp = ts->syntaxs; break;
				case TH_NODE_DISTORT:
					cp = ts->syntaxd; break;
				case TH_NODE_CURVING:
					cp = &ts->noodle_curving; break;

				case TH_SEQ_MOVIE:
					cp = ts->movie; break;
				case TH_SEQ_MOVIECLIP:
					cp = ts->movieclip; break;
				case TH_SEQ_MASK:
					cp = ts->mask; break;
				case TH_SEQ_IMAGE:
					cp = ts->image; break;
				case TH_SEQ_SCENE:
					cp = ts->scene; break;
				case TH_SEQ_AUDIO:
					cp = ts->audio; break;
				case TH_SEQ_EFFECT:
					cp = ts->effect; break;
				case TH_SEQ_TRANSITION:
					cp = ts->transition; break;
				case TH_SEQ_META:
					cp = ts->meta; break;
				case TH_SEQ_TEXT:
					cp = ts->text_strip; break;
				case TH_SEQ_PREVIEW:
					cp = ts->preview_back; break;

				case TH_CONSOLE_OUTPUT:
					cp = ts->console_output; break;
				case TH_CONSOLE_INPUT:
					cp = ts->console_input; break;
				case TH_CONSOLE_INFO:
					cp = ts->console_info; break;
				case TH_CONSOLE_ERROR:
					cp = ts->console_error; break;
				case TH_CONSOLE_CURSOR:
					cp = ts->console_cursor; break;
				case TH_CONSOLE_SELECT:
					cp = ts->console_select; break;

				case TH_HANDLE_VERTEX:
					cp = ts->handle_vertex;
					break;
				case TH_HANDLE_VERTEX_SELECT:
					cp = ts->handle_vertex_select;
					break;
				case TH_HANDLE_VERTEX_SIZE:
					cp = &ts->handle_vertex_size;
					break;

				case TH_GP_VERTEX:
					cp = ts->gp_vertex;
					break;
				case TH_GP_VERTEX_SELECT:
					cp = ts->gp_vertex_select;
					break;
				case TH_GP_VERTEX_SIZE:
					cp = &ts->gp_vertex_size;
					break;

				case TH_DOPESHEET_CHANNELOB:
					cp = ts->ds_channel;
					break;
				case TH_DOPESHEET_CHANNELSUBOB:
					cp = ts->ds_subchannel;
					break;

				case TH_PREVIEW_BACK:
					cp = ts->preview_back;
					break;

				case TH_STITCH_PREVIEW_FACE:
					cp = ts->preview_stitch_face;
					break;

				case TH_STITCH_PREVIEW_EDGE:
					cp = ts->preview_stitch_edge;
					break;

				case TH_STITCH_PREVIEW_VERT:
					cp = ts->preview_stitch_vert;
					break;

				case TH_STITCH_PREVIEW_STITCHABLE:
					cp = ts->preview_stitch_stitchable;
					break;

				case TH_STITCH_PREVIEW_UNSTITCHABLE:
					cp = ts->preview_stitch_unstitchable;
					break;
				case TH_STITCH_PREVIEW_ACTIVE:
					cp = ts->preview_stitch_active;
					break;

				case TH_PAINT_CURVE_HANDLE:
					cp = ts->paint_curve_handle;
					break;
				case TH_PAINT_CURVE_PIVOT:
					cp = ts->paint_curve_pivot;
					break;

				case TH_METADATA_BG:
					cp = ts->metadatabg;
					break;
				case TH_METADATA_TEXT:
					cp = ts->metadatatext;
					break;

				case TH_LOGIC_SENSOR:
					cp = ts->logic_sensor;
					break;
				case TH_LOGIC_CONTROLLER:
					cp = ts->logic_controller;
					break;
				case TH_LOGIC_ACTUATOR:
					cp = ts->logic_actuator;
					break;
				case TH_LOGIC_WIRE:
					cp = ts->logic_wire;
					break;
				case TH_LOGIC_WIRE_ACTIVE:
					cp = ts->logic_wire_active;
					break;
				case TH_LOGIC_WARNING:
					cp = ts->logic_warning;
					break;
				case TH_LOGIC_BODY:
					cp = ts->logic_body;
					break;

				case TH_UV_OTHERS:
					cp = ts->uv_others;
					break;
				case TH_UV_SHADOW:
					cp = ts->uv_shadow;
					break;

				case TH_MARKER_OUTLINE:
					cp = ts->marker_outline; break;
				case TH_MARKER:
					cp = ts->marker; break;
				case TH_ACT_MARKER:
					cp = ts->act_marker; break;
				case TH_SEL_MARKER:
					cp = ts->sel_marker; break;
				case TH_BUNDLE_SOLID:
					cp = ts->bundle_solid; break;
				case TH_DIS_MARKER:
					cp = ts->dis_marker; break;
				case TH_PATH_BEFORE:
					cp = ts->path_before; break;
				case TH_PATH_AFTER:
					cp = ts->path_after; break;
				case TH_CAMERA_PATH:
					cp = ts->camera_path; break;
				case TH_LOCK_MARKER:
					cp = ts->lock_marker; break;

				case TH_MATCH:
					cp = ts->match;
					break;

				case TH_SELECT_HIGHLIGHT:
					cp = ts->selected_highlight;
					break;

				case TH_SKIN_ROOT:
					cp = ts->skin_root;
					break;

				case TH_ANIM_ACTIVE:
					cp = ts->anim_active;
					break;
				case TH_ANIM_INACTIVE:
					cp = ts->anim_non_active;
					break;

				case TH_NLA_TWEAK:
					cp = ts->nla_tweaking;
					break;
				case TH_NLA_TWEAK_DUPLI:
					cp = ts->nla_tweakdupli;
					break;

				case TH_NLA_TRANSITION:
					cp = ts->nla_transition;
					break;
				case TH_NLA_TRANSITION_SEL:
					cp = ts->nla_transition_sel;
					break;
				case TH_NLA_META:
					cp = ts->nla_meta;
					break;
				case TH_NLA_META_SEL:
					cp = ts->nla_meta_sel;
					break;
				case TH_NLA_SOUND:
					cp = ts->nla_sound;
					break;
				case TH_NLA_SOUND_SEL:
					cp = ts->nla_sound_sel;
					break;

				case TH_WIDGET_EMBOSS:
					cp = btheme->tui.widget_emboss; break;

				case TH_AXIS_X:
					cp = btheme->tui.xaxis; break;
				case TH_AXIS_Y:
					cp = btheme->tui.yaxis; break;
				case TH_AXIS_Z:
					cp = btheme->tui.zaxis; break;

				case TH_ICON_SCENE:
					cp = btheme->tui.icon_scene;
					break;
				case TH_ICON_COLLECTION:
					cp = btheme->tui.icon_collection;
					break;
				case TH_ICON_OBJECT:
					cp = btheme->tui.icon_object;
					break;
				case TH_ICON_OBJECT_DATA:
					cp = btheme->tui.icon_object_data;
					break;
				case TH_ICON_MODIFIER:
					cp = btheme->tui.icon_modifier;
					break;
				case TH_ICON_SHADING:
					cp = btheme->tui.icon_shading;
					break;

				case TH_INFO_SELECTED:
					cp = ts->info_selected;
					break;
				case TH_INFO_SELECTED_TEXT:
					cp = ts->info_selected_text;
					break;
				case TH_INFO_ERROR:
					cp = ts->info_error;
					break;
				case TH_INFO_ERROR_TEXT:
					cp = ts->info_error_text;
					break;
				case TH_INFO_WARNING:
					cp = ts->info_warning;
					break;
				case TH_INFO_WARNING_TEXT:
					cp = ts->info_warning_text;
					break;
				case TH_INFO_INFO:
					cp = ts->info_info;
					break;
				case TH_INFO_INFO_TEXT:
					cp = ts->info_info_text;
					break;
				case TH_INFO_DEBUG:
					cp = ts->info_debug;
					break;
				case TH_INFO_DEBUG_TEXT:
					cp = ts->info_debug_text;
					break;
				case TH_V3D_CLIPPING_BORDER:
					cp = ts->clipping_border_3d;
					break;
			}
		}
	}

	return (const uchar *)cp;
}

/* use this call to init new bone color sets in Theme */
static void ui_theme_init_boneColorSets(bTheme *btheme)
{
	int i;

	/* define default color sets - currently we only define 15 of these, though that should be ample */
	/* set 1 */
	rgba_char_args_set(btheme->tarm[0].solid, 0x9a, 0x00, 0x00, 255);
	rgba_char_args_set(btheme->tarm[0].select, 0xbd, 0x11, 0x11, 255);
	rgba_char_args_set(btheme->tarm[0].active, 0xf7, 0x0a, 0x0a, 255);
	/* set 2 */
	rgba_char_args_set(btheme->tarm[1].solid, 0xf7, 0x40, 0x18, 255);
	rgba_char_args_set(btheme->tarm[1].select, 0xf6, 0x69, 0x13, 255);
	rgba_char_args_set(btheme->tarm[1].active, 0xfa, 0x99, 0x00, 255);
	/* set 3 */
	rgba_char_args_set(btheme->tarm[2].solid, 0x1e, 0x91, 0x09, 255);
	rgba_char_args_set(btheme->tarm[2].select, 0x59, 0xb7, 0x0b, 255);
	rgba_char_args_set(btheme->tarm[2].active, 0x83, 0xef, 0x1d, 255);
	/* set 4 */
	rgba_char_args_set(btheme->tarm[3].solid, 0x0a, 0x36, 0x94, 255);
	rgba_char_args_set(btheme->tarm[3].select, 0x36, 0x67, 0xdf, 255);
	rgba_char_args_set(btheme->tarm[3].active, 0x5e, 0xc1, 0xef, 255);
	/* set 5 */
	rgba_char_args_set(btheme->tarm[4].solid, 0xa9, 0x29, 0x4e, 255);
	rgba_char_args_set(btheme->tarm[4].select, 0xc1, 0x41, 0x6a, 255);
	rgba_char_args_set(btheme->tarm[4].active, 0xf0, 0x5d, 0x91, 255);
	/* set 6 */
	rgba_char_args_set(btheme->tarm[5].solid, 0x43, 0x0c, 0x78, 255);
	rgba_char_args_set(btheme->tarm[5].select, 0x54, 0x3a, 0xa3, 255);
	rgba_char_args_set(btheme->tarm[5].active, 0x87, 0x64, 0xd5, 255);
	/* set 7 */
	rgba_char_args_set(btheme->tarm[6].solid, 0x24, 0x78, 0x5a, 255);
	rgba_char_args_set(btheme->tarm[6].select, 0x3c, 0x95, 0x79, 255);
	rgba_char_args_set(btheme->tarm[6].active, 0x6f, 0xb6, 0xab, 255);
	/* set 8 */
	rgba_char_args_set(btheme->tarm[7].solid, 0x4b, 0x70, 0x7c, 255);
	rgba_char_args_set(btheme->tarm[7].select, 0x6a, 0x86, 0x91, 255);
	rgba_char_args_set(btheme->tarm[7].active, 0x9b, 0xc2, 0xcd, 255);
	/* set 9 */
	rgba_char_args_set(btheme->tarm[8].solid, 0xf4, 0xc9, 0x0c, 255);
	rgba_char_args_set(btheme->tarm[8].select, 0xee, 0xc2, 0x36, 255);
	rgba_char_args_set(btheme->tarm[8].active, 0xf3, 0xff, 0x00, 255);
	/* set 10 */
	rgba_char_args_set(btheme->tarm[9].solid, 0x1e, 0x20, 0x24, 255);
	rgba_char_args_set(btheme->tarm[9].select, 0x48, 0x4c, 0x56, 255);
	rgba_char_args_set(btheme->tarm[9].active, 0xff, 0xff, 0xff, 255);
	/* set 11 */
	rgba_char_args_set(btheme->tarm[10].solid, 0x6f, 0x2f, 0x6a, 255);
	rgba_char_args_set(btheme->tarm[10].select, 0x98, 0x45, 0xbe, 255);
	rgba_char_args_set(btheme->tarm[10].active, 0xd3, 0x30, 0xd6, 255);
	/* set 12 */
	rgba_char_args_set(btheme->tarm[11].solid, 0x6c, 0x8e, 0x22, 255);
	rgba_char_args_set(btheme->tarm[11].select, 0x7f, 0xb0, 0x22, 255);
	rgba_char_args_set(btheme->tarm[11].active, 0xbb, 0xef, 0x5b, 255);
	/* set 13 */
	rgba_char_args_set(btheme->tarm[12].solid, 0x8d, 0x8d, 0x8d, 255);
	rgba_char_args_set(btheme->tarm[12].select, 0xb0, 0xb0, 0xb0, 255);
	rgba_char_args_set(btheme->tarm[12].active, 0xde, 0xde, 0xde, 255);
	/* set 14 */
	rgba_char_args_set(btheme->tarm[13].solid, 0x83, 0x43, 0x26, 255);
	rgba_char_args_set(btheme->tarm[13].select, 0x8b, 0x58, 0x11, 255);
	rgba_char_args_set(btheme->tarm[13].active, 0xbd, 0x6a, 0x11, 255);
	/* set 15 */
	rgba_char_args_set(btheme->tarm[14].solid, 0x08, 0x31, 0x0e, 255);
	rgba_char_args_set(btheme->tarm[14].select, 0x1c, 0x43, 0x0b, 255);
	rgba_char_args_set(btheme->tarm[14].active, 0x34, 0x62, 0x2b, 255);

	/* reset flags too */
	for (i = 0; i < 20; i++)
		btheme->tarm[i].flag = 0;
}

/* use this call to init new variables in themespace, if they're same for all */
static void ui_theme_init_new_do(ThemeSpace *ts)
{
	rgba_char_args_set(ts->header_text,    0, 0, 0, 255);
	rgba_char_args_set(ts->header_title,   0, 0, 0, 255);
	rgba_char_args_set(ts->header_text_hi, 255, 255, 255, 255);

#if 0
	rgba_char_args_set(ts->panel_text,     0, 0, 0, 255);
	rgba_char_args_set(ts->panel_title,        0, 0, 0, 255);
	rgba_char_args_set(ts->panel_text_hi,  255, 255, 255, 255);
#endif

	ts->panelcolors.show_back = false;
	ts->panelcolors.show_header = false;
	rgba_char_args_set(ts->panelcolors.back,   114, 114, 114, 128);
	rgba_char_args_set(ts->panelcolors.header, 0, 0, 0, 25);
	rgba_char_args_set(ts->panelcolors.sub_back, 0, 0, 0, 25);

	rgba_char_args_set(ts->button,         145, 145, 145, 245);
	rgba_char_args_set(ts->button_title,   0, 0, 0, 255);
	rgba_char_args_set(ts->button_text,    0, 0, 0, 255);
	rgba_char_args_set(ts->button_text_hi, 255, 255, 255, 255);

	rgba_char_args_set(ts->list,           165, 165, 165, 255);
	rgba_char_args_set(ts->list_title,     0, 0, 0, 255);
	rgba_char_args_set(ts->list_text,      0, 0, 0, 255);
	rgba_char_args_set(ts->list_text_hi,   255, 255, 255, 255);

	rgba_char_args_set(ts->tab_active,     114, 114, 114, 255);
	rgba_char_args_set(ts->tab_inactive,   83, 83, 83, 255);
	rgba_char_args_set(ts->tab_back,       64, 64, 64, 255);
	rgba_char_args_set(ts->tab_outline,    60, 60, 60, 255);
}

static void ui_theme_init_new(bTheme *btheme)
{
	ThemeSpace *ts;

	for (ts = UI_THEMESPACE_START(btheme); ts != UI_THEMESPACE_END(btheme); ts++) {
		ui_theme_init_new_do(ts);
	}
}

static void ui_theme_space_init_handles_color(ThemeSpace *theme_space)
{
	rgba_char_args_set(theme_space->handle_free, 0, 0, 0, 255);
	rgba_char_args_set(theme_space->handle_auto, 0x90, 0x90, 0x00, 255);
	rgba_char_args_set(theme_space->handle_vect, 0x40, 0x90, 0x30, 255);
	rgba_char_args_set(theme_space->handle_align, 0x80, 0x30, 0x60, 255);
	rgba_char_args_set(theme_space->handle_sel_free, 0, 0, 0, 255);
	rgba_char_args_set(theme_space->handle_sel_auto, 0xf0, 0xff, 0x40, 255);
	rgba_char_args_set(theme_space->handle_sel_vect, 0x40, 0xc0, 0x30, 255);
	rgba_char_args_set(theme_space->handle_sel_align, 0xf0, 0x90, 0xa0, 255);
	rgba_char_args_set(theme_space->handle_vertex, 0x00, 0x00, 0x00, 0xff);
	rgba_char_args_set(theme_space->handle_vertex_select, 0xff, 0xff, 0, 0xff);
	rgba_char_args_set(theme_space->act_spline, 0xdb, 0x25, 0x12, 255);
}

/**
 * initialize default theme
 * \note: when you add new colors, created & saved themes need initialized
 * use function below, init_userdef_do_versions()
 */
void ui_theme_init_default(void)
{
	bTheme *btheme;

	/* we search for the theme with name Default */
	btheme = BLI_findstring(&U.themes, "Default", offsetof(bTheme, name));

	if (btheme == NULL) {
		btheme = MEM_callocN(sizeof(bTheme), "theme");
		BLI_addtail(&U.themes, btheme);
		strcpy(btheme->name, "Default");
	}

	UI_SetTheme(0, 0);  /* make sure the global used in this file is set */

	/* UI buttons */
	ui_widget_color_init(&btheme->tui);

	btheme->tui.iconfile[0] = 0;
	btheme->tui.bg_tile_image[0] = 0;
	btheme->tui.bg_tile_strength = 0.25f;
	btheme->tui.bg_tile_scale = 1.0f;
	rgba_char_args_set(btheme->tui.bg_tile_tint, 255, 255, 255, 255);
	rgba_char_args_set(btheme->tui.wcol_tooltip.text, 255, 255, 255, 255);
	rgba_char_args_set_fl(btheme->tui.widget_emboss, 1.0f, 1.0f, 1.0f, 0.02f);

	rgba_char_args_set(btheme->tui.xaxis, 220,   0,   0, 255);
	rgba_char_args_set(btheme->tui.yaxis,   0, 220,   0, 255);
	rgba_char_args_set(btheme->tui.zaxis,   0,   0, 220, 255);

	btheme->tui.menu_shadow_fac = 0.5f;
	btheme->tui.menu_shadow_width = 12;

	/* Bone Color Sets */
	ui_theme_init_boneColorSets(btheme);

	/* common (new) variables */
	ui_theme_init_new(btheme);

	/* space view3d */
	rgba_char_args_set_fl(btheme->tv3d.back,       0.225, 0.225, 0.225, 1.0);
	rgba_char_args_set(btheme->tv3d.text,       0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.text_hi, 255, 255, 255, 255);

	rgba_char_args_set_fl(btheme->tv3d.header,  0.45, 0.45, 0.45, 1.0);
	rgba_char_args_set_fl(btheme->tv3d.button,  0.45, 0.45, 0.45, 0.5);
//	rgba_char_args_set(btheme->tv3d.panel,      165, 165, 165, 127);

	rgba_char_args_set(btheme->tv3d.shade1,  160, 160, 160, 100);
	rgba_char_args_set(btheme->tv3d.shade2,  0x7f, 0x70, 0x70, 100);

	rgba_char_args_set_fl(btheme->tv3d.grid,     0.251, 0.251, 0.251, 1.0);
	rgba_char_args_set(btheme->tv3d.view_overlay, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.wire,       0x0, 0x0, 0x0, 255);
	rgba_char_args_set(btheme->tv3d.wire_edit,  0x0, 0x0, 0x0, 255);
	rgba_char_args_set(btheme->tv3d.lamp,       0, 0, 0, 40);
	rgba_char_args_set(btheme->tv3d.speaker,    0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.camera,    0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.empty,    0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.select, 241, 88, 0, 255);
	rgba_char_args_set(btheme->tv3d.active, 255, 170, 64, 255);
	rgba_char_args_set(btheme->tv3d.group,      8, 48, 8, 255);
	rgba_char_args_set(btheme->tv3d.group_active, 85, 187, 85, 255);
	rgba_char_args_set(btheme->tv3d.transform, 0xff, 0xff, 0xff, 255);
	rgba_char_args_set(btheme->tv3d.vertex, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.vertex_select, 255, 133, 0, 255);
	rgba_char_args_set(btheme->tv3d.vertex_bevel, 0, 165, 255, 255);
	rgba_char_args_set(btheme->tv3d.vertex_unreferenced, 0, 0, 0, 255);
	btheme->tv3d.vertex_size = 3;
	btheme->tv3d.outline_width = 1;
	rgba_char_args_set(btheme->tv3d.edge,       0x0, 0x0, 0x0, 255);
	rgba_char_args_set(btheme->tv3d.edge_select, 255, 160, 0, 255);
	rgba_char_args_set(btheme->tv3d.edge_seam, 219, 37, 18, 255);
	rgba_char_args_set(btheme->tv3d.edge_bevel, 0, 165, 255, 255);
	rgba_char_args_set(btheme->tv3d.edge_facesel, 75, 75, 75, 255);
	rgba_char_args_set(btheme->tv3d.face,       0, 0, 0, 18);
	rgba_char_args_set(btheme->tv3d.face_select, 255, 133, 0, 60);
	rgba_char_args_set(btheme->tv3d.normal, 0x22, 0xDD, 0xDD, 255);
	rgba_char_args_set(btheme->tv3d.vertex_normal, 0x23, 0x61, 0xDD, 255);
	rgba_char_args_set(btheme->tv3d.loop_normal, 0xDD, 0x23, 0xDD, 255);
	rgba_char_args_set(btheme->tv3d.face_dot, 255, 133, 0, 255);
	rgba_char_args_set(btheme->tv3d.editmesh_active, 255, 93, 0, 51);
	rgba_char_args_set_fl(btheme->tv3d.edge_crease, 0.8, 0, 0.6, 1.0);
	rgba_char_args_set(btheme->tv3d.edge_sharp, 0, 255, 255, 255);
	rgba_char_args_set(btheme->tv3d.header_text, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.header_text_hi, 255, 255, 255, 255);
	rgba_char_args_set(btheme->tv3d.button_text, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.button_text_hi, 255, 255, 255, 255);
	rgba_char_args_set(btheme->tv3d.button_title, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.title, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.freestyle_edge_mark, 0x7f, 0xff, 0x7f, 255);
	rgba_char_args_set(btheme->tv3d.freestyle_face_mark, 0x7f, 0xff, 0x7f, 51);
	rgba_char_args_set_fl(btheme->tv3d.paint_curve_handle, 0.5f, 1.0f, 0.5f, 0.5f);
	rgba_char_args_set_fl(btheme->tv3d.paint_curve_pivot, 1.0f, 0.5f, 0.5f, 0.5f);
	rgba_char_args_set(btheme->tv3d.gp_vertex, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.gp_vertex_select, 255, 133, 0, 255);
	btheme->tv3d.gp_vertex_size = 3;

	btheme->tv3d.facedot_size = 4;

	rgba_char_args_set(btheme->tv3d.extra_edge_len, 32, 0, 0, 255);
	rgba_char_args_set(btheme->tv3d.extra_edge_angle, 32, 32, 0, 255);
	rgba_char_args_set(btheme->tv3d.extra_face_area, 0, 32, 0, 255);
	rgba_char_args_set(btheme->tv3d.extra_face_angle, 0, 0, 128, 255);

	rgba_char_args_set(btheme->tv3d.cframe, 0x60, 0xc0,  0x40, 255);

	rgba_char_args_set(btheme->tv3d.nurb_uline, 0x90, 0x90, 0x00, 255);
	rgba_char_args_set(btheme->tv3d.nurb_vline, 0x80, 0x30, 0x60, 255);
	rgba_char_args_set(btheme->tv3d.nurb_sel_uline, 0xf0, 0xff, 0x40, 255);
	rgba_char_args_set(btheme->tv3d.nurb_sel_vline, 0xf0, 0x90, 0xa0, 255);

	ui_theme_space_init_handles_color(&btheme->tv3d);

	rgba_char_args_set(btheme->tv3d.act_spline, 0xdb, 0x25, 0x12, 255);
	rgba_char_args_set(btheme->tv3d.lastsel_point,  0xff, 0xff, 0xff, 255);

	rgba_char_args_set(btheme->tv3d.bone_solid, 200, 200, 200, 255);
	/* alpha 80 is not meant editable, used for wire+action draw */
	rgba_char_args_set(btheme->tv3d.bone_pose, 80, 200, 255, 80);
	rgba_char_args_set(btheme->tv3d.bone_pose_active, 140, 255, 255, 80);

	rgba_char_args_set(btheme->tv3d.bundle_solid, 200, 200, 200, 255);
	rgba_char_args_set(btheme->tv3d.camera_path, 0x00, 0x00, 0x00, 255);

	rgba_char_args_set(btheme->tv3d.skin_root, 180, 77, 77, 255);
	rgba_char_args_set(btheme->tv3d.gradients.gradient, 0, 0, 0, 0);
	rgba_char_args_set(btheme->tv3d.gradients.high_gradient, 58, 58, 58, 255);
	btheme->tv3d.gradients.show_grad = false;

	rgba_char_args_set(btheme->tv3d.clipping_border_3d, 50, 50, 50, 255);

	rgba_char_args_set(btheme->tv3d.time_keyframe, 0xDD, 0xD7, 0x00, 0xFF);
	rgba_char_args_set(btheme->tv3d.time_gp_keyframe, 0xB5, 0xE6, 0x1D, 0xFF);

	/* space buttons */
	/* to have something initialized */
	btheme->tbuts = btheme->tv3d;

	rgba_char_args_set_fl(btheme->tbuts.back,   0.45, 0.45, 0.45, 1.0);
//	rgba_char_args_set(btheme->tbuts.panel, 0x82, 0x82, 0x82, 255);

	/* graph editor */
	btheme->tipo = btheme->tv3d;
	rgba_char_args_set_fl(btheme->tipo.back,    0.42, 0.42, 0.42, 1.0);
	rgba_char_args_set_fl(btheme->tipo.list,    0.4, 0.4, 0.4, 1.0);
	rgba_char_args_set(btheme->tipo.grid,   94, 94, 94, 255);
//	rgba_char_args_set(btheme->tipo.panel,  255, 255, 255, 150);
	rgba_char_args_set(btheme->tipo.shade1,     150, 150, 150, 100);    /* scrollbars */
	rgba_char_args_set(btheme->tipo.shade2,     0x70, 0x70, 0x70, 100);
	rgba_char_args_set(btheme->tipo.vertex,     0, 0, 0, 255);
	rgba_char_args_set(btheme->tipo.vertex_select, 255, 133, 0, 255);
	rgba_char_args_set(btheme->tipo.hilite, 0x60, 0xc0, 0x40, 255);
	btheme->tipo.vertex_size = 6;

	rgba_char_args_set(btheme->tipo.handle_vertex,      0, 0, 0, 255);
	rgba_char_args_set(btheme->tipo.handle_vertex_select, 255, 133, 0, 255);
	rgba_char_args_set(btheme->tipo.handle_auto_clamped, 0x99, 0x40, 0x30, 255);
	rgba_char_args_set(btheme->tipo.handle_sel_auto_clamped, 0xf0, 0xaf, 0x90, 255);
	btheme->tipo.handle_vertex_size = 5;

	rgba_char_args_set(btheme->tipo.ds_channel,      82, 96, 110, 255);
	rgba_char_args_set(btheme->tipo.ds_subchannel,  124, 137, 150, 255);
	rgba_char_args_set(btheme->tipo.group,           79, 101, 73, 255);
	rgba_char_args_set(btheme->tipo.group_active,   135, 177, 125, 255);

	/* dopesheet */
	btheme->tact = btheme->tipo;
	rgba_char_args_set(btheme->tact.strip,          12, 10, 10, 128);
	rgba_char_args_set(btheme->tact.strip_select,   255, 140, 0, 255);

	rgba_char_args_set(btheme->tact.anim_active,    204, 112, 26, 102);

	rgba_char_args_set(btheme->tact.keytype_keyframe,           232, 232, 232, 255);
	rgba_char_args_set(btheme->tact.keytype_keyframe_select,    255, 190,  50, 255);
	rgba_char_args_set(btheme->tact.keytype_extreme,            232, 179, 204, 255);
	rgba_char_args_set(btheme->tact.keytype_extreme_select,     242, 128, 128, 255);
	rgba_char_args_set(btheme->tact.keytype_breakdown,          179, 219, 232, 255);
	rgba_char_args_set(btheme->tact.keytype_breakdown_select,    84, 191, 237, 255);
	rgba_char_args_set(btheme->tact.keytype_jitter,             148, 229, 117, 255);
	rgba_char_args_set(btheme->tact.keytype_jitter_select,       97, 192,  66, 255);

	rgba_char_args_set(btheme->tact.keyborder,               0,   0,   0, 255);
	rgba_char_args_set(btheme->tact.keyborder_select,        0,   0,   0, 255);

	btheme->tact.keyframe_scale_fac = 1.0f;

	/* space nla */
	btheme->tnla = btheme->tact;

	rgba_char_args_set(btheme->tnla.anim_active,     204, 112, 26, 102); /* same as for dopesheet; duplicate here for easier reference */
	rgba_char_args_set(btheme->tnla.anim_non_active, 153, 135, 97, 77);

	rgba_char_args_set(btheme->tnla.nla_tweaking,   77, 243, 26, 77);
	rgba_char_args_set(btheme->tnla.nla_tweakdupli, 217, 0, 0, 255);

	rgba_char_args_set(btheme->tnla.nla_transition,     28, 38, 48, 255);
	rgba_char_args_set(btheme->tnla.nla_transition_sel, 46, 117, 219, 255);
	rgba_char_args_set(btheme->tnla.nla_meta,           51, 38, 66, 255);
	rgba_char_args_set(btheme->tnla.nla_meta_sel,       105, 33, 150, 255);
	rgba_char_args_set(btheme->tnla.nla_sound,          43, 61, 61, 255);
	rgba_char_args_set(btheme->tnla.nla_sound_sel,      31, 122, 122, 255);

	rgba_char_args_set(btheme->tnla.keyborder,               0,   0,   0, 255);
	rgba_char_args_set(btheme->tnla.keyborder_select,        0,   0,   0, 255);

	/* space file */
	/* to have something initialized */
	btheme->tfile = btheme->tv3d;
	rgba_char_args_set_fl(btheme->tfile.back, 0.3, 0.3, 0.3, 1);
//	rgba_char_args_set_fl(btheme->tfile.panel, 0.3, 0.3, 0.3, 1);
	rgba_char_args_set_fl(btheme->tfile.list, 0.4, 0.4, 0.4, 1);
	rgba_char_args_set(btheme->tfile.text,  250, 250, 250, 255);
	rgba_char_args_set(btheme->tfile.text_hi, 15, 15, 15, 255);
//	rgba_char_args_set(btheme->tfile.panel, 145, 145, 145, 255);  /* bookmark/ui regions */
	rgba_char_args_set(btheme->tfile.hilite, 255, 140, 25, 255);  /* selected files */

	rgba_char_args_set(btheme->tfile.image, 250, 250, 250, 255);
	rgba_char_args_set(btheme->tfile.movie, 250, 250, 250, 255);
	rgba_char_args_set(btheme->tfile.scene, 250, 250, 250, 255);


	/* space seq */
	btheme->tseq = btheme->tv3d;
	rgba_char_args_set(btheme->tseq.back,   116, 116, 116, 255);
	rgba_char_args_set(btheme->tseq.movie,  81, 105, 135, 255);
	rgba_char_args_set(btheme->tseq.movieclip,  32, 32, 143, 255);
	rgba_char_args_set(btheme->tseq.mask,   152, 78, 62, 255);
	rgba_char_args_set(btheme->tseq.image,  109, 88, 129, 255);
	rgba_char_args_set(btheme->tseq.scene,  78, 152, 62, 255);
	rgba_char_args_set(btheme->tseq.audio,  46, 143, 143, 255);
	rgba_char_args_set(btheme->tseq.effect,     169, 84, 124, 255);
	rgba_char_args_set(btheme->tseq.transition, 162, 95, 111, 255);
	rgba_char_args_set(btheme->tseq.meta,   109, 145, 131, 255);
	rgba_char_args_set(btheme->tseq.text_strip,   162, 151, 0, 255);
	rgba_char_args_set(btheme->tseq.preview_back,   0, 0, 0, 255);
	rgba_char_args_set(btheme->tseq.grid,   64, 64, 64, 255);

	/* space image */
	btheme->tima = btheme->tv3d;
	rgba_char_args_set(btheme->tima.back,   53, 53, 53, 255);
	rgba_char_args_set(btheme->tima.vertex, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tima.vertex_select, 255, 133, 0, 255);
	rgba_char_args_set(btheme->tima.wire_edit, 192, 192, 192, 255);
	rgba_char_args_set(btheme->tima.edge_select, 255, 133, 0, 255);
	btheme->tima.vertex_size = 3;
	btheme->tima.facedot_size = 3;
	rgba_char_args_set(btheme->tima.face,   255, 255, 255, 10);
	rgba_char_args_set(btheme->tima.face_select, 255, 133, 0, 60);
	rgba_char_args_set(btheme->tima.editmesh_active, 255, 93, 0, 51);
	rgba_char_args_set_fl(btheme->tima.preview_back,        0.0, 0.0, 0.0, 0.3);
	rgba_char_args_set_fl(btheme->tima.preview_stitch_face, 0.5, 0.5, 0.0, 0.2);
	rgba_char_args_set_fl(btheme->tima.preview_stitch_edge, 1.0, 0.0, 1.0, 0.2);
	rgba_char_args_set_fl(btheme->tima.preview_stitch_vert, 0.0, 0.0, 1.0, 0.2);
	rgba_char_args_set_fl(btheme->tima.preview_stitch_stitchable, 0.0, 1.0, 0.0, 1.0);
	rgba_char_args_set_fl(btheme->tima.preview_stitch_unstitchable, 1.0, 0.0, 0.0, 1.0);
	rgba_char_args_set_fl(btheme->tima.preview_stitch_active, 0.886, 0.824, 0.765, 0.140);

	rgba_char_args_test_set(btheme->tima.uv_others, 96, 96, 96, 255);
	rgba_char_args_test_set(btheme->tima.uv_shadow, 112, 112, 112, 255);

	ui_theme_space_init_handles_color(&btheme->tima);
	btheme->tima.handle_vertex_size = 5;

	/* space text */
	btheme->text = btheme->tv3d;
	rgba_char_args_set(btheme->text.back,   153, 153, 153, 255);
	rgba_char_args_set(btheme->text.shade1,     143, 143, 143, 255);
	rgba_char_args_set(btheme->text.shade2,     0xc6, 0x77, 0x77, 255);
	rgba_char_args_set(btheme->text.hilite,     255, 0, 0, 255);

	/* syntax highlighting */
	rgba_char_args_set(btheme->text.syntaxn,    0, 0, 200, 255);    /* Numbers  Blue*/
	rgba_char_args_set(btheme->text.syntaxl,    100, 0, 0, 255);    /* Strings  Red */
	rgba_char_args_set(btheme->text.syntaxc,    0, 100, 50, 255);   /* Comments  Greenish */
	rgba_char_args_set(btheme->text.syntaxv,    95, 95, 0, 255);    /* Special  Yellow*/
	rgba_char_args_set(btheme->text.syntaxd,    50, 0, 140, 255);   /* Decorator/Preprocessor Dir.  Blue-purple */
	rgba_char_args_set(btheme->text.syntaxr,    140, 60, 0, 255);   /* Reserved  Orange*/
	rgba_char_args_set(btheme->text.syntaxb,    128, 0, 80, 255);   /* Builtin  Red-purple */
	rgba_char_args_set(btheme->text.syntaxs,    76, 76, 76, 255);   /* Gray (mix between fg/bg) */

	/* space oops */
	btheme->toops = btheme->tv3d;
	rgba_char_args_set_fl(btheme->toops.back,   0.45, 0.45, 0.45, 1.0);

	rgba_char_args_set_fl(btheme->toops.match,  0.2, 0.5, 0.2, 0.3);    /* highlighting search match - soft green*/
	rgba_char_args_set_fl(btheme->toops.selected_highlight, 0.51, 0.53, 0.55, 0.3);

	/* space info */
	btheme->tinfo = btheme->tv3d;
	rgba_char_args_set_fl(btheme->tinfo.back,   0.45, 0.45, 0.45, 1.0);
	rgba_char_args_set(btheme->tinfo.info_selected, 96, 128, 255, 255);
	rgba_char_args_set(btheme->tinfo.info_selected_text, 255, 255, 255, 255);
	rgba_char_args_set(btheme->tinfo.info_error, 220, 0, 0, 255);
	rgba_char_args_set(btheme->tinfo.info_error_text, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tinfo.info_warning, 220, 128, 96, 255);
	rgba_char_args_set(btheme->tinfo.info_warning_text, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tinfo.info_info, 0, 170, 0, 255);
	rgba_char_args_set(btheme->tinfo.info_info_text, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tinfo.info_debug, 196, 196, 196, 255);
	rgba_char_args_set(btheme->tinfo.info_debug_text, 0, 0, 0, 255);

	/* space user preferences */
	btheme->tuserpref = btheme->tv3d;
	btheme->tglobal = btheme->tv3d;
	btheme->tglobal_ui = btheme->tui;
	rgba_char_args_set_fl(btheme->tglobal.title, 0.6f, 0.6f, 0.6f, 1.0f);
	rgba_char_args_set_fl(btheme->tglobal.navigation_bar, 0.03f, 0.03f, 0.03f, 1.0f);
	rgba_char_args_set_fl(btheme->tglobal_ui.wcol_regular.item, 0.39f, 0.162f, 0.02f, 1.0f);
	btheme->global_theme_spaces = 0;
	rgba_char_args_set_fl(btheme->tuserpref.back, 0.45, 0.45, 0.45, 1.0);

	/* space console */
	btheme->tconsole = btheme->tv3d;
	rgba_char_args_set(btheme->tconsole.back, 0, 0, 0, 255);
	rgba_char_args_set(btheme->tconsole.console_output, 96, 128, 255, 255);
	rgba_char_args_set(btheme->tconsole.console_input, 255, 255, 255, 255);
	rgba_char_args_set(btheme->tconsole.console_info, 0, 170, 0, 255);
	rgba_char_args_set(btheme->tconsole.console_error, 220, 96, 96, 255);
	rgba_char_args_set(btheme->tconsole.console_cursor, 220, 96, 96, 255);
	rgba_char_args_set(btheme->tconsole.console_select, 255, 255, 255, 48);

	/* space time */
	btheme->ttime = btheme->tv3d;
	rgba_char_args_set_fl(btheme->ttime.back,   0.45, 0.45, 0.45, 1.0);
	rgba_char_args_set_fl(btheme->ttime.grid,   0.36, 0.36, 0.36, 1.0);
	rgba_char_args_set(btheme->ttime.shade1,  173, 173, 173, 255);      /* sliders */

	rgba_char_args_set(btheme->ttime.time_keyframe, 0xDD, 0xD7, 0x00, 0xFF);
	rgba_char_args_set(btheme->ttime.time_gp_keyframe, 0xB5, 0xE6, 0x1D, 0xFF);

	/* space node, re-uses syntax and console color storage */
	btheme->tnode = btheme->tv3d;
	rgba_char_args_set(btheme->tnode.syntaxr, 115, 115, 115, 255);  /* wire inner color */
	rgba_char_args_set(btheme->tnode.edge_select, 255, 255, 255, 255);  /* wire selected */
	rgba_char_args_set(btheme->tnode.syntaxl, 155, 155, 155, 160);  /* TH_NODE, backdrop */
	rgba_char_args_set(btheme->tnode.syntaxn, 100, 100, 100, 255);  /* in */
	rgba_char_args_set(btheme->tnode.nodeclass_output, 100, 100, 100, 255);  /* output */
	rgba_char_args_set(btheme->tnode.syntaxb, 108, 105, 111, 255);  /* operator */
	rgba_char_args_set(btheme->tnode.syntaxv, 104, 106, 117, 255);  /* generator */
	rgba_char_args_set(btheme->tnode.syntaxc, 105, 117, 110, 255);  /* group */
	rgba_char_args_set(btheme->tnode.nodeclass_texture, 108, 105, 111, 255);  /* operator */
	rgba_char_args_set(btheme->tnode.nodeclass_shader, 108, 105, 111, 255);  /* operator */
	rgba_char_args_set(btheme->tnode.nodeclass_filter, 108, 105, 111, 255);  /* operator */
	rgba_char_args_set(btheme->tnode.nodeclass_script, 108, 105, 111, 255);  /* operator */
	rgba_char_args_set(btheme->tnode.nodeclass_pattern, 108, 105, 111, 255);  /* operator */
	rgba_char_args_set(btheme->tnode.nodeclass_vector, 108, 105, 111, 255);  /* operator */
	rgba_char_args_set(btheme->tnode.nodeclass_layout, 108, 105, 111, 255);  /* operator */
	rgba_char_args_set(btheme->tnode.movie, 155, 155, 155, 160);  /* frame */
	rgba_char_args_set(btheme->tnode.syntaxs, 151, 116, 116, 255);  /* matte nodes */
	rgba_char_args_set(btheme->tnode.syntaxd, 116, 151, 151, 255);  /* distort nodes */
	rgba_char_args_set(btheme->tnode.console_output, 223, 202, 53, 255);  /* interface nodes */
	btheme->tnode.noodle_curving = 5;

	/* space logic */
	btheme->tlogic = btheme->tv3d;
	rgba_char_args_set(btheme->tlogic.back, 46, 50, 59, 255);
	BLO_theme_space_logic_defaults(&btheme->tlogic);

	/* space clip */
	btheme->tclip = btheme->tv3d;

	rgba_char_args_set(btheme->tclip.marker_outline, 0x00, 0x00, 0x00, 255);
	rgba_char_args_set(btheme->tclip.marker, 0x7f, 0x7f, 0x00, 255);
	rgba_char_args_set(btheme->tclip.act_marker, 0xff, 0xff, 0xff, 255);
	rgba_char_args_set(btheme->tclip.sel_marker, 0xff, 0xff, 0x00, 255);
	rgba_char_args_set(btheme->tclip.dis_marker, 0x7f, 0x00, 0x00, 255);
	rgba_char_args_set(btheme->tclip.lock_marker, 0x7f, 0x7f, 0x7f, 255);
	rgba_char_args_set(btheme->tclip.path_before, 0xff, 0x00, 0x00, 255);
	rgba_char_args_set(btheme->tclip.path_after, 0x00, 0x00, 0xff, 255);
	rgba_char_args_set(btheme->tclip.grid, 0x5e, 0x5e, 0x5e, 255);
	rgba_char_args_set(btheme->tclip.cframe, 0x60, 0xc0, 0x40, 255);
	rgba_char_args_set(btheme->tclip.list, 0x66, 0x66, 0x66, 0xff);
	rgba_char_args_set(btheme->tclip.strip, 0x0c, 0x0a, 0x0a, 0x80);
	rgba_char_args_set(btheme->tclip.strip_select, 0xff, 0x8c, 0x00, 0xff);
	btheme->tclip.handle_vertex_size = 5;
	ui_theme_space_init_handles_color(&btheme->tclip);

	/* os editores que dividiam as cores de outro comecam iguais a ele */
	btheme->tmindmap = btheme->tlogic;
	btheme->tvideo = btheme->tbuts;
}

void ui_style_init_default(void)
{
	BLI_freelistN(&U.uistyles);
	/* gets automatically re-allocated */
	uiStyleInit();
}


void UI_SetThemeVideoProperties(int video)
{
	g_theme_state.video_properties = video;
}

void UI_SetTheme(int spacetype, int regionid)
{
	g_theme_state.video_properties = false;

	if (spacetype) {
		/* later on, a local theme can be found too */
		theme_active = U.themes.first;
		theme_spacetype = spacetype;
		theme_regionid = regionid;
	}
	else if (regionid) {
		/* popups */
		theme_active = U.themes.first;
		theme_spacetype = SPACE_BUTS;
		theme_regionid = regionid;
	}
	else {
		/* for safety, when theme was deleted */
		theme_active = U.themes.first;
		theme_spacetype = SPACE_VIEW3D;
		theme_regionid = RGN_TYPE_WINDOW;
	}
}

bTheme *UI_GetTheme(void)
{
	return U.themes.first;
}

/**
 * for the rare case we need to temp swap in a different theme (offscreen render)
 */
void UI_Theme_Store(struct bThemeState *theme_state)
{
	*theme_state = g_theme_state;
}
void UI_Theme_Restore(struct bThemeState *theme_state)
{
	g_theme_state = *theme_state;
}

/* for space windows only */
void UI_ThemeColor(int colorid)
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	glColor3ubv(cp);

}

/* plus alpha */
void UI_ThemeColor4(int colorid)
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	glColor4ubv(cp);

}

/* set the color with offset for shades */
void UI_ThemeColorShade(int colorid, int offset)
{
	int r, g, b;
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	r = offset + (int) cp[0];
	CLAMP(r, 0, 255);
	g = offset + (int) cp[1];
	CLAMP(g, 0, 255);
	b = offset + (int) cp[2];
	CLAMP(b, 0, 255);
	glColor4ub(r, g, b, cp[3]);
}
void UI_ThemeColorShadeAlpha(int colorid, int coloffset, int alphaoffset)
{
	int r, g, b, a;
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	r = coloffset + (int) cp[0];
	CLAMP(r, 0, 255);
	g = coloffset + (int) cp[1];
	CLAMP(g, 0, 255);
	b = coloffset + (int) cp[2];
	CLAMP(b, 0, 255);
	a = alphaoffset + (int) cp[3];
	CLAMP(a, 0, 255);
	glColor4ub(r, g, b, a);
}

void UI_GetThemeColorBlend3ubv(int colorid1, int colorid2, float fac, uchar col[3])
{
	const uchar *cp1, *cp2;

	cp1 = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid1);
	cp2 = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid2);

	CLAMP(fac, 0.0f, 1.0f);
	col[0] = floorf((1.0f - fac) * cp1[0] + fac * cp2[0]);
	col[1] = floorf((1.0f - fac) * cp1[1] + fac * cp2[1]);
	col[2] = floorf((1.0f - fac) * cp1[2] + fac * cp2[2]);
}

/* blend between to theme colors, and set it */
void UI_ThemeColorBlend(int colorid1, int colorid2, float fac)
{
	uchar col[3];
	UI_GetThemeColorBlend3ubv(colorid1, colorid2, fac, col);
	glColor3ubv(col);
}

/* blend between to theme colors, shade it, and set it */
void UI_ThemeColorBlendShade(int colorid1, int colorid2, float fac, int offset)
{
	int r, g, b;
	const uchar *cp1, *cp2;

	cp1 = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid1);
	cp2 = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid2);

	CLAMP(fac, 0.0f, 1.0f);
	r = offset + floorf((1.0f - fac) * cp1[0] + fac * cp2[0]);
	g = offset + floorf((1.0f - fac) * cp1[1] + fac * cp2[1]);
	b = offset + floorf((1.0f - fac) * cp1[2] + fac * cp2[2]);

	CLAMP(r, 0, 255);
	CLAMP(g, 0, 255);
	CLAMP(b, 0, 255);

	glColor3ub(r, g, b);
}

/* blend between to theme colors, shade it, and set it */
void UI_ThemeColorBlendShadeAlpha(int colorid1, int colorid2, float fac, int offset, int alphaoffset)
{
	int r, g, b, a;
	const uchar *cp1, *cp2;

	cp1 = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid1);
	cp2 = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid2);

	CLAMP(fac, 0.0f, 1.0f);
	r = offset + floorf((1.0f - fac) * cp1[0] + fac * cp2[0]);
	g = offset + floorf((1.0f - fac) * cp1[1] + fac * cp2[1]);
	b = offset + floorf((1.0f - fac) * cp1[2] + fac * cp2[2]);
	a = alphaoffset + floorf((1.0f - fac) * cp1[3] + fac * cp2[3]);

	CLAMP(r, 0, 255);
	CLAMP(g, 0, 255);
	CLAMP(b, 0, 255);
	CLAMP(a, 0, 255);

	glColor4ub(r, g, b, a);
}


/* get individual values, not scaled */
float UI_GetThemeValuef(int colorid)
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	return ((float)cp[0]);
}

/* get individual values, not scaled */
int UI_GetThemeValue(int colorid)
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	return ((int) cp[0]);
}

/* versions of the function above, which take a space-type */
float UI_GetThemeValueTypef(int colorid, int spacetype)
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, spacetype, colorid);
	return ((float)cp[0]);
}

int UI_GetThemeValueType(int colorid, int spacetype)
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, spacetype, colorid);
	return ((int)cp[0]);
}


/* get the color, range 0.0-1.0 */
void UI_GetThemeColor3fv(int colorid, float col[3])
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	col[0] = ((float)cp[0]) / 255.0f;
	col[1] = ((float)cp[1]) / 255.0f;
	col[2] = ((float)cp[2]) / 255.0f;
}

void UI_GetThemeColor4fv(int colorid, float col[4])
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	col[0] = ((float)cp[0]) / 255.0f;
	col[1] = ((float)cp[1]) / 255.0f;
	col[2] = ((float)cp[2]) / 255.0f;
	col[3] = ((float)cp[3]) / 255.0f;
}

/* get the color, range 0.0-1.0, complete with shading offset */
void UI_GetThemeColorShade3fv(int colorid, int offset, float col[3])
{
	int r, g, b;
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);

	r = offset + (int) cp[0];
	CLAMP(r, 0, 255);
	g = offset + (int) cp[1];
	CLAMP(g, 0, 255);
	b = offset + (int) cp[2];
	CLAMP(b, 0, 255);

	col[0] = ((float)r) / 255.0f;
	col[1] = ((float)g) / 255.0f;
	col[2] = ((float)b) / 255.0f;
}

void UI_GetThemeColorShade3ubv(int colorid, int offset, uchar col[3])
{
	int r, g, b;
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);

	r = offset + (int) cp[0];
	CLAMP(r, 0, 255);
	g = offset + (int) cp[1];
	CLAMP(g, 0, 255);
	b = offset + (int) cp[2];
	CLAMP(b, 0, 255);

	col[0] = r;
	col[1] = g;
	col[2] = b;
}

/* get the color, in char pointer */
void UI_GetThemeColor3ubv(int colorid, uchar col[3])
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	col[0] = cp[0];
	col[1] = cp[1];
	col[2] = cp[2];
}

/* get the color, range 0.0-1.0, complete with shading offset */
void UI_GetThemeColorShade4fv(int colorid, int offset, float col[4])
{
	int r, g, b, a;
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);

	r = offset + (int) cp[0];
	CLAMP(r, 0, 255);
	g = offset + (int) cp[1];
	CLAMP(g, 0, 255);
	b = offset + (int) cp[2];
	CLAMP(b, 0, 255);

	a = (int) cp[3]; /* no shading offset... */
	CLAMP(a, 0, 255);

	col[0] = ((float)r) / 255.0f;
	col[1] = ((float)g) / 255.0f;
	col[2] = ((float)b) / 255.0f;
	col[3] = ((float)a) / 255.0f;
}

/* get the color, in char pointer */
void UI_GetThemeColor4ubv(int colorid, uchar col[4])
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	col[0] = cp[0];
	col[1] = cp[1];
	col[2] = cp[2];
	col[3] = cp[3];
}

void UI_GetThemeColorType4ubv(int colorid, int spacetype, char col[4])
{
	const uchar *cp;

	cp = UI_ThemeGetColorPtr(theme_active, spacetype, colorid);
	col[0] = cp[0];
	col[1] = cp[1];
	col[2] = cp[2];
	col[3] = cp[3];
}

/* blends and shades between two char color pointers */
void UI_ColorPtrBlendShade3ubv(const uchar cp1[3], const uchar cp2[3], float fac, int offset)
{
	int r, g, b;
	CLAMP(fac, 0.0f, 1.0f);
	r = offset + floorf((1.0f - fac) * cp1[0] + fac * cp2[0]);
	g = offset + floorf((1.0f - fac) * cp1[1] + fac * cp2[1]);
	b = offset + floorf((1.0f - fac) * cp1[2] + fac * cp2[2]);

	r = r < 0 ? 0 : (r > 255 ? 255 : r);
	g = g < 0 ? 0 : (g > 255 ? 255 : g);
	b = b < 0 ? 0 : (b > 255 ? 255 : b);

	glColor3ub(r, g, b);
}

bool UI_GetIconThemeColor4fv(int colorid, float col[4])
{
	if (colorid == 0) {
		return false;
	}

	/* Only colored icons in outliner and popups, overall UI is intended
	 * to stay monochrome and out of the way except a few places where it
	 * is important to communicate different data types. */
	// Range: Change ugly SPACE_BUTS name to SPACE_PROPERTIES
	if (!((theme_spacetype == SPACE_OUTLINER && theme_regionid == RGN_TYPE_WINDOW) ||
        (theme_spacetype == SPACE_BUTS && theme_regionid == RGN_TYPE_NAV_BAR) ||
        (theme_regionid == RGN_TYPE_TEMPORARY))) {
		return false;
	}

	const unsigned char *cp;
	cp = UI_ThemeGetColorPtr(theme_active, theme_spacetype, colorid);
	col[0] = ((float)cp[0]) / 255.0f;
	col[1] = ((float)cp[1]) / 255.0f;
	col[2] = ((float)cp[2]) / 255.0f;
	col[3] = ((float)cp[3]) / 255.0f;

	return true;
}

void UI_GetColorPtrShade3ubv(const uchar cp[3], uchar col[3], int offset)
{
	int r, g, b;

	r = offset + (int)cp[0];
	g = offset + (int)cp[1];
	b = offset + (int)cp[2];

	CLAMP(r, 0, 255);
	CLAMP(g, 0, 255);
	CLAMP(b, 0, 255);

	col[0] = r;
	col[1] = g;
	col[2] = b;
}

/* get a 3 byte color, blended and shaded between two other char color pointers */
void UI_GetColorPtrBlendShade3ubv(
        const uchar cp1[3], const uchar cp2[3], uchar col[3],
        float fac, int offset)
{
	int r, g, b;

	CLAMP(fac, 0.0f, 1.0f);
	r = offset + floor((1.0f - fac) * cp1[0] + fac * cp2[0]);
	g = offset + floor((1.0f - fac) * cp1[1] + fac * cp2[1]);
	b = offset + floor((1.0f - fac) * cp1[2] + fac * cp2[2]);

	CLAMP(r, 0, 255);
	CLAMP(g, 0, 255);
	CLAMP(b, 0, 255);

	col[0] = r;
	col[1] = g;
	col[2] = b;
}

void UI_ThemeClearColor(int colorid)
{
	float col[3];

	UI_GetThemeColor3fv(colorid, col);
	glClearColor(col[0], col[1], col[2], 0.0f);
}

/* Theme background texture: uploaded once, kept until the path changes. */
static struct {
	char path[1024];
	unsigned int texture;
	int size[2];
} ui_bg_tile = {{0}};

static void ui_bg_tile_free(void)
{
	if (ui_bg_tile.texture) {
		glDeleteTextures(1, &ui_bg_tile.texture);
		ui_bg_tile.texture = 0;
	}
	ui_bg_tile.path[0] = '\0';
}

static bool ui_bg_tile_ensure(const char *path)
{
	if (STREQ(ui_bg_tile.path, path)) {
		return ui_bg_tile.texture != 0;
	}

	ui_bg_tile_free();
	/* Remember failures too, a bad path must not hit the disk on every redraw. */
	BLI_strncpy(ui_bg_tile.path, path, sizeof(ui_bg_tile.path));

	/* Textures shipped with the engine are stored relative to datafiles, so themes stay portable. */
	char abspath[1024];
	const char *datafiles = STRPREFIX(path, "ui_textures/") ? BKE_appdir_folder_id(BLENDER_DATAFILES, "ui_textures") : NULL;
	if (datafiles) {
		BLI_join_dirfile(abspath, sizeof(abspath), datafiles, path + strlen("ui_textures/"));
	}
	else {
		BLI_strncpy(abspath, path, sizeof(abspath));
		BLI_path_abs(abspath, G.main->name);
	}

	ImBuf *ibuf = IMB_loadiffname(abspath, IB_rect, NULL);
	if (ibuf == NULL) {
		printf("Theme background texture: could not load '%s'\n", abspath);
		return false;
	}

	glGenTextures(1, &ui_bg_tile.texture);
	glBindTexture(GL_TEXTURE_2D, ui_bg_tile.texture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, ibuf->x, ibuf->y, 0, GL_RGBA, GL_UNSIGNED_BYTE, ibuf->rect);
	glBindTexture(GL_TEXTURE_2D, 0);

	ui_bg_tile.size[0] = ibuf->x;
	ui_bg_tile.size[1] = ibuf->y;
	IMB_freeImBuf(ibuf);
	return true;
}

/* Region must be in pixel space. Any shape drawn until the End call gets the texture;
 * texture coordinates follow window position so regions line up without a seam. */
bool UI_ThemeBackgroundTileBegin(const ARegion *ar)
{
	const ThemeUI *tui = &UI_GetTheme()->tui;

	if (tui->bg_tile_image[0] == '\0' || tui->bg_tile_strength <= 0.0f ||
	    !ui_bg_tile_ensure(tui->bg_tile_image))
	{
		return false;
	}

	const float scale = max_ff(tui->bg_tile_scale, 0.1f) * UI_DPI_FAC;
	const float width = ui_bg_tile.size[0] * scale;
	const float height = ui_bg_tile.size[1] * scale;
	const float plane_s[4] = {1.0f / width, 0.0f, 0.0f, ar->winrct.xmin / width};
	const float plane_t[4] = {0.0f, 1.0f / height, 0.0f, ar->winrct.ymin / height};

	glBindTexture(GL_TEXTURE_2D, ui_bg_tile.texture);
	glEnable(GL_TEXTURE_2D);
	glTexGeni(GL_S, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
	glTexGeni(GL_T, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
	glTexGenfv(GL_S, GL_OBJECT_PLANE, plane_s);
	glTexGenfv(GL_T, GL_OBJECT_PLANE, plane_t);
	glEnable(GL_TEXTURE_GEN_S);
	glEnable(GL_TEXTURE_GEN_T);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(tui->bg_tile_tint[0] / 255.0f,
	          tui->bg_tile_tint[1] / 255.0f,
	          tui->bg_tile_tint[2] / 255.0f,
	          tui->bg_tile_strength);
	return true;
}

void UI_ThemeBackgroundTileEnd(void)
{
	glDisable(GL_BLEND);
	glDisable(GL_TEXTURE_GEN_S);
	glDisable(GL_TEXTURE_GEN_T);
	glDisable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, 0);
}

void UI_ThemeBackgroundTileDrawRect(const ARegion *ar)
{
	if (UI_ThemeBackgroundTileBegin(ar)) {
		glRecti(0, 0, BLI_rcti_size_x(&ar->winrct) + 1, BLI_rcti_size_y(&ar->winrct) + 1);
		UI_ThemeBackgroundTileEnd();
	}
}

void UI_ThemeBackgroundTileDrawEditor(const ARegion *ar)
{
	if (UI_GetTheme()->tui.bg_tile_flag & UI_BG_TILE_EDITORS) {
		UI_ThemeBackgroundTileDrawRect(ar);
	}
}

void UI_ThemeClearColorAlpha(int colorid, float alpha)
{
	float col[3];
	UI_GetThemeColor3fv(colorid, col);
	glClearColor(col[0], col[1], col[2], alpha);
}


int UI_ThemeMenuShadowWidth(void)
{
	bTheme *btheme = UI_GetTheme();
	return (int)(btheme->tui.menu_shadow_width * UI_DPI_FAC);
}

void UI_make_axis_color(const uchar src_col[3], uchar dst_col[3], const char axis)
{
	uchar col[3];

	switch (axis) {
		case 'X':
			UI_GetThemeColor3ubv(TH_AXIS_X, col);
			UI_GetColorPtrBlendShade3ubv(src_col, col, dst_col, 0.5f, -10);
			break;
		case 'Y':
			UI_GetThemeColor3ubv(TH_AXIS_Y, col);
			UI_GetColorPtrBlendShade3ubv(src_col, col, dst_col, 0.5f, -10);
			break;
		case 'Z':
			UI_GetThemeColor3ubv(TH_AXIS_Z, col);
			UI_GetColorPtrBlendShade3ubv(src_col, col, dst_col, 0.5f, -10);
			break;
		default:
			BLI_assert(0);
			break;
	}
}

/* ************************************************************* */

/* patching UserDef struct and Themes */
void init_userdef_do_versions(void)
{
	BLO_version_defaults_userpref_blend(&U);

	if (STREQ(U.tempdir, "/")) {
		BKE_tempdir_system_init(U.tempdir);
	}

	/* signal for derivedmesh to use colorband */
	/* run in case this was on and is now off in the user prefs [#28096] */
	vDM_ColorBand_store(
			(U.flag & USER_CUSTOM_RANGE) ? (&U.coba_weight) : NULL,
			UI_GetTheme()->tv3d.vertex_unreferenced);

	/* Not versioning, just avoid errors. With Cycles built in, keep its add-on on so the
	 * engine selector lists it even with prefs saved by a build without Cycles. */
#ifndef WITH_CYCLES
	BKE_addon_remove_safe(&U.addons, "cycles");
#else
	BKE_addon_ensure(&U.addons, "cycles");
#endif
}
