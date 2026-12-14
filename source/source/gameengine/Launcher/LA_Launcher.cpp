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
 * Contributor(s): Tristan Porteries.
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file gameengine/Launcher/LA_Launcher.cpp
 *  \ingroup launcher
 */

#ifdef WIN32
#  include <Windows.h>
#endif

#include "LA_Launcher.h"
#include "LA_SystemCommandLine.h"

#include "BKE_motion_record.h"

#include "RAS_ICanvas.h"

#include "GPG_Canvas.h"

#include "KX_KetsjiEngine.h"
#include "KX_EngineProfiler.h"
#include "KX_Scene.h"
#include "KX_Globals.h"
#include "KX_PythonInit.h"
#include "KX_PythonMotion.h"
#include "KX_PythonMain.h"
#include "KX_PyConstraintBinding.h"

#include "BL_Converter.h"
#include "BL_SceneConverter.h"
#include "BL_BlenderDataConversion.h"
#include "BL_LoadStats.h"

#include "KX_Imgui.h"
#include "KX_DebugMode.h"

#include "KX_NetworkMessageManager.h"
#include "KX_AudioManager.h"
#include "KX_NetworkManager.h"

#ifdef WITH_PYTHON
#  include "Texture.h" // For FreeAllTextures.
#endif  // WITH_PYTHON

#include "GHOST_ISystem.h"
#include "GHOST_IWindow.h"

#include "DEV_EventConsumer.h"
#include "DEV_InputDevice.h"

#include "DEV_Joystick.h"

#include "CM_Message.h"
#include "CM_Trace.h"

#include <algorithm>
#include <cstring>

#ifdef __EMSCRIPTEN__
#  include <emscripten.h>
#  include <cmath>
#endif

extern "C" {
#  include "BLF_api.h"
#  include "BLT_lang.h"
#  include "GPU_glew.h"
#  include "GPU_extensions.h"
#  include "GPU_material.h"
#  include "GPU_shader.h"

#  include "BKE_idprop.h"
#  include "BKE_sound.h"
#  include "BKE_main.h"

#  include "DNA_scene_types.h"
#  include "DNA_material_types.h"
#  include "DNA_node_types.h"
#  include "DNA_world_types.h"

#  include "BKE_node.h"
#  include "BLI_string.h"
#  include "MEM_guardedalloc.h"

#  include "wm_event_types.h"
}

#ifdef WITH_PYTHON

struct PythonMainLoopState
{
	KX_ExitInfo m_exitInfo;
	LA_Launcher *m_launcher;
};

#endif

std::atomic<bool> LA_SigTermRequested(false);

LA_Launcher::LA_Launcher(GHOST_ISystem *system, Main *maggie, Scene *scene, GlobalSettings *gs,
                         RAS_Rasterizer::StereoMode stereoMode, int samples, bool alwaysUseExpandFraming, int argc, char **argv)
	:m_serverMode(false),
	m_startSceneName(scene->id.name + 2),
	m_startScene(scene),
	m_maggie(maggie),
	m_kxStartScene(nullptr),
	m_globalSettings(gs),
	m_system(system),
	m_ketsjiEngine(nullptr),
	m_inputDevice(nullptr),
	m_eventConsumer(nullptr),
	m_canvas(nullptr),
	m_rasterizer(nullptr),
	m_converter(nullptr),
	m_imgui(nullptr),
	m_networkMessageManager(nullptr),
	m_audioManager(nullptr),
#ifdef WITH_PYTHON
	m_globalDict(nullptr),
#endif  // WITH_PYTHON
	m_alwaysUseExpandFraming(alwaysUseExpandFraming),
	m_camZoom(1.0f),
	m_samples(samples),
	m_stereoMode(stereoMode),
	m_argc(argc),
	m_argv(argv)
{
	m_pythonConsole.use = false;
}

LA_Launcher::~LA_Launcher()
{
}

#ifdef WITH_PYTHON
void LA_Launcher::SetPythonGlobalDict(PyObject *globalDict)
{
	m_globalDict = globalDict;
}
#endif  // WITH_PYTHON

GlobalSettings *LA_Launcher::GetGlobalSettings()
{
	return m_ketsjiEngine->GetGlobalSettings();
}

/// Shader warm-up (first start on a GPU/driver): one still screen while every scene is converted.
static void DrawWarmUpScreen(RAS_ICanvas *canvas)
{
	const int width = canvas->GetWidth();
	const int height = canvas->GetHeight();
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDrawBuffer(GL_BACK);
	glViewport(0, 0, width, height);
	glDisable(GL_SCISSOR_TEST);
	glClearColor(0.05f, 0.05f, 0.06f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
#ifdef WITH_GL_PROFILE_COMPAT
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, width, 0, height, -100, 100);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	const char *lang = BLT_lang_get();
	const char *text = "Preparing shaders for this graphics card (first start only)...";
	if (lang && strncmp(lang, "pt", 2) == 0) {
		text = "Preparando os shaders para esta placa de vídeo (só na primeira vez)...";
	}
	else if (lang && strncmp(lang, "es", 2) == 0) {
		text = "Preparando los shaders para esta tarjeta gráfica (solo la primera vez)...";
	}
	else if (lang && strncmp(lang, "ru", 2) == 0) {
		text = "Подготовка шейдеров для этой видеокарты (только при первом запуске)...";
	}
	const int size = std::max(12, height / 40);
	BLF_size(blf_mono_font, size, 72);
	const float textWidth = BLF_width(blf_mono_font, text, strlen(text));
	glColor4f(0.85f, 0.85f, 0.85f, 1.0f);
	BLF_position(blf_mono_font, (width - textWidth) * 0.5f, height * 0.5f, 0.0f);
	BLF_draw(blf_mono_font, text, strlen(text));
	glDisable(GL_BLEND);
#endif
	canvas->SwapBuffers();
}

#if defined(WITH_GL_PROFILE_COMPAT) && !defined(__EMSCRIPTEN__)
static void DrawLoadingText(const char *text, int size, float center, float y)
{
	BLF_size(blf_mono_font, size, 72);
	const float width = BLF_width(blf_mono_font, text, strlen(text));
	BLF_position(blf_mono_font, center - width * 0.5f, y, 0.0f);
	BLF_draw(blf_mono_font, text, strlen(text));
}

static void FillLoadingRect(int x, int y, int width, int height, float gray)
{
	glScissor(x, y, width, height);
	glClearColor(gray, gray, gray, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
}

/** "Please Wait" screen with a progress bar, drawn in the middle of the scene conversion: every GL state
 * it changes is restored, the converter must not notice it. */
static void DrawLoadingScreen(RAS_ICanvas *canvas, float progress)
{
	const int width = canvas->GetWidth();
	const int height = canvas->GetHeight();

	const char *lang = BLT_lang_get();
	const char *title = "Please Wait";
	const char *text = "Loading scene...";
	if (lang && strncmp(lang, "pt", 2) == 0) {
		title = "Aguarde";
		text = "Carregando a cena...";
	}
	else if (lang && strncmp(lang, "es", 2) == 0) {
		title = "Espere";
		text = "Cargando la escena...";
	}
	else if (lang && strncmp(lang, "ru", 2) == 0) {
		title = "Подождите";
		text = "Загрузка сцены...";
	}

	GLint drawFramebuffer, readFramebuffer, program;
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer);
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
	glGetIntegerv(GL_CURRENT_PROGRAM, &program);
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(0, width, 0, height, -100, 100);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glUseProgram(0);
	glDrawBuffer(GL_BACK);
	glViewport(0, 0, width, height);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_LIGHTING);
	glClearColor(0.05f, 0.05f, 0.06f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	const int barWidth = width * 2 / 5;
	const int barHeight = std::max(4, height / 90);
	const int barX = (width - barWidth) / 2;
	const int barY = height / 2 - barHeight * 4;
	glEnable(GL_SCISSOR_TEST);
	FillLoadingRect(barX, barY, barWidth, barHeight, 0.2f);
	FillLoadingRect(barX, barY, (int)(barWidth * std::min(std::max(progress, 0.0f), 1.0f)), barHeight, 0.85f);
	glDisable(GL_SCISSOR_TEST);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(0.9f, 0.9f, 0.9f, 1.0f);
	const int size = std::max(12, height / 40);
	DrawLoadingText(title, size * 3 / 2, width * 0.5f, height * 0.5f + size * 1.8f);
	DrawLoadingText(text, size, width * 0.5f, height * 0.5f);

	canvas->SwapBuffers();

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glPopClientAttrib();
	glUseProgram(program);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFramebuffer);
	glBindFramebuffer(GL_READ_FRAMEBUFFER, readFramebuffer);
	glPopAttrib();
}
#endif

/// Scene property ae_loading_screen (Render > System), on when the scene never saved it.
static bool LA_SceneLoadingScreen(Scene *scene)
{
	IDProperty *group = IDP_GetProperties(&scene->id, false);
	IDProperty *prop = group ? IDP_GetPropertyFromGroup(group, "ae_loading_screen") : nullptr;
	return !prop || prop->type != IDP_INT || IDP_Int(prop) != 0;
}

/* The SSR filter reads the compact G-buffer (GBUFF0). Scene FX > SSR creates that attachment
 * in its RNA update, but the World "Screen Space Reflections" node does not, so a scene that
 * enables SSR only through the node had no G-buffer and nothing reflected. Create it here,
 * before materials are compiled, when the node is present with Enable on. */
static void LA_EnsureWorldSSRGbuffer(Scene *scene)
{
	World *world = scene ? scene->world : nullptr;
	if (!world || !world->use_nodes || !world->nodetree) {
		return;
	}
	bool enabled = false;
	for (bNode *node = (bNode *)world->nodetree->nodes.first; node && !enabled; node = node->next) {
		if (node->type != SH_NODE_WORLD_SSR_FX) {
			continue;
		}
		for (bNodeSocket *sock = (bNodeSocket *)node->inputs.first; sock; sock = sock->next) {
			if (STREQ(sock->name, "Enable") && sock->type == SOCK_BOOLEAN && sock->default_value) {
				enabled = ((bNodeSocketValueBoolean *)sock->default_value)->value != 0;
				break;
			}
		}
	}
	if (!enabled) {
		return;
	}
	GameData &gm = scene->gm;
	for (unsigned short i = 0; i < GAME_ATTACHMENT_COUNT; ++i) {
		if (gm.attachments[i] && gm.attachments[i]->type == GAME_ATTACHMENT_GBUFF0) {
			return;
		}
	}
	/* Same slot and format as rna_SCENEFXSettings_ssr_fx_update. */
	if (!gm.attachments[0]) {
		RenderAttachment *attach = (RenderAttachment *)MEM_callocN(sizeof(RenderAttachment), "RenderAttachment");
		attach->type = GAME_ATTACHMENT_GBUFF0;
		attach->size = 3;
		attach->hdr = GAME_HDR_HALF_FLOAT;
		BLI_strncpy(attach->name, "Attachment", MAX_NAME);
		gm.attachments[0] = attach;
	}
	else {
		CM_Warning("World SSR node is on but attachment slot 1 is busy; SSR needs a Gbuff0 attachment");
	}
}

void LA_Launcher::InitEngine()
{
	/* setGLSLMaterialSetting("tessellation") of a previous run does not survive a restart. */
	GPU_tessellation_set_runtime(true);
	LA_EnsureWorldSSRGbuffer(m_startScene);
	// Get and set the preferences.
	SYS_SystemHandle syshandle = SYS_GetSystem();

	const GameData& gm = m_startScene->gm;
	// The editor writes these from the scene before starting; the standalone runtime only
	// gets -g options, so fall back to the scene flags (as the editor does). Debug mode
	// (on by default in every scene) and the console stay opt-in for exported games.
	bool properties = (SYS_GetCommandLineInt(syshandle, "show_properties", (gm.flag & GAME_SHOW_DEBUG_PROPS)) != 0);
	bool profile = (SYS_GetCommandLineInt(syshandle, "show_profile", (gm.flag & GAME_SHOW_FRAMERATE)) != 0);
	bool debugMode = (SYS_GetCommandLineInt(syshandle, "show_debug_mode", 0) != 0);
	bool showConsole = (SYS_GetCommandLineInt(syshandle, "show_console", 0) != 0);
	bool ignoreExitKey = (SYS_GetCommandLineInt(syshandle, "ignore_exit_key", (gm.flag & GAME_PLAYER_IGNORE_EXIT_KEY)) != 0);

	bool showPhysics = (gm.flag & GAME_SHOW_PHYSICS);
	SYS_WriteCommandLineInt(syshandle, "show_physics", showPhysics);

	// WARNING: Fixed time is the opposite of fixed framerate.
	bool fixed_framerate = (SYS_GetCommandLineInt(syshandle, "fixedtime", (gm.flag & GAME_ENABLE_ALL_FRAMES)) == 0);
	bool frameRate = (SYS_GetCommandLineInt(syshandle, "show_framerate", (gm.flag & GAME_SHOW_FRAMERATE)) != 0) ||
	                 (gm.lodflag & SCE_SHOW_FPS_COUNTER);
	bool renderQueries = (SYS_GetCommandLineInt(syshandle, "show_render_queries", (gm.flag & GAME_SHOW_RENDER_QUERIES)) != 0);
	short showBoundingBox = SYS_GetCommandLineInt(syshandle, "show_bounding_box", gm.showBoundingBox);
	short showArmatures = SYS_GetCommandLineInt(syshandle, "show_armatures", gm.showArmatures);
	short showCameraFrustum = SYS_GetCommandLineInt(syshandle, "show_camera_frustum", gm.showCameraFrustum);
	short showShadowFrustum = SYS_GetCommandLineInt(syshandle, "show_shadow_frustum", gm.showShadowFrustum);
	bool nodepwarnings = (SYS_GetCommandLineInt(syshandle, "ignore_deprecation_warnings", 1) != 0);
	bool restrictAnimFPS = (gm.flag & GAME_RESTRICT_ANIM_UPDATES) != 0;

	const KX_KetsjiEngine::FlagType flags = (KX_KetsjiEngine::FlagType)
	                                        ((fixed_framerate ? KX_KetsjiEngine::FIXED_FRAMERATE : 0) |
	                                         (frameRate ? KX_KetsjiEngine::SHOW_FRAMERATE : 0) |
	                                         (renderQueries ? KX_KetsjiEngine::SHOW_RENDER_QUERIES : 0) |
	                                         (restrictAnimFPS ? KX_KetsjiEngine::RESTRICT_ANIMATION : 0) |
	                                         (properties ? KX_KetsjiEngine::SHOW_DEBUG_PROPERTIES : 0) |
	                                         (profile ? KX_KetsjiEngine::SHOW_PROFILE : 0) |
											 (debugMode ? KX_KetsjiEngine::SHOW_DEBUG_MODE : 0) |
											 (ignoreExitKey ? KX_KetsjiEngine::IGNORE_EXIT_KEY : 0));

	// Setup python console keys used as shortcut.
	for (unsigned short i = 0; i < 4; ++i) {
		if (gm.pythonkeys[i] != EVENT_NONE) {
			m_pythonConsole.keys.push_back(BL_ConvertKeyCode(gm.pythonkeys[i]));
		}
	}
	m_pythonConsole.use = (gm.flag & GAME_PYTHON_CONSOLE);

	// Game Trace: which GPU and driver drew the session (hybrid laptops may pick either one).
	if (CM_TraceModules()) {
		const char *vendor = (const char *)glGetString(GL_VENDOR);
		const char *renderer = (const char *)glGetString(GL_RENDERER);
		const char *version = (const char *)glGetString(GL_VERSION);
		CM_TraceEvent("gpu", "\"vendor\":" + CM_TraceStr(vendor ? vendor : "") + ",\"renderer\":" +
		              CM_TraceStr(renderer ? renderer : "") + ",\"version\":" + CM_TraceStr(version ? version : ""));
	}

	// Before any material is converted: the game's shaders take fixed values as uniforms.
	GPU_material_uniform_values_set(gm.flag & GAME_FAST_SHADER_LOAD);
	GPU_material_lamp_values_live_set(false);

	m_rasterizer = new RAS_Rasterizer();

	// Stereo parameters - Eye Separation from the UI - stereomode from the command-line/UI
	m_rasterizer->SetStereoMode(m_stereoMode);
	float eyeSeparation = m_startScene->gm.eyeseparation;
	if ((m_startScene->gm.flag & (GAME_VR_HEAD_TRACKING | GAME_VR_LENS_DISTORTION)) && eyeSeparation == 0.10f) {
		// The untouched default (0.10) is wider than the human average, use the IPD of a VR headset.
		eyeSeparation = 0.064f;
	}
	m_rasterizer->SetEyeSeparation(eyeSeparation);
	{
		const GameData &vrgm = m_startScene->gm;
		m_rasterizer->SetVRLensStrength(vrgm.vr_lens_strength > 0 ? vrgm.vr_lens_strength / 100.0f : 0.3f);
		KX_PythonMotion::SetDefaultSmoothing(vrgm.vr_head_smoothing > 0 ? vrgm.vr_head_smoothing / 1000.0f : 0.04f);
		KX_PythonMotion::SetDefaultRecenterTime(vrgm.vr_recenter_time / 1000.0f);
	}
	m_rasterizer->SetDrawingMode(GetRasterizerDrawMode());

	// Copy current anisotropic level to restore it at the game end.
	m_savedData.anisotropic = m_rasterizer->GetAnisotropicFiltering();
	// Copy current mipmap mode to restore at the game end.
	m_savedData.mipmap = m_rasterizer->GetMipmapping();
	// Copy current texture quality to restore at the game end.
	m_savedData.textureQuality = m_rasterizer->GetTextureQuality();

	static RAS_Rasterizer::HdrType hdrTable[] = {
		RAS_Rasterizer::RAS_HDR_NONE, // GAME_HDR_NONE
		RAS_Rasterizer::RAS_HDR_HALF_FLOAT, // GAME_HDR_HALF_FLOAT
		RAS_Rasterizer::RAS_HDR_FULL_FLOAT // GAME_HDR_FULL_FLOAT
	};

	RAS_OffScreen::AttachmentList attachments;
	attachments.push_back({4, hdrTable[gm.hdr]});
	const int ssgiSlot = GPU_material_ssgi_slot(m_startScene);
	/* TAA motion target (GPU_material_velocity_slot): materials write there by index. */
	GPU_material_velocity_layout_set(0);
	const int velocitySlot = GPU_material_velocity_layout_slot(m_startScene);
	int userSlots = 0;
	for (unsigned short i = 0; i < 7; ++i) {
		if (gm.attachments[i]) {
			userSlots = i + 1;
		}
	}
	if (const char *reason = GPU_material_ssgi_disabled_reason(m_startScene)) {
		CM_Warning("Native SSGI is on but disabled: " << reason);
	}
	for (unsigned short i = 0; i < 7; ++i) {
		RenderAttachment *attach = gm.attachments[i];
		if (attach) {
			attachments.push_back({(unsigned short)attach->size, hdrTable[attach->hdr]});
		}
        else if ((ssgiSlot || velocitySlot) && i < userSlots) {
            /* Keep shader output indices aligned when user attachment slots contain holes. */
            attachments.push_back({4, RAS_Rasterizer::RAS_HDR_HALF_FLOAT});
        }
	}
    if (ssgiSlot) {
        /* Normal and albedo are normalized data, so RGBA8 is sufficient. Keep only direct
         * radiance and the pre-display scene color in half float; they can exceed 1.0. */
        attachments.push_back({4, RAS_Rasterizer::RAS_HDR_NONE});
        attachments.push_back({4, RAS_Rasterizer::RAS_HDR_NONE});
        attachments.push_back({4, RAS_Rasterizer::RAS_HDR_HALF_FLOAT});
        attachments.push_back({4, RAS_Rasterizer::RAS_HDR_HALF_FLOAT});
    }
	if (velocitySlot && (int)attachments.size() == velocitySlot) {
		/* World space offset in half float, alpha 1 where a surface wrote its motion. */
		attachments.push_back({4, RAS_Rasterizer::RAS_HDR_HALF_FLOAT});
		GPU_material_velocity_layout_set(velocitySlot);
	}
	else if (velocitySlot) {
		CM_Warning("TAA motion target skipped: attachment " << velocitySlot << " expected, " << attachments.size() << " present");
	}

	// Materiais com blend "Alpha Blend Hashed" (GPU_BLEND_ALPHA_TO_COVERAGE) caem para um
	// dither por shader (gpu_material.c, shade_dither) quando gm.aasamples <= 1, em vez de
	// usar alpha-to-coverage real via MSAA. Alguns drivers (ex.: NVIDIA proprietario) honram
	// literalmente "0 amostras" pedidas e entregam framebuffer single-sample, expondo esse
	// dither cru como ruido tipo "chiado de TV" -- o Mesa/Intel mascara isso por padrao mesmo
	// sem pedido explicito. Forcamos um minimo aqui para sempre passar pelo caminho de
	// alpha-to-coverage real, independente do valor configurado na cena e da GPU/driver.
	if (m_startScene->gm.aasamples <= 1) {
		m_startScene->gm.aasamples = 2;
	}

	// Create the canvas, rasterizer and rendertools.
	int AAsamples = (m_startScene->gm.aasamples > 1) ? m_startScene->gm.aasamples : 0;
	m_canvas = CreateCanvas(m_rasterizer, attachments, AAsamples);

	static const RAS_ICanvas::SwapControl swapControlTable[] = {
		RAS_ICanvas::VSYNC_ON, // VSYNC_ON
		RAS_ICanvas::VSYNC_OFF, // VSYNC_OFF
		RAS_ICanvas::VSYNC_ADAPTIVE // VSYNC_ADAPTIVE
	};

	m_canvas->SetSwapControl(swapControlTable[gm.vsync]);

	// m_samples foi lido da cena antes do minimo acima (0 com "AA Samples: Off"). Com 0, o
	// proximo UpdateOffScreens() (resize, setWindowSize/setFullScreen, escala dinamica) refaria
	// o framebuffer sem MSAA, mas os materiais ja compilaram sem o dither: folhagem "Alpha Blend
	// Hashed" vira silhueta solida (alpha test em U.glalphaclip ~0.004).
	m_canvas->SetSamples((m_samples > 1) ? m_samples : AAsamples);

	// Create the inputdevices.
	m_inputDevice = new DEV_InputDevice();
	m_eventConsumer = new DEV_EventConsumer(m_system, m_inputDevice, m_canvas);
	m_system->addEventConsumer(m_eventConsumer);

	// Create the Dear ImGui (Graphical User interface).
	m_imgui = new KX_Imgui();

	// Create the Debug Mode.
	m_debugMode = new KX_DebugMode();
	m_debugMode->SetShowConsole(showConsole);

	m_networkMessageManager = new KX_NetworkMessageManager();
	m_audioManager = new KX_AudioManager(!m_serverMode);

	// Create the ketsjiengine.
	m_ketsjiEngine = new KX_KetsjiEngine();
	KX_SetActiveEngine(m_ketsjiEngine);

	// Set the devices.
	m_ketsjiEngine->SetInputDevice(m_inputDevice);
	m_ketsjiEngine->SetCanvas(m_canvas);
	m_ketsjiEngine->SetRasterizer(m_rasterizer);
	m_ketsjiEngine->SetImgui(m_imgui);
	m_ketsjiEngine->SetDebugMode(m_debugMode);
	m_ketsjiEngine->SetNetworkMessageManager(m_networkMessageManager);
	m_ketsjiEngine->SetAudioManager(m_audioManager);

	DEV_Joystick::Init();

	m_ketsjiEngine->SetExitKey(BL_ConvertKeyCode(gm.exitkey));
#ifdef WITH_PYTHON
	EXP_Value::SetDeprecationWarnings(nodepwarnings);
#else
	(void)nodepwarnings;
#endif

	m_ketsjiEngine->SetFlag(flags, true);
	m_ketsjiEngine->SetRender(true);
	if (m_serverMode) {
		m_ketsjiEngine->SetServerMode(true);
		CM_Message("headless server (--server): rendering and audio are off");
	}
	m_ketsjiEngine->SetShowBoundingBox((KX_DebugOption)showBoundingBox);
	m_ketsjiEngine->SetShowArmatures((KX_DebugOption)showArmatures);
	m_ketsjiEngine->SetShowCameraFrustum((KX_DebugOption)showCameraFrustum);
	m_ketsjiEngine->SetShowShadowFrustum((KX_DebugOption)showShadowFrustum);

	m_ketsjiEngine->SetTicRate(gm.ticrate);
	m_ketsjiEngine->SetMaxLogicFrame(gm.maxlogicstep);
	m_ketsjiEngine->SetMaxPhysicsFrame(gm.maxphystep);
	m_ketsjiEngine->SetShadowCulling(gm.shadowCulling);
	m_ketsjiEngine->SetDynamicResolution(gm.useDynamicResolution != 0,
	                                     gm.dynamicResolutionTargetFPS,
	                                     gm.dynamicResolutionMinScale,
	                                     gm.dynamicResolutionMaxScale,
	                                     gm.dynamicResolutionStep);
	m_ketsjiEngine->SetTimeScale(gm.timeScale);
	// "-g unlimited_fps = 1" overrides the scene option, like fixed_timestep below.
	m_ketsjiEngine->SetUnlimitedFrameRate(
	        SYS_GetCommandLineInt(syshandle, "unlimited_fps", (gm.lodflag & SCE_UNLIMITED_FPS) != 0) != 0);
	// "-g fixed_timestep = 1" overrides the scene option, to test a game without saving it.
	m_ketsjiEngine->SetUseFixedTimestep(
	        SYS_GetCommandLineInt(syshandle, "fixed_timestep", (gm.flag & GAME_USE_FIXED_TIMESTEP) != 0) != 0);

	// Set the global settings (carried over if restart/load new files).
	m_ketsjiEngine->SetGlobalSettings(m_globalSettings);

	InitCamera();

#ifdef WITH_PYTHON
	KX_SetMainPath(std::string(m_maggie->name));
	// Some python things.
	initGamePython(m_maggie, m_globalDict);
#endif  // WITH_PYTHON

	/* GPU and driver in the log before the scene loads: a driver crash while converting or warming up
	 * shaders (old Intel HD, for example) used to leave a log without them. */
	m_rasterizer->PrintHardwareInfo(false);

	// Create a scene converter, create and convert the stratingscene.
	m_converter = new BL_Converter(m_maggie, m_ketsjiEngine, m_alwaysUseExpandFraming, m_camZoom);
	m_ketsjiEngine->SetConverter(m_converter);
	/* Shader warm-up without a restart: the start scene converts as the game converts it (its loading screen
	 * included) and the shaders it compiles go to the cache after the first frame; the game goes on. Objects it
	 * loads on demand compile when converted, once, and join the cache on quit. The restart (whole scene
	 * converted, then loaded again) stays for files the game LibLoads (<game>.warmup) and with
	 * RANGE_WARMUP_RESTART=1. */
	bool warmUpInPlace = false;
	/* not while the Cook button runs (ANASTACIO_COOK): it converts everything and quits */
	if (BL_ShaderWarmUp() && !getenv("ANASTACIO_COOK") && !getenv("RANGE_WARMUP_RESTART") &&
	    !m_converter->HasWarmUpLibraries(m_startScene))
	{
		warmUpInPlace = true;
		BL_SetShaderWarmUp(false);
		CM_Message("[Cooked] shader warm-up while the start scene loads: no restart");
	}
	/* In place too: the window stands still for the whole first compile, and without a notice it looks hung. */
	if (!m_serverMode && (BL_ShaderWarmUp() || warmUpInPlace)) {
		/* The embedded game draws on the editor window: make it current and show the notice in both buffers. */
		m_canvas->BeginDraw();
		DrawWarmUpScreen(m_canvas);
		DrawWarmUpScreen(m_canvas);
		glFinish();
	}

	/* Game Library first: the start scene's Add Object actuators then find their models there. */
	if (!BL_CookAll()) {
		m_converter->ConvertGameLibrary();
	}

	const double sceneLoadStart = PIL_check_seconds_timer();
	m_kxStartScene = m_ketsjiEngine->CreateScene(m_startScene);

	KX_SetActiveScene(m_kxStartScene);

#ifdef WITH_AUDASPACE
	// Initialize 3D Audio Settings.
	AUD_Device *device = BKE_sound_get_device();
#  ifdef __EMSCRIPTEN__
	// No Web o indice do dispositivo muda e, se o SDL falhar, cai no None (sem I3DDevice): pular evita desreferenciar nulo.
	if (false) {
#  else
	if (U.audiodevice != 3) { // Hardcoded, Currently 3 is None Device.
#  endif
		AUD_Device_setSpeedOfSound(device, m_startScene->audio.speed_of_sound);
		AUD_Device_setDopplerFactor(device, m_startScene->audio.doppler_factor);
		AUD_Device_setDistanceModel(device, AUD_DistanceModel(m_startScene->audio.distance_model));
	}
#endif  // WITH_AUDASPACE

	// Convert scene data.
#if defined(WITH_GL_PROFILE_COMPAT) && !defined(__EMSCRIPTEN__)
	// Not while cooking: the warm-up has its own still screen.
	if (UseLoadingScreen() && !m_serverMode && !BL_CookAll() && LA_SceneLoadingScreen(m_startScene) &&
	    SYS_GetCommandLineInt(syshandle, "loading_screen", 1) != 0)
	{
		double lastDraw = PIL_check_seconds_timer();
		DrawLoadingScreen(m_canvas, 0.0f);
		m_converter->SetLoadProgressCallback([this, lastDraw](float progress) mutable {
			const double now = PIL_check_seconds_timer();
			// Redraw at 10 Hz at most: a swap can wait for the vertical sync.
			if (now - lastDraw >= 0.1) {
				lastDraw = now;
				DrawLoadingScreen(m_canvas, progress);
			}
		});
	}
#endif
	m_converter->ConvertScene(m_kxStartScene);
	m_converter->SetLoadProgressCallback(nullptr);
	m_converter->ConvertCustomMouseCursor(m_kxStartScene, gm.cursorimage_path);

	BL_LoadLog::Add(m_kxStartScene->GetName(), "start scene total", PIL_check_seconds_timer() - sceneLoadStart, "", true);
	m_ketsjiEngine->AddScene(m_kxStartScene);
	m_kxStartScene->Release();

	if (warmUpInPlace) {
		/* The other scenes still go through the warm-up (all their objects, then removed). */
		BL_SetShaderWarmUp(true);
		for (Scene *sce = (Scene *)m_maggie->scene.first; sce; sce = (Scene *)sce->id.next) {
			if (sce != m_startScene) {
				KX_Scene *kxscene = m_ketsjiEngine->CreateScene(sce);
				m_converter->ConvertScene(kxscene);
				const std::vector<Main *> libraries = m_converter->WarmUpLibraries(kxscene);
				m_converter->RemoveScene(kxscene);
				m_converter->FreeWarmUpLibraries(libraries);
			}
		}
		BL_SetShaderWarmUp(false);
		KX_SetActiveScene(m_kxStartScene);
		m_finishWarmUp = true;
	}
	/* Cook button: every other scene is converted once too (with all its objects, see BL_ObjectConverted())
	 * so their shapes go to the cooked file; EngineNextFrame() then draws one frame (shaders) and quits: no logic runs. */
	else if (BL_CookAll()) {
		/* Files the game LibLoads later (<game>.warmup) join their scene here so their shaders are
		 * compiled with its lights. The start scene goes last and keeps them until the quit/restart that
		 * follows: a file is opened once at a time, so the other scenes load and free theirs first. */
		for (Scene *sce = (Scene *)m_maggie->scene.first; sce; sce = (Scene *)sce->id.next) {
			if (sce != m_startScene) {
				KX_Scene *kxscene = m_ketsjiEngine->CreateScene(sce);
				m_converter->ConvertScene(kxscene);
				const std::vector<Main *> libraries = m_converter->WarmUpLibraries(kxscene);
				m_converter->RemoveScene(kxscene);
				m_converter->FreeWarmUpLibraries(libraries);
			}
		}
		m_converter->WarmUpLibraries(m_kxStartScene);
		KX_SetActiveScene(m_kxStartScene);
		m_kxStartScene->Suspend();
	}

	m_rasterizer->Init();
	m_imgui->Init(m_inputDevice);

	m_ketsjiEngine->StartEngine();

	// Init Canvas.
	m_canvas->Init();
	if (gm.flag & GAME_SHOW_MOUSE) {
		m_canvas->SetMouseState(RAS_ICanvas::MOUSE_NORMAL);
	}
	else {
		m_canvas->SetMouseState(RAS_ICanvas::MOUSE_INVISIBLE);
	}

	/* Set the animation playback rate for ipo's and actions the
	 * framerate below should patch with FPS macro defined in blendef.h
	 * Could be in StartEngine set the framerate, we need the scene to do this.
	 */
	Scene *scene = m_kxStartScene->GetBlenderScene(); // needed for macro
	m_ketsjiEngine->SetAnimFrameRate(FPS);

	/* Multiplayer: the Network panel of the scene (Host, Client, Dedicated) opens the session when the game
	 * starts; scripts can still call Range.network later. Offline scenes never create the manager. */
	if (scene->gm.network.mode != NET_MODE_OFFLINE) {
		m_ketsjiEngine->GetOrCreateNetworkManager()->StartFromScene(m_kxStartScene);
	}
}


void LA_Launcher::ExitEngine()
{
	// Editor materials compiled after the game must not write the TAA motion output.
	GPU_material_velocity_layout_set(0);

#ifdef WITH_PYTHON
	Texture::FreeAllTextures(nullptr);
#endif  // WITH_PYTHON

	/* StopEngine() must run before DEV_Joystick::Close(): it tears down the
	 * ImGui SDL backend (KX_ImGui_Impl_Inputs_Shutdown), which closes its own
	 * SDL_GameController handle. If DEV_Joystick::Close() already called
	 * SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER) by then, that handle is
	 * invalid and SDL_GameControllerClose() on it crashes - only reproducible
	 * with a physical controller connected, since that's the only time
	 * ImGui's backend has opened a GameController at all. */
	m_ketsjiEngine->StopEngine();
	DEV_Joystick::Close();

	// Set anisotropic settign back to its original value.
	m_rasterizer->SetAnisotropicFiltering(m_savedData.anisotropic);
	// Set mipmap setting back to its original value.
	m_rasterizer->SetMipmapping(m_savedData.mipmap);
	// Set texture quality back (reloads the textures only if the game changed it).
	m_rasterizer->SetTextureQuality(m_savedData.textureQuality);

	if (m_converter) {
		// After StopEngine(): the scenes that held copies of its models are gone.
		m_converter->FreeGameLibrary();
		delete m_converter;
		m_converter = nullptr;
	}
	// The editor viewport keeps compiling materials with constants.
	GPU_material_uniform_values_set(false);
	GPU_material_lamp_values_live_set(true);
	if (m_ketsjiEngine) {
		delete m_ketsjiEngine;
		m_ketsjiEngine = nullptr;
	}
	if (m_inputDevice) {
		delete m_inputDevice;
		m_inputDevice = nullptr;
	}
	if (m_eventConsumer) {
		m_system->removeEventConsumer(m_eventConsumer);
		delete m_eventConsumer;
		m_eventConsumer = nullptr;
	}
	if (m_rasterizer) {
		delete m_rasterizer;
		m_rasterizer = nullptr;
	}
	if (m_canvas) {
		delete m_canvas;
		m_canvas = nullptr;
	}
	if (m_imgui) {
		delete m_imgui;
		m_imgui = nullptr;
	}
	if (m_debugMode) {
		delete m_debugMode;
		m_debugMode = nullptr;
	}
	if (m_networkMessageManager) {
		delete m_networkMessageManager;
		m_networkMessageManager = nullptr;
	}
	if (m_audioManager) {
		delete m_audioManager;
		m_audioManager = nullptr;
	}

	// Call this after we're sure nothing needs Python anymore (e.g., destructors).
	exitGamePython();

#ifdef WITH_AUDASPACE
	// Stop all remaining playing sounds.
	AUD_Device_stopAll(BKE_sound_get_device());
#endif  // WITH_AUDASPACE
}

#ifdef WITH_PYTHON

void LA_Launcher::HandlePythonConsole()
{
#ifndef WITH_GAMEENGINE_SECURITY
	if (!m_pythonConsole.use) {
		return;
	}

	for (unsigned short i = 0, size = m_pythonConsole.keys.size(); i < size; ++i) {
		if (!m_inputDevice->GetInput(m_pythonConsole.keys[i]).Find(SCA_InputEvent::ACTIVE)) {
			return;
		}
	}

#ifdef WIN32 // We Use this function to avoid Blender window freeze when we launch python console from Windows.
	DisableProcessWindowsGhosting();
#endif

	// Pop the console window for windows.
	m_system->toggleConsole(1);

	createPythonConsole();

	// Hide the console window for windows.
	m_system->toggleConsole(0);

	// Set the game engine windows on top of all other and active.
	SetWindowOrder(1);


	/* As we show the console, the release events of the shortcut keys can be not handled by the engine.
	 * We simulate they them.
	 */
	for (unsigned short i = 0, size = m_pythonConsole.keys.size(); i < size; ++i) {
		m_inputDevice->ConvertEvent(m_pythonConsole.keys[i], 0, 0);
	}
#endif
}

int LA_Launcher::PythonEngineNextFrame(void *state)
{
	PythonMainLoopState *pstate = (PythonMainLoopState *)state;
	pstate->m_exitInfo = pstate->m_launcher->EngineNextFrame();
	if (pstate->m_exitInfo.m_code == KX_ExitInfo::NO_REQUEST) {
		return 0;
	}
	else {
		CM_Error("Exit code " << (int)pstate->m_exitInfo.m_code << ": " << pstate->m_exitInfo.m_fileName);
		return 1;
	}
}

#endif

void LA_Launcher::RenderEngine()
{
	// Render the frame.
	m_ketsjiEngine->Render();
}

#ifdef WITH_PYTHON

bool LA_Launcher::GetPythonMainLoopCode(std::string& pythonCode, std::string& pythonFileName)
{
	pythonFileName = KX_GetPythonMain(m_startScene);
	if (pythonFileName.empty()) {
		return false;
	}

	pythonCode = KX_GetPythonCode(m_maggie, pythonFileName);
	if (pythonCode.empty()) {
		CM_Error("cannot yield control to Python: no Python text data block named '" << pythonFileName << "'");
		return false;
	}
	return true;
}

void LA_Launcher::RunPythonMainLoop(const std::string& pythonCode)
{
	PyRun_SimpleString(pythonCode.c_str());
}

#endif  // WITH_PYTHON

#ifdef __EMSCRIPTEN__
std::function<void(const KX_ExitInfo&)> LA_Launcher::s_webNextGame;
bool LA_Launcher::s_webLoopRunning = false;
bool LA_Launcher::s_webLoopStarted = false;

void LA_Launcher::SetWebNextGame(std::function<void(const KX_ExitInfo&)> nextGame)
{
	s_webNextGame = std::move(nextGame);
}

bool LA_Launcher::WebLoopRunning()
{
	return s_webLoopRunning;
}
#endif  // __EMSCRIPTEN__

KX_ExitInfo LA_Launcher::EngineNextFrame()
{
#ifdef WITH_PYTHON
	// Check if we can create a python console debugging.
	HandlePythonConsole();
#endif
	// Kick the engine.
	bool renderFrame = m_ketsjiEngine->NextFrame();

	// First check if we want to exit.
	KX_ExitInfo exitInfo = m_ketsjiEngine->GetExitInfo();

	// A SIGTERM (e.g. an orchestrator stopping a `--server` dedicated process) requests the
	// same clean shutdown as closing the window, checked once per frame since the signal
	// handler itself only sets this flag (async-signal-safe).
	if (exitInfo.m_code == KX_ExitInfo::NO_REQUEST && LA_SigTermRequested.load()) {
		exitInfo.m_code = KX_ExitInfo::OUTSIDE;
	}

	// Cook button: the start scene is suspended (no logic); one frame is drawn for its shaders, then quit.
	const bool cooking = BL_CookAll();
	if (exitInfo.m_code == KX_ExitInfo::NO_REQUEST) {
		if (renderFrame || cooking || m_finishWarmUp) {
			RANGE_PROFILE_SCOPE("launcher.render");
			RenderEngine();
		}
		/* Warm-up kept as the game: the first frame compiled the shaders drawing needs (filters, shadows). */
		if (m_finishWarmUp) {
			m_finishWarmUp = false;
			m_converter->FinishShaderWarmUp();
		}
	}
	if (cooking) {
		// Shader warm-up: the game starts again, now loading every shader from the cache.
		m_ketsjiEngine->RequestExit(BL_ShaderWarmUp() ? KX_ExitInfo::RESTART_GAME : KX_ExitInfo::QUIT_GAME);
		exitInfo = m_ketsjiEngine->GetExitInfo();
	}

	{
		RANGE_PROFILE_SCOPE("launcher.events");
		m_system->processEvents(false);
		m_system->dispatchEvents();
	}
	// Teclas do controle na tela (Web) entram depois das do teclado, no mesmo ponto do quadro.
	m_inputDevice->PollVirtualKeys();

	SCA_IInputDevice::SCA_EnumInputs exitKey = m_ketsjiEngine->GetExitKey();
	/* Rec Play: a key of its own, since a sensor on the exit key blocks it and loses the way out. */
	if (BKE_motion_record_is_active() && m_inputDevice->GetInput(SCA_IInputDevice::F10KEY).Find(SCA_InputEvent::ACTIVE)) {
		m_inputDevice->ConvertEvent(SCA_IInputDevice::F10KEY, 0, 0);
		exitInfo.m_code = KX_ExitInfo::BLENDER_ESC;
	}
	else if (BKE_motion_record_countdown() > 0.0 && m_inputDevice->GetInput(SCA_IInputDevice::ESCKEY).Find(SCA_InputEvent::ACTIVE)) {
		m_inputDevice->ConvertEvent(SCA_IInputDevice::ESCKEY, 0, 0);
		exitInfo.m_code = KX_ExitInfo::BLENDER_ESC;
	}
	else if (BKE_motion_record_time_up()) {
		exitInfo.m_code = KX_ExitInfo::BLENDER_ESC;
	}
	/* Na Web o navegador usa o ESC para sair da tela cheia (e o itch.io sugere isso): com o ESC como
	 * tecla de saída o jogo encerrava junto. Lá o ESC não encerra; outra tecla escolhida pelo jogo sim. */
	else if (m_inputDevice->GetInput(exitKey).Find(SCA_InputEvent::ACTIVE) &&
#ifdef __EMSCRIPTEN__
	    exitKey != SCA_IInputDevice::ESCKEY &&
#endif
	    !m_inputDevice->GetHookExitKey() && !(m_ketsjiEngine->GetFlags() & KX_KetsjiEngine::IGNORE_EXIT_KEY)) {
		m_inputDevice->ConvertEvent(exitKey, 0, 0);
		exitInfo.m_code = KX_ExitInfo::BLENDER_ESC;
	}
	else if (m_inputDevice->GetInput(SCA_IInputDevice::WINCLOSE).Find(SCA_InputEvent::ACTIVE) ||
	         m_inputDevice->GetInput(SCA_IInputDevice::WINQUIT).Find(SCA_InputEvent::ACTIVE)) {
		m_inputDevice->ConvertEvent(SCA_IInputDevice::WINCLOSE, 0, 0);
		m_inputDevice->ConvertEvent(SCA_IInputDevice::WINQUIT, 0, 0);
		exitInfo.m_code = KX_ExitInfo::OUTSIDE;
	}

	return exitInfo;
}

KX_ExitInfo LA_Launcher::EngineMainLoop()
{
#ifdef WITH_PYTHON
	std::string pythonCode;
	std::string pythonFileName;
	if (GetPythonMainLoopCode(pythonCode, pythonFileName)) {
		// Set python environement variable.
		KX_SetActiveScene(m_kxStartScene);

		PythonMainLoopState state;
		state.m_launcher = this;
		pynextframestate.state = &state;
		pynextframestate.func = &PythonEngineNextFrame;

		CM_Debug("Yielding control to Python script '" << pythonFileName << "'...");
		RunPythonMainLoop(pythonCode);
		CM_Debug("Exit Python script '" << pythonFileName << "'");

		return state.m_exitInfo;
	}
	else {
		pynextframestate.state = nullptr;
		pynextframestate.func = nullptr;
#endif  // WITH_PYTHON

#ifdef __EMSCRIPTEN__
	/* O loop bloqueante abaixo trava a aba no navegador: o Emscripten não
	 * processa eventos/rAF/repaint enquanto o thread principal não devolve o
	 * controle. `emscripten_set_main_loop` registra EngineNextFrame() como
	 * callback por frame (via requestAnimationFrame) e retorna imediatamente,
	 * deixando o navegador seguir rodando. Ver docs/web-export-plan.md. */
	m_emscriptenExitInfo = KX_ExitInfo();
	s_webLoopRunning = true;
	/* So o primeiro registro "simula o laco infinito" (segura a pilha de main); os seguintes vem de
	 * dentro de um quadro e precisam retornar. */
	const bool simulateInfiniteLoop = !s_webLoopStarted;
	s_webLoopStarted = true;
	emscripten_set_main_loop_arg(
		[](void *launcher) {
			LA_Launcher *self = static_cast<LA_Launcher *>(launcher);
			/* Frame cap without waiting (KX_KetsjiEngine::WaitUntil returns at once on the Web). The
			 * screen refresh rate, measured from requestAnimationFrame, picks the pacing:
			 * - at the logic rate or below (60 Hz): every frame runs;
			 * - a multiple of it (120, 180, 240 Hz): the frames in between are skipped;
			 * - anything else (75, 90, 144, 165 Hz): every frame is drawn, logic in fixed steps with
			 *   interpolation. Skipping would give an uneven 2/3 refresh cadence or a fast game. */
			enum Pacing { PACING_EVERY, PACING_LOCKED, PACING_SKIP, PACING_INTERPOLATE };
			static double next = 0.0;
			static double lastRaf = 0.0;
			static double rafAvg = 0.0;
			static int samples = 0;
			static Pacing pacing = PACING_EVERY;
			static Pacing candidate = PACING_EVERY;
			static int candidateFrames = 0;
			const double now = emscripten_get_now();
			const double rate = self->m_ketsjiEngine->GetTicRate();
			/* Measured rAF interval (smoothed; long stalls are ignored). */
			if (lastRaf > 0.0) {
				const double dt = now - lastRaf;
				if (dt < 100.0) {
					rafAvg = (rafAvg > 0.0) ? rafAvg * 0.95 + dt * 0.05 : dt;
					++samples;
				}
			}
			lastRaf = now;
			if (rate > 0.0 && samples >= 30) {
				const double step = 1000.0 / rate;
				const double ratio = step / rafAvg; /* Screen frames per logic step. */
				const double multiple = std::floor(ratio + 0.5);
				Pacing wanted;
				if (std::fabs(ratio - 1.0) < 0.015) {
					wanted = PACING_LOCKED;
				}
				else if (ratio < 1.03) {
					wanted = PACING_EVERY;
				}
				else if (multiple >= 2.0 && std::fabs(ratio - multiple) < 0.03 * multiple) {
					wanted = PACING_SKIP;
				}
				else {
					wanted = PACING_INTERPOLATE;
				}
				/* A change has to last half a second, or a few slow frames would flip the mode. */
				candidateFrames = (wanted == candidate) ? candidateFrames + 1 : 0;
				candidate = wanted;
				if (candidateFrames >= 30) {
					pacing = wanted;
				}
			}
			const bool unlimited = self->m_ketsjiEngine->GetUnlimitedFrameRate();
			self->m_ketsjiEngine->SetBrowserPacing(!unlimited && pacing == PACING_INTERPOLATE,
			                                       pacing == PACING_LOCKED || pacing == PACING_SKIP);
			if (!unlimited && pacing == PACING_SKIP && rate > 0.0) {
				const double step = 1000.0 / rate;
				/* Half a screen interval of margin, and the phase follows the screen slowly, so the
				 * browser jitter cannot put the deadline right on top of a frame. */
				if (now < next - rafAvg * 0.5) {
					return;
				}
				next += step + (now - next) * 0.1;
				if (now - next > step) {
					next = now;
				}
			}
			else {
				next = now;
			}
			self->m_emscriptenExitInfo = self->EngineNextFrame();
			if (self->m_emscriptenExitInfo.m_code != KX_ExitInfo::NO_REQUEST) {
				emscripten_cancel_main_loop();
				s_webLoopRunning = false;
				/* Quit Game: avisa a página (index.html fecha o app no Android
				 * ou mostra "jogo encerrado" no navegador). */
				/* Qualquer saída que pare o laço (fim das cenas, Rec Play, janela) também avisa: antes só o
				 * Quit Game avisava e o resto deixava a tela congelada no último quadro. */
				if (self->m_emscriptenExitInfo.m_code != KX_ExitInfo::RESTART_GAME &&
				    self->m_emscriptenExitInfo.m_code != KX_ExitInfo::START_OTHER_GAME) {
					EM_ASM({ if (Module.onRangeQuit) Module.onRangeQuit(); });
				}
				else if (s_webNextGame) {
					/* O gancho apaga este launcher e registra o proximo: copiar antes e nao tocar em self depois. */
					const KX_ExitInfo exitInfo = self->m_emscriptenExitInfo;
					std::function<void(const KX_ExitInfo&)> nextGame = std::move(s_webNextGame);
					s_webNextGame = nullptr;
					nextGame(exitInfo);
				}
			}
		},
		this, 0, simulateInfiniteLoop);

	return m_emscriptenExitInfo;
#else
	KX_ExitInfo exitInfo;
	while (exitInfo.m_code == KX_ExitInfo::NO_REQUEST) {
		exitInfo = EngineNextFrame();
	}

	return exitInfo;
#endif  // __EMSCRIPTEN__

#ifdef WITH_PYTHON
}
#endif
}
