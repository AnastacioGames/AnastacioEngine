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

/** \file GPU_draw.h
 *  \ingroup gpu
 */

#ifndef __GPU_DRAW_H__
#define __GPU_DRAW_H__

#ifdef __cplusplus
extern "C" {
#endif

struct DupliObject;
struct ImBuf;
struct Image;
struct ImageUser;
struct GPUTexture;
struct MTexPoly;
struct Object;
struct RegionView3D;
struct Scene;
struct SmokeModifierData;
struct View3D;

/* OpenGL drawing functions related to shading. These are also
 * shared with the game engine, where there were previously
 * duplicates of some of these functions. */

/* Initialize
 * - sets the default Blender opengl state, if in doubt, check
 *   the contents of this function
 * - this is called when starting Blender, for opengl rendering,
 *   and for switching back from the game engine for example. */

void GPU_state_init(void);

/* Material drawing
 * - first the state is initialized by a particular object and
 *   it's materials
 * - after this, materials can be quickly enabled by their number,
 *   GPU_object_material_bind returns 0 if drawing should be skipped
 * - after drawing, the material must be disabled again */

void GPU_begin_object_materials(struct View3D *v3d, struct RegionView3D *rv3d,
                                struct Scene *scene, struct Object *ob, bool glsl, bool *do_alpha_after);
void GPU_end_object_materials(void);
bool GPU_object_materials_check(void);

int GPU_object_material_bind(int nr, void *attribs);
/* Same return value and attributes as GPU_object_material_bind, without binding the material. */
int GPU_object_material_attribs(int nr, void *attribs);
void GPU_object_material_unbind(void);

/* Probe Volume GI preview (view3d_draw_probes.c): the saved grids of the scene, bound per object by
 * the material draw like BL_BlenderShader does in the game. NULL/0 = none. */
typedef struct GPUViewportProbeVolume {
	struct GPUTexture *atlas;
	float min[3], max[3];
	int dims[3];
	float spacing;
} GPUViewportProbeVolume;
void GPU_viewport_probe_volumes_set(const GPUViewportProbeVolume *volumes, int count);
/* Cube of the world sky bound to every viewport material as the probe cube (NULL = off). */
void GPU_viewport_world_cube_set(struct GPUTexture *cube, float maxlod);
int GPU_object_material_visible(int nr, void *attribs);

void GPU_begin_dupli_object(struct DupliObject *dob);
void GPU_end_dupli_object(void);

void GPU_material_diffuse_get(int nr, float diff[4]);
bool GPU_material_use_matcaps_get(void);

void GPU_set_material_alpha_blend(int alphablend);
int GPU_get_material_alpha_blend(void);

/* TexFace drawing
 * - this is mutually exclusive with material drawing, a mesh should
 *   be drawn using one or the other
 * - passing NULL clears the state again */

int GPU_set_tpage(struct MTexPoly *mtexpoly, int mipmap, int transp);
void GPU_clear_tpage(bool force);

/* Lights
 * - returns how many lights were enabled
 * - this affects fixed functions materials and texface, not glsl */

int GPU_default_lights(void);
int GPU_scene_object_lights(
        struct Scene *scene, struct Object *ob,
        int lay, float viewmat[4][4], int ortho);

/* Mipmap settings
 * - turning mipmaps on frees textures (they need the mip levels); turning them off or
 *   changing linear/nearest only updates the filters (GPU_update_image_filters) */

void GPU_set_mipmap(struct Main *bmain, bool mipmap);
bool GPU_get_mipmap(void);
void GPU_set_linear_mipmap(bool linear);
bool GPU_get_linear_mipmap(void);
void GPU_paint_set_mipmap(struct Main *bmain, bool mipmap);

/* Anisotropic filtering settings
 * - updates the filters of bmain's loaded textures, no reload */
void GPU_set_anisotropic(struct Main *bmain, float value);
float GPU_get_anisotropic(void);

/* Reapplies min/mag filter and anisotropy to every loaded texture of bmain's images. */
void GPU_update_image_filters(struct Main *bmain);

/* Texture quality: mip levels dropped at upload (0 = full size, 1 = half, 2 = quarter),
 * never going below GPU_TEXTURE_QUALITY_MIN_SIZE. Only textures uploaded afterwards are
 * affected: free the images (GPU_free_images) to reload them. */
#define GPU_TEXTURE_QUALITY_MAX 2
#define GPU_TEXTURE_QUALITY_MIN_SIZE 256
void GPU_set_texture_quality(int level);
int GPU_get_texture_quality(void);

/* enable gpu mipmapping */
void GPU_set_gpu_mipmapping(struct Main *bmain, int gpu_mipmap);

/* Image updates and free
 * - these deal with images bound as opengl textures */

void GPU_paint_update_image(struct Image *ima, struct ImageUser *iuser, int x, int y, int w, int h);
void GPU_update_images_framechange(struct Main *bmain);
int GPU_update_image_time(struct Image *ima, double time);
int GPU_verify_image(
        struct Image *ima, struct ImageUser *iuser,
        int textarget, int tftile, bool compare, bool mipmap, bool is_data);
/* Bindcode of a file image already on the GPU without any GL call, 0 = use GPU_verify_image. */
unsigned int GPU_image_bindcode_fast(struct Image *ima, int textarget);
void GPU_create_gl_tex(
        unsigned int *bind, unsigned int *rect, float *frect, int rectw, int recth,
        int textarget, bool mipmap, bool use_hight_bit_depth, struct Image *ima);
void GPU_create_gl_tex_compressed(
        unsigned int *bind, unsigned int *pix, int x, int y, int mipmap,
        int textarget, struct Image *ima, struct ImBuf *ibuf);
bool GPU_upload_dxt_texture(struct ImBuf *ibuf);
/* tell imbuf which compressed formats KTX2 textures may transcode to (after GL init) */
void GPU_ktx2_init_formats(void);
void GPU_free_image(struct Image *ima);
void GPU_free_images(struct Main *bmain);
void GPU_free_images_anim(struct Main *bmain);
void GPU_free_images_old(struct Main *bmain);

/* smoke drawing functions */
void GPU_free_smoke(struct SmokeModifierData *smd);
void GPU_create_smoke(struct SmokeModifierData *smd, int highres);

/* Delayed free of OpenGL buffers by main thread */
void GPU_free_unused_buffers(struct Main *bmain);

#ifdef WITH_OPENSUBDIV
struct DerivedMesh;
void GPU_draw_update_fvar_offset(struct DerivedMesh *dm);
#endif

/* utilities */
void	GPU_select_index_set(int index);
void	GPU_select_index_get(int index, int *r_col);
int		GPU_select_to_index(unsigned int col);
void	GPU_select_to_index_array(unsigned int *col, const unsigned int size);

#ifdef __cplusplus
}
#endif

#endif
