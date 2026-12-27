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

/** \file blender/gpu/intern/gpu_codegen.h
 *  \ingroup gpu
 */


#ifndef __GPU_CODEGEN_H__
#define __GPU_CODEGEN_H__

#include "DNA_customdata_types.h"
#include "DNA_listBase.h"
#include "GPU_material.h"
#include "GPU_glew.h"

struct GPUNode;
struct GPUOutput;
struct GPUShader;
struct GPUVertexAttribs;
struct ListBase;
struct PreviewImage;

/* Pass Generation
 * - Takes a list of nodes and a desired output, and makes a pass. This
 *   will take ownership of the nodes and free them early if unused or
 *   at the end if used.
 */

typedef enum GPUDataSource {
	GPU_SOURCE_VEC_UNIFORM,
	GPU_SOURCE_BUILTIN,
	GPU_SOURCE_OPENGL_BUILTIN,
	GPU_SOURCE_TEX_PIXEL,
	GPU_SOURCE_TEX,
	GPU_SOURCE_ATTRIB
} GPUDataSource;

typedef enum {
	GPU_NODE_LINK_IMAGE_NONE = 0,
	GPU_NODE_LINK_IMAGE_BLENDER = 1,
	GPU_NODE_LINK_IMAGE_PREVIEW = 2,
	GPU_NODE_LINK_IMAGE_CUBE_MAP = 3,
	GPU_NODE_LINK_IMAGE_ARRAY = 4,
} GPUNodeLinkImage;

struct GPUNode {
	struct GPUNode *next, *prev;

	const char *name;

	/* Internal flag to mark nodes during pruning */
	bool tag;
	/* Shader stages that use the node (GPU_NODE_STAGE_*), set by GPU_generate_pass. */
	char stage;

	ListBase inputs;
	ListBase outputs;
};

struct GPUNodeLink {
	GPUNodeStack *socket;

	CustomDataType attribtype;
	const char *attribname;

	GPUNodeLinkImage image;
	bool image_isdata;

	bool texture;
	int texturesize;

	void *ptr1, *ptr2;

	bool dynamic;
	GPUDynamicType dynamictype;

	GPUType type;

	/* Refcount */
	int users;

	struct GPUTexture *dynamictex;
	struct GPUTexture **dynamictexptr;
	struct GPUTexture *ownedtex; /* texture array created for the link, freed with the input */

	GPUBuiltin builtin;
	GPUOpenGLBuiltin oglbuiltin;

	struct GPUOutput *output;
};

typedef struct GPUOutput {
	struct GPUOutput *next, *prev;

	GPUNode *node;
	GPUType type;      /* data type = length of vector/matrix */
	GPUNodeLink *link; /* output link */
	int id;            /* unique id as created by code generator */
} GPUOutput;

typedef struct GPUInput {
	struct GPUInput *next, *prev;

	GPUNode *node;

	GPUType type;                /* datatype */
	GPUDataSource source;        /* data source */

	int id;                      /* unique id as created by code generator */
	int texid;                   /* number for multitexture, starting from zero */
	int attribid;                /* id for vertex attributes */
	bool bindtex;                /* input is responsible for binding the texture? */
	bool definetex;              /* input is responsible for defining the pixel? */
	int textarget;               /* GL texture target, e.g. GL_TEXTURE_2D */
	GPUType textype;             /* datatype */

	struct Image *ima;           /* image */
	struct ImageUser *iuser;     /* image user */
	struct PreviewImage *prv;    /* preview images & icons */
	bool image_isdata;           /* image does not contain color data */
	float *dynamicvec;           /* vector data in case it is dynamic */
	GPUDynamicType dynamictype;  /* origin of the dynamic uniform */
	void *dynamicdata;           /* data source of the dynamic uniform */
	struct GPUTexture *tex;      /* input texture, only set at runtime */
	struct GPUTexture **texptr;
	int shaderloc;               /* id from opengl */
	char shadername[32];         /* name in shader */

	float vec[16];               /* vector data */
	GPUNodeLink *link;
	bool dynamictex;             /* dynamic? */
	CustomDataType attribtype;   /* attribute type */
	char attribname[MAX_CUSTOMDATA_LAYER_NAME]; /* attribute name */
	int attribfirst;             /* this is the first one that is bound */
	GPUType attribvartype;       /* type var<id>/att<id> was declared with (by the first one) */
	GPUBuiltin builtin;          /* builtin uniform */
	GPUOpenGLBuiltin oglbuiltin; /* opengl built in varying */
	/* GLSL Script header input: its name (without "u_"), so in_<name>(uv) can re-evaluate what
	 * is linked to it at another UV (codegen_print_script_inputs). */
	char script_in[48];
} GPUInput;

struct GPUPass {
	struct GPUPass *next, *prev;

	ListBase inputs;
	/* Arrays over the inputs above, built with them (they don't change afterwards): the textures
	 * (image, preview, texture, texture pointer) and the dynamic uniforms with a location. Binding a pass
	 * walks only these instead of the whole list, ~540 binds per frame in the 3D View. */
	struct GPUInput **texinputs;
	int tottexinputs;
	struct GPUInput **uniforminputs;
	int totuniforminputs;
	struct GPUShader *shader;
	char *fragmentcode;
	char *geometrycode;
	char *vertexcode;
	const char *libcode;
};

typedef struct GPUPass GPUPass;

/* Stages a node is generated in. A node reached from both the fragment outputs and the vertex
 * offset is computed in both shaders. */
enum {
	GPU_NODE_STAGE_FRAGMENT = (1 << 0),
	GPU_NODE_STAGE_VERTEX   = (1 << 1),
};

/* GLSL Script node, see GPU_link_script(). The user function main is renamed to <name>_main and
 * the wrapper (SCRIPT_ENTRY calling SCRIPT_MAIN) becomes <name>, the function the node calls. */
typedef struct GPUScriptCode {
	struct GPUScriptCode *next, *prev;
	char name[32];
	char *code;
	char *wrapper;
	bool use_time; /* the code reads TIME */
	/* Position in material->scripts when added (gpu_material_add_script), used as the GLSL
	 * "#line 1 <source_id>" source string number so a compile error log can be traced back to
	 * this node (source_id is id + 1; 0 is reserved for the material's own Fragment/Vertex/Geometry
	 * code, which has no owning bNode). See codegen_print_scripts and GPU_material_node_error. */
	int id;
	/* bNode->name of the GLSL Script node this code came from, for the editor to highlight it on a
	 * compile error. Empty when the caller did not pass one. */
	char orig_node_name[64];
} GPUScriptCode;

/* Optional vertex and geometry stages of a material pass. All zero keeps the classic shaders. */
typedef struct GPUPassStages {
	struct GPUNodeLink *vertex_offset; /* Material Output "Vertex Offset", added to VERTEX (mesh space) */
	const char *geomcode;              /* Material.geomcode: user void geometry() */
	int shell_layers;                  /* Fur Shells: layers including the base surface, < 2 disables */
	float shell_length;                /* Fur Shells: distance of the last layer along the normal */
	float shell_dir[3];                /* Fur Shells: normalized custom direction, zero uses the normal only */
	float shell_dir_strength;          /* Fur Shells: 0 = normal only (default), 1 = shell_dir only */
	float outline_width;               /* Outline: inverted hull width, 0 disables */
	int strand_density;                /* Strands: thin triangles emitted per input triangle, < 2 disables */
	float strand_length;               /* Strands: length along the normal */
	float strand_curvature;            /* Strands: bend of the tip away from the normal */
	float explode_factor;              /* Explode: triangles pushed apart along their normal, 0 disables */
	ListBase *scripts;                 /* GPUScriptCode */
	int sky_low;                       /* World Sky Quality: 1 = Low (SKY_LOW), 2 = Very Low (+ SKY_VERY_LOW) */
	bool alpha_clip;                   /* Web: Clip / Alpha to Coverage cut in the shader (WebGL has no alpha test) */
	bool water;                        /* Water material (USE_WATER) */
	bool water_simple;                 /* Water material with the lighter surface (WATER_SIMPLE) */
	int star_quality;                  /* World Star Quality: 1 = Medium (STARS_MEDIUM), 2 = Low (STARS_LOW) */
	bool shadow_pcss;                  /* Some lamp uses PCSS (SHADOW_PCSS) */
	bool shadow_csm;                   /* Some sun uses cascades (SHADOW_CSM) */
	bool probe_volume;                 /* Some Empty has a probe_volume (PROBE_VOLUME_GRID) */
	bool no_shadow_color;              /* 16 texture units and no colored shadows (NO_SHADOW_COLOR) */
	bool no_lamp_ies;                  /* 16 texture units and no IES lamp (NO_LAMP_IES) */
	int velocity_slot;                 /* TAA motion output (GPU_material_velocity_slot), 0 = none */
	bool velocity_write;               /* Opaque surface: writes its motion, else leaves the buffer as is */
	struct GPUNodeLink *tess_height;   /* node_tess_height(uv, image): enables the tessellation stages */
	float tess_factor;                 /* height in object units */
	float tess_level;
	float tess_distance;               /* 0 = no distance falloff */
	float tess_size[2], tess_ofs[2];   /* texture slot mapping */
} GPUPassStages;

GPUPass *GPU_generate_pass(ListBase *nodes, struct GPUNodeLink *outlinks[8],
                           struct GPUVertexAttribs *attribs, int *builtin, const char *fragcode, const char *vertcode,
                           const GPUMatType type, const char *name,
                           const bool use_opensubdiv,
						   const bool use_instancing,
						   const bool use_skinning,
						   const bool use_foliage,
                           const bool use_new_shading,
                           const GPUPassStages *stages);

struct GPUShader *GPU_pass_shader(GPUPass *pass);

void GPU_pass_bind(GPUPass *pass, double time, int mipmap);
void GPU_pass_load_images(GPUPass *pass, double time, int mipmap);
void GPU_pass_update_uniforms(GPUPass *pass);
void GPU_pass_unbind(GPUPass *pass);

void GPU_pass_free(GPUPass *pass);
void GPU_pass_free_nodes(ListBase *nodes);

void gpu_codegen_init(void);
void gpu_codegen_exit(void);

/* Material calls */

const char *GPU_builtin_name(GPUBuiltin builtin);
void gpu_material_add_node(struct GPUMaterial *material, struct GPUNode *node);
const char *gpu_material_add_script(struct GPUMaterial *material, const char *code, const char *wrapper,
                                    bool use_time, const char *orig_node_name);
/* Value of a GLSL Script "u_" uniform, owned by the material and read on every bind. */
float *gpu_material_add_script_uniform(struct GPUMaterial *material, const char *name, const float *value, int size);
int GPU_link_changed(struct GPUNodeLink *link);

#endif
