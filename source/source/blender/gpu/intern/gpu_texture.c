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

#include "DNA_image_types.h"

#include "BLI_blenlib.h"
#include "BLI_utildefines.h"
#include "BLI_math_base.h"
#include "BLI_math_vector.h"
#include "BLI_rand.h"
#include "BLI_alloca.h"

#include "BKE_global.h"
#include "BKE_image.h"

#include "IMB_imbuf_types.h"

#include "GPU_debug.h"
#include "GPU_draw.h"
#include "GPU_extensions.h"
#include "GPU_framebuffer.h"
#include "GPU_glew.h"
#include "GPU_shader.h"
#include "GPU_texture.h"

#include "gpu_brdf_lut.h"

#ifdef __EMSCRIPTEN__
/* glew-es leaves these two WebGL2 entry points null: call Emscripten's own. */
extern void emscripten_glTexImage3D(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height,
                                    GLsizei depth, GLint border, GLenum format, GLenum type, const void *pixels);
extern void emscripten_glTexSubImage3D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint zoffset,
                                       GLsizei width, GLsizei height, GLsizei depth, GLenum format, GLenum type,
                                       const void *pixels);
#  undef glTexImage3D
#  undef glTexSubImage3D
#  define glTexImage3D emscripten_glTexImage3D
#  define glTexSubImage3D emscripten_glTexSubImage3D
#endif

#ifdef __EMSCRIPTEN__
/* The SH9 readback calls: GLEW keeps these in function pointers that stay null on the web, route
 * them to the WebGL2 entry points (see gpu_framebuffer.c). */
#  undef glGenBuffers
#  undef glBindBuffer
#  undef glBufferData
#  undef glDeleteBuffers
#  undef glGetBufferSubData
#  undef glFenceSync
#  undef glClientWaitSync
#  undef glDeleteSync
#  undef glGenFramebuffers
#  undef glBindFramebuffer
#  undef glDeleteFramebuffers
#  undef glFramebufferTexture2D
extern void glGenBuffers(GLsizei n, GLuint *buffers);
extern void glBindBuffer(GLenum target, GLuint buffer);
extern void glBufferData(GLenum target, GLsizeiptr size, const void *data, GLenum usage);
extern void glDeleteBuffers(GLsizei n, const GLuint *buffers);
extern void glGetBufferSubData(GLenum target, GLintptr offset, GLsizeiptr size, void *data);
extern GLsync glFenceSync(GLenum condition, GLbitfield flags);
extern GLenum glClientWaitSync(GLsync sync, GLbitfield flags, GLuint64 timeout);
extern void glDeleteSync(GLsync sync);
extern void glGenFramebuffers(GLsizei n, GLuint *framebuffers);
extern void glBindFramebuffer(GLenum target, GLuint framebuffer);
extern void glDeleteFramebuffers(GLsizei n, const GLuint *framebuffers);
extern void glFramebufferTexture2D(
    GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level);
#endif

static struct GPUTextureGlobal {
	GPUTexture *invalid_tex_1D; /* texture used in place of invalid textures (not loaded correctly, missing) */
	GPUTexture *invalid_tex_2D;
	GPUTexture *invalid_tex_3D;
	GPUTexture *jitter_64_tex;
	GPUTexture *brdf_lut_tex; /* see GPU_texture_global_brdf_lut */
	GPUTexture *depth_tex;
	GPUTexture *scene_color_tex; /* see GPU_texture_global_scene_color_ptr */
	int scene_color_requested;
	/* GPU particle screen-space collision: view*projection used to render depth_tex, cached
	 * alongside it so a 1-frame-delayed consumer (particle simulation, which runs before
	 * this frame's render) can reproject world-space positions into that texture's screen
	 * space. See RAS_Rasterizer::UpdateGlobalDepthTexture / RAS_ParticleBuffer::Update. */
	float depth_viewproj[16];
	int depth_viewproj_valid;
	/* GPU particle screen-space collision, "GPU Particle Collider" flavor: separate texture/
	 * matrix pair, populated by KX_KetsjiEngine::RenderCollisionDepthBuffer from objects
	 * flagged use_gpu_particle_collider. Kept independent from depth_tex/depth_viewproj above
	 * so this mechanism doesn't depend on (or interfere with) Depth Transparency materials. */
	GPUTexture *collider_depth_tex;
	float collider_depth_viewproj[16];
	int collider_depth_viewproj_valid;
} GG = {NULL, NULL, NULL, NULL};

/* GPUTexture */

struct GPUTexture {
	int w, h;           /* width/height */
	int number;         /* number for multitexture binding */
	int refcount;       /* reference count */
	GLenum target;      /* GL_TEXTURE_* */
	GLenum target_base; /* same as target, (but no multisample)
	                     * use it for unbinding */
	GLuint bindcode;    /* opengl identifier for texture */
	int fromblender;    /* we got the texture from Blender */

	GPUFrameBuffer *fb; /* GPUFramebuffer this texture is attached to */
	int fb_attachment;  /* slot the texture is attached to */
	int depth;          /* is a depth texture? if 3D how deep? */

	/* storage of a GPU_texture_create_nD 2D texture, for GPU_texture_resize_2D (0 otherwise) */
	GLenum internalformat, format, type;
};

static unsigned char *GPU_texture_convert_pixels(size_t length, const float *fpixels)
{
	unsigned char *pixels, *p;
	const float *fp = fpixels;
	const size_t len = 4 * length;

	p = pixels = MEM_callocN(sizeof(unsigned char) * len, "GPUTexturePixels");

	for (size_t a = 0; a < len; a++, p++, fp++)
		*p = unit_float_to_uchar_clamp((*fp));

	return pixels;
}

static void gpu_glTexSubImageEmpty(GLenum target, GLenum format, int x, int y, int w, int h)
{
	void *pixels = MEM_callocN(sizeof(char) * 4 * w * h, "GPUTextureEmptyPixels");

	if (target == GL_TEXTURE_1D)
		glTexSubImage1D(target, 0, x, w, format, GL_UNSIGNED_BYTE, pixels);
	else
		glTexSubImage2D(target, 0, x, y, w, h, format, GL_UNSIGNED_BYTE, pixels);

	MEM_freeN(pixels);
}

static GPUTexture *GPU_texture_create_nD(
        int w, int h, int n, const float *fpixels, int mode,
        GPUHDRType hdr_type, int components, int samples,
        char err_out[256])
{
	GLenum type, format, internalformat;
	void *pixels = NULL;
	GPU_profile_counters[GPU_PROFILE_TEXTURES]++;

	if (samples) {
		CLAMP_MAX(samples, GPU_max_color_texture_samples());
	}

	GPUTexture *tex = MEM_callocN(sizeof(GPUTexture), "GPUTexture");
	tex->w = w;
	tex->h = h;
	tex->number = -1;
	tex->refcount = 1;
	tex->target = (n == 1) ? GL_TEXTURE_1D : (samples ? GL_TEXTURE_2D_MULTISAMPLE : GL_TEXTURE_2D);
	tex->target_base = (n == 1) ? GL_TEXTURE_1D : GL_TEXTURE_2D;
	tex->depth = (mode & GPU_TEXTURE_DEPTH);
	tex->fb_attachment = -1;
	GPU_profile_log_texture(w, h, tex->depth, samples);

	glGenTextures(1, &tex->bindcode);

	if (!tex->bindcode) {
		if (err_out) {
			BLI_snprintf(err_out, 256, "GPUTexture: texture create failed: %d",
				(int)glGetError());
		}
		else {
			fprintf(stderr, "GPUTexture: texture create failed: %d\n",
				(int)glGetError());
		}
		GPU_texture_free(tex);
		return NULL;
	}

	if (!GPU_full_non_power_of_two_support()) {
		tex->w = power_of_2_max_i(tex->w);
		tex->h = power_of_2_max_i(tex->h);
	}

	tex->number = 0;
	glBindTexture(tex->target, tex->bindcode);

	if (tex->depth) {
		format = GL_DEPTH_COMPONENT;
#ifdef __EMSCRIPTEN__
		/* WebGL2/GLES3 reject the unsized GL_DEPTH_COMPONENT as a texImage2D
		 * internalformat; a sized format is mandatory there. GL_DEPTH_COMPONENT24
		 * is only a valid combination with GL_UNSIGNED_INT (GL_UNSIGNED_BYTE
		 * triggers "Invalid combination of format, type and internalFormat").
		 * It must match the depth renderbuffers (GL_DEPTH_COMPONENT24 in
		 * GPU_renderbuffer_create): WebGL2 refuses glBlitFramebuffer between
		 * depth attachments of different formats. */
		internalformat = GL_DEPTH_COMPONENT24;
		type = GL_UNSIGNED_INT;
#else
		internalformat = GL_DEPTH_COMPONENT;
		type = GL_UNSIGNED_BYTE;
#endif
	}
	else {
		type = GL_FLOAT;

		if (components == 4) {
			format = GL_RGBA;
			switch (hdr_type) {
				case GPU_HDR_NONE:
					internalformat = GL_RGBA8;
					break;
				/* the following formats rely on ARB_texture_float or OpenGL 3.0 */
				case GPU_HDR_HALF_FLOAT:
					internalformat = GL_RGBA16F_ARB;
					break;
				case GPU_HDR_FULL_FLOAT:
					internalformat = GL_RGBA32F_ARB;
					break;
				default:
					break;
			}
		}
		else if (components == 2) {
			/* these formats rely on ARB_texture_rg or OpenGL 3.0 */
			format = GL_RG;
			switch (hdr_type) {
				case GPU_HDR_NONE:
					internalformat = GL_RG8;
					break;
				case GPU_HDR_HALF_FLOAT:
					internalformat = GL_RG16F;
					break;
				case GPU_HDR_FULL_FLOAT:
					internalformat = GL_RG32F;
					break;
				default:
					break;
			}
		}

		if (hdr_type == GPU_HDR_NONE) {
			/* GL_RGBA8/GL_RG8 are only valid with GL_UNSIGNED_BYTE data under
			 * WebGL2/GLES3 (glTexImage2D rejects RGBA8+FLOAT as an invalid
			 * format/type/internalformat combination), so this must apply even
			 * when there are no initial pixels to upload. */
			type = GL_UNSIGNED_BYTE;
			if (fpixels) {
				pixels = GPU_texture_convert_pixels((size_t)w * (size_t)h, fpixels);
			}
		}
	}

	if (tex->target == GL_TEXTURE_1D) {
		glTexImage1D(tex->target, 0, internalformat, tex->w, 0, format, type, NULL);

		if (fpixels) {
			glTexSubImage1D(tex->target, 0, 0, w, format, type,
				pixels ? pixels : fpixels);

			if (tex->w > w) {
				gpu_glTexSubImageEmpty(tex->target, format, w, 0, tex->w - w, 1);
			}
		}
	}
	else {
		if (samples) {
			glTexImage2DMultisample(tex->target, samples, internalformat, tex->w, tex->h, true);
		}
		else {
			glTexImage2D(tex->target, 0, internalformat, tex->w, tex->h, 0,
			             format, type, NULL);
			tex->internalformat = internalformat;
			tex->format = format;
			tex->type = type;
		}

		if (fpixels) {
			glTexSubImage2D(tex->target, 0, 0, 0, w, h,
				format, type, pixels ? pixels : fpixels);

			if (tex->w > w) {
				gpu_glTexSubImageEmpty(tex->target, format, w, 0, tex->w - w, tex->h);
			}
			if (tex->h > h) {
				gpu_glTexSubImageEmpty(tex->target, format, 0, h, w, tex->h - h);
			}
		}
	}

	if (pixels)
		MEM_freeN(pixels);

	if (tex->depth) {
		glTexParameteri(tex->target_base, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
#ifdef __EMSCRIPTEN__
		/* WebGL2: a depth texture with linear filtering and no compare mode is incomplete and
		 * samples as 0 (soft particles faded every sprite away). */
		glTexParameteri(tex->target_base, GL_TEXTURE_MAG_FILTER,
		                (mode & GPU_TEXTURE_DEPTH_COMPARE) ? GL_LINEAR : GL_NEAREST);
#else
		glTexParameteri(tex->target_base, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
#endif
		if (mode & GPU_TEXTURE_DEPTH_COMPARE) {
			glTexParameteri(tex->target_base, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_R_TO_TEXTURE);
			glTexParameteri(tex->target_base, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
		}
#ifndef __EMSCRIPTEN__
		/* GL_DEPTH_TEXTURE_MODE was removed in GLES3/WebGL2 (core profile);
		 * shadow shaders there read the depth channel directly. */
		glTexParameteri(tex->target_base, GL_DEPTH_TEXTURE_MODE, GL_INTENSITY);
#endif
	}
	else {
		glTexParameteri(tex->target_base, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(tex->target_base, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	}

	if (tex->target_base != GL_TEXTURE_1D) {
		glTexParameteri(tex->target_base, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(tex->target_base, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	else
		glTexParameteri(tex->target_base, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);

	return tex;
}

static bool gpu_texture_check_capacity(GPUTexture *tex,
                                       GLenum internalformat,
                                       GLenum data_format,
                                       GLenum data_type)
{
  if (GPU_type_matches(GPU_DEVICE_ATI, GPU_OS_WIN, GPU_DRIVER_ANY) ||
      GPU_type_matches(GPU_DEVICE_NVIDIA, GPU_OS_MAC, GPU_DRIVER_OFFICIAL) ||
      GPU_type_matches(GPU_DEVICE_ATI, GPU_OS_UNIX, GPU_DRIVER_OFFICIAL)) {
    /* Some AMD drivers have a faulty `GL_PROXY_TEXTURE_..` check.
     * (see T55888, T56185, T59351).
     * Checking with `GL_PROXY_TEXTURE_..` doesn't prevent `Out Of Memory` issue,
     * it just states that the OGL implementation can support the texture.
     * So manually check the maximum size and maximum number of layers.
     * Same thing happens on Nvidia/macOS 10.15 (T78175). */

     if ((tex->depth < 0) || (tex->depth > GPU_max_texture_size())) {
       return false;
     }

     if ((tex->h < 0) || (tex->h > GPU_max_texture_size())) {
       return false;
     }

     if ((tex->w < 0) || (tex->w > GPU_max_texture_size())) {
       return false;
     }

     return true;
  }
  else {
    glTexImage3D(GL_PROXY_TEXTURE_3D, 0, internalformat, tex->w, tex->h, tex->depth, 0, data_format, data_type, NULL);
    int width = 0;
    glGetTexLevelParameteriv(GL_PROXY_TEXTURE_3D, 0, GL_TEXTURE_WIDTH, &width);

    return (width > 0);
  }
}

GPUTexture *GPU_texture_create_3D(int w, int h, int depth, int channels, const float *fpixels)
{
	GLenum type, format, internalformat;
	void *pixels = NULL;
  bool ret;

	GPUTexture *tex = MEM_callocN(sizeof(GPUTexture), "GPUTexture");
	tex->w = w;
	tex->h = h;
	tex->depth = depth;
	tex->number = -1;
	tex->refcount = 1;
	tex->target = GL_TEXTURE_3D;
	tex->target_base = GL_TEXTURE_3D;

	glGenTextures(1, &tex->bindcode);

	if (!tex->bindcode) {
		fprintf(stderr, "GPUTexture: texture create failed: %d\n",
			(int)glGetError());
		GPU_texture_free(tex);
		return NULL;
	}

	tex->number = 0;
	glBindTexture(tex->target, tex->bindcode);

	GPU_ASSERT_NO_GL_ERRORS("3D glBindTexture");

	type = GL_FLOAT;
	if (channels == 4) {
		format = GL_RGBA;
		internalformat = GL_RGBA8;
	}
	else {
		format = GL_RED;
		internalformat = GL_INTENSITY8;
	}

  bool rescale = false;
  ret = gpu_texture_check_capacity(tex, internalformat, format, type);

  /* Find largest texture possible */
  while (ret == false) {
    rescale = true;
    tex->w /= 2;
    tex->h /= 2;
    tex->depth /= 2;
    /* really unlikely to happen but keep this just in case */
    if (tex->w == 0 || tex->depth == 0) {
      break;
    }
    ret = gpu_texture_check_capacity(tex, internalformat, format, type);
  }

	/* really unlikely to happen but keep this just in case */
	tex->w = max_ii(tex->w, 1);
	tex->h = max_ii(tex->h, 1);
	tex->depth = max_ii(tex->depth, 1);

#if 0
	if (fpixels)
		pixels = GPU_texture_convert_pixels(w*h*depth, fpixels);
#endif

	GPU_ASSERT_NO_GL_ERRORS("3D glTexImage3D");

	/* hardcore stuff, 3D texture rescaling - warning, this is gonna hurt your performance a lot, but we need it
	 * for gooseberry */
	if (rescale && fpixels) {
		/* FIXME: should these be floating point? */
		const unsigned int xf = w / tex->w, yf = h / tex->h, zf = depth / tex->depth;
		float *tex3d = MEM_mallocN(channels * sizeof(float) * tex->w * tex->h * tex->depth, "tex3d");

		GPU_print_error_debug("You need to scale a 3D texture, feel the pain!");

		for (unsigned k = 0; k < tex->depth; k++) {
			for (unsigned j = 0; j < tex->h; j++) {
				for (unsigned i = 0; i < tex->w; i++) {
					/* obviously doing nearest filtering here,
					 * it's going to be slow in any case, let's not make it worse */
					float xb = i * xf;
					float yb = j * yf;
					float zb = k * zf;
					unsigned int offset = k * (tex->w * tex->h) + i * tex->h + j;
					unsigned int offset_orig = (zb) * (w * h) + (xb) * h + (yb);

					if (channels == 4) {
						tex3d[offset * 4] = fpixels[offset_orig * 4];
						tex3d[offset * 4 + 1] = fpixels[offset_orig * 4 + 1];
						tex3d[offset * 4 + 2] = fpixels[offset_orig * 4 + 2];
						tex3d[offset * 4 + 3] = fpixels[offset_orig * 4 + 3];
					}
					else
						tex3d[offset] = fpixels[offset_orig];
				}
			}
		}

		glTexImage3D(tex->target, 0, internalformat, tex->w, tex->h, tex->depth, 0, format, type, tex3d);

		MEM_freeN(tex3d);
	}
	else {
		if (fpixels) {
			glTexImage3D(tex->target, 0, internalformat, tex->w, tex->h, tex->depth, 0, format, type, fpixels);
			GPU_ASSERT_NO_GL_ERRORS("3D glTexSubImage3D");
		}
	}


	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

	if (pixels)
		MEM_freeN(pixels);

	GPU_texture_unbind(tex);

	return tex;
}

GPUTexture *GPU_texture_from_blender(Image *ima, ImageUser *iuser, int textarget, bool is_data, double time, int mipmap)
{
	int gputt;
	/* see GPUInput::textarget: it can take two values - GL_TEXTURE_2D and GL_TEXTURE_CUBE_MAP
	 * these values are correct for glDisable, so textarget can be safely used in
	 * GPU_texture_bind/GPU_texture_unbind through tex->target_base */
	if (textarget == GL_TEXTURE_2D)
		gputt = TEXTARGET_TEXTURE_2D;
	else
		gputt = TEXTARGET_TEXTURE_CUBE_MAP;

	/* already on the GPU: no bind, no unbind (GPU_pass_bind binds it on its unit) */
	if (ima->gputexture[gputt]) {
		const unsigned int fast = GPU_image_bindcode_fast(ima, textarget);
		if (fast != 0) {
			GPU_update_image_time(ima, time);
			ima->gputexture[gputt]->bindcode = fast;
			return ima->gputexture[gputt];
		}
	}

	/* this binds a texture, so that's why to restore it to 0 */
	GLint bindcode = GPU_verify_image(ima, iuser, textarget, 0, 0, mipmap, is_data);
	GPU_update_image_time(ima, time);

	if (ima->gputexture[gputt]) {
		ima->gputexture[gputt]->bindcode = bindcode;
		glBindTexture(textarget, 0);
		return ima->gputexture[gputt];
	}

	GPUTexture *tex = MEM_callocN(sizeof(GPUTexture), "GPUTexture");
	tex->bindcode = bindcode;
	tex->number = -1;
	tex->refcount = 1;
	tex->target = textarget;
	tex->target_base = textarget;
	tex->fromblender = 1;

	ima->gputexture[gputt] = tex;

	if (!glIsTexture(tex->bindcode)) {
		GPU_ASSERT_NO_GL_ERRORS("Blender Texture Not Loaded");
	}
	else {
		GLint w, h, border;

		GLenum gettarget;

		if (textarget == GL_TEXTURE_2D)
			gettarget = GL_TEXTURE_2D;
		else
			gettarget = GL_TEXTURE_CUBE_MAP_POSITIVE_X;

#ifdef __EMSCRIPTEN__
		/* GLES/WebGL nao tem glGetTexLevelParameteriv (chamada vira "null function" no wasm):
		 * as dimensoes vem do ImBuf da imagem. */
		(void)gettarget; (void)border; (void)w; (void)h;
		{
			void *lock;
			ImBuf *ibuf = BKE_image_acquire_ibuf(ima, iuser, &lock);
			tex->w = ibuf ? ibuf->x : 0;
			tex->h = ibuf ? ibuf->y : 0;
			BKE_image_release_ibuf(ima, ibuf, lock);
		}
#else
		glBindTexture(textarget, tex->bindcode);
		glGetTexLevelParameteriv(gettarget, 0, GL_TEXTURE_WIDTH, &w);
		glGetTexLevelParameteriv(gettarget, 0, GL_TEXTURE_HEIGHT, &h);
		glGetTexLevelParameteriv(gettarget, 0, GL_TEXTURE_BORDER, &border);

		tex->w = w - border;
		tex->h = h - border;
#endif
	}

	glBindTexture(textarget, 0);

	return tex;
}

GPUTexture *GPU_texture_from_preview(PreviewImage *prv, int mipmap)
{
	GPUTexture *tex = prv->gputexture[0];
	GLuint bindcode = 0;

	if (tex)
		bindcode = tex->bindcode;

	/* this binds a texture, so that's why we restore it to 0 */
	if (bindcode == 0) {
		GPU_create_gl_tex(&bindcode, prv->rect[0], NULL, prv->w[0], prv->h[0], GL_TEXTURE_2D, mipmap, 0, NULL);
	}
	if (tex) {
		tex->bindcode = bindcode;
		glBindTexture(GL_TEXTURE_2D, 0);
		return tex;
	}

	tex = MEM_callocN(sizeof(GPUTexture), "GPUTexture");
	tex->bindcode = bindcode;
	tex->number = -1;
	tex->refcount = 1;
	tex->target = GL_TEXTURE_2D;
	tex->target_base = GL_TEXTURE_2D;

	prv->gputexture[0] = tex;

	if (!glIsTexture(tex->bindcode)) {
		GPU_ASSERT_NO_GL_ERRORS("Blender Texture Not Loaded");
	}
	else {
		GLint w, h;

#ifdef __EMSCRIPTEN__
		(void)w; (void)h;
		tex->w = prv->w[0];
		tex->h = prv->h[0];
#else
		glBindTexture(GL_TEXTURE_2D, tex->bindcode);
		glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w);
		glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h);

		tex->w = w;
		tex->h = h;
#endif
	}

	glBindTexture(GL_TEXTURE_2D, 0);

	return tex;

}

GPUTexture *GPU_texture_create_1D(int w, const float *fpixels, char err_out[256])
{
	GPUTexture *tex = GPU_texture_create_nD(w, 1, 1, fpixels, GPU_TEXTURE_MODE_NONE, GPU_HDR_NONE, 4, 0, err_out);

	if (tex)
		GPU_texture_unbind(tex);

	return tex;
}

GPUTexture *GPU_texture_create_2D(int w, int h, const float *fpixels, GPUHDRType hdr, char err_out[256])
{
	GPUTexture *tex = GPU_texture_create_nD(w, h, 2, fpixels, GPU_TEXTURE_MODE_NONE, hdr, 4, 0, err_out);

	if (tex)
		GPU_texture_unbind(tex);

	return tex;
}
/* Empty color cube map with a mip chain, for render-to-cube (light probes). Faces are filled through
 * framebuffers and the mips regenerated with GPU_texture_generate_mipmap() after each capture. */
GPUTexture *GPU_texture_create_cube(int size, GPUHDRType hdr, char err_out[256])
{
	GPUTexture *tex = MEM_callocN(sizeof(GPUTexture), "GPUTexture");
	tex->w = tex->h = size;
	tex->number = -1;
	tex->refcount = 1;
	tex->target = tex->target_base = GL_TEXTURE_CUBE_MAP;
	tex->fb_attachment = -1;

	glGenTextures(1, &tex->bindcode);
	if (!tex->bindcode) {
		if (err_out) {
			BLI_snprintf(err_out, 256, "GPUTexture: cube texture create failed: %d", (int)glGetError());
		}
		GPU_texture_free(tex);
		return NULL;
	}

	GLenum internalformat = (hdr == GPU_HDR_NONE) ? GL_RGBA8 : GL_RGBA16F_ARB;
	GLenum type = (hdr == GPU_HDR_NONE) ? GL_UNSIGNED_BYTE : GL_FLOAT;

	tex->internalformat = internalformat;
	tex->number = 0;
	glBindTexture(GL_TEXTURE_CUBE_MAP, tex->bindcode);
	for (int face = 0; face < 6; face++) {
		glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, internalformat, size, size, 0, GL_RGBA, type, NULL);
	}
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
	glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

	GPU_texture_unbind(tex);

	return tex;
}

/* Diffuse light of a cube map (probe capture) as SH9, in the layout of env_sh9() (cosine lobe / pi
 * and the basis constants folded in). Reads back the first mip of 16 px or less per face, so call it
 * after GPU_texture_generate_mipmap() and only on captures, not per frame. False on WebGL (no
 * glGetTexImage); the shader then keeps its taps. */
/* Diffuse SH9 of 6 square faces (RGBA, row 0 at tc = -1), cosine lobe / pi folded in. */
static void gpu_cube_project_sh9(const float *rgba, int w, float r_coef[9][3])
{
	const float band[3] = {1.0f, 2.0f / 3.0f, 0.25f};
	float acc[9][3] = {{0.0f}};
	float total = 0.0f;

	for (int f = 0; f < 6; f++) {
		for (int j = 0; j < w; j++) {
			for (int i = 0; i < w; i++) {
				/* GL cube face selection inverted: sc, tc in -1..1 */
				float sc = (i + 0.5f) / w * 2.0f - 1.0f;
				float tc = (j + 0.5f) / w * 2.0f - 1.0f;
				float d[3];
				switch (f) {
					case 0: d[0] = 1.0f; d[1] = -tc; d[2] = -sc; break;
					case 1: d[0] = -1.0f; d[1] = -tc; d[2] = sc; break;
					case 2: d[0] = sc; d[1] = 1.0f; d[2] = tc; break;
					case 3: d[0] = sc; d[1] = -1.0f; d[2] = -tc; break;
					case 4: d[0] = sc; d[1] = -tc; d[2] = 1.0f; break;
					default: d[0] = -sc; d[1] = -tc; d[2] = -1.0f; break;
				}
				float len2 = 1.0f + sc * sc + tc * tc;
				float dw = 1.0f / (len2 * sqrtf(len2)); /* texel solid angle, up to a constant */
				mul_v3_fl(d, 1.0f / sqrtf(len2));
				const float *c = rgba + 4 * ((f * w + j) * w + i);
				const float y[9] = {
					0.282095f,
					0.488603f * d[1], 0.488603f * d[2], 0.488603f * d[0],
					1.092548f * d[0] * d[1], 1.092548f * d[1] * d[2], 0.315392f * (3.0f * d[2] * d[2] - 1.0f),
					1.092548f * d[0] * d[2], 0.546274f * (d[0] * d[0] - d[1] * d[1]),
				};
				for (int k = 0; k < 9; k++) {
					madd_v3_v3fl(acc[k], c, y[k] * dw);
				}
				total += dw;
			}
		}
	}

	const float weight = 4.0f * (float)M_PI / total;
	for (int k = 0; k < 9; k++) {
		mul_v3_v3fl(r_coef[k], acc[k], weight * band[k == 0 ? 0 : (k < 4 ? 1 : 2)]);
	}
}

/* Async readback of a cube's low mip into a pixel buffer: the GPU copies it after the capture and
 * the projection runs some frames later, when the fence says the copy is done, so nothing stalls. */
struct GPUCubeSH9Reader {
	GLuint pbo;
	GLuint fbo; /* faces are read through a framebuffer (faster than glGetTexImage, and WebGL has none) */
	GLsync fence;
	int w;
	size_t size;
	bool is_float; /* web only: the cube is half float, read as GL_FLOAT */
};

GPUCubeSH9Reader *GPU_cube_sh9_reader_create(void)
{
	return MEM_callocN(sizeof(GPUCubeSH9Reader), __func__);
}

void GPU_cube_sh9_reader_free(GPUCubeSH9Reader *reader)
{
	if (reader->fence) {
		glDeleteSync(reader->fence);
	}
	if (reader->pbo) {
		glDeleteBuffers(1, &reader->pbo);
	}
	if (reader->fbo) {
		glDeleteFramebuffers(1, &reader->fbo);
	}
	MEM_freeN(reader);
}

bool GPU_cube_sh9_reader_request(GPUCubeSH9Reader *reader, GPUTexture *tex)
{
	if (reader->fence || !tex || tex->target != GL_TEXTURE_CUBE_MAP) {
		return false;
	}
	int lod = 0, w = tex->w;
	while (w > 16) {
		w >>= 1;
		lod++;
	}
#ifdef __EMSCRIPTEN__
	/* The web cube is RGBA8 unless the browser can render to half float. */
	const bool is_float = tex->internalformat == GL_RGBA16F_ARB;
	const size_t texel = is_float ? 4 * sizeof(float) : 4;
#else
	const size_t texel = 4 * sizeof(float);
#endif
	const size_t face = texel * w * w;
	if (!reader->pbo) {
		glGenBuffers(1, &reader->pbo);
	}
	glBindBuffer(GL_PIXEL_PACK_BUFFER, reader->pbo);
	if (reader->size != 6 * face) {
		reader->size = 6 * face;
		glBufferData(GL_PIXEL_PACK_BUFFER, reader->size, NULL, GL_STREAM_READ);
	}
	reader->w = w;
#ifdef __EMSCRIPTEN__
	reader->is_float = is_float;
#endif
	glPixelStorei(GL_PACK_ALIGNMENT, 4);
#ifndef __EMSCRIPTEN__
	const bool is_float = true;
#endif
	/* Read through a framebuffer, on desktop too: glGetTexImage of the half float cube into the PBO
	 * cost ~0.55 ms of CPU per request there, glReadPixels ~0.03 ms (Probe Volume GI, 2026-11-03). */
	GLint prev = 0;
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prev);
	if (!reader->fbo) {
		glGenFramebuffers(1, &reader->fbo);
	}
	glBindFramebuffer(GL_READ_FRAMEBUFFER, reader->fbo);
	for (int f = 0; f < 6; f++) {
		glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + f,
		                       tex->bindcode, lod);
		glReadPixels(0, 0, w, w, GL_RGBA, is_float ? GL_FLOAT : GL_UNSIGNED_BYTE, (void *)(f * face));
	}
	glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X, 0, 0);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, prev);
	glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
	reader->fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
	glFlush();
	return true;
}

bool GPU_cube_sh9_reader_poll(GPUCubeSH9Reader *reader, float r_coef[9][3])
{
	if (!reader->fence) {
		return false;
	}
	GLenum status = glClientWaitSync(reader->fence, 0, 0);
	if (status != GL_ALREADY_SIGNALED && status != GL_CONDITION_SATISFIED) {
		return false;
	}
	glDeleteSync(reader->fence);
	reader->fence = NULL;

	const int w = reader->w;
	float *rgba = MEM_mallocN(sizeof(float[4]) * 6 * w * w, __func__);
	glBindBuffer(GL_PIXEL_PACK_BUFFER, reader->pbo);
#ifdef __EMSCRIPTEN__
	if (reader->is_float) {
		glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, reader->size, rgba);
	}
	else {
	unsigned char *bytes = MEM_mallocN(reader->size, __func__);
	glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, reader->size, bytes);
	for (size_t i = 0; i < reader->size; i++) {
		rgba[i] = bytes[i] * (1.0f / 255.0f);
	}
	MEM_freeN(bytes);
	}
#else
	glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, reader->size, rgba);
#endif
	glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
	gpu_cube_project_sh9(rgba, w, r_coef);
	MEM_freeN(rgba);
	return true;
}

GPUTexture *GPU_texture_create_2D_multisample(
        int w, int h, const float *fpixels, GPUHDRType hdr, int samples, char err_out[256])
{
	GPUTexture *tex = GPU_texture_create_nD(w, h, 2, fpixels, GPU_TEXTURE_MODE_NONE, hdr, 4, samples, err_out);

	if (tex)
		GPU_texture_unbind(tex);

	return tex;
}

/* Reallocates the storage of a 2D texture made by GPU_texture_create_nD (render target, shadow
 * map) at a new size, keeping the same texture object: materials and framebuffers that reference
 * it stay valid. Contents are undefined afterwards. */
bool GPU_texture_resize_2D(GPUTexture *tex, int w, int h)
{
	if (tex->target != GL_TEXTURE_2D || tex->internalformat == 0 || w <= 0 || h <= 0)
		return false;

	if (!GPU_full_non_power_of_two_support()) {
		w = power_of_2_max_i(w);
		h = power_of_2_max_i(h);
	}

	GLint prev = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev);
	glBindTexture(GL_TEXTURE_2D, tex->bindcode);
	glTexImage2D(GL_TEXTURE_2D, 0, tex->internalformat, w, h, 0, tex->format, tex->type, NULL);
	glBindTexture(GL_TEXTURE_2D, prev);

	tex->w = w;
	tex->h = h;
	return true;
}

GPUTexture *GPU_texture_create_depth(int w, int h, bool compare, char err_out[256])
{
	const int mode = GPU_TEXTURE_DEPTH | (compare ? GPU_TEXTURE_DEPTH_COMPARE : 0);
	GPUTexture *tex = GPU_texture_create_nD(w, h, 2, NULL, mode, GPU_HDR_NONE, 1, 0, err_out);

	if (tex)
		GPU_texture_unbind(tex);

	return tex;
}
GPUTexture *GPU_texture_create_depth_multisample(int w, int h, int samples, bool compare, char err_out[256])
{
	const int mode = GPU_TEXTURE_DEPTH | (compare ? GPU_TEXTURE_DEPTH_COMPARE : 0);
	GPUTexture *tex = GPU_texture_create_nD(w, h, 2, NULL, mode, GPU_HDR_NONE, 1, samples, err_out);

	if (tex)
		GPU_texture_unbind(tex);

	return tex;
}

/**
 * A shadow map for VSM needs two components (depth and depth^2)
 */
GPUTexture *GPU_texture_create_vsm_shadow_map(int size, char err_out[256])
{
	GPUTexture *tex = GPU_texture_create_nD(size, size, 2, NULL, GPU_TEXTURE_MODE_NONE, GPU_HDR_FULL_FLOAT, 2, 0, err_out);

	if (tex) {
		/* Now we tweak some of the settings */
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		GPU_texture_unbind(tex);
	}

	return tex;
}

GPUTexture *GPU_texture_create_2D_procedural(int w, int h, const float *pixels, bool repeat, bool filter, char err_out[256])
{
	GPUTexture *tex = GPU_texture_create_nD(w, h, 2, pixels, GPU_TEXTURE_MODE_NONE, GPU_HDR_HALF_FLOAT, 2, 0, err_out);

	if (tex) {
		/* Now we tweak some of the settings */
		if (repeat) {
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		}
		if (!filter) {
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		}

		GPU_texture_unbind(tex);
	}

	return tex;
}

GPUTexture *GPU_texture_create_1D_procedural(int w, const float *pixels, char err_out[256])
{
	GPUTexture *tex = GPU_texture_create_nD(w, 0, 1, pixels, GPU_TEXTURE_MODE_NONE, GPU_HDR_HALF_FLOAT, 2, 0, err_out);

	if (tex) {
		/* Now we tweak some of the settings */
		glTexParameteri(GL_TEXTURE_1D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_1D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_1D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);

		GPU_texture_unbind(tex);
	}

	return tex;
}

GPUTexture *GPU_texture_create_jitter(int w)
{
	float *jitter = BLI_array_alloca(jitter, w * w * 2);
	int i;

	for (i = 0; i < (w * w); i++) {
		jitter[i * 2] = 2.0f * BLI_frand() - 1.0f;
		jitter[i * 2 + 1] = 2.0f * BLI_frand() - 1.0f;
		normalize_v2(&jitter[i * 2]);
	}

	return GPU_texture_create_2D_procedural(w, w, jitter, true, true, NULL);
}

GPUTexture *GPU_texture_global_jitter_64(void)
{
	return GG.jitter_64_tex;
}

static GPUTexture *gpu_texture_create_brdf_lut(void)
{
	/* RGBA16F is filterable in core GL 3.0 and WebGL2, no extension needed. Without float
	 * textures stay NULL: an incomplete texture would read as black specular. */
#ifndef __EMSCRIPTEN__
	if (!(GLEW_VERSION_3_0 || GLEW_ARB_texture_float)) {
		return NULL;
	}
#endif
	GPUTexture *tex = GPU_texture_create_nD(GPU_BRDF_LUT_SIZE, GPU_BRDF_LUT_SIZE, 2, gpu_brdf_lut,
	                                        GPU_TEXTURE_MODE_NONE, GPU_HDR_HALF_FLOAT, 4, 0, NULL);
	if (tex) {
		GPU_texture_unbind(tex);
	}
	return tex;
}

GPUTexture *GPU_texture_global_brdf_lut(void)
{
	return GG.brdf_lut_tex;
}

GPUTexture **GPU_texture_global_depth_ptr(void)
{
	return &GG.depth_tex;
}

void GPU_texture_set_global_depth(GPUTexture *depthtex)
{
	if (depthtex) {
		GG.depth_tex = depthtex;
	}
	else {
		GG.depth_tex = GG.invalid_tex_2D;
		GG.depth_viewproj_valid = 0;
	}
}

GPUTexture **GPU_texture_global_scene_color_ptr(void)
{
	return &GG.scene_color_tex;
}

void GPU_texture_set_global_scene_color(GPUTexture *colortex)
{
	GG.scene_color_tex = colortex ? colortex : GG.invalid_tex_2D;
}

void GPU_texture_scene_color_request(void)
{
	GG.scene_color_requested = 1;
}

int GPU_texture_scene_color_requested(void)
{
	return GG.scene_color_requested;
}

void GPU_texture_set_global_depth_viewproj(const float viewproj[16])
{
	memcpy(GG.depth_viewproj, viewproj, sizeof(GG.depth_viewproj));
	GG.depth_viewproj_valid = 1;
}

int GPU_texture_get_global_depth_viewproj(float r_viewproj[16])
{
	if (!GG.depth_viewproj_valid) {
		return 0;
	}
	memcpy(r_viewproj, GG.depth_viewproj, sizeof(GG.depth_viewproj));
	return 1;
}

GPUTexture **GPU_texture_global_collider_depth_ptr(void)
{
	return &GG.collider_depth_tex;
}

void GPU_texture_set_global_collider_depth(GPUTexture *depthtex)
{
	if (depthtex) {
		GG.collider_depth_tex = depthtex;
	}
	else {
		GG.collider_depth_tex = GG.invalid_tex_2D;
		GG.collider_depth_viewproj_valid = 0;
	}
}

void GPU_texture_set_global_collider_depth_viewproj(const float viewproj[16])
{
	memcpy(GG.collider_depth_viewproj, viewproj, sizeof(GG.collider_depth_viewproj));
	GG.collider_depth_viewproj_valid = 1;
}

int GPU_texture_get_global_collider_depth_viewproj(float r_viewproj[16])
{
	if (!GG.collider_depth_viewproj_valid) {
		return 0;
	}
	memcpy(r_viewproj, GG.collider_depth_viewproj, sizeof(GG.collider_depth_viewproj));
	return 1;
}

void GPU_invalid_tex_init(void)
{
	const float color[4] = {1.0f, 0.0f, 1.0f, 1.0f};

#ifdef __EMSCRIPTEN__
	/* WebGL has no 1D texture target: leave that placeholder empty. The 3D one (WebGL2) keeps the
	 * probe grid sampler on its own unit when no atlas is bound. */
	GG.invalid_tex_1D = NULL;
	GG.invalid_tex_3D = GPU_texture_create_3D_half(1, 1, 1);
#else
	GG.invalid_tex_1D = GPU_texture_create_1D(1, color, NULL);
	GG.invalid_tex_3D = GPU_texture_create_3D(1, 1, 1, 4, color);
#endif
	GG.invalid_tex_2D = GPU_texture_create_2D(1, 1, color, GPU_HDR_NONE, NULL);
	GG.jitter_64_tex = GPU_texture_create_jitter(64);
	GG.brdf_lut_tex = gpu_texture_create_brdf_lut();
	GG.depth_tex = GG.invalid_tex_2D;
	GG.scene_color_tex = GG.invalid_tex_2D;
	GG.collider_depth_tex = GG.invalid_tex_2D;
}

GPUTexture *GPU_texture_create_3D_half(int w, int h, int depth)
{
	/* Over the limit (WebGL2 only guarantees 256) glTexImage3D fails and leaves a useless texture:
	 * return NULL, so the caller falls back. */
	static GLint max_size = 0;
	if (!max_size) {
		glGetIntegerv(GL_MAX_3D_TEXTURE_SIZE, &max_size);
	}
	if (w > max_size || h > max_size || depth > max_size) {
		return NULL;
	}
	GPUTexture *tex = MEM_callocN(sizeof(GPUTexture), "GPUTexture3DHalf");
	tex->w = w;
	tex->h = h;
	tex->depth = depth;
	tex->number = -1;
	tex->refcount = 1;
	tex->target = GL_TEXTURE_3D;
	tex->target_base = GL_TEXTURE_3D;
	glGenTextures(1, &tex->bindcode);
	if (!tex->bindcode) {
		GPU_texture_free(tex);
		return NULL;
	}
	tex->number = 0;
	glBindTexture(GL_TEXTURE_3D, tex->bindcode);
	glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA16F, w, h, depth, 0, GL_RGBA, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
	GPU_texture_unbind(tex);
	return tex;
}

void GPU_texture_update_3D_float(GPUTexture *tex, const float *rgba)
{
	glBindTexture(GL_TEXTURE_3D, tex->bindcode);
	glTexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, 0, tex->w, tex->h, tex->depth, GL_RGBA, GL_FLOAT, rgba);
	glBindTexture(GL_TEXTURE_3D, 0);
}

/* 2D texture array: `layers` images w x h RGBA8, one after the other in `rgba` (may be NULL to
 * allocate only). One sampler for N ground materials instead of N samplers. Needs GL 3.0,
 * EXT_texture_array or WebGL2; returns NULL otherwise (callers fall back to separate 2D samplers). */
GPUTexture *GPU_texture_create_2D_array(int w, int h, int layers, const unsigned char *rgba, bool mipmap)
{
	if (!GPU_texture_array_support() || w < 1 || h < 1 || layers < 1 || layers > GPU_max_texture_array_layers()) {
		return NULL;
	}

	GPUTexture *tex = MEM_callocN(sizeof(GPUTexture), "GPUTexture2DArray");
	tex->w = w;
	tex->h = h;
	tex->depth = layers;
	tex->number = -1;
	tex->refcount = 1;
	tex->target = GL_TEXTURE_2D_ARRAY;
	tex->target_base = GL_TEXTURE_2D_ARRAY;
	glGenTextures(1, &tex->bindcode);
	if (!tex->bindcode) {
		GPU_texture_free(tex);
		return NULL;
	}
	tex->number = 0;
	glBindTexture(GL_TEXTURE_2D_ARRAY, tex->bindcode);
	glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, w, h, layers, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	if (mipmap && rgba) {
		glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	}
	else {
		glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	}
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
	if (glGetError() != GL_NO_ERROR) {
		GPU_texture_free(tex);
		return NULL;
	}
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	return tex;
}

GPUTexture *GPU_texture_invalid_3D(void)
{
	return GG.invalid_tex_3D;
}

void GPU_invalid_tex_bind(int mode)
{
	switch (mode) {
		case GL_TEXTURE_1D:
		#ifdef __EMSCRIPTEN__
			break;
		#else
			glBindTexture(GL_TEXTURE_1D, GG.invalid_tex_1D->bindcode);
			break;
		#endif
		case GL_TEXTURE_2D:
			glBindTexture(GL_TEXTURE_2D, GG.invalid_tex_2D->bindcode);
			break;
		case GL_TEXTURE_3D:
			if (GG.invalid_tex_3D) {
				glBindTexture(GL_TEXTURE_3D, GG.invalid_tex_3D->bindcode);
			}
			break;
	}
}

void GPU_invalid_tex_free(void)
{
	if (GG.invalid_tex_1D)
		GPU_texture_free(GG.invalid_tex_1D);
	if (GG.invalid_tex_2D)
		GPU_texture_free(GG.invalid_tex_2D);
	if (GG.invalid_tex_3D)
		GPU_texture_free(GG.invalid_tex_3D);
	if (GG.jitter_64_tex) {
		GPU_texture_free(GG.jitter_64_tex);
	}
	if (GG.brdf_lut_tex) {
		GPU_texture_free(GG.brdf_lut_tex);
		GG.brdf_lut_tex = NULL;
	}
}


/* glEnable/glDisable of a texture target only matter to the fixed-function pipeline and
 * are GL_INVALID_OPERATION on units past GL_MAX_TEXTURE_COORDS (the game binds shadow maps
 * and probes there), so they are limited to those units. */
bool GPU_texture_unit_fixed_function(int number)
{
#ifdef GL_MAX_TEXTURE_COORDS
	static GLint max_coords = -1;
	if (max_coords == -1) {
		max_coords = 0;
		glGetIntegerv(GL_MAX_TEXTURE_COORDS, &max_coords);
		glGetError(); /* core profile: not a valid query */
	}
	return number < max_coords;
#else
	(void)number;
	return false;
#endif
}

/* What GPU_texture_bind()/unbind()/free() and GPU_shader_uniform_texture() last left on each unit,
 * for GPU_texture_bind_cached(). Raw glBindTexture calls elsewhere (2D filters, particles, text)
 * don't report here, so every unit starts unknown at GPU_texture_unit_cache_reset(), which the game
 * engine calls at the start of each bucket pass: inside a pass only these functions bind. A wrong
 * entry can only cause a bind too many, never one missing, as long as that holds. */
#define UNIT_CACHE_LEN 256
static GLuint UNIT_BOUND[UNIT_CACHE_LEN];
static bool UNIT_KNOWN[UNIT_CACHE_LEN];

void GPU_texture_unit_cache_note(int number, unsigned int bindcode)
{
	if (number >= 0 && number < UNIT_CACHE_LEN) {
		UNIT_BOUND[number] = bindcode;
		UNIT_KNOWN[number] = true;
	}
}

static void gpu_texture_unit_cache_forget(int number)
{
	if (number >= 0 && number < UNIT_CACHE_LEN) {
		UNIT_KNOWN[number] = false;
	}
}

void GPU_texture_unit_cache_reset(void)
{
	memset(UNIT_KNOWN, 0, sizeof(UNIT_KNOWN));
}

/* GPU_texture_bind() that skips the GL calls when the unit already holds this texture. Returns true
 * when it bound. tex->number is set either way, GPU_texture_unbind() reads it. */
bool GPU_texture_bind_cached(GPUTexture *tex, int number)
{
	if (number >= 0 && number < UNIT_CACHE_LEN && UNIT_KNOWN[number] && tex->bindcode != 0 &&
	    UNIT_BOUND[number] == tex->bindcode && !GPU_texture_unit_fixed_function(number))
	{
		tex->number = number;
		return false;
	}
	GPU_texture_bind(tex, number);
	return true;
}

/* Leaves no 2D texture on the unit (the active unit goes back to 0). Returns true when it bound. */
bool GPU_texture_unit_clear_cached(int number)
{
	if (number >= 0 && number < UNIT_CACHE_LEN && UNIT_KNOWN[number] && UNIT_BOUND[number] == 0) {
		return false;
	}
	glActiveTexture(GL_TEXTURE0 + number);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE0);
	GPU_texture_unit_cache_note(number, 0);
	return true;
}

#ifdef __EMSCRIPTEN__
static GPUTexture *web_render_target = NULL;

void GPU_texture_set_web_render_target(GPUTexture *tex)
{
	web_render_target = tex;
	if (!tex) {
		return;
	}
	for (int i = 0; i < GPU_max_textures(); i++) {
		GLint bound = 0;
		glActiveTexture(GL_TEXTURE0 + i);
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
		if ((GLuint)bound == tex->bindcode) {
			glBindTexture(GL_TEXTURE_2D, 0);
			GPU_texture_unit_cache_note(i, 0);
		}
	}
	glActiveTexture(GL_TEXTURE0);
}

bool GPU_texture_is_web_render_target(const GPUTexture *tex)
{
	return tex == web_render_target;
}
#endif

void GPU_texture_bind(GPUTexture *tex, int number)
{
	if (number >= GPU_max_textures()) {
		fprintf(stderr, "GPU_texture_bind: Not enough texture slots.\n");
		return;
	}

	if ((G.debug & G_DEBUG)) {
		if (tex->fb && GPU_framebuffer_bound(tex->fb)) {
			fprintf(stderr, "Feedback loop warning!: Attempting to bind texture attached to current framebuffer!\n");
		}
	}

	if (number < 0)
		return;

	GPU_ASSERT_NO_GL_ERRORS("Pre Texture Bind");

#ifdef __EMSCRIPTEN__
	if (tex == web_render_target) {
		GPU_texture_unit_clear_cached(number);
		tex->number = number;
		return;
	}
#endif

	GLenum arbnumber = (GLenum)((GLuint)GL_TEXTURE0 + number);
	if (number != 0) glActiveTexture(arbnumber);
	if (tex->bindcode != 0) {
		glBindTexture(tex->target_base, tex->bindcode);
		GPU_texture_unit_cache_note(number, tex->bindcode);
	}
	else {
		GPU_invalid_tex_bind(tex->target_base);
		gpu_texture_unit_cache_forget(number);
	}
	if (GPU_texture_unit_fixed_function(number) && tex->target_base != GL_TEXTURE_2D_ARRAY) glEnable(tex->target_base);
	if (number != 0) glActiveTexture(GL_TEXTURE0);

	tex->number = number;

	GPU_ASSERT_NO_GL_ERRORS("Post Texture Bind");
}

void GPU_texture_unbind(GPUTexture *tex)
{
	if (tex->number >= GPU_max_textures()) {
		fprintf(stderr, "GPU_texture_unbind: Not enough texture slots.\n");
		return;
	}

	if (tex->number == -1)
		return;

	GPU_ASSERT_NO_GL_ERRORS("Pre Texture Unbind");

	GLenum arbnumber = (GLenum)((GLuint)GL_TEXTURE0 + tex->number);
	if (tex->number != 0) glActiveTexture(arbnumber);
	glBindTexture(tex->target_base, 0);
	if (GPU_texture_unit_fixed_function(tex->number) && tex->target_base != GL_TEXTURE_2D_ARRAY) glDisable(tex->target_base);
	if (tex->number != 0) glActiveTexture(GL_TEXTURE0);
	GPU_texture_unit_cache_note(tex->number, 0);

	tex->number = -1;

	GPU_ASSERT_NO_GL_ERRORS("Post Texture Unbind");
}

int GPU_texture_bound_number(GPUTexture *tex)
{
	return tex->number;
}

void GPU_texture_filter_mode(GPUTexture *tex, bool compare, bool use_filter, bool mipmap)
{
	if (tex->number >= GPU_max_textures()) {
		fprintf(stderr, "GPU_texture_filter_mode: Not enough texture slots.\n");
		return;
	}

	if (tex->number == -1)
		return;

	GPU_ASSERT_NO_GL_ERRORS("Pre Texture Unbind");

	GLenum arbnumber = (GLenum)((GLuint)GL_TEXTURE0 + tex->number);
	if (tex->number != 0) glActiveTexture(arbnumber);

	int target = tex->target;
	if (tex->depth) {
		if (compare)
			glTexParameteri(target, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_R_TO_TEXTURE);
		else
			glTexParameteri(target, GL_TEXTURE_COMPARE_MODE, GL_NONE);
	}

	if (use_filter) {
		glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		if (mipmap) {
			glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		}
		else {
			glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		}
	}
	else {
		glTexParameteri(target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	}
	if (tex->number != 0) glActiveTexture(GL_TEXTURE0);

	GPU_ASSERT_NO_GL_ERRORS("Post Texture Unbind");
}

void GPU_texture_generate_mipmap(GPUTexture *tex)
{
	if (tex->number >= GPU_max_textures()) {
		fprintf(stderr, "GPU_texture_generate_mipmap: Not enough texture slots.\n");
		return;
	}

	if (tex->number == -1) {
		return;
	}

	GPU_ASSERT_NO_GL_ERRORS("Pre Texture Unbind");

	GLenum arbnumber = (GLenum)((GLuint)GL_TEXTURE0 + tex->number);
	if (tex->number != 0) {
		glActiveTexture(arbnumber);
	}

	glGenerateMipmap(tex->target);

	if (tex->number != 0) {
		glActiveTexture(GL_TEXTURE0);
	}

	GPU_ASSERT_NO_GL_ERRORS("Post Texture Unbind");
}

void GPU_texture_free(GPUTexture *tex)
{
	tex->refcount--;

	if (tex->refcount < 0)
		fprintf(stderr, "GPUTexture: negative refcount\n");

	if (tex->refcount == 0) {
		if (tex->fb)
			GPU_framebuffer_texture_detach(tex);
		if (tex->bindcode && !tex->fromblender) {
			/* Deleting unbinds it, and the name can come back for another texture. */
			for (int i = 0; i < UNIT_CACHE_LEN; i++) {
				if (UNIT_KNOWN[i] && UNIT_BOUND[i] == tex->bindcode) {
					UNIT_KNOWN[i] = false;
				}
			}
			glDeleteTextures(1, &tex->bindcode);
		}

		MEM_freeN(tex);
	}
}

void GPU_texture_ref(GPUTexture *tex)
{
	tex->refcount++;
}

int GPU_texture_ref_count(GPUTexture *tex)
{
	return tex->refcount;
}

int GPU_texture_target(const GPUTexture *tex)
{
	return tex->target;
}

int GPU_texture_width(const GPUTexture *tex)
{
	return tex->w;
}

int GPU_texture_height(const GPUTexture *tex)
{
	return tex->h;
}

int GPU_texture_depth(const GPUTexture *tex)
{
	return tex->depth;
}

int GPU_texture_opengl_bindcode(const GPUTexture *tex)
{
	return tex->bindcode;
}

void GPU_texture_set_opengl_bindcode(GPUTexture *tex, int bindcode)
{
	tex->bindcode = bindcode;
}

GPUFrameBuffer *GPU_texture_framebuffer(GPUTexture *tex)
{
	return tex->fb;
}

int GPU_texture_framebuffer_attachment(GPUTexture *tex)
{
	return tex->fb_attachment;
}

void GPU_texture_framebuffer_set(GPUTexture *tex, GPUFrameBuffer *fb, int attachment)
{
	tex->fb = fb;
	tex->fb_attachment = attachment;
}
