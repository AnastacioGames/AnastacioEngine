/*
 * ***** BEGIN GPL LICENSE BLOCK *****
 *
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
 *
 * The Original Code is: all of this file.
 *
 * Contributor(s): none yet.
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file RAS_Rasterizer.h
 *  \ingroup bgerast
 */

#ifndef __RAS_RASTERIZER_H__
#define __RAS_RASTERIZER_H__

#ifdef _MSC_VER
#  pragma warning (disable:4786)
#endif

#include "mathfu.h"

#include "RAS_Rect.h"

#include <string>
#include <map>
#include <unordered_map>
#include <vector>
#include <memory>

class RAS_OpenGLRasterizer;
class RAS_OpenGLDebugDraw;
class RAS_OpenGLLight;
class RAS_ICanvas;
class RAS_OffScreen;
class RAS_MeshSlot;
class RAS_DebugDraw;
class RAS_InstancingBuffer;
class RAS_ILightObject;
class RAS_ISync;
struct GPUSceneLight;
struct KX_ClientObjectInfo;
class KX_RayCast;

struct GPUShader;
struct GPULamp;

/**
 * 3D rendering device context interface. 
 */
class RAS_Rasterizer : public mt::SimdClassAllocator
{
public:
	/**
	 * Drawing types
	 */
	enum DrawType {
		RAS_WIREFRAME = 0,
		RAS_TEXTURED,
		RAS_RENDERER,
		RAS_SHADOW,
		/* Depth-only pass restricted to objects flagged use_gpu_particle_collider (see
		 * RAS_BucketManager::Renderbuckets()), independent of any material flag -- feeds
		 * GPU particle Screen-Space collision. */
		RAS_COLLISION_DEPTH,
		RAS_DRAW_MAX,
	};

	/**
	 * Valid SetDepthMask parameters
	 */
	enum DepthMask {
		RAS_DEPTHMASK_ENABLED = 1,
		RAS_DEPTHMASK_DISABLED,
	};

	/**
	 */
	enum {
		RAS_BACKCULL = 16, // GEMAT_BACKCULL
	};

	/**
	 * Stereo mode types
	 */
	enum StereoMode {
		RAS_STEREO_NOSTEREO = 1,
		// WARNING: Not yet supported.
		RAS_STEREO_QUADBUFFERED,
		RAS_STEREO_ABOVEBELOW,
		RAS_STEREO_INTERLACED,
		RAS_STEREO_ANAGLYPH,
		RAS_STEREO_SIDEBYSIDE,
		RAS_STEREO_VINTERLACE,
		RAS_STEREO_3DTVTOPBOTTOM,

		RAS_STEREO_MAXSTEREO
	};

	/**
	 * Render pass identifiers for stereo.
	 */
	enum StereoEye {
		RAS_STEREO_LEFTEYE = 0,
		RAS_STEREO_RIGHTEYE,
		RAS_STEREO_MAXEYE,
	};

	/**
	 * Mipmap options
	 */
	enum MipmapOption {
		RAS_MIPMAP_NONE,
		RAS_MIPMAP_NEAREST,
		RAS_MIPMAP_LINEAR,

		RAS_MIPMAP_MAX,  /* Should always be last */
	};

	/**
	 * Override shaders
	 */
	enum OverrideShaderType {
		RAS_OVERRIDE_SHADER_NONE,
		RAS_OVERRIDE_SHADER_BLACK,
		RAS_OVERRIDE_SHADER_BLACK_INSTANCING,
		RAS_OVERRIDE_SHADER_SHADOW_VARIANCE,
		RAS_OVERRIDE_SHADER_SHADOW_VARIANCE_INSTANCING,
		RAS_OVERRIDE_SHADER_BLACK_SKINNING,
		RAS_OVERRIDE_SHADER_SHADOW_VARIANCE_SKINNING,
	};

	enum ShadowType {
		RAS_SHADOW_NONE,
		RAS_SHADOW_SIMPLE,
		RAS_SHADOW_VARIANCE,
	};

	enum EnableBit {
		RAS_DEPTH_TEST = 0,
		RAS_ALPHA_TEST,
		RAS_SCISSOR_TEST,
		RAS_TEXTURE_2D,
		RAS_TEXTURE_CUBE_MAP,
		RAS_BLEND,
		RAS_COLOR_MATERIAL,
		RAS_CULL_FACE,
		RAS_LIGHTING,
		RAS_MULTISAMPLE,
		RAS_POLYGON_STIPPLE,
		RAS_POLYGON_OFFSET_FILL,
		RAS_POLYGON_OFFSET_LINE
	};

	enum DepthFunc {
		RAS_NEVER = 0,
		RAS_LEQUAL,
		RAS_LESS,
		RAS_ALWAYS,
		RAS_GEQUAL,
		RAS_GREATER,
		RAS_NOTEQUAL,
		RAS_EQUAL
	};

	enum BlendFunc {
		RAS_ZERO = 0,
		RAS_ONE,
		RAS_SRC_COLOR,
		RAS_ONE_MINUS_SRC_COLOR,
		RAS_DST_COLOR,
		RAS_ONE_MINUS_DST_COLOR,
		RAS_SRC_ALPHA,
		RAS_ONE_MINUS_SRC_ALPHA,
		RAS_DST_ALPHA,
		RAS_ONE_MINUS_DST_ALPHA,
		RAS_SRC_ALPHA_SATURATE
	};

	enum MatrixMode {
		RAS_PROJECTION = 0,
		RAS_MODELVIEW,
		RAS_TEXTURE,
		RAS_MATRIX_MODE_MAX
	};

	enum ClearBit {
		RAS_COLOR_BUFFER_BIT = 0x2,
		RAS_DEPTH_BUFFER_BIT = 0x4,
		RAS_STENCIL_BUFFER_BIT = 0x8
	};

	enum HdrType {
		RAS_HDR_NONE = 0,
		RAS_HDR_HALF_FLOAT,
		RAS_HDR_FULL_FLOAT,
		RAS_HDR_MAX
	};

private:
	// All info used to compute the ray cast transform matrix.
	struct RayCastTranform
	{
		/// The object scale.
		mt::vec3 scale;
		/// The original object matrix.
		mt::mat4 origmat;
		/// The output matrix.
		float *mat;
	};

	/// \section Interfaces used for frame buffer shaders.

	struct OverrideShaderDrawFrameBufferInterface
	{
		int colorTexLoc;
	};

	struct OverrideShaderFsrEasuInterface
	{
		int colorTexLoc;
		int viewportLoc;
	};

	struct OverrideShaderFsrRcasInterface
	{
		int colorTexLoc;
		int viewportLoc;
		int sharpLoc;
	};

	struct OverrideShaderVRLensInterface
	{
		int colorTexLoc;
		int kLoc;
		int aspectLoc;
		int vignetteLoc;
		int chromaLoc;
	};

	struct OverrideShaderStereoStippleInterface
	{
		int leftEyeTexLoc;
		int rightEyeTexLoc;
		int stippleIdLoc;
	};

	struct OverrideShaderStereoAnaglyph
	{
		int leftEyeTexLoc;
		int rightEyeTexLoc;
	};

	/// Uniform locations shared by the shadow (black/VSM) override shaders, core profile only.
	struct OverrideShaderShadowInterface
	{
		int viewMatLoc;
		int objectMatLoc;
		int projectionMatLoc;
		int boneMatricesLoc;
	};

	double m_time;
	mt::vec3 m_ambient;
	mt::mat4 m_viewmatrix;
	mt::mat4 m_viewinvmatrix;
	mt::mat4 m_projmatrix;
	mt::vec3 m_campos;
	bool m_camortho;
	bool m_camnegscale;

	StereoMode m_stereomode;
	/// Barrel distortion strength of the final side by side present (VR lenses), 0 = off.
	float m_vrLensK;
	float m_vrLensStrength;
	float m_vrVignette;
	/// Chromatic aberration correction of the lens pass (red/blue scale offset), 0 = off.
	float m_vrChroma;
	/// Full size target between the FSR 1 EASU and RCAS passes (dynamic resolution present).
	std::unique_ptr<RAS_OffScreen> m_fsrOffScreen;
	StereoEye m_curreye;
	float m_eyeseparation;
	float m_focallength;
	bool m_setfocallength;
	int m_noOfScanlines;

	/* motion blur */
	unsigned short m_motionblur;
	float m_motionblurvalue;

	/* Render tools */
	void *m_clientobject;
	void *m_auxilaryClientInfo;
	std::vector<RAS_OpenGLLight *> m_lights;
	int m_lastlightlayer;
	bool m_lastlighting;
	void *m_lastauxinfo;
	unsigned int m_numgllights;

	/* GPULamp of each of the first GPU_SHADOW_LAMPS_COUNT lights ProcessLighting() just applied
	 * as gl_LightSource[slot] (nullptr for a slot with no light or no shadow buffer), same
	 * slot order. Used by BL_BlenderShader::UpdateLights() to bind shadow maps for the
	 * fixed-function light loop that Principled/PBR materials read (gpu_shader_material.glsl,
	 * node_bsdf_principled()) -- keep in sync with GPU_MATERIAL_NUM_SHADOW_LAMPS
	 * (GPU_material.h) and NUM_LIGHTS (gpu_shader_material.glsl). */
	static const unsigned int GPU_SHADOW_LAMPS_COUNT = 4;
	struct GPULamp *m_shadowLamps[GPU_SHADOW_LAMPS_COUNT];

	/* Same slots as values (GPU_MATERIAL_NUM_SCENE_LIGHTS entries, unused ones zeroed), kept here
	 * because under CORE they're per-program uniforms that must be re-uploaded per object, while
	 * ProcessLighting() only recomputes them when the light layer changes. */
	std::unique_ptr<GPUSceneLight[]> m_sceneLights;

	DrawType m_drawingmode;
	ShadowType m_shadowMode;
	/// Colored shadows pass of the lamp being drawn, see SetShadowColorPass.
	bool m_shadowColorPass;

	bool m_invertFrontFace;

	/// States to reduce OpenGL calls.
	struct {
		bool frontFace;
		bool cullFace;
		float polyOffset[2];
	} m_state;

	OverrideShaderType m_overrideShader;

	std::unique_ptr<RAS_OpenGLRasterizer> m_impl;
	std::unique_ptr<RAS_OpenGLDebugDraw> m_debugDrawImpl;

	/// Initialize custom shader interface containing uniform location.
	void InitOverrideShadersInterface();

	/// Return GPUShader coresponding to the override shader enumeration.
	GPUShader *GetOverrideGPUShader(OverrideShaderType type);

public:
	RAS_Rasterizer();
	virtual ~RAS_Rasterizer();

	/**
	 * Enable capability
	 * \param bit Enable bit
	 */
	void Enable(EnableBit bit);

	/**
	 * Disable capability
	 * \param bit Enable bit
	 */
	void Disable(EnableBit bit);

	/**
	 * Set the value for Depth Buffer comparisons
	 * \param func Depth comparison function
	 */
	void SetDepthFunc(DepthFunc func);

	/** 
	 * Set the blending equation.
	 * \param src The src value.
	 * \param dst The destination value.
	 */
	void SetBlendFunc(BlendFunc src, BlendFunc dst);

	/**
	 * Takes a screenshot
	 */
	unsigned int *MakeScreenshot(int x, int y, int width, int height);

	/**
	 * SetDepthMask enables or disables writing a fragment's depth value
	 * to the Z buffer.
	 */
	void SetDepthMask(DepthMask depthmask);

	/**
	 * Init initializes the renderer.
	 */
	void Init();

	/**
	 * Exit cleans up the renderer.
	 */
	void Exit();

	/**
	 * BeginFrame is called at the start of each frame.
	 */
	void BeginFrame(double time);

	/**
	 * EndFrame is called at the end of each frame.
	 */
	void EndFrame();

	/**
	 * Clears a specified set of buffers
	 * \param clearbit What buffers to clear (separated by bitwise OR)
	 */
	void Clear(int clearbit);

	/**
	 * Set background color
	 */
	void SetClearColor(float r, float g, float b, float a=1.0f);

	/**
	 * Set background depth
	 */
	void SetClearDepth(float d);

	/**
	 * Set background color mask.
	 */
	void SetColorMask(bool r, bool g, bool b, bool a);

	/**
	 * Draw screen overlay plane with basic uv coordinates.
	 */
	void DrawOverlayPlane();

	/** Draw off screen without set viewport.
	 * Used to copy the frame buffer object to another.
	 * \param srcindex The input off screen index.
	 * \param dstindex The output off screen index.
	 */
	void DrawOffScreen(RAS_OffScreen *srcOffScreen, RAS_OffScreen *dstOffScreen, bool lensDistort = false);

	/** Draw off screen at the given index to screen.
	 * \param canvas The canvas containing the screen viewport.
	 * \param index The off screen index to read from.
	 */
	void DrawOffScreen(RAS_ICanvas *canvas, RAS_OffScreen *offScreen, RAS_OffScreen *upscaled = nullptr);

	/** Draw each stereo off screen to screen.
	 * \param canvas The canvas containing the screen viewport.
	 * \param lefteyeindex The left off screen index.
	 * \param righteyeindex The right off screen index.
	 * \param stereoMode The stereo category.
	 */
	void DrawStereoOffScreen(RAS_ICanvas *canvas, RAS_OffScreen *leftOffScreen, RAS_OffScreen *rightOffScreen, StereoMode stereoMode);

	/**
	 * GetRenderArea computes the render area from the 2d canvas.
	 */
	RAS_Rect GetRenderArea(RAS_ICanvas *canvas, StereoMode stereoMode, StereoEye eye);

	// Stereo Functions
	/**
	 * SetStereoMode will set the stereo mode
	 */
	void SetStereoMode(const StereoMode stereomode);

	StereoMode GetStereoMode();

	/// Strength of the per-eye lens distortion applied when presenting side by side, 0 disables it.
	void SetVRLensDistortion(float k);
	/// Distortion strength used when the scene enables lens distortion (default 0.3).
	void SetVRLensStrength(float k) { m_vrLensStrength = k; }
	float GetVRLensStrength() const { return m_vrLensStrength; }
	/// Comfort vignette (0..1) applied with the lens pass, side by side only.
	void SetVRVignette(float v) { m_vrVignette = v; }
	/// Chromatic aberration correction of the lens pass (default 0.01, 0 disables it).
	void SetVRChromaticAberration(float c) { m_vrChroma = c; }
	float GetVRChromaticAberration() const { return m_vrChroma; }

	/**
	 * Sets which eye buffer subsequent primitives will be rendered to.
	 */
	void SetEye(const StereoEye eye);
	StereoEye GetEye();

	/**
	 * Sets the distance between eyes for stereo mode.
	 */
	void SetEyeSeparation(const float eyeseparation);
	float GetEyeSeparation();

	/**
	 * Sets the focal length for stereo mode.
	 */
	void SetFocalLength(const float focallength);
	float GetFocalLength();

	/**
	 * Create a sync object
	 * For use with offscreen render
	 */
	RAS_ISync *CreateSync(int type);

	/// Render text mesh slot using BLF functions.
	void IndexPrimitivesText(RAS_MeshSlot *ms);

	/* This one should become our final version, methinks. */
	/**
	 * Set the projection matrix for the rasterizer. This projects
	 * from camera coordinates to window coordinates.
	 * \param mat The projection matrix.
	 */
	void SetProjectionMatrix(const mt::mat4 &mat);

	/// Get the modelview matrix according to the stereo settings.
	mt::mat4 GetViewMatrix(StereoMode stereoMode, StereoEye eye, const mt::mat3x4 &camtrans, bool perspective);
	/**
	 * Sets the modelview matrix.
	 */
	void SetViewMatrix(const mt::mat4 &viewmat, bool negscale);
	void SetViewMatrix(const mt::mat4 &viewmat);
	void SetViewMatrix(const mt::mat4 &viewmat, const mt::vec3& scale);

	/**
	 * Get/Set viewport area
	 */
	void SetViewport(int x, int y, int width, int height);
	void GetViewport(int *rect);

	/**
	 * Set scissor mask
	 */
	void SetScissor(int x, int y, int width, int height);

	/**
	 */
	const mt::vec3& GetCameraPosition();
	bool GetCameraOrtho();

	/**
	 * Fog
	 */
	void SetFog(short type, float start, float dist, float intensity, const mt::vec3& color);
	
	/**
	 * \param drawingmode = RAS_WIREFRAME, RAS_SOLID, RAS_SHADOW or RAS_TEXTURED.
	 */
	void SetDrawingMode(DrawType drawingmode);

	/**
	 * \return the current drawing mode: RAS_WIREFRAME, RAS_SOLID RAS_SHADOW or RAS_TEXTURED.
	 */
	DrawType GetDrawingMode();

	/// \param shadowmode = RAS_SHADOW_SIMPLE, RAS_SHADOW_VARIANCE.
	void SetShadowMode(ShadowType shadowmode);

	/// \return the current drawing mode: RAS_SHADOW_SIMPLE, RAS_SHADOW_VARIANCE.
	ShadowType GetShadowMode();

	/** Colored shadows: between RAS_ILightObject::BeginShadowColor and EndShadowColor the lamp owns
	 * the blending (multiply), so the materials drawn must not change it (see SetAlphaBlend). */
	void SetShadowColorPass(bool enable);
	bool GetShadowColorPass() const;

	/**
	 * Sets face culling
	 */
	void SetCullFace(bool enable);

	/// Set and enable clip plane.
	void EnableClipPlane(unsigned short index, const mt::vec4& plane);
	/// Disable clip plane
	void DisableClipPlane(unsigned short index);

	/**
	 * Sets wireframe mode.
	 */
	void SetLines(bool enable);
	/**
	 * Sets wireframe width.
	 */
	void SetLinesWidth(float size);

	/**
	 */
	double GetTime();

	/**
	 * Generates a projection matrix from the specified frustum and stereomode.
	 * \param eye The stereo eye.
	 * \param stereoMode The stereo category.
	 * \param focallength The stereo eye focal length.
	 * \param left the left clipping plane
	 * \param right the right clipping plane
	 * \param bottom the bottom clipping plane
	 * \param top the top clipping plane
	 * \param frustnear the near clipping plane
	 * \param frustfar the far clipping plane
	 * \return a 4x4 matrix representing the projection transform.
	 */
	mt::mat4 GetFrustumMatrix(StereoMode stereoMode, StereoEye eye, float focallength,
	        float left, float right, float bottom, float top, float frustnear, float frustfar);

	/**
	 * Generates a projection matrix from the specified frustum.
	 * \param left the left clipping plane
	 * \param right the right clipping plane
	 * \param bottom the bottom clipping plane
	 * \param top the top clipping plane
	 * \param frustnear the near clipping plane
	 * \param frustfar the far clipping plane
	 * \return a 4x4 matrix representing the projection transform.
	 */
	mt::mat4 GetFrustumMatrix(float left, float right, float bottom, float top, float frustnear, float frustfar);


	/**
	 * Generates a orthographic projection matrix from the specified frustum.
	 * \param left the left clipping plane
	 * \param right the right clipping plane
	 * \param bottom the bottom clipping plane
	 * \param top the top clipping plane
	 * \param frustnear the near clipping plane
	 * \param frustfar the far clipping plane
	 * \return a 4x4 matrix representing the projection transform.
	 */
	mt::mat4 GetOrthoMatrix(
	        float left, float right, float bottom, float top,
	        float frustnear, float frustfar);

	/**
	 * Sets the specular color component of the lighting equation.
	 */
	void SetSpecularity(float specX, float specY, float specZ, float specval);
	
	/**
	 * Sets the specular exponent component of the lighting equation.
	 */
	void SetShinyness(float shiny);

	/**
	 * Sets the diffuse color component of the lighting equation.
	 */
	void SetDiffuse(float difX,float difY, float difZ, float diffuse);

	/**
	 * Sets the emissive color component of the lighting equation.
	 */ 
	void SetEmissive(float eX, float eY, float eZ, float e);
	
	void SetAmbientColor(const mt::vec3& color);
	void SetAmbient(float factor);

	/**
	 * Sets a polygon offset.  z depth will be: z1 = mult*z0 + add
	 */
	void SetPolygonOffset(DrawType drawingMode, float mult, float add);

	const mt::mat4 &GetViewMatrix() const;
	const mt::mat4 &GetViewInvMatrix() const;
	const mt::mat4 &GetProjectionMatrix() const;

	void EnableMotionBlur(float motionblurvalue);
	void DisableMotionBlur();
	void SetMotionBlur(unsigned short state);

	void SetAlphaBlend(int alphablend);
	void SetFrontFace(bool ccw);

	void SetInvertFrontFace(bool invert);

	void SetAnisotropicFiltering(short level);
	short GetAnisotropicFiltering();

	void SetMipmapping(MipmapOption val);
	MipmapOption GetMipmapping();

	/** Mip levels dropped from every texture at upload (0 = full size, 1 = half, 2 = quarter).
	 * Changing it reloads the textures of G.main. */
	void SetTextureQuality(int level);
	int GetTextureQuality();

	void SetOverrideShader(OverrideShaderType type);
	OverrideShaderType GetOverrideShader();
	void ActivateOverrideShaderInstancing(RAS_InstancingBuffer *buffer);

	/// \see KX_RayCast
	bool RayHit(KX_ClientObjectInfo *client, KX_RayCast *result, RayCastTranform *raytransform);
	/// \see KX_RayCast
	bool NeedRayCast(KX_ClientObjectInfo *info, void *data);

	/**
	 * Render Tools
	 */
	void GetTransform(const mt::mat4& origmat, int objectdrawmode, float mat[16]);

	void FlushDebug(RAS_ICanvas *canvas, RAS_DebugDraw *debugDraw);

	void DisableForText();
	/**
	 * Renders 3D text string using BFL.
	 * \param fontid		The id of the font.
	 * \param text			The string to render.
	 * \param size			The size of the text.
	 * \param dpi			The resolution of the text.
	 * \param color			The color of the object.
	 * \param mat			The Matrix of the text object.
	 * \param aspect		A scaling factor to compensate for the size.
	 * \param useShadow		Enable shadows.
	 * \param shadow_color	Shadow Color.
	 */
	void RenderText3D(
	        int fontid, const std::string& text, int size, int dpi,
	        const float color[4], const float mat[16], float aspect, bool useShadow, const float shadowOffset[2], const float shadow_color[4]);

	void EnableLights();
	void DisableLights();
	void ProcessLighting(bool uselights, const mt::mat3x4 &trans);

	/** GPULamp of the lights ProcessLighting() applied to gl_LightSource[0..GPU_SHADOW_LAMPS_COUNT-1]
	 * in its last call, same slot order (see m_shadowLamps). */
	struct GPULamp * const *GetShadowLamps() const { return m_shadowLamps; }
	unsigned int GetShadowLampsCount() const { return GPU_SHADOW_LAMPS_COUNT; }
	/** Light values ProcessLighting() applied in its last call, for GPU_material_bind_scene_lights(). */
	const GPUSceneLight *GetSceneLights() const { return m_sceneLights.get(); }

	void PushMatrix();
	void PopMatrix();
	void MultMatrix(const float mat[16]);
	void SetMatrixMode(MatrixMode mode);
	void LoadMatrix(const float mat[16]);
	void LoadIdentity();

	/// Upload the per-object matrix uniforms used by the shadow override shaders (core profile only).
	void UpdateOverrideShaderObjectMatrix(const float obmat[16]);
	/** Shadow pass: switch to the skinning variant of the override shader and upload the bone
	 * palette. Returns the previous override to restore after the draw, or NONE if not switched. */
	OverrideShaderType BeginOverrideShaderSkinning(const float *boneMatrices, int boneCount);

	RAS_ILightObject *CreateLight();

	void AddLight(RAS_ILightObject *lightobject);

	void RemoveLight(RAS_ILightObject *lightobject);

	/** Set the current off screen depth to the global depth texture used by materials.
	 * In case of mutlisample off screen a blit to RAS_OFFSCREEN_BLIT_DEPTH is procceed.
	 */
	void UpdateGlobalDepthTexture(RAS_OffScreen *offScreen, RAS_ICanvas *canvas);
	/// Set the global depth texture to an empty texture.
	void ResetGlobalDepthTexture();
	/** Point the global scene color (screen-space refraction of Glass / Refraction) at the color of
	 * RAS_OFFSCREEN_BLIT_DEPTH, filled by UpdateGlobalDepthTexture() just before, and mipmap it. */
	void UpdateGlobalSceneColor(RAS_ICanvas *canvas);
	/// Back to the placeholder: materials drawn now use the World instead.
	void ResetGlobalSceneColor();

	void MotionBlur();

	void SetClientObject(void *obj);

	void SetAuxilaryClientInfo(void *inf);
	/** The lights are loaded in view space and only reloaded when the layer or scene changes: call
	 * after changing the view matrix inside a frame (cube captures), or the next pass keeps them in
	 * the old view (wrong sun direction and shadow). */
	void InvalidateLights();

	/**
	 * Prints information about what the hardware supports.
	 */
	void PrintHardwareInfo(bool fullInfo);

  const unsigned char* GetGraphicsCardVendor();
  const unsigned char* GetGraphicsCardRenderer();

	/** Frame-scoped draw call / material bind / light bind counters, incremented from
	 * RAS_DisplayArrayStorage::IndexPrimitives*(), RAS_BucketManager::PrepareBuckets() and
	 * BL_BlenderShader::BindShadowLamps() across every backend/pass in a frame (main, shadow,
	 * filters, etc). Static because the increment sites don't hold a RAS_Rasterizer instance.
	 * Read by the Debug Mode "Draw Calls" counters and by Range.logic.getRenderStats().
	 *
	 * The light bind count is the number of times the per-object scene light / shadow lamp
	 * uniforms were uploaded. The light set is constant per light layer, so this number
	 * measures redundant uploads: it tracks the visible object count today, and a bind that
	 * is hoisted to the material bucket would make it track the material bind count instead. */
	static void ResetDrawCallCounters();
	static void IncDrawCallCount();
	static void IncMaterialChangeCount();
	static void IncLightBindCount();
	static int GetLastDrawCalls();
	/** Per pass draw calls (index = DrawType; RAS_DRAW_MAX = outside Renderbuckets). SetCurrentPass returns the old pass. */
	static int SetCurrentPass(int pass);
	static int GetLastPassDrawCalls(int pass);
	static int GetLastMaterialChanges();
	static int GetLastLightBinds();
};

#endif  /* __RAS_RASTERIZER_H__ */
