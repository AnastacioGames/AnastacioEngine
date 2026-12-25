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
 * Convert blender data to ketsji
 */

/** \file gameengine/Converter/BL_BlenderDataConversion.cpp
 *  \ingroup bgeconv
 */

#ifdef _MSC_VER
#  pragma warning (disable:4786)
#endif

/* Since threaded object update we've disabled in-place
 * curve evaluation (in cases when applying curve modifier
 * with target curve non-evaluated yet).
 *
 * This requires game engine to take care of DAG and object
 * evaluation (currently it's designed to export only objects
 * it able to render).
 *
 * This workaround will make sure that curve_cache for curves
 * is up-to-date.
 */
#define THREADED_DAG_WORKAROUND

#include <math.h>
#include <vector>
#include <algorithm>
#include <memory>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>
#include <atomic>
#include <thread>


#include "mathfu.h"

#include "PHY_IPhysicsEnvironment.h"
#include "PHY_IVehicle.h"

#ifdef WITH_BULLET
#  include "CcdPhysicsEnvironment.h"
#  include "CcdGraphicController.h"
#  include "CcdCookedData.h"
#endif

#include "RAS_Rasterizer.h"
#include "RAS_ILightObject.h"

#include "RAS_ICanvas.h"
#include "RAS_BucketManager.h"
#include "RAS_BoundingBoxManager.h"
#include "RAS_IMaterial.h"
#include "RAS_MaterialBucket.h"
#include "RAS_DisplayArray.h"

#include "SG_Node.h"
#include "SG_BBox.h"

#include "SCA_LogicManager.h"
#include "SCA_TimeEventManager.h"

#include "KX_AnimationEvent.h"
#include "KX_AnimationEventManager.h"
#include "KX_BatchGroup.h"
#include "RAS_MeshUser.h"
#include "KX_BlenderMaterial.h"
#include "KX_BoneParentNodeRelationship.h"
#include "KX_Camera.h"
#include "KX_ClientObjectInfo.h"
#include "KX_EmptyObject.h"
#include "KX_FontObject.h"
#include "KX_GameObject.h"
#include "KX_CutsceneManager.h"
#include "KX_Globals.h"
#include "KX_KetsjiEngine.h"
#include "BL_Converter.h"
#include "KX_LightObject.h"
#include "KX_LodManager.h"
#include "KX_Mesh.h"
#include "KX_MotionState.h"
#include "KX_NavMeshObject.h"
#include "KX_NodeRelationships.h"
#include "KX_ObstacleSimulation.h"
#include "KX_PyConstraintBinding.h"
#include "KX_PythonComponent.h"
#include "EXP_PythonCallBack.h"
#include "KX_Scene.h"
#include "KX_SoftBodyDeformer.h"
#include "KX_Speaker.h"
#include "KX_TextureRendererManager.h"
#include "KX_WorldInfo.h"

#include "BL_ActionData.h"
#include "BL_ArmatureObject.h"
#include "BL_BlenderDataConversion.h"
#include "BL_TrimAlphaCards.h"
#include "BL_ConvertActuators.h"
#include "BL_ConvertControllers.h"
#include "BL_ConvertObjectInfo.h"
#include "BL_ConvertProperties.h"
#include "BL_ConvertSensors.h"
#include "BL_LoadStats.h"
#include "BL_MeshDeformer.h"
#include "BL_ModifierDeformer.h"
#include "BL_SceneConverter.h"
#include "BL_ShapeDeformer.h"
#include "BL_SkinDeformer.h"
#include "BL_Texture.h"

#include "CM_Message.h"
#include "PIL_time.h"

#include "GPU_texture.h"
#include "GPU_material.h"

extern "C" {
#include "BKE_idprop.h"
#include "BKE_node.h"
#include "BKE_particle.h"
}

// This little block needed for linking to Blender...
#ifdef WIN32
#include "BLI_winstuff.h"
#endif

#include "BLI_utildefines.h"
#include "BLI_listbase.h"
#include "BLI_string.h"
extern "C" {
#include "BLI_hash_mm2a.h"
}
#include "DNA_packedFile_types.h"
#include "BLI_math.h"
#include "BLI_threads.h"

#include "DNA_action_types.h"
#include "DNA_anim_types.h"
#include "DNA_actuator_types.h"
#include "DNA_armature_types.h"
#include "DNA_camera_types.h"
#include "DNA_constraint_types.h"
#include "DNA_curve_types.h"
#include "BKE_font.h"
#include "DNA_controller_types.h"
#include "DNA_group_types.h"
#include "DNA_image_types.h"
#include "DNA_key_types.h"
#include "DNA_lamp_types.h"
#include "DNA_material_types.h"
#include "DNA_mesh_types.h"
#include "DNA_node_types.h"
#include "DNA_meshdata_types.h"
#include "DNA_modifier_types.h"
#include "DNA_object_force_types.h"
#include "DNA_object_types.h"
#include "DNA_property_types.h"
#include "DNA_python_component_types.h"
#include "DNA_scene_types.h"
#include "DNA_sensor_types.h"
#include "DNA_sound_types.h"
#include "DNA_speaker_types.h"
#include "DNA_text_types.h"
#include "DNA_texture_types.h"
#include "DNA_view3d_types.h"
#include "DNA_world_types.h"

#include "MEM_guardedalloc.h"

#include "BKE_main.h"
#include "BKE_image.h"
#include "BKE_global.h"
#include "BKE_object.h"
extern "C" {
#include "BKE_curve.h"
#include "BKE_anim.h"
}
#include "DNA_particle_types.h"
#include "BKE_python_component.h"
#include "BKE_key.h"
#include "BKE_mesh.h"
extern "C" {
#include "BKE_displist.h"
}

#ifdef WITH_AUDASPACE
typedef float sample_t;
#  include <AUD_Sound.h>
#  include <AUD_Special.h>
#  include <AUD_Device.h>
#  include <AUD_Handle.h>
#endif

extern "C" {
#  include "BKE_scene.h"
#  include "BKE_customdata.h"
#  include "BKE_cdderivedmesh.h"
#  include "BKE_DerivedMesh.h"
#  include "BKE_material.h" // Needed for give_current_material.
#  include "BKE_image.h"
#  include "BKE_bmfont.h"
#  include "IMB_imbuf_types.h"
#  include "BKE_displist.h"

extern Material defmaterial;
}

#include "wm_event_types.h"

#include "meshoptimizer.h"

// For construction to find shared vertices.
struct BL_SharedVertex {
	RAS_DisplayArray *array;
	unsigned int offset;
	int next; // Next display vertex made from the same mesh vertex, -1 ends the chain.
};

/* Display vertices made from each mesh vertex, as chains in one pool: a vector per mesh
 * vertex meant one heap allocation per vertex, the bulk of the conversion time on dense meshes. */
struct BL_SharedVertexMap {
	// First and last entry of each chain; appending at the tail keeps the oldest-first search order.
	std::vector<int> heads;
	std::vector<int> tails;
	std::vector<BL_SharedVertex> pool;

	BL_SharedVertexMap(unsigned int totverts, unsigned int totloops)
		:heads(totverts, -1),
		tails(totverts, -1)
	{
		pool.reserve((std::min)(totverts + totverts / 2, totloops));
	}

	void Add(unsigned int vertid, RAS_DisplayArray *array, unsigned int offset)
	{
		const int index = (int)pool.size();
		pool.push_back({array, offset, -1});
		if (tails[vertid] == -1) {
			heads[vertid] = index;
		}
		else {
			pool[tails[vertid]].next = index;
		}
		tails[vertid] = index;
	}
};

class BL_SharedVertexPredicate
{
private:
	RAS_DisplayArray *m_array;
	mt::vec3_packed m_normal;
	mt::vec4_packed m_tangent;
	mt::vec2_packed m_uvs[RAS_Texture::MaxUnits];
	unsigned int m_colors[RAS_Texture::MaxUnits];

public:
	BL_SharedVertexPredicate(RAS_DisplayArray *array, const mt::vec3_packed& normal, const mt::vec4_packed& tangent, mt::vec2_packed uvs[], unsigned int colors[])
		:m_array(array),
		m_normal(normal),
		m_tangent(tangent)
	{
		const RAS_DisplayArray::Format& format = m_array->GetFormat();

		for (unsigned short i = 0, size = format.uvSize; i < size; ++i) {
			m_uvs[i] = uvs[i];
		}

		for (unsigned short i = 0, size = format.colorSize; i < size; ++i) {
			m_colors[i] = colors[i];
		}
	}

	bool operator()(const BL_SharedVertex& sharedVert) const
	{
		RAS_DisplayArray *otherArray = sharedVert.array;
		if (m_array != otherArray) {
			return false;
		}

		const unsigned int offset = sharedVert.offset;

		static const float eps = FLT_EPSILON;
		if (!compare_v3v3(m_array->GetNormal(offset).data, m_normal.data, eps) ||
			!compare_v3v3(m_array->GetTangent(offset).data, m_tangent.data, eps))
		{
			return false;
		}

		const RAS_DisplayArray::Format& format = m_array->GetFormat();
		for (unsigned short i = 0, size = format.uvSize; i < size; ++i) {
			if (!compare_v2v2(m_array->GetUv(offset, i).data, m_uvs[i].data, eps)) {
				return false;
			}
		}

		for (unsigned short i = 0, size = format.colorSize; i < size; ++i) {
			if (m_array->GetRawColor(offset, i) != m_colors[i]) {
				return false;
			}
		}

		return true;
	}
};

/* The reverse table. In order to not confuse ourselves, we
 * immediately convert all events that come in to KX codes. */
static std::map<int, SCA_IInputDevice::SCA_EnumInputs> gReverseKeyTranslateTable = {
	{LEFTMOUSE, SCA_IInputDevice::LEFTMOUSE},
	{MIDDLEMOUSE, SCA_IInputDevice::MIDDLEMOUSE},
	{RIGHTMOUSE, SCA_IInputDevice::RIGHTMOUSE},
	{BUTTON4MOUSE, SCA_IInputDevice::LEFTTHUMBMOUSE},
	{BUTTON5MOUSE, SCA_IInputDevice::RIGHTTHUMBMOUSE},
	{BUTTON6MOUSE, SCA_IInputDevice::BUTTON6MOUSE},
	{BUTTON7MOUSE, SCA_IInputDevice::BUTTON7MOUSE},
	{WHEELUPMOUSE, SCA_IInputDevice::WHEELUPMOUSE},
	{WHEELDOWNMOUSE, SCA_IInputDevice::WHEELDOWNMOUSE},
	{MOUSEMOVE, SCA_IInputDevice::MOUSEX},
	{ACTIONMOUSE, SCA_IInputDevice::MOUSEY},
	// Standard keyboard.
	{AKEY, SCA_IInputDevice::AKEY},
	{BKEY, SCA_IInputDevice::BKEY},
	{CKEY, SCA_IInputDevice::CKEY},
	{DKEY, SCA_IInputDevice::DKEY},
	{EKEY, SCA_IInputDevice::EKEY},
	{FKEY, SCA_IInputDevice::FKEY},
	{GKEY, SCA_IInputDevice::GKEY},
	{HKEY, SCA_IInputDevice::HKEY_},
	{IKEY, SCA_IInputDevice::IKEY},
	{JKEY, SCA_IInputDevice::JKEY},
	{KKEY, SCA_IInputDevice::KKEY},
	{LKEY, SCA_IInputDevice::LKEY},
	{MKEY, SCA_IInputDevice::MKEY},
	{NKEY, SCA_IInputDevice::NKEY},
	{OKEY, SCA_IInputDevice::OKEY},
	{PKEY, SCA_IInputDevice::PKEY},
	{QKEY, SCA_IInputDevice::QKEY},
	{RKEY, SCA_IInputDevice::RKEY},
	{SKEY, SCA_IInputDevice::SKEY},
	{TKEY, SCA_IInputDevice::TKEY},
	{UKEY, SCA_IInputDevice::UKEY},
	{VKEY, SCA_IInputDevice::VKEY},
	{WKEY, SCA_IInputDevice::WKEY},
	{XKEY, SCA_IInputDevice::XKEY},
	{YKEY, SCA_IInputDevice::YKEY},
	{ZKEY, SCA_IInputDevice::ZKEY},

	{ZEROKEY, SCA_IInputDevice::ZEROKEY},
	{ONEKEY, SCA_IInputDevice::ONEKEY},
	{TWOKEY, SCA_IInputDevice::TWOKEY},
	{THREEKEY, SCA_IInputDevice::THREEKEY},
	{FOURKEY, SCA_IInputDevice::FOURKEY},
	{FIVEKEY, SCA_IInputDevice::FIVEKEY},
	{SIXKEY, SCA_IInputDevice::SIXKEY},
	{SEVENKEY, SCA_IInputDevice::SEVENKEY},
	{EIGHTKEY, SCA_IInputDevice::EIGHTKEY},
	{NINEKEY, SCA_IInputDevice::NINEKEY},

	{CAPSLOCKKEY, SCA_IInputDevice::CAPSLOCKKEY},

	{LEFTCTRLKEY, SCA_IInputDevice::LEFTCTRLKEY},
	{LEFTALTKEY, SCA_IInputDevice::LEFTALTKEY},
	{RIGHTALTKEY, SCA_IInputDevice::RIGHTALTKEY},
	{RIGHTCTRLKEY, SCA_IInputDevice::RIGHTCTRLKEY},
	{RIGHTSHIFTKEY, SCA_IInputDevice::RIGHTSHIFTKEY},
	{LEFTSHIFTKEY, SCA_IInputDevice::LEFTSHIFTKEY},

	{ESCKEY, SCA_IInputDevice::ESCKEY},
	{TABKEY, SCA_IInputDevice::TABKEY},
	{RETKEY, SCA_IInputDevice::RETKEY},
	{SPACEKEY, SCA_IInputDevice::SPACEKEY},
	{LINEFEEDKEY, SCA_IInputDevice::LINEFEEDKEY},
	{BACKSPACEKEY, SCA_IInputDevice::BACKSPACEKEY},
	{DELKEY, SCA_IInputDevice::DELKEY},
	{SEMICOLONKEY, SCA_IInputDevice::SEMICOLONKEY},
	{PERIODKEY, SCA_IInputDevice::PERIODKEY},
	{COMMAKEY, SCA_IInputDevice::COMMAKEY},
	{QUOTEKEY, SCA_IInputDevice::QUOTEKEY},
	{ACCENTGRAVEKEY, SCA_IInputDevice::ACCENTGRAVEKEY},
	{MINUSKEY, SCA_IInputDevice::MINUSKEY},
	{SLASHKEY, SCA_IInputDevice::SLASHKEY},
	{BACKSLASHKEY, SCA_IInputDevice::BACKSLASHKEY},
	{EQUALKEY, SCA_IInputDevice::EQUALKEY},
	{LEFTBRACKETKEY, SCA_IInputDevice::LEFTBRACKETKEY},
	{RIGHTBRACKETKEY, SCA_IInputDevice::RIGHTBRACKETKEY},

	{LEFTARROWKEY, SCA_IInputDevice::LEFTARROWKEY},
	{DOWNARROWKEY, SCA_IInputDevice::DOWNARROWKEY},
	{RIGHTARROWKEY, SCA_IInputDevice::RIGHTARROWKEY},
	{UPARROWKEY, SCA_IInputDevice::UPARROWKEY},

	{PAD2, SCA_IInputDevice::PAD2},
	{PAD4, SCA_IInputDevice::PAD4},
	{PAD6, SCA_IInputDevice::PAD6},
	{PAD8, SCA_IInputDevice::PAD8},

	{PAD1, SCA_IInputDevice::PAD1},
	{PAD3, SCA_IInputDevice::PAD3},
	{PAD5, SCA_IInputDevice::PAD5},
	{PAD7, SCA_IInputDevice::PAD7},
	{PAD9, SCA_IInputDevice::PAD9},

	{PADPERIOD, SCA_IInputDevice::PADPERIOD},
	{PADSLASHKEY, SCA_IInputDevice::PADSLASHKEY},
	{PADASTERKEY, SCA_IInputDevice::PADASTERKEY},

	{PAD0, SCA_IInputDevice::PAD0},
	{PADMINUS, SCA_IInputDevice::PADMINUS},
	{PADENTER, SCA_IInputDevice::PADENTER},
	{PADPLUSKEY, SCA_IInputDevice::PADPLUSKEY},

	{F1KEY, SCA_IInputDevice::F1KEY},
	{F2KEY, SCA_IInputDevice::F2KEY},
	{F3KEY, SCA_IInputDevice::F3KEY},
	{F4KEY, SCA_IInputDevice::F4KEY},
	{F5KEY, SCA_IInputDevice::F5KEY},
	{F6KEY, SCA_IInputDevice::F6KEY},
	{F7KEY, SCA_IInputDevice::F7KEY},
	{F8KEY, SCA_IInputDevice::F8KEY},
	{F9KEY, SCA_IInputDevice::F9KEY},
	{F10KEY, SCA_IInputDevice::F10KEY},
	{F11KEY, SCA_IInputDevice::F11KEY},
	{F12KEY, SCA_IInputDevice::F12KEY},
	{F13KEY, SCA_IInputDevice::F13KEY},
	{F14KEY, SCA_IInputDevice::F14KEY},
	{F15KEY, SCA_IInputDevice::F15KEY},
	{F16KEY, SCA_IInputDevice::F16KEY},
	{F17KEY, SCA_IInputDevice::F17KEY},
	{F18KEY, SCA_IInputDevice::F18KEY},
	{F19KEY, SCA_IInputDevice::F19KEY},

	{OSKEY, SCA_IInputDevice::OSKEY},

	{PAUSEKEY, SCA_IInputDevice::PAUSEKEY},
	{INSERTKEY, SCA_IInputDevice::INSERTKEY},
	{HOMEKEY, SCA_IInputDevice::HOMEKEY},
	{PAGEUPKEY, SCA_IInputDevice::PAGEUPKEY},
	{PAGEDOWNKEY, SCA_IInputDevice::PAGEDOWNKEY},
	{ENDKEY, SCA_IInputDevice::ENDKEY}
};

SCA_IInputDevice::SCA_EnumInputs BL_ConvertKeyCode(int key_code)
{
	return gReverseKeyTranslateTable[key_code];
}

static void BL_GetUvRgba(const RAS_Mesh::LayersInfo& layersInfo, std::vector<MLoopUV *>& uvLayers,
                         std::vector<MLoopCol *>& colorLayers, unsigned int loop, mt::vec2_packed uvs[RAS_Texture::MaxUnits],
                         unsigned int rgba[RAS_Texture::MaxUnits])
{
	// No need to initialize layers to zero as all the converted layer are all the layers needed.

	for (const RAS_Mesh::Layer& layer : layersInfo.colorLayers) {
		const unsigned short index = layer.index;
		const MLoopCol& col = colorLayers[index][loop];

		union Convert
		{
			// Color isn't swapped in MLoopCol.
			MLoopCol col;
			unsigned int val;
		};
		Convert con;
		con.col = col;

		rgba[index] = con.val;
	}

	for (const RAS_Mesh::Layer& layer : layersInfo.uvLayers) {
		const unsigned short index = layer.index;
		const MLoopUV& uv = uvLayers[index][loop];
		uvs[index] = mt::vec2_packed(uv.uv);
	}

	/* All vertices have at least one uv and color layer accessible to the user
	 * even if it they are not used in any shaders. Initialize this layer to zero
	 * when no uv or color layer exist.
	 */
	if (layersInfo.uvLayers.empty()) {
		uvs[0] = mt::zero2;
	}
	if (layersInfo.colorLayers.empty()) {
		rgba[0] = 0xFFFFFFFF;
	}
}

static RAS_MaterialBucket *BL_ConvertMaterial(Material *ma, KX_Scene *scene, BL_SceneConverter& converter)
{
	KX_BlenderMaterial *mat = converter.FindMaterial(ma);

	if (!mat) {
		std::string name = ma->id.name;
		// Always ensure that the name of a material start with "MA" prefix due to video texture name check.
		if (name.empty()) {
			name = "MA";
		}

		mat = new KX_BlenderMaterial(ma, name, scene);

		// this is needed to free up memory afterwards.
		converter.RegisterMaterial(mat, ma);
	}

	// see if a bucket was reused or a new one was created
	// this way only one KX_BlenderMaterial object has to exist per bucket
	bool bucketCreated;
	RAS_MaterialBucket *bucket = scene->GetBucketManager()->FindBucket(mat, bucketCreated);

	return bucket;
}

/// True when the mesh has 2.4x TexFace "Text" faces (bitmap font).
static bool BL_MeshHasBitmapText(const Mesh *me)
{
	if (!me->mtpoly) {
		return false;
	}
	for (int i = 0; i < me->totpoly; ++i) {
		if ((me->mtpoly[i].mode & TF_BMFONT) && me->mtpoly[i].tpage) {
			return true;
		}
	}
	return false;
}

/// Glyph table of a 2.4x bitmap font image, nullptr when the image is not a bitmap font.
static std::shared_ptr<std::vector<KX_Mesh::BitmapGlyph> > BL_BitmapFontGlyphs(Image *ima)
{
	std::shared_ptr<std::vector<KX_Mesh::BitmapGlyph> > glyphs;
	ImBuf *ibuf = BKE_image_acquire_ibuf(ima, nullptr, nullptr);
	if (ibuf) {
		if (!(ibuf->userflags & IB_BITMAPFONT)) {
			detectBitmapFont(ibuf);
		}
		if (ibuf->userflags & IB_BITMAPFONT) {
			glyphs.reset(new std::vector<KX_Mesh::BitmapGlyph>(256));
			for (unsigned short c = 0; c < 256; ++c) {
				KX_Mesh::BitmapGlyph& g = (*glyphs)[c];
				matrixGlyph(ibuf, c, &g.centerx, &g.centery, &g.sizex, &g.sizey, &g.transx, &g.transy, &g.movex, &g.movey, &g.advance);
			}
		}
	}
	BKE_image_release_ibuf(ima, ibuf, nullptr);
	return glyphs;
}

/* blenderobj can be nullptr, make sure its checked for */
static bool BL_NodeTreeHasWireframe(const bNodeTree *ntree, int depth)
{
	if (!ntree || depth > 8) {
		return false;
	}
	for (const bNode *node = (const bNode *)ntree->nodes.first; node; node = node->next) {
		if (node->type == SH_NODE_WIREFRAME) {
			return true;
		}
		if (node->type == NODE_GROUP && BL_NodeTreeHasWireframe((const bNodeTree *)node->id, depth + 1)) {
			return true;
		}
	}
	return false;
}

/// UV map named by the first tangent space Normal Map or UV Map Tangent node, nullptr when none names one.
static const char *BL_NodeTreeTangentUv(const bNodeTree *ntree, int depth)
{
	if (!ntree || depth > 8) {
		return nullptr;
	}
	for (const bNode *node = (const bNode *)ntree->nodes.first; node; node = node->next) {
		if (node->type == SH_NODE_NORMAL_MAP && node->storage) {
			const NodeShaderNormalMap *nm = (const NodeShaderNormalMap *)node->storage;
			if (nm->space == SHD_SPACE_TANGENT && nm->uv_map[0]) {
				return nm->uv_map;
			}
		}
		else if (node->type == SH_NODE_TANGENT && node->storage) {
			const NodeShaderTangent *nt = (const NodeShaderTangent *)node->storage;
			if (nt->direction_type == SHD_TANGENT_UVMAP && nt->uv_map[0]) {
				return nt->uv_map;
			}
		}
		else if (node->type == NODE_GROUP) {
			if (const char *name = BL_NodeTreeTangentUv((const bNodeTree *)node->id, depth + 1)) {
				return name;
			}
		}
	}
	return nullptr;
}

bool BL_MaterialUsesWireframe(const Material *ma)
{
	return ma && ma->use_nodes && BL_NodeTreeHasWireframe(ma->nodetree, 0);
}

/** The triangle order of this material's arrays is visible (alpha/additive blending, depth transparency, wire):
 * same rules as KX_BlenderMaterial's raster mode, read from the Blender material so the cooked key built by
 * BL_PrepareMeshes (Blender materials) and by BL_CookedMeshKey (converted materials) agree. */
static bool BL_DrawOrderMatters(const Material *ma)
{
	if (!ma) {
		return true;
	}
	short blend = ma->game.alpha_blend;
	if ((ma->mode & MA_TRANSP) && (ma->mode & MA_ZTRANSP) && blend == GEMAT_SOLID) {
		blend = GEMAT_ALPHA;
	}
	if (ma->game.flag & GEMAT_WATER) {
		blend = GEMAT_ALPHA;
	}
	return ELEM(blend, GEMAT_ALPHA, GEMAT_ALPHA_SORT, GEMAT_ADD) || (ma->mode2 & MA_DEPTH_TRANSP) ||
	       ma->material_type == MA_TYPE_WIRE || BL_MaterialUsesWireframe(ma);
}

/** Mesh data computed ahead by BL_PrepareMeshes on worker threads: the derived mesh with its loop normals and
 * tangents already added (when they will be needed), and the loop data hash taken before. */
struct BL_PreparedMesh
{
	Mesh *me;
	Object *ob;
	std::vector<Material *> materials;
	bool boneData;
	DerivedMesh *dm = nullptr;
	uint64_t loopHash = 0;
	uint64_t cookKey = 0;
	bool withTangents = false;
	char tangentUvName[MAX_NAME] = "";
	bool compute = false;
};

struct BL_PreparedMeshes
{
	std::vector<BL_PreparedMesh> meshes;
	std::unordered_map<Mesh *, unsigned int> index;
};

// Only set while BL_ConvertBlenderObjects runs (thread_local: async LibLoad converts in a worker).
static thread_local BL_PreparedMeshes *preparedMeshes = nullptr;

/// RANGE_MESHOPT_OFF=1 keeps the converted draw order (A/B); part of the cooked mesh key.
static bool BL_MeshoptDisabled()
{
	static const bool disabled = (getenv("RANGE_MESHOPT_OFF") != nullptr);
	return disabled;
}

/** Reorders the draw indices of each opaque triangle array for the GPU post-transform vertex cache
 * (meshoptimizer, docs/plano-opensource.md). Called by the raw conversion path before the .cooked record
 * is saved, so a cooked load gets the same order without paying for it; never in BL_ModifierDeformer's
 * per-frame rebuild. Only the draw order changes: vertices and the triangle list (getPolygon, physics)
 * stay as converted. */
static void BL_OptimizeDrawOrder(const std::vector<BL_MeshMaterial>& mats)
{
	if (BL_MeshoptDisabled()) {
		return;
	}
	static const bool log = (getenv("RANGE_MESHOPT_LOG") != nullptr);
	std::vector<unsigned int> reordered;
	for (const BL_MeshMaterial& mat : mats) {
		RAS_DisplayArray *array = mat.array;
		if (!array || !mat.bucket || array->GetPrimitiveType() != RAS_DisplayArray::TRIANGLES || mat.wire ||
		    mat.barycentric || BL_DrawOrderMatters(mat.bucket->GetMaterial()->GetBlenderMaterial()))
		{
			continue;
		}
		const unsigned int count = array->GetPrimitiveIndexCount();
		// Below a few hundred triangles the cache order changes nothing measurable.
		if (count < 3 * 256 || count % 3 != 0) {
			continue;
		}
		unsigned int *indices = array->GetPrimitiveIndicesForReorder();
		const unsigned int vertexCount = array->GetVertexCount();
		const float acmrBefore = log ? meshopt_analyzeVertexCache(indices, count, vertexCount, 32, 0, 0).acmr : 0.0f;
		const double start = log ? PIL_check_seconds_timer() : 0.0;
		reordered.resize(count);
		meshopt_optimizeVertexCache(reordered.data(), indices, count, vertexCount);
		memcpy(indices, reordered.data(), sizeof(unsigned int) * count);
		const double elapsed = log ? PIL_check_seconds_timer() - start : 0.0;
		if (log) {
			const float acmrAfter = meshopt_analyzeVertexCache(indices, count, vertexCount, 32, 0, 0).acmr;
			CM_Message("meshopt: " << count / 3 << " tris, ACMR " << acmrBefore << " -> " << acmrAfter << ", "
			           << elapsed * 1000.0 << " ms");
		}
	}
}

KX_Mesh *BL_ConvertMesh(Mesh *me, Object *blenderobj, KX_Scene *scene, BL_SceneConverter& converter)
{
	KX_Mesh *meshobj;

	const bool debugNav = blenderobj && (blenderobj->gameflag & OB_NAVMESH);
	if (debugNav) {
	}

	// Without checking names, we get some reuse we don't want that can cause
	// problems with material LoDs.
	// Bitmap text is generated per object from its "Text" property, never share it.
	const bool bitmapText = BL_MeshHasBitmapText(me);
	if (blenderobj && !bitmapText && ((meshobj = converter.FindGameMesh(me)) != nullptr)) {
		const std::string bge_name = meshobj->GetName();
		const std::string blender_name = ((ID *)blenderobj->data)->name + 2;
		if (bge_name == blender_name) {
			++BL_LoadStats::Get().meshesReused;
			return meshobj;
		}
	}

	BL_LoadStats& loadStats = BL_LoadStats::Get();
	BL_LoadTimer meshTimer(loadStats.mesh);
	++loadStats.meshes;

	if (debugNav) {
	}
	// Get DerivedMesh data, prepared ahead for the meshes of the scene objects.
	DerivedMesh *dm = nullptr;
	uint64_t preparedLoopHash = 0;
	if (preparedMeshes && blenderobj) {
		const auto it = preparedMeshes->index.find(me);
		if (it != preparedMeshes->index.end()) {
			BL_PreparedMesh& prepared = preparedMeshes->meshes[it->second];
			if (prepared.ob == blenderobj && prepared.dm) {
				dm = prepared.dm;
				preparedLoopHash = prepared.loopHash;
				prepared.dm = nullptr;
			}
		}
	}
	if (!dm) {
		BL_LoadTimer dmTimer(loadStats.meshDm);
		dm = CDDM_from_mesh(me);
	}
	if (debugNav) {
	}
	// Alpha cards (foliage, impostors): trim the empty parts of the quad (BL_TrimAlphaCards).
	if (!bitmapText && !debugNav) {
		DerivedMesh *trimmed = (scene && scene->GetBlenderScene() && (scene->GetBlenderScene()->gm.lodflag & SCE_TRIM_ALPHA_CARDS)) ?
		                       BL_TrimAlphaCards(dm, me, blenderobj, &converter) : nullptr;
		if (trimmed) {
			dm->release(dm);
			dm = trimmed;
			preparedLoopHash = 0;  // hashed before the trim: hash the new loops again
		}
	}

	/* Extract available layers.
	 * Get the active color and uv layer. */
	const short activeUv = CustomData_get_active_layer(&dm->loopData, CD_MLOOPUV);
	const short activeColor = CustomData_get_active_layer(&dm->loopData, CD_MLOOPCOL);
	const unsigned short uvCount = CustomData_number_of_layers(&dm->loopData, CD_MLOOPUV);
	const unsigned short colorCount = CustomData_number_of_layers(&dm->loopData, CD_MLOOPCOL);

	RAS_Mesh::LayersInfo layersInfo;
	layersInfo.activeUv = (activeUv == -1) ? 0 : activeUv;
	layersInfo.activeColor = (activeColor == -1) ? 0 : activeColor;

	// Extract UV loops.
	for (unsigned short i = 0; i < uvCount; ++i) {
		const std::string name = CustomData_get_layer_name(&dm->loopData, CD_MLOOPUV, i);
		layersInfo.uvLayers.push_back({i, name});
	}
	// Extract color loops.
	for (unsigned short i = 0; i < colorCount; ++i) {
		const std::string name = CustomData_get_layer_name(&dm->loopData, CD_MLOOPCOL, i);
		layersInfo.colorLayers.push_back({i, name});
	}

	// Initialize vertex format with used uv and color layers.
	RAS_DisplayArray::Format vertformat;
	vertformat.uvSize = max_ii(1, uvCount);
	vertformat.colorSize = max_ii(1, colorCount);

	const bool bMayHaveBoneData = (blenderobj && me->dvert && blenderobj->defbase.first &&
	                                BL_ModifierDeformer::HasArmatureDeformer(blenderobj));

	meshobj = new KX_Mesh(scene, me, layersInfo);

	const unsigned short totmat = max_ii(me->totcol, 1);
	std::vector<BL_MeshMaterial> mats(totmat);
	// Convert all the materials contained in the mesh.
	for (unsigned short i = 0; i < totmat; ++i) {
		Material *ma = nullptr;
		if (blenderobj) {
			ma = give_current_material(blenderobj, i + 1);
		}
		else {
			ma = me->mat ? me->mat[i] : nullptr;
		}
		// Check for blender material
		if (!ma) {
			ma = &defmaterial;
		}

		/* Only reserve the bone index/weight attributes (32 extra bytes/vertex) for materials
		 * that actually opt into GPU skinning. A CPU-skinned character (the common case) never
		 * reads these attributes, so paying for the wider vertex format there is pure waste that
		 * measurably slows down the whole scene once any character in it uses GPU skinning. */
		RAS_DisplayArray::Format matVertformat = vertformat;
		matVertformat.hasBoneData = bMayHaveBoneData && (ma->shade_flag & MA_SKINNING) != 0;
		matVertformat.hasTessData = GPU_material_wants_tessellation(ma);

		RAS_MaterialBucket *bucket = BL_ConvertMaterial(ma, scene, converter);
		RAS_MeshMaterial *meshmat = meshobj->AddMaterial(bucket, i, matVertformat);
		RAS_IMaterial *mat = meshmat->GetBucket()->GetMaterial();

		mats[i] = {meshmat->GetDisplayArray(), bucket, mat->IsVisible(), mat->IsTwoSided(), mat->IsCollider(), mat->IsWire(),
		           BL_MaterialUsesWireframe(ma)};
	}

	std::vector<KX_Mesh::BitmapTextFace> bitmapTextFaces;
	BL_ConvertDerivedMeshToArray(dm, me, blenderobj, mats, layersInfo, bitmapText ? &bitmapTextFaces : nullptr, true,
	                             preparedLoopHash, !bitmapText);
	meshobj->SetBitmapTextFaces(bitmapTextFaces);

	{
		BL_LoadTimer endTimer(loadStats.meshEnd);
		meshobj->EndConversion(scene->GetBoundingBoxManager());
	}

	dm->release(dm);

	// Needed for python scripting.
	scene->GetLogicManager()->RegisterMeshName(meshobj->GetName(), meshobj);
	converter.RegisterGameMesh(meshobj, me);

	return meshobj;
}

/** Mesh of a template of another scene: copies the already converted display arrays instead of converting
 * the Blender mesh again, only the buckets come from this scene. */
KX_Mesh *BL_CopyConvertedMesh(KX_Mesh *source, KX_Scene *scene, BL_SceneConverter& converter)
{
	if (!source->GetMesh() || source->HasBitmapText()) {
		return nullptr;
	}
	for (RAS_MeshMaterial *meshmat : source->GetMeshMaterialList()) {
		KX_BlenderMaterial *bm = static_cast<KX_BlenderMaterial *>(meshmat->GetBucket()->GetMaterial());
		if (!bm || !bm->GetBlenderMaterial()) {
			return nullptr;
		}
	}

	KX_Mesh *meshobj = new KX_Mesh(scene, source->GetMesh(), source->GetLayersInfo());
	for (RAS_MeshMaterial *meshmat : source->GetMeshMaterialList()) {
		KX_BlenderMaterial *bm = static_cast<KX_BlenderMaterial *>(meshmat->GetBucket()->GetMaterial());
		RAS_MaterialBucket *bucket = BL_ConvertMaterial(bm->GetBlenderMaterial(), scene, converter);
		meshobj->AddMaterial(bucket, meshmat->GetIndex(), new RAS_DisplayArray(*meshmat->GetDisplayArray()));
	}
	meshobj->EndConversion(scene->GetBoundingBoxManager());

	scene->GetLogicManager()->RegisterMeshName(meshobj->GetName(), meshobj);
	converter.RegisterGameMesh(meshobj, source->GetMesh());
	return meshobj;
}

/** Which vertex groups of  ob drive a deform bone of its armature, by def_nr. BL_SkinDeformer skips the
 * other groups (no bone, or a bone with Deform off) and renormalizes over the rest, so the GPU weights
 * must skip them too, otherwise a vertex painted in such a group stays partly in rest pose on the GPU.
 * Without an armature to check against every group counts, as before.
 */
static std::vector<bool> BL_DeformGroupsWithBone(Object *ob, unsigned short defbaseTot)
{
	std::vector<bool> groups(defbaseTot, true);
	Object *armob = (ob->parent && ob->parent->type == OB_ARMATURE) ? ob->parent : nullptr;
	if (!armob) {
		ModifierData *md = (ModifierData *)ob->modifiers.first;
		if (md && md->type == eModifierType_Armature) {
			armob = ((ArmatureModifierData *)md)->object;
		}
	}
	if (!armob || armob->type != OB_ARMATURE || !armob->data) {
		return groups;
	}

	bArmature *arm = (bArmature *)armob->data;
	unsigned short i = 0;
	for (bDeformGroup *dg = (bDeformGroup *)ob->defbase.first; dg && i < defbaseTot; dg = dg->next, ++i) {
		Bone *bone = BKE_armature_find_bone_name(arm, dg->name);
		groups[i] = bone && !(bone->flag & BONE_NO_DEFORM);
	}
	return groups;
}

/** Pick the top 4 vertex-group weights for a vertex (GPU skinning budget), renormalized to sum to 1,
 * and expressed as (def_nr, weight) pairs padded with (0, 0) for unused slots. Groups without a
 * deform bone are skipped (see BL_DeformGroupsWithBone).
 */
static void BL_ComputeVertexBoneData(const MDeformVert& dv, const std::vector<bool>& deformGroups,
                                      mt::vec4_packed& boneIndices, mt::vec4_packed& boneWeights)
{
	float indices[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	float weights[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	unsigned short numPicked = 0;

	for (unsigned int i = 0; i < dv.totweight; ++i) {
		const MDeformWeight& dw = dv.dw[i];
		if (dw.def_nr >= deformGroups.size() || !deformGroups[dw.def_nr] || dw.weight <= 0.0f) {
			continue;
		}

		// Insert keeping the 4 highest weights, smallest first.
		if (numPicked < 4) {
			indices[numPicked] = (float)dw.def_nr;
			weights[numPicked] = dw.weight;
			++numPicked;
		}
		else if (dw.weight > weights[0]) {
			indices[0] = (float)dw.def_nr;
			weights[0] = dw.weight;
		}
		else {
			continue;
		}

		// Bubble the just-inserted entry into sorted (ascending) position.
		for (int j = numPicked - 1; j > 0 && weights[j] < weights[j - 1]; --j) {
			std::swap(weights[j], weights[j - 1]);
			std::swap(indices[j], indices[j - 1]);
		}
	}

	float totalWeight = 0.0f;
	for (unsigned short i = 0; i < 4; ++i) {
		totalWeight += weights[i];
	}
	if (totalWeight > 0.0f) {
		for (unsigned short i = 0; i < 4; ++i) {
			weights[i] /= totalWeight;
		}
	}

	boneIndices = mt::vec4_packed(indices);
	boneWeights = mt::vec4_packed(weights);
}

/** Loop normals and tangents shared by meshes with the same content (Shift+D copies are separate Mesh
 * datablocks with identical data, so the Mesh pointer reuse in BL_ConvertMesh misses them). Only active
 * while BL_ConvertBlenderObjects runs; deformers converting at runtime never see it. */
struct BL_LoopDataCache
{
	struct Entry
	{
		int totloop;
		std::vector<float> normals;   // 3 per loop.
		std::vector<float> tangents;  // 4 per loop, empty without UVs.
	};
	std::unordered_map<uint64_t, Entry> entries;
};

static thread_local BL_LoopDataCache *loopDataCache = nullptr;

static void hash_bytes(uint64_t& h, const void *data, size_t size)
{
	/* Large blocks: 4 independent 64-bit lanes (multiply + xorshift) so the steps overlap; then 8 bytes,
	 * the rest FNV-1a. Part of the .cooked mesh keys: changing it only makes old records miss. */
	const unsigned char *bytes = (const unsigned char *)data;
	const uint64_t k = 0x9e3779b97f4a7c15ULL;
	size_t i = 0;
	if (size >= 64) {
		uint64_t lanes[4] = {h, h ^ 0x632be59bd9b4e019ULL, h ^ 0x8cb92ba72f3d8dd7ULL, h ^ 0xc2b2ae3d27d4eb4fULL};
		for (; i + 32 <= size; i += 32) {
			uint64_t w[4];
			memcpy(w, bytes + i, sizeof(w));
			for (int l = 0; l < 4; ++l) {
				lanes[l] = (lanes[l] ^ w[l]) * k;
				lanes[l] ^= lanes[l] >> 29;
			}
		}
		for (int l = 0; l < 4; ++l) {
			h = (h ^ lanes[l]) * k;
			h ^= h >> 29;
		}
	}
	for (; i + 8 <= size; i += 8) {
		uint64_t word;
		memcpy(&word, bytes + i, sizeof(word));
		h = (h ^ word) * k;
		h ^= h >> 29;
	}
	for (; i < size; ++i) {
		h = (h ^ bytes[i]) * 1099511628211ULL;
	}
}

/// Gathers count fields of size bytes (stride apart) and hashes them as one block.
static void hash_strided(uint64_t& h, const void *base, size_t stride, size_t size, size_t count)
{
	static thread_local std::vector<unsigned char> buffer;
	buffer.resize(size * count);
	const unsigned char *src = (const unsigned char *)base;
	unsigned char *dst = buffer.data();
	for (size_t i = 0; i < count; ++i) {
		memcpy(dst + i * size, src + i * stride, size);
	}
	hash_bytes(h, dst, buffer.size());
}

/// Hash of everything the loop normals and tangents depend on; 0 when the mesh can't be cached.
static uint64_t BL_LoopDataHash(DerivedMesh *dm, Mesh *me, int tangentUv)
{
	// Loop normals already given: nothing to compute or cache.
	if (CustomData_has_layer(&dm->loopData, CD_NORMAL)) {
		return 0;
	}

	uint64_t h = 14695981039346656037ULL;
	const int totvert = dm->getNumVerts(dm);
	const int totedge = dm->getNumEdges(dm);
	const int totloop = dm->getNumLoops(dm);
	const int totpoly = dm->getNumPolys(dm);
	const int counts[4] = {totvert, totedge, totloop, totpoly};
	hash_bytes(h, counts, sizeof(counts));
	const short autosmooth = (me->flag & ME_AUTOSMOOTH) ? 1 : 0;
	hash_bytes(h, &autosmooth, sizeof(autosmooth));
	if (autosmooth) {
		hash_bytes(h, &me->smoothresh, sizeof(me->smoothresh));
	}

	// Fields gathered into blocks: one hash call per element was most of the time.
	const MVert *mverts = dm->getVertArray(dm);
	hash_strided(h, mverts->co, sizeof(MVert), sizeof(mverts->co), totvert);
	static thread_local std::vector<int> fields;
	const MEdge *medges = dm->getEdgeArray(dm);
	fields.resize(totedge * 3);
	for (int i = 0; i < totedge; ++i) {
		fields[i * 3] = (int)medges[i].v1;
		fields[i * 3 + 1] = (int)medges[i].v2;
		fields[i * 3 + 2] = medges[i].flag & ME_SHARP;
	}
	hash_bytes(h, fields.data(), fields.size() * sizeof(int));
	// MLoop is only {v, e}.
	hash_bytes(h, dm->getLoopArray(dm), sizeof(MLoop) * totloop);
	const MPoly *mpolys = dm->getPolyArray(dm);
	fields.resize(totpoly * 3);
	for (int i = 0; i < totpoly; ++i) {
		fields[i * 3] = mpolys[i].loopstart;
		fields[i * 3 + 1] = mpolys[i].totloop;
		fields[i * 3 + 2] = mpolys[i].flag & ME_SMOOTH;
	}
	hash_bytes(h, fields.data(), fields.size() * sizeof(int));
	if (tangentUv != -1) {
		// Tangents come from the UV layer the materials ask for.
		const int uvLayer = tangentUv;
		const MLoopUV *uvs = (const MLoopUV *)CustomData_get_layer_n(&dm->loopData, CD_MLOOPUV, uvLayer);
		hash_bytes(h, &uvLayer, sizeof(uvLayer));
		if (uvs) {
			hash_strided(h, uvs->uv, sizeof(MLoopUV), sizeof(uvs->uv), totloop);
		}
	}
	/* Custom split normals (imported characters) are an input of the loop normals. Meshes without them keep
	 * the hash they had, so the records already cooked stay valid. */
	const short(*clnors)[2] = (const short(*)[2])CustomData_get_layer(&dm->loopData, CD_CUSTOMLOOPNORMAL);
	if (clnors) {
		const char marker[] = "clnors";
		hash_bytes(h, marker, sizeof(marker));
		hash_bytes(h, clnors, sizeof(short[2]) * totloop);
		// The vertex normals too: the loop normals read them where no custom normal applies.
		hash_strided(h, mverts->no, sizeof(MVert), sizeof(mverts->no), totvert);
	}
	return (h == 0) ? 1 : h;
}

#ifdef WITH_BULLET
/** Key of the cooked display arrays: the loop data hash plus everything else the vertex loop reads
 * (material slots, UV and color layers). */
/// Per material slot flags of the cooked key (array, visible, twoside, collider, wire, barycentric, format, draw order matters).
struct BL_CookedSlotFlags
{
	int flags[8];
};

static uint64_t BL_CookedMeshKeyFlags(uint64_t loopHash, DerivedMesh *dm, const std::vector<BL_CookedSlotFlags>& slots,
                                      const RAS_Mesh::LayersInfo& layersInfo, bool withTangents)
{
	// Bump when the vertex loop or BL_CookedArrays change.
	// 5: draw indices in vertex cache order (meshoptimizer).
	const uint32_t version = 5;
	uint64_t h = loopHash;
	hash_bytes(h, &version, sizeof(version));
	const int head[6] = {withTangents, layersInfo.activeUv, layersInfo.activeColor, (int)layersInfo.uvLayers.size(),
	                     (int)layersInfo.colorLayers.size(), BL_MeshoptDisabled()};
	hash_bytes(h, head, sizeof(head));
	for (const BL_CookedSlotFlags& slot : slots) {
		hash_bytes(h, slot.flags, sizeof(slot.flags));
	}

	const int totloop = dm->getNumLoops(dm);
	const int totpoly = dm->getNumPolys(dm);
	const MPoly *mpolys = dm->getPolyArray(dm);
	hash_strided(h, &mpolys->mat_nr, sizeof(MPoly), sizeof(mpolys->mat_nr), totpoly);
	for (const RAS_Mesh::Layer& layer : layersInfo.uvLayers) {
		const MLoopUV *uvs = (const MLoopUV *)CustomData_get_layer_n(&dm->loopData, CD_MLOOPUV, layer.index);
		if (uvs) {
			hash_strided(h, uvs->uv, sizeof(MLoopUV), sizeof(uvs->uv), totloop);
		}
	}
	for (const RAS_Mesh::Layer& layer : layersInfo.colorLayers) {
		const MLoopCol *cols = (const MLoopCol *)CustomData_get_layer_n(&dm->loopData, CD_MLOOPCOL, layer.index);
		if (cols) {
			hash_bytes(h, cols, sizeof(MLoopCol) * totloop);
		}
	}
	return (h == 0) ? 1 : h;
}

static void BL_SetTessDir(RAS_DisplayArray *array, unsigned int index, const MVert& mvert)
{
	float no[3];
	normal_short_to_float_v3(no, mvert.no);
	array->SetTessDir(index, mt::vec3_packed(no));
}

static uint64_t BL_CookedMeshKey(uint64_t loopHash, DerivedMesh *dm, const std::vector<BL_MeshMaterial>& mats,
                                 const RAS_Mesh::LayersInfo& layersInfo, bool withTangents)
{
	std::vector<BL_CookedSlotFlags> slots(mats.size());
	for (unsigned int i = 0; i < mats.size(); ++i) {
		const BL_MeshMaterial& mat = mats[i];
		const BL_CookedSlotFlags slot = {{mat.array != nullptr, mat.visible, mat.twoside, mat.collider, mat.wire, mat.barycentric,
		                                  mat.array ? mat.array->GetFormat().uvSize | (mat.array->GetFormat().colorSize << 8) |
		                                  (mat.array->GetFormat().hasBoneData << 16) |
		                                  (mat.array->GetFormat().hasTessData << 17) : 0,
		                                  mat.bucket ? BL_DrawOrderMatters(mat.bucket->GetMaterial()->GetBlenderMaterial()) : 1}};
		slots[i] = slot;
	}
	return BL_CookedMeshKeyFlags(loopHash, dm, slots, layersInfo, withTangents);
}

/** Cooked display arrays: for every array (material slots in order, each array once) the source loop of each
 * vertex (top bit: flat face), its normal, its tangent when the mesh uses them, and the primitive and triangle indices. Rebuilding the vertices from their loops
 * skips the vertex sharing search, the slow part of the conversion, and keeps the file small. */
struct BL_CookedArrays
{
	struct View
	{
		const uint32_t *loops;
		// 3 floats per vertex.
		const float *normals;
		// 4 floats per vertex, nullptr without tangents.
		const float *tangents;
		const uint32_t *primitives;
		const uint32_t *triangles;
		unsigned int numVerts, numPrimitives, numTriangles;
	};

	static const uint32_t flatBit = 0x80000000u;
	static const uint32_t sameIndices = 0xffffffffu;

	std::vector<RAS_DisplayArray *> arrays;
	// Per material slot: index in arrays, -1 without array.
	std::vector<int> slots;
	// Recording: the source loops of each array.
	std::vector<std::vector<uint32_t> > loops;

	BL_CookedArrays(const std::vector<BL_MeshMaterial>& mats)
	{
		for (const BL_MeshMaterial& mat : mats) {
			int slot = -1;
			if (mat.array) {
				const auto it = std::find(arrays.begin(), arrays.end(), mat.array);
				slot = (int)(it - arrays.begin());
				if (it == arrays.end()) {
					arrays.push_back(mat.array);
				}
			}
			slots.push_back(slot);
		}
		loops.resize(arrays.size());
	}

	inline void Add(unsigned int matIndex, unsigned int loop, bool flat)
	{
		loops[slots[matIndex]].push_back(loop | (flat ? flatBit : 0));
	}

	/// False when an array was filled outside Add() (its vertices don't match the loops).
	bool Save(std::vector<char>& data, bool withTangents) const
	{
		for (unsigned int a = 0; a < arrays.size(); ++a) {
			const RAS_DisplayArray *array = arrays[a];
			const unsigned int numPrimitives = array->GetPrimitiveIndexCount();
			const unsigned int numTriangles = array->GetTriangleIndexCount();
			if (loops[a].size() != array->GetVertexCount()) {
				return false;
			}
			std::vector<uint32_t> values = {(uint32_t)loops[a].size(), numPrimitives, numTriangles};
			values.insert(values.end(), loops[a].begin(), loops[a].end());
			// Loop normals and tangents (mikktspace) are most of the conversion time left with cooked arrays.
			for (unsigned int i = 0; i < loops[a].size(); ++i) {
				uint32_t bits[3];
				memcpy(bits, const_cast<RAS_DisplayArray *>(array)->GetNormal(i).data, sizeof(bits));
				values.insert(values.end(), bits, bits + 3);
			}
			if (withTangents) {
				for (unsigned int i = 0; i < loops[a].size(); ++i) {
					const mt::vec4_packed& tan = const_cast<RAS_DisplayArray *>(array)->GetTangent(i);
					uint32_t bits[4];
					memcpy(bits, tan.data, sizeof(bits));
					values.insert(values.end(), bits, bits + 4);
				}
			}
			bool same = (numPrimitives == numTriangles);
			for (unsigned int i = 0; i < numPrimitives; ++i) {
				values.push_back(array->GetPrimitiveIndex(i));
				same = same && array->GetPrimitiveIndex(i) == array->GetTriangleIndex(i);
			}
			if (same) {
				values[2] = sameIndices;
			}
			else {
				for (unsigned int i = 0; i < numTriangles; ++i) {
					values.push_back(array->GetTriangleIndex(i));
				}
			}
			const char *bytes = (const char *)values.data();
			data.insert(data.end(), bytes, bytes + values.size() * sizeof(uint32_t));
		}
		return true;
	}

	/// Checks the whole data against the mesh before anything is added to the arrays.
	bool Parse(const std::vector<char>& data, unsigned int totloop, bool withTangents, std::vector<View>& views) const
	{
		const uint32_t *pos = (const uint32_t *)data.data();
		const uint32_t *end = pos + data.size() / sizeof(uint32_t);
		for (unsigned int a = 0; a < arrays.size(); ++a) {
			if (end - pos < 3) {
				return false;
			}
			View view;
			view.numVerts = pos[0];
			view.numPrimitives = pos[1];
			const bool same = (pos[2] == sameIndices);
			view.numTriangles = same ? view.numPrimitives : pos[2];
			pos += 3;
			const size_t tanCount = withTangents ? (size_t)view.numVerts * 4 : 0;
			const size_t norCount = (size_t)view.numVerts * 3;
			const size_t count = (size_t)view.numVerts + norCount + tanCount + view.numPrimitives + (same ? 0 : view.numTriangles);
			if ((size_t)(end - pos) < count) {
				return false;
			}
			view.loops = pos;
			view.normals = (const float *)(pos + view.numVerts);
			view.tangents = withTangents ? (const float *)(pos + view.numVerts + norCount) : nullptr;
			view.primitives = pos + view.numVerts + norCount + tanCount;
			view.triangles = same ? view.primitives : view.primitives + view.numPrimitives;
			pos += count;
			for (unsigned int i = 0; i < view.numVerts; ++i) {
				if ((view.loops[i] & ~flatBit) >= totloop) {
					return false;
				}
			}
			for (unsigned int i = 0; i < view.numPrimitives; ++i) {
				if (view.primitives[i] >= view.numVerts) {
					return false;
				}
			}
			for (unsigned int i = 0; i < view.numTriangles; ++i) {
				if (view.triangles[i] >= view.numVerts) {
					return false;
				}
			}
			views.push_back(view);
		}
		return pos == end;
	}
};
#endif

void BL_ConvertDerivedMeshToArray(DerivedMesh *dm, Mesh *me, Object *blenderobj, const std::vector<BL_MeshMaterial>& mats,
                                  const RAS_Mesh::LayersInfo& layersInfo, std::vector<KX_Mesh::BitmapTextFace> *bitmapTextFaces,
                                  bool needTangents, uint64_t preparedLoopHash, bool optimizeDrawOrder)
{
	const MTexPoly *mtpolys = bitmapTextFaces ? (MTexPoly *)CustomData_get_layer(&dm->polyData, CD_MTEXPOLY) : nullptr;
	std::map<Image *, std::shared_ptr<std::vector<KX_Mesh::BitmapGlyph> > > fontGlyphs;

	const bool bMayHaveBoneData = (blenderobj && me->dvert && blenderobj->defbase.first &&
	                                BL_ModifierDeformer::HasArmatureDeformer(blenderobj));
	const unsigned short defbaseTot = bMayHaveBoneData ? BLI_listbase_count(&blenderobj->defbase) : 0;
	/* Bone name lookups: only when a material actually reads the bone attributes (GPU Skinning), since
	 * BL_ModifierDeformer rebuilds the arrays through here every frame. */
	const bool anyBoneData = bMayHaveBoneData && std::any_of(mats.begin(), mats.end(), [](const BL_MeshMaterial& mat) {
		return mat.array && mat.array->GetFormat().hasBoneData;
	});
	const std::vector<bool> deformGroups = anyBoneData ? BL_DeformGroupsWithBone(blenderobj, defbaseTot) : std::vector<bool>();
	const MVert *mverts = dm->getVertArray(dm);
	const int totverts = dm->getNumVerts(dm);
	const MPoly *mpolys = (MPoly *)dm->getPolyArray(dm);
	const MLoopTri *mlooptris = (MLoopTri *)dm->getLoopTriArray(dm);
	const MLoop *mloops = (MLoop *)dm->getLoopArray(dm);
	const MEdge *medges = (MEdge *)dm->getEdgeArray(dm);
	const unsigned int numpolys = dm->getNumPolys(dm);

	const bool withTangents = needTangents && !layersInfo.uvLayers.empty();
	/* Tangents follow the UV layer the materials ask for (Normal Map/Tangent node "UV Map"),
	 * the active layer when none asks. Shaders are built after the mesh conversion, so read the node trees. */
	int tangentUv = max_ii(0, CustomData_get_active_layer(&dm->loopData, CD_MLOOPUV));
	if (withTangents) {
		for (const BL_MeshMaterial& mat : mats) {
			const Material *ma = mat.bucket ? mat.bucket->GetMaterial()->GetBlenderMaterial() : nullptr;
			const char *name = (ma && ma->use_nodes) ? BL_NodeTreeTangentUv(ma->nodetree, 0) : nullptr;
			const int index = name ? CustomData_get_named_layer(&dm->loopData, CD_MLOOPUV, name) : -1;
			if (index != -1) {
				tangentUv = index;
				break;
			}
		}
	}
	char tangentUvName[MAX_NAME] = "";
	if (withTangents) {
		BLI_strncpy(tangentUvName, CustomData_get_layer_name(&dm->loopData, CD_MLOOPUV, tangentUv), sizeof(tangentUvName));
	}
	const int totloop = dm->getNumLoops(dm);
	BL_LoadStats& loadStats = BL_LoadStats::Get();
	uint64_t loopHash = 0;
	const BL_LoopDataCache::Entry *cached = nullptr;
	if (preparedLoopHash) {
		// Hashed by BL_PrepareMeshes before it added the normals and tangents.
		loopHash = preparedLoopHash;
	}
	else if (loopDataCache && !CustomData_has_layer(&dm->loopData, CD_TANGENT)) {
		BL_LoadTimer hashTimer(loadStats.loopHash);
		loopHash = BL_LoopDataHash(dm, me, withTangents ? tangentUv : -1);
	}

#ifdef WITH_BULLET
	// Cooked display arrays (.cooked file): the vertex sharing loop below is skipped.
	uint64_t cookKey = 0;
	std::unique_ptr<BL_CookedArrays> cookedArrays;
	std::vector<BL_CookedArrays::View> cookedViews;
	// optimizeDrawOrder false (BL_ModifierDeformer rebuild): never reads or writes the cooked draw order.
	// Bone data is not stored: it comes from the vertex groups of the vertex, filled again when loading.
	if (loopHash && !bitmapTextFaces && optimizeDrawOrder) {
		BL_LoadTimer cookTimer(loadStats.meshCooked);
		cookKey = BL_CookedMeshKey(loopHash, dm, mats, layersInfo, withTangents);
		cookedArrays.reset(new BL_CookedArrays(mats));
		const std::vector<char> *data = CcdCookedData::FindMesh(cookKey);
		if (data && cookedArrays->Parse(*data, totloop, withTangents, cookedViews)) {
			++loadStats.meshesCooked;
			cookKey = 0;
		}
		else if (!CcdCookedData::IsRecording()) {
			cookKey = 0;
			cookedArrays.reset();
		}
	}
	// Recording when cookKey is still set; loading when cookedViews is filled.
	BL_CookedArrays *recorder = cookKey ? cookedArrays.get() : nullptr;
#endif

	if (loopHash) {
		const auto it = loopHash ? loopDataCache->entries.find(loopHash) : loopDataCache->entries.end();
		// A prepared mesh already has its own normals (same values, the hash covers their inputs).
		if (it != loopDataCache->entries.end() && it->second.totloop == totloop &&
		    it->second.tangents.empty() == !withTangents && CustomData_get_layer_index(&dm->loopData, CD_NORMAL) == -1)
		{
			cached = &it->second;
		}
	}

	if (cached) {
		++loadStats.loopDataReused;
		CustomData_add_layer(&dm->loopData, CD_NORMAL, CD_DUPLICATE, (void *)cached->normals.data(), totloop);
		if (withTangents) {
			// CD_TANGENT elements are 16 floats (legacy face size) while loops use the first 4: copy those only.
			float(*tangents)[4] = (float(*)[4])CustomData_add_layer_named(&dm->loopData, CD_TANGENT, CD_CALLOC, nullptr,
			                                                              totloop, tangentUvName);
			memcpy(tangents, cached->tangents.data(), sizeof(float[4]) * totloop);
		}
	}

	// Cooked arrays carry their normals and tangents.
	bool arraysCooked = false;
#ifdef WITH_BULLET
	arraysCooked = !cookedViews.empty();
#endif
	if (!arraysCooked && CustomData_get_layer_index(&dm->loopData, CD_NORMAL) == -1) {
		BL_LoadTimer normalsTimer(loadStats.normals);
		dm->calcLoopNormals(dm, (me->flag & ME_AUTOSMOOTH), me->smoothresh);
	}
	const float(*normals)[3] = (float(*)[3])dm->getLoopDataArray(dm, CD_NORMAL);

	float(*tangent)[4] = nullptr;
	if (withTangents && !arraysCooked) {
		if (CustomData_get_named_layer_index(&dm->loopData, CD_TANGENT, tangentUvName) == -1) {
			BL_LoadTimer tangentTimer(loadStats.tangent);
			++loadStats.tangentMeshes;
			char tangentNames[1][MAX_NAME];
			BLI_strncpy(tangentNames[0], tangentUvName, MAX_NAME);
			DM_calc_loop_tangents(dm, false, (const char(*)[MAX_NAME])tangentNames, 1);
		}
		tangent = (float(*)[4])CustomData_get_layer_named(&dm->loopData, CD_TANGENT, tangentUvName);
		if (!tangent) {
			tangent = (float(*)[4])dm->getLoopDataArray(dm, CD_TANGENT);
		}
	}

	if (loopHash && !cached && normals && (!withTangents || tangent)) {
		BL_LoopDataCache::Entry& entry = loopDataCache->entries[loopHash];
		entry.totloop = totloop;
		entry.normals.assign(&normals[0][0], &normals[0][0] + totloop * 3);
		if (withTangents) {
			entry.tangents.assign(&tangent[0][0], &tangent[0][0] + totloop * 4);
		}
	}

	// List of MLoopUV per uv layer index.
	std::vector<MLoopUV *> uvLayers(layersInfo.uvLayers.size());
	// List of MLoopCol per color layer index.
	std::vector<MLoopCol *> colorLayers(layersInfo.colorLayers.size());

	for (const RAS_Mesh::Layer& layer : layersInfo.uvLayers) {
		const unsigned short index = layer.index;
		uvLayers[index] = (MLoopUV *)CustomData_get_layer_n(&dm->loopData, CD_MLOOPUV, index);
	}
	for (const RAS_Mesh::Layer& layer : layersInfo.colorLayers) {
		const unsigned short index = layer.index;
		colorLayers[index] = (MLoopCol *)CustomData_get_layer_n(&dm->loopData, CD_MLOOPCOL, index);
	}

#ifdef WITH_BULLET
	if (!cookedViews.empty()) {
		BL_LoadTimer cookTimer(loadStats.meshCooked);
		// Same vertices as the loop below would add (see BL_GetUvRgba), written in bulk layer by layer.
		for (unsigned int a = 0; a < cookedViews.size(); ++a) {
			const BL_CookedArrays::View& view = cookedViews[a];
			RAS_DisplayArray *array = cookedArrays->arrays[a];
			const unsigned int n = view.numVerts;
			array->Reserve(n, view.numPrimitives, view.numTriangles);
			const RAS_DisplayArray::VertexSpan span = array->AppendVertices(n);
			const bool boneData = bMayHaveBoneData && array->GetFormat().hasBoneData;
			for (unsigned int i = 0; i < n; ++i) {
				const unsigned int vertid = mloops[view.loops[i] & ~BL_CookedArrays::flatBit].v;
				span.positions[i] = mt::vec3_packed(mverts[vertid].co);
				if (array->GetFormat().hasTessData) {
					BL_SetTessDir(array, array->GetVertexCount() - n + i, mverts[vertid]);
				}
				if (boneData) {
					mt::vec4_packed boneIndices(mt::zero4);
					mt::vec4_packed boneWeights(mt::zero4);
					BL_ComputeVertexBoneData(me->dvert[vertid], deformGroups, boneIndices, boneWeights);
					array->SetBoneIndices(array->GetVertexCount() - n + i, boneIndices);
					array->SetBoneWeights(array->GetVertexCount() - n + i, boneWeights);
				}
				array->AddVertexInfo(vertid, (view.loops[i] & BL_CookedArrays::flatBit) != 0);
			}
			memcpy(span.normals, view.normals, sizeof(float[3]) * n);
			if (view.tangents) {
				memcpy(span.tangents, view.tangents, sizeof(float[4]) * n);
			}
			else {
				memset(span.tangents, 0, sizeof(float[4]) * n);
			}
			for (const RAS_Mesh::Layer& layer : layersInfo.uvLayers) {
				mt::vec2_packed *dst = span.uvs[layer.index];
				const MLoopUV *src = uvLayers[layer.index];
				for (unsigned int i = 0; dst && i < n; ++i) {
					dst[i] = mt::vec2_packed(src[view.loops[i] & ~BL_CookedArrays::flatBit].uv);
				}
			}
			for (const RAS_Mesh::Layer& layer : layersInfo.colorLayers) {
				unsigned int *dst = span.colors[layer.index];
				const MLoopCol *src = colorLayers[layer.index];
				for (unsigned int i = 0; dst && i < n; ++i) {
					memcpy(&dst[i], &src[view.loops[i] & ~BL_CookedArrays::flatBit], sizeof(unsigned int));
				}
			}
			if (layersInfo.uvLayers.empty() && span.uvs[0]) {
				std::fill(span.uvs[0], span.uvs[0] + n, mt::vec2_packed(mt::zero2));
			}
			if (layersInfo.colorLayers.empty() && span.colors[0]) {
				std::fill(span.colors[0], span.colors[0] + n, 0xFFFFFFFFu);
			}
			array->AddIndices(view.primitives, view.numPrimitives, view.triangles, view.numTriangles);
		}
		return;
	}
#endif

	BL_SharedVertexMap sharedMap(totverts, totloop);

	/* Preallocate each material's arrays: index counts are exact, vertex counts are estimated
	 * by the material's loops capped at the mesh vertices (smooth meshes share most loops). */
	if (!mtpolys) {
		std::vector<unsigned int> matLoops(mats.size(), 0);
		std::vector<unsigned int> matTris(mats.size(), 0);
		for (unsigned int i = 0; i < numpolys; ++i) {
			const unsigned int m = min_ii(mpolys[i].mat_nr, (int)mats.size() - 1);
			matLoops[m] += mpolys[i].totloop;
			matTris[m] += ME_POLY_TRI_TOT(&mpolys[i]);
		}
		for (unsigned int m = 0; m < mats.size(); ++m) {
			const BL_MeshMaterial& mat = mats[m];
			if (matLoops[m] == 0 || mat.wire || !mat.array) {
				continue;
			}
			const unsigned int indices = matTris[m] * 3;
			const unsigned int vertices = mat.barycentric ? indices : (std::min)(matLoops[m], (unsigned int)totverts);
			mat.array->Reserve(vertices, mat.visible ? indices : 0, indices);
		}
	}

	// Tracked vertices during a mpoly conversion, should never be used by the next mpoly.
	std::vector<unsigned int> vertices(totverts, -1);

	for (unsigned int i = 0; i < numpolys; ++i) {
		const MPoly& mpoly = mpolys[i];

		// Old files can store a material index past the mesh material count; clamp like Blender does.
		const unsigned int matIndex = min_ii(mpoly.mat_nr, (int)mats.size() - 1);
		const BL_MeshMaterial& mat = mats[matIndex];
		RAS_DisplayArray *array = mat.array;

		// Mark face as flat, so vertices are split.
		const bool flat = (mpoly.flag & ME_SMOOTH) == 0;

		const unsigned int lpstart = mpoly.loopstart;
		const unsigned int totlp = mpoly.totloop;

		// 2.4x bitmap text face: reserve one quad per character, placed by KX_Mesh::UpdateBitmapText().
		if (mtpolys && (mtpolys[i].mode & TF_BMFONT) && mtpolys[i].tpage && mat.visible && !mat.wire &&
		    (totlp == 3 || totlp == 4))
		{
			Image *ima = mtpolys[i].tpage;
			if (fontGlyphs.find(ima) == fontGlyphs.end()) {
				fontGlyphs[ima] = BL_BitmapFontGlyphs(ima);
			}
			const std::shared_ptr<std::vector<KX_Mesh::BitmapGlyph> >& glyphs = fontGlyphs[ima];

			if (glyphs) {
				KX_Mesh::BitmapTextFace face;
				face.array = array;
				face.firstVertex = array->GetVertexCount();
				face.numVerts = totlp;
				face.glyphs = glyphs;

				static const float dummyTangent[4] = {0.0f, 0.0f, 0.0f, 0.0f};
				const mt::vec4_packed boneZero(mt::zero4);
				for (unsigned int slot = 0; slot < KX_Mesh::BitmapTextMaxChars; ++slot) {
					for (unsigned int j = 0; j < totlp; ++j) {
						const unsigned int loop = lpstart + j;
						const unsigned int vertid = mloops[loop].v;
						mt::vec2_packed uvs[RAS_Texture::MaxUnits];
						unsigned int rgba[RAS_Texture::MaxUnits];
						BL_GetUvRgba(layersInfo, uvLayers, colorLayers, loop, uvs, rgba);
						if (slot == 0) {
							face.co[j] = mt::vec3(mverts[vertid].co);
							face.uv[j] = mt::vec2(uvs[layersInfo.activeUv].x, uvs[layersInfo.activeUv].y);
						}
						array->AddVertex(mt::vec3_packed(mverts[vertid].co), mt::vec3_packed(normals[loop]),
						                 mt::vec4_packed(tangent ? tangent[loop] : dummyTangent), uvs, rgba, vertid, true,
						                 boneZero, boneZero);
					}
					const unsigned int first = face.firstVertex + slot * totlp;
					const unsigned int tris[2][3] = {{0, 1, 2}, {0, 2, 3}};
					for (unsigned short t = 0; t < totlp - 2; ++t) {
						for (unsigned short k = 0; k < 3; ++k) {
							array->AddPrimitiveIndex(first + tris[t][k]);
							// Only the face itself is used for physics and ray casts.
							if (slot == 0) {
								array->AddTriangleIndex(first + tris[t][k]);
							}
						}
					}
				}
				bitmapTextFaces->push_back(face);
				continue;
			}
		}
		const unsigned int ltstart = poly_to_tri_count(i, mpoly.loopstart);
		const unsigned int lttot = ME_POLY_TRI_TOT(&mpoly);

		// Wireframe node: no vertex sharing, so gl_VertexID % 3 is the triangle corner.
		if (mat.barycentric && !mat.wire) {
			for (unsigned int j = ltstart; j < (ltstart + lttot); ++j) {
				const MLoopTri& mlooptri = mlooptris[j];
				for (unsigned short k = 0; k < 3; ++k) {
					const unsigned int loop = mlooptri.tri[k];
					const unsigned int vertid = mloops[loop].v;
					static const float dummyTangent[4] = {0.0f, 0.0f, 0.0f, 0.0f};
					mt::vec2_packed uvs[RAS_Texture::MaxUnits];
					unsigned int rgba[RAS_Texture::MaxUnits];
					BL_GetUvRgba(layersInfo, uvLayers, colorLayers, loop, uvs, rgba);
					mt::vec4_packed boneIndices(mt::zero4);
					mt::vec4_packed boneWeights(mt::zero4);
					if (bMayHaveBoneData && array->GetFormat().hasBoneData) {
						BL_ComputeVertexBoneData(me->dvert[vertid], deformGroups, boneIndices, boneWeights);
					}
					const unsigned int offset = array->AddVertex(mt::vec3_packed(mverts[vertid].co),
						mt::vec3_packed(normals[loop]), mt::vec4_packed(tangent ? tangent[loop] : dummyTangent),
						uvs, rgba, vertid, flat, boneIndices, boneWeights);
					if (array->GetFormat().hasTessData) {
						BL_SetTessDir(array, offset, mverts[vertid]);
					}
#ifdef WITH_BULLET
					if (recorder) {
						recorder->Add(matIndex, loop, flat);
					}
#endif
					if (mat.visible) {
						array->AddPrimitiveIndex(offset);
					}
					array->AddTriangleIndex(offset);
				}
			}
			continue;
		}

		for (unsigned int j = lpstart; j < lpstart + totlp; ++j) {
			const MLoop& mloop = mloops[j];
			const unsigned int vertid = mloop.v;
			const MVert& mvert = mverts[vertid];

			static const float dummyTangent[4] = {0.0f, 0.0f, 0.0f, 0.0f};
			const mt::vec4_packed tan(tangent ? tangent[j] : dummyTangent);
			const mt::vec3_packed nor(normals[j]);
			const mt::vec3_packed pos(mvert.co);
			mt::vec2_packed uvs[RAS_Texture::MaxUnits];
			unsigned int rgba[RAS_Texture::MaxUnits];

			BL_GetUvRgba(layersInfo, uvLayers, colorLayers, j, uvs, rgba);

			const BL_SharedVertexPredicate predicate(array, nor, tan, uvs, rgba);
			int shared = sharedMap.heads[vertid];
			while (shared != -1 && !predicate(sharedMap.pool[shared])) {
				shared = sharedMap.pool[shared].next;
			}

			unsigned int offset;
			if (shared != -1) {
				offset = sharedMap.pool[shared].offset;
			}
			else {
				mt::vec4_packed boneIndices(mt::zero4);
				mt::vec4_packed boneWeights(mt::zero4);
				if (bMayHaveBoneData && array->GetFormat().hasBoneData) {
					BL_ComputeVertexBoneData(me->dvert[vertid], deformGroups, boneIndices, boneWeights);
				}
				offset = array->AddVertex(pos, nor, tan, uvs, rgba, vertid, flat, boneIndices, boneWeights);
				if (array->GetFormat().hasTessData) {
					BL_SetTessDir(array, offset, mvert);
				}
#ifdef WITH_BULLET
				if (recorder) {
					recorder->Add(matIndex, j, flat);
				}
#endif
				sharedMap.Add(vertid, array, offset);
			}

			// Add tracked vertices by the mpoly.
			vertices[vertid] = offset;
		}

		if (mat.visible) {
			if (mat.wire) {
				// Convert to edges if material is rendering wire.
				for (unsigned int j = lpstart; j < (lpstart + totlp); ++j) {
					const MLoop& mloop = mloops[j];
					const MEdge& edge = medges[mloop.e];
					array->AddPrimitiveIndex(vertices[edge.v1]);
					array->AddPrimitiveIndex(vertices[edge.v2]);
				}
			}
			else {
				for (unsigned int j = ltstart; j < (ltstart + lttot); ++j) {
					const MLoopTri& mlooptri = mlooptris[j];
					for (unsigned short k = 0; k < 3; ++k) {
						array->AddPrimitiveIndex(vertices[mloops[mlooptri.tri[k]].v]);
					}
				}
			}
		}

		for (unsigned int j = ltstart; j < (ltstart + lttot); ++j) {
			const MLoopTri& mlooptri = mlooptris[j];
			for (unsigned short k = 0; k < 3; ++k) {
				// Add triangle index into display array.
				array->AddTriangleIndex(vertices[mloops[mlooptri.tri[k]].v]);
			}
		}
	}

	if (optimizeDrawOrder) {
		BL_OptimizeDrawOrder(mats);
	}

#ifdef WITH_BULLET
	std::vector<char> cookedData;
	if (recorder && recorder->Save(cookedData, withTangents)) {
		CcdCookedData::AddMesh(cookKey, cookedData);
	}
#endif
}

/// Material of a mesh slot, as BL_ConvertMesh picks it.
static Material *BL_MeshSlotMaterial(Mesh *me, Object *ob, unsigned short slot)
{
	Material *ma = ob ? give_current_material(ob, slot + 1) : (me->mat ? me->mat[slot] : nullptr);
	return ma ? ma : &defmaterial;
}

/// Runs func(i) for i in [0, count) on up to hardware_concurrency threads.
template <class Func>
static void BL_ParallelFor(unsigned int count, const Func& func)
{
	const unsigned int numThreads = (std::min)(count, (std::max)(1u, std::thread::hardware_concurrency()));
	std::atomic<unsigned int> next(0);
	auto worker = [&]() {
		for (unsigned int i = next++; i < count; i = next++) {
			func(i);
		}
	};
	std::vector<std::thread> threads;
	for (unsigned int t = 1; t < numThreads; ++t) {
		threads.emplace_back(worker);
	}
	worker();
	for (std::thread& thread : threads) {
		thread.join();
	}
}

/** Computes on worker threads, for the meshes of the given objects, what BL_ConvertDerivedMeshToArray would compute
 * one mesh after the other: the derived mesh, the loop data hash, the loop normals and the tangents. Only Blender
 * data of distinct meshes is read and each derived mesh is written by one thread; materials, display arrays and the
 * loop data cache stay on the calling thread. Meshes that will reuse the normals of an identical mesh or come from
 * the .cooked file are only hashed, like in the sequential path. */
static void BL_PrepareMeshes(const std::vector<Object *>& objects, BL_PreparedMeshes& prepared)
{
	for (Object *ob : objects) {
		Mesh *me = static_cast<Mesh *>(ob->data);
		if (!me || BL_MeshHasBitmapText(me) || prepared.index.count(me)) {
			continue;
		}
		BL_PreparedMesh entry;
		entry.me = me;
		entry.ob = ob;
		const unsigned short totmat = max_ii(me->totcol, 1);
		for (unsigned short i = 0; i < totmat; ++i) {
			entry.materials.push_back(BL_MeshSlotMaterial(me, ob, i));
		}
		entry.boneData = (me->dvert && ob->defbase.first && BL_ModifierDeformer::HasArmatureDeformer(ob));
		prepared.index[me] = prepared.meshes.size();
		prepared.meshes.push_back(entry);
	}
	if (prepared.meshes.empty()) {
		return;
	}

	const bool useCache = (loopDataCache != nullptr);
#ifdef WITH_BULLET
	const bool cookLookup = useCache;
#endif

	BLI_threaded_malloc_begin();

	// Derived mesh, tangent layer and hashes.
	BL_ParallelFor(prepared.meshes.size(), [&](unsigned int i) {
		BL_PreparedMesh& entry = prepared.meshes[i];
		DerivedMesh *dm = CDDM_from_mesh(entry.me);
		entry.dm = dm;

		const short activeUv = CustomData_get_active_layer(&dm->loopData, CD_MLOOPUV);
		const short activeColor = CustomData_get_active_layer(&dm->loopData, CD_MLOOPCOL);
		const unsigned short uvCount = CustomData_number_of_layers(&dm->loopData, CD_MLOOPUV);
		const unsigned short colorCount = CustomData_number_of_layers(&dm->loopData, CD_MLOOPCOL);

		entry.withTangents = (uvCount > 0);
		int tangentUv = max_ii(0, activeUv);
		if (entry.withTangents) {
			for (Material *ma : entry.materials) {
				const char *name = (ma && ma->use_nodes) ? BL_NodeTreeTangentUv(ma->nodetree, 0) : nullptr;
				const int index = name ? CustomData_get_named_layer(&dm->loopData, CD_MLOOPUV, name) : -1;
				if (index != -1) {
					tangentUv = index;
					break;
				}
			}
			BLI_strncpy(entry.tangentUvName, CustomData_get_layer_name(&dm->loopData, CD_MLOOPUV, tangentUv),
			            sizeof(entry.tangentUvName));
		}

		if (useCache && !CustomData_has_layer(&dm->loopData, CD_TANGENT)) {
			entry.loopHash = BL_LoopDataHash(dm, entry.me, entry.withTangents ? tangentUv : -1);
		}

#ifdef WITH_BULLET
		// Cooked key as BL_ConvertDerivedMeshToArray will build it, from the Blender materials.
		if (cookLookup && entry.loopHash) {
			RAS_Mesh::LayersInfo layersInfo;
			layersInfo.activeUv = (activeUv == -1) ? 0 : activeUv;
			layersInfo.activeColor = (activeColor == -1) ? 0 : activeColor;
			for (unsigned short l = 0; l < uvCount; ++l) {
				layersInfo.uvLayers.push_back({l, CustomData_get_layer_name(&dm->loopData, CD_MLOOPUV, l)});
			}
			for (unsigned short l = 0; l < colorCount; ++l) {
				layersInfo.colorLayers.push_back({l, CustomData_get_layer_name(&dm->loopData, CD_MLOOPCOL, l)});
			}
			const int format = max_ii(1, uvCount) | (max_ii(1, colorCount) << 8);
			std::vector<BL_CookedSlotFlags> slots(entry.materials.size());
			for (unsigned int m = 0; m < slots.size(); ++m) {
				const Material *ma = entry.materials[m];
				// GPU Skinning materials have bone attributes (see BL_ConvertMesh()).
				const int boneFormat = (entry.boneData && (ma->shade_flag & MA_SKINNING)) ? (1 << 16) : 0;
				const BL_CookedSlotFlags slot = {{1, (ma->game.flag & GEMAT_INVISIBLE) == 0, (ma->game.flag & GEMAT_BACKCULL) == 0 || (ma->game.flag & GEMAT_UNDERWATER) != 0,
				                                  (ma->game.flag & GEMAT_NOPHYSICS) == 0, ma->material_type == MA_TYPE_WIRE,
				                                  BL_MaterialUsesWireframe(ma), format | boneFormat, BL_DrawOrderMatters(ma)}};
				slots[m] = slot;
			}
			entry.cookKey = BL_CookedMeshKeyFlags(entry.loopHash, dm, slots, layersInfo, entry.withTangents);
		}
#endif
	});

	/* Which meshes compute their normals here: not those found in the .cooked file (a wrong guess of the key only
	 * moves the work back to the sequential path) and only the first of identical meshes, the others copy its
	 * normals from the loop data cache. */
	std::unordered_set<uint64_t> hashes;
	std::vector<unsigned int> work;
	for (unsigned int i = 0; i < prepared.meshes.size(); ++i) {
		BL_PreparedMesh& entry = prepared.meshes[i];
#ifdef WITH_BULLET
		if (entry.cookKey && CcdCookedData::FindMesh(entry.cookKey)) {
			continue;
		}
#endif
		if (entry.loopHash && !hashes.insert(entry.loopHash).second) {
			continue;
		}
		entry.compute = true;
		work.push_back(i);
	}

	BL_ParallelFor(work.size(), [&](unsigned int w) {
		BL_PreparedMesh& entry = prepared.meshes[work[w]];
		DerivedMesh *dm = entry.dm;
		if (CustomData_get_layer_index(&dm->loopData, CD_NORMAL) == -1) {
			dm->calcLoopNormals(dm, (entry.me->flag & ME_AUTOSMOOTH), entry.me->smoothresh);
		}
		if (entry.withTangents && CustomData_get_named_layer_index(&dm->loopData, CD_TANGENT, entry.tangentUvName) == -1) {
			char tangentNames[1][MAX_NAME];
			BLI_strncpy(tangentNames[0], entry.tangentUvName, MAX_NAME);
			DM_calc_loop_tangents(dm, false, (const char(*)[MAX_NAME])tangentNames, 1);
		}
	});

	BLI_threaded_malloc_end();
}

RAS_Deformer *BL_ConvertDeformer(KX_GameObject *object, KX_Mesh *meshobj)
{
	Mesh *mesh = meshobj->GetMesh();

	if (!mesh) {
		return nullptr;
	}

	KX_Scene *scene = object->GetScene();
	Scene *blenderScene = scene->GetBlenderScene();
	// We must create a new deformer but which one?
	KX_GameObject *parentobj = object->GetParent();
	/* Object that owns the mesh. If this is not the current blender object, look at one of the object registered
	 * along the blender mesh. */
	Object *meshblendobj;
	Object *blenderobj = object->GetBlenderObject();
	if (blenderobj->data != mesh) {
		meshblendobj = static_cast<Object *>(scene->GetLogicManager()->FindBlendObjByGameMeshName(meshobj->GetName()));
	}
	else {
		meshblendobj = blenderobj;
	}

	const bool isParentArmature = parentobj && parentobj->GetGameObjectType() == SCA_IObject::OBJ_ARMATURE;
	const bool bHasModifier = BL_ModifierDeformer::HasCompatibleDeformer(blenderobj);
	const bool bHasShapeKey = mesh->key && mesh->key->type == KEY_RELATIVE;
	const bool bHasDvert = mesh->dvert && blenderobj->defbase.first;
	const bool bHasArmature = BL_ModifierDeformer::HasArmatureDeformer(blenderobj) &&
	                          isParentArmature && meshblendobj && bHasDvert;
#ifdef WITH_BULLET
	const bool bHasSoftBody = (!parentobj && (blenderobj->gameflag & OB_SOFT_BODY));
#endif

	if (!meshblendobj) {
		if (bHasModifier || bHasShapeKey || bHasDvert || bHasArmature) {
			CM_FunctionWarning("new mesh is not used in an object from the current scene, you will get incorrect behavior.");
			return nullptr;
		}
	}

	RAS_Deformer *deformer = nullptr;
#ifdef WITH_BULLET
	/* The soft body moves every vertex from the physics nodes: it must win over the other deformers,
	 * otherwise the mesh stays still while the physics simulates. */
	if (bHasSoftBody) {
		if (bHasModifier || bHasShapeKey || bHasArmature) {
			CM_Warning("object \"" << (blenderobj->id.name + 2) << "\": soft body ignores modifiers, shape keys and armature in game");
		}
		deformer = new KX_SoftBodyDeformer(meshobj, object);
	}
	else
#endif
	if (bHasModifier) {
		for (ModifierData *md = (ModifierData *)blenderobj->modifiers.first; md; md = md->next) {
			if (md->type == eModifierType_Decimate && (md->mode & eModifierMode_Realtime)) {
				CM_Warning("object \"" << (blenderobj->id.name + 2) << "\": Decimate modifier is recalculated when the game starts"
				           " (every frame on animated meshes), apply it to avoid the cost");
				break;
			}
		}
		if (isParentArmature) {
			BL_ModifierDeformer *modifierDeformer = new BL_ModifierDeformer(object, blenderScene, meshblendobj, blenderobj,
			                                                                meshobj, static_cast<BL_ArmatureObject *>(parentobj));
			modifierDeformer->LoadShapeDrivers(parentobj);
			deformer = modifierDeformer;
		}
		else {
			deformer = new BL_ModifierDeformer(object, blenderScene, meshblendobj, blenderobj, meshobj, nullptr);
		}
	}
	else if (bHasShapeKey) {
		if (isParentArmature) {
			BL_ShapeDeformer *shapeDeformer = new BL_ShapeDeformer(object, meshblendobj, blenderobj, meshobj,
			                                                       static_cast<BL_ArmatureObject *>(parentobj));
			shapeDeformer->LoadShapeDrivers(parentobj);
			deformer = shapeDeformer;
		}
		else {
			deformer = new BL_ShapeDeformer(object, meshblendobj, blenderobj, meshobj, nullptr);
		}
	}
	else if (bHasArmature) {
		deformer = new BL_SkinDeformer(object, meshblendobj, blenderobj, meshobj,
		                                 static_cast<BL_ArmatureObject *>(parentobj));
	}
	else if (bHasDvert) {
		deformer = new BL_MeshDeformer(object, meshblendobj, meshobj);
	}

	if (deformer) {
		deformer->InitializeDisplayArrays();
	}

	return deformer;
}

BL_ActionData *BL_ConvertAction(bAction *action, KX_Scene *scene, BL_SceneConverter& converter)
{
	BL_ActionData *data = new BL_ActionData(action);
	converter.RegisterActionData(data);

	/* Actuators look actions up by name, and 2.4x files often have a local and a linked
	 * "CDA:ObIpo". Linked actions are also registered with their library key, which the
	 * action actuator uses; the plain name keeps pointing at the local action. */
	SCA_LogicManager *logicmgr = scene->GetLogicManager();
	const std::string name = action->id.name + 2;
	if (action->id.lib) {
		logicmgr->RegisterActionName(BL_ActionData::LookupKey(action), data);
	}
	BL_ActionData *previous = static_cast<BL_ActionData *>(logicmgr->GetActionByName(name));
	if (!(previous && action->id.lib && !previous->GetAction()->id.lib)) {
		logicmgr->RegisterActionName(name, data);
	}

	return data;
}

void BL_ConvertActions(KX_Scene *scene, Main *maggie, BL_SceneConverter& converter)
{
	// Convert all actions and register.
	for (bAction *act = (bAction *)maggie->action.first; act; act = (bAction *)act->id.next) {
		BL_ConvertAction(act, scene, converter);
	}
}

/* Automatic occluders (SCE_AUTO_OCCLUSION): large, simple, opaque static meshes hide what is behind them.
 * Only the runtime occluder flag is set: the object keeps its physics (the Occluder physics type of the
 * UI removes the collision). Every triangle is rasterized on the CPU each frame, hence the triangle cap. */
static const unsigned int AUTO_OCCLUDER_MAX_TRIANGLES = 2048;
static const float AUTO_OCCLUDER_MIN_SIDE = 1.5f; // m, second largest side of the world box
static const float AUTO_OCCLUDER_MIN_AREA = 6.0f; // m2, largest face of the world box

static bool BL_IsAutoOccluder(KX_GameObject *gameobj)
{
	Object *ob = gameobj->GetBlenderObject();
	if (!ob || ob->type != OB_MESH || !gameobj->GetVisible() || gameobj->GetOccluder() ||
	    gameobj->GetDeformer() || gameobj->GetMeshList().empty())
	{
		return false;
	}
	if (ob->gameflag & (OB_DYNAMIC | OB_RIGID_BODY | OB_SOFT_BODY | OB_CHARACTER | OB_SENSOR | OB_NAVMESH)) {
		return false;
	}

	unsigned int triangles = 0;
	for (KX_Mesh *mesh : gameobj->GetMeshList()) {
		for (RAS_MeshMaterial *meshmat : mesh->GetMeshMaterialList()) {
			RAS_IMaterial *mat = meshmat->GetBucket()->GetMaterial();
			// See-through or non-surface materials must not hide anything.
			if (mat->IsAlpha() || mat->IsAlphaDepth() || mat->IsZSort() || mat->IsWire() || mat->IsText() ||
			    mat->IsHaloPoints() || !mat->IsVisible())
			{
				return false;
			}
			triangles += meshmat->GetDisplayArray()->GetTriangleIndexCount() / 3;
		}
	}
	if (triangles == 0 || triangles > AUTO_OCCLUDER_MAX_TRIANGLES) {
		return false;
	}

	// World-space box of the mesh bounds.
	BoundBox *bb = BKE_object_boundbox_get(ob);
	if (!bb) {
		return false;
	}
	float lo[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
	float hi[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
	for (int i = 0; i < 8; i++) {
		float co[3];
		mul_v3_m4v3(co, ob->obmat, bb->vec[i]);
		minmax_v3v3_v3(lo, hi, co);
	}
	float side[3] = {hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]};
	std::sort(side, side + 3);
	return side[1] >= AUTO_OCCLUDER_MIN_SIDE && side[2] * side[1] >= AUTO_OCCLUDER_MIN_AREA;
}

static void BL_CreateGraphicObjectNew(KX_GameObject *gameobj, KX_Scene *kxscene, bool isActive, e_PhysicsEngine physics_engine)
{
	switch (physics_engine) {
#ifdef WITH_BULLET
		case UseBullet:
		{
			CcdPhysicsEnvironment *env = (CcdPhysicsEnvironment *)kxscene->GetPhysicsEnvironment();
			BLI_assert(env);
			PHY_IMotionState *motionstate = new KX_MotionState(gameobj->GetNode());
			CcdGraphicController *ctrl = new CcdGraphicController(env, motionstate);
			gameobj->SetGraphicController(ctrl);
			ctrl->SetNewClientInfo(&gameobj->GetClientInfo());
			if (isActive) {
                // add first, this will create the proxy handle, only if the object is visible or occluder
                if (gameobj->GetVisible() || gameobj->GetOccluder()) {
					env->AddCcdGraphicController(ctrl);
				}
			}
			break;
		}
#endif
		default:
		{
			break;
		}
	}
}

static void BL_CreatePhysicsObjectNew(KX_GameObject *gameobj, Object *blenderobject, KX_Mesh *meshobj,
                                      KX_Scene *kxscene, int activeLayerBitInfo, BL_SceneConverter& converter, bool processCompoundChildren)

{
	// Object has physics representation?
	if (!(blenderobject->gameflag & OB_COLLISION)) {
		return;
	}

	Object *parent = blenderobject->parent;

	bool isCompoundChild = false;
	bool hasCompoundChildren = false;

	// Pretend for compound parent or child if the object has compound option and use a physics type with solid shape.
	if ((blenderobject->gameflag & (OB_CHILD)) && (blenderobject->gameflag & (OB_DYNAMIC | OB_COLLISION | OB_RIGID_BODY)) &&
	    !(blenderobject->gameflag & OB_SOFT_BODY)) {
		hasCompoundChildren = true;
		while (parent) {
			if ((parent->gameflag & OB_CHILD) && (parent->gameflag & (OB_COLLISION | OB_DYNAMIC | OB_RIGID_BODY)) &&
			    !(parent->gameflag & OB_SOFT_BODY)) {
				// Found a parent in the tree with compound shape.
				isCompoundChild = true;
				/* The object is not a parent compound shape if it has a parent
				 * object with compound shape. */
				hasCompoundChildren = false;
				break;
			}
			parent = parent->parent;
		}
	}

	if (processCompoundChildren != isCompoundChild) {
		return;
	}

	PHY_IMotionState *motionstate = new KX_MotionState(gameobj->GetNode());

	PHY_IPhysicsEnvironment *phyenv = kxscene->GetPhysicsEnvironment();
	phyenv->ConvertObject(converter, gameobj, meshobj, kxscene, motionstate, activeLayerBitInfo,
	                      isCompoundChild, hasCompoundChildren);

	/* CCD por objeto (propriedades ae_ccd_motion_threshold / ae_ccd_swept_radius, sem DNA). */
	if (blenderobject->id.properties) {
		IDProperty *thr = IDP_GetPropertyFromGroup(blenderobject->id.properties, "ae_ccd_motion_threshold");
		IDProperty *rad = IDP_GetPropertyFromGroup(blenderobject->id.properties, "ae_ccd_swept_radius");
		float thrv = 0.0f, radv = 0.0f;
		if (thr) {
			thrv = (thr->type == IDP_FLOAT) ? IDP_Float(thr) : (thr->type == IDP_DOUBLE) ? (float)IDP_Double(thr) : 0.0f;
		}
		if (rad) {
			radv = (rad->type == IDP_FLOAT) ? IDP_Float(rad) : (rad->type == IDP_DOUBLE) ? (float)IDP_Double(rad) : 0.0f;
		}
		if (thrv > 0.0f) {
			gameobj->setCcdMotionThreshold(thrv);
			/* Raio ausente/invalido: usa o proprio limiar, que o Bullet aceita como esfera varrida. */
			gameobj->setCcdSweptSphereRadius(radv > 0.0f ? radv : thrv);
		}
	}

	bool isActor = (blenderobject->gameflag & OB_ACTOR) != 0;
	bool isSensor = (blenderobject->gameflag & OB_SENSOR) != 0;
	gameobj->GetClientInfo().m_type =
		(isSensor) ? ((isActor) ? KX_ClientObjectInfo::OBACTORSENSOR : KX_ClientObjectInfo::OBSENSOR) :
		(isActor) ? KX_ClientObjectInfo::ACTOR : KX_ClientObjectInfo::STATIC;
}

static KX_LodManager *BL_LodManagerFromBlenderObject(Object *ob, KX_Scene *scene, BL_SceneConverter& converter)
{
	if (BLI_listbase_count(&ob->lodlevels) <= 1) {
		return nullptr;
	}

	KX_LodManager *lodManager = new KX_LodManager(ob, scene, converter);
	// The lod manager is useless ?
	if (lodManager->GetLevelCount() <= 1) {
		lodManager->Release();
		return nullptr;
	}

	return lodManager;
}

static KX_AnimationEventManager *BL_AnimationEventManagerFromBlenderObject(Object *ob)
{
	if (BLI_listbase_count(&ob->animevents) < 1) {
		return nullptr;
	}

	KX_AnimationEventManager *animationEventManager = new KX_AnimationEventManager(ob);

	return animationEventManager;
}

/** Convert the object activity culling settings from blender to a KX_GameObject::ActivityCullingInfo.
 * \param ob The object to convert the activity culling settings from.
 */
static KX_GameObject::ActivityCullingInfo activityCullingInfoFromBlenderObject(Object *ob)
{
	KX_GameObject::ActivityCullingInfo cullingInfo;
	const ObjectActivityCulling& blenderInfo = ob->activityCulling;
	// Convert the flags.
	if (blenderInfo.flags & OB_ACTIVITY_PHYSICS) {
		// Enable physics culling.
		cullingInfo.m_flags = (KX_GameObject::ActivityCullingInfo::Flag)(
			cullingInfo.m_flags | KX_GameObject::ActivityCullingInfo::ACTIVITY_PHYSICS);
	}
	if (blenderInfo.flags & OB_ACTIVITY_PHYSICS_SLEEPVELOCITY) {
		// Enable physics only stop culling.
		cullingInfo.m_flags = (KX_GameObject::ActivityCullingInfo::Flag)(
			cullingInfo.m_flags | KX_GameObject::ActivityCullingInfo::ACTIVITY_PHYSICS_SLEEPVELOCITY);
	}
	if (blenderInfo.flags & OB_ACTIVITY_LOGIC) {
		// Enable logic culling.
		cullingInfo.m_flags = (KX_GameObject::ActivityCullingInfo::Flag)(
			cullingInfo.m_flags | KX_GameObject::ActivityCullingInfo::ACTIVITY_LOGIC);
	}
	if (blenderInfo.flags & OB_ACTIVITY_LOGIC_COMPONENTS) {
		// Enable logic components culling.
		cullingInfo.m_flags = (KX_GameObject::ActivityCullingInfo::Flag)(
			cullingInfo.m_flags | KX_GameObject::ActivityCullingInfo::ACTIVITY_LOGIC_COMPONENTS);
	}

	// Set culling radius.
	cullingInfo.m_physicsRadius = blenderInfo.physicsRadius * blenderInfo.physicsRadius;
	cullingInfo.m_logicRadius = blenderInfo.logicRadius * blenderInfo.logicRadius;

	return cullingInfo;
}

static KX_LightObject *BL_GameLightFromBlenderLamp(Lamp *la, unsigned int layerflag, KX_Scene *kxscene, RAS_Rasterizer *rasterizer)
{
	RAS_ILightObject *lightobj = rasterizer->CreateLight();

	lightobj->m_att1 = la->att1;
	// Same as the GLSL lamp (gpu_lamp_from_blender): LA_QUAD is a legacy flag the 2.79 UI no longer shows.
	lightobj->m_att2 = la->att2;
	lightobj->m_coeff_const = la->coeff_const;
	lightobj->m_coeff_lin = la->coeff_lin;
	lightobj->m_coeff_quad = la->coeff_quad;
	lightobj->m_color = mt::vec3(la->r, la->g, la->b);
	lightobj->m_distance = la->dist;
	lightobj->m_energy = la->energy;
	lightobj->m_shadowclipstart = la->clipsta;
	lightobj->m_shadowclipend = la->clipend;
	lightobj->m_shadowbias = la->bias;
	lightobj->m_shadowbleedbias = la->bleedbias;
	lightobj->m_shadowmaptype = la->shadowmap_type;
	lightobj->m_shadowfrustumsize = la->shadow_frustum_size;
	lightobj->m_shadowcascadecount = (la->shadow_cascade_count == 0) ? 0 :
	                                 ((la->csm_flag & LA_CSM_TWO_CASCADES) ? 2 : 3);
	lightobj->m_cascadeproportionnear = la->shadow_cascade_proportion_near;
	lightobj->m_cascadeproportionmiddle = la->shadow_cascade_proportion_middle;
	lightobj->m_cascadeReferenceLight = (la->csm_flag & LA_CSM_REFERENCE_LIGHT) != 0;
	lightobj->m_shadowcolor = mt::vec3(la->shdwr, la->shdwg, la->shdwb);
	lightobj->m_layer = layerflag;
	lightobj->m_spotblend = la->spotblend;
	lightobj->m_spotsize = la->spotsize;
	lightobj->m_staticShadow = la->mode & LA_STATIC_SHADOW;
	lightobj->m_autoShadow = (la->mode & LA_AUTO_SHADOW) != 0;
	lightobj->m_useCullDistance = (la->mode & LA_CULL_DISTANCE) != 0;
	lightobj->m_cullDistance = la->cull_distance;
	lightobj->m_glowScale = la->glow_scale;
	// Set to true to make at least one shadow render in static mode.
	lightobj->m_requestShadowUpdate = true;

	lightobj->m_nodiffuse = (la->mode & LA_NO_DIFF) != 0;
	lightobj->m_nospecular = (la->mode & LA_NO_SPEC) != 0;

	switch (la->type) {
		case LA_SUN:
		{
			lightobj->m_type = RAS_ILightObject::LIGHT_SUN;
			break;
		}
		case LA_SPOT:
		{
			lightobj->m_type = RAS_ILightObject::LIGHT_SPOT;
			break;
		}
		case LA_HEMI:
		{
			lightobj->m_type = RAS_ILightObject::LIGHT_HEMI;
			break;
		}
		default:
		{
			lightobj->m_type = RAS_ILightObject::LIGHT_NORMAL;
		}
	}

	KX_LightObject *gamelight = new KX_LightObject(kxscene, KX_Scene::m_callbacks, rasterizer, lightobj);

	gamelight->SetShowShadowFrustum(
	        (((la->mode & LA_SHOW_SHADOW_BOX) != 0) && ((la->mode & ((la->type == LA_AREA) ? LA_AREA_SHADOW : LA_SHAD_RAY)) != 0)) ||
	        (la->shadow_cascade_count != 0 && (la->csm_flag & LA_CSM_DEBUG) != 0));

	return gamelight;
}

static KX_Camera *BL_GameCameraFromBlenderCamera(Object *ob, KX_Scene *kxscene, float camZoom)
{
	Camera *ca = static_cast<Camera *>(ob->data);
	RAS_CameraData camdata(ca->lens, ca->ortho_scale, ca->sensor_x, ca->sensor_y, ca->sensor_fit, ca->shiftx, ca->shifty, ca->clipsta, ca->clipend, ca->type == CAM_PERSP, ca->YF_dofdist, camZoom);
	KX_Camera *gamecamera;

	gamecamera = new KX_Camera(kxscene, KX_Scene::m_callbacks, camdata);
	gamecamera->SetName(ca->id.name + 2);

	/* Ratios are always kept, so enabling useViewport from Python uses the editor's values.
	 * The pixel viewport is resolved each frame against the render area (KX_Camera::UpdateViewport). */
	const GameCameraViewportSettings& settings = ca->gameviewport;
	gamecamera->SetViewportRatios(settings.leftratio, settings.bottomratio, settings.rightratio, settings.topratio);

	if (ca->gameflag & GAME_CAM_VIEWPORT) {
		if (settings.leftratio >= settings.rightratio || settings.bottomratio >= settings.topratio) {
			CM_Warning("\"" << gamecamera->GetName() << "\" uses invalid custom viewport ratios, disabling custom viewport.");
		}
		else {
			gamecamera->EnableViewport(true);
		}
	}

	gamecamera->SetShowCameraFrustum(ca->gameflag & GAME_CAM_SHOW_FRUSTUM);
	gamecamera->SetLodDistanceFactor(ca->lodfactor);
	gamecamera->SetCSMCacheMaxStaleFrames(ca->csmCacheMaxStaleFrames);

	gamecamera->SetActivityCulling(ca->gameflag & GAME_CAM_OBJECT_ACTIVITY_CULLING);

	// Focus sensor, tracking, Camera FX and shake (the DOF Object is linked after conversion).
	{
		const CameraGameFX& src = ca->gamefx;
		KX_Camera::GameFX& fx = gamecamera->GetGameFX();
		fx.focusMode = src.focus_mode;
		fx.trackMode = src.track_mode;
		fx.flag = src.flag;
		fx.dofQuality = src.dof_quality;
		fx.focusProp = src.focus_prop;
		fx.focusDistance = ca->gpu_dof.focus_distance;
		fx.fstop = ca->gpu_dof.fstop;
		fx.numBlades = ca->gpu_dof.num_blades;
		fx.focusSmooth = src.focus_smooth;
		fx.focusRange = src.focus_range;
		fx.focusScreen[0] = src.focus_screen[0];
		fx.focusScreen[1] = src.focus_screen[1];
		fx.trackSpeed = src.track_speed;
		fx.trackLimit = src.track_limit;
		fx.trackDeadzone = src.track_deadzone;
		fx.trackScreenOffset[0] = src.track_screen_offset[0];
		fx.trackScreenOffset[1] = src.track_screen_offset[1];
		fx.droneAmplitude = src.drone_amplitude;
		fx.droneFrequency = src.drone_frequency;
		fx.trackBank = src.track_bank;
		fx.dofBlur = src.dof_blur;
		fx.speedBlurStrength = src.speedblur_strength;
		fx.speedBlurMaxSpeed = src.speedblur_max_speed;
		fx.dirBlurStrength = src.dirblur_strength;
		fx.dirBlurMax = src.dirblur_max;
		fx.catEyeStrength = src.cateye_strength;
		fx.chromaStrength = src.chroma_strength;
		fx.vignetteStrength = src.vignette_strength;
		fx.vignetteRadius = src.vignette_radius;
		fx.fisheyeStrength = src.fisheye_strength;
		fx.shakeAmplitude = src.shake_amplitude;
		fx.shakeFrequency = src.shake_frequency;
		fx.shakeDecay = src.shake_decay;
	}

	if (ca->gameflag & GAME_CAM_OVERRIDE_CULLING) {
		if (kxscene->GetOverrideCullingCamera()) {
			CM_Warning("\"" << gamecamera->GetName() << "\" sets for culling override whereas \""
			                << kxscene->GetOverrideCullingCamera()->GetName() << "\" is already used for culling override.");
		}
		else {
			kxscene->SetOverrideCullingCamera(gamecamera);
		}
	}

	return gamecamera;
}

static KX_Speaker *BL_SpeakerFromBlenderSpeaker(Object *ob, KX_Scene *kxscene, int ob_lay, unsigned int activelayer)
{
  Speaker *speaker = static_cast<Speaker *>(ob->data);

  if (speaker->sound) {
#ifdef WITH_AUDASPACE
    AUD_Sound *snd_sound = speaker->sound->playback_handle;
#endif  // WITH_AUDASPACE
    bool is3d = (speaker->flag & SPK_USE_3DSOUND);

#ifdef WITH_AUDASPACE
	// if sound shall be 3D but isn't mono, we have to make it mono!
    if (is3d) {
      snd_sound = AUD_Sound_rechannel(snd_sound, AUD_CHANNELS_MONO);
    }
#endif  // WITH_AUDASPACE

    const bool cacheSound = (speaker->flag & SPK_SOUND_CACHE);
#ifdef WITH_AUDASPACE
    /* Decoding into RAM costs ~5 ms per sound; every LibLoaded copy of a vehicle carries the same
     * packed sounds, so speakers with equal content share one decoded buffer. */
    bool sharedCache = false;
    if (cacheSound && snd_sound) {
      bSound *bsound = speaker->sound;
      std::string key;
      if (bsound->packedfile && bsound->packedfile->data && bsound->packedfile->size > 0) {
        const PackedFile *pf = bsound->packedfile;
        /* Packed bytes only: a file on disk may change while the game runs. Two seeds make the
         * content hash 64 bits wide, with the size. */
        const unsigned char *bytes = (const unsigned char *)pf->data;
        key = std::to_string(pf->size) + ":" + std::to_string(BLI_hash_mm2(bytes, (size_t)pf->size, 0)) + ":" +
              std::to_string(BLI_hash_mm2(bytes, (size_t)pf->size, 0x9e3779b9u));
      }
      if (!key.empty()) {
        /* Channel layout: the speaker's 3D rechannel and the sound's own Mono option. */
        key += is3d ? "|3d" : "|2d";
        key += (bsound->flags & SOUND_FLAGS_MONO) ? "|mono" : "|orig";
        AUD_Sound *shared = KX_Speaker::SharedCachedSound(key, snd_sound);
        if (snd_sound != speaker->sound->playback_handle) {
          AUD_Sound_free(snd_sound);
        }
        snd_sound = shared;
        sharedCache = true;
      }
    }
#endif  // WITH_AUDASPACE

    KX_SpeakerSoundSettings settings;
    settings.start_at = speaker->start_at;
    settings.destroy_after = (speaker->flag & SPK_DESTROY_AFTER);
    settings.cache_sound = cacheSound;
#ifdef WITH_AUDASPACE
    if (sharedCache) {
      settings.cache_sound = false;  // already the shared decoded buffer
    }
#endif  // WITH_AUDASPACE

    settings.cone_inner_angle = speaker->cone_angle_inner;
    settings.cone_outer_angle = speaker->cone_angle_outer;
    settings.cone_outer_gain = speaker->cone_volume_outer;
    settings.max_distance = speaker->distance_max;
    settings.max_gain = speaker->volume_max;
    settings.min_gain = speaker->volume_min;
    settings.reference_distance = speaker->distance_reference;
    settings.rolloff_factor = speaker->attenuation;

	/* Sound Effect Parameters */
	settings.active_effect_type = 0;  // null
	settings.active_filter_type = 0;  // null

	/* Sound Reverb Parameters, Default values ​​based on OpenAL default values */
	settings.reverb_density = 1.0f;
	settings.reverb_diffusion = 1.0f;
	settings.reverb_gain = 0.32f;
	settings.reverb_gain_hf = 0.89f;
	settings.reverb_decay_time = 1.49f;
	settings.reverb_decay_hf_ratio = 0.83f;
	settings.reverb_reflections_gain = 0.05f;
	settings.reverb_reflections_delay = 0.007f;
	settings.reverb_late_reverb_delay = 0.011f;
	settings.reverb_late_reverb_gain = 1.26f;
	settings.reverb_air_absorption_gain_hf = 0.994f;
	settings.reverb_room_rolloff_factor = 0.0f;
	settings.reverb_decay_limit_hf = 1;

	settings.filter_gain = 1.0f;
	settings.filter_gainlf = 1.0f;
	settings.filter_gainhf = 1.0f;

    KX_Speaker::KX_SPEAKER_TYPE soundSpeakerType = KX_Speaker::KX_SPEAKER_NODEF;

    switch (speaker->type) {
      case SPEAKER_PLAY_END_SOUND: {
        soundSpeakerType = KX_Speaker::KX_SPEAKER_PLAYEND;
        break;
      }
      case SPEAKER_LOOP_END_SOUND: {
        soundSpeakerType = KX_Speaker::KX_SPEAKER_LOOPEND;
        break;
      }
      case SPEAKER_LOOP_BIDIRECTIONAL_SOUND: {
        soundSpeakerType = KX_Speaker::KX_SPEAKER_LOOPBIDIRECTIONAL;
        break;
      }
      default:
        /* This is an error!!! */
        soundSpeakerType = KX_Speaker::KX_SPEAKER_NODEF;
    }

    KX_Speaker *KX_speaker = new KX_Speaker(kxscene,
                                            KX_Scene::m_callbacks,
#ifdef WITH_AUDASPACE
                                            snd_sound,
#endif  // WITH_AUDASPACE
                                            speaker->volume,
                                            speaker->pitch,
                                            (speaker->flag & SPK_START_INIT),
                                            is3d,
                                            settings,
                                            soundSpeakerType);

#ifdef WITH_AUDASPACE
	// if we made it mono, we have to free it
    if (snd_sound != speaker->sound->playback_handle) {
		AUD_Sound_free(snd_sound);
	}
#endif  // WITH_AUDASPACE
	return KX_speaker;
  }
  return nullptr;
}

static KX_GameObject *BL_GameObjectFromBlenderObject(Object *ob, KX_Scene *kxscene, RAS_Rasterizer *rendertools,
                                                     RAS_ICanvas *canvas, BL_SceneConverter &converter, float camZoom)
{
	KX_GameObject *gameobj = nullptr;
	Scene *blenderscene = kxscene->GetBlenderScene();

	switch (ob->type) {
		case OB_LAMP:
		{
			KX_LightObject *gamelight = BL_GameLightFromBlenderLamp(static_cast<Lamp *>(ob->data), ob->lay, kxscene, rendertools);
			gameobj = gamelight;
			gamelight->AddRef();
			kxscene->GetLightList()->Add(gamelight);

			// world sun
			if (ob == blenderscene->world_sun) {
				kxscene->SetWorldSun(gamelight);
				if (ob->id.properties) {
					IDProperty *automaticSun = IDP_GetPropertyTypeFromGroup(
						ob->id.properties, "_range_auto_world_sun", IDP_INT);
					kxscene->SetAutoWorldSun(automaticSun && IDP_Int(automaticSun));
				}
			}

			break;
		}

		case OB_CAMERA:
		{
			KX_Camera *gamecamera = BL_GameCameraFromBlenderCamera(ob, kxscene, camZoom);
			gameobj = gamecamera;

			kxscene->GetCameraList()->Add(CM_AddRef(gamecamera));

			break;
		}

		case OB_SPEAKER: 
		{
			KX_Speaker *gamespeaker = BL_SpeakerFromBlenderSpeaker(ob, kxscene, ob->lay, kxscene->GetBlenderScene()->lay);
			gameobj = gamespeaker;

			if (gamespeaker)
				kxscene->GetSpeakerList()->Add(CM_AddRef(gamespeaker));
			break;
		}

		case OB_MESH:
		{
			Mesh *mesh = static_cast<Mesh *>(ob->data);
			if (ob->gameflag & OB_NAVMESH) {
			}
			KX_Mesh *meshobj = BL_ConvertMesh(mesh, ob, kxscene, converter);
			if (ob->gameflag & OB_NAVMESH) {
			}

			if (ob->gameflag & OB_NAVMESH) {
				gameobj = new KX_NavMeshObject(kxscene, KX_Scene::m_callbacks);
				gameobj->AddMesh(meshobj);
				break;
			}


			KX_GameObject *deformableGameObj = new KX_GameObject(kxscene, KX_Scene::m_callbacks);
			gameobj = deformableGameObj;

			// set transformation
			gameobj->AddMesh(meshobj);

			// gather levels of detail
			KX_LodManager *lodManager = BL_LodManagerFromBlenderObject(ob, kxscene, converter);
			gameobj->SetLodManager(lodManager);
			if (lodManager) {
				lodManager->Release();
			}

			gameobj->SetOccluder((ob->gameflag & OB_OCCLUDER) != 0, false);
			gameobj->SetActivityCullingInfo(activityCullingInfoFromBlenderObject(ob));
			break;
		}

		case OB_MBALL:
		{
			/* Metaballs become a static mesh on Play: the basis metaball is polygonized once (the
			 * others of its family give nothing and stay as empties). The mesh lives outside Main so
			 * it never shows in the editor or gets saved; the KX_Mesh frees it. */
			Main *bmain = G.main;
			/* The runtime reads files without the editor's display cache, which the render
			 * polygonize also uses (texture space); build it first. */
			if (bmain && !ob->curve_cache) {
				BKE_displist_make_mball(bmain, bmain->eval_ctx, blenderscene, ob);
			}
			Mesh *mesh = (bmain && ob->curve_cache) ?
			             BKE_mesh_new_from_object(bmain, blenderscene, ob, false, eModifierMode_Render, true, false) : nullptr;
			if (mesh) {
				BLI_remlink(&bmain->mesh, mesh);
				if (mesh->totpoly == 0) {
					KX_Mesh::FreeGameOnlyMesh(mesh);
					mesh = nullptr;
				}
			}
			if (!mesh) {
				gameobj = new KX_EmptyObject(kxscene, KX_Scene::m_callbacks);
				break;
			}
			KX_Mesh *meshobj = BL_ConvertMesh(mesh, ob, kxscene, converter);
			meshobj->SetOwnedMesh(mesh);
			gameobj = new KX_GameObject(kxscene, KX_Scene::m_callbacks);
			gameobj->AddMesh(meshobj);
			gameobj->SetOccluder((ob->gameflag & OB_OCCLUDER) != 0, false);
			gameobj->SetActivityCullingInfo(activityCullingInfoFromBlenderObject(ob));
			break;
		}

		case OB_ARMATURE:
		{
			gameobj = new BL_ArmatureObject(kxscene, KX_Scene::m_callbacks, ob, kxscene->GetBlenderScene());

			break;
		}

		case OB_EMPTY:
		{
			gameobj = new KX_EmptyObject(kxscene, KX_Scene::m_callbacks);

			break;
		}

		case OB_FONT:
		{
			bool do_color_management = BKE_scene_check_color_management_enabled(blenderscene);
			// Font objects have no bounding box.
			KX_FontObject *fontobj = new KX_FontObject(kxscene, KX_Scene::m_callbacks, rendertools,
			                                           kxscene->GetBoundingBoxManager(), ob, do_color_management);
			gameobj = fontobj;

			kxscene->GetFontList()->Add(CM_AddRef(fontobj));
			break;
		}

#ifdef THREADED_DAG_WORKAROUND
		case OB_CURVE:
		{
			if (ob->curve_cache == nullptr) {
				BKE_displist_make_curveTypes(blenderscene, ob, false);
			}
			/* We can convert curves as empty for experimental purposes in 2.7
			 * and to prepare transition to 2.8.
			 * Note: if we use eevee render in 2.8, to finalize stuff about curves,
			 * see : https://github.com/youle31/EEVEEinUPBGE/commit/ff11e0fdea4dfc121a7eaa7b7d48183eaf5fd9f6
			 * for comments about culling.
			 */
			gameobj = new KX_EmptyObject(kxscene, KX_Scene::m_callbacks);
			break;
		}
#endif
	}
	if (gameobj) {
		gameobj->SetLayer(ob->lay);
		gameobj->SetPassIndex(ob->index);
		BL_ConvertObjectInfo *info = converter.GetObjectInfo(ob);
		gameobj->SetConvertObjectInfo(info);
		gameobj->SetObjectColor(mt::vec4(ob->col));
		// Set the visibility state based on the objects render option in the outliner.
		if (ob->restrictflag & OB_RESTRICT_RENDER) {
			gameobj->SetVisible(false, false);
		}

		// Get animation events
		KX_AnimationEventManager *AnimationEventManager = BL_AnimationEventManagerFromBlenderObject(ob);
		if (AnimationEventManager) {
			gameobj->SetAnimationEventManager(AnimationEventManager);
			// SetAnimationEventManager holds its own reference.
			AnimationEventManager->Release();
		}

		// Fase I.2: per-object GPU particle emitter, opt-in via Object.use_gpu_particles.
		if (ob->gameflag2 & OB_GPU_PARTICLES) {
			gameobj->SetupGPUParticles(ob->gpu_particles);
			kxscene->AddGpuParticleObject(gameobj);
		}

		// Fase Q: second "Mix GPU Particle System" emitter, opt-in via use_gpu_particles_mix,
		// drawn together with the one above (KX_RenderPipeline draws both for the same object).
		if (ob->gameflag2 & OB_GPU_PARTICLES_MIX) {
			gameobj->SetupGPUParticlesMix(ob->gpu_particles_mix);
			if (!(ob->gameflag2 & OB_GPU_PARTICLES)) {
				kxscene->AddGpuParticleObject(gameobj);
			}
		}

		// GPU particle Screen-Space collision: opt-in per object via use_gpu_particle_collider.
		if (ob->gameflag2 & OB_GPU_PARTICLE_COLLIDER) {
			kxscene->AddGpuParticleColliderObject(gameobj);
		}

		// Native reverb area: an Empty flagged use_reverb_area, applied to 3D speakers by
		// KX_Scene::UpdateReverbAreas while the active camera is inside it.
		if (ob->type == OB_EMPTY && (ob->gameflag2 & OB_REVERB_AREA)) {
			kxscene->AddReverbAreaObject(gameobj);
		}

		// Lightning emitter: an Empty flagged use_lightning, strikes inside its area
		// (KX_RainLightning, updated with World > Rain > Lightning).
		if (ob->type == OB_EMPTY && (ob->gameflag2 & OB_LIGHTNING)) {
			kxscene->AddLightningEmitter(gameobj);
		}

		// Sun/CSM static shadow cache: auto-classify by Physics Type. Static/No Collision
		// objects are assumed not to move at runtime and go in the cached static list, unless
		// use_force_dynamic_shadow overrides that (e.g. a scripted moving platform with Static
		// physics). Everything else (Rigid Body, Dynamic, Character, Soft Body, ...) is dynamic.
		const bool forceDynamicShadow = (ob->gameflag2 & OB_FORCE_DYNAMIC_SHADOW) != 0;
		const bool staticPhysics = (ob->body_type == OB_BODY_TYPE_STATIC || ob->body_type == OB_BODY_TYPE_NO_COLLISION);
		if (staticPhysics && !forceDynamicShadow) {
			kxscene->AddStaticShadowCasterObject(gameobj);
		}
		else {
			kxscene->AddDynamicShadowCasterObject(gameobj);
		}
	}

	return gameobj;
}

struct BL_ParentChildLink {
	struct Object *m_blenderchild;
	SG_Node *m_gamechildnode;
};


static bPoseChannel *BL_GetActivePoseChannel(Object *ob)
{
	bArmature *arm = (bArmature *)ob->data;
	bPoseChannel *pchan;

	/* Pose mode without a pose only happens with damaged files. */
	if (ob->type != OB_ARMATURE || !ob->pose || !arm) {
		return nullptr;
	}

	/* find active */
	for (pchan = (bPoseChannel *)ob->pose->chanbase.first; pchan; pchan = pchan->next) {
		if (pchan->bone && (pchan->bone == arm->act_bone) && (pchan->bone->layer & arm->layer)) {
			return pchan;
		}
	}

	return nullptr;
}

static ListBase *BL_GetActiveConstraint(Object *ob)
{
	if (!ob) {
		return nullptr;
	}

	// XXX - shouldnt we care about the pose data and not the mode???
	if (ob->mode & OB_MODE_POSE) {
		bPoseChannel *pchan;

		pchan = BL_GetActivePoseChannel(ob);
		if (pchan) {
			return &pchan->constraints;
		}
	}
	else {
		return &ob->constraints;
	}

	return nullptr;
}

// Copy base layer to object layer like in BKE_scene_set_background
static void BL_SetBlenderSceneBackground(Scene *blenderscene)
{
	Scene *it;
	Base *base;

	for (SETLOOPER(blenderscene, it, base)) {
		base->object->lay = base->lay;
		base->object->flag = base->flag;
	}
}

static void BL_ConvertComponentsObject(KX_GameObject *gameobj, Object *blenderobj)
{
#ifdef WITH_PYTHON
	PythonComponent *pc = (PythonComponent *)blenderobj->components.first;
	PyObject *arg_dict = nullptr, *args = nullptr, *mod = nullptr, *cls = nullptr, *pycomp = nullptr, *ret = nullptr;

	if (!pc) {
		return;
	}

	EXP_ListValue<KX_PythonComponent> *components = new EXP_ListValue<KX_PythonComponent>();

	while (pc) {
		// Make sure to clean out anything from previous loops
		Py_XDECREF(args);
		Py_XDECREF(arg_dict);
		Py_XDECREF(mod);
		Py_XDECREF(cls);
		Py_XDECREF(ret);
		Py_XDECREF(pycomp);
		args = arg_dict = mod = cls = pycomp = ret = nullptr;

		// Grab the module
		mod = PyImport_ImportModule(pc->module);

		if (mod == nullptr) {
			if (PyErr_Occurred()) {
				EXP_ReportPythonDiagnostic("component.import", pc->module);
				PyErr_Print();
			}
			CM_Error("coulding import the module '" << pc->module << "'");
			pc = pc->next;
			continue;
		}

		// Grab the class object
		cls = PyObject_GetAttrString(mod, pc->name);
		if (cls == nullptr) {
			if (PyErr_Occurred()) {
				EXP_ReportPythonDiagnostic("component.class", pc->name);
				PyErr_Print();
			}
			CM_Error("python module found, but failed to find the component '" << pc->name << "'");
			pc = pc->next;
			continue;
		}

		// Lastly make sure we have a class and it's an appropriate sub type
		if (!PyType_Check(cls) || !PyObject_IsSubclass(cls, (PyObject *)&KX_PythonComponent::Type)) {
			CM_Error(pc->module << "." << pc->name << " is not a KX_PythonComponent subclass");
			pc = pc->next;
			continue;
		}

		// Every thing checks out, now generate the args dictionary and init the component
		args = PyTuple_Pack(1, gameobj->GetProxy());

		pycomp = PyObject_Call(cls, args, nullptr);

		if (PyErr_Occurred()) {
			// The component is invalid, drop it
			EXP_ReportPythonDiagnostic("component.create", pc->name);
			PyErr_Print();
		}
		else {
			KX_PythonComponent *comp = static_cast<KX_PythonComponent *>(EXP_PROXY_REF(pycomp));
			comp->SetBlenderPythonComponent(pc);
			comp->SetGameObject(gameobj);
			components->Add(comp);
		}

		pc = pc->next;
	}

	Py_XDECREF(args);
	Py_XDECREF(mod);
	Py_XDECREF(cls);
	Py_XDECREF(pycomp);

	gameobj->SetComponents(components);
#endif  // WITH_PYTHON
}

/* helper for BL_ConvertBlenderObjects, avoids code duplication
 * note: all var names match args are passed from the caller */
static void bl_ConvertBlenderObject_Single(BL_SceneConverter& converter,
                                           Object *blenderobject,
                                           std::vector<BL_ParentChildLink> &vec_parent_child,
                                           EXP_ListValue<KX_GameObject> *logicbrick_conversionlist,
                                           EXP_ListValue<KX_GameObject> *objectlist, EXP_ListValue<KX_GameObject> *inactivelist,
                                           KX_Scene *kxscene, KX_GameObject *gameobj,
                                           SCA_LogicManager *logicmgr, SCA_TimeEventManager *timemgr,
                                           bool isInActiveLayer)
{
	const mt::vec3 pos(
		blenderobject->loc[0] + blenderobject->dloc[0],
		blenderobject->loc[1] + blenderobject->dloc[1],
		blenderobject->loc[2] + blenderobject->dloc[2]);

	float rotmat[3][3];
	BKE_object_rot_to_mat3(blenderobject, rotmat, false);
	const mt::mat3 rotation(rotmat);

	const mt::vec3 scale(
		blenderobject->size[0] * blenderobject->dscale[0],
		blenderobject->size[1] * blenderobject->dscale[1],
		blenderobject->size[2] * blenderobject->dscale[2]);

	gameobj->NodeSetLocalPosition(pos);
	gameobj->NodeSetLocalOrientation(rotation);
	gameobj->NodeSetLocalScale(scale);
	gameobj->NodeUpdate();

	BL_ConvertProperties(blenderobject, gameobj, timemgr, kxscene, isInActiveLayer);

	gameobj->SetName(blenderobject->id.name + 2);

	// Update children/parent hierarchy.
	if (blenderobject->parent != 0) {
		// Blender has an additional 'parentinverse' offset in each object.
		SG_Callbacks callback(nullptr, nullptr, nullptr, KX_Scene::KX_ScenegraphUpdateFunc, KX_Scene::KX_ScenegraphRescheduleFunc);
		SG_Node *parentinversenode = new SG_Node(nullptr, kxscene, callback);

		// Define a normal parent relationship for this node.
		KX_NormalParentRelation *parent_relation = new KX_NormalParentRelation();
		parentinversenode->SetParentRelation(parent_relation);

		BL_ParentChildLink pclink;
		pclink.m_blenderchild = blenderobject;
		pclink.m_gamechildnode = parentinversenode;
		vec_parent_child.push_back(pclink);

		// Extract location, orientation and scale out of the inverse parent matrix.
		float invp_loc[3], invp_rot[3][3], invp_size[3];
		mat4_to_loc_rot_size(invp_loc, invp_rot, invp_size, blenderobject->parentinv);

		parentinversenode->SetLocalPosition(mt::vec3(invp_loc));
		parentinversenode->SetLocalOrientation(mt::mat3(invp_rot));
		parentinversenode->SetLocalScale(mt::vec3(invp_size));
		parentinversenode->AddChild(gameobj->GetNode());
	}

	// Needed for python scripting.
	logicmgr->RegisterGameObjectName(gameobj->GetName(), gameobj);

	// Needed for group duplication.
	logicmgr->RegisterGameObj(blenderobject, gameobj);
	for (RAS_Mesh *meshobj : gameobj->GetMeshList()) {
		logicmgr->RegisterGameMeshName(meshobj->GetName(), blenderobject);
	}

	converter.RegisterGameObject(gameobj, blenderobject);

	logicbrick_conversionlist->Add(CM_AddRef(gameobj));

	// Only draw/use objects in active 'blender' layers.
	if (isInActiveLayer) {
		objectlist->Add(CM_AddRef(gameobj));

		gameobj->NodeUpdate();
	}
	else {
		// We must store this object otherwise it will be deleted at the end of this function if it is not a root object.
		inactivelist->Add(CM_AddRef(gameobj));
		kxscene->IndexInactiveObject(gameobj);
	}
}

/// Sample the first spline of a curve object into points in the curve's local space.
std::vector<mt::vec3> BL_SampleCutscenePath(Object *ob)
{
	std::vector<mt::vec3> points;
	if (!ob || ob->type != OB_CURVE || !ob->data) {
		return points;
	}

	Nurb *nu = (Nurb *)BKE_curve_nurbs_get((Curve *)ob->data)->first;
	if (!nu || nu->pntsu < 1) {
		return points;
	}

	const bool cyclic = (nu->flagu & CU_NURB_CYCLIC) != 0;
	const int resolu = max_ii(nu->resolu, 1);

	if (nu->type == CU_BEZIER && nu->bezt) {
		std::vector<float> seg((resolu + 1) * 3);
		const int segments = SEGMENTSU(nu);
		points.push_back(mt::vec3(nu->bezt[0].vec[1]));
		for (int i = 0; i < segments; ++i) {
			const BezTriple *a = &nu->bezt[i];
			const BezTriple *b = &nu->bezt[(i + 1) % nu->pntsu];
			for (int j = 0; j < 3; ++j) {
				BKE_curve_forward_diff_bezier(a->vec[1][j], a->vec[2][j], b->vec[0][j], b->vec[1][j],
				                              seg.data() + j, resolu, 3 * sizeof(float));
			}
			for (int k = 1; k <= resolu; ++k) {
				points.push_back(mt::vec3(&seg[k * 3]));
			}
		}
	}
	else if (nu->type == CU_POLY && nu->bp) {
		for (int i = 0; i < nu->pntsu; ++i) {
			points.push_back(mt::vec3(nu->bp[i].vec));
		}
		if (cyclic) {
			points.push_back(points.front());
		}
	}
	else if (nu->type == CU_NURBS && nu->bp && BKE_nurb_check_valid_u(nu)) {
		const int len = resolu * SEGMENTSU(nu);
		std::vector<float> data(len * 3, 0.0f);
		BKE_nurb_makeCurve(nu, data.data(), nullptr, nullptr, nullptr, resolu, 3 * sizeof(float));
		for (int k = 0; k < len; ++k) {
			points.push_back(mt::vec3(&data[k * 3]));
		}
		if (cyclic && !points.empty()) {
			points.push_back(points.front());
		}
	}

	return points;
}

static void BL_ConvertCutscene(KX_Scene *kxscene, Scene *blenderscene, const BL_SceneConverter& converter)
{
	const CutsceneSettings *settings = blenderscene->cutscene_settings;
	if (!settings || BLI_listbase_is_empty(&settings->sequences)) {
		return;
	}

	KX_CutsceneManager::Sequences sequences;
	int startIndex = -1;
	LISTBASE_FOREACH (const CutsceneSequence *, blenderSequence, &settings->sequences) {
		if (startIndex == -1 && (blenderSequence->flag & CUTSCENE_SEQUENCE_PLAY_ON_START)) {
			startIndex = static_cast<int>(sequences.size());
		}
		KX_CutsceneManager::Sequence sequence;
		sequence.m_name = blenderSequence->name;

		LISTBASE_FOREACH (const CutsceneEvent *, blenderEvent, &blenderSequence->events) {
			KX_CutsceneManager::Event event;
			event.m_name = blenderEvent->name;
			event.m_time = blenderEvent->time;
			event.m_type = blenderEvent->type;
			event.m_templateObject = converter.FindGameObject(blenderEvent->template_object);
			event.m_spawnPoint = converter.FindGameObject(blenderEvent->spawn_point);
			event.m_dependentObject = converter.FindGameObject(blenderEvent->dependent_object);
			event.m_paramStrA = blenderEvent->param_str_a;
			event.m_paramStrB = blenderEvent->param_str_b;
			event.m_paramFloat = blenderEvent->param_float;
			event.m_paramInt = blenderEvent->param_int;
			event.m_paramBool = blenderEvent->param_bool;
			event.m_transitionTime = blenderEvent->transition_time;
			event.m_textEn = blenderEvent->text_en;
			event.m_textPt = blenderEvent->text_pt;
			event.m_textEs = blenderEvent->text_es;
			event.m_textRu = blenderEvent->text_ru;
			event.m_audioPath = blenderEvent->audio_path;
			if (blenderEvent->type == CUTSCENE_EVENT_CAMERA_PATH) {
				event.m_pathPoints = BL_SampleCutscenePath(blenderEvent->spawn_point);
			}
			sequence.m_events.push_back(event);
		}

		sequences.push_back(sequence);
	}

	kxscene->SetCutsceneManager(std::unique_ptr<KX_CutsceneManager>(new KX_CutsceneManager(std::move(sequences))));
	/* Play on Start: the first marked sequence starts with the scene, same as scene.play_cutscene(i). */
	if (startIndex != -1) {
		kxscene->GetCutsceneManager()->Start(startIndex);
	}
}

/// Convert blender objects into ketsji gameobjects.
static bool shaderWarmUp = false;

void BL_SetShaderWarmUp(bool warmUp)
{
	shaderWarmUp = warmUp;
}

bool BL_ShaderWarmUp()
{
	return shaderWarmUp;
}

bool BL_CookAll()
{
	static const bool cookAll = getenv("ANASTACIO_COOK") != nullptr;
	return cookAll || shaderWarmUp;
}

/* True while BL_Converter::ConvertGameLibrary() converts the Game Library scene: only there do
 * Load Mode "Game Library" objects (and their children) convert. */
static thread_local bool libraryConversion = false;

void BL_SetLibraryConversion(bool enable)
{
	libraryConversion = enable;
}

/* Objects of the scenes marked Game Library (Scene id.flag LIB_GAME_LIBRARY), gathered once by
 * BL_GatherSceneLibraryObjects(): cameras stay out, and an object also linked in a regular scene
 * stays with that scene. */
static std::unordered_set<const Object *> sceneLibraryObjects;

void BL_GatherSceneLibraryObjects(Main *bmain)
{
	sceneLibraryObjects.clear();
	if (!bmain) {
		return;
	}
	std::unordered_set<const Object *> inRegularScene;
	for (Scene *sce = (Scene *)bmain->scene.first; sce; sce = (Scene *)sce->id.next) {
		const bool library = (sce->id.flag & LIB_GAME_LIBRARY) != 0;
		for (Base *base = (Base *)sce->base.first; base; base = base->next) {
			if (library) {
				if (base->object->type != OB_CAMERA && !base->object->id.lib) {
					sceneLibraryObjects.insert(base->object);
				}
			}
			else {
				inRegularScene.insert(base->object);
			}
		}
	}
	for (const Object *ob : inRegularScene) {
		sceneLibraryObjects.erase(ob);
	}
}

bool BL_InGameLibrary(const Object *ob)
{
	if (sceneLibraryObjects.count(ob) && !(ob->gameflag & OB_TASK_EDITOR_ONLY)) {
		return true;
	}
	// External file registered in the Game Library (Outliner): all its linked objects.
	if (ob->id.lib) {
		return (ob->id.lib->id.flag & LIB_GAME_LIBRARY) && !(ob->gameflag & OB_TASK_EDITOR_ONLY);
	}
	// Children follow their parent: the nearest ancestor with Editor Only or Game Library decides.
	for (const Object *par = ob; par; par = par->parent) {
		if (par->gameflag & OB_TASK_EDITOR_ONLY) {
			return false;
		}
		if (par->gameflag & OB_TASK_LIBRARY) {
			return true;
		}
	}
	return false;
}

bool BL_ObjectConverted(const Object *ob)
{
	if (libraryConversion) {
		return !(ob->gameflag & OB_TASK_EDITOR_ONLY);
	}
	// A Game Library hierarchy converts once, in the library, never again in its own scene.
	if (BL_InGameLibrary(ob)) {
		return false;
	}
	if (BL_CookAll()) {
		return !(ob->gameflag & OB_TASK_EDITOR_ONLY);
	}
	return (ob->gameflag & OB_TASK_CONVERT) != 0;
}

void BL_ConvertBlenderObjects(struct Main *maggie,
                              KX_Scene *kxscene,
                              KX_KetsjiEngine *ketsjiEngine,
                              e_PhysicsEngine physics_engine,
                              RAS_Rasterizer *rendertools,
                              RAS_ICanvas *canvas,
                              BL_SceneConverter& converter,
                              bool alwaysUseExpandFraming,
							  float camZoom,
                              bool libloading)
{
	// Identical meshes share their normals and tangents while this scene converts.
	// RANGE_NO_LOOPDATA_CACHE=1 computes every mesh on its own, to compare images.
	BL_LoopDataCache sceneLoopDataCache;
	struct LoopDataCacheScope {
		LoopDataCacheScope(BL_LoopDataCache *cache)
		{
			const char *env = getenv("RANGE_NO_LOOPDATA_CACHE");
			loopDataCache = (env && env[0] && env[0] != '0') ? nullptr : cache;
		}
		~LoopDataCacheScope() { loopDataCache = nullptr; }
	} loopDataCacheScope(&sceneLoopDataCache);

	// Meshes prepared on worker threads (BL_PrepareMeshes); the leftovers are released on exit.
	BL_PreparedMeshes scenePreparedMeshes;
	struct PreparedMeshesScope {
		BL_PreparedMeshes& m_prepared;
		PreparedMeshesScope(BL_PreparedMeshes& prepared)
			:m_prepared(prepared)
		{
		}
		~PreparedMeshesScope()
		{
			preparedMeshes = nullptr;
			for (BL_PreparedMesh& entry : m_prepared.meshes) {
				if (entry.dm) {
					entry.dm->release(entry.dm);
				}
			}
		}
	} preparedMeshesScope(scenePreparedMeshes);


#define BL_CONVERTBLENDEROBJECT_SINGLE                                 \
	BL_LoadTimer logicTimer(BL_LoadStats::Get().logic);                \
	bl_ConvertBlenderObject_Single(converter,                          \
	                               blenderobject,                      \
	                               vec_parent_child,                   \
	                               logicbrick_conversionlist,          \
	                               objectlist, inactivelist, \
	                               kxscene, gameobj,                   \
	                               logicmgr, timemgr,                  \
	                               isInActiveLayer                     \
	                               )



	Scene *blenderscene = kxscene->GetBlenderScene();

	// List of groups to be converted
	std::set<Group *> grouplist;
	// All objects converted.
	std::set<Object *> allblobj;
	// Objects from groups (never in active layer).
	std::set<Object *> groupobj;

	/* We have to ensure that group definitions are only converted once
	 * push all converted group members to this set.
	 * This will happen when a group instance is made from a linked group instance
	 * and both are on the active layer. */
	EXP_ListValue<KX_GameObject> *convertedlist = new EXP_ListValue<KX_GameObject>();


	// Get the frame settings of the canvas.
	// Get the aspect ratio of the canvas as designed by the user.
	RAS_FrameSettings::RAS_FrameType frame_type;
	int aspect_width;
	int aspect_height;

	if (alwaysUseExpandFraming) {
		frame_type = RAS_FrameSettings::e_frame_extend;
		aspect_width = canvas->GetWidth();
		aspect_height = canvas->GetHeight();
	}
	else {
		if (blenderscene->gm.framing.type == SCE_GAMEFRAMING_BARS) {
			frame_type = RAS_FrameSettings::e_frame_bars;
		}
		else if (blenderscene->gm.framing.type == SCE_GAMEFRAMING_EXTEND) {
			frame_type = RAS_FrameSettings::e_frame_extend;
		}
		else {
			frame_type = RAS_FrameSettings::e_frame_scale;
		}

		aspect_width  = (int)(blenderscene->r.xsch * blenderscene->r.xasp);
		aspect_height = (int)(blenderscene->r.ysch * blenderscene->r.yasp);
	}

	RAS_FrameSettings frame_settings(
		frame_type,
		blenderscene->gm.framing.col[0],
		blenderscene->gm.framing.col[1],
		blenderscene->gm.framing.col[2],
		aspect_width,
		aspect_height);
	kxscene->SetFramingType(frame_settings);

	kxscene->SetGravity(mt::vec3(0.0f, 0.0f, -blenderscene->gm.gravity));

	// Set activity culling parameters.
	kxscene->SetActivityCulling((blenderscene->gm.mode & WO_ACTIVITY_CULLING) != 0);
	kxscene->SetDbvtCulling((blenderscene->gm.mode & WO_DBVT_CULLING) != 0);

	// No occlusion culling by default.
	kxscene->SetDbvtOcclusionRes(0);

	if (blenderscene->gm.lodflag & SCE_LOD_USE_HYST) {
		kxscene->SetLodHysteresis(true);
		kxscene->SetLodHysteresisValue(blenderscene->gm.scehysteresis);
	}

	// Convert world.
	KX_WorldInfo *worldinfo = new KX_WorldInfo(blenderscene, blenderscene->world);
	worldinfo->UpdateWorldSettings(rendertools);
	worldinfo->UpdateBackGround(rendertools, nullptr);
	if (blenderscene->world) {
		BL_ConvertWorldProperties(blenderscene->world, worldinfo);
	}
	kxscene->SetWorldInfo(worldinfo);

	const bool showObstacleSimulation = (blenderscene->gm.flag & GAME_SHOW_OBSTACLE_SIMULATION) != 0;
	KX_ObstacleSimulation *obstacleSimulation = nullptr;
	switch (blenderscene->gm.obstacleSimulation) {
		case OBSTSIMULATION_TOI_rays:
		{
			obstacleSimulation = new KX_ObstacleSimulationTOI_rays(blenderscene->gm.levelHeight, showObstacleSimulation);
			break;
		}
		case OBSTSIMULATION_TOI_cells:
		{
			obstacleSimulation = new KX_ObstacleSimulationTOI_cells(blenderscene->gm.levelHeight, showObstacleSimulation);
			break;
		}
	}
	kxscene->SetObstacleSimulation(obstacleSimulation);

	/* Pinned game layers win over the layers left visible in the editor. They become the scene layers
	 * because lamps, speakers and shaders read those at runtime (the editor launcher restores them). */
	if (blenderscene->gm.start_lay) {
		blenderscene->lay = blenderscene->gm.start_lay;
	}
	int activeLayerBitInfo = blenderscene->lay;
	/* Outliner collections marked "not in game" keep their objects on this layer,
	 * they start inactive even when the layer is shown in the editor. */
	if (BKE_scene_collections_game_exclude_any(blenderscene)) {
		activeLayerBitInfo &= ~SCECOL_GAME_LAYER;
	}

	std::vector<BL_ParentChildLink> vec_parent_child;

	EXP_ListValue<KX_GameObject> *objectlist = kxscene->GetObjectList();
	EXP_ListValue<KX_GameObject> *inactivelist = kxscene->GetInactiveList();
	EXP_ListValue<KX_GameObject> *parentlist = kxscene->GetRootParentList();

	SCA_LogicManager *logicmgr = kxscene->GetLogicManager();
	SCA_TimeEventManager *timemgr = kxscene->GetTimeEventManager();

	EXP_ListValue<KX_GameObject> *logicbrick_conversionlist = new EXP_ListValue<KX_GameObject>();

	BL_SetBlenderSceneBackground(blenderscene);

	/* Let's support scene set.
	 * Beware of name conflict in linked data, it will not crash but will create confusion
	 * in Python scripting and in certain actuators (replace mesh). Linked scene *should* have
	 * no conflicting name for Object, Object data and Action.
	 */
	Scene *sce_iter;
	Base *base;
	// Object count for the progress report (async LibLoad loading screens).
	int totalBases = 0;
	for (SETLOOPER(blenderscene, sce_iter, base)) {
		++totalBases;
	}
	/* Normals, tangents and hashes of the meshes are computed in parallel first, in the order the objects convert
	 * (scene, then dupli groups). RANGE_NO_MESH_BATCH=1 computes each mesh when its object converts, to compare. */
	const char *noMeshBatch = getenv("RANGE_NO_MESH_BATCH");
	if (!(noMeshBatch && noMeshBatch[0] && noMeshBatch[0] != '0')) {
		const double batchStart = PIL_check_seconds_timer();
		std::vector<Object *> meshObjects;
		std::set<Group *> groups;
		std::vector<Group *> groupQueue;
		auto addObject = [&](Object *ob) {
			if (!BL_ObjectConverted(ob)) {
				return;
			}
			if (ob->type == OB_MESH && ob->data) {
				meshObjects.push_back(ob);
			}
			if ((ob->transflag & OB_DUPLIGROUP) && ob->dup_group && groups.insert(ob->dup_group).second) {
				groupQueue.push_back(ob->dup_group);
			}
		};
		for (SETLOOPER(blenderscene, sce_iter, base)) {
			addObject(base->object);
		}
		for (unsigned int g = 0; g < groupQueue.size(); ++g) {
			for (GroupObject *go = (GroupObject *)groupQueue[g]->gobject.first; go; go = (GroupObject *)go->next) {
				addObject(go->ob);
			}
		}
		BL_PrepareMeshes(meshObjects, scenePreparedMeshes);
		preparedMeshes = &scenePreparedMeshes;
		BL_LoadStats& loadStats = BL_LoadStats::Get();
		for (const BL_PreparedMesh& entry : scenePreparedMeshes.meshes) {
			++loadStats.meshesPrepared;
			if (entry.compute && entry.withTangents) {
				++loadStats.tangentMeshes;
			}
		}
		loadStats.meshBatch += PIL_check_seconds_timer() - batchStart;
	}

	int convertedBases = 0;
	for (SETLOOPER(blenderscene, sce_iter, base)) {
		converter.ReportProgress((float)convertedBases++ / (float)max_ii(totalBases, 1));
		Object *blenderobject = base->object;
		allblobj.insert(blenderobject);

		KX_GameObject *gameobj = nullptr;
		if (BL_ObjectConverted(blenderobject)) {
			BL_LoadTimer objectsTimer(BL_LoadStats::Get().objects);
			gameobj = BL_GameObjectFromBlenderObject(base->object, kxscene, rendertools, canvas, converter, camZoom);
		}

		if (gameobj) {
			bool isInActiveLayer = (blenderobject->lay & activeLayerBitInfo) != 0;

			// Macro calls object conversion funcs.
			BL_CONVERTBLENDEROBJECT_SINGLE;

			if (gameobj->IsDupliGroup()) {
				grouplist.insert(blenderobject->dup_group);
			}

			/* Note about memory leak issues:
			 * When a EXP_Value derived class is created, m_refcount is initialized to 1
			 * so the class must be released after being used to make sure that it won't
			 * hang in memory. If the object needs to be stored for a long time,
			 * use AddRef() so that this Release() does not free the object.
			 * Make sure that for any AddRef() there is a Release()!!!!
			 * Do the same for any object derived from EXP_Value, EXP_Expression and NG_NetworkMessage
			 */
			gameobj->Release();
		}
	}

	if (!grouplist.empty()) {
		/* Now convert the group referenced by dupli group object
		 * keep track of all groups already converted. */
		std::set<Group *> allgrouplist = grouplist;
		std::set<Group *> tempglist;
		while (!grouplist.empty()) {
			tempglist.clear();
			tempglist.swap(grouplist);
			for (Group *group : tempglist) {
				for (GroupObject *go = (GroupObject *)group->gobject.first; go; go = (GroupObject *)go->next) {
					Object *blenderobject = go->ob;
					/* Members unchecked for conversion stay out; DupliGroupRecurse skips unconverted objects. */
					if (!BL_ObjectConverted(blenderobject)) {
						continue;
					}
					if (!converter.FindGameObject(blenderobject)) {
						allblobj.insert(blenderobject);
						groupobj.insert(blenderobject);
						KX_GameObject *gameobj = BL_GameObjectFromBlenderObject(blenderobject, kxscene, rendertools, canvas, converter, camZoom);

						bool isInActiveLayer = false;
						if (gameobj) {
							/* Insert object to the constraint game object list
							 * so we can check later if there is a instance in the scene or
							 * an instance and its actual group definition. */
							convertedlist->Add(CM_AddRef(gameobj));

							// Macro calls object conversion funcs.
							BL_CONVERTBLENDEROBJECT_SINGLE;

							if (gameobj->IsDupliGroup()) {
								if (allgrouplist.insert(blenderobject->dup_group).second) {
									grouplist.insert(blenderobject->dup_group);
								}
							}

							gameobj->Release();
						}
					}
				}
			}
		}
	}

	// Non-camera objects not supported as camera currently.
	if (blenderscene->camera && blenderscene->camera->type == OB_CAMERA) {
		KX_Camera *gamecamera = static_cast<KX_Camera *>(converter.FindGameObject(blenderscene->camera));
		if (gamecamera) {
			kxscene->SetActiveCamera(gamecamera);
		}
	}

	// Camera focus objects (DOF Object) now that every object exists.
	for (KX_Camera *gamecamera : *kxscene->GetCameraList()) {
		Object *blenderobject = gamecamera->GetBlenderObject();
		if (blenderobject && blenderobject->type == OB_CAMERA) {
			Object *dofob = static_cast<Camera *>(blenderobject->data)->dof_ob;
			if (dofob) {
				gamecamera->SetFocusObject(converter.FindGameObject(dofob));
			}
		}
	}

	// Create hierarchy information.
	// Membership in objectlist (active layer) is checked for every link below;
	// SearchValue is a linear scan, so with many parent-child links that is O(n^2).
	// Mirror objectlist in a set kept in sync with the RemoveObject call below.
	std::unordered_set<KX_GameObject *> objectset(objectlist->begin(), objectlist->end());
	for (const BL_ParentChildLink& link : vec_parent_child) {

		Object *blenderchild = link.m_blenderchild;
		Object *blenderparent = blenderchild->parent;
		KX_GameObject *parentobj = converter.FindGameObject(blenderparent);
		KX_GameObject *childobj = converter.FindGameObject(blenderchild);

		BLI_assert(childobj);

		if (!parentobj || objectset.count(childobj) != objectset.count(parentobj)) {
			/* Special case: the parent and child object are not in the same layer.
			 * This weird situation is used in Apricot for test purposes.
			 * Resolve it by not converting the child
			 */
			childobj->GetNode()->DisconnectFromParent();
			delete link.m_gamechildnode;
			/* Now destroy the child object but also all its descendent that may already be linked
			 * Remove the child reference in the local list!
			 * Note: there may be descendents already if the children of the child were processed
			 * by this loop before the child. In that case, we must remove the children also
			 */
			std::vector<KX_GameObject *> childrenlist = childobj->GetChildrenRecursive();
			// The returned list by GetChildrenRecursive is not owned by anyone and must not own items, so no AddRef().
			childrenlist.push_back(childobj);
			for (KX_GameObject *obj : childrenlist) {
				if (logicbrick_conversionlist->RemoveValue(obj)) {
					obj->Release();
				}
				if (convertedlist->RemoveValue(obj)) {
					obj->Release();
				}
				// Every descendant was registered individually during conversion; unregister
				// each one here too, otherwise m_map_blender_to_gameobject keeps dangling
				// entries pointing at objects just released above.
				converter.UnregisterGameObject(obj);
			}

			kxscene->RemoveObject(childobj);
			objectset.erase(childobj);

			continue;
		}

		switch (blenderchild->partype) {
			case PARVERT1:
			{
				// Create a new vertex parent relationship for this node.
				KX_VertexParentRelation *vertex_parent_relation = new KX_VertexParentRelation();
				link.m_gamechildnode->SetParentRelation(vertex_parent_relation);
				break;
			}
			case PARSLOW:
			{
				// Create a new slow parent relationship for this node.
				KX_SlowParentRelation *slow_parent_relation = new KX_SlowParentRelation(blenderchild->sf);
				link.m_gamechildnode->SetParentRelation(slow_parent_relation);
				break;
			}
			case PARBONE:
			{
				// Parent this to a bone.
				Bone *parent_bone = BKE_armature_find_bone_name(BKE_armature_from_object(blenderchild->parent),
				                                                blenderchild->parsubstr);

				if (parent_bone) {
					KX_BoneParentRelation *bone_parent_relation = new KX_BoneParentRelation(parent_bone);
					link.m_gamechildnode->SetParentRelation(bone_parent_relation);
				}

				break;
			}
			default:
			{
				// Unhandled.
				break;
			}
		}

		parentobj->GetNode()->AddChild(link.m_gamechildnode);
	}
	vec_parent_child.clear();

	const std::vector<KX_GameObject *>& sumolist = converter.GetObjects();

	// Find 'root' parents (object that has not parents in SceneGraph).
	for (KX_GameObject *gameobj : sumolist) {
		if (!gameobj->GetNode()->GetParent()) {
			parentlist->Add(CM_AddRef(gameobj));
			gameobj->NodeUpdate();
		}
	}

	const double meshUsersStart = PIL_check_seconds_timer();
	for (KX_GameObject *gameobj : objectlist) {
		// Init mesh users, mesh slots and deformers.
		gameobj->AddMeshUser();

		// Add active armature for update.
		if (gameobj->GetGameObjectType() == SCA_IObject::OBJ_ARMATURE) {
			kxscene->AddAnimatedObject(gameobj);
		}
	}

	BL_LoadStats::Get().meshUsers += PIL_check_seconds_timer() - meshUsersStart;

	// Create graphic controller for culling.
	const double cullingStart = PIL_check_seconds_timer();
	if (kxscene->GetDbvtCulling()) {
		bool occlusion = false;
		const bool autoOcclusion = (blenderscene->gm.lodflag & SCE_AUTO_OCCLUSION) != 0;
		unsigned int autoOccluders = 0;
		kxscene->SetAutoOcclusion(autoOcclusion);
		for (KX_GameObject *gameobj : sumolist) {
			// The object can't be culled ?
			if (gameobj->GetMeshList().empty() && gameobj->GetGameObjectType() != SCA_IObject::OBJ_TEXT) {
				continue;
			}

			bool isactive = objectset.count(gameobj) != 0;
			if (autoOcclusion && isactive && BL_IsAutoOccluder(gameobj)) {
				gameobj->SetOccluder(true, false);
				autoOccluders++;
			}
			BL_CreateGraphicObjectNew(gameobj, kxscene, isactive, physics_engine);
			if (gameobj->GetOccluder()) {
				occlusion = true;
			}
		}
		if (autoOcclusion) {
			CM_Message("auto occluders: " << autoOccluders << " in scene " << kxscene->GetName());
		}
		if (occlusion) {
			kxscene->SetDbvtOcclusionRes(blenderscene->gm.occlusionRes);
		}
	}

	BL_LoadStats::Get().culling += PIL_check_seconds_timer() - cullingStart;

	if (blenderscene->world) {
		kxscene->GetPhysicsEnvironment()->SetNumTimeSubSteps(blenderscene->gm.physubstep);
	}

	for (KX_GameObject *gameobj : sumolist) {
		/* Now that the scenegraph is complete, let's instantiate the deformers.
		* We need that to create reusable derived mesh and physic shapes.
		*/
		if (gameobj->GetDeformer()) {
			gameobj->GetDeformer()->UpdateBuckets();
		}

		// Set up armature constraints and shapekey drivers.
		if (gameobj->GetGameObjectType() == SCA_IObject::OBJ_ARMATURE) {
			BL_ArmatureObject *armobj = static_cast<BL_ArmatureObject *>(gameobj);
			armobj->LoadConstraints(converter);

			const std::vector<KX_GameObject *> children = armobj->GetChildren();
			for (KX_GameObject *child : children) {
				BL_ShapeDeformer *deformer = dynamic_cast<BL_ShapeDeformer *>(child->GetDeformer());
				if (deformer) {
					deformer->LoadShapeDrivers(armobj);
				}
			}
		}

		// Ground Plane collision: resolve the optional height-reference object now that every
		// object in the scene has a KX_GameObject counterpart (it may point to an object
		// converted later in the main per-object loop above).
		if (gameobj->GetParticleBuffer()) {
			Object *blenderobject = gameobj->GetBlenderObject();
			if (blenderobject && blenderobject->gpu_particles.collision_ground_object) {
				KX_GameObject *groundgameobj = converter.FindGameObject(blenderobject->gpu_particles.collision_ground_object);
				if (groundgameobj) {
					gameobj->SetCollisionGroundObject(groundgameobj);
				}
			}
		}
	}

	// Create physics information.
	const double physicsStart = PIL_check_seconds_timer();
#ifdef WITH_BULLET
	// The BVH of the triangle meshes is built in parallel at the end of the pass.
	// RANGE_NO_BVH_BATCH=1 builds each one on creation, to compare.
	const char *noBvhBatch = getenv("RANGE_NO_BVH_BATCH");
	const bool bvhBatch = !(noBvhBatch && noBvhBatch[0] && noBvhBatch[0] != '0');
	if (bvhBatch) {
		CcdBeginBvhBatch();
	}
#endif
	for (unsigned short i = 0; i < 2; ++i) {
		const bool processCompoundChildren = (i == 1);
		const bool processCustomMesh = (i == 1);
		for (KX_GameObject *gameobj : sumolist) {
			Object *blenderobject = gameobj->GetBlenderObject();
			int layerMask = (groupobj.find(blenderobject) == groupobj.end()) ? activeLayerBitInfo : 0;

			/* Custom Mesh Process. */
			// Only Triangle Mesh and Convex Hull use the "Collider Object" mesh.
			const bool useColliderObject = blenderobject->collision_bound &&
				(blenderobject->gameflag & OB_BOUNDS) &&
				ELEM(blenderobject->collision_boundtype, OB_BOUND_TRIANGLE_MESH, OB_BOUND_CONVEX_HULL);
			// This object depends on another object, we will do physics on it later.
			if (useColliderObject && !processCustomMesh) {
				continue;
			}
			// We create the physics information of these objects now because they depend on other objects (other objects it's already calculated in last loop).
			else if (useColliderObject) {
				KX_GameObject *gameobjmesh = converter.FindGameObject(blenderobject->collision_bound);
				const std::vector<KX_Mesh *> *colliderMeshes = gameobjmesh ? &gameobjmesh->GetMeshList() : nullptr;

				if (colliderMeshes && !colliderMeshes->empty()) {
					BL_CreatePhysicsObjectNew(gameobj, blenderobject, colliderMeshes->front(), kxscene, layerMask, converter, false);
					continue;
				}
				// Collider object missing or without mesh: fall back to our own mesh.
				CM_Warning("object \"" << gameobj->GetName() << "\": Collider Object has no mesh, using the object's own mesh");
				const std::vector<KX_Mesh *>& ownMeshes = gameobj->GetMeshList();
				BL_CreatePhysicsObjectNew(gameobj, blenderobject, ownMeshes.empty() ? nullptr : ownMeshes.front(),
				                          kxscene, layerMask, converter, false);
				continue;
			}

			/* Normal and CompoundChildren Process. */
			const std::vector<KX_Mesh *>& meshes = gameobj->GetMeshList();
			KX_Mesh *meshobj = (meshes.empty()) ? nullptr : meshes.front();

			BL_CreatePhysicsObjectNew(gameobj, blenderobject, meshobj, kxscene, layerMask, converter, processCompoundChildren);
		}
	}
#ifdef WITH_BULLET
	if (bvhBatch) {
		BL_LoadTimer bvhTimer(BL_LoadStats::Get().bvh);
		CcdEndBvhBatch();
	}
#endif
	BL_LoadStats::Get().physics += PIL_check_seconds_timer() - physicsStart;

	// Create and set bounding volume.
	const double boundsStart = PIL_check_seconds_timer();
	for (KX_GameObject *gameobj : sumolist) {
		Object *blenderobject = gameobj->GetBlenderObject();
		Mesh *predifinedBoundMesh = blenderobject->gamePredefinedBound;

		if (predifinedBoundMesh) {
			KX_Mesh *meshobj = converter.FindGameMesh(predifinedBoundMesh);
			// In case of mesh taken in a other scene.
			if (!meshobj) {
				continue;
			}

			gameobj->SetAutoUpdateBounds(false);

			// AABB Box : min/max.
			mt::vec3 aabbMin;
			mt::vec3 aabbMax;
			// Get the mesh bounding box for none deformer.
			RAS_BoundingBox *boundingBox = meshobj->GetBoundingBox();
			// Get the AABB.
			boundingBox->GetAabb(aabbMin, aabbMax);
			gameobj->SetBoundsAabb(aabbMin, aabbMax);
		}
		else {
			// The object allow AABB auto update only if there's no predefined bound.
			gameobj->SetAutoUpdateBounds(true);

			gameobj->UpdateBounds(true);
		}
	}

	BL_LoadStats::Get().bounds += PIL_check_seconds_timer() - boundsStart;

	// Create physics joints.
	for (KX_GameObject *gameobj : sumolist) {
		PHY_IPhysicsEnvironment *physEnv = kxscene->GetPhysicsEnvironment();
		Object *blenderobject = gameobj->GetBlenderObject();
		ListBase *conlist = BL_GetActiveConstraint(blenderobject);

		if (!conlist) {
			continue;
		}

		BL_ConvertObjectInfo *info = gameobj->GetConvertObjectInfo();

		for (bConstraint *curcon = (bConstraint *)conlist->first; curcon; curcon = (bConstraint *)curcon->next) {
			if (curcon->type != CONSTRAINT_TYPE_RIGIDBODYJOINT) {
				continue;
			}

			bRigidBodyJointConstraint *dat = (bRigidBodyJointConstraint *)curcon->data;

			// Skip if no target or a child object is selected or constraints are deactivated.
			if (!dat->tar || dat->child || (curcon->flag & CONSTRAINT_OFF)) {
				continue;
			}

			// Store constraints of grouped and instanced objects for all layers.
			info->m_constraints.push_back(dat);

			/** if it's during libload we only add constraints in the object but
			 * doesn't create it. Constraint will be replicated later in scene->MergeScene
			 */
			if (libloading) {
				continue;
			}

			/* Skipped already converted constraints.
			 * This will happen when a group instance is made from a linked group instance
			 * and both are on the active layer. */
			if (convertedlist->FindValue(gameobj->GetName())) {
				continue;
			}

			for (KX_GameObject *gotar : sumolist) {
				if (gotar->GetName() == (dat->tar->id.name + 2) &&
					(gotar->GetLayer() & activeLayerBitInfo) && gotar->GetPhysicsController() &&
					(gameobj->GetLayer() & activeLayerBitInfo) && gameobj->GetPhysicsController())
				{
					physEnv->SetupObjectConstraints(gameobj, gotar, dat);
					break;
				}
			}
		}
	}

	// Create native vehicles from game.is_vehicle/vehicle_wheels (DNA/RNA/UI marker).
	{
		const float kDefaultSuspensionRestLength = 0.3f;
		const float kDefaultWheelRadius = 0.3f;
		const float kMaxSaneWheelRadius = 1.7f;
		const float kMaxSaneSuspensionRestLength = 0.6f;
		PHY_IPhysicsEnvironment *physEnv = kxscene->GetPhysicsEnvironment();

		for (KX_GameObject *gameobj : sumolist) {
			Object *blenderobject = gameobj->GetBlenderObject();

			if (!(blenderobject->gameflag2 & OB_VEHICLE)) {
				continue;
			}

			if (!(blenderobject->gameflag & OB_RIGID_BODY) || !gameobj->GetPhysicsController()) {
				CM_Warning("\"" << gameobj->GetName() << "\" has game.is_vehicle set but is not a "
				           "Rigid Body with an active physics controller; skipping native vehicle creation.");
				continue;
			}

			if (!blenderobject->vehicle_wheels.first) {
				continue;
			}

			// Resolve every wheel object first; skip the whole chassis (no partial vehicle)
			// if any reference is missing, matching KX_ApplyVehiclePreset's all-or-nothing rule.
			std::vector<std::pair<KX_GameObject *, bWheelSettings *>> wheels;
			bool wheelsValid = true;
			for (bWheelSettings *wheel = (bWheelSettings *)blenderobject->vehicle_wheels.first; wheel; wheel = wheel->next) {
				KX_GameObject *wheelGameobj = wheel->ob ? converter.FindGameObject(wheel->ob) : nullptr;
				if (!wheelGameobj) {
					CM_Warning("\"" << gameobj->GetName() << "\": vehicle_wheels has an unresolved wheel "
					           "object; skipping native vehicle creation for this chassis.");
					wheelsValid = false;
					break;
				}
				wheels.push_back({wheelGameobj, wheel});
			}

			if (!wheelsValid || wheels.empty()) {
				continue;
			}

			PHY_IVehicle *vehicle = physEnv->CreateVehicle(gameobj->GetPhysicsController());
			if (!vehicle) {
				CM_Warning("\"" << gameobj->GetName() << "\": could not create native vehicle.");
				continue;
			}

			const mt::vec3 chassisWorldPos = gameobj->NodeGetWorldPosition();
			const mt::mat3 chassisWorldOri = gameobj->NodeGetWorldOrientation();
			const mt::vec3 down(0.0f, 0.0f, -1.0f);
			// With down=(0,0,-1), btRaycastVehicle::updateWheelTransform computes the wheel's rolling
			// "forward" as up.cross(axle). axle=(1,0,0) gives fwd=(0,1,0), matching this project's
			// Y+ = front convention so the wheel mesh spins the correct way as the chassis moves.
			const mt::vec3 axle(1.0f, 0.0f, 0.0f);

			for (auto &entry : wheels) {
				KX_GameObject *wheelGameobj = entry.first;
				bWheelSettings *wheel = entry.second;

				const mt::vec3 connectionPointCS = chassisWorldOri.Transpose() *
				                                    (wheelGameobj->NodeGetWorldPosition() - chassisWorldPos);
				const float radius = (wheel->radius > 0.0f) ? wheel->radius : kDefaultWheelRadius;
				const float restLength = (wheel->suspension_rest_length > 0.0f) ?
				                          wheel->suspension_rest_length : kDefaultSuspensionRestLength;
				const bool hasSteering = (wheel->has_steering != 0);

				if (radius > kMaxSaneWheelRadius) {
					CM_Warning("\"" << gameobj->GetName() << "\": wheel \"" << wheelGameobj->GetName() <<
					           "\" has a radius of " << radius << "m, which is larger than " <<
					           kMaxSaneWheelRadius << "m; please check the wheel radius (did you mean "
					           "centimeters instead of meters?).");
				}
				if (restLength > kMaxSaneSuspensionRestLength) {
					CM_Warning("\"" << gameobj->GetName() << "\": wheel \"" << wheelGameobj->GetName() <<
					           "\" has a suspension rest length of " << restLength << "m, which is larger "
					           "than " << kMaxSaneSuspensionRestLength << "m; please check the suspension "
					           "value (did you mean centimeters instead of meters?).");
				}

				vehicle->AddWheel(new KX_MotionState(wheelGameobj->GetNode()), connectionPointCS,
				                   down, axle, restLength, radius, hasSteering);

				const int wheelIndex = vehicle->GetNumWheels() - 1;
				vehicle->SetWheelIsDriveWheel(wheelIndex, wheel->has_drive != 0);
				if (wheel->suspension_stiffness > 0.0f) {
					vehicle->SetSuspensionStiffness(wheel->suspension_stiffness, wheelIndex);
				}
				if (wheel->suspension_damping > 0.0f) {
					vehicle->SetSuspensionDamping(wheel->suspension_damping, wheelIndex);
				}
				if (wheel->suspension_compression > 0.0f) {
					vehicle->SetSuspensionCompression(wheel->suspension_compression, wheelIndex);
				}
				if (wheel->friction > 0.0f) {
					vehicle->SetWheelFriction(wheel->friction, wheelIndex);
				}
				if (wheel->roll_influence > 0.0f) {
					vehicle->SetRollInfluence(wheel->roll_influence, wheelIndex);
				}
				if (wheel->max_suspension_travel_cm > 0.0f) {
					vehicle->SetMaxSuspensionTravel(wheel->max_suspension_travel_cm, wheelIndex);
				}
				if (wheel->max_suspension_force > 0.0f) {
					vehicle->SetMaxSuspensionForce(wheel->max_suspension_force, wheelIndex);
				}
			}

			if (blenderobject->vehicle_ray_cast_mask > 0) {
				vehicle->SetRayCastMask((short)blenderobject->vehicle_ray_cast_mask);
			}

			gameobj->SetVehicleConstraintId(vehicle->GetUserConstraintId());

			gameobj->SetVehicleMaxTorque(blenderobject->vehicle_max_torque);
			gameobj->SetVehicleMaxRPM(blenderobject->vehicle_max_rpm);

			gameobj->SetVehicleGearboxType(blenderobject->gearbox_type);
			std::vector<float> gearRatios;
			for (bGearRatio *gear = (bGearRatio *)blenderobject->vehicle_gears.first; gear; gear = gear->next) {
				gearRatios.push_back(gear->ratio);
			}
			gameobj->SetVehicleGearRatios(gearRatios);

			if (blenderobject->vehicle_steering_wheel) {
				KX_GameObject *steeringWheelObj = converter.FindGameObject(blenderobject->vehicle_steering_wheel);
				if (steeringWheelObj) {
					gameobj->SetVehicleSteeringWheelName(steeringWheelObj->GetName());
				}
				else {
					CM_Warning("\"" << gameobj->GetName() << "\": game.vehicle_steering_wheel points to an "
					           "unresolved object; steering wheel visual rotation will be unavailable.");
				}
			}
		}
	}

	// Create object representations for obstacle simulation.
	KX_ObstacleSimulation *obssimulation = kxscene->GetObstacleSimulation();
	if (obssimulation) {
		for (KX_GameObject *gameobj : objectlist) {
			Object *blenderobject = gameobj->GetBlenderObject();
			if (blenderobject->gameflag & OB_HASOBSTACLE) {
				obssimulation->AddObstacleForObj(gameobj);
			}
		}
	}

	// Obstacles carving dynamic navmeshes, independent of the obstacle simulation.
	for (KX_GameObject *gameobj : objectlist) {
		if (gameobj->GetBlenderObject()->gameflag & OB_HASOBSTACLE) {
			kxscene->AddNavMeshObstacle(gameobj);
		}
	}

	// Process navigation mesh objects.
	for (KX_GameObject *gameobj : objectlist) {
		Object *blenderobject = gameobj->GetBlenderObject();
		if (blenderobject->type == OB_MESH && (blenderobject->gameflag & OB_NAVMESH)) {
			KX_NavMeshObject *navmesh = static_cast<KX_NavMeshObject *>(gameobj);
			navmesh->SetVisible(false, true);
			navmesh->BuildNavMesh();
		}
	}
	for (KX_GameObject *gameobj : inactivelist) {
		Object *blenderobject = gameobj->GetBlenderObject();
		if (blenderobject->type == OB_MESH && (blenderobject->gameflag & OB_NAVMESH)) {
			KX_NavMeshObject *navmesh = static_cast<KX_NavMeshObject *>(gameobj);
			navmesh->SetVisible(false, true);
		}
		// Inactive-layer objects are templates for Add Object: their GPU particle emitters must
		// not update or draw. Replicas register themselves in KX_Scene::AddNodeReplicaObject.
		kxscene->RemoveGpuParticleObject(gameobj);
	}

	// Native destruction: only active objects, replicas register in KX_Scene::AddNodeReplicaObject.
	for (KX_GameObject *gameobj : objectlist) {
		if (gameobj->GetBlenderObject()->gameflag2 & (OB_DESTRUCTIBLE | OB_EXPLOSIVE | OB_DEFORMABLE)) {
			kxscene->GetDestructionManager().RegisterObject(gameobj);
		}
	}

	// Convert logic bricks, sensors, controllers and actuators.
	for (KX_GameObject *gameobj : logicbrick_conversionlist) {
		Object *blenderobj = gameobj->GetBlenderObject();
		int layerMask = (groupobj.find(blenderobj) == groupobj.end()) ? activeLayerBitInfo : 0;
		bool isInActiveLayer = (blenderobj->lay & layerMask) != 0;
		BL_ConvertActuators(maggie->name, blenderobj, gameobj, logicmgr, kxscene, ketsjiEngine, layerMask, isInActiveLayer, converter);
	}

	for (KX_GameObject *gameobj : logicbrick_conversionlist) {
		Object *blenderobj = gameobj->GetBlenderObject();
		int layerMask = (groupobj.find(blenderobj) == groupobj.end()) ? activeLayerBitInfo : 0;
		bool isInActiveLayer = (blenderobj->lay & layerMask) != 0;
		BL_ConvertControllers(blenderobj, gameobj, logicmgr, layerMask, isInActiveLayer, converter, libloading);
	}

	for (KX_GameObject *gameobj : logicbrick_conversionlist) {
		Object *blenderobj = gameobj->GetBlenderObject();
		int layerMask = (groupobj.find(blenderobj) == groupobj.end()) ? activeLayerBitInfo : 0;
		bool isInActiveLayer = (blenderobj->lay & layerMask) != 0;
		BL_ConvertSensors(blenderobj, gameobj, logicmgr, kxscene, ketsjiEngine, layerMask, isInActiveLayer, canvas, converter);
		// Set the init state to all objects.
		gameobj->SetInitState((blenderobj->init_state) ? blenderobj->init_state : blenderobj->state);
	}

	// Apply the initial state to controllers, only on the active objects as this registers the sensors.
	for (KX_GameObject *gameobj : objectlist) {
		gameobj->ResetState();
	}

	BL_ConvertCutscene(kxscene, blenderscene, converter);

	// Cleanup converted set of group objects.
	convertedlist->Release();
	logicbrick_conversionlist->Release();
}

static void BL_CollectNodeImages(bNodeTree *ntree, std::vector<Image *>& images, std::vector<bNodeTree *>& visited)
{
	if (!ntree || std::find(visited.begin(), visited.end(), ntree) != visited.end()) {
		return;
	}
	visited.push_back(ntree);
	for (bNode *node = (bNode *)ntree->nodes.first; node; node = node->next) {
		if (!node->id) {
			continue;
		}
		if (GS(node->id->name) == ID_IM) {
			images.push_back((Image *)node->id);
		}
		else if (GS(node->id->name) == ID_TE && ((Tex *)node->id)->ima) {
			images.push_back(((Tex *)node->id)->ima);
		}
		else if (GS(node->id->name) == ID_NT) {
			BL_CollectNodeImages((bNodeTree *)node->id, images, visited);
		}
		else if (GS(node->id->name) == ID_MA) {
			// Material node: its textures are drawn too, but the converter never sees that
			// material, so without this they were decoded on the first draw (spike mid-game).
			Material *ma = (Material *)node->id;
			for (unsigned short i = 0; i < MAX_MTEX; ++i) {
				if (ma->mtex[i] && ma->mtex[i]->tex && ma->mtex[i]->tex->type == TEX_IMAGE && ma->mtex[i]->tex->ima) {
					images.push_back(ma->mtex[i]->tex->ima);
				}
			}
			if (ma->use_nodes) {
				BL_CollectNodeImages(ma->nodetree, images, visited);
			}
		}
	}
}

double BL_TextureDecodeTime = 0.0;
double BL_TextureUploadTime = 0.0;

/// Decodes the images of the materials in parallel (BKE_image_prefetch); see the texture loop below.
static void BL_PrefetchMaterialImages(const std::vector<KX_BlenderMaterial *>& materials,
                                      const std::vector<Image *>& extraImages)
{
	if (getenv("RANGE_NO_IMAGE_PREFETCH")) {
		return;
	}
	std::vector<Image *> images = extraImages;
	std::vector<bNodeTree *> visited;
	for (KX_BlenderMaterial *kxmat : materials) {
		Material *ma = kxmat->GetBlenderMaterial();
		if (!ma) {
			continue;
		}
		for (unsigned short i = 0; i < MAX_MTEX; ++i) {
			if (ma->mtex[i] && ma->mtex[i]->tex && ma->mtex[i]->tex->type == TEX_IMAGE && ma->mtex[i]->tex->ima) {
				images.push_back(ma->mtex[i]->tex->ima);
			}
		}
		if (ma->use_nodes) {
			BL_CollectNodeImages(ma->nodetree, images, visited);
		}
	}
	BKE_image_prefetch(images.data(), (int)images.size());
}

/* Static batch: active objects flagged use_static_batch are merged into one batch group
 * (one draw per material). Only meshes that never move: a member that moves later is split
 * out by RAS_MeshUser::SetMatrix. Deformed, destructible and physics-driven objects stay out.
 * Runs after the dupli groups are instanced, so group instances (replicas) are batched too. */
/* Auto Static Batch (scene option): an unmarked object joins only when nothing can move or recolor
 * it from the file itself: no logic or components, no parent, no animation, white object color,
 * no mirroring and no material reading per-object data. A color set later splits it out.
 * A script moving it by name still works (the member is split out), it only costs the rebuild. */
/* Node tree reading per-object data the batch can't keep (one draw shares the reference object's
 * uniforms and an identity object matrix): Object Info (Random, Object/Material Index, Location)
 * or the Object output of Texture Coordinate. Billboard turns the mesh around the object origin with
 * the object matrix, which the merged array no longer has (Box Impostor cards use it). */
static bool BL_NodeTreeUsesObjectData(bNodeTree *ntree, int depth)
{
	if (!ntree || depth > 8) {
		return false;
	}
	for (bNode *node = (bNode *)ntree->nodes.first; node; node = node->next) {
		if (node->type == SH_NODE_OBJECT_INFO || node->type == SH_NODE_BILLBOARD) {
			return true;
		}
		if (node->type == NODE_GROUP && BL_NodeTreeUsesObjectData((bNodeTree *)node->id, depth + 1)) {
			return true;
		}
	}
	for (bNodeLink *link = (bNodeLink *)ntree->links.first; link; link = link->next) {
		if (link->fromnode && link->fromnode->type == SH_NODE_TEX_COORD && link->fromsock &&
		    STREQ(link->fromsock->name, "Object"))
		{
			return true;
		}
	}
	return false;
}

static bool BL_MaterialUsesObjectData(Material *ma)
{
	if (!ma) {
		return false;
	}
	if (ma->use_nodes && BL_NodeTreeUsesObjectData(ma->nodetree, 0)) {
		return true;
	}
	for (int i = 0; i < MAX_MTEX; ++i) {
		if (ma->mtex[i] && ma->mtex[i]->tex && (ma->mtex[i]->texco & TEXCO_OBJECT)) {
			return true;
		}
	}
	return false;
}

static bool BL_AutoStaticBatchCandidate(KX_GameObject *gameobj, Object *blenderobj)
{
	if (blenderobj->type != OB_MESH || gameobj->GetParent()) {
		return false;
	}
	if (blenderobj->sensors.first || blenderobj->controllers.first || blenderobj->actuators.first ||
	    blenderobj->components.first)
	{
		return false;
	}
	AnimData *adt = blenderobj->adt;
	if (adt && (adt->action || adt->drivers.first || adt->nla_tracks.first)) {
		return false;
	}
	for (int i = 0; i < 4; ++i) {
		if (blenderobj->col[i] != 1.0f) {
			return false;
		}
	}
	/* Mirrored (negative scale): the merge bakes the vertices but keeps the winding, so culled
	 * faces would flip. */
	const mt::vec3& scale = gameobj->NodeGetWorldScaling();
	if (scale.x * scale.y * scale.z < 0.0f) {
		return false;
	}
	for (int i = 1; i <= blenderobj->totcol; ++i) {
		if (BL_MaterialUsesObjectData(give_current_material(blenderobj, i))) {
			return false;
		}
		/* Alpha Blend and Alpha Sort draw back to front by object: a batch draws material by material, so a far object
		 * of the same batch would paint over a near one. */
		const Material *ma = give_current_material(blenderobj, i);
		if (ma && (ma->game.alpha_blend & (GEMAT_ALPHA | GEMAT_ALPHA_SORT))) {
			return false;
		}
	}
	return true;
}

/* Water is saved as an opaque material but drawn in the alpha pass, and needs its own object matrix
 * (waves) and planar reflector: it never batches, even with Static Batch set on the object. */
static bool BL_ObjectHasWater(Object *blenderobj)
{
	for (short i = 1; i <= blenderobj->totcol; ++i) {
		const Material *ma = give_current_material(blenderobj, i);
		if (ma && (ma->game.flag & GEMAT_WATER)) {
			return true;
		}
	}
	return false;
}

static void BL_StaticBatchObjects(EXP_ListValue<KX_GameObject> *objectlist, bool autoBatch)
{
	std::vector<KX_GameObject *> batchObjects;
	for (KX_GameObject *gameobj : objectlist) {
		Object *blenderobj = gameobj->GetBlenderObject();
		if (!blenderobj || !gameobj->GetMeshUser() || gameobj->GetDeformer() || BL_ObjectHasWater(blenderobj)) {
			continue;
		}
		if (!(blenderobj->gameflag2 & OB_STATIC_BATCH) &&
		    !(autoBatch && BL_AutoStaticBatchCandidate(gameobj, blenderobj)))
		{
			continue;
		}
		// Already merged by a previous conversion of this scene (LibLoad).
		if (gameobj->GetMeshUser()->GetBatchGroup()) {
			continue;
		}
		if (blenderobj->gameflag2 & (OB_DESTRUCTIBLE | OB_EXPLOSIVE | OB_DEFORMABLE)) {
			continue;
		}
		if (blenderobj->body_type != OB_BODY_TYPE_STATIC && blenderobj->body_type != OB_BODY_TYPE_NO_COLLISION) {
			continue;
		}
		/* Geometry Instancing materials draw through the instancing node, which takes precedence over the
		 * batching node (RAS_DisplayArrayBucket::GenerateTree): a merged array would be drawn whole once
		 * per instance (N^2 vertices). Their objects are already one draw call each material. */
		bool usesInstancing = false;
		for (int i = 1; i <= blenderobj->totcol; ++i) {
			Material *ma = give_current_material(blenderobj, i);
			if (ma && (ma->shade_flag & MA_INSTANCING)) {
				usesInstancing = true;
				break;
			}
		}
		if (usesInstancing) {
			continue;
		}
		/* A LoD switch replaces the mesh and splits the object out of the batch, rebuilding the merged
		 * arrays during the game. Objects with LoD levels keep their own draw. */
		KX_LodManager *lodManager = gameobj->GetLodManager();
		if (lodManager && lodManager->GetLevelCount() > 1) {
			continue;
		}
		batchObjects.push_back(gameobj);
	}
	if (batchObjects.size() > 1) {
		KX_BatchGroup *batchGroup = new KX_BatchGroup();
		batchGroup->MergeObjects(batchObjects);
		batchGroup->SetAutomatic(true);
		if (batchGroup->GetObjects()->Empty()) {
			delete batchGroup;
		}
		else {
			batchGroup->SetReferenceObject(batchGroup->GetObjects()->GetFront());
		}
	}
}

/* Hair particles drawn as an object (Range Engine 1.8 bamboo/tree style): place one replica of the
 * instanced object at each hair, with the same matrices the 3D View uses (object_duplilist, which also
 * applies instance_orientation). The replicas are visual only: no physics, like Range's instances. */
static void BL_InstanceHairObjectParticles(KX_Scene *kxscene, EXP_ListValue<KX_GameObject> *objectlist,
                                           unsigned int objcount)
{
	Main *bmain = G.main;
	Scene *blenderscene = kxscene->GetBlenderScene();
	if (!bmain || !blenderscene) {
		return;
	}

	/* The instanced object is often only in an inactive layer, and not every converted object is known
	 * to the logic manager: look it up in both object lists. */
	std::map<Object *, KX_GameObject *> converted;
	std::vector<KX_GameObject *> onDemand;
	for (EXP_ListValue<KX_GameObject> *list : {kxscene->GetInactiveList(), objectlist}) {
		for (KX_GameObject *gameobj : *list) {
			if (gameobj->GetBlenderObject()) {
				converted[gameobj->GetBlenderObject()] = gameobj;
			}
		}
	}

	for (unsigned int i = 0; i < objcount; ++i) {
		KX_GameObject *emitter = objectlist->GetValue(i);
		Object *ob = emitter->GetBlenderObject();
		if (!ob || BLI_listbase_is_empty(&ob->particlesystem)) {
			continue;
		}

		bool wanted = false;
		for (ParticleSystem *psys = (ParticleSystem *)ob->particlesystem.first; psys; psys = psys->next) {
			ParticleSettings *part = psys->part;
			if (part && part->type == PART_HAIR && part->ren_as == PART_DRAW_OB && part->dup_ob) {
				wanted = true;
				if (!(psys->flag & PSYS_HAIR_DONE) || !psys->pathcache) {
					CM_Warning("object \"" << ob->id.name + 2 << "\": hair \"" << part->id.name + 2
					           << "\" has no evaluated hair paths, its object instances are left out");
				}
			}
		}
		if (!wanted) {
			continue;
		}
		/* Many overlapping leaves: the pre-pass keeps the lit shader to the front one (Range 1.8 speed). */
		kxscene->SetAutoDepthPrepass(true);

		ListBase *duplis = object_duplilist(bmain, bmain->eval_ctx, blenderscene, ob);
		if (!duplis) {
			continue;
		}

		std::map<Object *, unsigned int> counts;
		for (DupliObject *dob = (DupliObject *)duplis->first; dob; dob = dob->next) {
			ParticleSystem *psys = dob->particle_system;
			if (!psys || !psys->part || psys->part->type != PART_HAIR || psys->part->ren_as != PART_DRAW_OB) {
				continue;
			}
			auto found = converted.find(dob->ob);
			if (found == converted.end()) {
				/* Left out at load (Load Mode On Demand), as Range files usually keep the instanced
				 * model: convert it for the instances, then hide it below, since in Range only the
				 * instances show. */
				KX_GameObject *gameobj = nullptr;
				if (!(dob->ob->gameflag & OB_TASK_EDITOR_ONLY)) {
					std::string error;
					gameobj = KX_GetActiveEngine()->GetConverter()->ConvertSceneObject(
					        kxscene, dob->ob->id.name + 2, true, error);
					if (!gameobj) {
						CM_Warning("hair instances of \"" << dob->ob->id.name + 2 << "\" left out: " << error);
					}
				}
				found = converted.emplace(dob->ob, gameobj).first;
				if (gameobj) {
					onDemand.push_back(gameobj);
				}
			}
			KX_GameObject *original = found->second;
			if (!original || !original->GetNode()) {
				continue;
			}

			KX_GameObject *replica = kxscene->AddReplicaObject(original, nullptr, 0.0f);
			float loc[3], rot[3][3], size[3];
			mat4_to_loc_rot_size(loc, rot, size, dob->mat);
			replica->NodeSetLocalPosition(mt::vec3(loc));
			replica->NodeSetLocalOrientation(mt::mat3(rot));
			replica->NodeSetLocalScale(mt::vec3(size));
			replica->GetNode()->UpdateWorldData();
			replica->UpdateBounds(true);
			replica->SuspendPhysics(true);
			replica->SetLayer(emitter->GetLayer());
			// AddReplicaObject returns an extra reference, the scene keeps its own.
			replica->Release();
			counts[dob->ob]++;
		}
		free_object_duplilist(duplis);

		for (const auto& item : counts) {
			CM_Message("[Load] object \"" << ob->id.name + 2 << "\": " << item.second << " hair instances of \""
			         << item.first->id.name + 2 << "\"");
		}
	}

	// Models converted only for the instances stay out of sight and out of the physics world.
	for (KX_GameObject *gameobj : onDemand) {
		gameobj->SetVisible(false, true);
		gameobj->SuspendPhysics(true);
	}
}

/* Hair drawn as a path with the Grass option (Range Engine 1.8 grass): one tapered ribbon per hair, facing a
 * random direction, with the particle material. The hair cache is in world space. Ribbons are grouped in
 * square cells so each cell is culled on its own. Visual only, like the object instances above. */
static void BL_BuildHairGrass(KX_Scene *kxscene, BL_SceneConverter& converter, EXP_ListValue<KX_GameObject> *objectlist,
                              unsigned int objcount)
{
	const float cellSize = 32.0f;

	for (unsigned int i = 0; i < objcount; ++i) {
		KX_GameObject *emitter = objectlist->GetValue(i);
		Object *ob = emitter->GetBlenderObject();
		if (!ob || BLI_listbase_is_empty(&ob->particlesystem)) {
			continue;
		}

		for (ParticleSystem *psys = (ParticleSystem *)ob->particlesystem.first; psys; psys = psys->next) {
			ParticleSettings *part = psys->part;
			if (!part || part->type != PART_HAIR || part->ren_as != PART_DRAW_PATH || !part->grass_shader) {
				continue;
			}
			if (!psys->pathcache && !psys->childcache) {
				CM_Warning("object \"" << ob->id.name + 2 << "\": grass \"" << part->id.name + 2
				           << "\" has no evaluated hair paths, it is left out");
				continue;
			}

			/* Range's grass shader ignores the emitter material (the demo Terrain has only its ground material):
			 * one shared material, colored by the blade vertex colors, two sided. */
			static Material grassMaterial;
			static bool grassMaterialReady = false;
			if (!grassMaterialReady) {
				grassMaterial = defmaterial;
				BLI_strncpy(grassMaterial.id.name, "MARangeGrass", sizeof(grassMaterial.id.name));
				grassMaterial.r = grassMaterial.g = grassMaterial.b = 1.0f;
				grassMaterial.spec = 0.05f;
				grassMaterial.mode |= MA_VERTEXCOLP;
				grassMaterial.game.flag &= ~GEMAT_BACKCULL;
				grassMaterialReady = true;
			}
			Material *ma = &grassMaterial;
			RAS_MaterialBucket *bucket = BL_ConvertMaterial(ma, kxscene, converter);
			const bool twoSided = bucket->GetMaterial()->IsTwoSided();

			RAS_Mesh::LayersInfo layersInfo;
			layersInfo.activeUv = 0;
			layersInfo.activeColor = 0;
			layersInfo.uvLayers.push_back({0, "UVMap"});
			layersInfo.colorLayers.push_back({0, "Col"});
			RAS_DisplayArray::Format format;
			format.uvSize = 1;
			format.colorSize = 1;
			format.hasTessData = GPU_material_wants_tessellation(ma);

			/* LOD (grass_lod_start/end): full grass up to start, half of the blades from start, a fifth from
			 * halfway to end, nothing past end. Each blade draws its random share in the lighter levels. */
			const bool useLod = part->grass_lod_end > 0.0f;
			const int lodLevels = useLod ? 3 : 1;
			const float lodStart = max_ff(part->grass_lod_start, 0.0f);
			const float lodEnd = max_ff(part->grass_lod_end, lodStart + 1.0f);
			const float lodDistance[3] = {0.0f, lodStart, 0.5f * (lodStart + lodEnd)};
			const float lodFraction[3] = {1.0f, 0.5f, 0.2f};
			struct Cell {
				RAS_DisplayArray *arrays[3] = {nullptr, nullptr, nullptr};
				unsigned int vertices[3] = {0, 0, 0};
				mt::vec3 rootSum = mt::zero3;
				unsigned int roots = 0;
			};
			std::map<std::pair<int, int>, Cell> cells;
			unsigned int blades = 0;

			const unsigned int total[2] = {(unsigned int)max_ii(psys->totcached, 0), (unsigned int)max_ii(psys->totchildcache, 0)};
			ParticleCacheKey **caches[2] = {psys->pathcache, psys->childcache};
			for (int which = 0; which < 2; ++which) {
				for (unsigned int a = 0; caches[which] && a < total[which]; ++a) {
					const ParticleCacheKey *keys = caches[which][a];
					if (!keys || keys->segments < 1) {
						continue;
					}
					const int count = keys->segments + 1;
					float length = 0.0f;
					for (int k = 1; k < count; ++k) {
						length += len_v3v3(keys[k].co, keys[k - 1].co);
					}
					if (length <= 1e-6f) {
						continue;
					}

					const std::pair<int, int> key((int)floorf(keys[0].co[0] / cellSize), (int)floorf(keys[0].co[1] / cellSize));
					Cell& cell = cells[key];
					for (int l = 0; l < lodLevels; ++l) {
						if (!cell.arrays[l]) {
							cell.arrays[l] = new RAS_DisplayArray(RAS_DisplayArray::TRIANGLES, format);
						}
					}
					cell.rootSum += mt::vec3(keys[0].co);
					++cell.roots;

					// A fixed hash of the hair index: each tuft gets its own blade directions, lean and shade.
					unsigned int seed = (a + 1 + 7919u * which) * 2654435761u;
					auto rnd = [&seed]() {
						seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
						return (float)(seed & 0xFFFFFF) / 16777216.0f;
					};

					// A few tufts bloom (Range 1.8 grass). Own hash, so the blades stay where they are.
					const bool blooms = ((((a + 1 + 7919u * which) * 2246822519u) >> 8) % 100u) < 5u;

					const int tuft = 5;
					for (int b = 0; b < tuft; ++b) {
						const float angle = rnd() * 6.2831853f;
						const mt::vec3 across(cosf(angle), sinf(angle), 0.0f);
						const float leanAngle = rnd() * 6.2831853f;
						const mt::vec3 lean(cosf(leanAngle), sinf(leanAngle), 0.0f);
						const float leanAmount = (0.15f + 0.35f * rnd()) * length;
						const float height = 0.6f + 0.4f * rnd();
						const float spread = 0.05f * length;
						const mt::vec3 offset(spread * (rnd() * 2.0f - 1.0f), spread * (rnd() * 2.0f - 1.0f), 0.0f);
						const float halfWidth = 0.5f * 0.035f * length;
						const float shade = 0.8f + 0.4f * rnd();
						const float keep = rnd();

						for (int l = 0; l < lodLevels && keep < lodFraction[l]; ++l) {
						RAS_DisplayArray *array = cell.arrays[l];
						unsigned int& vertices = cell.vertices[l];
						const unsigned int first = vertices;
						float along = 0.0f;
						for (int k = 0; k < count; ++k) {
							if (k > 0) {
								along += len_v3v3(keys[k].co, keys[k - 1].co);
							}
							const float v = along / length;
							const float width = halfWidth * (1.0f - v);
							const mt::vec3 root(keys[0].co);
							// The hair path, shortened per blade, bent outwards towards the tip.
							const mt::vec3 center = root + offset + (mt::vec3(keys[k].co) - root) * height + lean * (leanAmount * v * v);
							const mt::vec3 normal = (mt::axisZ3 * 0.8f + lean * 0.2f).SafeNormalized(mt::axisZ3);
							// Dark at the root, light at the tip.
							const float green[3] = {0.10f + 0.35f * v, 0.22f + 0.55f * v, 0.03f + 0.10f * v};
							const unsigned char rgba[4] = {
								(unsigned char)(255.0f * min_ff(1.0f, green[0] * shade)),
								(unsigned char)(255.0f * min_ff(1.0f, green[1] * shade)),
								(unsigned char)(255.0f * min_ff(1.0f, green[2] * shade)), 255};
							unsigned int color;
							memcpy(&color, rgba, sizeof(color));
							for (int side = 0; side < 2; ++side) {
								const mt::vec3 pos = center + across * (side ? width : -width);
								mt::vec2_packed uvs[RAS_Texture::MaxUnits];
								for (unsigned short u = 0; u < RAS_Texture::MaxUnits; ++u) {
									uvs[u] = mt::vec2_packed(mt::vec2((float)side, v));
								}
								unsigned int colors[RAS_Texture::MaxUnits];
								std::fill(colors, colors + RAS_Texture::MaxUnits, color);
								array->AddVertex(mt::vec3_packed(pos), mt::vec3_packed(normal),
								                 mt::vec4_packed(mt::vec4(across.x, across.y, across.z, 1.0f)), uvs, colors,
								                 vertices, 0, mt::vec4_packed(mt::zero4), mt::vec4_packed(mt::zero4));
								if (format.hasTessData) {
									array->SetTessDir(vertices, mt::vec3_packed(normal));
								}
								++vertices;
							}
						}
						for (int k = 0; k + 1 < count; ++k) {
							const unsigned int v0 = first + 2 * k;
							const unsigned int quad[6] = {v0, v0 + 1, v0 + 3, v0, v0 + 3, v0 + 2};
							for (unsigned int v : quad) {
								array->AddPrimitiveIndex(v);
								array->AddTriangleIndex(v);
							}
							if (!twoSided) {
								const unsigned int back[6] = {v0, v0 + 3, v0 + 1, v0, v0 + 2, v0 + 3};
								for (unsigned int v : back) {
									array->AddPrimitiveIndex(v);
									array->AddTriangleIndex(v);
								}
							}
						}
						// Small red flowers on the tips of the first blades: three crossed diamonds, seen from any side.
						if (blooms && b < 3) {
							const mt::vec3 root(keys[0].co);
							const mt::vec3 tip = root + offset + (mt::vec3(keys[count - 1].co) - root) * height + lean * leanAmount;
							const mt::vec3 side(-across.y, across.x, 0.0f);
							const float radius = 0.022f * length;
							const mt::vec3 up = mt::axisZ3;
							const mt::vec3 planes[3][2] = {{across, side}, {across, up}, {side, up}};
							const unsigned char rgba[4] = {(unsigned char)(255.0f * min_ff(1.0f, 0.75f * shade)), 12, 8, 255};
							unsigned int colors[RAS_Texture::MaxUnits];
							unsigned int color;
							memcpy(&color, rgba, sizeof(color));
							std::fill(colors, colors + RAS_Texture::MaxUnits, color);
							mt::vec2_packed uvs[RAS_Texture::MaxUnits];
							std::fill(uvs, uvs + RAS_Texture::MaxUnits, mt::vec2_packed(mt::vec2(0.5f, 1.0f)));
							for (const auto& plane : planes) {
								const unsigned int base = vertices;
								const mt::vec3 corners[4] = {tip - plane[0] * radius, tip - plane[1] * radius,
								                             tip + plane[0] * radius, tip + plane[1] * radius};
								for (const mt::vec3& pos : corners) {
									array->AddVertex(mt::vec3_packed(pos), mt::vec3_packed(mt::axisZ3),
									                 mt::vec4_packed(mt::vec4(across.x, across.y, across.z, 1.0f)), uvs, colors,
									                 vertices, 0, mt::vec4_packed(mt::zero4), mt::vec4_packed(mt::zero4));
									if (format.hasTessData) {
										array->SetTessDir(vertices, mt::vec3_packed(mt::axisZ3));
									}
									++vertices;
								}
								const unsigned int faces[12] = {0, 1, 2, 0, 2, 3, 0, 2, 1, 0, 3, 2};
								for (int f = 0; f < (twoSided ? 6 : 12); ++f) {
									array->AddPrimitiveIndex(base + faces[f]);
									array->AddTriangleIndex(base + faces[f]);
								}
							}
						}
						}
						++blades;
					}
				}
			}

			for (auto& item : cells) {
				Cell& cell = item.second;
				std::vector<std::pair<float, KX_Mesh *> > lodMeshes;
				for (int l = 0; l < lodLevels; ++l) {
					KX_Mesh *mesh = new KX_Mesh(kxscene, "Grass", layersInfo);
					mesh->AddMaterial(bucket, 0, cell.arrays[l]);
					mesh->EndConversion(kxscene->GetBoundingBoxManager());
					KX_GetActiveEngine()->GetConverter()->RegisterMesh(kxscene, mesh);
					lodMeshes.emplace_back(lodDistance[l], mesh);
				}

				KX_GameObject *cellobj = kxscene->AddReplicaObject(emitter, nullptr, 0.0f);
				cellobj->ReplaceMesh(lodMeshes.front().second, true, false);
				/* The emitter's own LoD levels do not apply; the grass levels are measured from the middle of the
				 * cell's hair roots, as the object itself sits at the world origin. */
				KX_LodManager *lodManager = useLod ?
				        new KX_LodManager(lodMeshes, lodEnd, cell.rootSum / (float)max_ii(cell.roots, 1)) : nullptr;
				cellobj->SetLodManager(lodManager);
				if (lodManager) {
					lodManager->Release();
				}
				// The ribbons are in world space.
				cellobj->NodeSetLocalPosition(mt::zero3);
				cellobj->NodeSetLocalOrientation(mt::mat3::Identity());
				cellobj->NodeSetLocalScale(mt::one3);
				cellobj->GetNode()->UpdateWorldData();
				cellobj->SuspendPhysics(true);
				cellobj->UpdateBounds(true);
				cellobj->Release();
			}
			CM_Message("[Load] object \"" << ob->id.name + 2 << "\": " << blades << " grass blades of \"" << part->id.name + 2
			           << "\" in " << cells.size() << " cells");
		}
	}
}

void BL_PostConvertBlenderObjects(KX_Scene *kxscene, const BL_SceneConverter& sceneconverter)
{
	const std::vector<KX_GameObject *>& sumolist = sceneconverter.GetObjects();
	EXP_ListValue<KX_GameObject> *objectlist = kxscene->GetObjectList();

#ifdef WITH_PYTHON

	// Convert the python components of each object.
	for (KX_GameObject *gameobj : sumolist) {
		Object *blenderobj = gameobj->GetBlenderObject();
		BL_ConvertComponentsObject(gameobj, blenderobj);
	}

	for (KX_GameObject *gameobj : objectlist) {
		if (gameobj->GetComponents()) {
			// Register object for component update.
			kxscene->GetPythonComponentManager().RegisterObject(gameobj);
		}
	}

#endif  // WITH_PYTHON
	//culling and render list stuff by kitsuy last fixed on 7-14-2025
	for (KX_GameObject *gameobj : objectlist) {
		if (gameobj->GetActivityCullingInfo().m_flags != KX_GameObject::ActivityCullingInfo::ACTIVITY_NONE) {
			kxscene->AddCullingObject(gameobj);
		}
		if (gameobj->GetVisible()) {
			kxscene->GetRenderList()->Add(CM_AddRef(gameobj));
		}
	}

	/* Bitmap atlases of the texts: decoded with the material images and kept in the image cache, with the
	 * ink of their letters. Otherwise the first frame showing the text read the PNG (146 ms, RolimaRacer menu). */
	std::vector<Curve *> atlasCurves;
	std::vector<Image *> atlasImages;
	for (KX_GameObject *gameobj : sumolist) {
		Object *blenderobj = gameobj->GetBlenderObject();
		Curve *cu = (blenderobj && blenderobj->type == OB_FONT) ? (Curve *)blenderobj->data : nullptr;
		if (cu && (cu->flag & CU_BITMAP_ATLAS) && cu->atlas_image &&
		    std::find(atlasCurves.begin(), atlasCurves.end(), cu) == atlasCurves.end())
		{
			atlasCurves.push_back(cu);
			atlasImages.push_back(cu->atlas_image);
		}
	}

	// Init textures for all materials. Their images are decoded in parallel first, the GPU upload stays serial.
	const double decodeStart = PIL_check_seconds_timer();
	BL_PrefetchMaterialImages(sceneconverter.GetMaterials(), atlasImages);
	const double uploadStart = PIL_check_seconds_timer();
	for (KX_BlenderMaterial *mat : sceneconverter.GetMaterials()) {
		mat->InitTextures();
	}
	BL_TextureDecodeTime = uploadStart - decodeStart;
	BL_TextureUploadTime = PIL_check_seconds_timer() - uploadStart;
	for (Curve *cu : atlasCurves) {
		BKE_text_atlas_ink(cu);
	}
	BKE_image_prefetch_clear();

	// Look at every material texture and ask to create realtime map.
	for (KX_GameObject *gameobj : sumolist) {
		for (KX_Mesh *mesh : gameobj->GetMeshList()) {
			for (RAS_MeshMaterial *meshmat : mesh->GetMeshMaterialList()) {
				RAS_IMaterial *mat = meshmat->GetBucket()->GetMaterial();

				for (unsigned short k = 0; k < RAS_Texture::MaxUnits; ++k) {
					RAS_Texture *tex = mat->GetTexture(k);
					if (!tex || !tex->Ok()) {
						continue;
					}

					EnvMap *env = tex->GetTex()->env;
					if (!env || env->stype != ENV_REALT) {
						continue;
					}

					KX_GameObject *viewpoint = gameobj;
					if (env->object) {
						KX_GameObject *obj = sceneconverter.FindGameObject(env->object);
						if (obj) {
							viewpoint = obj;
						}
					}

					KX_TextureRendererManager::RendererType type = tex->IsCubeMap() ? KX_TextureRendererManager::CUBE : KX_TextureRendererManager::PLANAR;
					kxscene->GetTextureRendererManager()->AddRenderer(type, tex, viewpoint);
				}
			}
		}
	}

	/* Local reflection probes for Game PBR materials: objects with a "probe" game property, whose
	 * value is the influence radius. Optional: "probe_size" (face pixels, default 256),
	 * "probe_clip_end" (default 100) and "probe_realtime" (capture every frame, default once). */
	for (KX_GameObject *gameobj : sumolist) {
		EXP_Value *radiusProp = gameobj->GetProperty("probe");
		if (!radiusProp) {
			continue;
		}

		float radius = (float)radiusProp->GetNumber();
		if (radius <= 0.0f) {
			radius = 10.0f;
		}
		EXP_Value *sizeProp = gameobj->GetProperty("probe_size");
		int size = sizeProp ? (int)sizeProp->GetNumber() : 256;
		CLAMP(size, 16, 2048);
		EXP_Value *clipProp = gameobj->GetProperty("probe_clip_end");
		const float clipEnd = (clipProp && clipProp->GetNumber() > 0.1) ? (float)clipProp->GetNumber() : 100.0f;
		EXP_Value *realtimeProp = gameobj->GetProperty("probe_realtime");
		const bool realtime = realtimeProp && realtimeProp->GetNumber() != 0.0;

		kxscene->GetTextureRendererManager()->AddProbe(gameobj, radius, size, clipEnd, realtime);
	}

	/* Probe Volume GI (docs/plano-probe-volume-gi.md): an Empty drawn as Cube with a "probe_volume"
	 * property (probe spacing in m, 0 = 4) holds a grid of diffuse probes. Optional:
	 * "probe_volume_quality" (0/1/2 or Low/Medium/High, default Medium), "probe_volume_clip_end"
	 * (default 30), "probe_volume_ignore_layers" (layer bits) and "probe_volume_freeze" (capture
	 * one cycle and stop), "probe_volume_ssgi" (SSGI strength with the camera inside, default 0.5), "probe_volume_bounce" (gain of each
	 * bounce of the grid light, 0 = direct light only, default 0.3). Moving physics, deformed meshes and "probe_volume_skip" objects stay out. */
	/* Global quality preset (ae_probe_volume_quality, written by BKE_scene_quality_preset_apply): caps the
	 * grids, -1 = off (Very Low). Absent (Custom never applied) = no cap. */
	int presetVolumeQuality = 2;
	bool hasVolumePreset = false;
	{
		IDProperty *props = kxscene->GetBlenderScene()->id.properties;
		IDProperty *prop = props ? IDP_GetPropertyFromGroup(props, "ae_probe_volume_quality") : nullptr;
		if (prop && prop->type == IDP_INT) {
			presetVolumeQuality = (std::min)(IDP_Int(prop), 2);
			hasVolumePreset = true;
		}
	}
	for (KX_GameObject *gameobj : sumolist) {
		EXP_Value *spacingProp = gameobj->GetProperty("probe_volume");
		if (!spacingProp) {
			// Light Probe Group of a Range 1.8 file: the baked grid is in an ID property of the Empty.
			Object *ob = gameobj->GetBlenderObject();
			IDProperty *props = ob ? ob->id.properties : nullptr;
			IDProperty *bake = props ? IDP_GetPropertyFromGroup(props, "_range_probe_bake") : nullptr;
			if (bake && bake->type == IDP_ARRAY && (bake->subtype == IDP_FLOAT || bake->subtype == IDP_DOUBLE) &&
			    presetVolumeQuality >= 0)
			{
				std::vector<float> data(bake->len);
				for (int i = 0; i < bake->len; i++) {
					data[i] = (bake->subtype == IDP_FLOAT) ? ((float *)IDP_Array(bake))[i] :
					          (float)((double *)IDP_Array(bake))[i];
				}
				kxscene->GetTextureRendererManager()->AddRangeProbeVolume(gameobj, data, ob->probe_exposure,
					                                                    ob->probe_sky_occlusion);
			}
			continue;
		}
		float spacing = (float)spacingProp->GetNumber();
		if (spacing <= 0.0f) {
			spacing = 4.0f;
		}
		spacing = (std::max)(spacing, 0.25f);
		if (presetVolumeQuality < 0) {
			CM_Message("probe volume \"" << gameobj->GetName() << "\": off (quality preset Very Low)");
			continue;
		}
		// Without its own quality the grid follows the preset (Medium without one).
		int quality = hasVolumePreset ? presetVolumeQuality : 1;
		if (EXP_Value *qualityProp = gameobj->GetProperty("probe_volume_quality")) {
			const std::string text = qualityProp->GetText();
			if (text == "Low" || text == "low") {
				quality = 0;
			}
			else if (text == "High" || text == "high") {
				quality = 2;
			}
			else if (text == "Medium" || text == "medium" || text == "Med") {
				quality = 1;
			}
			else {
				quality = (int)qualityProp->GetNumber();
			}
		}
		quality = (std::min)(quality, presetVolumeQuality);
		EXP_Value *clipProp = gameobj->GetProperty("probe_volume_clip_end");
		const float clipEnd = (clipProp && clipProp->GetNumber() > 0.1) ? (float)clipProp->GetNumber() : 30.0f;
		EXP_Value *layersProp = gameobj->GetProperty("probe_volume_ignore_layers");
		const int ignoreLayers = layersProp ? (int)layersProp->GetNumber() : 0;
		EXP_Value *freezeProp = gameobj->GetProperty("probe_volume_freeze");
		const bool freeze = freezeProp && freezeProp->GetNumber() != 0.0;
		EXP_Value *ssgiProp = gameobj->GetProperty("probe_volume_ssgi");
		const float ssgiWeight = ssgiProp ? (std::min)((std::max)((float)ssgiProp->GetNumber(), 0.0f), 1.0f) : 0.5f;
		EXP_Value *bounceProp = gameobj->GetProperty("probe_volume_bounce");
		// Below 1: the bounces add up to a finite light.
		const float bounce = bounceProp ? (std::min)((std::max)((float)bounceProp->GetNumber(), 0.0f), 0.95f) : 0.3f;

		kxscene->GetTextureRendererManager()->AddProbeVolume(gameobj, spacing, quality, clipEnd, ignoreLayers, freeze, ssgiWeight,
		                                                     bounce);
	}

	/* Planar Reflection material node (Shader Editor): each object whose own material has the node
	 * with Enable on gets its own KX_PlanarReflector, mirrored through that object's plane -- "this
	 * object uses its own material as a planar mirror", same association the legacy EnvMap/ENV_REALT
	 * texture slot uses by default (env->object falls back to the mesh's own object). Resolution/
	 * Clip End come straight off the node's input sockets, same spirit as the World Bloom/SSR nodes
	 * (KX_Scene.cpp) reading their sockets directly instead of going through GPU codegen. Only the
	 * node's top level in the material tree is scanned (no recursion into node groups, like Bloom/SSR). */
	for (KX_GameObject *gameobj : sumolist) {
		for (KX_Mesh *mesh : gameobj->GetMeshList()) {
			for (RAS_MeshMaterial *meshmat : mesh->GetMeshMaterialList()) {
				RAS_IMaterial *mat = meshmat->GetBucket()->GetMaterial();
				Material *ma = mat->GetBlenderMaterial();
				if (!ma) {
					continue;
				}
				// Water material with planar reflection: the mirror is the object's own XY plane.
				if (ma->game.flag & GEMAT_WATER) {
					if (ma->game.water_planar_size > 0) {
						kxscene->GetTextureRendererManager()->AddPlanarReflector(gameobj, ma->game.water_planar_size, 1000.0f);
					}
					continue;
				}
				if (!ma->use_nodes || !ma->nodetree) {
					continue;
				}

				bNode *planarNode = nullptr;
				for (bNode *node = (bNode *)ma->nodetree->nodes.first; node; node = node->next) {
					if (node->type == SH_NODE_PLANAR_REFLECTION) {
						planarNode = node;
						break;
					}
				}
				if (!planarNode) {
					continue;
				}

				bool enable = false;
				int size = 512;
				float clipEnd = 100.0f;
				for (bNodeSocket *sock = (bNodeSocket *)planarNode->inputs.first; sock; sock = sock->next) {
					if (!sock->default_value) {
						continue;
					}
					if (STREQ(sock->name, "Enable")) {
						enable = ((bNodeSocketValueBoolean *)sock->default_value)->value != 0;
					}
					else if (STREQ(sock->name, "Resolution")) {
						size = ((bNodeSocketValueInt *)sock->default_value)->value;
					}
					else if (STREQ(sock->name, "Clip End")) {
						clipEnd = ((bNodeSocketValueFloat *)sock->default_value)->value;
					}
				}

				if (!enable) {
					continue;
				}
				CLAMP(size, 16, 2048);
				if (clipEnd < 0.1f) {
					clipEnd = 100.0f;
				}

				kxscene->GetTextureRendererManager()->AddPlanarReflector(gameobj, size, clipEnd);
			}
		}
	}

	/* A node World (Game PBR) isn't readable by the materials' reflection code, which falls back to
	 * the Horizon/Zenith colors: capture its background to a cube map once at game start instead. */
	Scene *bscene = kxscene->GetBlenderScene();
	if (BKE_scene_world_uses_nodes(bscene))
	{
		kxscene->GetTextureRendererManager()->AddWorldProbe(256);
	}

	/* Instantiate dupli group, we will loop trough the object
	 * that are in active layers. Note that duplicating group
	 * has the effect of adding objects at the end of objectlist.
	 * Only loop through the first part of the list.
	 */
	const unsigned int objcount = objectlist->GetCount();
	for (unsigned int i = 0; i < objcount; ++i) {
		KX_GameObject *gameobj = objectlist->GetValue(i);
		if (gameobj->IsDupliGroup()) {
			kxscene->DupliGroupRecurse(gameobj, 0);
		}
	}

	BL_InstanceHairObjectParticles(kxscene, objectlist, objcount);
	BL_BuildHairGrass(kxscene, const_cast<BL_SceneConverter&>(sceneconverter), objectlist, objcount);

	BL_StaticBatchObjects(objectlist, (kxscene->GetBlenderScene()->gm.lodflag & SCE_AUTO_STATIC_BATCH) != 0);
}

void BL_ConvertCustomMouseCursor(KX_Scene *kxscene, Main *maggie, KX_KetsjiEngine *ketsjiEngine, const char *filepath)
{
	Scene *blenderscene = kxscene->GetBlenderScene();

	if (filepath[0] == '\0')
		return;

	Image *cursorImage = BKE_image_load_exists(maggie, filepath);
	if (cursorImage) {
		GPUTexture *m_tex = GPU_texture_from_blender(cursorImage, nullptr, RAS_Texture::GetTexture2DType(), false, 0.0, true);

		KX_KetsjiEngine::CustomMouseCursor *customCursor = new KX_KetsjiEngine::CustomMouseCursor;
		customCursor->m_tex = m_tex;
		customCursor->m_size = blenderscene->gm.cursor_size;
		customCursor->m_offset_X = blenderscene->gm.cursor_offset_x;
		customCursor->m_offset_Y = blenderscene->gm.cursor_offset_y;
		customCursor->m_mipmap = (blenderscene->gm.flag & GAME_CURSOR_USE_MIPMAP) == 0;
		customCursor->m_visible = false;

		ketsjiEngine->SetCustomMouseCursor(customCursor);
	}
}
