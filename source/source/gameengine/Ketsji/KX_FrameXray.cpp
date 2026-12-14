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
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file gameengine/Ketsji/KX_FrameXray.cpp
 *  \ingroup ketsji
 */

#include "KX_FrameXray.h"

#include "GPU_glew.h"
#include "imgui.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
#  define FRAME_XRAY_SUPPORTED
#endif

namespace KX_FrameXray {

bool g_enabled = false;

namespace {

/// Width of the sheets kept on the GPU.
const int THUMB_WIDTH = 640;

struct Sheet {
	unsigned int texture = 0;
	int width = 0;
	int height = 0;
	bool captured = false; ///< In this frame.
};

Sheet sheets[STAGE_TOT];
unsigned int thumbFbo = 0;
/* Same size and format of the source, to resolve multisample before scaling. */
unsigned int resolveFbo = 0;
unsigned int resolveBuffer = 0;
int resolveWidth = 0;
int resolveHeight = 0;
int resolveFormat = 0;

/* Panel. */
bool visible[STAGE_TOT] = {true, true, true, true};
int isolated = -1;
bool horizontal = false;
float gap = 0.8f;
float size = 320.0f;

void FreeGpu()
{
	for (Sheet& sheet : sheets) {
		if (sheet.texture) {
			glDeleteTextures(1, &sheet.texture);
		}
		sheet = Sheet();
	}
	if (thumbFbo) {
		glDeleteFramebuffers(1, &thumbFbo);
		thumbFbo = 0;
	}
	if (resolveFbo) {
		glDeleteFramebuffers(1, &resolveFbo);
		glDeleteRenderbuffers(1, &resolveBuffer);
		resolveFbo = resolveBuffer = 0;
		resolveWidth = resolveHeight = resolveFormat = 0;
	}
}

#ifdef FRAME_XRAY_SUPPORTED
/// Internal format of the color read from the bound read framebuffer (a resolve needs the same one).
int ReadFormat(bool window)
{
	if (window) {
		return GL_RGBA8;
	}
	GLint type = 0, name = 0, format = GL_RGBA8, previous = 0;
	glGetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
	                                      GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
	if (type != GL_RENDERBUFFER) {
		return format;
	}
	glGetFramebufferAttachmentParameteriv(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
	                                      GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &name);
	glGetIntegerv(GL_RENDERBUFFER_BINDING, &previous);
	glBindRenderbuffer(GL_RENDERBUFFER, name);
	glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_INTERNAL_FORMAT, &format);
	glBindRenderbuffer(GL_RENDERBUFFER, previous);
	return format;
}
#endif

}  // namespace

bool Supported()
{
#ifdef FRAME_XRAY_SUPPORTED
	return true;
#else
	return false;
#endif
}

void BeginFrame()
{
	if (!g_enabled) {
		if (thumbFbo) {
			FreeGpu();
		}
		return;
	}
	for (Sheet& sheet : sheets) {
		sheet.captured = false;
	}
}

void Release()
{
	g_enabled = false;
	if (thumbFbo) {
		FreeGpu();
	}
}

void Capture(Stage stage, int width, int height, bool window)
{
#ifdef FRAME_XRAY_SUPPORTED
	if (!g_enabled) {
		return;
	}

	GLint readFbo = 0, drawFbo = 0, readBuffer = 0, textureBinding = 0, samples = 0;
	GLint rect[4] = {0, 0, width, height};
	GLfloat clearColor[4];
	GLboolean colorMask[4];
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &textureBinding);
	const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
	glGetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);
	glGetBooleani_v(GL_COLOR_WRITEMASK, 0, colorMask); // only buffer 0 is touched (MRT)

	const GLint source = window ? 0 : drawFbo;
	if (window) {
		/* The window can be a region of a bigger one (game played inside the editor). */
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
		glGetIntegerv(GL_VIEWPORT, rect);
	}
	if (rect[2] <= 0 || rect[3] <= 0 || (!window && source == 0)) {
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFbo);
		return;
	}
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, source);
	glGetIntegerv(GL_SAMPLES, &samples); // of the bound draw framebuffer
	glBindFramebuffer(GL_READ_FRAMEBUFFER, source);
	glGetIntegerv(GL_READ_BUFFER, &readBuffer);
	glReadBuffer(window ? GL_BACK : GL_COLOR_ATTACHMENT0);
	glDisable(GL_SCISSOR_TEST);

	if (!thumbFbo) {
		glGenFramebuffers(1, &thumbFbo);
	}

	int x0 = rect[0], y0 = rect[1], x1 = rect[0] + rect[2], y1 = rect[1] + rect[3];
	if (samples > 0) {
		const int format = ReadFormat(window);
		if (!resolveFbo) {
			glGenFramebuffers(1, &resolveFbo);
			glGenRenderbuffers(1, &resolveBuffer);
		}
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolveFbo);
		if (x1 != resolveWidth || y1 != resolveHeight || format != resolveFormat) {
			GLint previous = 0;
			glGetIntegerv(GL_RENDERBUFFER_BINDING, &previous);
			glBindRenderbuffer(GL_RENDERBUFFER, resolveBuffer);
			glRenderbufferStorage(GL_RENDERBUFFER, format, x1, y1);
			glBindRenderbuffer(GL_RENDERBUFFER, previous);
			glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, resolveBuffer);
			resolveWidth = x1;
			resolveHeight = y1;
			resolveFormat = format;
		}
		/* A resolve keeps the same rectangle on both sides. */
		glBlitFramebuffer(x0, y0, x1, y1, x0, y0, x1, y1, GL_COLOR_BUFFER_BIT, GL_NEAREST);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, source);
		glReadBuffer(readBuffer);
		glBindFramebuffer(GL_READ_FRAMEBUFFER, resolveFbo);
		glReadBuffer(GL_COLOR_ATTACHMENT0);
	}

	Sheet& sheet = sheets[stage];
	const int thumbWidth = std::min(THUMB_WIDTH, rect[2]);
	const int thumbHeight = std::max(1, rect[3] * thumbWidth / rect[2]);
	if (!sheet.texture || sheet.width != thumbWidth || sheet.height != thumbHeight) {
		if (!sheet.texture) {
			glGenTextures(1, &sheet.texture);
		}
		glBindTexture(GL_TEXTURE_2D, sheet.texture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, thumbWidth, thumbHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindTexture(GL_TEXTURE_2D, textureBinding);
		sheet.width = thumbWidth;
		sheet.height = thumbHeight;
	}
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, thumbFbo);
	glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sheet.texture, 0);
	glBlitFramebuffer(x0, y0, x1, y1, 0, 0, thumbWidth, thumbHeight, GL_COLOR_BUFFER_BIT, GL_LINEAR);
	/* The alpha of the game buffers is not coverage: ImGui would blend the sheet with it. */
	glColorMaski(0, GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	sheet.captured = true;

	if (samples <= 0) {
		glReadBuffer(readBuffer);
	}
	glBindFramebuffer(GL_READ_FRAMEBUFFER, readFbo);
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFbo);
	glColorMaski(0, colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
	glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
	if (scissor) {
		glEnable(GL_SCISSOR_TEST);
	}
#else
	(void)stage;
	(void)width;
	(void)height;
	(void)window;
#endif
}

void DrawPanel(int language, float scale)
{
	enum { T_TITLE, T_VERTICAL, T_HORIZONTAL, T_GAP, T_SIZE, T_WAIT, T_NOTE, T_BACK, T_TOT };
	static const char *const texts[T_TOT][4] = {
	    {"Frame X-ray", "Raio-X do frame", "Rayos X del fotograma", "Рентген кадра"},
	    {"Vertical", "Vertical", "Vertical", "Вертикально"},
	    {"Horizontal", "Horizontal", "Horizontal", "Горизонтально"},
	    {"Gap", "Distância", "Distancia", "Расстояние"},
	    {"Size", "Tamanho", "Tamaño", "Размер"},
	    {"Measuring...", "Medindo...", "Midiendo...", "Измерение..."},
	    {"Click a sheet to isolate it. The copies cost GPU time.",
	     "Clique numa folha para isolar. As cópias custam tempo de GPU.",
	     "Haz clic en una hoja para aislarla. Las copias cuestan tiempo de GPU.",
	     "Щёлкните по слою, чтобы выделить его. Копии занимают время GPU."},
	    {"All sheets", "Todas as folhas", "Todas las hojas", "Все слои"},
	};
	static const char *const names[STAGE_TOT][4] = {
	    {"1. Solids and sky", "1. Sólidos e céu", "1. Sólidos y cielo", "1. Непрозрачные и небо"},
	    {"2. Cameras", "2. Câmeras", "2. Cámaras", "2. Камеры"},
	    {"3. Filters and scripts", "3. Filtros e scripts", "3. Filtros y scripts", "3. Фильтры и скрипты"},
	    {"4. Final frame", "4. Quadro final", "4. Fotograma final", "4. Итоговый кадр"},
	};
	auto text = [language](int id) { return texts[id][language]; };

	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	/* Against the right edge, by the expected width: the window only reaches it after some frames. */
	const float expected = (size * 1.25f + 20.0f) * scale;
	ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + std::max(0.0f, viewport->WorkSize.x - expected - 8.0f),
	                               viewport->WorkPos.y + 8.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowViewport(viewport->ID);
	ImGui::SetNextWindowBgAlpha(0.85f);
	const std::string title = std::string(text(T_TITLE)) + "###FrameXray";
	const bool open = ImGui::Begin(title.c_str(), &g_enabled,
	                               ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
	                                   ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoFocusOnAppearing |
	                                   ImGuiWindowFlags_NoNav);
	if (open) {
		if (ImGui::RadioButton(text(T_VERTICAL), !horizontal)) {
			horizontal = false;
		}
		ImGui::SameLine();
		if (ImGui::RadioButton(text(T_HORIZONTAL), horizontal)) {
			horizontal = true;
		}
		ImGui::PushItemWidth(120.0f * scale);
		ImGui::SliderFloat(text(T_GAP), &gap, 0.15f, 1.1f, "%.2f");
		ImGui::SameLine();
		ImGui::SliderFloat(text(T_SIZE), &size, 160.0f, 640.0f, "%.0f");
		ImGui::PopItemWidth();

		int shown[STAGE_TOT];
		int count = 0;
		for (int i = 0; i < STAGE_TOT; ++i) {
			if (!sheets[i].captured) {
				continue;
			}
			ImGui::Checkbox(names[i][language], &visible[i]);
			if (i + 1 < STAGE_TOT && (i % 2) == 0) {
				ImGui::SameLine(220.0f * scale);
			}
			if (visible[i]) {
				shown[count++] = i;
			}
		}
		ImGui::NewLine();

		if (isolated >= 0 && !sheets[isolated].captured) {
			isolated = -1;
		}
		if (count == 0 && isolated < 0) {
			ImGui::TextUnformatted(text(T_WAIT));
		}
		else if (isolated >= 0) {
			const Sheet& sheet = sheets[isolated];
			const float width = std::min(size * 1.22f * scale, viewport->WorkSize.x * 0.8f);
			ImGui::TextUnformatted(names[isolated][language]);
			ImGui::Image((ImTextureID)(intptr_t)sheet.texture,
			             ImVec2(width, width * sheet.height / sheet.width), ImVec2(0, 1), ImVec2(1, 0));
			const bool back = ImGui::IsItemClicked();
			if (ImGui::Button(text(T_BACK)) || back) {
				isolated = -1;
			}
		}
		else {
			/* Sheets as parallelograms (no perspective: the image stays undistorted along each line),
			 * the first stage behind and the final frame in front. */
			const Sheet& first = sheets[shown[0]];
			const float width = size * scale;
			const float aspect = (float)first.height / (float)first.width;
			const float skew = horizontal ? 0.0f : width * 0.22f;
			const float rise = horizontal ? width * 0.20f : 0.0f;
			const float sheetWidth = horizontal ? width * 0.55f : width;
			const float sheetHeight = width * aspect * (horizontal ? 0.9f : 0.55f);
			const float step = (horizontal ? sheetWidth : sheetHeight) * gap;
			const ImVec2 origin = ImGui::GetCursorScreenPos();
			const ImVec2 area(sheetWidth + skew + (horizontal ? step * (count - 1) : 0.0f),
			                  sheetHeight + rise + (horizontal ? 0.0f : step * (count - 1)) + ImGui::GetTextLineHeight());
			ImGui::InvisibleButton("##sheets", area);
			const bool clicked = ImGui::IsItemClicked();
			const ImVec2 mouse = ImGui::GetIO().MousePos;

			ImVec2 corners[STAGE_TOT][4];
			int hovered = -1;
			for (int k = 0; k < count; ++k) {
				const float x = origin.x + (horizontal ? step * k : 0.0f);
				/* Vertical: the first stage at the bottom, so the next ones are stacked over it. */
				const float y = origin.y + ImGui::GetTextLineHeight() + (horizontal ? 0.0f : step * (count - 1 - k));
				ImVec2 *c = corners[k];
				c[0] = ImVec2(x + skew, y);
				c[1] = ImVec2(x + skew + sheetWidth, y + (horizontal ? rise : 0.0f));
				c[2] = ImVec2(x + sheetWidth, y + sheetHeight + (horizontal ? rise : 0.0f));
				c[3] = ImVec2(x, y + sheetHeight);
				/* Inside the convex quad; the last drawn one wins. */
				bool inside = ImGui::IsItemHovered();
				for (int e = 0; e < 4 && inside; ++e) {
					const ImVec2 a = c[e], b = c[(e + 1) % 4];
					inside = (b.x - a.x) * (mouse.y - a.y) - (b.y - a.y) * (mouse.x - a.x) >= 0.0f;
				}
				if (inside) {
					hovered = k;
				}
			}
			ImDrawList *draw = ImGui::GetWindowDrawList();
			for (int k = 0; k < count; ++k) {
				const ImVec2 *c = corners[k];
				const ImVec2 shadow[4] = {ImVec2(c[0].x + 5, c[0].y + 6), ImVec2(c[1].x + 5, c[1].y + 6),
				                          ImVec2(c[2].x + 5, c[2].y + 6), ImVec2(c[3].x + 5, c[3].y + 6)};
				draw->AddQuadFilled(shadow[0], shadow[1], shadow[2], shadow[3], IM_COL32(0, 0, 0, 90));
				draw->AddImageQuad((ImTextureID)(intptr_t)sheets[shown[k]].texture, c[0], c[1], c[2], c[3],
				                   ImVec2(0, 1), ImVec2(1, 1), ImVec2(1, 0), ImVec2(0, 0));
				draw->AddQuad(c[0], c[1], c[2], c[3],
				              (k == hovered) ? IM_COL32(255, 200, 60, 255) : IM_COL32(220, 225, 235, 190),
				              (k == hovered) ? 2.5f : 1.2f);
				const char *name = names[shown[k]][language];
				const ImVec2 labelSize = ImGui::CalcTextSize(name);
				const ImVec2 label(c[0].x + 4.0f, c[0].y - labelSize.y * 0.5f);
				draw->AddRectFilled(ImVec2(label.x - 4, label.y), ImVec2(label.x + labelSize.x + 4, label.y + labelSize.y),
				                    IM_COL32(20, 24, 32, 220), 4.0f);
				draw->AddText(label, IM_COL32_WHITE, name);
			}
			if (clicked && hovered >= 0) {
				isolated = shown[hovered];
			}
		}
		ImGui::TextDisabled("%s", text(T_NOTE));
	}
	ImGui::End();
}

}  // namespace KX_FrameXray
