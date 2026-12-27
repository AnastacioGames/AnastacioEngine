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

/** \file blender/gpu/intern/gpu_material.c
 *  \ingroup gpu
 *
 * Manages materials, lights and textures.
 */

#include <math.h>
#include <string.h>

#include "MEM_guardedalloc.h"

#include "DNA_lamp_types.h"
#include "DNA_node_types.h"
#include "DNA_material_types.h"
#include "DNA_object_types.h"
#include "DNA_scene_types.h"
#include "DNA_world_types.h"
#include "DNA_group_types.h"

#include "BLI_math.h"
#include "BLI_blenlib.h"
#include "BLI_utildefines.h"
#include "BLI_hash.h"

#include "BKE_anim.h"
#include "BKE_colorband.h"
#include "BKE_colortools.h"
#include "BKE_global.h"
#include "BKE_idprop.h"
#include "BKE_image.h"
#include "BKE_main.h"
#include "DNA_property_types.h"
#include "BKE_property.h"
#include "BKE_node.h"
#include "BKE_scene.h"
#include "BKE_group.h"
#include "BKE_text.h"

#include "IMB_imbuf_types.h"

#include "GPU_extensions.h"
#include "GPU_draw.h"
#include "GPU_framebuffer.h"
#include "GPU_env_preview.h"
#include "GPU_material.h"
#include "GPU_shader.h"
#include "GPU_render_profile.h"
#include "GPU_texture.h"

#include "gpu_codegen.h"
#include "gpu_private.h"

#ifdef __EMSCRIPTEN__
extern GLint emscripten_glGetFragDataLocation(GLuint program, const GLchar *name);
extern void emscripten_glDrawBuffers(GLsizei n, const GLenum *bufs);
/* GLEW leaves these pointers null on Web ("null function" in the colored shadow pass). */
extern void emscripten_glBlendEquation(GLenum mode);
extern void emscripten_glBlendEquationSeparate(GLenum mode_rgb, GLenum mode_alpha);
static void web_glDrawBuffer(GLenum buf)
{
	emscripten_glDrawBuffers(1, &buf);
}
#  undef glBlendEquation
#  undef glBlendEquationSeparate
#  undef glDrawBuffer
#  define glBlendEquation emscripten_glBlendEquation
#  define glBlendEquationSeparate emscripten_glBlendEquationSeparate
#  define glDrawBuffer web_glDrawBuffer
extern void emscripten_glBindFramebuffer(GLenum target, GLuint framebuffer);
#endif

#ifdef WITH_OPENSUBDIV
#  include "BKE_DerivedMesh.h"
#endif

/* Structs */

typedef enum DynMatProperty {
	DYN_LAMP_CO = 1,
	DYN_LAMP_VEC = 2,
	DYN_LAMP_IMAT = 4,
	DYN_LAMP_PERSMAT = 8,
	DYN_LAMP_AREAMAT = 16,
} DynMatProperty;


/* PCSS (Penumbra filter) is the most expensive shadow: the Low and Very Low quality presets (and
 * Auto on an integrated GPU, Web, Android) draw those lamps with the hard shadow instead. */
static bool gpu_pcss_allowed(const Scene *scene)
{
	if (!scene) {
		return true;
	}
	const int q = BKE_scene_quality_preset_resolve(scene->scenefx_settings.quality_preset);
	return q != SCENE_FX_QUALITY_LOW && q != SCENE_FX_QUALITY_VERY_LOW;
}

#ifdef __EMSCRIPTEN__
#  include <emscripten.h>

/* The same Web build runs on a computer and on a phone, in the browser or inside the Android app. An iPad says it
 * is a Mac, but with a touch screen. */
EM_JS(int, gpu_web_is_mobile, (void), {
	if (typeof navigator === 'undefined') return 0;
	const ua = navigator.userAgent || "";
	return (/Android|iPhone|iPad|iPod/i.test(ua) || (/Macintosh/.test(ua) && navigator.maxTouchPoints > 1)) ? 1 : 0;
});
#endif

/* Material water_quality: the lighter surface, chosen or by Auto on a phone. */
static bool gpu_water_simple(const Material *ma)
{
	if (ma->game.water_quality == GEMAT_WATER_QUALITY_AUTO) {
#if defined(__EMSCRIPTEN__)
		return gpu_web_is_mobile() != 0;
#elif defined(__ANDROID__)
		return true;
#else
		return false;
#endif
	}
	return ma->game.water_quality == GEMAT_WATER_QUALITY_SIMPLE;
}

/* True when this lamp is drawn with PCSS (filter 4 in the shaders). */
static bool gpu_lamp_pcss(const Scene *scene, const Lamp *la)
{
	return la->shadow_filter == LA_SHADOW_FILTER_PCF_PENUMBRA && la->samp > 1 && la->soft >= 0.01f &&
	       gpu_pcss_allowed(scene);
}

/* Set when a GPU lamp with cascades / Penumbra is created, so lamps of a LibLoad Main (not in
 * G.main) also turn on the SHADOW_CSM / SHADOW_PCSS shader stages when the materials recompile. */
static int gpu_csm_lamp_count = 0;
static int gpu_pcss_lamp_count = 0;
static int gpu_ies_lamp_count = 0;

static bool gpu_colored_shadows_used(void);

/* The lamp node tree has an IES Texture node (see GPU_lamp_ies_slot). */
static bool gpu_lamp_has_ies_node(const Lamp *la)
{
	if (la->use_nodes && la->nodetree) {
		for (const bNode *node = la->nodetree->nodes.first; node; node = node->next) {
			if (node->type == SH_NODE_TEX_IES) {
				return true;
			}
		}
	}
	return false;
}

/* Penumbra lamp that the quality preset turned into a hard shadow. */
static bool gpu_lamp_pcss_dropped(const Scene *scene, const Lamp *la)
{
	return la->shadow_filter == LA_SHADOW_FILTER_PCF_PENUMBRA && !gpu_pcss_allowed(scene);
}

static struct GPUWorld {
	float mistenabled;
	float mistype;
	float miststart;
	float mistdistance;
	float mistheight;
	float mistdensity;
	float mistintensity;
	float mistcol[4];
	float horicol[3];
	float ambcol[4];
	float zencol[3];
	float logfac;
	float linfac;
	float envlightenergy;
} GPUWorld;

#include "gpu_material_intern.h"


/* Forward declaration so shade_light_textures() can use this, while still keeping the code somewhat organized */
static void texture_rgb_blend(
        GPUMaterial *mat, GPUNodeLink *tex, GPUNodeLink *out, GPUNodeLink *fact, GPUNodeLink *facg,
        int blendtype, GPUNodeLink **in);

/* Functions */

GPUNodeLink *GPU_material_builtin(GPUMaterial *mat, GPUBuiltin builtin)
{
	const bool instancing = GPU_material_use_instancing(mat);

	if (instancing) {
		switch (builtin) {
			case GPU_OBJECT_MATRIX:
			{
				builtin = GPU_INSTANCING_MATRIX;
				break;
			}
			case GPU_INVERSE_OBJECT_MATRIX:
			{
				builtin = GPU_INSTANCING_INVERSE_MATRIX;
				break;
			}
			case GPU_OBCOLOR:
			{
				builtin = GPU_INSTANCING_COLOR;
				break;
			}
			case GPU_OBJECT_LAY:
			{
				builtin = GPU_INSTANCING_LAYER;
				break;
			}
			case GPU_OBJECT_INFO:
			{
				builtin = GPU_INSTANCING_INFO;
				break;
			}
			/* The per-object loc-to-view uniforms are never set for instanced draws
			 * (GPU_material_bind_uniforms is skipped): build them from the view matrix and the
			 * instance matrix, so nodes and GLSL Script @surface follow each instance. */
			case GPU_LOC_TO_VIEW_MATRIX:
			{
				GPUNodeLink *link;
				GPU_link(mat, "mat4_mul_m4m4", GPU_builtin(GPU_VIEW_MATRIX), GPU_builtin(GPU_INSTANCING_MATRIX), &link);
				return link;
			}
			case GPU_INVERSE_LOC_TO_VIEW_MATRIX:
			{
				GPUNodeLink *link;
				GPU_link(mat, "mat4_mul_m4m4", GPU_builtin(GPU_INSTANCING_INVERSE_MATRIX),
				         GPU_builtin(GPU_INVERSE_VIEW_MATRIX), &link);
				return link;
			}
			default:
			{
				break;
			}
		}
	}

	return GPU_builtin(builtin);
}

/* Forward declarations: implemented near gpu_material_add_script, used by gpu_material_construct_end
 * right after a failed GPU_generate_pass to find which GLSL Script node caused the error. */
static bool gpu_shader_error_find_node(const char *log, ListBase *scripts, char r_node_name[64]);

static GPUMaterial *GPU_material_construct_begin(Material *ma)
{
	GPUMaterial *material = MEM_callocN(sizeof(GPUMaterial), "GPUMaterial");

	material->ma = ma;

	return material;
}

float *GPU_material_retroreflection(GPUMaterial *material)
{
	static float zero = 0.0f;
	return material->ma ? &material->ma->retroreflect : &zero;
}

float *GPU_material_retroreflection_angle(GPUMaterial *material)
{
	static float zero = 0.0f;
	return material->ma ? &material->ma->retroreflect_angle : &zero;
}

static void gpu_material_set_attrib_id(GPUMaterial *material)
{
	GPUVertexAttribs *attribs = &material->attribs;
	GPUPass *pass = material->pass;
	if (!pass) {
		attribs->totlayer = 0;
		return;
	}

	GPUShader *shader = GPU_pass_shader(pass);
	if (!shader) {
		attribs->totlayer = 0;
		return;
	}

	/* convert from attribute number to the actual id assigned by opengl,
	 * in case the attrib does not get a valid index back, it was probably
	 * removed by the glsl compiler by dead code elimination */

	int b = 0;
	for (int a = 0; a < attribs->totlayer; a++) {
		char name[32];
		BLI_snprintf(name, sizeof(name), "att%d", attribs->layer[a].attribid);
		attribs->layer[a].glindex = GPU_shader_get_attribute(shader, name);

		BLI_snprintf(name, sizeof(name), "att%d_info", attribs->layer[a].attribid);
		attribs->layer[a].glinfoindoex = GPU_shader_get_uniform(shader, name);

		if (attribs->layer[a].glindex >= 0) {
			attribs->layer[b] = attribs->layer[a];
			b++;
		}
	}

	attribs->totlayer = b;

	attribs->barycentric = 0;
	material->baryuniformloc = GPU_shader_get_uniform(shader, "unfbaryattrib");
	material->envcheaploc = GPU_shader_get_uniform(shader, "unfenvcheap");
	material->skyenvloc = GPU_shader_get_uniform(shader, "unfskyenv");
	if (material->builtins & GPU_BARYCENTRIC) {
		attribs->barycentric = GPU_shader_get_attribute(shader, "attbary") + 1;
	}
}

/* Set by the viewport while it draws objects (gpu_draw.c): meshes then feed attbary. */
static bool gpu_viewport_barycentric = false;

void GPU_material_viewport_barycentric(bool enable)
{
	gpu_viewport_barycentric = enable;
}

/* PBR shading nodes never run GPU_shaderesult_set, so the compact G-buffer (GBUFF0, read by the
 * SSR filter) stayed unwritten and node materials never reflected. Write it here from the view
 * normal and the first Principled node's Roughness/Metallic (unlinked values). */
static void gpu_material_node_gbuffer0(GPUMaterial *material)
{
	static float default_rough = 0.5f, default_metal = 0.0f, spec = 0.5f, blend = 1.0f, alpha = 1.0f;
	Material *ma = material->ma;
	if (!ma || !material->scene || material->type != GPU_MATERIAL_TYPE_MESH ||
	    !GPU_material_use_new_shading_nodes(material) ||
	    (ma->game.alpha_blend != GEMAT_SOLID && ma->game.alpha_blend != GEMAT_CLIP)) {
		return;
	}
	for (unsigned short i = 0; i < GAME_ATTACHMENT_COUNT; ++i) {
		RenderAttachment *attachment = material->scene->gm.attachments[i];
		if (!attachment || attachment->type != GAME_ATTACHMENT_GBUFF0 || material->outlinks[i + 1]) {
			continue;
		}
		float *rough = &default_rough, *metal = &default_metal;
		if (ma->use_nodes && ma->nodetree) {
			for (bNode *node = ma->nodetree->nodes.first; node; node = node->next) {
				if (node->type != SH_NODE_BSDF_PRINCIPLED) {
					continue;
				}
				for (bNodeSocket *sock = node->inputs.first; sock; sock = sock->next) {
					if (sock->type != SOCK_FLOAT || !sock->default_value) {
						continue;
					}
					if (STREQ(sock->name, "Roughness")) {
						rough = &((bNodeSocketValueFloat *)sock->default_value)->value;
					}
					else if (STREQ(sock->name, "Metallic")) {
						metal = &((bNodeSocketValueFloat *)sock->default_value)->value;
					}
				}
				break;
			}
		}
		GPUNodeLink *vn = GPU_material_builtin(material, GPU_VIEW_NORMAL);
		GPU_link(material, "direction_transform_m4v3", vn, GPU_builtin(GPU_INVERSE_VIEW_MATRIX), &vn);
		GPU_link(material, "shade_gbuffer0", vn, GPU_uniform(metal), GPU_uniform(rough),
		         GPU_uniform(&spec), GPU_uniform(&blend), GPU_uniform(&alpha), &material->outlinks[i + 1]);
	}
}

/* GPU tessellation: material level > 0 and a texture slot with the Tessellation Height influence. */
static MTex *gpu_material_tessellation_slot(Material *ma)
{
	if (!ma || ma->game.tessellation_level <= 0 || !GPU_tessellation_materials()) {
		return NULL;
	}
	for (int i = 0; i < MAX_MTEX; i++) {
		MTex *mtex = ma->mtex[i];
		if ((ma->septex & (1 << i)) || !mtex || !(mtex->mapto & MAP_TESS_HEIGHT) || mtex->texco != TEXCO_UV ||
		    !mtex->tex || mtex->tex->type != TEX_IMAGE || !mtex->tex->ima)
		{
			continue;
		}
		return mtex;
	}
	return NULL;
}

bool GPU_material_wants_tessellation(Material *ma)
{
	return gpu_material_tessellation_slot(ma) != NULL;
}

static void gpu_material_tessellation(GPUMaterial *mat, GPUPassStages *stages)
{
	Material *ma = mat->ma;
	MTex *mtex = (mat->type == GPU_MATERIAL_TYPE_MESH) ? gpu_material_tessellation_slot(ma) : NULL;
	if (!mtex) {
		return;
	}
	GPUNodeLink *height = NULL;
	if (GPU_link(mat, "node_tess_height", GPU_attribute(CD_MTFACE, mtex->uvname),
	             GPU_image(mtex->tex->ima, &mtex->tex->iuser, false), &height))
	{
		stages->tess_height = height;
		stages->tess_factor = mtex->dispfac;
		stages->tess_level = (float)min_ii(ma->game.tessellation_level, 64);
		stages->tess_distance = (float)ma->game.tessellation_distance;
		copy_v2_v2(stages->tess_size, mtex->size);
		copy_v2_v2(stages->tess_ofs, mtex->ofs);
	}
}

static bool gpu_has_probe_volume(void)
{
	for (Object *ob = G.main ? G.main->object.first : NULL; ob; ob = ob->id.next) {
		if (ob->type == OB_EMPTY && BKE_bproperty_object_get(ob, "probe_volume")) {
			return true;
		}
	}
	return false;
}

/* A Light Probe Group of a Range 1.8 file: its baked grid lights the classic materials. */
static bool gpu_has_range_bake(void)
{
	for (Object *ob = G.main ? G.main->object.first : NULL; ob; ob = ob->id.next) {
		if (ob->type == OB_EMPTY && ob->id.properties &&
		    IDP_GetPropertyFromGroup(ob->id.properties, "_range_probe_bake"))
		{
			return true;
		}
	}
	return false;
}

static World *gpu_material_world(const GPUMaterial *mat)
{
	return mat->preview_world ? mat->preview_world : mat->scene->world;
}

static int gpu_material_construct_end(GPUMaterial *material, const char *passname)
{
	gpu_material_node_gbuffer0(material);
    /* Unsupported materials must overwrite the auxiliary buffers too, rather than leave data
     * from an opaque surface behind them. Never enable these outputs for viewport/world passes. */
    const int ssgi_slot = GPU_material_ssgi_slot(material->scene);
    if (ssgi_slot && material->ma) {
        for (int i = 0; i < 4; ++i) {
            if (!material->outlinks[ssgi_slot + i]) {
                GPU_link(material, "set_rgba_zero", &material->outlinks[ssgi_slot + i]);
            }
        }
    }
	bool used = false;
	for (unsigned short i = 0; i < 8; ++i) {
		if (material->outlinks[i]) {
			used = true;
			break;
		}
	}

	char *fragcode = (material->ma && material->ma->fragcode) ? txt_to_buf(material->ma->fragcode) : NULL;
	char *vertcode = (material->ma && material->ma->vertcode) ? txt_to_buf(material->ma->vertcode) : NULL;
	char *geomcode = (material->ma && material->ma->geomcode && material->type == GPU_MATERIAL_TYPE_MESH) ?
	                 txt_to_buf(material->ma->geomcode) : NULL;

	if (vertcode && !fragcode) {
		fragcode = MEM_mallocN(20, "text buffer");
		BLI_strncpy(fragcode, "void fragment() {}", 20);
	}

	GPUPassStages stages = {NULL};
	stages.vertex_offset = material->vertex_offset;
	stages.geomcode = geomcode;
	stages.shell_layers = material->shell_layers;
	stages.shell_length = material->shell_length;
	copy_v3_v3(stages.shell_dir, material->shell_dir);
	stages.shell_dir_strength = material->shell_dir_strength;
	stages.outline_width = material->outline_width;
	stages.strand_density = material->strand_density;
	stages.strand_length = material->strand_length;
	stages.strand_curvature = material->strand_curvature;
	stages.explode_factor = material->explode_factor;
	stages.scripts = &material->scripts;
	/* TAA motion: object materials of the game only (not the World, lamps or viewport passes). */
	stages.velocity_slot = (material->ma && material->type == GPU_MATERIAL_TYPE_MESH) ?
	                       GPU_material_velocity_slot(material->scene) : 0;
	stages.velocity_write = stages.velocity_slot &&
	                        ELEM(material->ma->game.alpha_blend, GEMAT_SOLID, GEMAT_CLIP, GEMAT_ALPHA_TO_COVERAGE);
	{
		const World *wo = material->scene ? gpu_material_world(material) : NULL;
		const short q = wo ? wo->sky_quality : WO_SKY_QUALITY_AUTO;
		stages.star_quality = wo ? wo->star_quality : WO_FX_QUALITY_HIGH;
		if (q == WO_SKY_QUALITY_VERY_LOW) {
			stages.sky_low = 2;
		}
#ifdef __EMSCRIPTEN__
		else if (q != WO_SKY_QUALITY_HIGH) {
			stages.sky_low = 1;
		}
#else
		else if (q == WO_SKY_QUALITY_LOW) {
			stages.sky_low = 1;
		}
#endif
	}

	/* PCSS in the Principled light loop: 4 inlined copies of its 64-tap search and filter made
	 * every Principled shader slow to compile on the Web (ANGLE unrolls the loops), so they are
	 * only compiled when a lamp actually uses it. */
	bool any_pcss = gpu_pcss_lamp_count > 0, any_csm = gpu_csm_lamp_count > 0;
	for (const Lamp *la = G.main ? G.main->lamp.first : NULL; la; la = la->id.next) {
		any_pcss |= la->shadow_filter == LA_SHADOW_FILTER_PCF_PENUMBRA;
		any_csm |= la->type == LA_SUN && la->shadow_cascade_count != 0;
	}
	stages.shadow_pcss = any_pcss && gpu_pcss_allowed(material->scene) && !material->use_simple_profile;
	/* Two more shadow samplers in the Principled loop, on fixed units (csmunit in
	 * GPU_material_bind_shadow_lamps). With 16 units (Web) those units overlap the material's own
	 * textures, so there the cascaded sun keeps no shadow in the Principled loop, as before. */
	stages.shadow_csm = any_csm && GPU_max_textures() >= 32 && !material->use_simple_profile;
	/* Probe Volume GI per pixel: a sampler3D on its own unit (GPU_PROBE_GRID_UNIT). It needs 32 units,
	 * or the Web (WebGL2); elsewhere the per object SH9 (unfprobegridsh). */
	stages.probe_volume = false;
	/* Quality preset Very Low (ae_probe_volume_quality -1) turns every grid off: no variant either. */
	IDProperty *pv_preset = (material->scene && material->scene->id.properties) ?
	        IDP_GetPropertyFromGroup(material->scene->id.properties, "ae_probe_volume_quality") : NULL;
	const bool pv_off = pv_preset && pv_preset->type == IDP_INT && IDP_Int(pv_preset) < 0;
#ifdef __EMSCRIPTEN__
	const bool pv_units = GPU_max_textures() >= 16;
#else
	const bool pv_units = GPU_max_textures() >= 32;
#endif
	if (!pv_off && !material->use_simple_profile && pv_units && material->scene) {
		stages.probe_volume = GPU_material_use_new_shading_nodes(material) ? gpu_has_probe_volume() :
		                                                                     gpu_has_range_bake();
	}

	/* With only 16 texture units (Web) the engine samplers leave few for the material, so the light loop
	 * declares the colored shadow maps and the IES atlas only when the file uses them. */
	stages.no_shadow_color = stages.no_lamp_ies = false;
	if (GPU_max_textures() < 32) {
		bool any_ies = gpu_ies_lamp_count > 0;
		for (const Lamp *la = G.main ? G.main->lamp.first : NULL; la; la = la->id.next) {
			any_ies |= gpu_lamp_has_ies_node(la);
		}
		stages.no_shadow_color = !(G.main && gpu_colored_shadows_used());
		/* The colored maps sit on units 4-7: with them declared, keep the IES sampler too, so the program
		 * does not link with material textures reaching those units (they would be overwritten). */
		stages.no_lamp_ies = stages.no_shadow_color && !any_ies;
	}

#ifdef __EMSCRIPTEN__
	/* Same limit as the glAlphaFunc of gpu_set_alpha_blend, which WebGL does not have. */
	stages.alpha_clip = material->ma && material->type == GPU_MATERIAL_TYPE_MESH &&
	                    ELEM(material->ma->game.alpha_blend, GEMAT_CLIP, GEMAT_ALPHA_TO_COVERAGE);
#endif

	/* Waves need the object matrix: instanced and skinned variants shade as water but stay flat. */
	stages.water = material->use_water && !material->use_instancing && !material->use_skinning;
	stages.water_simple = material->use_water && material->ma && gpu_water_simple(material->ma);

	if (used) {
		gpu_material_tessellation(material, &stages);
		material->pass = GPU_generate_pass(&material->nodes, material->outlinks,
			&material->attribs, &material->builtins, fragcode, vertcode, material->type,
			passname,
			material->is_opensubdiv,
			material->use_instancing,
			material->use_skinning,
			material->use_foliage,
			GPU_material_use_new_shading_nodes(material),
			&stages);
	}

	/* The user sources were only needed to generate the pass. On failure, trace the compiler log
	 * (GPU_shader_get_last_error) back to the GLSL Script node responsible, if any, while the
	 * scripts list (source id -> bNode->name) is still alive; the editor paints that node red
	 * (see node_draw.c / GPU_material_node_error). */
	if (used && !material->pass) {
		const char *log = GPU_shader_get_last_error();
		MEM_SAFE_FREE(material->error_log);
		material->error_log = log[0] ? BLI_strdup(log) : BLI_strdup("compile error");
		material->error_node_name[0] = '\0';
		gpu_shader_error_find_node(log, &material->scripts, material->error_node_name);
	}

	const bool has_user_vertcode = (vertcode != NULL);
	material->use_vertex_stage = (vertcode || geomcode || material->vertex_offset || material->use_water);
	MEM_SAFE_FREE(fragcode);
	MEM_SAFE_FREE(vertcode);
	MEM_SAFE_FREE(geomcode);
	for (GPUScriptCode *script = material->scripts.first; script; script = script->next) {
		MEM_freeN(script->code);
		MEM_freeN(script->wrapper);
	}
	BLI_freelistN(&material->scripts);
	material->vertex_offset = NULL;

	if (used) {
		if (!material->pass)
			return 0;

#ifdef __EMSCRIPTEN__
		/* Query the linked shader once: unused outputs may have been optimized out. */
		for (int i = 0; i < 8; ++i) {
			char name[32];
			BLI_snprintf(name, sizeof(name), "fragData%d", i);
			GLint location = emscripten_glGetFragDataLocation(
			        GPU_shader_program(GPU_pass_shader(material->pass)), name);
			if (location >= 0 && location < 8) {
				material->web_output_mask |= 1u << location;
			}
		}
#endif

#ifdef WITH_GL_PROFILE_CORE
		/* gpu_shader_vertex.glsl always reads view/object/projection/normal matrices as
		 * uniforms under USE_CORE_PROFILE (no more gl_ModelViewMatrix/gl_ProjectionMatrix/
		 * gl_NormalMatrix), regardless of whether any material node graph references those
		 * builtins -- so force them on unconditionally instead of relying on node-graph
		 * usage to set these bits. */
		material->builtins |= GPU_VIEW_MATRIX | GPU_OBJECT_MATRIX | GPU_PROJECTION_MATRIX | GPU_NORMAL_MATRIX;
#endif

		/* User vertex code is told it can use VIEW_MATRIX/MODEL_MATRIX (#defines in
		 * code_generate_vertex), but outside the core profile the uniforms are only uploaded
		 * when a node asks for them: force them so they are never left uninitialized. */
		if (has_user_vertcode || material->use_vertex_stage) {
			material->builtins |= GPU_VIEW_MATRIX | GPU_OBJECT_MATRIX;
		}
		/* The TAA motion reads unfobmat in the vertex stage. */
		if (stages.velocity_write) {
			material->builtins |= GPU_OBJECT_MATRIX;
		}

		gpu_material_set_attrib_id(material);

		GPUShader *shader = GPU_pass_shader(material->pass);

		material->tessviewinvloc = -1;
		material->tesscamloc = -1;
		material->tessdirloc = -1;
		if (material->type == GPU_MATERIAL_TYPE_MESH && GPU_tessellation_materials()) {
			material->tessviewinvloc = GPU_shader_get_uniform(shader, "unftessviewinv");
			material->tesscamloc = GPU_shader_get_uniform(shader, "unftesscam");
			material->tessdirloc = GPU_shader_get_attribute(shader, "atttessdir");
		}

		if (material->builtins & GPU_VIEW_MATRIX)
			material->viewmatloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_VIEW_MATRIX));
		if (material->builtins & GPU_PROJECTION_MATRIX)
			material->projmatloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_PROJECTION_MATRIX));
		if (material->builtins & GPU_NORMAL_MATRIX)
			material->normalmatloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_NORMAL_MATRIX));
		if (material->builtins & GPU_INVERSE_VIEW_MATRIX)
			material->invviewmatloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_INVERSE_VIEW_MATRIX));
		if (material->builtins & GPU_OBJECT_MATRIX)
			material->obmatloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_OBJECT_MATRIX));
		if (material->builtins & GPU_INVERSE_OBJECT_MATRIX)
			material->invobmatloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_INVERSE_OBJECT_MATRIX));
		if (material->builtins & GPU_LOC_TO_VIEW_MATRIX)
			material->localtoviewmatloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_LOC_TO_VIEW_MATRIX));
		if (material->builtins & GPU_INVERSE_LOC_TO_VIEW_MATRIX)
			material->invlocaltoviewmatloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_INVERSE_LOC_TO_VIEW_MATRIX));
		if (material->builtins & GPU_OBCOLOR)
			material->obcolloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_OBCOLOR));
		if (material->builtins & GPU_AUTO_BUMPSCALE)
			material->obautobumpscaleloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_AUTO_BUMPSCALE));
		if (material->builtins & GPU_CAMERA_TEXCO_FACTORS)
			material->cameratexcofacloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_CAMERA_TEXCO_FACTORS));
		if (material->builtins & GPU_TIME || has_user_vertcode || material->use_vertex_stage)
			material->timeloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_TIME));
		if (material->builtins & GPU_PARTICLE_SCALAR_PROPS)
			material->partscalarpropsloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_PARTICLE_SCALAR_PROPS));
		if (material->builtins & GPU_PARTICLE_LOCATION)
			material->partcoloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_PARTICLE_LOCATION));
		if (material->builtins & GPU_PARTICLE_VELOCITY)
			material->partvel = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_PARTICLE_VELOCITY));
		if (material->builtins & GPU_PARTICLE_ANG_VELOCITY)
			material->partangvel = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_PARTICLE_ANG_VELOCITY));
		if (material->use_instancing) {
			material->ininstposloc = GPU_shader_get_attribute(shader, GPU_builtin_name(GPU_INSTANCING_POSITION_ATTRIB));
			material->ininstmatloc = GPU_shader_get_attribute(shader, GPU_builtin_name(GPU_INSTANCING_MATRIX_ATTRIB));
			material->ininstcolloc = GPU_shader_get_attribute(shader, GPU_builtin_name(GPU_INSTANCING_COLOR_ATTRIB));
			material->ininstlayloc = GPU_shader_get_attribute(shader, GPU_builtin_name(GPU_INSTANCING_LAYER_ATTRIB));
			material->ininstinfoloc = GPU_shader_get_attribute(shader, GPU_builtin_name(GPU_INSTANCING_INFO_ATTRIB));
		}
		if (material->use_skinning) {
			material->boneindexloc = GPU_shader_get_attribute(shader, "boneIndices");
			material->boneweightloc = GPU_shader_get_attribute(shader, "boneWeights");
			material->bonematloc = GPU_shader_get_uniform(shader, "boneMatrices");
		}
		if (material->builtins & GPU_OBJECT_INFO) {
			material->objectinfoloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_OBJECT_INFO));
		}
		if (material->builtins & GPU_OBJECT_LAY) {
			material->objectlayloc = GPU_shader_get_uniform(shader, GPU_builtin_name(GPU_OBJECT_LAY));
		}

		material->impostorcellloc = GPU_shader_get_uniform(shader, "unfimpostorcell");

		if (material->use_water) {
			material->waterwavesloc = GPU_shader_get_uniform(shader, "unfwaterwaves");
			material->waterdirloc = GPU_shader_get_uniform(shader, "unfwaterdir");
		}

		if (material->use_foliage) {
			material->infoliageparamsloc = GPU_shader_get_uniform(shader, "unfoliageparams");
			material->infoliagecameraloc = material->use_instancing ?
			        GPU_shader_get_uniform(shader, "unfoliagecamera") : -1;
		}

		for (int i = 0; i < GPU_MATERIAL_NUM_SHADOW_LAMPS; i++) {
			char name[32];
			BLI_snprintf(name, sizeof(name), "unfshadowmap[%d]", i);
			material->shadowmaploc[i] = GPU_shader_get_uniform(shader, name);
			BLI_snprintf(name, sizeof(name), "unfshadowpersmat[%d]", i);
			material->shadowpersmatloc[i] = GPU_shader_get_uniform(shader, name);
			BLI_snprintf(name, sizeof(name), "unfshadowbias[%d]", i);
			material->shadowbiasloc[i] = GPU_shader_get_uniform(shader, name);
			BLI_snprintf(name, sizeof(name), "unfshadowenabled[%d]", i);
			material->shadowenabledloc[i] = GPU_shader_get_uniform(shader, name);
			BLI_snprintf(name, sizeof(name), "unfshadowcolor[%d]", i);
			material->shadowcolorloc[i] = GPU_shader_get_uniform(shader, name);
			BLI_snprintf(name, sizeof(name), "unfshadowcolored[%d]", i);
			material->shadowcoloredloc[i] = GPU_shader_get_uniform(shader, name);
			BLI_snprintf(name, sizeof(name), "unfshadowpoint[%d]", i);
			material->shadowpointloc[i] = GPU_shader_get_uniform(shader, name);
			BLI_snprintf(name, sizeof(name), "unfshadowfilter[%d]", i);
			material->shadowfilterloc[i] = GPU_shader_get_uniform(shader, name);
		}

		material->csmmaploc[0] = GPU_shader_get_uniform(shader, "unfcsmmap0");
		material->csmmaploc[1] = GPU_shader_get_uniform(shader, "unfcsmmap1");
		material->csmpersmatloc = GPU_shader_get_uniform(shader, "unfcsmpersmat");
		material->csmbiasloc = GPU_shader_get_uniform(shader, "unfcsmbias");
		material->csmimatloc = GPU_shader_get_uniform(shader, "unfcsmimat");
		material->csmsplitloc = GPU_shader_get_uniform(shader, "unfcsmsplit");
		material->csmfilterloc = GPU_shader_get_uniform(shader, "unfcsmfilter");

		material->probecubeloc = GPU_shader_get_uniform(shader, "unfprobecube");
		material->probeinfoloc = GPU_shader_get_uniform(shader, "unfprobeinfo");
		material->probeposloc = GPU_shader_get_uniform(shader, "unfprobepos");
		material->probecube2loc = GPU_shader_get_uniform(shader, "unfprobecube2");
		material->probeinfo2loc = GPU_shader_get_uniform(shader, "unfprobeinfo2");
		material->probepos2loc = GPU_shader_get_uniform(shader, "unfprobepos2");
		material->probeboxloc = GPU_shader_get_uniform(shader, "unfprobebox");
		material->probebox2loc = GPU_shader_get_uniform(shader, "unfprobebox2");
		material->probeshloc = GPU_shader_get_uniform(shader, "unfprobesh");
		material->probesh2loc = GPU_shader_get_uniform(shader, "unfprobesh2");
		material->probegridshloc = GPU_shader_get_uniform(shader, "unfprobegridsh");
		material->probegridloc = GPU_shader_get_uniform(shader, "unfprobegrid");
		material->probegridtexloc = GPU_shader_get_uniform(shader, "unfprobegridtex");
		material->probegridminloc = GPU_shader_get_uniform(shader, "unfprobegridmin");
		material->probegridmaxloc = GPU_shader_get_uniform(shader, "unfprobegridmax");
		material->probegriddimsloc = GPU_shader_get_uniform(shader, "unfprobegriddims");
		material->planarteximgloc = GPU_shader_get_uniform(shader, "unfplanartex");
		material->planarviewprojloc = GPU_shader_get_uniform(shader, "unfplanarviewproj");
		material->planarenabledloc = GPU_shader_get_uniform(shader, "unfplanarenabled");
		material->planarviewloc = GPU_shader_get_uniform(shader, "unfplanarview");
		material->damagehitsloc = GPU_shader_get_uniform(shader, "unfdamagehits");
		material->damagestrengthloc = GPU_shader_get_uniform(shader, "unfdamagestrength");
		material->damagecountloc = GPU_shader_get_uniform(shader, "unfdamagecount");
		material->prevobmatloc = GPU_shader_get_uniform(shader, "unfprevobmat");
		material->prevbonematloc = GPU_shader_get_uniform(shader, "prevBoneMatrices");

		material->iesinfoloc = GPU_shader_get_uniform(shader, "unfiesinfo");
		material->iesaxesloc = GPU_shader_get_uniform(shader, "unfiesaxes");
		material->iesatlasloc = GPU_shader_get_uniform(shader, "unfiesatlas");

		for (int i = 0; i < GPU_MATERIAL_NUM_SCENE_LIGHTS; i++) {
			char name[64];
#define SCENE_LIGHT_LOC(field, glslname) \
			BLI_snprintf(name, sizeof(name), "unflightsource[%d]." glslname, i); \
			material->scenelightloc[i].field = GPU_shader_get_uniform(shader, name)
			SCENE_LIGHT_LOC(position, "position");
			SCENE_LIGHT_LOC(diffuse, "diffuse");
			SCENE_LIGHT_LOC(specular, "specular");
			SCENE_LIGHT_LOC(halfvector, "halfVector");
			SCENE_LIGHT_LOC(spotdirection, "spotDirection");
			SCENE_LIGHT_LOC(spotexponent, "spotExponent");
			SCENE_LIGHT_LOC(spotcutoff, "spotCutoff");
			SCENE_LIGHT_LOC(spotcoscutoff, "spotCosCutoff");
			SCENE_LIGHT_LOC(constantatt, "constantAttenuation");
			SCENE_LIGHT_LOC(linearatt, "linearAttenuation");
			SCENE_LIGHT_LOC(quadraticatt, "quadraticAttenuation");
#undef SCENE_LIGHT_LOC
			/* Any field may be optimized out (e.g. Glossy never uses the diffuse color). */
			const int *locs = (const int *)&material->scenelightloc[i];
			for (int j = 0; j < sizeof(material->scenelightloc[i]) / sizeof(int); j++) {
				if (locs[j] != -1) {
					material->use_scene_lights = true;
				}
			}
		}

		return 1;
	}
	else {
		GPU_pass_free_nodes(&material->nodes);
	}

	return 0;
}

static void gpu_material_free_one(GPUMaterial *material)
{
	{
		if (material->pass)
			GPU_pass_free(material->pass);

		for (LinkData *nlink = material->lamps.first; nlink; nlink = nlink->next) {
			GPULamp *lamp = nlink->data;

			if (material->ma) {
				Material *ma = material->ma;

				LinkData *next = NULL;
				for (LinkData *mlink = lamp->materials.first; mlink; mlink = next) {
					next = mlink->next;
					if (mlink->data == ma)
						BLI_freelinkN(&lamp->materials, mlink);
				}
			}
		}

		BLI_freelistN(&material->lamps);

		BLI_freelistN(&material->script_uniforms);
		MEM_SAFE_FREE(material->error_log);
		MEM_freeN(material);
	}
}

void GPU_material_free(ListBase *gpumaterial)
{
	for (LinkData *link = gpumaterial->first; link; link = link->next) {
		gpu_material_free_one(link->data);
	}

	BLI_freelistN(gpumaterial);
}

/* Frees only the GPU materials built for this scene. The game reloads a material per scene: freeing the
 * whole list left the other running scenes using the same Material with freed GPU materials (menu icon
 * drawing white now and then, crash in GPU_pass_bind). */
void GPU_material_free_scene(ListBase *gpumaterial, Scene *scene)
{
	LinkData *next;
	for (LinkData *link = gpumaterial->first; link; link = next) {
		next = link->next;
		GPUMaterial *material = link->data;
		if (material->scene == scene) {
			gpu_material_free_one(material);
			BLI_freelinkN(gpumaterial, link);
		}
	}
}

bool GPU_lamp_visible(GPULamp *lamp, SceneRenderLayer *srl, Material *ma)
{
	if (lamp->hide)
		return false;
	else if (srl && srl->light_override)
		return BKE_group_object_exists(srl->light_override, lamp->ob);
	else if (ma && ma->group)
		return BKE_group_object_exists(ma->group, lamp->ob);
	else
		return true;
}

bool GPU_material_use_instancing(GPUMaterial *material)
{
	return material->use_instancing;
}

void GPU_material_bind_instancing_attrib(GPUMaterial *material, void *matrixoffset, void *positionoffset, void *coloroffset, void *layeroffset, void *infooffset)
{
	// Matrix
	if (material->ininstmatloc != -1) {
		glEnableVertexAttribArray(material->ininstmatloc);
		glEnableVertexAttribArray(material->ininstmatloc + 1);
		glEnableVertexAttribArray(material->ininstmatloc + 2);

		const unsigned short stride = sizeof(float) * 9;
		glVertexAttribPointer(material->ininstmatloc, 3, GL_FLOAT, GL_FALSE, stride, matrixoffset);
		glVertexAttribPointer(material->ininstmatloc + 1, 3, GL_FLOAT, GL_FALSE, stride, ((char *)matrixoffset) + 3 * sizeof(float));
		glVertexAttribPointer(material->ininstmatloc + 2, 3, GL_FLOAT, GL_FALSE, stride, ((char *)matrixoffset) + 6 * sizeof(float));

		glVertexAttribDivisorARB(material->ininstmatloc, 1);
		glVertexAttribDivisorARB(material->ininstmatloc + 1, 1);
		glVertexAttribDivisorARB(material->ininstmatloc + 2, 1);
	}

	// Position
	if (material->ininstposloc != -1) {
		glEnableVertexAttribArray(material->ininstposloc);
		glVertexAttribPointer(material->ininstposloc, 3, GL_FLOAT, GL_FALSE, 0, positionoffset);
		glVertexAttribDivisorARB(material->ininstposloc, 1);
	}

	// Color
	/* The instancing buffer only holds the color/layer/info blocks the material's builtins ask for
	 * (BL_BlenderShader::GetInstancingAttribs), but the shader can keep these attributes active anyway
	 * (the vertex stage always writes their varyings). Pointing them at a missing block made the GPU
	 * fetch out of the buffer on every vertex (~45x slower draws on AMD, driver timeouts): use a
	 * constant value instead. */
	if (material->ininstcolloc != -1 && !(material->builtins & GPU_INSTANCING_COLOR)) {
		glDisableVertexAttribArray(material->ininstcolloc);
		glVertexAttribDivisorARB(material->ininstcolloc, 0);
		glVertexAttrib4f(material->ininstcolloc, 1.0f, 1.0f, 1.0f, 1.0f);
	}
	else if (material->ininstcolloc != -1) {
		glEnableVertexAttribArray(material->ininstcolloc);
		glVertexAttribPointer(material->ininstcolloc, 4, GL_FLOAT, GL_FALSE, 0, coloroffset);
		glVertexAttribDivisorARB(material->ininstcolloc, 1);
	}

	// Layer
	if (material->ininstlayloc != -1 && !(material->builtins & GPU_INSTANCING_LAYER)) {
		glDisableVertexAttribArray(material->ininstlayloc);
		glVertexAttribDivisorARB(material->ininstlayloc, 0);
		glVertexAttribI4i(material->ininstlayloc, 0, 0, 0, 0);
	}
	else if (material->ininstlayloc != -1) {
		glEnableVertexAttribArray(material->ininstlayloc);
		glVertexAttribIPointer(material->ininstlayloc, 1, GL_INT, 0, layeroffset);
		glVertexAttribDivisorARB(material->ininstlayloc, 1);
	}

	// Info
	if (material->ininstinfoloc != -1 && !(material->builtins & GPU_INSTANCING_INFO)) {
		glDisableVertexAttribArray(material->ininstinfoloc);
		glVertexAttribDivisorARB(material->ininstinfoloc, 0);
		glVertexAttrib3f(material->ininstinfoloc, 0.0f, 0.0f, 0.0f);
	}
	else if (material->ininstinfoloc != -1) {
		glEnableVertexAttribArray(material->ininstinfoloc);
		glVertexAttribPointer(material->ininstinfoloc, 3, GL_FLOAT, GL_FALSE, 0, infooffset);
		glVertexAttribDivisorARB(material->ininstinfoloc, 1);
	}
}

bool GPU_material_use_skinning(GPUMaterial *material)
{
	return material->use_skinning;
}

void GPU_material_get_skinning_attrib_locations(GPUMaterial *material, int *boneindexloc, int *boneweightloc)
{
	*boneindexloc = material->boneindexloc;
	*boneweightloc = material->boneweightloc;
}

void GPU_material_bind_bone_matrices(GPUMaterial *material, const float *matrices, int count)
{
	if (material->bonematloc != -1) {
		GPUShader *shader = GPU_pass_shader(material->pass);
		GPU_shader_uniform_vector(shader, material->bonematloc, 16, count, matrices);
	}
}


/* Editor shaders: every value a material slider can reach stays a uniform and every branch that
 * would skip code for a default value stays in, so dragging never recompiles (see
 * GPU_material_lamp_values_live). The game folds them as before. */
static bool gpu_constant_material(const Material *ma)
{
	return !GPU_material_lamp_values_live() && (ma->constflag & MA_CONSTANT_MATERIAL);
}

static bool gpu_constant_world(const Material *ma)
{
	return !GPU_material_lamp_values_live() && (ma->constflag & MA_CONSTANT_WORLD);
}

static bool gpu_constant_texture(const Material *ma)
{
	return !GPU_material_lamp_values_live() && (ma->constflag & MA_CONSTANT_TEXTURE);
}

static bool gpu_constant_texture_uv(const Material *ma)
{
	return !GPU_material_lamp_values_live() && (ma->constflag & MA_CONSTANT_TEXTURE_UV);
}

static GPUNodeLink *gpu_material_uniform(float *value)
{
	return GPU_material_lamp_values_live() ? GPU_dynamic_uniform(value, GPU_DYNAMIC_NONE, NULL) : GPU_uniform(value);
}

void GPU_material_update_lamps(GPUMaterial *material, float viewmat[4][4], float viewinv[4][4])
{
	for (LinkData *nlink = material->lamps.first; nlink; nlink = nlink->next) {
		GPULamp *lamp = nlink->data;

		lamp->dynenergy = lamp->energy;
		copy_v3_v3(lamp->dyncol, lamp->col);

		/* GP6: the matrix blocks below only depend on viewmat/viewinv and this lamp's
		 * vec/co/obmat. GPU_material_update_lamps() is called once per *material* per bind,
		 * so the same lamp gets recomputed many times per frame for the same viewmat (shared
		 * by every material drawn under one camera). Cache the key and, on a hit, only
		 * recompute the DYN_LAMP_* bits this call needs that weren't already computed for it
		 * -- different materials can request different subsets of the same lamp. */
		const int needed = material->dynproperty &
		                   (DYN_LAMP_VEC | DYN_LAMP_CO | DYN_LAMP_IMAT | DYN_LAMP_PERSMAT | DYN_LAMP_AREAMAT);
		bool key_match = lamp->dynupdate_valid &&
		    memcmp(lamp->dynupdate_viewmat, viewmat, sizeof(lamp->dynupdate_viewmat)) == 0 &&
		    memcmp(lamp->dynupdate_viewinv, viewinv, sizeof(lamp->dynupdate_viewinv)) == 0 &&
		    memcmp(lamp->dynupdate_vec, lamp->vec, sizeof(lamp->dynupdate_vec)) == 0 &&
		    memcmp(lamp->dynupdate_co, lamp->co, sizeof(lamp->dynupdate_co)) == 0 &&
		    memcmp(lamp->dynupdate_obmat, lamp->obmat, sizeof(lamp->dynupdate_obmat)) == 0;

		if (!key_match) {
			copy_m4_m4(lamp->dynupdate_viewmat, viewmat);
			copy_m4_m4(lamp->dynupdate_viewinv, viewinv);
			copy_v3_v3(lamp->dynupdate_vec, lamp->vec);
			copy_v3_v3(lamp->dynupdate_co, lamp->co);
			copy_m4_m4(lamp->dynupdate_obmat, lamp->obmat);
			lamp->dynupdate_valid = true;
			lamp->dynupdate_computed = 0;
		}

		const int missing = needed & ~lamp->dynupdate_computed;
		if (missing == 0) {
			continue;
		}
		lamp->dynupdate_computed |= needed;

		if (missing & DYN_LAMP_VEC) {
			copy_v3_v3(lamp->dynvec, lamp->vec);
			normalize_v3(lamp->dynvec);
			negate_v3(lamp->dynvec);
			mul_mat3_m4_v3(viewmat, lamp->dynvec);
		}

		if (missing & DYN_LAMP_CO) {
			copy_v3_v3(lamp->dynco, lamp->co);
			mul_m4_v3(viewmat, lamp->dynco);
		}

		if (missing & DYN_LAMP_IMAT) {
			mul_m4_m4m4(lamp->dynimat, lamp->imat, viewinv);
		}

		if (missing & DYN_LAMP_PERSMAT) {
			/* The lamp matrices are already updated if we're using shadow buffers */
			if (!GPU_lamp_has_shadow_buffer(lamp)) {
				GPU_lamp_update_buffer_mats(lamp);
			}
			if (GPU_lamp_has_point_shadow(lamp)) {
				/* View space to light space: the shader picks the cube face itself. */
				mul_m4_m4m4(lamp->dynpersmat, lamp->viewmat, viewinv);
			}
			else {
				mul_m4_m4m4(lamp->dynpersmat, lamp->persmat, viewinv);
			}
		}
		if (missing & DYN_LAMP_AREAMAT) {
			float areamat[4][4];
			mul_m4_m4m4(areamat, viewmat, lamp->obmat);
			copy_v3_v3(lamp->dynarearight, areamat[0]);
			copy_v3_v3(lamp->dynareaup, areamat[1]);
		}
	}

}

/* Keep in sync with FOLIAGE_PERIOD in gpu_shader_vertex.glsl. */
#define FOLIAGE_TIME_PERIOD 256.0

/* Distance optimization needs a reference (active camera) and a usable radius; a zero
 * distance from files saved before the option existed means "not configured". */
static bool foliage_optimization_active(const GPUMaterial *material)
{
	const Material *ma = material->ma;
	return ma->foliage_optimization && material->foliagecamera_set && ma->foliage_distance > 0.0f;
}

static float gpu_tess_camera[3];
static bool gpu_env_cheap;
static bool gpu_sky_env;

void GPU_set_sky_env(bool env)
{
	gpu_sky_env = env;
}
/* env_sky / env_sky_atmospheric: 1 when env_probe_mirror follows in the graph (a bound probe cube then
 * replaces the sky, so the shader skips the sky samples); 0 for the older graph that has no probe. */
static float sky_probe_yes = 1.0f, sky_probe_no = 0.0f;
/* env_sky_atmospheric: 1 when its refraction sample is used (env_apply mixes it by the opacity); 0 skips
 * that raymarch. */
static float sky_transmit_yes = 1.0f, sky_transmit_no = 0.0f;
/* The probe cube bound by the viewport holds linear light (no display-color conversion in the shader). */
static bool gpu_probe_cube_linear;

void GPU_material_probe_cube_linear(bool linear)
{
	gpu_probe_cube_linear = linear;
}

void GPU_set_env_cheap(bool cheap)
{
	gpu_env_cheap = cheap;
}

bool GPU_env_cheap(void)
{
	return gpu_env_cheap;
}

void GPU_material_bind(
        GPUMaterial *material, int viewlay, double time, int mipmap,
        float viewmat[4][4], float viewinv[4][4], float camerafactors[4], bool scenelock,
        float projmat[4][4])
{
	if (material->pass) {
		GPUShader *shader = GPU_pass_shader(material->pass);
		GPU_crash_material = material->ma ? material->ma->id.name + 2 : "(world/default)";

		SceneRenderLayer *srl = scenelock ? BLI_findlink(&material->scene->r.layers, material->scene->r.actlay) : NULL;

		if (srl)
			viewlay &= srl->lay;

		/* handle layer lamps */
		if (material->type == GPU_MATERIAL_TYPE_MESH) {
			for (LinkData *nlink = material->lamps.first; nlink; nlink = nlink->next) {
				GPULamp *lamp = nlink->data;
				/* If the lamp is hidden, disable all layers or if the lamp is not
				 * in the same layer than the view, disable the lamp. */
				if (!(lamp->lay & viewlay) || !GPU_lamp_visible(lamp, srl, material->ma)) {
					lamp->dynlayer = 0;
				}
				// If the lamp isn't selecting a layer, enable all layers.
				else if (!(lamp->mode & LA_LAYER)) {
					lamp->dynlayer = (1 << 20) - 1;
				}
				// Let the layer as it to check with object layer.
				else {
					lamp->dynlayer = lamp->lay;
				}
			}
		}

		if (material->ma) {
			material->har = material->ma->har;
		}

		/* note material must be bound before setting uniforms */
		GPU_pass_bind(material->pass, time, mipmap);
		material->probe_absent_valid[0] = false;
		material->probe_absent_valid[1] = false;
		material->probegrid_absent_valid = false;
		material->probegridatlas_absent_valid = false;
		if (material->probegridtexloc != -1) {
			/* The sampler3D always gets its own unit, also where nothing binds an atlas (viewport). */
			GPUShader *gridshader = GPU_pass_shader(material->pass);
			GPUTexture *none = GPU_texture_invalid_3D();
			if (none) {
				GPU_texture_bind(none, GPU_PROBE_GRID_UNIT);
				GPU_shader_uniform_texture(gridshader, material->probegridtexloc, none);
			}
			const float off[4] = {0.0f, 0.0f, 0.0f, 0.0f};
			GPU_shader_uniform_vector(gridshader, material->probegridmaxloc, 4, 1, off);
			material->probegridatlas_absent_valid = true;
		}
		material->objectlay_valid = false;
		material->invcache_valid = false;

		if (material->envcheaploc != -1) {
			const float cheap = gpu_env_cheap ? 1.0f : 0.0f;
			GPU_shader_uniform_vector(shader, material->envcheaploc, 1, 1, &cheap);
		}
		if (material->skyenvloc != -1) {
			const float env = gpu_sky_env ? 1.0f : 0.0f;
			GPU_shader_uniform_vector(shader, material->skyenvloc, 1, 1, &env);
		}

		if (material->baryuniformloc != -1) {
			float use = (gpu_viewport_barycentric && material->attribs.barycentric) ? 1.0f : 0.0f;
			GPU_shader_uniform_vector(shader, material->baryuniformloc, 1, 1, &use);
		}

#ifdef __EMSCRIPTEN__
		/* WebGL rejects active color attachments without matching fragment outputs.
		 * Preserve slot indices (including holes) and restore the pass's routing
		 * on unbind, so a world/material cannot disable another material's MRT. */
		GLenum buffers[8];
		GLint count;
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &material->web_draw_framebuffer);
		glGetIntegerv(GL_MAX_DRAW_BUFFERS, &count);
		material->web_draw_buffer_count = material->web_draw_framebuffer ? MIN2(count, 8) : 1;
		for (int i = 0; i < material->web_draw_buffer_count; ++i) {
			GLint buffer;
			glGetIntegerv(GL_DRAW_BUFFER0 + i, &buffer);
			material->web_draw_buffers[i] = buffer;
			buffers[i] = (material->web_output_mask & (1u << i)) ? buffer : GL_NONE;
		}
		emscripten_glDrawBuffers(material->web_draw_buffer_count, buffers);
#endif

		/* The tessellation level follows the main camera in every pass (shadow maps included), so the
		 * shadow and the surface it falls on have the same shape. */
		if (material->tessviewinvloc > -1) {
			GPU_shader_uniform_vector(shader, material->tessviewinvloc, 16, 1, (float *)viewinv);
			GPU_shader_uniform_vector(shader, material->tesscamloc, 3, 1, gpu_tess_camera);
		}

		/* handle per material built-ins */
		if (material->builtins & GPU_VIEW_MATRIX) {
			GPU_shader_uniform_vector(shader, material->viewmatloc, 16, 1, (float *)viewmat);
		}
		if (material->builtins & GPU_INVERSE_VIEW_MATRIX) {
			GPU_shader_uniform_vector(shader, material->invviewmatloc, 16, 1, (float *)viewinv);
		}
		if ((material->builtins & GPU_PROJECTION_MATRIX) && projmat) {
			GPU_shader_uniform_vector(shader, material->projmatloc, 16, 1, (float *)projmat);
		}
#ifdef WITH_GL_PROFILE_CORE
		/* GPU_material_bind_uniforms() is the one that normally uploads unfobmat/unfnormalmat
		 * (called per mesh-object from BL_BlenderShader.cpp) -- but it's never called for
		 * GPU_MATERIAL_TYPE_WORLD (KX_WorldInfo::RenderBackground only calls this function).
		 * gpu_shader_material.glsl's core-profile gl_ModelViewMatrix alias
		 * (unfviewmat * unfobmat) then multiplies by whatever GL's zero-initialized uniform
		 * default leaves in unfobmat, collapsing world-space shading (env_apply/sky lookups)
		 * to black. World has no real object matrix, so upload identity here to match what
		 * the legacy fixed-function GL_MODELVIEW matrix effectively was for this draw call
		 * (just the view matrix, no object transform multiplied in). */
		if (material->type == GPU_MATERIAL_TYPE_WORLD) {
			if (material->builtins & GPU_OBJECT_MATRIX) {
				float identity[4][4];
				unit_m4(identity);
				GPU_shader_uniform_vector(shader, material->obmatloc, 16, 1, (float *)identity);
			}
			if (material->builtins & GPU_NORMAL_MATRIX) {
				float normalmat[3][3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
				GPU_shader_uniform_vector(shader, material->normalmatloc, 9, 1, (float *)normalmat);
			}
		}
#endif
		if (material->builtins & GPU_CAMERA_TEXCO_FACTORS) {
			if (camerafactors) {
				GPU_shader_uniform_vector(shader, material->cameratexcofacloc, 4, 1, (float *)camerafactors);
			}
			else {
				/* use default, no scaling no offset */
				float borders[4] = {1.0f, 1.0f, 0.0f, 0.0f};
				GPU_shader_uniform_vector(shader, material->cameratexcofacloc, 4, 1, (float *)borders);
			}
		}
		if ((material->builtins & GPU_TIME) || (material->ma && material->ma->vertcode) || material->use_vertex_stage) {
			float ftime = (float)time;
			GPU_shader_uniform_vector(shader, material->timeloc, 1, 1, &ftime);
		}
		if (material->use_water && material->ma) {
			Material *ma = material->ma;
			GPU_shader_uniform_vector(shader, material->waterwavesloc, 4, 1, &ma->game.water_wave_speed);
			GPU_shader_uniform_vector(shader, material->waterdirloc, 2, 1, ma->game.water_wave_direction);
			/* No reflector until the object's own is bound (never in the viewport). */
			GPU_material_bind_planar(material, NULL, NULL);
		}
		if (material->use_foliage && material->ma) {
			Material *ma = material->ma;
			/* Wrapped so the shader hash keeps its precision in long sessions; the noise
			 * lattice repeats with the same period, so the wrap is seamless. */
			material->foliagetime = (float)fmod(time * ma->foliage_turbulence, FOLIAGE_TIME_PERIOD);

			/* Instanced draws never reach GPU_material_bind_uniforms(): upload the full
			 * strength here and let the shader apply the wind distance per instance. */
			if (material->use_instancing) {
				float params[3] = {ma->foliage_strength, material->foliagetime, ma->foliage_grass};
				float camera[4] = {0.0f, 0.0f, 0.0f, 0.0f};
				if (foliage_optimization_active(material)) {
					copy_v3_v3(camera, material->foliagecamera);
					camera[3] = ma->foliage_distance;
				}
				GPU_shader_uniform_vector(shader, material->infoliageparamsloc, 3, 1, params);
				GPU_shader_uniform_vector(shader, material->infoliagecameraloc, 4, 1, camera);
			}
		}

		GPU_pass_update_uniforms(material->pass);

		material->bound = 1;
	}
}

GPUBuiltin GPU_get_material_builtins(GPUMaterial *material)
{
	return material->builtins;
}

/* Atlas cell of the LOD impostor being drawn (3D View preview): xy = UV offset, zw = UV scale. */
static float g_impostor_cell[4];
static bool g_impostor_cell_on = false;

void GPU_material_set_impostor_cell(const float cell[4])
{
	g_impostor_cell_on = (cell != NULL);
	if (cell) {
		copy_v4_v4(g_impostor_cell, cell);
	}
}

void GPU_material_bind_uniforms(
        GPUMaterial *material, float obmat[4][4], float viewmat[4][4], const float obcol[4], int oblay,
        float autobumpscale, GPUParticleInfo *pi, float object_info[3])
{
	if (material->pass) {
		GPUShader *shader = GPU_pass_shader(material->pass);
		float invmat[4][4], col[4];
		float localtoviewmat[4][4];
		float invlocaltoviewmat[4][4];

		/* zero z = off; the uniform keeps its value in the program, so reset it once after use */
		if (material->impostorcellloc != -1 && (g_impostor_cell_on || material->impostorcell_on)) {
			static const float off[4] = {0.0f, 0.0f, 0.0f, 0.0f};
			GPU_shader_uniform_vector(shader, material->impostorcellloc, 4, 1, g_impostor_cell_on ? g_impostor_cell : off);
			material->impostorcell_on = g_impostor_cell_on;
		}

		if (material->use_foliage && material->ma) {
			Material *ma = material->ma;
			float strength = ma->foliage_strength;
			if (foliage_optimization_active(material)) {
				const float dx = obmat[3][0] - material->foliagecamera[0];
				const float dy = obmat[3][1] - material->foliagecamera[1];
				const float dz = obmat[3][2] - material->foliagecamera[2];
				if ((dx * dx + dy * dy + dz * dz) > (ma->foliage_distance * ma->foliage_distance)) {
					strength = 0.0f;
				}
			}
			float params[3] = {strength, material->foliagetime, ma->foliage_grass};
			GPU_shader_uniform_vector(shader, material->infoliageparamsloc, 3, 1, params);
		}

		/* All view-dependent builtins share this product within the current draw.
		 * Do not cache across calls: objects, cameras and halo matrices can differ -- except
		 * RA2: the same object/obmat is drawn more than once within one material activation in
		 * several passes (z-prepass, shadow, main, halo), with the same viewmat too. In that case
		 * localtoviewmat and the inverses derived from it below are byte-identical; skip them on
		 * a hit of invcache_* (reset per bind in GPU_material_bind, so this never spans frames). */
		bool inv_cache_hit = false;
		if (viewmat && (material->builtins &
		               (GPU_LOC_TO_VIEW_MATRIX | GPU_NORMAL_MATRIX | GPU_INVERSE_LOC_TO_VIEW_MATRIX))) {
			inv_cache_hit = material->invcache_valid &&
			    memcmp(material->invcache_obmat, obmat, sizeof(material->invcache_obmat)) == 0 &&
			    memcmp(material->invcache_viewmat, viewmat, sizeof(material->invcache_viewmat)) == 0;

			if (inv_cache_hit) {
				copy_m4_m4(localtoviewmat, material->invcache_localtoviewmat);
			}
			else {
				GPU_render_profile_count(GPU_RENDER_MUL);
				mul_m4_m4m4(localtoviewmat, viewmat, obmat);
				copy_m4_m4(material->invcache_obmat, obmat);
				copy_m4_m4(material->invcache_viewmat, viewmat);
				copy_m4_m4(material->invcache_localtoviewmat, localtoviewmat);
				material->invcache_valid = true;
			}
		}

		/* handle per object builtins */
		if (material->builtins & GPU_OBJECT_MATRIX) {
			GPU_shader_uniform_vector(shader, material->obmatloc, 16, 1, (float *)obmat);
		}
		if (material->builtins & GPU_INVERSE_OBJECT_MATRIX) {
			GPU_render_profile_count(GPU_RENDER_INVERSE);
			invert_m4_m4(invmat, obmat);
			GPU_shader_uniform_vector(shader, material->invobmatloc, 16, 1, (float *)invmat);
		}
		if (material->builtins & GPU_LOC_TO_VIEW_MATRIX) {
			if (viewmat) {
				GPU_shader_uniform_vector(shader, material->localtoviewmatloc, 16, 1, (float *)localtoviewmat);
			}
		}
		if (material->builtins & GPU_NORMAL_MATRIX) {
			if (viewmat) {
				float normalmat[3][3];
				if (inv_cache_hit) {
					copy_m3_m3(normalmat, material->invcache_normalmat);
				}
				else {
					float mat3[3][3];
					copy_m3_m4(mat3, localtoviewmat);
					GPU_render_profile_count(GPU_RENDER_INVERSE);
					invert_m3_m3(normalmat, mat3);
					transpose_m3(normalmat);
					copy_m3_m3(material->invcache_normalmat, normalmat);
				}
				GPU_shader_uniform_vector(shader, material->normalmatloc, 9, 1, (float *)normalmat);
			}
		}
		if (material->builtins & GPU_INVERSE_LOC_TO_VIEW_MATRIX) {
			if (viewmat) {
				if (inv_cache_hit) {
					copy_m4_m4(invlocaltoviewmat, material->invcache_invlocaltoviewmat);
				}
				else {
					GPU_render_profile_count(GPU_RENDER_INVERSE);
					invert_m4_m4(invlocaltoviewmat, localtoviewmat);
					copy_m4_m4(material->invcache_invlocaltoviewmat, invlocaltoviewmat);
				}
				GPU_shader_uniform_vector(shader, material->invlocaltoviewmatloc, 16, 1, (float *)invlocaltoviewmat);
			}
		}
		if (material->builtins & GPU_OBCOLOR) {
			copy_v4_v4(col, obcol);
			CLAMP(col[3], 0.0f, 1.0f);
			GPU_shader_uniform_vector(shader, material->obcolloc, 4, 1, col);
		}
		if (material->builtins & GPU_AUTO_BUMPSCALE) {
			GPU_shader_uniform_vector(shader, material->obautobumpscaleloc, 1, 1, &autobumpscale);
		}
		/* The game engine has no particle duplis and passes no info: bind zeros. */
		static GPUParticleInfo no_particle_info = {{0.0f}};
		if (pi == NULL) {
			pi = &no_particle_info;
		}
		if (material->builtins & GPU_PARTICLE_SCALAR_PROPS) {
			GPU_shader_uniform_vector(shader, material->partscalarpropsloc, 4, 1, pi->scalprops);
		}
		if (material->builtins & GPU_PARTICLE_LOCATION) {
			GPU_shader_uniform_vector(shader, material->partcoloc, 4, 1, pi->location);
		}
		if (material->builtins & GPU_PARTICLE_VELOCITY) {
			GPU_shader_uniform_vector(shader, material->partvel, 3, 1, pi->velocity);
		}
		if (material->builtins & GPU_PARTICLE_ANG_VELOCITY) {
			GPU_shader_uniform_vector(shader, material->partangvel, 3, 1, pi->angular_velocity);
		}
		if (material->builtins & GPU_OBJECT_INFO) {
			GPU_shader_uniform_vector(shader, material->objectinfoloc, 3, 1, object_info);
		}
		if (material->builtins & GPU_OBJECT_LAY) {
			if (!material->objectlay_valid || material->objectlay_value != oblay) {
				GPU_shader_uniform_vector_int(shader, material->objectlayloc, 1, 1, &oblay);
				material->objectlay_value = oblay;
				material->objectlay_valid = true;
			}
		}
	}
}

void GPU_material_unbind(GPUMaterial *material)
{
	if (material->pass) {
#ifdef __EMSCRIPTEN__
		if (material->bound && material->web_draw_buffer_count) {
			GLint framebuffer;
			glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
			if (framebuffer != material->web_draw_framebuffer) {
				emscripten_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, material->web_draw_framebuffer);
			}
			emscripten_glDrawBuffers(material->web_draw_buffer_count, material->web_draw_buffers);
			if (framebuffer != material->web_draw_framebuffer) {
				emscripten_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
			}
			material->web_draw_buffer_count = 0;
		}
#endif
		material->bound = 0;
		GPU_pass_unbind(material->pass);
	}
}

bool GPU_material_bound(GPUMaterial *material)
{
	return material->bound;
}

void GPU_material_load_images(GPUMaterial *material, double time, int mipmap)
{
	if (material && material->pass) {
		GPU_pass_load_images(material->pass, time, mipmap);
	}
}

void GPU_material_set_tessellation_camera(const float position[3])
{
	copy_v3_v3(gpu_tess_camera, position);
}

bool GPU_material_has_tessellation(GPUMaterial *material)
{
	return material && material->pass && GPU_shader_has_tessellation(GPU_pass_shader(material->pass));
}

int GPU_material_tessellation_attrib_location(GPUMaterial *material)
{
	return material->tessdirloc;
}

void GPU_material_set_foliage_reference_position(GPUMaterial *material, const float position[3])
{
	if (material && material->use_foliage) {
		if (position) {
			copy_v3_v3(material->foliagecamera, position);
			material->foliagecamera_set = true;
		}
		else {
			material->foliagecamera_set = false;
		}
	}
}

Scene *GPU_material_scene(GPUMaterial *material)
{
	return material->scene;
}

GPUMatType GPU_Material_get_type(GPUMaterial *material)
{
	return material->type;
}

void GPU_material_vertex_attributes(GPUMaterial *material, GPUVertexAttribs *attribs)
{
	*attribs = material->attribs;
	/* Location + 1 of the smooth normal of tessellated materials, 0 when absent. */
	attribs->tessdir = max_ii(material->tessdirloc + 1, 0);
}

void GPU_material_output_link(GPUMaterial *material, GPUNodeLink *link, unsigned short index)
{
	material->outlinks[index] = link;
}

int GPU_material_ssgi_slot(Scene *scene)
{
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    return 0;
#else
    /* The setting alone decides the frame buffer layout: it must not change with the materials. */
    if (!scene || !scene->id.properties) return 0;
    IDProperty *enabled = IDP_GetPropertyFromGroup(scene->id.properties, "ae_ssgi_use");
    if (!enabled || enabled->type != IDP_INT || !IDP_Int(enabled)) return 0;
    int slot = 1;
    for (int i = 0; i < GAME_ATTACHMENT_COUNT; ++i) {
        if (scene->gm.attachments[i]) slot = i + 2;
    }
    return slot <= 4 ? slot : 0;
#endif
}

/* Slot of the motion target in the game frame buffer, set by the launcher from the start scene:
 * every scene (overlays, LibLoad) uses that layout, 0 outside the game and when it has none. */
static int gpu_velocity_layout_slot = 0;

void GPU_material_velocity_layout_set(int slot)
{
    gpu_velocity_layout_slot = slot;
}

int GPU_material_velocity_slot(Scene *scene)
{
    if (!scene || !scene->scenefx_settings.use_taa) return 0;
    return gpu_velocity_layout_slot;
}

int GPU_material_velocity_layout_slot(Scene *scene)
{
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    /* Web/Android: TAA keeps the camera only reprojection (no extra half float target). */
    (void)scene;
    return 0;
#else
    if (!scene || !scene->scenefx_settings.use_taa) return 0;
    /* A/B test: TAA with the camera reprojection only (etapa 1). */
    if (getenv("RANGE_TAA_VELOCITY_OFF")) return 0;
    /* After the user attachments (holes kept, see LA_Launcher) and the 4 SSGI buffers. */
    int slot = 1;
    for (int i = 0; i < GAME_ATTACHMENT_COUNT; ++i) {
        if (scene->gm.attachments[i]) slot = i + 2;
    }
    if (GPU_material_ssgi_slot(scene)) slot += 4;
    return slot <= 7 ? slot : 0;
#endif
}

const char *GPU_material_ssgi_disabled_reason(Scene *scene)
{
    IDProperty *enabled = scene && scene->id.properties ?
        IDP_GetPropertyFromGroup(scene->id.properties, "ae_ssgi_use") : NULL;
    if (!enabled || enabled->type != IDP_INT || !IDP_Int(enabled) || GPU_material_ssgi_slot(scene)) return NULL;
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    return "desktop only";
#else
    return "free the attachment slots after the third one";
#endif
}

bool GPU_material_ssgi_approximate(Scene *scene)
{
    IDProperty *prop = scene && scene->id.properties ?
        IDP_GetPropertyFromGroup(scene->id.properties, "ae_ssgi_approximate") : NULL;
    /* Unset (older files, never touched) means the default: on. */
    return !prop || prop->type != IDP_INT || IDP_Int(prop);
}

static float GPU_shadow_color_pass; /* defined with GPU_lamp_shadow_color_begin() */
static float GPU_shadow_depth_pass = 0.0f;

void GPU_shadow_depth_pass_set(bool enable)
{
	GPU_shadow_depth_pass = enable ? 1.0f : 0.0f;
}

bool GPU_shadow_depth_pass_get(void)
{
	return GPU_shadow_depth_pass > 0.5f;
}

bool GPU_shadow_color_pass_get(void)
{
	return GPU_shadow_color_pass > 0.5f;
}

bool GPU_material_casts_colored_shadow(const Material *ma)
{
	return ma && (ma->mode2 & MA_COLORED_SHADOW) && (ma->mode2 & MA_CASTSHADOW) &&
	       (ma->game.alpha_blend & (GEMAT_ALPHA | GEMAT_ALPHA_SORT));
}

void GPU_material_shadow_color_link(GPUMaterial *material, GPUNodeLink *base, GPUNodeLink *alpha)
{
	const Material *ma = material->ma;
	if (ma && material->type == GPU_MATERIAL_TYPE_MESH &&
	    (ma->mode2 & MA_COLORED_SHADOW) && (ma->mode2 & MA_CASTSHADOW))
	{
		material->shadowcol_base = base;
		material->shadowcol_alpha = alpha;
	}
}

/* Colored shadows: in a lamp's shadow color pass the surface output becomes the transmittance.
 * Without a registered color (node graphs other than Principled) the material color is used. */
static void gpu_material_link_shadow_color(GPUMaterial *mat, Material *ma)
{
	static float surface_alpha = -1.0f;
	GPUNodeLink *base = mat->shadowcol_base;
	GPUNodeLink *alpha = mat->shadowcol_alpha;

	if (!mat->outlinks[0] || mat->type != GPU_MATERIAL_TYPE_MESH || !GPU_material_casts_colored_shadow(ma)) {
		return;
	}

	if (!base) {
		GPU_link(mat, "set_rgb", gpu_material_uniform(&ma->r), &base);
	}
	if (!alpha) {
		alpha = GPU_uniform(&surface_alpha);
	}
	GPU_link(mat, "shadow_color_output", mat->outlinks[0], base, alpha, GPU_uniform(&ma->shadow_color_emit),
	         GPU_dynamic_uniform(&GPU_shadow_color_pass, GPU_DYNAMIC_SHADOW_COLOR_PASS, NULL), &mat->outlinks[0]);
}

/* Re-feed an existing node input (a Mix Shader factor) into another node: a linked socket, a
 * dynamic uniform (Fast Shader Loading) or a constant. */
static GPUNodeLink *gpu_ssgi_input_link(GPUInput *input)
{
    if (input->link) return input->link;
    if (input->dynamicvec) return GPU_dynamic_uniform(input->dynamicvec, input->dynamictype, input->dynamicdata);
    return GPU_uniform(input->vec);
}

/* Normal, albedo and direct radiance of one closure (the scene color is the Surface itself).
 * Supported BSDFs expose them as extra outputs; Mix/Add Shader combine their branches; Transparent,
 * Holdout or an empty socket contribute nothing. Other closures only get the geometric normal,
 * an approximate albedo (Approximate Unsupported) and never emit bounce light. */
static bool gpu_ssgi_closure(GPUMaterial *mat, GPUNodeLink *closure, bool approximate, GPUNodeLink *out[3])
{
    if (!closure || !closure->output) {
        GPU_link(mat, "set_rgba_zero", &out[0]);
        out[1] = out[2] = out[0];
        return true;
    }
    GPUNode *node = closure->output->node;
    if (STREQ(node->name, "node_bsdf_principled") ||
        STREQ(node->name, "node_bsdf_diffuse_ambient_ssgi") ||
        STREQ(node->name, "node_bsdf_diffuse_ambient_ssgi_node") ||
        STREQ(node->name, "node_emission_ssgi"))
    {
        GPUOutput *extra = ((GPUOutput *)node->outputs.first)->next;
        for (int i = 0; i < 3 && extra; ++i, extra = extra->next) out[i] = extra->link;
        return true;
    }
    if (STREQ(node->name, "node_bsdf_transparent") || STREQ(node->name, "node_holdout")) {
        return gpu_ssgi_closure(mat, NULL, approximate, out);
    }
    const bool mix = STREQ(node->name, "node_mix_shader");
    if (mix || STREQ(node->name, "node_add_shader")) {
        GPUInput *input = node->inputs.first;
        GPUNodeLink *fac = NULL;
        if (mix) {
            fac = gpu_ssgi_input_link(input);
            input = input->next;
        }
        GPUNodeLink *a[3], *b[3];
        if (!input || !input->next ||
            !gpu_ssgi_closure(mat, input->link, approximate, a) ||
            !gpu_ssgi_closure(mat, input->next->link, approximate, b))
        {
            return false;
        }
        if (mix) {
            GPU_link(mat, "ssgi_mix_closure", fac, a[0], a[1], a[2], b[0], b[1], b[2], &out[0], &out[1], &out[2]);
        }
        else {
            GPU_link(mat, "ssgi_add_closure", a[0], a[1], a[2], b[0], b[1], b[2], &out[0], &out[1], &out[2]);
        }
        return true;
    }
    if (!approximate) return false;
    /* Specular closures must not receive diffuse bounce: normal only, so they still occlude rays. */
    const bool specular = STREQ(node->name, "node_bsdf_glossy") || STREQ(node->name, "node_bsdf_glass") ||
                          STREQ(node->name, "node_bsdf_refraction") || STREQ(node->name, "node_bsdf_anisotropic");
    /* The diffuse-like BSDFs take Color first; anything else falls back to the material color. */
    GPUInput *color = node->inputs.first;
    GPUNodeLink *albedo = (!specular && color && color->type == GPU_VEC4) ? gpu_ssgi_input_link(color) :
                                                                              GPU_uniform(&mat->ma->r);
    static float receives[2] = {0.0f, 1.0f};
    GPU_link(mat, "ssgi_approximate_closure", albedo, GPU_uniform(&receives[!specular]),
             GPU_material_builtin(mat, GPU_VIEW_NORMAL), &out[0], &out[1], &out[2]);
    return true;
}

void GPU_material_ssgi_outputs(GPUMaterial *material, GPUNodeLink *surface)
{
    const int slot = GPU_material_ssgi_slot(material->scene);
    if (!slot || !surface || !surface->output || !material->ma ||
        (material->ma->game.alpha_blend != GEMAT_SOLID && material->ma->game.alpha_blend != GEMAT_CLIP) ||
        material->ma->fragcode || !GPU_material_use_new_shading_nodes(material)) return;
    GPUNodeLink *out[3];
    if (!gpu_ssgi_closure(material, surface, GPU_material_ssgi_approximate(material->scene), out)) return;
    for (int i = 0; i < 3; ++i) material->outlinks[slot + i] = out[i];
    /* Pre-display scene color: exactly what the material renders, whatever the graph. */
    material->outlinks[slot + 3] = surface;
}

void GPU_material_enable_alpha(GPUMaterial *material)
{
	material->alpha = 1;
}

GPUBlendMode GPU_material_alpha_blend(GPUMaterial *material, const float obcol[4])
{
	if (material->alpha || (material->obcolalpha && obcol[3] < 1.0f))
		return GPU_BLEND_ALPHA;
	else
		return GPU_BLEND_SOLID;
}

void gpu_material_add_node(GPUMaterial *material, GPUNode *node)
{
	BLI_addtail(&material->nodes, node);
}

/* Material Output "Vertex Offset": mesh space offset added to every vertex (vertex stage). */
void GPU_material_vertex_offset(GPUMaterial *material, GPUNodeLink *link)
{
	if (material->type == GPU_MATERIAL_TYPE_MESH) {
		material->vertex_offset = link;
	}
}

/* Fur Shells node: layers (the base surface included) pushed along the normal by the geometry stage.
 * direction/direction_strength let the shells lean away from the normal (e.g. combed fur, wind):
 * direction_strength 0.0 keeps the classic normal-only offset (default, 100% backward compatible). */
void GPU_material_shells(GPUMaterial *material, int layers, float length,
                          const float direction[3], float direction_strength)
{
	if (material->type == GPU_MATERIAL_TYPE_MESH) {
		material->shell_layers = max_ii(material->shell_layers, min_ii(layers, 32));
		material->shell_length = max_ff(material->shell_length, length);
		/* Only the strongest request sets the direction, to keep a single, well-defined blend. */
		if (direction_strength > material->shell_dir_strength) {
			material->shell_dir_strength = CLAMPIS(direction_strength, 0.0f, 1.0f);
			float len = len_v3(direction);
			if (len > 0.0f) {
				mul_v3_v3fl(material->shell_dir, direction, 1.0f / len);
			}
			else {
				zero_v3(material->shell_dir);
			}
		}
	}
}

/* Outline node: inverted hull drawn by the geometry stage. */
void GPU_material_outline(GPUMaterial *material, float width)
{
	if (material->type == GPU_MATERIAL_TYPE_MESH && width != 0.0f) {
		material->outline_width = width;
	}
}

/* Strands node: Density thin triangles per input triangle, grown along the normal by Length. */
void GPU_material_strands(GPUMaterial *material, int density, float length, float curvature)
{
	if (material->type == GPU_MATERIAL_TYPE_MESH) {
		material->strand_density = max_ii(material->strand_density, min_ii(max_ii(density, 1), 32));
		material->strand_length = max_ff(material->strand_length, length);
		material->strand_curvature = curvature;
	}
}

/* Explode node: every triangle pushed apart along its normal (plus a per-triangle random
 * direction) by the geometry stage. */
void GPU_material_explode(GPUMaterial *material, float factor)
{
	if (material->type == GPU_MATERIAL_TYPE_MESH && factor != 0.0f) {
		material->explode_factor = factor;
	}
}

bool GPU_material_geometry_stage_supported(void)
{
	return GPU_geometry_shader_support();
}

/* Planar Reflection node: just raises the flag read by BL_BlenderShader::Update() to look up this
 * object's KX_PlanarReflector and call GPU_material_bind_planar() every frame. The actual GLSL
 * sampling (node_planar_reflection) is linked unconditionally by node_shader_gpu_planar_reflection
 * -- Enable is a normal node socket value, read at runtime by the GLSL, not here. */
void GPU_material_planar_reflection(GPUMaterial *material)
{
	if (material->type == GPU_MATERIAL_TYPE_MESH) {
		material->use_planar_reflection = true;
	}
}

bool GPU_material_use_planar_reflection(GPUMaterial *material)
{
	return material->use_planar_reflection;
}

const char *gpu_material_add_script(GPUMaterial *material, const char *code, const char *wrapper, bool use_time,
                                    const char *orig_node_name)
{
	if (!code || !wrapper) {
		return NULL;
	}
	GPUScriptCode *script = MEM_callocN(sizeof(GPUScriptCode), "GPUScriptCode");
	script->id = BLI_listbase_count(&material->scripts);
	BLI_snprintf(script->name, sizeof(script->name), "glsl_script%d", script->id);
	script->code = BLI_strdup(code);
	script->wrapper = BLI_strdup(wrapper);
	script->use_time = use_time;
	if (orig_node_name) {
		BLI_strncpy(script->orig_node_name, orig_node_name, sizeof(script->orig_node_name));
	}
	BLI_addtail(&material->scripts, script);
	return script->name;
}

/* Parses "<id>:<line>" or "<id>(<line>)" at the start of a compiler log line (NVIDIA/Mesa/ANGLE
 * formats), optionally prefixed with "ERROR: " or whitespace. Returns the source string number
 * (our "#line 1 <id>" from codegen_print_scripts) or -1 when nothing matches. */
static int gpu_shader_error_source_id(const char *line)
{
	const char *p = line;
	while (*p == ' ' || *p == '\t') p++;
	if (STREQLEN(p, "ERROR:", 6)) {
		p += 6;
		while (*p == ' ' || *p == '\t') p++;
	}
	if (!(*p >= '0' && *p <= '9')) {
		return -1;
	}
	char *end;
	long id = strtol(p, &end, 10);
	if (end == p || (*end != ':' && *end != '(')) {
		return -1;
	}
	return (int)id;
}

/* Scans the whole log (one call per newline-separated line) for the first source id that matches
 * a known GLSL Script node, used by gpu_material_construct_end right after a failed compile. */
static bool gpu_shader_error_find_node(const char *log, ListBase *scripts, char r_node_name[64])
{
	if (!log || !log[0]) {
		return false;
	}
	const char *line = log;
	while (line && *line) {
		const char *next = strchr(line, '\n');
		int id = gpu_shader_error_source_id(line);
		if (id > 0) {
			for (GPUScriptCode *script = scripts->first; script; script = script->next) {
				if (script->id + 1 == id && script->orig_node_name[0]) {
					BLI_strncpy(r_node_name, script->orig_node_name, 64);
					return true;
				}
			}
		}
		line = next ? next + 1 : NULL;
	}
	return false;
}

/* Error of the last failed compile of this GPUMaterial, and which GLSL Script node (bNode->name)
 * caused it when the log could be traced back to one (see gpu_material_construct_end). */
bool GPU_material_has_error(GPUMaterial *material, const char **r_message, const char **r_node_name)
{
	if (!material || !material->error_log) {
		return false;
	}
	if (r_message) {
		*r_message = material->error_log;
	}
	if (r_node_name) {
		*r_node_name = material->error_node_name[0] ? material->error_node_name : NULL;
	}
	return true;
}

/* GLSL Script "u_" uniforms. The value lives in the material: the node tree is a localized copy
 * while the pass is generated, so the socket itself cannot be pointed to. */
typedef struct GPUScriptUniform {
	struct GPUScriptUniform *next, *prev;
	char name[64];
	float value[4];
	float init[4];
	int size;
} GPUScriptUniform;

float *gpu_material_add_script_uniform(GPUMaterial *material, const char *name, const float *value, int size)
{
	GPUScriptUniform *uniform = MEM_callocN(sizeof(GPUScriptUniform), "GPUScriptUniform");
	BLI_strncpy(uniform->name, name, sizeof(uniform->name));
	uniform->size = CLAMPIS(size, 1, 4);
	memcpy(uniform->value, value, sizeof(float) * uniform->size);
	memcpy(uniform->init, value, sizeof(float) * uniform->size);
	BLI_addtail(&material->script_uniforms, uniform);
	return uniform->value;
}

#define SCRIPT_UNIFORM_LISTS(ma) {&(ma)->gpumaterial, &(ma)->gpumaterialinstancing, &(ma)->gpumaterialskinning}

int GPU_material_script_uniform_set(Material *ma, const char *name, const float *value, int len)
{
	ListBase *lists[3] = SCRIPT_UNIFORM_LISTS(ma);
	int found = 0;
	for (int i = 0; i < 3; i++) {
		for (LinkData *link = lists[i]->first; link; link = link->next) {
			GPUMaterial *material = link->data;
			for (GPUScriptUniform *uniform = material->script_uniforms.first; uniform; uniform = uniform->next) {
				if (STREQ(uniform->name, name)) {
					for (int c = 0; c < uniform->size; c++) {
						/* A single number fills a vector; a short list keeps the other components. */
						if (c < len) uniform->value[c] = value[c];
						else if (len == 1) uniform->value[c] = value[0];
					}
					found++;
				}
			}
		}
	}
	return found;
}

bool GPU_material_script_uniform_get(Material *ma, const char *name, float r_value[4], int *r_size)
{
	ListBase *lists[3] = SCRIPT_UNIFORM_LISTS(ma);
	for (int i = 0; i < 3; i++) {
		for (LinkData *link = lists[i]->first; link; link = link->next) {
			GPUMaterial *material = link->data;
			for (GPUScriptUniform *uniform = material->script_uniforms.first; uniform; uniform = uniform->next) {
				if (STREQ(uniform->name, name)) {
					memcpy(r_value, uniform->value, sizeof(float) * 4);
					*r_size = uniform->size;
					return true;
				}
			}
		}
	}
	return false;
}

void GPU_material_script_uniforms_reset(Material *ma)
{
	ListBase *lists[3] = SCRIPT_UNIFORM_LISTS(ma);
	for (int i = 0; i < 3; i++) {
		for (LinkData *link = lists[i]->first; link; link = link->next) {
			GPUMaterial *material = link->data;
			for (GPUScriptUniform *uniform = material->script_uniforms.first; uniform; uniform = uniform->next) {
				memcpy(uniform->value, uniform->init, sizeof(uniform->value));
			}
		}
	}
}

/* Looked up from the real Material (not a localized/eval copy): checks every compiled variant
 * (plain, instancing, skinning) for one whose last compile error points at this node name. Used
 * by the node editor (node_draw.c) to paint a GLSL Script node red on a compile error. */
bool GPU_material_node_error(Material *ma, const char *node_name, const char **r_message)
{
	if (!ma || !node_name || !node_name[0]) {
		return false;
	}
	ListBase *lists[3] = SCRIPT_UNIFORM_LISTS(ma);
	for (int i = 0; i < 3; i++) {
		for (LinkData *link = lists[i]->first; link; link = link->next) {
			GPUMaterial *material = link->data;
			if (material->error_log && STREQ(material->error_node_name, node_name)) {
				if (r_message) {
					*r_message = material->error_log;
				}
				return true;
			}
		}
	}
	return false;
}

/* World image diffuse light as SH9 (L2 spherical harmonics), projected once per image on the CPU.
 * The 9 RGB coefficients are already convolved with the cosine lobe and divided by pi, so the
 * shader gets the diffuse radiance with one polynomial instead of 5 texture taps on a low mip. */

enum { WORLD_SH_EQUIRECT = 0, WORLD_SH_ANGULAR = 1, WORLD_SH_CUBE = 2 };

typedef struct WorldSH9 {
	struct WorldSH9 *next, *prev;
	Image *ima;
	void *pixels; /* the ImBuf buffer it was made from; a reload changes it */
	int x, y, mapping;
	bool valid;
	float coef[9][3];
} WorldSH9;

static ListBase world_sh_cache = {NULL, NULL};

void gpu_world_sh_exit(void)
{
	BLI_freelistN(&world_sh_cache);
}

/* Same as uv_equirectangular() / uv_angular() in the shader. */
static void world_sh_uv(int mapping, const float d[3], float r_uv[2])
{
	if (mapping == WORLD_SH_EQUIRECT) {
		r_uv[0] = -atan2f(d[1], d[0]) / (2.0f * (float)M_PI) + 0.5f;
		r_uv[1] = atan2f(d[2], hypotf(d[0], d[1])) / (float)M_PI + 0.5f;
	}
	else {
		float n[3] = {d[0], d[1] - 1.0f, d[2]};
		float div = 2.0f * sqrtf(max_ff(-0.5f * n[1], 0.0f));
		if (div > 0.0f) {
			mul_v3_fl(n, 1.0f / div);
		}
		r_uv[0] = 0.5f * (n[0] + 1.0f);
		r_uv[1] = 0.5f * (n[2] + 1.0f);
	}
}

/* Texel of the 3x2 cross (w = face size) that a cube map lookup in direction d reads: the GL face
 * selection plus the face layout of gpu_gen_cube_map(). */
static void world_sh_cube_texel(const float d[3], int w, int *r_col, int *r_row)
{
	float ax = fabsf(d[0]), ay = fabsf(d[1]), az = fabsf(d[2]);
	float sc, tc, ma;
	int face;
	if (ax >= ay && ax >= az) {
		face = d[0] > 0.0f ? 0 : 1; ma = ax; sc = d[0] > 0.0f ? -d[2] : d[2]; tc = -d[1];
	}
	else if (ay >= az) {
		face = d[1] > 0.0f ? 2 : 3; ma = ay; sc = d[0]; tc = d[1] > 0.0f ? d[2] : -d[2];
	}
	else {
		face = d[2] > 0.0f ? 4 : 5; ma = az; sc = d[2] > 0.0f ? d[0] : -d[0]; tc = -d[1];
	}
	int s = clamp_i((int)((sc / ma + 1.0f) * 0.5f * w), 0, w - 1);
	int t = clamp_i((int)((tc / ma + 1.0f) * 0.5f * w), 0, w - 1);
	int h = w, recth = 2 * w;
	switch (face) {
		case 0: *r_row = recth - 1 - s; *r_col = 2 * w + t; break;
		case 1: *r_row = s + h;         *r_col = w - 1 - t; break;
		case 2: *r_row = t;             *r_col = 2 * w + s; break;
		case 3: *r_row = recth - 1 - t; *r_col = 2 * w - 1 - s; break;
		case 4: *r_row = t;             *r_col = w + s; break;
		default: *r_row = h - 1 - t;    *r_col = w - 1 - s; break;
	}
}

static void world_sh_project(WorldSH9 *sh, ImBuf *ibuf)
{
	/* Box-filter the image down to a small grid first, so a point sample can't miss a bright sun. */
	int sw, shh;
	if (sh->mapping == WORLD_SH_CUBE) {
		int w = ibuf->x / 3;
		if (w < 1 || w != ibuf->y / 2) {
			return;
		}
		int ws = min_ii(w, 32);
		sw = 3 * ws;
		shh = 2 * ws;
	}
	else {
		sw = min_ii(ibuf->x, 128);
		shh = min_ii(ibuf->y, 128);
	}

	float (*small)[3] = MEM_callocN(sizeof(float[3]) * sw * shh, __func__);
	for (int j = 0; j < shh; j++) {
		int y0 = j * ibuf->y / shh, y1 = max_ii((j + 1) * ibuf->y / shh, y0 + 1);
		for (int i = 0; i < sw; i++) {
			int x0 = i * ibuf->x / sw, x1 = max_ii((i + 1) * ibuf->x / sw, x0 + 1);
			float sum[3] = {0.0f, 0.0f, 0.0f};
			for (int y = y0; y < y1; y++) {
				for (int x = x0; x < x1; x++) {
					size_t p = (size_t)y * ibuf->x + x;
					float c[3];
					/* the same display-space values the texture upload uses (bytes, or float to sRGB clamped) */
					if (ibuf->rect) {
						const unsigned char *b = (const unsigned char *)&ibuf->rect[p];
						c[0] = b[0] / 255.0f; c[1] = b[1] / 255.0f; c[2] = b[2] / 255.0f;
					}
					else {
						const float *f = ibuf->rect_float + p * ibuf->channels;
						for (int k = 0; k < 3; k++) {
							c[k] = clamp_f(linearrgb_to_srgb(ibuf->channels >= 3 ? f[k] : f[0]), 0.0f, 1.0f);
						}
					}
					add_v3_v3(sum, c);
				}
			}
			mul_v3_v3fl(small[j * sw + i], sum, 1.0f / ((x1 - x0) * (y1 - y0)));
		}
	}

	/* Uniform directions (Fibonacci sphere), each weighing 4pi / N. */
	const int num = 4096;
	const float band[3] = {1.0f, 2.0f / 3.0f, 0.25f}; /* cosine lobe / pi per band */
	float acc[9][3] = {{0.0f}};
	for (int n = 0; n < num; n++) {
		float z = 1.0f - (2.0f * n + 1.0f) / num;
		float r = sqrtf(max_ff(1.0f - z * z, 0.0f));
		float phi = n * 2.39996323f;
		float d[3] = {r * cosf(phi), r * sinf(phi), z};
		int col, row;
		if (sh->mapping == WORLD_SH_CUBE) {
			world_sh_cube_texel(d, sw / 3, &col, &row);
		}
		else {
			float uv[2];
			world_sh_uv(sh->mapping, d, uv);
			col = clamp_i((int)(uv[0] * sw), 0, sw - 1);
			row = clamp_i((int)(uv[1] * shh), 0, shh - 1);
		}
		const float *c = small[row * sw + col];
		const float y[9] = {
			0.282095f,
			0.488603f * d[1], 0.488603f * d[2], 0.488603f * d[0],
			1.092548f * d[0] * d[1], 1.092548f * d[1] * d[2], 0.315392f * (3.0f * d[2] * d[2] - 1.0f),
			1.092548f * d[0] * d[2], 0.546274f * (d[0] * d[0] - d[1] * d[1]),
		};
		for (int k = 0; k < 9; k++) {
			madd_v3_v3fl(acc[k], c, y[k]);
		}
	}
	MEM_freeN(small);

	const float weight = 4.0f * (float)M_PI / num;
	for (int k = 0; k < 9; k++) {
		/* the shader evaluates the basis, so fold its constants in here */
		mul_v3_v3fl(sh->coef[k], acc[k], weight * band[k == 0 ? 0 : (k < 4 ? 1 : 2)]);
	}
	sh->valid = true;
}

/* SH9 of a World image, or NULL when its pixels aren't readable on the CPU (compressed DDS). */
static WorldSH9 *gpu_world_sh9(Image *ima, ImageUser *iuser, int mapping)
{
	ImBuf *ibuf = BKE_image_acquire_ibuf(ima, iuser, NULL);
	if (!ibuf) {
		return NULL;
	}
	void *pixels = ibuf->rect ? (void *)ibuf->rect : (void *)ibuf->rect_float;
	WorldSH9 *sh;
	for (sh = world_sh_cache.first; sh; sh = sh->next) {
		if (sh->ima == ima && sh->mapping == mapping && sh->pixels == pixels &&
		    sh->x == ibuf->x && sh->y == ibuf->y)
		{
			break;
		}
	}
	if (!sh && pixels) {
		sh = MEM_callocN(sizeof(*sh), __func__);
		sh->ima = ima;
		sh->pixels = pixels;
		sh->x = ibuf->x;
		sh->y = ibuf->y;
		sh->mapping = mapping;
		world_sh_project(sh, ibuf);
		/* kept for the life of the GPU module: the material links point at coef */
		BLI_addtail(&world_sh_cache, sh);
	}
	BKE_image_release_ibuf(ima, ibuf, NULL);
	return (sh && sh->valid) ? sh : NULL;
}

void GPU_world_sh9_purge(Image *ima)
{
	WorldSH9 *sh, *next;
	for (sh = world_sh_cache.first; sh; sh = next) {
		next = sh->next;
		if (sh->ima == ima) {
			BLI_remlink(&world_sh_cache, sh);
			MEM_freeN(sh);
		}
	}
}

/* Replaces the diffuse taps of env_*_tex with the World image's SH9 when it is available. */
static void gpu_world_sh9_link(GPUMaterial *mat, Tex *tex, int mapping, GPUNodeLink *wn, GPUNodeLink **diffibl)
{
	WorldSH9 *sh = gpu_world_sh9(tex->ima, &tex->iuser, mapping);
	if (sh) {
		GPU_link(mat, "env_sh9", wn,
		         GPU_uniform(sh->coef[0]), GPU_uniform(sh->coef[1]), GPU_uniform(sh->coef[2]),
		         GPU_uniform(sh->coef[3]), GPU_uniform(sh->coef[4]), GPU_uniform(sh->coef[5]),
		         GPU_uniform(sh->coef[6]), GPU_uniform(sh->coef[7]), GPU_uniform(sh->coef[8]), diffibl);
	}
}

/* Code generation */

/* Atmospheric sky: World parameters as two vec4 for do_sky_atmospheric. The sky keeps its
 * own 1 - exp tonemap only when Filmic does not follow. */
/* World Rotation of an image environment: turns a lookup direction around Z. */
static GPUNodeLink *gpu_env_rotate(GPUMaterial *mat, World *wo, GPUNodeLink *dir)
{
	GPUNodeLink *out;
	GPU_link(mat, "env_rotate", dir, GPU_dynamic_uniform(&wo->env_rotation, GPU_DYNAMIC_NONE, NULL), &out);
	return out;
}

static void gpu_env_gain(GPUMaterial *mat, World *wo, GPUNodeLink **col)
{
	GPU_link(mat, "env_gain", *col, GPU_dynamic_uniform(&wo->env_gain, GPU_DYNAMIC_NONE, NULL), col);
}

static void gpu_world_atmosphere_links(GPUMaterial *mat, World *wo, GPUNodeLink **rlh, GPUNodeLink **atmo)
{
	Scene *scene = mat->scene;
	/* static: GPU_uniform keeps the pointer */
	static float tonemap_values[2] = {0.0f, 1.0f};
	const bool filmic = STREQ(scene->view_settings.view_transform, "Filmic");
	/* Live uniforms read from the World on every bind: dragging Air Color, Intensity, Haze...
	 * only redraws, it no longer recompiles every material (world_changed). */
	GPU_link(mat, "world_atmosphere_pack",
	         GPU_dynamic_uniform(wo->atmo_rayleigh_col, GPU_DYNAMIC_NONE, NULL),
	         GPU_dynamic_uniform(&wo->atmo_rayleigh_density, GPU_DYNAMIC_NONE, NULL),
	         GPU_uniform(&tonemap_values[filmic ? 0 : 1]),
	         GPU_dynamic_uniform(&wo->atmo_intensity, GPU_DYNAMIC_NONE, NULL),
	         GPU_dynamic_uniform(&wo->atmo_mie_density, GPU_DYNAMIC_NONE, NULL),
	         GPU_dynamic_uniform(&wo->atmo_mie_g, GPU_DYNAMIC_NONE, NULL),
	         GPU_dynamic_uniform(&wo->atmo_altitude, GPU_DYNAMIC_NONE, NULL),
	         rlh, atmo);
}

/* Scene > Color Management (exposure, gamma, view transform Filmic + contrast look), approximated
 * before the linear -> sRGB conversion of the output. With the defaults it is plain sRGB. */
/* Contraste do view transform da cena: 0 = Standard; >0 = inclinacao da curva Filmic no cinza medio. */
static float contrast_table[8] = {0.0f, 1.10f, 1.30f, 1.45f, 1.60f, 1.80f, 2.00f, 2.25f};

/* Probe Volume GI captures linear light: a negative contrast makes game_view_transform return the
 * color untouched. The materials read the table through uniform pointers, so no shader changes. */
static bool gpu_linear_capture = false;

bool GPU_material_linear_capture(void)
{
	return gpu_linear_capture;
}

void GPU_material_set_linear_capture(bool linear)
{
	static const float display[8] = {0.0f, 1.10f, 1.30f, 1.45f, 1.60f, 1.80f, 2.00f, 2.25f};
	gpu_linear_capture = linear;
	for (int i = 0; i < 8; i++) {
		contrast_table[i] = linear ? -1.0f : display[i];
	}
}

static float *gpu_view_transform_contrast(const ColorManagedViewSettings *vs)
{
	int idx = 0;

	if (STREQ(vs->view_transform, "Filmic")) {
		idx = 4; /* Base Contrast (look None ou "Filmic - Base Contrast") */
		if (strstr(vs->look, "Very Low Contrast")) idx = 1;
		else if (strstr(vs->look, "Medium Low Contrast")) idx = 3;
		else if (strstr(vs->look, "Low Contrast")) idx = 2;
		else if (strstr(vs->look, "Very High Contrast")) idx = 7;
		else if (strstr(vs->look, "Medium High Contrast")) idx = 5;
		else if (strstr(vs->look, "High Contrast")) idx = 6;
	}

	return &contrast_table[idx];
}

static void gpu_material_link_display_transform(GPUMaterial *mat, Scene *scene)
{
	ColorManagedViewSettings *vs = &scene->view_settings;

	GPU_link(mat, "game_view_transform", mat->outlinks[0],
	         GPU_uniform(&vs->exposure), GPU_uniform(&vs->gamma),
	         GPU_uniform(gpu_view_transform_contrast(vs)), &mat->outlinks[0]);
}

bool GPU_material_do_color_management(GPUMaterial *mat)
{
	if (!BKE_scene_check_color_management_enabled(mat->scene))
		return false;

	return true;
}

/* The material's own nodes decide: only one kind of output linked means that kind of shading, so
 * Classic and PBR materials can be mixed. With both (or without nodes), the scene decides, and the
 * ID property "ae_pbr" turns on PBR shading in a Classic scene. */
bool GPU_material_blender_uses_pbr(Scene *scene, Material *ma)
{
	if (ma && ma->nodetree && ma->use_nodes && !(scene->gm.flag & GAME_GLSL_NO_NODES)) {
		bool classic = false, pbr = false;
		for (bNodeLink *link = ma->nodetree->links.first; link; link = link->next) {
			/* Vertex Offset alone moves the mesh but shades nothing. */
			if (STREQ(link->tosock->identifier, "Vertex Offset")) {
				continue;
			}
			/* Only the active output of each kind is compiled. */
			if (ELEM(link->tonode->type, SH_NODE_OUTPUT, SH_NODE_OUTPUT_MATERIAL) &&
			    !(link->tonode->flag & NODE_DO_OUTPUT))
			{
				continue;
			}
			classic |= (link->tonode->type == SH_NODE_OUTPUT);
			pbr |= (link->tonode->type == SH_NODE_OUTPUT_MATERIAL);
		}
		if (classic != pbr) {
			return pbr;
		}
	}
	if (BKE_scene_use_new_shading_nodes(scene)) {
		return true;
	}
	IDProperty *prop = (ma && ma->id.properties) ? IDP_GetPropertyFromGroup(ma->id.properties, "ae_pbr") : NULL;
	if (!prop) {
		return false;
	}
	/* The Custom Properties panel adds floats; scripts usually set ints. */
	return (prop->type == IDP_INT && IDP_Int(prop) != 0) ||
	       (prop->type == IDP_DOUBLE && IDP_Double(prop) != 0.0);
}

bool GPU_material_use_new_shading_nodes(GPUMaterial *mat)
{
	return GPU_material_blender_uses_pbr(mat->scene, mat->ma);
}

bool GPU_material_use_world_space_shading(GPUMaterial *mat)
{
	return BKE_scene_use_world_space_shading(mat->scene);
}

/* Lamp shadow values: live in the editor (see GPU_material_lamp_values_live), baked in the game. */
static GPUNodeLink *gpu_lamp_uniform(float *value)
{
	return GPU_material_lamp_values_live() ? GPU_dynamic_uniform(value, GPU_DYNAMIC_NONE, NULL) : GPU_uniform(value);
}

static GPUNodeLink *lamp_get_visibility(GPUMaterial *mat, GPULamp *lamp, GPUNodeLink **lv, GPUNodeLink **dist)
{
	Material *ma = mat->ma;
	GPUNodeLink *visifac;

	/* from get_lamp_visibility */
	if (lamp->type == LA_SUN) {
		mat->dynproperty |= DYN_LAMP_VEC;
		GPU_link(mat, "lamp_visibility_sun",
		         GPU_dynamic_uniform(lamp->dynvec, GPU_DYNAMIC_LAMP_DYNVEC, lamp->ob), lv, dist, &visifac);
		return visifac;
	}
	else if (lamp->type == LA_HEMI) {
		mat->dynproperty |= DYN_LAMP_CO;
		if (GPU_material_lamp_values_live()) {
			GPU_link(mat, "lamp_visibility_other", GPU_material_builtin(mat, GPU_VIEW_POSITION),
				GPU_dynamic_uniform(lamp->dynco, GPU_DYNAMIC_LAMP_DYNCO, lamp->ob), lv, dist, &visifac);
			GPU_link(mat, "lamp_sphere_select_dist",
				GPU_dynamic_uniform(&lamp->use_sphere, GPU_DYNAMIC_NONE, NULL), *dist, dist);
		}
		else if (lamp->mode & LA_SPHERE) {
			GPU_link(mat, "lamp_visibility_other", GPU_material_builtin(mat, GPU_VIEW_POSITION),
				GPU_dynamic_uniform(lamp->dynco, GPU_DYNAMIC_LAMP_DYNCO, lamp->ob), lv, dist, &visifac);
		}
		else {
			GPU_link(mat, "set_value_one", dist);
		}
		GPU_link(mat, "lamp_visibility_hemi", GPU_dynamic_uniform(lamp->dynvec, GPU_DYNAMIC_LAMP_DYNVEC, lamp->ob),
			GPU_select_uniform(&lamp->dist, GPU_DYNAMIC_LAMP_DISTANCE, lamp->ob, ma),
			GPU_select_uniform(&lamp->cutoff, GPU_DYNAMIC_LAMP_CUTOFF, lamp->ob, ma), *dist, lv, &visifac);
		return visifac;
	}
	else if (lamp->type == LA_AREA) {
		GPU_link(mat, "lamp_visibility_area",
			GPU_builtin(GPU_VIEW_POSITION),
				GPU_dynamic_uniform(lamp->dynvec, GPU_DYNAMIC_LAMP_DYNVEC, lamp->ob), lv, dist, &visifac);
		return visifac;
	}
	else {
		mat->dynproperty |= DYN_LAMP_CO;
		GPU_link(mat, "lamp_visibility_other",
		         GPU_material_builtin(mat, GPU_VIEW_POSITION),
		         GPU_dynamic_uniform(lamp->dynco, GPU_DYNAMIC_LAMP_DYNCO, lamp->ob), lv, dist, &visifac);

		switch (lamp->falloff_type) {
			case LA_FALLOFF_CONSTANT:
				break;
			case LA_FALLOFF_INVLINEAR:
				GPU_link(mat, "lamp_falloff_invlinear",
				         GPU_select_uniform(&lamp->dist, GPU_DYNAMIC_LAMP_DISTANCE, lamp->ob, ma), *dist, &visifac);
				break;
			case LA_FALLOFF_INVSQUARE:
				GPU_link(mat, "lamp_falloff_invsquare",
				         GPU_select_uniform(&lamp->dist, GPU_DYNAMIC_LAMP_DISTANCE, lamp->ob, ma), *dist, &visifac);
				break;
			case LA_FALLOFF_SLIDERS:
				GPU_link(mat, "lamp_falloff_sliders",
				         GPU_select_uniform(&lamp->dist, GPU_DYNAMIC_LAMP_DISTANCE, lamp->ob, ma),
				         GPU_select_uniform(&lamp->att1, GPU_DYNAMIC_LAMP_ATT1, lamp->ob, ma),
				         GPU_select_uniform(&lamp->att2, GPU_DYNAMIC_LAMP_ATT2, lamp->ob, ma), *dist, &visifac);
				break;
			case LA_FALLOFF_INVCOEFFICIENTS:
				GPU_link(mat, "lamp_falloff_invcoefficients",
					     GPU_select_uniform(&lamp->coeff_const, GPU_DYNAMIC_LAMP_COEFFCONST, lamp->ob, ma),
					     GPU_select_uniform(&lamp->coeff_lin, GPU_DYNAMIC_LAMP_COEFFLIN, lamp->ob, ma),
					     GPU_select_uniform(&lamp->coeff_quad, GPU_DYNAMIC_LAMP_COEFFQUAD, lamp->ob, ma), *dist, &visifac);
				break;
			case LA_FALLOFF_CURVE:
			{
				float *array;
				int size;

				curvemapping_initialize(lamp->curfalloff);
				curvemapping_table_RGBA(lamp->curfalloff, &array, &size);
				GPU_link(mat, "lamp_falloff_curve",
				         GPU_select_uniform(&lamp->dist, GPU_DYNAMIC_LAMP_DISTANCE, lamp->ob, ma),
				         GPU_texture(size, array), *dist, &visifac);

				break;
			}
			case LA_FALLOFF_INVSQUARE_CUTOFF:
			{
				GPU_link(mat, "lamp_falloff_invsquarecutoff",
						 GPU_select_uniform(&lamp->radius, GPU_DYNAMIC_LAMP_DISTANCE, lamp->ob, ma),
						 *dist,
						 GPU_select_uniform(&lamp->cutoff, GPU_DYNAMIC_LAMP_CUTOFF, lamp->ob, ma),
						 &visifac);
				break;
			}
		}

		if (GPU_material_lamp_values_live())
			GPU_link(mat, "lamp_visibility_sphere_live",
			         GPU_dynamic_uniform(&lamp->use_sphere, GPU_DYNAMIC_NONE, NULL),
			         GPU_select_uniform(&lamp->dist, GPU_DYNAMIC_LAMP_DISTANCE, lamp->ob, ma),
			         *dist, visifac, &visifac);
		else if (lamp->mode & LA_SPHERE)
			GPU_link(mat, "lamp_visibility_sphere",
			         GPU_select_uniform(&lamp->dist, GPU_DYNAMIC_LAMP_DISTANCE, lamp->ob, ma),
			         *dist, visifac, &visifac);

		if (lamp->type == LA_SPOT) {
			GPUNodeLink *inpr;

			if (lamp->mode & LA_SQUARE) {
				mat->dynproperty |= DYN_LAMP_VEC | DYN_LAMP_IMAT;
				GPU_link(mat, "lamp_visibility_spot_square",
				         GPU_dynamic_uniform(lamp->dynvec, GPU_DYNAMIC_LAMP_DYNVEC, lamp->ob),
				         GPU_dynamic_uniform((float *)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
				         GPU_dynamic_uniform((float *)lamp->lampscale, GPU_DYNAMIC_LAMP_DYNSPOTSCALE, lamp->ob), *lv, &inpr);
			}
			else {
				mat->dynproperty |= DYN_LAMP_VEC | DYN_LAMP_IMAT;
				GPU_link(mat, "lamp_visibility_spot_circle",
				         GPU_dynamic_uniform(lamp->dynvec, GPU_DYNAMIC_LAMP_DYNVEC, lamp->ob),
				         GPU_dynamic_uniform((float *)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
				         GPU_dynamic_uniform((float *)lamp->lampscale, GPU_DYNAMIC_LAMP_DYNSPOTSCALE, lamp->ob), *lv, &inpr);
			}

			GPU_link(mat, "lamp_visibility_spot",
			         GPU_select_uniform(&lamp->spotsi, GPU_DYNAMIC_LAMP_SPOTSIZE, lamp->ob, ma),
			         GPU_select_uniform(&lamp->spotbl, GPU_DYNAMIC_LAMP_SPOTBLEND, lamp->ob, ma),
			         inpr, visifac, &visifac);
		}

		GPU_link(mat, "lamp_visibility_clamp", visifac, &visifac);

		return visifac;
	}
}

static void ramp_blend(
        GPUMaterial *mat, GPUNodeLink *fac, GPUNodeLink *col1, GPUNodeLink *col2, int type,
        GPUNodeLink **r_col)
{
	static const char *names[] = {"mix_blend", "mix_add", "mix_mult", "mix_sub",
		"mix_screen", "mix_div", "mix_diff", "mix_dark", "mix_light",
		"mix_overlay", "mix_dodge", "mix_burn", "mix_hue", "mix_sat",
		"mix_val", "mix_color", "mix_soft", "mix_linear"};

	GPU_link(mat, names[type], fac, col1, col2, r_col);
}

static void BKE_colorband_eval_blend(
        GPUMaterial *mat, ColorBand *coba, GPUNodeLink *fac, float rampfac, int type,
        GPUNodeLink *incol, GPUNodeLink **r_col)
{
	GPUNodeLink *tmp, *alpha, *col;
	float *array;
	int size;

	/* do colorband */
	BKE_colorband_evaluate_table_rgba(coba, &array, &size);
	GPU_link(mat, "valtorgb", fac, GPU_texture(size, array), &col, &tmp);

	/* use alpha in fac */
	GPU_link(mat, "mtex_alpha_from_col", col, &alpha);
	GPU_link(mat, "math_multiply", alpha, GPU_uniform(&rampfac), &fac);

	/* blending method */
	ramp_blend(mat, fac, incol, col, type, r_col);
}

static void ramp_diffuse_result(GPUShadeInput *shi, GPUNodeLink **color)
{
	Material *ma = shi->mat;
	GPUMaterial *mat = shi->gpumat;

	if (!(mat->scene->gm.flag & GAME_GLSL_NO_RAMPS) &&
		ma->ramp_col && (ma->rampin_col >= MA_RAMP_IN_RESULT))
	{
		GPUNodeLink* fac;

		switch (ma->rampin_col) {
			case MA_RAMP_IN_RESULT:
				GPU_link(mat, "ramp_rgbtobw", *color, &fac);
				break;
			case MA_RAMP_IN_ALBEDO_R:
				GPU_link(mat, "mtex_red_from_col", *color, &fac);
				break;
			case MA_RAMP_IN_ALBEDO_G:
				GPU_link(mat, "mtex_green_from_col", *color, &fac);
				break;
			case MA_RAMP_IN_ALBEDO_B:
				GPU_link(mat, "mtex_blue_from_col", *color, &fac);
				break;
			default:
				GPU_link(mat, "set_value_zero", &fac);
				break;
		}

		/* colorband + blend */
		BKE_colorband_eval_blend(mat, ma->ramp_col, fac, ma->rampfac_col, ma->rampblend_col, *color, color);
		
	}
}

static void add_to_diffuse(
        GPUMaterial *mat, Material *ma, GPUShadeInput *shi, GPUNodeLink *is, GPUNodeLink *rgb,
        GPUNodeLink **r_diff)
{
	GPUNodeLink *fac, *tmp, *addcol;

	if (!(mat->scene->gm.flag & GAME_GLSL_NO_RAMPS) &&
	    ma->ramp_col && (ma->mode & MA_RAMP_COL))
	{
		/* MA_RAMP_IN_RESULT is applied after lighting stage and the types above it to the color itself */
		if (ma->rampin_col >= MA_RAMP_IN_RESULT) {
			addcol = shi->rgb;
		}
		else {
			/* input */
			switch (ma->rampin_col) {
				case MA_RAMP_IN_ENERGY:
					GPU_link(mat, "ramp_rgbtobw", rgb, &fac);
					break;
				case MA_RAMP_IN_SHADER:
					fac = is;
					break;
				case MA_RAMP_IN_NOR:
					GPU_link(mat, "vec_math_dot", shi->view, shi->vn, &tmp, &fac);
					break;
				default:
					GPU_link(mat, "set_value_zero", &fac);
					break;
			}

			/* colorband + blend */
			BKE_colorband_eval_blend(mat, ma->ramp_col, fac, ma->rampfac_col, ma->rampblend_col, shi->rgb, &addcol);
		}
	}
	else
		addcol = shi->rgb;

	/* output to */
	GPU_link(mat, "shade_madd", *r_diff, rgb, addcol, r_diff);
}

static void ramp_spec_result(GPUShadeInput *shi, GPUNodeLink **spec)
{
	Material *ma = shi->mat;
	GPUMaterial *mat = shi->gpumat;

	if (!(mat->scene->gm.flag & GAME_GLSL_NO_RAMPS) &&
	    ma->ramp_spec && (ma->rampin_spec >= MA_RAMP_IN_RESULT))
	{
		GPUNodeLink* fac;

		switch (ma->rampin_spec) {
			case MA_RAMP_IN_RESULT:
				GPU_link(mat, "ramp_rgbtobw", *spec, &fac);
				break;
			case MA_RAMP_IN_ALBEDO_R:
				GPU_link(mat, "mtex_red_from_col", *spec, &fac);
				break;
			case MA_RAMP_IN_ALBEDO_G:
				GPU_link(mat, "mtex_green_from_col", *spec, &fac);
				break;
			case MA_RAMP_IN_ALBEDO_B:
				GPU_link(mat, "mtex_blue_from_col", *spec, &fac);
				break;
			default:
				GPU_link(mat, "set_value_zero", &fac);
				break;
		}

		/* colorband + blend */
		BKE_colorband_eval_blend(mat, ma->ramp_spec, fac, ma->rampfac_spec, ma->rampblend_spec, *spec, spec);
	}
}

static void do_specular_ramp(GPUShadeInput *shi, GPUNodeLink *is, GPUNodeLink *t, GPUNodeLink **spec)
{
	Material *ma = shi->mat;
	GPUMaterial *mat = shi->gpumat;
	GPUNodeLink *fac, *tmp;

	*spec = shi->specrgb;

	/* MA_RAMP_IN_RESULT and the types above it are exception */
	if (ma->ramp_spec && (ma->rampin_spec < MA_RAMP_IN_RESULT)) {

		/* input */
		switch (ma->rampin_spec) {
			case MA_RAMP_IN_ENERGY:
				fac = t;
				break;
			case MA_RAMP_IN_SHADER:
				fac = is;
				break;
			case MA_RAMP_IN_NOR:
				GPU_link(mat, "vec_math_dot", shi->view, shi->vn, &tmp, &fac);
				break;
			default:
				GPU_link(mat, "set_value_zero", &fac);
				break;
		}

		/* colorband + blend */
		BKE_colorband_eval_blend(mat, ma->ramp_spec, fac, ma->rampfac_spec, ma->rampblend_spec, *spec, spec);
	}
}

static void add_user_list(ListBase *list, void *data)
{
	LinkData *link = MEM_callocN(sizeof(LinkData), "GPULinkData");
	link->data = data;
	BLI_addtail(list, link);
}

static void shade_light_textures(GPUMaterial *mat, GPULamp *lamp, GPUNodeLink **rgb, GPUShadeInput *shi)
{
	for (int i = 0; i < MAX_MTEX; ++i) {
		MTex *mtex = lamp->la->mtex[i];

		if (mtex && mtex->tex && (mtex->tex->type & TEX_IMAGE) && mtex->tex->ima) {

			float one = 1.0f;
			GPUNodeLink *tex_rgb;
			if (lamp->type == LA_SUN) {
				mat->dynproperty |= DYN_LAMP_IMAT | DYN_LAMP_VEC;
				GPU_link(mat, "shade_sun_texture",
					GPU_builtin(GPU_VIEW_POSITION), GPU_dynamic_uniform(lamp->dynvec, GPU_DYNAMIC_LAMP_DYNVEC, lamp->ob),
					GPU_image(mtex->tex->ima, &mtex->tex->iuser, false), GPU_uniform(mtex->size),
					GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, mat->ma),
					GPU_dynamic_uniform((float*)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
					&tex_rgb);
				texture_rgb_blend(mat, tex_rgb, *rgb, GPU_uniform(&one), GPU_uniform(&mtex->colfac), mtex->blendtype, rgb);
			}
			if (lamp->type == LA_SPOT) {
				mat->dynproperty |= DYN_LAMP_PERSMAT;
				GPU_link(mat, "shade_light_texture",
					GPU_builtin(GPU_VIEW_POSITION),
					GPU_image(mtex->tex->ima, &mtex->tex->iuser, false), GPU_uniform(mtex->size),
					GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, mat->ma),
					GPU_dynamic_uniform((float*)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
					&tex_rgb);
				texture_rgb_blend(mat, tex_rgb, *rgb, GPU_uniform(&one), GPU_uniform(&mtex->colfac), mtex->blendtype, rgb);
			}
			else if (lamp->type == LA_LOCAL) {
				mat->dynproperty |= DYN_LAMP_CO | DYN_LAMP_IMAT;
				GPU_link(mat, "shade_local_texture",
					GPU_builtin(GPU_VIEW_POSITION), GPU_dynamic_uniform(lamp->dynco, GPU_DYNAMIC_LAMP_DYNCO, lamp->ob),
					GPU_image(mtex->tex->ima, &mtex->tex->iuser, false), GPU_uniform(mtex->size),
					GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, mat->ma),
					GPU_dynamic_uniform((float*)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
					&tex_rgb);
				texture_rgb_blend(mat, tex_rgb, *rgb, GPU_uniform(&one), GPU_uniform(&mtex->colfac), mtex->blendtype, rgb);
			}
			else if (shi && lamp->type == LA_HEMI) {
				shi->gpumat->dynproperty |= DYN_LAMP_CO;
				shi->gpumat->dynproperty |= DYN_LAMP_VEC | DYN_LAMP_IMAT;
				if (mtex->tex->type == TEX_IMAGE) {
					GPU_link(shi->gpumat, "probe_equirect_tex",
						GPU_builtin(GPU_VIEW_POSITION), shi->vn, GPU_image(mtex->tex->ima, &mtex->tex->iuser, false),
						shi->roughness_bsdf, GPU_dynamic_uniform(lamp->dynco, GPU_DYNAMIC_LAMP_DYNCO, lamp->ob),
						GPU_dynamic_uniform((float*)lamp->lampscale, GPU_DYNAMIC_LAMP_DYNSPOTSCALE, lamp->ob),
						GPU_select_uniform(&lamp->cutoff, GPU_DYNAMIC_LAMP_CUTOFF, lamp->ob, shi->gpumat->ma),
						GPU_select_uniform(&lamp->dist, GPU_DYNAMIC_LAMP_DISTANCE, lamp->ob, shi->gpumat->ma),
						GPU_dynamic_uniform((float*)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
						&tex_rgb);
				}
				else {
					if (mtex->tex->type == TEX_ENVMAP) {
						GPU_link(shi->gpumat, "probe_cube_tex",
							GPU_builtin(GPU_VIEW_POSITION), shi->vn, GPU_cube_map(mtex->tex->ima, &mtex->tex->iuser, false),
							shi->roughness_bsdf, GPU_dynamic_uniform(lamp->dynco, GPU_DYNAMIC_LAMP_DYNCO, lamp->ob),
							GPU_dynamic_uniform((float*)lamp->lampscale, GPU_DYNAMIC_LAMP_DYNSPOTSCALE, lamp->ob),
							GPU_select_uniform(&lamp->cutoff, GPU_DYNAMIC_LAMP_CUTOFF, lamp->ob, shi->gpumat->ma),
							GPU_select_uniform(&lamp->dist, GPU_DYNAMIC_LAMP_DISTANCE, lamp->ob, shi->gpumat->ma),
							GPU_dynamic_uniform((float*)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
							&tex_rgb);
					}
				}
				GPU_link(shi->gpumat, "probe_combine", shi->refcol, tex_rgb, &shi->refcol);
			}
		}
	}
}

static void shade_area_diff_texture(
    GPUMaterial *mat, GPULamp *lamp, GPUNodeLink *diag, GPUNodeLink *dist, GPUNodeLink **rgb)
{
	GPUNodeLink *tex_rgb;
	MTex *mtex;
	int i;
	float one = 1.0f;

	for (i = 0; i < MAX_MTEX; ++i) {
		mtex = lamp->la->mtex[i];

		if (mtex && mtex->tex && mtex->tex->type & TEX_IMAGE && mtex->tex->ima) {
			mat->dynproperty |= DYN_LAMP_CO | DYN_LAMP_AREAMAT;
			GPU_link(mat, "area_diff_texture",
				GPU_image(mtex->tex->ima, &mtex->tex->iuser, false),
				GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, mat->ma),
				diag, dist,
				GPU_dynamic_uniform(lamp->areasize, GPU_DYNAMIC_LAMP_DYNAREASIZE, lamp->ob),
				&tex_rgb);
			texture_rgb_blend(mat, tex_rgb, *rgb, GPU_uniform(&one), GPU_uniform(&mtex->colfac), mtex->blendtype, rgb);
		}
	}
}

static void shade_area_spec_texture(GPUMaterial *mat, GPULamp *lamp, GPUNodeLink* energy,
									GPUNodeLink *specdir, GPUNodeLink *specdist, GPUNodeLink **rgb, GPUShadeInput *shi)
{
	GPUNodeLink *tex_rgb;
	MTex *mtex;
	int i;
	float one = 1.0f;

	for (i = 0; i < MAX_MTEX; ++i) {
		mtex = lamp->la->mtex[i];

		if (mtex && mtex->tex && mtex->tex->type & TEX_IMAGE && mtex->tex->ima) {
			mat->dynproperty |= DYN_LAMP_CO | DYN_LAMP_AREAMAT;
			GPU_link(mat, "area_spec_texture",
				energy, specdir, specdist,
				GPU_image(mtex->tex->ima, &mtex->tex->iuser, false),
				GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, mat->ma),
				GPU_dynamic_uniform(lamp->areasize, GPU_DYNAMIC_LAMP_DYNAREASIZE, lamp->ob),
				shi->roughness_bsdf,
				&tex_rgb);
			texture_rgb_blend(mat, tex_rgb, *rgb, GPU_uniform(&one), GPU_uniform(&mtex->colfac), mtex->blendtype, rgb);
		}
	}
}

/* Material.retroreflection: the returned light, mixed over the normal specular of this lamp. */
static void shade_retro(GPUShadeInput *shi, GPULamp *lamp, GPUNodeLink *vn, GPUNodeLink *lv, GPUNodeLink *shadfac,
                        GPUNodeLink *visifac, GPUNodeLink *lcol, GPUNodeLink *speccol, GPUNodeLink **outcol)
{
	Material *ma = shi->mat;
	GPUMaterial *mat = shi->gpumat;
	GPUNodeLink *fac, *t;

	if (lamp->type == LA_AREA)
		return;

	GPU_link(mat, "shade_retro_lobe", vn, lv, shi->view,
	         GPU_dynamic_uniform(&ma->retroreflect_angle, GPU_DYNAMIC_NONE, NULL), &fac);
	GPU_link(mat, "shade_spec_t", shadfac, visifac, fac, &t);
	GPU_link(mat, "shade_retro_mix", *outcol, t, lcol, speccol, shi->rgb,
	         GPU_dynamic_uniform(&ma->retroreflect, GPU_DYNAMIC_NONE, NULL), outcol);
}

static void shade_one_light(GPUShadeInput *shi, GPUShadeResult *shr, GPULamp *lamp)
{
	Material *ma = shi->mat;
	GPUMaterial *mat = shi->gpumat;
	GPUNodeLink *lv, *dist, *is, *inp, *i;
	GPUNodeLink *adiag, *anear, *adist;
	GPUNodeLink *outcol, *specfac, *t, *shadfac = NULL, *lcol, *col, *energy;
	float one = 1.0f;

	if ((lamp->mode & LA_ONLYSHADOW) && !(ma->mode & MA_SHADOW))
		return;

	GPUNodeLink *vn = shi->vn;
	GPUNodeLink *view = shi->view;

	/* Retroreflection: a lobe around the lamp-to-eye angle, so it peaks when the lamp is next to the camera,
	 * mixed over the normal specular. Area lamps keep only the normal one. */
	const bool retro = (ma->retroreflect > 0.0f);

	if (lamp->type == LA_AREA) {
		GPU_link(mat, "lamp_area",
			GPU_dynamic_uniform(lamp->dynarearight, GPU_DYNAMIC_LAMP_DYNAREARIGHT, lamp->ob),
			GPU_dynamic_uniform(lamp->dynareaup, GPU_DYNAMIC_LAMP_DYNAREAUP, lamp->ob),
			GPU_dynamic_uniform(lamp->dynvec, GPU_DYNAMIC_LAMP_DYNVEC, lamp->ob),
			GPU_dynamic_uniform(lamp->dynco, GPU_DYNAMIC_LAMP_DYNCO, lamp->ob),
			GPU_dynamic_uniform(lamp->areasize, GPU_DYNAMIC_LAMP_DYNAREASIZE, lamp->ob),
			GPU_builtin(GPU_VIEW_POSITION),
			&adiag, &anear, &adist);
	}

	GPUNodeLink *visifac = lamp_get_visibility(mat, lamp, &lv, &dist);

#if 0
	if (ma->mode & MA_TANGENT_V)
		GPU_link(mat, "shade_tangent_v", lv, GPU_attribute(CD_TANGENT, ""), &vn);
#endif

	GPU_link(mat, "lamp_visible",
		GPU_dynamic_uniform(&lamp->dynlayer, GPU_DYNAMIC_LAMP_DYNVISI, lamp->ob),
		GPU_material_builtin(mat, GPU_OBJECT_LAY),
		GPU_dynamic_uniform(lamp->dyncol, GPU_DYNAMIC_LAMP_DYNCOL, lamp->ob),
		GPU_dynamic_uniform(&lamp->dynenergy, GPU_DYNAMIC_LAMP_DYNENERGY, lamp->ob),
		&col, &energy);

	if (lamp->type == LA_HEMI) {
		GPU_link(mat, "set_value_one", &inp);
	}
	else if (lamp->type == LA_AREA) {
		mat->dynproperty |= DYN_LAMP_VEC | DYN_LAMP_CO | DYN_LAMP_AREAMAT;

		/* Live in the editor (see GPU_material_lamp_values_live), baked in the game. */
		const bool live = GPU_material_lamp_values_live();

		GPU_link(mat, "shade_inp_area",
			GPU_builtin(GPU_VIEW_POSITION), vn,
			GPU_dynamic_uniform(lamp->dynvec, GPU_DYNAMIC_LAMP_DYNVEC, lamp->ob),
			anear, adist, visifac,
			live ? GPU_dynamic_uniform(&lamp->dist, GPU_DYNAMIC_NONE, NULL) : GPU_uniform(&lamp->dist),
			live ? GPU_dynamic_uniform(&lamp->k, GPU_DYNAMIC_NONE, NULL) : GPU_uniform(&lamp->k),
			&inp);
	}
	else {
		GPU_link(mat, "shade_inp", vn, lv, &inp);
	}

	if ((GPU_link_changed(shi->translucency) || ma->translucency != 0.0f ||
		!gpu_constant_material(ma)) && (ma->mode2 & MA_TWOSIDEDSHADOWS))
			GPU_link(mat, "shade_back_inp", vn, lv, inp, shi->translucency, &inp);

	if (lamp->mode & LA_NO_DIFF && lamp->type != LA_AREA) {
		GPU_link(mat, "set_value_zero", &is);
	}
	else {

		is = inp; /* Lambert */

		if (!(mat->scene->gm.flag & GAME_GLSL_NO_SHADERS)) {
			if (ma->diff_shader == MA_DIFF_ORENNAYAR)
				GPU_link(mat, "shade_diffuse_oren_nayar", inp, vn, lv, view,
						shi->roughness_bsdf, &is);
			else if (ma->diff_shader == MA_DIFF_TOON)
				GPU_link(mat, "shade_diffuse_toon", vn, lv, view,
						GPU_uniform(&ma->param[0]), GPU_uniform(&ma->param[1]), &is);
			else if (ma->diff_shader == MA_DIFF_MINNAERT)
				GPU_link(mat, "shade_diffuse_minnaert", inp, vn, view, GPU_uniform(&ma->darkness),
						shi->roughness_bsdf, GPU_uniform(&ma->param[0]), GPU_uniform(&ma->param[1]), &is);
			else if (ma->diff_shader == MA_DIFF_FRESNEL)
				GPU_link(mat, "shade_diffuse_fresnel", vn, lv,
						GPU_uniform(&ma->param[1]), GPU_uniform(&ma->param[0]), &is, &inp);
			else if (ma->diff_shader == MA_DIFF_LAMBERT_CUSTOM_BSDF)
				GPU_link(mat, "shade_diffuse_BSDF_Custom_Lambert", inp,
					GPU_uniform(&ma->param[0]), GPU_uniform(&ma->param[1]), &is, &inp);
			else if (ma->diff_shader == MA_DIFF_BURLEY_BSDF)
				GPU_link(mat, "shade_diffuse_BSDF_Burley", inp, vn, lv, view,
						shi->roughness_bsdf, &is);

			/* diffuse translucency and specular transmition */
			if (GPU_link_changed(shi->translucency) || ma->translucency != 0.0f ||
				GPU_link_changed(shi->alpha) || ma->alpha != 1.0f || !gpu_constant_material(ma)) {

				GPU_link(mat, "shade_translucent", is, vn, lv, view, shi->roughness_bsdf, GPU_select_uniform(&ma->roughness, GPU_DYNAMIC_MAT_TURBIDITY, ma, ma),
											shi->translucency, shi->alpha, GPU_select_uniform(&ma->refrac, GPU_DYNAMIC_MAT_IOR, ma, ma), &is);
			}
		}
	}

	if (!(mat->scene->gm.flag & GAME_GLSL_NO_SHADERS))
		if (ma->shade_flag & MA_CUBIC)
			GPU_link(mat, "shade_cubic", is, &is);

	i = is;
	GPU_link(mat, "shade_visifac", i, visifac, shi->refl, &i);

	GPU_link(mat, "set_rgb", col, &lcol);

	if (lamp->type == LA_HEMI) {
		GPU_link(mat, "shade_hemi_diffuse", GPU_dynamic_uniform(lamp->dyncol, GPU_DYNAMIC_LAMP_DYNCOL, lamp->ob),
			gpu_lamp_uniform(lamp->shadow_color), lv, shi->vn, &lcol);
	}

	if (lamp->type == LA_AREA && !(lamp->mode & LA_NO_DIFF)) {
		shade_area_diff_texture(mat, lamp, adiag, adist, &lcol);
	}
	else {
		shade_light_textures(mat, lamp, &lcol, shi);
	}
	GPU_link(mat, "shade_mul_value_v3", energy, lcol, &lcol);

#if 0
	if (ma->mode & MA_TANGENT_VN)
		GPU_link(mat, "shade_tangent_v_spec", GPU_attribute(CD_TANGENT, ""), &vn);
#endif

	/* this replaces if (i > 0.0) conditional until that is supported */
	/* done in shade_visifac now, GPU_link(mat, "mtex_value_clamp_positive", i, &i); */

	if ((ma->mode & MA_SHADOW) && GPU_lamp_has_point_shadow(lamp)) {
		if (!(mat->scene->gm.flag & GAME_GLSL_NO_SHADOWS)) {
			/* dynpersmat is view to light space for a Point (GPU_material_update_lamps). */
			float point[4] = {lamp->d, lamp->clipend, 1.0f / lamp->size, 0.0f};
			mat->dynproperty |= DYN_LAMP_PERSMAT;
			GPU_link(mat, "shadow_point_bi",
			         GPU_material_builtin(mat, GPU_VIEW_POSITION),
			         GPU_material_builtin(mat, GPU_VIEW_NORMAL),
			         GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
			         GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
			         gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias), GPU_uniform(point),
			         inp, &shadfac);
		}
		else {
			GPU_link(mat, "set_value", GPU_uniform(&one), &shadfac);
		}
	}
	else if ((ma->mode & MA_SHADOW) && GPU_lamp_has_shadow_buffer(lamp)) {
		if (!(mat->scene->gm.flag & GAME_GLSL_NO_SHADOWS)) {
			mat->dynproperty |= DYN_LAMP_PERSMAT;

			if (GPU_lamp_has_cascaded_shadow(lamp)) {
				GPULamp *cascade0 = lamp->cascade[0]; /* Medium */
				GPULamp *cascade1 = lamp->cascade[1]; /* Low */
				mat->dynproperty |= DYN_LAMP_IMAT;

				if (lamp->la->shadowmap_type == LA_SHADMAP_VARIANCE) {
					GPU_link(mat, "shadow_vsm_csm",
					         GPU_material_builtin(mat, GPU_VIEW_POSITION),
					         GPU_dynamic_texture(lamp->tex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
					         GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
					         gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->la->bleedbias),
					         GPU_dynamic_texture(cascade0->tex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
					         GPU_dynamic_uniform((float *)cascade0->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
					         gpu_lamp_uniform(&cascade0->bias), gpu_lamp_uniform(&lamp->la->bleedbias),
					         GPU_dynamic_texture(cascade1->tex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
					         GPU_dynamic_uniform((float *)cascade1->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
					         gpu_lamp_uniform(&cascade1->bias), gpu_lamp_uniform(&lamp->la->bleedbias),
					         GPU_dynamic_uniform((float *)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
					         GPU_dynamic_uniform(&lamp->cascade_reference, GPU_DYNAMIC_NONE, NULL),
					         GPU_dynamic_uniform(&lamp->cascade_split[0], GPU_DYNAMIC_NONE, NULL),
					         GPU_dynamic_uniform(&lamp->cascade_split[1], GPU_DYNAMIC_NONE, NULL),
					         GPU_dynamic_uniform(&lamp->la->shadow_frustum_size, GPU_DYNAMIC_NONE, NULL),
					         inp, &shadfac);
				}
				else {
					float twoSidedShadows = (ma->mode2 & MA_TWOSIDEDSHADOWS) ? 1.0f : 0.0f;
					float filtertype = (lamp->la->shadow_filter);
					/* PCSS in the cascades (needs samples > 1 and some Soft, like the single map). */
					float pcss[2] = {(float)lamp->la->samp, lamp->la->soft};
					if (lamp->la->shadow_filter == LA_SHADOW_FILTER_PCF_PENUMBRA) {
						filtertype = gpu_lamp_pcss(mat->scene, lamp->la) ? 4.0f : 0.0f;
					}
					GPU_link(mat, "shadow_simple_csm",
					         GPU_material_builtin(mat, GPU_VIEW_POSITION),
					         GPU_material_builtin(mat, GPU_VIEW_NORMAL),
					         GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
					         GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
					         GPU_dynamic_uniform(&lamp->bias, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&lamp->slopebias, GPU_DYNAMIC_NONE, NULL),
					         GPU_dynamic_texture(cascade0->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
					         GPU_dynamic_uniform((float *)cascade0->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
					         GPU_dynamic_uniform(&cascade0->bias, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&cascade0->slopebias, GPU_DYNAMIC_NONE, NULL),
					         GPU_dynamic_texture(cascade1->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
					         GPU_dynamic_uniform((float *)cascade1->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
					         GPU_dynamic_uniform(&cascade1->bias, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&cascade1->slopebias, GPU_DYNAMIC_NONE, NULL),
					         GPU_dynamic_uniform((float *)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
					         GPU_dynamic_uniform(&lamp->cascade_reference, GPU_DYNAMIC_NONE, NULL),
					         GPU_dynamic_uniform(&lamp->cascade_split[0], GPU_DYNAMIC_NONE, NULL),
					         GPU_dynamic_uniform(&lamp->cascade_split[1], GPU_DYNAMIC_NONE, NULL),
					         GPU_dynamic_uniform(&lamp->la->shadow_frustum_size, GPU_DYNAMIC_NONE, NULL),
					         GPU_uniform(&filtertype), GPU_uniform(pcss), GPU_uniform(&twoSidedShadows), inp, &shadfac);
				}

				/* Register the two cascade sub-lamps too, so GPU_material_update_lamps() refreshes
				 * their dynpersmat every frame (only the parent lamp is registered further down). */
				add_user_list(&mat->lamps, cascade0);
				add_user_list(&mat->lamps, cascade1);

				/* No scene-geometry tint here: Enable Debug now always shows the
				 * per-cascade camera-fit box in the 3D view (drawobject.c) instead. */
			}
			else if (lamp->la->shadowmap_type == LA_SHADMAP_VARIANCE) {
				GPU_link(mat, "shadow_vsm",
				         GPU_material_builtin(mat, GPU_VIEW_POSITION),
				         GPU_dynamic_texture(lamp->tex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
				         GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->la->bleedbias), inp, &shadfac);
			}
			else {
				float twoSidedShadows = (ma->mode2 & MA_TWOSIDEDSHADOWS) ? 1.0f : 0.0f;
				if (lamp->la->samp > 1 && lamp->la->soft >= 0.01f && (lamp->la->shadow_filter > LA_SHADOW_FILTER_DITHERING) &&
				    !gpu_lamp_pcss_dropped(mat->scene, lamp->la)) {
					float samp = lamp->la->samp;
					float samplesize = lamp->la->soft / lamp->la->shadow_frustum_size;
					if (lamp->la->shadow_filter == LA_SHADOW_FILTER_PCF) {
						GPU_link(mat, "shadow_pcf",
								 GPU_material_builtin(mat, GPU_VIEW_POSITION),
								 GPU_material_builtin(mat, GPU_VIEW_NORMAL),
								 GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
								 GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
								 gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias),
								 GPU_uniform(&samp), GPU_uniform(&samplesize), GPU_uniform(&twoSidedShadows), inp, &shadfac);
					}
					if (lamp->la->shadow_filter == LA_SHADOW_FILTER_PCF_JITTER) {
						GPU_link(mat, "shadow_pcf_jitter",
								 GPU_material_builtin(mat, GPU_VIEW_POSITION),
								 GPU_material_builtin(mat, GPU_VIEW_NORMAL),
								 GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
								 GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
								 gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias),
								 GPU_dynamic_texture(GPU_texture_global_jitter_64(), GPU_DYNAMIC_SAMPLER_2DIMAGE, NULL),
								 GPU_uniform(&samp), GPU_uniform(&samplesize), GPU_uniform(&twoSidedShadows), inp, &shadfac);
					}
					else if (lamp->la->shadow_filter == LA_SHADOW_FILTER_PCF_BAIL) {
						GPU_link(mat, "shadow_pcf_early_bail",
								 GPU_material_builtin(mat, GPU_VIEW_POSITION),
								 GPU_material_builtin(mat, GPU_VIEW_NORMAL),
								 GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
								 GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
								 gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias),
								 GPU_uniform(&samp), GPU_uniform(&samplesize), GPU_uniform(&twoSidedShadows), inp, &shadfac);
					}
					else if (lamp->la->shadow_filter == LA_SHADOW_FILTER_PCF_PENUMBRA) {
						float clip[3] = {lamp->d, lamp->clipend, (lamp->type == LA_SUN) ? 1.0f : 0.0f};
						GPU_link(mat, "shadow_pcss",
								 GPU_material_builtin(mat, GPU_VIEW_POSITION),
								 GPU_material_builtin(mat, GPU_VIEW_NORMAL),
								 GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
								 GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
								 gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias),
								 GPU_uniform(&samp), GPU_uniform(&lamp->la->soft), GPU_uniform(&samplesize), GPU_uniform(clip),
								 GPU_uniform(&twoSidedShadows), inp, &shadfac);
					}
				}
				else {
					float filtertype = (lamp->la->shadow_filter);
					GPU_link(mat, "shadow_simple",
				             GPU_material_builtin(mat, GPU_VIEW_POSITION),
							 GPU_material_builtin(mat, GPU_VIEW_NORMAL),
				             GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
				             GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob), GPU_uniform(&filtertype),
				             gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias), GPU_uniform(&twoSidedShadows), inp, &shadfac);
				}
			}

			if (lamp->type == LA_SUN && lamp->spotbl != 0.0 && GPU_lamp_has_cascaded_shadow(lamp)) {
				GPU_link(mat, "shadow_fade_csm", GPU_material_builtin(mat, GPU_VIEW_POSITION),
					GPU_select_uniform(&lamp->spotbl, GPU_DYNAMIC_LAMP_SPOTBLEND, lamp->ob, ma),
					GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
					GPU_dynamic_uniform((float *)lamp->cascade[1]->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
					GPU_dynamic_uniform(&lamp->cascade_reference, GPU_DYNAMIC_NONE, NULL), shadfac, &shadfac);
			}
			else if (lamp->type == LA_SUN && lamp->spotbl != 0.0) {
				GPU_link(mat, "shadow_fade", GPU_material_builtin(mat, GPU_VIEW_POSITION),
					GPU_select_uniform(&lamp->spotbl, GPU_DYNAMIC_LAMP_SPOTBLEND, lamp->ob, ma),
					GPU_dynamic_uniform((float*)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob), shadfac, &shadfac);
			}

			/* Colored shadows. */
			if (lamp->colortex && GPU_lamp_has_cascaded_shadow(lamp) &&
			    lamp->cascade[0]->colortex && lamp->cascade[1]->colortex)
			{
				GPULamp *cascade0 = lamp->cascade[0];
				GPULamp *cascade1 = lamp->cascade[1];
				GPU_link(mat, "shade_shadow_tint_csm", lcol,
				         GPU_material_builtin(mat, GPU_VIEW_POSITION),
				         GPU_material_builtin(mat, GPU_VIEW_NORMAL),
				         GPU_dynamic_texture(lamp->colortex, GPU_DYNAMIC_SAMPLER_2DIMAGE, NULL),
				         GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         GPU_dynamic_uniform(&lamp->bias, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&lamp->slopebias, GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_texture(cascade0->colortex, GPU_DYNAMIC_SAMPLER_2DIMAGE, NULL),
				         GPU_dynamic_uniform((float *)cascade0->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         GPU_dynamic_uniform(&cascade0->bias, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&cascade0->slopebias, GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_texture(cascade1->colortex, GPU_DYNAMIC_SAMPLER_2DIMAGE, NULL),
				         GPU_dynamic_uniform((float *)cascade1->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         GPU_dynamic_uniform(&cascade1->bias, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&cascade1->slopebias, GPU_DYNAMIC_NONE, NULL),
					         GPU_dynamic_uniform((float *)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
					         GPU_dynamic_uniform(&lamp->cascade_reference, GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_uniform(&lamp->cascade_split[0], GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_uniform(&lamp->cascade_split[1], GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_uniform(&lamp->la->shadow_frustum_size, GPU_DYNAMIC_NONE, NULL), &lcol);
			}
			else if (lamp->colortex && !GPU_lamp_has_cascaded_shadow(lamp)) {
				GPU_link(mat, "shade_shadow_tint", lcol,
				         GPU_material_builtin(mat, GPU_VIEW_POSITION),
				         GPU_material_builtin(mat, GPU_VIEW_NORMAL),
				         GPU_dynamic_texture(lamp->colortex, GPU_DYNAMIC_SAMPLER_2DIMAGE, NULL),
				         GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias), &lcol);
			}

			/* Shadows Only material (shadow catcher): keep how much this lamp is blocked. */
			if (ma->mode & MA_ONLYSHADOW) {
				GPUNodeLink *amount;
				GPU_link(mat, "shade_only_shadow_amount", shadfac, visifac, energy, &amount);
				if (shr->onlyshadow)
					GPU_link(mat, "math_max", shr->onlyshadow, amount, &shr->onlyshadow);
				else
					shr->onlyshadow = amount;
			}

			if (lamp->mode & LA_ONLYSHADOW) {
				GPUNodeLink *shadrgb;
				GPU_link(mat, "shade_only_shadow", i, shadfac, energy, gpu_lamp_uniform(lamp->shadow_color), &shadrgb);

				if (!(lamp->mode & LA_NO_DIFF)) {
					GPU_link(mat, "shade_only_shadow_diffuse", shadrgb, shi->rgb,
					         shr->diff, &shr->diff);
				}

				if (!(lamp->mode & LA_NO_SPEC)) {
					GPU_link(mat, "shade_only_shadow_specular", shadrgb, shi->specrgb,
					         shr->spec, &shr->spec);
				}

				add_user_list(&mat->lamps, lamp);
				add_user_list(&lamp->materials, shi->gpumat->ma);
				return;
			}
		}
	}
	else if ((mat->scene->gm.flag & GAME_GLSL_NO_SHADOWS) && (lamp->mode & LA_ONLYSHADOW)) {
		add_user_list(&mat->lamps, lamp);
		add_user_list(&lamp->materials, shi->gpumat->ma);
		return;
	}
	else
		GPU_link(mat, "set_value", GPU_uniform(&one), &shadfac);

	/* Subsurface scattering is diffuse light: lamps with Diffuse off do not add it. */
	if (ma->sss_flag && !(lamp->mode & LA_NO_DIFF) && !(ma->shade_flag & MA_SIMPLE_PROFILE)) {
		float lamptype = (lamp->type == LA_SUN) ? 0.0f : 1.0f;
		GPU_link(mat, "set_sss", energy, visifac, col,
			GPU_select_uniform(&ma->sss_scale, GPU_DYNAMIC_MAT_SSS_SCALE, ma, ma), GPU_select_uniform((float *)&ma->sss_radius, GPU_DYNAMIC_MAT_SSS_RADIUS, ma, ma),
			GPU_uniform(&lamptype), shi->rgb, shadfac, view, lv, vn, shr->diff, &shr->diff);
	}
			
	if (GPU_link_changed(shi->refl) || ma->ref != 0.0f || !gpu_constant_material(ma)) {
		if (!(lamp->mode & LA_NO_DIFF)) {
			GPUNodeLink *rgb;
			GPU_link(mat, "shade_mul_value", i, lcol, &rgb);
			GPU_link(mat, "mtex_value_invert", shadfac, &shadfac);
			GPU_link(mat, "mix_mult",  shadfac, rgb, gpu_lamp_uniform(lamp->shadow_color), &rgb);
			GPU_link(mat, "mtex_value_invert", shadfac, &shadfac);
			add_to_diffuse(mat, ma, shi, is, rgb, &shr->diff);
		}
	}
	
	GPUNodeLink *nonmetal; // metals do not exhibits diffuse component: refl *= 1.0 - metallic;
	GPU_link(mat, "mtex_value_invert", shi->metallic_bsdf, &nonmetal);
	GPU_link(mat, "shade_mul_value", nonmetal, shr->diff, &shr->diff);

	GPUNodeLink *specf0;
	GPU_link(mat, "fresnel_refl", shi->view, shi->vn, shi->spec, GPU_select_uniform(&ma->refrac, GPU_DYNAMIC_MAT_IOR, ma, ma), shi->roughness_bsdf, &specf0);

	if (mat->scene->gm.flag & GAME_GLSL_NO_SHADERS) {
		/* pass */
		GPU_link(mat, "shade_ggx_spec", is, vn, lv, view,
			shi->roughness_bsdf, GPU_uniform(&one), &t);
		GPU_link(mat, "shade_spec_t", shadfac, visifac, t, &t);
		GPU_link(mat, "shade_add_spec", t, lcol, shi->specrgb, shi->rgb, specf0, shi->metallic_bsdf, &outcol);
		GPU_link(mat, "shade_add_clamped", shr->spec, outcol, &shr->spec);
	}
	else if (!(lamp->mode & LA_NO_SPEC) && !(lamp->mode & LA_ONLYSHADOW) && (
		(GPU_link_changed(shi->spec) || ma->spec != 0.0f) ||
		(GPU_link_changed(shi->metallic_bsdf) || ma->metallic_bsdf != 0.0f) ||
		retro || !gpu_constant_material(ma)))
	{

		if (lamp->type == LA_HEMI) {
			GPU_link(mat, "shade_hemi_spec", GPU_dynamic_uniform(lamp->dyncol, GPU_DYNAMIC_LAMP_DYNCOL, lamp->ob),
				gpu_lamp_uniform(lamp->shadow_color), vn, lv, view, shi->roughness_bsdf, visifac, energy, &lcol, &t);
			GPU_link(mat, "shade_add_spec", t, lcol, shi->specrgb, shi->rgb, specf0, shi->metallic_bsdf, &outcol);
			if (retro)
				shade_retro(shi, lamp, vn, lv, shadfac, visifac, lcol, shi->specrgb, &outcol);
			GPU_link(mat, "shade_add_clamped", shr->spec, outcol, &shr->spec);
		}
		else if (lamp->type == LA_AREA) {
			GPUNodeLink *specdir, *specangle, *specdist;
			GPU_link(mat, "lamp_area_spec",
				GPU_dynamic_uniform(lamp->dynarearight, GPU_DYNAMIC_LAMP_DYNAREARIGHT, lamp->ob),
				GPU_dynamic_uniform(lamp->dynareaup, GPU_DYNAMIC_LAMP_DYNAREAUP, lamp->ob),
				GPU_dynamic_uniform(lamp->dynvec, GPU_DYNAMIC_LAMP_DYNVEC, lamp->ob),
				GPU_dynamic_uniform(lamp->dynco, GPU_DYNAMIC_LAMP_DYNCO, lamp->ob),
				GPU_builtin(GPU_VIEW_POSITION), vn,
				&specdir, &specangle, &specdist);

			GPU_link(mat, "shade_area_spec", specdir, specangle, specdist,
				GPU_dynamic_uniform(lamp->areasize, GPU_DYNAMIC_LAMP_DYNAREASIZE, lamp->ob),
				shi->roughness_bsdf, &specfac);
			GPU_link(mat, "math_multiply", specfac, inp, &specfac);

			shade_area_spec_texture(mat, lamp, energy, specdir, specdist, &lcol, shi);

			GPU_link(mat, "shade_spec_t", shadfac, visifac, specfac, &t);

			GPU_link(mat, "shade_add_spec", t, lcol, shi->specrgb, shi->rgb, specf0, shi->metallic_bsdf, &outcol);
			GPU_link(mat, "shade_add_clamped", shr->spec, outcol, &shr->spec);
		}
		else {
			if (ma->spec_shader == MA_SPEC_PHONG) {
				GPU_link(mat, "shade_phong_spec", inp, vn, lv, view, shi->roughness_bsdf, &specfac);
			}
			else if (ma->spec_shader == MA_SPEC_COOKTORR) {
				GPU_link(mat, "shade_cooktorr_spec", vn, lv, view, shi->roughness_bsdf, &specfac);
			}
			else if (ma->spec_shader == MA_SPEC_BLINN) {
				GPU_link(mat, "shade_blinn_spec", vn, lv, view,
					shi->spec, shi->roughness_bsdf, &specfac);
			}
			else if (ma->spec_shader == MA_SPEC_WARDISO) {
				GPU_link(mat, "shade_wardiso_spec", vn, lv, view,
					shi->roughness_bsdf, GPU_uniform(&ma->param[3]), &specfac);
			}
			else if (ma->spec_shader == MA_SPEC_GGX_BSDF) {
				GPU_link(mat, "shade_BSDF_ggx_spec", vn, lv, view,
					shi->roughness_bsdf, shi->metallic_bsdf, &specfac);
			}
			else {
				GPU_link(mat, "shade_toon_spec", vn, lv, view,
					GPU_uniform(&ma->param[2]), GPU_uniform(&ma->param[3]), &specfac);
			}

			GPU_link(mat, "shade_spec_t", shadfac, visifac, specfac, &t);

			if (ma->mode & MA_RAMP_SPEC) {
				GPUNodeLink *spec;
				do_specular_ramp(shi, specfac, t, &spec);
				GPU_link(mat, "shade_add_spec", t, lcol, spec, shi->rgb, specf0, shi->metallic_bsdf, &outcol);
				if (retro)
					shade_retro(shi, lamp, vn, lv, shadfac, visifac, lcol, spec, &outcol);
				GPU_link(mat, "shade_add_clamped", shr->spec, outcol, &shr->spec);
			}
			else {
				GPU_link(mat, "shade_add_spec", t, lcol, shi->specrgb, shi->rgb, specf0, shi->metallic_bsdf, &outcol);
				if (retro)
					shade_retro(shi, lamp, vn, lv, shadfac, visifac, lcol, shi->specrgb, &outcol);
				GPU_link(mat, "shade_add_clamped", shr->spec, outcol, &shr->spec);
			}
		}
	}

	add_user_list(&mat->lamps, lamp);
	add_user_list(&lamp->materials, shi->gpumat->ma);
}

static void material_lights(GPUShadeInput *shi, GPUShadeResult *shr)
{
	Base *base;
	Scene *sce_iter;

	if (shi->gpumat->preview_no_lights) {
		return;
	}

	for (SETLOOPER(shi->gpumat->scene, sce_iter, base)) {
		Object *ob = base->object;

		if (ob->type == OB_LAMP) {
			GPULamp *lamp = GPU_lamp_from_blender(shi->gpumat->scene, ob, NULL);
			if (lamp)
				shade_one_light(shi, shr, lamp);
		}

		if (ob->transflag & OB_DUPLI) {
			ListBase *lb = object_duplilist(G.main, G.main->eval_ctx, shi->gpumat->scene, ob);

			for (DupliObject *dob = lb->first; dob; dob = dob->next) {
				Object *ob_iter = dob->ob;

				if (ob_iter->type == OB_LAMP) {
					float omat[4][4];
					copy_m4_m4(omat, ob_iter->obmat);
					copy_m4_m4(ob_iter->obmat, dob->mat);

					GPULamp *lamp = GPU_lamp_from_blender(shi->gpumat->scene, ob_iter, ob);
					if (lamp)
						shade_one_light(shi, shr, lamp);

					copy_m4_m4(ob_iter->obmat, omat);
				}
			}

			free_object_duplilist(lb);
		}
	}

	/* prevent only shadow lamps from producing negative colors.*/
	GPU_link(shi->gpumat, "shade_clamp_positive", shr->spec, &shr->spec);
	GPU_link(shi->gpumat, "shade_clamp_positive", shr->diff, &shr->diff);
}

static void texture_rgb_blend(
        GPUMaterial *mat, GPUNodeLink *tex, GPUNodeLink *out, GPUNodeLink *fact, GPUNodeLink *facg,
        int blendtype, GPUNodeLink **in)
{
	switch (blendtype) {
		case MTEX_BLEND:
			GPU_link(mat, "mtex_rgb_blend", out, tex, fact, facg, in);
			break;
		case MTEX_MUL:
			GPU_link(mat, "mtex_rgb_mul", out, tex, fact, facg, in);
			break;
		case MTEX_SCREEN:
			GPU_link(mat, "mtex_rgb_screen", out, tex, fact, facg, in);
			break;
		case MTEX_OVERLAY:
			GPU_link(mat, "mtex_rgb_overlay", out, tex, fact, facg, in);
			break;
		case MTEX_SUB:
			GPU_link(mat, "mtex_rgb_sub", out, tex, fact, facg, in);
			break;
		case MTEX_ADD:
			GPU_link(mat, "mtex_rgb_add", out, tex, fact, facg, in);
			break;
		case MTEX_DIV:
			GPU_link(mat, "mtex_rgb_div", out, tex, fact, facg, in);
			break;
		case MTEX_DIFF:
			GPU_link(mat, "mtex_rgb_diff", out, tex, fact, facg, in);
			break;
		case MTEX_DARK:
			GPU_link(mat, "mtex_rgb_dark", out, tex, fact, facg, in);
			break;
		case MTEX_LIGHT:
			GPU_link(mat, "mtex_rgb_light", out, tex, fact, facg, in);
			break;
		case MTEX_BLEND_HUE:
			GPU_link(mat, "mtex_rgb_hue", out, tex, fact, facg, in);
			break;
		case MTEX_BLEND_SAT:
			GPU_link(mat, "mtex_rgb_sat", out, tex, fact, facg, in);
			break;
		case MTEX_BLEND_VAL:
			GPU_link(mat, "mtex_rgb_val", out, tex, fact, facg, in);
			break;
		case MTEX_BLEND_COLOR:
			GPU_link(mat, "mtex_rgb_color", out, tex, fact, facg, in);
			break;
		case MTEX_SOFT_LIGHT:
			GPU_link(mat, "mtex_rgb_soft", out, tex, fact, facg, in);
			break;
		case MTEX_LIN_LIGHT:
			GPU_link(mat, "mtex_rgb_linear", out, tex, fact, facg, in);
			break;
		default:
			GPU_link(mat, "set_rgb_zero", &in);
			break;
	}
}

static void texture_value_blend(
        GPUMaterial *mat, GPUNodeLink *tex, GPUNodeLink *out, GPUNodeLink *fact, GPUNodeLink *facg,
        int blendtype, GPUNodeLink **in)
{
	switch (blendtype) {
		case MTEX_BLEND:
			GPU_link(mat, "mtex_value_blend", out, tex, fact, facg, in);
			break;
		case MTEX_MUL:
			GPU_link(mat, "mtex_value_mul", out, tex, fact, facg, in);
			break;
		case MTEX_SCREEN:
			GPU_link(mat, "mtex_value_screen", out, tex, fact, facg, in);
			break;
		case MTEX_SUB:
			GPU_link(mat, "mtex_value_sub", out, tex, fact, facg, in);
			break;
		case MTEX_ADD:
			GPU_link(mat, "mtex_value_add", out, tex, fact, facg, in);
			break;
		case MTEX_DIV:
			GPU_link(mat, "mtex_value_div", out, tex, fact, facg, in);
			break;
		case MTEX_DIFF:
			GPU_link(mat, "mtex_value_diff", out, tex, fact, facg, in);
			break;
		case MTEX_DARK:
			GPU_link(mat, "mtex_value_dark", out, tex, fact, facg, in);
			break;
		case MTEX_LIGHT:
			GPU_link(mat, "mtex_value_light", out, tex, fact, facg, in);
			break;
		default:
			GPU_link(mat, "set_value_zero", &in);
			break;
	}
}

/* IMAGE_ARRAY (Range Engine 1.8). The first enabled image is the base; each later image is
 * blended over the result by the stencil layer that follows it, read with the slot's raw UV
 * (the slot transform scales only the images). A texture with array_source (normal, ORM)
 * keeps its own images and takes the stencils from the source, matched by image order.
 * Returns NULL when there is no image to sample. */
static GPUNodeLink *gpu_tex_array_color(GPUMaterial *mat, Material *ma, MTex *mtex, Tex *tex,
                                        GPUNodeLink *texco, GPUNodeLink *stencilco)
{
	enum { ARRAY_MAX = 16 };
	Image *images[ARRAY_MAX] = {NULL}; /* by image order; NULL when disabled */
	Image *stencils[ARRAY_MAX] = {NULL};
	int tot = 0, first = -1;

	for (TexArrayLayer *layer = tex->array_layers.first; layer && tot < ARRAY_MAX; layer = layer->next) {
		if (layer->is_stencil)
			continue;
		if (!layer->disabled && layer->image) {
			images[tot] = layer->image;
			if (first < 0)
				first = tot;
		}
		tot++;
	}
	if (first < 0)
		return NULL;

	/* stencil n belongs to the n-th image of the source (enabled or not, so the order matches) */
	const Tex *src = tex->array_source ? tex->array_source : tex;
	int index = -1;
	for (TexArrayLayer *layer = src->array_layers.first; layer; layer = layer->next) {
		if (!layer->is_stencil) {
			if (++index >= ARRAY_MAX)
				break;
		}
		else if (index >= 0 && !layer->disabled && layer->image) {
			stencils[index] = layer->image;
		}
	}

	const bool is_data = (tex->imaflag & TEX_NORMALMAP) != 0;
	/* A uniform link is freed by the GPU_link that takes it: each sample needs its own. */
	GPUNodeLink *color, *value;
	GPU_link(mat, "mtex_image", texco, GPU_image(images[first], &tex->iuser, is_data),
	         GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma), &value, &color);

	for (int i = first + 1; i < tot; i++) {
		if (!images[i] || !stencils[i])
			continue; /* without a stencil the image has no area to cover */
		GPUNodeLink *layer_color;
		GPU_link(mat, "mtex_image", texco, GPU_image(images[i], &tex->iuser, is_data),
		         GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma), &value, &layer_color);
		GPU_link(mat, "mtex_array_blend", color, layer_color, stencilco,
		         GPU_image(stencils[i], &tex->iuser, true), &color);
	}
	return color;
}

static void do_material_tex(GPUShadeInput *shi)
{
	Material *ma = shi->mat;
	GPUMaterial *mat = shi->gpumat;
	MTex *mtex;
	MTex *room = NULL; /* last Interior slot that is a room box */
	Tex *tex;
	GPUNodeLink *texco, *tin, *trgb, *tnor, *tcol, *stencil, *tnorfac, *tangent;
	GPUNodeLink *texco_norm, *texco_orco, *texco_object, *texco_tangent;
	GPUNodeLink *texco_global, *texco_uv = NULL;
	GPUNodeLink *newnor, *orn;
	float one = 1.0f;
	GPUNodeLink *parco = NULL;
	int rgbnor, talpha;
	bool init_done = false;
	float discard;
	int tex_nr;
	int iBumpSpacePrev = 0; /* Not necessary, quieting gcc warning. */
	GPUNodeLink *vNorg, *vNacc, *fPrevMagnitude;
	int iFirstTimeNMap = 1;
	bool found_deriv_map = false;

	GPU_link(mat, "set_value", GPU_uniform(&one), &stencil);

	GPU_link(mat, "texco_norm", GPU_material_builtin(mat, GPU_VIEW_NORMAL), &texco_norm);
	GPU_link(mat, "texco_orco", GPU_attribute(CD_ORCO, ""), &texco_orco);
	GPU_link(mat, "texco_object", GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX),
		GPU_material_builtin(mat, GPU_INVERSE_OBJECT_MATRIX), GPU_material_builtin(mat, GPU_VIEW_POSITION), &texco_object);
	GPU_link(mat, "texco_tangent", GPU_attribute(CD_TANGENT, ""), &texco_tangent);
	GPU_link(mat, "texco_global", GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX),
		GPU_material_builtin(mat, GPU_VIEW_POSITION), &texco_global);

	orn = texco_norm;
	
	/* find parallax texco (parco) */
	for (tex_nr = 0; tex_nr < MAX_MTEX; tex_nr++) {
		/* separate tex switching */
		if (ma->septex & (1 << tex_nr)) continue;
		if (ma->mtex[tex_nr]) {
			mtex = ma->mtex[tex_nr];
			tex = mtex->tex;

			if (tex == NULL || !(mtex->mapto & MAP_PARALLAX)) {
				continue;
			}

			tangent = GPU_attribute(CD_TANGENT, "");
			if (!gpu_constant_texture_uv(ma) || (mtex->rot != 0.0f)) {
				GPU_link(mat, "mtex_tangent_rotate", tangent, orn,
					GPU_select_uniform(&mtex->rot, GPU_DYNAMIC_TEX_UVROTATION, NULL, ma),
					&tangent);
			}

			GPU_link(mat, "texco_uv", GPU_attribute(CD_MTFACE, mtex->uvname), &texco_uv);
			texco = texco_uv;

			if (!gpu_constant_texture_uv(ma) ||
				((mtex->size[0] != 1.0f || mtex->size[1] != 1.0f || mtex->size[2] != 1.0f) ||
				(mtex->ofs[0] == 0.0f || mtex->ofs[1] == 0.0f) ||
				(mtex->rot != 0.0f)))
			{
				GPU_link(mat, "mtex_mapping_transform", texco,
						GPU_select_uniform(&mtex->rot, GPU_DYNAMIC_TEX_UVROTATION, NULL, ma),
						GPU_select_uniform(mtex->ofs, GPU_DYNAMIC_TEX_UVOFFSET, NULL, ma),
						GPU_select_uniform(mtex->size, GPU_DYNAMIC_TEX_UVSIZE, NULL, ma),
						&texco);
			}

			discard = (mtex->parflag & MTEX_DISCARD_AT_EDGES) != 0 ? 1.0f : 0.0f;
			float comp = mtex->parallaxcomp;
			GPU_link(mat, "mtex_parallax", texco,
					 GPU_material_builtin(mat, GPU_VIEW_POSITION), tangent, orn,
					 GPU_image(tex->ima, &tex->iuser, false),
					 GPU_select_uniform(&mtex->parallaxsteps, GPU_DYNAMIC_TEX_PARALLAXSTEP, NULL, ma),
					 GPU_select_uniform(&mtex->parallaxbumpsc, GPU_DYNAMIC_TEX_PARALLAXBUMP, NULL, ma),
					 GPU_select_uniform(mtex->size, GPU_DYNAMIC_TEX_UVSIZE, NULL, ma),
					 GPU_uniform(&discard),
					 GPU_uniform(&comp),
					 &parco);

			// only one parallax per material.
			break;
		}
	}

	/* Multiple Decals */
	/* We lock the loop with tex_nr-- when decals_loop is active, we allocate the objects of the
	 * group in decal_objects and pass it with current_decal to each one, when it finishes we release
	 * decals_loop and let the texture loop continue. */
	int current_decal = 0;
	int decals_tot = 0; /* Total of object decals */
	bool decals_loop = false; /* Can lock the texture loop */
	Object **decal_objects = NULL;

	/* go over texture slots */
	for (tex_nr = 0; tex_nr < MAX_MTEX; tex_nr++) {
		/* separate tex switching */
		if (ma->septex & (1 << tex_nr)) continue;

		if (ma->mtex[tex_nr]) {
			mtex = ma->mtex[tex_nr];
			bool use_parallax = (mtex->texflag & MTEX_PARALLAX_UV) || (mtex->mapto & MAP_PARALLAX);

			tex = mtex->tex;
			if (tex == NULL) continue;

			// If use decals, we fill decal_objects and lock the for loop in this texture index.
			if (mtex->group_object_decal && !decals_loop) {
				// Get the total number of objects to start using as decals.
				decals_tot = BLI_listbase_count(&mtex->group_object_decal->gobject) - 1;

				if (decals_tot > 0) {
					// Lock the loop
					decals_loop = true;
					// Allocate memory to access objects in dynamic mem.
					decal_objects = MEM_callocN(sizeof(Object) * decals_tot, "Object");

					int i = 0;
					GroupObject *go = NULL;
					for (go = mtex->group_object_decal->gobject.first; go; go = go->next) {
						decal_objects[i] = go->ob;
						i++;
					}
				}
			}

			/* which coords */ 
			     if (mtex->texco == TEXCO_ORCO)     texco = texco_orco;
			else if (mtex->texco == TEXCO_TANGENT)  texco = texco_tangent;
			else if (mtex->texco == TEXCO_STRESS)   texco = texco_global;
			else if (mtex->texco == TEXCO_NORM)     texco = orn;
			else if (mtex->texco == TEXCO_GLOB)     texco = texco_global;
			else if (mtex->texco == TEXCO_WINDOW) {
				GPU_link(mat, "texco_window", shi->vn, shi->view,
					GPU_select_uniform(&mtex->ior, GPU_DYNAMIC_TEX_IOR, NULL, ma), &texco);
			}
			else if (mtex->texco == TEXCO_REFL) {
				GPU_link(mat, "texco_refl", shi->vn, shi->view, &shi->ref);
				texco = shi->ref;
			}
			else if (mtex->texco == TEXCO_PARTICLE) {
				GPU_link(mat, "texco_frag", &shi->ref);
				texco = shi->ref;
			}
			else if (ELEM(mtex->texco, TEXCO_UV, TEXCO_INTERIOR)) {
				/* A furniture/curtain layer follows the room slot below it (UV, grid, depth, lights,
				 * mirror), so both stay aligned. Without one it uses its own values. */
				const char *uvname = mtex->uvname;
				if (mtex->texco == TEXCO_INTERIOR && tex->type == TEX_IMAGE && tex->ima) {
					if (mtex->interior_layer <= 0.0f)
						room = mtex;
					else if (room)
						uvname = room->uvname;
				}
				if (1) { //!(texco_uv && strcmp(mtex->uvname, lastuvname) == 0)) {
					GPU_link(mat, "texco_uv", GPU_attribute(CD_MTFACE, uvname), &texco_uv);
					/*lastuvname = mtex->uvname;*/ /*UNUSED*/
				}
				texco = texco_uv;
			}
			else if (mtex->texco == TEXCO_OBJECT) {
					 Object *ob = NULL;

					 /* Select which object will be used with decal. */
						  if (decals_loop) ob = decal_objects[current_decal];
					 else if (mtex->object) ob = mtex->object;
						 
					 if (ob) {
						 GPU_link(mat, "texco_object_other", GPU_material_builtin(mat, GPU_VIEW_MATRIX),
							 GPU_dynamic_uniform(&ob->obmat, GPU_DYNAMIC_OBJECT_VIEWMAT, NULL), GPU_material_builtin(mat, GPU_VIEW_POSITION), &stencil, &texco_object);
					 }
					 texco = texco_object;
			}
			else
				continue;
			
			/* Interior takes the raw UV: the slot transform defines the room grid and is applied
			 * inside mtex_interior, before the ray is traced. */
			const bool interior = (mtex->texco == TEXCO_INTERIOR) && tex->type == TEX_IMAGE && tex->ima;
			/* IMAGE_ARRAY stencils use the coordinates before the slot transform */
			GPUNodeLink *stencilco = texco;

			/*if parallax has modified uv*/
			if (use_parallax && parco && !interior) {
				texco = parco;
			}
			/* in case of uv, this would just undo a multiplication in texco_uv */
			if (!ELEM(mtex->texco, TEXCO_UV, TEXCO_INTERIOR))
				GPU_link(mat, "mtex_2d_mapping", texco, &texco);

			if (!interior && !use_parallax && (!gpu_constant_texture_uv(ma) ||
				(mtex->size[0] != 1.0f || mtex->size[1] != 1.0f || mtex->size[2] != 1.0f) ||
				(mtex->ofs[0] == 0.0f || mtex->ofs[1] == 0.0f) ||
				(mtex->rot != 0.0f)))
			{
				GPU_link(mat, "mtex_mapping_transform", texco,
						 GPU_select_uniform(&mtex->rot, GPU_DYNAMIC_TEX_UVROTATION, NULL, ma),
						 GPU_select_uniform(mtex->ofs, GPU_DYNAMIC_TEX_UVOFFSET, NULL, ma),
						 GPU_select_uniform(mtex->size, GPU_DYNAMIC_TEX_UVSIZE, NULL, ma),
						 &texco);
			}

			talpha = 0;

			if (tex && tex->type == TEX_IMAGE_ARRAY) {
				trgb = gpu_tex_array_color(mat, ma, mtex, tex, texco, stencilco);
				if (!trgb)
					continue;
				GPU_link(mat, "set_value_one", &tin);
				rgbnor = TEX_RGB;
			}
			else if (tex && tex->ima &&
				((tex->type == TEX_IMAGE) ||
					((tex->type == TEX_ENVMAP) && (mtex->texco == TEXCO_REFL || mtex->texco == TEXCO_WINDOW))))
			{
				if (tex->type == TEX_IMAGE) {
					if (interior) {
						MTex *base = (mtex->interior_layer > 0.0f && room) ? room : mtex;
						GPU_link(mat, "mtex_interior", texco,
							GPU_select_uniform(&base->rot, GPU_DYNAMIC_TEX_UVROTATION, NULL, ma),
							GPU_select_uniform(base->ofs, GPU_DYNAMIC_TEX_UVOFFSET, NULL, ma),
							GPU_select_uniform(base->size, GPU_DYNAMIC_TEX_UVSIZE, NULL, ma),
							GPU_material_builtin(mat, GPU_VIEW_POSITION), shi->view,
							GPU_uniform(&base->interior_depth), GPU_uniform(mtex->interior_atlas),
							GPU_uniform(&mtex->interior_layer),
							GPU_image(tex->ima, &tex->iuser, false),
							GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma), &tin, &trgb);
					}
					else if (mtex->texco == TEXCO_STRESS) {
						GPU_link(mat, "node_tex_image_box", texco_global, texco_orco, GPU_image(tex->ima, &tex->iuser, false),
							GPU_select_uniform(&mtex->refrratio, GPU_DYNAMIC_TEX_REFRRATIO, NULL, ma), &trgb, &tin);
					}
					else {
						GPU_link(mat, "mtex_image", texco, GPU_image(tex->ima, &tex->iuser, false),
							GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma), &tin, &trgb);
					}
				}
				else if (tex->type == TEX_ENVMAP) {
					if (tex->env->type == ENV_PLANE) {
						GPU_link(mat, "mtex_image_refl",
							GPU_material_builtin(mat, GPU_VIEW_POSITION),
							GPU_material_builtin(mat, GPU_CAMERA_TEXCO_FACTORS),
							GPU_image(tex->ima, &tex->iuser, false),
							GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma),
							GPU_material_builtin(mat, GPU_OBJECT_MATRIX),
							GPU_material_builtin(mat, GPU_VIEW_MATRIX),
							shi->view, shi->vn, &tin, &trgb);
					}
					else if (tex->env->type == ENV_CUBE) {
						if (mtex->texco == TEXCO_WINDOW) {
							GPU_link(mat, "mtex_cube_map_refr",
								GPU_cube_map(tex->ima, &tex->iuser, false), shi->view, shi->vn,
								GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma),
								GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX),
								GPU_select_uniform(&mtex->ior, GPU_DYNAMIC_TEX_IOR, NULL, ma),
								&tin, &trgb);
						}
						else if (mtex->texco == TEXCO_REFL) {
							GPU_link(mat, "mtex_cube_map_refl",
								GPU_cube_map(tex->ima, &tex->iuser, false), shi->view, shi->vn,
								GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma),
								GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX),
								&tin, &trgb);
						}
					}
				}
				rgbnor = TEX_RGB;

				talpha = ((tex->imaflag & TEX_USEALPHA) && tex->ima && (tex->ima->flag & IMA_IGNORE_ALPHA) == 0);
				/* A realtime environment map's alpha is whatever the reflected objects wrote (an Alpha
				 * Clip leaf keeps its texture alpha 0.5-1), not transparency: used as the blend factor
				 * it mixed the material color into the reflection (light outline on cutout edges). */
				if (tex->type == TEX_ENVMAP && tex->env->stype == ENV_REALT) {
					talpha = 0;
				}
				/* Outside the card a layer must not paint, whatever the image alpha options say. */
				if (mtex->texco == TEXCO_INTERIOR && mtex->interior_layer > 0.0f) {
					talpha = 1;
				}
			}
			else if (tex && (tex->type == TEX_WOOD))
			{
				/*GPU_link(mat, "texture_wood_sin", texco, &tin, &trgb, &tnor);*/

				float isnoise = 0.0; float wtype = 0.0; float wprofile = 0.0;

				if ((tex->stype == TEX_BANDNOISE) || (tex->stype == TEX_RINGNOISE)) isnoise = tex->noisesize;
				
				if ((tex->stype == TEX_BAND) || (tex->stype == TEX_BANDNOISE)) { wtype = 0.0; }
				else if ((tex->stype == TEX_RING) || (tex->stype == TEX_RINGNOISE)) { wtype = 1.0; }
				
				if (tex->stype == TEX_SIN) { wprofile = 0.0; }
				else if (tex->stype == TEX_SAW) { wprofile = 1.0; }

				GPU_link(mat, "node_tex_wave", texco, GPU_uniform(&one),
					GPU_uniform(&tex->turbul),		// distortion
					GPU_uniform(&tex->mg_octaves),  // detail
					GPU_uniform(&isnoise),			// detail_scale
					GPU_uniform(&wtype),			// wave_type
					GPU_uniform(&wprofile),			// wave_profile
					&trgb, &tin);
				rgbnor = TEX_RGB;
			}
			else if (tex && (tex->type == TEX_MAGIC))
			{
				float noisedepth = (float)tex->noisedepth;
				GPU_link(mat, "node_tex_magic", texco, GPU_uniform(&one),
					GPU_uniform(&tex->turbul), GPU_uniform(&noisedepth), &trgb, &tin);
				rgbnor = TEX_RGB;
			}
			else if (tex && (tex->type == TEX_NOISE))
			{
				GPU_link(mat, "texture_noise", texco, &tin, &trgb, &orn);
				rgbnor = TEX_RGB;
			}
			else if (tex && (tex->type == TEX_VORONOI))
			{
				float coltype = (float)tex->vn_coltype;
				GPU_link(mat, "node_tex_voronoi", texco, GPU_uniform(&one),
					GPU_uniform(&tex->vn_w1), GPU_uniform(&coltype), &trgb, &tin);
				rgbnor = TEX_RGB;
			}
			else if (tex && (tex->type == TEX_MUSGRAVE))
			{
				float mtype = 0.0f;
				if (tex->stype == TEX_MFRACTAL)		 mtype = 0.0f;
				else if (tex->stype == TEX_FBM)		 mtype = 1.0f;
				else if (tex->stype == TEX_HYBRIDMF) mtype = 2.0f;
				else if (tex->stype == TEX_RIDGEDMF) mtype = 3.0f;
				else if (tex->stype == TEX_HTERRAIN) mtype = 4.0f;

				GPU_link(mat, "node_tex_musgrave", texco,
					GPU_uniform(&tex->ns_outscale),  // scale
					GPU_uniform(&tex->mg_octaves),   // detail
					GPU_uniform(&tex->mg_H),         // dimension
					GPU_uniform(&tex->mg_lacunarity),// lacunarity
					GPU_uniform(&tex->mg_offset),    // offset
					GPU_uniform(&tex->mg_gain),      // gain
					GPU_uniform(&mtype),			 // type
					&trgb, &tin);
				rgbnor = TEX_RGB;
			}

			else if (tex && (tex->type == TEX_BLEND)){
				float stype;
				if (tex->stype == TEX_LIN)         stype = 0.0f;
				else if (tex->stype == TEX_QUAD)   stype = 1.0f;
				else if (tex->stype == TEX_EASE)   stype = 2.0f;
				else if (tex->stype == TEX_DIAG)   stype = 3.0f;
				else if (tex->stype == TEX_RAD)    stype = 4.0f;
				else if (tex->stype == TEX_HALO)   stype = 5.0f;
				else if (tex->stype == TEX_SPHERE) stype = 6.0f;

				if (tex->flag & TEX_FLIPBLEND) GPU_link(mat, "texture_flip_blend", texco, &texco);

				GPU_link(mat, "node_tex_gradient", texco,
					GPU_uniform(&stype),	// type,
					&trgb, &tin);
				rgbnor = TEX_RGB;
			}

			else if (tex && (tex->type == TEX_DISTNOISE)) {
				float noisedepth = (float)tex->noisedepth;
				//float nscale = 1.0f / tex->ns_outscale;
				GPU_link(mat, "node_tex_noise", texco, GPU_uniform(&tex->ns_outscale),
					GPU_uniform(&noisedepth), GPU_uniform(&tex->dist_amount), &trgb, &tin);
			}
			
			else {
				continue;
			}

			/* texture output */
			if ((rgbnor & TEX_RGB) && (mtex->texflag & MTEX_RGBTOINT)) {
				switch (mtex->gray_mode) {
					case TEX_R_INT: GPU_link(mat, "mtex_red_from_col", trgb, &tin);	       break;
					case TEX_G_INT: GPU_link(mat, "mtex_green_from_col", trgb, &tin);	   break;
					case TEX_B_INT: GPU_link(mat, "mtex_blue_from_col", trgb, &tin);	   break;
					case TEX_A_INT: GPU_link(mat, "mtex_alpha_from_col", trgb, &tin);	   break;
					case TEX_INTRGB: GPU_link(mat, "mtex_rgbtoint", trgb, &tin);		   break;
					default:		 GPU_link(mat, "mtex_float_from_col", trgb, &tin);	   break;
				}
				rgbnor -= TEX_RGB;
			}

			if (mtex->texflag & MTEX_NEGATIVE) {
				if (rgbnor & TEX_RGB)
					GPU_link(mat, "mtex_rgb_invert", trgb, &trgb);
				else
					GPU_link(mat, "mtex_value_invert", tin, &tin);
			}

			if (mtex->texflag & MTEX_STENCIL) {
				if (rgbnor & TEX_RGB)
					GPU_link(mat, "mtex_rgb_stencil", stencil, trgb, &stencil, &trgb);
				else
					GPU_link(mat, "mtex_value_stencil", stencil, tin, &stencil, &tin);
			}

			/* mapping */
			if (mtex->mapto & (MAP_COL | MAP_COLSPEC | MAP_COLMIR | MAP_EMIT)) {
				/* stencil maps on the texture control slider, not texture intensity value */
				if ((rgbnor & TEX_RGB) == 0) {
					GPU_link(mat, "set_rgb", GPU_uniform(&mtex->r), &tcol);
				}
				else {
					GPU_link(mat, "set_rgba", trgb, &tcol);

					/* A layer card is cut by its own alpha: Alpha mapping and Negate Alpha would paint
					 * outside it. */
					const bool card = interior && mtex->interior_layer > 0.0f;

					if (card)
						GPU_link(mat, "mtex_alpha_from_col", trgb, &tin);
					else if (mtex->mapto & MAP_ALPHA)
						GPU_link(mat, "set_value", stencil, &tin);
					else if (talpha)
						GPU_link(mat, "mtex_alpha_from_col", trgb, &tin);
					else if (tex->imaflag & TEX_CALCALPHA)
						GPU_link(mat, "mtex_rgb_to_value", trgb, &tin);
					else
						GPU_link(mat, "set_value_one", &tin);

					if ((tex->flag & TEX_NEGALPHA) && !card)
						GPU_link(mat, "mtex_value_invert", tin, &tin);
				}

				if (ELEM(tex->type, TEX_IMAGE, TEX_IMAGE_ARRAY) ||
				    ((tex->type == TEX_ENVMAP) && (mtex->texco == TEXCO_REFL)))
				{
					if (GPU_material_do_color_management(mat)) {
						GPU_link(mat, "srgb_to_linearrgb", tcol, &tcol);
					}
				}

				if ((mtex->texco == TEXCO_REFL || mtex->texco == TEXCO_WINDOW) && mtex->refrratio != 0.0f) {
					GPU_link(mat, "shade_fresnel_fac", shi->view, shi->vn,
						GPU_select_uniform(&mtex->refrratio, GPU_DYNAMIC_TEX_REFRRATIO, NULL, ma), tin, &tin);
				}

				if (mtex->mapto & MAP_COL) {
					GPUNodeLink *colfac;

					if (mtex->colfac == 1.0f && gpu_constant_texture(ma)) colfac = stencil;
					else GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->colfac, GPU_DYNAMIC_TEX_COLFAC, NULL, ma), stencil, &colfac);

					texture_rgb_blend(mat, tcol, shi->rgb, tin, colfac, mtex->blendtype, &shi->rgb);
					// emit RGB
					texture_rgb_blend(mat, tcol, shi->rgb, tin, colfac, mtex->blendtype, &shi->emitrgb);
				}

				if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && (mtex->mapto & MAP_COLSPEC)) {
					GPUNodeLink *colspecfac;

					if (mtex->colspecfac == 1.0f && gpu_constant_texture(ma)) colspecfac = stencil;
					else GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->colspecfac, GPU_DYNAMIC_TEX_SPECFAC, NULL, ma), stencil, &colspecfac);

					texture_rgb_blend(mat, tcol, shi->specrgb, tin, colspecfac, mtex->blendtype, &shi->specrgb);
				}

				if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && (mtex->mapto & MAP_EMIT)) {
					GPUNodeLink* colemitfac;

					if (mtex->colemitfac == 1.0f && gpu_constant_texture(ma)) colemitfac = stencil;
					else GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->colemitfac, GPU_DYNAMIC_TEX_SPECFAC, NULL, ma), stencil, &colemitfac);

					texture_rgb_blend(mat, tcol, shi->emitrgb, tin, colemitfac, mtex->blendtype, &shi->emitrgb);
				}

				if (mtex->mapto & MAP_COLMIR) {
					GPUNodeLink *colmirfac;

					if (mtex->mirrfac == 1.0f && gpu_constant_texture(ma)) colmirfac = stencil;
					else GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->mirrfac, GPU_DYNAMIC_TEX_MIRROR, NULL, ma), stencil, &colmirfac);

					/* exception for envmap only */
					if (tex->type == TEX_ENVMAP && mtex->blendtype == MTEX_BLEND) {
						GPU_link(mat, "mtex_mirror", tcol, shi->refcol, tin, colmirfac, &shi->refcol);
					}
					else
						texture_rgb_blend(mat, tcol, shi->mir, tin, colmirfac, mtex->blendtype, &shi->mir);
				}
			}

			/* Interior has no normal mapping: it would sample the flat UV, ignoring walls and cards. */
			if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && (mtex->mapto & MAP_NORM) && !interior) {
				const bool array_normal = tex->type == TEX_IMAGE_ARRAY && (tex->imaflag & TEX_NORMALMAP);
				if (tex->type == TEX_IMAGE || array_normal) {
					found_deriv_map = !array_normal && (tex->imaflag & TEX_DERIVATIVEMAP);

					if (tex->imaflag & TEX_NORMALMAP) {
						/* normalmap image */
						if (array_normal)
							GPU_link(mat, "mtex_normal_from_color", trgb, &tnor);
						else
							GPU_link(mat, "mtex_normal", texco, GPU_image(tex->ima, &tex->iuser, true),
									 GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma), &tnor);

						if (mtex->norfac < 0.0f)
							GPU_link(mat, "mtex_negate_texnormal", tnor, &tnor);

						if (mtex->normapspace == MTEX_NSPACE_TANGENT) {
							tangent = GPU_attribute(CD_TANGENT, "");
							if (!gpu_constant_texture_uv(ma) || (mtex->rot != 0.0f)) {
								GPU_link(mat, "mtex_tangent_rotate", tangent, orn,
										GPU_select_uniform(&mtex->rot, GPU_DYNAMIC_TEX_UVROTATION, NULL, ma),
										&tangent);
							}

							if (iFirstTimeNMap != 0) {
								// use unnormalized normal (this is how we bake it - closer to gamedev)
								GPUNodeLink *vNegNorm;
								GPU_link(mat, "vec_math_negate",
								         GPU_material_builtin(mat, GPU_VIEW_NORMAL), &vNegNorm);
								GPU_link(mat, "mtex_nspace_tangent",
								         tangent, vNegNorm, tnor, &newnor);
								iFirstTimeNMap = 0;
							}
							else { /* otherwise use accumulated perturbations */
								GPU_link(mat, "mtex_nspace_tangent",
								         tangent, shi->vn, tnor, &newnor);
							}
						}
						else if (mtex->normapspace == MTEX_NSPACE_OBJECT) {
							/* transform normal by object then view matrix */
							GPU_link(mat, "mtex_nspace_object", tnor, &newnor);
						}
						else if (mtex->normapspace == MTEX_NSPACE_WORLD) {
							/* transform normal by view matrix */
							GPU_link(mat, "mtex_nspace_world", GPU_material_builtin(mat, GPU_VIEW_MATRIX), tnor, &newnor);
						}
						else {
							/* no transform, normal in camera space */
							newnor = tnor;
						}

						float norfac = min_ff(fabsf(mtex->norfac), 1.0f);

						if (norfac == 1.0f && !GPU_link_changed(stencil) && gpu_constant_texture(ma)) {
							shi->vn = newnor;
						}
						else {
							tnorfac = GPU_select_uniform(&mtex->norfac, GPU_DYNAMIC_TEX_NORMAL, NULL, ma);

							if (GPU_link_changed(stencil))
								GPU_link(mat, "math_multiply", tnorfac, stencil, &tnorfac);

							GPU_link(mat, "mtex_blend_normal", tnorfac, shi->vn, newnor, &shi->vn);
						}

					}
					else if (found_deriv_map ||
					         (mtex->texflag & (MTEX_3TAP_BUMP | MTEX_5TAP_BUMP | MTEX_BICUBIC_BUMP)))
					{
						/* ntap bumpmap image */
						int iBumpSpace;
						float ima_x, ima_y;

						float imag_tspace_dimension_x = 1024.0f; /* only used for texture space variant */
						float aspect = 1.0f;

						GPUNodeLink *vR1, *vR2;
						GPUNodeLink *dBs, *dBt, *fDet;

						float hScale = 0.1f; /* compatibility adjustment factor for all bumpspace types */
						if (mtex->texflag & MTEX_BUMP_TEXTURESPACE)
							hScale = 13.0f; /* factor for scaling texspace bumps */
						else if (found_deriv_map)
							hScale = 1.0f;

						/* resolve texture resolution */
						if ((mtex->texflag & MTEX_BUMP_TEXTURESPACE) || found_deriv_map) {
							/* only the size is read: a DDS kept as blocks needs no decode */
							ImBuf *ibuf = BKE_image_acquire_ibuf_compressed(tex->ima, &tex->iuser, NULL);
							ima_x = 512.0f; ima_y = 512.0f; /* prevent calling textureSize, glsl 1.3 only */
							if (ibuf) {
								ima_x = ibuf->x;
								ima_y = ibuf->y;
								aspect = (float)ima_y / ima_x;
							}
							BKE_image_release_ibuf(tex->ima, ibuf, NULL);
						}

						/* The negate on norfac is done because the
						 * normal in the renderer points inward which corresponds
						 * to inverting the bump map. Should this ever change
						 * this negate must be removed. */
						float norfac = -hScale * mtex->norfac;
						if (found_deriv_map) {
							float fVirtDim = sqrtf(fabsf(ima_x * mtex->size[0] * ima_y * mtex->size[1]));
							norfac /= MAX2(fVirtDim, FLT_EPSILON);
						}

						tnorfac = GPU_uniform(&norfac);

						if (found_deriv_map)
							GPU_link(mat, "math_multiply", tnorfac, GPU_material_builtin(mat, GPU_AUTO_BUMPSCALE), &tnorfac);

						if (GPU_link_changed(stencil))
							GPU_link(mat, "math_multiply", tnorfac, stencil, &tnorfac);

						if (!init_done) {
							/* copy shi->vn to vNorg and vNacc, set magnitude to 1 */
							GPU_link(mat, "mtex_bump_normals_init", shi->vn, &vNorg, &vNacc, &fPrevMagnitude);
							iBumpSpacePrev = 0;
							init_done = true;
						}

						// find current bump space
						if (mtex->texflag & MTEX_BUMP_OBJECTSPACE)
							iBumpSpace = 1;
						else if (mtex->texflag & MTEX_BUMP_TEXTURESPACE)
							iBumpSpace = 2;
						else
							iBumpSpace = 4; /* ViewSpace */

						/* re-initialize if bump space changed */
						if (iBumpSpacePrev != iBumpSpace) {
							GPUNodeLink *surf_pos = GPU_material_builtin(mat, GPU_VIEW_POSITION);

							if (mtex->texflag & MTEX_BUMP_OBJECTSPACE)
								GPU_link(mat, "mtex_bump_init_objspace",
								         surf_pos, vNorg,
								         GPU_material_builtin(mat, GPU_VIEW_MATRIX),
								         GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX),
								         GPU_material_builtin(mat, GPU_OBJECT_MATRIX),
								         GPU_material_builtin(mat, GPU_INVERSE_OBJECT_MATRIX),
								         fPrevMagnitude, vNacc,
								         &fPrevMagnitude, &vNacc,
								         &vR1, &vR2, &fDet);

							else if (mtex->texflag & MTEX_BUMP_TEXTURESPACE)
								GPU_link(mat, "mtex_bump_init_texturespace",
								         surf_pos, vNorg,
								         fPrevMagnitude, vNacc,
								         &fPrevMagnitude, &vNacc,
								         &vR1, &vR2, &fDet);

							else
								GPU_link(mat, "mtex_bump_init_viewspace",
								         surf_pos, vNorg,
								         fPrevMagnitude, vNacc,
								         &fPrevMagnitude, &vNacc,
								         &vR1, &vR2, &fDet);

							iBumpSpacePrev = iBumpSpace;
						}


						if (found_deriv_map) {
							GPU_link(mat, "mtex_bump_deriv",
							         texco, GPU_image(tex->ima, &tex->iuser, true),
							         GPU_uniform(&ima_x), GPU_uniform(&ima_y), tnorfac,
									 GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma),
							         &dBs, &dBt);
						}
						else if (mtex->texflag & MTEX_3TAP_BUMP)
							GPU_link(mat, "mtex_bump_tap3",
							         texco, GPU_image(tex->ima, &tex->iuser, true), tnorfac,
									 GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma),
							         &dBs, &dBt);
						else if (mtex->texflag & MTEX_5TAP_BUMP)
							GPU_link(mat, "mtex_bump_tap5",
							         texco, GPU_image(tex->ima, &tex->iuser, true), tnorfac,
									 GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma),
							         &dBs, &dBt);
						else if (mtex->texflag & MTEX_BICUBIC_BUMP) {
							if (GPU_bicubic_bump_support()) {
								GPU_link(mat, "mtex_bump_bicubic",
								         texco, GPU_image(tex->ima, &tex->iuser, true), tnorfac,
										 GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma),
								         &dBs, &dBt);
							}
							else {
								GPU_link(mat, "mtex_bump_tap5",
								         texco, GPU_image(tex->ima, &tex->iuser, true), tnorfac,
										 GPU_select_uniform(&mtex->lodbias, GPU_DYNAMIC_TEX_LODBIAS, NULL, ma),
								         &dBs, &dBt);
							}
						}


						if (mtex->texflag & MTEX_BUMP_TEXTURESPACE) {
							float imag_tspace_dimension_y = aspect * imag_tspace_dimension_x;
							GPU_link(mat, "mtex_bump_apply_texspace",
							         fDet, dBs, dBt, vR1, vR2,
							         GPU_image(tex->ima, &tex->iuser, true), texco,
							         GPU_uniform(&imag_tspace_dimension_x),
							         GPU_uniform(&imag_tspace_dimension_y), vNacc,
							         &vNacc, &shi->vn);
						}
						else
							GPU_link(mat, "mtex_bump_apply",
							         fDet, dBs, dBt, vR1, vR2, vNacc,
							         &vNacc, &shi->vn);

					}
				}

				GPU_link(mat, "vec_math_negate", shi->vn, &orn);
			}

			if ((mtex->mapto & MAP_VARS)) {
				if (rgbnor & TEX_RGB) {
					if (talpha)
						GPU_link(mat, "mtex_alpha_from_col", trgb, &tin);
					else
						GPU_link(mat, "mtex_rgbtoint", trgb, &tin);
				}

				if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && mtex->mapto & MAP_REF) {
					GPUNodeLink *difffac;

					if (mtex->difffac == 1.0f && gpu_constant_texture(ma)) difffac = stencil;
					else GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->difffac, GPU_DYNAMIC_TEX_COLINTENS, NULL, ma), stencil, &difffac);

					if ((mtex->texflag & MTEX_ALPHAMIX) && (mtex->orm_occlusion_to & MTEX_ORM_OCC_DIFFUSE))
						GPU_link(mat, "mtex_red_from_col", trgb, &tin); // ORM occlusion

					texture_value_blend(
					        mat, GPU_uniform(&mtex->def_var), shi->refl, tin, difffac,
					        mtex->blendtype, &shi->refl);
					GPU_link(mat, "mtex_value_clamp_positive", shi->refl, &shi->refl);
				}
				if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && mtex->mapto & MAP_SPEC) {
					GPUNodeLink *specfac;

					if (mtex->specfac == 1.0f && gpu_constant_texture(ma)) specfac = stencil;
					else GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->specfac, GPU_DYNAMIC_TEX_SPECINTENS, NULL, ma), stencil, &specfac);

					if ((mtex->texflag & MTEX_ALPHAMIX) && (mtex->orm_occlusion_to & MTEX_ORM_OCC_SPECULAR))
						GPU_link(mat, "mtex_red_from_col", trgb, &tin); // ORM occlusion

					texture_value_blend(
					        mat, GPU_uniform(&mtex->def_var), shi->spec, tin, specfac,
					        mtex->blendtype, &shi->spec);
					GPU_link(mat, "mtex_value_clamp_positive", shi->spec, &shi->spec);
				}
				if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && mtex->mapto & MAP_EMIT) {
					GPUNodeLink *emitfac;

					if (mtex->emitfac == 1.0f && gpu_constant_texture(ma)) emitfac = stencil;
					else GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->emitfac, GPU_DYNAMIC_TEX_EMIT, NULL, ma), stencil, &emitfac);

					texture_value_blend(
					        mat, GPU_uniform(&mtex->def_var), shi->emit, tin, emitfac,
					        mtex->blendtype, &shi->emit);
					GPU_link(mat, "mtex_value_clamp_positive", shi->emit, &shi->emit);
				}
				if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && mtex->mapto & MAP_HAR) {
					GPUNodeLink *hardfac;

					if (mtex->hardfac == 1.0f && gpu_constant_texture(ma)) hardfac = stencil;
					else GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->hardfac, GPU_DYNAMIC_TEX_HARDNESS, NULL, ma), stencil, &hardfac);

					GPU_link(mat, "mtex_har_divide", shi->har, &shi->har);
					texture_value_blend(
					        mat, GPU_uniform(&mtex->def_var), shi->har, tin, hardfac,
					        mtex->blendtype, &shi->har);
					GPU_link(mat, "mtex_har_multiply_clamp", shi->har, &shi->har);
				}
				if (mtex->mapto & MAP_ALPHA) {
					GPUNodeLink *alphafac;

					if (mtex->alphafac == 1.0f && gpu_constant_texture(ma)) alphafac = stencil;
					else GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->alphafac, GPU_DYNAMIC_TEX_ALPHA, NULL, ma), stencil, &alphafac);

					texture_value_blend(
					        mat, GPU_uniform(&mtex->def_var), shi->alpha, tin, alphafac,
					        mtex->blendtype, &shi->alpha);
					GPU_link(mat, "mtex_value_clamp", shi->alpha, &shi->alpha);
				}
				if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && mtex->mapto & MAP_AMB) {
					GPUNodeLink *ambfac;

					if (mtex->ambfac == 1.0f) ambfac = stencil;
					else GPU_link(mat, "math_multiply", GPU_uniform(&mtex->ambfac), stencil, &ambfac);

					if ((mtex->texflag & MTEX_ALPHAMIX) && (mtex->orm_occlusion_to & MTEX_ORM_OCC_AMBIENT))
						GPU_link(mat, "mtex_red_from_col", trgb, &tin); // ORM occlusion

					texture_value_blend(
					        mat, GPU_uniform(&mtex->def_var), shi->amb, tin, ambfac,
					        mtex->blendtype, &shi->amb);
					GPU_link(mat, "mtex_value_clamp", shi->amb, &shi->amb);
				}
				if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && mtex->mapto & MAP_TRANSLU) {
					GPUNodeLink* translufac;

					if (mtex->translfac == 1.0f) translufac = stencil;
					else GPU_link(mat, "math_multiply", GPU_uniform(&mtex->translfac), stencil, &translufac);

					texture_value_blend(
						mat, GPU_uniform(&mtex->def_var), shi->translucency, tin, translufac,
						mtex->blendtype, &shi->translucency);
					GPU_link(mat, "mtex_value_clamp", shi->translucency, &shi->translucency);
				}
				if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && mtex->mapto & MAP_ROUGHNESS) {
					GPUNodeLink *roughnessfac;

					GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->roughnessfac, GPU_DYNAMIC_TEX_ROUGHNESS, NULL, ma), stencil, &roughnessfac);

					if (mtex->texflag & MTEX_ALPHAMIX) GPU_link(mat, "mtex_green_from_col", trgb, &tin); // ORM roughness

					texture_value_blend(
					        mat, GPU_uniform(&mtex->def_var), shi->roughness_bsdf, tin, roughnessfac,
					        mtex->blendtype, &shi->roughness_bsdf);
					GPU_link(mat, "mtex_value_clamp", shi->roughness_bsdf, &shi->roughness_bsdf);
				}
				if (!(mat->scene->gm.flag & GAME_GLSL_NO_EXTRA_TEX) && mtex->mapto & MAP_METALLIC) {
					GPUNodeLink *metallicfac;

					GPU_link(mat, "math_multiply", GPU_select_uniform(&mtex->metallicfac, GPU_DYNAMIC_TEX_METALLIC, NULL, ma), stencil, &metallicfac);

					if (mtex->texflag & MTEX_ALPHAMIX) GPU_link(mat, "mtex_blue_from_col", trgb, &tin); // ORM metallic

					texture_value_blend(
					        mat, GPU_uniform(&mtex->def_var), shi->metallic_bsdf, tin, metallicfac,
					        mtex->blendtype, &shi->metallic_bsdf);
					GPU_link(mat, "mtex_value_clamp", shi->metallic_bsdf, &shi->metallic_bsdf);
				}
			}
		}


		// For multiple decals, here we decide whether to repeat this loop or break it.
		if (decals_loop) {
			// All decals is done ? Break decals_loop.
			if (current_decal == decals_tot) {
				// Free the memory after use.
				for (int i = 0; i < decals_tot; i++) {
					decal_objects[i] = NULL;
				}
				MEM_freeN(decal_objects);

				current_decal = 0;
				decals_tot = 0;
				decals_loop = false;
			}
			else {
				// Make this loop again.
				current_decal++;
				tex_nr--;
			}
		}
	}
}

void GPU_shadeinput_set(GPUMaterial *mat, Material *ma, GPUShadeInput *shi)
{
	memset(shi, 0, sizeof(*shi));

	shi->gpumat = mat;
	shi->mat = ma;

	GPU_link(mat, "set_rgb", GPU_select_uniform(&ma->r, GPU_DYNAMIC_MAT_DIFFRGB, ma, ma), &shi->rgb);
	GPU_link(mat, "set_rgb", GPU_select_uniform(&ma->specr, GPU_DYNAMIC_MAT_SPECRGB, ma, ma), &shi->specrgb);
	GPU_link(mat, "set_rgb", GPU_select_uniform(&ma->mirr, GPU_DYNAMIC_MAT_MIR, ma, ma), &shi->mir);
	GPU_link(mat, "set_rgb", shi->rgb, &shi->emitrgb);
	GPU_link(mat, "shade_init_mirror", &shi->refcol);
	GPU_link(mat, "shade_norm", GPU_material_builtin(mat, GPU_VIEW_NORMAL), &shi->vn);
	GPU_link(mat, "set_value", GPU_select_uniform(&ma->alpha, GPU_DYNAMIC_MAT_ALPHA, ma, ma), &shi->alpha);
	GPU_link(mat, "set_value", GPU_select_uniform(&ma->ref, GPU_DYNAMIC_MAT_REF, ma, ma), &shi->refl);
	GPU_link(mat, "set_value", GPU_select_uniform(&ma->spec, GPU_DYNAMIC_MAT_SPEC, ma, ma), &shi->spec);
	GPU_link(mat, "set_value", GPU_select_uniform(&ma->emit, GPU_DYNAMIC_MAT_EMIT, ma, ma), &shi->emit);
	GPU_link(mat, "set_value", GPU_select_uniform(&mat->har, GPU_DYNAMIC_MAT_HARD, ma, ma), &shi->har);
	GPU_link(mat, "set_value", GPU_select_uniform(&ma->roughness_bsdf, GPU_DYNAMIC_MAT_ROUGHNESS, ma, ma), &shi->roughness_bsdf);
	GPU_link(mat, "set_value", GPU_select_uniform(&ma->metallic_bsdf, GPU_DYNAMIC_MAT_METALLIC, ma, ma), &shi->metallic_bsdf);
	GPU_link(mat, "set_value", GPU_select_uniform(&ma->amb, GPU_DYNAMIC_MAT_AMB, ma, ma), &shi->amb);
	GPU_link(mat, "set_value", GPU_select_uniform(&ma->spectra, GPU_DYNAMIC_MAT_SPECTRA, ma, ma), &shi->spectra);
	GPU_link(mat, "set_value", GPU_select_uniform(&ma->translucency, GPU_DYNAMIC_MAT_SPECTRA, ma, ma), &shi->translucency);
	GPU_link(mat, "shade_view", GPU_material_builtin(mat, GPU_VIEW_POSITION), &shi->view);
	GPU_link(mat, "vcol_attribute", GPU_attribute(CD_MCOL, ""), &shi->vcol);
	if (GPU_material_do_color_management(mat))
		GPU_link(mat, "srgb_to_linearrgb", shi->vcol, &shi->vcol);
	GPU_link(mat, "texco_refl", shi->vn, shi->view, &shi->ref);
}

void GPU_mist_update_enable(short enable)
{
	GPUWorld.mistenabled = (float)enable;
}

void GPU_mist_update_values(int type, float start, float dist, float height, float density, float inten, const float color[3])
{
	GPUWorld.mistype = (float)type;
	GPUWorld.miststart = start;
	GPUWorld.mistdistance = dist;
	GPUWorld.mistheight = height;
	GPUWorld.mistdensity = density;
	GPUWorld.mistintensity = inten;
	copy_v3_v3(GPUWorld.mistcol, color);
	GPUWorld.mistcol[3] = 1.0f;
}

void GPU_horizon_update_color(const float color[3])
{
	copy_v3_v3(GPUWorld.horicol, color);
}

/* World color (horizon) as ambient for Cycles-style BSDF nodes in GLSL */
GPUNodeLink *GPU_material_world_color(GPUMaterial *mat)
{
	return GPU_select_uniform(GPUWorld.horicol, GPU_DYNAMIC_HORIZON_COLOR, NULL, mat->ma);
}

void GPU_ambient_update_color(const float color[3])
{
	copy_v3_v3(GPUWorld.ambcol, color);
	GPUWorld.ambcol[3] = 1.0f;
}

void GPU_zenith_update_color(const float color[3])
{
	copy_v3_v3(GPUWorld.zencol, color);
}

void GPU_update_exposure_range(float exp, float range)
{
	GPUWorld.linfac = 1.0f + powf((2.0f * exp + 0.5f), -10.0f);
	GPUWorld.logfac = log((GPUWorld.linfac - 1.0f) / GPUWorld.linfac) / range;
}

#define GPU_SKY_FOLLOW_MAX 8
static GPUSkyFollow gpu_sky_follow[GPU_SKY_FOLLOW_MAX];

GPUSkyFollow *GPU_sky_texture_slot(const void *key)
{
	GPUSkyFollow *free_slot = NULL;
	for (int i = 0; i < GPU_SKY_FOLLOW_MAX; i++) {
		if (gpu_sky_follow[i].key == key)
			return &gpu_sky_follow[i];
		if (!free_slot && !gpu_sky_follow[i].key)
			free_slot = &gpu_sky_follow[i];
	}
	if (free_slot)
		free_slot->key = key;
	return free_slot;
}

void GPU_sky_texture_follow_sun(const float sun_dir[3])
{
	for (int i = 0; i < GPU_SKY_FOLLOW_MAX; i++) {
		GPUSkyFollow *slot = &gpu_sky_follow[i];
		if (slot->key && slot->compute && !equals_v3v3(slot->last_dir, sun_dir)) {
			copy_v3_v3(slot->last_dir, sun_dir);
			slot->compute(slot, sun_dir);
		}
	}
}

void GPU_update_envlight_energy(float energy)
{
	GPUWorld.envlightenergy = energy;
}

void GPU_shaderesult_set(GPUShadeInput *shi, GPUShadeResult *shr)
{
	GPUMaterial *mat = shi->gpumat;
	GPUNodeLink *mistfac;
	Material *ma = shi->mat;
	World *world = gpu_material_world(mat);
	RenderAttachment **attachments = mat->scene->gm.attachments;
	RenderData* rd = &mat->scene->r;

	mat->dynproperty |= DYN_LAMP_CO;
	memset(shr, 0, sizeof(*shr));

	if (ma->mode & MA_VERTEXCOLP)
		shi->rgb = shi->vcol;

	if (ma->mode & MA_TANGENT_V)
		GPU_link(mat, "shade_anisotropic", shi->vn, shi->view, GPU_attribute(CD_TANGENT, ""), GPU_uniform(&ma->rms), &shi->vn);

	do_material_tex(shi);
	
	if (ma->fragcode || ma->vertcode) {

		float res[2] = {
			(float)(rd->xsch * rd->size / 100.0f),
			(float)(rd->ysch * rd->size / 100.0f)
		};

		GPU_link(mat, "user_get_A", GPU_material_builtin(mat, GPU_OBJECT_INFO),
			shi->view, shi->vn, GPU_material_builtin(mat, GPU_OBCOLOR),
			shi->vcol, GPU_attribute(CD_TANGENT, ""),
			GPU_attribute(CD_MTFACE, ""), GPU_material_builtin(mat, GPU_VERTEX_ID), GPU_attribute(CD_ORCO, ""),
			GPU_uniform(res),
			&shi->view);

		GPU_link(mat, "user_get",
			GPU_material_builtin(mat, GPU_VIEW_MATRIX), GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX),
			GPU_material_builtin(mat, GPU_OBJECT_MATRIX),
			shi->rgb, shi->specrgb, shi->emitrgb,
			shi->roughness_bsdf, shi->metallic_bsdf, shi->refl, shi->spec, shi->amb,
			GPU_material_builtin(mat, GPU_TIME), GPU_select_uniform(&ma->refrac, GPU_DYNAMIC_MAT_IOR, ma, ma), shi->emit, shi->alpha,
			GPU_select_uniform(&GPUWorld.miststart, GPU_DYNAMIC_MIST_START, NULL, ma),
			GPU_select_uniform(&GPUWorld.mistdistance, GPU_DYNAMIC_MIST_DISTANCE, NULL, ma),
			GPU_select_uniform(&GPUWorld.mistype, GPU_DYNAMIC_MIST_TYPE, NULL, ma),
			GPU_select_uniform(&GPUWorld.mistintensity, GPU_DYNAMIC_MIST_INTENSITY, NULL, ma),
			GPU_select_uniform(&GPUWorld.envlightenergy, GPU_DYNAMIC_ENVLIGHT_ENERGY, NULL, ma),
			GPU_dynamic_uniform(GPUWorld.mistcol, GPU_DYNAMIC_MIST_COLOR, NULL),
			GPU_select_uniform(GPUWorld.horicol, GPU_DYNAMIC_HORIZON_COLOR, NULL, ma),
			GPU_select_uniform(GPUWorld.zencol, GPU_DYNAMIC_ZENITH_COLOR, NULL, ma),
			//GPU_dynamic_uniform(&world->nadr, GPU_DYNAMIC_NADIR_COLOR, NULL),
			GPU_select_uniform(GPUWorld.ambcol, GPU_DYNAMIC_AMBIENT_COLOR, NULL, ma),
			&shi->rgb);

		GPU_link(mat, "user_set_material", shi->rgb,
			&shi->roughness_bsdf, &shi->metallic_bsdf, &shi->spec,
			&shi->rgb, &shi->specrgb, &shi->vn);

		GPU_link(mat, "user_set_material_B", shi->view, &shi->view,
			&shi->refl, &shi->amb, &shi->emit, &shi->alpha);
	}

	/* Depth pre-pass of Clip leaves: the generated shader returns here with this alpha
	 * (gpu_codegen.c), before the lights. */
	if (GPU_material_cutout_prepass(ma)) {
		GPU_link(mat, "depth_prepass_cutout", shi->alpha, &shi->alpha);
	}

	if (ma->mode & MA_RAMP_COL && ma->rampin_col >= MA_RAMP_IN_ALBEDO_R) ramp_diffuse_result(shi, &shi->rgb);
	if (ma->mode & MA_RAMP_SPEC && ma->rampin_spec >= MA_RAMP_IN_ALBEDO_R) ramp_spec_result(shi, &shi->specrgb);

	bool shaded = false;
	if ((mat->scene->gm.flag & GAME_GLSL_NO_LIGHTS) || (ma->mode & MA_SHLESS)) {
		GPU_link(mat, "set_rgb", shi->rgb, &shr->diff);
		GPU_link(mat, "set_rgb_zero", &shr->spec);
		GPU_link(mat, "set_value", shi->alpha, &shr->alpha);
		shr->combined = shr->diff;
	}
	else {
		if (GPU_link_changed(shi->emit) || ma->emit != 0.0f || !gpu_constant_material(ma)) {
			if ((ma->mode & (MA_VERTEXCOL | MA_VERTEXCOLP)) == MA_VERTEXCOL) {
				GPU_link(mat, "shade_add", shi->vcol, shi->emitrgb, &shi->emitrgb);
			}
		}

		GPU_link(mat, "set_rgb_zero", &shr->diff);

		GPU_link(mat, "set_rgb_zero", &shr->spec);
		
		material_lights(shi, shr);

		shr->combined = shr->diff;

		GPU_link(mat, "set_value", shi->alpha, &shr->alpha);

		/* exposure correction */
		if (world && (world->exp != 0.0f || world->range != 1.0f || !(ma->constflag & MA_CONSTANT_WORLD))) {
			GPU_link(mat, "shade_exposure_correct", shr->combined,
				GPU_select_uniform(&GPUWorld.linfac, GPU_DYNAMIC_WORLD_LINFAC, NULL, ma),
				GPU_select_uniform(&GPUWorld.logfac, GPU_DYNAMIC_WORLD_LOGFAC, NULL, ma),
				&shr->combined);
			GPU_link(mat, "shade_exposure_correct", shr->spec,
				GPU_select_uniform(&GPUWorld.linfac, GPU_DYNAMIC_WORLD_LINFAC, NULL, ma),
				GPU_select_uniform(&GPUWorld.logfac, GPU_DYNAMIC_WORLD_LOGFAC, NULL, ma),
				&shr->spec);
		}

		if (ma->mode & MA_TRANSP && (ma->mode & (MA_ZTRANSP | MA_RAYTRANSP))) {
			if (GPU_link_changed(shi->spectra) || ma->spectra != 0.0f || !gpu_constant_material(ma)) {
				GPU_link(mat, "alpha_spec_correction", shr->spec, shi->spectra,
				         shi->alpha, &shr->alpha);
			}
		}

		if (ma->mode & MA_RAMP_COL && ma->rampin_col == MA_RAMP_IN_RESULT) ramp_diffuse_result(shi, &shr->combined);
		if (ma->mode & MA_RAMP_SPEC && ma->rampin_spec == MA_RAMP_IN_RESULT) ramp_spec_result(shi, &shr->spec);

		/* Energy conservation. The returned light is added on top of the diffuse color (it would replace it),
		 * so the conservation of retroreflective materials fades out as the strength goes up to 1. */
		if (ma->retroreflect > 0.0f) {
			GPUNodeLink *strength = GPU_dynamic_uniform(&ma->retroreflect, GPU_DYNAMIC_NONE, NULL);
			if (ma->shade_flag & MA_ENERGY_CONSERV)
				GPU_link(mat, "shade_retro_conserve", shr->combined, shr->spec, strength, &shr->combined);
			else
				GPU_link(mat, "shade_retro_conserve", shr->spec, shr->combined, strength, &shr->spec);
		}
		else if (ma->shade_flag & MA_ENERGY_CONSERV)
			GPU_link(mat, "shade_energy_combine", shr->combined, shr->spec, &shr->combined);
		else
			GPU_link(mat, "shade_energy_combine", shr->spec, shr->combined, &shr->spec);
		

		shaded = true;

	}

	/* environment lighting */
	if (world && !(mat->scene->gm.flag & GAME_GLSL_NO_ENV_LIGHTING) && (world->mode & WO_ENV_LIGHT) &&
		(mat->scene->r.mode & R_SHADOW) && !(ma->mode & MA_SHLESS) && !GPU_material_use_new_shading_nodes(mat))
	{
		if (((world->ao_env_energy != 0.0f) && (
			(GPU_link_changed(shi->amb) || ma->amb != 0.0f) ||
			(GPU_link_changed(shi->refl) || ma->ref != 0.0f) ||
			(GPU_link_changed(shi->metallic_bsdf) || ma->metallic_bsdf != 0.0f) ||
			(GPU_link_changed(shi->alpha) || ma->alpha != 1.0f) ||
			(GPU_link_changed(shi->spec) || ma->spec != 0.0f))) ||
			!gpu_constant_world(ma))
		{
			GPUNodeLink *mirror, *radiosity, *transmit;
			GPU_link(mat, "set_rgba_zero", &mirror);
			radiosity = mirror;
			transmit = mirror;

			if (world->aocolor == WO_AOPLAIN) {
				GPU_link(mat, "set_rgba_one", &mirror);
				float recpi = 0.318309886f;
				GPU_link(mat, "shade_mul_value", GPU_uniform(&recpi), mirror, &radiosity);
			}
			else {

				GPUNodeLink *wn, *wv, *wr;
				GPU_link(mat, "shade_world_vectors", shi->view, shi->vn,
					GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX), GPU_select_uniform(&ma->refrac, GPU_DYNAMIC_MAT_IOR, ma, ma), &wv, &wn, &wr);

				if (world->aocolor == WO_AOSKYCOL) {
					if (!(is_zero_v3(&world->horr) & is_zero_v3(&world->zenr)) || !(ma->constflag & MA_CONSTANT_WORLD)) {

						GPUNodeLink *sunDir, *sunCol, *sunEnergy, *sunSize;
						if (mat->scene->world_sun) {
							Lamp* sun = mat->scene->world_sun->data;
							GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&mat->scene->world_sun->obmat[2], GPU_DYNAMIC_WORLD_SUN_DIRECTION, NULL), &sunDir);
							GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&sun->r, GPU_DYNAMIC_WORLD_SUN_COLOR, NULL), &sunCol);
							GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&sun->energy, GPU_DYNAMIC_WORLD_SUN_ENERGY, NULL), &sunEnergy);
							GPU_link(mat, "set_value", GPU_dynamic_uniform(&world->sun_size, GPU_DYNAMIC_WORLD_SUN_SIZE, NULL), &sunSize);
						}
						else {
							/* Static: GPU_link copies the value later, after this block (stack values gave garbage constants). */
							static float sdir[3] = {0.0f, 0.0f, 1.0f}, scol[3] = {0.0f, 0.0f, 0.0f}, sunEng = 20.0f, sunsi = 0.0f;
							sunDir = GPU_uniform(sdir);
							sunCol = GPU_uniform(scol);
							sunEnergy = GPU_uniform(&sunEng);
							sunSize = GPU_uniform(&sunsi);
						}

						if (gpu_material_world(mat)->skytype & WO_SKYATMOSPHERIC) {
							float env_sky = (mat->ma->mode2 & MA_USEFULLSKY) ? 1.0f : 2.0f; // 1.0f = full sky with no stars, 2.0f = only env_sky
							GPUNodeLink *rlh, *atmo;
							gpu_world_atmosphere_links(mat, gpu_material_world(mat), &rlh, &atmo);
							/* read by the sky and the probe below: a node output can be used more than once */
							GPU_link(mat, "set_value", shi->roughness_bsdf, &shi->roughness_bsdf);
							GPU_link(mat, "env_sky_atmospheric", wv, wn, wr, sunDir, shi->roughness_bsdf, rlh, atmo,
								sunEnergy, sunSize, sunCol, GPU_uniform(&env_sky), GPU_uniform(&sky_probe_yes),
									/* same opacity as env_apply below: a constant 1 never shows the refraction */
									GPU_uniform((!mat->alpha && (GPU_link_changed(shi->alpha) || ma->alpha != 1.0f ||
									             !gpu_constant_material(ma))) ? &sky_transmit_yes : &sky_transmit_no),
									&mirror, &radiosity, &transmit);
							/* the sky cube the game binds (KX_WorldInfo::GetSkyCube) or a local probe replaces the
							 * ray marched sky, as in GPU_material_world_env */
							static float legacy_linearize_on = 1.0f, legacy_linearize_off = 0.0f;
							GPU_link(mat, "env_probe_mirror", mirror, radiosity, wn, wr, shi->roughness_bsdf,
							         GPU_uniform(GPU_material_do_color_management(mat) ? &legacy_linearize_on : &legacy_linearize_off),
							         GPU_material_builtin(mat, GPU_VIEW_POSITION), GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX),
							         &mirror, &radiosity);
						}
						else {
							/* Created only here: a link no node consumes is never freed. */
							GPUNodeLink *hor, *zen, *nad;
							if (ma->fragcode || ma->vertcode) {
								GPU_link(mat, "user_set_world", &hor, &zen, &nad);
							}
							else {
								hor = GPU_select_uniform(GPUWorld.horicol, GPU_DYNAMIC_HORIZON_COLOR, NULL, ma);
								zen = GPU_select_uniform(GPUWorld.zencol, GPU_DYNAMIC_ZENITH_COLOR, NULL, ma);
								nad = GPU_dynamic_uniform(&world->nadr, GPU_DYNAMIC_NADIR_COLOR, NULL);
							}
							GPU_link(mat, "env_sky", hor, zen, nad, GPU_dynamic_uniform(&world->ground, GPU_DYNAMIC_NONE, NULL),
								shi->roughness_bsdf, GPU_dynamic_uniform(&world->turbidity, GPU_DYNAMIC_NONE, NULL), sunDir, sunCol, sunEnergy, sunSize,
								wv, wn, wr, GPU_uniform(&sky_probe_no), &mirror, &radiosity, &transmit);
						}
					}
				}

				if (world->aocolor == WO_AOSKYTEX) {
					if (world->mtex[0] && world->mtex[0]->tex && world->mtex[0]->tex->ima) {

						MTex* mtex = world->mtex[0];
						Tex* tex = mtex->tex;

						if (tex->type == TEX_IMAGE) {
							if (mtex->texco == TEXCO_ANGMAP) {
								GPU_link(mat, "env_angular_tex", shi->roughness_bsdf, GPU_select_uniform(&ma->roughness, GPU_DYNAMIC_MAT_TURBIDITY, ma, ma), GPU_image(tex->ima, &tex->iuser, false),
									wv, wn, wr, &mirror, &radiosity, &transmit);
								gpu_world_sh9_link(mat, tex, WORLD_SH_ANGULAR, wn, &radiosity);
							}
							else { //if (mtex->texco == TEXCO_EQUIRECTMAP) {
								GPU_link(mat, "env_equirect_tex", shi->roughness_bsdf, GPU_select_uniform(&ma->roughness, GPU_DYNAMIC_MAT_TURBIDITY, ma, ma), GPU_image(tex->ima, &tex->iuser, false),
									gpu_env_rotate(mat, world, wv), gpu_env_rotate(mat, world, wn), gpu_env_rotate(mat, world, wr), &mirror, &radiosity, &transmit);
								gpu_world_sh9_link(mat, tex, WORLD_SH_EQUIRECT, gpu_env_rotate(mat, world, wn), &radiosity);
							}
						}
						else {
							if (tex->type == TEX_ENVMAP) {
								GPU_link(mat, "env_cube_tex", shi->roughness_bsdf, GPU_select_uniform(&ma->roughness, GPU_DYNAMIC_MAT_TURBIDITY, ma, ma), GPU_cube_map(tex->ima, &tex->iuser, false),
									wv, wn, wr, &mirror, &radiosity, &transmit);
								gpu_world_sh9_link(mat, tex, WORLD_SH_CUBE, wn, &radiosity);
							}
						}

						if (GPU_material_do_color_management(mat)) {
							GPU_link(mat, "srgb_to_linearrgb", mirror, &mirror);
							GPU_link(mat, "srgb_to_linearrgb", radiosity, &radiosity);
							GPU_link(mat, "srgb_to_linearrgb", transmit, &transmit);
						}
						if (tex->type == TEX_IMAGE && mtex->texco != TEXCO_ANGMAP) {
							gpu_env_gain(mat, world, &mirror);
							gpu_env_gain(mat, world, &radiosity);
							gpu_env_gain(mat, world, &transmit);
						}
					}
				}
			}

			if (gpu_has_range_bake()) {
				GPU_link(mat, "probe_range_sky", radiosity, shi->vn, GPU_material_builtin(mat, GPU_VIEW_POSITION),
				         GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX), &radiosity);
			}

			GPUNodeLink * specf0, * opacity, * conserv;

			if (!mat->alpha)
				opacity = shi->alpha;
			else {
				float one = 1.0f;
				opacity = GPU_uniform(&one);
			}

			GPU_link(mat, "fresnel_refl", shi->view, shi->vn, shi->spec, GPU_select_uniform(&ma->refrac, GPU_DYNAMIC_MAT_IOR, ma, ma), shi->roughness_bsdf, &specf0);

			if (GPU_link_changed(shi->refcol))
				GPU_link(mat, "shade_add_mirror", shi->mir, shi->refcol, mirror, &mirror);

			if (ma->shade_flag & MA_ENERGY_CONSERV)
				GPU_link(mat, "set_value_one", &conserv);
			else
				GPU_link(mat, "set_value_zero", &conserv);

			GPU_link(mat, "env_apply", shi->amb, shi->refl, specf0, shi->metallic_bsdf, opacity,
				GPU_select_uniform(&GPUWorld.envlightenergy, GPU_DYNAMIC_ENVLIGHT_ENERGY, NULL, ma), conserv,
				shr->combined, shi->rgb, shi->specrgb, mirror, radiosity, transmit, &shr->combined);

			/* ambient color */
			if (GPU_link_changed(shi->amb) || ma->amb != 0.0f || !gpu_constant_material(ma)) {
				GPU_link(mat, "shade_maddf", shr->combined, GPU_select_uniform(&ma->amb, GPU_DYNAMIC_MAT_AMB, NULL, ma),
					GPU_select_uniform(GPUWorld.ambcol, GPU_DYNAMIC_AMBIENT_COLOR, NULL, ma),
					&shr->combined);
			}
		}
	}

	/* Range 1.8 probe bake: indirect light added to the classic shading (the World stays out of it). */
	if (shaded && !GPU_material_use_new_shading_nodes(mat) && gpu_has_range_bake()) {
		GPUNodeLink *opacity;
		float one = 1.0f;
		if (!mat->alpha)
			opacity = shi->alpha;
		else
			opacity = GPU_uniform(&one);
		GPU_link(mat, "probe_range_light", shr->combined, shi->rgb, shi->refl, shi->metallic_bsdf, opacity, shi->vn,
		         GPU_material_builtin(mat, GPU_VIEW_POSITION), GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX),
		         &shr->combined);
	}

	if (shaded) {
		if ((GPU_link_changed(shi->spec) || ma->spec != 0.0f || GPU_link_changed(shi->metallic_bsdf) || ma->metallic_bsdf != 0.0f ||
			ma->retroreflect > 0.0f || !gpu_constant_material(ma)))
			GPU_link(mat, "shade_add", shr->combined, shr->spec, &shr->combined);
		GPU_link(mat, "math_multiply", shi->emit, GPU_select_uniform(&ma->emit, GPU_DYNAMIC_MAT_EMIT, ma, ma), &shi->emit);
		GPU_link(mat, "shade_maddf", shr->combined, shi->emit, shi->emitrgb, &shr->combined); /*emition color*/

		/* Shadows Only: the surface is the diffuse color, visible only where shadowed (needs a blend mode). */
		if (ma->mode & MA_ONLYSHADOW) {
			GPUNodeLink *amount = shr->onlyshadow;
			if (!amount)
				GPU_link(mat, "set_value_zero", &amount);
			GPU_link(mat, "shade_only_shadow_result", shi->rgb, shi->alpha, amount, &shr->combined, &shr->alpha);
		}
	}

	/* Fresnel transparency (Blender Internal formula): more transparent facing the view. */
	if ((ma->mode & MA_TRANSP) && ma->fresnel_tra != 0.0f) {
		GPU_link(mat, "shade_alpha_fresnel", shi->view, shi->vn, shr->alpha,
		         GPU_uniform(&ma->fresnel_tra), GPU_uniform(&ma->fresnel_tra_i), &shr->alpha);
	}

	if (ma->mode & MA_TRANSP && ma->mode2 & MA_DEPTH_TRANSP) {
		GPU_link(mat, "shade_alpha_depth",
				 GPU_material_builtin(mat, GPU_VIEW_POSITION),
				 GPU_dynamic_texture_ptr(GPU_texture_global_depth_ptr(), GPU_DYNAMIC_SAMPLER_2DBUFFER, ma),
				 shr->alpha, GPU_uniform(&ma->depthtranspfactor), &shr->alpha);
	}

	if ((ma->game.alpha_blend == GPU_BLEND_ALPHA_TO_COVERAGE) && (mat->scene->gm.aasamples <= 1))
		GPU_link(mat, "shade_dither", shr->alpha, &shr->alpha);

	GPU_material_shadow_color_link(mat, shi->rgb, shr->alpha);

	GPU_link(mat, "mtex_alpha_to_col", shr->combined, shr->alpha, &shr->combined);

	if (ma->shade_flag & MA_OBCOLOR) {
		GPU_link(mat, "shade_obcolor", shr->combined, GPU_material_builtin(mat, GPU_OBCOLOR), &shr->combined);
	}

	if (!(ma->mode & MA_NOMIST)) {
		GPUNodeLink *mat_height_view, *sunDir, *sunSize;
		// If this code needs to get another value of worldSun, I think it's better to unify everything.
    if (gpu_material_world(mat) && mat->scene->world_sun) {
			GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&mat->scene->world_sun->obmat[2], GPU_DYNAMIC_WORLD_SUN_DIRECTION, NULL), &sunDir);
			GPU_link(mat, "set_value", GPU_dynamic_uniform(&gpu_material_world(mat)->sun_size, GPU_DYNAMIC_WORLD_SUN_SIZE, NULL), &sunSize);
		}
		else {
			/* Static: GPU_link copies the value after this block. */
			static float sdir[3] = {0.0f, 0.0f, 1.0f};
			static float ssize = 0.1f;
			sunDir = GPU_uniform(sdir);
			sunSize = GPU_uniform(&ssize);
		}

		GPU_link(mat, "point_transform_m4v3",
			GPU_material_builtin(mat, GPU_VIEW_POSITION),
			GPU_builtin(GPU_INVERSE_VIEW_MATRIX),
			&mat_height_view);

		GPU_link(mat, "shade_mist_factor", mat_height_view,
			GPU_material_builtin(mat, GPU_VIEW_POSITION),
			GPU_builtin(GPU_INVERSE_VIEW_MATRIX),
			GPU_dynamic_uniform(&GPUWorld.mistenabled, GPU_DYNAMIC_MIST_ENABLE, NULL),
			GPU_select_uniform(&GPUWorld.miststart, GPU_DYNAMIC_MIST_START, NULL, ma),
			GPU_select_uniform(&GPUWorld.mistdistance, GPU_DYNAMIC_MIST_DISTANCE, NULL, ma),
			GPU_select_uniform(&GPUWorld.mistheight, GPU_DYNAMIC_MIST_HEIGHT, NULL, ma),
			GPU_select_uniform(&GPUWorld.mistdensity, GPU_DYNAMIC_MIST_DENSITY, NULL, ma),
			GPU_select_uniform(&GPUWorld.mistype, GPU_DYNAMIC_MIST_TYPE, NULL, ma),
			GPU_select_uniform(&GPUWorld.mistintensity, GPU_DYNAMIC_MIST_INTENSITY, NULL, ma),
			&mistfac);

		/* The mist color is always a live uniform: it follows the sky or scripts during the game, even in
		 * materials with constant mist settings. */
		if (world && GPUWorld.mistype == 3 && (world->skytype & WO_SKYATMOSPHERIC)) {
			GPU_link(mat, "shade_mix_mist_atmospheric", mistfac, GPU_dynamic_uniform(&world->misthi, GPU_DYNAMIC_NONE, NULL), shr->combined,
				GPU_dynamic_uniform(GPUWorld.mistcol, GPU_DYNAMIC_MIST_COLOR, NULL),
				GPU_select_uniform(GPUWorld.zencol, GPU_DYNAMIC_ZENITH_COLOR, NULL, ma),
				GPU_dynamic_uniform(&world->nadr, GPU_DYNAMIC_NADIR_COLOR, NULL), sunDir, sunSize, &shr->combined);
		}
		else {
			char* mixfunc = (world && world->aomix == WO_AOADD) ? "mix_screen" : "mix_blend";
			GPU_link(mat, mixfunc, mistfac, shr->combined,
				GPU_dynamic_uniform(GPUWorld.mistcol, GPU_DYNAMIC_MIST_COLOR, NULL), &shr->combined);
		}
	}

	if (!mat->alpha) {
		/* TODO: move IBL trasmition here. */
		/*if (world && (GPU_link_changed(shr->alpha) || ma->alpha != 1.0f || !(ma->constflag & MA_CONSTANT_WORLD)))
			GPU_link(mat, "shade_world_mix", GPU_select_uniform(GPUWorld.horicol, GPU_DYNAMIC_HORIZON_COLOR, NULL, ma),
					 shr->combined, &shr->combined);*/

		GPU_link(mat, "shade_alpha_opaque", shr->combined, &shr->combined);
	}

	/* Shadow Casting Alpha: dithered holes in the depth shadow map, softened by the shadow filter.
	 * KX_BlenderMaterial puts these casters in the alpha shadow bucket, drawn with this shader. */
	if ((ma->mode2 & MA_CASTSHADOW) && ma->shad_alpha > 0.0f && ma->shad_alpha < 0.999f) {
		GPU_link(mat, "shadow_cast_alpha_discard", shr->combined, GPU_uniform(&ma->shad_alpha),
		         GPU_dynamic_uniform(&GPU_shadow_depth_pass, GPU_DYNAMIC_SHADOW_DEPTH_PASS, NULL), &shr->combined);
	}

	if (ma->shade_flag & MA_OBCOLOR) {
		mat->obcolalpha = 1;
		GPU_link(mat, "shade_alpha_obcolor", shr->combined, GPU_material_builtin(mat, GPU_OBCOLOR), &shr->combined);
	}

	for (unsigned short i = 0; i < GAME_ATTACHMENT_COUNT; ++i) {
		RenderAttachment *attachment = attachments[i];
		if (attachment) {
			switch (attachment->type) {
				case GAME_ATTACHMENT_NORMAL:
				{
					GPUNodeLink *vn = shi->vn;
					if (GPU_material_use_world_space_shading(mat)) {
						GPU_link(mat, "vec_math_negate", vn, &vn);
						GPU_link(mat, "direction_transform_m4v3", vn, GPU_builtin(GPU_INVERSE_VIEW_MATRIX), &vn);
					}
					GPU_link(mat, "mtex_alpha_to_col", vn, shi->roughness_bsdf, &mat->outlinks[i + 1]);
					break;
				}
				case GAME_ATTACHMENT_ALBEDO:
				{
					GPUNodeLink *rgb = shi->rgb;
					if (ma->shade_flag & MA_OBCOLOR) {
						GPU_link(mat, "shade_obcolor", rgb,
						GPU_material_builtin(mat, GPU_OBCOLOR), &rgb);
					}
					GPU_link(mat, "mtex_alpha_to_col", rgb, shi->refl, &mat->outlinks[i + 1]);
					break;
				}
				case GAME_ATTACHMENT_SPECULAR:
				{
					GPU_link(mat, "mtex_alpha_to_col", shi->specrgb, shi->spec, &mat->outlinks[i + 1]);
					break;
				}
				case GAME_ATTACHMENT_GBUFF0:
				{
					GPUNodeLink* vn = shi->vn;
					GPU_link(mat, "direction_transform_m4v3", vn, GPU_builtin(GPU_INVERSE_VIEW_MATRIX), &vn);
					GPU_link(mat, "shade_gbuffer0", vn, shi->metallic_bsdf, shi->roughness_bsdf,
						shi->spec, shi->refl, shi->alpha, &mat->outlinks[i + 1]);
					break;
				}
			}
		}
	}
}

static GPUNodeLink *GPU_blender_material(Scene *scene, GPUMaterial *mat, Material *ma)
{
	GPUShadeInput shi;
	GPUShadeResult shr;

	GPU_shadeinput_set(mat, ma, &shi);
	GPU_shaderesult_set(&shi, &shr);

	return shr.combined;
}

static GPUNodeLink *gpu_material_diffuse_bsdf(GPUMaterial *mat, Material *ma)
{
	static float roughness = 0.0f;
	GPUNodeLink *outlink;

	GPU_link(mat, "node_bsdf_diffuse",
	         gpu_material_uniform(&ma->r), GPU_uniform(&roughness), GPU_material_builtin(mat, GPU_VIEW_NORMAL), &outlink);

	return outlink;
}

static GPUNodeLink *gpu_material_preview_matcap(GPUMaterial *mat, Material *ma)
{
	GPUNodeLink *outlink;

	/* some explanations here:
	 * matcap normal holds the normal remapped to the 0.0 - 1.0 range. To take advantage of flat shading, we abuse
	 * the built in secondary color of opengl. Color is just the regular color, which should include mask value too.
	 * This also needs flat shading so we use the primary opengl color built-in */
	GPU_link(mat, "material_preview_matcap", gpu_material_uniform(&ma->r), GPU_image_preview(ma->preview),
	         GPU_opengl_builtin(GPU_MATCAP_NORMAL), GPU_opengl_builtin(GPU_COLOR), &outlink);

	return outlink;
}

/* new solid draw mode with glsl matcaps */
GPUMaterial *GPU_material_matcap(Scene *scene, Material *ma, bool use_opensubdiv)
{
	GPUMaterial *mat;
	GPUNodeLink *outlink;
	LinkData *link;

	for (link = ma->gpumaterial.first; link; link = link->next) {
		GPUMaterial *current_material = (GPUMaterial *)link->data;
		if (current_material->scene == scene &&
		    current_material->is_opensubdiv == use_opensubdiv)
		{
			return current_material;
		}
	}

	/* allocate material */
	mat = GPU_material_construct_begin(ma);
	mat->scene = scene;
	mat->type = GPU_MATERIAL_TYPE_MESH;
	mat->is_opensubdiv = use_opensubdiv;

	if (ma->preview && ma->preview->rect[0]) {
		outlink = gpu_material_preview_matcap(mat, ma);
	}
	else {
		outlink = gpu_material_diffuse_bsdf(mat, ma);
	}

	GPU_material_output_link(mat, outlink, 0);

	gpu_material_construct_end(mat, "matcap_pass");

	/* note that even if building the shader fails in some way, we still keep
	 * it to avoid trying to compile again and again, and simple do not use
	 * the actual shader on drawing */

	link = MEM_callocN(sizeof(LinkData), "GPUMaterialLink");
	link->data = mat;
	BLI_addtail(&ma->gpumaterial, link);

	return mat;
}

static void do_world_tex(GPUShadeInput *shi, struct World *wo, GPUNodeLink **hor, GPUNodeLink **zen, GPUNodeLink **blend)
{
	GPUMaterial *mat = shi->gpumat;
	GPUNodeLink *texco, *tin, *trgb, *stencil, *tcol, *zenfac;
	MTex *mtex;
	Tex *tex;
	float ofs[3], zero = 0.0f;
	int tex_nr, rgbnor;

	GPU_link(mat, "set_value_one", &stencil);
	/* go over texture slots */
	for (tex_nr = 0; tex_nr < MAX_MTEX; tex_nr++) {
		if (wo->mtex[tex_nr]) {
			mtex = wo->mtex[tex_nr];
			tex = mtex->tex;
			if (tex == NULL || !tex->ima || (tex->type != TEX_IMAGE && tex->type != TEX_ENVMAP))
				continue;
			/* which coords */
			if (mtex->texco == TEXCO_VIEW || mtex->texco == TEXCO_GLOB) {
				if (tex->type == TEX_IMAGE)
					texco = GPU_material_builtin(mat, GPU_VIEW_POSITION);
				else if (tex->type == TEX_ENVMAP)
					GPU_link(mat, "background_transform_to_world", GPU_material_builtin(mat, GPU_VIEW_POSITION), &texco);
			}
			else if (mtex->texco == TEXCO_EQUIRECTMAP || mtex->texco == TEXCO_ANGMAP || mtex->texco == TEXCO_H_SPHEREMAP) {
				if ((tex->type == TEX_IMAGE && wo->skytype & WO_SKYREAL) || tex->type == TEX_ENVMAP)
					GPU_link(mat, "background_transform_to_world", GPU_material_builtin(mat, GPU_VIEW_POSITION), &texco);
				else
					texco = GPU_material_builtin(mat, GPU_VIEW_POSITION);
			}
			else
				continue;
			if (tex->type == TEX_IMAGE && mtex->texco == TEXCO_EQUIRECTMAP) {
				texco = gpu_env_rotate(mat, wo, texco);
			}
			GPU_link(mat, "texco_norm", texco, &texco);
			if (tex->type == TEX_IMAGE && !(wo->skytype & WO_SKYREAL)) {
				GPU_link(mat, "mtex_2d_mapping", texco, &texco);
			}
			if (mtex->size[0] != 1.0f || mtex->size[1] != 1.0f || mtex->size[2] != 1.0f) {
				float size[3] = { mtex->size[0], mtex->size[1], mtex->size[2] };
				if (tex->type == TEX_ENVMAP) {
					size[1] = mtex->size[2];
					size[2] = mtex->size[1];
				}
				GPU_link(mat, "mtex_mapping_size", texco, GPU_uniform(size), &texco);
			}
			ofs[0] = mtex->ofs[0] + 0.5f - 0.5f * mtex->size[0];
			if (tex->type == TEX_ENVMAP) {
				ofs[1] = -mtex->ofs[2] + 0.5f - 0.5f * mtex->size[2];
				ofs[2] = mtex->ofs[1] + 0.5f - 0.5f * mtex->size[1];
			}
			else {
				ofs[1] = mtex->ofs[1] + 0.5f - 0.5f * mtex->size[1];
				ofs[2] = 0.0;
			}
			if (ofs[0] != 0.0f || ofs[1] != 0.0f || ofs[2] != 0.0f)
				GPU_link(mat, "mtex_mapping_ofs", texco, GPU_uniform(ofs), &texco);
			if (mtex->texco == TEXCO_EQUIRECTMAP) {
				GPU_link(mat, "node_tex_environment_equirectangular", texco, GPU_image(tex->ima, &tex->iuser, false), GPU_dynamic_uniform(&mtex->lodbias, GPU_DYNAMIC_NONE, NULL), &trgb);
				gpu_env_gain(mat, wo, &trgb);
			}
			else if (mtex->texco == TEXCO_ANGMAP) {
				GPU_link(mat, "node_tex_environment_mirror_ball", texco, GPU_image(tex->ima, &tex->iuser, false), GPU_uniform(&mtex->lodbias), &trgb);
			}
			else {
				if (tex->type == TEX_ENVMAP)
					GPU_link(mat, "mtex_cube_map", texco, GPU_cube_map(tex->ima, &tex->iuser, false), GPU_uniform(&mtex->lodbias), &tin, &trgb);
				else if (tex->type == TEX_IMAGE) {

					if (mtex->texco == TEXCO_H_SPHEREMAP) {
						GPU_link(mat, "texco_clouds", texco, &texco);
					}

					GPU_link(mat, "mtex_image", texco, GPU_image(tex->ima, &tex->iuser, false), GPU_uniform(&mtex->lodbias), &tin, &trgb);
				}
			}
			rgbnor = TEX_RGB;
			if (tex->type == TEX_IMAGE || tex->type == TEX_ENVMAP)
				if (GPU_material_do_color_management(mat))
					GPU_link(mat, "srgb_to_linearrgb", trgb, &trgb);
			/* texture output */
			if ((rgbnor & TEX_RGB) && (mtex->texflag & MTEX_RGBTOINT)) {
				GPU_link(mat, "mtex_rgbtoint", trgb, &tin);
				rgbnor -= TEX_RGB;
			}
			if (mtex->texflag & MTEX_NEGATIVE) {
				if (rgbnor & TEX_RGB)
					GPU_link(mat, "mtex_rgb_invert", trgb, &trgb);
				else
					GPU_link(mat, "mtex_value_invert", tin, &tin);
			}
			if (mtex->texflag & MTEX_STENCIL) {
				if (rgbnor & TEX_RGB)
					GPU_link(mat, "mtex_rgb_stencil", stencil, trgb, &stencil, &trgb);
				else
					GPU_link(mat, "mtex_value_stencil", stencil, tin, &stencil, &tin);
			}
			else {
				if (rgbnor & TEX_RGB)
					GPU_link(mat, "mtex_alpha_multiply_value", trgb, stencil, &trgb);
				else
					GPU_link(mat, "math_multiply", stencil, tin, &tin);
			}
			/* color mapping */
			if (mtex->mapto & (WOMAP_HORIZ + WOMAP_ZENUP + WOMAP_ZENDOWN)) {
				if ((rgbnor & TEX_RGB) == 0)
					GPU_link(mat, "set_rgb", GPU_uniform(&mtex->r), &trgb);
				else
					GPU_link(mat, "mtex_alpha_from_col", trgb, &tin);
				GPU_link(mat, "set_rgb", trgb, &tcol);
				if (mtex->mapto & WOMAP_HORIZ) {
					texture_rgb_blend(mat, tcol, *hor, tin, GPU_uniform(&mtex->colfac), mtex->blendtype, hor);
				}
				if (mtex->mapto & (WOMAP_ZENUP + WOMAP_ZENDOWN)) {
					GPU_link(mat, "set_value_zero", &zenfac);
					if (wo->skytype & WO_SKYREAL) {
						if (mtex->mapto & WOMAP_ZENUP) {
							if (mtex->mapto & WOMAP_ZENDOWN) {
								GPU_link(mat, "world_zen_mapping", shi->view, GPU_uniform(&mtex->zenupfac),
								         GPU_uniform(&mtex->zendownfac), &zenfac);
							}
							else {
								GPU_link(mat, "world_zen_mapping", shi->view, GPU_uniform(&mtex->zenupfac),
								         GPU_uniform(&zero), &zenfac);
							}
						}
						else if (mtex->mapto & WOMAP_ZENDOWN) {
							GPU_link(mat, "world_zen_mapping", shi->view, GPU_uniform(&zero),
							         GPU_uniform(&mtex->zendownfac), &zenfac);
						}
					}
					else {
						if (mtex->mapto & WOMAP_ZENUP)
							GPU_link(mat, "set_value", GPU_uniform(&mtex->zenupfac), &zenfac);
						else if (mtex->mapto & WOMAP_ZENDOWN)
							GPU_link(mat, "set_value", GPU_uniform(&mtex->zendownfac), &zenfac);
					}
					texture_rgb_blend(mat, tcol, *zen, tin, zenfac, mtex->blendtype, zen);
				}
			}
			if (mtex->mapto & WOMAP_BLEND && wo->skytype & WO_SKYBLEND) {
				if (rgbnor & TEX_RGB)
					GPU_link(mat, "mtex_rgbtoint", trgb, &tin);
				texture_value_blend(mat, GPU_uniform(&mtex->def_var), *blend, tin, GPU_uniform(&mtex->blendfac), mtex->blendtype, blend);
			}
		}
	}
}

static void gpu_material_old_world(struct GPUMaterial *mat, struct World *wo, struct Scene *scene)
{
	GPUShadeInput shi;
	GPUShadeResult shr;
	GPUNodeLink *hor, *zen, *nad, *sunDir, *sunCol, *sunEnergy, *sunSize, *moonEnabled, *moonSize, *moonBrightness, *ray, *blend;

	shi.gpumat = mat;

	for (int i = 0; i < MAX_MTEX; i++) {
		if (wo->mtex[i] && wo->mtex[i]->tex) {
			wo->skytype |= WO_SKYTEX;
			break;
		}
	}
	if ((wo->skytype & (WO_SKYBLEND + WO_SKYTEX)) == 0) {
		GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&wo->horr, GPU_DYNAMIC_HORIZON_COLOR, NULL), &shr.combined);
	}
	else {
		GPU_link(mat, "set_rgb_zero", &shi.rgb);
		GPU_link(mat, "background_transform_to_world", GPU_material_builtin(mat, GPU_VIEW_POSITION), &ray);
		if (wo->skytype & WO_SKYPAPER)
			GPU_link(mat, "world_paper_view", GPU_material_builtin(mat, GPU_VIEW_POSITION), &shi.view);
		else
			GPU_link(mat, "shade_view", ray, &shi.view);
		if (wo->skytype & WO_SKYBLEND) {
			if (wo->skytype & WO_SKYPAPER) {
				if (wo->skytype & WO_SKYREAL)
					GPU_link(mat, "world_blend_paper_real", GPU_material_builtin(mat, GPU_VIEW_POSITION), &blend);
				else
					GPU_link(mat, "world_blend_paper", GPU_material_builtin(mat, GPU_VIEW_POSITION), &blend);
			}
			else {
				if (wo->skytype & WO_SKYREAL)
					/* real blend is made in ´do_sky_´ functions, where ´blend´ is zero roughness for sky material. */
					GPU_link(mat, "set_value_zero", &blend);
				else
					GPU_link(mat, "world_blend", ray, &blend);
			}
		}
		else {
			GPU_link(mat, "set_value_zero", &blend);
		}
		GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&wo->horr, GPU_DYNAMIC_HORIZON_COLOR, NULL), &hor);
		GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&wo->zenr, GPU_DYNAMIC_ZENITH_COLOR, NULL), &zen);
		GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&wo->nadr, GPU_DYNAMIC_NADIR_COLOR, NULL), &nad);
		do_world_tex(&shi, wo, &hor, &zen, &blend);

		if (wo->skytype & WO_SKYBLEND) {
			if ((wo->skytype & WO_SKYREAL) && !(wo->skytype & WO_SKYPAPER)) {

				if (scene->world_sun) {
					Lamp* sun = scene->world_sun->data;
					GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&scene->world_sun->obmat[2], GPU_DYNAMIC_WORLD_SUN_DIRECTION, NULL), &sunDir);
					GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&sun->r, GPU_DYNAMIC_WORLD_SUN_COLOR, NULL), &sunCol);
					GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&sun->energy, GPU_DYNAMIC_WORLD_SUN_ENERGY, NULL), &sunEnergy);
					GPU_link(mat, "set_value", GPU_dynamic_uniform(&wo->sun_size, GPU_DYNAMIC_WORLD_SUN_SIZE, NULL), &sunSize);
					GPU_link(mat, "set_value", GPU_dynamic_uniform(&wo->moon_enabled, GPU_DYNAMIC_WORLD_MOON_ENABLED, NULL), &moonEnabled);
					GPU_link(mat, "set_value", GPU_dynamic_uniform(&wo->moon_size, GPU_DYNAMIC_WORLD_MOON_SIZE, NULL), &moonSize);
					GPU_link(mat, "set_value", GPU_dynamic_uniform(&wo->moon_brightness, GPU_DYNAMIC_WORLD_MOON_BRIGHTNESS, NULL), &moonBrightness);
				}
				else {
					/* No Sun object: sundir stays straight up ("noon"), so the sun color must stay
					 * bright white, not black -- do_sky_atmospheric() multiplies the whole sky by
					 * suncolor, so a black fallback here used to make the entire atmospheric/real
					 * sky render solid black whenever no Sun was linked, regardless of horizon/zenith
					 * colors (see UI hint: "Without a Sun object the sky stays at noon..."). */
					static float scol[3] = { 1.0f, 1.0f, 1.0f }; GPU_link(mat, "set_rgb", GPU_uniform(scol), &sunCol);
					static float sdir[3] = { 0.0f, 0.0f, 1.0f }; GPU_link(mat, "set_rgb", GPU_uniform(sdir), &sunDir);
					static float sunEng = 20.0f; GPU_link(mat, "set_value", GPU_uniform(&sunEng), &sunEnergy);
					static float sunsi = 0.0f; GPU_link(mat, "set_value", GPU_uniform(&sunsi), &sunSize);
					static float moonDisabled = 0.0f; GPU_link(mat, "set_value", GPU_uniform(&moonDisabled), &moonEnabled);
					static float moonDefaultSize = 0.01f; GPU_link(mat, "set_value", GPU_uniform(&moonDefaultSize), &moonSize);
					static float moonDefaultBrightness = 0.25f; GPU_link(mat, "set_value", GPU_uniform(&moonDefaultBrightness), &moonBrightness);
				}

				/* 1 = no stars; 0, -1, -2 = star_style simple/realistic/constellations (the shader tests env_sky <= 0). */
				/* static: GPU_uniform keeps the pointer and reads it after this function returns */
				static float env_sky_values[4] = { 1.0f, 0.0f, -1.0f, -2.0f };
				int env_sky_index = (wo->skytype & WO_SKYATMOSPHERIC_STARS) ? 1 + CLAMPIS(wo->star_style, 0, 2) : 0;
				float *env_sky = &env_sky_values[env_sky_index];
				GPUTexture *moonSurface = NULL;
				GPUNodeLink *surfaceMoonEnabled = moonEnabled;
				if ((wo->skytype & WO_SKY_MOON_PRECOMPUTED) && scene->world_sun) {
					moonSurface = gpu_moon_surface_texture();
					if (moonSurface) {
						/* Keep the original path if texture allocation fails. */
						GPU_link(mat, "set_value_zero", &moonEnabled);
					}
				}
				if (wo->skytype & WO_SKYATMOSPHERIC) {
					GPUNodeLink *rlh, *atmo;
					gpu_world_atmosphere_links(mat, wo, &rlh, &atmo);
					GPU_link(mat, "do_sky_atmospheric", shi.view, rlh, atmo, sunDir, sunCol, sunEnergy, sunSize, moonEnabled, moonSize, moonBrightness, GPU_uniform(env_sky), blend, &shi.rgb);

				} else {
					GPU_link(mat, "do_sky_simple", shi.view, sunDir, sunCol, sunEnergy, sunSize,
						GPU_dynamic_uniform(&wo->turbidity, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&wo->ground, GPU_DYNAMIC_NONE, NULL), moonEnabled, moonSize, moonBrightness, blend, hor, zen, nad, GPU_uniform(env_sky), &shi.rgb);
				}

				if (moonSurface) {
					static float atmosphericGround = -1.0f;
					float *moonGround = (wo->skytype & WO_SKYATMOSPHERIC) ? &atmosphericGround : &wo->ground;
					GPU_link(mat, "sky_moon_precomputed", shi.rgb, shi.view, sunDir,
					         surfaceMoonEnabled, moonSize, moonBrightness, blend, GPU_uniform(moonGround),
					         GPU_dynamic_texture(moonSurface, GPU_DYNAMIC_SAMPLER_2DBUFFER, NULL), &shi.rgb);
				}

				if (GPUWorld.mistype == 3) { // use Height Fog
					GPU_link(mat, "shade_mist_factor", ray, shi.view,
						GPU_builtin(GPU_INVERSE_VIEW_MATRIX), GPU_dynamic_uniform(&GPUWorld.mistenabled, GPU_DYNAMIC_NONE, NULL),
						GPU_dynamic_uniform(&GPUWorld.miststart, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&GPUWorld.mistdistance, GPU_DYNAMIC_NONE, NULL),
						GPU_dynamic_uniform(&GPUWorld.mistheight, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&GPUWorld.mistdensity, GPU_DYNAMIC_NONE, NULL),
						GPU_uniform(&GPUWorld.mistype), GPU_dynamic_uniform(&GPUWorld.mistintensity, GPU_DYNAMIC_NONE, NULL), &blend);
				}

				if (wo->skytype & WO_SKYATMOSPHERIC) {
					GPU_link(mat, "shade_mix_mist_atmospheric", blend, GPU_dynamic_uniform(&wo->misthi, GPU_DYNAMIC_NONE, NULL),
						shi.rgb, hor, zen, nad, sunDir, sunSize, &shi.rgb);
				}
				else {
					GPU_link(mat, (wo && wo->aomix == WO_AOADD) ? "mix_screen" : "mix_blend", blend, shi.rgb, hor, &shi.rgb);
				}

				if (wo->aurora_flag & WO_AURORA_ENABLE) {
					/* static: GPU_uniform keeps the pointer */
					static float aurora_values[3] = { 0.0f, 1.0f, 2.0f };
					GPU_link(mat, "sky_aurora", shi.view, sunDir, GPU_builtin(GPU_TIME),
					         GPU_uniform(&aurora_values[CLAMPIS(wo->aurora_colors, 0, 2)]), shi.rgb, &shi.rgb);
				}
			}
			else
				GPU_link(mat, "mix_rgb3", blend, hor, zen, &shi.rgb);
		}
		else {
			if (wo->skytype & WO_SKYREAL) {
				/* if not skyblend but skyreal use old real sky without ground color */
				GPU_link(mat, "background_transform_to_world", GPU_material_builtin(mat, GPU_VIEW_POSITION), &ray);
				GPU_link(mat, "world_blend_real", ray, GPU_dynamic_uniform(&wo->turbidity, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&wo->ground, GPU_DYNAMIC_NONE, NULL), &blend);
				GPU_link(mat, "mix_rgb3", blend, hor, zen, &shi.rgb);
			} else
				GPU_link(mat, "set_rgb", hor, &shi.rgb);
		}
		GPU_link(mat, "set_rgb", shi.rgb, &shr.combined);
	}

	GPU_material_output_link(mat, shr.combined, 0);
}

GPUMaterial *GPU_material_world(struct Scene *scene, struct World *wo)
{
	LinkData *link;
	GPUMaterial *mat;

	for (link = wo->gpumaterial.first; link; link = link->next)
		if (((GPUMaterial *)link->data)->scene == scene)
			return link->data;

	/* allocate material */
	mat = GPU_material_construct_begin(NULL);
	mat->scene = scene;
	mat->type = GPU_MATERIAL_TYPE_WORLD;

	/* create nodes */
	if (BKE_scene_world_uses_nodes(scene)) {
		ntreeGPUMaterialNodes(wo->nodetree, mat, NODE_NEW_SHADING);
	}
	else {
		gpu_material_old_world(mat, wo, scene);
	}

	if (GPU_material_do_color_management(mat)) {
		if (mat->outlinks[0]) {
			gpu_material_link_display_transform(mat, scene);
		}
	}

	gpu_material_construct_end(mat, wo->id.name);

	/* note that even if building the shader fails in some way, we still keep
	 * it to avoid trying to compile again and again, and simple do not use
	 * the actual shader on drawing */

	link = MEM_callocN(sizeof(LinkData), "GPUMaterialLink");
	link->data = mat;
	BLI_addtail(&wo->gpumaterial, link);

	return mat;
}

/* GPU_material_prefetch for the world shader: built in an empty list only to send its program. */
void GPU_material_world_prefetch(struct Scene *scene, struct World *wo)
{
	for (LinkData *link = wo->gpumaterial.first; link; link = link->next) {
		if (((GPUMaterial *)link->data)->scene == scene) {
			return;
		}
	}
	ListBase kept = wo->gpumaterial;
	BLI_listbase_clear(&wo->gpumaterial);
	GPU_material_world(scene, wo);
	for (LinkData *link = wo->gpumaterial.first; link; link = link->next) {
		GPUMaterial *material = link->data;
		if (material->pass) {
			GPU_pass_free(material->pass);
		}
		BLI_freelistN(&material->lamps);
		BLI_freelistN(&material->script_uniforms);
		MEM_SAFE_FREE(material->error_log);
		MEM_freeN(material);
	}
	BLI_freelistN(&wo->gpumaterial);
	wo->gpumaterial = kept;
}


bool GPU_material_world_env(GPUMaterial *mat, GPUNodeLink *view, GPUNodeLink *vn, GPUNodeLink *rough,
                            GPUNodeLink **r_mirror, GPUNodeLink **r_diffuse)
{
	/* Mirrors the environment block of the legacy material builder, but is used only by the
	 * new shading nodes; the legacy path is left untouched. */
	World *world = mat->scene ? gpu_material_world(mat) : NULL;
	Material *ma = mat->ma;
	if (!ma)
		return false;

	float ior = 1.0f;
	GPUNodeLink *wv, *wn, *wr, *mirror, *diffibl, *transmit;
	/* rough feeds both the World lookup and the probe: a uniform link is freed on its first use, so
	 * turn it into a node output, which can be read any number of times. */
	GPU_link(mat, "set_value", rough, &rough);
	GPU_link(mat, "shade_world_vectors", view, vn,
	         GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX), GPU_uniform(&ior), &wv, &wn, &wr);

	MTex *mtex = world ? world->mtex[0] : NULL;
	bool use_tex = world && (world->aocolor == WO_AOSKYTEX) && mtex && mtex->tex && mtex->tex->ima;

	if (use_tex) {
		Tex *tex = mtex->tex;
		/* rotated copies: the probe lookup below keeps the unrotated directions */
		GPUNodeLink *wv_env = wv, *wn_env = wn, *wr_env = wr;
		const bool turns = tex->type == TEX_IMAGE && mtex->texco != TEXCO_ANGMAP;
		if (turns) {
			wv_env = gpu_env_rotate(mat, world, wv);
			wn_env = gpu_env_rotate(mat, world, wn);
			wr_env = gpu_env_rotate(mat, world, wr);
		}
		if (tex->type == TEX_IMAGE) {
			if (mtex->texco == TEXCO_ANGMAP) {
				GPU_link(mat, "env_angular_tex", rough, GPU_select_uniform(&ma->roughness, GPU_DYNAMIC_MAT_TURBIDITY, ma, ma), GPU_image(tex->ima, &tex->iuser, false),
				         wv, wn, wr, &mirror, &diffibl, &transmit);
				gpu_world_sh9_link(mat, tex, WORLD_SH_ANGULAR, wn, &diffibl);
			}
			else {
				GPU_link(mat, "env_equirect_tex", rough, GPU_select_uniform(&ma->roughness, GPU_DYNAMIC_MAT_TURBIDITY, ma, ma), GPU_image(tex->ima, &tex->iuser, false),
				         wv_env, wn_env, wr_env, &mirror, &diffibl, &transmit);
				gpu_world_sh9_link(mat, tex, WORLD_SH_EQUIRECT, wn_env, &diffibl);
			}
		}
		else if (tex->type == TEX_ENVMAP) {
			GPU_link(mat, "env_cube_tex", rough, GPU_select_uniform(&ma->roughness, GPU_DYNAMIC_MAT_TURBIDITY, ma, ma), GPU_cube_map(tex->ima, &tex->iuser, false),
			         wv, wn, wr, &mirror, &diffibl, &transmit);
			gpu_world_sh9_link(mat, tex, WORLD_SH_CUBE, wn, &diffibl);
		}
		else {
			use_tex = false;
		}
		if (use_tex && GPU_material_do_color_management(mat)) {
			GPU_link(mat, "srgb_to_linearrgb", mirror, &mirror);
			GPU_link(mat, "srgb_to_linearrgb", diffibl, &diffibl);
		}
		if (use_tex && tex->type == TEX_IMAGE && mtex->texco != TEXCO_ANGMAP) {
			gpu_env_gain(mat, world, &mirror);
			gpu_env_gain(mat, world, &diffibl);
		}
	}

	if (!world) {
		/* no World: black environment, still replaced by a probe cube when the game binds one */
		static float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
		GPU_link(mat, "set_rgba", GPU_uniform(black), &mirror);
		GPU_link(mat, "set_rgba", GPU_uniform(black), &diffibl);
	}
	else if (!use_tex) {
		GPUNodeLink *sunDir, *sunCol, *sunEnergy, *sunSize;

		if (mat->scene->world_sun) {
			Lamp *sun = mat->scene->world_sun->data;
			GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&mat->scene->world_sun->obmat[2], GPU_DYNAMIC_WORLD_SUN_DIRECTION, NULL), &sunDir);
			GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&sun->r, GPU_DYNAMIC_WORLD_SUN_COLOR, NULL), &sunCol);
			GPU_link(mat, "set_rgb", GPU_dynamic_uniform(&sun->energy, GPU_DYNAMIC_WORLD_SUN_ENERGY, NULL), &sunEnergy);
			GPU_link(mat, "set_value", GPU_dynamic_uniform(&world->sun_size, GPU_DYNAMIC_WORLD_SUN_SIZE, NULL), &sunSize);
		}
		else {
			/* Static: GPU_link copies the value later, after this block (stack values gave garbage constants). */
			static float sdir[3] = {0.0f, 0.0f, 1.0f}, scol[3] = {0.0f, 0.0f, 0.0f}, sunEng = 20.0f, sunsi = 0.0f;
			sunDir = GPU_uniform(sdir);
			sunCol = GPU_uniform(scol);
			sunEnergy = GPU_uniform(&sunEng);
			sunSize = GPU_uniform(&sunsi);
		}

		if (world->skytype & WO_SKYATMOSPHERIC) {
			float env_sky = (ma->mode2 & MA_USEFULLSKY) ? 1.0f : 2.0f;
			GPUNodeLink *rlh, *atmo;
			gpu_world_atmosphere_links(mat, world, &rlh, &atmo);
			GPU_link(mat, "env_sky_atmospheric", wv, wn, wr, sunDir, rough, rlh, atmo,
			         sunEnergy, sunSize, sunCol, GPU_uniform(&env_sky), GPU_uniform(&sky_probe_yes),
			         GPU_uniform(&sky_transmit_no), &mirror, &diffibl, &transmit);
		}
		else {
			/* Created only here: a link no node consumes is never freed. */
			GPUNodeLink *hor = GPU_select_uniform(GPUWorld.horicol, GPU_DYNAMIC_HORIZON_COLOR, NULL, ma);
			GPUNodeLink *zen = GPU_select_uniform(GPUWorld.zencol, GPU_DYNAMIC_ZENITH_COLOR, NULL, ma);
			GPUNodeLink *nad = GPU_dynamic_uniform(&world->nadr, GPU_DYNAMIC_NADIR_COLOR, NULL);
			GPU_link(mat, "env_sky", hor, zen, nad, GPU_dynamic_uniform(&world->ground, GPU_DYNAMIC_NONE, NULL),
			         rough, GPU_dynamic_uniform(&world->turbidity, GPU_DYNAMIC_NONE, NULL), sunDir, sunCol, sunEnergy, sunSize,
			         wv, wn, wr, GPU_uniform(&sky_probe_yes), &mirror, &diffibl, &transmit);
		}
	}

	/* a probe cube, when the game binds one for the object (local probe or the captured World),
	 * replaces the World reflection and diffuse light */
	static float probe_linearize_on = 1.0f, probe_linearize_off = 0.0f;
	GPU_link(mat, "env_probe_mirror", mirror, diffibl, wn, wr, rough,
	         GPU_uniform(GPU_material_do_color_management(mat) ? &probe_linearize_on : &probe_linearize_off),
	         GPU_material_builtin(mat, GPU_VIEW_POSITION), GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX),
	         &mirror, &diffibl);

	*r_mirror = mirror;
	*r_diffuse = diffibl;
	return true;
}

static ListBase *gpu_material_variants(Material *ma, bool is_instancing, bool is_skinning)
{
	if (is_skinning) {
		return &ma->gpumaterialskinning;
	}
	return is_instancing ? &ma->gpumaterialinstancing : &ma->gpumaterial;
}

/* Water material (GEMAT_WATER): replaces the material shading. Composes the refracted scene, so
 * it is drawn in the alpha pass and writes opaque. */
static GPUNodeLink *gpu_material_water(Scene *scene, GPUMaterial *mat, Material *ma)
{
	GameSettings *game = &ma->game;
	ColorManagedViewSettings *vs = &scene->view_settings;
	static float env_on = 1.0f, env_off = 0.0f, no_contrast = -1.0f, rough = 0.0f;
	GPUNodeLink *wave_height, *normal, *env_view, *env_vn, *mirror, *diffuse, *env_flag, *out;

	mat->water_foam[0] = (game->water_foam_flags & GEMAT_FOAM_EDGES) ? 1.0f : 0.0f;
	mat->water_foam[1] = (game->water_foam_flags & GEMAT_FOAM_CRESTS) ? 1.0f : 0.0f;
	/* water_foam_quality: 0 Medium (the default of older files), 1 Low, 2 High. */
	mat->water_foam[2] = (game->water_foam_quality == 1) ? 0.0f : (game->water_foam_quality == 2) ? 2.0f : 1.0f;

	/* A builtin or uniform link is consumed by the GPU_link that takes it: make one per use. */
#define VIEW GPU_material_builtin(mat, GPU_VIEW_POSITION)
#define VIEWINV GPU_material_builtin(mat, GPU_INVERSE_VIEW_MATRIX)
#define TIME GPU_material_builtin(mat, GPU_TIME)
#define VALUE(ptr) GPU_dynamic_uniform(ptr, GPU_DYNAMIC_NONE, NULL)

	/* Texture slot 0: normal map, slot 1: caustics image (like the Range Engine). A slot without an image
	 * passes the scene color as a placeholder sampler that the shader ignores (flag 0). */
	static float tex_on = 1.0f, tex_off = 0.0f;
	Tex *slot_tex[2] = {NULL, NULL};
	for (int i = 0; i < 2; i++) {
		MTex *mt = ma->mtex[i];
		if (mt && mt->tex && mt->tex->type == TEX_IMAGE && mt->tex->ima && !(ma->septex & (1 << i))) {
			slot_tex[i] = mt->tex;
		}
	}
#define SLOT_SAMPLER(i) (slot_tex[i] ? GPU_image(slot_tex[i]->ima, &slot_tex[i]->iuser, true) : \
	GPU_dynamic_texture_ptr(GPU_texture_global_scene_color_ptr(), GPU_DYNAMIC_SAMPLER_2DBUFFER, NULL))
#define SLOT_FLAG(i) GPU_uniform(slot_tex[i] ? &tex_on : &tex_off)

	GPU_texture_scene_color_request();
	GPU_link(mat, "water_normal", VIEW, VIEWINV, VALUE(&game->water_wave_speed), VALUE(game->water_wave_direction),
	         GPU_dynamic_uniform(&game->water_normal_scale, GPU_DYNAMIC_NONE, NULL),
	         GPU_dynamic_uniform(&game->water_normal_strength, GPU_DYNAMIC_NONE, NULL), TIME,
	         SLOT_SAMPLER(0), SLOT_FLAG(0), &normal, &wave_height);

	GPU_link(mat, "shade_view", VIEW, &env_view);
	GPU_link(mat, "shade_norm", normal, &env_vn);
	if (GPU_material_world_env(mat, env_view, env_vn, GPU_uniform(&rough), &mirror, &diffuse)) {
		env_flag = GPU_uniform(&env_on);
	}
	else {
		GPU_link(mat, "set_rgba_zero", &mirror);
		env_flag = GPU_uniform(&env_off);
	}

	/* The game binds the object's reflector when it has one (water_planar_size). */
	GPU_material_planar_reflection(mat);

	/* The refracted copy is display encoded: it is brought back to linear so the whole surface goes
	 * through the display transform of the material once. */
	const bool color_management = GPU_material_do_color_management(mat);

	GPU_texture_scene_color_request();
	GPU_link(mat, "water_surface",
	         VIEW, normal, wave_height, VIEWINV,
	         GPU_dynamic_uniform(&ma->r, GPU_DYNAMIC_NONE, NULL),
	         GPU_dynamic_uniform(game->water_depth_color, GPU_DYNAMIC_NONE, NULL),
	         GPU_dynamic_uniform(&game->water_depth_height, GPU_DYNAMIC_NONE, NULL),
	         GPU_dynamic_uniform(&game->water_light_roughness, GPU_DYNAMIC_NONE, NULL),
	         GPU_dynamic_uniform(&game->water_chromatic_aberration, GPU_DYNAMIC_NONE, NULL),
	         VALUE(&game->water_wave_speed), VALUE(game->water_wave_direction),
	         GPU_dynamic_uniform(&game->water_foam_amount, GPU_DYNAMIC_NONE, NULL),
	         GPU_dynamic_uniform(&game->water_foam_noise_scale, GPU_DYNAMIC_NONE, NULL),
	         GPU_uniform(mat->water_foam), TIME, mirror, env_flag, GPU_material_world_color(mat),
	         GPU_dynamic_texture_ptr(GPU_texture_global_scene_color_ptr(), GPU_DYNAMIC_SAMPLER_2DBUFFER, NULL),
	         GPU_dynamic_texture_ptr(GPU_texture_global_depth_ptr(), GPU_DYNAMIC_SAMPLER_2DBUFFER, NULL),
	         GPU_uniform(&vs->exposure), GPU_uniform(&vs->gamma),
	         GPU_uniform(color_management ? gpu_view_transform_contrast(vs) : &no_contrast),
	         VALUE(&game->water_caustics_strength), /* strength, scale */
	         SLOT_SAMPLER(1), SLOT_FLAG(1), &out);
	return out;
#undef SLOT_SAMPLER
#undef SLOT_FLAG
#undef VIEW
#undef VIEWINV
#undef TIME
#undef VALUE
}

/* The material GPU_material_from_blender() returns without building, if any. */
static GPUMaterial *gpu_material_find_built(ListBase *gpumaterials, Scene *scene, bool use_opensubdiv)
{
	for (LinkData *link = gpumaterials->first; link; link = link->next) {
		GPUMaterial *current_material = (GPUMaterial *)link->data;
		if (current_material->scene == scene &&
		    current_material->is_opensubdiv == use_opensubdiv &&
		    current_material->preview_world == GPU_env_preview_active() &&
		    current_material->preview_no_lights == GPU_env_preview_no_lights() &&
		    current_material->values_live == GPU_material_lamp_values_live())
		{
			return current_material;
		}
	}
	return NULL;
}

bool GPU_material_is_built(Scene *scene, Material *ma, bool is_instancing, bool is_skinning)
{
	return gpu_material_find_built(gpu_material_variants(ma, is_instancing, is_skinning), scene, false) != NULL;
}

GPUMaterial *GPU_material_from_blender(Scene *scene, Material *ma, bool use_opensubdiv, bool is_instancing, bool is_skinning)
{
	GPUMaterial *mat;
	LinkData *link;

	/* Combined instancing + per-instance bone palettes is out of scope for now:
	 * callers must not request both at once (see BL_BlenderShader::UseInstancing). */
	BLI_assert(!(is_instancing && is_skinning));

	ListBase *gpumaterials = gpu_material_variants(ma, is_instancing, is_skinning);
	mat = gpu_material_find_built(gpumaterials, scene, use_opensubdiv);
	if (mat) {
		return mat;
	}

	/* allocate material */
	mat = GPU_material_construct_begin(ma);
	mat->scene = scene;
	mat->type = GPU_MATERIAL_TYPE_MESH;
	mat->use_instancing = is_instancing;
	mat->use_skinning = is_skinning;
	mat->use_foliage = (ma->shade_flag & MA_FOLIAGE);
	mat->use_simple_profile = (ma->shade_flag & MA_SIMPLE_PROFILE) != 0;
	mat->is_opensubdiv = use_opensubdiv;
	mat->har = ma->har;
	mat->values_live = GPU_material_lamp_values_live();
	mat->preview_world = GPU_env_preview_active();
	mat->preview_no_lights = GPU_env_preview_no_lights();

	/* render pipeline option */
	bool new_shading_nodes = GPU_material_blender_uses_pbr(scene, ma);
	if (!new_shading_nodes && (ma->mode & MA_TRANSP))
		GPU_material_enable_alpha(mat);
	else if (new_shading_nodes && ma->alpha < 1.0f)
		GPU_material_enable_alpha(mat);

	mat->use_water = (ma->game.flag & GEMAT_WATER) != 0;

	if (mat->use_water) {
		GPU_material_output_link(mat, gpu_material_water(scene, mat, ma), 0);
	}
	else if (!(scene->gm.flag & GAME_GLSL_NO_NODES) && ma->nodetree && ma->use_nodes) {
		/* create nodes */
		if (new_shading_nodes)
			ntreeGPUMaterialNodes(ma->nodetree, mat, NODE_NEW_SHADING);
		else
			ntreeGPUMaterialNodes(ma->nodetree, mat, NODE_OLD_SHADING);
	}
	else {
		GPUNodeLink *outlink;
		if (new_shading_nodes) {
			/* create simple diffuse material instead of nodes: same light loop as the Diffuse BSDF
			 * node (scene lights with shadow maps, World color as ambient) */
			static float roughness = 0.0f;
			const int ssgi_slot = GPU_material_ssgi_slot(scene);
			if (ssgi_slot && (ma->game.alpha_blend == GEMAT_SOLID || ma->game.alpha_blend == GEMAT_CLIP) && !ma->fragcode) {
				GPUNodeLink *ssgi_normal, *ssgi_albedo, *ssgi_direct, *ssgi_linear;
				GPU_link(mat, "node_bsdf_diffuse_ambient_ssgi",
				         gpu_material_uniform(&ma->r), gpu_material_uniform(&ma->emit), GPU_uniform(&roughness), GPU_material_builtin(mat, GPU_VIEW_NORMAL),
				         GPU_material_builtin(mat, GPU_VIEW_POSITION), GPU_material_world_color(mat), &outlink,
				         &ssgi_normal, &ssgi_albedo, &ssgi_direct, &ssgi_linear);
				mat->outlinks[ssgi_slot] = ssgi_normal;
				mat->outlinks[ssgi_slot + 1] = ssgi_albedo;
				mat->outlinks[ssgi_slot + 2] = ssgi_direct;
				mat->outlinks[ssgi_slot + 3] = ssgi_linear;
			}
			else {
				GPU_link(mat, "node_bsdf_diffuse_ambient",
				         gpu_material_uniform(&ma->r), GPU_uniform(&roughness), GPU_material_builtin(mat, GPU_VIEW_NORMAL),
				         GPU_material_builtin(mat, GPU_VIEW_POSITION), GPU_material_world_color(mat), &outlink);
			}
		}
		else {
			/* create blender material */
			outlink = GPU_blender_material(scene, mat, ma);
		}

		GPU_material_output_link(mat, outlink, 0);
	}

	if (GPU_material_do_color_management(mat)) {
		if (mat->outlinks[0]) {
			gpu_material_link_display_transform(mat, scene);
		}
	}

	gpu_material_link_shadow_color(mat, ma);

	gpu_material_construct_end(mat, ma->id.name);

	/* note that even if building the shader fails in some way, we still keep
	 * it to avoid trying to compile again and again, and simple do not use
	 * the actual shader on drawing */

	link = MEM_callocN(sizeof(LinkData), "GPUMaterialLink");
	link->data = mat;
	BLI_addtail(gpumaterials, link);

	return mat;
}

void GPU_material_prefetch(Scene *scene, Material *ma, bool is_instancing, bool is_skinning)
{
	ListBase *gpumaterials = gpu_material_variants(ma, is_instancing, is_skinning);
	/* Built in an empty list only to generate the shader sources: a material already built stays untouched
	 * (it may be reloaded next). The pass fails (the program stays pending) and the copy is dropped. */
	ListBase kept = *gpumaterials;
	BLI_listbase_clear(gpumaterials);
	GPU_material_from_blender(scene, ma, false, is_instancing, is_skinning);
	for (LinkData *link = gpumaterials->first; link; link = link->next) {
		GPUMaterial *material = link->data;
		if (material->pass) {
			GPU_pass_free(material->pass);
		}
		/* lamp->materials keeps ma: the kept material still uses these lamps. */
		BLI_freelistN(&material->lamps);
		BLI_freelistN(&material->script_uniforms);
		MEM_SAFE_FREE(material->error_log);
		MEM_freeN(material);
	}
	BLI_freelistN(gpumaterials);
	*gpumaterials = kept;
}

/* GLSL Script nodes keep their Text in node->id (groups included). Their sockets follow the
 * function in the Text, so the tree is updated too. */
static bool gpu_nodetree_uses_text(Main *bmain, bNodeTree *ntree, struct Text *text, int depth)
{
	bool found = false;
	if (depth > 16) {
		return false;
	}
	for (bNode *node = ntree->nodes.first; node; node = node->next) {
		if (node->type == SH_NODE_GLSL_SCRIPT && node->id == (ID *)text) {
			node->update |= NODE_UPDATE;
			ntree->update |= NTREE_UPDATE_NODES;
			found = true;
		}
		else if (node->type == NODE_GROUP && node->id && gpu_nodetree_uses_text(bmain, (bNodeTree *)node->id, text, depth + 1)) {
			found = true;
		}
	}
	if (found) {
		ntreeUpdateTree(bmain, ntree);
	}
	return found;
}

static bool gpu_nodetree_moves_vertices(bNodeTree *ntree, int depth)
{
	if (depth > 16) {
		return false;
	}
	for (bNode *node = ntree->nodes.first; node; node = node->next) {
		if (node->flag & NODE_MUTED) {
			continue;
		}
		if (ELEM(node->type, SH_NODE_FUR_SHELLS, SH_NODE_OUTLINE)) {
			return true;
		}
		if (ELEM(node->type, SH_NODE_OUTPUT, SH_NODE_OUTPUT_MATERIAL)) {
			bNodeSocket *sock = nodeFindSocket(node, SOCK_IN, "Vertex Offset");
			if (sock && sock->link) {
				return true;
			}
		}
		if (node->type == NODE_GROUP && node->id && gpu_nodetree_moves_vertices((bNodeTree *)node->id, depth + 1)) {
			return true;
		}
	}
	return false;
}

bool GPU_material_moves_vertices(Material *ma)
{
	if (!ma) {
		return false;
	}
	if (ma->vertcode || ma->geomcode || GPU_material_wants_tessellation(ma)) {
		return true;
	}
	return ma->use_nodes && ma->nodetree && gpu_nodetree_moves_vertices(ma->nodetree, 0);
}

bool GPU_material_cutout_prepass(Material *ma)
{
	/* Same conditions as the depth_prepass_cutout link in GPU_shaderesult_set: nothing after the
	 * textures may change the alpha (ramps, Shadows Only, Fresnel, depth transparency, object
	 * color, specular alpha, user code). */
	if (!ma || ma->game.alpha_blend != GPU_BLEND_CLIP || (ma->use_nodes && ma->nodetree)) {
		return false;
	}
	if (ma->fragcode || ma->vertcode || ma->geomcode) {
		return false;
	}
	if ((ma->mode & (MA_RAMP_COL | MA_RAMP_SPEC | MA_ONLYSHADOW)) || (ma->shade_flag & MA_OBCOLOR) ||
	    (ma->mode2 & MA_DEPTH_TRANSP))
	{
		return false;
	}
	if ((ma->mode & MA_TRANSP) && (ma->fresnel_tra != 0.0f || (ma->mode & (MA_ZTRANSP | MA_RAYTRANSP)))) {
		return false;
	}
	return true;
}

bool GPU_material_prefetch_viewport(Scene *scene, Material *ma)
{
	for (LinkData *link = ma->gpumaterial.first; link; link = link->next) {
		const GPUMaterial *material = link->data;
		if (material->scene == scene && !material->is_opensubdiv) {
			return false;
		}
	}
	GPU_material_prefetch(scene, ma, false, false);
	return true;
}

/* Materials whose Shader Sources use this Text compile again on the next draw. */
bool GPU_materials_free_text(Main *bmain, struct Text *text)
{
	bool found = false;
	for (Material *ma = bmain->mat.first; ma; ma = ma->id.next) {
		if (ma->vertcode == text || ma->fragcode == text || ma->geomcode == text ||
		    (ma->nodetree && gpu_nodetree_uses_text(bmain, ma->nodetree, text, 0)))
		{
			GPU_material_free(&ma->gpumaterial);
			GPU_material_free(&ma->gpumaterialinstancing);
			GPU_material_free(&ma->gpumaterialskinning);
			found = true;
		}
	}
	return found;
}

void GPU_materials_free(Main *bmain)
{
	Object *ob;
	Material *ma;
	World *wo;
	extern Material defmaterial;

	for (ma = bmain->mat.first; ma; ma = ma->id.next) {
		GPU_material_free(&ma->gpumaterial);
		GPU_material_free(&ma->gpumaterialinstancing);
		GPU_material_free(&ma->gpumaterialskinning);
	}

	for (wo = bmain->world.first; wo; wo = wo->id.next)
		GPU_material_free(&wo->gpumaterial);

	GPU_env_preview_materials_free();

	GPU_material_free(&defmaterial.gpumaterial);
	GPU_material_free(&defmaterial.gpumaterialinstancing);
	GPU_material_free(&defmaterial.gpumaterialskinning);

	for (ob = bmain->object.first; ob; ob = ob->id.next)
		GPU_lamp_free(ob);
}

/* Lamps and shadow buffers */

static void gpu_lamp_calc_winmat(GPULamp *lamp)
{
	float temp, angle, pixsize, wsize;

	if (lamp->type == LA_SUN) {
		wsize = lamp->la->shadow_frustum_size;
		orthographic_m4(lamp->winmat, -wsize, wsize, -wsize, wsize, lamp->d, lamp->clipend);
	}
	else if (lamp->type == LA_SPOT) {
		/* A 180 degree spot has a 90 degree half angle: tan() is infinite there, clamp to 170 degrees. */
		angle = min_ff(saacos(lamp->spotsi), (float)M_PI * 85.0f / 180.0f);
		temp = 0.5f * lamp->size * cosf(angle) / sinf(angle);
		pixsize = lamp->d / temp;
		wsize = pixsize * 0.5f * lamp->size;
		/* compute shadows according to X and Y scaling factors */
		perspective_m4(
		        lamp->winmat,
		        -wsize * lamp->lampscale[0], wsize * lamp->lampscale[0],
		        -wsize * lamp->lampscale[1], wsize * lamp->lampscale[1],
		        lamp->d, lamp->clipend);
	}
	else if (lamp->type == LA_AREA) {
		/* One wide frustum from the emitter's center, along -Z: what lies further to the side than
		 * the half angle gets no shadow. */
		wsize = lamp->d * tanf(DEG2RADF(70.0f));
		perspective_m4(lamp->winmat, -wsize, wsize, -wsize, wsize, lamp->d, lamp->clipend);
	}
}

void GPU_lamp_update(GPULamp *lamp, int lay, int hide, float obmat[4][4])
{
	float mat[4][4];
	float obmat_scale[3];

	lamp->lay = lay;
	lamp->hide = hide;
	lamp->cascade_reference = (lamp->la->csm_flag & LA_CSM_REFERENCE_LIGHT) ? 1.0f : 0.0f;

	if (!lamp->update_obmat_valid || memcmp(lamp->update_obmat, obmat, sizeof(lamp->update_obmat)) != 0) {
		normalize_m4_m4_ex(mat, obmat, obmat_scale);
		copy_v3_v3(lamp->vec, mat[2]);
		copy_v3_v3(lamp->co, mat[3]);
		copy_m4_m4(lamp->obmat, mat);
		invert_m4_m4(lamp->imat, mat);
		copy_m4_m4(lamp->update_obmat, obmat);
		copy_v3_v3(lamp->update_scale, obmat_scale);
		lamp->update_obmat_valid = true;
	}
	else {
		copy_v3_v3(obmat_scale, lamp->update_scale);
	}

	if (lamp->type == LA_HEMI) {
		/* update XYZ scale for reflection probe */
		lamp->lampscale[0] = obmat_scale[0];
		lamp->lampscale[1] = obmat_scale[1];
		lamp->lampscale[2] = obmat_scale[2];
	}

	if (lamp->type == LA_SPOT) {
		/* update spotlamp scale on X and Y axis */
		lamp->lampscale[0] = obmat_scale[0] / obmat_scale[2];
		lamp->lampscale[1] = obmat_scale[1] / obmat_scale[2];
	}

	if (lamp->type == LA_AREA) {
		/* Scale area sizes by lamp object scale. */
		lamp->areasize[0] = lamp->la->area_size * obmat_scale[0];
		if (lamp->la->area_shape == LA_AREA_SQUARE) {
			lamp->areasize[1] = lamp->la->area_size * obmat_scale[1];
		}
		else {
			lamp->areasize[1] = lamp->la->area_sizey * obmat_scale[1];
		}
	}

	if (GPU_lamp_has_shadow_buffer(lamp)) {
		/* makeshadowbuf */
		gpu_lamp_calc_winmat(lamp);
	}
}

void GPU_lamp_update_colors(GPULamp *lamp, float r, float g, float b, float energy)
{
	lamp->energy = energy;
	if (lamp->mode & LA_NEG) lamp->energy = -lamp->energy;

	lamp->col[0] = r;
	lamp->col[1] = g;
	lamp->col[2] = b;
}

void GPU_lamp_update_distance(GPULamp *lamp, float distance, float att1, float att2,
                              float coeff_const, float coeff_lin, float coeff_quad)
{
	lamp->dist = distance;
	lamp->att1 = att1;
	lamp->att2 = att2;
	lamp->coeff_const = coeff_const;
	lamp->coeff_lin = coeff_lin;
	lamp->coeff_quad = coeff_quad;
}

void GPU_lamp_update_area_gamma(GPULamp *lamp, float k)
{
	lamp->k = k;
}

void GPU_lamp_update_sphere(GPULamp *lamp, int mode)
{
	lamp->use_sphere = (mode & LA_SPHERE) ? 1.0f : 0.0f;
}

void GPU_lamp_update_spot(GPULamp *lamp, float spotsize, float spotblend)
{
	if (!lamp->update_spotsize_valid || lamp->update_spotsize != spotsize) {
		lamp->spotsi = cosf(spotsize * 0.5f);
		lamp->update_spotsize = spotsize;
		lamp->update_spotsize_valid = true;
	}
	lamp->spotbl = (lamp->type == LA_SUN) ? spotblend : (1.0f - lamp->spotsi) * spotblend;
}

static void gpu_lamp_from_blender(Scene *scene, Object *ob, Object *par, Lamp *la, GPULamp *lamp)
{
	lamp->scene = scene;
	lamp->ob = ob;
	lamp->par = par;
	lamp->la = la;

	/* add_render_lamp */
	lamp->mode = la->mode;
	lamp->use_sphere = (la->mode & LA_SPHERE) ? 1.0f : 0.0f;
	lamp->type = la->type;
	lamp->update_obmat_valid = false;
	lamp->update_spotsize_valid = false;

	lamp->energy = la->energy;
	if (lamp->mode & LA_NEG) lamp->energy = -lamp->energy;

	lamp->col[0] = la->r;
	lamp->col[1] = la->g;
	lamp->col[2] = la->b;

	GPU_lamp_update(lamp, ob->lay, (ob->restrictflag & OB_RESTRICT_RENDER), ob->obmat);

	lamp->spotsi = la->spotsize;
	if (lamp->mode & LA_HALO)
		if (lamp->spotsi > DEG2RADF(170.0f))
			lamp->spotsi = DEG2RADF(170.0f);
	lamp->spotsi = cosf(lamp->spotsi * 0.5f);
	lamp->spotbl = (lamp->type == LA_SUN) ? la->spotblend : (1.0f - lamp->spotsi) * la->spotblend;
	lamp->k = la->k;

	lamp->dist = la->dist;
	lamp->falloff_type = la->falloff_type;
	lamp->att1 = la->att1;
	lamp->att2 = la->att2;
	lamp->coeff_const = la->coeff_const;
	lamp->coeff_lin = la->coeff_lin;
	lamp->coeff_quad = la->coeff_quad;
	lamp->curfalloff = la->curfalloff;
	lamp->cutoff = la->cutoff;
	lamp->radius = la->radius;

	/* initshadowbuf */
	lamp->bias = 0.02f * la->bias;
	lamp->slopebias = la->slopebias;
	lamp->size = la->bufsize;
	/* A Point packs its 6 cube faces into one size*3 x size*2 depth texture
	 * (gpu_lamp_create_point_shadow_buffer), so Size has to stay well below the driver's maximum
	 * texture size -- past it the allocation fails and the lamp silently loses its shadow. */
	if (la->type == LA_LOCAL && lamp->size > 2048) {
		lamp->size = 2048;
	}
	lamp->d = la->clipsta;
	lamp->clipend = la->clipend;

	/* arbitrary correction for the fact we do no soft transition */
	lamp->bias *= 0.25f;
}

static void gpu_lamp_shadow_free(GPULamp *lamp)
{
	for (int i = 0; i < 2; i++) {
		if (lamp->cascade[i]) {
			gpu_lamp_shadow_free(lamp->cascade[i]);
			MEM_freeN(lamp->cascade[i]);
			lamp->cascade[i] = NULL;
		}
	}

	if (lamp->tex) {
		GPU_texture_free(lamp->tex);
		lamp->tex = NULL;
	}
	if (lamp->depthtex) {
		GPU_texture_free(lamp->depthtex);
		lamp->depthtex = NULL;
	}
	if (lamp->colortex) {
		GPU_texture_free(lamp->colortex);
		lamp->colortex = NULL;
	}
	if (lamp->colorfb) {
		GPU_framebuffer_free(lamp->colorfb);
		lamp->colorfb = NULL;
	}
	if (lamp->fb) {
		GPU_framebuffer_free(lamp->fb);
		lamp->fb = NULL;
	}
	if (lamp->blurtex) {
		GPU_texture_free(lamp->blurtex);
		lamp->blurtex = NULL;
	}
	if (lamp->blurfb) {
		GPU_framebuffer_free(lamp->blurfb);
		lamp->blurfb = NULL;
	}
	if (lamp->static_depthtex) {
		GPU_texture_free(lamp->static_depthtex);
		lamp->static_depthtex = NULL;
	}
	if (lamp->static_fb) {
		GPU_framebuffer_free(lamp->static_fb);
		lamp->static_fb = NULL;
	}
	lamp->static_valid = false;
}

/* Colored shadows: 1 while a lamp's shadow color pass is drawn, so the casters output their
 * transmittance instead of their shading (shadow_color_output in gpu_shader_material.glsl). */
static float GPU_shadow_color_pass = 0.0f;

static bool gpu_colored_shadows_used(void)
{
	for (Material *ma = G.main->mat.first; ma; ma = ma->id.next) {
		if ((ma->mode2 & MA_COLORED_SHADOW) && (ma->mode2 & MA_CASTSHADOW)) {
			return true;
		}
	}
	return false;
}

static void gpu_lamp_shadow_color_clear(void)
{
	float clear[4];
	const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);

	glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
	glDisable(GL_SCISSOR_TEST);
	glDrawBuffer(GL_COLOR_ATTACHMENT0);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glClearColor(clear[0], clear[1], clear[2], clear[3]);
	if (scissor) {
		glEnable(GL_SCISSOR_TEST);
	}
}

/* Half the shadow map: the colored light is soft enough, a quarter of the memory and bandwidth. */
static int gpu_lamp_shadow_color_size(int size)
{
	return max_ii(size / 2, 64);
}

/* Creates the color target and its framebuffer, left white (no tint) for whoever never draws the
 * color pass (the 3D View). A failure only leaves the lamp without colored shadows. */
static void gpu_lamp_shadow_color_create(GPULamp *lamp)
{
	const int size = gpu_lamp_shadow_color_size(lamp->size);
	lamp->colortex = GPU_texture_create_2D(size, size, NULL, GPU_HDR_HALF_FLOAT, NULL);
	lamp->colorfb = lamp->colortex ? GPU_framebuffer_create() : NULL;
	if (!lamp->colorfb || !GPU_framebuffer_texture_attach(lamp->colorfb, lamp->colortex, 0, NULL) ||
	    !GPU_framebuffer_check_valid(lamp->colorfb, NULL))
	{
		if (lamp->colorfb) {
			GPU_framebuffer_free(lamp->colorfb);
			lamp->colorfb = NULL;
		}
		if (lamp->colortex) {
			GPU_texture_free(lamp->colortex);
			lamp->colortex = NULL;
		}
		return;
	}
	GPU_framebuffer_bind_no_save(lamp->colorfb, 0);
	gpu_lamp_shadow_color_clear();
}

/* Creates lamp->fb/tex/depthtex/blurfb/blurtex for lamp->size, per lamp->la->shadowmap_type.
 * Used both for a lamp's own (Near-cascade) buffer and for CSM's Medium/Low cascade sub-lamps.
 * Returns false (and leaves partial state for the caller to free) on failure. */
static bool gpu_lamp_create_shadow_buffer(GPULamp *lamp)
{
	lamp->fb = GPU_framebuffer_create();
	if (!lamp->fb) {
		return false;
	}

	if (lamp->la->shadowmap_type == LA_SHADMAP_VARIANCE) {
		/* Shadow depth map */
		lamp->depthtex = GPU_texture_create_depth(lamp->size, lamp->size, true, NULL);
		if (!lamp->depthtex) {
			return false;
		}

		if (!GPU_framebuffer_texture_attach(lamp->fb, lamp->depthtex, 0, NULL)) {
			return false;
		}

		/* Shadow color map */
		lamp->tex = GPU_texture_create_vsm_shadow_map(lamp->size, NULL);
		if (!lamp->tex) {
			return false;
		}

		if (!GPU_framebuffer_texture_attach(lamp->fb, lamp->tex, 0, NULL)) {
			return false;
		}

		if (!GPU_framebuffer_check_valid(lamp->fb, NULL)) {
			return false;
		}

		/* FBO and texture for blurring */
		lamp->blurfb = GPU_framebuffer_create();
		if (!lamp->blurfb) {
			return false;
		}

		lamp->blurtex = GPU_texture_create_vsm_shadow_map(lamp->size * 0.5, NULL);
		if (!lamp->blurtex) {
			return false;
		}

		if (!GPU_framebuffer_texture_attach(lamp->blurfb, lamp->blurtex, 0, NULL)) {
			return false;
		}

		/* we need to properly bind to test for completeness */
		GPU_texture_bind_as_framebuffer(lamp->blurtex);

		if (!GPU_framebuffer_check_valid(lamp->blurfb, NULL)) {
			return false;
		}

		GPU_framebuffer_texture_unbind(lamp->blurfb, lamp->blurtex);
	}
	else {
		lamp->depthtex = GPU_texture_create_depth(lamp->size, lamp->size, true, NULL);
		if (!lamp->depthtex) {
			return false;
		}

		if (!GPU_framebuffer_texture_attach(lamp->fb, lamp->depthtex, 0, NULL)) {
			return false;
		}

		if (!GPU_framebuffer_check_valid(lamp->fb, NULL)) {
			return false;
		}

		if (gpu_colored_shadows_used()) {
			gpu_lamp_shadow_color_create(lamp);
		}
	}

	GPU_framebuffer_restore();
	return true;
}

/* Allocates a CSM cascade sub-lamp (Medium or Low) sharing the parent's Object/Lamp/Scene,
 * with its own shadow buffer sized per la->csm_bufsize[index]. Returns NULL on failure
 * (caller treats a missing cascade as CSM being unavailable for this lamp). */
static GPULamp *gpu_lamp_create_cascade(GPULamp *parent, Lamp *la, int index)
{
	GPULamp *cascade = MEM_callocN(sizeof(GPULamp), "GPULampCascade");

	cascade->scene = parent->scene;
	cascade->ob = parent->ob;
	cascade->par = parent->par;
	cascade->la = la;
	cascade->type = la->type;

	/* Defensive fallback: la->csm_bufsize/soft/bias default to 0 (not 512/5-8/1) for any Lamp
	 * that existed before these DNA fields did -- BKE_lamp_init() only seeds sane defaults for
	 * brand-new lamps, not old ones loaded from a file that predates CSM (their raw bytes are
	 * zero-filled by SDNA on load, bypassing RNA's min/max clamp entirely since nothing was ever
	 * written through the RNA API). A 0-size shadow buffer fails GPU_framebuffer_check_valid()
	 * and silently disables CSM for the whole lamp, so treat non-positive values as "unset" and
	 * fall back to the Near cascade's own size/bias, or a sane constant for soft. */
	cascade->size = (la->csm_bufsize[index] > 0) ? la->csm_bufsize[index] : la->bufsize;

	/* Two-cascade mode never draws or samples the Low map; keep a minimal buffer so the
	 * material's three-cascade uniforms stay valid without spending its VRAM. */
	if (index == 1 && (la->csm_flag & LA_CSM_TWO_CASCADES)) {
		cascade->size = 16;
	}

	const float csmBias = (la->csm_bias[index] > 0.0f) ? la->csm_bias[index] : la->bias;

	/* No per-cascade slopebias/bleedbias field in DNA (matches the reference UI, which only
	 * exposes one Bias per cascade) -- reuse the lamp-wide values for those two. */
	cascade->bias = 0.02f * csmBias;
	cascade->bias *= 0.25f; /* arbitrary correction, matches the Near cascade's own scaling */
	cascade->slopebias = la->slopebias;

	if (!gpu_lamp_create_shadow_buffer(cascade)) {
		gpu_lamp_shadow_free(cascade);
		MEM_freeN(cascade);
		return NULL;
	}

	cascade->shadow_color[0] = la->shdwr;
	cascade->shadow_color[1] = la->shdwg;
	cascade->shadow_color[2] = la->shdwb;

	return cascade;
}

/* Point lamp shadow: one depth texture holding the 6 cube faces as a 3x2 atlas of
 * lamp->size tiles, always a plain depth map (no VSM, CSM or static cache). */
static bool gpu_lamp_create_point_shadow_buffer(GPULamp *lamp)
{
	lamp->fb = GPU_framebuffer_create();
	if (!lamp->fb) {
		return false;
	}
	lamp->depthtex = GPU_texture_create_depth(lamp->size * 3, lamp->size * 2, true, NULL);
	if (!lamp->depthtex) {
		return false;
	}
	if (!GPU_framebuffer_texture_attach(lamp->fb, lamp->depthtex, 0, NULL)) {
		return false;
	}
	if (!GPU_framebuffer_check_valid(lamp->fb, NULL)) {
		return false;
	}
	GPU_framebuffer_restore();
	return true;
}

/* Whether a Sun/Spot/Point/Area gets a shadow buffer. Area only with its own opt-in bit. Both the traditional and the Shading Nodes
 * (PBR) path follow the game lamp panel's "Use Shadow" (lamp.use_shadow): LA_SHAD_BUF is the
 * legacy spot buffer bit, LA_SHAD_RAY is what that checkbox writes for every lamp type.
 */
static bool gpu_lamp_wants_shadow(Scene *scene, Lamp *la)
{
	if (la->type == LA_AREA) {
		return (la->mode & LA_AREA_SHADOW) != 0;
	}

	if (!ELEM(la->type, LA_SUN, LA_SPOT, LA_LOCAL)) {
		return false;
	}

	const bool use_shadow = (la->type == LA_SPOT) ?
	                        ((la->mode & (LA_SHAD_BUF | LA_SHAD_RAY)) != 0) :
	                        ((la->mode & LA_SHAD_RAY) != 0);
	return use_shadow;
}

GPULamp *GPU_lamp_from_blender(Scene *scene, Object *ob, Object *par)
{
	Lamp *la;
	GPULamp *lamp;
	LinkData *link;

	for (link = ob->gpulamp.first; link; link = link->next) {
		lamp = (GPULamp *)link->data;

		if (lamp->par == par && lamp->scene == scene)
			return link->data;
	}

	lamp = MEM_callocN(sizeof(GPULamp), "GPULamp");
	{
		const Lamp *bla = ob->data;
		if (bla) {
			lamp->counted_pcss = bla->shadow_filter == LA_SHADOW_FILTER_PCF_PENUMBRA;
			lamp->counted_csm = bla->type == LA_SUN && bla->shadow_cascade_count != 0;
			gpu_pcss_lamp_count += lamp->counted_pcss;
			gpu_csm_lamp_count += lamp->counted_csm;
			lamp->counted_ies = gpu_lamp_has_ies_node(bla);
			gpu_ies_lamp_count += lamp->counted_ies;
		}
	}

	link = MEM_callocN(sizeof(LinkData), "GPULampLink");
	link->data = lamp;
	BLI_addtail(&ob->gpulamp, link);

	la = ob->data;
	gpu_lamp_from_blender(scene, ob, par, la, lamp);

	/* Also the Hemi ground color (shade_hemi_diffuse/spec), which needs no shadow buffer. */
	lamp->shadow_color[0] = la->shdwr;
	lamp->shadow_color[1] = la->shdwg;
	lamp->shadow_color[2] = la->shdwb;

	/* Hemi has no shadow projection (gpu_lamp_calc_winmat), so no shadow buffer for it. */
	if (gpu_lamp_wants_shadow(scene, la) && la->type == LA_LOCAL) {
		if (!gpu_lamp_create_point_shadow_buffer(lamp)) {
			gpu_lamp_shadow_free(lamp);
		}
	}
	else if (gpu_lamp_wants_shadow(scene, la)) {
		if (!gpu_lamp_create_shadow_buffer(lamp)) {
			gpu_lamp_shadow_free(lamp);
			return lamp;
		}

		if (la->type == LA_SUN && la->shadow_cascade_count != 0) {
			lamp->cascade[0] = gpu_lamp_create_cascade(lamp, la, 0);
			lamp->cascade[1] = gpu_lamp_create_cascade(lamp, la, 1);
			if (!lamp->cascade[0] || !lamp->cascade[1]) {
				/* Partial CSM setup is unusable -- fall back to the single (Near) buffer only. */
				if (lamp->cascade[0]) {
					gpu_lamp_shadow_free(lamp->cascade[0]);
					MEM_freeN(lamp->cascade[0]);
					lamp->cascade[0] = NULL;
				}
				if (lamp->cascade[1]) {
					gpu_lamp_shadow_free(lamp->cascade[1]);
					MEM_freeN(lamp->cascade[1]);
					lamp->cascade[1] = NULL;
				}
			}
		}
	}
	else if (la->type != LA_HEMI) {
		/* No shadow: white keeps the shadow mix neutral. Hemi keeps its ground color. */
		lamp->shadow_color[0] = 1.0;
		lamp->shadow_color[1] = 1.0;
		lamp->shadow_color[2] = 1.0;
	}

	return lamp;
}

bool GPU_lamp_has_point_shadow(GPULamp *lamp)
{
	return lamp->type == LA_LOCAL && lamp->depthtex != NULL;
}

/* Rows map light-local space to the camera space of each cube face (camera looks down -Z).
 * Faces: +X, -X, +Y, -Y, +Z, -Z; keep in sync with shadow_point() in gpu_shader_material.glsl. */
static const float gpu_point_face_rot[6][3][3] = {
	{{0, -1, 0}, {0, 0, 1}, {-1, 0, 0}},
	{{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},
	{{1, 0, 0}, {0, 0, 1}, {0, -1, 0}},
	{{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
	{{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}},
	{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
};

/* Scissor box before face 0, restored by GPU_lamp_shadow_buffer_unbind(), which must follow every face. */
static int gpu_point_saved_scissor[4];

void GPU_lamp_shadow_point_face_bind(
        GPULamp *lamp, int face, float out_viewmat[4][4], float out_winmat[4][4], int r_viewport[4])
{
	float facemat[4][4];

	BLI_assert(face >= 0 && face < 6);

	GPU_lamp_update_buffer_mats(lamp);

	unit_m4(facemat);
	for (int row = 0; row < 3; row++) {
		for (int col = 0; col < 3; col++) {
			facemat[col][row] = gpu_point_face_rot[face][row][col];
		}
	}
	mul_m4_m4m4(out_viewmat, facemat, lamp->viewmat);

	/* 90 degree square frustum; lamp->winmat keeps it for the debug frustum draw. */
	perspective_m4(lamp->winmat, -lamp->d, lamp->d, -lamp->d, lamp->d, lamp->d, lamp->clipend);
	copy_m4_m4(out_winmat, lamp->winmat);

	r_viewport[0] = (face % 3) * lamp->size;
	r_viewport[1] = (face / 3) * lamp->size;
	r_viewport[2] = lamp->size;
	r_viewport[3] = lamp->size;

	if (face == 0) {
		glGetIntegerv(GL_SCISSOR_BOX, gpu_point_saved_scissor);
	}
	GPU_texture_bind_as_framebuffer(lamp->depthtex);
	glViewport(r_viewport[0], r_viewport[1], r_viewport[2], r_viewport[3]);
	/* The scissor limits the depth clear to this face's tile. */
	glEnable(GL_SCISSOR_TEST);
	glScissor(r_viewport[0], r_viewport[1], r_viewport[2], r_viewport[3]);
}

bool GPU_lamp_has_cascaded_shadow(GPULamp *lamp)
{
	return (lamp->la->type == LA_SUN && lamp->la->shadow_cascade_count != 0 &&
	        lamp->cascade[0] != NULL && lamp->cascade[1] != NULL);
}

GPULamp *GPU_lamp_get_cascade(GPULamp *lamp, int index)
{
	BLI_assert(index >= 0 && index < 2);
	return lamp->cascade[index];
}

void GPU_lamp_set_cascade_splits(GPULamp *lamp, float split0, float split1)
{
	lamp->cascade_split[0] = split0;
	lamp->cascade_split[1] = split1;
}

void GPU_lamp_free(Object *ob)
{
	GPULamp *lamp;
	LinkData *link;
	LinkData *nlink;
	Material *ma;

	for (link = ob->gpulamp.first; link; link = link->next) {
		lamp = link->data;

		while (lamp->materials.first) {
			nlink = lamp->materials.first;
			ma = nlink->data;
			BLI_freelinkN(&lamp->materials, nlink);

			if (ma->gpumaterial.first)
				GPU_material_free(&ma->gpumaterial);
			if (ma->gpumaterialinstancing.first)
				GPU_material_free(&ma->gpumaterialinstancing);
			if (ma->gpumaterialskinning.first)
				GPU_material_free(&ma->gpumaterialskinning);
		}

		gpu_lamp_shadow_free(lamp);

		gpu_pcss_lamp_count -= lamp->counted_pcss;
		gpu_csm_lamp_count -= lamp->counted_csm;
		gpu_ies_lamp_count -= lamp->counted_ies;
		MEM_freeN(lamp);
	}

	BLI_freelistN(&ob->gpulamp);
}

int GPU_lamp_shadow_size(GPULamp *lamp)
{
	return (lamp->fb && lamp->depthtex) ? lamp->size : 0;
}

static bool gpu_lamp_shadow_resize(GPULamp *lamp, int size)
{
	if (lamp->depthtex && !GPU_texture_resize_2D(lamp->depthtex, size, size))
		return false;
	if (lamp->tex && !GPU_texture_resize_2D(lamp->tex, size, size))
		return false;
	if (lamp->blurtex && !GPU_texture_resize_2D(lamp->blurtex, size / 2, size / 2))
		return false;
	if (lamp->static_depthtex && !GPU_texture_resize_2D(lamp->static_depthtex, size, size))
		return false;
	if (lamp->colortex && !GPU_texture_resize_2D(lamp->colortex, gpu_lamp_shadow_color_size(size),
	                                             gpu_lamp_shadow_color_size(size)))
		return false;
	lamp->color_dirty = (lamp->colortex != NULL);
	lamp->static_valid = false;
	lamp->size = size;
	return true;
}

bool GPU_lamp_shadow_set_size(GPULamp *lamp, int size)
{
	if (!lamp->fb || !lamp->depthtex || lamp->type == LA_LOCAL)
		return false;

	size = max_ii(64, min_ii(size, GPU_max_texture_size()));
	const int old_size = lamp->size;
	if (size == old_size)
		return true;

	if (!gpu_lamp_shadow_resize(lamp, size))
		return false;

	/* cascades keep their ratio to the Near buffer */
	for (int i = 0; i < 2; i++) {
		GPULamp *cascade = lamp->cascade[i];
		if (cascade) {
			const int cascade_size = max_ii(64, (int)((int64_t)cascade->size * size / old_size));
			gpu_lamp_shadow_resize(cascade, min_ii(cascade_size, GPU_max_texture_size()));
		}
	}
	return true;
}

bool GPU_lamp_has_shadow_buffer(GPULamp *lamp)
{
	return (!(lamp->scene->gm.flag & GAME_GLSL_NO_SHADOWS) &&
	        !(lamp->scene->gm.flag & GAME_GLSL_NO_LIGHTS) &&
	        lamp->depthtex && lamp->fb);
}

/* Computes lamp->persmat from lamp->viewmat/winmat (already set). Shared by the normal
 * obmat-derived path (GPU_lamp_update_buffer_mats) and the CSM camera-fit path
 * (GPU_lamp_shadow_buffer_bind_matrices), which set viewmat/winmat differently but need
 * the same opengl-depth-range bias afterwards. */
static void gpu_lamp_update_persmat(GPULamp *lamp)
{
	float rangemat[4][4], persmat[4][4];

	mul_m4_m4m4(persmat, lamp->winmat, lamp->viewmat);

	/* opengl depth buffer is range 0.0..1.0 instead of -1.0..1.0 in blender */
	unit_m4(rangemat);
	rangemat[0][0] = 0.5f;
	rangemat[1][1] = 0.5f;
	rangemat[2][2] = 0.5f;
	rangemat[3][0] = 0.5f;
	rangemat[3][1] = 0.5f;
	rangemat[3][2] = 0.5f;

	mul_m4_m4m4(lamp->persmat, rangemat, persmat);
}

void GPU_lamp_update_buffer_mats(GPULamp *lamp)
{
	/* initshadowbuf */
	invert_m4_m4(lamp->viewmat, lamp->obmat);
	normalize_v3(lamp->viewmat[0]);
	normalize_v3(lamp->viewmat[1]);
	normalize_v3(lamp->viewmat[2]);

	/* makeshadowbuf */
	gpu_lamp_update_persmat(lamp);
}

/* CSM Auto Bias: shadow acne is one shadow texel of depth error, so derive the depth bias (and,
 * for Simple buffers, the normal offset) from this cascade's texel size instead of the fixed
 * Bias value. winmat is the cascade's orthographic projection: width = 2 / m[0][0], depth range
 * = 2 / m[2][2]. la->bias (default 1) scales the result. Cheap enough to run on every cascade
 * bind.
 *
 * Simple buffers compare a single depth sample, so the bias is a depth offset (lamp->bias) plus
 * a world-space normal offset (lamp->slopebias) that follows the surface slope.
 *
 * Variance buffers instead clamp Chebyshev's variance term (test_shadow_vsm() in
 * gpu_shader_material.glsl reads lamp->bias as 10x the variance floor) to suppress acne on flat
 * surfaces; there is no separate sample position to offset, so slopebias is unused. One texel of
 * depth error in the same normalized Z this shader compares against (texelDepth, matching the
 * un-halved quantity used for Simple's slopebias) gives a depth-squared floor of texelDepth^2. */
static void gpu_lamp_csm_auto_bias(GPULamp *lamp)
{
	Lamp *la = lamp->la;
	if (la->type != LA_SUN || la->shadow_cascade_count == 0 || !(la->csm_flag & LA_CSM_AUTO_BIAS) ||
	    lamp->size <= 0)
	{
		return;
	}
	const float sx = fabsf(lamp->winmat[0][0]);
	const float sz = fabsf(lamp->winmat[2][2]);
	if (sx < 1e-12f || sz < 1e-12f) {
		return;
	}
	const float texel = (2.0f / sx) / (float)lamp->size;
	const float depthRange = 2.0f / sz;
	/* la->bias defaults to 0.1, so x10 makes the default Strength mean 1 (unit scale). */
	const float strength = 10.0f * max_ff(la->bias, 0.0f);
	const float texelDepth = strength * texel / depthRange;

	if (la->shadowmap_type == LA_SHADMAP_VARIANCE) {
		lamp->bias = max_ff(10.0f * texelDepth * texelDepth, 1e-6f);
		return;
	}

	/* One texel of depth (the shader adds the slope term) plus a 1.5-texel normal offset: the PCF/PCSS
	 * filters sample neighbours beyond one texel, and half a texel left acne stripes on tilted
	 * receivers that only a higher Strength removed. */
	lamp->bias = max_ff(1.0f * texelDepth, 1e-6f);
	lamp->slopebias = 1.5f * strength * texel;
}

/* Editor only: copy the values the shaders read live so editing them just redraws. */
void GPU_lamp_update_shadow_values(GPULamp *lamp)
{
	Lamp *la = lamp->la;
	/* gpu_lamp_csm_auto_bias() writes bias and slope bias itself on every bind. */
	const bool auto_bias = (la->type == LA_SUN && la->shadow_cascade_count != 0 && (la->csm_flag & LA_CSM_AUTO_BIAS));

	lamp->cutoff = la->cutoff;
	lamp->radius = la->radius;

	/* Without shadows the color stays white, except for the Hemi ground color. */
	if (la->type == LA_HEMI || gpu_lamp_wants_shadow(lamp->scene, la)) {
		lamp->shadow_color[0] = la->shdwr;
		lamp->shadow_color[1] = la->shdwg;
		lamp->shadow_color[2] = la->shdwb;
	}

	if (!auto_bias) {
		lamp->bias = 0.02f * la->bias * 0.25f;
		lamp->slopebias = la->slopebias;
	}
	for (int i = 0; i < 2; i++) {
		GPULamp *cascade = lamp->cascade[i];
		if (!cascade) {
			continue;
		}
		copy_v3_v3(cascade->shadow_color, lamp->shadow_color);
		if (!auto_bias) {
			cascade->bias = 0.02f * ((la->csm_bias[i] > 0.0f) ? la->csm_bias[i] : la->bias) * 0.25f;
			cascade->slopebias = la->slopebias;
		}
	}
}

void GPU_lamp_shadow_buffer_bind(GPULamp *lamp, float viewmat[4][4], int *winsize, float winmat[4][4])
{
	GPU_lamp_update_buffer_mats(lamp);
	gpu_lamp_csm_auto_bias(lamp);

	/* opengl */
	glDisable(GL_SCISSOR_TEST);
	if (lamp->la->shadowmap_type == LA_SHADMAP_VARIANCE) {
		GPU_texture_bind_as_framebuffer(lamp->tex);
	}
	else {
		GPU_texture_bind_as_framebuffer(lamp->depthtex);
	}

	/* set matrices */
	copy_m4_m4(viewmat, lamp->viewmat);
	copy_m4_m4(winmat, lamp->winmat);
	*winsize = lamp->size;
}

/* CSM variant of GPU_lamp_shadow_buffer_bind(): the caller (RAS layer) has already computed a
 * camera-frustum-fit view/win matrix pair for this cascade (tight-fit ortho, not the fixed
 * la->shadow_frustum_size the normal path uses) -- write it directly into the lamp instead of
 * re-deriving viewmat from obmat. `size` overrides winsize since cascade sub-lamps may have a
 * different resolution than the caller might otherwise assume. */
void GPU_lamp_shadow_buffer_bind_matrices(
        GPULamp *lamp, float viewmat[4][4], float winmat[4][4], int *winsize,
        float out_viewmat[4][4], float out_winmat[4][4])
{
	copy_m4_m4(lamp->viewmat, viewmat);
	copy_m4_m4(lamp->winmat, winmat);
	gpu_lamp_update_persmat(lamp);
	gpu_lamp_csm_auto_bias(lamp);
	/* CSM cascade sub-lamps are not passed through GPU_lamp_update(), and their
	 * view/win/persmat can change while the material camera and lamp transform stay
	 * identical.  Those are the keys used by GPU_material_update_lamps()'s dynamic
	 * uniform cache, so explicitly invalidate it here; otherwise Medium/Low may keep
	 * the zero or previous dynpersmat and sample an empty area while Near still works. */
	lamp->dynupdate_valid = false;

	glDisable(GL_SCISSOR_TEST);
	if (lamp->la->shadowmap_type == LA_SHADMAP_VARIANCE) {
		GPU_texture_bind_as_framebuffer(lamp->tex);
	}
	else {
		GPU_texture_bind_as_framebuffer(lamp->depthtex);
	}

	copy_m4_m4(out_viewmat, lamp->viewmat);
	copy_m4_m4(out_winmat, lamp->winmat);
	*winsize = lamp->size;
}

/* Sets a cascade's view/win matrices without binding or drawing it. Two-cascade mode mirrors
 * the Medium matrices into the unused Low sub-lamp, whose persmat the shaders still read as the
 * outer coverage (Light-reference Shadow Fade). */
void GPU_lamp_shadow_set_matrices(GPULamp *lamp, float viewmat[4][4], float winmat[4][4])
{
	copy_m4_m4(lamp->viewmat, viewmat);
	copy_m4_m4(lamp->winmat, winmat);
	gpu_lamp_update_persmat(lamp);
	gpu_lamp_csm_auto_bias(lamp);
	lamp->dynupdate_valid = false;
}

void GPU_lamp_shadow_buffer_unbind(GPULamp *lamp)
{
	if (lamp->la->shadowmap_type == LA_SHADMAP_VARIANCE && !GPU_lamp_has_point_shadow(lamp)) {
		GPU_shader_unbind();
		GPU_framebuffer_blur(lamp->fb, lamp->tex, lamp->blurfb, lamp->blurtex, lamp->la->bufsharp);
	}

	GPU_framebuffer_texture_unbind(lamp->fb, lamp->tex);
	GPU_framebuffer_restore();
	glEnable(GL_SCISSOR_TEST);
	if (GPU_lamp_has_point_shadow(lamp)) {
		glScissor(gpu_point_saved_scissor[0], gpu_point_saved_scissor[1],
		          gpu_point_saved_scissor[2], gpu_point_saved_scissor[3]);
	}
}

int GPU_lamp_shadow_buffer_type(GPULamp *lamp)
{
	return lamp->la->shadowmap_type;
}

/* Framebuffer, viewport and depth test of the shadow pass, restored by GPU_lamp_shadow_color_end. */
static GLint shadow_color_prev_fb;
static int shadow_color_viewport[4];
static GLboolean shadow_color_depth_test;

void GPU_shadow_color_pass_blend(void)
{
	/* rgb: multiply by the caster's transmittance; alpha: keep the nearest caster depth */
	glEnable(GL_BLEND);
	glBlendFuncSeparate(GL_DST_COLOR, GL_ZERO, GL_ONE, GL_ONE);
	glBlendEquationSeparate(GL_FUNC_ADD, GL_MIN);
}

bool GPU_lamp_shadow_color_begin(GPULamp *lamp)
{
	if (!lamp->fb || !lamp->colortex || !lamp->colorfb) {
		return false;
	}

	glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &shadow_color_prev_fb);
	glGetIntegerv(GL_VIEWPORT, shadow_color_viewport);
	shadow_color_depth_test = glIsEnabled(GL_DEPTH_TEST);
	GPU_framebuffer_bind_no_save(lamp->colorfb, 0);
	glDisable(GL_DEPTH_TEST);
	gpu_lamp_shadow_color_clear();
	GPU_shadow_color_pass_blend();
#if defined(WITH_GL_PROFILE_COMPAT) && !defined(WITH_GL_PROFILE_CORE) && !defined(__EMSCRIPTEN__)
	glDisable(GL_ALPHA_TEST);
#endif

#ifdef __EMSCRIPTEN__
	GPU_texture_set_web_render_target(lamp->colortex);
#endif

	GPU_shadow_color_pass = 1.0f;
	return true;
}

void GPU_lamp_shadow_color_end(GPULamp *lamp, bool drew_casters)
{
	GPU_shadow_color_pass = 0.0f;
	lamp->color_dirty = drew_casters;
#ifdef __EMSCRIPTEN__
	GPU_texture_set_web_render_target(NULL);
#endif

	glBlendEquation(GL_FUNC_ADD);
	/* Back to the shadow map framebuffer the pass was drawn in. */
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, (GLuint)shadow_color_prev_fb);
	glDrawBuffer(GL_NONE);
	glViewport(shadow_color_viewport[0], shadow_color_viewport[1], shadow_color_viewport[2], shadow_color_viewport[3]);
	if (shadow_color_depth_test) {
		glEnable(GL_DEPTH_TEST);
	}
	/* The blend state was changed behind the material blend cache: make it apply Solid again. */
	GPU_set_material_alpha_blend(GPU_BLEND_ALPHA);
	GPU_set_material_alpha_blend(GPU_BLEND_SOLID);
}

bool GPU_lamp_shadow_color_ensure(GPULamp *lamp)
{
	if (!lamp || lamp->colortex || !lamp->fb || lamp->la->shadowmap_type == LA_SHADMAP_VARIANCE ||
	    GPU_lamp_has_point_shadow(lamp))
	{
		return false;
	}
	GLint fb, viewport[4];
	glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &fb);
	glGetIntegerv(GL_VIEWPORT, viewport);
	gpu_lamp_shadow_color_create(lamp);
	glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, (GLuint)fb);
	glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
	return lamp->colortex != NULL;
}

int GPU_lamp_shadow_color_size(GPULamp *lamp)
{
	return (lamp && lamp->colortex) ? GPU_texture_width(lamp->colortex) : 0;
}

bool GPU_lamp_shadow_color_dirty(GPULamp *lamp)
{
	return lamp->colortex && lamp->color_dirty;
}

int GPU_lamp_shadow_color_bind_code(GPULamp *lamp)
{
	return lamp->colortex ? GPU_texture_opengl_bindcode(lamp->colortex) : -1;
}

/* Static shadow cache (Sun/CSM static/dynamic split). Not called from anywhere yet -- the RAS
 * layer wiring lands in a later step. */

/* Lazily allocates lamp->static_fb/static_depthtex at lamp->size, mirroring the depth-only
 * branch of gpu_lamp_create_shadow_buffer(). Safe to call every frame; no-ops once allocated.
 * Returns false if allocation fails (caller should treat the static/dynamic split as unavailable
 * for this lamp and fall back to the normal full-redraw path). */
bool GPU_lamp_shadow_static_ensure(GPULamp *lamp)
{
	if (lamp->static_fb && lamp->static_depthtex) {
		return true;
	}

	lamp->static_fb = GPU_framebuffer_create();
	if (!lamp->static_fb) {
		return false;
	}

	lamp->static_depthtex = GPU_texture_create_depth(lamp->size, lamp->size, true, NULL);
	if (!lamp->static_depthtex) {
		return false;
	}

	if (!GPU_framebuffer_texture_attach(lamp->static_fb, lamp->static_depthtex, 0, NULL)) {
		return false;
	}

	if (!GPU_framebuffer_check_valid(lamp->static_fb, NULL)) {
		return false;
	}

	GPU_framebuffer_restore();
	return true;
}

/* Binds lamp->static_fb for rendering the static shadow casters into the cache. Caller is
 * responsible for having set lamp->viewmat/winmat first (e.g. via the same CSM camera-fit path
 * used for the normal buffer) so gpu_lamp_update_persmat() output stays consistent; this only
 * swaps which depth texture receives the draws. */
void GPU_lamp_shadow_static_buffer_bind(GPULamp *lamp, int *winsize)
{
	glDisable(GL_SCISSOR_TEST);
	GPU_texture_bind_as_framebuffer(lamp->static_depthtex);
	*winsize = lamp->size;
}

void GPU_lamp_shadow_static_buffer_unbind(GPULamp *lamp)
{
	GPU_framebuffer_texture_unbind(lamp->static_fb, lamp->static_depthtex);
	GPU_framebuffer_restore();
	glEnable(GL_SCISSOR_TEST);
}

/* Strategy 1 invalidation check: the static cache is only reusable while this cascade's
 * view/win matrix hasn't drifted (camera-fit CSM recomputes it every frame). Returns true if
 * the cache is valid AND the given matrices are within epsilon of the ones it was rendered
 * with -- false means the caller must re-render the static pass before compositing. */
bool GPU_lamp_shadow_static_matches(GPULamp *lamp, float viewmat[4][4], float winmat[4][4])
{
	if (!lamp->static_valid) {
		return false;
	}

	const float epsilon = 1e-5f;
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			if (fabsf(lamp->static_viewmat[i][j] - viewmat[i][j]) > epsilon ||
			    fabsf(lamp->static_winmat[i][j] - winmat[i][j]) > epsilon)
			{
				return false;
			}
		}
	}

	return true;
}

/* Records the view/win matrix the static cache was just rendered with, and marks it valid.
 * Call right after finishing the static-only render pass into static_fb. */
void GPU_lamp_shadow_static_mark_valid(GPULamp *lamp, float viewmat[4][4], float winmat[4][4])
{
	copy_m4_m4(lamp->static_viewmat, viewmat);
	copy_m4_m4(lamp->static_winmat, winmat);
	lamp->static_valid = true;
}

void GPU_lamp_shadow_static_invalidate(GPULamp *lamp)
{
	lamp->static_valid = false;
}

/* Copies the cached static depth into the combined buffer (lamp->fb/depthtex) that the dynamic
 * pass and the main shader sample both use. Must run after GPU_lamp_shadow_buffer_bind_matrices()
 * has bound lamp->fb and before the dynamic casters are drawn, so the dynamic draws depth-test
 * against the static geometry instead of overwriting it. */
void GPU_lamp_shadow_composite_static(GPULamp *lamp)
{
	GPU_framebuffer_blit(lamp->static_fb, lamp->fb, lamp->size, lamp->size, 0, true);
}

int GPU_lamp_shadow_bind_code(GPULamp *lamp)
{
	if (lamp->tex) {
		return GPU_texture_opengl_bindcode(lamp->tex);
	}
	else if (lamp->depthtex) {
		return GPU_texture_opengl_bindcode(lamp->depthtex);
	}
	return -1;
}

const float *GPU_lamp_dynpersmat(GPULamp *lamp)
{
	return &lamp->dynpersmat[0][0];
}

const float *GPU_lamp_get_persmat(GPULamp *lamp)
{
	return &lamp->persmat[0][0];
}

const float *GPU_lamp_get_viewmat(GPULamp *lamp)
{
	return &lamp->viewmat[0][0];
}

const float *GPU_lamp_get_winmat(GPULamp *lamp)
{
	return &lamp->winmat[0][0];
}

int GPU_lamp_shadow_layer(GPULamp *lamp)
{
	if (lamp->fb && lamp->depthtex && (lamp->mode & (LA_LAYER | LA_LAYER_SHADOW)))
		return lamp->lay;
	else
		return -1;
}

/* Binds shadow map + matrix for up to GPU_MATERIAL_NUM_SHADOW_LAMPS lamps into the
 * unfshadowmap/unfshadowpersmat/unfshadowbias/unfshadowenabled uniform arrays that
 * node_bsdf_principled() (gpu_shader_material.glsl) samples inside its fixed-function
 * gl_LightSource[i] loop. `lamps[i]` must be the same lamp (or NULL) that fed gl_LightSource[i]
 * for this draw call -- see RAS_Rasterizer::ProcessLighting() / BL_BlenderShader::UpdateLights().
 * Only the plain depth-map shadow path (shadow_simple in glsl) is supported here: VSM and CSM
 * lamps are left unshadowed for this loop (slot disabled) rather than sampled incorrectly, same
 * as the existing "Point/Local lights never shadow" limitation already documented in the
 * roadmap -- narrowing this further is future work, not a regression. */
/* GL calls of GPU_material_bind_shadow_lamps() / GPU_material_bind_scene_lights(), for the
 * game engine's per-frame work counters (lightUniforms in getRenderStats()). */
static int LIGHT_GL_CALLS = 0;

int GPU_material_light_gl_calls_take(void)
{
	const int count = LIGHT_GL_CALLS;
	LIGHT_GL_CALLS = 0;
	return count;
}

void GPU_material_bind_shadow_lamps(GPUMaterial *material, GPULamp * const lamps[GPU_MATERIAL_NUM_SHADOW_LAMPS])
{
	GPUShader *shader = GPU_pass_shader(material->pass);
	if (!shader) {
		return;
	}

	int texunit = GPU_max_textures() - GPU_MATERIAL_NUM_SHADOW_LAMPS;
	/* Outer cascades of the loop's CSM sun: the free unit between the probes and the colored shadows,
	 * and the one below the colored shadows. */
	const int csmunit[2] = {GPU_max_textures() - 2 * GPU_MATERIAL_NUM_SHADOW_LAMPS,
	                        GPU_max_textures() - 3 * GPU_MATERIAL_NUM_SHADOW_LAMPS - 1};
	bool csm_bound = false;

	for (int i = 0; i < GPU_MATERIAL_NUM_SHADOW_LAMPS; i++) {
		GPULamp *lamp = lamps[i];
		/* Only one cascaded sun per draw (one set of csm uniforms), plain depth maps (no VSM). */
		const bool csm = lamp && !csm_bound && material->csmmaploc[0] != -1 && GPU_lamp_has_shadow_buffer(lamp) &&
		                 GPU_lamp_has_cascaded_shadow(lamp) && lamp->la->shadowmap_type != LA_SHADMAP_VARIANCE;
		bool has_shadow = lamp && GPU_lamp_has_shadow_buffer(lamp) &&
		                   (!GPU_lamp_has_cascaded_shadow(lamp) || csm) &&
		                   (GPU_lamp_has_point_shadow(lamp) || lamp->la->shadowmap_type != LA_SHADMAP_VARIANCE);
		if (csm) {
			csm_bound = true;
			GPULamp *cascade[2] = {lamp->cascade[0], lamp->cascade[1]};
			material->dynproperty |= DYN_LAMP_IMAT;
			for (int c = 0; c < 2; c++) {
				if (!BLI_findptr(&material->lamps, cascade[c], offsetof(LinkData, data))) {
					add_user_list(&material->lamps, cascade[c]);
				}
				LIGHT_GL_CALLS += GPU_texture_bind_cached(cascade[c]->depthtex, csmunit[c]) +
				                  GPU_shader_uniform_int_cached(shader, material->csmmaploc[c], csmunit[c]);
			}
			if (material->csmpersmatloc != -1) {
				float persmat[2][16];
				memcpy(persmat[0], cascade[0]->dynpersmat, sizeof(persmat[0]));
				memcpy(persmat[1], cascade[1]->dynpersmat, sizeof(persmat[1]));
				GPU_shader_uniform_vector(shader, material->csmpersmatloc, 16, 2, (float *)persmat);
				LIGHT_GL_CALLS++;
			}
			if (material->csmbiasloc != -1) {
				float bias[4] = {cascade[0]->bias, cascade[0]->slopebias, cascade[1]->bias, cascade[1]->slopebias};
				LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->csmbiasloc, 4, bias);
			}
			if (material->csmimatloc != -1) {
				LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->csmimatloc, 16, (float *)lamp->dynimat);
			}
			if (material->csmsplitloc != -1) {
				float split[4] = {lamp->cascade_reference, lamp->cascade_split[0], lamp->cascade_split[1],
				                  lamp->la->shadow_frustum_size};
				LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->csmsplitloc, 4, split);
			}
			if (material->csmfilterloc != -1) {
				/* Same filter choice as the classic material (shade_one_light). */
				const Lamp *la = lamp->la;
				float filter[4] = {(float)la->shadow_filter, (float)la->samp, la->soft, 0.0f};
				/* Like the plain map below: only PCSS is new, the PCF variants (3-5, 4 would read as
				 * PCSS in csm_shadow_test) keep the plain lookup. */
				if (la->shadow_filter > LA_SHADOW_FILTER_DITHERING) {
					filter[0] = gpu_lamp_pcss(material->scene, la) ? 4.0f : 0.0f;
				}
				LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->csmfilterloc, 4, filter);
			}
		}

		if (has_shadow) {
			/* Keep lamp->dynpersmat refreshed every frame via GPU_material_update_lamps(),
			 * same registration GPU_lamp_get_data() does for the Lamp Data node path. */
			material->dynproperty |= DYN_LAMP_PERSMAT;
			/* This runs per object per frame, and add_user_list() doesn't dedupe: register once.
			 * Both lists are filled and freed together, so a lamp already in the short
			 * material->lamps list means the material is already in lamp->materials; only search
			 * that one (it grows with every material lit by the lamp) on first registration. */
			if (!BLI_findptr(&material->lamps, lamp, offsetof(LinkData, data))) {
				add_user_list(&material->lamps, lamp);
				if (!BLI_findptr(&lamp->materials, material->ma, offsetof(LinkData, data))) {
					add_user_list(&lamp->materials, material->ma);
				}
			}

			if (material->shadowmaploc[i] != -1) {
				/* Bind and sampler uniform only when they change: the unit is shared by every draw,
				 * so consecutive objects lit by the same lamp skip both. */
				LIGHT_GL_CALLS += GPU_texture_bind_cached(lamp->depthtex, texunit + i) +
				                  GPU_shader_uniform_int_cached(shader, material->shadowmaploc[i], texunit + i);
			}
			if (material->shadowpersmatloc[i] != -1) {
				LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->shadowpersmatloc[i], 16, (float *)lamp->dynpersmat);
			}
			if (material->shadowbiasloc[i] != -1) {
				float bias[2] = {lamp->bias, lamp->slopebias};
				LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->shadowbiasloc[i], 2, bias);
			}
			/* Colored shadows: below the units of the other lamp samplers (shadow maps, probes...). */
			/* The CSM sun keeps colored shadows only in the classic material for now. */
			const bool colored = lamp->colortex && !GPU_lamp_has_point_shadow(lamp) && !csm;
			if (colored && material->shadowcolorloc[i] != -1) {
				const int colorunit = GPU_max_textures() - 2 * GPU_MATERIAL_NUM_SHADOW_LAMPS - 1 - i;
				LIGHT_GL_CALLS += GPU_texture_bind_cached(lamp->colortex, colorunit) +
				                  GPU_shader_uniform_int_cached(shader, material->shadowcolorloc[i], colorunit);
			}
			if (material->shadowcoloredloc[i] != -1) {
				const float colored_f = colored ? 1.0f : 0.0f;
				LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->shadowcoloredloc[i], 1, &colored_f);
			}
			if (material->shadowpointloc[i] != -1) {
				/* Point: z = 1 / face size. Sun/Spot: clip range and z = ortho, for PCSS. */
				float point[4] = {lamp->d, lamp->clipend,
				                  GPU_lamp_has_point_shadow(lamp) ? 1.0f / lamp->size : (lamp->type == LA_SUN ? 1.0f : 0.0f), 0.0f};
				LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->shadowpointloc[i], 4, point);
			}
			if (material->shadowfilterloc[i] != -1) {
				/* Only PCSS (PCF Penumbra, samples > 1 and some Soft) is new here: the PCF variants keep
				 * the plain lookup this loop always had, so existing scenes don't change look. */
				const Lamp *la = lamp->la;
				float filter[4] = {(float)la->shadow_filter, (float)la->samp, la->soft, la->soft / max_ff(la->shadow_frustum_size, 1e-3f)};
				if (la->shadow_filter > LA_SHADOW_FILTER_DITHERING) {
					filter[0] = gpu_lamp_pcss(material->scene, la) ? 4.0f : 0.0f;
				}
				LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->shadowfilterloc[i], 4, filter);
			}
		}

		else if (material->shadowmaploc[i] != -1) {
			/* Unset sampler2DShadow uniforms default to unit 0, which may hold a plain sampler2D
			 * texture: two sampler types on one unit is GL_INVALID_OPERATION at draw time. Point
			 * the unused slot at its own (unbound) unit instead. */
			LIGHT_GL_CALLS += GPU_shader_uniform_int_cached(shader, material->shadowmaploc[i], texunit + i);
			/* The unit may still hold a lamp depth texture from an earlier bind: in the shadow
			 * pass that texture is the render target, so leave nothing bound there. */
			LIGHT_GL_CALLS += 3 * GPU_texture_unit_clear_cached(texunit + i);
		}
		if (!has_shadow && material->shadowcoloredloc[i] != -1) {
			const float zero = 0.0f;
			LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->shadowcoloredloc[i], 1, &zero);
		}
		if (!has_shadow && material->shadowcolorloc[i] != -1) {
			/* Its own unit, so the sampler2D never shares one with a sampler2DShadow. */
			const int colorunit = GPU_max_textures() - 2 * GPU_MATERIAL_NUM_SHADOW_LAMPS - 1 - i;
			LIGHT_GL_CALLS += GPU_shader_uniform_int_cached(shader, material->shadowcolorloc[i], colorunit);
		}

		if (material->shadowenabledloc[i] != -1) {
			/* 2 = Point lamp: unfshadowpersmat is then view to light space (see shadow_point()). */
			/* 3 = cascaded sun (unfcsm* uniforms). */
			float enabled = has_shadow ? (GPU_lamp_has_point_shadow(lamp) ? 2.0f : (csm ? 3.0f : 1.0f)) : 0.0f;
			LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->shadowenabledloc[i], 1, &enabled);
		}
	}

	if (!csm_bound && material->csmmaploc[0] != -1) {
		/* No cascaded sun in this draw: keep the shadow samplers off unit 0 (see the unused slots above). */
		for (int c = 0; c < 2; c++) {
			LIGHT_GL_CALLS += GPU_shader_uniform_int_cached(shader, material->csmmaploc[c], csmunit[c]) +
			                  3 * GPU_texture_unit_clear_cached(csmunit[c]);
		}
	}
}

/* Binds the local reflection probe cube map for this object (NULL = none, the World reflection is
 * used). Must run per object with the program bound. The probe uses its own texture unit, right below
 * the shadow map units, so the samplerCube never shares a unit with a sampler2D. */
int GPU_material_probe_info_loc(GPUMaterial *material)
{
	return material->probeinfoloc;
}

void GPU_material_bind_probe(GPUMaterial *material, GPUTexture *cube, float maxlod, const float center[3], float radius, const float box[3],
                             const float (*sh)[3])
{
	GPUShader *shader = GPU_pass_shader(material->pass);
	if (!shader || material->probeinfoloc == -1) {
		return;
	}
	if (!cube && material->probe_absent_valid[0] &&
	    material->probe_absent_maxlod[0] == maxlod) {
		return;
	}
	material->probe_absent_valid[0] = !cube;
	material->probe_absent_maxlod[0] = maxlod;

	int texunit = GPU_max_textures() - GPU_MATERIAL_NUM_SHADOW_LAMPS - 1;
	float info[4] = {0.0f, maxlod, 0.0f, 0.0f};

	if (cube && material->probecubeloc != -1) {
		GPU_texture_bind(cube, texunit);
		GPU_shader_uniform_texture(shader, material->probecubeloc, cube);
		info[0] = 1.0f;
		info[3] = gpu_probe_cube_linear ? 1.0f : 0.0f;
		if (sh && material->probeshloc != -1) {
			GPU_shader_uniform_vector(shader, material->probeshloc, 3, 9, sh[0]);
			info[2] = 1.0f;
		}
	}
	else if (material->probecubeloc != -1) {
		GPU_shader_uniform_int(shader, material->probecubeloc, texunit);
	}

	GPU_shader_uniform_vector(shader, material->probeinfoloc, 4, 1, info);

	if (material->probeposloc != -1) {
		float pos[4] = {0.0f, 0.0f, 0.0f, 0.0f};
		if (cube && center) {
			copy_v3_v3(pos, center);
			pos[3] = radius;
		}
		GPU_shader_uniform_vector(shader, material->probeposloc, 4, 1, pos);
	}
	if (material->probeboxloc != -1) {
		float ext[4] = {0.0f, 0.0f, 0.0f, 0.0f};
		if (cube && center && box) {
			copy_v3_v3(ext, box);
		}
		GPU_shader_uniform_vector(shader, material->probeboxloc, 4, 1, ext);
	}
}

/* Binds the second probe cube, blended over the first one with weight (0 = none). Call after
 * GPU_material_bind_probe(); it uses the texture unit right below the first probe. */
void GPU_material_bind_probe2(GPUMaterial *material, GPUTexture *cube, float maxlod, const float center[3], float radius, const float box[3],
                              const float (*sh)[3], float weight)
{
	GPUShader *shader = GPU_pass_shader(material->pass);
	if (!shader || material->probeinfo2loc == -1) {
		return;
	}
	const bool absent = !(cube && weight > 0.0f && material->probecube2loc != -1);
	if (absent && material->probe_absent_valid[1] &&
	    material->probe_absent_maxlod[1] == maxlod) {
		return;
	}
	material->probe_absent_valid[1] = absent;
	material->probe_absent_maxlod[1] = maxlod;

	int texunit = GPU_max_textures() - GPU_MATERIAL_NUM_SHADOW_LAMPS - 2;
	float info[4] = {0.0f, maxlod, 0.0f, 0.0f};
	float pos[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	float ext[4] = {0.0f, 0.0f, 0.0f, 0.0f};

	if (cube && weight > 0.0f && material->probecube2loc != -1) {
		GPU_texture_bind(cube, texunit);
		GPU_shader_uniform_texture(shader, material->probecube2loc, cube);
		info[0] = weight;
		if (sh && material->probesh2loc != -1) {
			GPU_shader_uniform_vector(shader, material->probesh2loc, 3, 9, sh[0]);
			info[2] = 1.0f;
		}
		if (center) {
			copy_v3_v3(pos, center);
			pos[3] = radius;
			if (box) {
				copy_v3_v3(ext, box);
			}
		}
	}
	else if (material->probecube2loc != -1) {
		GPU_shader_uniform_int(shader, material->probecube2loc, texunit);
	}

	GPU_shader_uniform_vector(shader, material->probeinfo2loc, 4, 1, info);
	if (material->probepos2loc != -1) {
		GPU_shader_uniform_vector(shader, material->probepos2loc, 4, 1, pos);
	}
	if (material->probebox2loc != -1) {
		GPU_shader_uniform_vector(shader, material->probebox2loc, 4, 1, ext);
	}
}

void GPU_material_bind_probe_grid(GPUMaterial *material, const float (*sh)[3], float weight)
{
	GPUShader *shader = GPU_pass_shader(material->pass);
	if (!shader || material->probegridloc == -1) {
		return;
	}
	const bool absent = !(sh && weight > 0.0f);
	if (absent && material->probegrid_absent_valid) {
		return;
	}
	material->probegrid_absent_valid = absent;

	const float info[4] = {absent ? 0.0f : weight, 0.0f, 0.0f, 0.0f};
	if (!absent && material->probegridshloc != -1) {
		GPU_shader_uniform_vector(shader, material->probegridshloc, 3, 9, sh[0]);
	}
	GPU_shader_uniform_vector(shader, material->probegridloc, 4, 1, info);
}

bool GPU_material_use_probe_grid_atlas(GPUMaterial *material)
{
	return material->pass && material->probegridtexloc != -1;
}

void GPU_material_bind_probe_grid_atlas(GPUMaterial *material, GPUTexture *atlas, const float min[3],
                                        const float max[3], const int dims[3], float fadeScale, float gain,
                                        float sky_occlusion)
{
	GPUShader *shader = GPU_pass_shader(material->pass);
	if (!shader || material->probegridtexloc == -1) {
		return;
	}
	if (!atlas && material->probegridatlas_absent_valid) {
		return;
	}
	material->probegridatlas_absent_valid = !atlas;

	float vmax[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	if (atlas) {
		GPU_texture_bind(atlas, GPU_PROBE_GRID_UNIT);
		GPU_shader_uniform_texture(shader, material->probegridtexloc, atlas);
		const float vmin[4] = {min[0], min[1], min[2], fadeScale};
		const float vdims[4] = {(float)dims[0], (float)dims[1], (float)dims[2], gain};
		copy_v3_v3(vmax, max);
		/* 1 = our grid; 2 + sky occlusion = Range bake, read by the classic materials only */
		vmax[3] = (sky_occlusion < 0.0f) ? 1.0f : 2.0f + sky_occlusion;
		GPU_shader_uniform_vector(shader, material->probegridminloc, 4, 1, vmin);
		GPU_shader_uniform_vector(shader, material->probegriddimsloc, 4, 1, vdims);
	}
	GPU_shader_uniform_vector(shader, material->probegridmaxloc, 4, 1, vmax);
}

/* Binds the planar reflector for the Planar Reflection node (NULL = none: no KX_PlanarReflector
 * for this object, node_planar_reflection then outputs transparent black). Must run per object
 * with the program bound. Uses its own texture unit, right below the two probe cubes, so the
 * sampler2D never shares a unit with a samplerCube. */
void GPU_material_bind_planar(GPUMaterial *material, GPUTexture *tex, const float viewproj[16])
{
	GPUShader *shader = GPU_pass_shader(material->pass);
	if (!shader || material->planarenabledloc == -1) {
		return;
	}

	int texunit = GPU_max_textures() - GPU_MATERIAL_NUM_SHADOW_LAMPS - 3;
	float enabled = 0.0f;

	if (tex && material->planarteximgloc != -1) {
		GPU_texture_bind(tex, texunit);
		GPU_shader_uniform_texture(shader, material->planarteximgloc, tex);
		enabled = 1.0f;
	}
	else if (material->planarteximgloc != -1) {
		GPU_shader_uniform_int(shader, material->planarteximgloc, texunit);
	}

	GPU_shader_uniform_vector(shader, material->planarenabledloc, 1, 1, &enabled);

	if (material->planarviewprojloc != -1) {
		static const float identity[16] = {
			1.0f, 0.0f, 0.0f, 0.0f,
			0.0f, 1.0f, 0.0f, 0.0f,
			0.0f, 0.0f, 1.0f, 0.0f,
			0.0f, 0.0f, 0.0f, 1.0f
		};
		GPU_shader_uniform_vector(shader, material->planarviewprojloc, 16, 1, (tex && viewproj) ? viewproj : identity);
	}

	if (material->planarviewloc != -1) {
		/* The capture is drawn with the reflected objects' own materials, which already end in the
		 * Scene > Color Management display transform (gpu_material_link_display_transform): the
		 * node gets (exposure, gamma, contrast) to undo it and hand out linear color again.
		 * contrast < 0 = nothing was applied (color management off), sample as is. */
		float view[3] = {0.0f, 1.0f, -1.0f};
		if (GPU_material_do_color_management(material)) {
			const ColorManagedViewSettings *vs = &material->scene->view_settings;
			view[0] = vs->exposure;
			view[1] = vs->gamma;
			view[2] = *gpu_view_transform_contrast(vs);
		}
		GPU_shader_uniform_vector(shader, material->planarviewloc, 3, 1, view);
	}
}

/* Binds the object's damage hits for the Damage node: count hits of (local xyz, radius) and strength.
 * Must run per object with the program bound; count 0 clears the mask. */
bool GPU_material_use_damage(GPUMaterial *material)
{
	return material->pass && material->damagecountloc != -1;
}

bool GPU_material_use_velocity(GPUMaterial *material)
{
	return material->pass && material->prevobmatloc != -1;
}

void GPU_material_bind_prev_object_matrix(GPUMaterial *material, const float prevobmat[4][4])
{
	GPUShader *shader = material->pass ? GPU_pass_shader(material->pass) : NULL;
	if (shader && material->prevobmatloc != -1) {
		GPU_shader_uniform_vector(shader, material->prevobmatloc, 16, 1, (const float *)prevobmat);
	}
}

bool GPU_material_use_prev_bone_matrices(GPUMaterial *material)
{
	return material->pass && material->prevbonematloc != -1;
}

void GPU_material_bind_prev_bone_matrices(GPUMaterial *material, const float *matrices, int count)
{
	GPUShader *shader = material->pass ? GPU_pass_shader(material->pass) : NULL;
	if (shader && material->prevbonematloc != -1) {
		GPU_shader_uniform_vector(shader, material->prevbonematloc, 16, count, matrices);
	}
}

void GPU_material_bind_damage(GPUMaterial *material, const float (*hits)[4], const float *strength, int count)
{
	GPUShader *shader = GPU_pass_shader(material->pass);
	if (!shader || material->damagecountloc == -1) {
		return;
	}
	if (count > 0) {
		if (material->damagehitsloc != -1) {
			GPU_shader_uniform_vector(shader, material->damagehitsloc, 4, count, (const float *)hits);
		}
		if (material->damagestrengthloc != -1) {
			GPU_shader_uniform_vector(shader, material->damagestrengthloc, 1, count, strength);
		}
	}
	/* This uniform is written only here. The shader cache also handles materials
	 * sharing a program and restores zero after an object with damage. */
	GPU_shader_uniform_int_cached(shader, material->damagecountloc, count);
}

/* Uploads the scene-light slots RAS_Rasterizer::ProcessLighting() computed for this object into
 * unflightsource[] (CORE profile replacement for gl_LightSource[], see GPUSceneLight). Must run
 * per object with the program bound: uniforms are per-program state, and ProcessLighting()
 * skips recomputing when the light layer didn't change between objects. No-op under COMPAT,
 * where the shader doesn't declare unflightsource and every location is -1. */

/* GPU_shader_uniform_cache_tag() of unfiesinfo when the program holds zeros (no IES lamp). */
#define GPU_IES_NONE_TAG -2.0f

void GPU_material_bind_scene_lights(GPUMaterial *material, const GPUSceneLight lights[GPU_MATERIAL_NUM_SCENE_LIGHTS])
{
	GPUShader *shader = GPU_pass_shader(material->pass);
	if (!shader) {
		return;
	}

	/* IES profiles: both GL profiles (gl_LightSource has no room for them). */
	if (material->iesinfoloc != -1) {
		float info[GPU_MATERIAL_NUM_SCENE_LIGHTS][4];
		float axes[GPU_MATERIAL_NUM_SCENE_LIGHTS * 3][3];
		bool any = false;
		for (int i = 0; i < GPU_MATERIAL_NUM_SCENE_LIGHTS; i++) {
			copy_v4_v4(info[i], lights[i].iesinfo);
			for (int j = 0; j < 3; j++) {
				copy_v3_v3(axes[i * 3 + j], lights[i].iesaxes[j]);
			}
			any |= (info[i][0] > 0.0f);
		}
		int texunit = GPU_max_textures() - GPU_MATERIAL_NUM_SHADOW_LAMPS - 3;
		GPUTexture *atlas = any ? gpu_ies_atlas() : NULL;
		if (any) {
			GPU_shader_uniform_cache_tag(shader, material->iesinfoloc, 0.0f);
			GPU_shader_uniform_vector(shader, material->iesinfoloc, 4, GPU_MATERIAL_NUM_SCENE_LIGHTS, &info[0][0]);
			GPU_shader_uniform_vector(shader, material->iesaxesloc, 3, GPU_MATERIAL_NUM_SCENE_LIGHTS * 3, &axes[0][0]);
			LIGHT_GL_CALLS += 2;
		}
		else if (GPU_shader_uniform_cache_tag(shader, material->iesinfoloc, GPU_IES_NONE_TAG)) {
			/* No IES lamp in any slot: the shader reads only unfiesinfo[i].x (axes and atlas sit
			 * behind it), so zeros go once per program instead of both arrays every draw. */
			const float zeros[GPU_MATERIAL_NUM_SCENE_LIGHTS][4] = {{0.0f}};
			GPU_shader_uniform_vector(shader, material->iesinfoloc, 4, GPU_MATERIAL_NUM_SCENE_LIGHTS, &zeros[0][0]);
			LIGHT_GL_CALLS++;
		}
		if (material->iesatlasloc != -1) {
			/* Both branches point the sampler at texunit, so the cached int stays true. */
			if (atlas) {
				GPU_texture_bind(atlas, texunit);
				GPU_shader_uniform_texture(shader, material->iesatlasloc, atlas);
			}
			else {
				LIGHT_GL_CALLS += GPU_shader_uniform_int_cached(shader, material->iesatlasloc, texunit);
			}
		}
	}

	if (!material->use_scene_lights) {
		return;
	}

	for (int i = 0; i < GPU_MATERIAL_NUM_SCENE_LIGHTS; i++) {
		const GPUSceneLight *light = &lights[i];
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].position, 4, light->position);
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].diffuse, 4, light->diffuse);
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].specular, 4, light->specular);
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].halfvector, 4, light->halfvector);
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].spotdirection, 3, light->spotdirection);
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].spotexponent, 1, &light->spotexponent);
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].spotcutoff, 1, &light->spotcutoff);
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].spotcoscutoff, 1, &light->spotcoscutoff);
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].constantatt, 1, &light->constantatt);
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].linearatt, 1, &light->linearatt);
		LIGHT_GL_CALLS += GPU_shader_uniform_vector_cached(shader, material->scenelightloc[i].quadraticatt, 1, &light->quadraticatt);
	}
}

GPUNodeLink *GPU_lamp_get_data(
        GPUMaterial *mat, GPULamp *lamp,
        GPUNodeLink **r_col, GPUNodeLink **r_lv, GPUNodeLink **r_dist, GPUNodeLink **r_shadow, GPUNodeLink **r_energy)
{
	GPUNodeLink *visifac;
	GPUNodeLink *shadowfac;

	GPU_link(mat, "lamp_visible",
		GPU_dynamic_uniform(&lamp->dynlayer, GPU_DYNAMIC_LAMP_DYNVISI, lamp->ob),
		GPU_material_builtin(mat, GPU_OBJECT_LAY),
		GPU_dynamic_uniform(lamp->dyncol, GPU_DYNAMIC_LAMP_DYNCOL, lamp->ob),
		GPU_dynamic_uniform(&lamp->dynenergy, GPU_DYNAMIC_LAMP_DYNENERGY, lamp->ob),
		r_col, r_energy);

	visifac = lamp_get_visibility(mat, lamp, r_lv, r_dist);

	shade_light_textures(mat, lamp, r_col, NULL);

	if (GPU_lamp_has_shadow_buffer(lamp) && GPU_lamp_has_point_shadow(lamp)) {
		/* Point: cube atlas sampled by shadow_point(); dynpersmat is view to light space
		 * (GPU_material_update_lamps). No VSM/CSM/filter variants here. */
		GPUNodeLink *vn, *inp;
		float point[4] = {lamp->d, lamp->clipend, 1.0f / lamp->size, 0.0f};

		GPU_link(mat, "shade_norm", GPU_material_builtin(mat, GPU_VIEW_NORMAL), &vn);
		GPU_link(mat, "shade_inp", vn, *r_lv, &inp);
		mat->dynproperty |= DYN_LAMP_PERSMAT;

		GPU_link(mat, "shadow_point_bi",
		         GPU_material_builtin(mat, GPU_VIEW_POSITION),
		         GPU_material_builtin(mat, GPU_VIEW_NORMAL),
		         GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
		         GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
		         gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias), GPU_uniform(point),
		         inp, &shadowfac);

		GPU_link(mat, "shadows_only", inp, shadowfac, gpu_lamp_uniform(lamp->shadow_color), r_shadow);
	}
	else if (GPU_lamp_has_shadow_buffer(lamp)) {
		GPUNodeLink *vn, *inp;

		GPU_link(mat, "shade_norm", GPU_material_builtin(mat, GPU_VIEW_NORMAL), &vn);
		GPU_link(mat, "shade_inp", vn, *r_lv, &inp);
		mat->dynproperty |= DYN_LAMP_PERSMAT;
		float twoSidedShadows = 0.0f;

		if (GPU_lamp_has_cascaded_shadow(lamp)) {
			GPULamp *cascade0 = lamp->cascade[0]; /* Medium */
			GPULamp *cascade1 = lamp->cascade[1]; /* Low */
			mat->dynproperty |= DYN_LAMP_IMAT;

			if (lamp->la->shadowmap_type == LA_SHADMAP_VARIANCE) {
				GPU_link(mat, "shadow_vsm_csm",
				         GPU_material_builtin(mat, GPU_VIEW_POSITION),
				         GPU_dynamic_texture(lamp->tex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
				         GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->la->bleedbias),
				         GPU_dynamic_texture(cascade0->tex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
				         GPU_dynamic_uniform((float *)cascade0->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         gpu_lamp_uniform(&cascade0->bias), gpu_lamp_uniform(&lamp->la->bleedbias),
				         GPU_dynamic_texture(cascade1->tex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
				         GPU_dynamic_uniform((float *)cascade1->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         gpu_lamp_uniform(&cascade1->bias), gpu_lamp_uniform(&lamp->la->bleedbias),
				         GPU_dynamic_uniform((float *)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
				         GPU_dynamic_uniform(&lamp->cascade_reference, GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_uniform(&lamp->cascade_split[0], GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_uniform(&lamp->cascade_split[1], GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_uniform(&lamp->la->shadow_frustum_size, GPU_DYNAMIC_NONE, NULL),
				         inp, &shadowfac);
			}
			else {
				float filtertype = (lamp->la->shadow_filter);
				/* PCSS in the cascades (needs samples > 1 and some Soft, like the single map). */
				float pcss[2] = {(float)lamp->la->samp, lamp->la->soft};
				if (lamp->la->shadow_filter == LA_SHADOW_FILTER_PCF_PENUMBRA) {
					filtertype = gpu_lamp_pcss(mat->scene, lamp->la) ? 4.0f : 0.0f;
				}
				GPU_link(mat, "shadow_simple_csm",
				         GPU_material_builtin(mat, GPU_VIEW_POSITION),
				         GPU_material_builtin(mat, GPU_VIEW_NORMAL),
				         GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
				         GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         GPU_dynamic_uniform(&lamp->bias, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&lamp->slopebias, GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_texture(cascade0->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
				         GPU_dynamic_uniform((float *)cascade0->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         GPU_dynamic_uniform(&cascade0->bias, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&cascade0->slopebias, GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_texture(cascade1->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
				         GPU_dynamic_uniform((float *)cascade1->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
				         GPU_dynamic_uniform(&cascade1->bias, GPU_DYNAMIC_NONE, NULL), GPU_dynamic_uniform(&cascade1->slopebias, GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_uniform((float *)lamp->dynimat, GPU_DYNAMIC_LAMP_DYNIMAT, lamp->ob),
				         GPU_dynamic_uniform(&lamp->cascade_reference, GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_uniform(&lamp->cascade_split[0], GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_uniform(&lamp->cascade_split[1], GPU_DYNAMIC_NONE, NULL),
				         GPU_dynamic_uniform(&lamp->la->shadow_frustum_size, GPU_DYNAMIC_NONE, NULL),
				         GPU_uniform(&filtertype), GPU_uniform(pcss), GPU_uniform(&twoSidedShadows), inp, &shadowfac);
			}

			/* Register the two cascade sub-lamps too, so GPU_material_update_lamps() refreshes
			 * their dynpersmat every frame (only the parent lamp is registered by add_user_list()
			 * below otherwise). */
			add_user_list(&mat->lamps, cascade0);
			add_user_list(&mat->lamps, cascade1);
		}
		else if (lamp->la->shadowmap_type == LA_SHADMAP_VARIANCE) {
			GPU_link(mat, "shadow_vsm",
			         GPU_material_builtin(mat, GPU_VIEW_POSITION),
			         GPU_dynamic_texture(lamp->tex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
			         GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
			         gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->la->bleedbias), inp, &shadowfac);
		}
		else {
			if (lamp->la->samp > 1 && lamp->la->soft >= 0.01f && lamp->la->shadow_filter != LA_SHADOW_FILTER_NONE &&
			    !gpu_lamp_pcss_dropped(mat->scene, lamp->la)) {
				float samp = lamp->la->samp;
				float samplesize = lamp->la->soft / lamp->la->shadow_frustum_size;
				if (lamp->la->shadow_filter == LA_SHADOW_FILTER_PCF) {
					GPU_link(mat, "shadow_pcf",
							 GPU_material_builtin(mat, GPU_VIEW_POSITION),
							 GPU_material_builtin(mat, GPU_VIEW_NORMAL),
							 GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
							 GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
							 gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias),
							 GPU_uniform(&samp), GPU_uniform(&samplesize), GPU_uniform(&twoSidedShadows), inp, &shadowfac);
				}
				if (lamp->la->shadow_filter == LA_SHADOW_FILTER_PCF_JITTER) {
					GPU_link(mat, "shadow_pcf_jitter",
							 GPU_material_builtin(mat, GPU_VIEW_POSITION),
							 GPU_material_builtin(mat, GPU_VIEW_NORMAL),
							 GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
							 GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
							 gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias),
							 GPU_dynamic_texture(GPU_texture_global_jitter_64(), GPU_DYNAMIC_SAMPLER_2DIMAGE, NULL),
							 GPU_uniform(&samp), GPU_uniform(&samplesize), GPU_uniform(&twoSidedShadows), inp, &shadowfac);
				}
				else if (lamp->la->shadow_filter == LA_SHADOW_FILTER_PCF_BAIL) {
					GPU_link(mat, "shadow_pcf_early_bail",
							 GPU_material_builtin(mat, GPU_VIEW_POSITION),
							 GPU_material_builtin(mat, GPU_VIEW_NORMAL),
							 GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
							 GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
							 gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias),
							 GPU_uniform(&samp), GPU_uniform(&samplesize), GPU_uniform(&twoSidedShadows), inp, &shadowfac);
				}
				else if (lamp->la->shadow_filter == LA_SHADOW_FILTER_PCF_PENUMBRA) {
					float clip[3] = {lamp->d, lamp->clipend, (lamp->type == LA_SUN) ? 1.0f : 0.0f};
					GPU_link(mat, "shadow_pcss",
							 GPU_material_builtin(mat, GPU_VIEW_POSITION),
							 GPU_material_builtin(mat, GPU_VIEW_NORMAL),
							 GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
							 GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob),
							 gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias),
							 GPU_uniform(&samp), GPU_uniform(&lamp->la->soft), GPU_uniform(&samplesize), GPU_uniform(clip),
							 GPU_uniform(&twoSidedShadows), inp, &shadowfac);
				}
			}
			else {
				float filtertype = (lamp->la->shadow_filter);
				GPU_link(mat, "shadow_simple",
			             GPU_material_builtin(mat, GPU_VIEW_POSITION),
						 GPU_material_builtin(mat, GPU_VIEW_NORMAL),
			             GPU_dynamic_texture(lamp->depthtex, GPU_DYNAMIC_SAMPLER_2DSHADOW, lamp->ob),
			             GPU_dynamic_uniform((float *)lamp->dynpersmat, GPU_DYNAMIC_LAMP_DYNPERSMAT, lamp->ob), GPU_uniform(&filtertype),
			             gpu_lamp_uniform(&lamp->bias), gpu_lamp_uniform(&lamp->slopebias), GPU_uniform(&twoSidedShadows), inp, &shadowfac);
			}
		}

		GPU_link(mat, "shadows_only", inp, shadowfac, gpu_lamp_uniform(lamp->shadow_color), r_shadow);

		/* No scene-geometry tint here: Enable Debug now always shows the
		 * per-cascade camera-fit box in the 3D view (drawobject.c) instead. */
	}
	else {
		GPU_link(mat, "set_rgb_one", r_shadow);
	}

	/* ensure shadow buffer and lamp textures will be updated */
	add_user_list(&mat->lamps, lamp);
	add_user_list(&lamp->materials, mat->ma);

	return visifac;
}
