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
* Contributor(s): Ulysse Martin, Tristan Porteries, Martins Upitis.
*
* ***** END GPL LICENSE BLOCK *****
*/

/** \file KX_TextureRendererManager.h
*  \ingroup ketsji
*/

#ifndef __KX_TEXTURE_RENDERER_MANAGER_H__
#define __KX_TEXTURE_RENDERER_MANAGER_H__

#include "mathfu.h"

#include <string>
#include <vector>
#include <unordered_map>

class KX_GameObject;
class KX_Camera;
class KX_Scene;
class KX_TextureRenderer;
class KX_LightProbe;
class KX_ProbeVolume;
class KX_PlanarReflector;

class RAS_Rasterizer;
class RAS_OffScreen;
class RAS_Texture;
class RAS_Rect;

struct GPUTexture;

class KX_TextureRendererManager
{
public:
	enum RendererCategory {
		VIEWPORT_DEPENDENT = 0,
		VIEWPORT_INDEPENDENT,
		CATEGORY_MAX
	};

private:
	/// All existing renderers of this scene by categories.
	std::vector<KX_TextureRenderer *> m_renderers[CATEGORY_MAX];
	/// The camera used for renderers render, it's own by the renderer manager.
	KX_Camera *m_camera;
	/// The scene we are rendering for.
	KX_Scene *m_scene;

	/// Light probes, also in m_renderers[VIEWPORT_INDEPENDENT] which owns them.
	std::vector<KX_LightProbe *> m_probes;
	/// Planar reflectors (Planar Reflection material node), also in m_renderers[VIEWPORT_DEPENDENT].
	std::vector<KX_PlanarReflector *> m_planarReflectors;
	/// World captured to a cube map (no viewpoint, background only), used where no local probe applies.
	KX_LightProbe *m_worldProbe;
	/// World values at the last World capture; a change recaptures it.
	float m_worldSignature[16];
	/// True while a renderer captures: materials then skip probes (no feedback into the cube map).
	bool m_capturing;
	/// The grid captures itself: its materials read the atlas with the bounce gain.
	bool m_capturingVolume;
	/// Probe Volume GI grids, owned here (not in m_renderers: they capture a few faces per frame).
	std::vector<KX_ProbeVolume *> m_volumes;
	float m_ssgiScale = 1.0f;
	/// The Range bake volumes, switched by changeGlobalIlluminationValues().
	bool m_rangeProbes = true;
	/// Frames until the next moved objects check of the volumes.
	int m_moveCheck = 0;
	struct MovedObject {
		mt::vec3 pos;
		int layer;
		/// Number of the last check that saw the object.
		int check;
	};
	/// One record for all the volumes: the cost of a check doesn't grow with the boxes.
	std::unordered_map<KX_GameObject *, MovedObject> m_movedObjects;
	int m_moveCheckCount = 0;
	bool m_bakedRead = false;
	bool m_bakeDone = false;
	double m_bakeSaved = -1.0;
	int m_bakeReady = -1;
	/// Counts the frames of the far grid turn in the shared capture budget.
	unsigned int m_volumeTurn = 0;

	/// Saved light of the volumes: <scene>.probes next to the game.
	std::string BakedPath() const;
	void ReadBakedLight();
	/// RANGE_PROBE_VOLUME_BAKE: a normal run of the game adds the finished grids to the file.
	void SaveBakedLight(double now);

	/// Run the probe volume schedulers: one budget of cube faces per frame shared by the grids.
	void RenderVolumes(RAS_Rasterizer *rasty, KX_Camera *sceneCamera, const RAS_Rect& viewport, const RAS_Rect& area);

	/// Render a texture renderer, return true if the render was proceeded.
	/// Ask a new World capture when its colors, sun or exposure changed since the last one.
	void CheckWorldChanged();

	/// firstFace/numFaces: face range of a partial capture (probe volume), which also skips NeedUpdate.
	bool RenderRenderer(RAS_Rasterizer *rasty, KX_TextureRenderer *renderer,
						KX_Camera *sceneCamera, const RAS_Rect& viewport, const RAS_Rect& area,
						int firstFace = 0, int numFaces = -1);

public:
	enum RendererType {
		CUBE,
		PLANAR
	};

	KX_TextureRendererManager(KX_Scene *scene);
	virtual ~KX_TextureRendererManager();

	/// Invalidate renderers using the given game object as viewpoint object.
	void InvalidateViewpoint(KX_GameObject *gameobj);
	void InvalidateRenderersProjectionMatrix();

	/** Add and create a renderer if none existing renderer was using the same
	* texture containing in the material texture passed.
	*/
	void AddRenderer(RendererType type, RAS_Texture *texture, KX_GameObject *viewpoint);

	/// Add a local reflection probe captured from the viewpoint object.
	void AddProbe(KX_GameObject *viewpoint, float radius, int size, float clipEnd, bool realtime);
	/** Add a Probe Volume GI grid inside the box Empty. quality: 0 Low, 1 Medium, 2 High.
	 * Not added on the web without half float render targets (RGBA8 clips the light). */
	void AddProbeVolume(KX_GameObject *box, float spacing, int quality, float clipEnd, int ignoreLayers, bool freeze,
	                    float ssgiWeight, float bounce);
	/// Probe volume from the baked light of a Range 1.8 file; not added when the bake is invalid.
	void AddRangeProbeVolume(KX_GameObject *box, const std::vector<float>& bake, float exposure, float skyOcclusion);
	/// Capture the World background (node World of Game PBR) to a cube map once, at game start.
	void AddWorldProbe(int size);

	/** Add a planar reflector mirrored through viewpoint's local XY plane (own normal +Z), for the
	 * Planar Reflection material node. Returns the existing one instead of duplicating it when
	 * viewpoint already has one (a material can be shared by several objects, each converted once).
	 */
	KX_PlanarReflector *AddPlanarReflector(KX_GameObject *viewpoint, int size, float clipEnd);
	/// The planar reflector mirrored by this object, or nullptr if it has none.
	KX_PlanarReflector *FindPlanarReflector(KX_GameObject *viewpoint) const;

	/// A probe cube bound to a material: radius is the parallax sphere (0 for the World capture).
	struct ProbeSlot {
		GPUTexture *cube = nullptr;
		float maxLod = 0.0f;
		float center[3] = {0.0f, 0.0f, 0.0f};
		float radius = 0.0f;
		/* Half extents of the parallax box (probe Empty drawn as Cube), all 0 = sphere of radius. */
		float box[3] = {0.0f, 0.0f, 0.0f};
		/* Diffuse SH9 of the cube, nullptr = sample the cube. */
		const float (*sh)[3] = nullptr;
	};

	/** Find the probes to use for an object at position: r_slots[0] is the one that contains it best,
	 * r_slots[1] the neighbor probe (or the captured World) blended in near its edge with r_weight2.
	 * Falls back to the captured World. Returns false when none applies (the World reflection is used).
	 */
	bool FindProbe(const float position[3], ProbeSlot r_slots[2], float *r_weight2) const;

	/// Turn the Range bake volumes on or off; false when the scene has none.
	bool SetRangeProbesEnabled(bool enabled);

	bool HasProbeVolumes() const
	{
		return !m_volumes.empty();
	}
	/** The volume that holds the object's world box best: the most of the box inside, else the
	 * nearest one fading out near its edge (nullptr outside every volume and during the captures). */
	KX_ProbeVolume *FindProbeVolume(const mt::vec3& aabbMin, const mt::vec3& aabbMax) const;
	/// SSGI strength factor of this scene's camera (lower inside a volume), read by its 2D filters.
	float GetSSGIScale() const
	{
		return m_ssgiScale;
	}
	/// Gain of the grid light: below 1 while the grid captures (bounces that fade out), 1 otherwise.
	float GetProbeVolumeGain(const KX_ProbeVolume *volume) const;

	/** Execute all the texture renderer.
	 * \param category The category of renderers to render.
	 * \param offScreen The off screen bound before rendering the texture renderers.
	 * \param sceneCamera The scene camera currently rendering the scene, used only in case of
	 * VIEWPORT_DEPENDENT category.
	 * \param viewport The viewport render area.
	 * \param area The windows render area.
	 */
	void Render(RendererCategory category, RAS_Rasterizer *rasty, RAS_OffScreen *offScreen,
				KX_Camera *sceneCamera, const RAS_Rect& viewport, const RAS_Rect& area);

	/// Merge the content of an other renderer manager, used during lib loading.
	void Merge(KX_TextureRendererManager *other);
};

#endif // __KX_TEXTURE_RENDERER_MANAGER_H__
