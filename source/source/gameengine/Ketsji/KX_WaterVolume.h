#pragma once

#include "mathfu.h"

class KX_Scene;
class KX_2DFilterManager;
class KX_GameObject;

/* Per scene. */
struct KX_WaterState {
	/* Set when a water material is converted: scenes without one pay nothing per frame. */
	bool hasWater = false;
	bool submerged = false;
	/* Camera of the last update: a cut to another camera is not a surfacing. */
	const void *camera = nullptr;
	float cameraPos[3] = {0.0f, 0.0f, 0.0f};
	/* Lens drops of the water last dived into, and when the camera came out of it (negative: never). */
	float lensDrops = 0.0f;
	float surfacedAt = -1.0f;
};

/* Grows the local bounds of gameobj by what its waves move the vertices, so culling keeps crests on
 * screen. Nothing without water. */
void KX_WaterPadBounds(KX_GameObject *gameobj, mt::vec3& min, mt::vec3& max);

/* World height of the water surface of gameobj at the world point (x, y), waves included. False when
 * the object has no water material or the point is off its surface. */
bool KX_WaterHeight(KX_GameObject *gameobj, float x, float y, float time, float& z);

/* Water volumes (material GEMAT_WATER + GEMAT_UNDERWATER): the box below each water mesh. Turns the
 * underwater filter on while the camera of the given view matrix is inside one, and off otherwise.
 * time is the shader clock (RAS_Rasterizer::GetTime). */
void KX_UpdateWaterVolume(KX_Scene *scene, KX_2DFilterManager *filterManager, const mt::mat4& view, float time);
