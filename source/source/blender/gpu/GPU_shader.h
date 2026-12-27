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

/** \file GPU_shader.h
 *  \ingroup gpu
 */

#ifndef __GPU_SHADER_H__
#define __GPU_SHADER_H__

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GPUShader GPUShader;
struct GPUTexture;

/* GPU Shader
 * - only for fragment shaders now
 * - must call texture bind before setting a texture as uniform! */

enum {
	GPU_SHADER_FLAGS_NONE = 0,
	GPU_SHADER_FLAGS_SPECIAL_OPENSUBDIV = (1 << 0),
	GPU_SHADER_FLAGS_NEW_SHADING        = (1 << 1),
	GPU_SHADER_FLAGS_SPECIAL_INSTANCING = (1 << 2),
	GPU_SHADER_FLAGS_FOLIAGE			= (1 << 3),
	GPU_SHADER_FLAGS_USER_CODE			= (1 << 4),
	GPU_SHADER_FLAGS_SPECIAL_SKINNING	= (1 << 5),
	/* Program binary may come from / go to the cooked file (only for programs never relinked later). */
	GPU_SHADER_FLAGS_BINARY_CACHE		= (1 << 6),
	/* Material geometry stage (Material.geomcode, Fur Shells, Outline). */
	GPU_SHADER_FLAGS_USER_GEOMETRY		= (1 << 7),
	/* World Sky Quality Low: lighter Atmospheric sky (#define SKY_LOW). */
	GPU_SHADER_FLAGS_SKY_LOW			= (1 << 8),
	/* World Sky Quality Very Low (#define SKY_LOW and SKY_VERY_LOW). */
	GPU_SHADER_FLAGS_SKY_VERY_LOW		= (1 << 9),
	/* Some lamp uses PCSS: the light loop of node_bsdf_principled() gets it (#define SHADOW_PCSS). */
	GPU_SHADER_FLAGS_SHADOW_PCSS		= (1 << 10),
	/* Some sun uses cascades: the light loop of node_bsdf_principled() samples them (#define SHADOW_CSM). */
	GPU_SHADER_FLAGS_SHADOW_CSM			= (1 << 11),
	/* World Star Quality Medium / Low: lighter Realistic stars (#define STARS_MEDIUM / STARS_LOW). */
	GPU_SHADER_FLAGS_STARS_MEDIUM		= (1 << 12),
	GPU_SHADER_FLAGS_STARS_LOW			= (1 << 13),
	/* Water material: Gerstner waves in the vertex shader (#define USE_WATER). */
	GPU_SHADER_FLAGS_WATER				= (1 << 20),
	/* Water material with the lighter surface (#define WATER_SIMPLE). */
	GPU_SHADER_FLAGS_WATER_SIMPLE		= (1 << 21),
	/* Some Empty has a probe_volume: env_probe_mirror reads the grid atlas per pixel (#define PROBE_VOLUME_GRID). */
	GPU_SHADER_FLAGS_PROBE_VOLUME		= (1 << 14),
	/* Fewer samplers where only 16 texture units exist (Web): no material casts colored shadows / no lamp
	 * has an IES profile, so the light loop does not declare them (#define NO_SHADOW_COLOR / NO_LAMP_IES). */
	GPU_SHADER_FLAGS_NO_SHADOW_COLOR	= (1 << 15),
	GPU_SHADER_FLAGS_NO_LAMP_IES		= (1 << 16),
};

/* Cooked program binaries: set by the game engine while a game runs, NULL otherwise.
 * find returns the binary of the key (valid until the hooks are cleared) or NULL. */
typedef const void *(*GPUShaderBinaryFind)(unsigned long long key, unsigned int *format, int *size);
typedef void (*GPUShaderBinaryAdd)(unsigned long long key, unsigned int format, const void *data, int size);
void GPU_shader_binary_cache_set(GPUShaderBinaryFind find, GPUShaderBinaryAdd add);
/* Hooks used when none are set (NULL find in GPU_shader_binary_cache_set restores them): the editor cache. */
void GPU_shader_binary_cache_default_set(GPUShaderBinaryFind find, GPUShaderBinaryAdd add);/* Hash of the GPU and driver (binaries of another one are useless), 0 when program binaries are unsupported. */
unsigned long long GPU_shader_binary_device_key(void);

/* Parallel compile (GL_ARB_parallel_shader_compile): between begin and end, material programs (BINARY_CACHE flag)
 * are only sent to the driver and kept pending, create returns NULL. The next create of the same sources takes
 * the pending program. begin returns false (nothing changes) when the driver lacks the extension. */
bool GPU_shader_prefetch_begin(void);
void GPU_shader_prefetch_end(void);
bool GPU_shader_prefetching(void);
/* Programs sent and not taken yet. */
int GPU_shader_prefetch_pending_count(void);
/* Deletes the pending programs nobody took. */
void GPU_shader_prefetch_clear(void);

/* Raw compiler log of the last failed vertex/fragment/geometry compile or link (shader_print_errors
 * in gpu_shader.c), kept until the next compile attempt. Used by GPU_generate_pass's caller to find
 * which GLSL Script node (source string number from "#line 1 <id>") caused the failure. Empty string
 * when nothing failed yet. Never NULL. */
const char *GPU_shader_get_last_error(void);
void GPU_shader_clear_last_error(void);

GPUShader *GPU_shader_create(
        const char *vertexcode,
        const char *fragcode,
        const char *geocode,
        const char *libcode,
        const char *defines,
        int input, int output, int number);
/* Material tessellation. Off until GPU_tessellation_set_materials (standalone player only: the other
 * draw paths send triangles). Set_next: stages added to the next GPU_shader_create_ex*. While such a
 * shader is bound, meshes have to be drawn as GL_PATCHES. Runtime false keeps the surface flat. */
void GPU_tessellation_set_materials(bool enable);
bool GPU_tessellation_materials(void);
void GPU_tessellation_set_next(const char *tesc, const char *tese);
bool GPU_tessellation_patches_bound(void);
void GPU_tessellation_set_runtime(bool enable);
/* Tessellated material shaders bound while true write variance shadow moments. */
void GPU_tessellation_set_variance_pass(bool enable);
bool GPU_tessellation_variance_pass(void);
/* Depth pre-pass: material shaders bound while enabled return before shading (uniform unfdepthonly). */
void GPU_depth_prepass_set(bool enable);
bool GPU_shader_has_tessellation(const GPUShader *shader);

/* Tessellation prototype (NULL if !GPU_tessellation_supported(), always NULL on Web). */
GPUShader *GPU_shader_create_tess(
        const char *vertexcode,
        const char *tesc,
        const char *tese,
        const char *fragcode,
        const char *libcode,
        const char *defines);
void GPU_tess_proto_draw(const float mvp[16], const float origin[3], float size, float time, float level);
GPUShader *GPU_shader_create_ex(
        const char *vertexcode,
        const char *fragcode,
        const char *geocode,
        const char *libcode,
        const char *defines,
        int input, int output, int number,
        const int flags);
/* `name` identifies the owner in diagnostics only. It is not retained by the shader. */
GPUShader *GPU_shader_create_ex_named(
        const char *vertexcode,
        const char *fragcode,
        const char *geocode,
        const char *libcode,
        const char *defines,
        int input, int output, int number,
        const int flags,
        const char *name);
/* Info log of the last failed GPU_shader_create_ex_named(), empty if it succeeded. */
const char *GPU_shader_last_error_log(void);
char *GPU_shader_validate(GPUShader *shader);
void GPU_shader_free(GPUShader *shader);

void GPU_shader_bind(GPUShader *shader);
void GPU_shader_unbind(void);

int GPU_shader_program(GPUShader *shader);

typedef struct GPUUniformInfo
{
	unsigned int size;
	unsigned int type;
	char name[255];
} GPUUniformInfo;

int GPU_shader_get_uniform_infos(GPUShader *shader, GPUUniformInfo **infos);

void *GPU_shader_get_interface(GPUShader *shader);
void GPU_shader_set_interface(GPUShader *shader, void *data);  /* "interface" is a macro in Windows.h */
int GPU_shader_get_uniform(GPUShader *shader, const char *name);
void GPU_shader_uniform_vector(GPUShader *shader, int location, int length,
	int arraysize, const float *value);
void GPU_shader_uniform_vector_int(GPUShader *shader, int location, int length,
	int arraysize, const int *value);

void GPU_shader_uniform_texture(GPUShader *shader, int location, struct GPUTexture *tex);
void GPU_shader_uniform_int(GPUShader *shader, int location, int value);
void GPU_shader_uniform_float(GPUShader *shader, int location, float value);
bool GPU_shader_uniform_vector_cached(GPUShader *shader, int location, int length, const float *value);
bool GPU_shader_uniform_int_cached(GPUShader *shader, int location, int value);
bool GPU_shader_uniform_cache_tag(GPUShader *shader, int location, float tag);
void GPU_shader_geometry_stage_primitive_io(GPUShader *shader, int input, int output, int number);

int GPU_shader_get_attribute(GPUShader *shader, const char *name);
void GPU_shader_bind_attribute(GPUShader *shader, int location, const char *name);

void GPU_shader_bind_instancing_attrib(GPUShader *shader, void *matrixoffset, void *positionoffset);

/* Builtin/Non-generated shaders */
typedef enum GPUBuiltinShader {
	GPU_SHADER_VSM_STORE            = 0,
	GPU_SHADER_VSM_STORE_INSTANCING = 1,
	GPU_SHADER_SEP_GAUSSIAN_BLUR    = 2,
	GPU_SHADER_SMOKE                = 3,
	GPU_SHADER_SMOKE_FIRE           = 4,
	GPU_SHADER_SMOKE_COBA           = 5,
	GPU_SHADER_BLACK                = 6,
	GPU_SHADER_BLACK_INSTANCING     = 7,
	GPU_SHADER_DRAW_FRAME_BUFFER	= 8,
	GPU_SHADER_STEREO_STIPPLE       = 9,
	GPU_SHADER_STEREO_ANAGLYPH      = 10,
	GPU_SHADER_FRUSTUM_LINE         = 11,
	GPU_SHADER_FRUSTUM_SOLID        = 12,
	GPU_SHADER_FLAT_COLOR           = 13,
	GPU_SHADER_2D_BOX               = 14,
	/* Camera-facing radial glow billboard used as a distant-light impostor when a lamp is
	 * culled out by KX_LightObject's distance culling (RAS_DebugDraw::DrawLightGlow /
	 * RAS_OpenGLDebugDraw). Instanced quad expanded in the vertex shader using camera
	 * right/up vectors, radial falloff computed in the fragment shader. */
	GPU_SHADER_LIGHT_GLOW           = 15,
	/* Frame buffer draw with per-eye barrel distortion for side by side VR (Cardboard lenses). */
	GPU_SHADER_VR_LENS              = 16,
	/* Shadow casters with GPU skinning: bone attributes at the fixed locations below, which the
	 * mesh VAO also fills (BL_BlenderShader::GetAttribs), so the shadow follows the pose. */
	GPU_SHADER_BLACK_SKINNING       = 17,
	GPU_SHADER_VSM_STORE_SKINNING   = 18,
	/* Frame buffer draw with FSR 1 EASU upscale, for the dynamic resolution present. */
	GPU_SHADER_FSR_EASU             = 19,
	/* FSR 1 RCAS sharpening, second pass after EASU. */
	GPU_SHADER_FSR_RCAS             = 20,
} GPUBuiltinShader;

#define GPU_SKINNING_OVERRIDE_BONE_INDEX_LOC 14
#define GPU_SKINNING_OVERRIDE_BONE_WEIGHT_LOC 15

GPUShader *GPU_shader_get_builtin_shader(GPUBuiltinShader shader);
GPUShader *GPU_shader_get_builtin_fx_shader(int effects, bool persp);

void GPU_shader_free_builtin_shaders(void);

/* Vertex attributes for shaders */

#define GPU_MAX_ATTRIB 32

typedef struct GPUVertexAttribs {
	struct {
		int type;
		int glindex;
		int glinfoindoex;
		int gltexco;
		int attribid;
		char name[64];	/* MAX_CUSTOMDATA_LAYER_NAME */
	} layer[GPU_MAX_ATTRIB];

	int totlayer;
	/* Wireframe node in the viewport: GL location + 1 of the per-loop triangle corner attribute
	 * (attbary), 0 when unused. The Game unshares vertices and uses gl_VertexID instead. */
	int barycentric;
	int tessdir;  /* attribute location + 1 of atttessdir */
} GPUVertexAttribs;

/* Per-frame counters read and cleared by the game engine profiler (KX_EngineProfiler). */
enum {
	GPU_PROFILE_SHADERS = 0,
	GPU_PROFILE_TEXTURES,
	GPU_PROFILE_IMAGE_UPLOADS,
	GPU_PROFILE_TOT
};
extern int GPU_profile_counters[GPU_PROFILE_TOT];
/* RANGE_SHADER_LOG on: shaders bound for the first time since the profiler last cleared it. */
extern char GPU_profile_first_binds[1024];
/* RANGE_SHADER_LOG on: profiler frame number written with each line, and a line per GPU texture created. */
extern long GPU_profile_frame;
void GPU_profile_log_texture(int w, int h, bool depth, int samples);
/* RANGE_SHADER_LOG on: true when the log is open, and a line per image uploaded (name, size, mipmaps, duration). */
bool GPU_profile_log_enabled(void);
void GPU_profile_log_image(const char *name, int w, int h, bool mipmap, double ms);
/* Game Trace (CM_Trace.h, module "usage"): when set, called for every image upload, log or not. */
extern void (*GPU_profile_image_hook)(const char *name, int w, int h, bool mipmap, double ms);
/* Crash report: last material bound and the GPU in use, written in <game>.crash.txt. */
extern const char *GPU_crash_material;
extern char GPU_crash_device[256];
/* RANGE_SHADER_LOG on: a free line (e.g. layer switch timings in the editor). */
void GPU_profile_log_line(const char *text);
/* RANGE_SHADER_LOG on: seconds spent building mesh GPU buffers (gpu_buffers.c), creating shaders and
 * uploading images; they only grow, readers take differences. */
extern double GPU_profile_buffer_seconds;
extern double GPU_profile_shader_seconds;
extern double GPU_profile_image_seconds;
/* Same, for GPU_begin_object_materials and GPU_object_material_bind (gpu_draw.c). */
extern double GPU_profile_begin_seconds;
extern double GPU_profile_bind_seconds;
/* Parts of the GLSL bind: 0 material (lamps update + GPU_material_bind), 1 object uniforms, 2 scene lamps,
 * 3 probe volume, 4 unbind (GPU_end_object_materials), 5 pass images lookup, 6 pass texture binds,
 * 7 pass uniforms, 8 glUseProgram of the pass. */
extern double GPU_profile_bind_part_seconds[9];
/* GLSL mesh draw of the 3D View (cdDM_drawMappedFacesGLSL), material binds left out: 0 buffer setup and attribute
 * query, 1 attribute layout and draw calls, 2 unbind, 3 whole call, 4 of 0: GPU_*_setup, 5 of 0: attribute query,
 * 6 attribute buffer refills (count), 7 bytes refilled. */
extern double GPU_profile_mesh_part_seconds[8];

#ifdef __cplusplus
}
#endif

#endif  /* __GPU_SHADER_H__ */
