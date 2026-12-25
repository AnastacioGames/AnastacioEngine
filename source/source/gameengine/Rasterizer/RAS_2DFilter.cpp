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
 * Contributor(s): Pierluigi Grassi, Porteries Tristan.
 *
 * ***** END GPL LICENSE BLOCK *****
 */

#include "RAS_2DFilter.h"
#include "RAS_2DFilterManager.h"
#include "RAS_2DFilterOffScreen.h"

static float s_ssgiStrengthScale = 1.0f;

void RAS_2DFilter::SetSSGIStrengthScale(float scale)
{
	s_ssgiStrengthScale = scale;
}
#include "RAS_Rasterizer.h"
#include "RAS_ICanvas.h"
#include "RAS_OffScreen.h"
#include "RAS_Rect.h"

#include "EXP_Value.h"

#include "GPU_glew.h"
#include "GPU_shader.h"

#include "CM_Message.h"

#include "DNA_scene_types.h" // SCENE_FX_FXAA_* defaults

#include <functional>
#include <memory>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

extern "C" {
extern char datatoc_RAS_VertexShader2DFilter_glsl[];
extern char datatoc_gpu_shader_color_grade_lib_glsl[];
#ifdef __EMSCRIPTEN__
extern char datatoc_RAS_Fxaa2DFilter_glsl[];
extern char datatoc_RAS_Rain2DFilter_glsl[];
extern char datatoc_RAS_Clouds2DFilter_glsl[];
extern char datatoc_RAS_LensFlare2DFilter_glsl[];
extern char datatoc_RAS_CameraDof2DFilter_glsl[];
extern char datatoc_RAS_CameraLens2DFilter_glsl[];
extern char datatoc_RAS_Tonemaps2DFilter_glsl[];
extern char datatoc_RAS_SSAO2DFilter_glsl[];
extern char datatoc_RAS_Blur2DFilter_glsl[];
extern char datatoc_RAS_Sharpen2DFilter_glsl[];
extern char datatoc_RAS_Dilation2DFilter_glsl[];
extern char datatoc_RAS_Erosion2DFilter_glsl[];
extern char datatoc_RAS_Laplacian2DFilter_glsl[];
extern char datatoc_RAS_Sobel2DFilter_glsl[];
extern char datatoc_RAS_Prewitt2DFilter_glsl[];
extern char datatoc_RAS_GrayScale2DFilter_glsl[];
extern char datatoc_RAS_Sepia2DFilter_glsl[];
extern char datatoc_RAS_Invert2DFilter_glsl[];
extern char datatoc_RAS_OutLine2DFilter_glsl[];
extern char datatoc_RAS_Bloom2DFilter_Image_glsl[];
extern char datatoc_RAS_SSR_Blur2DFilter_glsl[];
extern char datatoc_RAS_LightScaterring_Image2DFilter_glsl[];
extern void emscripten_glDrawBuffers(GLsizei n, const GLenum *bufs);
#endif
}

namespace {
/// Runs a callback on scope exit, so a future early return added inside RAS_2DFilter::Render
/// (between a Bind/BindProg/BindTextures call and its matching Unbind/UnbindProg/UnbindTextures)
/// can't skip the restore and leave the shader program, textures or off screen bound past this
/// filter's draw call.
template<typename Fn>
class RAS_ScopeExit
{
	Fn m_fn;

public:
	explicit RAS_ScopeExit(Fn fn) : m_fn(std::move(fn)) {}
	~RAS_ScopeExit()
	{
		m_fn();
	}
};

template<typename Fn>
RAS_ScopeExit<Fn> MakeScopeExit(Fn fn)
{
	return RAS_ScopeExit<Fn>(std::move(fn));
}
}  // namespace

/// Texture unit of the rain mask (ge_RainMask); custom filters keep 0-7 but the rain filter has none.
static const int kRainMaskUnit = 7;
static const int kRainShelterUnit = 6;
/// Volumetric Fog: Spot shadow maps on 20 and 21, Sun on 22 (17-19 are the previous frame and clouds history),
/// their Colored Shadows targets on 23-25.
static const int kVFogShadowUnit = 20;
static const int kVFogShadowColorUnit = 23;
/// Texture units of the Volumetric Lighting shadow maps: 8 Spot slots, then the Sun.
static const int kVolShadowUnit = 20;

static std::string predefinedUniformsName[RAS_2DFilter::MAX_PREDEFINED_UNIFORM_TYPE] = {
	"bgl_RenderedTexture", // RENDERED_TEXTURE_UNIFORM
	"bgl_DataTextures[0]", // DATA_TEXTURES_UNIFORM
	"bgl_DepthTexture", // DEPTH_TEXTURE_UNIFORM
	"bgl_RenderedTextureWidth", // RENDERED_TEXTURE_WIDTH_UNIFORM
	"bgl_RenderedTextureHeight", // RENDERED_TEXTURE_HEIGHT_UNIFORM
	"bgl_TextureCoordinateOffset", // TEXTURE_COORDINATE_OFFSETS_UNIFORM

	"ge_BloomParams", // GE_BLOOM_PARAMETERS_UNIFORM
	"ge_TonemapParams", // GE_TONEMAP_PARAMETERS_UNIFORM
	"ge_ColorGrade", // GE_COLOR_GRADE_UNIFORM
	"ge_LightScatterSunPos", // GE_LIGHTSCATTERING_SUNPOS_UNIFORM
	"ge_LightScatterParams", // GE_LIGHTSCATTERING_PARAMETERS_UNIFORM
	"ge_ssrparams", // GE_SSR_PARAMETERS_UNIFORM
	"ge_ssaoparams", // GE_SSAO_PARAMETERS_UNIFORM
	"unfviewmat", // GE_VIEW_MATRIX_UNIFORM
	"unfprojmat", // GE_PROJECTION_MATRIX_UNIFORM
	"unfinvviewmat", // GE_INV_VIEW_MATRIX_UNIFORM
	"unfinvprojmat", // GE_INV_PROJECTION_MATRIX_UNIFORM

	"ge_RainParams1", // GE_RAIN_PARAMS1_UNIFORM
	"ge_RainParams2", // GE_RAIN_PARAMS2_UNIFORM
	"ge_RainParams3", // GE_RAIN_PARAMS3_UNIFORM
	"ge_RainColor", // GE_RAIN_COLOR_UNIFORM
	"ge_RainStyle", // GE_RAIN_STYLE_UNIFORM
	"ge_RainFallPhase", // GE_RAIN_FALL_PHASE_UNIFORM
	"ge_RainVelocity", // GE_RAIN_VELOCITY_UNIFORM
	"ge_RainVelocityStretch", // GE_RAIN_VELOCITY_STRETCH_UNIFORM
	"ge_RainShelter", // GE_RAIN_SHELTER_UNIFORM
	"ge_RainShelterArea", // GE_RAIN_SHELTER_AREA_UNIFORM
	"ge_RainParams4", // GE_RAIN_PARAMS4_UNIFORM
	"ge_RainStreakWidth", // GE_RAIN_STREAK_WIDTH_UNIFORM
	"ge_RainRippleNormal", // GE_RAIN_RIPPLE_NORMAL_UNIFORM
	"ge_RainLightning", // GE_RAIN_LIGHTNING_UNIFORM
	"ge_RainParams5", // GE_RAIN_PARAMS5_UNIFORM
	"ge_RainMask", // GE_RAIN_MASK_UNIFORM
	"ge_RainMaskFlags", // GE_RAIN_MASK_FLAGS_UNIFORM
	"ge_RainPuddle1", // GE_RAIN_PUDDLE1_UNIFORM
	"ge_RainPuddle2", // GE_RAIN_PUDDLE2_UNIFORM
	"ge_RainWet", // GE_RAIN_WET_UNIFORM
	"ge_RainWetSmooth", // GE_RAIN_WET_SMOOTH_UNIFORM
	"ge_RainWetSmoothStrength", // GE_RAIN_WET_SMOOTH_STRENGTH_UNIFORM
	"ge_RainSkyHorizon", // GE_RAIN_SKY_HORIZON_UNIFORM
	"ge_RainSkyZenith", // GE_RAIN_SKY_ZENITH_UNIFORM
	"ge_CloudsParams", // GE_CLOUDS_PARAMS_UNIFORM
	"ge_CloudsColor", // GE_CLOUDS_COLOR_UNIFORM
	"ge_CloudsMask", // GE_CLOUDS_MASK_UNIFORM
	"ge_SkyLayersParams", // GE_SKYLAYERS_PARAMS_UNIFORM
	"ge_SkyLayersColor", // GE_SKYLAYERS_COLOR_UNIFORM
	"ge_CloudsQuality", // GE_CLOUDS_QUALITY_UNIFORM
	"ge_VCloudsParams1", // GE_VCLOUDS_PARAMS1_UNIFORM
	"ge_VCloudsParams2", // GE_VCLOUDS_PARAMS2_UNIFORM
	"ge_VCloudsParams3", // GE_VCLOUDS_PARAMS3_UNIFORM
	"ge_VCloudsColor", // GE_VCLOUDS_COLOR_UNIFORM
	"ge_VCloudsSunDir", // GE_VCLOUDS_SUNDIR_UNIFORM
	"ge_LensFlareParams", // GE_LENSFLARE_PARAMS_UNIFORM
	"ge_LensFlareSunPos", // GE_LENSFLARE_SUNPOS_UNIFORM
	"ge_FxaaParams", // GE_FXAA_PARAMETERS_UNIFORM
	"ge_CameraFX[0]", // GE_CAMERAFX_UNIFORM
	"ge_SSGIParams[0]", // GE_SSGI_PARAMETERS_UNIFORM
	"ge_SSGIDisplay", // GE_SSGI_DISPLAY_UNIFORM

	"bgl_ViewMatrix", // BGL_VIEW_MATRIX_UNIFORM
	"bgl_ProjectionMatrix", // BGL_PROJECTION_MATRIX_UNIFORM
	"bgl_InverseViewMatrix", // BGL_INV_VIEW_MATRIX_UNIFORM
	"bgl_InverseProjectionMatrix", // BGL_INV_PROJECTION_MATRIX_UNIFORM
	"bgl_PreviousViewProjectionMatrix", // BGL_PREV_VIEW_PROJECTION_MATRIX_UNIFORM
	"bgl_Resolution", // BGL_RESOLUTION_UNIFORM
	"bgl_Time", // BGL_TIME_UNIFORM
	"bgl_Frame", // BGL_FRAME_UNIFORM
	"bgl_PreviousTexture", // BGL_PREVIOUS_TEXTURE_UNIFORM

	"ge_CloudsHistory", // GE_CLOUDS_HISTORY_UNIFORM
	"ge_CloudsHistoryDepth", // GE_CLOUDS_HISTORY_DEPTH_UNIFORM
	"ge_CloudsHistoryValid", // GE_CLOUDS_HISTORY_VALID_UNIFORM
	"ge_CloudsHistoryViewProj", // GE_CLOUDS_HISTORY_VIEWPROJ_UNIFORM

	"ge_TemporalHistory", // GE_TEMPORAL_HISTORY_UNIFORM
	"ge_TemporalHistoryDepth", // GE_TEMPORAL_HISTORY_DEPTH_UNIFORM
	"ge_TemporalHistoryValid", // GE_TEMPORAL_HISTORY_VALID_UNIFORM
	"ge_TemporalHistoryViewProj", // GE_TEMPORAL_HISTORY_VIEWPROJ_UNIFORM

	"vfog_data", // GE_VFOG_DATA_UNIFORM
	"vfog_mats", // GE_VFOG_MATS_UNIFORM
	"vfog_shadow0", // GE_VFOG_SHADOW0_UNIFORM
	"vfog_shadow1", // GE_VFOG_SHADOW1_UNIFORM
	"vfog_shadow2", // GE_VFOG_SHADOW2_UNIFORM
	"vfog_shadowcolor0", // GE_VFOG_SHADOWCOLOR0_UNIFORM
	"vfog_shadowcolor1", // GE_VFOG_SHADOWCOLOR1_UNIFORM
	"vfog_shadowcolor2", // GE_VFOG_SHADOWCOLOR2_UNIFORM

	"ge_TAAHistory", // GE_TAA_HISTORY_UNIFORM
	"ge_TAAHistoryViewProj", // GE_TAA_HISTORY_VIEWPROJ_UNIFORM
	"ge_TAAJitter", // GE_TAA_JITTER_UNIFORM
	"ge_TAAParams", // GE_TAA_PARAMS_UNIFORM
	"ge_TAAVelocity", // GE_TAA_VELOCITY_UNIFORM
	"ge_TAAUpscale", // GE_TAA_UPSCALE_UNIFORM

	"vol_params", // GE_VOL_PARAMS_UNIFORM
	"vol_pos[0]", // GE_VOL_POS_UNIFORM
	"vol_dir[0]", // GE_VOL_DIR_UNIFORM
	"vol_col[0]", // GE_VOL_COL_UNIFORM
	"vol_info[0]", // GE_VOL_INFO_UNIFORM
	"vol_cone[0]", // GE_VOL_CONE_UNIFORM
	"vol_sun[0]", // GE_VOL_SUN_UNIFORM
	"vol_mats[0]", // GE_VOL_MATS_UNIFORM
	"vol_shadow0", // GE_VOL_SHADOW0_UNIFORM
	"vol_shadow1", // GE_VOL_SHADOW1_UNIFORM
	"vol_shadow2", // GE_VOL_SHADOW2_UNIFORM
	"vol_shadow3", // GE_VOL_SHADOW3_UNIFORM
	"vol_shadow4", // GE_VOL_SHADOW4_UNIFORM
	"vol_shadow5", // GE_VOL_SHADOW5_UNIFORM
	"vol_shadow6", // GE_VOL_SHADOW6_UNIFORM
	"vol_shadow7", // GE_VOL_SHADOW7_UNIFORM
	"vol_sunshadow", // GE_VOL_SUNSHADOW_UNIFORM
	"water_data[0]" // GE_UNDERWATER_UNIFORM
};

RAS_2DFilter::RAS_2DFilter(RAS_2DFilterData& data)
	:m_sourceName(data.sourceName),
	m_sourcePath(data.sourcePath),
	m_allProperties(data.propertyNames),
	m_properties(data.propertyNames),
	m_gameObject(data.gameObject),
	m_buildInFilters(data.buildInFilters),
	m_uniformInitialized(false),
	m_mipmap(data.mipmap),
	m_offsetsWidth(0),
	m_offsetsHeight(0)
{
	m_diagnosticName = "2d-filter";
	m_binaryCache = true;
	/* User sources (Text datablock or Python string): driver errors give the line of the text.
	 * Built-in filters keep "#line 0" so their cached program binaries stay valid. */
	if (!m_sourceName.empty()) {
		m_firstSourceLine = 1;
	}
	for (unsigned int i = 0; i < TEXTURE_OFFSETS_SIZE; i++) {
		m_textureOffsets[i] = 0;
	}

	for (unsigned int i = 0; i < MAX_PREDEFINED_UNIFORM_TYPE; ++i) {
		m_predefinedUniforms[i] = -1;
	}

	if (!data.shaderText.empty()) {
		m_progs[VERTEX_PROGRAM] = std::string(datatoc_RAS_VertexShader2DFilter_glsl);
		m_progs[FRAGMENT_PROGRAM] = data.shaderText;

		LinkProgram();
	}
}

RAS_2DFilter::~RAS_2DFilter()
{
	delete m_temporalResolve;
}

void RAS_2DFilter::SetTemporalResolve(RAS_2DFilter *resolve, int effect)
{
	if (resolve != m_temporalResolve) {
		delete m_temporalResolve;
	}
	m_temporalResolve = resolve;
	m_temporalEffect = effect;
}

bool RAS_2DFilter::GetMipmap() const
{
	return m_mipmap;
}

void RAS_2DFilter::SetMipmap(bool mipmap)
{
	m_mipmap = mipmap;
}

RAS_2DFilterOffScreen *RAS_2DFilter::GetOffScreen() const
{
	return m_offScreen.get();
}

void RAS_2DFilter::SetOffScreen(RAS_2DFilterOffScreen *offScreen)
{
	m_offScreen.reset(offScreen);
}

BuildInFilters *RAS_2DFilter::GetBuildInFilters()
{
	return &m_buildInFilters;
}

void RAS_2DFilter::Initialize(RAS_ICanvas *canvas)
{
	/* The shader must be initialized at the first frame when the canvas is accesible.
	 * to solve this we initialize filter at the frist render frame. */
	if (!m_uniformInitialized) {
		ParseShaderProgram();
		m_uniformInitialized = true;
	}
	if (canvas->GetRenderWidth() != m_offsetsWidth || canvas->GetRenderHeight() != m_offsetsHeight) {
		ComputeTextureOffsets(canvas);
	}
}

RAS_OffScreen *RAS_2DFilter::Render(RAS_Rasterizer *rasty, RAS_ICanvas *canvas, RAS_OffScreen *depthofs,
                                    RAS_OffScreen *colorofs, RAS_OffScreen *targetofs, const float (&sun_screen_pos)[2])
{
	/* The off screen the filter rendered to. If the filter is invalid or uses a custom
	 * off screen the output off screen is the same as the input off screen. */
	RAS_OffScreen *outputofs = colorofs;
	if (!Ok()) {
		return outputofs;
	}

	/* The target off screen must be not the color input off screen, it can be the same as depth input
	 * screen because depth is unchanged. */
	BLI_assert(targetofs != colorofs);

	std::unique_ptr<RAS_ScopeExit<std::function<void()>>> offScreenRestore;
	if (m_offScreen) {
		if (!m_offScreen->Update(canvas)) {
			return outputofs;
		}

		m_offScreen->Bind(rasty);
		offScreenRestore.reset(new RAS_ScopeExit<std::function<void()>>(
			[this, rasty, canvas]() { m_offScreen->Unbind(rasty, canvas); }));
	}
	else {
		targetofs->Bind();
		outputofs = targetofs;
	}

	Initialize(canvas);

	BindProg();
	auto progRestore = MakeScopeExit([this]() { UnbindProg(); });

	BindTextures(depthofs, colorofs);
	// Destruction order (reverse of declaration) now unbinds textures, then the program, then the
	// off screen -- the original code unbound textures, then the off screen, then the program.
	// The three touch independent GL state (texture units, program object, framebuffer/viewport),
	// so the reordering has no observable effect.
	auto texturesRestore = MakeScopeExit([this, depthofs, colorofs]() { UnbindTextures(depthofs, colorofs); });

	BindUniforms(rasty, canvas, sun_screen_pos);

	Update(rasty, mt::mat4::Identity());

	ApplyShader();

#ifdef __EMSCRIPTEN__
	/* WebGL rejects a draw if an enabled attachment has no fragment output.
	 * Keep the other attachments intact and restore routing before unbinding. */
	GLenum savedDrawBuffers[8];
	GLint drawBufferCount = 0;
	if (m_webSingleColorOutput) {
		GLint framebuffer;
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
		glGetIntegerv(GL_MAX_DRAW_BUFFERS, &drawBufferCount);
		drawBufferCount = framebuffer ? std::min(drawBufferCount, 8) : 1;
		for (int i = 0; i < drawBufferCount; ++i) {
			GLint buffer;
			glGetIntegerv(GL_DRAW_BUFFER0 + i, &buffer);
			savedDrawBuffers[i] = buffer;
		}
		emscripten_glDrawBuffers(1, savedDrawBuffers);
	}
	auto drawBuffersRestore = MakeScopeExit([&]() {
		if (drawBufferCount) {
			emscripten_glDrawBuffers(drawBufferCount, savedDrawBuffers);
		}
	});
#endif

	rasty->DrawOverlayPlane();

#ifdef __EMSCRIPTEN__
	if (EM_ASM_INT({ return (typeof window !== 'undefined' && window.RAS_2DFILTER_DEBUG) ? 1 : 0; })) {
		GLenum err = glGetError();
		GLint framebuffer = 0;
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
		const std::string& frag = m_progs[FRAGMENT_PROGRAM];
		const char *name =
		    frag == datatoc_RAS_Fxaa2DFilter_glsl ? "FXAA" :
		    frag == datatoc_RAS_Rain2DFilter_glsl ? "RAIN" :
		    frag == datatoc_RAS_Clouds2DFilter_glsl ? "CLOUDS" :
		    frag == datatoc_RAS_LensFlare2DFilter_glsl ? "LENSFLARE" :
		    frag == datatoc_RAS_CameraDof2DFilter_glsl ? "CAMERA_DOF" :
		    frag == datatoc_RAS_CameraLens2DFilter_glsl ? "CAMERA_LENS" :
		    frag == datatoc_RAS_Tonemaps2DFilter_glsl ? "TONEMAPS" :
		    frag == datatoc_RAS_SSAO2DFilter_glsl ? "SSAO" :
		    frag == datatoc_RAS_Blur2DFilter_glsl ? "BLUR" :
		    frag == datatoc_RAS_Sharpen2DFilter_glsl ? "SHARPEN" :
		    frag == datatoc_RAS_Dilation2DFilter_glsl ? "DILATION" :
		    frag == datatoc_RAS_Erosion2DFilter_glsl ? "EROSION" :
		    frag == datatoc_RAS_Laplacian2DFilter_glsl ? "LAPLACIAN" :
		    frag == datatoc_RAS_Sobel2DFilter_glsl ? "SOBEL" :
		    frag == datatoc_RAS_Prewitt2DFilter_glsl ? "PREWITT" :
		    frag == datatoc_RAS_GrayScale2DFilter_glsl ? "GRAYSCALE" :
		    frag == datatoc_RAS_Sepia2DFilter_glsl ? "SEPIA" :
		    frag == datatoc_RAS_Invert2DFilter_glsl ? "INVERT" :
		    frag == datatoc_RAS_OutLine2DFilter_glsl ? "OUTLINE" :
		    frag == datatoc_RAS_Bloom2DFilter_Image_glsl ? "BLOOM_IMAGE" :
		    frag == datatoc_RAS_SSR_Blur2DFilter_glsl ? "SSR" :
		    frag == datatoc_RAS_LightScaterring_Image2DFilter_glsl ? "LIGHTSCATTER" :
		    "OTHER(custom/buffer)";
		printf("[web-filter] name=%s singleColorOutput=%d offScreen=%d framebuffer=%d drawBufferCount=%d "
		       "offScreenSize=%ux%u glError=0x%x\n",
		       name, (int)m_webSingleColorOutput, m_offScreen ? 1 : 0, framebuffer,
		       drawBufferCount, m_offScreen ? m_offScreen->GetWidth() : 0u,
		       m_offScreen ? m_offScreen->GetHeight() : 0u, (unsigned int)err);
	}
#endif

	return outputofs;
}

bool RAS_2DFilter::LinkProgram()
{
	/* Built-in filters share GLSL with the editor: the marker is replaced only for the compile. */
	const std::string source = m_progs[FRAGMENT_PROGRAM];
	const std::string marker = "//#COLOR_GRADE_LIB";
	const size_t at = source.find(marker);
	if (at != std::string::npos) {
		m_progs[FRAGMENT_PROGRAM].replace(at, marker.size(), datatoc_gpu_shader_color_grade_lib_glsl);
	}
	const bool linked = RAS_Shader::LinkProgram();
	m_progs[FRAGMENT_PROGRAM] = source;
	if (!linked) {
		m_compileLog = GPU_shader_last_error_log();
		if (!m_sourceName.empty()) {
			CM_Error("2D filter \"" << m_sourceName << "\" failed to compile, the line numbers below are the lines of the text:\n"
			         << m_compileLog);
		}
		return false;
	}

	m_compileLog.clear();
	m_uniformInitialized = false;

#ifdef __EMSCRIPTEN__
	/* Compare complete sources on each link, including Python-triggered relinks.
	 * Weather uses CUSTOMFILTER too, so filterMode cannot identify native shaders.
	 * Covers every native 2D filter that draws straight onto the shared scene off
	 * screen (single "fragColor" output) instead of a private single-attachment
	 * off screen of its own (Bloom buf/bufH/bufV, SSR buffer and Light Scattering
	 * buffer already bind their own off screen via SetOffScreen(), so they never
	 * see the scene's extra draw buffers and don't need this list). */
	const std::string& fragment = m_progs[FRAGMENT_PROGRAM];
	m_webSingleColorOutput = fragment == datatoc_RAS_Fxaa2DFilter_glsl ||
	                        fragment == datatoc_RAS_Rain2DFilter_glsl ||
	                        fragment == datatoc_RAS_Clouds2DFilter_glsl ||
	                        fragment == datatoc_RAS_LensFlare2DFilter_glsl ||
	                        fragment == datatoc_RAS_CameraDof2DFilter_glsl ||
	                        fragment == datatoc_RAS_CameraLens2DFilter_glsl ||
	                        fragment == datatoc_RAS_Tonemaps2DFilter_glsl ||
	                        fragment == datatoc_RAS_SSAO2DFilter_glsl ||
	                        fragment == datatoc_RAS_Blur2DFilter_glsl ||
	                        fragment == datatoc_RAS_Sharpen2DFilter_glsl ||
	                        fragment == datatoc_RAS_Dilation2DFilter_glsl ||
	                        fragment == datatoc_RAS_Erosion2DFilter_glsl ||
	                        fragment == datatoc_RAS_Laplacian2DFilter_glsl ||
	                        fragment == datatoc_RAS_Sobel2DFilter_glsl ||
	                        fragment == datatoc_RAS_Prewitt2DFilter_glsl ||
	                        fragment == datatoc_RAS_GrayScale2DFilter_glsl ||
	                        fragment == datatoc_RAS_Sepia2DFilter_glsl ||
	                        fragment == datatoc_RAS_Invert2DFilter_glsl ||
	                        fragment == datatoc_RAS_OutLine2DFilter_glsl ||
	                        fragment == datatoc_RAS_Bloom2DFilter_Image_glsl ||
	                        fragment == datatoc_RAS_SSR_Blur2DFilter_glsl ||
	                        fragment == datatoc_RAS_LightScaterring_Image2DFilter_glsl;
#endif

	return true;
}

bool RAS_2DFilter::Recompile(const std::string& fragment)
{
	GPUShader *oldShader = m_shader;
	const std::string oldFragment = m_progs[FRAGMENT_PROGRAM];
	const bool oldError = m_error;

	m_shader = nullptr;
	m_progs[FRAGMENT_PROGRAM] = fragment;
	if (m_progs[VERTEX_PROGRAM].empty()) {
		m_progs[VERTEX_PROGRAM] = std::string(datatoc_RAS_VertexShader2DFilter_glsl);
	}

	if (!LinkProgram()) {
		// Keep the working program on screen, the error stays in m_compileLog.
		const std::string log = m_compileLog;
		m_shader = oldShader;
		m_progs[FRAGMENT_PROGRAM] = oldFragment;
		m_error = oldError;
		m_compileLog = log;
		return false;
	}

	if (oldShader) {
		GPU_shader_free(oldShader);
	}
	// Locations of the old program are meaningless now.
	ClearUniforms();
	m_uniformInitialized = false;
	if (!m_sourceName.empty()) {
		CM_Message("2D filter \"" << m_sourceName << "\" recompiled.");
	}
	return true;
}

void RAS_2DFilter::ParseShaderProgram()
{
	// Parse shader to found used uniforms.
	for (unsigned int i = 0; i < MAX_PREDEFINED_UNIFORM_TYPE; ++i) {
		m_predefinedUniforms[i] = GetUniformLocation(predefinedUniformsName[i], false);
	}

	if (m_gameObject) {
		std::vector<std::string> foundProperties;
		m_propertiesLoc.clear();
		for (const std::string& prop : m_allProperties) {
			const unsigned int loc = GetUniformLocation(prop, false);
			if (loc != -1) {
				m_propertiesLoc.push_back(loc);
				foundProperties.push_back(prop);
			}
		}
		m_properties = foundProperties;
	}
}

/* Fill the textureOffsets array with values used by the shaders to get texture samples
   of nearby fragments. Or vertices or whatever.*/
void RAS_2DFilter::ComputeTextureOffsets(RAS_ICanvas *canvas)
{
	m_offsetsWidth = canvas->GetRenderWidth();
	m_offsetsHeight = canvas->GetRenderHeight();
	const GLfloat texturewidth = (GLfloat)m_offsetsWidth;
	const GLfloat textureheight = (GLfloat)m_offsetsHeight;
	const GLfloat xInc = 1.0f / texturewidth;
	const GLfloat yInc = 1.0f / textureheight;

	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 3; j++) {
			m_textureOffsets[(((i * 3) + j) * 2) + 0] = (-1.0f * xInc) + ((GLfloat)i * xInc);
			m_textureOffsets[(((i * 3) + j) * 2) + 1] = (-1.0f * yInc) + ((GLfloat)j * yInc);
		}
	}
}

void RAS_2DFilter::BindTextures(RAS_OffScreen *depthofs, RAS_OffScreen *colorofs)
{
	if (m_predefinedUniforms[RENDERED_TEXTURE_UNIFORM] != -1) {
		colorofs->BindColorTexture(0, 9);
	}

	if (m_predefinedUniforms[DATA_TEXTURES_UNIFORM] != -1) {
		for (unsigned short i = 1, slots = depthofs->GetNumColorSlot(); i < slots; ++i) {
			depthofs->BindColorTexture(i, 9 + i);
		}
	}
	m_taaVelocityReady = m_buildInFilters.taa_velocity_slot > 0 &&
	                     m_buildInFilters.taa_velocity_slot < depthofs->GetNumColorSlot();

	if (m_mipmap && m_predefinedUniforms[RENDERED_TEXTURE_UNIFORM] != -1) {
		colorofs->MipmapTextures();
	}
	if (m_mipmap && m_predefinedUniforms[DATA_TEXTURES_UNIFORM] != -1 &&
	    (depthofs != colorofs || m_predefinedUniforms[RENDERED_TEXTURE_UNIFORM] == -1)) {
		depthofs->MipmapTextures();
	}

	if (m_predefinedUniforms[DEPTH_TEXTURE_UNIFORM] != -1) {
		depthofs->BindDepthTexture(8);
	}

	// Rain: mask of the objects with ripples_effect/splash_effect (KX_RainSurfaceMask).
	if (m_predefinedUniforms[GE_RAIN_MASK_UNIFORM] != -1 && m_buildInFilters.rain_mask_flags) {
		glActiveTexture(GL_TEXTURE0 + kRainMaskUnit);
		glBindTexture(GL_TEXTURE_2D, m_buildInFilters.rain_mask_texture);
	}
	// Rain under a roof: height map of the rain_shelter objects (KX_RainShelterMap).
	if (m_predefinedUniforms[GE_RAIN_SHELTER_UNIFORM] != -1 && m_buildInFilters.rain_shelter_area[3] > 0.5f) {
		glActiveTexture(GL_TEXTURE0 + kRainShelterUnit);
		glBindTexture(GL_TEXTURE_2D, m_buildInFilters.rain_shelter_texture);
	}

	if (m_predefinedUniforms[BGL_PREVIOUS_TEXTURE_UNIFORM] != -1 && m_frameInputs && m_frameInputs->previousTexture) {
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->previousTextureUnit);
		glBindTexture(GL_TEXTURE_2D, m_frameInputs->previousTexture);
	}

	if (m_predefinedUniforms[GE_TEMPORAL_HISTORY_UNIFORM] != -1 && m_frameInputs && m_frameInputs->temporalHistory) {
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->temporalHistoryUnit);
		glBindTexture(GL_TEXTURE_2D, m_frameInputs->temporalHistory);
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->temporalHistoryDepthUnit);
		glBindTexture(GL_TEXTURE_2D, m_frameInputs->temporalHistoryDepth);
	}

	if (m_predefinedUniforms[GE_TAA_HISTORY_UNIFORM] != -1 && m_frameInputs && m_frameInputs->taaHistory) {
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->taaHistoryUnit);
		glBindTexture(GL_TEXTURE_2D, m_frameInputs->taaHistory);
	}

	if (m_predefinedUniforms[GE_CLOUDS_HISTORY_UNIFORM] != -1 && m_frameInputs && m_frameInputs->cloudHistory) {
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->cloudHistoryUnit);
		glBindTexture(GL_TEXTURE_2D, m_frameInputs->cloudHistory);
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->cloudHistoryDepthUnit);
		glBindTexture(GL_TEXTURE_2D, m_frameInputs->cloudHistoryDepth);
	}

	if (m_predefinedUniforms[GE_VFOG_DATA_UNIFORM] != -1) {
		for (int i = 0; i < BuildInFilters::VFOG_SHADOWS; ++i) {
			if (m_buildInFilters.vfog_shadow_tex[i]) {
				glActiveTexture(GL_TEXTURE0 + kVFogShadowUnit + i);
				glBindTexture(GL_TEXTURE_2D, m_buildInFilters.vfog_shadow_tex[i]);
			}
			if (m_buildInFilters.vfog_shadow_color_tex[i]) {
				glActiveTexture(GL_TEXTURE0 + kVFogShadowColorUnit + i);
				glBindTexture(GL_TEXTURE_2D, m_buildInFilters.vfog_shadow_color_tex[i]);
			}
		}
	}

	if (m_predefinedUniforms[GE_VOL_PARAMS_UNIFORM] != -1) {
		for (int i = 0; i <= BuildInFilters::VOL_SPOT_SHADOWS; ++i) {
			if (m_buildInFilters.vol_shadow_tex[i]) {
				glActiveTexture(GL_TEXTURE0 + kVolShadowUnit + i);
				glBindTexture(GL_TEXTURE_2D, m_buildInFilters.vol_shadow_tex[i]);
			}
		}
	}

	// Bind custom textures.
	for (const auto& pair : m_textures) {
		glActiveTexture(GL_TEXTURE0 + pair.first);
		glBindTexture(pair.second.first, pair.second.second);
	}
}

void RAS_2DFilter::UnbindTextures(RAS_OffScreen *depthofs, RAS_OffScreen *colorofs)
{
	if (m_predefinedUniforms[RENDERED_TEXTURE_UNIFORM] != -1) {
		colorofs->UnbindColorTexture(0);
		if (m_mipmap) {
			colorofs->UnmipmapTextures();
		}
	}

	if (m_predefinedUniforms[DATA_TEXTURES_UNIFORM] != -1) {
		for (unsigned short i = 1, slots = depthofs->GetNumColorSlot(); i < slots; ++i) {
			depthofs->UnbindColorTexture(i);
		}
		if (m_mipmap && (depthofs != colorofs ||
		                 m_predefinedUniforms[RENDERED_TEXTURE_UNIFORM] == -1)) {
			depthofs->UnmipmapTextures();
		}
	}

	if (m_predefinedUniforms[DEPTH_TEXTURE_UNIFORM] != -1) {
		depthofs->UnbindDepthTexture();
	}

	if (m_predefinedUniforms[GE_RAIN_MASK_UNIFORM] != -1 && m_buildInFilters.rain_mask_flags) {
		glActiveTexture(GL_TEXTURE0 + kRainMaskUnit);
		glBindTexture(GL_TEXTURE_2D, 0);
	}
	if (m_predefinedUniforms[GE_RAIN_SHELTER_UNIFORM] != -1 && m_buildInFilters.rain_shelter_area[3] > 0.5f) {
		glActiveTexture(GL_TEXTURE0 + kRainShelterUnit);
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	if (m_predefinedUniforms[BGL_PREVIOUS_TEXTURE_UNIFORM] != -1 && m_frameInputs && m_frameInputs->previousTexture) {
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->previousTextureUnit);
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	if (m_predefinedUniforms[GE_TEMPORAL_HISTORY_UNIFORM] != -1 && m_frameInputs && m_frameInputs->temporalHistory) {
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->temporalHistoryUnit);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->temporalHistoryDepthUnit);
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	if (m_predefinedUniforms[GE_TAA_HISTORY_UNIFORM] != -1 && m_frameInputs && m_frameInputs->taaHistory) {
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->taaHistoryUnit);
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	if (m_predefinedUniforms[GE_CLOUDS_HISTORY_UNIFORM] != -1 && m_frameInputs && m_frameInputs->cloudHistory) {
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->cloudHistoryUnit);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE0 + m_frameInputs->cloudHistoryDepthUnit);
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	if (m_predefinedUniforms[GE_VFOG_DATA_UNIFORM] != -1) {
		for (int i = 0; i < BuildInFilters::VFOG_SHADOWS; ++i) {
			if (m_buildInFilters.vfog_shadow_tex[i]) {
				glActiveTexture(GL_TEXTURE0 + kVFogShadowUnit + i);
				glBindTexture(GL_TEXTURE_2D, 0);
			}
			if (m_buildInFilters.vfog_shadow_color_tex[i]) {
				glActiveTexture(GL_TEXTURE0 + kVFogShadowColorUnit + i);
				glBindTexture(GL_TEXTURE_2D, 0);
			}
		}
	}

	if (m_predefinedUniforms[GE_VOL_PARAMS_UNIFORM] != -1) {
		for (int i = 0; i <= BuildInFilters::VOL_SPOT_SHADOWS; ++i) {
			if (m_buildInFilters.vol_shadow_tex[i]) {
				glActiveTexture(GL_TEXTURE0 + kVolShadowUnit + i);
				glBindTexture(GL_TEXTURE_2D, 0);
			}
		}
	}

	// Unbind custom textures.
	for (const auto& pair : m_textures) {
		glActiveTexture(GL_TEXTURE0 + pair.first);
		glBindTexture(pair.second.first, 0);
	}

	glActiveTextureARB(GL_TEXTURE0);
}

void RAS_2DFilter::BindUniforms(RAS_Rasterizer *rasty, RAS_ICanvas *canvas, const float (&sun_screen_pos)[2])
{
	if (m_predefinedUniforms[GE_VIEW_MATRIX_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[GE_VIEW_MATRIX_UNIFORM], rasty->GetViewMatrix());
	}
	if (m_predefinedUniforms[GE_PROJECTION_MATRIX_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[GE_PROJECTION_MATRIX_UNIFORM], rasty->GetProjectionMatrix());
	}
	/* Precomputed once per draw here instead of via inverse() inside the Rain/Clouds
	 * fragment shaders, which were inverting these matrices on every single pixel. */
	if (m_predefinedUniforms[GE_INV_VIEW_MATRIX_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[GE_INV_VIEW_MATRIX_UNIFORM], rasty->GetViewMatrix().Inverse());
	}
	if (m_predefinedUniforms[GE_INV_PROJECTION_MATRIX_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[GE_INV_PROJECTION_MATRIX_UNIFORM], rasty->GetProjectionMatrix().Inverse());
	}
	if (m_predefinedUniforms[RENDERED_TEXTURE_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[RENDERED_TEXTURE_UNIFORM], 9);
	}
	if (m_predefinedUniforms[DATA_TEXTURES_UNIFORM] != -1) {
		static const int units[] = {10, 11, 12, 13, 14, 15, 16};
		SetUniformiv(m_predefinedUniforms[DATA_TEXTURES_UNIFORM], RAS_Uniform::UNI_INT, units, sizeof(int) * 7, 7);
	}
	if (m_predefinedUniforms[DEPTH_TEXTURE_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[DEPTH_TEXTURE_UNIFORM], 8);
	}
	if (m_predefinedUniforms[RENDERED_TEXTURE_WIDTH_UNIFORM] != -1) {
		// Bind rendered texture width.
		const unsigned int texturewidth = canvas->GetRenderWidth();
		SetUniform(m_predefinedUniforms[RENDERED_TEXTURE_WIDTH_UNIFORM], (float)texturewidth);
	}
	if (m_predefinedUniforms[RENDERED_TEXTURE_HEIGHT_UNIFORM] != -1) {
		// Bind rendered texture height.
		const unsigned int textureheight = canvas->GetRenderHeight();
		SetUniform(m_predefinedUniforms[RENDERED_TEXTURE_HEIGHT_UNIFORM], (float)textureheight);
	}
	if (m_predefinedUniforms[TEXTURE_COORDINATE_OFFSETS_UNIFORM] != -1) {
		// Bind texture offsets.
		SetUniformfv(m_predefinedUniforms[TEXTURE_COORDINATE_OFFSETS_UNIFORM], RAS_Uniform::UNI_FLOAT2, m_textureOffsets,
		             sizeof(float) * TEXTURE_OFFSETS_SIZE, TEXTURE_OFFSETS_SIZE / 2);
	}

	/* Stable custom filter uniforms. */
	if (m_predefinedUniforms[BGL_VIEW_MATRIX_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[BGL_VIEW_MATRIX_UNIFORM], rasty->GetViewMatrix());
	}
	if (m_predefinedUniforms[BGL_PROJECTION_MATRIX_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[BGL_PROJECTION_MATRIX_UNIFORM], rasty->GetProjectionMatrix());
	}
	if (m_predefinedUniforms[BGL_INV_VIEW_MATRIX_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[BGL_INV_VIEW_MATRIX_UNIFORM], rasty->GetViewMatrix().Inverse());
	}
	if (m_predefinedUniforms[BGL_INV_PROJECTION_MATRIX_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[BGL_INV_PROJECTION_MATRIX_UNIFORM], rasty->GetProjectionMatrix().Inverse());
	}
	if (m_predefinedUniforms[BGL_PREV_VIEW_PROJECTION_MATRIX_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[BGL_PREV_VIEW_PROJECTION_MATRIX_UNIFORM],
		           (m_frameInputs && m_frameInputs->prevViewProjectionValid) ? m_frameInputs->prevViewProjection : rasty->GetProjectionMatrix() * rasty->GetViewMatrix());
	}
	if (m_predefinedUniforms[BGL_RESOLUTION_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[BGL_RESOLUTION_UNIFORM],
		           mt::vec2((float)canvas->GetRenderWidth(), (float)canvas->GetRenderHeight()));
	}
	if (m_predefinedUniforms[BGL_TIME_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[BGL_TIME_UNIFORM], m_frameInputs ? m_frameInputs->time : 0.0f);
	}
	if (m_predefinedUniforms[BGL_FRAME_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[BGL_FRAME_UNIFORM], m_frameInputs ? m_frameInputs->frame : 0);
	}
	if (m_predefinedUniforms[BGL_PREVIOUS_TEXTURE_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[BGL_PREVIOUS_TEXTURE_UNIFORM], m_frameInputs ? m_frameInputs->previousTextureUnit : 17);
	}
	if (m_predefinedUniforms[GE_CLOUDS_HISTORY_UNIFORM] != -1) {
		const bool valid = m_frameInputs && m_frameInputs->cloudHistory && m_frameInputs->cloudHistoryValid;
		SetUniform(m_predefinedUniforms[GE_CLOUDS_HISTORY_UNIFORM], m_frameInputs ? m_frameInputs->cloudHistoryUnit : 18);
		if (m_predefinedUniforms[GE_CLOUDS_HISTORY_DEPTH_UNIFORM] != -1) {
			SetUniform(m_predefinedUniforms[GE_CLOUDS_HISTORY_DEPTH_UNIFORM], m_frameInputs ? m_frameInputs->cloudHistoryDepthUnit : 19);
		}
		if (m_predefinedUniforms[GE_CLOUDS_HISTORY_VALID_UNIFORM] != -1) {
			SetUniform(m_predefinedUniforms[GE_CLOUDS_HISTORY_VALID_UNIFORM], valid ? 1.0f : 0.0f);
		}
		if (m_predefinedUniforms[GE_CLOUDS_HISTORY_VIEWPROJ_UNIFORM] != -1) {
			SetUniform(m_predefinedUniforms[GE_CLOUDS_HISTORY_VIEWPROJ_UNIFORM],
			           valid ? m_frameInputs->cloudHistoryViewProjection : rasty->GetProjectionMatrix() * rasty->GetViewMatrix());
		}
	}

	if (m_predefinedUniforms[GE_TEMPORAL_HISTORY_UNIFORM] != -1) {
		const bool valid = m_frameInputs && m_frameInputs->temporalHistory && m_frameInputs->temporalHistoryValid;
		SetUniform(m_predefinedUniforms[GE_TEMPORAL_HISTORY_UNIFORM], m_frameInputs ? m_frameInputs->temporalHistoryUnit : 20);
		if (m_predefinedUniforms[GE_TEMPORAL_HISTORY_DEPTH_UNIFORM] != -1) {
			SetUniform(m_predefinedUniforms[GE_TEMPORAL_HISTORY_DEPTH_UNIFORM], m_frameInputs ? m_frameInputs->temporalHistoryDepthUnit : 21);
		}
		if (m_predefinedUniforms[GE_TEMPORAL_HISTORY_VALID_UNIFORM] != -1) {
			SetUniform(m_predefinedUniforms[GE_TEMPORAL_HISTORY_VALID_UNIFORM], valid ? 1.0f : 0.0f);
		}
		if (m_predefinedUniforms[GE_TEMPORAL_HISTORY_VIEWPROJ_UNIFORM] != -1) {
			SetUniform(m_predefinedUniforms[GE_TEMPORAL_HISTORY_VIEWPROJ_UNIFORM],
			           valid ? m_frameInputs->temporalHistoryViewProjection : rasty->GetProjectionMatrix() * rasty->GetViewMatrix());
		}
	}

	if (m_predefinedUniforms[GE_TAA_PARAMS_UNIFORM] != -1) {
		const bool valid = m_frameInputs && m_frameInputs->taaHistory && m_frameInputs->taaHistoryValid;
		if (m_predefinedUniforms[GE_TAA_HISTORY_UNIFORM] != -1) {
			SetUniform(m_predefinedUniforms[GE_TAA_HISTORY_UNIFORM], m_frameInputs ? m_frameInputs->taaHistoryUnit : 22);
		}
		if (m_predefinedUniforms[GE_TAA_HISTORY_VIEWPROJ_UNIFORM] != -1) {
			SetUniform(m_predefinedUniforms[GE_TAA_HISTORY_VIEWPROJ_UNIFORM],
			           valid ? m_frameInputs->taaHistoryViewProjection : rasty->GetProjectionMatrix() * rasty->GetViewMatrix());
		}
		if (m_predefinedUniforms[GE_TAA_JITTER_UNIFORM] != -1) {
			static const float noJitter[4] = {0.0f, 0.0f, 0.0f, 0.0f};
			SetUniformfv(m_predefinedUniforms[GE_TAA_JITTER_UNIFORM], RAS_Uniform::UNI_FLOAT4,
			             m_frameInputs ? m_frameInputs->taaJitter : noJitter, sizeof(float) * 4, 1);
		}
		/* Weight of the current frame: still pixels / moving pixels. */
		const float params[4] = {valid ? 1.0f : 0.0f, m_buildInFilters.taa_sharpen, 0.08f, 0.25f};
		SetUniformfv(m_predefinedUniforms[GE_TAA_PARAMS_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
		if (m_predefinedUniforms[GE_TAA_VELOCITY_UNIFORM] != -1) {
			SetUniform(m_predefinedUniforms[GE_TAA_VELOCITY_UNIFORM], m_taaVelocityReady ? 1.0f : 0.0f);
		}
		if (m_predefinedUniforms[GE_TAA_UPSCALE_UNIFORM] != -1) {
			static const float noUpscale[4] = {0.0f, 0.0f, 0.0f, 0.0f};
			SetUniformfv(m_predefinedUniforms[GE_TAA_UPSCALE_UNIFORM], RAS_Uniform::UNI_FLOAT4,
			             m_frameInputs ? m_frameInputs->taaUpscale : noUpscale, sizeof(float) * 4, 1);
		}
	}

	if (m_predefinedUniforms[GE_VFOG_DATA_UNIFORM] != -1) {
		glUniform4fv(m_predefinedUniforms[GE_VFOG_DATA_UNIFORM], BuildInFilters::VFOG_DATA_VEC4, m_buildInFilters.vfog_data);
		if (m_predefinedUniforms[GE_VFOG_MATS_UNIFORM] != -1) {
			glUniformMatrix4fv(m_predefinedUniforms[GE_VFOG_MATS_UNIFORM], BuildInFilters::VFOG_MATS, GL_FALSE,
			                   m_buildInFilters.vfog_mats);
		}
		for (int i = 0; i < BuildInFilters::VFOG_SHADOWS; ++i) {
			if (m_predefinedUniforms[GE_VFOG_SHADOW0_UNIFORM + i] != -1) {
				SetUniform(m_predefinedUniforms[GE_VFOG_SHADOW0_UNIFORM + i], kVFogShadowUnit + i);
			}
			if (m_predefinedUniforms[GE_VFOG_SHADOWCOLOR0_UNIFORM + i] != -1) {
				SetUniform(m_predefinedUniforms[GE_VFOG_SHADOWCOLOR0_UNIFORM + i], kVFogShadowColorUnit + i);
			}
		}
	}

	if (m_predefinedUniforms[GE_VOL_PARAMS_UNIFORM] != -1) {
		const BuildInFilters& b = m_buildInFilters;
		SetUniformfv(m_predefinedUniforms[GE_VOL_PARAMS_UNIFORM], RAS_Uniform::UNI_FLOAT4, b.vol_params, sizeof(b.vol_params), 1);
		struct { int uniform; const float *data; } arrays[] = {
			{GE_VOL_POS_UNIFORM, b.vol_pos}, {GE_VOL_DIR_UNIFORM, b.vol_dir}, {GE_VOL_COL_UNIFORM, b.vol_col},
			{GE_VOL_INFO_UNIFORM, b.vol_info}, {GE_VOL_CONE_UNIFORM, b.vol_cone},
		};
		for (const auto& a : arrays) {
			if (m_predefinedUniforms[a.uniform] != -1) {
				glUniform4fv(m_predefinedUniforms[a.uniform], BuildInFilters::VOL_LIGHTS, a.data);
			}
		}
		if (m_predefinedUniforms[GE_VOL_SUN_UNIFORM] != -1) {
			glUniform4fv(m_predefinedUniforms[GE_VOL_SUN_UNIFORM], 3, b.vol_sun);
		}
		if (m_predefinedUniforms[GE_VOL_MATS_UNIFORM] != -1) {
			glUniformMatrix4fv(m_predefinedUniforms[GE_VOL_MATS_UNIFORM], BuildInFilters::VOL_MATS, GL_FALSE, b.vol_mats);
		}
		for (int i = 0; i < BuildInFilters::VOL_SPOT_SHADOWS; ++i) {
			if (m_predefinedUniforms[GE_VOL_SHADOW0_UNIFORM + i] != -1) {
				SetUniform(m_predefinedUniforms[GE_VOL_SHADOW0_UNIFORM + i], kVolShadowUnit + i);
			}
		}
		if (m_predefinedUniforms[GE_VOL_SUNSHADOW_UNIFORM] != -1) {
			SetUniform(m_predefinedUniforms[GE_VOL_SUNSHADOW_UNIFORM], kVolShadowUnit + BuildInFilters::VOL_SPOT_SHADOWS);
		}
	}

	if (m_predefinedUniforms[GE_UNDERWATER_UNIFORM] != -1) {
		glUniform4fv(m_predefinedUniforms[GE_UNDERWATER_UNIFORM], 8, m_buildInFilters.underwater_data);
	}

	/* BuildIn Uniforms */
    if (m_predefinedUniforms[GE_SSGI_PARAMETERS_UNIFORM] != -1) {
        float params[8] = {m_buildInFilters.ssgi_radius, m_buildInFilters.ssgi_strength * s_ssgiStrengthScale,
            m_buildInFilters.ssgi_thickness, (float)m_buildInFilters.ssgi_rays,
            (float)m_buildInFilters.ssgi_steps, (float)(m_buildInFilters.ssgi_slot - 1),
            (float)m_buildInFilters.ssgi_divisor, (float)m_buildInFilters.ssgi_denoise};
        SetUniformfv(m_predefinedUniforms[GE_SSGI_PARAMETERS_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(params), 2);
    }
    if (m_predefinedUniforms[GE_SSGI_DISPLAY_UNIFORM] != -1) {
        SetUniformfv(m_predefinedUniforms[GE_SSGI_DISPLAY_UNIFORM], RAS_Uniform::UNI_FLOAT4,
            m_buildInFilters.ssgi_display, sizeof(float) * 4, 1);
    }
	if (m_predefinedUniforms[GE_FXAA_PARAMETERS_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.fxaa_edge_threshold, m_buildInFilters.fxaa_edge_threshold_min,
		                   m_buildInFilters.fxaa_subpix, (float)m_buildInFilters.fxaa_search_steps};
		// Filters created from Python or a 2D filter actuator have no scene values; use the defaults.
		if (m_buildInFilters.fxaa_search_steps <= 0) {
			params[0] = SCENE_FX_FXAA_EDGE_THRESHOLD;
			params[1] = SCENE_FX_FXAA_EDGE_THRESHOLD_MIN;
			params[2] = SCENE_FX_FXAA_SUBPIX;
			params[3] = SCENE_FX_FXAA_SEARCH_STEPS;
		}
		SetUniformfv(m_predefinedUniforms[GE_FXAA_PARAMETERS_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}

	if (m_predefinedUniforms[GE_BLOOM_PARAMETERS_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.bloom_intensity, m_buildInFilters.bloom_threshold,
						   (float)canvas->GetRenderWidth(), (float)canvas->GetRenderHeight()};
		SetUniformfv(m_predefinedUniforms[GE_BLOOM_PARAMETERS_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}

	if (m_predefinedUniforms[GE_TONEMAP_PARAMETERS_UNIFORM] != -1) {
		float params[3] = {m_buildInFilters.tonemap_type, m_buildInFilters.tonemap_exposure, m_buildInFilters.tonemap_gamma};
		SetUniformfv(m_predefinedUniforms[GE_TONEMAP_PARAMETERS_UNIFORM], RAS_Uniform::UNI_FLOAT3, params, sizeof(float) * 3, 1);
	}

	if (m_predefinedUniforms[GE_COLOR_GRADE_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_COLOR_GRADE_UNIFORM], RAS_Uniform::UNI_FLOAT4,
		             m_buildInFilters.color_grade, sizeof(float) * 24, 6);
	}

	if (m_predefinedUniforms[GE_LIGHTSCATTERING_SUNPOS_UNIFORM] != -1) {
		float params[2] = {sun_screen_pos[0], sun_screen_pos[1]};
		SetUniformfv(m_predefinedUniforms[GE_LIGHTSCATTERING_SUNPOS_UNIFORM], RAS_Uniform::UNI_FLOAT2, params, sizeof(float) * 2, 1);
	}
	if (m_predefinedUniforms[GE_LIGHTSCATTERING_PARAMETERS_UNIFORM] != -1) {
		float params[4] = {(float)m_buildInFilters.scatter_step_max, m_buildInFilters.scatter_step_size, 
						   m_buildInFilters.scatter_threshold, m_buildInFilters.scatter_intensity};
		SetUniformfv(m_predefinedUniforms[GE_LIGHTSCATTERING_PARAMETERS_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}

	if (m_predefinedUniforms[GE_SSR_PARAMETERS_UNIFORM] != -1) {
		float params[3] = {(float)m_buildInFilters.ssr_step_max,
						   m_buildInFilters.ssr_bias, m_buildInFilters.ssr_max_distance};
		SetUniformfv(m_predefinedUniforms[GE_SSR_PARAMETERS_UNIFORM], RAS_Uniform::UNI_FLOAT3, params, sizeof(float) * 3, 1);
	}

	if (m_predefinedUniforms[GE_SSAO_PARAMETERS_UNIFORM] != -1) {
		float params[4] = {(float)m_buildInFilters.ssao_samples,
						   m_buildInFilters.ssao_strength, m_buildInFilters.ssao_distance, m_buildInFilters.ssao_attenuation};
		SetUniformfv(m_predefinedUniforms[GE_SSAO_PARAMETERS_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}

	if (m_predefinedUniforms[GE_RAIN_PARAMS1_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.rain_intensity, m_buildInFilters.rain_speed,
						   m_buildInFilters.rain_wind, m_buildInFilters.rain_darken};
		SetUniformfv(m_predefinedUniforms[GE_RAIN_PARAMS1_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_PARAMS2_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.rain_ripple, m_buildInFilters.rain_time,
						   m_buildInFilters.useRainDroplets ? 1.0f : 0.0f, m_buildInFilters.useRainRipple ? 1.0f : 0.0f};
		SetUniformfv(m_predefinedUniforms[GE_RAIN_PARAMS2_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_PARAMS3_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.rain_density, m_buildInFilters.rain_ripple_distance,
						   m_buildInFilters.rain_ripple_min_up, m_buildInFilters.rain_splash_distance};
		SetUniformfv(m_predefinedUniforms[GE_RAIN_PARAMS3_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_PARAMS4_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.useRainSplash ? 1.0f : 0.0f, m_buildInFilters.rain_splash_size,
						   m_buildInFilters.rain_splash_rate, m_buildInFilters.rain_splash_intensity};
		SetUniformfv(m_predefinedUniforms[GE_RAIN_PARAMS4_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_STREAK_WIDTH_UNIFORM] != -1) {
		/* 0 = file saved before the field existed: keep the original width. */
		float width = m_buildInFilters.rain_streak_width > 0.0f ? m_buildInFilters.rain_streak_width : 1.0f;
		SetUniformfv(m_predefinedUniforms[GE_RAIN_STREAK_WIDTH_UNIFORM], RAS_Uniform::UNI_FLOAT, &width, sizeof(float), 1);
	}
	if (m_predefinedUniforms[GE_RAIN_RIPPLE_NORMAL_UNIFORM] != -1) {
		/* 0 = file saved before the field existed: default strength. */
		float strength = m_buildInFilters.rain_ripple_normal > 0.0f ? m_buildInFilters.rain_ripple_normal : 1.0f;
		SetUniformfv(m_predefinedUniforms[GE_RAIN_RIPPLE_NORMAL_UNIFORM], RAS_Uniform::UNI_FLOAT, &strength, sizeof(float), 1);
	}
	if (m_predefinedUniforms[GE_RAIN_PARAMS5_UNIFORM] != -1) {
		/* 0 = file saved before the fields existed: the values the shader had fixed. */
		float params[4] = {m_buildInFilters.rain_ripple_size > 0.0f ? m_buildInFilters.rain_ripple_size : 1.0f,
		                   m_buildInFilters.rain_ripple_rate > 0.0f ? m_buildInFilters.rain_ripple_rate : 0.8f,
		                   m_buildInFilters.rain_splash_normal, m_buildInFilters.rain_splash_min_up};
		SetUniformfv(m_predefinedUniforms[GE_RAIN_PARAMS5_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_MASK_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[GE_RAIN_MASK_UNIFORM], kRainMaskUnit);
	}
	if (m_predefinedUniforms[GE_RAIN_MASK_FLAGS_UNIFORM] != -1) {
		float flags[3] = {(m_buildInFilters.rain_mask_flags & 1) ? 1.0f : 0.0f, (m_buildInFilters.rain_mask_flags & 2) ? 1.0f : 0.0f,
		                  (m_buildInFilters.rain_mask_flags & 4) ? 1.0f : 0.0f};
		SetUniformfv(m_predefinedUniforms[GE_RAIN_MASK_FLAGS_UNIFORM], RAS_Uniform::UNI_FLOAT3, flags, sizeof(float) * 3, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_PUDDLE1_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.useRainPuddles ?
		                   1.0f + (m_buildInFilters.useRainRipplePuddle ? 1.0f : 0.0f) + (m_buildInFilters.useRainSplashPuddle ? 2.0f : 0.0f) : 0.0f, m_buildInFilters.rain_puddle_amount,
		                   m_buildInFilters.rain_puddle_size, m_buildInFilters.rain_puddle_darkness};
		SetUniformfv(m_predefinedUniforms[GE_RAIN_PUDDLE1_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_PUDDLE2_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.rain_puddle_reflection, m_buildInFilters.rain_puddle_distance,
		                   m_buildInFilters.rain_puddle_min_up, m_buildInFilters.useRainPuddleSSR ? 1.0f : 0.0f};
		SetUniformfv(m_predefinedUniforms[GE_RAIN_PUDDLE2_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_WET_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_WET_UNIFORM], RAS_Uniform::UNI_FLOAT4, m_buildInFilters.rain_wet, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_WET_SMOOTH_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_WET_SMOOTH_UNIFORM], RAS_Uniform::UNI_FLOAT4, m_buildInFilters.rain_wet_smooth, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_WET_SMOOTH_STRENGTH_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_WET_SMOOTH_STRENGTH_UNIFORM], RAS_Uniform::UNI_FLOAT, &m_buildInFilters.rain_wet_smooth_strength, sizeof(float), 1);
	}
	if (m_predefinedUniforms[GE_RAIN_SKY_HORIZON_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_SKY_HORIZON_UNIFORM], RAS_Uniform::UNI_FLOAT3, m_buildInFilters.rain_sky_horizon, sizeof(float) * 3, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_SKY_ZENITH_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_SKY_ZENITH_UNIFORM], RAS_Uniform::UNI_FLOAT3, m_buildInFilters.rain_sky_zenith, sizeof(float) * 3, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_LIGHTNING_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_LIGHTNING_UNIFORM], RAS_Uniform::UNI_FLOAT4, m_buildInFilters.rain_lightning, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_COLOR_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_COLOR_UNIFORM], RAS_Uniform::UNI_FLOAT3, m_buildInFilters.rain_color, sizeof(float) * 3, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_STYLE_UNIFORM] != -1) {
		float style = (float)m_buildInFilters.rain_style;
		SetUniformfv(m_predefinedUniforms[GE_RAIN_STYLE_UNIFORM], RAS_Uniform::UNI_FLOAT, &style, sizeof(float), 1);
	}
	if (m_predefinedUniforms[GE_RAIN_FALL_PHASE_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_FALL_PHASE_UNIFORM], RAS_Uniform::UNI_FLOAT, &m_buildInFilters.rain_fall_phase, sizeof(float), 1);
	}
	if (m_predefinedUniforms[GE_RAIN_VELOCITY_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_VELOCITY_UNIFORM], RAS_Uniform::UNI_FLOAT4, m_buildInFilters.rain_velocity, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_RAIN_VELOCITY_STRETCH_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_VELOCITY_STRETCH_UNIFORM], RAS_Uniform::UNI_FLOAT, &m_buildInFilters.rain_velocity_stretch, sizeof(float), 1);
	}
	if (m_predefinedUniforms[GE_RAIN_SHELTER_UNIFORM] != -1) {
		SetUniform(m_predefinedUniforms[GE_RAIN_SHELTER_UNIFORM], kRainShelterUnit);
	}
	if (m_predefinedUniforms[GE_RAIN_SHELTER_AREA_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_RAIN_SHELTER_AREA_UNIFORM], RAS_Uniform::UNI_FLOAT4, m_buildInFilters.rain_shelter_area, sizeof(float) * 4, 1);
	}

	if (m_predefinedUniforms[GE_CLOUDS_PARAMS_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.cloud_coverage, m_buildInFilters.cloud_scale,
						   m_buildInFilters.cloud_speed, m_buildInFilters.cloud_time};
		SetUniformfv(m_predefinedUniforms[GE_CLOUDS_PARAMS_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_CLOUDS_COLOR_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_CLOUDS_COLOR_UNIFORM], RAS_Uniform::UNI_FLOAT3, m_buildInFilters.cloud_color, sizeof(float) * 3, 1);
	}
	if (m_predefinedUniforms[GE_CLOUDS_MASK_UNIFORM] != -1) {
		float mask = (float)m_buildInFilters.cloud_mask;
		SetUniformfv(m_predefinedUniforms[GE_CLOUDS_MASK_UNIFORM], RAS_Uniform::UNI_FLOAT, &mask, sizeof(float), 1);
	}
	if (m_predefinedUniforms[GE_SKYLAYERS_PARAMS_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.sky_layer_coverage, m_buildInFilters.sky_layer_scale,
						   m_buildInFilters.sky_layer_speed, m_buildInFilters.cloud_time};
		SetUniformfv(m_predefinedUniforms[GE_SKYLAYERS_PARAMS_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_SKYLAYERS_COLOR_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_SKYLAYERS_COLOR_UNIFORM], RAS_Uniform::UNI_FLOAT3, m_buildInFilters.sky_layer_color, sizeof(float) * 3, 1);
	}
	if (m_predefinedUniforms[GE_CLOUDS_QUALITY_UNIFORM] != -1) {
		float quality[3] = {(float)m_buildInFilters.cloud_detail, (float)m_buildInFilters.sky_layer_detail,
							m_buildInFilters.sky_layer_relief};
		SetUniformfv(m_predefinedUniforms[GE_CLOUDS_QUALITY_UNIFORM], RAS_Uniform::UNI_FLOAT3, quality, sizeof(float) * 3, 1);
	}

	if (m_predefinedUniforms[GE_VCLOUDS_PARAMS1_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.vcloud_coverage, m_buildInFilters.vcloud_scale,
						   m_buildInFilters.vcloud_speed, m_buildInFilters.cloud_time};
		SetUniformfv(m_predefinedUniforms[GE_VCLOUDS_PARAMS1_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_VCLOUDS_PARAMS2_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.vcloud_altitude, m_buildInFilters.vcloud_thickness,
						   m_buildInFilters.vcloud_density, m_buildInFilters.vcloud_detail_scale};
		SetUniformfv(m_predefinedUniforms[GE_VCLOUDS_PARAMS2_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_VCLOUDS_PARAMS3_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.vcloud_silver_intensity, (float)m_buildInFilters.vcloud_quality,
						   m_buildInFilters.vcloud_shadow_enable ? 1.0f : 0.0f, m_buildInFilters.vcloud_shadow_strength};
		SetUniformfv(m_predefinedUniforms[GE_VCLOUDS_PARAMS3_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_VCLOUDS_COLOR_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_VCLOUDS_COLOR_UNIFORM], RAS_Uniform::UNI_FLOAT3, m_buildInFilters.vcloud_color, sizeof(float) * 3, 1);
	}
	if (m_predefinedUniforms[GE_VCLOUDS_SUNDIR_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_VCLOUDS_SUNDIR_UNIFORM], RAS_Uniform::UNI_FLOAT3, m_buildInFilters.vcloud_sundir, sizeof(float) * 3, 1);
	}

	if (m_predefinedUniforms[GE_LENSFLARE_PARAMS_UNIFORM] != -1) {
		float params[4] = {m_buildInFilters.flare_scale, m_buildInFilters.flare_intensity, m_buildInFilters.flare_time, m_buildInFilters.flare_quality};
		SetUniformfv(m_predefinedUniforms[GE_LENSFLARE_PARAMS_UNIFORM], RAS_Uniform::UNI_FLOAT4, params, sizeof(float) * 4, 1);
	}
	if (m_predefinedUniforms[GE_LENSFLARE_SUNPOS_UNIFORM] != -1) {
		float params[2] = {m_buildInFilters.flare_sun_x, m_buildInFilters.flare_sun_y};
		SetUniformfv(m_predefinedUniforms[GE_LENSFLARE_SUNPOS_UNIFORM], RAS_Uniform::UNI_FLOAT2, params, sizeof(float) * 2, 1);
	}

	if (m_predefinedUniforms[GE_CAMERAFX_UNIFORM] != -1) {
		SetUniformfv(m_predefinedUniforms[GE_CAMERAFX_UNIFORM], RAS_Uniform::UNI_FLOAT4, m_buildInFilters.camera_fx,
		             sizeof(float) * 44, 11);
	}

	/* GameObject Uniforms */
	for (unsigned int i = 0, size = m_properties.size(); i < size; ++i) {
		const std::string& prop = m_properties[i];
		unsigned int uniformLoc = m_propertiesLoc[i];

		EXP_Value *property = m_gameObject->GetProperty(prop);

		if (!property) {
			continue;
		}

		switch (property->GetValueType()) {
			case VALUE_INT_TYPE:
			case VALUE_BOOL_TYPE: /* uniform bool is set with glUniform1i. */
			{
				SetUniform(uniformLoc, (int)property->GetNumber());
				break;
			}
			case VALUE_FLOAT_TYPE:
			{
				SetUniform(uniformLoc, (float)property->GetNumber());
				break;
			}
			case VALUE_STRING_TYPE:
			{
				SetObjectUniform(prop, uniformLoc, property->GetText());
				break;
			}
			default:
			{
				break;
			}
		}
	}
}
