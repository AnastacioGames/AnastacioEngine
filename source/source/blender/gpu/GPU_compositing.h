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

/** \file GPU_compositing.h
 *  \ingroup gpu
 */

#ifndef __GPU_COMPOSITING_H__
#define __GPU_COMPOSITING_H__

#ifdef __cplusplus
extern "C" {
#endif

/* opaque handle for framebuffer compositing effects (defined in gpu_compositing.c )*/
typedef struct GPUFX GPUFX;
struct GPUDOFSettings;
struct GPUFXSettings;
struct GPUOffScreen;
struct GPUSSAOSettings;
struct GPUBLOOMSettings;
struct GPUTONEMAPSettings;
struct GPUShader;
struct Scene;
struct rcti;
enum eGPUFXFlags;

/**** Public API *****/

typedef enum GPUFXShaderEffect {
	/* Screen space ambient occlusion shader */
	GPU_SHADER_FX_SSAO = 1,

	/* depth of field passes. Yep, quite a complex effect */
	GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_ONE = 2,
	GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_TWO = 3,
	GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_THREE = 4,
	GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_FOUR = 5,
	GPU_SHADER_FX_DEPTH_OF_FIELD_PASS_FIVE = 6,

	/* high quality */
	GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_ONE = 7,
	GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_TWO = 8,
	GPU_SHADER_FX_DEPTH_OF_FIELD_HQ_PASS_THREE = 9,

	GPU_SHADER_FX_DEPTH_RESOLVE = 10,

	/* SCENE FX Shaders section */
	/* Bloom shader */
	GPU_SHADER_FX_BLOOM = 11,
	/* Tonemap shader */
	GPU_SHADER_FX_TONEMAP = 12,
	/* Light Scatter shader */
	GPU_SHADER_FX_LIGHTSCATTER = 13,
	/* Screen Space Reflections shader */
	GPU_SHADER_FX_SSR = 14,
	/* FXAA shader */
	GPU_SHADER_FX_FXAA = 15,
	/* Lens Flare shader */
	GPU_SHADER_FX_LENSFLARE = 16,
	/* Rain shader */
	GPU_SHADER_FX_RAIN = 17,
	/* Clouds shader */
	GPU_SHADER_FX_CLOUDS = 18,
	/* Camera lens shader: chromatic aberration, vignette, fisheye and film grain */
	GPU_SHADER_FX_CAMERA_LENS = 19,
	GPU_SHADER_FX_VFOG = 20,
	/* Camera inside a water volume */
	GPU_SHADER_FX_UNDERWATER = 21,
	/* Volumetric Lighting: glow of the lamps */
	GPU_SHADER_FX_VOLUMETRIC = 22,
} GPUFXShaderEffect;

/* keep in synch with enum above! */
#define MAX_FX_SHADERS 23

/* generate a new FX compositor */
GPUFX *GPU_fx_compositor_create(void);

/* destroy a text compositor */
void GPU_fx_compositor_destroy(GPUFX *fx);

/* initialize a framebuffer with size taken from the viewport */
/* Preview the active camera's lens effects (Camera > Game FX) in the next passes:
 * params = chromatic, vignette, vignette radius, fisheye (NULL turns it off);
 * frame = camera frame in the buffer in pixels: x min, y min, width, height (NULL = whole buffer). */
void GPU_fx_compositor_set_camera_lens(GPUFX *fx, const float params[4], const float frame[4]);

/* The view is inside a water volume: data = 8 vec4 as in RAS_Underwater2DFilter.glsl (NULL = not). */
void GPU_fx_compositor_set_underwater(GPUFX *fx, const float data[8][4]);

/* Preview of the game's compositor (KX_BuildCompositorShaders): one fragment shader per stage.
 * All but the last draw into texture "comp_cache<i>"; the last draws the frame. */
#define GPU_FX_NODE_MAX_CACHES 8
typedef struct GPUFXNodeUniform {
	char name[64];
	int size;  /* 1 (Value), 2, 4 (RGB) or 16 (mat4, column major) */
	bool is_int;  /* int/bool uniform (glUniform1i with ivalue) */
	int ivalue;
	float value[16];
} GPUFXNodeUniform;

typedef struct GPUFXNodeStage {
	char *shader;
	int caches[GPU_FX_NODE_MAX_CACHES];  /* earlier stages this one samples, unit = position */
	int num_caches;
	bool mipmap;
	GPUFXNodeUniform *uniforms;
	int num_uniforms;
	/* the game's TAA pass: reads "ge_TAAHistory" (this stage's output of the last draw) and gets
	 * "ge_FragOrigin" (window origin of its target); its output is kept for the next draw */
	bool history;
} GPUFXNodeStage;

/* Takes ownership of \a stages (MEM_ allocated, shader and uniforms too); NULL / 0 turns it off.
 * Shaders are rebuilt only when their text changes; uniform values are taken every call. */
void GPU_fx_compositor_set_node_stages(GPUFX *fx, GPUFXNodeStage *stages, int num_stages);
void GPU_fx_node_stages_free(GPUFXNodeStage *stages, int num_stages);

/* Preview of the scene's Custom Filter actuators: one single pass shader per stage (no caches),
 * in pass order; the first  num_before_lens run before the camera lens, the rest after the
 * compositor (the game's order). Same ownership and rebuild rules as the node stages. */
#define GPU_FX_FILTER_MAX 16
void GPU_fx_compositor_set_filter_stages(GPUFX *fx, GPUFXNodeStage *stages, int num_stages, int num_before_lens);
/* True when the last composite pass kept the output of its history stage (the next draw may read it). */
bool GPU_fx_compositor_history_kept(const GPUFX *fx);

/* Preview of the scene's Native SSGI with the game's shaders (RAS_SSGI2DFilter.glsl, trace at
 * 1/divisor, and RAS_SSGIImage2DFilter.glsl, the composition). The materials write their 4 SSGI
 * buffers (GPU_material_ssgi_slot) into extra attachments while GPU_fx_compositor_ssgi_targets
 * is on; the passes run first in the chain, as in the game. */
typedef struct GPUFXSSGISettings {
	const char *trace_shader, *image_shader;  /* not owned, must outlive the compositor */
	/* RAS_Temporal2DFilter.glsl, the game's temporal resolve of the trace (NULL: none) */
	const char *resolve_shader;
	int slot;  /* GPU_material_ssgi_slot, 0 = off */
	int divisor;  /* 1, 2 or 4 */
	float params[8];  /* ge_SSGIParams */
	float display[4];  /* ge_SSGIDisplay */
} GPUFXSSGISettings;
void GPU_fx_compositor_set_ssgi(GPUFX *fx, const GPUFXSSGISettings *settings);
/* Between compositor setup and the composite pass: on before the scene's objects, off after
 * them (overlays drawn later must not write the SSGI buffers). */
void GPU_fx_compositor_ssgi_targets(GPUFX *fx, bool enable);

bool GPU_fx_compositor_initialize_passes(
        struct Scene *scene, GPUFX *fx, const struct rcti *rect, const struct rcti *scissor_rect,
        const struct GPUFXSettings *fx_settings);

/* do compositing on the fx passes that have been initialized */
bool GPU_fx_do_composite_pass(
        GPUFX *fx, float viewmat[4][4], float projmat[4][4], bool is_persp,
        struct Scene *scene, struct GPUOffScreen *ofs);

/* bind new depth buffer for XRay pass */
void GPU_fx_compositor_setup_XRay_pass(GPUFX *fx, bool do_xray);

/* resolve a final depth buffer by compositing the XRay and normal depth buffers */
void GPU_fx_compositor_XRay_resolve(GPUFX *fx);

void GPU_fx_compositor_init_dof_settings(struct GPUDOFSettings *dof);


/* initialize and cache the shader unform interface for effects */
void GPU_fx_shader_init_interface(struct GPUShader *shader, GPUFXShaderEffect effect);
#ifdef __cplusplus
}
#endif

#endif // __GPU_COMPOSITING_H__
