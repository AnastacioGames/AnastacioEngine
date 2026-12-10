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

/** \file BL_BlenderDataConversion.h
 *  \ingroup bgeconv
 */

#ifndef __BL_BLENDERDATACONVERSION_H__
#define __BL_BLENDERDATACONVERSION_H__

#include <cstdint>

#include "RAS_Mesh.h"
#include "KX_Mesh.h"
#include "KX_PhysicsEngineEnums.h"
#include "SCA_IInputDevice.h"

class RAS_Rasterizer;
class RAS_ICanvas;
class KX_KetsjiEngine;
class KX_Scene;
class BL_SceneConverter;
class BL_ActionData;
struct AnimationEvent;
struct Mesh;
struct DerivedMesh;
struct Object;
struct Main;
struct bAction;

struct BL_MeshMaterial {
	RAS_DisplayArray *array;
	RAS_MaterialBucket *bucket;
	bool visible;
	bool twoside;
	bool collider;
	bool wire;
	// Material uses the Wireframe node: triangles get their own vertices (barycentric from gl_VertexID).
	bool barycentric;
};

KX_Mesh *BL_ConvertMesh(Mesh *mesh, Object *lightobj, KX_Scene *scene, BL_SceneConverter& converter);
KX_Mesh *BL_CopyConvertedMesh(KX_Mesh *source, KX_Scene *scene, BL_SceneConverter& converter);
bool BL_MaterialUsesWireframe(const struct Material *ma);
/// Cook mode (Cook button, env ANASTACIO_COOK = output file): every scene and object is converted once.
/// Also true during the shader warm-up of an exported game (first start on a GPU/driver, see BL_SetShaderWarmUp()).
bool BL_CookAll();
/// Shader warm-up: the game is converted like Cook, one frame drawn, then restarted with the shaders cached.
/// Without .warmup files LA_Launcher keeps the start scene as the game instead (no restart).
void BL_SetShaderWarmUp(bool warmUp);
bool BL_ShaderWarmUp();
/// The object is converted with its scene: its Load Mode, or everything but editor only objects when cooking.
bool BL_ObjectConverted(const struct Object *ob);
void BL_SetLibraryConversion(bool enable);
/// Object with Load Mode "Game Library" or a child of one (local objects only).
bool BL_InGameLibrary(const struct Object *ob);
/// Game start: objects of the scenes marked Game Library (call before BL_InGameLibrary is used).
void BL_GatherSceneLibraryObjects(struct Main *bmain, const struct Scene *startScene);
void BL_ConvertDerivedMeshToArray(DerivedMesh *dm, Mesh *me, Object *blenderobj, const std::vector<BL_MeshMaterial>& mats,
                                  const RAS_Mesh::LayersInfo& layersInfo,
                                  std::vector<KX_Mesh::BitmapTextFace> *bitmapTextFaces = nullptr,
                                  bool needTangents = true, uint64_t preparedLoopHash = 0,
                                  bool optimizeDrawOrder = false);

RAS_Deformer *BL_ConvertDeformer(KX_GameObject *object, KX_Mesh *meshobj);

BL_ActionData *BL_ConvertAction(bAction *action, KX_Scene *scene, BL_SceneConverter& converter);
/// Convert all actions of a library and register them in a converter.
void BL_ConvertActions(KX_Scene *scene, Main *maggie, BL_SceneConverter& converter);

void BL_ConvertBlenderObjects(Main *maggie, KX_Scene *kxscene, KX_KetsjiEngine *ketsjiEngine, e_PhysicsEngine physics_engine,
							  RAS_Rasterizer *rendertools, RAS_ICanvas *canvas, BL_SceneConverter& sceneconverter,
                              bool alwaysUseExpandFraming, float camZoom, bool libloading);
// Non-multithreadable conversion.
void BL_PostConvertBlenderObjects(KX_Scene *kxscene, const BL_SceneConverter& sceneconverter);
/// Time of the last BL_PostConvertBlenderObjects() decoding the material images and creating their GPU textures.
extern double BL_TextureDecodeTime;
extern double BL_TextureUploadTime;
// Convert Custom Mouse Cursor (Used only what was placed in the main scene).
void BL_ConvertCustomMouseCursor(KX_Scene *kxscene, Main *maggie, KX_KetsjiEngine *ketsjiEngine, const char *filepath);

SCA_IInputDevice::SCA_EnumInputs BL_ConvertKeyCode(int key_code);

/// Sample the first spline of a curve object into points in the curve's local space.
std::vector<mt::vec3> BL_SampleCutscenePath(Object *ob);

#endif  // __BL_BLENDERDATACONVERSION_H__
