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
 * The Original Code is Copyright (C) 2006 Blender Foundation.
 * All rights reserved.
 */

/** \file blender/gpu/intern/gpu_compositing.c
 *  \ingroup gpu
 *
 * System that manages framebuffer compositing.
 */

#include "BLI_sys_types.h"
#include "BLI_rect.h"
#include "BLI_math.h"

#include "BLI_rand.h"
#include "BLI_listbase.h"
#include "BLI_string.h"
#include "BLI_utildefines.h"

#include <stddef.h>

#include "DNA_vec_types.h"
#include "DNA_scene_types.h"
#include "DNA_gpu_types.h"
#include "DNA_object_types.h"
#include "DNA_world_types.h"
#include "DNA_lamp_types.h"
#include "DNA_property_types.h"

#include "BKE_scene.h"
#include "BKE_property.h"

#include "GPU_material.h"

#include "GPU_compositing.h"
#include "GPU_extensions.h"
#include "GPU_framebuffer.h"
#include "GPU_glew.h"
#include "GPU_shader.h"
#include "GPU_texture.h"

#include "MEM_guardedalloc.h"

#include "PIL_time.h"

#include "BKE_rain_lightning.h"
#include "BKE_world.h"

static const float fullscreencos[4][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f}, {1.0f, 1.0f}};
static const float fullscreenuvs[4][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}};


/* shader interfaces (legacy GL 2 style, without uniform buffer objects) */

typedef struct {
	int ssao_uniform;
	int ssao_color_uniform;
	int color_uniform;
	int depth_uniform;
	int viewvecs_uniform;
	int ssao_sample_params_uniform;
	int ssao_concentric_tex;
	int ssao_jitter_uniform;
} GPUSSAOShaderInterface;

typedef struct {
  int color_uniform;
  int bloom_uniform;
} GPUBLOOMShaderInterface;

typedef struct {
  int color_uniform;
  int tonemapParams_uniform;
} GPUTONEMAPShaderInterface;

typedef struct {
  int color_uniform;
  int depth_uniform;
  int sunpos_uniform;
  int scatter_params_uniform;
} GPULIGHTSCATTERShaderInterface;

typedef struct {
  int ssr_uniform;
  int color_uniform;
  int depth_uniform;
  int viewvecs_uniform;
  int ssr_jitter_uniform;
} GPUSSRShaderInterface;

typedef struct {
  int color_uniform;
  int viewport_size_uniform;
  int fxaa_params_uniform;
} GPUFXAAShaderInterface;

typedef struct {
  int color_uniform;
  int depth_uniform;
  int sunpos_uniform;
  int flare_params_uniform;
  int viewport_size_uniform;
} GPULENSFLAREShaderInterface;

typedef struct {
  int color_uniform;
  int depth_uniform;
  int rain_params1_uniform;
  int rain_params2_uniform;
  int rain_params3_uniform;
  int rain_color_uniform;
  int rain_style_uniform;
  int rain_fall_phase_uniform;
  int rain_params4_uniform;
  int rain_lightning_uniform;
  int rain_streak_width_uniform;
  int rain_ripple_normal_uniform;
  int rain_params5_uniform;
  int rain_puddle1_uniform;
  int rain_puddle2_uniform;
  int rain_wet_uniform;
  int rain_wet_smooth_uniform;
  int rain_wet_smooth_strength_uniform;
  int rain_sky_horizon_uniform;
  int rain_sky_zenith_uniform;
} GPURAINShaderInterface;

typedef struct {
  int color_uniform;
  int depth_uniform;
  int clouds_params_uniform;
  int clouds_color_uniform;
  int clouds_mask_uniform;
  int sky_layers_params_uniform;
  int sky_layers_color_uniform;
  int clouds_quality_uniform;
  int vclouds_params1_uniform;
  int vclouds_params2_uniform;
  int vclouds_params3_uniform;
  int vclouds_color_uniform;
  int vclouds_sundir_uniform;
  int history_uniform;
  int history_depth_uniform;
  int history_valid_uniform;
  int history_viewproj_uniform;
  int frame_uniform;
} GPUCLOUDSShaderInterface;

typedef struct {
  int color_uniform;
  int depth_uniform;
  int data_uniform;
  int mats_uniform;
  int shadow0_uniform;
  int shadow1_uniform;
  int shadow2_uniform;
  int frame_uniform;
} GPUVFOGShaderInterface;

typedef struct {
  int color_uniform;
  int depth_uniform;
  int data_uniform;
} GPUUNDERWATERShaderInterface;

typedef struct {
  int color_uniform;
  int lens_params_uniform;
  int lens_frame_uniform;
  int grain_params_uniform;
  int screen_vignette_uniform;
} GPUCAMERALENSShaderInterface;

/* Runtime-only bit in the scene effect flags: the active camera's lens (chromatic aberration,
 * vignette, fisheye) is previewed, set by GPU_fx_compositor_set_camera_lens. It shares the
 * film grain pass, as in the game's camera lens filter. */
#define GPU_SCENEFX_CAMERA_LENS (1 << 30)
/* Runtime only: the game's compositor nodes are previewed (GPU_fx_compositor_set_node_stages). */
#define GPU_SCENEFX_NODE_COMPOSITOR (1 << 29)
/* Runtime only: Custom Filter actuators are previewed (GPU_fx_compositor_set_filter_stages). */
#define GPU_SCENEFX_2D_FILTERS (1 << 28)
/* Runtime only: Native SSGI is previewed (GPU_fx_compositor_set_ssgi). */
#define GPU_SCENEFX_SSGI (1 << 27)
/* Runtime only: the view is inside a water volume (GPU_fx_compositor_set_underwater). */
#define GPU_SCENEFX_UNDERWATER (1 << 26)
/* Runtime only: Volumetric Lighting, kept in SCENEFXSettings.volumetric_flag. */
#define GPU_SCENEFX_VOLUMETRIC (1 << 25)

typedef struct {
	int invrendertargetdim_uniform;
	int color_uniform;
	int dof_uniform;
	int depth_uniform;
	int viewvecs_uniform;
} GPUDOFHQPassOneInterface;

typedef struct {
	int rendertargetdim_uniform;
	int color_uniform;
	int coc_uniform;
	int select_uniform;
	int dof_uniform;
} GPUDOFHQPassTwoInterface;

typedef struct {
	int dof_uniform;
	int invrendertargetdim_uniform;
	int color_uniform;
	int far_uniform;
	int near_uniform;
	int viewvecs_uniform;
	int depth_uniform;
} GPUDOFHQPassThreeInterface;

typedef struct {
	int dof_uniform;
	int invrendertargetdim_uniform;
	int color_uniform;
	int depth_uniform;
	int viewvecs_uniform;
} GPUDOFPassOneInterface;

typedef struct {
	int dof_uniform;
	int invrendertargetdim_uniform;
	int color_uniform;
	int depth_uniform;
	int viewvecs_uniform;
} GPUDOFPassTwoInterface;

typedef struct {
	int near_coc_downsampled;
	int near_coc_blurred;
} GPUDOFPassThreeInterface;

typedef struct {
	int near_coc_downsampled;
	int invrendertargetdim_uniform;
} GPUDOFPassFourInterface;

typedef struct {
	int medium_blurred_uniform;
	int high_blurred_uniform;
	int dof_uniform;
	int invrendertargetdim_uniform;
	int original_uniform;
	int depth_uniform;
	int viewvecs_uniform;
} GPUDOFPassFiveInterface;

typedef struct {
	int depth_uniform;
} GPUDepthResolveInterface;


struct GPUFX {
	/* we borrow the term gbuffer from deferred rendering however this is just a regular
	 * depth/color framebuffer. Could be extended later though */
	GPUFrameBuffer *gbuffer;

	/* dimensions of the gbuffer */
	int gbuffer_dim[2];

	/* texture bound to the first color attachment of the gbuffer */
	GPUTexture *color_buffer;

	/* second texture used for ping-pong compositing */
	GPUTexture *color_buffer_sec;
	/* texture bound to the depth attachment of the gbuffer */
	GPUTexture *depth_buffer;
	GPUTexture *depth_buffer_xray;

	/* texture used for jittering for various effects */
	GPUTexture *jitter_buffer;

	/* all those buffers below have to coexist.
	 * Fortunately they are all quarter sized (1/16th of memory) of original framebuffer */
	int dof_downsampled_w;
	int dof_downsampled_h;

	/* texture used for near coc and color blurring calculation */
	GPUTexture *dof_near_coc_buffer;
	/* blurred near coc buffer. */
	GPUTexture *dof_near_coc_blurred_buffer;
	/* final near coc buffer. */
	GPUTexture *dof_near_coc_final_buffer;

	/* half size blur buffer */
	GPUTexture *dof_half_downsampled_near;
	GPUTexture *dof_half_downsampled_far;
	/* high quality dof texture downsamplers. 6 levels means 64 pixels wide - should be enough */
	GPUTexture *dof_nearfar_coc;
	GPUTexture *dof_near_blur;
	GPUTexture *dof_far_blur;

	/* for high quality we use again a spiral texture with radius adapted */
	bool dof_high_quality;

	/* texture used for ssao */
	int ssao_sample_count_cache;
	GPUTexture *ssao_spiral_samples_tex;

	/* viewport size for fxaa and light scattering */
	int viewsize_w, viewsize_h;

	// Note: We have a separation between GPUFXSettings and SCENEFXSettings,
	// but they still work together, and use GPUFX in the same way.
	GPUFXSettings settings;

	/* or-ed flags of enabled effects */
	int effects, sce_effects;

	/* camera lens preview: chromatic, vignette, vignette radius, fisheye */
	bool camera_lens;
	float camera_lens_params[4];
	float camera_lens_frame[4];
	bool underwater;
	float underwater_data[8][4];

	/* game compositor preview: stages, their shaders (compiled once per text) and the
	 * textures of all but the last stage */
	GPUFXNodeStage *node_stages;
	int node_num_stages;
	GPUShader *node_shaders[GPU_FX_NODE_MAX_CACHES + 1];
	bool node_failed;
	GPUTexture *node_caches[GPU_FX_NODE_MAX_CACHES];
	GPUFrameBuffer *node_fb;
	int node_frame;

	/* runtime only: Custom Filter actuators (GPU_fx_compositor_set_filter_stages) */
	GPUFXNodeStage *filter_stages;
	int filter_num_stages;
	int filter_num_before;
	GPUShader *filter_shaders[GPU_FX_FILTER_MAX];
	bool filter_failed;

	/* number of passes, needed to detect if ping pong buffer allocation is needed */
	int num_passes;

	/* we have a stencil, restore the previous state */
	bool restore_stencil;

	/* Volumetric Clouds temporal reuse, same scheme as RAS_2DFilterManager: the clouds pass
	 * output and depth of the last frame, with the view-projection they were drawn with. */
	/* output of the history stage (game TAA preview) of the last draw */
	unsigned int stage_history;
	int stage_history_w, stage_history_h;
	bool stage_history_kept;

	/* Native SSGI preview: settings, the material buffers (gbuffer attachments slot..slot+3,
	 * drawn with the objects), the trace at 1/divisor and the game's two shaders */
	GPUFXSSGISettings ssgi;
	GPUTexture *ssgi_data[4];
	GPUTexture *ssgi_trace;
	GPUShader *ssgi_trace_sh, *ssgi_image_sh;
	int ssgi_shader_slot;
	bool ssgi_failed;
	/* temporal resolve (KX_2DFilterManager::AttachTemporalResolve): ping-pong history at the trace
	 * size, the depth it was drawn with and its view-projection */
	GPUShader *ssgi_resolve_sh;
	GPUTexture *ssgi_hist[2];
	unsigned int ssgi_hist_depth;
	int ssgi_hist_cur;
	bool ssgi_hist_valid;
	bool ssgi_temporal;
	bool ssgi_no_temporal;  /* the history failed: the static trace until the slot changes */
	float ssgi_hist_persmat[4][4];
	int ssgi_frame;

	unsigned int cloud_history;
	unsigned int cloud_history_depth;
	int cloud_history_w, cloud_history_h;
	bool cloud_history_valid;
	int cloud_history_frame;
	float cloud_history_persmat[4][4];

	int vfog_frame;

	unsigned int vbuffer;
};

#if 0
/* concentric mapping, see "A Low Distortion Map Between Disk and Square" and
 * http://psgraphics.blogspot.nl/2011/01/improved-code-for-concentric-map.html */
static GPUTexture * create_concentric_sample_texture(int side)
{
	GPUTexture *tex;
	float midpoint = 0.5f * (side - 1);
	float *texels = (float *)MEM_mallocN(sizeof(float) * 2 * side * side, "concentric_tex");
	int i, j;

	for (i = 0; i < side; i++) {
		for (j = 0; j < side; j++) {
			int index = (i * side + j) * 2;
			float a = 1.0f - i / midpoint;
			float b = 1.0f - j / midpoint;
			float phi, r;
			if (a * a > b * b) {
				r = a;
				phi = (M_PI_4) * (b / a);
			}
			else {
				r = b;
				phi = M_PI_2 - (M_PI_4) * (a / b);
			}
			texels[index] = r * cos(phi);
			texels[index + 1] = r * sin(phi);
		}
	}

	tex = GPU_texture_create_1D_procedural(side * side, texels, NULL);
	MEM_freeN(texels);
	return tex;
}
#endif

static GPUTexture *create_spiral_sample_texture(int numsaples)
{
	GPUTexture *tex;
	float (*texels)[2] = MEM_mallocN(sizeof(float[2]) * numsaples, "concentric_tex");
	const float numsaples_inv = 1.0f / numsaples;
	int i;
	/* arbitrary number to ensure we don't get conciding samples every circle */
	const float spirals = 7.357;

	for (i = 0; i < numsaples; i++) {
		float r = (i + 0.5f) * numsaples_inv;
		float phi = r * spirals * (float)(2.0 * M_PI);
		texels[i][0] = r * cosf(phi);
		texels[i][1] = r * sinf(phi);
	}

	tex = GPU_texture_create_1D_procedural(numsaples, (float *)texels, NULL);
	MEM_freeN(texels);
	return tex;
}

/* generate a new FX compositor */
GPUFX *GPU_fx_compositor_create(void)
{
	GPUFX *fx = MEM_callocN(sizeof(GPUFX), "GPUFX compositor");

	glGenBuffers(1, &fx->vbuffer);
	glBindBuffer(GL_ARRAY_BUFFER, fx->vbuffer);
	glBufferData(GL_ARRAY_BUFFER, 16 * sizeof(float), NULL, GL_STATIC_DRAW);
	glBufferSubData(GL_ARRAY_BUFFER, 0, 8 * sizeof(float), fullscreencos);
	glBufferSubData(GL_ARRAY_BUFFER, 8 * sizeof(float), 8 * sizeof(float), fullscreenuvs);
	glBindBuffer(GL_ARRAY_BUFFER, 0);

	return fx;
}

static void cleanup_fx_dof_buffers(GPUFX *fx)
{
	if (fx->dof_near_coc_blurred_buffer) {
		GPU_texture_free(fx->dof_near_coc_blurred_buffer);
		fx->dof_near_coc_blurred_buffer = NULL;
	}
	if (fx->dof_near_coc_buffer) {
		GPU_texture_free(fx->dof_near_coc_buffer);
		fx->dof_near_coc_buffer = NULL;
	}
	if (fx->dof_near_coc_final_buffer) {
		GPU_texture_free(fx->dof_near_coc_final_buffer);
		fx->dof_near_coc_final_buffer = NULL;
	}

	if (fx->dof_half_downsampled_near) {
		GPU_texture_free(fx->dof_half_downsampled_near);
		fx->dof_half_downsampled_near = NULL;
	}
	if (fx->dof_half_downsampled_far) {
		GPU_texture_free(fx->dof_half_downsampled_far);
		fx->dof_half_downsampled_far = NULL;
	}
	if (fx->dof_nearfar_coc) {
		GPU_texture_free(fx->dof_nearfar_coc);
		fx->dof_nearfar_coc = NULL;
	}
	if (fx->dof_near_blur) {
		GPU_texture_free(fx->dof_near_blur);
		fx->dof_near_blur = NULL;
	}
	if (fx->dof_far_blur) {
		GPU_texture_free(fx->dof_far_blur);
		fx->dof_far_blur = NULL;
	}
}

static void gpu_fx_ssgi_free_buffers(GPUFX *fx)
{
	for (int i = 0; i < 4; i++) {
		if (fx->ssgi_data[i]) {
			GPU_framebuffer_texture_detach(fx->ssgi_data[i]);
			GPU_texture_free(fx->ssgi_data[i]);
			fx->ssgi_data[i] = NULL;
		}
	}
	if (fx->ssgi_trace) {
		GPU_framebuffer_texture_detach(fx->ssgi_trace);
		GPU_texture_free(fx->ssgi_trace);
		fx->ssgi_trace = NULL;
	}
	for (int i = 0; i < 2; i++) {
		if (fx->ssgi_hist[i]) {
			GPU_framebuffer_texture_detach(fx->ssgi_hist[i]);
			GPU_texture_free(fx->ssgi_hist[i]);
			fx->ssgi_hist[i] = NULL;
		}
	}
	if (fx->ssgi_hist_depth) {
		glDeleteTextures(1, &fx->ssgi_hist_depth);
		fx->ssgi_hist_depth = 0;
	}
	fx->ssgi_hist_valid = false;
}

static void gpu_fx_ssgi_free_shaders(GPUFX *fx)
{
	if (fx->ssgi_trace_sh) {
		GPU_shader_free(fx->ssgi_trace_sh);
		fx->ssgi_trace_sh = NULL;
	}
	if (fx->ssgi_image_sh) {
		GPU_shader_free(fx->ssgi_image_sh);
		fx->ssgi_image_sh = NULL;
	}
	if (fx->ssgi_resolve_sh) {
		GPU_shader_free(fx->ssgi_resolve_sh);
		fx->ssgi_resolve_sh = NULL;
	}
	fx->ssgi_temporal = false;
	fx->ssgi_hist_valid = false;
	fx->ssgi_shader_slot = 0;
}

static void cleanup_fx_gl_data(GPUFX *fx, bool do_fbo)
{
	if (fx->color_buffer) {
		GPU_framebuffer_texture_detach(fx->color_buffer);
		GPU_texture_free(fx->color_buffer);
		fx->color_buffer = NULL;
	}

	if (fx->color_buffer_sec) {
		GPU_framebuffer_texture_detach(fx->color_buffer_sec);
		GPU_texture_free(fx->color_buffer_sec);
		fx->color_buffer_sec = NULL;
	}

	if (fx->depth_buffer) {
		GPU_framebuffer_texture_detach(fx->depth_buffer);
		GPU_texture_free(fx->depth_buffer);
		fx->depth_buffer = NULL;
	}

	if (fx->depth_buffer_xray) {
		GPU_framebuffer_texture_detach(fx->depth_buffer_xray);
		GPU_texture_free(fx->depth_buffer_xray);
		fx->depth_buffer_xray = NULL;
	}

	if (fx->cloud_history) {
		glDeleteTextures(1, &fx->cloud_history);
		glDeleteTextures(1, &fx->cloud_history_depth);
		fx->cloud_history = fx->cloud_history_depth = 0;
		fx->cloud_history_w = fx->cloud_history_h = 0;
	}
	fx->cloud_history_valid = false;

	if (fx->stage_history) {
		glDeleteTextures(1, &fx->stage_history);
		fx->stage_history = 0;
		fx->stage_history_w = fx->stage_history_h = 0;
	}
	gpu_fx_ssgi_free_buffers(fx);
	fx->stage_history_kept = false;

	cleanup_fx_dof_buffers(fx);

	if (fx->ssao_spiral_samples_tex) {
		GPU_texture_free(fx->ssao_spiral_samples_tex);
		fx->ssao_spiral_samples_tex = NULL;
	}

	if (fx->jitter_buffer && do_fbo) {
		GPU_texture_free(fx->jitter_buffer);
		fx->jitter_buffer = NULL;
	}

	if (fx->gbuffer && do_fbo) {
		GPU_framebuffer_free(fx->gbuffer);
		fx->gbuffer = NULL;
	}
}

static void gpu_fx_node_free_caches(GPUFX *fx)
{
	for (int i = 0; i < GPU_FX_NODE_MAX_CACHES; i++) {
		if (fx->node_caches[i]) {
			GPU_framebuffer_texture_detach(fx->node_caches[i]);
			GPU_texture_free(fx->node_caches[i]);
			fx->node_caches[i] = NULL;
		}
	}
}

static void gpu_fx_node_free_gl(GPUFX *fx)
{
	for (int i = 0; i <= GPU_FX_NODE_MAX_CACHES; i++) {
		if (fx->node_shaders[i]) {
			GPU_shader_free(fx->node_shaders[i]);
			fx->node_shaders[i] = NULL;
		}
	}
	gpu_fx_node_free_caches(fx);
	if (fx->node_fb) {
		GPU_framebuffer_free(fx->node_fb);
		fx->node_fb = NULL;
	}
	fx->node_failed = false;
}

void GPU_fx_node_stages_free(GPUFXNodeStage *stages, int num_stages)
{
	if (!stages) {
		return;
	}
	for (int i = 0; i < num_stages; i++) {
		MEM_SAFE_FREE(stages[i].shader);
		MEM_SAFE_FREE(stages[i].uniforms);
	}
	MEM_freeN(stages);
}

void GPU_fx_compositor_set_node_stages(GPUFX *fx, GPUFXNodeStage *stages, int num_stages)
{
	if (stages && num_stages > GPU_FX_NODE_MAX_CACHES + 1) {
		GPU_fx_node_stages_free(stages, num_stages);
		stages = NULL;
	}
	if (!stages) {
		num_stages = 0;
	}
	/* Same shaders: keep the compiled ones, only the uniform values change. */
	bool same = stages && fx->node_stages && num_stages == fx->node_num_stages;
	for (int i = 0; same && i < num_stages; i++) {
		same = STREQ(stages[i].shader, fx->node_stages[i].shader) &&
		       stages[i].mipmap == fx->node_stages[i].mipmap;
	}
	if (!same) {
		gpu_fx_node_free_gl(fx);
	}
	GPU_fx_node_stages_free(fx->node_stages, fx->node_num_stages);
	fx->node_stages = stages;
	fx->node_num_stages = num_stages;
}

static void gpu_fx_filter_free_gl(GPUFX *fx)
{
	for (int i = 0; i < GPU_FX_FILTER_MAX; i++) {
		if (fx->filter_shaders[i]) {
			GPU_shader_free(fx->filter_shaders[i]);
			fx->filter_shaders[i] = NULL;
		}
	}
	fx->filter_failed = false;
}

void GPU_fx_compositor_set_filter_stages(GPUFX *fx, GPUFXNodeStage *stages, int num_stages, int num_before_lens)
{
	if (num_stages > GPU_FX_FILTER_MAX) {
		/* the game runs them all; the preview keeps the first ones in pass order */
		for (int i = GPU_FX_FILTER_MAX; i < num_stages; i++) {
			MEM_SAFE_FREE(stages[i].shader);
			MEM_SAFE_FREE(stages[i].uniforms);
		}
		num_stages = GPU_FX_FILTER_MAX;
	}
	CLAMP(num_before_lens, 0, num_stages);
	bool same = stages && fx->filter_stages && num_stages == fx->filter_num_stages;
	for (int i = 0; same && i < num_stages; i++) {
		same = STREQ(stages[i].shader, fx->filter_stages[i].shader);
	}
	if (!same) {
		gpu_fx_filter_free_gl(fx);
	}
	GPU_fx_node_stages_free(fx->filter_stages, fx->filter_num_stages);
	fx->filter_stages = stages;
	fx->filter_num_stages = num_stages;
	fx->filter_num_before = num_before_lens;
}

/* Vertex stage of the game's 2D Filters (RAS_VertexShader2DFilter.glsl) for the compositor
 * fragment shaders, which read texCoordVarying with USE_CORE_PROFILE. */
static const char *gpu_fx_node_vert =
        "out vec2 texCoordVarying;\n"
        "void main()\n"
        "{\n"
        "\ttexCoordVarying = gl_MultiTexCoord0.xy;\n"
        "#ifndef USE_CORE_PROFILE\n"
        "\tgl_TexCoord[0] = gl_MultiTexCoord0;\n"
        "#endif\n"
        "\tgl_Position = gl_Vertex;\n"
        "}\n";

/* Compiles the stage shaders once; false when one fails (the preview stays off until the
 * tree changes, so a broken shader is not rebuilt on every redraw). */
static bool gpu_fx_node_prepare(GPUFX *fx)
{
	if (fx->node_num_stages == 0 || fx->node_failed) {
		return false;
	}
	for (int i = 0; i < fx->node_num_stages; i++) {
		if (!fx->node_shaders[i]) {
			fx->node_shaders[i] = GPU_shader_create(gpu_fx_node_vert, fx->node_stages[i].shader, NULL, NULL,
			                                        "#define USE_CORE_PROFILE\n", 0, 0, 0);
			if (!fx->node_shaders[i]) {
				fprintf(stderr, "Compositing preview: stage %d shader failed\n", i);
				gpu_fx_node_free_gl(fx);
				fx->node_failed = true;
				return false;
			}
		}
	}
	return true;
}

/* Like the compositor: a filter that fails to compile turns the filter preview off (it is not
 * rebuilt on every redraw) until a shader text changes. The game skips only the broken one. */
static bool gpu_fx_filter_prepare(GPUFX *fx)
{
	if (fx->filter_num_stages == 0 || fx->filter_failed) {
		return false;
	}
	for (int i = 0; i < fx->filter_num_stages; i++) {
		if (!fx->filter_shaders[i]) {
			fx->filter_shaders[i] = GPU_shader_create(gpu_fx_node_vert, fx->filter_stages[i].shader, NULL, NULL,
			                                          NULL, 0, 0, 0);
			if (!fx->filter_shaders[i]) {
				fprintf(stderr, "2D Filters preview: filter %d shader failed\n", i);
				gpu_fx_filter_free_gl(fx);
				fx->filter_failed = true;
				return false;
			}
		}
	}
	return true;
}

/* Binds a stage shader with the game's 2D filter uniforms (RAS_2DFilter::BindUniforms) that make
 * sense without a running game: time stays at the first frame. */
static void gpu_fx_stage_bind(GPUFX *fx, GPUShader *sh, const GPUFXNodeStage *stage, GPUTexture *src,
                              float viewmat[4][4], float projmat[4][4], int frame)
{
	int slot = 0;
	char name[32];

	GPU_shader_bind(sh);
	GPU_texture_bind(src, slot++);
	GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, "bgl_RenderedTexture"), src);
	GPU_texture_bind(fx->depth_buffer, slot++);
	GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
	GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, "bgl_DepthTexture"), fx->depth_buffer);
	for (int k = 0; k < stage->num_caches; k++) {
		GPUTexture *tex = fx->node_caches[stage->caches[k]];
		if (!tex) {
			continue;
		}
		BLI_snprintf(name, sizeof(name), "comp_cache%d", stage->caches[k]);
		GPU_texture_bind(tex, slot++);
		GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, name), tex);
	}
	if (stage->history && fx->stage_history) {
		glActiveTexture(GL_TEXTURE0 + slot);
		glBindTexture(GL_TEXTURE_2D, fx->stage_history);
		glActiveTexture(GL_TEXTURE0);
		GPU_shader_uniform_int(sh, GPU_shader_get_uniform(sh, "ge_TAAHistory"), slot++);
	}
	const float w = (float)fx->gbuffer_dim[0], h = (float)fx->gbuffer_dim[1];
	GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "bgl_RenderedTextureWidth"), 1, 1, &w);
	GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "bgl_RenderedTextureHeight"), 1, 1, &h);
	glUniformMatrix4fv(GPU_shader_get_uniform(sh, "bgl_ProjectionMatrix"), 1, GL_FALSE, (float *)projmat);
	GPU_shader_uniform_int(sh, GPU_shader_get_uniform(sh, "bgl_Frame"), frame);
	{
		float m[4][4], offsets[18];
		const float res[2] = {w, h};
		const float zero = 0.0f;
		glUniformMatrix4fv(GPU_shader_get_uniform(sh, "bgl_ViewMatrix"), 1, GL_FALSE, (float *)viewmat);
		invert_m4_m4(m, viewmat);
		glUniformMatrix4fv(GPU_shader_get_uniform(sh, "bgl_InverseViewMatrix"), 1, GL_FALSE, (float *)m);
		invert_m4_m4(m, projmat);
		glUniformMatrix4fv(GPU_shader_get_uniform(sh, "bgl_InverseProjectionMatrix"), 1, GL_FALSE, (float *)m);
		GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "bgl_Resolution"), 2, 1, res);
		/* RAS_2DFilter::ComputeTextureOffsets: the 3x3 neighbour offsets of one pixel */
		for (int i = 0; i < 3; i++) {
			for (int j = 0; j < 3; j++) {
				offsets[((i * 3) + j) * 2 + 0] = (float)(i - 1) / w;
				offsets[((i * 3) + j) * 2 + 1] = (float)(j - 1) / h;
			}
		}
		GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "bgl_TextureCoordinateOffset"), 2, 9, offsets);
		GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "bgl_Time"), 1, 1, &zero);
	}
	for (int u = 0; u < stage->num_uniforms; u++) {
		const GPUFXNodeUniform *nu = &stage->uniforms[u];
		if (nu->is_int) {
			GPU_shader_uniform_int(sh, GPU_shader_get_uniform(sh, nu->name), nu->ivalue);
		}
		else if (nu->size == 16) {
			glUniformMatrix4fv(GPU_shader_get_uniform(sh, nu->name), 1, GL_FALSE, nu->value);
		}
		else {
			GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, nu->name), nu->size, 1, nu->value);
		}
	}
}

static void gpu_fx_node_bind_stage(GPUFX *fx, int index, GPUTexture *src, float viewmat[4][4], float projmat[4][4])
{
	gpu_fx_stage_bind(fx, fx->node_shaders[index], &fx->node_stages[index], src, viewmat, projmat, fx->node_frame);
}

static void gpu_fx_stage_unbind(GPUFX *fx, const GPUFXNodeStage *stage, GPUTexture *src)
{
	if (stage->history) {
		/* the unit right after the depth and the caches (gpu_fx_stage_bind) */
		glActiveTexture(GL_TEXTURE0 + 2 + stage->num_caches);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE0);
	}
	for (int k = 0; k < stage->num_caches; k++) {
		if (fx->node_caches[stage->caches[k]]) {
			GPU_texture_unbind(fx->node_caches[stage->caches[k]]);
		}
	}
	GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
	GPU_texture_unbind(fx->depth_buffer);
	GPU_texture_unbind(src);
}

/* Draws the cache stages into their own textures, like the game's comp_cache passes; false
 * when the textures could not be made (the last stage then reads nothing for them). */
static bool gpu_fx_node_draw_caches(GPUFX *fx, GPUTexture *src, float viewmat[4][4], float projmat[4][4])
{
	char err_out[256];
	const int w = fx->gbuffer_dim[0], h = fx->gbuffer_dim[1];
	const int num_caches = fx->node_num_stages - 1;
	if (num_caches <= 0) {
		return true;
	}
	if (!fx->node_fb && !(fx->node_fb = GPU_framebuffer_create())) {
		return false;
	}
	for (int i = 0; i < num_caches; i++) {
		GPUTexture *tex = fx->node_caches[i];
		if (tex && (GPU_texture_width(tex) != w || GPU_texture_height(tex) != h)) {
			gpu_fx_node_free_caches(fx);
			i = -1;  /* sizes changed: make them all again */
			continue;
		}
		if (!tex && !(fx->node_caches[i] = GPU_texture_create_2D(w, h, NULL, GPU_HDR_HALF_FLOAT, err_out)) &&
		    !(fx->node_caches[i] = GPU_texture_create_2D(w, h, NULL, GPU_HDR_NONE, err_out)))
		{
			gpu_fx_node_free_caches(fx);
			return false;
		}
	}
	for (int i = 0; i < num_caches; i++) {
		GPUTexture *tex = fx->node_caches[i];
		if (!GPU_framebuffer_texture_attach(fx->node_fb, tex, 0, err_out)) {
			gpu_fx_node_free_caches(fx);
			return false;
		}
		GPU_texture_bind_as_framebuffer(tex);
		gpu_fx_node_bind_stage(fx, i, src, viewmat, projmat);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		gpu_fx_stage_unbind(fx, &fx->node_stages[i], src);
		GPU_framebuffer_texture_unbind(fx->node_fb, tex);
		GPU_framebuffer_texture_detach(tex);
		if (fx->node_stages[i].mipmap) {
			GPU_texture_bind(tex, 0);
			GPU_texture_generate_mipmap(tex);
			GPU_texture_filter_mode(tex, false, true, true);
			GPU_texture_unbind(tex);
		}
	}
	return true;
}

/* destroy a text compositor */
void GPU_fx_compositor_destroy(GPUFX *fx)
{
	cleanup_fx_gl_data(fx, true);
	gpu_fx_node_free_gl(fx);
	GPU_fx_node_stages_free(fx->node_stages, fx->node_num_stages);
	gpu_fx_filter_free_gl(fx);
	GPU_fx_node_stages_free(fx->filter_stages, fx->filter_num_stages);
	gpu_fx_ssgi_free_shaders(fx);
	glDeleteBuffers(1, &fx->vbuffer);
	MEM_freeN(fx);
}

void GPU_fx_compositor_set_camera_lens(GPUFX *fx, const float params[4], const float frame[4])
{
	/* Only something to draw when one of the values does anything (same test as the game). */
	fx->camera_lens = params && (params[0] > 0.0f || params[1] > 0.0f || params[3] != 0.0f);
	if (fx->camera_lens) {
		copy_v4_v4(fx->camera_lens_params, params);
		/* In pixels; turned into uv of the buffer in the pass, from its real size. */
		zero_v4(fx->camera_lens_frame);
		if (frame && frame[2] > 0.0f && frame[3] > 0.0f) {
			copy_v4_v4(fx->camera_lens_frame, frame);
		}
	}
}

/* data = the 8 vec4 of RAS_Underwater2DFilter.glsl (view_inverse, surface, color, ...); NULL = outside. */
void GPU_fx_compositor_set_underwater(GPUFX *fx, const float data[8][4])
{
	fx->underwater = (data != NULL);
	if (data) {
		memcpy(fx->underwater_data, data, sizeof(fx->underwater_data));
	}
}

void GPU_fx_compositor_set_ssgi(GPUFX *fx, const GPUFXSSGISettings *settings)
{
	if (!settings || settings->slot < 1 || settings->slot > 4 || !settings->trace_shader ||
	    !settings->image_shader)
	{
		fx->ssgi.slot = 0;
		return;
	}
	if (settings->slot != fx->ssgi_shader_slot) {
		gpu_fx_ssgi_free_shaders(fx);
		fx->ssgi_failed = false;
		fx->ssgi_no_temporal = false;
	}
	/* other rays, radius... : the history no longer matches (the game rebuilds its filters) */
	if (fx->ssgi.divisor != settings->divisor ||
	    memcmp(fx->ssgi.params, settings->params, sizeof(fx->ssgi.params)) != 0 ||
	    memcmp(fx->ssgi.display, settings->display, sizeof(fx->ssgi.display)) != 0)
	{
		fx->ssgi_hist_valid = false;
	}
	fx->ssgi = *settings;
	CLAMP(fx->ssgi.divisor, 1, 4);
}

/* Compiles the game's two passes for the current slot; a failure keeps the preview off until
 * the slot changes (it is not rebuilt on every redraw). */
static bool gpu_fx_ssgi_prepare(GPUFX *fx)
{
	if (!fx->ssgi.slot || fx->ssgi_failed || !GLEW_VERSION_3_0) {
		return false;
	}
	if (!fx->ssgi_trace_sh) {
		char defines[64];
		/* bgl_DataTextures[0] is the first attachment after the color (KX_2DFilterManager) */
		/* the game: per frame ray rotation only with the temporal resolve (float targets), which
		 * needs a copy of the depth here; without it the trace is the static one */
		fx->ssgi_temporal = false;
#ifdef GL_VERSION_4_3
		if (fx->ssgi.resolve_shader && !fx->ssgi_no_temporal && (GLEW_VERSION_4_3 || GLEW_ARB_copy_image)) {
			fx->ssgi_resolve_sh = GPU_shader_create(gpu_fx_node_vert, fx->ssgi.resolve_shader, NULL, NULL,
			                                        "#define TEMPORAL_ALPHA 0.1\n", 0, 0, 0);
			fx->ssgi_temporal = fx->ssgi_resolve_sh != NULL;
		}
#endif
		BLI_snprintf(defines, sizeof(defines), "#define SSGI_SLOT %d\n%s", fx->ssgi.slot - 1,
		             fx->ssgi_temporal ? "#define SSGI_TEMPORAL\n" : "");
		fx->ssgi_trace_sh = GPU_shader_create(gpu_fx_node_vert, fx->ssgi.trace_shader, NULL, NULL, defines, 0, 0, 0);
		BLI_snprintf(defines, sizeof(defines), "#define SSGI_SLOT %d\n", fx->ssgi.slot - 1);
		fx->ssgi_image_sh = GPU_shader_create(gpu_fx_node_vert, fx->ssgi.image_shader, NULL, NULL, defines, 0, 0, 0);
		fx->ssgi_shader_slot = fx->ssgi.slot;
		if (!fx->ssgi_trace_sh || !fx->ssgi_image_sh) {
			fprintf(stderr, "SSGI preview: shader failed\n");
			gpu_fx_ssgi_free_shaders(fx);
			fx->ssgi_shader_slot = fx->ssgi.slot;
			fx->ssgi_failed = true;
			return false;
		}
	}
	return true;
}

/* The 4 material buffers at the frame size and the trace at 1/divisor (half float: the game
 * falls back to 8 bit only without float targets). */
static bool gpu_fx_ssgi_buffers(GPUFX *fx, int w, int h, char err_out[256])
{
	const int tw = max_ii(1, w / fx->ssgi.divisor), th = max_ii(1, h / fx->ssgi.divisor);
	if (fx->ssgi_data[0] && (GPU_texture_width(fx->ssgi_data[0]) != w || GPU_texture_height(fx->ssgi_data[0]) != h ||
	                         GPU_texture_width(fx->ssgi_trace) != tw || GPU_texture_height(fx->ssgi_trace) != th))
	{
		gpu_fx_ssgi_free_buffers(fx);
	}
	if (!fx->ssgi_data[0]) {
		for (int i = 0; i < 4; i++) {
			if (!(fx->ssgi_data[i] = GPU_texture_create_2D(w, h, NULL, GPU_HDR_HALF_FLOAT, err_out))) {
				gpu_fx_ssgi_free_buffers(fx);
				return false;
			}
		}
		if (!(fx->ssgi_trace = GPU_texture_create_2D(tw, th, NULL, GPU_HDR_HALF_FLOAT, err_out))) {
			gpu_fx_ssgi_free_buffers(fx);
			return false;
		}
	}
	/* without history the trace is shown as it is (no temporal: a failure is not fatal) */
	for (int i = 0; i < 2 && fx->ssgi_temporal; i++) {
		if (!fx->ssgi_hist[i]) {
			fx->ssgi_hist[i] = GPU_texture_create_2D(tw, th, NULL, GPU_HDR_HALF_FLOAT, NULL);
			fx->ssgi_hist_valid = false;
		}
	}
	return true;
}

void GPU_fx_compositor_ssgi_targets(GPUFX *fx, bool enable)
{
	if (!fx || !(fx->sce_effects & GPU_SCENEFX_SSGI) || !fx->ssgi_data[0] || !GPU_framebuffer_bound(fx->gbuffer)) {
		return;
	}
	if (enable) {
		const int slot = fx->ssgi.slot;
		GLenum bufs[8];
		for (int i = 0; i < slot + 4; i++) {
			bufs[i] = (i == 0 || i >= slot) ? GL_COLOR_ATTACHMENT0 + i : GL_NONE;
		}
		glDrawBuffers(slot + 4, bufs);
		/* every draw starts empty: alpha 0 marks a pixel without SSGI data (background, Solid
		 * objects); the index is the draw buffer's, the same as the attachment's here */
		const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
		for (int i = 0; i < 4; i++) {
			glClearBufferfv(GL_COLOR, slot + i, zero);
		}
	}
	else {
		glDrawBuffer(GL_COLOR_ATTACHMENT0);
	}
}

bool GPU_fx_compositor_initialize_passes(
        Scene *scene, GPUFX *fx, const rcti *rect, const rcti *scissor_rect,
        const GPUFXSettings *fx_settings)
{
	int w = BLI_rcti_size_x(rect), h = BLI_rcti_size_y(rect);
	char err_out[256];
	int num_passes = 0;
	char fx_flag;
	int scenefx_flag; /* int: bits derivados do World (ex. CLOUDS = 1 << 8) nao cabem em char */

	const SCENEFXSettings *scenefx_settings = &scene->scenefx_settings;

	fx->effects = 0;

	if (!GLEW_EXT_framebuffer_object)
		return false;

	if (!fx_settings && !scenefx_settings) {
		cleanup_fx_gl_data(fx, true);
		return false;
	}

	fx_flag = fx_settings->fx_flag;
	scenefx_flag = scene->scenefx_settings.scenefx_flag;

	/* disable effects if no options passed for them */
	if (!fx_settings->dof) {
		fx_flag &= ~GPU_FX_FLAG_DOF;
	}
	/* The lens preview runs as the runtime scene bit set from GPU_fx_compositor_set_camera_lens
	 * (camera view and a lens that does something), never on the View3D toggle alone. */
	fx_flag &= ~GPU_FX_FLAG_CAMERA_LENS;
	/* Same for the compositor preview: on only with stages that compiled. */
	fx_flag &= ~(GPU_FX_FLAG_NODE_COMPOSITOR | GPU_FX_FLAG_2D_FILTERS | GPU_FX_FLAG_CAMERA_DOF |
	             GPU_FX_FLAG_CAMERA_MOTION | GPU_FX_FLAG_TAA | GPU_FX_FLAG_SSGI);

	if (!scenefx_settings->bloom || !(scene->scenefx_settings.editor_render_flag & SCENE_FX_FLAG_BLOOM)) {
		scenefx_flag &= ~SCENE_FX_FLAG_BLOOM;
	}
	if (!scenefx_settings->tonemap || !(scene->scenefx_settings.editor_render_flag & SCENE_FX_FLAG_TONEMAP)) {
		scenefx_flag &= ~SCENE_FX_FLAG_TONEMAP;
	}
	if (!scenefx_settings->scatter || !(scene->scenefx_settings.editor_render_flag & SCENE_FX_FLAG_LIGHTSCATTER)) {
		scenefx_flag &= ~SCENE_FX_FLAG_LIGHTSCATTER;
	}
	if (!scenefx_settings->ssr || !(scene->scenefx_settings.editor_render_flag & SCENE_FX_FLAG_SSR)) {
		scenefx_flag &= ~SCENE_FX_FLAG_SSR;
	}
	if (!scenefx_settings->ssao || scenefx_settings->ssao->samples < 1 || !(scene->scenefx_settings.editor_render_flag & SCENE_FX_FLAG_SSAO)) {
		scenefx_flag &= ~SCENE_FX_FLAG_SSAO;
	}
	if (!(scene->scenefx_settings.editor_render_flag & SCENE_FX_FLAG_FXAA)) {
		scenefx_flag &= ~SCENE_FX_FLAG_FXAA;
	}

	/* Files saved by older engine versions can carry stray bits in
	 * scenefx_flag/editor_render_flag outside the currently defined
	 * eSCENEFXFlags range (e.g. a removed/repurposed effect slot). Such a bit
	 * is never cleared by the per-effect checks above, so scenefx_flag would
	 * stay non-zero forever even after every real filter is disabled -
	 * keeping the compositor stuck attaching buffers for zero actual passes,
	 * which hangs the GL driver. Mask down to the known bits so "no effects
	 * enabled" is reliably detected regardless of legacy file contents. */
	scenefx_flag &= (SCENE_FX_FLAG_BLOOM | SCENE_FX_FLAG_TONEMAP | SCENE_FX_FLAG_LIGHTSCATTER |
	                  SCENE_FX_FLAG_SSR | SCENE_FX_FLAG_SSAO | SCENE_FX_FLAG_FXAA);

	/* Lens Flare/Rain/Clouds mirror World > Weather directly (same World data used by
	 * the in-game filters); World.weather_editor_hide only hides them in the viewport. */
	if (scene->world && (scene->world->weather_flag & ~scene->world->weather_editor_hide & WO_WEATHER_LENSFLARE)) {
		scenefx_flag |= SCENE_FX_FLAG_LENSFLARE;
	}
	else {
		scenefx_flag &= ~SCENE_FX_FLAG_LENSFLARE;
	}

	if (scene->world && (scene->world->weather_flag & ~scene->world->weather_editor_hide & WO_WEATHER_RAIN)) {
		scenefx_flag |= SCENE_FX_FLAG_RAIN;
	}
	else {
		scenefx_flag &= ~SCENE_FX_FLAG_RAIN;
	}

	if (scene->world && ((scene->world->weather_flag & ~scene->world->weather_editor_hide & WO_WEATHER_CLOUDS) ||
	                     (scene->world->sky_layer_flag & (WO_SKY_LAYERS_ENABLE | WO_SKY_LAYERS_EDITOR_HIDE)) ==
	                         WO_SKY_LAYERS_ENABLE ||
	                     (scene->world->vcloud_flag & (WO_VCLOUDS_ENABLE | WO_VCLOUDS_EDITOR_HIDE)) ==
	                         WO_VCLOUDS_ENABLE)) {
		scenefx_flag |= SCENE_FX_FLAG_CLOUDS;
	}
	else {
		scenefx_flag &= ~SCENE_FX_FLAG_CLOUDS;
	}

	if (scene->world && (scene->world->vfog_flag & (WO_VFOG_ENABLE | WO_VFOG_EDITOR_HIDE)) == WO_VFOG_ENABLE) {
		scenefx_flag |= SCENE_FX_FLAG_VFOG;
	}
	else {
		scenefx_flag &= ~SCENE_FX_FLAG_VFOG;
	}

	if (scene->scenefx_settings.use_grain && scene->scenefx_settings.grain_strength > 0.0f &&
	    (scene->scenefx_settings.editor_render_flag & SCENE_FX_UI_GRAIN))
	{
		scenefx_flag |= SCENE_FX_FLAG_GRAIN;
	}

	/* the scene Vignette is drawn by the camera lens pass too */
	const bool screen_vignette = (scene->scenefx_settings.vignette_flag & (SCENE_VIGNETTE_USE | SCENE_VIGNETTE_EDITOR)) ==
	                             (SCENE_VIGNETTE_USE | SCENE_VIGNETTE_EDITOR);
	if (screen_vignette && !fx->camera_lens) {
		zero_v4(fx->camera_lens_params);
	}
	if (fx->camera_lens || screen_vignette) {
		scenefx_flag |= GPU_SCENEFX_CAMERA_LENS;
	}
	if (fx->underwater) {
		scenefx_flag |= GPU_SCENEFX_UNDERWATER;
	}
	if (scenefx_settings->volumetric &&
	    (scenefx_settings->volumetric_flag & (SCENE_VOLUMETRIC_USE | SCENE_VOLUMETRIC_EDITOR)) ==
	        (SCENE_VOLUMETRIC_USE | SCENE_VOLUMETRIC_EDITOR))
	{
		scenefx_flag |= GPU_SCENEFX_VOLUMETRIC;
	}
	if (gpu_fx_node_prepare(fx)) {
		scenefx_flag |= GPU_SCENEFX_NODE_COMPOSITOR;
	}
	if (gpu_fx_filter_prepare(fx)) {
		scenefx_flag |= GPU_SCENEFX_2D_FILTERS;
	}
	if (gpu_fx_ssgi_prepare(fx)) {
		scenefx_flag |= GPU_SCENEFX_SSGI;
	}

	/* The ping-pong textures are laid out according to the active pass chain.
	 * Recreate them when a scene effect is toggled so removing the final FXAA
	 * pass cannot reuse targets from the previous chain. */
	if (fx->sce_effects != scenefx_flag) {
		cleanup_fx_gl_data(fx, false);
	}

	if (!fx_flag && !scenefx_flag) {
		cleanup_fx_gl_data(fx, true);
		/* A compositor may survive after its final scene effect is disabled.
		 * Do not leave its previous frame state around: in particular,
		 * restore_stencil refers to an attribute stack push that was consumed by
		 * the preceding composite pass. */
		fx->effects = 0;
		fx->sce_effects = 0;
		fx->num_passes = 0;
		fx->restore_stencil = false;
		fx->gbuffer_dim[0] = 0;
		fx->gbuffer_dim[1] = 0;
		fx->viewsize_w = 0;
		fx->viewsize_h = 0;
		return false;
	}

	/* scissor is missing when drawing offscreen, in that case, dimensions match exactly. In opposite case
	 * add one to match viewport dimensions */
	if (scissor_rect) {
		w++;
		h++;
	}

	fx->num_passes = 0;
	/* dof really needs a ping-pong buffer to work */
	if (fx_flag & GPU_FX_FLAG_DOF)
		num_passes++;

	/* scenefx */
	if (scenefx_flag & SCENE_FX_FLAG_BLOOM)
		num_passes++;

	if (scenefx_flag & SCENE_FX_FLAG_TONEMAP)
		num_passes++;

	if (scenefx_flag & SCENE_FX_FLAG_LIGHTSCATTER)
		num_passes++;

	if (scenefx_flag & SCENE_FX_FLAG_SSR)
		num_passes++;

	if (scenefx_flag & SCENE_FX_FLAG_SSAO)
		num_passes++;

	if (scenefx_flag & SCENE_FX_FLAG_FXAA)
		num_passes++;

	if (scenefx_flag & SCENE_FX_FLAG_LENSFLARE)
		num_passes++;

	if (scenefx_flag & SCENE_FX_FLAG_RAIN)
		num_passes++;

	if (scenefx_flag & SCENE_FX_FLAG_CLOUDS)
		num_passes++;

	if (scenefx_flag & SCENE_FX_FLAG_VFOG)
		num_passes++;

	if (scenefx_flag & GPU_SCENEFX_VOLUMETRIC)
		num_passes++;

	if (scenefx_flag & GPU_SCENEFX_UNDERWATER)
		num_passes++;

	if (scenefx_flag & (SCENE_FX_FLAG_GRAIN | GPU_SCENEFX_CAMERA_LENS))
		num_passes++;

	if (scenefx_flag & GPU_SCENEFX_NODE_COMPOSITOR)
		num_passes++;
	if (scenefx_flag & GPU_SCENEFX_2D_FILTERS)
		num_passes += fx->filter_num_stages;
	if (scenefx_flag & GPU_SCENEFX_SSGI)
		num_passes++;

	if (!fx->gbuffer) {
		fx->gbuffer = GPU_framebuffer_create();

		if (!fx->gbuffer) {
			return false;
		}
	}

	/* try creating the jitter texture */
	if (!fx->jitter_buffer)
		fx->jitter_buffer = GPU_texture_create_jitter(64);

	/* check if color buffers need recreation */
	if (!fx->color_buffer || !fx->depth_buffer || w != fx->gbuffer_dim[0] || h != fx->gbuffer_dim[1]) {
		cleanup_fx_gl_data(fx, false);

		if (!(fx->color_buffer = GPU_texture_create_2D(w, h, NULL, GPU_HDR_NONE, err_out))) {
			printf(".256%s\n", err_out);
			cleanup_fx_gl_data(fx, true);
			return false;
		}

		if (!(fx->depth_buffer = GPU_texture_create_depth(w, h, true, err_out))) {
			printf("%.256s\n", err_out);
			cleanup_fx_gl_data(fx, true);
			return false;
		}
	}

	if (scenefx_flag & SCENE_FX_FLAG_SSAO) {
		if (scenefx_settings->ssao->samples != fx->ssao_sample_count_cache || !fx->ssao_spiral_samples_tex) {
			if (scenefx_settings->ssao->samples < 1)
				scenefx_settings->ssao->samples = 1;

			fx->ssao_sample_count_cache = scenefx_settings->ssao->samples;

			if (fx->ssao_spiral_samples_tex) {
				GPU_texture_free(fx->ssao_spiral_samples_tex);
			}

			fx->ssao_spiral_samples_tex = create_spiral_sample_texture(scenefx_settings->ssao->samples);
		}
	}
	else {
		if (fx->ssao_spiral_samples_tex) {
			GPU_texture_free(fx->ssao_spiral_samples_tex);
			fx->ssao_spiral_samples_tex = NULL;
		}
	}

	if (scenefx_flag & SCENE_FX_FLAG_FXAA || scenefx_flag & SCENE_FX_FLAG_LIGHTSCATTER ||
	    scenefx_flag & SCENE_FX_FLAG_LENSFLARE || scenefx_flag & SCENE_FX_FLAG_RAIN ||
	    scenefx_flag & SCENE_FX_FLAG_CLOUDS || scenefx_flag & SCENE_FX_FLAG_VFOG ||
	    scenefx_flag & GPU_SCENEFX_UNDERWATER || scenefx_flag & GPU_SCENEFX_VOLUMETRIC)
	{
		fx->viewsize_w = w;
		fx->viewsize_h = h;
	}

	/* create textures for dof effect */
	if (fx_flag & GPU_FX_FLAG_DOF) {
		bool dof_high_quality = (fx_settings->dof->high_quality != 0) &&
		                        GPU_geometry_shader_support() && GPU_instanced_drawing_support();

		/* cleanup buffers if quality setting has changed (no need to keep more buffers around than necessary ) */
		if (dof_high_quality != fx->dof_high_quality)
			cleanup_fx_dof_buffers(fx);

		if (dof_high_quality) {
			fx->dof_downsampled_w = w / 2;
			fx->dof_downsampled_h = h / 2;

			if (!fx->dof_half_downsampled_near || !fx->dof_nearfar_coc || !fx->dof_near_blur ||
			    !fx->dof_far_blur || !fx->dof_half_downsampled_far)
			{

				if (!(fx->dof_half_downsampled_near = GPU_texture_create_2D(
				      fx->dof_downsampled_w, fx->dof_downsampled_h, NULL, GPU_HDR_NONE, err_out)))
				{
					printf("%.256s\n", err_out);
					cleanup_fx_gl_data(fx, true);
					return false;
				}
				if (!(fx->dof_half_downsampled_far = GPU_texture_create_2D(
				      fx->dof_downsampled_w, fx->dof_downsampled_h, NULL, GPU_HDR_NONE, err_out)))
				{
					printf("%.256s\n", err_out);
					cleanup_fx_gl_data(fx, true);
					return false;
				}
				if (!(fx->dof_nearfar_coc = GPU_texture_create_2D_procedural(
				      fx->dof_downsampled_w, fx->dof_downsampled_h, NULL, false, false, err_out)))
				{
					printf("%.256s\n", err_out);
					cleanup_fx_gl_data(fx, true);
					return false;
				}


				if (!(fx->dof_near_blur = GPU_texture_create_2D(
				    fx->dof_downsampled_w, fx->dof_downsampled_h, NULL, GPU_HDR_HALF_FLOAT, err_out)))
				{
					printf("%.256s\n", err_out);
					cleanup_fx_gl_data(fx, true);
					return false;
				}

				if (!(fx->dof_far_blur = GPU_texture_create_2D(
				    fx->dof_downsampled_w, fx->dof_downsampled_h, NULL, GPU_HDR_HALF_FLOAT, err_out)))
				{
					printf("%.256s\n", err_out);
					cleanup_fx_gl_data(fx, true);
					return false;
				}
			}
		}
		else {
			fx->dof_downsampled_w = w / 4;
			fx->dof_downsampled_h = h / 4;

			if (!fx->dof_near_coc_buffer || !fx->dof_near_coc_blurred_buffer || !fx->dof_near_coc_final_buffer) {

				if (!(fx->dof_near_coc_buffer = GPU_texture_create_2D(
				          fx->dof_downsampled_w, fx->dof_downsampled_h, NULL, GPU_HDR_NONE, err_out)))
				{
					printf("%.256s\n", err_out);
					cleanup_fx_gl_data(fx, true);
					return false;
				}
				if (!(fx->dof_near_coc_blurred_buffer = GPU_texture_create_2D(
				          fx->dof_downsampled_w, fx->dof_downsampled_h, NULL, GPU_HDR_NONE, err_out)))
				{
					printf("%.256s\n", err_out);
					cleanup_fx_gl_data(fx, true);
					return false;
				}
				if (!(fx->dof_near_coc_final_buffer = GPU_texture_create_2D(
				          fx->dof_downsampled_w, fx->dof_downsampled_h, NULL, GPU_HDR_NONE, err_out)))
				{
					printf("%.256s\n", err_out);
					cleanup_fx_gl_data(fx, true);
					return false;
				}
			}
		}

		fx->dof_high_quality = dof_high_quality;
	}
	else {
		/* cleanup unnecessary buffers */
		cleanup_fx_dof_buffers(fx);
	}

	/* we need to pass data between shader stages, allocate an extra color buffer */
	if (num_passes > 1) {
		if (!fx->color_buffer_sec) {
			if (!(fx->color_buffer_sec = GPU_texture_create_2D(w, h, NULL, GPU_HDR_NONE, err_out))) {
				printf(".256%s\n", err_out);
				cleanup_fx_gl_data(fx, true);
				return false;
			}
		}
	}
	else {
		if (fx->color_buffer_sec) {
			GPU_framebuffer_texture_detach(fx->color_buffer_sec);
			GPU_texture_free(fx->color_buffer_sec);
			fx->color_buffer_sec = NULL;
		}
	}

	/* bind the buffers */

	/* first depth buffer, because system assumes read/write buffers */
	if (!GPU_framebuffer_texture_attach(fx->gbuffer, fx->depth_buffer, 0, err_out))
		printf("%.256s\n", err_out);

	if (!GPU_framebuffer_texture_attach(fx->gbuffer, fx->color_buffer, 0, err_out))
		printf("%.256s\n", err_out);


	if (scenefx_flag & GPU_SCENEFX_SSGI) {
		/* the material buffers go to their slots (the composite pass detaches them); the pass
		 * count above already has the composition, so a failure here draws a plain copy */
		if (gpu_fx_ssgi_buffers(fx, w, h, err_out)) {
			for (int i = 0; i < 4; i++) {
				if (!GPU_framebuffer_texture_attach(fx->gbuffer, fx->ssgi_data[i], fx->ssgi.slot + i, err_out)) {
					/* without all 4 the composition only copies (gpu_fx_ssgi_draw) */
					printf("%.256s\n", err_out);
					gpu_fx_ssgi_free_buffers(fx);
					break;
				}
			}
		}
	}
	else {
		gpu_fx_ssgi_free_buffers(fx);
	}
	if (!GPU_framebuffer_check_valid(fx->gbuffer, err_out))
		printf("%.256s\n", err_out);

	GPU_texture_bind_as_framebuffer(fx->color_buffer);

	/* enable scissor test. It's needed to ensure sculpting works correctly */
	if (scissor_rect) {
		int w_sc = BLI_rcti_size_x(scissor_rect) + 1;
		int h_sc = BLI_rcti_size_y(scissor_rect) + 1;
		glPushAttrib(GL_SCISSOR_BIT);
		glEnable(GL_SCISSOR_TEST);
		glScissor(scissor_rect->xmin - rect->xmin, scissor_rect->ymin - rect->ymin,
		          w_sc, h_sc);
		fx->restore_stencil = true;
	}
	else {
		fx->restore_stencil = false;
	}

	fx->effects = fx_flag;
	fx->sce_effects = scenefx_flag;

	if (fx_settings)
		fx->settings = *fx_settings;
	fx->gbuffer_dim[0] = w;
	fx->gbuffer_dim[1] = h;

	fx->num_passes = num_passes;

	return true;
}

static void gpu_fx_bind_render_target(int *passes_left, GPUFX *fx, struct GPUOffScreen *ofs, GPUTexture *target)
{
	if ((*passes_left)-- == 1) {
		GPU_framebuffer_texture_unbind(fx->gbuffer, NULL);
		if (ofs) {
			GPU_offscreen_bind(ofs, false);
		}
		else
			GPU_framebuffer_restore();
	}
	else {
		/* bind the ping buffer to the color buffer */
		GPU_framebuffer_texture_attach(fx->gbuffer, target, 0, NULL);
	}
}

/* Keeps what the history stage just drew (bound frame buffer, viewport vp) for the next draw. */
static void gpu_fx_stage_history_keep(GPUFX *fx, const int vp[4])
{
	fx->stage_history_kept = false;
	if (vp[2] != fx->gbuffer_dim[0] || vp[3] != fx->gbuffer_dim[1]) {
		return;
	}
	/* a partial redraw drew only its scissor: the rest is not this draw's image */
	if (glIsEnabled(GL_SCISSOR_TEST)) {
		int sc[4];
		glGetIntegerv(GL_SCISSOR_BOX, sc);
		if (sc[0] > vp[0] || sc[1] > vp[1] || sc[0] + sc[2] < vp[0] + vp[2] || sc[1] + sc[3] < vp[1] + vp[3]) {
			return;
		}
	}
	if (!fx->stage_history || fx->stage_history_w != vp[2] || fx->stage_history_h != vp[3]) {
		if (!fx->stage_history) {
			glGenTextures(1, &fx->stage_history);
		}
		glBindTexture(GL_TEXTURE_2D, fx->stage_history);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, vp[2], vp[3], 0, GL_RGBA, GL_FLOAT, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		fx->stage_history_w = vp[2];
		fx->stage_history_h = vp[3];
	}
	/* the scissor of a partial redraw does not limit the copy */
	glBindTexture(GL_TEXTURE_2D, fx->stage_history);
	glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, vp[0], vp[1], vp[2], vp[3]);
	glBindTexture(GL_TEXTURE_2D, 0);
	fx->stage_history_kept = true;
}

bool GPU_fx_compositor_history_kept(const GPUFX *fx)
{
	return fx && fx->stage_history_kept;
}

/* Custom Filter stages [from, to) as ping-pong passes, each reading the previous result. */
static void gpu_fx_filter_draw(GPUFX *fx, int from, int to, int *passes_left, struct GPUOffScreen *ofs,
                               GPUTexture **src, GPUTexture **target, float viewmat[4][4], float projmat[4][4])
{
	for (int i = from; i < to; i++) {
		const bool history = fx->filter_stages[i].history;
		gpu_fx_stage_bind(fx, fx->filter_shaders[i], &fx->filter_stages[i], *src, viewmat, projmat, fx->node_frame);
		gpu_fx_bind_render_target(passes_left, fx, ofs, *target);
		int vp[4];
		if (history) {
			/* the window origin of the target (the region when this is the last pass) */
			glGetIntegerv(GL_VIEWPORT, vp);
			const float origin[2] = {(float)vp[0], (float)vp[1]};
			GPU_shader_uniform_vector(fx->filter_shaders[i], GPU_shader_get_uniform(fx->filter_shaders[i], "ge_FragOrigin"),
			                          2, 1, origin);
		}
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		if (history) {
			gpu_fx_stage_history_keep(fx, vp);
		}
		gpu_fx_stage_unbind(fx, &fx->filter_stages[i], *src);
		/* may not be attached, in that case this just returns */
		if (*target) {
			GPU_framebuffer_texture_detach(*target);
			if (ofs) {
				GPU_offscreen_bind(ofs, false);
			}
			else {
				GPU_framebuffer_restore();
			}
		}
		SWAP(GPUTexture *, *target, *src);
	}
}

void GPU_fx_compositor_setup_XRay_pass(GPUFX *fx, bool do_xray)
{
	char err_out[256];

	if (do_xray) {
		if (!fx->depth_buffer_xray &&
		    !(fx->depth_buffer_xray = GPU_texture_create_depth(fx->gbuffer_dim[0], fx->gbuffer_dim[1], true, err_out)))
		{
			printf("%.256s\n", err_out);
			cleanup_fx_gl_data(fx, true);
			return;
		}
	}
	else {
		if (fx->depth_buffer_xray) {
			GPU_framebuffer_texture_detach(fx->depth_buffer_xray);
			GPU_texture_free(fx->depth_buffer_xray);
			fx->depth_buffer_xray = NULL;
		}
		return;
	}

	GPU_framebuffer_texture_detach(fx->depth_buffer);

	/* first depth buffer, because system assumes read/write buffers */
	if (!GPU_framebuffer_texture_attach(fx->gbuffer, fx->depth_buffer_xray, 0, err_out))
		printf("%.256s\n", err_out);
}


void GPU_fx_compositor_XRay_resolve(GPUFX *fx)
{
	GPUShader *depth_resolve_shader;
	GPU_framebuffer_texture_detach(fx->depth_buffer_xray);

	/* attach regular framebuffer */
	GPU_framebuffer_texture_attach(fx->gbuffer, fx->depth_buffer, 0, NULL);

	/* full screen quad where we will always write to depth buffer */
	glPushAttrib(GL_DEPTH_BUFFER_BIT | GL_SCISSOR_BIT);
	glDepthFunc(GL_ALWAYS);
	/* disable scissor from sculpt if any */
	glDisable(GL_SCISSOR_TEST);
	/* disable writing to color buffer, it's depth only pass */
	glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);

	/* set up quad buffer */
	glBindBuffer(GL_ARRAY_BUFFER, fx->vbuffer);
	glVertexPointer(2, GL_FLOAT, 0, NULL);
	glTexCoordPointer(2, GL_FLOAT, 0, ((GLubyte *)NULL + 8 * sizeof(float)));
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);

	depth_resolve_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_DEPTH_RESOLVE, false);

	if (depth_resolve_shader) {
		GPUDepthResolveInterface *interface = GPU_shader_get_interface(depth_resolve_shader);

		GPU_shader_bind(depth_resolve_shader);

		GPU_texture_bind(fx->depth_buffer_xray, 0);
		GPU_texture_filter_mode(fx->depth_buffer_xray, false, true, false);
		GPU_shader_uniform_texture(depth_resolve_shader, interface->depth_uniform, fx->depth_buffer_xray);

		/* draw */
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

		/* disable bindings */
		GPU_texture_filter_mode(fx->depth_buffer_xray, true, false, false);
		GPU_texture_unbind(fx->depth_buffer_xray);

		GPU_shader_unbind();
	}

	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);

	glPopAttrib();
}

/* Volumetric Fog data for the 3D View, mirrors KX_FillVolumetricFog (KX_RenderPipeline.cpp):
 * layout in gpu_shader_vfog_lib.glsl. Fills shadow_tex 0-1 (Spots) and 2 (Sun). */
#define GPU_VFOG_DATA_VEC4 57

/* Reach of a fog_glow object: fog_glow_radius, else 4x its largest scale (as KX_VFogGlow.cpp). */
static float gpu_vfog_glow_radius(Object *ob)
{
	bProperty *prop = BKE_bproperty_object_get(ob, "fog_glow_radius");
	if (prop && prop->type == GPROP_FLOAT) {
		return max_ff(*((float *)&prop->data), 0.01f);
	}
	if (prop && prop->type == GPROP_INT) {
		return max_ff((float)prop->data, 0.01f);
	}
	float scale[3];
	mat4_to_size(scale, ob->obmat);
	return max_ff(4.0f * max_fff(fabsf(scale[0]), fabsf(scale[1]), fabsf(scale[2])), 0.01f);
}
static void gpu_vfog_fill(Scene *scene, World *world, const float campos[3], float data[GPU_VFOG_DATA_VEC4][4],
                          float mats[7][4][4], unsigned int shadow_tex[3])
{
	static const int preset_max[3] = {2, 4, 8};
	const int quality = max_ii(0, min_ii(world->vfog_quality, 2));
	int volumes = 0, lamps = 0, shadows = 0, pushers = 0;
	float morning = 0.0f;

	memset(data, 0, sizeof(float) * GPU_VFOG_DATA_VEC4 * 4);
	memset(mats, 0, sizeof(float) * 7 * 16);
	shadow_tex[0] = shadow_tex[1] = shadow_tex[2] = 0;

	/* Morning Fog: denser and lower around dawn (World Property sun_hour, peak at 6h). */
	if (world->vfog_flag & WO_VFOG_TIME_OF_DAY) {
		bProperty *prop = BLI_findstring(&world->prop, "sun_hour", offsetof(bProperty, name));
		float hour = 12.0f, x;
		if (prop && prop->type == GPROP_FLOAT) {
			hour = *((float *)&prop->data);
		}
		else if (prop && prop->type == GPROP_INT) {
			hour = (float)prop->data;
		}
		hour = fmodf(hour, 24.0f);
		if (hour < 0.0f) {
			hour += 24.0f;
		}
		x = (hour - 6.0f) / 1.5f;
		morning = expf(-x * x);
	}

	data[0][0] = world->vfog_density * (1.0f + world->vfog_morning_boost * morning);
	data[0][1] = world->vfog_base;
	data[0][2] = max_ff(world->vfog_falloff * (1.0f - 0.5f * morning), 0.01f);
	data[0][3] = max_ff(world->vfog_distance, 1.0f);
	data[1][0] = world->vfog_noise_scale;
	data[1][1] = world->vfog_noise_amount;
	data[1][2] = (float)fmod(PIL_check_seconds_timer() * world->vfog_speed, 10000.0);
	data[1][3] = world->vfog_anisotropy;
	copy_v3_v3(data[2], world->vfog_color);
	data[2][3] = (float)quality;
	if (scene->world_sun && scene->world_sun->type == OB_LAMP) {
		Lamp *la = scene->world_sun->data;
		float sun_height, sun_visible;
		normalize_v3_v3(data[3], scene->world_sun->obmat[2]);
		sun_height = clamp_f((data[3][2] + 0.05f) / 0.15f, 0.0f, 1.0f);
		sun_visible = sun_height * sun_height * (3.0f - 2.0f * sun_height);
		data[3][3] = 1.0f;
		data[4][0] = la->r * min_ff(la->energy, 4.0f) * world->vfog_sun_intensity * sun_visible;
		data[4][1] = la->g * min_ff(la->energy, 4.0f) * world->vfog_sun_intensity * sun_visible;
		data[4][2] = la->b * min_ff(la->energy, 4.0f) * world->vfog_sun_intensity * sun_visible;
	}
	/* Keep a small fog-colored self-illumination floor, independent of the horizon. */
	data[5][0] = (world->horr + world->vfog_color[0] * 0.06f) * world->vfog_ambient;
	data[5][1] = (world->horg + world->vfog_color[1] * 0.06f) * world->vfog_ambient;
	data[5][2] = (world->horb + world->vfog_color[2] * 0.06f) * world->vfog_ambient;
	/* Layer shape and the haze up to the clouds (as KX_FillVolumetricFog). */
	data[4][3] = (world->vfog_flag & WO_VFOG_LAYER) ? 1.0f : 0.0f;
	if (world->vfog_flag & WO_VFOG_REACH_CLOUDS) {
		data[5][3] = (world->vcloud_flag & WO_VCLOUDS_ENABLE) ? max_ff(world->vcloud_altitude, world->vfog_base + 1.0f) :
		                                                       max_ff(300.0f, world->vfog_base + 1.0f);
	}
	data[6][2] = world->vfog_light_intensity;
	data[6][3] = (world->vfog_flag & WO_VFOG_VOLUMES_ONLY) ? 1.0f : 0.0f;
	data[8][0] = world->vfog_edge;
	data[8][1] = world->vfog_shaft_intensity;
	data[56][0] = (world->vfog_quality > 0) ? world->vfog_dust : 0.0f;

	/* Wind: the noise is carried along the heading vfog_wind_dir, at Rain Wind * 20 m/s. */
	if (world->vfog_flag & WO_VFOG_WIND) {
		const float angle = DEG2RADF(world->vfog_wind_dir);
		const float travel = (float)fmod(PIL_check_seconds_timer() * world->rain_wind * 20.0, 10000.0);
		data[9][0] = cosf(angle) * travel;
		data[9][1] = sinf(angle) * travel;
	}
	data[9][2] = (float)fmod(PIL_check_seconds_timer(), 10000.0);

	/* Sun shafts: the Sun's farthest shadow map (last cascade). */
	if ((world->vfog_flag & WO_VFOG_SUN_SHAFTS) && quality > 0 && data[3][3] > 0.5f) {
		Lamp *la = scene->world_sun->data;
		if ((la->mode & LA_SHAD_BUF) && la->shadowmap_type != LA_SHADMAP_VARIANCE) {
			GPULamp *lamp = GPU_lamp_from_blender(scene, scene->world_sun, NULL);
			if (lamp && GPU_lamp_has_shadow_buffer(lamp)) {
				if (GPU_lamp_has_cascaded_shadow(lamp)) {
					lamp = GPU_lamp_get_cascade(lamp, 1);
				}
				const int code = GPU_lamp_shadow_bind_code(lamp);
				if (code > 0) {
					shadow_tex[2] = (unsigned int)code;
					memcpy(mats[6], GPU_lamp_get_persmat(lamp), sizeof(float) * 16);
					data[8][2] = 0.001f;
					data[8][3] = 1.0f;
				}
			}
		}
	}

	/* Fog Volumes and lamps; lamps sorted by strength at the camera (insertion, at most 8 kept). */
	{
		Object *cand[8];
		float score[8];
		int ncand = 0;
		const int max_lamps = max_ii(1, min_ii(min_ii(world->vfog_max_lights, 8), preset_max[quality]));
		for (Base *base = scene->base.first; base; base = base->next) {
			Object *ob = base->object;
			if (!(base->lay & scene->lay) || (ob->restrictflag & OB_RESTRICT_VIEW)) {
				continue;
			}
			if (volumes < 4) {
				bProperty *prop = BKE_bproperty_object_get(ob, "fog_volume");
				if (prop) {
					float value = 1.0f;
					if (prop->type == GPROP_FLOAT) {
						value = *((float *)&prop->data);
					}
					else if (prop->type == GPROP_INT) {
						value = (float)prop->data;
					}
					bProperty *shape = BKE_bproperty_object_get(ob, "fog_shape");
					bProperty *edge = BKE_bproperty_object_get(ob, "fog_edge");
					bProperty *smoke = BKE_bproperty_object_get(ob, "fog_smoke");
					bProperty *fire = BKE_bproperty_object_get(ob, "fog_fire");
					invert_m4_m4(mats[volumes], ob->obmat);
					data[7][volumes] = max_ff(0.0f, value);
					data[10][volumes] = (shape && shape->type == GPROP_STRING && STREQ((char *)shape->poin, "sphere")) ?
					                    1.0f : 0.0f;
					data[11][volumes] = world->vfog_edge;
					if (edge && edge->type == GPROP_FLOAT) {
						data[11][volumes] = clamp_f(*((float *)&edge->data), 0.0f, 1.0f);
					}
					if (smoke && smoke->type == GPROP_FLOAT) {
						data[48 + volumes][0] = max_ff(0.0f, *((float *)&smoke->data));
					}
					else if (smoke && smoke->type == GPROP_INT) {
						data[48 + volumes][0] = max_ff(0.0f, (float)smoke->data);
					}
					if (fire && fire->type == GPROP_FLOAT) {
						data[48 + volumes][1] = clamp_f(*((float *)&fire->data), 0.0f, 1.0f);
					}
					else if (fire && fire->type == GPROP_INT) {
						data[48 + volumes][1] = clamp_f((float)fire->data, 0.0f, 1.0f);
					}
					if (ob->col[0] < 0.999f || ob->col[1] < 0.999f || ob->col[2] < 0.999f) {
						copy_v3_v3(data[44 + volumes], ob->col);
						data[44 + volumes][3] = 1.0f;
					}
					volumes++;
				}
			}
			if (pushers < 4) {
				bProperty *push = BKE_bproperty_object_get(ob, "fog_push");
				float radius = 0.0f;
				if (push && push->type == GPROP_FLOAT) {
					radius = *((float *)&push->data);
				}
				else if (push && push->type == GPROP_INT) {
					radius = (float)push->data;
				}
				if (radius > 0.0f) {
					copy_v3_v3(data[52 + pushers], ob->obmat[3]);
					data[52 + pushers][3] = radius;
					pushers++;
				}
			}
			if (!(world->vfog_flag & WO_VFOG_LAMPS)) {
				continue;
			}
			/* A real Point/Spot lamp, or an object with fog_glow seen as a Point lamp (KX_VFogGlow.cpp). */
			float energy = 0.0f, r = 0.0f;
			if (ob->type == OB_LAMP) {
				Lamp *la = ob->data;
				if ((la->type != LA_LOCAL && la->type != LA_SPOT) || la->energy <= 0.0f) {
					continue;
				}
				energy = la->energy;
				r = la->dist;
			}
			else {
				bProperty *glow = BKE_bproperty_object_get(ob, "fog_glow");
				if (glow && glow->type == GPROP_FLOAT) {
					energy = *((float *)&glow->data);
				}
				else if (glow && glow->type == GPROP_INT) {
					energy = (float)glow->data;
				}
				if (energy <= 0.0f) {
					continue;
				}
				r = gpu_vfog_glow_radius(ob);
			}
			{
				const float dist = len_v3v3(ob->obmat[3], campos);
				if (dist > data[0][3] + r) {
					continue;
				}
				r = max_ff(r, 0.01f);
				const float s = energy * r * r / (r * r + dist * dist);
				int pos = ncand;
				while (pos > 0 && score[pos - 1] < s) {
					if (pos < max_lamps) {
						cand[pos] = cand[pos - 1];
						score[pos] = score[pos - 1];
					}
					pos--;
				}
				if (pos < max_lamps) {
					cand[pos] = ob;
					score[pos] = s;
					if (ncand < max_lamps) {
						ncand++;
					}
				}
			}
		}
		for (int i = 0; i < ncand; i++) {
			Object *ob = cand[i];
			float *pos = data[12 + 4 * i];
			float *col = data[13 + 4 * i];
			float *spot = data[14 + 4 * i];
			if (ob->type != OB_LAMP) {
				bProperty *glow = BKE_bproperty_object_get(ob, "fog_glow");
				const float energy = (glow->type == GPROP_FLOAT) ? *((float *)&glow->data) : (float)glow->data;
				copy_v3_v3(pos, ob->obmat[3]);
				pos[3] = gpu_vfog_glow_radius(ob);
				mul_v3_v3fl(col, ob->col, energy);
				col[3] = -1.0f;
				spot[3] = -2.0f;
				lamps++;
				continue;
			}
			Lamp *la = ob->data;
			copy_v3_v3(pos, ob->obmat[3]);
			pos[3] = la->dist;
			col[0] = la->r * la->energy;
			col[1] = la->g * la->energy;
			col[2] = la->b * la->energy;
			col[3] = -1.0f;
			spot[3] = -2.0f;
			if (la->type == LA_SPOT) {
				const float cos_outer = cosf(la->spotsize * 0.5f);
				normalize_v3_v3(spot, ob->obmat[2]);
				negate_v3(spot);
				spot[3] = cos_outer;
				data[15 + 4 * i][0] = cos_outer + (1.0f - cos_outer) * la->spotblend;
				if ((world->vfog_flag & WO_VFOG_SHAFTS) && quality > 0 && shadows < 2 &&
				    (la->mode & LA_SHAD_BUF) && la->shadowmap_type != LA_SHADMAP_VARIANCE)
				{
					GPULamp *lamp = GPU_lamp_from_blender(scene, ob, NULL);
					const int code = lamp && GPU_lamp_has_shadow_buffer(lamp) ? GPU_lamp_shadow_bind_code(lamp) : -1;
					if (code > 0) {
						shadow_tex[shadows] = (unsigned int)code;
						memcpy(mats[4 + shadows], GPU_lamp_get_persmat(lamp), sizeof(float) * 16);
						col[3] = (float)shadows;
						data[15 + 4 * i][1] = 0.0005f;
						shadows++;
					}
				}
			}
			lamps++;
		}
	}
	data[6][0] = (float)lamps;
	data[6][1] = (float)volumes;
	data[9][3] = (float)pushers;
}

/* Volumetric Lighting data for the 3D View, mirrors KX_FillVolumetricLighting (KX_RenderPipeline.cpp):
 * layout in gpu_shader_volumetric_light_lib.glsl. */
#define GPU_VOL_LIGHTS 24
#define GPU_VOL_SPOT_SHADOWS 8

typedef struct GPUVolumetricData {
	float params[4];
	float pos[GPU_VOL_LIGHTS][4], dir[GPU_VOL_LIGHTS][4], col[GPU_VOL_LIGHTS][4];
	float info[GPU_VOL_LIGHTS][4], cone[GPU_VOL_LIGHTS][4];
	float sun[3][4];
	float mats[GPU_VOL_SPOT_SHADOWS + 1][4][4];
	unsigned int shadow_tex[GPU_VOL_SPOT_SHADOWS + 1]; /* the Spots and, last, the Sun */
} GPUVolumetricData;

/* Keeps the max strongest lamps in cand, sorted. */
static void gpu_volumetric_candidate(Object *ob, float s, Object **cand, float *score, int *num, const int max)
{
	int pos = min_ii(*num, max);
	while (pos > 0 && score[pos - 1] < s) {
		if (pos < max) {
			cand[pos] = cand[pos - 1];
			score[pos] = score[pos - 1];
		}
		pos--;
	}
	if (pos < max) {
		cand[pos] = ob;
		score[pos] = s;
		*num = min_ii(*num + 1, max);
	}
}

/* Shadow map of the lamp and its view space -> map matrix, false without one the shader can compare. */
static bool gpu_volumetric_shadow(Scene *scene, Object *ob, float viewinv[4][4], float r_mat[4][4], unsigned int *r_tex)
{
	Lamp *la = ob->data;
	if (la->shadowmap_type == LA_SHADMAP_VARIANCE) {
		return false;
	}
	GPULamp *lamp = GPU_lamp_from_blender(scene, ob, NULL);
	if (!lamp || !GPU_lamp_has_shadow_buffer(lamp)) {
		return false;
	}
	if (GPU_lamp_has_cascaded_shadow(lamp)) {
		lamp = GPU_lamp_get_cascade(lamp, (la->shadow_cascade_count == 2) ? 0 : 1);
	}
	const int code = GPU_lamp_shadow_bind_code(lamp);
	if (code <= 0) {
		return false;
	}
	*r_tex = (unsigned int)code;
	mul_m4_m4m4(r_mat, (float (*)[4])GPU_lamp_get_persmat(lamp), viewinv);
	return true;
}

static void gpu_volumetric_fill(Scene *scene, const GPUVOLUMETRICSettings *vol, float viewmat[4][4], GPUVolumetricData *d)
{
	const int max_point = max_ii(0, min_ii(vol->max_point, 16));
	const int max_spot = max_ii(0, min_ii(vol->max_spot, GPU_VOL_SPOT_SHADOWS));
	Object *points[16], *spots[GPU_VOL_SPOT_SHADOWS], *sun = NULL;
	float point_score[16], spot_score[GPU_VOL_SPOT_SHADOWS], viewinv[4][4];
	int num_point = 0, num_spot = 0, shadows = 0;

	memset(d, 0, sizeof(*d));
	invert_m4_m4(viewinv, viewmat);

	for (Base *base = scene->base.first; base; base = base->next) {
		Object *ob = base->object;
		if (ob->type != OB_LAMP || !(base->lay & scene->lay) || (ob->restrictflag & OB_RESTRICT_VIEW)) {
			continue;
		}
		Lamp *la = ob->data;
		if (la->energy <= 0.0f) {
			continue;
		}
		if (la->type == LA_SUN) {
			if (!sun || la->energy > ((Lamp *)sun->data)->energy) {
				sun = ob;
			}
			continue;
		}
		const float dist = len_v3v3(ob->obmat[3], viewinv[3]);
		const float r = max_ff(la->dist, 0.01f);
		const float s = la->energy * r * r / (r * r + dist * dist);
		if (la->type == LA_LOCAL) {
			gpu_volumetric_candidate(ob, s, points, point_score, &num_point, max_point);
		}
		else if (la->type == LA_SPOT) {
			gpu_volumetric_candidate(ob, s, spots, spot_score, &num_spot, max_spot);
		}
	}

	const int count = num_point + num_spot;
	for (int i = 0; i < count; i++) {
		const bool is_spot = i >= num_point;
		Object *ob = is_spot ? spots[i - num_point] : points[i];
		Lamp *la = ob->data;
		mul_v3_m4v3(d->pos[i], viewmat, ob->obmat[3]);
		d->pos[i][3] = SCENE_VOLUMETRIC_POINT_RADIUS;
		copy_v4_fl4(d->col[i], la->r, la->g, la->b, la->energy);
		copy_v4_fl4(d->info[i], is_spot ? 1.0f : 0.0f, SCENE_VOLUMETRIC_STRENGTH, -1.0f, 0.0f);
		if (is_spot) {
			const float cos_outer = cosf(la->spotsize * 0.5f);
			normalize_v3_v3(d->dir[i], ob->obmat[2]);
			negate_v3(d->dir[i]);
			mul_mat3_m4_v3(viewmat, d->dir[i]);
			d->dir[i][3] = max_ff(la->dist, 0.01f);
			d->cone[i][0] = cos_outer;
			d->cone[i][1] = (1.0f - cos_outer) * la->spotblend;
			if (gpu_volumetric_shadow(scene, ob, viewinv, d->mats[shadows], &d->shadow_tex[shadows])) {
				d->info[i][2] = (float)shadows++;
				d->info[i][3] = 0.0005f;
			}
		}
	}
	copy_v4_fl4(d->params, (float)count, (float)max_ii(1, min_ii(vol->volumetric_steps, 256)),
	            vol->point_intensity, vol->spot_intensity);

	if (sun && vol->sun_intensity > 0.0f) {
		const Lamp *la = sun->data;
		normalize_v3_v3(d->sun[0], sun->obmat[2]);
		mul_mat3_m4_v3(viewmat, d->sun[0]);
		d->sun[0][3] = vol->sun_distance;
		copy_v3_fl3(d->sun[1], la->r, la->g, la->b);
		mul_v3_fl(d->sun[1], min_ff(la->energy, 4.0f) * vol->sun_intensity * SCENE_VOLUMETRIC_STRENGTH);
		d->sun[1][3] = 1.0f;
		if (gpu_volumetric_shadow(scene, sun, viewinv, d->mats[GPU_VOL_SPOT_SHADOWS], &d->shadow_tex[GPU_VOL_SPOT_SHADOWS])) {
			d->sun[2][0] = 1.0f;
			d->sun[2][1] = 0.001f;
		}
	}
}

/* Binds what both SSGI passes read (RAS_2DFilter::BindUniforms for these names) from unit *unit. */
static void gpu_fx_ssgi_bind(GPUFX *fx, GPUShader *sh, float projmat[4][4], float invproj[4][4],
                             float w, float h, int *unit)
{
	char name[32];
	GPU_shader_bind(sh);
	GPU_texture_bind(fx->depth_buffer, (*unit)++);
	GPU_texture_filter_mode(fx->depth_buffer, false, false, false);
	GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, "bgl_DepthTexture"), fx->depth_buffer);
	for (int i = 0; i < 4; i++) {
		GPU_texture_bind(fx->ssgi_data[i], (*unit)++);
		BLI_snprintf(name, sizeof(name), "bgl_DataTextures[%d]", fx->ssgi.slot - 1 + i);
		GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, name), fx->ssgi_data[i]);
	}
	glUniformMatrix4fv(GPU_shader_get_uniform(sh, "unfprojmat"), 1, GL_FALSE, (float *)projmat);
	glUniformMatrix4fv(GPU_shader_get_uniform(sh, "unfinvprojmat"), 1, GL_FALSE, (float *)invproj);
	GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "bgl_RenderedTextureWidth"), 1, 1, &w);
	GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "bgl_RenderedTextureHeight"), 1, 1, &h);
	GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "ge_SSGIParams"), 4, 2, fx->ssgi.params);
	GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "ge_SSGIDisplay"), 4, 1, fx->ssgi.display);
	GPU_shader_uniform_int(sh, GPU_shader_get_uniform(sh, "bgl_Frame"), fx->ssgi_temporal ? fx->ssgi_frame : 0);
}

static void gpu_fx_ssgi_unbind(GPUFX *fx)
{
	for (int i = 0; i < 4; i++) {
		GPU_texture_unbind(fx->ssgi_data[i]);
	}
	GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
	GPU_texture_unbind(fx->depth_buffer);
}

/* Trace at 1/divisor into its own texture, then the composition as one ping-pong pass. Without
 * the buffers (allocation failed) the pass only copies, so the chain keeps its count. */
/* The depth texture the history depth copies with glCopyImageSubData (same internal format). */
static bool gpu_fx_ssgi_hist_depth(GPUFX *fx)
{
	const int w = GPU_texture_width(fx->depth_buffer), h = GPU_texture_height(fx->depth_buffer);
	if (fx->ssgi_hist_depth) {
		return true;
	}
	if (!fx->depth_buffer) {
		return false;
	}
	GLint format = GL_DEPTH_COMPONENT24;
	glBindTexture(GL_TEXTURE_2D, GPU_texture_opengl_bindcode(fx->depth_buffer));
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &format);
	glGenTextures(1, &fx->ssgi_hist_depth);
	glBindTexture(GL_TEXTURE_2D, fx->ssgi_hist_depth);
	glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
	GLint got_w = 0;
	glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &got_w);
	glBindTexture(GL_TEXTURE_2D, 0);
	if (got_w != w) {
		glDeleteTextures(1, &fx->ssgi_hist_depth);
		fx->ssgi_hist_depth = 0;
		return false;
	}
	return true;
}

/* RAS_2DFilterManager::RenderTemporalResolve: the trace blended with the reprojected history into
 * the other history texture, which the composition then reads. Returns what it reads. */
static GPUTexture *gpu_fx_ssgi_resolve(GPUFX *fx, float viewmat[4][4], float projmat[4][4], float invproj[4][4])
{
	GPUTexture *out = fx->ssgi_hist[fx->ssgi_hist_cur], *prev = fx->ssgi_hist[!fx->ssgi_hist_cur];
	GPUShader *sh = fx->ssgi_resolve_sh;
	float persmat[4][4], viewinv[4][4];
	mul_m4_m4m4(persmat, projmat, viewmat);
	invert_m4_m4(viewinv, viewmat);
	const float valid = fx->ssgi_hist_valid ? 1.0f : 0.0f;

	if (!GPU_framebuffer_texture_attach(fx->gbuffer, out, 0, NULL)) {
		return NULL;
	}
	GPU_texture_bind_as_framebuffer(out);
	GPU_shader_bind(sh);
	GPU_texture_bind(fx->depth_buffer, 0);
	GPU_texture_filter_mode(fx->depth_buffer, false, false, false);
	GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, "bgl_DepthTexture"), fx->depth_buffer);
	GPU_texture_bind(fx->ssgi_trace, 1);
	GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, "ge_TemporalCurrent"), fx->ssgi_trace);
	GPU_texture_bind(prev, 2);
	GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, "ge_TemporalHistory"), prev);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, fx->ssgi_hist_depth);
	glActiveTexture(GL_TEXTURE0);
	glUniform1i(GPU_shader_get_uniform(sh, "ge_TemporalHistoryDepth"), 3);
	GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "ge_TemporalHistoryValid"), 1, 1, &valid);
	glUniformMatrix4fv(GPU_shader_get_uniform(sh, "ge_TemporalHistoryViewProj"), 1, GL_FALSE,
	                   fx->ssgi_hist_valid ? (float *)fx->ssgi_hist_persmat : (float *)persmat);
	glUniformMatrix4fv(GPU_shader_get_uniform(sh, "unfinvviewmat"), 1, GL_FALSE, (float *)viewinv);
	glUniformMatrix4fv(GPU_shader_get_uniform(sh, "unfinvprojmat"), 1, GL_FALSE, (float *)invproj);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE0);
	GPU_texture_unbind(prev);
	GPU_texture_unbind(fx->ssgi_trace);
	GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
	GPU_texture_unbind(fx->depth_buffer);
	GPU_framebuffer_texture_unbind(fx->gbuffer, out);
	GPU_framebuffer_texture_detach(out);
	copy_m4_m4(fx->ssgi_hist_persmat, persmat);
	return out;
}

static void gpu_fx_ssgi_draw(GPUFX *fx, int *passes_left, struct GPUOffScreen *ofs, GPUTexture **src,
                             GPUTexture **target, float viewmat[4][4], float projmat[4][4])
{
	float invproj[4][4];
	const float w = (float)fx->gbuffer_dim[0], h = (float)fx->gbuffer_dim[1];
	int unit = 0;
	const bool ready = fx->ssgi_data[0] && fx->ssgi_trace;
	invert_m4_m4(invproj, projmat);

	if (ready) {
		GPUTexture *trace = fx->ssgi_trace;
		GPU_framebuffer_texture_attach(fx->gbuffer, trace, 0, NULL);
		GPU_texture_bind_as_framebuffer(trace);
		gpu_fx_ssgi_bind(fx, fx->ssgi_trace_sh, projmat, invproj, (float)GPU_texture_width(trace),
		                 (float)GPU_texture_height(trace), &unit);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		gpu_fx_ssgi_unbind(fx);
		GPU_framebuffer_texture_unbind(fx->gbuffer, trace);
		GPU_framebuffer_texture_detach(trace);
	}
	GPUTexture *gi = ready ? fx->ssgi_trace : NULL;
	const bool temporal = ready && fx->ssgi_temporal && fx->ssgi_hist[0] && fx->ssgi_hist[1] &&
	                      gpu_fx_ssgi_hist_depth(fx);
	GPUTexture *resolved = temporal ? gpu_fx_ssgi_resolve(fx, viewmat, projmat, invproj) : NULL;
	if (resolved) {
		gi = resolved;
	}

	GPUShader *sh = fx->ssgi_image_sh;
	unit = 0;
	GPU_shader_bind(sh);
	GPU_texture_bind(*src, unit++);
	GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, "bgl_RenderedTexture"), *src);
	if (ready) {
		GPU_texture_bind(gi, unit++);
		GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, "ge_SSGIBuffer"), gi);
		gpu_fx_ssgi_bind(fx, sh, projmat, invproj, w, h, &unit);
	}
	else {
		/* strength 0: the composition returns the frame as it is */
		const float none[8] = {1.0f, 0.0f, 1.0f, 1.0f, 2.0f, 0.0f, 1.0f, 0.0f};
		GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "ge_SSGIParams"), 4, 2, none);
	}
	gpu_fx_bind_render_target(passes_left, fx, ofs, *target);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
	if (ready) {
		gpu_fx_ssgi_unbind(fx);
		GPU_texture_unbind(gi);
	}
#ifdef GL_VERSION_4_3
	if (resolved) {
		/* the next draw reprojects this one: its depth and (kept above) view-projection */
		glCopyImageSubData(GPU_texture_opengl_bindcode(fx->depth_buffer), GL_TEXTURE_2D, 0, 0, 0, 0,
		                   fx->ssgi_hist_depth, GL_TEXTURE_2D, 0, 0, 0, 0, GPU_texture_width(fx->depth_buffer),
		                   GPU_texture_height(fx->depth_buffer), 1);
		fx->ssgi_hist_valid = true;
		fx->ssgi_hist_cur = !fx->ssgi_hist_cur;
	}
#endif
	if (ready && fx->ssgi_temporal && !resolved) {
		/* rotated rays without the average would flicker: rebuild the trace static (next draw) */
		fprintf(stderr, "SSGI preview: no temporal history, static trace\n");
		gpu_fx_ssgi_free_shaders(fx);
		fx->ssgi_shader_slot = fx->ssgi.slot;
		fx->ssgi_no_temporal = true;
	}
	fx->ssgi_frame++;
	GPU_texture_unbind(*src);
	if (*target) {
		GPU_framebuffer_texture_detach(*target);
		if (ofs) {
			GPU_offscreen_bind(ofs, false);
		}
		else {
			GPU_framebuffer_restore();
		}
	}
	SWAP(GPUTexture *, *target, *src);
}

bool GPU_fx_do_composite_pass(
        GPUFX *fx, float viewmat[4][4], float projmat[4][4], bool is_persp,
        struct Scene *scene, struct GPUOffScreen *ofs)
{
	GPUTexture *src, *target;
	int numslots = 0;
	float invproj[4][4];
	int i;
	float dfdyfac[2];
	/* number of passes left. when there are no more passes, the result is passed to the frambuffer */
	int passes_left = fx->num_passes;
	/* view vectors for the corners of the view frustum. Can be used to recreate the world space position easily */
	float viewvecs[3][4] = {
	    {-1.0f, -1.0f, -1.0f, 1.0f},
	    {1.0f, -1.0f, -1.0f, 1.0f},
	    {-1.0f, 1.0f, -1.0f, 1.0f}
	};

	fx->stage_history_kept = false;
	if (fx->effects == 0 && fx->sce_effects	== 0)
		return false;

	GPU_get_dfdy_factors(dfdyfac);
	/* first, unbind the render-to-texture framebuffer */
	GPU_framebuffer_texture_detach(fx->color_buffer);
	for (i = 0; i < 4; i++) {
		if (fx->ssgi_data[i]) {
			GPU_framebuffer_texture_detach(fx->ssgi_data[i]);
		}
	}
	GPU_framebuffer_texture_detach(fx->depth_buffer);

	if (fx->restore_stencil) {
		glPopAttrib();
		fx->restore_stencil = false;
	}

	src = fx->color_buffer;
	target = fx->color_buffer_sec;

	/* set up quad buffer */
	glBindBuffer(GL_ARRAY_BUFFER, fx->vbuffer);
	glVertexPointer(2, GL_FLOAT, 0, NULL);
	glTexCoordPointer(2, GL_FLOAT, 0, ((GLubyte *)NULL + 8 * sizeof(float)));
	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);

	/* full screen FX pass */

	/* invert the view matrix */
	invert_m4_m4(invproj, projmat);

	/* convert the view vectors to view space */
	for (i = 0; i < 3; i++) {
		mul_m4_v4(invproj, viewvecs[i]);
		/* normalized trick see http://www.derschmale.com/2014/01/26/reconstructing-positions-from-the-depth-buffer */
		mul_v3_fl(viewvecs[i], 1.0f / viewvecs[i][3]);
		if (is_persp)
			mul_v3_fl(viewvecs[i], 1.0f / viewvecs[i][2]);
		viewvecs[i][3] = 1.0;
	}

	/* we need to store the differences */
	viewvecs[1][0] -= viewvecs[0][0];
	viewvecs[1][1] = viewvecs[2][1] - viewvecs[0][1];

	/* calculate a depth offset as well */
	if (!is_persp) {
		float vec_far[] = {-1.0f, -1.0f, 1.0f, 1.0f};
		mul_m4_v4(invproj, vec_far);
		mul_v3_fl(vec_far, 1.0f / vec_far[3]);
		viewvecs[1][2] = vec_far[2] - viewvecs[0][2];
	}

	/* set invalid color in case shader fails */
	glColor3f(1.0, 0.0, 1.0);
	glDisable(GL_DEPTH_TEST);

	/* SCENE FX Passes */
	SCENEFXSettings scenefx = scene->scenefx_settings;

	/* Native SSGI first, as in the game (FILTERPASS_SSGI) */
	if (fx->sce_effects & GPU_SCENEFX_SSGI) {
		gpu_fx_ssgi_draw(fx, &passes_left, ofs, &src, &target, viewmat, projmat);
	}

	/* ssao pass */
	if (fx->sce_effects & SCENE_FX_FLAG_SSAO) {
		GPUShader *ssao_shader;
		ssao_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_SSAO, is_persp);
		if (ssao_shader) {
			const GPUSSAOSettings *fx_ssao = scenefx.ssao;
			/* adjust attenuation to be scale invariant */
			float attenuation = fx_ssao->attenuation / (fx_ssao->distance_max * fx_ssao->distance_max);
			float ssao_params[4] = {fx_ssao->distance_max, fx_ssao->factor, attenuation, 0.0f};
			float sample_params[3];

			sample_params[0] = fx->ssao_sample_count_cache;
			/* multiplier so we tile the random texture on screen */
			sample_params[1] = fx->gbuffer_dim[0] / 64.0;
			sample_params[2] = fx->gbuffer_dim[1] / 64.0;

			ssao_params[3] = (passes_left == 1 && !ofs) ? dfdyfac[0] : dfdyfac[1];

			GPUSSAOShaderInterface *interface = GPU_shader_get_interface(ssao_shader);

			GPU_shader_bind(ssao_shader);

			GPU_shader_uniform_vector(ssao_shader, interface->ssao_uniform, 4, 1, ssao_params);
			GPU_shader_uniform_vector(ssao_shader, interface->ssao_color_uniform, 4, 1, fx_ssao->color);
			GPU_shader_uniform_vector(ssao_shader, interface->viewvecs_uniform, 4, 3, viewvecs[0]);
			GPU_shader_uniform_vector(ssao_shader, interface->ssao_sample_params_uniform, 3, 1, sample_params);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(ssao_shader, interface->color_uniform, src);

			GPU_texture_bind(fx->depth_buffer, numslots++);
			GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
			GPU_shader_uniform_texture(ssao_shader, interface->depth_uniform, fx->depth_buffer);

			GPU_texture_bind(fx->jitter_buffer, numslots++);
			GPU_shader_uniform_texture(ssao_shader, interface->ssao_jitter_uniform, fx->jitter_buffer);

			GPU_texture_bind(fx->ssao_spiral_samples_tex, numslots++);
			GPU_shader_uniform_texture(ssao_shader, interface->ssao_concentric_tex, fx->ssao_spiral_samples_tex);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			/* disable bindings */
			GPU_texture_unbind(src);
			GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
			GPU_texture_unbind(fx->depth_buffer);
			GPU_texture_unbind(fx->jitter_buffer);
			GPU_texture_unbind(fx->ssao_spiral_samples_tex);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* bloom pass */
	if (fx->sce_effects & SCENE_FX_FLAG_BLOOM) {
		GPUShader *bloom_shader;
		bloom_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_BLOOM, is_persp);
		if (bloom_shader) {
			const GPUBLOOMSettings *fx_bloom = scenefx.bloom;
			/* adjust attenuation to be scale invariant */
			float bloom_params[4] = {fx_bloom->intensity, fx_bloom->threshold};

			GPUBLOOMShaderInterface *interface = GPU_shader_get_interface(bloom_shader);

			GPU_shader_bind(bloom_shader);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(bloom_shader, interface->color_uniform, src);

			GPU_shader_uniform_vector(bloom_shader, interface->bloom_uniform, 4, 1, bloom_params);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			/* disable bindings */
			GPU_texture_unbind(src);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* tonemap pass */
	if (fx->sce_effects & SCENE_FX_FLAG_TONEMAP) {
		GPUShader *tonemap_shader;
		tonemap_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_TONEMAP, is_persp);
		if (tonemap_shader) {
			const GPUTONEMAPSettings *fx_tonemap = scenefx.tonemap;
			float params[3] = {fx_tonemap->shadertype, fx_tonemap->exposure, fx_tonemap->gamma};

			GPUTONEMAPShaderInterface *interface = GPU_shader_get_interface(tonemap_shader);

			GPU_shader_bind(tonemap_shader);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(tonemap_shader, interface->color_uniform, src);

			GPU_shader_uniform_vector(tonemap_shader, interface->tonemapParams_uniform, 3, 1, params);
			{
				float grade[24];
				BKE_scene_color_grade_pack(fx_tonemap, grade);
				GPU_shader_uniform_vector(tonemap_shader, GPU_shader_get_uniform(tonemap_shader, "ge_ColorGrade"), 4, 6, grade);
			}

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			/* disable bindings */
			GPU_texture_unbind(src);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* light scatter pass */
	if (fx->sce_effects & SCENE_FX_FLAG_LIGHTSCATTER) {
		GPUShader *scatter_shader;
		scatter_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_LIGHTSCATTER, is_persp);
		if (scatter_shader) {
			const GPULIGHTSCATTERSettings *fx_scatter = scenefx.scatter;
			float sunpos[3] = {0.5f, 0.0f, 0.0f};

			// Calculate Sun Position Based on the screen
			if (scene->world_sun) {
				Object *sun = scene->world_sun;
				
				copy_v3_v3(sunpos, sun->obmat[2]);

				//printf("X: %f Y: %f \n", sunpos[0], sunpos[1]);
			}

			float params[4] = {fx_scatter->intensity, fx_scatter->threshold, fx_scatter->stepsize, fx_scatter->stepmax};

			GPULIGHTSCATTERShaderInterface *interface = GPU_shader_get_interface(scatter_shader);

			GPU_shader_bind(scatter_shader);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(scatter_shader, interface->color_uniform, src);

			GPU_texture_bind(fx->depth_buffer, numslots++);
			GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
			GPU_shader_uniform_texture(scatter_shader, interface->depth_uniform, fx->depth_buffer);

			GPU_shader_uniform_vector(scatter_shader, interface->sunpos_uniform, 3, 1, sunpos);
			GPU_shader_uniform_vector(scatter_shader, interface->scatter_params_uniform, 4, 1, params);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			/* disable bindings */
			GPU_texture_unbind(src);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* ssr pass */
	if (fx->sce_effects & SCENE_FX_FLAG_SSR) {
		GPUShader *ssr_shader;
		ssr_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_SSR, is_persp);
		if (ssr_shader) {
			const GPUSSRSettings *fx_ssr = scenefx.ssr;
			float ssr_params[4] = {fx_ssr->step_max, fx_ssr->max_distance, fx_ssr->roughness, fx_ssr->bias};
			float ssr_extra_params[2];

			ssr_extra_params[0] = fx_ssr->max_distance;
			ssr_extra_params[1] = (passes_left == 1 && !ofs) ? dfdyfac[0] : dfdyfac[1];

			GPUSSRShaderInterface *interface = GPU_shader_get_interface(ssr_shader);

			GPU_shader_bind(ssr_shader);

			GPU_shader_uniform_vector(ssr_shader, interface->ssr_uniform, 4, 1, ssr_params);
			GPU_shader_uniform_vector(ssr_shader, interface->viewvecs_uniform, 4, 3, viewvecs[0]);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(ssr_shader, interface->color_uniform, src);

			GPU_texture_bind(fx->depth_buffer, numslots++);
			GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
			GPU_shader_uniform_texture(ssr_shader, interface->depth_uniform, fx->depth_buffer);

			GPU_texture_bind(fx->jitter_buffer, numslots++);
			GPU_shader_uniform_texture(ssr_shader, interface->ssr_jitter_uniform, fx->jitter_buffer);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			/* disable bindings */
			GPU_texture_unbind(src);
			GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
			GPU_texture_unbind(fx->depth_buffer);
			GPU_texture_unbind(fx->jitter_buffer);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* fxaa pass */
	if (fx->sce_effects & SCENE_FX_FLAG_FXAA) {
		GPUShader *fxaa_shader;
		fxaa_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_FXAA, is_persp);
		if (fxaa_shader) {
			GPUFXAAShaderInterface *interface = GPU_shader_get_interface(fxaa_shader);
			float viewport_size[2] = {fx->viewsize_w, fx->viewsize_h};
			float fxaa_params[4] = {scenefx.fxaa_edge_threshold, scenefx.fxaa_edge_threshold_min,
			                        scenefx.fxaa_subpix, (float)scenefx.fxaa_search_steps};

			/* A scene that never got the settings has zeros; use the defaults. */
			if (scenefx.fxaa_search_steps <= 0) {
				fxaa_params[0] = SCENE_FX_FXAA_EDGE_THRESHOLD;
				fxaa_params[1] = SCENE_FX_FXAA_EDGE_THRESHOLD_MIN;
				fxaa_params[2] = SCENE_FX_FXAA_SUBPIX;
				fxaa_params[3] = SCENE_FX_FXAA_SEARCH_STEPS;
			}

			GPU_shader_bind(fxaa_shader);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(fxaa_shader, interface->color_uniform, src);
			GPU_shader_uniform_vector(fxaa_shader, interface->viewport_size_uniform, 2, 1, viewport_size);
			GPU_shader_uniform_vector(fxaa_shader, interface->fxaa_params_uniform, 4, 1, fxaa_params);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			/* disable bindings */
			GPU_texture_unbind(src);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* clouds pass, mirrors World > Weather > Clouds from the in-game filter (RAS_Clouds2DFilter.glsl).
	 * Runs before Lens Flare and Rain: the Volumetric history reuses 3 of every 4 tiles from the
	 * previous redraw, so it must hold only sky and clouds; rain drops, flare ghosts and the
	 * lightning flash changing every frame turned into a 16 px checkerboard. */
	if (fx->sce_effects & SCENE_FX_FLAG_CLOUDS) {
		GPUShader *clouds_shader;
		clouds_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_CLOUDS, is_persp);
		if (clouds_shader && scene->world) {
			World *world = scene->world;

			/* Real elapsed time, same reasoning as the rain pass above. */
			float clouds_params[4] = {
			    world->cloud_coverage, world->cloud_scale, world->cloud_speed,
			    (float)fmod(PIL_check_seconds_timer(), 10000.0)};

			GPUCLOUDSShaderInterface *interface = GPU_shader_get_interface(clouds_shader);

			GPU_shader_bind(clouds_shader);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(clouds_shader, interface->color_uniform, src);

			GPU_texture_bind(fx->depth_buffer, numslots++);
			GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
			GPU_shader_uniform_texture(clouds_shader, interface->depth_uniform, fx->depth_buffer);

			GPU_shader_uniform_vector(clouds_shader, interface->clouds_params_uniform, 4, 1, clouds_params);
			GPU_shader_uniform_vector(clouds_shader, interface->clouds_color_uniform, 3, 1, world->cloud_color);
			/* 1: Clouds, 2: Sky Layers (each only when not hidden in the viewport) */
			const float clouds_mask =
			        (float)(((world->weather_flag & ~world->weather_editor_hide & WO_WEATHER_CLOUDS) ? 1 : 0) +
			                (((world->sky_layer_flag & (WO_SKY_LAYERS_ENABLE | WO_SKY_LAYERS_EDITOR_HIDE)) ==
			                  WO_SKY_LAYERS_ENABLE) ? 2 : 0) +
			                (((world->vcloud_flag & (WO_VCLOUDS_ENABLE | WO_VCLOUDS_EDITOR_HIDE)) ==
			                  WO_VCLOUDS_ENABLE) ? 4 : 0));
			const float sky_layers_params[4] = {
			    world->sky_layer_coverage, world->sky_layer_scale, world->sky_layer_speed, clouds_params[3]};
			GPU_shader_uniform_vector(clouds_shader, interface->clouds_mask_uniform, 1, 1, &clouds_mask);
			GPU_shader_uniform_vector(clouds_shader, interface->sky_layers_params_uniform, 4, 1, sky_layers_params);
			GPU_shader_uniform_vector(clouds_shader, interface->sky_layers_color_uniform, 3, 1, world->sky_layer_color);
			const float clouds_quality[3] = {
			    (float)world->cloud_detail, (float)world->sky_layer_detail, world->sky_layer_relief};
			GPU_shader_uniform_vector(clouds_shader, interface->clouds_quality_uniform, 3, 1, clouds_quality);

			/* Volumetric Clouds (Stage 1 scaffolding): flat shading reusing the same FBM. */
			const float vclouds_params1[4] = {
			    world->vcloud_coverage, world->vcloud_scale, world->vcloud_speed, clouds_params[3]};
			const float vclouds_params2[4] = {
			    world->vcloud_altitude, world->vcloud_thickness, world->vcloud_density, world->vcloud_detail_scale};
			const float vclouds_params3[4] = {
			    world->vcloud_silver_intensity, (float)world->vcloud_quality,
			    (world->vcloud_flag & WO_VCLOUDS_SHADOW_ENABLE) ? 1.0f : 0.0f, world->vcloud_shadow_strength};
			GPU_shader_uniform_vector(clouds_shader, interface->vclouds_params1_uniform, 4, 1, vclouds_params1);
			GPU_shader_uniform_vector(clouds_shader, interface->vclouds_params2_uniform, 4, 1, vclouds_params2);
			GPU_shader_uniform_vector(clouds_shader, interface->vclouds_params3_uniform, 4, 1, vclouds_params3);
			GPU_shader_uniform_vector(clouds_shader, interface->vclouds_color_uniform, 3, 1, world->vcloud_color);

			/* Sun direction for the volumetric raymarch (self-shadow/silver lining), same
			 * source object used by the light scattering/lens flare passes above. */
			{
				float vclouds_sundir[3] = {0.0f, 0.0f, 1.0f};
				if (scene->world_sun) {
					copy_v3_v3(vclouds_sundir, scene->world_sun->obmat[2]);
				}
				GPU_shader_uniform_vector(clouds_shader, interface->vclouds_sundir_uniform, 3, 1, vclouds_sundir);
			}

			/* Temporal reuse (Volumetric Clouds only): needs glCopyImageSubData for the depth copy.
			 * WebGL/GLES headers don't declare GL 4.3, so the history is off there. */
#ifdef GL_VERSION_4_3
			/* The history is this pass's whole output, so it also holds Clouds - Procedural and
			 * Sky Layers: while those move, the 3 reused tiles show them from older frames and the
			 * sky turns into 16 px blocks. Reuse only when they are off or still. */
			const bool moving_2d_layers =
			        ((((int)clouds_mask) & 1) && world->cloud_speed != 0.0f) ||
			        ((((int)clouds_mask) & 2) && world->sky_layer_speed != 0.0f);
			const bool use_history = (world->vcloud_flag & (WO_VCLOUDS_ENABLE | WO_VCLOUDS_EDITOR_HIDE)) ==
			                         WO_VCLOUDS_ENABLE && !moving_2d_layers &&
			                         (GLEW_VERSION_4_3 || GLEW_ARB_copy_image);
#else
			const bool use_history = false;
#endif
			float cur_persmat[4][4];
			mul_m4_m4m4(cur_persmat, projmat, viewmat);
			{
				/* In the 3D View the grid, outlines and gizmos are drawn into the color buffer without
				 * depth, so the history holds them as "sky": reprojecting it while the view moves
				 * smears them into trails. Only reuse while the view is still (clouds still animate). */
				const bool valid = use_history && fx->cloud_history_valid &&
				                   equals_m4m4(cur_persmat, fx->cloud_history_persmat);
				const float valid_f = valid ? 1.0f : 0.0f;
				const float frame_f = (float)(fx->cloud_history_frame & 3);
				if (valid) {
					glActiveTexture(GL_TEXTURE6);
					glBindTexture(GL_TEXTURE_2D, fx->cloud_history);
					glActiveTexture(GL_TEXTURE7);
					glBindTexture(GL_TEXTURE_2D, fx->cloud_history_depth);
					glActiveTexture(GL_TEXTURE0);
					glUniform1i(interface->history_uniform, 6);
					glUniform1i(interface->history_depth_uniform, 7);
				}
				GPU_shader_uniform_vector(clouds_shader, interface->history_valid_uniform, 1, 1, &valid_f);
				GPU_shader_uniform_vector(clouds_shader, interface->frame_uniform, 1, 1, &frame_f);
				GPU_shader_uniform_vector(clouds_shader, interface->history_viewproj_uniform, 16, 1,
				                          valid ? (float *)fx->cloud_history_persmat : (float *)cur_persmat);
			}

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			if (use_history) {
				/* Copy the pass output (fx buffer or the window/offscreen, whichever is bound)
				 * and the depth for the next redraw. */
				int vp[4];
				glGetIntegerv(GL_VIEWPORT, vp);
				const int depth_w = GPU_texture_width(fx->depth_buffer);
				const int depth_h = GPU_texture_height(fx->depth_buffer);
				if (vp[2] != depth_w || vp[3] != depth_h) {
					fx->cloud_history_valid = false;
				}
				else {
					if (!fx->cloud_history || fx->cloud_history_w != vp[2] || fx->cloud_history_h != vp[3]) {
						if (!fx->cloud_history) {
							glGenTextures(1, &fx->cloud_history);
							glGenTextures(1, &fx->cloud_history_depth);
						}
						glBindTexture(GL_TEXTURE_2D, fx->cloud_history);
						glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, vp[2], vp[3], 0, GL_RGBA, GL_FLOAT, NULL);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
						/* glCopyImageSubData needs the exact same internal format as the source. */
						GLint depth_format = GL_DEPTH_COMPONENT24;
						glBindTexture(GL_TEXTURE_2D, GPU_texture_opengl_bindcode(fx->depth_buffer));
						glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &depth_format);
						glBindTexture(GL_TEXTURE_2D, fx->cloud_history_depth);
						glTexImage2D(GL_TEXTURE_2D, 0, depth_format, vp[2], vp[3], 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
						fx->cloud_history_w = vp[2];
						fx->cloud_history_h = vp[3];
					}
					glBindTexture(GL_TEXTURE_2D, fx->cloud_history);
					glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, vp[0], vp[1], vp[2], vp[3]);
					glBindTexture(GL_TEXTURE_2D, 0);
#ifdef GL_VERSION_4_3
					glCopyImageSubData(GPU_texture_opengl_bindcode(fx->depth_buffer), GL_TEXTURE_2D, 0, 0, 0, 0,
					                   fx->cloud_history_depth, GL_TEXTURE_2D, 0, 0, 0, 0, vp[2], vp[3], 1);
#endif
					copy_m4_m4(fx->cloud_history_persmat, cur_persmat);
					fx->cloud_history_valid = true;
					fx->cloud_history_frame++;
				}
			}
			else {
				fx->cloud_history_valid = false;
			}
			if (use_history) {
				glActiveTexture(GL_TEXTURE6);
				glBindTexture(GL_TEXTURE_2D, 0);
				glActiveTexture(GL_TEXTURE7);
				glBindTexture(GL_TEXTURE_2D, 0);
				glActiveTexture(GL_TEXTURE0);
			}

			/* disable bindings */
			GPU_texture_unbind(src);
			GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
			GPU_texture_unbind(fx->depth_buffer);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* lens flare pass, mirrors World > Weather > Lens Flare from the in-game filter */
	if (fx->sce_effects & SCENE_FX_FLAG_LENSFLARE) {
		GPUShader *lensflare_shader;
		lensflare_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_LENSFLARE, is_persp);
		if (lensflare_shader && scene->world) {
			float sunpos[3] = {0.5f, 0.0f, 0.0f};

			/* Same convention as the light scatter pass above: world-space direction
			 * of the World Sun object, projected to screen space in the shader. */
			if (scene->world_sun) {
				Object *sun = scene->world_sun;
				copy_v3_v3(sunpos, sun->obmat[2]);
			}

			/* Not animated (timer = 0): the 3D View isn't redrawn every frame outside
			 * Play/animation playback, so a moving flicker would just look stuck between
			 * redraws. Position, scale and sun occlusion still update live. */
			float flare_params[4] = {scene->world->flare_scale, scene->world->flare_intensity, 0.0f,
			                          (float)scene->world->flare_quality};
			float viewport_size[2] = {fx->viewsize_w, fx->viewsize_h};

			GPULENSFLAREShaderInterface *interface = GPU_shader_get_interface(lensflare_shader);

			GPU_shader_bind(lensflare_shader);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(lensflare_shader, interface->color_uniform, src);

			GPU_texture_bind(fx->depth_buffer, numslots++);
			GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
			GPU_shader_uniform_texture(lensflare_shader, interface->depth_uniform, fx->depth_buffer);

			GPU_shader_uniform_vector(lensflare_shader, interface->sunpos_uniform, 3, 1, sunpos);
			GPU_shader_uniform_vector(lensflare_shader, interface->flare_params_uniform, 4, 1, flare_params);
			GPU_shader_uniform_vector(lensflare_shader, interface->viewport_size_uniform, 2, 1, viewport_size);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			/* disable bindings */
			GPU_texture_unbind(src);
			GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
			GPU_texture_unbind(fx->depth_buffer);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* rain pass, mirrors World > Weather > Rain from the in-game filter (RAS_Rain2DFilter.glsl) */
	if (fx->sce_effects & SCENE_FX_FLAG_RAIN) {
		GPUShader *rain_shader;
		rain_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_RAIN, is_persp);
		if (rain_shader && scene->world) {
			World *world = scene->world;

			/* Real elapsed time, not frame time: the viewport isn't redrawn every
			 * frame outside Play/animation playback, so scene->r.cfra-based time
			 * would look frozen. ED_view3d_realtime_viewport_update() (triggered
			 * from rna_World_draw_update) keeps a timer redrawing the viewport
			 * while rain/clouds speed is non-zero, so this keeps advancing. */
			float rain_params1[4] = {world->rain_intensity, world->rain_speed, world->rain_wind, world->rain_darken};
			float rain_params2[4] = {
			    world->rain_ripple, (float)fmod(PIL_check_seconds_timer(), 10000.0),
			    (world->weather_flag & WO_WEATHER_RAIN_DROPLETS) ? 1.0f : 0.0f,
			    (world->weather_flag & WO_WEATHER_RAIN_RIPPLE) ? 1.0f : 0.0f};
			float rain_params3[4] = {world->rain_density, world->rain_ripple_distance, world->rain_ripple_min_up, world->rain_splash_distance};
			float rain_params4[4] = {
			    (world->weather_flag & WO_WEATHER_RAIN_SPLASH) ? 1.0f : 0.0f,
			    world->rain_splash_size, world->rain_splash_rate, world->rain_splash_intensity};
			float rain_streak_width = (world->rain_streak_width > 0.0f) ? world->rain_streak_width : 1.0f;
			float rain_ripple_normal = (world->rain_ripple_normal > 0.0f) ? world->rain_ripple_normal : 1.0f;
			float rain_params5[4] = {world->rain_ripple_size, world->rain_ripple_rate,
			                         world->rain_splash_normal, world->rain_splash_min_up};
			float rain_lightning[4] = {0.0f, 0.0f, 0.5f, 0.5f};
			unsigned int lightning_seed;
			if ((world->weather_flag & WO_WEATHER_RAIN_LIGHTNING) &&
			    BKE_rain_lightning_eval(world->rain_lightning_rate, world->rain_lightning_intensity,
			                            PIL_check_seconds_timer(), &rain_lightning[0], &rain_lightning[1],
			                            &lightning_seed) &&
			    rain_lightning[1] > 0.0f)
			{
				/* Bolt center on screen, for the halo in the sky (same bolt as view3d_rain.c). */
				RainLightningBolt bolt;
				float viewinv[4][4], persmat[4][4], co[4];
				const float clip_end = is_persp ? projmat[3][2] / (projmat[2][2] + 1.0f) : 0.0f;
				invert_m4_m4(viewinv, viewmat);
				BKE_rain_lightning_view_bolt(lightning_seed, viewinv, clip_end, world->rain_lightning_distance,
				                             world->rain_lightning_width,
				                             (world->weather_flag & WO_WEATHER_RAIN_LIGHTNING_SIDE) != 0, &bolt);
				mul_m4_m4m4(persmat, projmat, viewmat);
				copy_v3_v3(co, bolt.center);
				co[3] = 1.0f;
				mul_m4_v4(persmat, co);
				if (co[3] > 0.0f) {
					rain_lightning[2] = co[0] / co[3] * 0.5f + 0.5f;
					rain_lightning[3] = co[1] / co[3] * 0.5f + 0.5f;
				}
				else {
					rain_lightning[1] = 0.0f;
				}
			}
			else {
				rain_lightning[1] = 0.0f;
			}
			float rain_style = (world->rain_style == WO_RAIN_STYLE_VOLUMETRIC) ? 1.0f : 0.0f;
			/* Volumetric fall offset, wrapped in double: the timer is the PC uptime, and
			 * time * speed * 500 in the shader's float lost every fraction after a few hours,
			 * so the streaks' fract() stayed at 0 and the rain vanished. */
			float rain_fall_phase = (float)fmod(PIL_check_seconds_timer() * world->rain_speed * 500.0, 20480.0);
			float rain_puddle1[4] = {(world->weather_flag & WO_WEATHER_RAIN_PUDDLES) ?
			                         1.0f + ((world->weather_flag & WO_WEATHER_RAIN_RIPPLE_PUDDLE) ? 1.0f : 0.0f) +
			                         ((world->weather_flag & WO_WEATHER_RAIN_SPLASH_PUDDLE) ? 2.0f : 0.0f) : 0.0f,
			                         world->rain_puddle_amount, world->rain_puddle_size, world->rain_puddle_darkness};
			float rain_puddle2[4] = {world->rain_puddle_reflection, world->rain_puddle_distance,
			                         world->rain_puddle_min_up, (world->weather_flag & WO_WEATHER_RAIN_PUDDLE_SSR) ? 1.0f : 0.0f};
			float rain_sky_horizon[3] = {world->horr, world->horg, world->horb};
			float rain_sky_zenith[3] = {world->zenr, world->zeng, world->zenb};

			GPURAINShaderInterface *interface = GPU_shader_get_interface(rain_shader);

			GPU_shader_bind(rain_shader);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(rain_shader, interface->color_uniform, src);

			GPU_texture_bind(fx->depth_buffer, numslots++);
			GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
			GPU_shader_uniform_texture(rain_shader, interface->depth_uniform, fx->depth_buffer);

			GPU_shader_uniform_vector(rain_shader, interface->rain_params1_uniform, 4, 1, rain_params1);
			GPU_shader_uniform_vector(rain_shader, interface->rain_params2_uniform, 4, 1, rain_params2);
			GPU_shader_uniform_vector(rain_shader, interface->rain_params3_uniform, 4, 1, rain_params3);
			GPU_shader_uniform_vector(rain_shader, interface->rain_color_uniform, 3, 1, world->rain_color);
			GPU_shader_uniform_vector(rain_shader, interface->rain_style_uniform, 1, 1, &rain_style);
			GPU_shader_uniform_vector(rain_shader, interface->rain_fall_phase_uniform, 1, 1, &rain_fall_phase);
			GPU_shader_uniform_vector(rain_shader, interface->rain_params4_uniform, 4, 1, rain_params4);
			GPU_shader_uniform_vector(rain_shader, interface->rain_lightning_uniform, 4, 1, rain_lightning);
			GPU_shader_uniform_vector(rain_shader, interface->rain_streak_width_uniform, 1, 1, &rain_streak_width);
			GPU_shader_uniform_vector(rain_shader, interface->rain_ripple_normal_uniform, 1, 1, &rain_ripple_normal);
			GPU_shader_uniform_vector(rain_shader, interface->rain_params5_uniform, 4, 1, rain_params5);
			GPU_shader_uniform_vector(rain_shader, interface->rain_puddle1_uniform, 4, 1, rain_puddle1);
			GPU_shader_uniform_vector(rain_shader, interface->rain_puddle2_uniform, 4, 1, rain_puddle2);
			/* Wet Surfaces: one level per redraw (wets/dries over time), applied in this pass. */
			{
				const float rain_wet[4] = {BKE_world_rain_wet_level(world, PIL_check_seconds_timer()),
				                           world->rain_wet_darkness, world->rain_wet_gloss, world->rain_wet_distance};
				GPU_shader_uniform_vector(rain_shader, interface->rain_wet_uniform, 4, 1, rain_wet);
				const float rain_wet_smooth[4] = {(float)world->rain_wet_smooth_steps, world->rain_wet_smooth_radius,
				                                  cosf(world->rain_wet_smooth_angle), world->rain_wet_smooth_distance};
				GPU_shader_uniform_vector(rain_shader, interface->rain_wet_smooth_uniform, 4, 1, rain_wet_smooth);
				GPU_shader_uniform_vector(rain_shader, interface->rain_wet_smooth_strength_uniform, 1, 1,
				                          &world->rain_wet_smooth_strength);
			}
			GPU_shader_uniform_vector(rain_shader, interface->rain_sky_horizon_uniform, 3, 1, rain_sky_horizon);
			GPU_shader_uniform_vector(rain_shader, interface->rain_sky_zenith_uniform, 3, 1, rain_sky_zenith);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			/* disable bindings */
			GPU_texture_unbind(src);
			GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
			GPU_texture_unbind(fx->depth_buffer);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* Volumetric Fog pass, mirrors the in-game filter (RAS_VolumetricFog2DFilter.glsl) */
	if (fx->sce_effects & SCENE_FX_FLAG_VFOG) {
		GPUShader *vfog_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_VFOG, is_persp);
		if (vfog_shader && scene->world) {
			GPUVFOGShaderInterface *interface = GPU_shader_get_interface(vfog_shader);
			float data[GPU_VFOG_DATA_VEC4][4], mats[7][4][4], viewinv[4][4];
			unsigned int shadow_tex[3];
			invert_m4_m4(viewinv, viewmat);
			gpu_vfog_fill(scene, scene->world, viewinv[3], data, mats, shadow_tex);
			const float frame_f = (float)(fx->vfog_frame++ & 63);

			GPU_shader_bind(vfog_shader);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(vfog_shader, interface->color_uniform, src);

			GPU_texture_bind(fx->depth_buffer, numslots++);
			GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
			GPU_shader_uniform_texture(vfog_shader, interface->depth_uniform, fx->depth_buffer);

			GPU_shader_uniform_vector(vfog_shader, interface->data_uniform, 4, GPU_VFOG_DATA_VEC4, (float *)data);
			glUniformMatrix4fv(interface->mats_uniform, 7, GL_FALSE, (float *)mats);
			GPU_shader_uniform_vector(vfog_shader, interface->frame_uniform, 1, 1, &frame_f);
			/* Spot shadow maps on units 6/7, Sun on 8 (free: the clouds history is unbound after its pass). */
			for (int i = 0; i < 3; i++) {
				glActiveTexture(GL_TEXTURE6 + i);
				glBindTexture(GL_TEXTURE_2D, shadow_tex[i]);
			}
			glActiveTexture(GL_TEXTURE0);
			glUniform1i(interface->shadow0_uniform, 6);
			glUniform1i(interface->shadow1_uniform, 7);
			glUniform1i(interface->shadow2_uniform, 8);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			for (int i = 0; i < 3; i++) {
				glActiveTexture(GL_TEXTURE6 + i);
				glBindTexture(GL_TEXTURE_2D, 0);
			}
			glActiveTexture(GL_TEXTURE0);

			/* disable bindings */
			GPU_texture_unbind(src);
			GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
			GPU_texture_unbind(fx->depth_buffer);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* Volumetric Lighting pass, mirrors the in-game filter (RAS_VolumetricLighting2DFilter.glsl) */
	if (fx->sce_effects & GPU_SCENEFX_VOLUMETRIC) {
		GPUShader *sh = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_VOLUMETRIC, is_persp);
		if (sh && scene->scenefx_settings.volumetric) {
			GPUVolumetricData d;
			float invproj[4][4];
			char name[16];
			gpu_volumetric_fill(scene, scene->scenefx_settings.volumetric, viewmat, &d);
			invert_m4_m4(invproj, projmat);

			GPU_shader_bind(sh);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, "colorbuffer"), src);

			GPU_texture_bind(fx->depth_buffer, numslots++);
			GPU_texture_filter_mode(fx->depth_buffer, false, false, false);
			GPU_shader_uniform_texture(sh, GPU_shader_get_uniform(sh, "depthbuffer"), fx->depth_buffer);

			glUniformMatrix4fv(GPU_shader_get_uniform(sh, "vol_invproj"), 1, GL_FALSE, (float *)invproj);
			GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "vol_params"), 4, 1, d.params);
			GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "vol_pos"), 4, GPU_VOL_LIGHTS, (float *)d.pos);
			GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "vol_dir"), 4, GPU_VOL_LIGHTS, (float *)d.dir);
			GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "vol_col"), 4, GPU_VOL_LIGHTS, (float *)d.col);
			GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "vol_info"), 4, GPU_VOL_LIGHTS, (float *)d.info);
			GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "vol_cone"), 4, GPU_VOL_LIGHTS, (float *)d.cone);
			GPU_shader_uniform_vector(sh, GPU_shader_get_uniform(sh, "vol_sun"), 4, 3, (float *)d.sun);
			glUniformMatrix4fv(GPU_shader_get_uniform(sh, "vol_mats"), GPU_VOL_SPOT_SHADOWS + 1, GL_FALSE, (float *)d.mats);
			/* Shadow maps from unit 6 on, free here (the fog unbinds its own). */
			for (int i = 0; i <= GPU_VOL_SPOT_SHADOWS; i++) {
				if (i < GPU_VOL_SPOT_SHADOWS) {
					BLI_snprintf(name, sizeof(name), "vol_shadow%d", i);
				}
				else {
					BLI_strncpy(name, "vol_sunshadow", sizeof(name));
				}
				glActiveTexture(GL_TEXTURE6 + i);
				glBindTexture(GL_TEXTURE_2D, d.shadow_tex[i]);
				glUniform1i(GPU_shader_get_uniform(sh, name), 6 + i);
			}
			glActiveTexture(GL_TEXTURE0);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			for (int i = 0; i <= GPU_VOL_SPOT_SHADOWS; i++) {
				glActiveTexture(GL_TEXTURE6 + i);
				glBindTexture(GL_TEXTURE_2D, 0);
			}
			glActiveTexture(GL_TEXTURE0);

			/* disable bindings */
			GPU_texture_unbind(src);
			GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
			GPU_texture_unbind(fx->depth_buffer);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* Underwater pass, mirrors the in-game filter (RAS_Underwater2DFilter.glsl): over the fog, before DOF */
	if (fx->sce_effects & GPU_SCENEFX_UNDERWATER) {
		GPUShader *uw_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_UNDERWATER, is_persp);
		if (uw_shader) {
			GPUUNDERWATERShaderInterface *interface = GPU_shader_get_interface(uw_shader);

			GPU_shader_bind(uw_shader);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(uw_shader, interface->color_uniform, src);

			GPU_texture_bind(fx->depth_buffer, numslots++);
			GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
			GPU_shader_uniform_texture(uw_shader, interface->depth_uniform, fx->depth_buffer);

			GPU_shader_uniform_vector(uw_shader, interface->data_uniform, 4, 8, (float *)fx->underwater_data);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			/* disable bindings */
			GPU_texture_unbind(src);
			GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
			GPU_texture_unbind(fx->depth_buffer);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* camera lens pass (chromatic aberration, vignette, fisheye) and film grain, one pass like the
	 * in-game camera lens filter, with the same math (gpu_shader_camera_lens_lib.glsl) */
	/* Custom Filters with a pass number below the camera lens (the game's FILTERPASS order) */
	/* one bgl_Frame per drawn frame, shared by filters and compositor */
	if (fx->sce_effects & (GPU_SCENEFX_2D_FILTERS | GPU_SCENEFX_NODE_COMPOSITOR)) {
		fx->node_frame++;
	}
	if (fx->sce_effects & GPU_SCENEFX_2D_FILTERS) {
		gpu_fx_filter_draw(fx, 0, fx->filter_num_before, &passes_left, ofs, &src, &target, viewmat, projmat);
		numslots = 0;
	}

	if (fx->sce_effects & (SCENE_FX_FLAG_GRAIN | GPU_SCENEFX_CAMERA_LENS)) {
		GPUShader *grain_shader;
		grain_shader = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_CAMERA_LENS, is_persp);
		if (grain_shader) {
			GPUCAMERALENSShaderInterface *interface = GPU_shader_get_interface(grain_shader);
			const bool use_grain = (fx->sce_effects & SCENE_FX_FLAG_GRAIN) != 0;
			const bool use_lens = (fx->sce_effects & GPU_SCENEFX_CAMERA_LENS) != 0;
			/* Seed from real time: the viewport isn't redrawn every frame, so the grain
			 * just changes on each redraw. Kept small for float precision. */
			float grain_params[4] = {use_grain ? scenefx.grain_strength : 0.0f,
			                         (float)((int)(PIL_check_seconds_timer() * 60.0) % 1000) * 0.05f,
			                         (float)fx->gbuffer_dim[0], (float)fx->gbuffer_dim[1]};
			float lens_params[4] = {0.0f, 0.0f, 0.0f, 0.0f};
			float lens_frame[4] = {0.0f, 0.0f, 1.0f, 1.0f};
			if (use_lens) {
				copy_v4_v4(lens_params, fx->camera_lens_params);
				const float *f = fx->camera_lens_frame;
				/* Frame in pixels over the buffer size (with a scissor the buffer is one pixel
				 * larger than the region); none = the whole buffer (offscreen camera render). */
				if (f[2] > 0.0f && f[3] > 0.0f && fx->gbuffer_dim[0] > 0 && fx->gbuffer_dim[1] > 0) {
					lens_frame[0] = f[0] / fx->gbuffer_dim[0];
					lens_frame[1] = f[1] / fx->gbuffer_dim[1];
					lens_frame[2] = f[2] / fx->gbuffer_dim[0];
					lens_frame[3] = f[3] / fx->gbuffer_dim[1];
				}
			}

			GPU_shader_bind(grain_shader);

			GPU_texture_bind(src, numslots++);
			GPU_shader_uniform_texture(grain_shader, interface->color_uniform, src);
			GPU_shader_uniform_vector(grain_shader, interface->grain_params_uniform, 4, 1, grain_params);
			GPU_shader_uniform_vector(grain_shader, interface->lens_params_uniform, 4, 1, lens_params);
			GPU_shader_uniform_vector(grain_shader, interface->lens_frame_uniform, 4, 1, lens_frame);
			float screen_vignette[2] = {0.0f, 0.0f};
			if ((scenefx.vignette_flag & (SCENE_VIGNETTE_USE | SCENE_VIGNETTE_EDITOR)) ==
			    (SCENE_VIGNETTE_USE | SCENE_VIGNETTE_EDITOR))
			{
				screen_vignette[0] = scenefx.vignette_size;
				screen_vignette[1] = scenefx.vignette_radius;
			}
			GPU_shader_uniform_vector(grain_shader, interface->screen_vignette_uniform, 2, 1, screen_vignette);

			/* draw */
			gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

			/* disable bindings */
			GPU_texture_unbind(src);

			/* may not be attached, in that case this just returns */
			if (target) {
				GPU_framebuffer_texture_detach(target);
				if (ofs) {
					GPU_offscreen_bind(ofs, false);
				}
				else {
					GPU_framebuffer_restore();
				}
			}

			/* swap here, after src/target have been unbound */
			SWAP(GPUTexture *, target, src);
			numslots = 0;
		}
	}

	/* game compositor (Use Nodes), after the camera lens as in the game's filter order */
	if (fx->sce_effects & GPU_SCENEFX_NODE_COMPOSITOR) {
		const int last = fx->node_num_stages - 1;
		if (!gpu_fx_node_draw_caches(fx, src, viewmat, projmat)) {
			/* This frame reads empty caches; the next redraw leaves the preview off. */
			fprintf(stderr, "Compositing preview: cache textures failed\n");
			fx->node_failed = true;
		}
		gpu_fx_node_bind_stage(fx, last, src, viewmat, projmat);

		/* draw */
		gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

		gpu_fx_stage_unbind(fx, &fx->node_stages[last], src);

		/* may not be attached, in that case this just returns */
		if (target) {
			GPU_framebuffer_texture_detach(target);
			if (ofs) {
				GPU_offscreen_bind(ofs, false);
			}
			else {
				GPU_framebuffer_restore();
			}
		}

		/* swap here, after src/target have been unbound */
		SWAP(GPUTexture *, target, src);
		numslots = 0;
	}

	/* Custom Filters from the camera lens pass on (after the compositor, as in the game) */
	if (fx->sce_effects & GPU_SCENEFX_2D_FILTERS) {
		gpu_fx_filter_draw(fx, fx->filter_num_before, fx->filter_num_stages, &passes_left, ofs, &src, &target,
		                   viewmat, projmat);
		numslots = 0;
	}

	/* second pass, dof */
	if (fx->effects & GPU_FX_FLAG_DOF) {
		const GPUDOFSettings *fx_dof = fx->settings.dof;
		float dof_params[4];
		float scale = scene->unit.system ? scene->unit.scale_length : 1.0f;
		/* this is factor that converts to the scene scale. focal length and sensor are expressed in mm
		 * unit.scale_length is how many meters per blender unit we have. We want to convert to blender units though
		 * because the shader reads coordinates in world space, which is in blender units.
		 * Note however that focus_distance is already in blender units and shall not be scaled here (see T48157). */
		float scale_camera = 0.001f / scale;
		/* we want radius here for the aperture number  */
		float aperture = 0.5f * scale_camera * fx_dof->focal_length / fx_dof->fstop;

		dof_params[0] = aperture * fabsf(scale_camera * fx_dof->focal_length /
		                                 (fx_dof->focus_distance - scale_camera * fx_dof->focal_length));
		dof_params[1] = fx_dof->focus_distance;
		dof_params[2] = fx->gbuffer_dim[0] / (scale_camera * fx_dof->sensor);
		dof_params[3] = fx_dof->num_blades;

		if (fx->dof_high_quality) {
			GPUShader *dof_shader_pass1, *dof_shader_pass2, *dof_shader_pass3;

			/* custom shaders close to the effect described in CryEngine 3 Graphics Gems */
			dof_shader_pass1 = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_ONE, is_persp);
			dof_shader_pass2 = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_TWO, is_persp);
			dof_shader_pass3 = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_THREE, is_persp);

			/* error occured, restore framebuffers and return */
			if (!(dof_shader_pass1 && dof_shader_pass2 && dof_shader_pass3)) {
				GPU_framebuffer_texture_unbind(fx->gbuffer, NULL);
				GPU_framebuffer_restore();
				glDisableClientState(GL_VERTEX_ARRAY);
				glDisableClientState(GL_TEXTURE_COORD_ARRAY);

				GPU_shader_unbind();
				glBindBuffer(GL_ARRAY_BUFFER, 0);
				return false;
			}

			/* pass first, downsample the color buffer to near/far targets and calculate coc texture */
			{
				float invrendertargetdim[2] = {1.0f / fx->dof_downsampled_w, 1.0f / fx->dof_downsampled_h};

				GPUDOFHQPassOneInterface *interface = GPU_shader_get_interface(dof_shader_pass1);

				GPU_shader_bind(dof_shader_pass1);

				GPU_shader_uniform_vector(dof_shader_pass1, interface->dof_uniform, 4, 1, dof_params);
				GPU_shader_uniform_vector(dof_shader_pass1, interface->invrendertargetdim_uniform, 2, 1, invrendertargetdim);
				GPU_shader_uniform_vector(dof_shader_pass1, interface->viewvecs_uniform, 4, 3, viewvecs[0]);

				GPU_shader_uniform_vector(dof_shader_pass1, interface->invrendertargetdim_uniform, 2, 1, invrendertargetdim);

				GPU_texture_bind(fx->depth_buffer, numslots++);
				GPU_texture_filter_mode(fx->depth_buffer, false, false, false);
				GPU_shader_uniform_texture(dof_shader_pass1, interface->depth_uniform, fx->depth_buffer);

				GPU_texture_bind(src, numslots++);
				/* disable filtering for the texture so custom downsample can do the right thing */
				GPU_texture_filter_mode(src, false, false, false);
				GPU_shader_uniform_texture(dof_shader_pass2, interface->color_uniform, src);

				/* target is the downsampled coc buffer */
				GPU_framebuffer_texture_attach(fx->gbuffer, fx->dof_half_downsampled_near, 0, NULL);
				GPU_framebuffer_texture_attach(fx->gbuffer, fx->dof_half_downsampled_far, 1, NULL);
				GPU_framebuffer_texture_attach(fx->gbuffer, fx->dof_nearfar_coc, 2, NULL);
				/* binding takes care of setting the viewport to the downsampled size */
				GPU_framebuffer_slots_bind(fx->gbuffer, 0);

				GPU_framebuffer_check_valid(fx->gbuffer, NULL);

				glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
				/* disable bindings */
				GPU_texture_filter_mode(src, false, true, false);
				GPU_texture_unbind(src);
				GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
				GPU_texture_unbind(fx->depth_buffer);

				GPU_framebuffer_texture_detach(fx->dof_half_downsampled_near);
				GPU_framebuffer_texture_detach(fx->dof_half_downsampled_far);
				GPU_framebuffer_texture_detach(fx->dof_nearfar_coc);
				GPU_framebuffer_texture_unbind(fx->gbuffer, fx->dof_half_downsampled_near);

				numslots = 0;
			}

			/* second pass, shoot quads for every pixel in the downsampled buffers, scaling according
			 * to circle of confusion */
			{
				int rendertargetdim[2] = {fx->dof_downsampled_w, fx->dof_downsampled_h};
				float selection[2] = {0.0f, 1.0f};

				GPUDOFHQPassTwoInterface *interface = GPU_shader_get_interface(dof_shader_pass2);

				GPU_shader_bind(dof_shader_pass2);

				GPU_shader_uniform_vector(dof_shader_pass2, interface->dof_uniform, 4, 1, dof_params);
				GPU_shader_uniform_vector_int(dof_shader_pass2, interface->rendertargetdim_uniform, 2, 1, rendertargetdim);
				GPU_shader_uniform_vector(dof_shader_pass2, interface->select_uniform, 2, 1, selection);

				GPU_texture_bind(fx->dof_nearfar_coc, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass2, interface->coc_uniform, fx->dof_nearfar_coc);

				GPU_texture_bind(fx->dof_half_downsampled_far, numslots++);
				GPU_texture_bind(fx->dof_half_downsampled_near, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass2, interface->color_uniform, fx->dof_half_downsampled_far);
				GPU_texture_filter_mode(fx->dof_half_downsampled_far, false, false, false);

				/* target is the downsampled coc buffer */
				GPU_framebuffer_texture_attach(fx->gbuffer, fx->dof_far_blur, 0, NULL);
				GPU_texture_bind_as_framebuffer(fx->dof_far_blur);

				glDisable(GL_DEPTH_TEST);
				glEnable(GL_BLEND);
				glBlendFunc(GL_ONE, GL_ONE);
				glPointSize(1.0f);
				/* have to clear the buffer unfortunately */
				glClearColor(0.0, 0.0, 0.0, 0.0);
				glClear(GL_COLOR_BUFFER_BIT);
				/* the draw call we all waited for, draw a point per pixel, scaled per circle of confusion */
				glDrawArraysInstancedARB(GL_POINTS, 0, 1, fx->dof_downsampled_w * fx->dof_downsampled_h);

				GPU_texture_unbind(fx->dof_half_downsampled_far);
				GPU_framebuffer_texture_detach(fx->dof_far_blur);

				GPU_shader_uniform_texture(dof_shader_pass2, interface->color_uniform, fx->dof_half_downsampled_near);
				GPU_texture_filter_mode(fx->dof_half_downsampled_near, false, false, false);

				selection[0] = 1.0f;
				selection[1] = 0.0f;

				GPU_shader_uniform_vector(dof_shader_pass2, interface->select_uniform, 2, 1, selection);

				GPU_framebuffer_texture_attach(fx->gbuffer, fx->dof_near_blur, 0, NULL);
				/* have to clear the buffer unfortunately */
				glClear(GL_COLOR_BUFFER_BIT);
				/* the draw call we all waited for, draw a point per pixel, scaled per circle of confusion */
				glDrawArraysInstancedARB(GL_POINTS, 0, 1, fx->dof_downsampled_w * fx->dof_downsampled_h);

				/* disable bindings */
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				glDisable(GL_BLEND);

				GPU_framebuffer_texture_detach(fx->dof_near_blur);

				GPU_texture_unbind(fx->dof_half_downsampled_near);
				GPU_texture_unbind(fx->dof_nearfar_coc);

				GPU_framebuffer_texture_unbind(fx->gbuffer, fx->dof_far_blur);
			}

			/* third pass, accumulate the near/far blur fields */
			{
				float invrendertargetdim[2] = {1.0f / fx->dof_downsampled_w, 1.0f / fx->dof_downsampled_h};

				GPUDOFHQPassThreeInterface *interface = GPU_shader_get_interface(dof_shader_pass3);

				GPU_shader_bind(dof_shader_pass3);

				GPU_shader_uniform_vector(dof_shader_pass3, interface->dof_uniform, 4, 1, dof_params);

				GPU_shader_uniform_vector(dof_shader_pass3, interface->invrendertargetdim_uniform, 2, 1, invrendertargetdim);
				GPU_shader_uniform_vector(dof_shader_pass3, interface->viewvecs_uniform, 4, 3, viewvecs[0]);

				GPU_texture_bind(fx->dof_near_blur, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass3, interface->near_uniform, fx->dof_near_blur);
				GPU_texture_filter_mode(fx->dof_near_blur, false, true, false);

				GPU_texture_bind(fx->dof_far_blur, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass3, interface->far_uniform, fx->dof_far_blur);
				GPU_texture_filter_mode(fx->dof_far_blur, false, true, false);

				GPU_texture_bind(fx->depth_buffer, numslots++);
				GPU_texture_filter_mode(fx->depth_buffer, false, false, false);
				GPU_shader_uniform_texture(dof_shader_pass3, interface->depth_uniform, fx->depth_buffer);

				GPU_texture_bind(src, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass3, interface->color_uniform, src);

				/* if this is the last pass, prepare for rendering on the frambuffer */
				gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

				glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

				/* disable bindings */
				GPU_texture_unbind(fx->dof_near_blur);
				GPU_texture_unbind(fx->dof_far_blur);
				GPU_texture_unbind(src);
				GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
				GPU_texture_unbind(fx->depth_buffer);

				/* may not be attached, in that case this just returns */
				if (target) {
					GPU_framebuffer_texture_detach(target);
					if (ofs) {
						GPU_offscreen_bind(ofs, false);
					}
					else {
						GPU_framebuffer_restore();
					}
				}

				numslots = 0;
			}
		}
		else {
			GPUShader *dof_shader_pass1, *dof_shader_pass2, *dof_shader_pass3, *dof_shader_pass4, *dof_shader_pass5;

			/* DOF effect has many passes but most of them are performed
			 * on a texture whose dimensions are 4 times less than the original
			 * (16 times lower than original screen resolution).
			 * Technique used is not very exact but should be fast enough and is based
			 * on "Practical Post-Process Depth of Field"
			 * see http://http.developer.nvidia.com/GPUGems3/gpugems3_ch28.html */
			dof_shader_pass1 = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_ONE, is_persp);
			dof_shader_pass2 = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_TWO, is_persp);
			dof_shader_pass3 = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_THREE, is_persp);
			dof_shader_pass4 = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_FOUR, is_persp);
			dof_shader_pass5 = GPU_shader_get_builtin_fx_shader(GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_FIVE, is_persp);

			/* error occured, restore framebuffers and return */
			if (!(dof_shader_pass1 && dof_shader_pass2 && dof_shader_pass3 && dof_shader_pass4 && dof_shader_pass5)) {
				GPU_framebuffer_texture_unbind(fx->gbuffer, NULL);
				GPU_framebuffer_restore();
				glDisableClientState(GL_VERTEX_ARRAY);
				glDisableClientState(GL_TEXTURE_COORD_ARRAY);

				GPU_shader_unbind();
				glBindBuffer(GL_ARRAY_BUFFER, 0);
				return false;
			}

			/* pass first, first level of blur in low res buffer */
			{
				float invrendertargetdim[2] = {1.0f / fx->gbuffer_dim[0], 1.0f / fx->gbuffer_dim[1]};

				GPUDOFPassOneInterface *interface = GPU_shader_get_interface(dof_shader_pass1);

				GPU_shader_bind(dof_shader_pass1);

				GPU_shader_uniform_vector(dof_shader_pass1, interface->dof_uniform, 4, 1, dof_params);
				GPU_shader_uniform_vector(dof_shader_pass1, interface->invrendertargetdim_uniform, 2, 1, invrendertargetdim);
				GPU_shader_uniform_vector(dof_shader_pass1, interface->viewvecs_uniform, 4, 3, viewvecs[0]);

				GPU_texture_bind(src, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass1, interface->color_uniform, src);

				GPU_texture_bind(fx->depth_buffer, numslots++);
				GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
				GPU_shader_uniform_texture(dof_shader_pass1, interface->depth_uniform, fx->depth_buffer);

				/* target is the downsampled coc buffer */
				GPU_framebuffer_texture_attach(fx->gbuffer, fx->dof_near_coc_buffer, 0, NULL);
				/* binding takes care of setting the viewport to the downsampled size */
				GPU_texture_bind_as_framebuffer(fx->dof_near_coc_buffer);

				glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
				/* disable bindings */
				GPU_texture_unbind(src);
				GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
				GPU_texture_unbind(fx->depth_buffer);

				GPU_framebuffer_texture_detach(fx->dof_near_coc_buffer);
				numslots = 0;
			}

			/* second pass, gaussian blur the downsampled image */
			{
				float invrendertargetdim[2] = {1.0f / GPU_texture_width(fx->dof_near_coc_blurred_buffer),
				                               1.0f / GPU_texture_height(fx->dof_near_coc_blurred_buffer)};
				float tmp = invrendertargetdim[0];
				invrendertargetdim[0] = 0.0f;

				GPUDOFPassTwoInterface *interface = GPU_shader_get_interface(dof_shader_pass2);

				dof_params[2] = GPU_texture_width(fx->dof_near_coc_blurred_buffer) / (scale_camera * fx_dof->sensor);

				/* Blurring vertically */
				GPU_shader_bind(dof_shader_pass2);

				GPU_shader_uniform_vector(dof_shader_pass2, interface->dof_uniform, 4, 1, dof_params);
				GPU_shader_uniform_vector(dof_shader_pass2, interface->invrendertargetdim_uniform, 2, 1, invrendertargetdim);
				GPU_shader_uniform_vector(dof_shader_pass2, interface->viewvecs_uniform, 4, 3, viewvecs[0]);

				GPU_texture_bind(fx->depth_buffer, numslots++);
				GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
				GPU_shader_uniform_texture(dof_shader_pass2, interface->depth_uniform, fx->depth_buffer);

				GPU_texture_bind(fx->dof_near_coc_buffer, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass2, interface->color_uniform, fx->dof_near_coc_buffer);

				/* use final buffer as a temp here */
				GPU_framebuffer_texture_attach(fx->gbuffer, fx->dof_near_coc_final_buffer, 0, NULL);

				/* Drawing quad */
				glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

				/* *unbind/detach */
				GPU_texture_unbind(fx->dof_near_coc_buffer);
				GPU_framebuffer_texture_detach(fx->dof_near_coc_final_buffer);

				/* Blurring horizontally */
				invrendertargetdim[0] = tmp;
				invrendertargetdim[1] = 0.0f;
				GPU_shader_uniform_vector(dof_shader_pass2, interface->invrendertargetdim_uniform, 2, 1, invrendertargetdim);

				GPU_texture_bind(fx->dof_near_coc_final_buffer, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass2, interface->color_uniform, fx->dof_near_coc_final_buffer);

				GPU_framebuffer_texture_attach(fx->gbuffer, fx->dof_near_coc_blurred_buffer, 0, NULL);
				glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

				/* *unbind/detach */
				GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
				GPU_texture_unbind(fx->depth_buffer);

				GPU_texture_unbind(fx->dof_near_coc_final_buffer);
				GPU_framebuffer_texture_detach(fx->dof_near_coc_blurred_buffer);

				dof_params[2] = fx->gbuffer_dim[0] / (scale_camera * fx_dof->sensor);

				numslots = 0;
			}

			/* third pass, calculate near coc */
			{
				GPUDOFPassThreeInterface *interface = GPU_shader_get_interface(dof_shader_pass3);

				GPU_shader_bind(dof_shader_pass3);

				GPU_texture_bind(fx->dof_near_coc_buffer, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass3, interface->near_coc_downsampled, fx->dof_near_coc_buffer);

				GPU_texture_bind(fx->dof_near_coc_blurred_buffer, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass3, interface->near_coc_blurred, fx->dof_near_coc_blurred_buffer);

				GPU_framebuffer_texture_attach(fx->gbuffer, fx->dof_near_coc_final_buffer, 0, NULL);

				glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
				/* disable bindings */
				GPU_texture_unbind(fx->dof_near_coc_buffer);
				GPU_texture_unbind(fx->dof_near_coc_blurred_buffer);

				/* unbinding here restores the size to the original */
				GPU_framebuffer_texture_detach(fx->dof_near_coc_final_buffer);

				numslots = 0;
			}

			/* fourth pass blur final coc once to eliminate discontinuities */
			{
				float invrendertargetdim[2] = {1.0f / GPU_texture_width(fx->dof_near_coc_blurred_buffer),
				                               1.0f / GPU_texture_height(fx->dof_near_coc_blurred_buffer)};

				GPUDOFPassFourInterface *interface = GPU_shader_get_interface(dof_shader_pass4);

				GPU_shader_bind(dof_shader_pass4);

				GPU_texture_bind(fx->dof_near_coc_final_buffer, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass4, interface->near_coc_downsampled, fx->dof_near_coc_final_buffer);
				GPU_shader_uniform_vector(dof_shader_pass4, interface->invrendertargetdim_uniform, 2, 1, invrendertargetdim);

				GPU_framebuffer_texture_attach(fx->gbuffer, fx->dof_near_coc_buffer, 0, NULL);

				glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
				/* disable bindings */
				GPU_texture_unbind(fx->dof_near_coc_final_buffer);

				/* unbinding here restores the size to the original */
				GPU_framebuffer_texture_unbind(fx->gbuffer, fx->dof_near_coc_buffer);
				GPU_framebuffer_texture_detach(fx->dof_near_coc_buffer);

				numslots = 0;
			}

			/* final pass, merge blurred layers according to final calculated coc */
			{
				float invrendertargetdim[2] = {1.0f / fx->gbuffer_dim[0], 1.0f / fx->gbuffer_dim[1]};

				GPUDOFPassFiveInterface *interface = GPU_shader_get_interface(dof_shader_pass5);

				GPU_shader_bind(dof_shader_pass5);

				GPU_shader_uniform_vector(dof_shader_pass5, interface->dof_uniform, 4, 1, dof_params);
				GPU_shader_uniform_vector(dof_shader_pass5, interface->invrendertargetdim_uniform, 2, 1, invrendertargetdim);
				GPU_shader_uniform_vector(dof_shader_pass5, interface->viewvecs_uniform, 4, 3, viewvecs[0]);

				GPU_texture_bind(src, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass5, interface->original_uniform, src);

				GPU_texture_bind(fx->dof_near_coc_blurred_buffer, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass5, interface->high_blurred_uniform, fx->dof_near_coc_blurred_buffer);

				GPU_texture_bind(fx->dof_near_coc_buffer, numslots++);
				GPU_shader_uniform_texture(dof_shader_pass5, interface->medium_blurred_uniform, fx->dof_near_coc_buffer);

				GPU_texture_bind(fx->depth_buffer, numslots++);
				GPU_texture_filter_mode(fx->depth_buffer, false, true, false);
				GPU_shader_uniform_texture(dof_shader_pass5, interface->depth_uniform, fx->depth_buffer);

				/* if this is the last pass, prepare for rendering on the frambuffer */
				gpu_fx_bind_render_target(&passes_left, fx, ofs, target);

				glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
				/* disable bindings */
				GPU_texture_unbind(fx->dof_near_coc_buffer);
				GPU_texture_unbind(fx->dof_near_coc_blurred_buffer);
				GPU_texture_unbind(src);
				GPU_texture_filter_mode(fx->depth_buffer, true, false, false);
				GPU_texture_unbind(fx->depth_buffer);

				/* may not be attached, in that case this just returns */
				if (target) {
					GPU_framebuffer_texture_detach(target);
					if (ofs) {
						GPU_offscreen_bind(ofs, false);
					}
					else {
						GPU_framebuffer_restore();
					}
				}

				SWAP(GPUTexture *, target, src);
				numslots = 0;
			}
		}
	}

	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glBindBuffer(GL_ARRAY_BUFFER, 0);

	GPU_shader_unbind();

	return true;
}

void GPU_fx_compositor_init_dof_settings(GPUDOFSettings *fx_dof)
{
	fx_dof->fstop = 128.0f;
	fx_dof->focal_length = 1.0f;
	fx_dof->focus_distance = 1.0f;
	fx_dof->sensor = 1.0f;
	fx_dof->num_blades = 6;
}

void GPU_fx_shader_init_interface(struct GPUShader *shader, GPUFXShaderEffect effect)
{
	if (!shader)
		return;

	switch (effect) {
		case GPU_SHADER_FX_SSAO:
		{
			GPUSSAOShaderInterface *interface = MEM_mallocN(sizeof(GPUSSAOShaderInterface), "GPUSSAOShaderInterface");

			interface->ssao_uniform = GPU_shader_get_uniform(shader, "ssao_params");
			interface->ssao_color_uniform = GPU_shader_get_uniform(shader, "ssao_color");
			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->viewvecs_uniform = GPU_shader_get_uniform(shader, "viewvecs");
			interface->ssao_sample_params_uniform = GPU_shader_get_uniform(shader, "ssao_sample_params");
			interface->ssao_concentric_tex = GPU_shader_get_uniform(shader, "ssao_concentric_tex");
			interface->ssao_jitter_uniform = GPU_shader_get_uniform(shader, "jitter_tex");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_ONE:
		{
			GPUDOFHQPassOneInterface *interface = MEM_mallocN(sizeof(GPUDOFHQPassOneInterface), "GPUDOFHQPassOneInterface");

			interface->invrendertargetdim_uniform = GPU_shader_get_uniform(shader, "invrendertargetdim");
			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->dof_uniform = GPU_shader_get_uniform(shader, "dof_params");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->viewvecs_uniform = GPU_shader_get_uniform(shader, "viewvecs");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_TWO:
		{
			GPUDOFHQPassTwoInterface *interface = MEM_mallocN(sizeof(GPUDOFHQPassTwoInterface), "GPUDOFHQPassTwoInterface");

			interface->rendertargetdim_uniform = GPU_shader_get_uniform(shader, "rendertargetdim");
			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->coc_uniform = GPU_shader_get_uniform(shader, "cocbuffer");
			interface->select_uniform = GPU_shader_get_uniform(shader, "layerselection");
			interface->dof_uniform = GPU_shader_get_uniform(shader, "dof_params");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_THREE:
		{
			GPUDOFHQPassThreeInterface *interface = MEM_mallocN(sizeof(GPUDOFHQPassThreeInterface), "GPUDOFHQPassThreeInterface");

			interface->dof_uniform = GPU_shader_get_uniform(shader, "dof_params");
			interface->invrendertargetdim_uniform = GPU_shader_get_uniform(shader, "invrendertargetdim");
			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->far_uniform = GPU_shader_get_uniform(shader, "farbuffer");
			interface->near_uniform = GPU_shader_get_uniform(shader, "nearbuffer");
			interface->viewvecs_uniform = GPU_shader_get_uniform(shader, "viewvecs");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_ONE:
		{
			GPUDOFPassOneInterface *interface = MEM_mallocN(sizeof(GPUDOFPassOneInterface), "GPUDOFPassOneInterface");

			interface->dof_uniform = GPU_shader_get_uniform(shader, "dof_params");
			interface->invrendertargetdim_uniform = GPU_shader_get_uniform(shader, "invrendertargetdim");
			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->viewvecs_uniform = GPU_shader_get_uniform(shader, "viewvecs");

			GPU_shader_set_interface(shader, interface);
			break;
		}
		case GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_TWO:
		{
			GPUDOFPassTwoInterface *interface = MEM_mallocN(sizeof(GPUDOFPassTwoInterface), "GPUDOFPassTwoInterface");

			interface->dof_uniform = GPU_shader_get_uniform(shader, "dof_params");
			interface->invrendertargetdim_uniform = GPU_shader_get_uniform(shader, "invrendertargetdim");
			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->viewvecs_uniform = GPU_shader_get_uniform(shader, "viewvecs");

			GPU_shader_set_interface(shader, interface);
			break;
		}
		case GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_THREE:
		{
			GPUDOFPassThreeInterface *interface = MEM_mallocN(sizeof(GPUDOFPassThreeInterface), "GPUDOFPassThreeInterface");

			interface->near_coc_downsampled = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->near_coc_blurred = GPU_shader_get_uniform(shader, "blurredcolorbuffer");

			GPU_shader_set_interface(shader, interface);
			break;
		}
		case GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_FOUR:
		{
			GPUDOFPassFourInterface *interface = MEM_mallocN(sizeof(GPUDOFPassFourInterface), "GPUDOFPassFourInterface");

			interface->near_coc_downsampled = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->invrendertargetdim_uniform = GPU_shader_get_uniform(shader, "invrendertargetdim");

			GPU_shader_set_interface(shader, interface);
			break;
		}
		case GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_FIVE:
		{
			GPUDOFPassFiveInterface *interface = MEM_mallocN(sizeof(GPUDOFPassFiveInterface), "GPUDOFPassFiveInterface");

			interface->medium_blurred_uniform = GPU_shader_get_uniform(shader, "mblurredcolorbuffer");
			interface->high_blurred_uniform = GPU_shader_get_uniform(shader, "blurredcolorbuffer");
			interface->dof_uniform = GPU_shader_get_uniform(shader, "dof_params");
			interface->invrendertargetdim_uniform = GPU_shader_get_uniform(shader, "invrendertargetdim");
			interface->original_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->viewvecs_uniform = GPU_shader_get_uniform(shader, "viewvecs");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_DEPTH_RESOLVE:
		{
			GPUDepthResolveInterface *interface = MEM_mallocN(sizeof(GPUDepthResolveInterface), "GPUDepthResolveInterface");

			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		/* SCENE_SHADER_FX */
		case GPU_SHADER_FX_BLOOM:
		{
			GPUBLOOMShaderInterface *interface = MEM_mallocN(sizeof(GPUBLOOMShaderInterface), "GPUBLOOMShaderInterface");

			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->bloom_uniform = GPU_shader_get_uniform(shader, "bloom_params");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_TONEMAP:
		{
			GPUTONEMAPShaderInterface *interface = MEM_mallocN(sizeof(GPUTONEMAPShaderInterface), "GPUTONEMAPShaderInterface");

			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->tonemapParams_uniform = GPU_shader_get_uniform(shader, "tonemapParams");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_LIGHTSCATTER:
		{
			GPULIGHTSCATTERShaderInterface *interface = MEM_mallocN(sizeof(GPULIGHTSCATTERShaderInterface), "GPULIGHTSCATTERShaderInterface");

			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->sunpos_uniform = GPU_shader_get_uniform(shader, "sunpos");
			interface->scatter_params_uniform = GPU_shader_get_uniform(shader, "scatter_params");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_SSR:
		{
			GPUSSRShaderInterface *interface = MEM_mallocN(sizeof(GPUSSRShaderInterface), "GPUSSRShaderInterface");

			interface->ssr_uniform = GPU_shader_get_uniform(shader, "ssr_params");
			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->viewvecs_uniform = GPU_shader_get_uniform(shader, "viewvecs");
			interface->ssr_jitter_uniform = GPU_shader_get_uniform(shader, "jitter_tex");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_FXAA:
		{
			GPUFXAAShaderInterface *interface = MEM_mallocN(sizeof(GPUFXAAShaderInterface), "GPUFXAAShaderInterface");

			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->viewport_size_uniform = GPU_shader_get_uniform(shader, "viewport_size");
			interface->fxaa_params_uniform = GPU_shader_get_uniform(shader, "fxaa_params");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_LENSFLARE:
		{
			GPULENSFLAREShaderInterface *interface = MEM_mallocN(sizeof(GPULENSFLAREShaderInterface), "GPULENSFLAREShaderInterface");

			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->sunpos_uniform = GPU_shader_get_uniform(shader, "sunpos");
			interface->flare_params_uniform = GPU_shader_get_uniform(shader, "flare_params");
			interface->viewport_size_uniform = GPU_shader_get_uniform(shader, "viewport_size");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_RAIN:
		{
			GPURAINShaderInterface *interface = MEM_mallocN(sizeof(GPURAINShaderInterface), "GPURAINShaderInterface");

			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->rain_params1_uniform = GPU_shader_get_uniform(shader, "rain_params1");
			interface->rain_params2_uniform = GPU_shader_get_uniform(shader, "rain_params2");
			interface->rain_params3_uniform = GPU_shader_get_uniform(shader, "rain_params3");
			interface->rain_color_uniform = GPU_shader_get_uniform(shader, "rain_color");
			interface->rain_style_uniform = GPU_shader_get_uniform(shader, "rain_style");
			interface->rain_fall_phase_uniform = GPU_shader_get_uniform(shader, "rain_fall_phase");
			interface->rain_params4_uniform = GPU_shader_get_uniform(shader, "rain_params4");
			interface->rain_lightning_uniform = GPU_shader_get_uniform(shader, "rain_lightning");
			interface->rain_streak_width_uniform = GPU_shader_get_uniform(shader, "rain_streak_width");
			interface->rain_ripple_normal_uniform = GPU_shader_get_uniform(shader, "rain_ripple_normal");
			interface->rain_params5_uniform = GPU_shader_get_uniform(shader, "rain_params5");
			interface->rain_puddle1_uniform = GPU_shader_get_uniform(shader, "rain_puddle1");
			interface->rain_puddle2_uniform = GPU_shader_get_uniform(shader, "rain_puddle2");
			interface->rain_wet_uniform = GPU_shader_get_uniform(shader, "rain_wet");
			interface->rain_wet_smooth_uniform = GPU_shader_get_uniform(shader, "rain_wet_smooth");
			interface->rain_wet_smooth_strength_uniform = GPU_shader_get_uniform(shader, "rain_wet_smooth_strength");
			interface->rain_sky_horizon_uniform = GPU_shader_get_uniform(shader, "rain_sky_horizon");
			interface->rain_sky_zenith_uniform = GPU_shader_get_uniform(shader, "rain_sky_zenith");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_CLOUDS:
		{
			GPUCLOUDSShaderInterface *interface = MEM_mallocN(sizeof(GPUCLOUDSShaderInterface), "GPUCLOUDSShaderInterface");

			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->clouds_params_uniform = GPU_shader_get_uniform(shader, "clouds_params");
			interface->clouds_color_uniform = GPU_shader_get_uniform(shader, "clouds_color");
			interface->clouds_mask_uniform = GPU_shader_get_uniform(shader, "clouds_mask");
			interface->sky_layers_params_uniform = GPU_shader_get_uniform(shader, "sky_layers_params");
			interface->sky_layers_color_uniform = GPU_shader_get_uniform(shader, "sky_layers_color");
			interface->clouds_quality_uniform = GPU_shader_get_uniform(shader, "clouds_quality");
			interface->vclouds_params1_uniform = GPU_shader_get_uniform(shader, "vclouds_params1");
			interface->vclouds_params2_uniform = GPU_shader_get_uniform(shader, "vclouds_params2");
			interface->vclouds_params3_uniform = GPU_shader_get_uniform(shader, "vclouds_params3");
			interface->vclouds_color_uniform = GPU_shader_get_uniform(shader, "vclouds_color");
			interface->vclouds_sundir_uniform = GPU_shader_get_uniform(shader, "vclouds_sundir");
			interface->history_uniform = GPU_shader_get_uniform(shader, "clouds_history");
			interface->history_depth_uniform = GPU_shader_get_uniform(shader, "clouds_history_depth");
			interface->history_valid_uniform = GPU_shader_get_uniform(shader, "clouds_history_valid");
			interface->history_viewproj_uniform = GPU_shader_get_uniform(shader, "clouds_history_viewproj");
			interface->frame_uniform = GPU_shader_get_uniform(shader, "clouds_frame");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		case GPU_SHADER_FX_UNDERWATER:
		{
			GPUUNDERWATERShaderInterface *interface = MEM_mallocN(sizeof(GPUUNDERWATERShaderInterface), "GPUUNDERWATERShaderInterface");

			interface->color_uniform = GPU_shader_get_uniform(shader, "bgl_RenderedTexture");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "bgl_DepthTexture");
			interface->data_uniform = GPU_shader_get_uniform(shader, "water_data");

			GPU_shader_set_interface(shader, interface);
			break;
		}
		case GPU_SHADER_FX_VFOG:
		{
			GPUVFOGShaderInterface *interface = MEM_mallocN(sizeof(GPUVFOGShaderInterface), "GPUVFOGShaderInterface");

			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->depth_uniform = GPU_shader_get_uniform(shader, "depthbuffer");
			interface->data_uniform = GPU_shader_get_uniform(shader, "vfog_data");
			interface->mats_uniform = GPU_shader_get_uniform(shader, "vfog_mats");
			interface->shadow0_uniform = GPU_shader_get_uniform(shader, "vfog_shadow0");
			interface->shadow1_uniform = GPU_shader_get_uniform(shader, "vfog_shadow1");
			interface->shadow2_uniform = GPU_shader_get_uniform(shader, "vfog_shadow2");
			interface->frame_uniform = GPU_shader_get_uniform(shader, "vfog_frame");

			GPU_shader_set_interface(shader, interface);
			break;
		}
		case GPU_SHADER_FX_CAMERA_LENS:
		{
			GPUCAMERALENSShaderInterface *interface = MEM_mallocN(sizeof(GPUCAMERALENSShaderInterface), "GPUCAMERALENSShaderInterface");

			interface->color_uniform = GPU_shader_get_uniform(shader, "colorbuffer");
			interface->lens_params_uniform = GPU_shader_get_uniform(shader, "lens_params");
			interface->lens_frame_uniform = GPU_shader_get_uniform(shader, "lens_frame");
			interface->grain_params_uniform = GPU_shader_get_uniform(shader, "grain_params");
			interface->screen_vignette_uniform = GPU_shader_get_uniform(shader, "screen_vignette");

			GPU_shader_set_interface(shader, interface);
			break;
		}

		default:
			break;
	}
}
