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

/** \file LA_Launcher.h
 *  \ingroup launcher
 */

#ifndef __LA_LAUNCHER_H__
#define __LA_LAUNCHER_H__

#include "KX_KetsjiEngine.h"

#include "RAS_Rasterizer.h"

#include "SCA_IInputDevice.h"

#include <atomic>
#include <functional>
#include <string>

/** Set by the process's SIGTERM handler (GPG_Ghost.cpp); checked once per
 * frame in LA_Launcher::EngineNextFrame() so `kill -TERM` (e.g. an
 * orchestrator stopping a `--server` dedicated process) triggers the same
 * clean shutdown path as closing the window. */
extern std::atomic<bool> LA_SigTermRequested;

class KX_Scene;
class BL_Converter;
class KX_NetworkMessageManager;
class KX_AudioManager;
class RAS_ICanvas;
class DEV_EventConsumer;
class DEV_InputDevice;
class GHOST_ISystem;
struct Scene;
struct Main;

class LA_Launcher
{
protected:
	/// Headless game server (--server): no render, no audio device.
	bool m_serverMode;

	/// \section The game data.
	std::string m_startSceneName;
	Scene *m_startScene;
	Main *m_maggie;
	KX_Scene *m_kxStartScene;

	GlobalSettings *m_globalSettings;

	/// GHOST system abstraction.
	GHOST_ISystem *m_system;

	/// The gameengine itself.
	KX_KetsjiEngine* m_ketsjiEngine;
	/// The game engine's input device abstraction.
	DEV_InputDevice *m_inputDevice;
	DEV_EventConsumer *m_eventConsumer;
	/// The game engine's canvas abstraction.
	RAS_ICanvas *m_canvas;
	/// The rasterizer.
	RAS_Rasterizer *m_rasterizer;
	/// Converts Blender data files.
	BL_Converter *m_converter;
	/// Imgui.
	KX_Imgui *m_imgui;
	/// DebugMode.
	KX_DebugMode *m_debugMode;
	/// Manage messages.
	KX_NetworkMessageManager *m_networkMessageManager;
	/// World Sound: music and ambient modules, alive across the scenes.
	KX_AudioManager *m_audioManager;

#ifdef WITH_PYTHON
	PyObject *m_globalDict;
#endif  // WITH_PYTHON

	bool m_alwaysUseExpandFraming;
	float m_camZoom;

	/// Shader warm-up kept as the game: the cache is written after the first frame instead of restarting.
	bool m_finishWarmUp = false;

	/// The number of render samples.
	int m_samples;

	/// The render stereo mode passed in constructor.
	RAS_Rasterizer::StereoMode m_stereoMode;

	/// argc and argv need to be passed on to python
	int m_argc;
	char **m_argv;

	/// Saved data to restore at the game end.
	struct SavedData {
		RAS_Rasterizer::MipmapOption mipmap;
		int anisotropic;
		int textureQuality;
	} m_savedData;

	struct PythonConsole {
		bool use;
		std::vector<SCA_IInputDevice::SCA_EnumInputs> keys;
	} m_pythonConsole;

#ifdef __EMSCRIPTEN__
	/// Estado de saída atualizado a cada frame pelo callback do emscripten_set_main_loop.
	KX_ExitInfo m_emscriptenExitInfo;

	/// Reinicio/troca de arquivo: o laco do navegador chama isto no lugar do do-while do player.
	static std::function<void(const KX_ExitInfo&)> s_webNextGame;
	static bool s_webLoopRunning;
	static bool s_webLoopStarted;
#endif  // __EMSCRIPTEN__

#ifdef WITH_PYTHON
	void HandlePythonConsole();
#endif  // WITH_PYTHON

	/// Execute engine render, overrided to render background.
	virtual void RenderEngine();

#ifdef WITH_PYTHON
	/** Return true if the user use a valid python script for main loop and copy the python code
	 * to pythonCode and file name to pythonFileName. Else return false.
	 * This function print itself error messages for invalid script name and only pythonCode
	 * value must be freed.
	 */
	virtual bool GetPythonMainLoopCode(std::string& pythonCode, std::string& pythonFileName);
	virtual void RunPythonMainLoop(const std::string& pythonCode);
#endif  // WITH_PYTHON

	virtual RAS_ICanvas *CreateCanvas(RAS_Rasterizer *rasty, const RAS_OffScreen::AttachmentList& attachments, int numSamples) = 0;
	virtual RAS_Rasterizer::DrawType GetRasterizerDrawMode() = 0;
	virtual void InitCamera() = 0;

	virtual void SetWindowOrder(short order) = 0;
	/// The game owns the whole window, so the start load may draw over it (not the embedded player).
	virtual bool UseLoadingScreen() const
	{
		return false;
	}

public:
	LA_Launcher(GHOST_ISystem *system, Main *maggie, Scene *scene, GlobalSettings *gs,
				RAS_Rasterizer::StereoMode stereoMode, int samples, bool alwaysUseExpandFraming, int argc, char **argv);
	virtual ~LA_Launcher();

#ifdef WITH_PYTHON
	/// Setup python global dictionnary, used outside constructor to compile without python.
	void SetPythonGlobalDict(PyObject *globalDict);
#endif  // WITH_PYTHON

	GlobalSettings *GetGlobalSettings();

	/// Run as a headless game server (player option --server). Call before InitEngine().
	void SetServerMode(bool server)
	{
		m_serverMode = server;
	}

	inline KX_Scene *GetStartScene() const
	{
		return m_kxStartScene;
	}

	/// Initializes the game engine.
	virtual void InitEngine();
	/// Shuts the game engine down.
	virtual void ExitEngine();

	/// Compute next frame.
	virtual KX_ExitInfo EngineNextFrame();
	/// Execute the loop of the engine, return when receive a exit request from the engine.
	KX_ExitInfo EngineMainLoop();

#ifdef __EMSCRIPTEN__
	static void SetWebNextGame(std::function<void(const KX_ExitInfo&)> nextGame);
	/// Verdadeiro quando EngineMainLoop só registrou o laço no navegador e o jogo segue rodando.
	static bool WebLoopRunning();
#endif  // __EMSCRIPTEN__

#ifdef WITH_PYTHON
	static int PythonEngineNextFrame(void *state);
#endif  // WITH_PYTHON
};

#endif  // __LA_LAUNCHER_H__
