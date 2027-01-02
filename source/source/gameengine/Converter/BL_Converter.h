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

/** \file BL_Converter.h
 *  \ingroup bgeconv
 */

#ifndef __KX_BLENDERCONVERTER_H__
#define __KX_BLENDERCONVERTER_H__

#include <functional>
#include <map>
#include <set>
#include <vector>

#ifdef _MSC_VER // MSVC doesn't support incomplete type in std::unique_ptr.
#  include "KX_BlenderMaterial.h"
#  include "KX_Mesh.h"
#  include "BL_ConvertObjectInfo.h"
#  include "BL_ScalarInterpolator.h"
#  include "BL_ActionData.h"
#endif

#include "BL_SceneConverter.h"

#include "CM_Thread.h"

class EXP_StringValue;
class BL_SceneConverter;
class BL_ConvertObjectInfo;
class KX_KetsjiEngine;
class KX_LibLoadStatus;
class KX_BlenderMaterial;
class SCA_IActuator;
class SCA_IController;
class KX_Mesh;
struct Main;
struct BlendHandle;
struct Mesh;
struct Scene;
struct Object;
struct Material;
struct bAction;
struct bActuator;
struct bController;
struct TaskPool;

template<class Value>
using UniquePtrList = std::vector<std::unique_ptr<Value> >;

class BL_Converter
{
private:
	class SceneSlot
	{
	public:
		UniquePtrList<KX_BlenderMaterial> m_materials;
		UniquePtrList<KX_Mesh> m_meshobjects;
		UniquePtrList<BL_ActionData> m_actions;
		UniquePtrList<BL_ConvertObjectInfo> m_objectInfos;

		SceneSlot();
		SceneSlot(const BL_SceneConverter& converter);
		~SceneSlot();

		void Merge(SceneSlot& other);
		void Merge(const BL_SceneConverter& converter);
	};

	std::map<KX_Scene *, SceneSlot> m_sceneSlots;

	struct ThreadInfo {
		TaskPool *m_pool;
		CM_ThreadMutex m_mutex;
	} m_threadinfo;

	/// List of loaded libraries to merge.
	std::vector<KX_LibLoadStatus *> m_mergequeue;

	/** Async library being merged in the main thread, a slice per frame (textures, then the shaders of
	 * its new materials, then the scene merge) so a loading screen keeps drawing and its progress moves.
	 */
	struct PendingMerge {
		KX_LibLoadStatus *m_status;
		/// Scene converter being merged.
		unsigned int m_scene;
		enum Stage {
			STAGE_TEXTURES,
			STAGE_SHADERS,
			STAGE_MERGE
		} m_stage;
		/// Next material to compile in STAGE_SHADERS.
		unsigned int m_material;
		/// Materials already sent to the driver in STAGE_SHADERS (parallel compile).
		unsigned int m_sent = 0;
	};
	/// Seconds per frame the async merge may use (Range.logic.setLibLoadFrameBudget).
	double m_mergeFrameBudget;
	/// Libraries being merged, only touched by the main thread.
	std::vector<PendingMerge> m_merging;

	/** Merged lights make every material of the scene recompile. Done once after all queued libraries
	 * merged, not once per library: 20 libraries with a lamp each recompiled the scene 20 times.
	 */
	struct PendingReload {
		/// Materials already recompiled, counted from the end of the scene list.
		unsigned int m_material;
		/// Materials already sent to the driver (parallel compile), same order.
		unsigned int m_sent = 0;
		/// Libraries finished once the reload ends.
		std::vector<KX_LibLoadStatus *> m_waiting;
	};
	std::map<KX_Scene *, PendingReload> m_reloads;
	/// List of libraries to free.
	std::vector<Main *> m_freeQueue;
	/// Explosive > Light Flash: one temporary lamp per Blender scene, freed when the game ends
	/// (not with the scene: freeing a lamp frees the GPU materials that other scenes may still use).
	std::map<Scene *, Object *> m_flashLamps;
	Object *GetFlashLamp(Scene *blenderscene);
	void FreeFlashLamp(Scene *blenderscene, Object *ob);

	/// Game Library: hidden scene holding the Load Mode "Game Library" objects for the whole game
	/// (never rendered nor updated, not in the engine scene list), and its throwaway blender scene.
	KX_Scene *m_libraryScene = nullptr;
	Scene *m_libraryBlenderScene = nullptr;

	/// Blender current maggie at game start.
	Main *m_maggie;
	/// Libloaded maggies.
	std::vector<Main *> m_dynamicMaggies;
	/// All maggies, original and loaded.
	std::vector<Main *> m_maggies;
	/// Libloaded with LIB_LOAD_NO_MERGE: their scenes wait for addScene() and hold the file while they run.
	std::set<Main *> m_sceneLibraries;
	/// Objects and meshes whose geometry FreeUnconvertedData() released.
	std::set<Object *> m_freedObjects;
	std::set<Mesh *> m_freedMeshes;

	/// Loaded library status associated to library.
	std::unordered_map<Main *, std::unique_ptr<KX_LibLoadStatus> > m_libloadStatus;

	KX_KetsjiEngine *m_ketsjiEngine;
	/// Progress (0..1) of the synchronous ConvertScene(), empty outside the game start.
	std::function<void(float)> m_loadProgress;
	bool m_alwaysUseExpandFraming;
	float m_camZoom;

	/// Partially convert a potential libloaded scene.
	void ConvertScene(BL_SceneConverter& converter, bool libloading, bool actions);

	/** Convert all scene data that can't in a separate thread such as python components.
	 * \param converter The scene convert to finalize.
	 */
	void PostConvertScene(const BL_SceneConverter& converter);

	/** Merge all data contained in the scene converter to the scene slot of
	 * the destination scene and update the data to use the destination scene.
	 * \param to The destination scene.
	 * \param converter The scene converted of the data to merge.
	 */
	void MergeSceneData(KX_Scene *to, const BL_SceneConverter& converter);

	/** Complete process of scene merging:
	 * - post convert
	 * - merge data
	 * - merge scene (KX_Scene::MergeScene)
	 * - finalize data
	 * \param postConvert False when the caller already ran PostConvertScene() and compiled the new
	 * materials (async merge in StepMerge()).
	 */
	void MergeScene(KX_Scene *to, const BL_SceneConverter& converter, bool postConvert = true);

	/** Regenerate material shader after a converting or merging a scene
	 * depending on all the lights into the destination scene.
	 */
	void ReloadShaders(KX_Scene *scene);
	/// Regenerate shaders of material in given scene converter, used when creating mesh.
	void ReloadShaders(const BL_SceneConverter& converter);

	/// Advance a library merge until done or the deadline (PIL time) passes, true when finished.
	bool StepMerge(PendingMerge& merge, double deadline);
	/// Completes now the async loads merging into scene, before it goes away (they would merge into freed memory).
	void FinishMergesInto(KX_Scene *scene);
	/// Advance the light reloads until done or the deadline passes, finishing the waiting libraries.
	void StepReloads(double deadline);
	/// The library is merged but still waits for its scene light reload.
	bool IsWaitingReload(KX_LibLoadStatus *status) const;

	/// Delay library merging to ProcessScheduledLibraries.
	void AddScenesToMergeQueue(KX_LibLoadStatus *status);

	/** Asynchronously convert scenes from a library.
	 * \param ptr Pointer to the library status.
	 */
	static void AsyncConvertTask(TaskPool *pool, void *ptr, int UNUSED(threadid));

	Main *GetLibraryPath(const std::string& path);
	/// Blender data owning a scene: a library of m_sceneLibraries, otherwise the game file.
	Main *GetSceneMain(Scene *blscene) const;
	/** A scene of this library is running, compiling or scheduled, or another scene took one of its meshes or
	 * materials (replaceMesh). Scenes only preloaded are destroyed here: the file is being freed. */
	bool IsSceneLibraryInUse(Main *maggie);

	KX_LibLoadStatus *LinkBlendFile(BlendHandle *blendlib, const char *path, char *group, KX_Scene *scene_merge, char **err_str, short options);

	/// Free blend file and remove data from merged scene.
	bool FreeBlendFileData(Main *maggie);
	/// Free blend file and remove library from internal lists.
	void FreeBlendFile(Main *maggie);

public:
	BL_Converter(Main *maggie, KX_KetsjiEngine *engine, bool alwaysUseExpandFraming, float camZoom);
	virtual ~BL_Converter();

	/// Copy of the content of a text of the game file or of a libloaded one, empty if there is none.
	std::string GetTextSource(const std::string& name) const;

	/// Blender data of the game file and of every libloaded file.
	const std::vector<Main *>& GetMainList() const
	{
		return m_maggies;
	}

	/** Fully convert a non-libloaded scene.
	 * \param compileShaders False leaves the material shaders to CompileSceneShaders() (asynchronous addScene).
	 */
	void ConvertScene(KX_Scene *scene, bool compileShaders = true);
	/// Loading screen of the game start. Set only around a ConvertScene() on the GL thread.
	void SetLoadProgressCallback(const std::function<void(float)>& callback)
	{
		m_loadProgress = callback;
	}
	/// Apply the scene's world to GPUWorld before compiling its shaders in a later frame.
	void UseSceneWorld(KX_Scene *scene);
	/** Compile the shaders of a scene converted without them, from material next, until the deadline (PIL
	 * time) passes; at least one per call. True when all are compiled.
	 */
	bool CompileSceneShaders(KX_Scene *scene, unsigned int& next, unsigned int& sent, double deadline);

	/** This function removes all entities stored in the converter for that scene
	 * It should be used instead of direct delete scene
	 * Note that there was some provision for sharing entities (meshes...) between
	 * scenes but that is now disabled so all scene will have their own copy
	 * and we can delete them here.
	 * \param scene The scene to clean.
	 */
	/// Remove from the other scenes what depends on resources owned by this one.
	void RemoveBorrowers(KX_Scene *owner);
	void RemoveScene(KX_Scene *scene);

	/** Cook / shader warm-up: the files the game LibLoads later into this scene, listed in "<game>.warmup"
	 * next to the main file ("Scene[, Scene2]: //path/*.range" per line), are loaded into it so their
	 * shaders are compiled with this scene's lights and go to the cache. Returns the libraries loaded;
	 * the caller frees them with FreeWarmUpLibraries() after removing the scene. */
	std::vector<Main *> WarmUpLibraries(KX_Scene *scene);
	void FreeWarmUpLibraries(const std::vector<Main *>& libraries);
	/// The .warmup list names files for this scene.
	bool HasWarmUpLibraries(Scene *scene);
	/// Shader warm-up kept as the game (no restart): writes the shader cache and ends the warm-up.
	void FinishShaderWarmUp();

	/// Convert the Custom Mouse Cursor.
	void ConvertCustomMouseCursor(KX_Scene *start_scene, const char *filepath);

	/// Dynamically register mesh created after conversion.
	void RegisterMesh(KX_Scene *scene, KX_Mesh *mesh);
	void UnregisterMesh(KX_Scene *scene, KX_Mesh *mesh);

	Scene *GetBlenderSceneForName(const std::string& name);
	EXP_ListValue<EXP_StringValue> *GetInactiveSceneNames();

	/** Find an Object of the given name directly in bmain (e.g. one linked via
	 * WM_OT_link_to_libload but never instantiated in any scene) and convert it into a
	 * KX_GameObject merged into scene_merge's inactive list, ready to be replicated by
	 * addObject(). Returns nullptr if no such object exists in bmain.
	 */
	KX_GameObject *FindOrConvertMainObject(const std::string& name, KX_Scene *scene_merge);

	/** Game Library: converts once every local object with Load Mode "Game Library" (and its
	 * children) of any scene of the file into a hidden scene kept until the game ends. Its objects
	 * stay inactive models that addObject() of any scene finds (KX_Scene::FindInactiveObjectAcrossScenes).
	 */
	void ConvertGameLibrary();
	/// Frees the Game Library scene; after every other scene, which may hold copies of its models.
	void FreeGameLibrary();
	KX_Scene *GetLibraryScene() const
	{
		return m_libraryScene;
	}

	/** Convert into a running scene an object of its own blender scene left out at load by the
	 * Convert flag, plus (with children) its unconverted descendants. Lands in the active list when
	 * on an active layer, otherwise in the inactive one (ready for addObject()). A parent already in
	 * the scene is linked back keeping the blender relative transform (plain object parenting).
	 * Returns the object, or nullptr with error set.
	 */
	KX_GameObject *ConvertSceneObject(KX_Scene *scene, const std::string& name, bool children, std::string& error);

	/** Standalone player only: frees the mesh geometry used solely by objects of blscene left out by
	 * the Convert flag, which then can't be converted anymore. Returns the bytes released.
	 */
	size_t FreeUnconvertedData(Scene *blscene, std::string& error);
	/// True once FreeUnconvertedData() released this object's mesh.
	bool IsObjectDataFreed(Object *ob) const;
	/// Set by the standalone player: the Main belongs to the game, not to the editor.
	static void SetMainOwnedByGame(bool owned);
	/// Object of the given name in blscene or its background sets, nullptr if absent.
	static Object *FindSceneObject(Scene *blscene, const std::string& name);
	/// True when parent is an ancestor of ob, at any depth.
	static bool IsChildOf(Object *ob, Object *parent);

	/// Return a new empty library of name path.
	Main *CreateLibrary(const std::string& path);
	bool ExistLibrary(const std::string& path) const;
	std::vector<std::string> GetLibraryNames() const;
	/// Status of an opened library (still loading or finished), nullptr if it isn't open.
	KX_LibLoadStatus *GetLibLoadStatus(const std::string& path);

	KX_LibLoadStatus *LinkBlendFileMemory(void *data, int length, const char *path, char *group, KX_Scene *scene_merge, char **err_str, short options);
	KX_LibLoadStatus *LinkBlendFilePath(const char *path, char *group, KX_Scene *scene_merge, char **err_str, short options);

	/// Register library to free by name.
	bool FreeBlendFile(const std::string& path);

	/** Mesh of another scene made drawable in scene: materials, shaders (its lights) and draw buckets belong
	 * to a scene, so a copy gets its own conversion, done once per scene. Returns mesh when it is already local.
	 */
	KX_Mesh *LocalMesh(KX_Scene *scene, KX_Mesh *mesh, Object *blenderobj);

	KX_Mesh *ConvertMeshSpecial(KX_Scene *kx_scene, Main *maggie, const std::string& name);

	void SetMergeFrameBudget(double seconds);
	double GetMergeFrameBudget() const;

	/// Merge scheduled loaded libraries and remove scheduled libraries.
	void ProcessScheduledLibraries();
	/// Wait until all libraries are loaded.
	void FinalizeAsyncLoads();

	void PrintStats();

	// LibLoad Options.
	enum
	{
		LIB_LOAD_LOAD_ACTIONS = 1,
		LIB_LOAD_VERBOSE = 2,
		LIB_LOAD_LOAD_SCRIPTS = 4,
		LIB_LOAD_ASYNC = 8,
		/// Only register the scenes of the file, for addScene().
		LIB_LOAD_NO_MERGE = 16,
	};
};

#endif  // __KX_BLENDERCONVERTER_H__
