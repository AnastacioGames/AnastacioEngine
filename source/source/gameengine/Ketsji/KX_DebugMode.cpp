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
 * The Original Code is Copyright (C) 2022-2024 by Range Engine.
 *
 * The Original Code is: all of this file.
 *
 * ***** END GPL LICENSE BLOCK *****
 *
 */

 /** \file gameengine/Ketsji/KX_DebugMode.cpp
  *  \ingroup ketsji
  */

#ifdef WITH_BULLET
#  include "LinearMath/btIDebugDraw.h"
#endif  // WITH_BULLET

#include "KX_Camera.h"
#include "KX_DebugMode.h"
#include "RAS_DrawDebugger.h"
#include <algorithm>
#include "KX_EngineProfiler.h"
#include "KX_FrameXray.h"
#include "BLT_lang.h"
#include "KX_Globals.h"
#include "KX_KetsjiEngine.h"
#include "KX_Scene.h"
#include "BL_LoadStats.h"

#include "RAS_Query.h"
#include "RAS_Rasterizer.h"

#include "SCA_LogicManager.h"
#include "SCA_ISensor.h"
#include "SCA_IController.h"
#include "SCA_IActuator.h"

#include "BKE_motion_record.h"
#include "DNA_object_types.h"

#include "EXP_ListValue.h"

#include "PHY_IPhysicsEnvironment.h"

#include "IconsForkAwesome.h"
#include "KX_Imgui_Impl_Inputs.h"
#include "imgui_impl_opengl3.h"

bool sortProfilingObjects(KX_GameObject *A, KX_GameObject *B)
{
  KX_GameObject::DebugProfilingData dA = A->GetDebugTimeProfiling();
  KX_GameObject::DebugProfilingData dB = B->GetDebugTimeProfiling();

  float totA = dA.m_time_components + dA.m_time_animation;
  float totB = dB.m_time_components + dB.m_time_animation;

  return totA > totB;
}

KX_DebugMode::KX_DebugMode()
    : m_hideDebugMode(false),
      m_autoResize(true),
      m_history(5.0f),
      m_axisCondition(ImGuiCond_Once),
      m_axisLimit(16.0f),
      m_cameraSpeed(0.3f),
      m_profileSize(1.0f),
      m_debugPropertiesSize(1.0),
      m_AdvancedProfiling(false),
      m_ObjectProfiling_PanelSize(1.0f),
      m_sortObjectProfilingDelay(0),
      m_sortObjectProfilingDelay_time(120),
      m_advprofileTime(0.0f),
      m_graphMode(0),
      m_graphShowSleeping(true),
      m_pickSceneObject(false),
      m_showOnlyFrameRate(false),
      m_logicObject(nullptr),
	  imgui_showDebugMenuTop(true),
      imgui_showDebugPhys(false),
      imgui_showArmatures(false),
      imgui_showBoundingBox(false),
      imgui_showCameraFrustum(false),
      imgui_showShadowFrustum(false),
      imgui_showVehicleDebug(false),
      imgui_showVehicleLab(false),
      imgui_showRenderQueries(false),
      imgui_controllActiveCamera(false),
      imgui_blockInputEvents(false),
      imgui_suspendedScene(false),
      imgui_KXObSelected(nullptr),
      imgui_cameraSelectedGameObj(nullptr),
      imgui_cameraSelected(0),
      imgui_debugListProp_Index(0),
      imgui_sceneProp_Index(0),
      imgui_showConsole(false)
{

};

KX_DebugMode::~KX_DebugMode()
{
	// Born off in the next game run (the profiler state is static).
	KX_EngineProfiler::g_panel = false;
	KX_FrameXray::Release();
};

/* The panels keep raw object pointers between frames; game logic may have ended the object. */
static bool IsLiveObject(KX_GameObject *gameObj)
{
	for (KX_Scene *scene : KX_GetActiveEngine()->GetScenes()) {
		if (scene->GetObjectList()->SearchValue(gameObj)) {
			return true;
		}
	}
	return false;
}

/* Draws the current scope with the engine font built at `size` px (as the AnastacioNetwork menu
 * does) instead of the 12 px default. No-op on the frame the size is first asked for. */
struct DebugFontScope {
	bool pushed = false;

	explicit DebugFontScope(float size)
	{
		const int fontId = KX_Imgui::RequestDefaultFont(size);
		if (fontId >= 0) {
			ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[fontId]);
			pushed = true;
		}
	}

	~DebugFontScope()
	{
		if (pushed) {
			ImGui::PopFont();
		}
	}
};

/* Font size of the Debug Mode top bar and panels. */
static const float DEBUG_FONT_SIZE = 14.0f;

/* Render Debug Mode */
void KX_DebugMode::RenderImguiDebugMode() {
	DebugFontScope debugFont(DEBUG_FONT_SIZE);

	m_vehicleDebugUI.AutoLoadPresets();
	/* Console window is independent from the rest of the debug UI toggle. */
	if (imgui_showConsole) {
		m_consoleWindow.Render();
	}

	/* Don't draw debug mode */
	if (m_hideDebugMode) {
		return;
	}

	// Docking Viewport
	ImGui::DockSpaceOverViewport(ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

	if (imgui_showDebugMenuTop) { RenderImguiDebug_MainMenuTop(); }

	/* Windows */
	if (ImGui::Begin("Options")) {
		RenderOptionsPanel();
	}
	ImGui::End();
	// Check if have a selected object.
	if (imgui_KXObSelected && !IsLiveObject(imgui_KXObSelected)) {
		imgui_KXObSelected = nullptr;
	}
	if (imgui_KXObSelected) {
		if (ImGui::Begin("GameObject Panel")) {
			RenderGameObjectPanel();
		}
		ImGui::End();
		RenderGameObjectLogic(imgui_KXObSelected);
	}
	if (ImGui::Begin("Profiling")) {
		RenderProfiling();
	}
	ImGui::End();
	if (ImGui::Begin("Scene")) {
		RenderScenePanel();
	}
	ImGui::End();
	if (imgui_showVehicleLab) {
		m_vehicleDebugUI.Render(&imgui_showVehicleLab);
	}


	// Examples
	//ImGui::ShowDemoWindow();
	//ImPlot::ShowDemoWindow();

	// Render Sub-Panel (if necessary)
	if (imgui_controllActiveCamera) {
		RenderCameraControllPanel();
	}
}

// Override the old Debug properties.
namespace {
/* Tooltips of the engine profiler controls, in the editor languages (docs/i18n-glossary.md):
 * en, pt_BR, es, ru. Picked by the UI language; anything else falls back to English. */
enum { PROF_TIP_RECORD, PROF_TIP_SYNC, PROF_TIP_PANEL, PROF_TIP_TOT };
const char *const profilerTips[PROF_TIP_TOT][4] = {
    {"Writes the CPU and GPU time of each engine stage, averages and spikes to a text file.\n"
     "Run about 10 s on the slow part of the game, then send the file. See docs/engine-profiling.md.",
     "Grava num arquivo de texto o tempo de CPU e GPU de cada etapa da engine, as médias e os picos.\n"
     "Rode uns 10 s na parte lenta do jogo e depois mande o arquivo. Veja docs/engine-profiling.md.",
     "Guarda en un archivo de texto el tiempo de CPU y GPU de cada etapa del motor, los promedios y los picos.\n"
     "Ejecuta unos 10 s en la parte lenta del juego y luego envía el archivo. Consulta docs/engine-profiling.md.",
     "Записывает в текстовый файл время CPU и GPU каждого этапа движка, средние значения и пики.\n"
     "Запустите примерно 10 с на медленном участке игры и отправьте файл. См. docs/engine-profiling.md."},
    {"Waits for the GPU at the end of every frame (glFinish): the wait shows as endframe.gpu_sync\n"
     "instead of inside the stage that blocked. Costs some FPS.",
     "Espera a GPU no fim de cada frame (glFinish): a espera aparece como endframe.gpu_sync\n"
     "em vez de ficar dentro da etapa que travou. Custa um pouco de FPS.",
     "Espera a la GPU al final de cada fotograma (glFinish): la espera aparece como endframe.gpu_sync\n"
     "en lugar de dentro de la etapa que se bloqueó. Cuesta algo de FPS.",
     "Ожидает GPU в конце каждого кадра (glFinish): ожидание отображается как endframe.gpu_sync,\n"
     "а не внутри этапа, который блокировал. Немного снижает FPS."},
    {"Shows the CPU and GPU time of the render stages on screen, without writing a file.",
     "Mostra na tela o tempo de CPU e GPU das etapas do render, sem gravar arquivo.",
     "Muestra en pantalla el tiempo de CPU y GPU de las etapas del render, sin escribir ningún archivo.",
     "Показывает на экране время CPU и GPU этапов рендера, не записывая файл."},
};

/* Texts of the frame times panel, same languages as the tooltips. */
enum { FT_TITLE, FT_STAGE, FT_WAIT, FT_NO_GPU, FT_NOTE, FT_TOT };
const char *const frameTimeTexts[FT_TOT][4] = {
    {"Frame times", "Tempos do frame", "Tiempos del fotograma", "Время кадра"},
    {"Stage", "Etapa", "Etapa", "Этап"},
    {"Measuring...", "Medindo...", "Midiendo...", "Измерение..."},
    {"No GPU timer query: CPU times only.", "Sem timer query na GPU: só tempos de CPU.",
     "Sin timer query en la GPU: solo tiempos de CPU.", "Нет timer query на GPU: только время CPU."},
    {"Average of 120 frames. GPU includes the inner passes of each stage.",
     "Média de 120 frames. A GPU inclui os passes internos de cada etapa.",
     "Promedio de 120 fotogramas. La GPU incluye las pasadas internas de cada etapa.",
     "Среднее за 120 кадров. GPU включает внутренние проходы каждого этапа."},
};

int ProfilerLanguage()
{
	const char *lang = BLT_lang_get();
	int col = 0;
	if (lang && strncmp(lang, "pt", 2) == 0) {
		col = 1;
	}
	else if (lang && strncmp(lang, "es", 2) == 0) {
		col = 2;
	}
	else if (lang && strncmp(lang, "ru", 2) == 0) {
		col = 3;
	}
	return col;
}

const char *ProfilerTip(int tip)
{
	return profilerTips[tip][ProfilerLanguage()];
}

const char *FrameTimeText(int text)
{
	return frameTimeTexts[text][ProfilerLanguage()];
}
}  // namespace

static const float RECORD_FONT_SIZE = 20.0f;
static const float RECORD_COUNTDOWN_FONT_SIZE = 128.0f;

void KX_DebugMode::RenderRecordOverlay()
{
  /* Fonts arrive a frame after the request: a box measured without them cuts the text. */
  if (KX_Imgui::RequestDefaultFont(RECORD_FONT_SIZE) < 0 ||
      KX_Imgui::RequestDefaultFont(RECORD_COUNTDOWN_FONT_SIZE) < 0)
  {
    return;
  }
  const ImGuiViewport *viewport = ImGui::GetMainViewport();
  const double countdown = BKE_motion_record_countdown();
  const float top = (countdown > 0.0) ? viewport->WorkSize.y * 0.35f : 12.0f;
  ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + top),
                          ImGuiCond_Always, ImVec2(0.5f, 0.0f));
  ImGui::SetNextWindowViewport(viewport->ID);
  ImGui::SetNextWindowBgAlpha(0.6f);
  const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                 ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoDocking;
  /* One window each: the box keeps the size of the last frame it was drawn. */
  if (ImGui::Begin((countdown > 0.0) ? "RecPlayCountdown" : "RecPlayOverlay", nullptr, flags)) {
    if (countdown > 0.0) {
      /* Built at the size it is drawn: a scaled small font comes out blurred. */
      {
        DebugFontScope numberFont(RECORD_COUNTDOWN_FONT_SIZE);
        const std::string number = std::to_string((int)std::ceil(countdown));
        const float width = ImGui::GetContentRegionAvail().x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (width - ImGui::CalcTextSize(number.c_str()).x) * 0.5f));
        ImGui::TextUnformatted(number.c_str());
      }
      DebugFontScope hintFont(RECORD_FONT_SIZE);
      ImGui::TextUnformatted("Esc cancels");
      ImGui::End();
      return;
    }
    const double time = BKE_motion_record_time();
    const int seconds = (int)time;
    const int limit = (int)std::ceil(BKE_motion_record_max_seconds());
    DebugFontScope textFont(RECORD_FONT_SIZE);
    /* Blinks once per second. */
    ImGui::TextColored(ImVec4(1.0f, 0.2f, 0.2f, (time - seconds < 0.5) ? 1.0f : 0.25f), "REC");
    ImGui::SameLine();
    if (limit > 0) {
      ImGui::Text("%02d:%02d / %02d:%02d   F10 stops", seconds / 60, seconds % 60, limit / 60, limit % 60);
    }
    else {
      ImGui::Text("%02d:%02d   F10 stops", seconds / 60, seconds % 60);
    }
  }
  ImGui::End();
}

void KX_DebugMode::RenderFrameXray()
{
	DebugFontScope debugFont(std::round(DEBUG_FONT_SIZE * m_profileSize));
	KX_FrameXray::DrawPanel(ProfilerLanguage(), m_profileSize);
}

/* Its own window, opened inside the DebugProperties one. */
void KX_DebugMode::RenderFrameTimes()
{
	DebugFontScope debugFont(std::round(DEBUG_FONT_SIZE * m_profileSize));

	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	// Right of the debug overlay (350 px wide): the window grows after its first frame, so no right anchor.
	ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + 356.0f * m_profileSize, viewport->WorkPos.y + 2.0f),
	                        ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowViewport(viewport->ID);
	ImGui::SetNextWindowBgAlpha(0.6f);
	const std::string title = std::string(FrameTimeText(FT_TITLE)) + "###FrameTimes";
	if (ImGui::Begin(title.c_str(), &KX_EngineProfiler::g_panel,
	                 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
	                     ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav)) {
		KX_EngineProfiler::StageTimes times;
		if (!KX_EngineProfiler::GetStageTimes("render.begin", times)) {
			ImGui::TextUnformatted(FrameTimeText(FT_WAIT));
		}
		else {
			const bool gpu = KX_EngineProfiler::HasGpuTimer();
			if (!gpu) {
				ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "%s", FrameTimeText(FT_NO_GPU));
			}
			/* section: a mark of KX_RenderPipeline::Render, shown with its inner GPU passes.
			 * The indented ones are part of the row above (GPU) or of render.cameras (CPU). */
			struct Row { const char *name; bool section; };
			static const Row rows[] = {
				{"render.begin", true}, {"render.shadows", true}, {"render.probes", true},
				{"render.cameras", true}, {"render.camera_setup", false}, {"render.sky", false},
				{"render.filters", true}, {"render.present", true}, {"render.endframe", false}};
			if (ImGui::BeginTable("##FrameTimesTable", gpu ? 3 : 2, ImGuiTableFlags_SizingFixedFit)) {
				ImGui::TableSetupColumn(FrameTimeText(FT_STAGE));
				ImGui::TableSetupColumn("CPU ms");
				if (gpu) {
					ImGui::TableSetupColumn("GPU ms");
				}
				ImGui::TableHeadersRow();
				for (const Row& row : rows) {
					KX_EngineProfiler::GetStageTimes(row.name, times);
					const bool sub = !row.section && strcmp(row.name, "render.endframe") != 0;
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					ImGui::Text("%s%s", sub ? "  " : "", row.name);
					ImGui::TableSetColumnIndex(1);
					// Sub-stages only have GPU stamps, render.endframe only a CPU scope.
					if (sub) {
						ImGui::TextUnformatted("-");
					}
					else {
						ImGui::Text("%6.2f", times.cpu);
					}
					if (gpu) {
						ImGui::TableSetColumnIndex(2);
						if (strcmp(row.name, "render.endframe") == 0) {
							ImGui::TextUnformatted("-");
						}
						else {
							ImGui::Text("%6.2f", row.section ? times.gpuSection : times.gpu);
						}
					}
				}
				ImGui::EndTable();
			}
			ImGui::TextDisabled("%s", FrameTimeText(FT_NOTE));
		}
	}
	ImGui::End();
}

void KX_DebugMode::RenderDrawDebugger()
{
	const std::vector<RAS_DrawDebugger::Event>& events = RAS_DrawDebugger::GetEvents();
	const int total = (int)events.size();
	/* Beside the HUD (the current window), not on top of it. */
	const ImVec2 hudPos = ImGui::GetWindowPos();
	ImGui::SetNextWindowPos(ImVec2(hudPos.x + ImGui::GetWindowWidth() + 8.0f, hudPos.y), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(460.0f, 330.0f), ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Draw Call Debugger", nullptr, ImGuiWindowFlags_NoSavedSettings)) {
		/* Slider at the end = no limit. */
		int shown = (RAS_DrawDebugger::GetLimit() < 0) ? total : std::min(RAS_DrawDebugger::GetLimit(), total);
		if (ImGui::SliderInt("Draw up to", &shown, 0, total)) {
			RAS_DrawDebugger::SetLimit((shown >= total) ? -1 : shown);
		}
		auto describe = [&events](int i) {
			const RAS_DrawDebugger::Event& e = events[i];
			/* Material ids carry the "MA" prefix. */
			const char *material = e.material.c_str() + ((e.material.size() > 2) ? 2 : 0);
			char ms[32] = "-";
			if (e.ms >= 0.0) {
				snprintf(ms, sizeof(ms), "%.3f ms", e.ms);
			}
			ImGui::Text("#%i  %s  %s / %s", i + 1, ms, e.object.c_str(), material);
			ImGui::Text("      %s x%i, %i tris, %s", e.kind, e.objects, e.triangles, e.view.c_str());
		};
		if (shown > 0 && shown <= total) {
			ImGui::Separator();
			ImGui::TextUnformatted("Last drawn:");
			/* The last call under the limit has the time of the frame it was drawn in. */
			describe(shown - 1);
		}
		std::vector<int> order;
		for (int i = 0; i < total; ++i) {
			if (events[i].ms >= 0.0) {
				order.push_back(i);
			}
		}
		const int top = std::min((int)order.size(), 5);
		std::partial_sort(order.begin(), order.begin() + top, order.end(),
		                  [&events](int a, int b) { return events[a].ms > events[b].ms; });
		ImGui::Separator();
		ImGui::TextUnformatted("Most expensive (GPU):");
		for (int i = 0; i < top; ++i) {
			describe(order[i]);
		}
	}
	ImGui::End();
}

void KX_DebugMode::RenderDebugProperties()
{
  ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar |
                                  ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking |
                                  ImGuiWindowFlags_NoSavedSettings |
                                  ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
  const int PAD = 2;
  const ImGuiViewport *viewport = ImGui::GetMainViewport();
  ImVec2 work_pos = viewport->WorkPos;  // Use work area to avoid menu-bar/task-bar, if any!
  ImVec2 window_pos, window_pos_pivot;
  window_pos.x = (work_pos.x + PAD);
  window_pos.y = (work_pos.y + PAD);
  window_pos_pivot.x = 0.0f;
  window_pos_pivot.y = 0.0f;
  // Only pin the initial position/size: once placed, let the user drag/resize it like any other window.
  ImGui::SetNextWindowPos(window_pos, ImGuiCond_FirstUseEver, window_pos_pivot);
  ImGui::SetNextWindowSize(ImVec2(350.0f * m_profileSize, 0.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowViewport(viewport->ID);

  /* Font built at the exact pixel size, so the text stays sharp at any Profile Size. A new size
   * is only built once the mouse is released, so dragging the slider does not fill the atlas. */
  const float targetPx = std::round(DEBUG_FONT_SIZE * m_profileSize);
  static float builtPx = 0.0f;
  if (builtPx == 0.0f || !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
    builtPx = targetPx;
  }
  DebugFontScope fontScope(builtPx);
  // Stretch the 12 px default while the font is not built yet.
  const float fontScale = targetPx / (fontScope.pushed ? builtPx : 12.0f);

  ImGui::SetNextWindowBgAlpha(0.5f);  // Transparent background
  if (ImGui::Begin("DebugProperties", (bool *)0, window_flags)) {
    ImGui::SetWindowFontScale(fontScale);

    double tottime = KX_GetActiveEngine()->m_tottime;
    double rendertime = KX_GetActiveEngine()->m_rendertimeaverage;
    double animationtime = KX_GetActiveEngine()->m_animationtimeaverage;

    // Same thresholds/colors as before, just centralized so each rate row shares the logic.
    auto rateColor = [](double time) -> ImVec4 {
      float fps = (float)(1.0 / time);
      if (fps < 24) {
        return ImVec4(225, 0, 0, 225);  // red
      }
      if (fps < 30) {
        return ImVec4(225, 255, 0, 225);  // yellow
      }
      return ImVec4(0, 255, 0, 225);  // green
    };

    if (ImGui::BeginTable("##DebugRatesTable", 2, ImGuiTableFlags_SizingStretchProp)) {
      ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.45f);
      ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.55f);

      auto rateRow = [&](const char *label, double time) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextUnformatted(label);
        ImGui::TableSetColumnIndex(1);
        ImVec4 color = rateColor(time);
        ImGui::TextColored(color, "%5.2fms | (%.0fFPS)", (time * 1000.0), (1.0 / time));
      };

      rateRow("LogicRate", tottime);
      rateRow("RenderRate", rendertime);
      rateRow("AnimationRate", animationtime);

      ImGui::EndTable();
    }

	bool drawDebugger = RAS_DrawDebugger::IsEnabled();
	if (ImGui::Checkbox("Draw Call Debugger", &drawDebugger)) {
		RAS_DrawDebugger::SetEnabled(drawDebugger);
	}
	if (drawDebugger) {
		RenderDrawDebugger();
	}

	// Show only framerate (no button): FPS Counter adds the draw calls of the last frame.
	if (!KX_GetActiveEngine()->GetFlag(KX_KetsjiEngine::SHOW_PROFILE)) {
      ImGui::Text("%i draw calls", RAS_Rasterizer::GetLastDrawCalls());
      ImGui::Text("  main %i | shadow %i | reflect %i | other %i",
                  RAS_Rasterizer::GetLastPassDrawCalls(RAS_Rasterizer::RAS_TEXTURED),
                  RAS_Rasterizer::GetLastPassDrawCalls(RAS_Rasterizer::RAS_SHADOW),
                  RAS_Rasterizer::GetLastPassDrawCalls(RAS_Rasterizer::RAS_RENDERER),
                  RAS_Rasterizer::GetLastPassDrawCalls(RAS_Rasterizer::RAS_COLLISION_DEPTH) +
                      RAS_Rasterizer::GetLastPassDrawCalls(RAS_Rasterizer::RAS_DRAW_MAX));
      ImGui::End();
      return;
    }

    //ImGui::SameLine();
    //if (ImGui::SmallButton(m_showOnlyFrameRate ? ICON_FK_PLUS : ICON_FK_MINUS)) {
    //  m_showOnlyFrameRate = !m_showOnlyFrameRate;
    //}

	// Show Render Queries.
    if (KX_GetActiveEngine()->GetFlag(KX_KetsjiEngine::SHOW_RENDER_QUERIES)) {
      ImGui::Separator();
      if (ImGui::CollapsingHeader("Render Queries", ImGuiTreeNodeFlags_DefaultOpen)) {

        std::string debugtxt;

        for (unsigned short i = 0; i < KX_KetsjiEngine::QUERY_MAX; ++i) {

          ImGui::TextUnformatted(KX_GetActiveEngine()->GetRenderQueryLabel(i).c_str());
  		// Tooltip.
          if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", profileQueryTips[i].c_str());
          }
          ImGui::SameLine();
          if (i == KX_KetsjiEngine::QUERY_TIME) {
            ImGui::TextColored(ImVec4(0, 255, 0, 225), "%.2fms", (((float)KX_GetActiveEngine()->GetRenderQueryValue(i)) / 1e6));
          }
          else {
            ImGui::TextColored(ImVec4(0, 255, 0, 225), "%i", KX_GetActiveEngine()->GetRenderQueryValue(i));
          }
        }

        // Show culling object counters (main camera pass only).
        ImGui::Separator();
        ImGui::TextUnformatted("Culling (Objects)");
        for (KX_Scene *scene : KX_GetActiveEngine()->GetScenes()) {
          ImGui::TextColored(ImVec4(0, 255, 0, 225), "%s: %i total | %i tested | %i visible",
            scene->GetName().c_str(), scene->GetLastCullingTotalObjects(),
            scene->GetLastCullingTestedObjects(), scene->GetLastCullingVisibleObjects());
        }

        // Show light/shadow counters (last RenderShadowBuffers() pass).
        ImGui::Separator();
        ImGui::TextUnformatted("Lights / Shadow Passes");
        for (KX_Scene *scene : KX_GetActiveEngine()->GetScenes()) {
          ImGui::TextColored(ImVec4(0, 255, 0, 225), "%s: %i lights | %i updated | %i shadow passes",
            scene->GetName().c_str(), scene->GetLastLightsTotal(),
            scene->GetLastLightsShadowUpdated(), scene->GetLastShadowPasses());
        }

        // Show draw call / material bind counters from the last completed frame
        // (all passes: main, shadow, filters, etc).
        ImGui::Separator();
        ImGui::TextUnformatted("Draw Calls");
        ImGui::TextColored(ImVec4(0, 255, 0, 225), "%i draw calls | %i material binds | %i light binds",
          RAS_Rasterizer::GetLastDrawCalls(), RAS_Rasterizer::GetLastMaterialChanges(),
          RAS_Rasterizer::GetLastLightBinds());
        ImGui::Text("main %i | shadow %i | reflect %i | collision %i | other %i",
          RAS_Rasterizer::GetLastPassDrawCalls(RAS_Rasterizer::RAS_TEXTURED),
          RAS_Rasterizer::GetLastPassDrawCalls(RAS_Rasterizer::RAS_SHADOW),
          RAS_Rasterizer::GetLastPassDrawCalls(RAS_Rasterizer::RAS_RENDERER),
          RAS_Rasterizer::GetLastPassDrawCalls(RAS_Rasterizer::RAS_COLLISION_DEPTH),
          RAS_Rasterizer::GetLastPassDrawCalls(RAS_Rasterizer::RAS_DRAW_MAX));

        // Show logic execution counters (last BeginFrame()/UpdateFrame() pass).
        ImGui::Separator();
        ImGui::TextUnformatted("Logic");
        for (KX_Scene *scene : KX_GetActiveEngine()->GetScenes()) {
          SCA_LogicManager *logicmgr = scene->GetLogicManager();
          ImGui::TextColored(ImVec4(0, 255, 0, 225), "%s: %i sensors | %i controllers triggered | %i actuators updated",
            scene->GetName().c_str(), logicmgr->GetTotalRegisteredSensors(),
            logicmgr->GetLastControllersTriggered(), logicmgr->GetLastActuatorsUpdated());
        }
      }
    }
	
	// Show only framerate.
	if (m_showOnlyFrameRate) {
      ImGui::End();
      return;
    }

    ImGui::Separator();
    if (ImGui::CollapsingHeader("Profile", ImGuiTreeNodeFlags_DefaultOpen)) {
      if (ImGui::BeginTable("##DebugCategoriesTable", 2, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthStretch, 0.45f);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch, 0.55f);

        const ImU32 barCol = ImColor(0.2f, 0.2f, 0.2f, 0.85f);
        // Share of the averaged frame: the category times are averages, so dividing them by
        // the last frame alone made the percentages jump and not add up to 100.
        const double averageTotal = std::max(KX_GetActiveEngine()->m_logger.GetAverage(), 1e-9);
        for (int j = KX_GetActiveEngine()->tc_first; j < KX_GetActiveEngine()->tc_numCategories; j++) {
          double time = KX_GetActiveEngine()->m_logger.GetAverage((KX_KetsjiEngine::KX_TimeCategory)j);
          int percentage = (int)(time / averageTotal * 100.f);

          ImVec4 color = ImVec4(0, 255, 0, 225);  // green (Default)
          // Sleeping is spare time, so it reads the other way round: little of it is the warning.
          if (j != KX_GetActiveEngine()->tc_outside) {
            /* Red */
            if (percentage > 50)
              color = ImVec4(225, 0, 0, 225);
            /* Yellow */
            else if (percentage > 25)
              color = ImVec4(225, 255, 0, 225);
          }
          else {
            /* Red */
            if (percentage < 10)
              color = ImVec4(225, 0, 0, 225);
            /* Yellow */
            else if (percentage < 50)
              color = ImVec4(225, 255, 0, 225);
          }

          ImGui::TableNextRow();
          ImGui::TableSetColumnIndex(0);
          ImGui::TextColored(color, "%s", KX_GetActiveEngine()->m_profileLabels[j].c_str());
          if (ImGui::IsItemHovered()) {
            static_assert(sizeof(profileTips) / sizeof(profileTips[0]) == KX_KetsjiEngine::tc_numCategories,
                          "profileTips must have one entry per profile category");
            ImGui::SetTooltip("%s", profileTips[j].c_str());
          }

          ImGui::TableSetColumnIndex(1);
          /* Draw the load bar behind the text, sized relative to this column's own width
           * so it never overlaps the label column regardless of font size. */
          const ImVec2 cellPos = ImGui::GetCursorScreenPos();
          const float cellWidth = ImGui::GetContentRegionAvail().x;
          const float rowHeight = ImGui::GetTextLineHeight();
          const float barWidth = cellWidth * (percentage * 0.01f);
          ImGui::GetWindowDrawList()->AddRectFilled(
              cellPos, ImVec2(cellPos.x + barWidth, cellPos.y + rowHeight), barCol);
          ImGui::Text("%5.2fms | %i%%", (time * 1000.f), percentage);
        }

        ImGui::EndTable();
      }

      // Frame times panel (RenderFrameTimes), drawn by the engine while checked.
      ImGui::Checkbox(FrameTimeText(FT_TITLE), &KX_EngineProfiler::g_panel);
      if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", ProfilerTip(PROF_TIP_PANEL));
      }
      if (KX_FrameXray::Supported()) {
        static const char *const xrayLabel[4] = {"Frame X-ray", "Raio-X do frame", "Rayos X del fotograma",
                                                 "Рентген кадра"};
        ImGui::Checkbox(xrayLabel[ProfilerLanguage()], &KX_FrameXray::g_enabled);
      }

      // Engine profiler (docs/engine-profiling.md): named CPU/GPU stages written to a file.
      bool recording = KX_EngineProfiler::IsRequested();
      if (ImGui::Checkbox("Record engine profile", &recording)) {
        KX_EngineProfiler::SetEnabled(recording);
      }
      if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", ProfilerTip(PROF_TIP_RECORD));
      }
      if (recording) {
        ImGui::SameLine();
        bool sync = KX_EngineProfiler::SyncGpu();
        if (ImGui::Checkbox("GPU sync", &sync)) {
          KX_EngineProfiler::SetSyncGpu(sync);
        }
        if (ImGui::IsItemHovered()) {
          ImGui::SetTooltip("%s", ProfilerTip(PROF_TIP_SYNC));
        }
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "REC");
        ImGui::SameLine();
        ImGui::TextWrapped("%s", KX_EngineProfiler::GetPath().c_str());
      }
    }

    // Scene load log: filled only when something loads (BL_LoadLog), so this costs nothing per frame
    // beyond drawing it while the header is open.
    ImGui::Separator();
    if (ImGui::CollapsingHeader("Scene Load")) {
      const std::vector<BL_LoadLog::Entry> entries = BL_LoadLog::GetEntries();
      if (entries.empty()) {
        ImGui::TextUnformatted("Nothing loaded yet.");
      }
      else if (ImGui::BeginTable("##SceneLoadTable", 3, ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Scene", ImGuiTableColumnFlags_WidthStretch, 0.4f);
        ImGui::TableSetupColumn("Stage", ImGuiTableColumnFlags_WidthStretch, 0.4f);
        ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthStretch, 0.2f);
        // Newest first.
        for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
          const ImVec4 color = it->total ? ImVec4(1.0f, 0.85f, 0.2f, 1.0f) : ImVec4(0.8f, 0.8f, 0.8f, 1.0f);
          ImGui::TableNextRow();
          ImGui::TableSetColumnIndex(0);
          ImGui::TextColored(color, "%s", it->scene.c_str());
          if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", it->scene.c_str());
          }
          ImGui::TableSetColumnIndex(1);
          ImGui::TextColored(color, "%s", it->stage.c_str());
          if (!it->detail.empty() && ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", it->detail.c_str());
          }
          ImGui::TableSetColumnIndex(2);
          ImGui::TextColored(color, "%.0fms", it->seconds * 1000.0);
        }
        ImGui::EndTable();
      }
      if (!entries.empty() && ImGui::SmallButton("Clear##SceneLoad")) {
        BL_LoadLog::Clear();
      }
    }

    // Properties
    if (KX_GetActiveEngine()->GetFlag(KX_KetsjiEngine::SHOW_DEBUG_PROPERTIES)) {
      ImGui::Separator();
      if (ImGui::CollapsingHeader("Game Properties", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::BeginChild("Properties", ImVec2(0.0f, 95.0f * m_debugPropertiesSize), true)) {
          EXP_ListValue<KX_Scene> *scenes = KX_GetActiveEngine()->GetScenes();

          for (int i = 0; i < scenes->GetCount(); i++) {
            KX_Scene *scene = scenes->GetValue(i);
            scene->RenderDebugPropertiesImGui(i);
          }
        }
        ImGui::EndChild();
      }
    }

    ImGui::End();
  }
}

void KX_DebugMode::RenderScenePanel() {
	//KX_Imgui *imgui = KX_GetActiveEngine()->GetImgui();

	/* Scene Objects */
	if (ImGui::CollapsingHeader("Objects")) {
		if (ImGui::BeginChild("Scene Objects", ImVec2(0, 150), true)) {
			// Make objects scene list.
			int sceneIndex = 0;

			for (KX_Scene *scene : KX_GetActiveEngine()->GetScenes()) {
				char sceneName[128];
				// Scene Index / Name.
				snprintf(sceneName, sizeof(sceneName), "%s ##%i", scene->GetName().c_str(), sceneIndex);

				if (ImGui::CollapsingHeader(sceneName)) {
					// Replicas share their name: the ID must come from scene + index.
					ImGui::PushID(sceneIndex);
					for (int i = 0; i < scene->GetObjectList()->GetCount(); i++)
					{
						KX_GameObject *gameObj = scene->GetObjectList()->GetValue(i);

						ImGui::PushID(i);
						if (ImGui::Selectable(gameObj->GetName().c_str(), gameObj == imgui_KXObSelected)) {
							imgui_KXObSelected = gameObj;
						}
						ImGui::PopID();
					}
					ImGui::PopID();
				}
			sceneIndex++;
			}
		}
		ImGui::EndChild();

		/* Draw Projected Circle in selected object. */
		if (imgui_KXObSelected) {
			DrawCircleProjectedOnObject(imgui_KXObSelected);
		}

		if (ImGui::Button("Pick Object", ImVec2(120, 0))) {
			m_pickSceneObject = !m_pickSceneObject;
		}
		if (m_pickSceneObject) {
			/* Infor Window */
			ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking;
			ImVec2 center = ImGui::GetMainViewport()->GetCenter();
			center.y -= 100;
			ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));

			ImGui::SetNextWindowBgAlpha(0.5f); // Transparent background
			if (ImGui::Begin("PickGameObject", nullptr, window_flags)) {
				ImGui::TextUnformatted(ICON_FK_MOUSE_POINTER "Select an GameObject");
				ImGui::TextUnformatted("   (Right-click to cancel)");
			}
			ImGui::End();
		}

		ImGui::SameLine();
		if (ImGui::Button("Deselect Object", ImVec2(120, 0))) {
			imgui_KXObSelected = nullptr;
		}
	}

	if (ImGui::CollapsingHeader("Cameras")) {
		/* Camera Change */
		ImGui::TextUnformatted("Scene Cameras");
		ImGui::BulletText("Click a camera to look through it, click it again to control it");
		ImGui::BeginChild("Scene Cameras", ImVec2(0, 150), true);

		// Always Use Front Scene.
		KX_Scene *scene = KX_GetActiveEngine()->GetScenes()->GetFront();
		// The game may switch cameras by itself: highlight the one really in use.
		for (int i = 0; i < scene->GetCameraList()->GetCount(); i++) {
			if (scene->GetCameraList()->GetValue(i) == scene->GetActiveCamera()) {
				imgui_cameraSelected = i;
			}
		}
		for (int i = 0; i < scene->GetCameraList()->GetCount(); i++)
		{
			char label[128] = "Editor Camera";
			KX_Camera *camOb = scene->GetCameraList()->GetValue(i);

			if (camOb->GetName() != "__default__cam__") {
				snprintf(label, sizeof(label), "%s", camOb->GetName().c_str());
			}

			ImGui::PushID(i);
			const bool clicked = ImGui::Selectable(label, imgui_cameraSelected == i);
			ImGui::PopID();
			if (clicked) {
				// Controll the camera, if selected previously
				if (imgui_cameraSelected == i) {
					// enable camera controller
					this->EnableCameraController(camOb, false);
					break;  // May have added the dev camera to the list.
				}
				// Otherwise let's just look at the camera
				else {
					scene->SetActiveCamera(camOb);
					imgui_cameraSelected = i;
					imgui_blockInputEvents = (camOb->GetName() == "__default__cam__");
				}
			}
		}
		ImGui::EndChild();
	}

	if (ImGui::CollapsingHeader("Inactive Objects")) {
		ImGui::TextUnformatted("Inactive Layer Objects");

		ImGui::BeginChild("Add Objects", ImVec2(0, 150), true);
		for (int i = 0; i < KX_GetActiveScene()->GetInactiveList()->GetCount(); i++)
		{
			KX_GameObject* gameObj = KX_GetActiveScene()->GetInactiveList()->GetValue(i);

			ImGui::TextUnformatted(gameObj->GetName().c_str());

			ImGui::SameLine(150);

			std::string buttonName = "Add##";
			buttonName += std::to_string(i);

			if (ImGui::SmallButton(buttonName.c_str())) {
				KX_GameObject *replica = KX_GetActiveScene()->AddReplicaObject(gameObj, gameObj);
				replica->Release();
			}
		}
		ImGui::EndChild();
	}
}

void KX_DebugMode::RenderOptionsPanel() {
	ImGui::Checkbox("Show debug menu topbar", &imgui_showDebugMenuTop);

	ImGui::Separator();

	ImGui::TextUnformatted("Profile settings");
	// Checkboxes read the flags back every frame, so they show what is really on.
	KX_KetsjiEngine *engine = KX_GetActiveEngine();
	bool framerate = engine->GetFlag(KX_KetsjiEngine::SHOW_FRAMERATE);
	if (ImGui::Checkbox("Show Framerate", &framerate)) {
		engine->SetFlag(KX_KetsjiEngine::SHOW_FRAMERATE, framerate);
	}
	ImGui::SameLine();
	bool profile = engine->GetFlag(KX_KetsjiEngine::SHOW_PROFILE);
	if (ImGui::Checkbox("Show Profile", &profile)) {
		engine->SetFlag(KX_KetsjiEngine::SHOW_PROFILE, profile);
	}
	ImGui::SameLine();
	bool properties = engine->GetFlag(KX_KetsjiEngine::SHOW_DEBUG_PROPERTIES);
	if (ImGui::Checkbox("Show Debug Properties", &properties)) {
		engine->SetFlag(KX_KetsjiEngine::SHOW_DEBUG_PROPERTIES, properties);
	}

	ImGui::SliderFloat("Profile Size", &m_profileSize, 0.9f, 4.0f);
	ImGui::SliderFloat("Debug Properties Size", &m_debugPropertiesSize, 1.0f, 10.0f);
}

namespace {
/* Graph Profiler series: the engine time categories merged into a few readable groups, stacked
 * in this order from the top of the chart. Sleeping (tc_outside) is idle time and is left out. */
const int GRAPH_GROUPS = 10;
const char *const graphGroupLabels[GRAPH_GROUPS] = {
	"Physics", "Logic+Actuators", "Components", "Animations+Skinning", "Scenegraph",
	"Culling", "Render", "Shadows", "Overhead", "GPU Latency"};

/* One fixed color per group plus Sleeping (last), shared by the three charts. */
const ImVec4 graphColors[GRAPH_GROUPS + 1] = {
	ImVec4(0.298f, 0.447f, 0.690f, 1.0f), ImVec4(0.867f, 0.518f, 0.322f, 1.0f), ImVec4(0.800f, 0.725f, 0.455f, 1.0f),
	ImVec4(0.333f, 0.659f, 0.408f, 1.0f), ImVec4(0.769f, 0.306f, 0.322f, 1.0f), ImVec4(0.506f, 0.447f, 0.702f, 1.0f),
	ImVec4(0.576f, 0.471f, 0.376f, 1.0f), ImVec4(0.855f, 0.545f, 0.765f, 1.0f), ImVec4(0.549f, 0.549f, 0.549f, 1.0f),
	ImVec4(0.392f, 0.710f, 0.804f, 1.0f), ImVec4(0.230f, 0.230f, 0.260f, 1.0f)};

int GraphGroup(int tc)
{
	switch (tc) {
		case KX_KetsjiEngine::tc_physics:
			return 0;
		case KX_KetsjiEngine::tc_logic:
		case KX_KetsjiEngine::tc_actuators:
			return 1;
		case KX_KetsjiEngine::tc_components:
			return 2;
		case KX_KetsjiEngine::tc_animations:
		case KX_KetsjiEngine::tc_animations_deform:
			return 3;
		case KX_KetsjiEngine::tc_scenegraph:
		case KX_KetsjiEngine::tc_scenegraph_logic:
		case KX_KetsjiEngine::tc_scenegraph_actuators:
		case KX_KetsjiEngine::tc_scenegraph_physics:
			return 4;
		case KX_KetsjiEngine::tc_network:  // CameraCulling
		case KX_KetsjiEngine::tc_shadowculling:
		case KX_KetsjiEngine::tc_services:  // ActivityCulling
			return 5;
		case KX_KetsjiEngine::tc_rasterizer:
		case KX_KetsjiEngine::tc_collisiondepth:
		case KX_KetsjiEngine::tc_texturerenderers:
		case KX_KetsjiEngine::tc_particles:
		case KX_KetsjiEngine::tc_filters2d:
			return 6;
		case KX_KetsjiEngine::tc_shadows:
		case KX_KetsjiEngine::tc_lightupdate:
			return 7;
		case KX_KetsjiEngine::tc_input:
		case KX_KetsjiEngine::tc_overhead:
			return 8;
		case KX_KetsjiEngine::tc_latency:
			return 9;
		default:
			return -1;
	}
}
}  // namespace

void KX_DebugMode::RenderProfiling() {
	static_assert(sizeof(m_profileBuffer) / sizeof(m_profileBuffer[0]) == GRAPH_GROUPS,
	              "m_profileBuffer must have one buffer per Graph Profiler group");
	KX_KetsjiEngine *engine = KX_GetActiveEngine();

	const bool graphOpen = ImGui::CollapsingHeader("Graph Profiler");
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay)) {
		ImGui::SetTooltip("Activate Graph Profiler (WARNING: This has a high impact on performance).");
	}
	if (graphOpen) {
		float groupMs[GRAPH_GROUPS] = {};
		float totalMs = 0.0f;
		for (int tc = KX_KetsjiEngine::tc_first; tc < KX_KetsjiEngine::tc_numCategories; tc++) {
			const int group = GraphGroup(tc);
			if (group >= 0) {
				const float ms = engine->m_logger.GetAverage((KX_KetsjiEngine::KX_TimeCategory)tc) * 1000.f;
				groupMs[group] += ms;
				totalMs += ms;
			}
		}

		if (!engine->GetScenes()->GetFront()->IsSuspended()) {
			m_advprofileTime += ImGui::GetIO().DeltaTime;

			// Stack from the last group up, so buffer 0 holds the whole frame's work time.
			float stacked = 0.0f;
			for (int group = GRAPH_GROUPS - 1; group >= 0; group--) {
				stacked += groupMs[group];
				m_profileBuffer[group].AddPoint(m_advprofileTime, stacked);
			}
		}

		// The plot context is rebuilt with the engine, so look the colormap up instead of caching it.
		ImPlotColormap colormap = ImPlot::GetColormapIndex("RangeProfile");
		if (colormap == -1) {
			colormap = ImPlot::AddColormap("RangeProfile", graphColors, GRAPH_GROUPS + 1);
		}
		ImPlot::PushColormap(colormap);

		enum { GRAPH_TIMELINE, GRAPH_BARS, GRAPH_PIE };
		ImGui::SetNextItemWidth(110.0f);
		ImGui::Combo("Chart", &m_graphMode, "Timeline\0Bars\0Pie\0");

		/* Bars and pie can count Sleeping (idle wait for the next frame) as one more slice: with it
		 * the percentages are of the whole frame, the same ones the Profile overlay shows. */
		const int CHART_MAX = GRAPH_GROUPS + 1;
		float chartMs[CHART_MAX];
		const char *chartNames[CHART_MAX];
		ImVec4 chartColors[CHART_MAX];
		int chartCount = GRAPH_GROUPS;
		float chartTotal = totalMs;
		for (int i = 0; i < GRAPH_GROUPS; i++) {
			chartMs[i] = groupMs[i];
			chartNames[i] = graphGroupLabels[i];
			chartColors[i] = graphColors[i];
		}
		if (m_graphMode != GRAPH_TIMELINE) {
			ImGui::SameLine();
			ImGui::Checkbox("Sleeping", &m_graphShowSleeping);
			if (ImGui::IsItemHovered()) {
				ImGui::SetTooltip("Count the idle time as a slice: percentages match the Profile overlay.\n"
				                  "Off: percentages are of the time the engine actually worked.");
			}
			const float sleepMs = engine->m_logger.GetAverage(KX_KetsjiEngine::tc_outside) * 1000.f;
			if (m_graphShowSleeping) {
				chartMs[chartCount] = sleepMs;
				chartNames[chartCount] = "Sleeping";
				chartColors[chartCount] = graphColors[GRAPH_GROUPS];
				chartCount++;
				chartTotal += sleepMs;
			}
			ImGui::Text("Frame: %.2fms | Work: %.2fms", totalMs + sleepMs, totalMs);
		}

		if (m_graphMode == GRAPH_BARS) {
			// Biggest consumer on top.
			int order[CHART_MAX];
			for (int i = 0; i < chartCount; i++) {
				order[i] = i;
			}
			std::sort(order, order + chartCount, [&chartMs](int a, int b) { return chartMs[a] > chartMs[b]; });

			double positions[CHART_MAX];
			const char *labels[CHART_MAX];
			for (int i = 0; i < chartCount; i++) {
				positions[i] = i;
				labels[i] = chartNames[order[i]];
			}

			if (ImPlot::BeginPlot("##BarsProfile", ImVec2(0, 250), ImPlotFlags_NoLegend | ImPlotFlags_NoMouseText)) {
				ImPlot::SetupAxes("Milliseconds", nullptr, 0, ImPlotAxisFlags_Invert);
				ImPlot::SetupAxisTicks(ImAxis_Y1, positions, chartCount, labels);
				ImPlot::SetupAxisLimits(ImAxis_Y1, -0.6, chartCount - 0.4, ImGuiCond_Always);
				// Room after the longest bar for its value text.
				ImPlot::SetupAxisLimits(ImAxis_X1, 0, std::max(chartMs[order[0]] * 1.6f, 0.1f), ImGuiCond_Always);

				for (int i = 0; i < chartCount; i++) {
					const float ms = chartMs[order[i]];
					// Same color the group has in the other charts.
					ImPlot::SetNextFillStyle(chartColors[order[i]]);
					ImPlot::PlotBars(labels[i], &ms, 1, 0.67, i, ImPlotBarsFlags_Horizontal);

					char text[32];
					snprintf(text, sizeof(text), "%.2fms | %.0f%%", ms, chartTotal > 0.0f ? ms / chartTotal * 100.0f : 0.0f);
					ImPlot::PlotText(text, ms, i, ImVec2(ImGui::CalcTextSize(text).x * 0.5f + 4.0f, 0.0f));
				}
				ImPlot::EndPlot();
			}
		}
		else if (m_graphMode == GRAPH_PIE) {
			// Legend carries the time of each group; "###" keeps the item (and its color) stable.
			char labelText[CHART_MAX][64];
			const char *labels[CHART_MAX];
			for (int i = 0; i < chartCount; i++) {
				snprintf(labelText[i], sizeof(labelText[i]), "%s %.2fms###%s", chartNames[i], chartMs[i], chartNames[i]);
				labels[i] = labelText[i];
			}

			if (chartTotal > 0.0f &&
			    ImPlot::BeginPlot("##PieProfile", ImVec2(0, 250), ImPlotFlags_Equal | ImPlotFlags_NoMouseText)) {
				ImPlot::SetupAxes(nullptr, nullptr, ImPlotAxisFlags_NoDecorations, ImPlotAxisFlags_NoDecorations);
				ImPlot::SetupAxesLimits(0, 1, 0, 1, ImGuiCond_Always);
				ImPlot::SetupLegend(ImPlotLocation_East, ImPlotLegendFlags_Outside);

				// Percentage inside the slice, hidden on slices too thin to hold it.
				auto percentLabel = [](double value, char *buff, int size, void *userData) -> int {
					const double percent = value / *(const float *)userData * 100.0;
					if (percent < 5.0) {
						buff[0] = '\0';
						return 0;
					}
					return snprintf(buff, size, "%.0f%%", percent);
				};
				ImPlot::PlotPieChart(labels, chartMs, chartCount, 0.5, 0.5, 0.45, percentLabel, &chartTotal, 90,
				                     ImPlotPieChartFlags_Normalize);
				ImPlot::EndPlot();
			}
		}
		else {
		ImGui::SameLine();
		ImGui::SliderFloat("History", &m_history, 1.0f, 15.0f, "%.1f s");
		ImGui::SameLine();
		ImGui::Checkbox("AutoResize", &m_autoResize);

		// Nothing recorded yet (header opened with the scene paused).
		const bool hasData = !m_profileBuffer[0].Data.empty();
		const float workMs = hasData ? m_profileBuffer[0].GetLastPointY().y : 0.0f;

		if (ImPlot::BeginPlot("##MainProfile", ImVec2(0, 200))) {

			ImPlot::SetupAxes("Time (Seconds)", "Milliseconds");
			// Outside the plot: the entries do not fit over it.
			ImPlot::SetupLegend(ImPlotLocation_East, ImPlotLegendFlags_Outside);
			ImPlot::SetupAxisLimits(ImAxis_X1, m_advprofileTime - m_history, m_advprofileTime, ImGuiCond_Always);
			ImPlot::SetupAxisLimits(ImAxis_Y1, 0, m_axisLimit, m_axisCondition);

			if (ImPlot::IsPlotHovered()) {
				m_axisCondition = ImGuiCond_Once;
			}
			else if (m_autoResize){
				m_axisLimit = workMs + 5;
				m_axisCondition = ImGuiCond_Always;
			}

			if (hasData) {
				for (int group = 0; group < GRAPH_GROUPS; group++) {
					ScrollingBuffer &buffer = m_profileBuffer[group];
					ImPlot::PlotShaded(graphGroupLabels[group], &buffer.Data[0].x, &buffer.Data[0].y, buffer.Data.size(), 0, 0, buffer.Offset, 2 * sizeof(float));
				}
			}

			// Frame budget reference lines.
			double linePos = 1000.0 / 60.0;
			ImPlot::DragLineY(0, &linePos, ImVec4(1, 1, 0, 1), 1, ImPlotDragToolFlags_NoInputs);
			ImPlot::TagY(linePos, ImVec4(1, 1, 0, 1), "60FPS");

			linePos = 1000.0 / 30.0;
			ImPlot::DragLineY(0, &linePos, ImVec4(1, 1, 0, 1), 1, ImPlotDragToolFlags_NoInputs);
			ImPlot::TagY(linePos, ImVec4(1, 1, 0, 1), "30FPS");

			linePos = 1000.0 / 15.0;
			ImPlot::DragLineY(0, &linePos, ImVec4(1, 1, 0, 1), 1, ImPlotDragToolFlags_NoInputs);
			ImPlot::TagY(linePos, ImVec4(1, 1, 0, 1), "15FPS");

			// Work time of the frame (top of the stack) and the frame rate actually reached.
			if (hasData) {
				linePos = workMs;
				ImPlot::DragLineY(0, &linePos, ImVec4(0, 1, 0, 0.5f), 1, ImPlotDragToolFlags_NoInputs);
				ImPlot::TagY(workMs, ImVec4(0, 1, 0, 1), "%.1fms | %.0fFPS", workMs, (1.0f / engine->m_logger.GetAverage()));
			}

			ImPlot::EndPlot();
		}
		}
		ImPlot::PopColormap();
	}

	// Toggle Advanced Profiling.
	m_AdvancedProfiling = ImGui::CollapsingHeader("Advanced Profiling");
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal | ImGuiHoveredFlags_NoSharedDelay)) {
		ImGui::SetTooltip("Activate Advanced Profiling (WARNING: This has a high impact on performance).");
	}
    if (m_AdvancedProfiling) {
		ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.3f, 0.3f, 0.3f, 0.7f)); // Change Background color.
		if (ImGui::BeginChild("Advanced Profiling Panel")) {

			// Draw Advanced Profiling Panel.
			ImGui::SliderFloat("Object Panel Size", &m_ObjectProfiling_PanelSize, 0.1f, 2.0f, "%.1f");

			// Change Font scale.
			ImGui::SetWindowFontScale(m_ObjectProfiling_PanelSize);

			RenderObjectProfiling();

			// Restore Original Font Scale.
			ImGui::SetWindowFontScale(1.0f);

			ImGui::BulletText("Organized list of objects, major/minor performance impact");
			// List of objects, Order of more/less impact on performance.
			if (ImGui::BeginChild("Profiling Objects List", ImVec2(0, 150), true)) {

				EXP_ListValue<KX_GameObject> *objects = KX_GetActiveEngine()->GetScenes()->GetFront()->GetObjectList();

				// Objects removed since the last sort would be dangling pointers: rebuild right away.
				bool stale = m_ObjectsProfiling.empty();
				for (KX_GameObject *gameObj : m_ObjectsProfiling) {
					if (!objects->SearchValue(gameObj)) {
						stale = true;
						break;
					}
				}

				// Update Vector List and sort.
				if (stale || m_sortObjectProfilingDelay >= m_sortObjectProfilingDelay_time) {
					m_ObjectsProfiling.clear(); // clear

					for (KX_GameObject *gameobj : objects) {
						m_ObjectsProfiling.push_back(gameobj);
					}
					std::sort(m_ObjectsProfiling.begin(), m_ObjectsProfiling.end(), sortProfilingObjects);
					m_sortObjectProfilingDelay = 0;
				}

				// Draw list.
				int index = 0;
				for (KX_GameObject *gameObj : m_ObjectsProfiling) {

					char name[128];
					snprintf(name, sizeof(name), "%i - %s", (index + 1), gameObj->GetName().c_str());
					if (ImGui::Selectable(name, false)) { // ToDo
						imgui_KXObSelected = gameObj;
					}
					index++;
				}

				m_sortObjectProfilingDelay++;
			}
			ImGui::EndChild();
		}
		ImGui::EndChild();
		ImGui::PopStyleColor();
	}
}

void KX_DebugMode::RenderImguiDebug_MainMenuTop() {
	//KX_Imgui *imgui = KX_GetActiveEngine()->GetImgui();

	if (ImGui::BeginMainMenuBar())
	{
		ImGui::TextColored(ImVec4(0, 255, 0, 255), "Debug Mode");
		ImGui::Spacing();
		ImGui::TextUnformatted("GameEngine Options:");

		if (ImGui::Checkbox("Debug Physics", &imgui_showDebugPhys)) {
#ifdef WITH_BULLET
			if (imgui_showDebugPhys) {
				KX_GetActiveScene()->GetPhysicsEnvironment()->SetDebugMode(btIDebugDraw::DBG_DrawWireframe | btIDebugDraw::DBG_DrawAabb | btIDebugDraw::DBG_DrawContactPoints |
																		   btIDebugDraw::DBG_DrawText | btIDebugDraw::DBG_DrawConstraintLimits | btIDebugDraw::DBG_DrawConstraints);
			}
			/* Disable */
			else { KX_GetActiveScene()->GetPhysicsEnvironment()->SetDebugMode(0); }
#endif // WITH_BULLET
		}
		if (ImGui::Checkbox("Show Armatures", &imgui_showArmatures)) {
			KX_GetActiveEngine()->SetShowArmatures(imgui_showArmatures == 1 ? KX_DebugOption::FORCE : KX_DebugOption::DISABLE);
		}
		if (ImGui::Checkbox("Show Bounding Box", &imgui_showBoundingBox)) {
			KX_GetActiveEngine()->SetShowBoundingBox(imgui_showBoundingBox == 1 ? KX_DebugOption::FORCE : KX_DebugOption::DISABLE);
		}
		if (ImGui::Checkbox("Show Camera Frustum", &imgui_showCameraFrustum)) {
			KX_GetActiveEngine()->SetShowCameraFrustum(imgui_showCameraFrustum == 1 ? KX_DebugOption::FORCE : KX_DebugOption::DISABLE);
		}
		if (ImGui::Checkbox("Show Shadow Frustum", &imgui_showShadowFrustum)) {
			KX_GetActiveEngine()->SetShowShadowFrustum(imgui_showShadowFrustum == 1 ? KX_DebugOption::FORCE : KX_DebugOption::DISABLE);
		}
		if (ImGui::Checkbox("Show Vehicle Debug", &imgui_showVehicleDebug)) {
			KX_GetActiveEngine()->SetShowVehicleDebug(imgui_showVehicleDebug == 1 ? KX_DebugOption::FORCE : KX_DebugOption::DISABLE);
		}
		ImGui::Checkbox("Vehicle Lab", &imgui_showVehicleLab);
		// The flag may already be on (scene setting or -g show_render_queries), so read it back
		// every frame: otherwise the box shows unchecked while the panel is being drawn.
		imgui_showRenderQueries = KX_GetActiveEngine()->GetFlag(KX_KetsjiEngine::SHOW_RENDER_QUERIES);
		if (ImGui::Checkbox("Show Render Queries", &imgui_showRenderQueries)) {
			KX_GetActiveEngine()->SetFlag(KX_KetsjiEngine::SHOW_RENDER_QUERIES, imgui_showRenderQueries);
		}

		// Center Align Text
		float posX = ((ImGui::GetWindowWidth() / 2) 
					 - ImGui::GetScrollX() - 2 * ImGui::GetStyle().ItemSpacing.x);

		if (posX > ImGui::GetCursorPosX()) {
			ImGui::SetCursorPosX(posX);
		}
		
		// Exit Game Button
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(123, 0, 0, 255));
		if (ImGui::Button(ICON_FK_STOP "")) {
			KX_GetActiveEngine()->RequestExit(KX_ExitInfo::QUIT_GAME);
		}
		ImGui::PopStyleColor();

		//  Pause Scene Button
		bool paused = KX_GetActiveScene()->IsSuspended();
		if (paused) {
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(123, 0, 0, 255));
		}

		if (ImGui::Button(ICON_FK_PAUSE "")) {
			if (KX_GetActiveScene()->IsSuspended()) {
				for (KX_Scene *scene : KX_GetActiveEngine()->GetScenes()) {
					scene->Resume();
				}
				imgui_suspendedScene = false;
			}
			else {
				for (KX_Scene *scene : KX_GetActiveEngine()->GetScenes()) {
					scene->Suspend();
				}
				imgui_suspendedScene = true;
			}
		}

		if (paused) {
			ImGui::PopStyleColor();
		}

		/* Hacky: Extremely garbage code below, I thought it best to do a trick for the frame advance button because */
		/* I would have to make several scene update calls here, or to avoid code replication from KetsjiEngine create a - */
		/* special function for updating the whole scene at KetsjiEngine. */
		/* */
		/* The trick is simple, right after pressing the button it will Resume() the scene, */
		/* in the next frame it will go back and check if the scene was suspended to know if the scene was suspended before by debug mode, if so it suspends the scene again. */
		if (imgui_suspendedScene && !KX_GetActiveScene()->m_suspend) {
			for (KX_Scene *scene : KX_GetActiveEngine()->GetScenes()) {
				scene->Suspend();
			}
		}

		// Resume Scene Button
		if (ImGui::Button(ICON_FK_FORWARD "")) {
			for (KX_Scene *scene : KX_GetActiveEngine()->GetScenes()) {
				scene->Resume();
			}
		}

		// Camera Controller Button
		if (ImGui::Button(ICON_FK_CAMERA "")) {
			SCA_IInputDevice *inputDevice = KX_GetActiveEngine()->GetInputDevice();
			bool use_active = inputDevice->GetInput(SCA_IInputDevice::LEFTSHIFTKEY).Find(SCA_InputEvent::ACTIVE);
			this->EnableCameraController(KX_GetActiveEngine()->GetScenes()->GetFront()->GetActiveCamera(), use_active);
		}

		if (ImGui::IsItemHovered()) {
			ImGui::SetTooltip("Take control of the dev cam from the active camera. Hold LEFTSHIFT to take control of the active camera.");
		}
		
		// Right Align Text
		bool allowMouse = KX_GetActiveEngine()->GetCanvas()->GetDebugModeAllowMouse();
		std::string text = ICON_FK_MOUSE_POINTER "Press [F1] to %s mouse rights    ";
		std::string textHideDM = ICON_FK_GNU_SOCIAL "[F2] to hide Debug Mode    ";

		const float textSize = (ImGui::CalcTextSize(text.c_str()).x + ImGui::CalcTextSize(textHideDM.c_str()).x);
		posX = (ImGui::GetCursorPosX() + ImGui::GetColumnWidth() - textSize
				- ImGui::GetScrollX() - 2 * ImGui::GetStyle().ItemSpacing.x);

		if (posX > ImGui::GetCursorPosX()) {
			ImGui::SetCursorPosX(posX);
		}
		
		ImGui::TextColored(allowMouse ? ImVec4(1.0f, 1.0f, 1.0f, 1.0f) : ImVec4(0.5f, 0.5f, 0.5f, 1.0f), 
						   text.c_str(), allowMouse ? "release" : "get");

		ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), textHideDM.c_str());

		ImGui::EndMainMenuBar();
	}
}

/* Sub-Menus */
void KX_DebugMode::RenderCameraControllPanel() {
	ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking;
	ImVec2 center = ImGui::GetMainViewport()->GetCenter();
	center.y += 150;
	ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));

	ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
	ImGui::SetNextWindowBgAlpha(0.5f); // Transparent background
	if (ImGui::Begin("CameraControllPanel", nullptr, window_flags)) {
		ImGui::TextUnformatted("(left-click to stop)");
		ImGui::Text("Speed: %.2f", m_cameraSpeed);
		ImGui::Separator();
		//ImGui::Text("Potato");
	}
	ImGui::End();
	ImGui::PopStyleColor();

	/// Camera Speed
	SCA_IInputDevice *inputDevice = KX_GetActiveEngine()->GetInputDevice();
	int mouseWheelUp = inputDevice->GetInput(SCA_IInputDevice::WHEELUPMOUSE).Find(SCA_InputEvent::ACTIVE);
	int mouseWheelDown = inputDevice->GetInput(SCA_IInputDevice::WHEELDOWNMOUSE).Find(SCA_InputEvent::ACTIVE);

	if ((mouseWheelUp && m_cameraSpeed <= 9.8f) || (mouseWheelDown && m_cameraSpeed > 0.01f)) {
		int wheeldir = (mouseWheelUp - mouseWheelDown);
		float add = m_cameraSpeed < 0.2f ? 0.01f : 
		            m_cameraSpeed < 2.0f ? 0.1f : 0.5f;

		m_cameraSpeed += add * wheeldir;
	}
}

void KX_DebugMode::RenderGameObjectPanel() {
	/** Frame ImVec2(250, 150) **/
	ImGui::BeginChild("KX_GameObjectValues", ImVec2(0, 0), true);

	KX_GameObject *gameObj = imgui_KXObSelected;
	
	ImGui::TextUnformatted("Transforms:");

	ImGui::SameLine();
	ImGui::TextUnformatted("Delete GameObject");
	ImGui::SameLine();

	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(255, 0, 0, 255));
	if (ImGui::Button("X")) {
		// Delete the KX_GameObject
		gameObj->GetScene()->DelayedRemoveObject(gameObj);
		imgui_KXObSelected = nullptr;

		ImGui::PopStyleColor();
		ImGui::EndChild();
		return;
	}
	ImGui::PopStyleColor();

	/* Position */
	float worldPos[3] = { gameObj->NodeGetWorldPosition().x,
						  gameObj->NodeGetWorldPosition().y,
						  gameObj->NodeGetWorldPosition().z
	};

	if (ImGui::DragFloat3("Position", worldPos, 0.1f)) {
		gameObj->NodeSetWorldPosition(mathfu::vec3(worldPos[0], worldPos[1], worldPos[2]));
		gameObj->NodeUpdate();
	}

	/* Rotation */
	mathfu::vec3 rotEuler = gameObj->NodeGetWorldOrientation().GetEuler();
	float worldRot[3] = { rotEuler.x,
						  rotEuler.y,
						  rotEuler.z
	};

	if (ImGui::DragFloat3("Rotation", worldRot, 0.1f)) {
		gameObj->NodeSetGlobalOrientation(mathfu::vec3(worldRot[0], worldRot[1], worldRot[2]));
	}

	/* Scaling */
	float worldScaling[3] = { gameObj->NodeGetWorldScaling().x,
							  gameObj->NodeGetWorldScaling().y,
							  gameObj->NodeGetWorldScaling().z
	};

	if (ImGui::DragFloat3("Scaling", worldScaling, 0.1f)) {
		gameObj->NodeSetWorldScale(mathfu::vec3(worldScaling[0], worldScaling[1], worldScaling[2]));
	}

	if (gameObj->IsDynamic()) {
		ImGui::NewLine();
		ImGui::TextUnformatted("Physics");

		/* Suspend/Restore Physics */
		if (ImGui::Button("Suspend Physics")) {
			gameObj->SuspendPhysics(false);
		}
		ImGui::SameLine();
		if (ImGui::Button("RestorePhysics")) {
			gameObj->RestorePhysics();
		}

		/* Rigid Body */
		if (ImGui::Button("Disable RigidBody")) {
			gameObj->PyDisableRigidBody();
		}
		ImGui::SameLine();
		if (ImGui::Button("Enable RigidBody")) {
			gameObj->PyEnableRigidBody();
		}
	}

	ImGui::EndChild();
}

void KX_DebugMode::LogicEventAdd(const void *brick, int kind, const std::string &text)
{
	const double time = KX_GetActiveEngine()->GetLogicTime();
	LogicEvent ev = {brick, kind, text, time, 1};
	for (auto it = m_logicHistory.begin(); it != m_logicHistory.end(); ++it) {
		if (it->brick == brick && it->kind == kind && it->text == text) {
			ev.count = it->count + 1;
			m_logicHistory.erase(it);
			break;
		}
	}
	m_logicHistory.insert(m_logicHistory.begin(), ev);
	if (m_logicHistory.size() > 50) {
		m_logicHistory.pop_back();
	}

	if (m_logicBreak.count(brick) && !imgui_suspendedScene) {
		for (KX_Scene *scene : KX_GetActiveEngine()->GetScenes()) {
			scene->Suspend();
		}
		imgui_suspendedScene = true;
	}
}

/* Read only view of the logic bricks of the selected object: what is on now and what fired
 * recently (the highlight fades in one second). */
void KX_DebugMode::RenderGameObjectLogic(KX_GameObject *gameObj)
{
	if (gameObj->GetSensors().empty() && gameObj->GetControllers().empty() && gameObj->GetActuators().empty()) {
		return;
	}
	ImGui::SetNextWindowSize(ImVec2(360.0f, 420.0f), ImGuiCond_FirstUseEver);
	const bool open = ImGui::Begin("Logic Bricks");
	if (!open) {
		ImGui::End();
		return;
	}
	ImGui::Text("%s", gameObj->GetName().c_str() + (gameObj->GetName().compare(0, 2, "OB") == 0 ? 2 : 0));

	if (m_logicObject != gameObj) {
		m_logicObject = gameObj;
		m_logicLastFire.clear();
		m_logicLastOn.clear();
		m_logicHistory.clear();
		m_logicLastEnd.clear();
		m_logicLastRise.clear();
		m_logicBreak.clear();
		// the actuators that already finished before the selection are not news
		for (SCA_IActuator *act : gameObj->GetActuators()) {
			m_logicLastEnd[act] = {act->GetFinishCount(), act->GetEndReason()};
		}
	}
	const double now = ImGui::GetTime();
	const ImVec4 colOn(0.35f, 0.9f, 0.35f, 1.0f);
	const ImVec4 colOff(0.55f, 0.55f, 0.55f, 1.0f);
	const ImVec4 colFire(1.0f, 0.85f, 0.2f, 1.0f);

	// rising edge -> fire time; returns the color of the row
	// rises: how many times the brick started (sensors and actuators count it themselves, so one
	// tick pulses between two frames are not lost), ~0u when only the current state is known
	auto rowColor = [&](const void *key, bool on, bool inState, const char *what, unsigned int rises) -> ImVec4 {
		bool &last = m_logicLastOn[key];
		bool fired = on && !last;
		if (rises != ~0u) {
			const auto seen = m_logicLastRise.find(key);
			fired = seen != m_logicLastRise.end() && seen->second != rises;
			m_logicLastRise[key] = rises;
		}
		if (fired) {
			m_logicLastFire[key] = now;
			LogicEventAdd(key, 0, what);
		}
		last = on;
		const auto it = m_logicLastFire.find(key);
		const float fade = (it == m_logicLastFire.end()) ? 0.0f : 1.0f - (float)(now - it->second);
		ImVec4 base = on ? colOn : colOff;
		if (!inState) {
			base.w = 0.45f;
		}
		if (fade > 0.0f) {
			base.x += (colFire.x - base.x) * fade;
			base.y += (colFire.y - base.y) * fade;
			base.z += (colFire.z - base.z) * fade;
			base.w = 1.0f;
		}
		return base;
	};

	/* States: 30 boxes, the active ones lit. */
	const unsigned int state = gameObj->GetState();
	// the names given in the editor travel in the object data
	const Object *blenderObj = gameObj->GetBlenderObject();
	auto stateName = [&](int i) -> const char * {
		return (blenderObj && blenderObj->state_names[i][0]) ? blenderObj->state_names[i] : nullptr;
	};
	ImGui::TextUnformatted("State");
	for (int i = 0; i < 30; ++i) {
		if (i % 15 != 0) {
			ImGui::SameLine(0.0f, 2.0f);
		}
		else if (i != 0) {
			ImGui::Dummy(ImVec2(37.0f, 0.0f));
			ImGui::SameLine(0.0f, 2.0f);
		}
		else {
			ImGui::SameLine();
		}
		const bool lit = (state & (1u << i)) != 0;
		ImGui::PushID(i);
		ImGui::PushStyleColor(ImGuiCol_Button, lit ? ImVec4(0.25f, 0.6f, 0.25f, 1.0f) : ImVec4(0.2f, 0.2f, 0.2f, 1.0f));
		ImGui::Button(lit ? "#" : " ", ImVec2(14.0f, 14.0f));
		if (ImGui::IsItemHovered()) {
			const char *sname = stateName(i);
			ImGui::SetTooltip("State %d%s%s%s", i + 1, sname ? ": " : "", sname ? sname : "", lit ? " (active)" : "");
		}
		ImGui::PopStyleColor();
		ImGui::PopID();
	}
	// the active states in words
	std::string active;
	for (int i = 0; i < 30; ++i) {
		if (state & (1u << i)) {
			const char *sname = stateName(i);
			active += (active.empty() ? "" : ", ") + (sname ? std::string(sname) : std::to_string(i + 1));
		}
	}
	ImGui::TextColored(ImVec4(0.35f, 0.9f, 0.35f, 1.0f), "Active: %s", active.empty() ? "none" : active.c_str());

	// the brick name: a click marks it to pause the game when it fires
	auto brickName = [&](const void *key, const ImVec4 &col, const std::string &name) {
		const bool marked = m_logicBreak.count(key) != 0;
		ImGui::PushStyleColor(ImGuiCol_Text, marked ? ImVec4(1.0f, 0.35f, 0.3f, 1.0f) : col);
		ImGui::PushID(key);
		if (ImGui::Selectable(((marked ? "* " : "") + name).c_str(), false, ImGuiSelectableFlags_None)) {
			if (marked) {
				m_logicBreak.erase(key);
			}
			else {
				m_logicBreak.insert(key);
			}
		}
		ImGui::PopID();
		ImGui::PopStyleColor();
		if (ImGui::IsItemHovered()) {
			ImGui::SetTooltip(marked ? "Click: stop pausing when it fires" : "Click: pause the game when it fires");
		}
	};

	const ImGuiTableFlags tableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp;

	/* Sensors: positive now. */
	if (!gameObj->GetSensors().empty() && ImGui::BeginTable("LogicSensors", 2, tableFlags)) {
		ImGui::TableSetupColumn("Sensor");
		ImGui::TableSetupColumn("Positive");
		ImGui::TableHeadersRow();
		for (SCA_ISensor *sens : gameObj->GetSensors()) {
			const bool on = sens->GetState();
			const ImVec4 col = rowColor(sens, on, !sens->IsNoLink(), ("sensor " + sens->GetName() + " positive").c_str(),
			                             sens->GetRiseCount());
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			brickName(sens, col, sens->GetName());
			ImGui::TableNextColumn();
			ImGui::TextColored(col, "%s", on ? "yes" : "-");
		}
		ImGui::EndTable();
	}

	/* Controllers: in the active state or not, the highlight follows the linked sensors. */
	if (!gameObj->GetControllers().empty() && ImGui::BeginTable("LogicControllers", 2, tableFlags)) {
		ImGui::TableSetupColumn("Controller");
		ImGui::TableSetupColumn("State");
		ImGui::TableHeadersRow();
		for (SCA_IController *cont : gameObj->GetControllers()) {
			const bool inState = (cont->GetStateMask() & state) != 0;
			bool on = false;
			for (SCA_ISensor *sens : cont->GetLinkedSensors()) {
				on |= sens->GetState();
			}
			const ImVec4 col = rowColor(cont, inState && on, inState, ("controller " + cont->GetName()).c_str(), ~0u);
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			brickName(cont, col, cont->GetName());
			ImGui::TableNextColumn();
			int first = 0;
			while (first < 30 && !(cont->GetStateMask() & (1u << first))) {
				++first;
			}
			const char *sname = (first < 30) ? stateName(first) : nullptr;
			if (first == 30) {
				ImGui::TextColored(col, "off");
			}
			else if (sname) {
				ImGui::TextColored(col, "%s (%s)", inState ? "active" : "off", sname);
			}
			else {
				ImGui::TextColored(col, "%s (%d)", inState ? "active" : "off", first + 1);
			}
		}
		ImGui::EndTable();
	}

	/* Actuators: running now, how many times it finished and why it stopped last. */
	if (!gameObj->GetActuators().empty() && ImGui::BeginTable("LogicActuators", 4, tableFlags)) {
		ImGui::TableSetupColumn("Actuator");
		ImGui::TableSetupColumn("Running");
		ImGui::TableSetupColumn("Finished");
		ImGui::TableSetupColumn("Last end");
		ImGui::TableHeadersRow();
		static const char *endNames[] = {"-", "finished", "cancelled", "failed"};
		for (SCA_IActuator *act : gameObj->GetActuators()) {
			const bool on = !act->QEmpty();
			const ImVec4 col = rowColor(act, on, true, ("actuator " + act->GetName() + " started").c_str(),
			                             act->GetStartCount());
			const int reason = act->GetEndReason();
			std::pair<unsigned int, int> &lastEnd = m_logicLastEnd[act];
			if (lastEnd.first != act->GetFinishCount() || lastEnd.second != reason) {
				if (reason > 0 && reason < 4) {
					LogicEventAdd(act, 1, "actuator " + act->GetName() + " " + endNames[reason]);
				}
				lastEnd = {act->GetFinishCount(), reason};
			}
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			brickName(act, col, act->GetName());
			ImGui::TableNextColumn();
			ImGui::TextColored(col, "%s", on ? "yes" : "-");
			ImGui::TableNextColumn();
			ImGui::TextColored(col, "%u", act->GetFinishCount());
			ImGui::TableNextColumn();
			ImGui::TextColored(col, "%s", (reason >= 0 && reason < 4) ? endNames[reason] : "-");
		}
		ImGui::EndTable();
	}

	/* History: the last 50 different events, newest first. */
	if (ImGui::CollapsingHeader("History", ImGuiTreeNodeFlags_DefaultOpen)) {
		if (ImGui::SmallButton("Clear")) {
			m_logicHistory.clear();
		}
		ImGui::SameLine();
		ImGui::TextDisabled("click a brick name to pause when it fires");
		if (ImGui::BeginTable("LogicHistory", 3, tableFlags | ImGuiTableFlags_ScrollY, ImVec2(0.0f, 180.0f))) {
			ImGui::TableSetupColumn("Time", ImGuiTableColumnFlags_WidthFixed, 52.0f);
			ImGui::TableSetupColumn("Event");
			ImGui::TableSetupColumn("x", ImGuiTableColumnFlags_WidthFixed, 34.0f);
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableHeadersRow();
			for (const LogicEvent &ev : m_logicHistory) {
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::Text("%.2f", ev.time);
				ImGui::TableNextColumn();
				if (m_logicBreak.count(ev.brick)) {
					ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), "%s", ev.text.c_str());
				}
				else {
					ImGui::TextUnformatted(ev.text.c_str());
				}
				ImGui::TableNextColumn();
				ImGui::Text("%u", ev.count);
			}
			ImGui::EndTable();
		}
	}
	ImGui::End();
}

void KX_DebugMode::RenderObjectProfiling() {
  KX_Scene *scene = KX_GetActiveEngine()->GetScenes()->GetFront();
  EXP_ListValue<KX_GameObject> *objects = scene->GetObjectList();

  int index = 0;
  for (KX_GameObject *gameobj : objects) {
    bool isCamera = (gameobj == scene->GetActiveCamera());

	// get profiling.
    KX_GameObject::DebugProfilingData debugData = gameobj->GetDebugTimeProfiling();
    float logicTime = debugData.m_time_components * 1000.0f;
    float animTime = debugData.m_time_animation * 1000.0f;

	if (!debugData.m_render) {
		continue;
	}

	const char *profilingBase = R"(%s%s Object Name: %s
 Logic: %.4fms
 Animation: %.4fms)";

	// Format Text.
    char profilingText[256];
    snprintf(profilingText, sizeof(profilingText), profilingBase,
		isCamera ? R"( Active Camera Profile
)" : "",
		ICON_FK_INFO_CIRCLE, 
		gameobj->GetName().c_str(), 
		logicTime, animTime);

	
    ImVec2 window_size = ImGui::GetWindowViewport()->WorkSize;
    ImVec2 toScreenProj = !isCamera ? GetGameObjectProjectedOnScreen(gameobj) : ImVec2(window_size.x * 0.5f, window_size.y * 0.8f);

	// Render Quad. for better view.
	ImVec2 textSize = ImGui::CalcTextSize(profilingText);
	ImVec2 rectMax = ImVec2(toScreenProj.x + textSize.x, toScreenProj.y + textSize.y);
    ImGui::GetBackgroundDrawList()->AddRectFilled(toScreenProj, rectMax, ImColor(0.2f, 0.2f, 0.2f, 0.85f));

	// Render Text.
    ImGui::GetBackgroundDrawList()->AddText(toScreenProj, IM_COL32(255, 255, 255, 255), profilingText);
    index++;
  }
}

/* Events Process */
void KX_DebugMode::ProcessDebugEvents() {
	SCA_IInputDevice *inputDevice = KX_GetActiveEngine()->GetInputDevice();

	/* Debug Mode Camera Controll */
	if (imgui_controllActiveCamera) {
		KX_Scene *scene = KX_GetActiveEngine()->GetScenes()->GetFront();
		float dt = KX_GetActiveEngine()->GetEngineDeltaTime();
		mathfu::vec3 dloc(0, 0, 0);

		/// Movement
		if (inputDevice->GetInput(SCA_IInputDevice::WKEY).Find(SCA_InputEvent::ACTIVE)) { dloc.z = -m_cameraSpeed; }
		else if (inputDevice->GetInput(SCA_IInputDevice::SKEY).Find(SCA_InputEvent::ACTIVE)) { dloc.z = m_cameraSpeed; }
		if (inputDevice->GetInput(SCA_IInputDevice::AKEY).Find(SCA_InputEvent::ACTIVE)) { dloc.x = -m_cameraSpeed; }
		else if (inputDevice->GetInput(SCA_IInputDevice::DKEY).Find(SCA_InputEvent::ACTIVE)) { dloc.x = m_cameraSpeed; }

		if (inputDevice->GetInput(SCA_IInputDevice::QKEY).Find(SCA_InputEvent::ACTIVE)) { dloc.y = -m_cameraSpeed; }
		else if (inputDevice->GetInput(SCA_IInputDevice::EKEY).Find(SCA_InputEvent::ACTIVE)) { dloc.y = m_cameraSpeed; }

		// Camera Run
		if (inputDevice->GetInput(SCA_IInputDevice::LEFTSHIFTKEY).Find(SCA_InputEvent::ACTIVE)) {
			dloc *= 2;
		}

		// ApplyMovement
		scene->GetActiveCamera()->ApplyMovement((dloc * 60) * dt, true);

		/// MouseLook
		KX_GetActiveEngine()->GetPythonMouse()->Recenter(true);
		mathfu::vec2 mouseDelta = KX_GetActiveEngine()->GetPythonMouse()->GetDeltaPosition(true);
		
		// ApplyRotation
		scene->GetActiveCamera()->ApplyRotation(mathfu::vec3(0, 0, (mouseDelta.x * 60) * dt), false);
		scene->GetActiveCamera()->ApplyRotation(mathfu::vec3((mouseDelta.y * 60) * dt, 0, 0), true);

		/// DeActivate Controll
		if (inputDevice->GetInput(SCA_IInputDevice::LEFTMOUSE).Find(SCA_InputEvent::JUSTRELEASED)) {
			imgui_controllActiveCamera = false;
			KX_GetActiveEngine()->GetCanvas()->SetMouseState(RAS_ICanvas::MOUSE_NORMAL);
		}
	}
	if (m_pickSceneObject) {
		GetGameObjectOnTheScreen();
	}

	/* Hide DebugMode */
	if (inputDevice->GetInput(SCA_IInputDevice::F2KEY).Find(SCA_InputEvent::JUSTRELEASED)) {
		m_hideDebugMode = !m_hideDebugMode; // Switch
	}
}

ImVec2 KX_DebugMode::GetGameObjectProjectedOnScreen(KX_GameObject *gameObj)
{
  mathfu::vec3 gameObjScreenSpace = mt::vec3(gameObj->NodeGetWorldPosition());
  gameObjScreenSpace = gameObj->GetScene()->GetActiveCamera()->GetObjectProjectedOnScreenSpace(
      gameObjScreenSpace);

  ImVec2 window_size = ImGui::GetWindowViewport()->WorkSize;
  ImVec2 ObjectScreen = ImVec2(gameObjScreenSpace.x, gameObjScreenSpace.y);

  // Convert game object screen space to ImGui screen space
  return ImVec2(ObjectScreen.x * window_size.x, ObjectScreen.y * window_size.y);
}

void KX_DebugMode::DrawCircleProjectedOnObject(KX_GameObject *gameObj)
{
  /* Render Custom Circle */
  // Convert game object screen space to ImGui screen space
  ImVec2 ImGuiScreenSpace = GetGameObjectProjectedOnScreen(gameObj);

  // std::cout << window_size.x << "//" << ImGuiScreenSpace.x << "\n";
  ImGui::GetBackgroundDrawList()->AddCircle(ImGuiScreenSpace, 50, IM_COL32(0, 255, 0, 200), 0, 10);
}

void KX_DebugMode::GetGameObjectOnTheScreen() {
	SCA_IInputDevice *inputDevice = KX_GetActiveEngine()->GetInputDevice();
	bool mouseLeftPressed = inputDevice->GetInput(SCA_IInputDevice::LEFTMOUSE).Find(SCA_InputEvent::JUSTRELEASED);
	bool mouseRightPressed = inputDevice->GetInput(SCA_IInputDevice::RIGHTMOUSE).Find(SCA_InputEvent::JUSTRELEASED);

	if (mouseLeftPressed) {

		// Mouse Position Normalized
		float x_coord, y_coord;
		x_coord = KX_GetActiveEngine()->GetCanvas()->GetMouseNormalizedX(inputDevice->GetInput(SCA_IInputDevice::MOUSEX).m_values[0]);
		y_coord = KX_GetActiveEngine()->GetCanvas()->GetMouseNormalizedY(inputDevice->GetInput(SCA_IInputDevice::MOUSEY).m_values[0]);

		// Raycast to Front Scene.
		KX_GameObject::RayCastData rayData = KX_GetActiveEngine()->GetScenes()->GetFront()->GetActiveCamera()->GetScreenRayCast(
        x_coord, y_coord, 100, nullptr);
		if (rayData.m_hitObject) {
			imgui_KXObSelected = rayData.m_hitObject;
			m_pickSceneObject = false;
		}
	}

	if (mouseRightPressed) {
		imgui_KXObSelected = nullptr;
		m_pickSceneObject = false;
	}
}

void KX_DebugMode::EnableCameraController(KX_Camera *camera, bool use_active)
{
  KX_Scene *scene = KX_GetActiveEngine()->GetScenes()->GetFront();

  imgui_controllActiveCamera = true;
  imgui_blockInputEvents = true;

  if (!use_active) {
	  /* Here we will check if the selected camera is the devCam, if it is not,         */
	  /* we will create a new camera and place it in the position of the active camera, */
	  /* then we will make it the active camera and control it.                         */
	  KX_Camera *devCam = scene->GetCameraList()->FindValue("__default__cam__");

	  if (!devCam) {
		KX_GetActiveEngine()->CreateTemporaryCamera(scene, false);
		devCam = scene->GetCameraList()->FindValue("__default__cam__");
	  }
	  if (camera) {
		devCam->SetLens(camera->GetLens());
		devCam->NodeSetWorldPosition(camera->NodeGetWorldPosition());
		devCam->NodeSetGlobalOrientation(camera->NodeGetWorldOrientation());
	  }
	  scene->SetActiveCamera(devCam);
  }

  imgui_cameraSelected = (scene->GetCameraList()->GetCount() - 1);

  KX_GetActiveEngine()->GetCanvas()->SetMouseState(RAS_ICanvas::MOUSE_INVISIBLE);
  KX_GetActiveEngine()->GetPythonMouse()->Recenter(true);
}

void KX_DebugMode::SaveDebugMode_Values() {
	KX_Imgui *imgui = KX_GetActiveEngine()->GetImgui();

	imgui->OpenImgui_Config_ToSave("KX_DebugMode");

	imgui->WriteBoolValue("m_hideDebugMode", m_hideDebugMode);
	imgui->WriteBoolValue("m_autoResize", m_autoResize);
	imgui->WriteFloatValue("m_history", m_history);
	imgui->WriteIntValue("m_axisCondition", (int)m_axisCondition);
	imgui->WriteFloatValue("m_axisLimit", m_axisLimit);
	imgui->WriteFloatValue("m_cameraSpeed", m_cameraSpeed);
	imgui->WriteFloatValue("m_profileSize", m_profileSize);
	imgui->WriteFloatValue("m_debugPropertiesSize", m_debugPropertiesSize);

	imgui->SaveAndCloseImgui_Config();
}

void KX_DebugMode::LoadDebugMode_Values() {
  KX_Imgui *imgui = KX_GetActiveEngine()->GetImgui();

  imgui->OpenImgui_Config_ToLoad();

  bool found = imgui->LoadSection_Config("KX_DebugMode");

  if (!found) {
    return;
  }

  // Load vars ... Keep in sync with SaveDebugMode_Values!!
  m_hideDebugMode = imgui->LoadBoolValue(m_hideDebugMode);
  m_autoResize = imgui->LoadBoolValue(m_autoResize);
  m_history = imgui->LoadFloatValue(m_history);
  m_axisCondition = imgui->LoadIntValue(m_axisCondition);
  m_axisLimit = imgui->LoadFloatValue(m_axisLimit);
  m_cameraSpeed = imgui->LoadFloatValue(m_cameraSpeed);
  m_profileSize = imgui->LoadFloatValue(m_profileSize);
  m_debugPropertiesSize = imgui->LoadFloatValue(m_debugPropertiesSize);

  imgui->CloseImgui_Config();
}
