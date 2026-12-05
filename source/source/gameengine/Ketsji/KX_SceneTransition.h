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

/** \file KX_SceneTransition.h
 *  \ingroup ketsji
 *
 * Scene replacement with a screen effect between the old and the new scene.
 */

#ifndef __KX_SCENETRANSITION_H__
#define __KX_SCENETRANSITION_H__

#include <memory>
#include <string>

class KX_KetsjiEngine;
class RAS_ICanvas;
class RAS_Rasterizer;

/** Owned by the engine, so it survives the replaced scene (a 2D filter would die with it).
 *
 * 1. Start() only records the request: the old scene keeps running one more frame.
 * 2. Draw() copies that finished frame ("from") from the screen.
 * 3. Update(), before the scene management, queues the usual scene replacement.
 * 4. Draw() then mixes "from" with every new frame ("to") until the duration is over.
 *
 * Effects follow the gl-transitions interface: vec4 transition(vec2 uv) with progress, ratio,
 * getFromColor() and getToColor().
 */
class KX_SceneTransition
{
public:
	explicit KX_SceneTransition(KX_KetsjiEngine *engine);
	~KX_SceneTransition();

	/// Name of an effect by position, empty when out of range.
	static const char *EffectName(int index);

	/** effect is a built-in name or the name of a text with the GLSL of a custom one; a non empty source
	 * is used instead. "CUSTOM" without source replaces at once.
	 * Return false when the effect is unknown or the new scene doesn't exist. */
	bool Start(const std::string& oldScene, const std::string& newScene, const std::string& effect,
	           float duration, const float color[3], const std::string& source);
	/// Called each engine frame before the scheduled scene changes are processed.
	void Update();
	/// Called with the finished frame in the back buffer, before the buffer swap.
	void Draw(RAS_Rasterizer *rasterizer, RAS_ICanvas *canvas);
	/// Forget the running transition and free its GPU data.
	void Reset();

private:
	class Shader;

	enum State {
		IDLE,
		/// Waiting for the next drawn frame of the old scene.
		CAPTURE,
		/// Old frame saved, the replacement can be queued.
		CAPTURED,
		/// Replacement queued, the effect is playing over the new scene.
		PLAYING
	};

	KX_KetsjiEngine *m_engine;
	State m_state;
	std::string m_oldScene;
	std::string m_newScene;
	std::unique_ptr<Shader> m_shader;
	float m_duration;
	float m_color[3];
	float m_time;
	/// Time of the previous drawn frame, negative before the first frame of the new scene.
	double m_lastTime;
	/// Screen copies: old scene and current frame.
	unsigned int m_textures[2];
	int m_width;
	int m_height;

	bool CopyScreen(unsigned short index, const int *viewport);
};

#endif  // __KX_SCENETRANSITION_H__
