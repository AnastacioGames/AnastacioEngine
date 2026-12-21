#include "KX_WaterVolume.h"

#include "KX_2DFilterManager.h"
#include "KX_Camera.h"
#include "KX_GameObject.h"
#include "KX_Mesh.h"
#include "KX_Scene.h"
#include "RAS_2DFilter.h"
#include "RAS_2DFilterData.h"
#include "RAS_DisplayArray.h"
#include "RAS_MeshMaterial.h"

#include "CM_Message.h"

#include <algorithm>
#include <cmath>
#include <vector>

extern "C" {
#  include "DNA_material_types.h"
#  include "DNA_object_types.h"
#  include "BKE_material.h"
#  include "BKE_mesh.h"

	extern char datatoc_RAS_Underwater2DFilter_glsl[];
}

/* The four waves of water_wave() (gpu_shader_material.glsl) at the point (x, y) of the flat surface:
 * height, slope and horizontal drift. Keep in sync. */
static void KX_WaterWave(const GameSettings& game, float x, float y, float time,
                         float& height, float slope[2], float drift[2])
{
	static const float angle[4] = {0.0f, 0.6f, -0.9f, 1.7f};
	static const float kmul[4] = {1.0f, 1.7f, 2.9f, 4.3f};
	static const float amul[4] = {0.5f, 0.27f, 0.15f, 0.08f};
	float bx = game.water_wave_direction[0];
	float by = game.water_wave_direction[1];
	const float len = std::sqrt(bx * bx + by * by);
	if (len > 1e-3f) {
		bx /= len;
		by /= len;
	}
	else {
		bx = 1.0f;
		by = 0.0f;
	}
	const float chop = std::max(0.0f, std::min(game.water_wave_steepness, 1.0f)) *
	                   std::min(game.water_wave_height * 20.0f, 1.0f);
	float squash = 0.0f;
	height = 0.0f;
	slope[0] = slope[1] = 0.0f;
	drift[0] = drift[1] = 0.0f;
	for (int i = 0; i < 4; ++i) {
		const float c = std::cos(angle[i]), s = std::sin(angle[i]);
		const float dx = c * bx - s * by, dy = s * bx + c * by;
		const float k = 0.7854f * game.water_wave_width * kmul[i];
		if (k < 1e-5f) {
			continue;
		}
		const float ph = k * (dx * x + dy * y) - std::sqrt(9.8f * k) * game.water_wave_speed * time;
		const float cosph = std::cos(ph), sinph = std::sin(ph);
		slope[0] += dx * k * game.water_wave_height * amul[i] * cosph;
		slope[1] += dy * k * game.water_wave_height * amul[i] * cosph;
		height += game.water_wave_height * amul[i] * sinph;
		squash += chop * 0.25f * sinph;
		drift[0] += dx * (chop * 0.25f / k) * cosph;
		drift[1] += dy * (chop * 0.25f / k) * cosph;
	}
	const float inv = 1.0f / std::max(1.0f - squash, 0.25f);
	slope[0] *= inv;
	slope[1] *= inv;
}

/* Farthest a vertex can drift sideways: the sum of the four Gerstner radii. */
static float KX_WaterDrift(const GameSettings& game)
{
	const float chop = std::max(0.0f, std::min(game.water_wave_steepness, 1.0f)) *
	                   std::min(game.water_wave_height * 20.0f, 1.0f);
	return chop * 0.25f * (1.0f + 1.0f / 1.7f + 1.0f / 2.9f + 1.0f / 4.3f) /
	       std::max(0.7854f * game.water_wave_width, 1e-5f);
}

/* The point of the flat surface that the waves move to (x, y), as in water_rest_point(). Returns the
 * wave height there. */
static float KX_WaterRestPoint(const GameSettings& game, float x, float y, float time, float& px, float& py)
{
	float h, s[2], drift[2];
	px = x;
	py = y;
	for (int i = 0; i < 3; ++i) {
		KX_WaterWave(game, px, py, time, h, s, drift);
		px = x - drift[0];
		py = y - drift[1];
	}
	KX_WaterWave(game, px, py, time, h, s, drift);
	return h;
}

/* Unscaled local XY of the point of the object plane z = top straight below or above the world point
 * (x, y): the object may be tilted. */
static void KX_WaterLocalPoint(const mt::vec3& pos, const mt::mat3& rot, const mt::vec3& scale, float top,
                               float x, float y, float& lx, float& ly)
{
	const mt::mat3 inverse = rot.Inverse();
	mt::vec3 rel = inverse * (mt::vec3(x, y, pos.z) - pos);
	const mt::vec3 up = inverse * mt::vec3(0.0f, 0.0f, 1.0f);
	if (std::fabs(up.z) > 1e-3f) {
		rel += up * ((top * scale.z - rel.z) / up.z);
	}
	lx = rel.x / scale.x;
	ly = rel.y / scale.y;
}

/* Height and slope, at the world point (x, y), of the triangles the GPU draws: the vertices move like in
 * water_offset() and the faces between them stay flat, which misses the smooth wave by some centimeters,
 * enough to misplace the water line. Highest triangle wins. */
static bool KX_WaterMeshSurface(KX_GameObject *gameobj, const GameSettings& game, float x, float y, float time,
                                float& height, float slope[2])
{
	const mt::vec3 pos = gameobj->NodeGetWorldPosition();
	const mt::mat3 rot = gameobj->NodeGetWorldOrientation();
	const mt::vec3 scale = gameobj->NodeGetWorldScaling();

	const BoundBox *bb = BKE_mesh_boundbox_get(gameobj->GetBlenderObject());
	if (!bb || scale.x == 0.0f || scale.y == 0.0f) {
		return false;
	}

	/* Triangles are picked on the flat mesh, in local space: only the few around the rest point of
	 * (x, y) have their vertices moved. No vertex moves more than the drift, so twice the drift around
	 * the rest point covers any triangle. */
	float rx, ry;
	KX_WaterRestPoint(game, x, y, time, rx, ry);
	float qx, qy;
	KX_WaterLocalPoint(pos, rot, scale, bb->vec[6][2], rx, ry, qx, qy);
	const float margin = 2.0f * KX_WaterDrift(game);
	const float mx = margin / std::fabs(scale.x), my = margin / std::fabs(scale.y);

	bool found = false;
	for (KX_Mesh *mesh : gameobj->GetMeshList()) {
		/* Per material slot: -1 unknown, then whether it is water. */
		std::vector<signed char> isWater(mesh->GetMeshMaterialList().size(), -1);
		for (unsigned int i = 0, size = mesh->GetNumPolygons(); i < size; ++i) {
			const RAS_Mesh::PolygonInfo poly = mesh->GetPolygon(i);
			/* Only the faces of water materials move and hold water. */
			if (isWater[poly.matId] < 0) {
				Material *ma = give_current_material(gameobj->GetBlenderObject(),
				                                     mesh->GetMeshMaterial(poly.matId)->GetIndex() + 1);
				isWater[poly.matId] = (ma && (ma->game.flag & GEMAT_WATER)) ? 1 : 0;
			}
			if (!isWater[poly.matId]) {
				continue;
			}
			const mt::vec3 local[3] = {
				mt::vec3(poly.array->GetPosition(poly.indices[0])),
				mt::vec3(poly.array->GetPosition(poly.indices[1])),
				mt::vec3(poly.array->GetPosition(poly.indices[2]))};
			if (std::min(local[0].x, std::min(local[1].x, local[2].x)) - mx > qx ||
			    std::max(local[0].x, std::max(local[1].x, local[2].x)) + mx < qx ||
			    std::min(local[0].y, std::min(local[1].y, local[2].y)) - my > qy ||
			    std::max(local[0].y, std::max(local[1].y, local[2].y)) + my < qy)
			{
				continue;
			}
			mt::vec3 v[3];
			for (int j = 0; j < 3; ++j) {
				v[j] = pos + rot * mt::vec3(local[j].x * scale.x, local[j].y * scale.y, local[j].z * scale.z);
			}
			for (int j = 0; j < 3; ++j) {
				float h, s[2], drift[2];
				KX_WaterWave(game, v[j].x, v[j].y, time, h, s, drift);
				v[j] += mt::vec3(drift[0], drift[1], h);
			}
			const mt::vec3 e1 = v[1] - v[0], e2 = v[2] - v[0];
			const float det = e1.x * e2.y - e1.y * e2.x;
			if (std::fabs(det) < 1e-10f) {
				continue;
			}
			const float a = ((x - v[0].x) * e2.y - (y - v[0].y) * e2.x) / det;
			const float b = (e1.x * (y - v[0].y) - e1.y * (x - v[0].x)) / det;
			if (a < -1e-4f || b < -1e-4f || a + b > 1.0001f) {
				continue;
			}
			const float z = v[0].z + a * e1.z + b * e2.z;
			if (!found || z > height) {
				found = true;
				height = z;
				slope[0] = (e1.z * e2.y - e2.z * e1.y) / det;
				slope[1] = (e2.z * e1.x - e1.z * e2.x) / det;
			}
		}
	}
	return found;
}

void KX_WaterPadBounds(KX_GameObject *gameobj, mt::vec3& min, mt::vec3& max)
{
	Object *ob = gameobj->GetBlenderObject();
	float reach = 0.0f;
	for (short i = 1; ob && i <= ob->totcol; ++i) {
		const Material *ma = give_current_material(ob, i);
		if (ma && (ma->game.flag & GEMAT_WATER)) {
			/* Height up and down, drift sideways: a radius that holds for any rotation. */
			reach = std::max(reach, std::hypot(ma->game.water_wave_height, KX_WaterDrift(ma->game)));
		}
	}
	if (reach <= 0.0f) {
		return;
	}
	const mt::vec3 scale = gameobj->NodeGetWorldScaling();
	const mt::vec3 pad(reach / std::max(std::fabs(scale.x), 1e-3f), reach / std::max(std::fabs(scale.y), 1e-3f),
	                   reach / std::max(std::fabs(scale.z), 1e-3f));
	min -= pad;
	max += pad;
}

bool KX_WaterHeight(KX_GameObject *gameobj, float x, float y, float time, float& z)
{
	Object *ob = gameobj->GetBlenderObject();
	if (!ob || ob->type != OB_MESH) {
		return false;
	}
	Material *water = nullptr;
	for (short i = 1; i <= ob->totcol && !water; ++i) {
		Material *ma = give_current_material(ob, i);
		if (ma && (ma->game.flag & GEMAT_WATER)) {
			water = ma;
		}
	}
	const BoundBox *bb = water ? BKE_mesh_boundbox_get(ob) : nullptr;
	const mt::vec3 scale = gameobj->NodeGetWorldScaling();
	if (!bb || scale.x == 0.0f || scale.y == 0.0f || scale.z == 0.0f) {
		return false;
	}

	/* No triangles, so it is cheap to call for many floating objects. */
	float px, py;
	const float h = KX_WaterRestPoint(water->game, x, y, time, px, py);

	const mt::vec3 pos = gameobj->NodeGetWorldPosition();
	const mt::mat3 rot = gameobj->NodeGetWorldOrientation();
	float lx, ly;
	KX_WaterLocalPoint(pos, rot, scale, bb->vec[6][2], px, py, lx, ly);
	if (lx < bb->vec[0][0] || lx > bb->vec[6][0] || ly < bb->vec[0][1] || ly > bb->vec[6][1]) {
		return false;
	}
	z = (pos + rot * mt::vec3(lx * scale.x, ly * scale.y, bb->vec[6][2] * scale.z)).z + h;
	return true;
}

void KX_UpdateWaterVolume(KX_Scene *scene, KX_2DFilterManager *filterManager, const mt::mat4& view, float time)
{
	KX_WaterState& state = scene->GetWaterState();
	if (!filterManager || !state.hasWater) {
		return;
	}

	const mt::mat4 viewInverse = view.Inverse();
	const mt::vec3 camPos = viewInverse.TranslationVector3D();

	/* How far above the surface the near plane can still reach into the water. */
	KX_Camera *camera = scene->GetActiveCamera();
	const float margin = std::max(0.5f, camera ? camera->GetCameraNear() * 2.0f : 0.0f);

	bool hasWater = false;
	Material *inside = nullptr;
	float level = 0.0f, height = 0.0f;
	float slope[2] = {0.0f, 0.0f};

	for (KX_GameObject *gameobj : *scene->GetObjectList()) {
		Object *ob = gameobj->GetBlenderObject();
		if (!ob || ob->type != OB_MESH) {
			continue;
		}
		Material *water = nullptr;
		for (short i = 1; i <= ob->totcol && !water; ++i) {
			Material *ma = give_current_material(ob, i);
			if (ma && (ma->game.flag & GEMAT_WATER) && (ma->game.flag & GEMAT_UNDERWATER)) {
				water = ma;
			}
		}
		if (!water) {
			continue;
		}
		hasWater = true;
		if (!gameobj->GetVisible()) {
			continue;
		}
		const BoundBox *bb = BKE_mesh_boundbox_get(ob);
		if (!bb) {
			continue;
		}
		const mt::vec3 pos = gameobj->NodeGetWorldPosition();
		const mt::mat3 rot = gameobj->NodeGetWorldOrientation();
		const mt::vec3 scale = gameobj->NodeGetWorldScaling();
		if (scale.x == 0.0f || scale.y == 0.0f || scale.z == 0.0f) {
			continue;
		}
		const mt::vec3 rel = rot.Inverse() * (camPos - pos);
		const float local[3] = {rel.x / scale.x, rel.y / scale.y, rel.z / scale.z};
		const float top = bb->vec[6][2];
		/* The waves push the edge of the surface past the resting box. */
		const float driftx = KX_WaterDrift(water->game) / std::fabs(scale.x);
		const float drifty = KX_WaterDrift(water->game) / std::fabs(scale.y);
		if (local[0] < bb->vec[0][0] - driftx || local[0] > bb->vec[6][0] + driftx ||
		    local[1] < bb->vec[0][1] - drifty || local[1] > bb->vec[6][1] + drifty ||
		    local[2] < top - ob->water_volume_depth)
		{
			continue;
		}
		const float surface = (pos + rot * mt::vec3(local[0] * scale.x, local[1] * scale.y, top * scale.z)).z;

		/* Some margin above: the near plane can dip in before the camera does, the shader decides per pixel.
		 * The waves add at most their height, so far cameras skip the triangles. */
		if (camPos.z > surface + water->game.water_wave_height + margin) {
			continue;
		}
		float z, s[2];
		if (!KX_WaterMeshSurface(gameobj, water->game, camPos.x, camPos.y, time, z, s)) {
			/* Box without a face under the camera (hole, irregular outline): the flat level. */
			z = surface;
			s[0] = s[1] = 0.0f;
		}
		if (!inside || surface > level) {
			inside = water;
			level = surface;
			height = z;
			slope[0] = s[0];
			slope[1] = s[1];
		}
	}

	RAS_2DFilter *filter = filterManager->GetFilterPass(RAS_2DFilterManager::FILTERPASS_UNDERWATER, true);
	if (!filter) {
		if (!hasWater) {
			return;
		}
		/* Built as soon as the scene has water, so the first dive does not stall on the shader compile. */
		RAS_2DFilterData data;
		data.filterMode = RAS_2DFilterManager::FILTER_CUSTOMFILTER;
		data.filterPassIndex = RAS_2DFilterManager::FILTERPASS_UNDERWATER;
		data.gameObject = nullptr;
		data.mipmap = false;
		data.propertyNames = {};
		data.buildInFilters = {};
		data.shaderText = datatoc_RAS_Underwater2DFilter_glsl;
		filter = filterManager->AddFilter(data, true);
		if (!filter->Ok()) {
			CM_Error("Underwater effect disabled: shader creation failed");
		}
	}

	/* Lens drops: from the moment the camera itself comes out, for LENS_SECONDS. */
	static const float LENS_SECONDS = 25.0f;
	/* Neither is a teleport (respawn, camera cut by script): no dive moves this far in one frame. */
	const mt::vec3 lastPos(state.cameraPos[0], state.cameraPos[1], state.cameraPos[2]);
	const bool jumped = (camPos - lastPos).LengthSquared() > 9.0f;
	camPos.Pack(state.cameraPos);
	if (state.camera != camera || jumped) {
		state.camera = camera;
		state.submerged = false;
		state.surfacedAt = -1.0f;
	}
	const bool submerged = inside && camPos.z < height;
	if (submerged) {
		state.lensDrops = inside->game.water_lens_drops;
		state.surfacedAt = -1.0f;
	}
	else if (state.submerged) {
		state.surfacedAt = time;
	}
	state.submerged = submerged;
	/* Packed for the filter: whole centiseconds since coming out * 128 + the strength in hundredths. */
	float drops = 0.0f;
	if (!submerged && state.surfacedAt >= 0.0f && state.lensDrops > 0.0f) {
		const float elapsed = time - state.surfacedAt;
		if (elapsed < LENS_SECONDS) {
			drops = std::floor(elapsed * 100.0f) * 128.0f + std::floor(std::min(state.lensDrops, 1.0f) * 100.0f + 0.5f);
		}
	}

	/* Not && filter->Ok(): Ok() is false while disabled; a broken shader is skipped by the manager anyway. */
	filter->SetEnabled(inside != nullptr || drops > 0.0f);
	if (!inside && drops <= 0.0f) {
		return;
	}

	float *d = filter->GetBuildInFilters()->underwater_data;
	viewInverse.Pack(d);
	if (!inside) {
		/* Only drops: a surface far below the camera leaves every pixel above the water. */
		std::fill(d + 16, d + 32, 0.0f);
		d[18] = d[19] = -1e30f;
		d[25] = time;
		d[31] = drops;
		return;
	}

	const GameSettings& game = inside->game;
	d[16] = slope[0];
	d[17] = slope[1];
	d[18] = height;
	/* The highest a crest reaches: the filter only shortens rays that leave the water. */
	d[19] = level + game.water_wave_height;
	const bool custom = (game.flag & GEMAT_WATER_FOG) != 0;
	for (int i = 0; i < 3; ++i) {
		d[20 + i] = custom ? game.water_fog_color[i] : game.water_depth_color[i];
	}
	d[23] = std::max(game.water_visibility_distance, 0.1f);
	d[24] = game.water_distortion;
	d[25] = time;
	d[26] = camPos.x;
	d[27] = camPos.y;
	d[28] = game.water_caustics_strength;
	d[29] = game.water_caustics_scale;
	d[30] = game.water_dust;
	d[31] = drops;
}
