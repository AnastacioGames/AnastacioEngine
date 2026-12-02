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

/** \file gameengine/Rasterizer/RAS_Rasterizer.cpp
 *  \ingroup bgerastogl
 */

#include "KX_RenderProfileSample.h"

#include "RAS_Rasterizer.h"
#include "RAS_OpenGLRasterizer.h"
#include "RAS_OpenGLDebugDraw.h"
#include "RAS_IMaterial.h"
#include "RAS_DisplayArrayBucket.h"
#include "RAS_InstancingBuffer.h"

#include "RAS_ICanvas.h"
#include "RAS_OffScreen.h"
#include "RAS_Rect.h"
#include "RAS_TextUser.h"
#include "RAS_ILightObject.h"

#include "RAS_OpenGLLight.h"
#include "RAS_OpenGLSync.h"

#include "GPU_draw.h"
#include "GPU_extensions.h"
#include "GPU_material.h"
#include "GPU_shader.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "GPU_texture.h"

#include "BLI_math_vector.h"

extern "C" {
#  include "BKE_global.h"
#  include "BLF_api.h"
}

#include "MEM_guardedalloc.h"

// XXX Clean these up <<<
#include "KX_RayCast.h"
#include "KX_GameObject.h"
// >>>

#include "CM_Message.h"
#include "CM_List.h"

RAS_Rasterizer::RAS_Rasterizer()
	:m_time(0.0f),
	m_ambient(mt::zero3),
	m_viewmatrix(mt::mat4::Identity()),
	m_viewinvmatrix(mt::mat4::Identity()),
	m_campos(mt::zero3),
	m_camortho(false),
	m_camnegscale(false),
	m_stereomode(RAS_STEREO_NOSTEREO),
	m_vrLensK(0.0f),
	m_vrLensStrength(0.3f),
	m_vrVignette(0.0f),
	m_vrChroma(0.01f),
	m_curreye(RAS_STEREO_LEFTEYE),
	m_eyeseparation(0.0f),
	m_focallength(0.0f),
	m_setfocallength(false),
	m_noOfScanlines(32),
	m_motionblur(0),
	m_motionblurvalue(-1.0f),
	m_clientobject(nullptr),
	m_auxilaryClientInfo(nullptr),
	m_drawingmode(RAS_TEXTURED),
	m_shadowMode(RAS_SHADOW_NONE),
	m_shadowColorPass(false),
	m_invertFrontFace(false),
	m_overrideShader(RAS_OVERRIDE_SHADER_NONE)
{
	m_impl.reset(new RAS_OpenGLRasterizer(this));
	m_debugDrawImpl.reset(new RAS_OpenGLDebugDraw());

	m_numgllights = m_impl->GetNumLights();
	for (unsigned int i = 0; i < GPU_SHADOW_LAMPS_COUNT; i++) {
		m_shadowLamps[i] = nullptr;
	}
	m_sceneLights.reset(new GPUSceneLight[GPU_MATERIAL_NUM_SCENE_LIGHTS]());

	InitOverrideShadersInterface();

	m_state.frontFace = -1;
	m_state.cullFace = -1;
	m_state.polyOffset[0] = -1.0f;
	m_state.polyOffset[1] = -1.0f;
}

RAS_Rasterizer::~RAS_Rasterizer()
{
}

/* GPU_set_material_alpha_blend() guarda o último modo em cache e não reaplica o mesmo
 * modo. Quem liga/desliga GL_BLEND ou GL_ALPHA_TEST por fora (filtros 2D, blend
 * customizado de material) deixa esse cache mentindo: o próximo material com o mesmo
 * modo pula a chamada e desenha sem blend. -1 marca o estado como desconhecido. */
static void ras_invalidate_alpha_blend(RAS_Rasterizer::EnableBit bit)
{
	if (ELEM(bit, RAS_Rasterizer::RAS_BLEND, RAS_Rasterizer::RAS_ALPHA_TEST)) {
		GPU_set_material_alpha_blend(-1);
	}
}

void RAS_Rasterizer::Enable(RAS_Rasterizer::EnableBit bit)
{
	m_impl->Enable(bit);
	ras_invalidate_alpha_blend(bit);
}

void RAS_Rasterizer::Disable(RAS_Rasterizer::EnableBit bit)
{
	m_impl->Disable(bit);
	ras_invalidate_alpha_blend(bit);
}

void RAS_Rasterizer::SetDepthFunc(RAS_Rasterizer::DepthFunc func)
{
	m_impl->SetDepthFunc(func);
}

void RAS_Rasterizer::SetBlendFunc(BlendFunc src, BlendFunc dst)
{
	m_impl->SetBlendFunc(src, dst);
	GPU_set_material_alpha_blend(-1);
}

void RAS_Rasterizer::SetAmbientColor(const mt::vec3& color)
{
	m_ambient = color;
}

void RAS_Rasterizer::SetAmbient(float factor)
{
	m_impl->SetAmbient(m_ambient, factor);
}

void RAS_Rasterizer::SetFog(short type, float start, float dist, float intensity, const mt::vec3& color)
{
	m_impl->SetFog(type, start, dist, intensity, color);
}

void RAS_Rasterizer::Init()
{
	GPU_state_init();

	Disable(RAS_BLEND);
	Disable(RAS_ALPHA_TEST);
	//m_last_alphablend = GPU_BLEND_SOLID;
	GPU_set_material_alpha_blend(GPU_BLEND_SOLID);

	SetFrontFace(true);

	SetColorMask(true, true, true, true);

	m_impl->Init();
}

void RAS_Rasterizer::Exit()
{
	SetCullFace(true);
	Enable(RAS_DEPTH_TEST);

	SetClearDepth(1.0f);
	SetColorMask(true, true, true, true);

	SetClearColor(0.0f, 0.0f, 0.0f, 0.0f);

	Clear(RAS_COLOR_BUFFER_BIT | RAS_DEPTH_BUFFER_BIT);
	SetDepthMask(RAS_DEPTHMASK_ENABLED);
	SetDepthFunc(RAS_LEQUAL);
	SetBlendFunc(RAS_ONE, RAS_ZERO);

	Disable(RAS_POLYGON_STIPPLE);

	Disable(RAS_LIGHTING);
	m_impl->Exit();

	ResetGlobalDepthTexture();

	EndFrame();
}

namespace {
int g_lastDrawCalls = 0;
int g_lastMaterialChanges = 0;
int g_lastLightBinds = 0;
int g_drawCallsThisFrame = 0;
int g_materialChangesThisFrame = 0;
int g_lightBindsThisFrame = 0;
/* Draw calls per pass: index = DrawType, last slot (RAS_DRAW_MAX) = outside Renderbuckets (filters, UI). */
int g_passDrawsThisFrame[RAS_Rasterizer::RAS_DRAW_MAX + 1] = {0};
int g_passDrawsLast[RAS_Rasterizer::RAS_DRAW_MAX + 1] = {0};
int g_currentPass = RAS_Rasterizer::RAS_DRAW_MAX;

/// Calls RAS_Rasterizer::PopMatrix on scope exit, matching a prior PushMatrix.
class RAS_PopMatrixGuard
{
	RAS_Rasterizer *m_rasty;

public:
	RAS_PopMatrixGuard(RAS_Rasterizer *rasty)
		:m_rasty(rasty)
	{
	}
	~RAS_PopMatrixGuard()
	{
		m_rasty->PopMatrix();
	}
};
}

void RAS_Rasterizer::ResetDrawCallCounters()
{
	g_lastDrawCalls = g_drawCallsThisFrame;
	g_lastMaterialChanges = g_materialChangesThisFrame;
	g_lastLightBinds = g_lightBindsThisFrame;
	g_drawCallsThisFrame = 0;
	g_materialChangesThisFrame = 0;
	g_lightBindsThisFrame = 0;
	for (int i = 0; i <= RAS_DRAW_MAX; ++i) {
		g_passDrawsLast[i] = g_passDrawsThisFrame[i];
		g_passDrawsThisFrame[i] = 0;
	}
}

void RAS_Rasterizer::IncDrawCallCount()
{
	++g_drawCallsThisFrame;
	++g_passDrawsThisFrame[g_currentPass];
}

int RAS_Rasterizer::SetCurrentPass(int pass)
{
	const int old = g_currentPass;
	g_currentPass = (pass >= 0 && pass < RAS_DRAW_MAX) ? pass : (int)RAS_DRAW_MAX;
	return old;
}

int RAS_Rasterizer::GetLastPassDrawCalls(int pass)
{
	return (pass >= 0 && pass <= RAS_DRAW_MAX) ? g_passDrawsLast[pass] : 0;
}

void RAS_Rasterizer::IncMaterialChangeCount()
{
	++g_materialChangesThisFrame;
}

void RAS_Rasterizer::IncLightBindCount()
{
	++g_lightBindsThisFrame;
}

int RAS_Rasterizer::GetLastDrawCalls()
{
	return g_lastDrawCalls;
}

int RAS_Rasterizer::GetLastMaterialChanges()
{
	return g_lastMaterialChanges;
}

int RAS_Rasterizer::GetLastLightBinds()
{
	return g_lastLightBinds;
}

void RAS_Rasterizer::BeginFrame(double time)
{
	m_time = time;
	ResetDrawCallCounters();

	m_state.polyOffset[0] = -1.0f;
	m_state.polyOffset[1] = -1.0f;

	SetCullFace(true);
	Enable(RAS_DEPTH_TEST);

	Disable(RAS_BLEND);
	Disable(RAS_ALPHA_TEST);
	//m_last_alphablend = GPU_BLEND_SOLID;
	GPU_set_material_alpha_blend(GPU_BLEND_SOLID);

	SetFrontFace(true);

	m_impl->BeginFrame();

	Enable(RAS_MULTISAMPLE);

	Enable(RAS_SCISSOR_TEST);

	SetDepthFunc(RAS_LEQUAL);

	// Render Tools
	m_clientobject = nullptr;
	m_lastlightlayer = -1;
	m_lastauxinfo = nullptr;
	m_lastlighting = true; /* force disable in DisableLights() */

	DisableLights();
}

void RAS_Rasterizer::EndFrame()
{
	SetColorMask(true, true, true, true);

	Disable(RAS_MULTISAMPLE);
}

void RAS_Rasterizer::SetDrawingMode(RAS_Rasterizer::DrawType drawingmode)
{
	m_drawingmode = drawingmode;
}

RAS_Rasterizer::DrawType RAS_Rasterizer::GetDrawingMode()
{
	return m_drawingmode;
}

void RAS_Rasterizer::SetShadowMode(RAS_Rasterizer::ShadowType shadowmode)
{
	m_shadowMode = shadowmode;
}

RAS_Rasterizer::ShadowType RAS_Rasterizer::GetShadowMode()
{
	return m_shadowMode;
}

void RAS_Rasterizer::SetShadowColorPass(bool enable)
{
	m_shadowColorPass = enable;
}

bool RAS_Rasterizer::GetShadowColorPass() const
{
	return m_shadowColorPass;
}

void RAS_Rasterizer::SetDepthMask(DepthMask depthmask)
{
	m_impl->SetDepthMask(depthmask);
}

unsigned int *RAS_Rasterizer::MakeScreenshot(int x, int y, int width, int height)
{
	return m_impl->MakeScreenshot(x, y, width, height);
}

void RAS_Rasterizer::Clear(int clearbit)
{
	m_impl->Clear(clearbit);
}

void RAS_Rasterizer::SetClearColor(float r, float g, float b, float a)
{
	m_impl->SetClearColor(r, g, b, a);
}

void RAS_Rasterizer::SetClearDepth(float d)
{
	m_impl->SetClearDepth(d);
}

void RAS_Rasterizer::SetColorMask(bool r, bool g, bool b, bool a)
{
	m_impl->SetColorMask(r, g, b, a);
}

void RAS_Rasterizer::DrawOverlayPlane()
{
	m_impl->DrawOverlayPlane();
}

void RAS_Rasterizer::DrawOffScreen(RAS_OffScreen *srcOffScreen, RAS_OffScreen *dstOffScreen, bool lensDistort)
{
	if (srcOffScreen->GetSamples() > 0) {
		srcOffScreen->Blit(dstOffScreen, true);
		dstOffScreen->Bind();
	}
	else {
		srcOffScreen->BindColorTexture(0, 0);

		if (lensDistort && (m_vrLensK > 0.0f || m_vrVignette > 0.0f)) {
			GPUShader *shader = GPU_shader_get_builtin_shader(GPU_SHADER_VR_LENS);
			GPU_shader_bind(shader);

			OverrideShaderVRLensInterface *interface = (OverrideShaderVRLensInterface *)GPU_shader_get_interface(shader);
			GPU_shader_uniform_int(shader, interface->colorTexLoc, 0);
			GPU_shader_uniform_float(shader, interface->kLoc, m_vrLensK);
			GPU_shader_uniform_float(shader, interface->vignetteLoc, m_vrVignette);
			GPU_shader_uniform_float(shader, interface->chromaLoc, (m_vrLensK > 0.0f) ? m_vrChroma : 0.0f);
			int vp[4];
			GetViewport(vp);
			GPU_shader_uniform_float(shader, interface->aspectLoc, (vp[3] > 0) ? (0.5f * vp[2]) / vp[3] : 1.0f);
		}
		else {
			GPUShader *shader = GPU_shader_get_builtin_shader(GPU_SHADER_DRAW_FRAME_BUFFER);
			GPU_shader_bind(shader);

			OverrideShaderDrawFrameBufferInterface *interface = (OverrideShaderDrawFrameBufferInterface *)GPU_shader_get_interface(shader);
			GPU_shader_uniform_int(shader, interface->colorTexLoc, 0);
		}

		DrawOverlayPlane();

		GPU_shader_unbind();

		srcOffScreen->UnbindColorTexture(0);
	}
}

void RAS_Rasterizer::DrawOffScreen(RAS_ICanvas *canvas, RAS_OffScreen *offScreen, RAS_OffScreen *upscaled)
{
	/* TAA upscaling already drew the window size image (RAS_2DFilterManager, RANGE_TAAU): it
	 * replaces the reduced one, so FSR 1 EASU below is skipped by the size test. */
	if (upscaled) {
		offScreen = upscaled;
	}
	if (offScreen->GetSamples() > 0) {
		offScreen = offScreen->Blit(canvas->GetOffScreen(RAS_OffScreen::RAS_OFFSCREEN_EYE_LEFT1), false);
	}

	const int *viewport = canvas->GetViewPort();
	SetViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
	SetScissor(viewport[0], viewport[1], viewport[2], viewport[3]);

	SetFrontFace(true);
	SetDepthFunc(RAS_ALWAYS);

	RAS_OffScreen::RestoreScreen();
	/* Reduced render (dynamic resolution): FSR 1 instead of the plain stretch. Only without
	 * VR lens distortion, which has its own resampling. FSR is the default (RANGE_UPSCALE=bilinear restores the plain stretch):
	 * EASU upscales into a full size target, then RCAS sharpens it onto the screen.
	 * RANGE_UPSCALE=easu skips RCAS. RANGE_FSR_SHARP sets the RCAS stops (0 = strongest, default 0.2). */
	static const int fsrMode = []() {
		const char *mode = getenv("RANGE_UPSCALE");
		if (!mode || !mode[0]) {
			return 2;
		}
		return (strcmp(mode, "bilinear") == 0) ? 0 : (strcmp(mode, "easu") == 0) ? 1 : 2;
	}();
	static const float fsrSharp = []() {
		const char *stops = getenv("RANGE_FSR_SHARP");
		return exp2f(-((stops && stops[0]) ? std::max(0.0f, (float)atof(stops)) : 0.2f));
	}();
	GPUShader *easuShader = nullptr;
	if (fsrMode > 0 && m_vrLensK <= 0.0f && m_vrVignette <= 0.0f &&
	    ((int)offScreen->GetWidth() < viewport[2] || (int)offScreen->GetHeight() < viewport[3]))
	{
		easuShader = GPU_shader_get_builtin_shader(GPU_SHADER_FSR_EASU);
	}
	GPUShader *rcasShader = nullptr;
	if (easuShader && fsrMode == 2) {
		rcasShader = GPU_shader_get_builtin_shader(GPU_SHADER_FSR_RCAS);
		if (rcasShader && (!m_fsrOffScreen || (int)m_fsrOffScreen->GetWidth() != viewport[2] ||
		                   (int)m_fsrOffScreen->GetHeight() != viewport[3]))
		{
			m_fsrOffScreen.reset(new RAS_OffScreen(viewport[2], viewport[3], 0, {{1, RAS_HDR_NONE}},
			                                       RAS_OffScreen::RAS_OFFSCREEN_CUSTOM));
			if (!m_fsrOffScreen->GetValid()) {
				m_fsrOffScreen.reset();
			}
		}
		if (!m_fsrOffScreen) {
			rcasShader = nullptr;
		}
	}
	/* TAA upscaling: the image is already at the window size, only RCAS sharpens it onto the
	 * screen (the TAA pass softens a little when it rebuilds; RANGE_TAAU_RCAS=0 skips it, A/B). */
	static const bool taauRcas = !(getenv("RANGE_TAAU_RCAS") && getenv("RANGE_TAAU_RCAS")[0] == '0');
	GPUShader *taauRcasShader = (upscaled && taauRcas && fsrMode == 2 && m_vrLensK <= 0.0f && m_vrVignette <= 0.0f) ?
	                            GPU_shader_get_builtin_shader(GPU_SHADER_FSR_RCAS) : nullptr;
	if (taauRcasShader && !easuShader) {
		offScreen->BindColorTexture(0, 0);
		GPU_shader_bind(taauRcasShader);
		OverrideShaderFsrRcasInterface *rcas = (OverrideShaderFsrRcasInterface *)GPU_shader_get_interface(taauRcasShader);
		GPU_shader_uniform_int(taauRcasShader, rcas->colorTexLoc, 0);
		const float svp[4] = {(float)viewport[0], (float)viewport[1], (float)viewport[2], (float)viewport[3]};
		GPU_shader_uniform_vector(taauRcasShader, rcas->viewportLoc, 4, 1, svp);
		GPU_shader_uniform_float(taauRcasShader, rcas->sharpLoc, fsrSharp);
		DrawOverlayPlane();
		GPU_shader_unbind();
		offScreen->UnbindColorTexture(0);
	}
	else if (easuShader) {
		float vp[4] = {(float)viewport[0], (float)viewport[1], (float)viewport[2], (float)viewport[3]};
		if (rcasShader) {
			// EASU into the full size target, starting at its origin.
			m_fsrOffScreen->Bind();
			SetViewport(0, 0, viewport[2], viewport[3]);
			SetScissor(0, 0, viewport[2], viewport[3]);
			vp[0] = vp[1] = 0.0f;
		}
		offScreen->BindColorTexture(0, 0);
		GPU_shader_bind(easuShader);
		OverrideShaderFsrEasuInterface *interface = (OverrideShaderFsrEasuInterface *)GPU_shader_get_interface(easuShader);
		GPU_shader_uniform_int(easuShader, interface->colorTexLoc, 0);
		GPU_shader_uniform_vector(easuShader, interface->viewportLoc, 4, 1, vp);
		DrawOverlayPlane();
		GPU_shader_unbind();
		offScreen->UnbindColorTexture(0);

		if (rcasShader) {
			RAS_OffScreen::RestoreScreen();
			SetViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
			SetScissor(viewport[0], viewport[1], viewport[2], viewport[3]);
			m_fsrOffScreen->BindColorTexture(0, 0);
			GPU_shader_bind(rcasShader);
			OverrideShaderFsrRcasInterface *rcas = (OverrideShaderFsrRcasInterface *)GPU_shader_get_interface(rcasShader);
			GPU_shader_uniform_int(rcasShader, rcas->colorTexLoc, 0);
			const float svp[4] = {(float)viewport[0], (float)viewport[1], (float)viewport[2], (float)viewport[3]};
			GPU_shader_uniform_vector(rcasShader, rcas->viewportLoc, 4, 1, svp);
			GPU_shader_uniform_float(rcasShader, rcas->sharpLoc, fsrSharp);
			DrawOverlayPlane();
			GPU_shader_unbind();
			m_fsrOffScreen->UnbindColorTexture(0);
		}
	}
	else {
		DrawOffScreen(offScreen, nullptr, true);
	}
	SetDepthFunc(RAS_LEQUAL);
}

void RAS_Rasterizer::DrawStereoOffScreen(RAS_ICanvas *canvas, RAS_OffScreen *leftOffScreen, RAS_OffScreen *rightOffScreen,
                                         StereoMode stereoMode)
{
	if (leftOffScreen->GetSamples() > 0) {
		// Then leftOffScreen == RAS_OFFSCREEN_EYE_LEFT0.
		leftOffScreen = leftOffScreen->Blit(canvas->GetOffScreen(RAS_OffScreen::RAS_OFFSCREEN_EYE_LEFT1), false);
	}

	if (rightOffScreen->GetSamples() > 0) {
		// Then rightOffScreen == RAS_OFFSCREEN_EYE_RIGHT0.
		rightOffScreen = rightOffScreen->Blit(canvas->GetOffScreen(RAS_OffScreen::RAS_OFFSCREEN_EYE_RIGHT1), false);
	}

	const int *viewport = canvas->GetViewPort();
	SetViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
	SetScissor(viewport[0], viewport[1], viewport[2], viewport[3]);

	SetFrontFace(true);
	SetDepthFunc(RAS_ALWAYS);

	RAS_OffScreen::RestoreScreen();

	if (stereoMode == RAS_STEREO_VINTERLACE || stereoMode == RAS_STEREO_INTERLACED) {
		GPUShader *shader = GPU_shader_get_builtin_shader(GPU_SHADER_STEREO_STIPPLE);
		GPU_shader_bind(shader);

		OverrideShaderStereoStippleInterface *interface = (OverrideShaderStereoStippleInterface *)GPU_shader_get_interface(shader);

		leftOffScreen->BindColorTexture(0, 0);
		rightOffScreen->BindColorTexture(0, 1);

		GPU_shader_uniform_int(shader, interface->leftEyeTexLoc, 0);
		GPU_shader_uniform_int(shader, interface->rightEyeTexLoc, 1);
		GPU_shader_uniform_int(shader, interface->stippleIdLoc, (stereoMode == RAS_STEREO_INTERLACED) ? 1 : 0);

		DrawOverlayPlane();

		GPU_shader_unbind();

		leftOffScreen->UnbindColorTexture(0);
		rightOffScreen->UnbindColorTexture(0);
	}
	else if (stereoMode == RAS_STEREO_ANAGLYPH) {
		GPUShader *shader = GPU_shader_get_builtin_shader(GPU_SHADER_STEREO_ANAGLYPH);
		GPU_shader_bind(shader);

		leftOffScreen->BindColorTexture(0, 0);
		rightOffScreen->BindColorTexture(0, 1);

		DrawOverlayPlane();

		GPU_shader_unbind();

		leftOffScreen->UnbindColorTexture(0);
		rightOffScreen->UnbindColorTexture(0);
	}

	SetDepthFunc(RAS_LEQUAL);
}

RAS_Rect RAS_Rasterizer::GetRenderArea(RAS_ICanvas *canvas, StereoMode stereoMode, StereoEye eye)
{
	RAS_Rect area;
	// only above/below stereo method needs viewport adjustment
	switch (stereoMode) {
		case RAS_STEREO_ABOVEBELOW:
		{
			switch (eye) {
				case RAS_STEREO_LEFTEYE:
				{
					// upper half of window
					area.SetLeft(0);
					area.SetBottom(canvas->GetRenderHeight() - (canvas->GetRenderHeight() - m_noOfScanlines - 1) / 2);

					area.SetRight(canvas->GetRenderWidth() - 1);
					area.SetTop(canvas->GetRenderHeight() - 1);
					break;
				}
				case RAS_STEREO_RIGHTEYE:
				{
					// lower half of window
					area.SetLeft(0);
					area.SetBottom(0);
					area.SetRight(canvas->GetRenderWidth() - 1);
					area.SetTop((canvas->GetRenderHeight() - 1 - m_noOfScanlines) / 2);
					break;
				}
				default:
				{
					break;
				}
			}
			break;
		}
		case RAS_STEREO_3DTVTOPBOTTOM:
		{
			switch (eye) {
				case RAS_STEREO_LEFTEYE:
				{
					// upper half of window
					area.SetLeft(0);
					area.SetBottom(canvas->GetRenderHeight() - canvas->GetRenderHeight() / 2);

					area.SetRight(canvas->GetRenderWidth() - 1);
					area.SetTop(canvas->GetRenderHeight() - 1);
					break;
				}
				case RAS_STEREO_RIGHTEYE:
				{
					// lower half of window
					area.SetLeft(0);
					area.SetBottom(0);
					area.SetRight(canvas->GetRenderWidth() - 1);
					area.SetTop((canvas->GetRenderHeight() - 1) / 2);
					break;
				}
				default:
				{
					break;
				}
			}
			break;
		}
		case RAS_STEREO_SIDEBYSIDE:
		{
			switch (eye) {
				case RAS_STEREO_LEFTEYE:
				{
					// Left half of window
					area.SetLeft(0);
					area.SetBottom(0);
					area.SetRight((canvas->GetRenderWidth() - 1) / 2);
					area.SetTop(canvas->GetRenderHeight() - 1);
					break;
				}
				case RAS_STEREO_RIGHTEYE:
				{
					// Right half of window
					area.SetLeft(canvas->GetRenderWidth() / 2);
					area.SetBottom(0);
					area.SetRight(canvas->GetRenderWidth() - 1);
					area.SetTop(canvas->GetRenderHeight() - 1);
					break;
				}
				default:
				{
					break;
				}
			}
			break;
		}
		default:
		{
			// every available pixel
			area.SetLeft(0);
			area.SetBottom(0);
			area.SetRight(canvas->GetRenderWidth() - 1);
			area.SetTop(canvas->GetRenderHeight() - 1);
			break;
		}
	}

	return area;
}

void RAS_Rasterizer::SetStereoMode(const StereoMode stereomode)
{
	m_stereomode = stereomode;
}

void RAS_Rasterizer::SetVRLensDistortion(float k)
{
	m_vrLensK = k;
}

RAS_Rasterizer::StereoMode RAS_Rasterizer::GetStereoMode()
{
	return m_stereomode;
}

void RAS_Rasterizer::SetEye(const StereoEye eye)
{
	m_curreye = eye;
}

RAS_Rasterizer::StereoEye RAS_Rasterizer::GetEye()
{
	return m_curreye;
}

void RAS_Rasterizer::SetEyeSeparation(const float eyeseparation)
{
	m_eyeseparation = eyeseparation;
}

float RAS_Rasterizer::GetEyeSeparation()
{
	return m_eyeseparation;
}

void RAS_Rasterizer::SetFocalLength(const float focallength)
{
	m_focallength = focallength;
	m_setfocallength = true;
}

float RAS_Rasterizer::GetFocalLength()
{
	return m_focallength;
}

RAS_ISync *RAS_Rasterizer::CreateSync(int type)
{
	RAS_ISync *sync = new RAS_OpenGLSync();

	if (!sync->Create((RAS_ISync::RAS_SYNC_TYPE)type)) {
		delete sync;
		return nullptr;
	}
	return sync;
}

const mt::mat4& RAS_Rasterizer::GetViewMatrix() const
{
	return m_viewmatrix;
}

const mt::mat4& RAS_Rasterizer::GetViewInvMatrix() const
{
	return m_viewinvmatrix;
}

const mt::mat4& RAS_Rasterizer::GetProjectionMatrix() const
{
	return m_projmatrix;
}

void RAS_Rasterizer::IndexPrimitivesText(RAS_MeshSlot *ms)
{
	RAS_TextUser *textUser = (RAS_TextUser *)ms->m_meshUser;

	float mat[16];
	textUser->GetMatrix().Pack(mat);

	const mt::vec3& spacing = textUser->GetSpacing();
	const mt::vec3& offset = textUser->GetOffset();

	mat[12] += offset[0];
	mat[13] += offset[1];
	mat[14] += offset[2];

#ifndef __EMSCRIPTEN__
	/* Bitmap atlas: quads already hold the line breaks, in text space. */
	if (textUser->GetAtlasTexture() && textUser->GetAtlasQuads()) {
		m_impl->RenderTextAtlas3D(textUser->GetAtlasTexture(), *textUser->GetAtlasQuads(),
		                          textUser->GetColor().Data(), mat, textUser->GetAtlasHardEdge());
		return;
	}
#endif

	for (unsigned short int i = 0, size = textUser->GetTexts().size(); i < size; ++i) {
		if (i != 0) {
			mat[12] -= spacing[0];
			mat[13] -= spacing[1];
			mat[14] -= spacing[2];
		}
		RenderText3D(textUser->GetFontId(), textUser->GetTexts()[i], textUser->GetSize(), textUser->GetDpi(),
		             textUser->GetColor().Data(), mat, textUser->GetAspect(), textUser->GetUseShadows(), textUser->GetShadowOffset().Data(), textUser->GetShadowColor().Data());
	}
}

void RAS_Rasterizer::SetProjectionMatrix(const mt::mat4 & mat)
{
	m_projmatrix = mat;

	SetMatrixMode(RAS_PROJECTION);
	LoadMatrix((float *)mat.Data());

	m_camortho = (mat(3, 3) != 0.0f);
}

mt::mat4 RAS_Rasterizer::GetFrustumMatrix(StereoMode stereoMode, StereoEye eye, float focallength,
                                          float left, float right, float bottom, float top, float frustnear, float frustfar)
{
	// correction for stereo
	if (stereoMode > RAS_STEREO_NOSTEREO) {
		// if Rasterizer.setFocalLength is not called we use the camera focallength
		if (!m_setfocallength) {
			// if focallength is null we use a value known to be reasonable
			m_focallength = (focallength == 0.0f) ? m_eyeseparation * 30.0f
							: focallength;
		}

		const float near_div_focallength = frustnear / m_focallength;
		const float offset = 0.5f * m_eyeseparation * near_div_focallength;
		switch (eye) {
			case RAS_STEREO_LEFTEYE:
			{
				left += offset;
				right += offset;
				break;
			}
			case RAS_STEREO_RIGHTEYE:
			{
				left -= offset;
				right -= offset;
				break;
			}
			default:
			{
				break;
			}
		}
		// leave bottom and top untouched
		if (stereoMode == RAS_STEREO_3DTVTOPBOTTOM) {
			// restore the vertical frustum because the 3DTV will
			// expand the top and bottom part to the full size of the screen
			bottom *= 2.0f;
			top *= 2.0f;
		}
	}

	return GetFrustumMatrix(left, right, bottom, top, frustnear, frustfar);
}

mt::mat4 RAS_Rasterizer::GetFrustumMatrix(float left, float right, float bottom, float top, float frustnear, float frustfar)
{
	return mt::mat4::Perspective(left, right, bottom, top, frustnear, frustfar);
}

mt::mat4 RAS_Rasterizer::GetOrthoMatrix(float left,
                                        float right,
                                        float bottom,
                                        float top,
                                        float frustnear,
                                        float frustfar)
{
	return mt::mat4::Ortho(left, right, bottom, top, frustnear, frustfar);
}

// next arguments probably contain redundant info, for later...
mt::mat4 RAS_Rasterizer::GetViewMatrix(StereoMode stereoMode, StereoEye eye, const mt::mat3x4 &camtrans, bool perspective)
{
	// correction for stereo
	if ((stereoMode != RAS_STEREO_NOSTEREO) && perspective) {
		static const mt::vec3 unitViewDir = -mt::axisY3;  // minus y direction, Blender convention
		static const mt::vec3 unitViewupVec = mt::axisZ3;

		const mt::mat3& camOrientMat3x3 = camtrans.RotationMatrix().Transpose();
		// actual viewDir
		const mt::vec3 viewDir = camOrientMat3x3 * unitViewDir;  // this is the moto convention, vector on right hand side
		// actual viewup vec
		const mt::vec3 viewupVec = camOrientMat3x3 * unitViewupVec;

		// vector between eyes
		const mt::vec3 eyeline = mt::cross(viewDir, viewupVec);

		mt::mat3x4 trans = camtrans;
		switch (eye) {
			case RAS_STEREO_LEFTEYE:
			{
				// translate to left by half the eye distance
				const mt::mat3x4 transform(mt::mat3::Identity(), -eyeline *m_eyeseparation / 2.0f);
				trans *= transform;
				break;
			}
			case RAS_STEREO_RIGHTEYE:
			{
				// translate to right by half the eye distance
				const mt::mat3x4 transform(mt::mat3::Identity(), eyeline *m_eyeseparation / 2.0f);
				trans *= transform;
				break;
			}
			default:
			{
				break;
			}
		}

		return mt::mat4::FromAffineTransform(trans);
	}

	return mt::mat4::FromAffineTransform(camtrans);
}

void RAS_Rasterizer::SetViewMatrix(const mt::mat4& viewmat, bool negscale)
{
	m_viewmatrix = viewmat;
	m_viewinvmatrix = m_viewmatrix.Inverse();
	m_campos = m_viewinvmatrix.TranslationVector3D();
	m_camnegscale = negscale;

	SetMatrixMode(RAS_MODELVIEW);
	LoadMatrix((float *)m_viewmatrix.Data());
}

void RAS_Rasterizer::SetViewMatrix(const mt::mat4& viewmat)
{
	SetViewMatrix(viewmat, false);
}

void RAS_Rasterizer::SetViewMatrix(const mt::mat4 &viewmat, const mt::vec3& scale)
{
	mt::mat4 mat = viewmat;
	for (unsigned short i = 0; i < 3; ++i) {
		// Negate row scaling if the scale is negative.
		if (scale[i] < 0.0f) {
			for (unsigned short j = 0; j < 4; ++j) {
				mat(i, j) *= -1.0f;
			}
		}
	}

	const bool negscale = (scale.x * scale.y * scale.z) < 0.0f;
	SetViewMatrix(mat, negscale);
}

void RAS_Rasterizer::SetViewport(int x, int y, int width, int height)
{
	m_impl->SetViewport(x, y, width, height);
}

void RAS_Rasterizer::GetViewport(int *rect)
{
	m_impl->GetViewport(rect);
}

void RAS_Rasterizer::SetScissor(int x, int y, int width, int height)
{
	m_impl->SetScissor(x, y, width, height);
}

const mt::vec3& RAS_Rasterizer::GetCameraPosition()
{
	return m_campos;
}

bool RAS_Rasterizer::GetCameraOrtho()
{
	return m_camortho;
}

void RAS_Rasterizer::SetCullFace(bool enable)
{
	/*if (enable == m_state.cullFace) {
		return;
	}*/
	m_state.cullFace = enable;

	if (enable) {
		Enable(RAS_CULL_FACE);
	}
	else {
		Disable(RAS_CULL_FACE);
	}
}

void RAS_Rasterizer::EnableClipPlane(unsigned short index, const mt::vec4& plane)
{
	m_impl->EnableClipPlane(index, plane);
}

void RAS_Rasterizer::DisableClipPlane(unsigned short index)
{
	m_impl->DisableClipPlane(index);
}

void RAS_Rasterizer::SetLines(bool enable)
{
	m_impl->SetLines(enable);
}

void RAS_Rasterizer::SetLinesWidth(float size)
{
  m_impl->SetLinesWidth(size);
}

void RAS_Rasterizer::SetSpecularity(float specX,
                                    float specY,
                                    float specZ,
                                    float specval)
{
	m_impl->SetSpecularity(specX, specY, specZ, specval);
}

void RAS_Rasterizer::SetShinyness(float shiny)
{
	m_impl->SetShinyness(shiny);
}

void RAS_Rasterizer::SetDiffuse(float difX, float difY, float difZ, float diffuse)
{
	m_impl->SetDiffuse(difX, difY, difZ, diffuse);
}

void RAS_Rasterizer::SetEmissive(float eX, float eY, float eZ, float e)
{
	m_impl->SetEmissive(eX, eY, eZ, e);
}

double RAS_Rasterizer::GetTime()
{
	return m_time;
}

void RAS_Rasterizer::SetPolygonOffset(DrawType drawingMode, float mult, float add)
{
	if (m_state.polyOffset[0] == mult && m_state.polyOffset[1] == add) {
		return;
	}

	m_impl->SetPolygonOffset(mult, add);

	EnableBit mode = RAS_POLYGON_OFFSET_FILL;
	if (drawingMode < RAS_TEXTURED) {
		mode = RAS_POLYGON_OFFSET_LINE;
	}
	if (mult != 0.0f || add != 0.0f) {
		Enable(mode);
	}
	else {
		Disable(mode);
	}

	m_state.polyOffset[0] = mult;
	m_state.polyOffset[1] = add;
}

void RAS_Rasterizer::EnableMotionBlur(float motionblurvalue)
{
	/* don't just set m_motionblur to 1, but check if it is 0 so
	 * we don't reset a motion blur that is already enabled */
	if (m_motionblur == 0) {
		m_motionblur = 1;
	}
	m_motionblurvalue = motionblurvalue;
}

void RAS_Rasterizer::DisableMotionBlur()
{
	m_motionblur = 0;
	m_motionblurvalue = -1.0f;
}

void RAS_Rasterizer::SetMotionBlur(unsigned short state)
{
	m_motionblur = state;
}

void RAS_Rasterizer::SetAlphaBlend(int alphablend)
{
	if (m_shadowColorPass) {
		return;
	}
	GPU_set_material_alpha_blend(alphablend);
}

void RAS_Rasterizer::SetFrontFace(bool ccw)
{
	// Invert the front face if the camera has a negative scale or if we force to inverse the front face.
	ccw ^= (m_camnegscale || m_invertFrontFace);

	if (m_state.frontFace == ccw) {
		return;
	}

	m_impl->SetFrontFace(ccw);

	m_state.frontFace = ccw;
}

void RAS_Rasterizer::SetInvertFrontFace(bool invert)
{
	m_invertFrontFace = invert;
}

void RAS_Rasterizer::SetAnisotropicFiltering(short level)
{
	GPU_set_anisotropic(G.main, (float)level);
}

short RAS_Rasterizer::GetAnisotropicFiltering()
{
	return (short)GPU_get_anisotropic();
}

void RAS_Rasterizer::SetMipmapping(MipmapOption val)
{
	const MipmapOption old = GetMipmapping();
	switch (val) {
		case RAS_Rasterizer::RAS_MIPMAP_LINEAR:
		{
			GPU_set_linear_mipmap(1);
			GPU_set_mipmap(G.main, 1);
			break;
		}
		case RAS_Rasterizer::RAS_MIPMAP_NEAREST:
		{
			GPU_set_linear_mipmap(0);
			GPU_set_mipmap(G.main, 1);
			break;
		}
		default:
		{
			GPU_set_linear_mipmap(0);
			GPU_set_mipmap(G.main, 0);
		}
	}

	// Linear <-> nearest keeps the textures: GPU_set_mipmap only acts on on/off.
	if (old != RAS_MIPMAP_NONE && val != RAS_MIPMAP_NONE && old != val) {
		GPU_update_image_filters(G.main);
	}
}

void RAS_Rasterizer::SetTextureQuality(int level)
{
	if (level != GPU_get_texture_quality()) {
		GPU_set_texture_quality(level);
		// The quality is applied at upload: reload the textures.
		GPU_free_images(G.main);
	}
}

int RAS_Rasterizer::GetTextureQuality()
{
	return GPU_get_texture_quality();
}

RAS_Rasterizer::MipmapOption RAS_Rasterizer::GetMipmapping()
{
	if (GPU_get_mipmap()) {
		if (GPU_get_linear_mipmap()) {
			return RAS_Rasterizer::RAS_MIPMAP_LINEAR;
		}
		else {
			return RAS_Rasterizer::RAS_MIPMAP_NEAREST;
		}
	}
	else {
		return RAS_Rasterizer::RAS_MIPMAP_NONE;
	}
}

void RAS_Rasterizer::InitOverrideShadersInterface()
{
	// Find uniform location for FBO shaders.

	// Draw frame buffer shader.
	{
		GPUShader *shader = GPU_shader_get_builtin_shader(GPU_SHADER_DRAW_FRAME_BUFFER);
		if (shader && !GPU_shader_get_interface(shader)) {
			OverrideShaderDrawFrameBufferInterface *interface = (OverrideShaderDrawFrameBufferInterface *)MEM_mallocN(sizeof(OverrideShaderDrawFrameBufferInterface), "OverrideShaderDrawFrameBufferInterface");

			interface->colorTexLoc = GPU_shader_get_uniform(shader, "colortex");

			GPU_shader_set_interface(shader, interface);
		}
	}

	// Lens distortion shader (VR side by side).
	{
		GPUShader *shader = GPU_shader_get_builtin_shader(GPU_SHADER_VR_LENS);
		if (shader && !GPU_shader_get_interface(shader)) {
			OverrideShaderVRLensInterface *interface = (OverrideShaderVRLensInterface *)MEM_mallocN(sizeof(OverrideShaderVRLensInterface), "OverrideShaderVRLensInterface");

			interface->colorTexLoc = GPU_shader_get_uniform(shader, "colortex");
			interface->kLoc = GPU_shader_get_uniform(shader, "lensk");
			interface->aspectLoc = GPU_shader_get_uniform(shader, "lensaspect");
			interface->vignetteLoc = GPU_shader_get_uniform(shader, "vignette");
			interface->chromaLoc = GPU_shader_get_uniform(shader, "lensca");

			GPU_shader_set_interface(shader, interface);
		}
	}

	// FSR 1 EASU upscale shader (dynamic resolution present).
	{
		GPUShader *shader = GPU_shader_get_builtin_shader(GPU_SHADER_FSR_EASU);
		if (shader && !GPU_shader_get_interface(shader)) {
			OverrideShaderFsrEasuInterface *interface = (OverrideShaderFsrEasuInterface *)MEM_mallocN(sizeof(OverrideShaderFsrEasuInterface), "OverrideShaderFsrEasuInterface");

			interface->colorTexLoc = GPU_shader_get_uniform(shader, "colortex");
			interface->viewportLoc = GPU_shader_get_uniform(shader, "fsrviewport");

			GPU_shader_set_interface(shader, interface);
		}
	}

	// FSR 1 RCAS sharpening shader (second pass of the dynamic resolution present).
	{
		GPUShader *shader = GPU_shader_get_builtin_shader(GPU_SHADER_FSR_RCAS);
		if (shader && !GPU_shader_get_interface(shader)) {
			OverrideShaderFsrRcasInterface *interface = (OverrideShaderFsrRcasInterface *)MEM_mallocN(sizeof(OverrideShaderFsrRcasInterface), "OverrideShaderFsrRcasInterface");

			interface->colorTexLoc = GPU_shader_get_uniform(shader, "colortex");
			interface->viewportLoc = GPU_shader_get_uniform(shader, "fsrviewport");
			interface->sharpLoc = GPU_shader_get_uniform(shader, "fsrsharp");

			GPU_shader_set_interface(shader, interface);
		}
	}

	// Stipple stereo shader.
	{
		GPUShader *shader = GPU_shader_get_builtin_shader(GPU_SHADER_STEREO_STIPPLE);
		if (shader && !GPU_shader_get_interface(shader)) {
			OverrideShaderStereoStippleInterface *interface = (OverrideShaderStereoStippleInterface *)MEM_mallocN(sizeof(OverrideShaderStereoStippleInterface), "OverrideShaderStereoStippleInterface");

			interface->leftEyeTexLoc = GPU_shader_get_uniform(shader, "lefteyetex");
			interface->rightEyeTexLoc = GPU_shader_get_uniform(shader, "righteyetex");
			interface->stippleIdLoc = GPU_shader_get_uniform(shader, "stippleid");

			GPU_shader_set_interface(shader, interface);
		}
	}

	// Anaglyph stereo shader.
	{
		GPUShader *shader = GPU_shader_get_builtin_shader(GPU_SHADER_STEREO_ANAGLYPH);
		if (shader && !GPU_shader_get_interface(shader)) {
			OverrideShaderStereoAnaglyph *interface = (OverrideShaderStereoAnaglyph *)MEM_mallocN(sizeof(OverrideShaderStereoAnaglyph), "OverrideShaderStereoAnaglyph");

			interface->leftEyeTexLoc = GPU_shader_get_uniform(shader, "lefteyetex");
			interface->rightEyeTexLoc = GPU_shader_get_uniform(shader, "righteyetex");

			GPU_shader_set_interface(shader, interface);
		}
	}

	// Shadow (black/VSM) override shaders.
	{
		GPUBuiltinShader shadowShaderTypes[] = {
			GPU_SHADER_BLACK, GPU_SHADER_BLACK_INSTANCING,
			GPU_SHADER_VSM_STORE, GPU_SHADER_VSM_STORE_INSTANCING,
			GPU_SHADER_BLACK_SKINNING, GPU_SHADER_VSM_STORE_SKINNING
		};
		for (unsigned int i = 0; i < ARRAY_SIZE(shadowShaderTypes); ++i) {
			GPUShader *shader = GPU_shader_get_builtin_shader(shadowShaderTypes[i]);
			if (shader && !GPU_shader_get_interface(shader)) {
				OverrideShaderShadowInterface *interface =
				        (OverrideShaderShadowInterface *)MEM_mallocN(sizeof(OverrideShaderShadowInterface), "OverrideShaderShadowInterface");

				interface->viewMatLoc = GPU_shader_get_uniform(shader, "unfviewmat");
				interface->objectMatLoc = GPU_shader_get_uniform(shader, "unfobmat");
				interface->projectionMatLoc = GPU_shader_get_uniform(shader, "unfprojmat");
				interface->boneMatricesLoc = GPU_shader_get_uniform(shader, "boneMatrices");

				GPU_shader_set_interface(shader, interface);
			}
		}
	}
}

GPUShader *RAS_Rasterizer::GetOverrideGPUShader(OverrideShaderType type)
{
	GPUShader *shader = nullptr;
	switch (type) {
		case RAS_OVERRIDE_SHADER_NONE:
		{
			break;
		}
		case RAS_OVERRIDE_SHADER_BLACK:
		{
			shader = GPU_shader_get_builtin_shader(GPU_SHADER_BLACK);
			break;
		}
		case RAS_OVERRIDE_SHADER_BLACK_INSTANCING:
		{
			shader = GPU_shader_get_builtin_shader(GPU_SHADER_BLACK_INSTANCING);
			break;
		}
		case RAS_OVERRIDE_SHADER_SHADOW_VARIANCE:
		{
			shader = GPU_shader_get_builtin_shader(GPU_SHADER_VSM_STORE);
			break;
		}
		case RAS_OVERRIDE_SHADER_SHADOW_VARIANCE_INSTANCING:
		{
			shader = GPU_shader_get_builtin_shader(GPU_SHADER_VSM_STORE_INSTANCING);
			break;
		}
		case RAS_OVERRIDE_SHADER_BLACK_SKINNING:
		{
			shader = GPU_shader_get_builtin_shader(GPU_SHADER_BLACK_SKINNING);
			break;
		}
		case RAS_OVERRIDE_SHADER_SHADOW_VARIANCE_SKINNING:
		{
			shader = GPU_shader_get_builtin_shader(GPU_SHADER_VSM_STORE_SKINNING);
			break;
		}
	}

	return shader;
}

void RAS_Rasterizer::SetOverrideShader(RAS_Rasterizer::OverrideShaderType type)
{
	if (type == m_overrideShader) {
		return;
	}

	GPUShader *shader = GetOverrideGPUShader(type);
	if (shader) {
		GPU_shader_bind(shader);
	}
	else {
		GPU_shader_unbind();
	}
	m_overrideShader = type;
}

RAS_Rasterizer::OverrideShaderType RAS_Rasterizer::GetOverrideShader()
{
	return m_overrideShader;
}

void RAS_Rasterizer::ActivateOverrideShaderInstancing(RAS_InstancingBuffer *buffer)
{
	GPUShader *shader = GetOverrideGPUShader(m_overrideShader);
	if (shader) {
		GPU_shader_bind_instancing_attrib(shader, (void *)buffer->GetMatrixOffset(), (void *)buffer->GetPositionOffset());
	}
}

/**
 * Render Tools
 */

/* ProcessLighting performs lighting on objects. the layer is a bitfield that
 * contains layer information. There are 20 'official' layers in blender. A
 * light is applied on an object only when they are in the same layer. OpenGL
 * has a maximum of 8 lights (simultaneous), so 20 * 8 lights are possible in
 * a scene. */

void RAS_Rasterizer::ProcessLighting(bool uselights, const mt::mat3x4& viewmat)
{
	RANGE_RENDER_SAMPLE("draw.light_selection");
	bool enable = false;
	int layer = -1;

	/* find the layer */
	if (uselights) {
		if (m_clientobject) {
			layer = KX_GameObject::GetClientObject((KX_ClientObjectInfo *)m_clientobject)->GetLayer();
		}
	}

	/* avoid state switching */
	if (m_lastlightlayer == layer && m_lastauxinfo == m_auxilaryClientInfo) {
		return;
	}

	m_lastlightlayer = layer;
	m_lastauxinfo = m_auxilaryClientInfo;

	/* enable/disable lights as needed */
	if (layer >= 0) {
		//enable = ApplyLights(layer, viewmat);
		// taken from blender source, incompatibility between Blender Object / GameObject
		KX_Scene *kxscene = (KX_Scene *)m_auxilaryClientInfo;
		float glviewmat[16];
		unsigned int count;
		std::vector<RAS_OpenGLLight *>::iterator lit = m_lights.begin();

		for (count = 0; count < m_numgllights; count++) {
			m_impl->DisableLight(count);
		}
		for (unsigned int i = 0; i < GPU_SHADOW_LAMPS_COUNT; i++) {
			m_shadowLamps[i] = nullptr;
		}
		for (unsigned int i = 0; i < GPU_MATERIAL_NUM_SCENE_LIGHTS; i++) {
			m_sceneLights[i] = GPUSceneLight();
		}

		viewmat.PackFromAffineTransform(glviewmat);

		PushMatrix();
		/* Calls PopMatrix on scope exit, so a future early return/continue added inside the loop
		 * below (e.g. an error check alongside light->ApplyFixedFunctionLighting) can't leave the
		 * matrix stack unbalanced. */
		RAS_PopMatrixGuard popMatrixGuard(this);
		LoadMatrix(glviewmat);
		for (lit = m_lights.begin(), count = 0; !(lit == m_lights.end()) && count < m_numgllights; ++lit) {
			RAS_OpenGLLight *light = (*lit);
			/* m_numgllights <= GPU_MATERIAL_NUM_SCENE_LIGHTS (GetNumLights() caps it at 8). */
			if (light->ApplyFixedFunctionLighting(kxscene, layer, count, glviewmat, &m_sceneLights[count])) {
				/* Record the GPULamp behind gl_LightSource[count] too, same slot, so
				 * BL_BlenderShader::UpdateLights() can bind its shadow map for the fixed-function
				 * light loop Principled/PBR materials read (see GetShadowLamps()). Slots beyond
				 * GPU_SHADOW_LAMPS_COUNT aren't read by that loop, so skip recording those. */
				if (count < GPU_SHADOW_LAMPS_COUNT) {
					m_shadowLamps[count] = light->GetGPULamp();
				}
				count++;
			}
		}

		enable = count > 0;
	}

	if (enable) {
		EnableLights();
	}
	else {
		DisableLights();
	}
}

void RAS_Rasterizer::EnableLights()
{
	if (m_lastlighting == true) {
		return;
	}

	Enable(RAS_Rasterizer::RAS_LIGHTING);
	Enable(RAS_Rasterizer::RAS_COLOR_MATERIAL);

	m_impl->EnableLights();

	m_lastlighting = true;
}

void RAS_Rasterizer::DisableLights()
{
	if (m_lastlighting == false) {
		return;
	}

	Disable(RAS_Rasterizer::RAS_LIGHTING);
	Disable(RAS_Rasterizer::RAS_COLOR_MATERIAL);

	m_lastlighting = false;
}

RAS_ILightObject *RAS_Rasterizer::CreateLight()
{
	return new RAS_OpenGLLight(this);
}

void RAS_Rasterizer::AddLight(RAS_ILightObject *lightobject)
{
	RAS_OpenGLLight *gllight = static_cast<RAS_OpenGLLight *>(lightobject);
	BLI_assert(gllight);
	m_lights.push_back(gllight);
}

void RAS_Rasterizer::RemoveLight(RAS_ILightObject *lightobject)
{
	RAS_OpenGLLight *gllight = static_cast<RAS_OpenGLLight *>(lightobject);
	BLI_assert(gllight);

	CM_ListRemoveIfFound(m_lights, gllight);
}

bool RAS_Rasterizer::RayHit(struct KX_ClientObjectInfo *client, KX_RayCast *result, RayCastTranform *raytransform)
{
	if (result->m_hitMesh) {
		const RAS_Mesh::PolygonInfo poly = result->m_hitMesh->GetPolygon(result->m_hitPolygon);
		if (!(poly.flags & RAS_Mesh::PolygonInfo::VISIBLE)) {
			return false;
		}

		const mt::mat4& origmat = raytransform->origmat;
		float *mat = raytransform->mat;
		const mt::vec3& scale = raytransform->scale;
		const mt::vec3& point = result->m_hitPoint;
		mt::vec3 resultnormal(result->m_hitNormal);
		mt::vec3 left = origmat.GetColumn(0).xyz();
		mt::vec3 dir = -(mt::cross(left, resultnormal)).SafeNormalized(mt::axisX3);
		left = (mt::cross(dir, resultnormal)).SafeNormalized(mt::axisX3);
		// for the up vector, we take the 'resultnormal' returned by the physics

		// we found the "ground", but the cast matrix doesn't take
		// scaling in consideration, so we must apply the object scale
		left *= scale[0];
		dir *= scale[1];
		resultnormal *= scale[2];

		float tmpmat[16] = {
			left[0], left[1], left[2], 0.0f,
			dir[0], dir[1], dir[2], 0.0f,
			resultnormal[0], resultnormal[1], resultnormal[2], 0.0f,
			point[0], point[1], point[2], 1.0f,
		};
		memcpy(mat, tmpmat, sizeof(float) * 16);

		return true;
	}
	else {
		return false;
	}
}

bool RAS_Rasterizer::NeedRayCast(KX_ClientObjectInfo *UNUSED(info), void *UNUSED(data))
{
	return true;
}

void RAS_Rasterizer::GetTransform(const mt::mat4& origmat, int objectdrawmode, float mat[16])
{
	if (objectdrawmode == RAS_IMaterial::RAS_NORMAL) {
		// 'normal' object
		origmat.Pack(mat);
	}
	else if (ELEM(objectdrawmode, RAS_IMaterial::RAS_HALO, RAS_IMaterial::RAS_BILLBOARD)) {
		// rotate the billboard/halo
		//page 360/361 3D Game Engine Design, David Eberly for a discussion
		// on screen aligned and axis aligned billboards
		// assumed is that the preprocessor transformed all billboard polygons
		// so that their normal points into the positive x direction (1.0f, 0.0f, 0.0f)
		// when new parenting for objects is done, this rotation
		// will be moved into the object

		mt::vec3 left;
		if (m_camortho) {
			left = m_viewmatrix.GetColumn(2).xyz().SafeNormalized(mt::axisX3);
		}
		else {
			const mt::vec3 objpos(&origmat[12]);
			const mt::vec3& campos = GetCameraPosition();
			left = (campos - objpos).SafeNormalized(mt::axisX3);
		}

		mt::vec3 up = mt::vec3(&origmat[8]).SafeNormalized(mt::axisX3);

		// get scaling of halo object
		const mt::vec3& scale = mt::vec3(len_v3(&origmat[0]), len_v3(&origmat[4]), len_v3(&origmat[8]));

		if (objectdrawmode & RAS_IMaterial::RAS_HALO) {
			up = (up - mt::dot(up, left) * left).SafeNormalized(mt::axisX3);
		}
		else {
			left = (left - mt::dot(up, left) * up).SafeNormalized(mt::axisX3);
		}

		mt::vec3 dir = (mt::cross(up, left)).Normalized();

		// we have calculated the row vectors, now we keep
		// local scaling into account:

		left *= scale[0];
		dir *= scale[1];
		up *= scale[2];

		const float tmpmat[16] = {
			left[0], left[1], left[2], 0.0f,
			dir[0], dir[1], dir[2], 0.0f,
			up[0], up[1], up[2], 0.0f,
			origmat[12], origmat[13], origmat[14], 1.0f,
		};
		memcpy(mat, tmpmat, sizeof(float) * 16);
	}
	else {
		// shadow must be cast to the ground, physics system needed here!
		const mt::vec3 frompoint(&origmat[12]);
		KX_GameObject *gameobj = KX_GameObject::GetClientObject((KX_ClientObjectInfo *)m_clientobject);
		mt::vec3 direction = -mt::axisZ3;

		direction.Normalize();
		direction *= 100000.0f;

		const mt::vec3 topoint = frompoint + direction;

		KX_Scene *kxscene = (KX_Scene *)m_auxilaryClientInfo;
		PHY_IPhysicsEnvironment *physics_environment = kxscene->GetPhysicsEnvironment();
		PHY_IPhysicsController *physics_controller = gameobj->GetPhysicsController();

		KX_GameObject *parent = gameobj->GetParent();
		if (!physics_controller && parent) {
			physics_controller = parent->GetPhysicsController();
		}

		RayCastTranform raytransform;
		raytransform.origmat = origmat;
		// On success mat is written in the ray test.
		raytransform.mat = mat;
		raytransform.scale = gameobj->NodeGetWorldScaling();

		KX_RayCast::Callback<RAS_Rasterizer, RayCastTranform> callback(this, physics_controller, &raytransform);
		if (!KX_RayCast::RayTest(physics_environment, frompoint, topoint, callback)) {
			// couldn't find something to cast the shadow on...
			origmat.Pack(mat);
		}
	}
}

void RAS_Rasterizer::FlushDebug(RAS_ICanvas *canvas, RAS_DebugDraw *debugDraw)
{
	m_debugDrawImpl->Flush(this, canvas, debugDraw);
}

void RAS_Rasterizer::DisableForText()
{
	SetAlphaBlend(GPU_BLEND_ALPHA);
	SetLines(false); /* needed for texture fonts otherwise they render as wireframe */

	SetCullFace(true);

	DisableLights();

	m_impl->DisableForText();
}

void RAS_Rasterizer::RenderText3D(int fontid, const std::string& text, int size, int dpi,
                                  const float color[4], const float mat[16], float aspect, bool useShadow, const float shadowOffset[2], const float shadow_color[4])
{
	m_impl->RenderText3D(fontid, text, size, dpi, color, mat, aspect, useShadow, shadowOffset, shadow_color);
}

void RAS_Rasterizer::PushMatrix()
{
	m_impl->PushMatrix();
}

void RAS_Rasterizer::PopMatrix()
{
	m_impl->PopMatrix();
}

void RAS_Rasterizer::SetMatrixMode(RAS_Rasterizer::MatrixMode mode)
{
	m_impl->SetMatrixMode(mode);
}

void RAS_Rasterizer::MultMatrix(const float mat[16])
{
	m_impl->MultMatrix(mat);
}

void RAS_Rasterizer::LoadMatrix(const float mat[16])
{
	m_impl->LoadMatrix(mat);
}

RAS_Rasterizer::OverrideShaderType RAS_Rasterizer::BeginOverrideShaderSkinning(const float *boneMatrices, int boneCount)
{
	OverrideShaderType skinType;
	if (m_overrideShader == RAS_OVERRIDE_SHADER_BLACK) {
		skinType = RAS_OVERRIDE_SHADER_BLACK_SKINNING;
	}
	else if (m_overrideShader == RAS_OVERRIDE_SHADER_SHADOW_VARIANCE) {
		skinType = RAS_OVERRIDE_SHADER_SHADOW_VARIANCE_SKINNING;
	}
	else {
		return RAS_OVERRIDE_SHADER_NONE;
	}

	GPUShader *shader = GetOverrideGPUShader(skinType);
	OverrideShaderShadowInterface *interface = shader ? (OverrideShaderShadowInterface *)GPU_shader_get_interface(shader) : nullptr;
	if (!interface || interface->boneMatricesLoc == -1) {
		return RAS_OVERRIDE_SHADER_NONE;
	}

	const OverrideShaderType previous = m_overrideShader;
	SetOverrideShader(skinType);
	GPU_shader_uniform_vector(shader, interface->boneMatricesLoc, 16, std::min(boneCount, GPU_max_skinning_bones()), boneMatrices);
	return previous;
}

void RAS_Rasterizer::UpdateOverrideShaderObjectMatrix(const float obmat[16])
{
	if (!ELEM(m_overrideShader, RAS_OVERRIDE_SHADER_BLACK, RAS_OVERRIDE_SHADER_BLACK_INSTANCING,
	          RAS_OVERRIDE_SHADER_SHADOW_VARIANCE, RAS_OVERRIDE_SHADER_SHADOW_VARIANCE_INSTANCING,
	          RAS_OVERRIDE_SHADER_BLACK_SKINNING, RAS_OVERRIDE_SHADER_SHADOW_VARIANCE_SKINNING)) {
		return;
	}

	GPUShader *shader = GetOverrideGPUShader(m_overrideShader);
	if (!shader) {
		return;
	}

	OverrideShaderShadowInterface *interface = (OverrideShaderShadowInterface *)GPU_shader_get_interface(shader);
	if (!interface) {
		return;
	}

	if (interface->viewMatLoc != -1) {
		GPU_shader_uniform_vector(shader, interface->viewMatLoc, 16, 1, (const float *)m_viewmatrix.Data());
	}
	if (interface->objectMatLoc != -1) {
		GPU_shader_uniform_vector(shader, interface->objectMatLoc, 16, 1, obmat);
	}
	if (interface->projectionMatLoc != -1) {
		GPU_shader_uniform_vector(shader, interface->projectionMatLoc, 16, 1, (const float *)m_projmatrix.Data());
	}
}

void RAS_Rasterizer::LoadIdentity()
{
	m_impl->LoadIdentity();
}

void RAS_Rasterizer::UpdateGlobalDepthTexture(RAS_OffScreen *offScreen, RAS_ICanvas *canvas)
{
	/* Always blit to a dedicated off screen instead of sampling offScreen's depth
	 * texture directly: offScreen stays bound for the rest of the frame (cutout
	 * Z-prepass, then the alpha pass that reads this texture for soft particles),
	 * so its depth texture keeps being depth-tested against -- and written to by
	 * the cutout Z-prepass -- while still attached as the active depth buffer.
	 * Sampling a texture that is simultaneously bound as the current depth
	 * attachment is undefined per the GL spec, and manifested as blocky
	 * corruption in smoke/spark VFX close to intersecting geometry. The blit
	 * (already required for multisample off screens) sidesteps that hazard for
	 * every case by giving the shader a separate, already-resolved snapshot. */
	RAS_OffScreen *dstOffScreen = canvas->GetOffScreen(RAS_OffScreen::RAS_OFFSCREEN_BLIT_DEPTH);
	offScreen->Blit(dstOffScreen, true);
	// Restore original off screen as the active render target.
	offScreen->Bind();

	GPUTexture* gputex = dstOffScreen->GetDepthTexture();
	GPU_texture_set_global_depth(gputex);

	// GPU particle screen-space collision (Fase O): cache this frame's view*projection
	// alongside the depth texture, so next frame's particle simulation (which runs before
	// render) can reproject world-space particle positions into this texture's screen space.
	const mt::mat4 viewProj = m_projmatrix * m_viewmatrix;
	GPU_texture_set_global_depth_viewproj((const float *)viewProj.Data());
}

void RAS_Rasterizer::ResetGlobalDepthTexture()
{
	GPU_texture_set_global_depth(nullptr);
}

void RAS_Rasterizer::UpdateGlobalSceneColor(RAS_ICanvas *canvas)
{
	GPUTexture *tex = canvas->GetOffScreen(RAS_OffScreen::RAS_OFFSCREEN_BLIT_DEPTH)->GetColorTexture(0);
	if (tex) {
		// filter_mode / generate_mipmap act on the bound texture only.
		GPU_texture_bind(tex, 0);
		GPU_texture_filter_mode(tex, false, true, true);
		GPU_texture_generate_mipmap(tex);
		GPU_texture_unbind(tex);
	}
	GPU_texture_set_global_scene_color(tex);
}

void RAS_Rasterizer::ResetGlobalSceneColor()
{
	GPU_texture_set_global_scene_color(nullptr);
}

void RAS_Rasterizer::MotionBlur()
{
	m_impl->MotionBlur(m_motionblur, m_motionblurvalue);
}

void RAS_Rasterizer::SetClientObject(void *obj)
{
	m_clientobject = obj;
}

void RAS_Rasterizer::InvalidateLights()
{
	m_lastlightlayer = -1;
	m_lastauxinfo = nullptr;
}

void RAS_Rasterizer::SetAuxilaryClientInfo(void *inf)
{
	m_auxilaryClientInfo = inf;
}

void RAS_Rasterizer::PrintHardwareInfo(bool fullInfo)
{
	m_impl->PrintHardwareInfo(fullInfo);
}

const unsigned char *RAS_Rasterizer::GetGraphicsCardVendor()
{
  return m_impl->GetGraphicsCardVendor();
}

const unsigned char *RAS_Rasterizer::GetGraphicsCardRenderer()
{
  return m_impl->GetGraphicsCardRenderer();
}
