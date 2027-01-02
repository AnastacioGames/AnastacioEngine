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
 * The engine ties all game modules together.
 */

/** \file gameengine/Ketsji/KX_KetsjiEngine.cpp
 *  \ingroup ketsji
 */

#ifdef _MSC_VER
#  pragma warning (disable:4786)
#endif

#include <iostream>
#include <sstream>
#include <cctype>
#include <thread>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cstdlib>

extern "C" {
	#include "BLI_math_base.h"
}

#include "CM_WorkCounters.h"
#include "CM_Message.h"
#include "KX_AudioManager.h"

#include "BLI_task.h"

#include "KX_DebugMode.h"
#include "KX_ClientObjectInfo.h"
#include "RAS_DrawDebugger.h"
#include "KX_KetsjiEngine.h"

#include "BKE_motion_record.h"
#include "KX_EngineProfiler.h"
#include "KX_FrameXray.h"

#include "EXP_ListValue.h"
#include "EXP_IntValue.h"
#include "EXP_BoolValue.h"
#include "EXP_FloatValue.h"

#include "RAS_BucketManager.h"
#include "RAS_ParticleBuffer.h" // Per-object GPU particle emitters, see KX_GameObject::GetParticleBuffer.
#include "RAS_Rasterizer.h"
#include "RAS_ICanvas.h"
#include "RAS_OffScreen.h"
#include "GPU_texture.h"
#include "RAS_ILightObject.h"
#include "SCA_IInputDevice.h"
#include "KX_Camera.h"
#include "KX_GameObject.h"
#include "PHY_IGraphicController.h"
#include "KX_LightObject.h"
#include "KX_Globals.h"
#include "KX_PythonJoystick.h"
#include "KX_PyConstraintBinding.h"
#include "PHY_IPhysicsEnvironment.h"
#include "PHY_IVehicle.h"

#include "KX_NetworkMessageScene.h"

#include "DEV_Joystick.h" // for DEV_Joystick::HandleEvents
#include "KX_PythonInit.h" // for updatePythonJoysticks and getPythonJoystick

#include "KX_WorldInfo.h"

#include "BL_Converter.h"
#include "BL_SceneConverter.h"

#include "RAS_FramingManager.h"
#include "DNA_world_types.h"
#include "DNA_scene_types.h"

#include "KX_NavMeshObject.h"
#include "KX_ParticleDebugUI.h"
#include "KX_Scene.h"
#include "KX_2DFilterManager.h"
#include "RAS_2DFilter.h"

#include "KX_Imgui.h"
#include "KX_ShadowRenderer.h"
#include "KX_SimulationPipeline.h"
#include "KX_NetworkManager.h"
#ifndef __EMSCRIPTEN__
#include "NET_AnastacioPlugin.h"
#endif
#include "KX_SceneScheduler.h"
#include "KX_SceneTransition.h"
#include "KX_DebugRenderer.h"
#include "KX_WeakGpu.h"
#include "CM_Trace.h"
#include "GPU_shader.h" // GPU_profile_image_hook
#include "GPU_glew.h"

#define DEFAULT_LOGIC_TIC_RATE 60.0

static constexpr unsigned int STATIC_SHADOW_SETTLE_FRAMES = 10;

KX_ExitInfo::KX_ExitInfo()
	:m_code(NO_REQUEST)
{
}

static double g_profileFrameEnd = 0.0;

const std::string KX_KetsjiEngine::m_profileLabels[tc_numCategories] = {
	"Physics", // tc_physics
	"Logic", // tc_logic
	"Animations", // tc_animations
	"Skinning", // tc_animations_deform
	"CameraCulling", // tc_network
	"UpdateParents", // tc_scenegraph
	"MainRender", // tc_rasterizer
	"Shadows", // tc_shadows
	"ShadowCulling", // tc_shadowculling
	"CollisionDepth", // tc_collisiondepth
	"TextureRenderers", // tc_texturerenderers
	"ParticleUpdate", // tc_particles
	"Components", // tc_components
	"Actuators", // tc_actuators
	"Input", // tc_input
	"UpdateParents (Logic)", // tc_scenegraph_logic
	"UpdateParents (Actuators)", // tc_scenegraph_actuators
	"UpdateParents (Physics)", // tc_scenegraph_physics
	"LightUpdate", // tc_lightupdate
	"Filters2D", // tc_filters2d
	"ActivityCulling", // tc_services
	"Overhead", // tc_overhead
	"GPU Latency", // tc_latency
	"Sleeping" // tc_outside
};

const std::string KX_KetsjiEngine::m_renderQueriesLabels[QUERY_MAX] = {
	"Samples:", // QUERY_SAMPLES
	"Primitives:", // QUERY_PRIMITIVES
	"Time:" // QUERY_TIME
};

/// Game Trace "work": update work and GPU calls of the last frame (CM_WorkCounters.h), only the counters above 0.
static void trace_work()
{
	static const char *names[CM_WORK_COUNTER_MAX] = {"nodes", "syncs", "bounds", "matrices", "notifies", "lightUniforms",
	                                                  "passUniforms", "instancing", "substeps"};
	char buf[64];
	std::string parts;
	snprintf(buf, sizeof(buf), "\"draws\":%d,\"matBinds\":%d,\"lightBinds\":%d", RAS_Rasterizer::GetLastDrawCalls(),
	         RAS_Rasterizer::GetLastMaterialChanges(), RAS_Rasterizer::GetLastLightBinds());
	parts = buf;
	for (int i = 0; i < CM_WORK_COUNTER_MAX; ++i) {
		const int value = CM_WorkCountLast((CM_WorkCounter)i);
		if (value) {
			snprintf(buf, sizeof(buf), ",\"%s\":%d", names[i], value);
			parts += buf;
		}
	}
	CM_TraceEvent("work", parts);
}

static void trace_image_upload(const char *name, int w, int h, bool mipmap, double ms);
static void trace_frame(const double *categoryMs, const std::string *labels, int numCategories);

/**
 * Constructor of the Ketsji Engine
 */
KX_KetsjiEngine::KX_KetsjiEngine()
    :m_tottime(0.016f),
    m_rendertimeaverage(0.016f),
    m_animationtimeaverage(0.016f),
    m_CustomMouseCursor(nullptr),
	m_canvas(nullptr),
	m_rasterizer(nullptr),
	m_converter(nullptr),
	m_imgui(nullptr),
	m_debugMode(nullptr),
	m_networkMessageManager(nullptr),
	m_audioManager(nullptr),
#ifdef WITH_PYTHON
	m_pyprofiledict(PyDict_New()),
#endif
	m_inputDevice(nullptr),
	m_pythonMouse(nullptr),
	m_particleDebugUIVisible(true),
	m_particleDebugUIWasActive(false),
	m_scenes(new EXP_ListValue<KX_Scene>()),
	m_bInitialized(false),
	m_staticSplitSettleFrames(0),
	m_shadowRenderer(new KX_ShadowRenderer(this)),
	m_renderPipeline(new KX_RenderPipeline(this)),
	m_simulationPipeline(new KX_SimulationPipeline(this)),
	m_networkManager(nullptr),
	m_sceneScheduler(new KX_SceneScheduler(this)),
	m_sceneTransition(new KX_SceneTransition(this)),
	m_debugRenderer(new KX_DebugRenderer(this)),
	m_weakGpu(KX_WeakGpu::EnvFactor() > 0.0f ? new KX_WeakGpu(KX_WeakGpu::EnvFactor()) : nullptr),
	m_flags(AUTO_ADD_DEBUG_PROPERTIES),
	m_frameTime(0.0f),
	m_logicTime(0.0f),
	m_physicsTime(0.0f),
	/* Actions start on m_frameTime and run on m_animationsTime: left uninitialized, a new engine took the old one's
	 * value when the allocator gave it the same memory, and the menu animations jumped to their end (bug of P). */
	m_animationsTime(0.0f),
	m_clockTime(0.0f),
	m_timescale(1.0f),
	m_animationsIgnoreTimeScale(false),
	m_previousRealTime(0.0f),
	m_logictimestart(0.0f),
	m_logicframetime(0.0f),
	m_overframetime(0.0f),
	m_rendertime(0.0f),
	m_lastrendertime(0.0f),
	m_rendertimestart(0.0f),
	m_overrendertime(0.0f),
	m_animationtime(0.0f),
	m_lastanimationtime(0.0f),
	m_animationtimestart(0.0f),
	m_overanimationtime(0.0f),
	m_deltatime(0.0f),
	m_framestep(0.0f),
	m_sleeptime(0.0f),
	m_timeUnderRate(0.0),
	m_maxLogicFrame(5),
	m_useFixedTimestep(false),
	m_simAccumulator(0.0),
	m_accumulatorPreviousRealTime(0.0),
	m_maxPhysicsFrame(true),
	m_shadowCullingEnabled(true),
	m_ticrate(DEFAULT_LOGIC_TIC_RATE),
	m_deltaTime(0.016f),
	m_anim_framerate(25.0),
	m_needsRender(true),
	m_needsAnimation(true),
	m_needsParents(true),
	m_doRender(true),
	m_serverMode(false),
	m_exitKey(SCA_IInputDevice::ENDKEY),
	m_dynamicResolutionQuery(RAS_Query::TIME),
	m_dynamicResolutionEnabled(false),
	m_dynamicResolutionQueryActive(false),
	m_dynamicResolutionQueryPending(false),
	m_dynamicResolutionTargetFPS(60),
	m_dynamicResolutionMinScale(0.5f),
	m_dynamicResolutionMaxScale(1.0f),
	m_dynamicResolutionStep(0.05f),
	m_dynamicResolutionSmoothedGpuMs(0.0f),
	m_dynamicResolutionCooldown(0),
	m_average_framerate(0.0),
	m_showBoundingBox(KX_DebugOption::DISABLE),
	m_showArmature(KX_DebugOption::DISABLE),
	m_showCameraFrustum(KX_DebugOption::DISABLE),
	m_showShadowFrustum(KX_DebugOption::DISABLE),
	m_showVehicleDebug(KX_DebugOption::DISABLE),
	m_globalsettings({0}),
	m_taskscheduler(BLI_task_scheduler_create(TASK_SCHEDULER_AUTO_THREADS)),
	m_logger(KX_TimeCategoryLogger(m_clock, 25))
{
	for (unsigned short i = tc_first; i < tc_numCategories; i++) {
		m_logger.AddCategory((KX_TimeCategory)i);
	}

	m_renderQueries.emplace_back(RAS_Query::SAMPLES);
	m_renderQueries.emplace_back(RAS_Query::PRIMITIVES);
	m_renderQueries.emplace_back(RAS_Query::TIME);

	if (CM_TraceOn(CM_TRACE_LOAD) || CM_TraceOn(CM_TRACE_USAGE)) {
		GPU_profile_image_hook = trace_image_upload;
	}
}

/**
 *	Destructor of the Ketsji Engine, release all memory
 */
KX_KetsjiEngine::~KX_KetsjiEngine()
{
	delete m_networkManager;
	m_networkManager = nullptr;
#ifndef __EMSCRIPTEN__
    net::anastacioSteamService().unload();
#endif

#ifdef WITH_PYTHON
	Py_CLEAR(m_pyprofiledict);
#endif

	if (m_taskscheduler) {
		BLI_task_scheduler_free(m_taskscheduler);
	}

	FreeCustomMouseCursor(m_CustomMouseCursor);
	m_CustomMouseCursor = nullptr;

	m_scenes->Release();
}

void KX_KetsjiEngine::SetInputDevice(SCA_IInputDevice *inputDevice)
{
	BLI_assert(inputDevice);
	m_inputDevice = inputDevice;
}

void KX_KetsjiEngine::SetPythonMouse(KX_PythonMouse *pythonMouse)
{
	BLI_assert(pythonMouse);
	m_pythonMouse = pythonMouse;
}

void KX_KetsjiEngine::SetCanvas(RAS_ICanvas *canvas)
{
	BLI_assert(canvas);
	m_canvas = canvas;
}

void KX_KetsjiEngine::SetRasterizer(RAS_Rasterizer *rasterizer)
{
	BLI_assert(rasterizer);
	m_rasterizer = rasterizer;
}

void KX_KetsjiEngine::SetImgui(KX_Imgui *imgui)
{
	BLI_assert(imgui);
	m_imgui = imgui;
}

void KX_KetsjiEngine::SetDebugMode(KX_DebugMode *debugmode)
{
	BLI_assert(debugmode);
	m_debugMode = debugmode;
}

void KX_KetsjiEngine::SetNetworkMessageManager(KX_NetworkMessageManager *manager)
{
	BLI_assert(manager);
	m_networkMessageManager = manager;
}

/// World Sound: commands sent as messages with subject "audio" and no receiver
/// (Message actuator or sendMessage), read right after the message lists swap.
static void process_audio_messages(KX_NetworkMessageManager *messages, KX_AudioManager *audio)
{
	if (!messages || !audio) {
		return;
	}
	for (const KX_NetworkMessageManager::Message& message : messages->GetMessages("", "audio")) {
		audio->ExecuteCommand(message.body);
	}
}

void KX_KetsjiEngine::SetAudioManager(KX_AudioManager *manager)
{
	m_audioManager = manager;
}

void KX_KetsjiEngine::FreeCustomMouseCursor(CustomMouseCursor *cursor)
{
	if (!cursor) {
		return;
	}

	// cursor->m_tex is NOT owned here: GPU_texture_from_blender() caches it on
	// the source Image (ima->gputexture[]) and hands back that same pointer on
	// every call for the same image, without any refcount bump for the loan.
	// Freeing it from here would decrement a count the cursor never
	// incremented and leave the Image's cache holding a dangling pointer,
	// crashing the next time that image's texture is looked up anywhere
	// (confirmed: reproduces EXCEPTION_ACCESS_VIOLATION when the same cursor
	// image is set twice). Only the small CustomMouseCursor struct is ours.
	delete cursor;
}

void KX_KetsjiEngine::SetCustomMouseCursor(CustomMouseCursor *customCursor)
{
	if (m_CustomMouseCursor && customCursor) {
		customCursor->m_visible = m_CustomMouseCursor->m_visible; // pass visible state.
	}

	FreeCustomMouseCursor(m_CustomMouseCursor);
	m_CustomMouseCursor = customCursor;
}

#ifdef WITH_PYTHON
PyObject *KX_KetsjiEngine::GetPyProfileDict()
{
	// Built on demand: only getProfileInfo() reads it.
	// Share of the averaged frame, not of the last frame alone: the times are averages too.
	const double total = std::max(m_logger.GetAverage(), 1e-9);
	for (unsigned short i = tc_first; i < tc_numCategories; ++i) {
		double time = m_logger.GetAverage((KX_TimeCategory)i);
		PyObject *val = PyTuple_New(2);
		PyTuple_SetItem(val, 0, PyFloat_FromDouble(time * 1000.0));
		PyTuple_SetItem(val, 1, PyFloat_FromDouble(time / total * 100.0));

		PyDict_SetItemString(m_pyprofiledict, m_profileLabels[i].c_str(), val);
		Py_DECREF(val);
	}
	Py_INCREF(m_pyprofiledict);
	return m_pyprofiledict;
}
#endif

void KX_KetsjiEngine::SetConverter(BL_Converter *converter)
{
	BLI_assert(converter);
	m_converter = converter;
}

bool KX_AnimLogEnabled()
{
	static const bool enabled = getenv("RANGE_ANIM_LOG") && getenv("RANGE_ANIM_LOG")[0];
	return enabled;
}

void KX_AnimLog(const char *fmt, ...)
{
	if (!KX_AnimLogEnabled()) {
		return;
	}
	static FILE *file = fopen(getenv("RANGE_ANIM_LOG"), "a");
	if (!file) {
		return;
	}
	using namespace std::chrono;
	static const steady_clock::time_point origin = steady_clock::now();
	fprintf(file, "%10.3f ", duration<double>(steady_clock::now() - origin).count());
	va_list args;
	va_start(args, fmt);
	vfprintf(file, fmt, args);
	va_end(args);
	fputs("\n", file);
	fflush(file);
}

void KX_KetsjiEngine::StartEngine()
{
	// Reset the clock to start at 0.0.
	m_clock.Reset();
	m_staticSplitSettleFrames = 0;
	m_simAccumulator = 0.0;
	m_accumulatorPreviousRealTime = m_clock.GetTimeSecond();

	/* Pure-math self-test for CSM frustum fitting, no OpenGL/scene dependency
	 * (see Plano 3, "testes matematicos do CSM sem depender de OpenGL"). Cheap
	 * and side-effect-free, so it runs once per game start rather than only in
	 * debug builds. */
	KX_ShadowRenderer::SelfTestCascadeShadowMath();

	m_bInitialized = true;

	FrameTiming();

	m_renderrate = 1.0 / m_ticrate;
	m_animationrate = 1.0 / m_ticrate;
	KX_AnimLog("===== START engine=%p tic=%.1f anim_fps=%.1f fixed=%d timescale=%.3f frameT=%.3f animT=%.3f", (void *)this,
	           m_ticrate, GetAnimFrameRate(), (int)m_useFixedTimestep, m_timescale, m_frameTime, m_animationsTime);

	// Initialize Debug Mode (ImGui)
	if (m_flags & (SHOW_DEBUG_MODE)) {
		/* Set the activeCamera by default (DebugM -> Scene -> Cameras) */
		for (int i = 0; i < KX_GetActiveScene()->GetCameraList()->GetCount(); i++) {
			if (KX_GetActiveScene()->GetCameraList()->GetValue(i) == KX_GetActiveScene()->GetActiveCamera()) {
				m_debugMode->imgui_cameraSelected = i;
				break;
			}
		}
		m_debugMode->LoadDebugMode_Values();
	}

	// for each scene, update start init from speakers
	for (KX_Scene *scene : m_scenes) {
		scene->StartInitSpeakers();
	}
}

static std::string DrawDebuggerObjectName(void *clientObject)
{
	KX_ClientObjectInfo *info = static_cast<KX_ClientObjectInfo *>(clientObject);
	return (info && info->m_gameobject) ? info->m_gameobject->GetName() : std::string();
}

/* Web: no in-frame wait, so rAF arrives 1-2 ms early/late; a frame at 0.96 step would give 0 steps. */
static double step_tolerance(double framestep)
{
#ifdef __EMSCRIPTEN__
	return (framestep > 0.006) ? 0.002 : 0.0;
#else
	(void)framestep;
	return 0.0;
#endif
}

void KX_KetsjiEngine::BeginFrame()
{
	RAS_DrawDebugger::SetNameResolver(DrawDebuggerObjectName);
	CM_WorkCountersSwap();
	CM_WorkAuditFrame(GetClockTime());
	if (CM_TraceOn(CM_TRACE_WORK)) {
		trace_work();
	}

	if (m_flags & SHOW_RENDER_QUERIES) {
		m_logger.StartLog(tc_overhead);

		for (RAS_Query& query : m_renderQueries) {
			query.Begin();
		}
	}

	m_logger.StartLog(tc_rasterizer);

	m_rasterizer->BeginFrame(m_logicTime);
	RAS_DrawDebugger::BeginFrame();

	m_canvas->BeginDraw();
	UpdateDynamicResolution();
	if (m_weakGpu) {
		m_weakGpu->FrameStart();
	}
}

void KX_KetsjiEngine::EndFrame()
{
	if (m_needsRender) {
		m_logger.StartLog(tc_rasterizer);
		m_rasterizer->MotionBlur();
		/* Before the dynamic resolution timer ends, so it sees the slower GPU too. */
		if (m_weakGpu) {
			m_weakGpu->Burn(m_rasterizer);
		}
	}
	/* Dynamic resolution: end the GPU timer before the frame cap sleep. Ended after it, the
	 * timer counted the sleep as GPU time (~16 ms at 60 FPS), so the scale only ever went down. */
	if (m_dynamicResolutionQueryActive) {
		m_dynamicResolutionQuery.End();
		m_dynamicResolutionQueryActive = false;
		m_dynamicResolutionQueryPending = true;
	}

	/// main frame timings
	KX_EngineProfiler::Sections prof;
	UpdateSleepTime();
	RANGE_PROFILE_MARK(prof, "endframe.sleep");
	// Sync mode drains the GPU here so the imgui stage below holds only imgui.
	if (KX_EngineProfiler::SyncGpu() && m_needsRender) {
		glFinish();
		RANGE_PROFILE_MARK(prof, "endframe.gpu_sync");
	}

	if (m_needsRender) {// needed or profile bugs

		if (m_imgui && !m_stepFrame) {
			// Between logic steps there is no new ImGui frame: draw the last one again.
			if (m_flags & SHOW_RENDER_QUERIES) {
				for (RAS_Query& query : m_renderQueries) {
					query.End();
				}
			}
			m_imgui->RenderLast();
		}
		else if (m_imgui) {
			if (m_flags & SHOW_RENDER_QUERIES) {
				for (RAS_Query& query : m_renderQueries) {
					query.End();
				}
			}
			// Show profiling info
			if (m_flags & (SHOW_PROFILE | SHOW_FRAMERATE | SHOW_RENDER_QUERIES)) {
				m_debugMode->RenderDebugProperties();
			}
			if (KX_EngineProfiler::g_panel) {
				m_debugMode->RenderFrameTimes();
			}
			if (KX_FrameXray::g_enabled) {
				m_debugMode->RenderFrameXray();
			}
			if ((m_flags & SHOW_DEBUG_MODE)) {
				m_debugMode->RenderImguiDebugMode();
			}
			/* Watching shows the clean picture, it may be going into a movie. */
			if (BKE_motion_record_is_active() && !BKE_motion_record_is_watch()) {
				m_debugMode->RenderRecordOverlay();
			}
			// Fase L: automatic GPU particle debug overlay, one ImGui window per object with
			// gpu_particles.use_debug_ui checked -- see KX_ParticleDebugUI.
			if (m_particleDebugUIVisible) {
				for (KX_Scene *scene : m_scenes) {
					for (KX_GameObject *obj : scene->GetGpuParticleObjects()) {
						RAS_ParticleBuffer *buf = obj->GetParticleBuffer();
						if (buf && buf->GetDebugUI()) {
							if (KX_ParticleDebugUI::Draw(obj, buf)) {
								KX_ParticleDebugUI::ApplyToBlend(obj, buf);
							}
						}
					}
				}
			}
			m_imgui->Render();
		}
		RANGE_PROFILE_MARK(prof, "endframe.imgui");

		m_logger.StartLog(tc_rasterizer);
		m_rasterizer->EndFrame();
		RANGE_PROFILE_MARK(prof, "endframe.rasterizer");

		m_logger.StartLog(tc_overhead);
		m_canvas->FlushScreenshots(m_rasterizer);
		RANGE_PROFILE_MARK(prof, "endframe.screenshots");

		// swap backbuffer (drawing into this buffer) <-> front/visible buffer
		m_logger.StartLog(tc_latency);
		if (KX_EngineProfiler::SyncGpu()) {
			glFinish();
			RANGE_PROFILE_MARK(prof, "endframe.gpu_sync");
		}
		m_canvas->SwapBuffers();
		RANGE_PROFILE_MARK(prof, "endframe.swap");
		m_logger.StartLog(tc_rasterizer);

		m_canvas->EndDraw();
		RANGE_PROFILE_MARK(prof, "endframe.enddraw");
		m_logger.StartLog(tc_overhead);
	}
}

void KX_KetsjiEngine::UpdateDynamicResolution()
{
	if (!m_dynamicResolutionEnabled) {
		m_dynamicResolutionQueryPending = false;
		/* Temporal upscaling (Scene > Post-process > TAA > Upscaling, or RANGE_TAAU) renders at a
		 * fixed reduced scale; the first scene decides (overlay scenes are drawn at window size). */
		float taauScale = RAS_2DFilterManager::TaauScale();
		if (taauScale <= 0.0f && m_scenes->GetCount() > 0) {
			KX_2DFilterManager *filters = m_scenes->GetFront()->Get2DFilterManager();
			taauScale = filters ? filters->GetTaauScale() : 0.0f;
		}
		m_canvas->SetRenderScale(taauScale > 0.0f ? taauScale : 1.0f);
		return;
	}

	/* Without a GPU timer (the Web build disables it) the query "result" is a constant zero and
	 * looks like an instant GPU, which would raise the scale forever. Use the max scale as a fixed scale. */
	if (!m_dynamicResolutionQuery.IsSupported()) {
		m_canvas->SetRenderScale(m_dynamicResolutionMaxScale);
		static bool warned = false;
		if (!warned) {
			warned = true;
			CM_Warning("dynamic resolution needs a GPU timer query, unavailable here: using the max scale as a fixed render scale");
		}
		m_dynamicResolutionQueryPending = false;
		return;
	}

	/* GL_TIME_ELAPSED cannot overlap the query used by SHOW_RENDER_QUERIES. Preserve that
	 * diagnostic path exactly; it temporarily pauses automatic adjustments instead of risking
	 * GL_INVALID_OPERATION or changing the debug measurement's scope. */
	if (m_flags & SHOW_RENDER_QUERIES) {
		return;
	}

	if (m_dynamicResolutionQueryPending && m_dynamicResolutionQuery.Available()) {
		const float gpuMs = (float)m_dynamicResolutionQuery.ResultNoWait() / 1000000.0f;
		m_dynamicResolutionQueryPending = false;
		// A zero or negative result is not a measurement (empty or discarded query), so it must not raise the scale.
		if (gpuMs > 0.0f) {
			m_dynamicResolutionSmoothedGpuMs = (m_dynamicResolutionSmoothedGpuMs == 0.0f) ? gpuMs :
			                                  (m_dynamicResolutionSmoothedGpuMs * 0.9f + gpuMs * 0.1f);

			if (m_dynamicResolutionCooldown > 0) {
				--m_dynamicResolutionCooldown;
			}
			else {
				const float targetMs = 1000.0f / (float)m_dynamicResolutionTargetFPS;
				float scale = m_canvas->GetRenderScale();
				if (m_dynamicResolutionSmoothedGpuMs > targetMs * 1.05f) {
					scale = std::max(m_dynamicResolutionMinScale, scale - m_dynamicResolutionStep);
				}
				else if (m_dynamicResolutionSmoothedGpuMs < targetMs * 0.85f) {
					scale = std::min(m_dynamicResolutionMaxScale, scale + m_dynamicResolutionStep);
				}
				else {
					scale = m_canvas->GetRenderScale();
				}

				if (scale != m_canvas->GetRenderScale()) {
					m_canvas->SetRenderScale(scale);
					m_dynamicResolutionCooldown = 10;
				}
			}
		}
	}

	if (!m_dynamicResolutionQueryPending) {
		m_dynamicResolutionQuery.Begin();
		m_dynamicResolutionQueryActive = true;
	}
}

/// Game Trace: image sent to the GPU (first draw that needs it, or a prefetch at load).
/// Game Trace "frames": total time and the categories above 0.05 ms, short keys to keep lines small.
static void trace_frame(const double *categoryMs, const std::string *labels, int numCategories)
{
	double total = 0.0;
	std::string parts;
	char buf[96];
	for (int i = 0; i < numCategories; ++i) {
		total += categoryMs[i];
		if (categoryMs[i] >= 0.05) {
			snprintf(buf, sizeof(buf), "%s\"%s\":%.2f", parts.empty() ? "" : ",", labels[i].c_str(), categoryMs[i]);
			parts += buf;
		}
	}
	snprintf(buf, sizeof(buf), "\"ms\":%.2f,\"c\":{", total);
	CM_TraceEvent("frame", buf + parts + "}");
}

static void trace_image_upload(const char *name, int w, int h, bool mipmap, double ms)
{
	CM_TraceEvent("image", "\"name\":" + CM_TraceStr(name ? name : "") + ",\"w\":" + std::to_string(w) + ",\"h\":" +
	              std::to_string(h) + ",\"mipmap\":" + (mipmap ? "true" : "false") + ",\"ms\":" + std::to_string(ms));
}

#ifdef WITH_PYTHON
/* RANGE_CONTROL_SCRIPT: Python file loaded once; its tique() runs at the start of every
 * frame with the first scene active. Used by tools/testes_engine to drive the game. */
static void run_control_script(EXP_ListValue<KX_Scene> *scenes)
{
	static const char *path = getenv("RANGE_CONTROL_SCRIPT");
	static PyObject *tick = nullptr;
	static bool failed = false;
	if (!path || !path[0] || failed || !scenes || scenes->GetCount() == 0) {
		return;
	}
	KX_SetActiveScene(scenes->GetFront());
	if (!tick) {
		PyObject *runpy = PyImport_ImportModule("runpy");
		PyObject *globals = runpy ? PyObject_CallMethod(runpy, "run_path", "sOs", path, Py_None, "range_control") : nullptr;
		Py_XDECREF(runpy);
		tick = globals ? PyDict_GetItemString(globals, "tique") : nullptr;
		Py_XINCREF(tick);
		Py_XDECREF(globals);
		if (!tick) {
			if (PyErr_Occurred()) {
				PyErr_Print();
			}
			CM_Error("RANGE_CONTROL_SCRIPT: could not load tique() from " << path);
			failed = true;
			return;
		}
	}
	PyObject *ret = PyObject_CallObject(tick, nullptr);
	if (!ret) {
		PyErr_Print();
	}
	Py_XDECREF(ret);
}
#endif

bool KX_KetsjiEngine::NextFrame()
{
	if (CM_TraceModules()) {
		static long traceFrame = 0;
		// Scripts of the frame that just ended, before the frame number moves on.
		if (CM_TraceOn(CM_TRACE_SCRIPTS)) {
			CM_TraceScriptsFlush();
		}
		if (CM_TraceOn(CM_TRACE_RUNTIME)) {
			CM_TraceMemorySample();
		}
		if (CM_TraceOn(CM_TRACE_THREADS)) {
			CM_TraceThreadsSample();
		}
		CM_TraceSetFrame(++traceFrame);
	}
#ifndef __EMSCRIPTEN__
    net::anastacioSteamService().pump(); // Once per rendered frame, shared by all scenes.
#endif
#ifdef WITH_PYTHON
	run_control_script(m_scenes);
#endif
	if (g_profileFrameEnd > 0.0) {
		RANGE_PROFILE_ADD("frame.outside", (m_clock.GetTimeSecond() - g_profileFrameEnd) * 1000.0);
	}
	m_logger.StartLog(tc_input);

	if (m_inputDevice) {
		//clear mouse
		m_inputDevice->ReleaseMoveEvent();
	}
	
	m_frameNow = m_clock.GetTimeSecond();
	m_stepFrame = true;
	if (DrawsEveryFrame() && m_timescale > 0.0 && m_framestep > 0.0) {
		const double owed = m_simAccumulator + (m_frameNow - m_accumulatorPreviousRealTime) * m_timescale;
		m_stepFrame = (owed + step_tolerance(m_framestep) >= m_framestep);
	}

	if (m_needsRender && m_stepFrame) {
		if (m_imgui) {
			// Started here (before logic runs) so Python game-logic controllers can safely
			// call into imgui.* this tick; ImGui::Render() still happens later in EndFrame().
			m_imgui->NextFrame();
		}

		// Fase L: GPU particle debug overlay (KX_ParticleDebugUI) -- force SHOW_GAME_UI on
		// while any object has gpu_particles.use_debug_ui checked, same edge-triggered on/off
		// pattern the Python ImGui menus use with imgui.set_game_ui_open(). F9 hides/reshows
		// the windows without needing to uncheck the DNA flag.
		bool particleDebugEnabledSomewhere = false;
		for (KX_Scene *scene : m_scenes) {
			for (KX_GameObject *obj : scene->GetGpuParticleObjects()) {
				RAS_ParticleBuffer *buf = obj->GetParticleBuffer();
				if (buf && buf->GetDebugUI()) {
					particleDebugEnabledSomewhere = true;
					break;
				}
			}
			if (particleDebugEnabledSomewhere) {
				break;
			}
		}
		if (particleDebugEnabledSomewhere && m_stepFrame &&
		    m_inputDevice->GetInput(SCA_IInputDevice::F9KEY).Find(SCA_InputEvent::JUSTACTIVATED)) {
			m_particleDebugUIVisible = !m_particleDebugUIVisible;
		}
		bool particleDebugActive = particleDebugEnabledSomewhere && m_particleDebugUIVisible;
		if (particleDebugActive) {
			SetFlag(SHOW_GAME_UI, true);
		}
		else if (m_particleDebugUIWasActive) {
			SetFlag(SHOW_GAME_UI, false);
		}
		m_particleDebugUIWasActive = particleDebugActive;

		// process events in debugmode, with show profile, or with the game UI open.
		if (m_stepFrame && ((m_flags & SHOW_DEBUG_MODE) || (m_flags & SHOW_PROFILE) || (m_flags & SHOW_GAME_UI))) {
			m_imgui->ProcessInputEvents();
		}
		if (m_stepFrame && (m_flags & SHOW_DEBUG_MODE)) {
			m_debugMode->ProcessDebugEvents();

			/* Allow Mouse */
			if (m_inputDevice->GetInput(SCA_IInputDevice::F1KEY).Find(SCA_InputEvent::JUSTRELEASED)) {
				m_canvas->ToggleDebugModeAllowMouse();

				if (m_canvas && m_canvas->GetDebugModeAllowMouse()) {
					m_canvas->SetMouseState(RAS_ICanvas::MOUSE_NORMAL);
				}
				else {
					m_canvas->SetMouseState(RAS_ICanvas::MOUSE_INVISIBLE);
				}
			}
		}

		/* Game UI (ImGui menus scripted from Python) wants the mouse free while open. */
		bool gameUIOpen = (m_flags & SHOW_GAME_UI) != 0;
		if (gameUIOpen != m_prevGameUIOpen) {
			m_canvas->RequestMouseVisible(RAS_ICanvas::MOUSE_REQ_GAME_UI, gameUIOpen);
			m_canvas->SetMouseState(m_canvas->GetMouseVisibleRequested() ? RAS_ICanvas::MOUSE_NORMAL : RAS_ICanvas::MOUSE_INVISIBLE);
			m_prevGameUIOpen = gameUIOpen;
		}
	}
	m_logger.StartLog(tc_overhead);
#ifdef WITH_SDL
	// Handle all SDL Joystick events here to share them for all scenes properly.
	short addrem[JOYINDEX_MAX] = {0};
	if (DEV_Joystick::HandleEvents(addrem)) {
#  ifdef WITH_PYTHON
		updatePythonJoysticks(addrem);
#  endif  // WITH_PYTHON
	}
#endif  // WITH_SDL


	// World Sound: the modules of the Worlds in use stay registered after their scene ends.
	// Before the logic, so the scripts of a scene's first frame already find them.
	if (m_audioManager) {
		for (KX_Scene *scene : m_scenes) {
			m_audioManager->RegisterWorld(scene->GetBlenderScene()->world);
		}
	}

	// Capture button transitions even when this outer frame owes no simulation step.
	for (unsigned short i = 0; i < JOYINDEX_MAX; ++i) {
		KX_PythonJoystick *joystick = (KX_PythonJoystick *)getPythonJoystick(i);
		if (joystick) {
			joystick->UpdateJoystickEvents();
		}
	}
	auto clearJoystickEvents = []() {
		for (unsigned short i = 0; i < JOYINDEX_MAX; ++i) {
			KX_PythonJoystick *joystick = (KX_PythonJoystick *)getPythonJoystick(i);
			if (joystick) {
				joystick->ClearJoystickEvents();
			}
		}
#ifdef WITH_SDL
		DEV_Joystick::ClearEvents();
#endif
	};

	// for each scene, call the proceed functions
	int steps = 1;
	if (IsFixedStep()) {
		// Plano 8: fixed-timestep accumulator. m_framestep is the fixed logical step
		// (m_timestep * m_timescale); real elapsed time is measured here, and as many whole
		// steps as are owed run, capped at m_maxLogicFrame to avoid a spiral of death.
		// Each step advances the game clocks itself (AdvanceStepTime), so logic, physics and
		// animation time stay in step with the number of simulation updates.
		const double now = m_frameNow;
		double realDelta = now - m_accumulatorPreviousRealTime;
		m_accumulatorPreviousRealTime = now;
		/* Web at the logic rate: the browser jitter must not turn into 0 or 2 steps. */
		if (m_browserLockStep && std::fabs(realDelta - m_timestep) < 0.25 * m_timestep) {
			realDelta = m_timestep;
		}
		m_simAccumulator += realDelta * m_timescale;

		// Time scale 0 pauses: no step is owed. Limit in double before the cast, so a huge
		// backlog never converts an out-of-range quotient to int (CLK-01).
		steps = 0;
		if (m_framestep > 0.0) {
			steps = (int)std::min(std::floor((m_simAccumulator + step_tolerance(m_framestep)) / m_framestep),
			                      (double)m_maxLogicFrame);
		}
		for (int i = 0; i < steps; ++i) {
			if (i > 0) {
				// The previous step consumed this frame's edge events (JUSTACTIVATED etc.);
				// later steps must see held keys as held, not pressed again.
				if (m_inputDevice) {
					m_inputDevice->ClearInputs();
					m_inputDevice->ReleaseMoveEvent();
				}
				m_networkMessageManager->ClearMessages();
				process_audio_messages(m_networkMessageManager, m_audioManager);
			}
			// Keep poses/events in step with logic; defer mesh deformation to the last step.
			// The outer animation-rate gate remains unchanged for the whole batch.
			if (i == steps - 1) {
				SnapshotInterpolation();
			}
			/* Debug lines of the last step only, also when this frame catches up several steps. */
			if (DrawsEveryFrame()) {
				for (KX_Scene *scene : m_scenes) {
					scene->DiscardDebugDraw();
				}
			}
			AdvanceStepTime();
			m_simulationPipeline->Update(i == steps - 1);
			clearJoystickEvents();
			m_simAccumulator -= m_framestep;
		}
		if (steps > 0 && DrawsEveryFrame()) {
			for (KX_Scene *scene : m_scenes) {
				scene->KeepDebugDraw();
			}
		}
		KX_AnimLog("F real_dt=%.4f steps=%d acc=%.4f timescale=%.3f frameT=%.3f animT=%.3f", realDelta, steps,
		           m_simAccumulator, m_timescale, m_frameTime, m_animationsTime);
		double maxBacklog = m_framestep * m_maxLogicFrame;
		if (m_simAccumulator > maxBacklog) {
			m_simAccumulator = maxBacklog;
		}
	}
	else {
		m_simulationPipeline->Update();
		clearJoystickEvents();
		KX_AnimLog("F variable dt=%.4f timescale=%.3f frameT=%.3f animT=%.3f", m_deltatime, m_timescale, m_frameTime,
		           m_animationsTime);
	}
	// A frame with no simulation step keeps its input and messages for the next step.
	if (m_inputDevice && steps > 0) {
		m_logger.StartLog(tc_overhead);
		// update system devices
		m_inputDevice->ClearInputs();
	}
	

	m_logger.StartLog(tc_overhead);
	if (steps > 0) {
		m_networkMessageManager->ClearMessages();
		process_audio_messages(m_networkMessageManager, m_audioManager);
	}

	if (m_audioManager) {
		m_audioManager->Update();
	}


	{
		RANGE_PROFILE_SCOPE("engine.libload");
		m_converter->ProcessScheduledLibraries();
	}

	// scene management
	{
		RANGE_PROFILE_SCOPE("engine.scenes");
		m_sceneTransition->Update();
		m_sceneScheduler->ProcessScheduledScenes();
	}

	if (!m_doRender) {
		if (m_serverMode) {
			ServerSleep();
		}
		UpdateSleepTime();
	}


	return m_doRender;
}

void KX_KetsjiEngine::ServerSleep()
{
	/* The catch-up loop of UpdateSleepTime() turns its wait into whole milliseconds and sleeps 0 ms for any
	 * wait under a few frames, so without a frame to draw (and a swap to block on) it spins on a full core.
	 * A headless server sleeps for the rest of the frame here, minus a margin that the loop then spins. */
	m_logger.StartLog(tc_outside);
	ClockTiming();
	const double wait = m_timestep - m_deltatime + m_overframetime - 0.0005;
	if (wait > 0.0) {
		std::this_thread::sleep_for(std::chrono::microseconds((long long)(wait * 1e6)));
	}
}

void KX_KetsjiEngine::WaitUntil(double deadline)
{
#ifdef __EMSCRIPTEN__
	/* requestAnimationFrame already paces the frames, and without threads a sleep is a busy loop:
	 * waiting here held the page's only thread most of each frame. */
	(void)deadline;
	return;
#endif
	/* Spin/sleep mix: spin half of the time left, then sleep half of what is left, looped.
	 * Spinning keeps the CPU clock up (one long sleep lets it drop and adds lag on fast PCs);
	 * sleeping keeps it from overheating. Under the minimum sleep (Windows timer is ~1 ms even
	 * with timeBeginPeriod(1)) a sleep could overshoot the frame, so the end is pure spin. */
	/* How late a 1 ms sleep wakes up on this system (Windows with timeBeginPeriod(1) and Linux ~0.1 ms,
	 * Wine or a 15 ms timer much more). Sleeps shorter than twice that could overshoot the frame. */
	static const double minSleep = [this]() {
		double grain = 0.0;
		for (int i = 0; i < 5; i++) {
			const double start = m_clock.GetTimeSecond();
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
			grain = std::max(grain, m_clock.GetTimeSecond() - start - 0.001);
		}
		return std::max(0.0015, 2.0 * grain);
	}();
	// RANGE_PACING=sleep: previous method (shrinking sleeps, spin only the last 0.5 ms), for A/B tests.
	static const bool sleepOnly = getenv("RANGE_PACING") && strcmp(getenv("RANGE_PACING"), "sleep") == 0;
	if (sleepOnly) {
		for (;;) {
			const double remaining = deadline - m_clock.GetTimeSecond();
			if (remaining <= 0.0) {
				return;
			}
			if (remaining > 0.0005) {
				const double wait = std::min(remaining * 0.5, remaining - 0.0005);
				std::this_thread::sleep_for(std::chrono::microseconds((long long)(wait * 1e6)));
			}
		}
	}
	for (;;) {
		double remaining = deadline - m_clock.GetTimeSecond();
		if (remaining <= 0.0) {
			return;
		}
		if (remaining < minSleep) {
			while (m_clock.GetTimeSecond() < deadline) {
			}
			return;
		}
		const double spinEnd = m_clock.GetTimeSecond() + remaining * 0.5;
		while (m_clock.GetTimeSecond() < spinEnd) {
		}
		remaining = deadline - m_clock.GetTimeSecond();
		const double sleep = remaining * 0.5;
		if (sleep >= minSleep) {
			std::this_thread::sleep_for(std::chrono::microseconds((long long)(sleep * 1e6)));
		}
	}
}

void KX_KetsjiEngine::UpdateSleepTime()
{
	m_logger.StartLog(tc_outside);
	ClockTiming();
	m_sleeptime = 2.0;
	if (DrawsEveryFrame() && m_doRender) {
		// No cap. A server (no rendering) keeps the paced paths below.
		m_overframetime = 0.0;
	}
	else if (IsFixedStep()) {
		// The accumulator owns pacing: wait until the next whole step is owed (minus a margin)
		// instead of the legacy catch-up, which made steps alternate 0/2. Frames without a step
		// would let per-frame Python (e.g. net.set_input) overwrite state no step consumed.
		// With v-sync the swap has usually taken that long already, so the wait is ~0.
		m_overframetime = 0.0;
		if (m_timescale > 0.0) {
			const double owed = m_simAccumulator +
			                    (m_clock.GetTimeSecond() - m_accumulatorPreviousRealTime) * m_timescale;
			WaitUntil(m_clock.GetTimeSecond() + (m_framestep - owed) / m_timescale);
			ClockTiming();
		}
	}
	else if (m_timestep > m_deltatime - m_overframetime + 6e-6) {
		WaitUntil(m_clock.GetTimeSecond() + (m_timestep - m_deltatime + m_overframetime - 6e-6));
		ClockTiming();
		// Caught up: clear the accumulated logic-frame overtime.
		m_overframetime = 0.0;
	}
	else {
		m_overframetime = m_overframetime * 0.5;
	}

	// Go to next profiling measurement, time spent after this call is shown in the next frame.
	m_logger.NextMeasurement();
	m_logger.StartLog(tc_overhead);
	{
		double categoryMs[tc_numCategories];
		for (int i = 0; i < tc_numCategories; ++i) {
			categoryMs[i] = m_logger.GetLast(i) * 1000.0;
		}
		KX_EngineProfiler::EndFrame(m_clock.GetTimeSecond(), categoryMs, m_profileLabels, tc_numCategories);
		if (CM_TraceOn(CM_TRACE_FRAMES)) {
			trace_frame(categoryMs, m_profileLabels, tc_numCategories);
		}
		g_profileFrameEnd = m_clock.GetTimeSecond();
	}

	// Get logic frame time.
	m_logicframetime = m_clock.GetTimeSecond();
	m_tottime = m_logicframetime - m_logictimestart;
	m_logictimestart = m_logicframetime;
	m_animationtime = m_logicframetime;
	m_rendertime = m_logicframetime;
	m_lastrendertime = m_rendertime - m_rendertimestart;
	FrameOver(); // update m_overframetime (accumulated drift vs. m_timestep) for the legacy sleep-based catch-up above
	/* Web: the launcher already chose which browser frames run, and there is no wait here, so a time
	 * gate would drop the draw of any frame the browser delivered a little early. A game that asked
	 * for a render or animation rate below the logic rate keeps its gate. */
#ifdef __EMSCRIPTEN__
	const bool drawAlways = DrawsEveryFrame() || m_renderrate <= 1.001 / m_ticrate;
	const bool animateAlways = DrawsEveryFrame() || m_animationrate <= 1.001 / m_ticrate;
#else
	const bool drawAlways = DrawsEveryFrame();
	const bool animateAlways = DrawsEveryFrame();
#endif
	// If we do not need render yet pass it.
	if (m_doRender && (drawAlways || m_lastrendertime + m_overrendertime > m_renderrate)) {
		m_needsRender = true;
		// get the render time for next time
		m_rendertimestart = m_rendertime;
		// Without a cap there is no debt to carry (it would only grow negative).
		m_overrendertime = drawAlways ? 0.0 : (m_lastrendertime - m_renderrate + m_overrendertime);
		if (m_flags & (SHOW_FRAMERATE | SHOW_PROFILE)) {
			m_rendertimeaverage = ((m_rendertimeaverage * (m_ticrate - 1.0)) + m_lastrendertime) / m_ticrate;
		}
		if (m_overrendertime > (1.5 / m_renderrate)) {
			m_overrendertime = 1.5 / m_renderrate;
		}
	}
	else {
		// no render this time run endframe for timings
		m_needsRender = false;
	}

	// Get last Animation start time.
	m_lastanimationtime = m_animationtime - m_animationtimestart;
	// If we do not need render yet pass it.
	// Unlimited: animation follows the logic steps; a wall clock gate would miss some of them.
	if ((m_doRender || m_serverMode) &&
	    (animateAlways || m_lastanimationtime + m_overanimationtime > m_animationrate)) {
		m_needsAnimation = true;
		// get the render time for next time
		m_animationtimestart = m_animationtime;
		m_overanimationtime = animateAlways ? 0.0 : ((m_lastanimationtime - m_animationrate) + m_overanimationtime);
		if (m_flags & (SHOW_FRAMERATE | SHOW_PROFILE)) {
			m_animationtimeaverage = ((m_animationtimeaverage * (m_ticrate - 1.0)) + m_lastanimationtime) / m_ticrate;
		}
		if (m_overanimationtime > (1.5 / m_animationrate)) {
			m_overanimationtime = 1.5 / m_animationrate;
		}
	}
	else {
		m_needsAnimation = false;
	}

	// The floor only avoids a division by zero; 1 ms would report at most 1000 FPS.
	if (m_tottime < 1e-5) {
		m_tottime = 1e-5;
	}

	FrameTiming();
}

void KX_KetsjiEngine::Render()
{
	ApplyInterpolation();
	m_renderPipeline->Render();
	RestoreInterpolation();
}

// RANGE_NO_INTERP=1 draws the plain step positions, for A/B tests.
static bool InterpolationEnabled()
{
	static const bool enabled = !getenv("RANGE_NO_INTERP");
	return enabled;
}

void KX_KetsjiEngine::SnapshotInterpolation()
{
	++m_interpStamp;  // Invalidates every previous snapshot.
	if (!IsFixedStep() || !InterpolationEnabled()) {
		return;
	}
	for (KX_Scene *scene : m_scenes) {
		for (KX_GameObject *gameobj : *scene->GetObjectList()) {
			SG_Node *node = gameobj->GetNode();
			gameobj->m_interpPrevious = {node->GetWorldPosition(), node->GetWorldOrientation(), node->GetWorldScaling()};
			gameobj->m_interpStamp = m_interpStamp;
		}
	}
}

/* The DBVT culling tree (scene Occlusion Culling) keeps its own copy of each box: move it with the
 * drawn transform, or a fast object is tested one step away from where it is drawn and a child of a
 * moving camera vanishes at the screen edge. Physics is left alone. */
static void SyncInterpolatedCulling(KX_GameObject *gameobj)
{
	if (gameobj) {
		PHY_IGraphicController *ctrl = gameobj->GetGraphicController();
		if (ctrl) {
			ctrl->SetGraphicTransform();
		}
	}
}

void KX_KetsjiEngine::ApplyInterpolation()
{
	m_interpSaved.clear();
	if (!IsFixedStep() || m_interpStamp == 0 || m_framestep <= 0.0) {
		return;
	}
	// Drawn one step behind: alpha 0 shows the state before the last step, 1 the current one.
	const float alpha = (float)std::min(std::max(m_simAccumulator / m_framestep, 0.0), 1.0);
	if (alpha >= 1.0f) {
		return;
	}
	for (KX_Scene *scene : m_scenes) {
		for (KX_GameObject *gameobj : *scene->GetObjectList()) {
			if (gameobj->m_interpStamp != m_interpStamp) {
				continue;  // Added during the last step.
			}
			SG_Node *node = gameobj->GetNode();
			const KX_InterpTransform& prev = gameobj->m_interpPrevious;
			// Static objects leave before anything is copied.
			if (node->GetWorldPosition() == prev.position && node->GetWorldScaling() == prev.scaling) {
				const mt::mat3& orientation = node->GetWorldOrientation();
				int k = 0;
				while (k < 9 && orientation(k / 3, k % 3) == prev.orientation(k / 3, k % 3)) {
					++k;
				}
				if (k == 9) {
					continue;
				}
			}
			const KX_InterpTransform cur = {node->GetWorldPosition(), node->GetWorldOrientation(), node->GetWorldScaling()};
			const mt::vec3 move = cur.position - prev.position;
			// A jump of more than 10 m in one step is a teleport (setWorldPosition, respawn): no blend.
			if (move.LengthSquared() > 100.0f) {
				continue;
			}
			const mt::quat q0 = mt::quat::FromMatrix(prev.orientation).Normalized();
			const mt::quat q1 = mt::quat::FromMatrix(cur.orientation).Normalized();
			m_interpSaved.emplace_back(node, cur);
			node->SetWorldPosition(prev.position + move * alpha);
			node->SetWorldOrientation(mt::quat::Slerp(q0, q1, alpha).ToMatrix());
			node->SetWorldScale(prev.scaling + (cur.scaling - prev.scaling) * alpha);
			node->ClearModified();  // Marks it dirty for the render matrix and culling.
			SyncInterpolatedCulling(gameobj);
		}
	}
}

void KX_KetsjiEngine::RestoreInterpolation()
{
	for (const auto& saved : m_interpSaved) {
		SG_Node *node = saved.first;
		node->SetWorldPosition(saved.second.position);
		node->SetWorldOrientation(saved.second.orientation);
		node->SetWorldScale(saved.second.scaling);
		node->ClearModified();
		SyncInterpolatedCulling(static_cast<KX_GameObject *>(node->GetClientObject()));
	}
	m_interpSaved.clear();
}

void KX_KetsjiEngine::RequestExit(KX_ExitInfo::Code code)
{
	RequestExit(code, "");
}

void KX_KetsjiEngine::RequestExit(KX_ExitInfo::Code code, const std::string& fileName)
{
	m_exitInfo.m_code = code;
	m_exitInfo.m_fileName = fileName;
}

const KX_ExitInfo& KX_KetsjiEngine::GetExitInfo() const
{
	return m_exitInfo;
}

void KX_KetsjiEngine::EnableCameraOverride(const std::string& forscene, const mt::mat3& orientation,
		const mt::vec3& position, const RAS_CameraData& camdata)
{
	SetFlag(CAMERA_OVERRIDE, true);

	m_overrideSceneName = forscene;
	m_overrideCamOrientation = orientation;
	m_overrideCamPosition = position;
	m_overrideCamData = camdata;
}


void KX_KetsjiEngine::GetSceneViewport(KX_Scene *scene, KX_Camera *cam, const RAS_Rect& displayArea, RAS_Rect& area, RAS_Rect& viewport)
{
	// In this function we make sure the rasterizer settings are up-to-date.
	// We compute the viewport so that logic using this information is up-to-date.

	// Note we postpone computation of the projection matrix
	// so that we are using the latest camera position.

	if (cam->UseViewport()) {
		area = cam->UpdateViewport(displayArea);
		/* A viewport set in window pixels (camera.setViewport) does not follow the render scale,
		 * which renders into a smaller off screen; scale it so the camera keeps its window region. */
		/* Render / window ratio, not the render scale: overlay scenes over the temporal upscaling
		 * draw at the window size (RAS_ICanvas::SetFullResolutionOverride). */
		const float scale = (m_canvas->GetWidth() > 0) ? (float)m_canvas->GetRenderWidth() / (float)m_canvas->GetWidth() : 1.0f;
		if (!cam->GetCameraData()->m_useViewportRatios && scale < 1.0f) {
			area = RAS_Rect((int)(area.GetLeft() * scale), (int)(area.GetRight() * scale),
			                (int)(area.GetBottom() * scale), (int)(area.GetTop() * scale));
		}
	}
	else {
		area = displayArea;
	}

	RAS_FramingManager::ComputeViewport(scene->GetFramingType(), area, viewport);
}

bool KX_KetsjiEngine::UpdateAnimations(KX_Scene *scene)
{
	if (scene->IsSuspended()) {
		return false;
	}

	return scene->UpdateAnimations(m_animationsTime, (m_flags & RESTRICT_ANIMATION) != 0);
}

bool KX_KetsjiEngine::IsStaticShadowSettled() const
{
	return m_staticSplitSettleFrames >= STATIC_SHADOW_SETTLE_FRAMES;
}

void KX_KetsjiEngine::StopEngine()
{
	/* Static state: the next game (embedded player) starts with it off. */
	RAS_DrawDebugger::Reset();
	if (m_networkManager) {
		// Before the scenes go away: the manager holds pointers to their objects.
		m_networkManager->Shutdown();
	}

	if (m_bInitialized) {
		m_converter->FinalizeAsyncLoads();
		m_sceneScheduler->DestructPendingScenes();

		while (m_scenes->GetCount() > 0) {
			KX_Scene *scene = m_scenes->GetFront();
			m_sceneScheduler->DestructScene(scene);
			// WARNING: here the scene is a dangling pointer.
			m_scenes->Remove(0);
		}

		// cleanup all the stuff
		m_sceneTransition->Reset();
		m_rasterizer->Exit();
	}

#ifndef __EMSCRIPTEN__
    net::anastacioSteamService().unload(); // After scene components have been destroyed.
#endif
	CM_TraceEnd();

	// Shutdown KX_Imgui
	if (m_imgui) {
		m_imgui->Stop();

		// Save variables from KX_DebugMode.
		if (m_flags & (SHOW_DEBUG_MODE)) {
			m_debugMode->SaveDebugMode_Values();
		}
	}
}

// Scene Management is able to switch between scenes
// and have several scenes running in parallel
void KX_KetsjiEngine::AddScene(KX_Scene *scene)
{
	m_sceneScheduler->AddScene(scene);
}


void KX_KetsjiEngine::ClockTiming()
{
	m_clockTime = m_clock.GetTimeSecond();
	m_deltatime = m_clockTime - m_previousRealTime;
}


void KX_KetsjiEngine::FrameOver()
{
	m_previousRealTime = m_clockTime;
	if (IsFixedStep()) {
		// Pacing comes from the accumulator; no drift to carry.
		m_overframetime = 0.0;
		return;
	}
	// With v-sync, SwapBuffers() blocks until the next refresh, so that wait lands in
	// m_deltatime and would be counted as drift; the display already paces the frame.
	if (m_canvas && m_canvas->GetSwapControl() != RAS_ICanvas::VSYNC_OFF) {
		m_overframetime = 0.0;
		return;
	}
	if (m_overframetime < 0.0) {
		if (m_timestep < (m_deltatime - m_overframetime)) {
			m_overframetime = (m_timestep - m_deltatime + m_overframetime + 6e-6);
		}
		else {
			m_overframetime = 0.0;
		}
	}
	else {
		if (m_timestep < (m_deltatime)) {
			m_overframetime = (m_timestep - m_deltatime + 6e-6);
		}
	}
}

void KX_KetsjiEngine::FrameTiming()
{
	m_average_framerate = 1.0 / m_tottime;
	m_timestep = 1.0 / m_ticrate;
	m_framestep = m_timestep * m_timescale;
	m_deltaTime = m_framestep;
	m_physicsTime = m_framestep;
	// With the fixed timestep, NextFrame() advances the clocks once per simulation step.
	if (!IsFixedStep()) {
		AdvanceStepTime();
	}
}

void KX_KetsjiEngine::AdvanceStepTime()
{
	// Game clocks advance by the scaled step, the same duration physics, timers and the
	// suspended delta use, so time scale slows animations and cutscenes too (CLK-02).
	m_frameTime += m_framestep;
	m_logicTime += m_framestep;
	// Optional: animations ignore the time scale (Range.logic.setAnimationsUseTimeScale(False)).
	m_animationsTime += GetAnimationStep();
}


void KX_KetsjiEngine::CreateTemporaryCamera(KX_Scene *scene, bool override_camera) {
	KX_Camera *activecam = nullptr;

	activecam = new KX_Camera(scene, KX_Scene::m_callbacks, override_camera ? m_overrideCamData : RAS_CameraData());
	activecam->SetName("__default__cam__");

	// set transformation
	if (override_camera) {
		activecam->NodeSetLocalPosition(m_overrideCamPosition);
		activecam->NodeSetLocalOrientation(m_overrideCamOrientation);
	}
	else {
		activecam->NodeSetLocalPosition(mt::zero3);
		activecam->NodeSetLocalOrientation(mt::mat3::Identity());
	}

	activecam->NodeUpdate();

	scene->GetCameraList()->Add(CM_AddRef(activecam));
	scene->SetActiveCamera(activecam);
	scene->GetObjectList()->Add(CM_AddRef(activecam));
	scene->GetRootParentList()->Add(CM_AddRef(activecam));
	// done with activecam
	activecam->Release();
}

EXP_ListValue<KX_Scene> *KX_KetsjiEngine::CurrentScenes()
{
	return m_sceneScheduler->CurrentScenes();
}

KX_Scene *KX_KetsjiEngine::FindScene(const std::string& scenename)
{
	return m_sceneScheduler->FindScene(scenename);
}

void KX_KetsjiEngine::ConvertAndAddScene(const std::string& scenename, bool overlay, bool asynchronous, bool visible)
{
	m_sceneScheduler->ConvertAndAddScene(scenename, overlay, asynchronous, visible);
}

bool KX_KetsjiEngine::PreloadScene(const std::string& scenename)
{
	return m_sceneScheduler->PreloadScene(scenename);
}

bool KX_KetsjiEngine::IsSceneScheduled(const std::string& scenename)
{
	return m_sceneScheduler->IsScheduled(scenename);
}

bool KX_KetsjiEngine::DestructPreparedScene(KX_Scene *scene)
{
	return m_sceneScheduler->DestructPreparedScene(scene);
}

void KX_KetsjiEngine::RemoveScene(const std::string& scenename, bool keep)
{
	m_sceneScheduler->RemoveScene(scenename, keep);
}

KX_Scene *KX_KetsjiEngine::CreateScene(Scene *scene)
{
	return m_sceneScheduler->CreateScene(scene);
}

KX_Scene *KX_KetsjiEngine::CreateScene(const std::string& scenename)
{
	return m_sceneScheduler->CreateScene(scenename);
}

bool KX_KetsjiEngine::ReplaceScene(const std::string& oldscene, const std::string& newscene)
{
	return m_sceneScheduler->ReplaceScene(oldscene, newscene);
}

bool KX_KetsjiEngine::IsReplaceScheduled(const std::string& oldscene) const
{
	return m_sceneScheduler->IsReplaceScheduled(oldscene);
}

bool KX_KetsjiEngine::TransitionScene(const std::string& oldscene, const std::string& newscene,
                                      const std::string& effect, float duration, const float color[3],
                                      const std::string& source)
{
	return m_sceneTransition->Start(oldscene, newscene, effect, duration, color, source);
}

void KX_KetsjiEngine::SuspendScene(const std::string& scenename)
{
	m_sceneScheduler->SuspendScene(scenename);
}

void KX_KetsjiEngine::ResumeScene(const std::string& scenename)
{
	m_sceneScheduler->ResumeScene(scenename);
}

/* A rate must be a finite, strictly positive number: zero or negative values
 * would make downstream code divide by zero or invert the rate's sign, and
 * NaN/infinity propagate silently through every timestep computation. */
static bool KX_IsValidRate(double rate)
{
	return std::isfinite(rate) && rate > 0.0;
}

double KX_KetsjiEngine::GetTicRate()
{
	return m_ticrate;
}

KX_NetworkManager *KX_KetsjiEngine::GetOrCreateNetworkManager()
{
	if (!m_networkManager) {
		m_networkManager = new KX_NetworkManager(this);
	}
	return m_networkManager;
}

void KX_KetsjiEngine::SetTicRate(double ticrate)
{
	if (m_networkManager && m_networkManager->IsClient() && !m_networkManager->IsAdoptingTickRate()) {
		// The server owns the tick rate of a session (docs/multiplayer-plan.md, section 2.3).
		CM_Warning("the logic tic rate is set by the server while connected, keeping " << m_ticrate);
		return;
	}
	if (!KX_IsValidRate(ticrate)) {
		CM_Warning("invalid logic tic rate (" << ticrate << "), keeping previous value " << m_ticrate);
		return;
	}
	m_ticrate = ticrate;
}


double KX_KetsjiEngine::GetRenderRate()
{
	return 1.0 / m_renderrate;
}

void KX_KetsjiEngine::SetRenderRate(double renderrate)
{
	if (!KX_IsValidRate(renderrate)) {
		CM_Warning("invalid render rate (" << renderrate << "), keeping previous value " << GetRenderRate());
		return;
	}
	m_renderrate = 1.0 / renderrate;
}

double KX_KetsjiEngine::GetAnimationRate()
{
	return 1.0 / m_animationrate;
}

void KX_KetsjiEngine::SetAnimationRate(double animationrate)
{
	if (!KX_IsValidRate(animationrate)) {
		CM_Warning("invalid animation rate (" << animationrate << "), keeping previous value " << GetAnimationRate());
		return;
	}
	m_animationrate = 1.0 / animationrate;
}


double KX_KetsjiEngine::GetTimeScale() const
{
	return m_timescale;
}

void KX_KetsjiEngine::SetTimeScale(double timeScale)
{
	if (timeScale != m_timescale) {
		KX_AnimLog("TIMESCALE %.3f -> %.3f", m_timescale, timeScale);
	}
	m_timescale = timeScale;
}

bool KX_KetsjiEngine::GetAnimationsUseTimeScale() const
{
	return !m_animationsIgnoreTimeScale;
}

void KX_KetsjiEngine::SetAnimationsUseTimeScale(bool use)
{
	m_animationsIgnoreTimeScale = !use;
}

double KX_KetsjiEngine::GetAnimationStep() const
{
	return m_animationsIgnoreTimeScale ? m_timestep : m_framestep;
}

double KX_KetsjiEngine::GetAnimationsTime() const
{
	return m_animationsTime;
}

int KX_KetsjiEngine::GetMaxLogicFrame()
{
	return m_maxLogicFrame;
}

void KX_KetsjiEngine::SetMaxLogicFrame(int frame)
{
	// At least one step, otherwise the simulation stops and the backlog goes negative (CLK-03).
	m_maxLogicFrame = std::max(frame, 1);
}

bool KX_KetsjiEngine::GetUseFixedTimestep() const
{
	return m_useFixedTimestep;
}

void KX_KetsjiEngine::SetUseFixedTimestep(bool useFixedTimestep)
{
	if (useFixedTimestep && !IsFixedStep()) {
		// Entering the accumulator path: start it from zero backlog and re-sync its real
		// time reference, instead of consuming whatever wall-clock gap piled up while the
		// legacy sleep-based path (not this accumulator) owned catch-up.
		m_simAccumulator = 0.0;
		m_accumulatorPreviousRealTime = m_clock.GetTimeSecond();
	}
	m_useFixedTimestep = useFixedTimestep;
}

void KX_KetsjiEngine::SetBrowserPacing(bool interpolate, bool lockStep)
{
	if (interpolate && !IsFixedStep()) {
		// Same restart as entering the fixed timestep.
		m_simAccumulator = 0.0;
		m_accumulatorPreviousRealTime = m_clock.GetTimeSecond();
	}
	m_browserInterpolate = interpolate;
	m_browserLockStep = lockStep;
}

void KX_KetsjiEngine::SetUnlimitedFrameRate(bool unlimited)
{
	if (unlimited && !IsFixedStep()) {
		// Same restart as entering the fixed timestep.
		m_simAccumulator = 0.0;
		m_accumulatorPreviousRealTime = m_clock.GetTimeSecond();
	}
	m_unlimitedFrameRate = unlimited;
}

bool KX_KetsjiEngine::GetMaxPhysicsFrame()
{
	return m_maxPhysicsFrame;
}

void KX_KetsjiEngine::SetMaxPhysicsFrame(bool frame)
{
	m_maxPhysicsFrame = frame;
}

bool KX_KetsjiEngine::GetShadowCulling()
{
	return m_shadowCullingEnabled;
}

void KX_KetsjiEngine::SetShadowCulling(bool enabled)
{
	m_shadowCullingEnabled = enabled;
}

void KX_KetsjiEngine::SetDynamicResolution(bool enabled,
                                            int targetFPS,
                                            int minScale,
                                            int maxScale,
                                            int step)
{
	m_dynamicResolutionEnabled = enabled;
	m_dynamicResolutionTargetFPS = std::max(1, targetFPS);

	const float minScaleFactor = std::max(0.25f, std::min((float)minScale * 0.01f, 1.0f));
	const float maxScaleFactor = std::max(0.25f, std::min((float)maxScale * 0.01f, 1.0f));
	m_dynamicResolutionMinScale = std::min(minScaleFactor, maxScaleFactor);
	m_dynamicResolutionMaxScale = std::max(minScaleFactor, maxScaleFactor);
	m_dynamicResolutionStep = std::max(0.01f, std::min((float)step * 0.01f, 0.25f));
	m_dynamicResolutionSmoothedGpuMs = 0.0f;
	m_dynamicResolutionCooldown = 0;

	if (!enabled) {
		m_dynamicResolutionQueryPending = false;
	}
	else if (m_canvas) {
		// Apply a changed range now: a fixed scale (min == max) would otherwise only move when the
		// GPU time leaves the target band.
		const float scale = m_canvas->GetRenderScale();
		m_canvas->SetRenderScale(std::max(m_dynamicResolutionMinScale, std::min(scale, m_dynamicResolutionMaxScale)));
	}
}

void KX_KetsjiEngine::SetNeedsParents(bool parents)
{
	m_needsParents = parents;
}

double KX_KetsjiEngine::GetEngineDeltaTime()
{
	return m_deltaTime;
}

double KX_KetsjiEngine::GetAnimFrameRate()
{
	return m_anim_framerate;
}

bool KX_KetsjiEngine::GetFlag(FlagType flag) const
{
	return (m_flags & flag) != 0;
}

void KX_KetsjiEngine::SetFlag(FlagType flag, bool enable)
{
	if (enable) {
		m_flags = (FlagType)(m_flags | flag);
	}
	else {
		m_flags = (FlagType)(m_flags & ~flag);
	}
}

void KX_KetsjiEngine::ToggleFlag(FlagType flag)
{
  if ((m_flags & flag) != 0) {
    m_flags = (FlagType)(m_flags & ~flag);
  }
  else {
    m_flags = (FlagType)(m_flags | flag);
  }
}

double KX_KetsjiEngine::GetClockTime() const
{
	return m_clockTime;
}

void KX_KetsjiEngine::SetClockTime(double externalClockTime)
{
	m_clockTime = externalClockTime;
}

double KX_KetsjiEngine::GetFrameTime() const
{
	return m_frameTime;
}

double KX_KetsjiEngine::GetRealTime() const
{
	return m_clock.GetTimeSecond();
}

void KX_KetsjiEngine::SetAnimFrameRate(double framerate)
{
	m_anim_framerate = framerate;
}

double KX_KetsjiEngine::GetAverageFrameRate()
{
	return m_average_framerate;
}

void KX_KetsjiEngine::SetExitKey(SCA_IInputDevice::SCA_EnumInputs key)
{
	m_exitKey = key;
}

SCA_IInputDevice::SCA_EnumInputs KX_KetsjiEngine::GetExitKey() const
{
	return m_exitKey;
}

void KX_KetsjiEngine::SetRender(bool render)
{
	if (m_serverMode && render) {
		CM_Warning("render.setRender(True) ignored: the player runs as a headless server (--server)");
		return;
	}
	m_doRender = render;
}

void KX_KetsjiEngine::SetServerMode(bool server)
{
	m_serverMode = server;
	m_doRender = !server;
}

bool KX_KetsjiEngine::GetRender()
{
	return m_doRender;
}

void KX_KetsjiEngine::SetShowBoundingBox(KX_DebugOption mode)
{
	m_showBoundingBox = mode;
}

KX_DebugOption KX_KetsjiEngine::GetShowBoundingBox() const
{
	return m_showBoundingBox;
}

void KX_KetsjiEngine::SetShowArmatures(KX_DebugOption mode)
{
	m_showArmature = mode;
}

KX_DebugOption KX_KetsjiEngine::GetShowArmatures() const
{
	return m_showArmature;
}

void KX_KetsjiEngine::SetShowCameraFrustum(KX_DebugOption mode)
{
	m_showCameraFrustum = mode;
}

KX_DebugOption KX_KetsjiEngine::GetShowCameraFrustum() const
{
	return m_showCameraFrustum;
}

void KX_KetsjiEngine::SetShowShadowFrustum(KX_DebugOption mode)
{
	m_showShadowFrustum = mode;
}

KX_DebugOption KX_KetsjiEngine::GetShowShadowFrustum() const
{
	return m_showShadowFrustum;
}

void KX_KetsjiEngine::SetShowVehicleDebug(KX_DebugOption mode)
{
	m_showVehicleDebug = mode;
}

KX_DebugOption KX_KetsjiEngine::GetShowVehicleDebug() const
{
	return m_showVehicleDebug;
}

void KX_KetsjiEngine::Resize()
{
	/* extended mode needs to recalculate camera frusta when */
	KX_Scene *firstscene = m_scenes->GetFront();
	const RAS_FrameSettings &framesettings = firstscene->GetFramingType();

	if (framesettings.FrameType() == RAS_FrameSettings::e_frame_extend) {
		for (KX_Scene *scene : m_scenes) {
			KX_Camera *cam = scene->GetActiveCamera();
			cam->InvalidateProjectionMatrix();
		}
	}
}

void KX_KetsjiEngine::SetGlobalSettings(GlobalSettings *gs)
{
	m_globalsettings.glslflag = gs->glslflag;
}

GlobalSettings *KX_KetsjiEngine::GetGlobalSettings()
{
	return &m_globalsettings;
}
