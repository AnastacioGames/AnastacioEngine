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
 * The Original Code is Copyright (C) 2005 Blender Foundation.
 * All rights reserved.
 */

/** \file GPU_material.h
 *  \ingroup gpu
 */

#ifndef __GPU_MATERIAL_H__
#define __GPU_MATERIAL_H__

/* Max bone matrices uploaded as a uniform array for GPU skinning (see BL_SkinDeformer).
 * Kept here so both the GLSL codegen (gpu_shader.c) and the game engine deformer
 * (BL_SkinDeformer.cpp) share a single budget. */
#define GPU_MAX_SKINNING_BONES 64

#include "DNA_customdata_types.h" /* for CustomDataType */
#include "DNA_listBase.h"

#include "BLI_sys_types.h" /* for bool */

#ifdef __cplusplus
extern "C" {
#endif

struct GPULamp;
struct GPUMaterial;
struct GPUNode;
struct GPUNodeLink;
struct GPUNodeStack;
struct GPUTexture;
struct GPUVertexAttribs;
struct Image;
struct Image;
struct ImageUser;
struct Text;
struct Main;
struct Material;
struct Object;
struct PreviewImage;
struct Scene;
struct SceneRenderLayer;
struct World;

typedef struct GPULamp GPULamp;
typedef struct GPUMaterial GPUMaterial;
typedef struct GPUNode GPUNode;
typedef struct GPUNodeLink GPUNodeLink;
typedef struct GPUParticleInfo GPUParticleInfo;

/* Functions to create GPU Materials nodes */

typedef enum GPUType {
	/* Types taken into account by GPU_DATATYPE_STR and GPU_DATATYPE_SIZE arrays */
	/* The value indicates the number of elements in each type */
	GPU_NONE = 0,
	GPU_FLOAT = 1,
	GPU_VEC2 = 2,
	GPU_VEC3 = 3,
	GPU_VEC4 = 4,
	GPU_MAT3 = 9,
	GPU_MAT4 = 16,

	GPU_INT = 17, /* this value doesn't point the number of elements */
	/* end of types taken into account by GPU_DATATYPE_STR and GPU_DATATYPE_SIZE arrays */

	GPU_TEX2D = 1002,
	GPU_SHADOW2D = 1003,
	GPU_TEXCUBE = 1004,
	GPU_TEX2DARRAY = 1005, /* sampler2DArray: needs GPU_texture_array_support() */
	GPU_ATTRIB = 3001,
} GPUType;

typedef enum GPUBuiltin {
	GPU_VIEW_MATRIX                = (1 << 0),
	GPU_OBJECT_MATRIX              = (1 << 1),
	GPU_INVERSE_VIEW_MATRIX        = (1 << 2),
	GPU_INVERSE_OBJECT_MATRIX      = (1 << 3),
	GPU_VIEW_POSITION              = (1 << 4),
	GPU_VIEW_NORMAL                = (1 << 5),
	GPU_OBCOLOR                    = (1 << 6),
	GPU_AUTO_BUMPSCALE             = (1 << 7),
	GPU_CAMERA_TEXCO_FACTORS       = (1 << 8),
	GPU_PARTICLE_SCALAR_PROPS      = (1 << 9),
	GPU_PARTICLE_LOCATION          = (1 << 10),
	GPU_PARTICLE_VELOCITY          = (1 << 11),
	GPU_PARTICLE_ANG_VELOCITY      = (1 << 12),
	GPU_LOC_TO_VIEW_MATRIX         = (1 << 13),
	GPU_INVERSE_LOC_TO_VIEW_MATRIX = (1 << 14),
	GPU_INSTANCING_MATRIX          = (1 << 15),
	GPU_INSTANCING_INVERSE_MATRIX  = (1 << 16),
	GPU_INSTANCING_COLOR           = (1 << 17),
	GPU_INSTANCING_LAYER           = (1 << 18),
	GPU_INSTANCING_INFO            = (1 << 19),
	GPU_INSTANCING_COLOR_ATTRIB    = (1 << 20),
	GPU_INSTANCING_MATRIX_ATTRIB   = (1 << 21),
	GPU_INSTANCING_POSITION_ATTRIB = (1 << 22),
	GPU_INSTANCING_LAYER_ATTRIB    = (1 << 23),
	GPU_INSTANCING_INFO_ATTRIB     = (1 << 24),
	GPU_TIME                       = (1 << 25),
	GPU_OBJECT_INFO                = (1 << 26),
	GPU_OBJECT_LAY                 = (1 << 27),
	GPU_VERTEX_ID                  = (1 << 28),
	GPU_PROJECTION_MATRIX          = (1 << 29),
	GPU_NORMAL_MATRIX              = (1 << 30),
	/* Triangle corner from gl_VertexID % 3; only valid when the game unshares the vertices (Wireframe node). */
	GPU_BARYCENTRIC                = (int)0x80000000
} GPUBuiltin;

typedef enum GPUOpenGLBuiltin {
	GPU_MATCAP_NORMAL = 1,
	GPU_COLOR = 2,
} GPUOpenGLBuiltin;

typedef enum GPUMatType {
	GPU_MATERIAL_TYPE_MESH  = 1,
	GPU_MATERIAL_TYPE_WORLD = 2,
} GPUMatType;


typedef enum GPUBlendMode {
	GPU_BLEND_SOLID = 0,
	GPU_BLEND_ADD = 1,
	GPU_BLEND_ALPHA = 2,
	GPU_BLEND_CLIP = 4,
	GPU_BLEND_ALPHA_SORT = 8,
	GPU_BLEND_ALPHA_TO_COVERAGE = 16,
	GPU_BLEND_MULTIPLY = 32
} GPUBlendMode;

typedef struct GPUNodeStack {
	GPUType type;
	const char *name;
	float vec[4];
	struct GPUNodeLink *link;
	bool hasinput;
	bool hasoutput;
	short sockettype;
} GPUNodeStack;


#define GPU_DYNAMIC_GROUP_FROM_TYPE(f) ((f) & 0xFFFF0000)

#define GPU_DYNAMIC_GROUP_MISC     0x00010000
#define GPU_DYNAMIC_GROUP_LAMP     0x00020000
#define GPU_DYNAMIC_GROUP_OBJECT   0x00030000
#define GPU_DYNAMIC_GROUP_SAMPLER  0x00040000
#define GPU_DYNAMIC_GROUP_MIST     0x00050000
#define GPU_DYNAMIC_GROUP_WORLD    0x00060000
#define GPU_DYNAMIC_GROUP_MAT      0x00070000
#define GPU_DYNAMIC_GROUP_TEX      0x00080000
#define GPU_DYNAMIC_GROUP_TEX_UV   0x00090000
#define GPU_DYNAMIC_GROUP_TIME     0x00100000

typedef enum GPUDynamicType {

	GPU_DYNAMIC_NONE                 = 0,

	GPU_DYNAMIC_OBJECT_VIEWMAT       = 1  | GPU_DYNAMIC_GROUP_OBJECT,
	GPU_DYNAMIC_OBJECT_MAT           = 2  | GPU_DYNAMIC_GROUP_OBJECT,
	GPU_DYNAMIC_OBJECT_VIEWIMAT      = 3  | GPU_DYNAMIC_GROUP_OBJECT,
	GPU_DYNAMIC_OBJECT_IMAT          = 4  | GPU_DYNAMIC_GROUP_OBJECT,
	GPU_DYNAMIC_OBJECT_COLOR         = 5  | GPU_DYNAMIC_GROUP_OBJECT,
	GPU_DYNAMIC_OBJECT_AUTOBUMPSCALE = 6  | GPU_DYNAMIC_GROUP_OBJECT,
	GPU_DYNAMIC_OBJECT_LOCTOVIEWMAT  = 7  | GPU_DYNAMIC_GROUP_OBJECT,
	GPU_DYNAMIC_OBJECT_LOCTOVIEWIMAT = 8  | GPU_DYNAMIC_GROUP_OBJECT,

	GPU_DYNAMIC_LAMP_DYNVEC			 =	1 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DYNCO			 =	2 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DYNIMAT		 =	3 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DYNPERSMAT		 =	4 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DYNENERGY		 =	5 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DYNCOL			 =	6 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DYNSPOTSCALE	 =	7 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DYNAREARIGHT	 =	8 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DYNAREAUP		 =	9 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DYNAREASIZE	 = 10 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DISTANCE		 = 11 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_ATT1			 = 12 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_ATT2			 = 13 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_SPOTSIZE		 = 14 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_SPOTBLEND		 = 15 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_COEFFCONST	   	 = 16 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_COEFFLIN		 = 17 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_COEFFQUAD		 = 18 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_CUTOFF			 = 19 | GPU_DYNAMIC_GROUP_LAMP,
	GPU_DYNAMIC_LAMP_DYNVISI		 = 20 | GPU_DYNAMIC_GROUP_LAMP,

	GPU_DYNAMIC_SAMPLER_2DBUFFER     = 1  | GPU_DYNAMIC_GROUP_SAMPLER,
	GPU_DYNAMIC_SAMPLER_2DIMAGE      = 2  | GPU_DYNAMIC_GROUP_SAMPLER,
	GPU_DYNAMIC_SAMPLER_2DSHADOW     = 3  | GPU_DYNAMIC_GROUP_SAMPLER,

	GPU_DYNAMIC_MIST_ENABLE          = 1  | GPU_DYNAMIC_GROUP_MIST,
	GPU_DYNAMIC_MIST_START           = 2  | GPU_DYNAMIC_GROUP_MIST,
	GPU_DYNAMIC_MIST_DISTANCE        = 3  | GPU_DYNAMIC_GROUP_MIST,
	GPU_DYNAMIC_MIST_INTENSITY       = 4  | GPU_DYNAMIC_GROUP_MIST,
	GPU_DYNAMIC_MIST_TYPE            = 5  | GPU_DYNAMIC_GROUP_MIST,
	GPU_DYNAMIC_MIST_COLOR           = 6  | GPU_DYNAMIC_GROUP_MIST,
	GPU_DYNAMIC_MIST_HEIGHT          = 7  | GPU_DYNAMIC_GROUP_MIST,
	GPU_DYNAMIC_MIST_DENSITY         = 8  | GPU_DYNAMIC_GROUP_MIST,

	GPU_DYNAMIC_HORIZON_COLOR        = 1  | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_AMBIENT_COLOR        = 2  | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_ZENITH_COLOR         = 3  | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_NADIR_COLOR			 = 4  | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_WORLD_LINFAC         = 5  | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_WORLD_LOGFAC         = 6  | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_WORLD_SUN_DIRECTION	 = 7  | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_WORLD_SUN_COLOR		 = 8  | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_WORLD_SUN_ENERGY	 = 9  | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_WORLD_SUN_SIZE       = 10 | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_ENVLIGHT_ENERGY      = 11 | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_WORLD_MOON_ENABLED   = 12 | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_WORLD_MOON_SIZE      = 13 | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_WORLD_MOON_BRIGHTNESS = 14 | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_SHADOW_COLOR_PASS    = 15 | GPU_DYNAMIC_GROUP_WORLD,
	GPU_DYNAMIC_SHADOW_DEPTH_PASS    = 16 | GPU_DYNAMIC_GROUP_WORLD,

	GPU_DYNAMIC_MAT_DIFFRGB          = 1  | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_REF              = 2  | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_SPECRGB          = 3  | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_SPEC             = 4  | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_HARD             = 5  | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_EMIT             = 6  | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_AMB              = 7  | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_ALPHA            = 8  | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_MIR              = 9  | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_SPECTRA          = 10 | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_ROUGHNESS        = 11 | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_METALLIC         = 12 | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_IOR              = 13 | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_TURBIDITY        = 14 | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_SSS_SCALE        = 15 | GPU_DYNAMIC_GROUP_MAT,
	GPU_DYNAMIC_MAT_SSS_RADIUS       = 16 | GPU_DYNAMIC_GROUP_MAT,

	GPU_DYNAMIC_TEX_COLINTENS        = 1  | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_COLFAC           = 2  | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_ALPHA            = 3  | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_SPECINTENS       = 4  | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_SPECFAC          = 5  | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_HARDNESS         = 6  | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_EMIT             = 7  | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_MIRROR           = 8  | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_NORMAL           = 9  | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_PARALLAXBUMP     = 10 | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_PARALLAXSTEP     = 11 | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_LODBIAS          = 12 | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_IOR              = 13 | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_REFRRATIO        = 14 | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_ROUGHNESS        = 15 | GPU_DYNAMIC_GROUP_TEX,
	GPU_DYNAMIC_TEX_METALLIC         = 16 | GPU_DYNAMIC_GROUP_TEX,

	GPU_DYNAMIC_TEX_UVOFFSET         = 1  | GPU_DYNAMIC_GROUP_TEX_UV,
	GPU_DYNAMIC_TEX_UVSIZE           = 2  | GPU_DYNAMIC_GROUP_TEX_UV,
	GPU_DYNAMIC_TEX_UVROTATION       = 3  | GPU_DYNAMIC_GROUP_TEX_UV,

	GPU_DYNAMIC_TIME                 = 1  | GPU_DYNAMIC_GROUP_TIME
} GPUDynamicType;

GPUNodeLink *GPU_attribute(CustomDataType type, const char *name);
GPUNodeLink *GPU_uniform(float *num);
GPUNodeLink *GPU_dynamic_uniform(void *num, GPUDynamicType dynamictype, void *data);
GPUNodeLink *GPU_select_uniform(float *num, GPUDynamicType dynamictype, void *data, struct Material *material);
GPUNodeLink *GPU_image(struct Image *ima, struct ImageUser *iuser, bool is_data);
GPUNodeLink *GPU_image_array(struct Image *ima, struct ImageUser *iuser, int layers);
GPUNodeLink *GPU_cube_map(struct Image *ima, struct ImageUser *iuser, bool is_data);
GPUNodeLink *GPU_image_preview(struct PreviewImage *prv);
GPUNodeLink *GPU_texture(int size, float *pixels);
GPUNodeLink *GPU_dynamic_texture(struct GPUTexture *tex, GPUDynamicType dynamictype, void *data);
GPUNodeLink *GPU_dynamic_texture_ptr(struct GPUTexture **tex, GPUDynamicType dynamictype, void *data);
GPUNodeLink *GPU_builtin(GPUBuiltin builtin);
GPUNodeLink *GPU_opengl_builtin(GPUOpenGLBuiltin builtin);
void GPU_node_link_set_type(GPUNodeLink *link, GPUType type);

bool GPU_link(GPUMaterial *mat, const char *name, ...);
bool GPU_stack_link(GPUMaterial *mat, const char *name, GPUNodeStack *in, GPUNodeStack *out, ...);

void GPU_material_output_link(GPUMaterial *material, GPUNodeLink *link, unsigned short index);
/* Vertex and geometry stages (see GPUPassStages in gpu_codegen.h). */
void GPU_material_vertex_offset(GPUMaterial *material, GPUNodeLink *link);
void GPU_material_shells(GPUMaterial *material, int layers, float length,
                          const float direction[3], float direction_strength);
void GPU_material_outline(GPUMaterial *material, float width);
void GPU_material_strands(GPUMaterial *material, int density, float length, float curvature);
void GPU_material_explode(GPUMaterial *material, float factor);
/* Planar Reflection node: marks the material as sampling a per-object planar reflector, so
 * BL_BlenderShader::Update() knows to look one up and call GPU_material_bind_planar() below. */
void GPU_material_planar_reflection(GPUMaterial *material);
bool GPU_material_use_planar_reflection(GPUMaterial *material);
bool GPU_material_geometry_stage_supported(void);
/* uniform_names: one entry per input socket, the name of the "u_" uniform it feeds or NULL. An unlinked
 * uniform socket is uploaded on every bind (GPU_material_script_uniform_set changes it without compiling). */
bool GPU_link_script(GPUMaterial *mat, const char *code, const char *wrapper, GPUNodeStack *in, GPUNodeStack *out,
                     const char **uniform_names, bool use_time, const char *orig_node_name,
                     struct GPUNodeLink **images, int totimage, struct GPUNodeLink **extras, const GPUType *extra_types, int totextra);
/* GLSL Script "u_" uniforms of every compiled variant of the material. Set returns how many were found. */
int GPU_material_script_uniform_set(struct Material *ma, const char *name, const float *value, int len);
bool GPU_material_script_uniform_get(struct Material *ma, const char *name, float r_value[4], int *r_size);
void GPU_material_script_uniforms_reset(struct Material *ma);
/* Compile error of this GPUMaterial's last GPU_generate_pass, and the GLSL Script node (bNode->name)
 * it was traced back to, if any (see gpu_material_construct_end in gpu_material.c). */
bool GPU_material_has_error(GPUMaterial *material, const char **r_message, const char **r_node_name);
/* Same lookup, but by the real Material datablock and a node name: checks every compiled variant
 * (plain/instancing/skinning). Used by the shader node editor to paint a node red on a compile
 * error (node_draw.c). */
bool GPU_material_node_error(struct Material *ma, const char *node_name, const char **r_message);
/* The material moves its vertices on the GPU (user vertex/geometry code, vertex or geometry nodes). */
bool GPU_material_moves_vertices(struct Material *ma);
/* Clip material whose alpha is final right after the textures: its shader returns there in the
 * depth pre-pass (depth_prepass_cutout), so the leaves take part in the pre-pass at the cost of
 * their textures only, and the color pass draws them with GL_EQUAL and no alpha test. */
bool GPU_material_cutout_prepass(struct Material *ma);
/* Color pass after a cutout pre-pass: Clip materials bind without the alpha test. */
void GPU_cutout_after_prepass_set(bool enable);

/* Tessellation (player only, see GPU_tessellation_set_materials). */
bool GPU_material_wants_tessellation(struct Material *ma);
void GPU_material_set_tessellation_camera(const float position[3]);
int GPU_material_tessellation_attrib_location(GPUMaterial *material);
/* The compiled shader of the material really has the tessellation stages. */
bool GPU_material_has_tessellation(GPUMaterial *material);
void GPU_material_enable_alpha(GPUMaterial *material);
struct GPUNodeLink *GPU_material_world_color(GPUMaterial *mat);
GPUBuiltin GPU_get_material_builtins(GPUMaterial *material);
/* Viewport mesh drawing provides the Wireframe node's triangle corner as an attribute. */
void GPU_material_viewport_barycentric(bool enable);
GPUBlendMode GPU_material_alpha_blend(GPUMaterial *material, const float obcol[4]);

/// Possibly translate builtin to instancing builtin if instancing enabled and return node.
GPUNodeLink *GPU_material_builtin(GPUMaterial *mat, GPUBuiltin builtin);

/* High level functions to create and use GPU materials */
/* &Material.retroreflect, or a pointer to zero for materials without one (world). */
float *GPU_material_retroreflection(GPUMaterial *material);
float *GPU_material_retroreflection_angle(GPUMaterial *material);

GPUMaterial *GPU_material_world(struct Scene *scene, struct World *wo);
/* Sends the world program to the driver during a GPU_shader_prefetch pass, only when it isn't built yet. */
void GPU_material_world_prefetch(struct Scene *scene, struct World *wo);

/* Sends the material program to the driver during a GPU_shader_prefetch pass (see GPU_shader.h). */
void GPU_material_prefetch(struct Scene *scene, struct Material *ma, bool is_instancing, bool is_skinning);
/* True when GPU_material_from_blender(scene, ma, false, is_instancing, is_skinning) returns a material already built. */
bool GPU_material_is_built(struct Scene *scene, struct Material *ma, bool is_instancing, bool is_skinning);
/* Same for the viewport variant (GPU_material_from_blender(scene, ma, false, false, false)), only when it isn't
 * built yet. Returns true when something was sent. */
bool GPU_material_prefetch_viewport(struct Scene *scene, struct Material *ma);
GPUMaterial *GPU_material_from_blender(struct Scene *scene, struct Material *ma, bool use_opensubdiv, bool is_instancing, bool is_skinning);
GPUMaterial *GPU_material_matcap(struct Scene *scene, struct Material *ma, bool use_opensubdiv);
void GPU_material_free(struct ListBase *gpumaterial);
void GPU_material_free_scene(struct ListBase *gpumaterial, struct Scene *scene);

void GPU_materials_free(struct Main *bmain);
/* The image is going away: forget what was computed from its pixels (addresses get reused). */
void GPU_world_sh9_purge(struct Image *ima);
bool GPU_materials_free_text(struct Main *bmain, struct Text *text);
/* Fixed material values as uniforms (faster loading, slower drawing), see gpu_codegen.c. */
void GPU_material_uniform_values_set(bool enable);
void GPU_material_lamp_values_live_set(bool enable);
bool GPU_material_lamp_values_live(void);

bool GPU_lamp_visible(GPULamp *lamp, struct SceneRenderLayer *srl, struct Material *ma);
void GPU_material_update_lamps(GPUMaterial *material, float viewmat[4][4], float viewinv[4][4]);
void GPU_material_bind(
        GPUMaterial *material, int viewlay, double time, int mipmap,
        float viewmat[4][4], float viewinv[4][4], float cameraborder[4], bool scenelock,
        float projmat[4][4]);
/* Atlas cell (xy offset, zw scale) of the LOD impostor being drawn; NULL turns it off. */
void GPU_material_set_impostor_cell(const float cell[4]);
void GPU_material_bind_uniforms(
        GPUMaterial *material, float obmat[4][4], float viewmat[4][4], const float obcol[4],
		int oblay, float autobumpscale, GPUParticleInfo *pi, float object_info[3]);
void GPU_material_unbind(GPUMaterial *material);
bool GPU_material_bound(GPUMaterial *material);
/** Upload the images of all the material inputs (node tree included) now instead of on the first bind. */
void GPU_material_load_images(GPUMaterial *material, double time, int mipmap);
/** Set the runtime camera/player reference used by foliage distance optimization.
 * NULL clears it, which disables the distance limit. */
void GPU_material_set_foliage_reference_position(GPUMaterial *material, const float position[3]);
struct Scene *GPU_material_scene(GPUMaterial *material);
/* First native SSGI color slot, or 0 when disabled/unavailable. Four consecutive slots follow. */
int GPU_material_ssgi_slot(struct Scene *scene);
/* TAA motion attachment: world position last frame minus this frame (alpha 1 = valid), 0 = none. */
int GPU_material_velocity_slot(struct Scene *scene);
/* Launcher: slot the start scene needs (after user attachments and SSGI), then the one created. */
int GPU_material_velocity_layout_slot(struct Scene *scene);
void GPU_material_velocity_layout_set(int slot);
/* Why Native SSGI was requested but cannot run, or NULL. */
const char *GPU_material_ssgi_disabled_reason(struct Scene *scene);
bool GPU_material_ssgi_approximate(struct Scene *scene);
void GPU_material_ssgi_outputs(GPUMaterial *material, struct GPUNodeLink *surface);
/* Colored shadows: the color and alpha the material casts with (alpha NULL: the surface alpha).
 * Ignored unless the material has Colored Shadows. The links must be node outputs. */
void GPU_material_shadow_color_link(GPUMaterial *material, struct GPUNodeLink *base, struct GPUNodeLink *alpha);
GPUMatType GPU_Material_get_type(GPUMaterial *material);

void GPU_material_vertex_attributes(GPUMaterial *material,
	struct GPUVertexAttribs *attrib);

bool GPU_material_do_color_management(GPUMaterial *mat);
/* Probe Volume GI: materials skip the display transform (linear light) while true. */
void GPU_material_set_linear_capture(bool linear);
/* True while the probe volumes capture (linear light, no display transform). */
bool GPU_material_linear_capture(void);
/* World environment (sky/atmosphere/HDRI) links for the new shading nodes (Principled).
 * `view`/`vn` are the view-space position and normal links. Returns false when there is no world. */
bool GPU_material_world_env(GPUMaterial *mat, GPUNodeLink *view, GPUNodeLink *vn, GPUNodeLink *rough,
                            GPUNodeLink **r_mirror, GPUNodeLink **r_diffuse);
bool GPU_material_use_new_shading_nodes(GPUMaterial *mat);
/* PBR scene, or a Classic scene material marked "ae_pbr". */
bool GPU_material_blender_uses_pbr(struct Scene *scene, struct Material *ma);
bool GPU_material_use_world_space_shading(GPUMaterial *mat);

/* Exported shading */

typedef struct GPUShadeInput {
	GPUMaterial *gpumat;
	struct Material *mat;

	GPUNodeLink *rgb, *specrgb, *emitrgb, *vn, *view, *vcol, *ref;
	GPUNodeLink *alpha, *refl, *spec, *emit, *har, *amb, *translucency;
	GPUNodeLink *spectra, *mir, *refcol, *roughness_bsdf, *metallic_bsdf;
} GPUShadeInput;

typedef struct GPUShadeResult {
	GPUNodeLink *diff, *spec, *combined, *alpha;
	/* Shadows Only: max shadow amount over the lamps (NULL until a shadowed lamp is seen). */
	GPUNodeLink *onlyshadow;
} GPUShadeResult;

void GPU_shadeinput_set(GPUMaterial *mat, struct Material *ma, GPUShadeInput *shi);
void GPU_shaderesult_set(GPUShadeInput *shi, GPUShadeResult *shr);

/* Export GLSL shader */

typedef enum GPUDataType {
	GPU_DATA_NONE = 0,
	GPU_DATA_1I = 1,   /* 1 integer */
	GPU_DATA_1F = 2,
	GPU_DATA_2F = 3,
	GPU_DATA_3F = 4,
	GPU_DATA_4F = 5,
	GPU_DATA_9F = 6,
	GPU_DATA_16F = 7,
	GPU_DATA_4UB = 8,
} GPUDataType;

/* this structure gives information of each uniform found in the shader */
typedef struct GPUInputUniform {
	struct GPUInputUniform *next, *prev;
	char varname[32];         /* name of uniform in shader */
	GPUDynamicType type;      /* type of uniform, data format and calculation derive from it */
	GPUDataType datatype;     /* type of uniform data */
	struct Object *lamp;      /* when type=GPU_DYNAMIC_LAMP_... or GPU_DYNAMIC_SAMPLER_2DSHADOW */
	struct Image *image;      /* when type=GPU_DYNAMIC_SAMPLER_2DIMAGE */
	struct Material *material;/* when type=GPU_DYNAMIC_MAT_... */
	int texnumber;            /* when type=GPU_DYNAMIC_SAMPLER, texture number: 0.. */
	unsigned char *texpixels; /* for internally generated texture, pixel data in RGBA format */
	int texsize;              /* size in pixel of the texture in texpixels buffer:
	                           * for 2D textures, this is S and T size (square texture) */
} GPUInputUniform;

typedef struct GPUInputAttribute {
	struct GPUInputAttribute *next, *prev;
	char varname[32];     /* name of attribute in shader */
	int type;             /* from CustomData.type, data type derives from it */
	GPUDataType datatype; /* type of attribute data */
	const char *name;     /* layer name */
	int number;           /* generic attribute number */
} GPUInputAttribute;

typedef struct GPUShaderExport {
	ListBase uniforms;
	ListBase attributes;
	char *vertex;
	char *fragment;
	char *geometry; /* NULL without a geometry stage */
} GPUShaderExport;

GPUShaderExport *GPU_shader_export(struct Scene *scene, struct Material *ma);
void GPU_free_shader_export(GPUShaderExport *shader);

/* Lamps */

GPULamp *GPU_lamp_from_blender(struct Scene *scene, struct Object *ob, struct Object *par);
void GPU_lamp_free(struct Object *ob);

bool GPU_lamp_has_shadow_buffer(GPULamp *lamp);
/* Shadow map resolution of a Sun/Spot lamp (0 without shadow buffer). Resizing keeps the
 * textures referenced by the materials, so no shader recompile; CSM cascades scale with it.
 * Point lamps are not resizable (their texel size is a shader constant). */
int GPU_lamp_shadow_size(GPULamp *lamp);
bool GPU_lamp_shadow_set_size(GPULamp *lamp, int size);
void GPU_lamp_update_buffer_mats(GPULamp *lamp);
void GPU_lamp_shadow_buffer_bind(GPULamp *lamp, float viewmat[4][4], int *winsize, float winmat[4][4]);
void GPU_lamp_shadow_buffer_unbind(GPULamp *lamp);
int GPU_lamp_shadow_buffer_type(GPULamp *lamp);
/* Colored shadows (Sun/Spot, not Variance): between begin and end the bound shadow buffer draws
 * to the lamp's color target, cleared to white, where the Colored Shadows casters multiply their
 * transmittance (rgb) and keep their nearest depth (alpha). False without a color target. */
bool GPU_lamp_shadow_color_begin(GPULamp *lamp);
/* Shadow Casting Alpha: 1 while the casters draw into a depth shadow map with their own shader. */
void GPU_shadow_depth_pass_set(bool enable);
bool GPU_shadow_depth_pass_get(void);
/* A lamp's shadow color pass is being drawn (GPU_lamp_shadow_color_begin/end). */
bool GPU_shadow_color_pass_get(void);
/* The pass's blend (transmittance multiplied, nearest depth kept): again before each caster, the
 * 3D View's object drawing resets the blend state. */
void GPU_shadow_color_pass_blend(void);
/* The material writes the colored shadow transmittance (Colored Shadows, casts, alpha blend). */
bool GPU_material_casts_colored_shadow(const struct Material *ma);
/* Side of the lamp's shadow color target, 0 without one. */
int GPU_lamp_shadow_color_size(GPULamp *lamp);
/* Creates the color target of a lamp made before any Colored Shadows material existed (the
 * framebuffer binding is kept). True when created: the materials must be rebuilt to read it. */
bool GPU_lamp_shadow_color_ensure(GPULamp *lamp);
/* drew_casters false: the target was only cleared, white (see GPU_lamp_shadow_color_dirty). */
void GPU_lamp_shadow_color_end(GPULamp *lamp, bool drew_casters);
bool GPU_lamp_shadow_color_dirty(GPULamp *lamp);
int GPU_lamp_shadow_color_bind_code(GPULamp *lamp);
int GPU_lamp_shadow_bind_code(GPULamp *lamp);
const float *GPU_lamp_dynpersmat(GPULamp *lamp);
/* World space -> shadow map texture coordinates ([0, 1] range), without the camera. */
const float *GPU_lamp_get_persmat(GPULamp *lamp);
const float *GPU_lamp_get_viewmat(GPULamp *lamp);
const float *GPU_lamp_get_winmat(GPULamp *lamp);

/* Cascaded Shadow Mapping (Sun lamps only). Cascade 0 = Medium, 1 = Low; the Near cascade is the
 * lamp itself (its own winmat/viewmat/depthtex/etc. fields, same as a non-CSM Sun lamp). */
bool GPU_lamp_has_cascaded_shadow(GPULamp *lamp);
GPULamp *GPU_lamp_get_cascade(GPULamp *lamp, int index);
void GPU_lamp_shadow_buffer_bind_matrices(
        GPULamp *lamp, float viewmat[4][4], float winmat[4][4], int *winsize,
        float out_viewmat[4][4], float out_winmat[4][4]);
void GPU_lamp_shadow_set_matrices(GPULamp *lamp, float viewmat[4][4], float winmat[4][4]);
void GPU_lamp_set_cascade_splits(GPULamp *lamp, float split0, float split1);

/* Point lamp shadow (Shading Nodes only): the 6 cube faces live in one 3x2 depth atlas, each
 * rendered with GPU_lamp_shadow_point_face_bind() and closed with GPU_lamp_shadow_buffer_unbind(). */
bool GPU_lamp_has_point_shadow(GPULamp *lamp);
void GPU_lamp_shadow_point_face_bind(
        GPULamp *lamp, int face, float out_viewmat[4][4], float out_winmat[4][4], int r_viewport[4]);

/* Static shadow cache (Sun/CSM static/dynamic split, see gpu_material.c for the full contract). */
bool GPU_lamp_shadow_static_ensure(GPULamp *lamp);
void GPU_lamp_shadow_static_buffer_bind(GPULamp *lamp, int *winsize);
void GPU_lamp_shadow_static_buffer_unbind(GPULamp *lamp);
bool GPU_lamp_shadow_static_matches(GPULamp *lamp, float viewmat[4][4], float winmat[4][4]);
void GPU_lamp_shadow_static_mark_valid(GPULamp *lamp, float viewmat[4][4], float winmat[4][4]);
void GPU_lamp_shadow_static_invalidate(GPULamp *lamp);
void GPU_lamp_shadow_composite_static(GPULamp *lamp);


void GPU_lamp_update(GPULamp *lamp, int lay, int hide, float obmat[4][4]);
void GPU_lamp_update_colors(GPULamp *lamp, float r, float g, float b, float energy);
void GPU_lamp_update_distance(GPULamp *lamp, float distance, float att1, float att2,
                              float coeff_const, float coeff_lin, float coeff_quad);
void GPU_lamp_update_spot(GPULamp *lamp, float spotsize, float spotblend);
void GPU_lamp_update_sphere(GPULamp *lamp, int mode);
void GPU_lamp_update_shadow_values(GPULamp *lamp);
void GPU_lamp_update_area_gamma(GPULamp *lamp, float k);
int GPU_lamp_shadow_layer(GPULamp *lamp);
GPUNodeLink *GPU_lamp_get_data(
        GPUMaterial *mat, GPULamp *lamp,
        GPUNodeLink **r_col, GPUNodeLink **r_lv, GPUNodeLink **r_dist, GPUNodeLink **r_shadow, GPUNodeLink **r_energy);

/* World */
void GPU_mist_update_enable(short enable);
void GPU_mist_update_values(int type, float start, float dist, float height, float density, float inten, const float color[3]);
void GPU_horizon_update_color(const float color[3]);
void GPU_ambient_update_color(const float color[3]);
void GPU_zenith_update_color(const float color[3]);
void GPU_update_exposure_range(float exp, float range);
void GPU_update_envlight_energy(float energy);

/* Sky Texture following the World sun lamp (Game PBR): the node keeps its coefficients in a slot read by
 * dynamic uniforms, and GPU_sky_texture_follow_sun recomputes them when the sun turns. */
typedef struct GPUSkyFollow {
	const void *key;
	void (*compute)(struct GPUSkyFollow *slot, const float sun_dir[3]);
	float turbidity, albedo;
	float last_dir[3];
	float data[32];
} GPUSkyFollow;

GPUSkyFollow *GPU_sky_texture_slot(const void *key);
void GPU_sky_texture_follow_sun(const float sun_dir[3]);

struct GPUParticleInfo
{
	float scalprops[4];
	float location[4];
	float velocity[3];
	float angular_velocity[3];
};

#ifdef WITH_OPENSUBDIV
struct DerivedMesh;
void GPU_material_update_fvar_offset(GPUMaterial *gpu_material,
                                     struct DerivedMesh *dm);
#endif

/* Instancing material */
bool GPU_material_use_instancing(GPUMaterial *material);
void GPU_material_bind_instancing_attrib(GPUMaterial *material, void *matrixoffset, void *positionoffset, void *coloroffset, void *layeroffset, void *infooffset);

bool GPU_material_use_skinning(GPUMaterial *material);
void GPU_material_get_skinning_attrib_locations(GPUMaterial *material, int *boneindexloc, int *boneweightloc);
void GPU_material_bind_bone_matrices(GPUMaterial *material, const float *matrices, int count);

/* Shadow for the fixed-function scene-light loop (node_bsdf_principled() and friends in
 * gpu_shader_material.glsl, gl_LightSource[i] with i < GPU_MATERIAL_NUM_SHADOW_LAMPS). Must match
 * NUM_LIGHTS in that file -- both are a hardcoded cap on the fixed-function light loop, not a
 * dynamic count. `lamps[i]` may be NULL for slots with no active shadow-casting lamp; entries
 * without a shadow buffer (or using CSM/VSM, not implemented for this path) are treated as
 * unshadowed. */
#define GPU_MATERIAL_NUM_SHADOW_LAMPS 4

/* Texture unit of the Probe Volume atlas. With 32 units: below the outer cascade. With 16 (Web): the
 * first cascade's unit, free there because the cascaded variant needs 32. */
#define GPU_PROBE_GRID_UNIT (GPU_max_textures() >= 32 ? 	GPU_max_textures() - 3 * GPU_MATERIAL_NUM_SHADOW_LAMPS - 2 : 	GPU_max_textures() - 2 * GPU_MATERIAL_NUM_SHADOW_LAMPS)

void GPU_material_bind_shadow_lamps(GPUMaterial *material, GPULamp * const lamps[GPU_MATERIAL_NUM_SHADOW_LAMPS]);
/* sh: the cube's diffuse SH9 (GPU_cube_sh9_reader_poll), or NULL to sample the cube for it */
void GPU_material_bind_probe(GPUMaterial *material, struct GPUTexture *cube, float maxlod, const float center[3], float radius, const float box[3],
                             const float (*sh)[3]);
void GPU_material_bind_probe2(GPUMaterial *material, struct GPUTexture *cube, float maxlod, const float center[3], float radius, const float box[3],
                              const float (*sh)[3], float weight);
/* Probe Volume GI: the grid's SH9 (linear light, interpolated at the object) replaces the probes'
 * diffuse with weight (0 = no volume, sh may be NULL). */
/* Cheap environment lighting: one sky sample for diffuse, reflection and refraction instead of three.
 * Set by the viewport quality governor while the view is being navigated; off (0) everywhere else. */
void GPU_material_probe_cube_linear(bool linear);
int GPU_material_probe_info_loc(struct GPUMaterial *material);
void GPU_set_env_cheap(bool cheap);
bool GPU_env_cheap(void);
/* World materials bound while on draw the sky as light (cached sky cube of the game). */
void GPU_set_sky_env(bool env);

void GPU_material_bind_probe_grid(GPUMaterial *material, const float (*sh)[3], float weight);
/* PROBE_VOLUME_GRID variant: the volume's SH9 atlas (GPU_texture_create_3D_half, 9 slabs of dims[2]
 * along z, rgb premultiplied by "probe read" and a = read in slab 0), box corners and fade scale
 * (1 / distance outside the box where it reaches 0). atlas NULL = off. No-op without the variant. */
bool GPU_material_use_probe_grid_atlas(GPUMaterial *material);
void GPU_material_bind_probe_grid_atlas(GPUMaterial *material, struct GPUTexture *atlas, const float min[3],
                                        const float max[3], const int dims[3], float fadeScale, float gain,
                                        float sky_occlusion);
/* Binds the planar reflector's 2D render target and its capturing camera's projection*view matrix
 * (row-major float[16], as mt::mat4::Data() gives) for the Planar Reflection node. tex = NULL when
 * no KX_PlanarReflector exists for this object (node present but not Enabled, or not yet captured):
 * the node then reads unfplanarenabled = 0 and outputs transparent black instead of sampling. */
void GPU_material_bind_planar(GPUMaterial *material, struct GPUTexture *tex, const float viewproj[16]);
/* True when the linked shader consumes the Damage node's hit count. */
bool GPU_material_use_damage(GPUMaterial *material);
bool GPU_material_use_velocity(GPUMaterial *material);
void GPU_material_bind_prev_object_matrix(GPUMaterial *material, const float prevobmat[4][4]);
bool GPU_material_use_prev_bone_matrices(GPUMaterial *material);
void GPU_material_bind_prev_bone_matrices(GPUMaterial *material, const float *matrices, int count);
void GPU_material_bind_damage(GPUMaterial *material, const float (*hits)[4], const float *strength, int count);

/* One slot of that same scene-light loop, with the values the fixed-function glLight* calls
 * would store in gl_LightSource[slot] (eye-space position/direction, as GL transforms them by
 * the modelview at call time). Under USE_CORE_PROFILE (Web/WebGL2) gl_LightSource doesn't
 * exist, so these are uploaded as the unflightsource[] uniform array instead. A slot with zero
 * diffuse and specular is skipped by the shader. Must match NUM_LIGHTS in the glsl. */
#define GPU_MATERIAL_NUM_SCENE_LIGHTS 8
typedef struct GPUSceneLight {
	float position[4];
	float diffuse[4];
	float specular[4];
	float halfvector[4];
	float spotdirection[3];
	float spotexponent;
	float spotcutoff;
	float spotcoscutoff;
	float constantatt;
	float linearatt;
	float quadraticatt;
	/* IES Texture node of the lamp (both GL profiles): x = atlas band + 1 (0 = none), y = Strength;
	 * iesaxes = the lamp's X, Y, Z axes in eye space. */
	float iesinfo[4];
	float iesaxes[3][3];
} GPUSceneLight;
void GPU_material_bind_scene_lights(GPUMaterial *material, const GPUSceneLight lights[GPU_MATERIAL_NUM_SCENE_LIGHTS]);
/* GL calls issued by the two light binds above since the last call (CM_WORK_LIGHT_UNIFORMS); resets. */
int GPU_material_light_gl_calls_take(void);
/* glUniform calls of the material's own dynamic inputs (node values, CSM/VSM lamp data) since the
 * last call (CM_WORK_PASS_UNIFORMS); resets. */
int GPU_pass_uniform_gl_calls_take(void);

/* Material shader cache counters (gpu_codegen.c): programs reused, programs compiled and seconds spent
 * compiling since the last reset. Used by the game engine "[Load]" console lines. */
void GPU_shader_cache_stats(int *r_reused, int *r_compiled, double *r_compile_seconds, bool reset);

/* IES profile of the first IES Texture node in the lamp's node tree: atlas band, or -1 when none or unreadable. */
int GPU_lamp_ies_slot(GPULamp *lamp, float *r_strength);
void GPU_lamp_ies_exit(void);

#ifdef __cplusplus
}
#endif

#endif /*__GPU_MATERIAL_H__*/
