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

/** \file KX_FrameXray.h
 *  \ingroup ketsji
 *
 * "Frame X-ray" of the debug overlay: a small copy of the image at successive points of the frame,
 * shown as sheets. Off (the default) it costs one test per point. Desktop only.
 */

#ifndef __KX_FRAME_XRAY_H__
#define __KX_FRAME_XRAY_H__

namespace KX_FrameXray {

enum Stage {
	STAGE_SOLID, ///< Solid objects and sky of the first scene, before the transparent ones.
	STAGE_CAMERAS, ///< Every camera of the first scene.
	STAGE_FILTERS, ///< After the 2D filters of the first scene.
	STAGE_FINAL, ///< The window: every scene, bars and transition, without the debug overlay.
	STAGE_TOT
};

/// Checkbox of the debug overlay.
extern bool g_enabled;

bool Supported();
/// Forgets the captures of the last frame; frees the GPU objects once turned off.
void BeginFrame();
/// Copies color 0 of the bound draw framebuffer (the window when \a window), in the given size.
/// With \a window the size is ignored and the current viewport is used.
void Capture(Stage stage, int width, int height, bool window = false);
/// The "Frame X-ray" window. \a language: 0 en, 1 pt, 2 es, 3 ru.
void DrawPanel(int language, float scale);
/// Frees the GPU objects and turns the panel off.
void Release();

}  // namespace KX_FrameXray

#endif  // __KX_FRAME_XRAY_H__
