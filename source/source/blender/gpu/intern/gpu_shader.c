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

#include <string.h>

#include "MEM_guardedalloc.h"

#include "BLI_utildefines.h"
#include "BLI_math_base.h"
#include "BLI_math_vector.h"
#include "BLI_path_util.h"
#include "BLI_string.h"
#include "PIL_time.h"

#include "BKE_appdir.h"
#include "BKE_global.h"

#include "GPU_compositing.h"
#include "GPU_debug.h"
#include "GPU_extensions.h"
#include "GPU_glew.h"
#include "GPU_shader.h"
#include "GPU_render_profile.h"
#include "GPU_texture.h"
#include "GPU_material.h"
#include "gpu_codegen.h"

#if defined(__EMSCRIPTEN__) && defined(WITH_GL_PROFILE_CORE)
#  include <emscripten.h>

extern GLint emscripten_glGetUniformLocation(GLuint program, const GLchar *name);
extern GLint emscripten_glGetAttribLocation(GLuint program, const GLchar *name);

EM_JS(void, gpu_shader_source_webgl,
      (GLuint shader, GLsizei count, const GLchar *const *strings, const GLint *lengths),
      {
        var source = "";
        for (var i = 0; i < count; ++i) {
          var length = lengths ? HEAP32[(lengths >> 2) + i] : undefined;
          source += UTF8ToString(HEAPU32[(strings >> 2) + i], length);
        }
        WebGL2RenderingContext.prototype.shaderSource.call(GLctx, GL.shaders[shader], source);
      });

/* The launcher installs Module.onDiagnostic only while collecting a pre-flight report.
 * Keep this bridge best-effort: an application callback must never change shader failure
 * handling or hide the normal stderr diagnostic. */
EM_JS(void, gpu_shader_web_diagnostic,
      (const char *operation, const char *stage, const char *origin, const char *log),
      {
        if (typeof Module === 'undefined' || typeof Module.onDiagnostic !== 'function') return;
        try {
          Module.onDiagnostic({version: 1, category: 'shader', severity: 'error',
                               operation: UTF8ToString(operation), stage: UTF8ToString(stage),
                               origin: UTF8ToString(origin), log: UTF8ToString(log)});
        } catch (e) {}
      });
#endif

/* TODO(sergey): Find better default values for this constants. */
#define MAX_DEFINE_LENGTH 1024
#define MAX_EXT_DEFINE_LENGTH 1024

/* Non-generated shaders */
extern char datatoc_gpu_shader_2d_box_vert_glsl[];
extern char datatoc_gpu_shader_black_frag_glsl[];
extern char datatoc_gpu_shader_black_vert_glsl[];
extern char datatoc_gpu_shader_tess_proto_tesc_glsl[];
extern char datatoc_gpu_shader_tess_proto_tese_glsl[];
extern char datatoc_gpu_shader_fire_frag_glsl[];
extern char datatoc_gpu_shader_flat_color_frag_glsl[];
extern char datatoc_gpu_shader_flat_color_vert_glsl[];
extern char datatoc_gpu_shader_frame_buffer_frag_glsl[];
extern char datatoc_gpu_shader_frame_buffer_vert_glsl[];
extern char datatoc_gpu_shader_frustum_line_vert_glsl[];
extern char datatoc_gpu_shader_frustum_solid_vert_glsl[];
extern char datatoc_gpu_shader_frustum_solid_frag_glsl[];
extern char datatoc_gpu_shader_smoke_vert_glsl[];
extern char datatoc_gpu_shader_smoke_frag_glsl[];
extern char datatoc_gpu_shader_vsm_store_vert_glsl[];
extern char datatoc_gpu_shader_vsm_store_frag_glsl[];
extern char datatoc_gpu_shader_sep_gaussian_blur_vert_glsl[];
extern char datatoc_gpu_shader_sep_gaussian_blur_frag_glsl[];
extern char datatoc_gpu_shader_fx_vert_glsl[];
extern char datatoc_gpu_shader_fx_ssao_frag_glsl[];
extern char datatoc_gpu_shader_fx_bloom_frag_glsl[];
extern char datatoc_gpu_shader_fx_tonemap_frag_glsl[];
extern char datatoc_gpu_shader_color_grade_lib_glsl[];
extern char datatoc_gpu_shader_fx_light_scatter_frag_glsl[];
extern char datatoc_gpu_shader_fx_ssr_frag_glsl[];
extern char datatoc_gpu_shader_fx_fxaa_frag_glsl[];
extern char datatoc_gpu_shader_fx_lensflare_frag_glsl[];
extern char datatoc_gpu_shader_fx_rain_frag_glsl[];
extern char datatoc_gpu_shader_fx_clouds_frag_glsl[];
extern char datatoc_gpu_shader_fx_vfog_frag_glsl[];
extern char datatoc_gpu_shader_vfog_lib_glsl[];
extern char datatoc_gpu_shader_fx_volumetric_light_frag_glsl[];
extern char datatoc_gpu_shader_volumetric_light_lib_glsl[];
extern char datatoc_gpu_shader_fx_underwater_frag_glsl[];
extern char datatoc_gpu_shader_fx_camera_lens_frag_glsl[];
extern char datatoc_gpu_shader_camera_lens_lib_glsl[];
extern char datatoc_gpu_shader_fx_dof_frag_glsl[];
extern char datatoc_gpu_shader_fx_dof_vert_glsl[];
extern char datatoc_gpu_shader_fx_dof_hq_frag_glsl[];
extern char datatoc_gpu_shader_fx_dof_hq_vert_glsl[];
extern char datatoc_gpu_shader_fx_dof_hq_geo_glsl[];
extern char datatoc_gpu_shader_fx_depth_resolve_glsl[];
extern char datatoc_gpu_shader_fx_lib_glsl[];
extern char datatoc_gpu_shader_lib_glsl[];
extern char datatoc_gpu_shader_light_glow_vert_glsl[];
extern char datatoc_gpu_shader_light_glow_frag_glsl[];

static struct GPUShadersGlobal {
	struct {
		GPUShader *vsm_store;
		GPUShader *vsm_store_instancing;
		GPUShader *sep_gaussian_blur;
		GPUShader *smoke;
		GPUShader *smoke_fire;
		GPUShader *smoke_coba;
		GPUShader *black;
		GPUShader *black_instancing;
		GPUShader *black_skinning;
		GPUShader *vsm_store_skinning;
		GPUShader *draw_frame_buffer;
		GPUShader *vr_lens;
		GPUShader *fsr_easu;
		GPUShader *fsr_rcas;
		GPUShader *stereo_stipple;
		GPUShader *stereo_anaglyph;
		GPUShader *frustum_line;
		GPUShader *frustum_solid;
		GPUShader *flat_color;
		GPUShader *box2d;
		GPUShader *light_glow;
		/* cache for shader fx. Those can exist in combinations so store them here */
		GPUShader *fx_shaders[MAX_FX_SHADERS * 2];
	} shaders;
} GG = {{NULL}};

/* GPUShader */

struct GPUShader {
	GLuint program;  /* handle for full program (links shader stages below) */

	GLuint vertex;   /* handle for vertex shader */
	GLuint geometry; /* handle for geometry shader */
	GLuint fragment; /* handle for fragment shader */

	int totattrib;   /* total number of attributes */
	int uniforms;    /* required uniforms */

	void *uniform_interface; /* cached uniform interface for shader. Data depends on shader */

	/* Last value sent per uniform location, for GPU_shader_uniform_*_cached(). Entry layout:
	 * [0] = length tag (0 unset, -1 int), [1..16] = value. Grown on demand. */
	float (*uniform_cache)[17];
	int uniform_cache_len;

	/* Profiler: name for the first-bind list, and if it was bound already. */
	char profile_name[40];
	bool bound_once;

	bool tessellation;

	/* Location of "unfdepthonly", queried at the first bind. */
	bool depthonly_queried;
	GLint depthonly_location;
};

static bool g_tess_materials = false;
static bool g_tess_runtime = true;
static bool g_tess_bound = false;
static bool g_tess_variance = false;
static bool g_depth_prepass = false;
static const char *g_tess_next_control = NULL;
static const char *g_tess_next_eval = NULL;

void GPU_tessellation_set_materials(bool enable) { g_tess_materials = enable; }
bool GPU_tessellation_materials(void) { return g_tess_materials && GPU_tessellation_supported(); }
void GPU_tessellation_set_runtime(bool enable) { g_tess_runtime = enable; }
bool GPU_tessellation_patches_bound(void) { return g_tess_bound; }
void GPU_tessellation_set_variance_pass(bool enable) { g_tess_variance = enable; }
bool GPU_tessellation_variance_pass(void) { return g_tess_variance; }
void GPU_depth_prepass_set(bool enable) { g_depth_prepass = enable; }
bool GPU_shader_has_tessellation(const GPUShader *shader) { return shader && shader->tessellation; }

void GPU_tessellation_set_next(const char *tesc, const char *tese)
{
	g_tess_next_control = tesc;
	g_tess_next_eval = tese;
}

/* Last compile/link log, for the editor to pin a failure to the GLSL Script node that caused it
 * (see GPU_shader_get_last_error and "#line 1 <id>" in gpu_codegen.c codegen_print_scripts). Single
 * buffer: shader compilation happens on the main thread, one at a time. */
static char g_gpu_shader_last_error[4096] = "";

const char *GPU_shader_get_last_error(void)
{
	return g_gpu_shader_last_error;
}

void GPU_shader_clear_last_error(void)
{
	g_gpu_shader_last_error[0] = '\0';
}

/* Info log of the last failed GPU_shader_create_ex_named() call, so callers (2D filters) can
 * show the error to the user instead of only on stderr. Emptied at the start of each create. */
static char g_shader_last_error[4096];

static void shader_store_error(const char *log)
{
	const size_t used = strlen(g_shader_last_error);
	if (strstr(g_shader_last_error, log)) {
		return; /* Link errors are printed once per attached stage. */
	}
	BLI_strncpy(g_shader_last_error + used, log, sizeof(g_shader_last_error) - used);
}

const char *GPU_shader_last_error_log(void)
{
	return g_shader_last_error;
}

static void shader_print_errors(const char *task, const char *log, const char **code, int totcode)
{
	shader_store_error(log);

	int i;
	int line = 1;

	BLI_strncpy(g_gpu_shader_last_error, log ? log : "", sizeof(g_gpu_shader_last_error));

	fprintf(stderr, "GPUShader: %s error:\n", task);

	for (i = 0; i < totcode; i++) {
		const char *c, *pos, *end = code[i] + strlen(code[i]);

		if (G.debug & G_DEBUG) {
			fprintf(stderr, "===== shader string %d ====\n", i + 1);

			c = code[i];
			while ((c < end) && (pos = strchr(c, '\n'))) {
				fprintf(stderr, "%2d  ", line);
				fwrite(c, (pos + 1) - c, 1, stderr);
				c = pos + 1;
				line++;
			}

			fprintf(stderr, "%s", c);
		}
	}

	fprintf(stderr, "%s\n", log);
}

static const char *gpu_shader_version(void)
{
#ifdef WITH_GL_PROFILE_CORE
	#ifdef __EMSCRIPTEN__
	return "#version 300 es\n"
	       "precision highp float;\n"
	       "precision highp int;\n"
	       /* GLSL ES nao tem precisao padrao para sampler2DShadow (vfog, sombras). */
	       "precision highp sampler2DShadow;\n"
	       "precision highp sampler3D;\n";
	#else
	return "#version 330 core\n";
	#endif
#endif

	if (GLEW_ARB_compatibility) {
		/* This glew-es fork's headers stop declaring GL_VERSION_x_y
		 * (and therefore GLEW_VERSION_x_y) constants above 4.2, so guard
		 * the higher checks out instead of referencing undeclared identifiers. */
#ifdef GL_VERSION_4_5
		if (GLEW_VERSION_4_5) {
			return "#version 450 compatibility\n";
		}
		else
#endif
#ifdef GL_VERSION_4_4
		if (GLEW_VERSION_4_4) {
			return "#version 440 compatibility\n";
		}
		else
#endif
#ifdef GL_VERSION_4_3
		if (GLEW_VERSION_4_3) {
			return "#version 430 compatibility\n";
		}
		else
#endif
		if (GLEW_VERSION_4_2) {
			return "#version 420 compatibility\n";
		}
		else if (GLEW_VERSION_4_1) {
			return "#version 410 compatibility\n";
		}
		else if (GLEW_VERSION_4_0) {
			return "#version 400 compatibility\n";
		}
		else if (GLEW_VERSION_3_3) {
			return "#version 330 compatibility\n";
		}
	}
	if (GLEW_VERSION_3_2) {
		if (GLEW_ARB_compatibility) {
			return "#version 150 compatibility\n";
			/* highest version that is widely supported
			 * gives us native geometry shaders!
			 * use compatibility profile so we can continue using builtin shader input/output names
			 */
		}
		else {
			return "#version 130\n";
			/* latest version that is compatible with existing shaders */
		}
	}
	else if (GLEW_VERSION_3_1) {
		if (GLEW_ARB_compatibility) {
			return "#version 140\n";
			/* also need the ARB_compatibility extension, handled below */
		}
		else {
			return "#version 130\n";
			/* latest version that is compatible with existing shaders */
		}
	}
	else if (GLEW_VERSION_3_0) {
		return "#version 130\n";
		/* GLSL 1.3 has modern syntax/keywords/datatypes so use if available
		 * older features are deprecated but still available without compatibility extension or profile
		 */
	}
	else {
		return "#version 120\n";
		/* minimum supported */
	}
}

static void gpu_shader_source(GLuint shader, GLsizei count, const GLchar *const *source)
{
#if defined(__EMSCRIPTEN__) && defined(WITH_GL_PROFILE_CORE)
	/* LEGACY_GL_EMULATION is still needed by non-core helper code, but its
	 * glShaderSource wrapper prepends compatibility declarations ahead of the
	 * mandatory GLSL ES #version line. */
	gpu_shader_source_webgl(shader, count, source, NULL);
#else
	glShaderSource(shader, count, source, NULL);
#endif
}


static void gpu_shader_standard_extensions(char defines[MAX_EXT_DEFINE_LENGTH], bool use_geometry_shader)
{
	/* enable extensions for features that are not part of our base GLSL version
	 * don't use an extension for something already available!
	 */

	if (GLEW_ARB_texture_query_lod) {
		/* a #version 400 feature, but we use #version 150 maximum so use extension */
		strcat(defines, "#extension GL_ARB_texture_query_lod: enable\n");
	}

	if (use_geometry_shader && GPU_geometry_shader_support_via_extension()) {
		strcat(defines, "#extension GL_EXT_geometry_shader4: enable\n");
	}

	if (GLEW_VERSION_3_1 && !GLEW_VERSION_3_2 && GLEW_ARB_compatibility) {
		strcat(defines, "#extension GL_ARB_compatibility: enable\n");
	}

	if (!GLEW_VERSION_3_1) {
		if (GLEW_ARB_draw_instanced) {
			strcat(defines, "#extension GL_ARB_draw_instanced: enable\n");
		}

		if (!GLEW_VERSION_3_0 && GLEW_EXT_gpu_shader4) {
			strcat(defines, "#extension GL_EXT_gpu_shader4: enable\n");
			/* TODO: maybe require this? shaders become so much nicer */
		}
	}
}

static void gpu_shader_standard_defines(char defines[MAX_DEFINE_LENGTH],
                                        bool use_opensubdiv,
										bool use_instancing,
										bool use_skinning,
										bool use_foliage,
                                        bool use_new_shading,
                                        bool use_user_code)
{
#ifdef WITH_GL_PROFILE_CORE
	strcat(defines, "#define USE_CORE_PROFILE\n");
#endif

	/* some useful defines to detect GPU type */
	if (GPU_type_matches(GPU_DEVICE_ATI, GPU_OS_ANY, GPU_DRIVER_ANY)) {
		strcat(defines, "#define GPU_ATI\n");
		if (GLEW_VERSION_3_0) {
			/* TODO(merwin): revisit this version check; GLEW_VERSION_3_0 means GL 3.0 or newer */
			strcat(defines, "#define CLIP_WORKAROUND\n");
		}
	}
	else if (GPU_type_matches(GPU_DEVICE_NVIDIA, GPU_OS_ANY, GPU_DRIVER_ANY))
		strcat(defines, "#define GPU_NVIDIA\n");
	else if (GPU_type_matches(GPU_DEVICE_INTEL, GPU_OS_ANY, GPU_DRIVER_ANY))
		strcat(defines, "#define GPU_INTEL\n");

	if (GPU_bicubic_bump_support())
		strcat(defines, "#define BUMP_BICUBIC\n");

	if (GLEW_VERSION_3_0) {
		strcat(defines, "#define BIT_OPERATIONS\n");
	}

#ifdef WITH_OPENSUBDIV
	/* TODO(sergey): Check whether we actually compiling shader for
	 * the OpenSubdiv mesh.
	 */
	if (use_opensubdiv) {
		strcat(defines, "#define USE_OPENSUBDIV\n");

		/* TODO(sergey): not strictly speaking a define, but this is
		 * a global typedef which we don't have better place to define
		 * in yet.
		 */
		strcat(defines, "struct VertexData {\n"
		                "  vec4 position;\n"
		                "  vec3 normal;\n"
		                "  vec2 uv;"
		                "};\n");
	}
#else
	UNUSED_VARS(use_opensubdiv);
#endif

	if (use_instancing) {
		strcat(defines, "#define USE_INSTANCING\n");
	}

	if (use_skinning) {
		strcat(defines, "#define USE_SKINNING\n");
		BLI_snprintf(defines + strlen(defines), MAX_DEFINE_LENGTH - strlen(defines), "#define MAX_BONES %d\n", max_ii(GPU_max_skinning_bones(), 1));
	}

	if (use_foliage) {
		strcat(defines, "#define USE_FOLIAGE\n");
	}

	if (use_new_shading) {
		strcat(defines, "#define USE_NEW_SHADING\n");
	}

	if (use_user_code) {
		strcat(defines, "#define USE_USER_CODE\n");
	}

	return;
}

GPUShader *GPU_shader_create(const char *vertexcode,
                             const char *fragcode,
                             const char *geocode,
                             const char *libcode,
                             const char *defines,
                             int input,
                             int output,
                             int number)
{
	return GPU_shader_create_ex(vertexcode,
	                            fragcode,
	                            geocode,
	                            libcode,
	                            defines,
	                            input,
	                            output,
	                            number,
	                            GPU_SHADER_FLAGS_NONE);
}

#define DEBUG_SHADER_NONE ""
#define DEBUG_SHADER_VERTEX "vert"
#define DEBUG_SHADER_FRAGMENT "frag"
#define DEBUG_SHADER_GEOMETRY "geom"

/**
 * Dump GLSL shaders to disk
 *
 * This is used for profiling shader performance externally and debug if shader code is correct.
 * If called with no code, it simply bumps the shader index, so different shaders for the same
 * program share the same index.
 */
static void gpu_dump_shaders(const char **code, const int num_shaders, const char *extension)
{
	if ((G.debug & G_DEBUG_GPU_SHADERS) == 0) {
		return;
	}

	/* We use the same shader index for shaders in the same program.
	 * So we call this function once before calling for the individual shaders. */
	static int shader_index = 0;
	if (code == NULL) {
		shader_index++;
		BLI_assert(STREQ(DEBUG_SHADER_NONE, extension));
		return;
	}

	/* Determine the full path of the new shader. */
	char shader_path[FILE_MAX];

	char file_name[512] = {'\0'};
	sprintf(file_name, "%04d.%s", shader_index, extension);

	BLI_join_dirfile(shader_path, sizeof(shader_path), BKE_tempdir_session(), file_name);

	/* Write shader to disk. */
	FILE *f = fopen(shader_path, "w");
	if (f == NULL) {
		printf("Error writing to file: %s\n", shader_path);
	}
	for (int j = 0; j < num_shaders; j++) {
		fprintf(f, "%s", code[j]);
	}
	fclose(f);
	printf("Shader file written to disk: %s\n", shader_path);
}

static GPUShaderBinaryFind binary_find = NULL;
/* Set when the last create loaded a cached binary (shader log only). */
static bool binary_loaded = false;
static GPUShaderBinaryAdd binary_add = NULL;
/* Editor cache (gpu_shader_editor_cache.c), used whenever the game hooks are cleared. */
static GPUShaderBinaryFind binary_find_default = NULL;
static GPUShaderBinaryAdd binary_add_default = NULL;

void GPU_shader_binary_cache_set(GPUShaderBinaryFind find, GPUShaderBinaryAdd add)
{
	binary_find = find ? find : binary_find_default;
	binary_add = find ? add : binary_add_default;
}

void GPU_shader_binary_cache_default_set(GPUShaderBinaryFind find, GPUShaderBinaryAdd add)
{
	const bool in_use = binary_find == binary_find_default;
	binary_find_default = find;
	binary_add_default = add;
	if (in_use) {
		binary_find = find;
		binary_add = add;
	}
}

static void binary_hash_str(unsigned long long *h, const char *str)
{
	/* FNV-1a, 64 bit; the terminator separates consecutive strings. */
	if (!str) {
		str = "";
	}
	do {
		*h = (*h ^ (unsigned char)*str) * 1099511628211ULL;
	} while (*str++);
}

/* Key of a program: every source piece and the driver (a new driver can't load old binaries). */
static unsigned long long binary_key(const char *pieces[], int num_pieces, int flags)
{
	unsigned long long h = 14695981039346656037ULL;
	char flagstr[16];
	BLI_snprintf(flagstr, sizeof(flagstr), "%d", flags & ~GPU_SHADER_FLAGS_BINARY_CACHE);
	binary_hash_str(&h, flagstr);
	binary_hash_str(&h, (const char *)glGetString(GL_VENDOR));
	binary_hash_str(&h, (const char *)glGetString(GL_RENDERER));
	binary_hash_str(&h, (const char *)glGetString(GL_VERSION));
	for (int i = 0; i < num_pieces; i++) {
		binary_hash_str(&h, pieces[i]);
	}
	return h ? h : 1;
}

unsigned long long GPU_shader_binary_device_key(void)
{
	GLint num_formats = 0;
	if (!GLEW_ARB_get_program_binary) {
		return 0;
	}
	glGetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS, &num_formats);
	if (num_formats <= 0) {
		return 0;
	}
	unsigned long long h = 14695981039346656037ULL;
	binary_hash_str(&h, (const char *)glGetString(GL_VENDOR));
	binary_hash_str(&h, (const char *)glGetString(GL_RENDERER));
	binary_hash_str(&h, (const char *)glGetString(GL_VERSION));
	return h ? h : 1;
}

/* Programs sent to the driver by a prefetch pass, compiling on its threads until a create takes them. */
typedef struct PendingProgram {
	unsigned long long key;
	GLuint program, vertex, fragment;
} PendingProgram;

static PendingProgram *pending_programs = NULL;
static int pending_len = 0, pending_cap = 0;
static bool prefetching = false;

bool GPU_shader_prefetch_begin(void)
{
#ifdef __EMSCRIPTEN__
	return false;
#else
	static int support = -1;
	if (support == -1) {
		support = GLEW_ARB_parallel_shader_compile ? 1 : 0;
		if (support) {
			/* Let the driver pick the number of compiler threads. */
			glMaxShaderCompilerThreadsARB(0xFFFFFFFF);
		}
	}
	prefetching = (support == 1);
	return prefetching;
#endif
}

void GPU_shader_prefetch_end(void)
{
	prefetching = false;
}

bool GPU_shader_prefetching(void)
{
	return prefetching;
}

static int pending_find(unsigned long long key)
{
	for (int i = 0; i < pending_len; i++) {
		if (pending_programs[i].key == key) {
			return i;
		}
	}
	return -1;
}

static void pending_delete(int i)
{
	PendingProgram *item = &pending_programs[i];
	if (item->vertex) glDeleteShader(item->vertex);
	if (item->fragment) glDeleteShader(item->fragment);
	if (item->program) glDeleteProgram(item->program);
	/* Keeps the order, the oldest first. */
	memmove(item, item + 1, sizeof(PendingProgram) * (pending_len - i - 1));
	pending_len--;
}

int GPU_shader_prefetch_pending_count(void)
{
	return pending_len;
}

void GPU_shader_prefetch_clear(void)
{
	while (pending_len > 0) {
		pending_delete(pending_len - 1);
	}
	MEM_SAFE_FREE(pending_programs);
	pending_cap = 0;
}

static void pending_add(unsigned long long key, GPUShader *shader)
{
	if (pending_len == pending_cap) {
		pending_cap = pending_cap ? pending_cap * 2 : 64;
		pending_programs = pending_programs ?
		                   MEM_reallocN(pending_programs, sizeof(PendingProgram) * pending_cap) :
		                   MEM_mallocN(sizeof(PendingProgram) * pending_cap, "PendingProgram");
	}
	PendingProgram *item = &pending_programs[pending_len++];
	item->key = key;
	item->program = shader->program;
	item->vertex = shader->vertex;
	item->fragment = shader->fragment;
	shader->program = shader->vertex = shader->fragment = 0;
}

#ifndef __EMSCRIPTEN__
static GLuint gpu_tess_compile_stage(GLenum type, const char *version, const char *defines, const char *code)
{
	GLchar log[5000];
	GLsizei length = 0;
	GLint status = 0;
	GLuint stage = glCreateShader(type);
	if (!stage) {
		return 0;
	}
	const char *src[3] = {version, defines ? defines : "", code};
	glShaderSource(stage, 3, src, NULL);
	glCompileShader(stage);
	glGetShaderiv(stage, GL_COMPILE_STATUS, &status);
	if (!status) {
		glGetShaderInfoLog(stage, sizeof(log), &length, log);
		shader_print_errors("compile", log, src, 3);
		glDeleteShader(stage);
		return 0;
	}
	return stage;
}
#endif

static GPUShader *gpu_shader_create_ex_impl_raw(const char *vertexcode,
                                            const char *fragcode,
                                            const char *geocode,
                                            const char *libcode,
                                            const char *defines,
                                            int input,
                                            int output,
                                            int number,
                                            const int flags,
                                            const char *diagnostic_name)
{
#ifdef WITH_OPENSUBDIV
	/* TODO(sergey): used to add #version 150 to the geometry shader.
	 * Could safely be renamed to "use_geometry_code" since it's very
	 * likely any of geometry code will want to use GLSL 1.5.
	 */
	bool use_opensubdiv = (flags & GPU_SHADER_FLAGS_SPECIAL_OPENSUBDIV) != 0;
#else
	UNUSED_VARS(flags);
	bool use_opensubdiv = false;
#endif
	bool use_instancing = (flags & GPU_SHADER_FLAGS_SPECIAL_INSTANCING) != 0;
	bool use_skinning = (flags & GPU_SHADER_FLAGS_SPECIAL_SKINNING) != 0;
	GLint status;
	GLchar log[5000];
	GLsizei length = 0;
	GPUShader *shader;
	char standard_defines[MAX_DEFINE_LENGTH] = "";
	char standard_extensions[MAX_EXT_DEFINE_LENGTH] = "";

	if (geocode && !GPU_geometry_shader_support())
		return NULL;

	shader = MEM_callocN(sizeof(GPUShader), "GPUShader");
	gpu_dump_shaders(NULL, 0, DEBUG_SHADER_NONE);

	if (vertexcode)
		shader->vertex = glCreateShader(GL_VERTEX_SHADER);
	if (fragcode)
		shader->fragment = glCreateShader(GL_FRAGMENT_SHADER);
	if (geocode)
		shader->geometry = glCreateShader(GL_GEOMETRY_SHADER_EXT);

	shader->program = glCreateProgram();

	if (!shader->program ||
	    (vertexcode && !shader->vertex) ||
	    (fragcode && !shader->fragment) ||
	    (geocode && !shader->geometry))
	{
		fprintf(stderr, "GPUShader, object creation failed.\n");
		GPU_shader_free(shader);
		return NULL;
	}

	gpu_shader_standard_defines(standard_defines,
	                            use_opensubdiv,
								use_instancing,
								use_skinning,
								(flags & GPU_SHADER_FLAGS_FOLIAGE) != 0,
								(flags & GPU_SHADER_FLAGS_NEW_SHADING) != 0,
								(flags & GPU_SHADER_FLAGS_USER_CODE) != 0);
	if (flags & GPU_SHADER_FLAGS_SKY_LOW) {
		strcat(standard_defines, "#define SKY_LOW\n");
	}
	if (flags & GPU_SHADER_FLAGS_SKY_VERY_LOW) {
		strcat(standard_defines, "#define SKY_VERY_LOW\n");
	}
	if (flags & GPU_SHADER_FLAGS_STARS_MEDIUM) {
		strcat(standard_defines, "#define STARS_MEDIUM\n");
	}
	if (flags & GPU_SHADER_FLAGS_WATER) {
		strcat(standard_defines, "#define USE_WATER\n");
	}
	if (flags & GPU_SHADER_FLAGS_WATER_SIMPLE) {
		strcat(standard_defines, "#define WATER_SIMPLE\n");
	}
	if (flags & GPU_SHADER_FLAGS_STARS_LOW) {
		strcat(standard_defines, "#define STARS_LOW\n");
	}
	if (flags & GPU_SHADER_FLAGS_SHADOW_PCSS) {
		strcat(standard_defines, "#define SHADOW_PCSS\n");
	}
	if (flags & GPU_SHADER_FLAGS_SHADOW_CSM) {
		strcat(standard_defines, "#define SHADOW_CSM\n");
	}
	if (flags & GPU_SHADER_FLAGS_PROBE_VOLUME) {
		strcat(standard_defines, "#define PROBE_VOLUME_GRID\n");
	}
	if (flags & GPU_SHADER_FLAGS_NO_SHADOW_COLOR) {
		strcat(standard_defines, "#define NO_SHADOW_COLOR\n");
	}
	if (flags & GPU_SHADER_FLAGS_NO_LAMP_IES) {
		strcat(standard_defines, "#define NO_LAMP_IES\n");
	}
	gpu_shader_standard_extensions(standard_extensions, geocode != NULL);
	/* RANGE_SHADER_SALT=<text>: added as a comment to every shader, so the driver cache misses and a run measures
	 * a first (cold) compile. */
	const char *salt = getenv("RANGE_SHADER_SALT");
	if (salt && salt[0]) {
		const size_t len = strlen(standard_defines);
		BLI_snprintf(standard_defines + len, sizeof(standard_defines) - len, "// salt %s\n", salt);
	}

	/* Cooked binary: skip compile and link. Geometry shaders keep the normal path (primitive io is set before link). */
	unsigned long long cache_key = 0;
	const bool keyed = (flags & GPU_SHADER_FLAGS_BINARY_CACHE) && !geocode && !use_opensubdiv;
	const bool use_binary = keyed && binary_find && GLEW_ARB_get_program_binary;
	/* Prefetch pass: only material programs are sent ahead, the others are built when really created. */
	const bool prefetch = prefetching;
	if (prefetch && !keyed) {
		GPU_shader_free(shader);
		return NULL;
	}
	if (keyed && (use_binary || prefetch || pending_len > 0)) {
		const char *pieces[] = {gpu_shader_version(), standard_extensions, standard_defines, datatoc_gpu_shader_lib_glsl,
		                        defines, vertexcode, libcode, fragcode};
		cache_key = binary_key(pieces, ARRAY_SIZE(pieces), flags);
	}
	if (use_binary) {
		unsigned int format;
		int size;
		const void *binary = binary_find(cache_key, &format, &size);
		if (binary) {
			if (prefetch) {
				/* Loading a binary is fast, nothing to send ahead. */
				GPU_shader_free(shader);
				return NULL;
			}
			glProgramBinary(shader->program, format, binary, size);
			glGetProgramiv(shader->program, GL_LINK_STATUS, &status);
			if (status) {
				binary_loaded = true;
				return shader;
			}
			/* Rejected by the driver: compile and link as usual (a fresh program, the failed load can leave state). */
			glDeleteProgram(shader->program);
			shader->program = glCreateProgram();
		}
		glProgramParameteri(shader->program, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
	}
	if (keyed && cache_key) {
		const int found = pending_find(cache_key);
		if (prefetch && found != -1) {
			GPU_shader_free(shader);
			return NULL;
		}
		if (!prefetch && found != -1) {
			/* Sent ahead by a prefetch pass: waits only for what the driver threads have not finished. */
			glGetProgramiv(pending_programs[found].program, GL_LINK_STATUS, &status);
			if (status) {
				glDeleteShader(shader->vertex);
				glDeleteShader(shader->fragment);
				glDeleteProgram(shader->program);
				shader->program = pending_programs[found].program;
				shader->vertex = pending_programs[found].vertex;
				shader->fragment = pending_programs[found].fragment;
				pending_programs[found].program = pending_programs[found].vertex = pending_programs[found].fragment = 0;
				pending_delete(found);
				goto linked;
			}
			/* Failed: compiled again below, which prints the errors. */
			pending_delete(found);
		}
	}

	if (vertexcode) {
		const char *source[6];
		/* custom limit, may be too small, beware */
		int num_source = 0;

		source[num_source++] = gpu_shader_version();
		source[num_source++] = standard_extensions;
		source[num_source++] = standard_defines;
		source[num_source++] = datatoc_gpu_shader_lib_glsl;

		if (defines) source[num_source++] = defines;
		source[num_source++] = vertexcode;

		gpu_dump_shaders(source, num_source, DEBUG_SHADER_VERTEX);

		glAttachShader(shader->program, shader->vertex);
		gpu_shader_source(shader->vertex, num_source, source);

		glCompileShader(shader->vertex);
		/* Prefetch: asking the status would wait for the driver threads; errors show on the real create. */
		status = prefetch ? 1 : 0;
		if (!prefetch) {
			glGetShaderiv(shader->vertex, GL_COMPILE_STATUS, &status);
		}

		if (!status) {
			glGetShaderInfoLog(shader->vertex, sizeof(log), &length, log);
#if defined(__EMSCRIPTEN__) && defined(WITH_GL_PROFILE_CORE)
			gpu_shader_web_diagnostic("compile", "vertex", diagnostic_name ? diagnostic_name : "", log);
#endif
			shader_print_errors("compile", log, source, num_source);

			GPU_shader_free(shader);
			return NULL;
		}
	}

	if (fragcode) {
		const char *source[8];
		int num_source = 0;

		source[num_source++] = gpu_shader_version();
		source[num_source++] = standard_extensions;
		source[num_source++] = standard_defines;
		source[num_source++] = datatoc_gpu_shader_lib_glsl;

#ifdef WITH_OPENSUBDIV
		/* TODO(sergey): Move to fragment shader source code generation. */
		if (use_opensubdiv) {
			source[num_source++] =
			        "#ifdef USE_OPENSUBDIV\n"
			        "in block {\n"
			        "	VertexData v;\n"
			        "} inpt;\n"
			        "#endif\n";
		}
#endif

		if (defines) source[num_source++] = defines;
		if (libcode) source[num_source++] = libcode;
		source[num_source++] = fragcode;

		gpu_dump_shaders(source, num_source, DEBUG_SHADER_FRAGMENT);

		glAttachShader(shader->program, shader->fragment);
		gpu_shader_source(shader->fragment, num_source, source);

		glCompileShader(shader->fragment);
		/* Prefetch: asking the status would wait for the driver threads; errors show on the real create. */
		status = prefetch ? 1 : 0;
		if (!prefetch) {
			glGetShaderiv(shader->fragment, GL_COMPILE_STATUS, &status);
		}

		if (!status) {
			glGetShaderInfoLog(shader->fragment, sizeof(log), &length, log);
#if defined(__EMSCRIPTEN__) && defined(WITH_GL_PROFILE_CORE)
			gpu_shader_web_diagnostic("compile", "fragment", diagnostic_name ? diagnostic_name : "", log);
#endif
			shader_print_errors("compile", log, source, num_source);

			GPU_shader_free(shader);
			return NULL;
		}
	}

	if (geocode) {
		const char *source[6];
		int num_source = 0;

		source[num_source++] = gpu_shader_version();
		source[num_source++] = standard_extensions;
		source[num_source++] = standard_defines;
		source[num_source++] = datatoc_gpu_shader_lib_glsl;

		if (defines) source[num_source++] = defines;
		source[num_source++] = geocode;

		gpu_dump_shaders(source, num_source, DEBUG_SHADER_GEOMETRY);

		glAttachShader(shader->program, shader->geometry);
		gpu_shader_source(shader->geometry, num_source, source);

		glCompileShader(shader->geometry);
		glGetShaderiv(shader->geometry, GL_COMPILE_STATUS, &status);

		if (!status) {
			glGetShaderInfoLog(shader->geometry, sizeof(log), &length, log);
#if defined(__EMSCRIPTEN__) && defined(WITH_GL_PROFILE_CORE)
			gpu_shader_web_diagnostic("compile", "geometry", diagnostic_name ? diagnostic_name : "", log);
#endif
			shader_print_errors("compile", log, source, num_source);

			GPU_shader_free(shader);
			return NULL;
		}

		if (!use_opensubdiv) {
			GPU_shader_geometry_stage_primitive_io(shader, input, output, number);
		}
	}

#ifndef __EMSCRIPTEN__
	if (g_tess_next_control && g_tess_next_eval) {
#ifdef WITH_GL_PROFILE_CORE
		const char *version = "#version 400 core\n";
#else
		const char *version = "#version 400 compatibility\n";
#endif
		GLuint tesc = gpu_tess_compile_stage(GL_TESS_CONTROL_SHADER, version, NULL, g_tess_next_control);
		GLuint tese = gpu_tess_compile_stage(GL_TESS_EVALUATION_SHADER, version, NULL, g_tess_next_eval);
		g_tess_next_control = g_tess_next_eval = NULL;
		if (!tesc || !tese) {
			if (tesc) glDeleteShader(tesc);
			if (tese) glDeleteShader(tese);
			GPU_shader_free(shader);
			return NULL;
		}
		glAttachShader(shader->program, tesc);
		glAttachShader(shader->program, tese);
		/* Freed with the program. */
		glDeleteShader(tesc);
		glDeleteShader(tese);
		shader->tessellation = true;
	}
#endif

#ifdef WITH_OPENSUBDIV
	if (use_opensubdiv) {
		glBindAttribLocation(shader->program, 0, "position");
		glBindAttribLocation(shader->program, 1, "normal");
		GPU_shader_geometry_stage_primitive_io(shader,
		                                       GL_LINES_ADJACENCY_EXT,
		                                       GL_TRIANGLE_STRIP,
		                                       4);
	}
#endif

	glLinkProgram(shader->program);
	if (prefetch) {
		pending_add(cache_key, shader);
		GPU_shader_free(shader);
		return NULL;
	}
	glGetProgramiv(shader->program, GL_LINK_STATUS, &status);
	if (!status) {
		glGetProgramInfoLog(shader->program, sizeof(log), &length, log);
		/* Emit before the legacy stderr text so the browser collector can suppress its
		 * heuristic duplicate from this same failure. */
#if defined(__EMSCRIPTEN__) && defined(WITH_GL_PROFILE_CORE)
		gpu_shader_web_diagnostic("link", "", diagnostic_name ? diagnostic_name : "", log);
#endif
		/* print attached shaders in pipeline order */
		if (vertexcode) shader_print_errors("linking", log, &vertexcode, 1);
		if (geocode) shader_print_errors("linking", log, &geocode, 1);
		if (libcode) shader_print_errors("linking", log, &libcode, 1);
		if (fragcode) shader_print_errors("linking", log, &fragcode, 1);
		GPU_shader_free(shader);
		return NULL;
	}

linked:
	if (use_binary && binary_add) {
		GLint size = 0;
		glGetProgramiv(shader->program, GL_PROGRAM_BINARY_LENGTH, &size);
		if (size > 0) {
			void *binary = MEM_mallocN(size, "GPUShader binary");
			GLenum format;
			GLsizei written = 0;
			glGetProgramBinary(shader->program, size, &written, &format, binary);
			if (written > 0) {
				binary_add(cache_key, format, binary, written);
			}
			MEM_freeN(binary);
		}
	}

#ifdef WITH_OPENSUBDIV
	/* TODO(sergey): Find a better place for this. */
	if (use_opensubdiv && GLEW_VERSION_4_1) {
		glProgramUniform1i(shader->program,
		                   glGetUniformLocation(shader->program, "FVarDataOffsetBuffer"),
		                   30);  /* GL_TEXTURE30 */

		glProgramUniform1i(shader->program,
		                   glGetUniformLocation(shader->program, "FVarDataBuffer"),
		                   31);  /* GL_TEXTURE31 */
	}
#endif

	return shader;
}

/* RANGE_SHADER_LOG=<file>: one line per shader creation (time since the first one, duration, flags, name), to find
 * which shader caused a hitch in game. */
static double log_start = 0.0;

static FILE *gpu_profile_log_file(void)
{
	static int log_init = 0;
	static FILE *log_file = NULL;
	if (!log_init) {
		log_init = 1;
		const char *path = getenv("RANGE_SHADER_LOG");
		if (path && path[0]) {
			log_file = fopen(path, "a");
			log_start = PIL_check_seconds_timer();
		}
	}
	return log_file;
}

long GPU_profile_frame = 0;

void GPU_profile_log_texture(int w, int h, bool depth, int samples)
{
	FILE *log_file = gpu_profile_log_file();
	if (log_file) {
		fprintf(log_file, "t=%.3fs frame=%ld texture %dx%d%s%s\n", PIL_check_seconds_timer() - log_start,
		        GPU_profile_frame, w, h, depth ? " depth" : "", samples ? " multisample" : "");
		fflush(log_file);
	}
}

bool GPU_profile_log_enabled(void)
{
	return gpu_profile_log_file() != NULL;
}

void (*GPU_profile_image_hook)(const char *name, int w, int h, bool mipmap, double ms) = NULL;
const char *GPU_crash_material = NULL;
char GPU_crash_device[256] = "";

void GPU_profile_log_image(const char *name, int w, int h, bool mipmap, double ms)
{
	FILE *log_file = gpu_profile_log_file();
	GPU_profile_image_seconds += ms / 1000.0;
	if (GPU_profile_image_hook) {
		GPU_profile_image_hook(name, w, h, mipmap, ms);
	}
	if (log_file) {
		fprintf(log_file, "t=%.3fs frame=%ld ms=%.2f image %dx%d%s %s\n", PIL_check_seconds_timer() - log_start,
		        GPU_profile_frame, ms, w, h, mipmap ? " mipmap" : "", name ? name : "-");
		fflush(log_file);
	}
}

void GPU_profile_log_line(const char *text)
{
	FILE *log_file = gpu_profile_log_file();
	if (log_file) {
		fprintf(log_file, "t=%.3fs frame=%ld %s\n", PIL_check_seconds_timer() - log_start, GPU_profile_frame, text);
		fflush(log_file);
	}
}

double GPU_profile_buffer_seconds = 0.0;
double GPU_profile_shader_seconds = 0.0;
double GPU_profile_image_seconds = 0.0;

static GPUShader *gpu_shader_create_ex_impl(const char *vertexcode,
                                            const char *fragcode,
                                            const char *geocode,
                                            const char *libcode,
                                            const char *defines,
                                            int input,
                                            int output,
                                            int number,
                                            const int flags,
                                            const char *diagnostic_name)
{
	FILE *log_file = gpu_profile_log_file();
	if (!log_file) {
		return gpu_shader_create_ex_impl_raw(vertexcode, fragcode, geocode, libcode, defines,
		                                     input, output, number, flags, diagnostic_name);
	}
	const bool was_prefetching = prefetching;
	binary_loaded = false;
	const double t0 = PIL_check_seconds_timer();
	GPUShader *shader = gpu_shader_create_ex_impl_raw(vertexcode, fragcode, geocode, libcode, defines,
	                                                   input, output, number, flags, diagnostic_name);
	const double t1 = PIL_check_seconds_timer();
	GPU_profile_shader_seconds += t1 - t0;
	if (shader) {
		BLI_snprintf(shader->profile_name, sizeof(shader->profile_name), "%s/%d", diagnostic_name ? diagnostic_name : "-",
		             fragcode ? (int)strlen(fragcode) : 0);
	}
	fprintf(log_file, "t=%.3fs frame=%ld ms=%.2f %s flags=0x%x frag=%d %s\n", t0 - log_start, GPU_profile_frame,
	        (t1 - t0) * 1000.0, was_prefetching ? "prefetch" : (shader ? (binary_loaded ? "cached" : "create") : "null"), flags,
	        fragcode ? (int)strlen(fragcode) : 0, diagnostic_name ? diagnostic_name : "-");
	fflush(log_file);
	return shader;
}

GPUShader *GPU_shader_create_ex(const char *vertexcode,
                                const char *fragcode,
                                const char *geocode,
                                const char *libcode,
                                const char *defines,
                                int input,
                                int output,
                                int number,
                                const int flags)
{
	return gpu_shader_create_ex_impl(vertexcode, fragcode, geocode, libcode, defines,
	                                 input, output, number, flags, NULL);
}

int GPU_profile_counters[GPU_PROFILE_TOT];

bool GPU_render_profile_enabled = false;
GPU_RENDER_THREAD_LOCAL int GPU_render_profile_phase = -1;
unsigned long long GPU_render_profile_calls[GPU_RENDER_PHASE_TOT];
unsigned long long GPU_render_profile_counts[GPU_RENDER_PHASE_TOT][GPU_RENDER_KIND_TOT];

GPUShader *GPU_shader_create_ex_named(const char *vertexcode,
                                      const char *fragcode,
                                      const char *geocode,
                                      const char *libcode,
                                      const char *defines,
                                      int input,
                                      int output,
                                      int number,
                                      const int flags,
                                      const char *name)
{
	g_shader_last_error[0] = '\0';
	GPU_profile_counters[GPU_PROFILE_SHADERS]++;
	return gpu_shader_create_ex_impl(vertexcode, fragcode, geocode, libcode, defines,
	                                 input, output, number, flags, name);
}

char *GPU_shader_validate(GPUShader *shader)
{
	int stat = 0;
	glValidateProgram(shader->program);
	glGetObjectParameterivARB(shader->program, GL_OBJECT_VALIDATE_STATUS_ARB, (GLint *)&stat);

	if (stat > 0) {
		int charlen = 0;
		char *log = (char *)MEM_mallocN(stat, "GPU_shader_validate");

		glGetInfoLogARB(shader->program, stat, (GLsizei *)&charlen, log);

		return log;
	}
	return NULL;
}

#undef DEBUG_SHADER_GEOMETRY
#undef DEBUG_SHADER_FRAGMENT
#undef DEBUG_SHADER_VERTEX
#undef DEBUG_SHADER_NONE

char GPU_profile_first_binds[1024];

void GPU_shader_bind(GPUShader *shader)
{
	if (!shader->bound_once) {
		/* A program's first draw is where some drivers (AMD) finish compiling it, the time then shows at swap. */
		shader->bound_once = true;
		if (shader->profile_name[0]) {
			const size_t len = strlen(GPU_profile_first_binds);
			if (len + 2 < sizeof(GPU_profile_first_binds)) {
				BLI_snprintf(GPU_profile_first_binds + len, sizeof(GPU_profile_first_binds) - len, " %s",
				             shader->profile_name);
			}
		}
	}
	GPU_ASSERT_NO_GL_ERRORS("Pre Shader Bind");
	glUseProgram(shader->program);
	GPU_ASSERT_NO_GL_ERRORS("Post Shader Bind");
	g_tess_bound = shader->tessellation;
	if (!shader->depthonly_queried) {
		shader->depthonly_queried = true;
		shader->depthonly_location = glGetUniformLocation(shader->program, "unfdepthonly");
	}
	/* Sent on every bind: the program keeps the value of the last pass that used it. */
	if (shader->depthonly_location != -1) {
		glUniform1f(shader->depthonly_location, g_depth_prepass ? 1.0f : 0.0f);
	}
#ifndef __EMSCRIPTEN__
	if (shader->tessellation) {
		glPatchParameteri(GL_PATCH_VERTICES, 3);
		glUniform1f(glGetUniformLocation(shader->program, "unftessenable"), g_tess_runtime ? 1.0f : 0.0f);
		glUniform1f(glGetUniformLocation(shader->program, "unftessvsm"), g_tess_variance ? 1.0f : 0.0f);
	}
#endif
}

void GPU_shader_unbind(void)
{
	GPU_ASSERT_NO_GL_ERRORS("Pre Shader Unbind");
	glUseProgram(0);
	GPU_ASSERT_NO_GL_ERRORS("Post Shader Unbind");
	g_tess_bound = false;
}

int GPU_shader_program(GPUShader *shader)
{
	return shader->program;
}


/* Prototype: vertex + tess control + tess evaluation + fragment (+ optional lib code prepended to
 * vertex/tese/fragment). Sources are self-contained GLSL without the "#version" line (4.00 is added here).
 * Returns NULL when tessellation is unsupported (always on Web). */
GPUShader *GPU_shader_create_tess(const char *vertexcode,
                                  const char *tesc,
                                  const char *tese,
                                  const char *fragcode,
                                  const char *libcode,
                                  const char *defines)
{
#ifdef __EMSCRIPTEN__
	UNUSED_VARS(vertexcode, tesc, tese, fragcode, libcode, defines);
	return NULL;
#else
	if (!GPU_tessellation_supported() || !vertexcode || !tesc || !tese || !fragcode) {
		return NULL;
	}
#ifdef WITH_GL_PROFILE_CORE
	const char *version = "#version 400 core\n";
#else
	const char *version = "#version 400 compatibility\n";
#endif
	GLint status = 0;
	GLchar log[5000];
	GLsizei length = 0;
	char *vs = NULL, *es = NULL, *fs = NULL;
	if (libcode) {
		vs = BLI_strdupcat(libcode, vertexcode);
		es = BLI_strdupcat(libcode, tese);
		fs = BLI_strdupcat(libcode, fragcode);
	}
	GLuint stages[4];
	stages[0] = gpu_tess_compile_stage(GL_VERTEX_SHADER, version, defines, vs ? vs : vertexcode);
	stages[1] = gpu_tess_compile_stage(GL_TESS_CONTROL_SHADER, version, defines, tesc);
	stages[2] = gpu_tess_compile_stage(GL_TESS_EVALUATION_SHADER, version, defines, es ? es : tese);
	stages[3] = gpu_tess_compile_stage(GL_FRAGMENT_SHADER, version, defines, fs ? fs : fragcode);
	MEM_SAFE_FREE(vs);
	MEM_SAFE_FREE(es);
	MEM_SAFE_FREE(fs);

	GPUShader *shader = MEM_callocN(sizeof(GPUShader), "GPUShader");
	shader->program = glCreateProgram();
	if (!shader->program || !stages[0] || !stages[1] || !stages[2] || !stages[3]) {
		for (int i = 0; i < 4; i++) {
			if (stages[i]) glDeleteShader(stages[i]);
		}
		GPU_shader_free(shader);
		return NULL;
	}
	for (int i = 0; i < 4; i++) {
		glAttachShader(shader->program, stages[i]);
	}
	glBindAttribLocation(shader->program, 0, "pos");
	glLinkProgram(shader->program);
	glGetProgramiv(shader->program, GL_LINK_STATUS, &status);
	/* Stages are owned by the program from here on. */
	for (int i = 0; i < 4; i++) {
		glDetachShader(shader->program, stages[i]);
		glDeleteShader(stages[i]);
	}
	if (!status) {
		glGetProgramInfoLog(shader->program, sizeof(log), &length, log);
		const char *code[1] = {""};
		shader_print_errors("linking", log, code, 1);
		GPU_shader_free(shader);
		return NULL;
	}
	return shader;
#endif
}

/* Prototype draw: a size x size plane (2 triangle patches, patch vertices = 3) centered on origin, drawn with the
 * tess shaders gpu_shader_tess_proto.{tesc,tese}.glsl. The TES displaces with a sine of time. Uniforms set here:
 * mat4 mvp (column-major), vec3 origin, float size, float time, float level. Vertex attribute: vec3 pos (location 0).
 * No-op if tessellation is unsupported or the shaders fail. Call with a bound framebuffer and depth state set. */
void GPU_tess_proto_draw(const float mvp[16], const float origin[3], float size, float time, float level)
{
#ifndef __EMSCRIPTEN__
	static GPUShader *shader = NULL;
	static bool failed = false;
	static GLuint vao = 0, vbo = 0;
	if (failed || !GPU_tessellation_supported()) {
		return;
	}
	if (!shader) {
		shader = GPU_shader_create_tess(
		        "in vec3 pos;\nvoid main() { gl_Position = vec4(pos, 1.0); }\n",
		        datatoc_gpu_shader_tess_proto_tesc_glsl,
		        datatoc_gpu_shader_tess_proto_tese_glsl,
		        "in float fs_height;\nout vec4 fragColor;\nvoid main() { float t = clamp(0.5 + 2.0 * fs_height, 0.0, 1.0); fragColor = vec4(mix(vec3(0.1, 0.2, 0.9), vec3(1.0, 0.8, 0.2), t), 1.0); }\n",
		        NULL, NULL);
		if (!shader) {
			failed = true;
			return;
		}
		static const float quad[6][3] = {
			{-0.5f, -0.5f, 0.0f}, {0.5f, -0.5f, 0.0f}, {0.5f, 0.5f, 0.0f},
			{-0.5f, -0.5f, 0.0f}, {0.5f, 0.5f, 0.0f}, {-0.5f, 0.5f, 0.0f},
		};
		glGenVertexArrays(1, &vao);
		glGenBuffers(1, &vbo);
		glBindVertexArray(vao);
		glBindBuffer(GL_ARRAY_BUFFER, vbo);
		glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, NULL);
		glBindVertexArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, 0);
	}
	glUseProgram(shader->program);
	glUniformMatrix4fv(glGetUniformLocation(shader->program, "mvp"), 1, GL_FALSE, mvp);
	glUniform3fv(glGetUniformLocation(shader->program, "origin"), 1, origin);
	glUniform1f(glGetUniformLocation(shader->program, "size"), size);
	glUniform1f(glGetUniformLocation(shader->program, "time"), time);
	glUniform1f(glGetUniformLocation(shader->program, "level"), level);
	glPatchParameteri(GL_PATCH_VERTICES, 3);
	glBindVertexArray(vao);
	glDrawArrays(GL_PATCHES, 0, 6);
	glBindVertexArray(0);
	glUseProgram(0);
#else
	UNUSED_VARS(mvp, origin, size, time, level);
#endif
}

void GPU_shader_free(GPUShader *shader)
{
	if (shader->vertex)
		glDeleteShader(shader->vertex);
	if (shader->geometry)
		glDeleteShader(shader->geometry);
	if (shader->fragment)
		glDeleteShader(shader->fragment);
	if (shader->program)
		glDeleteProgram(shader->program);

	if (shader->uniform_interface)
		MEM_freeN(shader->uniform_interface);
	if (shader->uniform_cache)
		MEM_freeN(shader->uniform_cache);

	MEM_freeN(shader);
}

int GPU_shader_get_uniform_infos(GPUShader *shader, GPUUniformInfo **infos)
{
	int count;
	glGetProgramiv(shader->program, GL_ACTIVE_UNIFORMS, &count);

	if (count == 0) {
		*infos = NULL;
		return 0;
	}

	*infos = MEM_callocN(sizeof(GPUUniformInfo) * count, "GPUUniformInfo");

	for (unsigned int i = 0; i < count; ++i) {
		GPUUniformInfo *info = &((*infos)[i]);
		glGetActiveUniform(shader->program, i, 255, NULL, (int *)&info->size, &info->type, info->name);
	}

	return count;
}

int GPU_shader_get_uniform(GPUShader *shader, const char *name)
{
#if defined(__EMSCRIPTEN__) && defined(WITH_GL_PROFILE_CORE)
	return emscripten_glGetUniformLocation(shader->program, name);
#else
	return glGetUniformLocation(shader->program, name);
#endif
}

void *GPU_shader_get_interface(GPUShader *shader)
{
	return shader->uniform_interface;
}

void GPU_shader_set_interface(GPUShader *shader, void *interface)
{
	shader->uniform_interface = interface;
}

void GPU_shader_uniform_vector(GPUShader *UNUSED(shader), int location, int length, int arraysize, const float *value)
{
	if (location == -1 || value == NULL)
		return;

	if (length >= 1 && length <= 4) GPU_render_profile_count(GPU_RENDER_FLOAT1 + length - 1);
	else if (length == 9) GPU_render_profile_count(GPU_RENDER_MATRIX3);
	else if (length == 16) GPU_render_profile_count(GPU_RENDER_MATRIX4);

	GPU_ASSERT_NO_GL_ERRORS("Pre Uniform Vector");

	if (length == 1) glUniform1fv(location, arraysize, value);
	else if (length == 2) glUniform2fv(location, arraysize, value);
	else if (length == 3) glUniform3fv(location, arraysize, value);
	else if (length == 4) glUniform4fv(location, arraysize, value);
	else if (length == 9) glUniformMatrix3fv(location, arraysize, 0, value);
	else if (length == 16) glUniformMatrix4fv(location, arraysize, 0, value);

	GPU_ASSERT_NO_GL_ERRORS("Post Uniform Vector");
}

/* Cache entry for a location, or NULL when the location can't be cached. */
static float *shader_uniform_cache_entry(GPUShader *shader, int location)
{
	if (location < 0 || location >= 4096)
		return NULL;
	if (location >= shader->uniform_cache_len) {
		int len = max_ii(location + 1, shader->uniform_cache_len * 2);
		len = max_ii(len, 64);
		if (shader->uniform_cache)
			shader->uniform_cache = MEM_recallocN(shader->uniform_cache, sizeof(*shader->uniform_cache) * len);
		else
			shader->uniform_cache = MEM_callocN(sizeof(*shader->uniform_cache) * len, "GPUShader uniform cache");
		shader->uniform_cache_len = len;
	}
	return shader->uniform_cache[location];
}

/* Same as GPU_shader_uniform_vector() with arraysize 1, but skips the GL call when the value
 * is the one last sent through this function. Programs are shared between materials, so the
 * cache lives in the shader. Only for uniforms always set through the cached path.
 * Returns true when the value was sent. */
bool GPU_shader_uniform_vector_cached(GPUShader *shader, int location, int length, const float *value)
{
	if (location == -1 || value == NULL)
		return false;
	float *entry = (length >= 1 && length <= 16) ? shader_uniform_cache_entry(shader, location) : NULL;
	if (entry) {
		if (entry[0] == (float)length && memcmp(&entry[1], value, sizeof(float) * length) == 0)
			return false;
		entry[0] = (float)length;
		memcpy(&entry[1], value, sizeof(float) * length);
	}
	GPU_shader_uniform_vector(shader, location, length, 1, value);
	return true;
}

bool GPU_shader_uniform_int_cached(GPUShader *shader, int location, int value)
{
	if (location == -1)
		return false;
	float *entry = shader_uniform_cache_entry(shader, location);
	if (entry) {
		if (entry[0] == -1.0f && memcmp(&entry[1], &value, sizeof(int)) == 0)
			return false;
		entry[0] = -1.0f;
		memcpy(&entry[1], &value, sizeof(int));
	}
	GPU_shader_uniform_int(shader, location, value);
	return true;
}

/* For values the cache can't hold (arrays): the caller names what it sent with a tag of its own
 * (not 1..16 nor -1, those are the cached setters' lengths). Returns true when the location doesn't
 * hold that tag yet, so the caller must send it. Tag 0 forgets the value. */
bool GPU_shader_uniform_cache_tag(GPUShader *shader, int location, float tag)
{
	float *entry = shader_uniform_cache_entry(shader, location);
	if (!entry)
		return true;
	if (tag != 0.0f && entry[0] == tag)
		return false;
	entry[0] = tag;
	return true;
}

void GPU_shader_uniform_vector_int(GPUShader *UNUSED(shader), int location, int length, int arraysize, const int *value)
{
	if (location == -1)
		return;

	if (length >= 1 && length <= 4) GPU_render_profile_count(GPU_RENDER_INTEGER);

	GPU_ASSERT_NO_GL_ERRORS("Pre Uniform Vector");

	if (length == 1) glUniform1iv(location, arraysize, value);
	else if (length == 2) glUniform2iv(location, arraysize, value);
	else if (length == 3) glUniform3iv(location, arraysize, value);
	else if (length == 4) glUniform4iv(location, arraysize, value);

	GPU_ASSERT_NO_GL_ERRORS("Post Uniform Vector");
}

void GPU_shader_uniform_int(GPUShader *UNUSED(shader), int location, int value)
{
	if (location == -1)
		return;

	GPU_render_profile_count(GPU_RENDER_INTEGER);
	GPU_CHECK_ERRORS_AROUND(glUniform1i(location, value));
}

void GPU_shader_uniform_float(GPUShader *UNUSED(shader), int location, float value)
{
	if (location == -1)
		return;

	GPU_render_profile_count(GPU_RENDER_FLOAT1);
	GPU_CHECK_ERRORS_AROUND(glUniform1f(location, value));
}

void GPU_shader_geometry_stage_primitive_io(GPUShader *shader, int input, int output, int number)
{
	if (GPU_geometry_shader_support_via_extension()) {
		/* geometry shaders must provide this info themselves for #version 150 and up */
		glProgramParameteriEXT(shader->program, GL_GEOMETRY_INPUT_TYPE_EXT, input);
		glProgramParameteriEXT(shader->program, GL_GEOMETRY_OUTPUT_TYPE_EXT, output);
		glProgramParameteriEXT(shader->program, GL_GEOMETRY_VERTICES_OUT_EXT, number);
	}
}

void GPU_shader_uniform_texture(GPUShader *UNUSED(shader), int location, GPUTexture *tex)
{
	GLenum arbnumber;
	int number = GPU_texture_bound_number(tex);
	int bindcode = GPU_texture_opengl_bindcode(tex);
	int target = GPU_texture_target(tex);

	if (number >= GPU_max_textures()) {
		fprintf(stderr, "GPU_shader_uniform_texture: Not enough texture slots.\n");
		return;
	}

	if (number == -1)
		return;

	if (location == -1)
		return;

#ifdef __EMSCRIPTEN__
	if (GPU_texture_is_web_render_target(tex)) {
		glUniform1i(location, number); /* GPU_texture_bind() left the unit empty */
		return;
	}
#endif

	GPU_ASSERT_NO_GL_ERRORS("Pre Uniform Texture");

	arbnumber = (GLenum)((GLuint)GL_TEXTURE0 + number);

	if (number != 0) glActiveTexture(arbnumber);
	if (bindcode != 0)
		glBindTexture(target, bindcode);
	else
		GPU_invalid_tex_bind(target);
	GPU_texture_unit_cache_note(number, bindcode != 0 ? bindcode : (unsigned int)-1);
	GPU_render_profile_count(GPU_RENDER_SAMPLER);
	glUniform1i(location, number);
	if (GPU_texture_unit_fixed_function(number)) glEnable(target);
	if (number != 0) glActiveTexture(GL_TEXTURE0);

	GPU_ASSERT_NO_GL_ERRORS("Post Uniform Texture");
}

int GPU_shader_get_attribute(GPUShader *shader, const char *name)
{
	int index;

#if defined(__EMSCRIPTEN__) && defined(WITH_GL_PROFILE_CORE)
	GPU_CHECK_ERRORS_AROUND(index = emscripten_glGetAttribLocation(shader->program, name));
#else
	GPU_CHECK_ERRORS_AROUND(index = glGetAttribLocation(shader->program, name));
#endif

	return index;
}

void GPU_shader_bind_attribute(GPUShader *shader, int location, const char *name)
{
	GPU_CHECK_ERRORS_AROUND(glBindAttribLocation(shader->program, location, name));
}

// Used only for VSM shader with geometry instancing support.
void GPU_shader_bind_instancing_attrib(GPUShader *shader, void *matrixoffset, void *positionoffset)
{
	const int posloc = GPU_shader_get_attribute(shader, GPU_builtin_name(GPU_INSTANCING_POSITION_ATTRIB));
	const int matloc = GPU_shader_get_attribute(shader, GPU_builtin_name(GPU_INSTANCING_MATRIX_ATTRIB));

	// Matrix
	if (matloc != -1) {
		glEnableVertexAttribArray(matloc);
		glEnableVertexAttribArray(matloc + 1);
		glEnableVertexAttribArray(matloc + 2);

		const unsigned short stride = sizeof(float) * 9;
		glVertexAttribPointer(matloc, 3, GL_FLOAT, GL_FALSE, stride, matrixoffset);
		glVertexAttribPointer(matloc + 1, 3, GL_FLOAT, GL_FALSE, stride, ((char *)matrixoffset) + 3 * sizeof(float));
		glVertexAttribPointer(matloc + 2, 3, GL_FLOAT, GL_FALSE, stride, ((char *)matrixoffset) + 6 * sizeof(float));

		glVertexAttribDivisorARB(matloc, 1);
		glVertexAttribDivisorARB(matloc + 1, 1);
		glVertexAttribDivisorARB(matloc + 2, 1);
	}

	// Position
	if (posloc != -1) {
		glEnableVertexAttribArray(posloc);
		glVertexAttribPointer(posloc, 3, GL_FLOAT, GL_FALSE, 0, positionoffset);
		glVertexAttribDivisorARB(posloc, 1);
	}
}

/* Shadow override shader with skinning: relinked with the bone attributes at fixed locations. */
static GPUShader *gpu_shader_create_skinning_override(const char *vertexcode, const char *fragcode)
{
	char defines[64];
	BLI_snprintf(defines, sizeof(defines), "#define USE_SKINNING\n#define MAX_BONES %d\n", max_ii(GPU_max_skinning_bones(), 1));
	GPUShader *shader = GPU_shader_create(vertexcode, fragcode, NULL, NULL, defines, 0, 0, 0);
	if (!shader) {
		return NULL;
	}
	GPU_shader_bind_attribute(shader, GPU_SKINNING_OVERRIDE_BONE_INDEX_LOC, "boneIndices");
	GPU_shader_bind_attribute(shader, GPU_SKINNING_OVERRIDE_BONE_WEIGHT_LOC, "boneWeights");
	glLinkProgram(shader->program);
	GLint status;
	glGetProgramiv(shader->program, GL_LINK_STATUS, &status);
	if (!status) {
		fprintf(stderr, "GPUShader: skinning shadow shader failed to link.\n");
		GPU_shader_free(shader);
		return NULL;
	}
	return shader;
}

GPUShader *GPU_shader_get_builtin_shader(GPUBuiltinShader shader)
{
	GPUShader *retval = NULL;

	switch (shader) {
		case GPU_SHADER_VSM_STORE:
			if (!GG.shaders.vsm_store)
				GG.shaders.vsm_store = GPU_shader_create(
				        datatoc_gpu_shader_vsm_store_vert_glsl, datatoc_gpu_shader_vsm_store_frag_glsl,
				        NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.vsm_store;
			break;
		case GPU_SHADER_VSM_STORE_INSTANCING:
			if (!GG.shaders.vsm_store_instancing)
				GG.shaders.vsm_store_instancing = GPU_shader_create(
					datatoc_gpu_shader_vsm_store_vert_glsl, datatoc_gpu_shader_vsm_store_frag_glsl,
					NULL, NULL, "#define USE_INSTANCING;\n", 0, 0, 0);
			retval = GG.shaders.vsm_store_instancing;
			break;
		case GPU_SHADER_SEP_GAUSSIAN_BLUR:
			if (!GG.shaders.sep_gaussian_blur)
				GG.shaders.sep_gaussian_blur = GPU_shader_create(
				        datatoc_gpu_shader_sep_gaussian_blur_vert_glsl,
				        datatoc_gpu_shader_sep_gaussian_blur_frag_glsl,
				        NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.sep_gaussian_blur;
			break;
		case GPU_SHADER_SMOKE:
			if (!GG.shaders.smoke)
				GG.shaders.smoke = GPU_shader_create(
				        datatoc_gpu_shader_smoke_vert_glsl, datatoc_gpu_shader_smoke_frag_glsl,
				        NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.smoke;
			break;
		case GPU_SHADER_SMOKE_FIRE:
			if (!GG.shaders.smoke_fire)
				GG.shaders.smoke_fire = GPU_shader_create(
				        datatoc_gpu_shader_smoke_vert_glsl, datatoc_gpu_shader_fire_frag_glsl,
				        NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.smoke_fire;
			break;
		case GPU_SHADER_SMOKE_COBA:
			if (!GG.shaders.smoke_coba)
				GG.shaders.smoke_coba = GPU_shader_create(
				        datatoc_gpu_shader_smoke_vert_glsl, datatoc_gpu_shader_smoke_frag_glsl,
				        NULL, NULL, "#define USE_COBA;\n", 0, 0, 0);
			retval = GG.shaders.smoke_coba;
			break;
		case GPU_SHADER_BLACK:
			if (!GG.shaders.black)
				GG.shaders.black = GPU_shader_create(
					datatoc_gpu_shader_black_vert_glsl, datatoc_gpu_shader_black_frag_glsl,
					NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.black;
			break;
		case GPU_SHADER_BLACK_INSTANCING:
			if (!GG.shaders.black_instancing)
				GG.shaders.black_instancing = GPU_shader_create(
					datatoc_gpu_shader_black_vert_glsl, datatoc_gpu_shader_black_frag_glsl,
					NULL, NULL, "#define USE_INSTANCING;\n", 0, 0, 0);
			retval = GG.shaders.black_instancing;
			break;
		case GPU_SHADER_BLACK_SKINNING:
			if (!GG.shaders.black_skinning)
				GG.shaders.black_skinning = gpu_shader_create_skinning_override(
					datatoc_gpu_shader_black_vert_glsl, datatoc_gpu_shader_black_frag_glsl);
			retval = GG.shaders.black_skinning;
			break;
		case GPU_SHADER_VSM_STORE_SKINNING:
			if (!GG.shaders.vsm_store_skinning)
				GG.shaders.vsm_store_skinning = gpu_shader_create_skinning_override(
					datatoc_gpu_shader_vsm_store_vert_glsl, datatoc_gpu_shader_vsm_store_frag_glsl);
			retval = GG.shaders.vsm_store_skinning;
			break;
		case GPU_SHADER_DRAW_FRAME_BUFFER:
			if (!GG.shaders.draw_frame_buffer)
				GG.shaders.draw_frame_buffer = GPU_shader_create(
					datatoc_gpu_shader_frame_buffer_vert_glsl, datatoc_gpu_shader_frame_buffer_frag_glsl,
					NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.draw_frame_buffer;
			break;
		case GPU_SHADER_VR_LENS:
			if (!GG.shaders.vr_lens)
				GG.shaders.vr_lens = GPU_shader_create(
					datatoc_gpu_shader_frame_buffer_vert_glsl, datatoc_gpu_shader_frame_buffer_frag_glsl,
					NULL, NULL, "#define LENS_DISTORT;\n", 0, 0, 0);
			retval = GG.shaders.vr_lens;
			break;
		case GPU_SHADER_FSR_EASU:
			if (!GG.shaders.fsr_easu)
				GG.shaders.fsr_easu = GPU_shader_create(
					datatoc_gpu_shader_frame_buffer_vert_glsl, datatoc_gpu_shader_frame_buffer_frag_glsl,
					NULL, NULL, "#define FSR_EASU;\n", 0, 0, 0);
			retval = GG.shaders.fsr_easu;
			break;
		case GPU_SHADER_FSR_RCAS:
			if (!GG.shaders.fsr_rcas)
				GG.shaders.fsr_rcas = GPU_shader_create(
					datatoc_gpu_shader_frame_buffer_vert_glsl, datatoc_gpu_shader_frame_buffer_frag_glsl,
					NULL, NULL, "#define FSR_RCAS;\n", 0, 0, 0);
			retval = GG.shaders.fsr_rcas;
			break;
		case GPU_SHADER_STEREO_STIPPLE:
			if (!GG.shaders.stereo_stipple)
				GG.shaders.stereo_stipple = GPU_shader_create(
					datatoc_gpu_shader_frame_buffer_vert_glsl, datatoc_gpu_shader_frame_buffer_frag_glsl,
					NULL, NULL, "#define STIPPLE;\n", 0, 0, 0);
			retval = GG.shaders.stereo_stipple;
			break;
		case GPU_SHADER_STEREO_ANAGLYPH:
			if (!GG.shaders.stereo_anaglyph)
				GG.shaders.stereo_anaglyph = GPU_shader_create(
					datatoc_gpu_shader_frame_buffer_vert_glsl, datatoc_gpu_shader_frame_buffer_frag_glsl,
					NULL, NULL, "#define ANAGLYPH;\n", 0, 0, 0);
			retval = GG.shaders.stereo_anaglyph;
			break;
		case GPU_SHADER_FRUSTUM_LINE:
			if (!GG.shaders.frustum_line)
				GG.shaders.frustum_line = GPU_shader_create(
					datatoc_gpu_shader_frustum_line_vert_glsl, datatoc_gpu_shader_flat_color_frag_glsl,
					NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.frustum_line;
			break;
		case GPU_SHADER_FRUSTUM_SOLID:
			if (!GG.shaders.frustum_solid)
				GG.shaders.frustum_solid = GPU_shader_create(
					datatoc_gpu_shader_frustum_solid_vert_glsl, datatoc_gpu_shader_frustum_solid_frag_glsl,
					NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.frustum_solid;
			break;
		case GPU_SHADER_FLAT_COLOR:
			if (!GG.shaders.flat_color)
				GG.shaders.flat_color = GPU_shader_create(
					datatoc_gpu_shader_flat_color_vert_glsl, datatoc_gpu_shader_flat_color_frag_glsl,
					NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.flat_color;
			break;
		case GPU_SHADER_2D_BOX:
			if (!GG.shaders.box2d)
				GG.shaders.box2d = GPU_shader_create(
					datatoc_gpu_shader_2d_box_vert_glsl, datatoc_gpu_shader_flat_color_frag_glsl,
					NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.box2d;
			break;
		case GPU_SHADER_LIGHT_GLOW:
			if (!GG.shaders.light_glow)
				GG.shaders.light_glow = GPU_shader_create(
					datatoc_gpu_shader_light_glow_vert_glsl, datatoc_gpu_shader_light_glow_frag_glsl,
					NULL, NULL, NULL, 0, 0, 0);
			retval = GG.shaders.light_glow;
			break;
	}

	if (retval == NULL)
		printf("Unable to create a GPUShader for builtin shader: %u\n", shader);

	return retval;
}

#define MAX_DEFINES 100

GPUShader *GPU_shader_get_builtin_fx_shader(int effect, bool persp)
{
	int offset;
	char defines[MAX_DEFINES] = "";
	/* avoid shaders out of range */
	if (effect >= MAX_FX_SHADERS)
		return NULL;

	offset = 2 * effect;

	if (persp) {
		offset += 1;
		strcat(defines, "#define PERSP_MATRIX\n");
	}

	if (!GG.shaders.fx_shaders[offset]) {
		GPUShader *shader = NULL;

		switch (effect) {
			case GPU_SHADER_FX_SSAO:
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_ssao_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_ONE:
				strcat(defines, "#define FIRST_PASS\n");
				shader = GPU_shader_create(datatoc_gpu_shader_fx_dof_vert_glsl, datatoc_gpu_shader_fx_dof_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_TWO:
				strcat(defines, "#define SECOND_PASS\n");
				shader = GPU_shader_create(datatoc_gpu_shader_fx_dof_vert_glsl, datatoc_gpu_shader_fx_dof_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_THREE:
				strcat(defines, "#define THIRD_PASS\n");
				shader = GPU_shader_create(datatoc_gpu_shader_fx_dof_vert_glsl, datatoc_gpu_shader_fx_dof_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_FOUR:
				strcat(defines, "#define FOURTH_PASS\n");
				shader = GPU_shader_create(datatoc_gpu_shader_fx_dof_vert_glsl, datatoc_gpu_shader_fx_dof_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_FIVE:
				strcat(defines, "#define FIFTH_PASS\n");
				shader = GPU_shader_create(datatoc_gpu_shader_fx_dof_vert_glsl, datatoc_gpu_shader_fx_dof_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_ONE:
				strcat(defines, "#define FIRST_PASS\n");
				shader = GPU_shader_create(datatoc_gpu_shader_fx_dof_hq_vert_glsl, datatoc_gpu_shader_fx_dof_hq_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_TWO:
				strcat(defines, "#define SECOND_PASS\n");
				shader = GPU_shader_create(datatoc_gpu_shader_fx_dof_hq_vert_glsl, datatoc_gpu_shader_fx_dof_hq_frag_glsl, datatoc_gpu_shader_fx_dof_hq_geo_glsl, datatoc_gpu_shader_fx_lib_glsl,
				                           defines, GL_POINTS, GL_TRIANGLE_STRIP, 4);
				break;

			case GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_THREE:
				strcat(defines, "#define THIRD_PASS\n");
				shader = GPU_shader_create(datatoc_gpu_shader_fx_dof_hq_vert_glsl, datatoc_gpu_shader_fx_dof_hq_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_DEPTH_RESOLVE:
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_depth_resolve_glsl, NULL, NULL, defines, 0, 0, 0);
				break;

			/* SCENE_SHADER_FX */
			case GPU_SHADER_FX_BLOOM:
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_bloom_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_TONEMAP:
			{
				char *libcode = BLI_strdupcat(datatoc_gpu_shader_fx_lib_glsl, datatoc_gpu_shader_color_grade_lib_glsl);
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_tonemap_frag_glsl, NULL, libcode, defines, 0, 0, 0);
				MEM_freeN(libcode);
				break;
			}

			case GPU_SHADER_FX_LIGHTSCATTER:
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_light_scatter_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_SSR:
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_ssr_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_FXAA:
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_fxaa_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_LENSFLARE:
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_lensflare_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_RAIN:
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_rain_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_CLOUDS:
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_clouds_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_UNDERWATER:
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_underwater_frag_glsl, NULL, datatoc_gpu_shader_fx_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_VFOG:
				/* The fog is shared with the game filter, passed as the library code. */
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_vfog_frag_glsl, NULL, datatoc_gpu_shader_vfog_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_VOLUMETRIC:
				/* The glow is shared with the game filter, passed as the library code. */
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_volumetric_light_frag_glsl, NULL, datatoc_gpu_shader_volumetric_light_lib_glsl, defines, 0, 0, 0);
				break;

			case GPU_SHADER_FX_CAMERA_LENS:
				/* The lens math is shared with the game filter, passed as the library code. */
				shader = GPU_shader_create(datatoc_gpu_shader_fx_vert_glsl, datatoc_gpu_shader_fx_camera_lens_frag_glsl, NULL, datatoc_gpu_shader_camera_lens_lib_glsl, defines, 0, 0, 0);
				break;
		}

		GG.shaders.fx_shaders[offset] = shader;
		GPU_fx_shader_init_interface(shader, effect);
	}

	return GG.shaders.fx_shaders[offset];
}


void GPU_shader_free_builtin_shaders(void)
{
	int i;

	if (GG.shaders.vsm_store) {
		GPU_shader_free(GG.shaders.vsm_store);
		GG.shaders.vsm_store = NULL;
	}

	if (GG.shaders.vsm_store_instancing) {
		GPU_shader_free(GG.shaders.vsm_store_instancing);
		GG.shaders.vsm_store_instancing = NULL;
	}

	if (GG.shaders.sep_gaussian_blur) {
		GPU_shader_free(GG.shaders.sep_gaussian_blur);
		GG.shaders.sep_gaussian_blur = NULL;
	}

	if (GG.shaders.smoke) {
		GPU_shader_free(GG.shaders.smoke);
		GG.shaders.smoke = NULL;
	}

	if (GG.shaders.smoke_fire) {
		GPU_shader_free(GG.shaders.smoke_fire);
		GG.shaders.smoke_fire = NULL;
	}

	if (GG.shaders.smoke_coba) {
		GPU_shader_free(GG.shaders.smoke_coba);
		GG.shaders.smoke_coba = NULL;
	}

	if (GG.shaders.black) {
		GPU_shader_free(GG.shaders.black);
		GG.shaders.black = NULL;
	}

	if (GG.shaders.black_instancing) {
		GPU_shader_free(GG.shaders.black_instancing);
		GG.shaders.black_instancing = NULL;
	}

	if (GG.shaders.black_skinning) {
		GPU_shader_free(GG.shaders.black_skinning);
		GG.shaders.black_skinning = NULL;
	}

	if (GG.shaders.vsm_store_skinning) {
		GPU_shader_free(GG.shaders.vsm_store_skinning);
		GG.shaders.vsm_store_skinning = NULL;
	}

	if (GG.shaders.draw_frame_buffer) {
		GPU_shader_free(GG.shaders.draw_frame_buffer);
		GG.shaders.draw_frame_buffer = NULL;
	}

	if (GG.shaders.vr_lens) {
		GPU_shader_free(GG.shaders.vr_lens);
		GG.shaders.vr_lens = NULL;
	}

	if (GG.shaders.fsr_easu) {
		GPU_shader_free(GG.shaders.fsr_easu);
		GG.shaders.fsr_easu = NULL;
	}
	if (GG.shaders.fsr_rcas) {
		GPU_shader_free(GG.shaders.fsr_rcas);
		GG.shaders.fsr_rcas = NULL;
	}

	if (GG.shaders.stereo_stipple) {
		GPU_shader_free(GG.shaders.stereo_stipple);
		GG.shaders.stereo_stipple = NULL;
	}

	if (GG.shaders.stereo_anaglyph) {
		GPU_shader_free(GG.shaders.stereo_anaglyph);
		GG.shaders.stereo_anaglyph = NULL;
	}

	if (GG.shaders.frustum_line) {
		GPU_shader_free(GG.shaders.frustum_line);
		GG.shaders.frustum_line = NULL;
	}

	if (GG.shaders.frustum_solid) {
		GPU_shader_free(GG.shaders.frustum_solid);
		GG.shaders.frustum_solid = NULL;
	}

	if (GG.shaders.flat_color) {
		GPU_shader_free(GG.shaders.flat_color);
		GG.shaders.flat_color = NULL;
	}

	if (GG.shaders.box2d) {
		GPU_shader_free(GG.shaders.box2d);
		GG.shaders.box2d = NULL;
	}

	if (GG.shaders.light_glow) {
		GPU_shader_free(GG.shaders.light_glow);
		GG.shaders.light_glow = NULL;
	}

	for (i = 0; i < 2 * MAX_FX_SHADERS; ++i) {
		if (GG.shaders.fx_shaders[i]) {
			GPU_shader_free(GG.shaders.fx_shaders[i]);
			GG.shaders.fx_shaders[i] = NULL;
		}
	}
}
