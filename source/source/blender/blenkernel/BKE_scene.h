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
#ifndef __BKE_SCENE_H__
#define __BKE_SCENE_H__

/** \file BKE_scene.h
 *  \ingroup bke
 *  \since March 2001
 *  \author nzc
 */

#ifdef __cplusplus
extern "C" {
#endif

struct AviCodecData;
struct GPUTONEMAPSettings;
struct Base;
struct CutsceneSettings;
struct EvaluationContext;
struct Main;
struct Main;
struct Object;
struct RangeNetworkSettings;
struct RenderData;
struct Scene;
struct SceneRenderLayer;
struct UnitSettings;
struct TransformOrientation;

#define SCE_COPY_NEW        0
#define SCE_COPY_EMPTY      1
#define SCE_COPY_LINK_OB    2
#define SCE_COPY_LINK_DATA  3
#define SCE_COPY_FULL       4

/* Use as the contents of a 'for' loop: for (SETLOOPER(...)) { ... */
#define SETLOOPER(_sce_basis, _sce_iter, _base)                               \
	_sce_iter = _sce_basis, _base = _setlooper_base_step(&_sce_iter, NULL);   \
	_base;                                                                    \
	_base = _setlooper_base_step(&_sce_iter, _base)

struct Base *_setlooper_base_step(struct Scene **sce_iter, struct Base *base);

void free_avicodecdata(struct AviCodecData *acd);

void BKE_scene_free(struct Scene *sce);
void BKE_scene_init(struct Scene *sce);
/** Multiplayer defaults (Network panel); also used to seed scenes saved before the settings existed. */
void BKE_scene_network_defaults(struct RangeNetworkSettings *net);
struct Scene *BKE_scene_add(struct Main *bmain, const char *name);

/* base functions */
struct Base *BKE_scene_base_find_by_name(struct Scene *scene, const char *name);
struct Base *BKE_scene_base_find(struct Scene *scene, struct Object *ob);
struct Base *BKE_scene_base_add(struct Scene *sce, struct Object *ob);
void         BKE_scene_base_unlink(struct Scene *sce, struct Base *base);
void         BKE_scene_base_deselect_all(struct Scene *sce);
void         BKE_scene_base_select(struct Scene *sce, struct Base *selbase);

/* Outliner collections (organization only, see SceneCollection) */
struct SceneCollection *BKE_scene_collection_add(struct Scene *sce, struct SceneCollection *parent, const char *name);
struct SceneCollection *BKE_scene_collection_find(struct Scene *sce, int uid);
struct SceneCollection *BKE_scene_collection_find_name(struct Scene *sce, const char *name);
struct SceneCollection *BKE_scene_collection_parent_find(struct Scene *sce, struct SceneCollection *sc);
bool BKE_scene_collection_is_inside(struct SceneCollection *sc, struct SceneCollection *ancestor);
void BKE_scene_collection_remove(struct Scene *sce, struct SceneCollection *sc);
bool BKE_scene_collection_move(struct Scene *sce, struct SceneCollection *sc, struct SceneCollection *parent);
void BKE_scene_collection_rename(struct Scene *sce, struct SceneCollection *sc, const char *name);
void BKE_scene_collections_copy(struct ListBase *dst, const struct ListBase *src);
void BKE_scene_collections_free(struct ListBase *lb);
bool BKE_scene_collection_game_excluded(struct Scene *sce, struct SceneCollection *sc);
bool BKE_scene_collections_game_exclude_any(const struct Scene *sce);
bool BKE_scene_collections_game_sync(struct Scene *sce);

/* Scene base iteration function.
 * Define struct here, so no need to bother with alloc/free it.
 */
typedef struct SceneBaseIter {
	struct ListBase *duplilist;
	struct DupliObject *dupob;
	float omat[4][4];
	struct Object *dupli_refob;
	int phase;
} SceneBaseIter;

int BKE_scene_base_iter_next(struct Main *bmain, struct EvaluationContext *eval_ctx, struct SceneBaseIter *iter,
                             struct Scene **scene, int val, struct Base **base, struct Object **ob);

void BKE_scene_base_flag_to_objects(struct Scene *scene);
void BKE_scene_base_flag_from_objects(struct Scene *scene);

void BKE_scene_set_background(struct Main *bmain, struct Scene *sce);
struct Scene *BKE_scene_set_name(struct Main *bmain, const char *name);

void BKE_scene_fx_validate(struct Scene *scene);
/* Global quality preset: Auto -> Medium (desktop), Low (integrated GPU, Web/Android); invalid -> Custom. */
int BKE_scene_quality_preset_resolve(int preset);
/* Set by the game engine from GPU_device_is_integrated() before the preset is applied. */
void BKE_scene_quality_set_integrated_gpu(bool integrated);
/* Writes the preset's row into the existing quality fields (Scene FX, SSGI, World, cameras,
 * lamps). Custom does nothing and returns false. */
bool BKE_scene_quality_preset_apply(struct Scene *scene, int preset);

struct ToolSettings *BKE_toolsettings_copy(struct ToolSettings *toolsettings, const int flag);
void BKE_toolsettings_free(struct ToolSettings *toolsettings);

struct CutsceneSettings *BKE_cutscene_settings_new(void);
struct CutsceneSettings *BKE_cutscene_settings_copy(const struct CutsceneSettings *settings);
void BKE_cutscene_settings_free(struct CutsceneSettings *settings);

void BKE_motion_take_free(struct MotionTake *take);
void BKE_motion_takes_free(struct ListBase *takes);
void BKE_motion_takes_copy(struct ListBase *dst, const struct ListBase *src);
/* Pose at a time. index: where the search starts, kept between calls since time moves forward. */
void BKE_motion_take_pose(const struct MotionTakeActor *actor, float t, int *index,
                          float r_loc[3], float r_quat[4], float r_scale[3]);

void BKE_scene_copy_data(struct Main *bmain, struct Scene *sce_dst, const struct Scene *sce_src, const int flag);
struct Scene *BKE_scene_copy(struct Main *bmain, struct Scene *sce, int type);
void BKE_scene_groups_relink(struct Scene *sce);

void BKE_scene_make_local(struct Main *bmain, struct Scene *sce, const bool lib_local);

struct Object *BKE_scene_camera_find(struct Scene *sc);
#ifdef DURIAN_CAMERA_SWITCH
struct Object *BKE_scene_camera_switch_find(struct Scene *scene); // DURIAN_CAMERA_SWITCH
#endif
int BKE_scene_camera_switch_update(struct Scene *scene);

char *BKE_scene_find_marker_name(struct Scene *scene, int frame);
char *BKE_scene_find_last_marker_name(struct Scene *scene, int frame);

int BKE_scene_frame_snap_by_seconds(struct Scene *scene, double interval_in_seconds, int cfra);

/* checks for cycle, returns 1 if it's all OK */
bool BKE_scene_validate_setscene(struct Main *bmain, struct Scene *sce);

float BKE_scene_frame_get(const struct Scene *scene);
float BKE_scene_frame_get_from_ctime(const struct Scene *scene, const float frame);
void  BKE_scene_frame_set(struct Scene *scene, double cfra);

/* **  Scene evaluation ** */
void BKE_scene_update_tagged(struct EvaluationContext *eval_ctx, struct Main *bmain, struct Scene *sce);
void BKE_scene_update_for_newframe(struct EvaluationContext *eval_ctx, struct Main *bmain, struct Scene *sce, unsigned int lay);
void BKE_scene_update_for_newframe_ex(struct EvaluationContext *eval_ctx, struct Main *bmain, struct Scene *sce, unsigned int lay, bool do_invisible_flush);

struct SceneRenderLayer *BKE_scene_add_render_layer(struct Scene *sce, const char *name);
bool BKE_scene_remove_render_layer(struct Main *main, struct Scene *scene, struct SceneRenderLayer *srl);

struct SceneRenderView *BKE_scene_add_render_view(struct Scene *sce, const char *name);
bool BKE_scene_remove_render_view(struct Scene *scene, struct SceneRenderView *srv);

/* render profile */
int get_render_subsurf_level(const struct RenderData *r, int level, bool for_render);
int get_render_child_particle_number(const struct RenderData *r, int num, bool for_render);
int get_render_shadow_samples(const struct RenderData *r, int samples);
float get_render_aosss_error(const struct RenderData *r, float error);

bool BKE_scene_use_new_shading_nodes(const struct Scene *scene);
/* The World's node tree is what draws the sky (any engine with new shading nodes, or the Game). */
bool BKE_scene_world_uses_nodes(const struct Scene *scene);
/* "PBR as Scene Default" is gone: turns what it meant into material, world and lamp data. */
void BKE_scene_game_pbr_convert(struct Main *bmain, struct Scene *scene);
bool BKE_scene_use_shading_nodes_custom(struct Scene *scene);
bool BKE_scene_use_world_space_shading(struct Scene *scene);
bool BKE_scene_use_spherical_stereo(struct Scene *scene);

bool BKE_scene_uses_blender_internal(const struct Scene *scene);
bool BKE_scene_uses_blender_game(const struct Scene *scene);

void BKE_scene_disable_color_management(struct Scene *scene);
bool BKE_scene_check_color_management_enabled(const struct Scene *scene);
bool BKE_scene_check_rigidbody_active(const struct Scene *scene);

int BKE_scene_num_threads(const struct Scene *scene);
int BKE_render_num_threads(const struct RenderData *r);

int BKE_render_preview_pixel_size(const struct RenderData *r);

double BKE_scene_unit_scale(const struct UnitSettings *unit, const int unit_type, double value);

/* multiview */
bool        BKE_scene_multiview_is_stereo3d(const struct RenderData *rd);
bool        BKE_scene_multiview_is_render_view_active(const struct RenderData *rd, const struct SceneRenderView *srv);
bool        BKE_scene_multiview_is_render_view_first(const struct RenderData *rd, const char *viewname);
bool        BKE_scene_multiview_is_render_view_last(const struct RenderData *rd, const char *viewname);
int         BKE_scene_multiview_num_views_get(const struct RenderData *rd);
struct SceneRenderView *BKE_scene_multiview_render_view_findindex(const struct RenderData *rd, const int view_id);
const char *BKE_scene_multiview_render_view_name_get(const struct RenderData *rd, const int view_id);
int         BKE_scene_multiview_view_id_get(const struct RenderData *rd, const char *viewname);
void        BKE_scene_multiview_filepath_get(struct SceneRenderView *srv, const char *filepath, char *r_filepath);
void        BKE_scene_multiview_view_filepath_get(const struct RenderData *rd, const char *filepath, const char *view, char *r_filepath);
const char *BKE_scene_multiview_view_suffix_get(const struct RenderData *rd, const char *viewname);
const char *BKE_scene_multiview_view_id_suffix_get(const struct RenderData *rd, const int view_id);
void        BKE_scene_multiview_view_prefix_get(struct Scene *scene, const char *name, char *rprefix, const char **rext);
void        BKE_scene_multiview_videos_dimensions_get(const struct RenderData *rd, const size_t width, const size_t height, size_t *r_width, size_t *r_height);
int         BKE_scene_multiview_num_videos_get(const struct RenderData *rd);

void BKE_scene_transform_orientation_remove(
	struct Scene* scene, struct TransformOrientation* orientation);
struct TransformOrientation* BKE_scene_transform_orientation_find(
	const struct Scene* scene, const int index);
int BKE_scene_transform_orientation_get_index(
	const struct Scene* scene, const struct TransformOrientation* orientation);

/* Color grading of the tonemap settings: neutral values, and the vec4[6] the shaders read. */
void BKE_scene_color_grade_init(struct GPUTONEMAPSettings *settings);
void BKE_scene_color_grade_pack(const struct GPUTONEMAPSettings *settings, float r_grade[24]);

#ifdef __cplusplus
}
#endif

#endif
