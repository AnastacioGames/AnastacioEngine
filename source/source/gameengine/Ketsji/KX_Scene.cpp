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
 * Ketsji scene. Holds references to all scene data.
 */

/** \file gameengine/Ketsji/KX_Scene.cpp
 *  \ingroup ketsji
 */


#ifdef _MSC_VER
#  pragma warning (disable:4786)
#endif

#include <algorithm>
#include <cfloat>
#include <cmath>

#include "CM_WorkCounters.h"
#include "KX_Scene.h"
#include "KX_EngineProfiler.h"
#include "KX_RainAura.h"
#include "KX_RainSurfaceMask.h"
#include "KX_RainShelterMap.h"
#include "KX_RainLightning.h"
#include "KX_AnimationEvent.h"
#include "KX_AnimationEventManager.h"
#include "KX_Globals.h"
#include "BL_Action.h"
#include "BL_ActionData.h"
#include "BLI_utildefines.h"
#include "KX_KetsjiEngine.h"
#include "KX_BlenderMaterial.h"
#include "KX_TextMaterial.h"
#include "KX_FontObject.h"
#include "RAS_IMaterial.h"
#include "EXP_ListValue.h"
#include "SCA_LogicManager.h"
#include "SCA_TimeEventManager.h"
#include "SCA_2DFilterActuator.h"
#include "KX_SteeringActuator.h"
#include "SCA_PythonController.h"
#include "KX_CollisionEventManager.h"
#include "KX_CutsceneManager.h"
#include "KX_NetworkManager.h"
#include "SCA_KeyboardManager.h"
#include "SCA_MouseManager.h"
#include "SCA_ActuatorEventManager.h"
#include "SCA_BasicEventManager.h"
#include "KX_Camera.h"
#include "KX_WorldInfo.h"
#include "KX_Speaker.h"
#include "KX_AudioManager.h"
#include "KX_NavMeshObject.h"
#include "SCA_JoystickManager.h"
#include "KX_PyMath.h"
#include "KX_Mesh.h"
#include "SCA_IScene.h"
#include "KX_LodManager.h"
#include "KX_CullingHandler.h"
#include "KX_PythonComponent.h"

#include "RAS_Rasterizer.h"
#include "RAS_ICanvas.h"
#include "RAS_2DFilter.h"
#include "RAS_2DFilterData.h"
#include "KX_2DFilterManager.h"
#include "RAS_BoundingBoxManager.h"
#include "RAS_BucketManager.h"
#include "RAS_Deformer.h"
#include "RAS_MeshUser.h"
#include "RAS_BatchGroup.h"

#include "EXP_FloatValue.h"
#include "EXP_IntValue.h"
#include "EXP_StringValue.h"
#include "SCA_IController.h"
#include "SCA_IActuator.h"
#include "SG_Node.h"
#include "SG_Controller.h"
#include "SG_Node.h"
#include "DNA_group_types.h"
#include "DNA_scene_types.h"
#include "DNA_property_types.h"
#include "DNA_object_force_types.h"
#include "DNA_python_component_types.h"
#include "BLI_listbase.h"
#include "DNA_world_types.h"
extern "C" {
#include "BKE_world.h"
#include "PIL_time.h"
}
#include "DNA_object_types.h"
#include "DNA_node_types.h"
#include "BKE_action.h"
#include "BKE_motion_record.h"
#include "BKE_scene.h" // SETLOOPER
#include "BKE_node.h" // SH_NODE_WORLD_BLOOM_FX, SH_NODE_WORLD_SSR_FX
extern "C" {
#include "BKE_idprop.h"
#include "BKE_lattice.h" // armature_deform_verts_set_threading
}
#include "GPU_material.h"
#include "GPU_extensions.h"
#include "GPU_texture.h"

#include "KX_NodeRelationships.h"

#include "KX_NetworkMessageScene.h"
#include "PHY_IPhysicsEnvironment.h"
#include "PHY_IGraphicController.h"
#include "PHY_IPhysicsController.h"
#include "PHY_ICharacter.h"
#include "BL_Converter.h"
#include "KX_LibLoadStatus.h"
#include "BL_ArmatureObject.h"
#include "KX_MotionState.h"
#include "KX_ObstacleSimulation.h"

#include "KX_Imgui.h"
#include "KX_DebugMode.h"

#ifdef WITH_PYTHON
#  include "EXP_PythonCallBack.h"
#endif

#include "KX_LightObject.h"
#include "RAS_ILightObject.h"

#include "BLI_task.h"
#include "BLI_path_util.h"
#include "BLI_fileops.h"
#include "BLI_string.h"
#ifdef WIN32
#  include "BLI_winstuff.h"
#endif

#include "CM_Message.h"
#include "CM_Trace.h"

#include <chrono>
#include <mutex>
#include <unordered_set>
#include "CM_List.h"
#include "RAS_ParticleBuffer.h"

/// Explosive > Particle Explosion: one fireball, smoke and debris burst at a world position.
struct KX_ParticleBlast {
	std::unique_ptr<RAS_ParticleBuffer> buffers[3];
	mt::vec3 position;
	float age = 0.0f;
	float life = 0.0f;
};

namespace {

/// One layer of the built-in explosion at size 1 (Medium); KX_MakeBlastLayer scales it.
struct KX_BlastLayer {
	int look;
	int count;
	float life;
	float radius;
	float speed;    // burst speed (velocity randomness)
	float up;       // extra upward speed
	float drag;
	float gravity;  // Z, a positive lift grows with the size, a fall does not
	float size, endSize;
	float color[4], endColor[4];
	short blend;
};

/// Per EXPLOSIVE_STYLE_*: core, smoke and debris layers. The colors here are the style defaults
/// (same as rna_explosive_style_colors in rna_object.c); the user's colors replace .color and tint
/// .endColor by the same ratio, so each layer keeps its own fade.
const KX_BlastLayer kBlastStyles[4][3] = {
	{ // EXPLOSIVE_STYLE_FIRE
		// Fireball: fast white-hot puffs slowed by drag, rising and cooling to red.
		{GPU_PARTICLE_LOOK_FIRE, 160, 1.1f, 0.4f, 9.0f, 1.0f, 4.5f, 2.0f, 1.4f, 2.6f,
		 {1.0f, 1.0f, 1.0f, 0.7f}, {1.0f, 1.0f, 1.0f, 0.0f}, GPU_PARTICLE_BLEND_ADDITIVE},
		// Smoke: dark billows pushed out with the blast, then drifting up and thinning.
		{GPU_PARTICLE_LOOK_SMOKE, 120, 9.0f, 0.5f, 6.0f, 0.8f, 2.5f, 0.5f, 1.2f, 4.5f,
		 {0.18f, 0.16f, 0.15f, 0.75f}, {0.4f, 0.39f, 0.38f, 0.0f}, GPU_PARTICLE_BLEND_ALPHA},
		// Debris sparks thrown far and falling.
		{GPU_PARTICLE_LOOK_SPARKLE, 220, 1.8f, 0.3f, 14.0f, 3.0f, 0.8f, -9.8f, 0.09f, 0.03f,
		 {1.0f, 0.75f, 0.3f, 1.0f}, {1.0f, 0.25f, 0.05f, 0.0f}, GPU_PARTICLE_BLEND_ADDITIVE},
	},
	{ // EXPLOSIVE_STYLE_ELECTRIC
		// Plasma flash: short, bright, blue-white.
		{GPU_PARTICLE_LOOK_FIRE, 120, 0.5f, 0.3f, 7.0f, 0.0f, 6.0f, 0.0f, 1.0f, 1.8f,
		 {0.45f, 0.7f, 1.0f, 0.8f}, {0.45f, 0.7f, 1.0f, 0.0f}, GPU_PARTICLE_BLEND_ADDITIVE},
		// Thin grey-blue smoke of burnt insulation.
		{GPU_PARTICLE_LOOK_SMOKE, 50, 6.0f, 0.3f, 3.0f, 0.5f, 3.0f, 0.4f, 0.8f, 3.0f,
		 {0.35f, 0.38f, 0.45f, 0.4f}, {0.5f, 0.52f, 0.56f, 0.0f}, GPU_PARTICLE_BLEND_ALPHA},
		// Many fast electric sparks that die quickly.
		{GPU_PARTICLE_LOOK_SPARKLE, 320, 0.9f, 0.2f, 18.0f, 1.0f, 2.5f, -4.0f, 0.07f, 0.02f,
		 {0.6f, 0.85f, 1.0f, 1.0f}, {0.3f, 0.5f, 1.0f, 0.0f}, GPU_PARTICLE_BLEND_ADDITIVE},
	},
	{ // EXPLOSIVE_STYLE_CONCRETE
		// Dust ring: dense puffs thrown sideways, stopped fast by drag.
		{GPU_PARTICLE_LOOK_SMOKE, 90, 2.0f, 0.5f, 10.0f, 0.5f, 5.0f, 0.0f, 1.0f, 3.0f,
		 {0.6f, 0.56f, 0.5f, 0.8f}, {0.65f, 0.62f, 0.58f, 0.0f}, GPU_PARTICLE_BLEND_ALPHA},
		// Big dust cloud that hangs and slowly rises.
		{GPU_PARTICLE_LOOK_SMOKE, 120, 10.0f, 0.6f, 5.0f, 0.6f, 2.0f, 0.25f, 1.5f, 6.0f,
		 {0.55f, 0.52f, 0.48f, 0.6f}, {0.62f, 0.6f, 0.57f, 0.0f}, GPU_PARTICLE_BLEND_ALPHA},
		// Chunks of debris thrown up and falling.
		{GPU_PARTICLE_LOOK_DEFAULT, 160, 2.2f, 0.3f, 12.0f, 4.0f, 0.6f, -9.8f, 0.14f, 0.1f,
		 {0.35f, 0.33f, 0.3f, 1.0f}, {0.35f, 0.33f, 0.3f, 0.0f}, GPU_PARTICLE_BLEND_ALPHA},
	},
	{ // EXPLOSIVE_STYLE_WATER
		// Foam splash: white puffs thrown up in a column and falling back.
		{GPU_PARTICLE_LOOK_SMOKE, 110, 1.6f, 0.4f, 5.0f, 7.0f, 1.5f, -6.0f, 0.8f, 2.0f,
		 {0.85f, 0.92f, 1.0f, 0.8f}, {0.9f, 0.95f, 1.0f, 0.0f}, GPU_PARTICLE_BLEND_ALPHA},
		// Mist that hangs over the water.
		{GPU_PARTICLE_LOOK_SMOKE, 80, 3.5f, 0.5f, 4.0f, 1.0f, 2.0f, 0.1f, 1.2f, 4.0f,
		 {0.8f, 0.88f, 0.95f, 0.35f}, {0.9f, 0.95f, 1.0f, 0.0f}, GPU_PARTICLE_BLEND_ALPHA},
		// Droplets thrown high, raining back down.
		{GPU_PARTICLE_LOOK_DEFAULT, 300, 2.0f, 0.3f, 7.0f, 8.0f, 0.3f, -9.8f, 0.07f, 0.05f,
		 {0.7f, 0.85f, 1.0f, 0.9f}, {0.7f, 0.85f, 1.0f, 0.0f}, GPU_PARTICLE_BLEND_ALPHA},
	},
};

/// Builds one layer. rgb (nullptr = style default) replaces the layer color; amount scales the
/// particle count, speed the burst speed and life the lifetime, all relative to the preset.
std::unique_ptr<RAS_ParticleBuffer> KX_MakeBlastLayer(const KX_BlastLayer &layer, float scale, const float *rgb,
                                                      float amount, float speed, float life)
{
	const unsigned int count = (unsigned int)(layer.count * (0.6f + 0.4f * scale) * amount);
	if (count == 0) {
		return nullptr;
	}
	std::unique_ptr<RAS_ParticleBuffer> buffer(new RAS_ParticleBuffer(count));
	if (!buffer->Create()) {
		return nullptr;
	}
	float color[4] = {layer.color[0], layer.color[1], layer.color[2], layer.color[3]};
	float endColor[4] = {layer.endColor[0], layer.endColor[1], layer.endColor[2], layer.endColor[3]};
	if (rgb) {
		for (int i = 0; i < 3; ++i) {
			const float ratio = (layer.color[i] > 0.001f) ? layer.endColor[i] / layer.color[i] : 1.0f;
			color[i] = rgb[i];
			endColor[i] = std::min(1.0f, rgb[i] * ratio);
		}
	}
	const float zero[3] = {0.0f, 0.0f, 0.0f};
	const float up[3] = {0.0f, 0.0f, 1.0f};
	const float velocity[3] = {0.0f, 0.0f, layer.up * scale * speed};
	const float gravity[3] = {0.0f, 0.0f, layer.gravity > 0.0f ? layer.gravity * scale : layer.gravity};
	buffer->SetEmitterPos(zero);
	buffer->SetEmitterRadius(layer.radius * scale);
	buffer->SetVelocityBase(velocity);
	buffer->SetVelocityRandomness(layer.speed * scale * speed);
	buffer->SetEmissionDirection(up);
	buffer->SetEmissionAngle(179.9f);  // whole sphere
	buffer->SetDrag(layer.drag);
	buffer->SetGravity(gravity);
	buffer->SetLifetime(layer.life * (0.75f + 0.25f * scale) * life);
	buffer->SetBillboardSize(layer.size * scale);
	buffer->SetEndSize(layer.endSize * scale);
	buffer->SetColor(color);
	buffer->SetEndColor(endColor);
	buffer->SetBlendMode(layer.blend);
	buffer->SetBillboardMode(GPU_PARTICLE_BILLBOARD_CAMERA_FACING);
	if (layer.look != GPU_PARTICLE_LOOK_DEFAULT) {
		buffer->SetCustomFragShader(RAS_GetBuiltinParticleLookSource(layer.look));
	}
	buffer->SetBurstMode(true);
	buffer->Burst();
	return buffer;
}

} // namespace

/* Volumetric Fog raymarch resolution divisor from World vfog_lod (0 Half, 1 Full, 2 Quarter). */
static int KX_VFogLodDivisor(const World *world)
{
	switch (world->vfog_lod) {
		case 1:
			return 1;
		case 2:
			return 4;
		default:
			return 2;
	}
}

/* A node replica inherits the scene of the original node. When the hierarchy being added comes
 * from another running scene, the whole copy belongs to the scene that is adding it. */
static KX_Scene *s_replicaTargetScene = nullptr;

static void MergeScene_LogicBrick(SCA_ILogicBrick *brick, KX_Scene *from, KX_Scene *to);

/* Final world placement of the next root replica (addObject, group instance). The physics and
 * graphic controllers of a replica read the world transform of its node when they are created:
 * without it every copy entered the physics broadphase at the same spot (world origin) and was
 * tested against all the copies made before it, before being moved (O(n) per copy). */
struct KX_ReplicaRootPlacement {
	bool set = false;
	mt::vec3 position;
	mt::mat3 orientation;
};
static KX_ReplicaRootPlacement s_replicaRootPlacement;

/* Logic bricks of a replica still point to the managers of the scene of the original. */
static void RetargetReplicaLogic(KX_GameObject *gameobj, KX_Scene *to)
{
	for (SCA_IActuator *actuator : gameobj->GetActuators()) {
		MergeScene_LogicBrick(actuator, nullptr, to);
	}
	for (SCA_ISensor *sensor : gameobj->GetSensors()) {
		MergeScene_LogicBrick(sensor, nullptr, to);
	}
	for (SCA_IController *controller : gameobj->GetControllers()) {
		MergeScene_LogicBrick(controller, nullptr, to);
	}
}

static void *KX_SceneReplicationFunc(SG_Node *node, void *gameobj, void *scene)
{
	if (s_replicaTargetScene) {
		scene = s_replicaTargetScene;
		node->SetClientInfo(scene);
	}

	KX_GameObject *replica = ((KX_Scene *)scene)->AddNodeReplicaObject(node, (KX_GameObject *)gameobj);

	if (replica) {
		replica->Release();
	}

	return (void *)replica;
}

static void *KX_SceneDestructionFunc(SG_Node *node, void *gameobj, void *scene)
{
	((KX_Scene *)scene)->RemoveNodeDestructObject((KX_GameObject *)gameobj);

	return nullptr;
}

/* World FX nodes (Shader Editor, World mode): "Bloom" and "Screen Space Reflections",
 * see node_shader_world_fx.c. They are not linked to anything (no GPU codegen), they only
 * carry input socket values read here when the scene is converted, same spirit as the
 * Weather effects below (World.cloud_coverage, World.rain_intensity, ...) read straight off
 * the World DNA. When a node is present it overrides Scene > Scene FX (scenefx_settings) for
 * that effect; with no node the Scene FX settings read above keep deciding, unchanged. */
static bNode *KX_FindWorldFxNode(bNodeTree *ntree, int nodeType)
{
	if (!ntree) {
		return nullptr;
	}
	for (bNode *node = (bNode *)ntree->nodes.first; node; node = node->next) {
		if (node->type == nodeType) {
			return node;
		}
	}
	return nullptr;
}

static bNodeSocket *KX_FindNodeInputSocket(bNode *node, const char *name)
{
	for (bNodeSocket *sock = (bNodeSocket *)node->inputs.first; sock; sock = sock->next) {
		if (STREQ(sock->name, name)) {
			return sock;
		}
	}
	return nullptr;
}

static bool KX_WorldFxSocketBool(bNode *node, const char *name, bool defaultValue)
{
	bNodeSocket *sock = KX_FindNodeInputSocket(node, name);
	return (sock && sock->default_value) ?
	       (((bNodeSocketValueBoolean *)sock->default_value)->value != 0) : defaultValue;
}

static float KX_WorldFxSocketFloat(bNode *node, const char *name, float defaultValue)
{
	bNodeSocket *sock = KX_FindNodeInputSocket(node, name);
	return (sock && sock->default_value) ?
	       ((bNodeSocketValueFloat *)sock->default_value)->value : defaultValue;
}

static int KX_WorldFxSocketInt(bNode *node, const char *name, int defaultValue)
{
	bNodeSocket *sock = KX_FindNodeInputSocket(node, name);
	return (sock && sock->default_value) ?
	       ((bNodeSocketValueInt *)sock->default_value)->value : defaultValue;
}

bool KX_Scene::KX_ScenegraphUpdateFunc(SG_Node *node, void *gameobj, void *scene)
{
	return node->Schedule(((KX_Scene *)scene)->m_sghead);
}

bool KX_Scene::KX_ScenegraphRescheduleFunc(SG_Node *node, void *gameobj, void *scene)
{
	return node->Reschedule(((KX_Scene *)scene)->m_sghead);
}

SG_Callbacks KX_Scene::m_callbacks = SG_Callbacks(
	KX_SceneReplicationFunc,
	KX_SceneDestructionFunc,
	KX_GameObject::UpdateTransformFunc,
	KX_Scene::KX_ScenegraphUpdateFunc,
	KX_Scene::KX_ScenegraphRescheduleFunc);

/// Camera passes of a new scene drawn without frustum culling, one per LoD level (0, 1, 2).
static const int firstDrawAllPasses = 3;

KX_Scene::KX_Scene(SCA_IInputDevice *inputDevice,
                   const std::string& sceneName,
                   Scene *scene,
                   RAS_ICanvas *canvas,
                   KX_NetworkMessageManager *messageManager) :
	m_keyboardmgr(nullptr),
	m_mousemgr(nullptr),
	m_destructionManager(this),
	m_physicsEnvironment(0),
	m_sceneName(sceneName),
	m_worldSun(nullptr),
	m_autoWorldSun(false),
	m_autoWorldSunMissingCameraWarned(false),
	m_autoWorldSunGroundReferenceInitialized(false),
	m_autoWorldSunInitialCameraHeight(0.0f),
	m_autoWorldSunReferenceCamera(nullptr),
	m_earthquakeBaseGravity(mt::zero3),
	m_earthquakeGravityDisplaced(false),
	m_earthquakeCameraShaking(false),
	m_activeCamera(nullptr),
	m_optimizationReferencePosition(mt::zero3),
	m_overrideCullingCamera(nullptr),
	m_lastCullingTotalObjects(0),
	m_lastCullingTestedObjects(0),
	m_lastCullingVisibleObjects(0),
	// RANGE_NO_FIRST_DRAW_ALL=1 turns it off, to compare in a trace.
	m_drawAllPasses(getenv("RANGE_NO_FIRST_DRAW_ALL") ? 0 : firstDrawAllPasses),
	m_lodWarmLevel(-1),
	m_shadowDrawAllPending(m_drawAllPasses > 0),
	m_lastLightsTotal(0),
	m_lastLightsShadowUpdated(0),
	m_lastShadowPasses(0),
	m_ueberExecutionPriority(0),
	m_suspend(false),
	m_visible(true),
	m_shadowWarmup(false),
	m_suspendedDelta(0.0),
	m_activityCulling(false),
	m_dbvtCulling(false),
	m_dbvtOcclusionRes(0),
	m_autoOcclusion(false),
	m_autoOcclusionOn(true),
	m_autoOcclusionFrame(0),
	m_autoVisibleWith(-1.0f),
	m_autoVisibleWithout(-1.0f),
	m_blenderScene(scene),
	m_previousAnimTime(0.0f),
	m_isActivedHysteresis(false),
	m_lodHysteresisValue(0),
	m_audio3d_frames(0),
	m_staticShadowCasterListDirty(false)
{

	m_objectlist = new EXP_ListValue<KX_GameObject>();
	m_parentlist = new EXP_ListValue<KX_GameObject>();
	m_lightlist = new EXP_ListValue<KX_LightObject>();
	m_inactivelist = new EXP_ListValue<KX_GameObject>();
	m_cameralist = new EXP_ListValue<KX_Camera>();
	m_fontlist = new EXP_ListValue<KX_FontObject>();
	m_speakerlist = new EXP_ListValue<KX_Speaker>();
	m_reverbAreasActive = false;
	m_renderlist = new EXP_ListValue<KX_GameObject>();

	/* Global quality preset: writes its row into the quality fields before they are read here
	 * and before the converter reads cameras, lamps and the World. Auto resolves per platform
	 * (Medium on desktop, Low on an integrated GPU and on Web/Android). Custom changes nothing. */
	BKE_scene_quality_set_integrated_gpu(GPU_device_is_integrated());
	BKE_scene_quality_preset_apply(scene, scene->scenefx_settings.quality_preset);

	SCENEFXSettings settings = scene->scenefx_settings;
	BuildInFilters filters = {
		(scene->scenefx_settings.scenefx_flag & SCENE_FX_FLAG_FXAA) ? true : false,
	};
	filters.fxaa_edge_threshold = settings.fxaa_edge_threshold;
	filters.fxaa_edge_threshold_min = settings.fxaa_edge_threshold_min;
	filters.fxaa_subpix = settings.fxaa_subpix;
	filters.fxaa_search_steps = settings.fxaa_search_steps;
	filters.useTaa = settings.use_taa != 0;
	filters.taa_sharpen = settings.taa_sharpen;
	filters.taa_upscale = settings.taa_upscale;
	filters.taa_velocity_slot = GPU_material_velocity_slot(scene);
	filters.useGrain = settings.use_grain != 0;
	filters.grain_strength = settings.grain_strength;
	filters.useVignette = (settings.vignette_flag & SCENE_VIGNETTE_USE) != 0;
	filters.vignette_size = settings.vignette_size;
	filters.vignette_radius = settings.vignette_radius;
    filters.ssgi_slot = GPU_material_ssgi_slot(scene);
    filters.useSSGI = filters.ssgi_slot != 0;
    if (filters.useSSGI) {
        auto setting = [scene](const char *name, float fallback) {
            IDProperty *prop = IDP_GetPropertyFromGroup(scene->id.properties, name);
            if (!prop) return fallback;
            float value = prop->type == IDP_FLOAT ? IDP_Float(prop) :
                prop->type == IDP_DOUBLE ? (float)IDP_Double(prop) :
                prop->type == IDP_INT ? (float)IDP_Int(prop) : fallback;
            return std::isfinite(value) ? value : fallback;
        };
        filters.ssgi_rays = (int)CLAMPIS(setting("ae_ssgi_rays", 4), 1, 16);
        filters.ssgi_steps = (int)CLAMPIS(setting("ae_ssgi_steps", 8), 2, 32);
        filters.ssgi_divisor = (int)CLAMPIS(setting("ae_ssgi_divisor", 2), 1, 4);
        filters.ssgi_denoise = (int)CLAMPIS(setting("ae_ssgi_denoise", 1), 0, 2);
        filters.ssgi_radius = CLAMPIS(setting("ae_ssgi_radius", 3), 0.01f, 100.0f);
        filters.ssgi_strength = CLAMPIS(setting("ae_ssgi_strength", 1), 0.0f, 4.0f);
        filters.ssgi_thickness = CLAMPIS(setting("ae_ssgi_thickness", 0.1f), 0.001f, 10.0f);
        filters.ssgi_display[0] = scene->view_settings.exposure;
        filters.ssgi_display[1] = scene->view_settings.gamma;
        filters.ssgi_display[2] = 0.0f;
        filters.ssgi_display[3] = BKE_scene_check_color_management_enabled(scene) ? 1.0f : 0.0f;
        if (std::string(scene->view_settings.view_transform) == "Filmic") {
            const std::string look(scene->view_settings.look);
            filters.ssgi_display[2] = look.find("Very Low Contrast") != std::string::npos ? 1.10f :
                look.find("Medium Low Contrast") != std::string::npos ? 1.45f :
                look.find("Low Contrast") != std::string::npos ? 1.30f :
                look.find("Very High Contrast") != std::string::npos ? 2.25f :
                look.find("Medium High Contrast") != std::string::npos ? 1.80f :
                look.find("High Contrast") != std::string::npos ? 2.00f : 1.60f;
        }
    }

	if (settings.bloom) {
		filters.useBloom = (scene->scenefx_settings.scenefx_flag & SCENE_FX_FLAG_BLOOM) ? true : false;
		filters.bloom_intensity = settings.bloom->intensity;
		filters.bloom_threshold = settings.bloom->threshold;
		filters.bloom_quality = settings.bloom->quality;
	}
	if (settings.tonemap) {
		filters.useTonemap = (scene->scenefx_settings.scenefx_flag & SCENE_FX_FLAG_TONEMAP) ? true : false;
		filters.tonemap_type = settings.tonemap->shadertype;
		filters.tonemap_exposure = settings.tonemap->exposure;
		filters.tonemap_gamma = settings.tonemap->gamma;
		BKE_scene_color_grade_pack(settings.tonemap, filters.color_grade);
	}

	m_useLightScattering = false;
	if (settings.scatter) {
		m_useLightScattering = (scene->scenefx_settings.scenefx_flag & SCENE_FX_FLAG_LIGHTSCATTER) ? true : false;
		filters.useLightScatter = m_useLightScattering;
		filters.scatter_lod = settings.scatter_lod;
		filters.scatter_intensity = settings.scatter->intensity;
		filters.scatter_threshold = settings.scatter->threshold;
		filters.scatter_step_size = settings.scatter->stepsize;
		filters.scatter_step_max = settings.scatter->stepmax;
	}

	/* Volumetric Lighting: the lamps are refreshed every frame (KX_RenderPipeline). */
	if (settings.volumetric && (settings.volumetric_flag & SCENE_VOLUMETRIC_USE)) {
		filters.useVolumetric = true;
	}

	if (settings.ssr) {
		filters.useSSR = (scene->scenefx_settings.scenefx_flag & SCENE_FX_FLAG_SSR) ? true : false;
		filters.ssr_lod = settings.ssr_lod;
		filters.ssr_step_max = settings.ssr->step_max;
		filters.ssr_bias = settings.ssr->bias;
		filters.ssr_max_distance = settings.ssr->max_distance;
	}

	if (settings.ssao) {
		filters.useSSAO = (scene->scenefx_settings.scenefx_flag & SCENE_FX_FLAG_SSAO) ? true : false;
		filters.ssao_samples = settings.ssao->samples;
		filters.ssao_strength = settings.ssao->factor;
		filters.ssao_distance = settings.ssao->distance_max;
		filters.ssao_attenuation = settings.ssao->attenuation;
	}

	// Native World weather (Rain/Clouds/Lens Flare), driven by World DNA/RNA settings.
	if (scene->world) {
		World *world = scene->world;

		if (world->weather_flag & WO_WEATHER_RAIN) {
			filters.useRain = true;
			filters.useRainDroplets = (world->weather_flag & WO_WEATHER_RAIN_DROPLETS) ? true : false;
			filters.useRainRipple = (world->weather_flag & WO_WEATHER_RAIN_RIPPLE) ? true : false;
			filters.rain_style = world->rain_style;
			filters.rain_intensity = world->rain_intensity;
			filters.rain_density = world->rain_density;
			filters.rain_speed = world->rain_speed;
			filters.rain_wind = world->rain_wind;
			filters.rain_darken = world->rain_darken;
			filters.rain_ripple = world->rain_ripple;
			filters.rain_ripple_distance = world->rain_ripple_distance;
			filters.rain_ripple_min_up = world->rain_ripple_min_up;
			filters.rain_ripple_normal = world->rain_ripple_normal;
			filters.rain_color[0] = world->rain_color[0];
			filters.rain_color[1] = world->rain_color[1];
			filters.rain_color[2] = world->rain_color[2];
			filters.useRainSplash = (world->weather_flag & WO_WEATHER_RAIN_SPLASH) ? true : false;
			filters.rain_streak_width = world->rain_streak_width;
			filters.rain_splash_size = world->rain_splash_size;
			filters.rain_splash_rate = world->rain_splash_rate;
			filters.rain_splash_intensity = world->rain_splash_intensity;
			filters.rain_splash_distance = world->rain_splash_distance;
			filters.rain_ripple_size = world->rain_ripple_size;
			filters.rain_ripple_rate = world->rain_ripple_rate;
			filters.rain_splash_normal = world->rain_splash_normal;
			filters.rain_splash_min_up = world->rain_splash_min_up;
			filters.useRainPuddles = (world->weather_flag & WO_WEATHER_RAIN_PUDDLES) ? true : false;
			filters.useRainPuddleSSR = (world->weather_flag & WO_WEATHER_RAIN_PUDDLE_SSR) ? true : false;
			filters.useRainRipplePuddle = (world->weather_flag & WO_WEATHER_RAIN_RIPPLE_PUDDLE) ? true : false;
			filters.useRainSplashPuddle = (world->weather_flag & WO_WEATHER_RAIN_SPLASH_PUDDLE) ? true : false;
			filters.rain_puddle_amount = world->rain_puddle_amount;
			filters.rain_puddle_size = world->rain_puddle_size;
			filters.rain_puddle_darkness = world->rain_puddle_darkness;
			filters.rain_puddle_reflection = world->rain_puddle_reflection;
			filters.rain_puddle_distance = world->rain_puddle_distance;
			filters.rain_puddle_min_up = world->rain_puddle_min_up;
			filters.rain_wet[0] = BKE_world_rain_wet_level(world, PIL_check_seconds_timer());
			filters.rain_wet[1] = world->rain_wet_darkness;
			filters.rain_wet[2] = world->rain_wet_gloss;
			filters.rain_wet[3] = world->rain_wet_distance;
			filters.rain_wet_smooth[0] = (float)world->rain_wet_smooth_steps;
			filters.rain_wet_smooth[1] = world->rain_wet_smooth_radius;
			filters.rain_wet_smooth[2] = cosf(world->rain_wet_smooth_angle);
			filters.rain_wet_smooth[3] = world->rain_wet_smooth_distance;
			filters.rain_wet_smooth_strength = world->rain_wet_smooth_strength;
		}
		/* World colors: what the puddles reflect and the SSR fallback for rays without a hit. */
		filters.rain_sky_horizon[0] = world->horr;
		filters.rain_sky_horizon[1] = world->horg;
		filters.rain_sky_horizon[2] = world->horb;
		filters.rain_sky_zenith[0] = world->zenr;
		filters.rain_sky_zenith[1] = world->zeng;
		filters.rain_sky_zenith[2] = world->zenb;

		/* Clouds, Sky Layers and Volumetric Clouds share one filter pass (RAS_Clouds2DFilter.glsl). */
		if (world->weather_flag & WO_WEATHER_CLOUDS || world->sky_layer_flag & WO_SKY_LAYERS_ENABLE ||
		    world->vcloud_flag & WO_VCLOUDS_ENABLE)
		{
			filters.useClouds = true;
			filters.cloud_coverage = world->cloud_coverage;
			filters.cloud_scale = world->cloud_scale;
			filters.cloud_speed = world->cloud_speed;
			filters.cloud_color[0] = world->cloud_color[0];
			filters.cloud_color[1] = world->cloud_color[1];
			filters.cloud_color[2] = world->cloud_color[2];
			filters.cloud_mask = ((world->weather_flag & WO_WEATHER_CLOUDS) ? 1 : 0) +
			                     ((world->sky_layer_flag & WO_SKY_LAYERS_ENABLE) ? 2 : 0) +
			                     ((world->vcloud_flag & WO_VCLOUDS_ENABLE) ? 4 : 0);
			filters.sky_layer_coverage = world->sky_layer_coverage;
			filters.sky_layer_scale = world->sky_layer_scale;
			filters.sky_layer_speed = world->sky_layer_speed;
			for (int i = 0; i < 3; ++i) {
				filters.sky_layer_color[i] = world->sky_layer_color[i];
			}
			filters.cloud_detail = world->cloud_detail;
			filters.sky_layer_detail = world->sky_layer_detail;
			filters.sky_layer_relief = world->sky_layer_relief;
			filters.vcloud_coverage = world->vcloud_coverage;
			filters.vcloud_scale = world->vcloud_scale;
			filters.vcloud_speed = world->vcloud_speed;
			filters.vcloud_altitude = world->vcloud_altitude;
			filters.vcloud_thickness = world->vcloud_thickness;
			filters.vcloud_density = world->vcloud_density;
			filters.vcloud_detail_scale = world->vcloud_detail_scale;
			filters.vcloud_silver_intensity = world->vcloud_silver_intensity;
			filters.vcloud_quality = world->vcloud_quality;
			filters.vcloud_shadow_enable = (world->vcloud_flag & WO_VCLOUDS_SHADOW_ENABLE) != 0;
			filters.vcloud_shadow_strength = world->vcloud_shadow_strength;
			for (int i = 0; i < 3; ++i) {
				filters.vcloud_color[i] = world->vcloud_color[i];
			}
		}

		/* Volumetric Fog: parameters, lamps and volumes are refreshed every frame (KX_RenderPipeline). */
		if (world->vfog_flag & WO_VFOG_ENABLE) {
			filters.useVFog = true;
		}
		filters.vfog_lod = KX_VFogLodDivisor(world);

		if (world->weather_flag & WO_WEATHER_LENSFLARE) {
			filters.useLensFlare = true;
			filters.flare_scale = world->flare_scale;
			filters.flare_intensity = world->flare_intensity;
			filters.flare_quality = (float)world->flare_quality;
		}

		/* World Bloom/SSR nodes (Shader Editor, World mode) override the Scene FX settings
		 * read above when present; see the KX_FindWorldFxNode comment. */
		if (world->use_nodes && world->nodetree) {
			if (bNode *bloomNode = KX_FindWorldFxNode(world->nodetree, SH_NODE_WORLD_BLOOM_FX)) {
				filters.useBloom = KX_WorldFxSocketBool(bloomNode, "Enable", filters.useBloom);
				filters.bloom_threshold = KX_WorldFxSocketFloat(bloomNode, "Threshold", filters.bloom_threshold);
				filters.bloom_intensity = KX_WorldFxSocketFloat(bloomNode, "Intensity", filters.bloom_intensity);
			}
			if (bNode *ssrNode = KX_FindWorldFxNode(world->nodetree, SH_NODE_WORLD_SSR_FX)) {
				filters.useSSR = KX_WorldFxSocketBool(ssrNode, "Enable", filters.useSSR);
				filters.ssr_step_max = KX_WorldFxSocketInt(ssrNode, "Max Steps", filters.ssr_step_max);
				filters.ssr_lod = KX_WorldFxSocketInt(ssrNode, "Lod", filters.ssr_lod);
				filters.ssr_bias = KX_WorldFxSocketFloat(ssrNode, "Bias", filters.ssr_bias);
				filters.ssr_max_distance = KX_WorldFxSocketFloat(ssrNode, "Max Distance", filters.ssr_max_distance);
			}
		}
	}

	m_filterManager = new KX_2DFilterManager(canvas, filters);
	m_filterManager->SetScene(this);
	m_filterManager->EnsureCompositorFilter(scene);
	m_logicmgr = new SCA_LogicManager();

	m_timemgr = new SCA_TimeEventManager(m_logicmgr);
	m_keyboardmgr = new SCA_KeyboardManager(m_logicmgr, inputDevice);
	m_mousemgr = new SCA_MouseManager(m_logicmgr, inputDevice);

	SCA_ActuatorEventManager *actmgr = new SCA_ActuatorEventManager(m_logicmgr);
	SCA_BasicEventManager *basicmgr = new SCA_BasicEventManager(m_logicmgr);

	m_logicmgr->RegisterEventManager(actmgr);
	m_logicmgr->RegisterEventManager(m_keyboardmgr);
	m_logicmgr->RegisterEventManager(m_mousemgr);
	m_logicmgr->RegisterEventManager(m_timemgr);
	m_logicmgr->RegisterEventManager(basicmgr);

	SCA_JoystickManager *joymgr = new SCA_JoystickManager(m_logicmgr);
	m_logicmgr->RegisterEventManager(joymgr);

	m_networkScene = new KX_NetworkMessageScene(messageManager);

	m_rendererManager = new KX_TextureRendererManager(this);
	m_bucketmanager = new RAS_BucketManager(KX_TextMaterial::GetSingleton());
	m_boundingBoxManager = new RAS_BoundingBoxManager();

	m_animationPoolData.scene = this;
	m_animationPool = BLI_task_pool_create(KX_GetActiveEngine()->GetTaskScheduler(), &m_animationPoolData);

	m_audio3d_update = scene->audio.audio3d_update;
	m_destructionManager.SetMaxDebris(scene->gm.max_debris);
#ifdef WITH_PYTHON
	m_attrDict = nullptr;
	m_removeCallbacks = nullptr;

	for (unsigned short i = 0; i < MAX_DRAW_CALLBACK; ++i) {
		m_drawCallbacks[i] = nullptr;
	}
#endif
}

KX_Scene::~KX_Scene()
{
	/* The release of debug properties used to be in SCA_IScene::~SCA_IScene
	 * It's still there but we remove all properties here otherwise some
	 * reference might be hanging and causing late release of objects
	 */
	RemoveAllDebugProperties();
	ClearCutsceneSpawnedObjects();
	m_cutsceneManager.reset();

	/* Undo the static batches at once: removing the members one by one moves the rest of the
	 * merged array every time (quadratic, minutes with thousands of objects). */
	for (KX_GameObject *gameobj : m_objectlist) {
		RAS_MeshUser *meshUser = gameobj->GetMeshUser();
		if (meshUser && meshUser->GetBatchGroup()) {
			meshUser->GetBatchGroup()->Destruct();
		}
	}

	while (GetRootParentList()->GetCount() > 0) {
		KX_GameObject *parentobj = GetRootParentList()->GetValue(0);
		this->RemoveObject(parentobj);
	}

	if (m_obstacleSimulation) {
		delete m_obstacleSimulation;
	}

	if (m_animationPool) {
		BLI_task_pool_free(m_animationPool);
	}

	if (m_objectlist) {
		m_objectlist->Release();
	}

	if (m_parentlist) {
		m_parentlist->Release();
	}

	if (m_inactivelist) {
		m_inactivelist->Release();
	}

	if (m_lightlist) {
		m_lightlist->Release();
	}

	if (m_cameralist) {
		m_cameralist->Release();
	}

	if (m_fontlist) {
		m_fontlist->Release();
	}

	if (m_speakerlist) {
		m_speakerlist->Release();
	}

	if (m_renderlist) {
		m_renderlist->Release();
	}

	if (m_filterManager) {
		delete m_filterManager;
	}

	if (m_logicmgr) {
		delete m_logicmgr;
	}

	if (m_physicsEnvironment) {
		delete m_physicsEnvironment;
	}

	if (m_networkScene) {
		delete m_networkScene;
	}

	if (m_rendererManager) {
		delete m_rendererManager;
	}

	if (m_bucketmanager) {
		delete m_bucketmanager;
	}

	if (m_boundingBoxManager) {
		delete m_boundingBoxManager;
	}

	if (m_worldinfo) {
		delete m_worldinfo;
	}

#ifdef WITH_PYTHON
	if (m_attrDict) {
		PyDict_Clear(m_attrDict);
		Py_CLEAR(m_attrDict);
	}

	// These may be nullptr but the macro checks.
	Py_CLEAR(m_removeCallbacks);
	for (unsigned short i = 0; i < MAX_DRAW_CALLBACK; ++i) {
		Py_CLEAR(m_drawCallbacks[i]);
	}
#endif
}

std::string KX_Scene::GetName()
{
	return m_sceneName;
}

void KX_Scene::SetName(const std::string& name)
{
	m_sceneName = name;
}

RAS_BucketManager *KX_Scene::GetBucketManager() const
{
	return m_bucketmanager;
}

KX_TextureRendererManager *KX_Scene::GetTextureRendererManager() const
{
	return m_rendererManager;
}

RAS_BoundingBoxManager *KX_Scene::GetBoundingBoxManager() const
{
	return m_boundingBoxManager;
}

EXP_ListValue<KX_GameObject> *KX_Scene::GetObjectList() const
{
	return m_objectlist;
}

EXP_ListValue<KX_GameObject> *KX_Scene::GetRootParentList() const
{
	return m_parentlist;
}

EXP_ListValue<KX_GameObject> *KX_Scene::GetInactiveList() const
{
	return m_inactivelist;
}

EXP_ListValue<KX_LightObject> *KX_Scene::GetLightList() const
{
	return m_lightlist;
}

EXP_ListValue<KX_Camera> *KX_Scene::GetCameraList() const
{
	return m_cameralist;
}

EXP_ListValue<KX_FontObject> *KX_Scene::GetFontList() const
{
	return m_fontlist;
}

EXP_ListValue<KX_Speaker> *KX_Scene::GetSpeakerList() const
{
	return m_speakerlist;
}

EXP_ListValue<KX_GameObject> *KX_Scene::GetRenderList() const
{
	return m_renderlist;
}

SCA_LogicManager *KX_Scene::GetLogicManager() const
{
	return m_logicmgr;
}

SCA_TimeEventManager *KX_Scene::GetTimeEventManager() const
{
	return m_timemgr;
}

KX_PythonComponentManager& KX_Scene::GetPythonComponentManager()
{
	return m_componentManager;
}

KX_DestructionManager& KX_Scene::GetDestructionManager()
{
	return m_destructionManager;
}

void KX_Scene::SetFramingType(const RAS_FrameSettings& frameSettings)
{
	m_frameSettings = frameSettings;
}

const RAS_FrameSettings& KX_Scene::GetFramingType() const
{
	return m_frameSettings;
}

void KX_Scene::SetWorldInfo(KX_WorldInfo *worldinfo)
{
	m_worldinfo = worldinfo;
}

KX_WorldInfo *KX_Scene::GetWorldInfo() const
{
	return m_worldinfo;
}

void KX_Scene::SetWorldSun(KX_LightObject *light)
{
	m_worldSun = light;
	if (!light) {
		m_autoWorldSun = false;
	}
}

KX_LightObject *KX_Scene::GetWorldSun() const
{
	return m_worldSun;
}

void KX_Scene::SetAutoWorldSun(bool enabled)
{
	m_autoWorldSun = enabled;
	m_autoWorldSunMissingCameraWarned = false;
	m_autoWorldSunGroundReferenceInitialized = false;
	m_autoWorldSunReferenceCamera = nullptr;
}

void KX_Scene::UpdateAutoWorldSun()
{
	if (!m_autoWorldSun || !m_worldSun) {
		return;
	}

	KX_Camera *camera = GetActiveCamera();
	if (!camera) {
		if (!m_autoWorldSunMissingCameraWarned) {
			CM_Warning("automatic World Sun in scene \"" << GetName() << "\" has no active camera; keeping its current position.");
			m_autoWorldSunMissingCameraWarned = true;
		}
		return;
	}

	m_autoWorldSunMissingCameraWarned = false;

	const mt::vec3 cameraPosition = camera->NodeGetWorldPosition();
	if (!m_autoWorldSunGroundReferenceInitialized || m_autoWorldSunReferenceCamera != camera) {
		// A camera normally starts at a fixed height above the player ground.
		// Subtracting that first height makes the reference follow terrain/player
		// elevation without needing a ray cast or a separately tagged floor.
		m_autoWorldSunInitialCameraHeight = cameraPosition.z;
		m_autoWorldSunGroundReferenceInitialized = true;
		m_autoWorldSunReferenceCamera = camera;
	}

	// Keep the shadow focus 5 m in front of the player, projected on the ground
	// plane. Camera pitch must not move this focus up into the air.
	mt::vec3 cameraForward = -camera->NodeGetWorldOrientation().GetColumn(2);
	cameraForward.z = 0.0f;
	cameraForward = cameraForward.SafeNormalized(mt::axisY3);
	mt::vec3 groundReference = cameraPosition + cameraForward * 5.0f;
	groundReference.z -= m_autoWorldSunInitialCameraHeight;

	// `sun_hour` is a World World Property, so a Property Actuator set to
	// World Property can change the time of day without a Python script.
	float hour = 12.0f;
	// `sun_direction` (degrees) turns the whole orbit plane around world Z, so
	// sunrise/sunset can happen on any heading while noon stays overhead.
	float direction = 0.0f;
	if (m_worldinfo) {
		if (EXP_Value *hourProperty = m_worldinfo->GetProperty("sun_hour")) {
			hour = static_cast<float>(hourProperty->GetNumber());
		}
		if (EXP_Value *directionProperty = m_worldinfo->GetProperty("sun_direction")) {
			direction = static_cast<float>(directionProperty->GetNumber());
		}
	}
	hour = std::fmod(hour, 24.0f);
	if (hour < 0.0f) {
		hour += 24.0f;
	}

	// Orbit around the ground reference instead of spinning the Sun in place.
	// Its local -Z is then always aimed at that reference, keeping shadows over
	// the player area at every hour.
	static const float kHourToRadians = 0.2617993877991494f; // pi / 12
	const float sunAngle = (hour - 12.0f) * kHourToRadians;
	const float directionAngle = direction * 0.017453292519943295f; // pi / 180
	const float horizontal = std::sin(sunAngle) * 10.0f;
	const mt::vec3 sunPosition = groundReference + mt::vec3(horizontal * std::sin(directionAngle),
	                                                        -horizontal * std::cos(directionAngle),
	                                                        std::cos(sunAngle) * 10.0f);
	m_worldSun->NodeSetWorldPosition(sunPosition);
	// Blender lamps illuminate along local -Z, so align local +Z away from the
	// ground reference. This leaves local -Z pointing directly at it.
	m_worldSun->AlignAxisToVect(sunPosition - groundReference, 2);
}

void KX_Scene::UpdateGameFields()
{
	if (!m_physicsEnvironment) {
		return;
	}
	std::vector<PHY_GameField> fields;
	EXP_ListValue<KX_GameObject> *objects = GetObjectList();
	// -1 marks a change made here; the count catches objects added elsewhere (conversion, camera).
	if (m_gameFieldCount != objects->GetCount()) {
		m_gameFieldCount = objects->GetCount();
		m_gameFieldObjects.clear();
		for (KX_GameObject *gameobj : *objects) {
			if (gameobj->IsGameField()) {
				m_gameFieldObjects.push_back(gameobj);
			}
		}
	}
	for (KX_GameObject *gameobj : m_gameFieldObjects) {
		const PartDeflect *pd = gameobj->GetBlenderObject()->pd;
		if ((pd->forcefield != PFIELD_FORCE && pd->forcefield != PFIELD_WIND &&
		     pd->forcefield != PFIELD_VORTEX && pd->forcefield != PFIELD_TURBULENCE) || !(pd->flag & PFIELD_DO_LOCATION)) {
			continue;
		}
		PHY_GameField f;
		f.type = pd->forcefield;
		const mt::vec3 pos = gameobj->NodeGetWorldPosition();
		const mt::vec3 z = gameobj->NodeGetWorldOrientation().GetColumn(2).Normalized();
		for (int i = 0; i < 3; i++) {
			f.position[i] = pos[i];
			f.zAxis[i] = z[i];
		}
		f.strength = pd->f_strength;
		f.flow = pd->f_flow;
		f.planar = (pd->shape == PFIELD_SHAPE_PLANE);
		f.gravitation = (pd->flag & PFIELD_GRAVITATION) != 0;
		f.falloff = pd->falloff;
		f.zdir = pd->zdir;
		f.useMin = (pd->flag & PFIELD_USEMIN) != 0;
		f.useMax = (pd->flag & PFIELD_USEMAX) != 0;
		f.useMinRad = (pd->flag & PFIELD_USEMINR) != 0;
		f.useMaxRad = (pd->flag & PFIELD_USEMAXR) != 0;
		f.minDist = pd->mindist;
		f.maxDist = pd->maxdist;
		f.power = pd->f_power;
		f.minRad = pd->minrad;
		f.maxRad = pd->maxrad;
		f.powerRad = pd->f_power_r;
		f.size = pd->f_size;
		f.seed = pd->seed;
		fields.push_back(f);
	}
	m_physicsEnvironment->SetGameFields(fields);
}

void KX_Scene::UpdateEarthquake(double curtime)
{
	World *world = m_blenderScene->world;
	const bool active = world && (world->weather_flag & WO_WEATHER_EARTHQUAKE) && world->earthquake_level > 0;

	if (!active) {
		// Only restore what the effect itself displaced: gravity set by the game must survive.
		if (m_earthquakeGravityDisplaced) {
			m_earthquakeGravityDisplaced = false;
			SetGravity(m_earthquakeBaseGravity);
		}
		if (m_earthquakeCameraShaking) {
			for (KX_Camera *camera : *GetCameraList()) {
				camera->SetEarthquakeShift(0.0f, 0.0f);
			}
			m_earthquakeCameraShaking = false;
		}
		return;
	}

	// Two summed waves per axis (different phase/frequency) read as chaotic
	// ground motion; a single sine looks mechanical.
	// Horizontal strength is a lateral gravity acceleration; it has to beat
	// friction (~mu*g) to actually move resting objects, hence the high values.
	static const float kLevelStrength[6] = {0.0f, 2.0f, 4.5f, 9.0f, 15.0f, 24.0f};
	static const float kLevelFrequency[6] = {0.0f, 3.0f, 4.0f, 5.5f, 7.0f, 8.5f};
	// Camera lens-shift amplitude (fraction of the frame) per level.
	static const float kLevelCamera[6] = {0.0f, 0.004f, 0.008f, 0.014f, 0.022f, 0.032f};

	const int level = std::min(std::max(world->earthquake_level, 0), 5);
	// Ground scale multiplies the strength (0 = value from an older file, treated as 1).
	const float groundScale = world->earthquake_scale > 0.0f ? std::min(world->earthquake_scale, 5.0f) : 1.0f;
	const float strength = kLevelStrength[level] * groundScale;
	const float frequency = kLevelFrequency[level];
	const float t = (float)curtime;

	const bool horizontal = world->earthquake_mode != WO_EARTHQUAKE_VERTICAL;
	const bool vertical = world->earthquake_mode != WO_EARTHQUAKE_HORIZONTAL;

	const float waveX = std::sin(t * frequency * 6.28318f) + 0.45f * std::sin(t * frequency * 11.7f);
	const float waveY = std::sin(t * frequency * 8.1f + 1.4f) + 0.35f * std::sin(t * frequency * 15.9f);
	const float waveZ = std::sin(t * frequency * 10.4f) + 0.4f * std::sin(t * frequency * 17.3f + 0.7f);

	const float gx = horizontal ? strength * waveX : 0.0f;
	const float gy = horizontal ? strength * waveY : 0.0f;
	// Vertical shake can pull objects off the ground when it exceeds gravity; that is intended at high levels.
	const float gz = vertical ? strength * (horizontal ? 0.35f : 0.7f) * waveZ : 0.0f;

	// setGravity only reaches ACTIVE bodies, so sleeping ones would ignore the
	// quake: wake everything first (no need to disable sleeping per object).
	PHY_IPhysicsEnvironment *physics = GetPhysicsEnvironment();
	if (physics) {
		physics->WakeAllBodies();
	}
	if (!m_earthquakeGravityDisplaced) {
		m_earthquakeBaseGravity = GetGravity();
		m_earthquakeGravityDisplaced = true;
	}
	// Written straight to physics: SetGravity() would take the shaken value as the new base.
	m_physicsEnvironment->SetGravity(m_earthquakeBaseGravity.x + gx, m_earthquakeBaseGravity.y + gy,
	                                 m_earthquakeBaseGravity.z + gz);

	// Camera tremor through the lens shift of the active camera.
	KX_Camera *camera = GetActiveCamera();
	const float cameraAmount = std::min(std::max(world->earthquake_camera, 0.0f), 2.0f);
	if (camera && cameraAmount > 0.0f) {
		const float amp = kLevelCamera[level] * cameraAmount;
		const float sx = horizontal ? 1.0f : 0.3f;
		const float sy = vertical ? 1.0f : 0.3f;
		camera->SetEarthquakeShift(amp * sx * waveX * 0.6f, amp * sy * waveZ * 0.6f);
		m_earthquakeCameraShaking = true;
	}
	else if (m_earthquakeCameraShaking) {
		for (KX_Camera *cam : *GetCameraList()) {
			cam->SetEarthquakeShift(0.0f, 0.0f);
		}
		m_earthquakeCameraShaking = false;
	}
}

void KX_Scene::Suspend()
{
	if (!m_suspend) {
		// The logic that would stop the sounds does not run while suspended (pause menu): hold them here.
		for (KX_Speaker *speaker : m_speakerlist) {
			speaker->SuspendSound();
		}
	}
	m_suspend = true;
}

void KX_Scene::Resume()
{
	if (m_suspend) {
		for (KX_Speaker *speaker : m_speakerlist) {
			speaker->ResumeSound();
		}
	}
	m_suspend = false;
}

void KX_Scene::SetActivityCulling(bool b)
{
	m_activityCulling = b;
}

bool KX_Scene::IsSuspended() const
{
	return m_suspend;
}

void KX_Scene::SetDbvtCulling(bool b)
{
	m_dbvtCulling = b;
}

bool KX_Scene::GetDbvtCulling() const
{
	return m_dbvtCulling;
}

void KX_Scene::SetDbvtOcclusionRes(int i)
{
	m_dbvtOcclusionRes = i;
}

int KX_Scene::GetDbvtOcclusionRes() const
{
	return m_dbvtOcclusionRes;
}

void KX_Scene::SetAutoOcclusion(bool autoOcclusion)
{
	m_autoOcclusion = autoOcclusion;
}

bool KX_Scene::GetAutoOcclusion() const
{
	return m_autoOcclusion;
}

bool KX_Scene::GetAutoOcclusionActive() const
{
	return !m_autoOcclusion || m_autoOcclusionOn;
}

void KX_Scene::AddObjectDebugProperties(KX_GameObject *gameobj)
{
	Object *blenderobject = gameobj->GetBlenderObject();
	if (!blenderobject) {
		return;
	}

	for (bProperty *prop = (bProperty *)blenderobject->prop.first; prop; prop = prop->next) {
		if (prop->flag & PROP_DEBUG) {
			AddDebugProperty(gameobj, prop->name);
		}
	}

	if (blenderobject->scaflag & OB_DEBUGSTATE) {
		AddDebugProperty(gameobj, "__state__");
	}
}

void KX_Scene::RemoveNodeDestructObject(KX_GameObject *gameobj)
{
	if (NewRemoveObject(gameobj)) {
		/* Object is not yet deleted because a reference is hanging somewhere.
		 * This should not happen anymore since we use proxy object for Python. */
		CM_Error("zombie object! name=" << gameobj->GetName());
		BLI_assert(false);
	}
}

SG_Node *KX_Scene::ReplicateChildNode(SG_Node *orgnode)
{
	s_replicaTargetScene = this;
	SG_Node *replica = orgnode->GetReplica();
	s_replicaTargetScene = nullptr;
	return replica;
}

KX_GameObject *KX_Scene::AddNodeReplicaObject(SG_Node *node, KX_GameObject *gameobj)
{
	/* For group duplication, limit the duplication of the hierarchy to the
	 * objects that are part of the group. */
	if (!IsObjectInGroup(gameobj)) {
		return nullptr;
	}

	const bool foreign = (gameobj->GetScene() != this);
	// Only the root node of this copy takes the placement (children keep their own nodes).
	bool placeRoot = false;
	KX_GameObject *newobj = static_cast<KX_GameObject *>(gameobj->GetReplica());
	m_map_gameobject_to_replica[gameobj] = newobj;

	// Also register 'timers' (time properties) of the replica.
	// Iterate the property list directly.
	for (const auto& pair : newobj->GetProperties()) {
		EXP_Value *prop = pair.second;

		if (prop->GetProperty("timer")) {
			m_timemgr->AddTimeProperty(prop);
		}
	}

	if (node) {
		newobj->SetNode(node);
	}
	else {
		SG_Node *rootnode = new SG_Node(newobj, this, KX_Scene::m_callbacks);

		// This fixes part of the scaling-added object bug.
		SG_Node *orgnode = gameobj->GetNode();
		rootnode->SetLocalScale(orgnode->GetLocalScale());
		if (s_replicaRootPlacement.set) {
			rootnode->SetLocalPosition(s_replicaRootPlacement.position);
			rootnode->SetLocalOrientation(s_replicaRootPlacement.orientation);
			placeRoot = true;
		}
		else {
			rootnode->SetLocalPosition(orgnode->GetLocalPosition());
			rootnode->SetLocalOrientation(orgnode->GetLocalOrientation());
		}

		// Define the relationship between this node and it's parent.
		KX_NormalParentRelation *parent_relation = new KX_NormalParentRelation();
		rootnode->SetParentRelation(parent_relation);

		newobj->SetNode(rootnode);
	}

	SG_Node *replicanode = newobj->GetNode();

	// Add the object in the obstacle simulation if needed.
	if (gameobj->GetBlenderObject()->gameflag & OB_HASOBSTACLE) {
		if (m_obstacleSimulation) {
			m_obstacleSimulation->AddObstacleForObj(newobj);
		}
		AddNavMeshObstacle(newobj);
	}
	// Build the nav mesh of the replica (ProcessReplica leaves it empty); the original keeps its own.
	if (newobj->GetGameObjectType() == SCA_IObject::OBJ_NAVMESH) {
		static_cast<KX_NavMeshObject *>(newobj)->BuildNavMesh();
	}

	// Register object for component update.
	if (gameobj->GetComponents()) {
		m_componentManager.RegisterObject(newobj);
	}

	replicanode->SetClientObject(newobj);

	// This is the list of object that are send to the graphics pipeline.
	m_objectlist->Add(CM_AddRef(newobj));
	m_gameFieldCount = -1;

	if (gameobj->GetVisible()) {
		m_renderlist->Add(CM_AddRef(newobj));
	}

	if (gameobj->GetActivityCullingInfo().m_flags != KX_GameObject::ActivityCullingInfo::ACTIVITY_NONE) {
		AddCullingObject(newobj);
	}

	switch (newobj->GetGameObjectType()) {
		case SCA_IObject::OBJ_LIGHT:
		{
			m_lightlist->Add(CM_AddRef(static_cast<KX_LightObject *>(newobj)));
			break;
		}
		case SCA_IObject::OBJ_TEXT:
		{
			m_fontlist->Add(CM_AddRef(static_cast<KX_FontObject *>(newobj)));
			break;
		}
		case SCA_IObject::OBJ_CAMERA:
		{
			m_cameralist->Add(CM_AddRef(static_cast<KX_Camera *>(newobj)));
			break;
		}
		case SCA_IObject::OBJ_ARMATURE:
		{
			AddAnimatedObject(newobj);
			break;
		}
		case SCA_IObject::OBJ_SPEAKER:
		{
			m_speakerlist->Add(CM_AddRef(static_cast<KX_Speaker *>(newobj)));
			break;
		}
	}

	// Fase I.2: replicas don't copy m_particleBuffer (it's not copyable/shareable GL state),
	// so re-derive it from the replicated object's own DNA settings, same as initial conversion.
	Object *newblenderobj = newobj->GetBlenderObject();
	if (newblenderobj && (newblenderobj->gameflag2 & OB_GPU_PARTICLES)) {
		newobj->SetupGPUParticles(newblenderobj->gpu_particles);
		AddGpuParticleObject(newobj);
	}
	if (newblenderobj && (newblenderobj->gameflag2 & OB_GPU_PARTICLES_MIX)) {
		newobj->SetupGPUParticlesMix(newblenderobj->gpu_particles_mix);
		if (!(newblenderobj->gameflag2 & OB_GPU_PARTICLES)) {
			AddGpuParticleObject(newobj);
		}
	}
	if (newblenderobj && (newblenderobj->gameflag2 & OB_GPU_PARTICLE_COLLIDER)) {
		AddGpuParticleColliderObject(newobj);
	}
	if (newblenderobj && newblenderobj->type == OB_EMPTY && (newblenderobj->gameflag2 & OB_REVERB_AREA)) {
		AddReverbAreaObject(newobj);
	}
	if (newblenderobj && newblenderobj->type == OB_EMPTY && (newblenderobj->gameflag2 & OB_LIGHTNING)) {
		AddLightningEmitter(newobj);
	}

	// Logic cannot be replicated, until the whole hierarchy is replicated.
	m_logicHierarchicalGameObjects.push_back(newobj);

	if (placeRoot) {
		s_replicaRootPlacement.set = false;
		// Controllers created below read the node world transform.
		replicanode->UpdateWorldData();
	}

	// Replicate graphic controller.
	if (gameobj->GetGraphicController()) {
		PHY_IMotionState *motionstate = new KX_MotionState(newobj->GetNode());
		PHY_IGraphicController *newctrl = gameobj->GetGraphicController()->GetReplica(motionstate);
		newctrl->SetNewClientInfo(&newobj->GetClientInfo());
		newobj->SetGraphicController(newctrl);
		if (foreign) {
			newctrl->SetPhysicsEnvironment(m_physicsEnvironment);
		}
	}

	// Replicate physics controller.
	if (gameobj->GetPhysicsController()) {
		PHY_IMotionState *motionstate = new KX_MotionState(newobj->GetNode());
		PHY_IPhysicsController *newctrl = gameobj->GetPhysicsController()->GetReplica();

		KX_GameObject *parent = newobj->GetParent();
		PHY_IPhysicsController *parentctrl = (parent) ? parent->GetPhysicsController() : nullptr;

		newctrl->SetNewClientInfo(&newobj->GetClientInfo());
		newobj->SetPhysicsController(newctrl);
		newctrl->PostProcessReplica(motionstate, parentctrl);
		// The replica was added to the physics world of the original's scene.
		if (foreign) {
			newctrl->SetPhysicsEnvironment(m_physicsEnvironment);
		}

		// Child objects must be static.
		if (parent) {
			newctrl->SuspendDynamics();
		}

		newobj->RegisterReplicaCollisionCallbacks();
	}

	// Needs the replicated physics controller for the collision callbacks.
	if (newblenderobj && (newblenderobj->gameflag2 & (OB_DESTRUCTIBLE | OB_EXPLOSIVE | OB_DEFORMABLE))) {
		m_destructionManager.RegisterObject(newobj);
	}

	return newobj;
}

void KX_Scene::StartInitSpeakers()
{
  // Start Init from KX_Speakers
  for (KX_Speaker *speaker : m_speakerlist) {
    // Don't start speakers on inactive layer.
    if ((speaker->GetLayer() & GetBlenderScene()->lay) != 0) {
      speaker->startInitPlay();
    }
  }
}

bool KX_Scene::SetObjectLifeTime(KX_GameObject *gameobj, float seconds)
{
	if (m_inactivelist->SearchValue(gameobj)) {
		return false;
	}

	const auto it = std::find(m_tempObjectList.begin(), m_tempObjectList.end(), gameobj);
	if (seconds > 0.0f) {
		if (it == m_tempObjectList.end()) {
			m_tempObjectList.push_back(gameobj);
		}
	}
	else if (it != m_tempObjectList.end()) {
		m_tempObjectList.erase(it);
	}
	gameobj->SetLifeTime(seconds > 0.0f ? seconds : 0.0f);
	return true;
}

/*
 * Before calling this method KX_Scene::ReplicateLogic(), make sure to
 * have called 'GameObject::ReParentLogic' for each object this
 * hierarchy that's because first ALL bricks must exist in the new
 * replica of the hierarchy in order to make cross-links work properly.
 *
 * It is VERY important that the order of sensors and actuators in
 * the replicated object is preserved: it is used to reconnect the logic.
 * This method is more robust then using the bricks name in case of complex
 * group replication. The replication of logic bricks is done in
 * SCA_IObject::ReParentLogic(), make sure it preserves the order of the bricks.
 */
void KX_Scene::ReplicateLogic(KX_GameObject *newobj)
{
	// Add properties to debug list, for added objects and DupliGroups.
	if (KX_GetActiveEngine()->GetFlag(KX_KetsjiEngine::AUTO_ADD_DEBUG_PROPERTIES)) {
		AddObjectDebugProperties(newobj);
	}
	// Also relink the controller to sensors/actuators.
	const SCA_ControllerList controllers = newobj->GetControllers();

	for (SCA_IController *cont : controllers) {
		cont->SetUeberExecutePriority(m_ueberExecutionPriority);
		const SCA_SensorList linkedsensors = cont->GetLinkedSensors();
		const SCA_ActuatorList linkedactuators = cont->GetLinkedActuators();

		/* Disconnect the sensors and actuators
		 * do it directly on the list at this controller is not connected to anything at this stage. */
		cont->GetLinkedSensors().clear();
		cont->GetLinkedActuators().clear();

		// Now relink each sensor.
		for (SCA_ISensor *oldsensor : linkedsensors) {
			SCA_IObject *oldsensorobj = oldsensor->GetParent();
			// The original owner of the sensor has been replicated?
			SCA_IObject *newsensorobj = m_map_gameobject_to_replica[oldsensorobj];

			if (!newsensorobj) {
				// No, then the sensor points outside the hierarchy, keep it the same.
				if (m_objectlist->SearchValue(static_cast<KX_GameObject *>(oldsensorobj))) {
					// Only replicate links that points to active objects.
					m_logicmgr->RegisterToSensor(cont, oldsensor);
				}
			}
			else {
				// Yes, then the new sensor has the same position.
				SCA_SensorList& sensorlist = oldsensorobj->GetSensors();
				SCA_SensorList::iterator sit;
				SCA_ISensor *newsensor = nullptr;
				int sensorpos;

				for (sensorpos = 0, sit = sensorlist.begin(); sit != sensorlist.end(); sit++, sensorpos++) {
					if ((*sit) == oldsensor) {
						newsensor = newsensorobj->GetSensors().at(sensorpos);
						break;
					}
				}

				BLI_assert(newsensor != nullptr);
				m_logicmgr->RegisterToSensor(cont, newsensor);
			}
		}

		// Now relink each actuator.
		for (SCA_IActuator *oldactuator : linkedactuators) {
			SCA_IObject *oldactuatorobj = oldactuator->GetParent();
			SCA_IObject *newactuatorobj = m_map_gameobject_to_replica[oldactuatorobj];

			if (!newactuatorobj) {
				// No, then the sensor points outside the hierarchy, keep it the same.
				if (m_objectlist->SearchValue(static_cast<KX_GameObject *>(oldactuatorobj))) {
					// Only replicate links that points to active objects
					m_logicmgr->RegisterToActuator(cont, oldactuator);
				}
			}
			else {
				// Yes, then the new sensor has the same position
				SCA_ActuatorList& actuatorlist = oldactuatorobj->GetActuators();
				SCA_ActuatorList::iterator ait;
				SCA_IActuator *newactuator = nullptr;
				int actuatorpos;

				for (actuatorpos = 0, ait = actuatorlist.begin(); ait != actuatorlist.end(); ait++, actuatorpos++) {
					if ((*ait) == oldactuator) {
						newactuator = newactuatorobj->GetActuators().at(actuatorpos);
						break;
					}
				}
				BLI_assert(newactuator != nullptr);
				m_logicmgr->RegisterToActuator(cont, newactuator);
				newactuator->SetUeberExecutePriority(m_ueberExecutionPriority);
			}
		}
	}
	// Ready to set initial state.
	newobj->ResetState();
}

void KX_Scene::DupliGroupRecurse(KX_GameObject *groupobj, int level)
{
	Object *blgroupobj = groupobj->GetBlenderObject();
	std::vector<KX_GameObject *> duplilist;

	if (!groupobj->GetNode() || !groupobj->IsDupliGroup() || level > MAX_DUPLI_RECUR) {
		return;
	}

	// We will add one group at a time.
	m_logicHierarchicalGameObjects.clear();
	m_map_gameobject_to_replica.clear();
	m_ueberExecutionPriority++;

	/* For groups will do something special:
	 * we will force the creation of objects to those in the group only
	 * Again, this is match what Blender is doing (it doesn't care of parent relationship)
	 */
	m_groupGameObjects.clear();

	Group *group = blgroupobj->dup_group;
	for (GroupObject *go = (GroupObject *)group->gobject.first; go; go = (GroupObject *)go->next) {
		Object *blenderobj = go->ob;
		if (blgroupobj == blenderobj) {
			// This check is also in group_duplilist().
			continue;
		}

		KX_GameObject *gameobj = (KX_GameObject *)m_logicmgr->FindGameObjByBlendObj(blenderobj);
		if (gameobj == nullptr) {
			// Group instance from the Game Library: its members were converted there with it.
			if (KX_Scene *library = KX_GetActiveEngine()->GetConverter()->GetLibraryScene()) {
				gameobj = (KX_GameObject *)library->GetLogicManager()->FindGameObjByBlendObj(blenderobj);
			}
		}
		if (gameobj == nullptr) {
			// The group instance may come from a model kept in another running scene.
			for (KX_Scene *scene : KX_GetActiveEngine()->CurrentScenes()) {
				gameobj = (KX_GameObject *)scene->GetLogicManager()->FindGameObjByBlendObj(blenderobj);
				if (gameobj) {
					break;
				}
			}
		}
		if (gameobj == nullptr) {
			/* This object has not been converted.
			 * Should not happen as dupli group are created automatically */
			continue;
		}

		if ((blenderobj->lay & group->layer) == 0) {
			// Object is not visible in the 3D view, will not be instantiated.
			continue;
		}
		m_groupGameObjects.insert(gameobj);
	}

	for (KX_GameObject *gameobj : m_groupGameObjects) {
		KX_GameObject *parent = gameobj->GetParent();
		if (parent != nullptr) {
			/* This object is not a top parent. Either it is the child of another
			 * object in the group and it will be added automatically when the parent
			 * is added. Or it is the child of an object outside the group and the group
			 * is inconsistent, skip it anyway.
			 */
			continue;
		}
		// Same placement as set below, already when the controllers are created.
		{
			const mt::vec3& scale = groupobj->NodeGetWorldScaling();
			s_replicaRootPlacement.set = true;
			s_replicaRootPlacement.position = groupobj->NodeGetWorldPosition() +
			        scale * (groupobj->NodeGetWorldOrientation() * (gameobj->NodeGetWorldPosition() - mt::vec3(group->dupli_ofs)));
			s_replicaRootPlacement.orientation = groupobj->NodeGetWorldOrientation() * gameobj->NodeGetWorldOrientation();
		}
		KX_GameObject *replica = AddNodeReplicaObject(nullptr, gameobj);
		s_replicaRootPlacement.set = false;
		// Add to 'rootparent' list (this is the list of top hierarchy objects, updated each frame).
		m_parentlist->Add(CM_AddRef(replica));

		// Recurse replication into children nodes.
		const NodeList& children = gameobj->GetNode()->GetChildren();

		replica->GetNode()->ClearSGChildren();
		for (SG_Node *orgnode : children) {
			SG_Node *childreplicanode = ReplicateChildNode(orgnode);
			if (childreplicanode) {
				replica->GetNode()->AddChild(childreplicanode);
			}
		}
		/* Don't replicate logic now: we assume that the objects in the group can have
		 * logic relationship, even outside parent relationship
		 * In order to match 3D view, the position of groupobj is used as a
		 * transformation matrix instead of the new position. This means that
		 * the group reference point is 0,0,0.
		 */

		// Get the rootnode's scale.
		const mt::vec3& newscale = groupobj->NodeGetWorldScaling();
		// Set the replica's relative scale with the rootnode's scale.
		replica->NodeSetRelativeScale(newscale);

		const mt::vec3 offset(group->dupli_ofs);
		const mt::vec3 newpos = groupobj->NodeGetWorldPosition() +
		                        newscale * (groupobj->NodeGetWorldOrientation() * (gameobj->NodeGetWorldPosition() - offset));
		replica->NodeSetLocalPosition(newpos);
		// Set the orientation after position for softbody.
		const mt::mat3 newori = groupobj->NodeGetWorldOrientation() * gameobj->NodeGetWorldOrientation();
		replica->NodeSetLocalOrientation(newori);
		// Update scenegraph for entire tree of children.
		replica->GetNode()->UpdateWorldData();
		// We can now add the graphic controller to the physic engine.
		replica->ActivateGraphicController(true);

		// Done with replica.
		replica->Release();
	}

	// Do the linking of member objects to group object for every objects.
	for (KX_GameObject *gameobj : m_logicHierarchicalGameObjects) {
		/* Set references for dupli-group
		 * groupobj holds a list of all objects, that belongs to this group. */
		groupobj->AddInstanceObjects(gameobj);
		// Every object gets the reference to its dupli-group object.
		gameobj->SetDupliGroupObject(groupobj);
	}

	/* The logic must be replicated first because we need
	 * the new logic bricks before relinking. */
	for (KX_GameObject *gameobj : m_logicHierarchicalGameObjects) {
		gameobj->ReParentLogic();
		RetargetReplicaLogic(gameobj, this);
	}

	// Relink any pointers as necessary, sort of a temporary solution.
	for (KX_GameObject *gameobj : m_logicHierarchicalGameObjects) {
		// This will also relink the actuator to objects within the hierarchy.
		gameobj->Relink(m_map_gameobject_to_replica);
		gameobj->DuplicateBitmapTextMeshes();
		gameobj->AddMeshUser();
		// Always make sure that the bounding box is valid.
		gameobj->UpdateBounds(true);
		// Add the object in the layer of the parent.
		gameobj->SetLayer(groupobj->GetLayer());
	}

	// Replicate crosslinks etc. between logic bricks.
	for (KX_GameObject *gameobj : m_logicHierarchicalGameObjects) {
		ReplicateLogic(gameobj);
	}

	// Now look if object in the hierarchy have dupli group and recurse.
	for (KX_GameObject *gameobj : m_logicHierarchicalGameObjects) {
		// Replicate all constraints.
		gameobj->ReplicateConstraints(m_physicsEnvironment, m_logicHierarchicalGameObjects);

		if (gameobj != groupobj && gameobj->IsDupliGroup()) {
			// Can't instantiate group immediately as it destroys m_logicHierarchicalGameObjects.
			duplilist.push_back(gameobj);
		}
	}

	for (KX_GameObject *gameobj : duplilist) {
		DupliGroupRecurse(gameobj, level + 1);
	}
}

bool KX_Scene::IsObjectInGroup(KX_GameObject *gameobj) const
{
	return (m_groupGameObjects.empty() || m_groupGameObjects.find(gameobj) != m_groupGameObjects.end());
}

KX_GameObject *KX_Scene::FindInactiveObjectAcrossScenes(const std::string& name)
{
	if (KX_GameObject *ob = FindInactiveObjectByName(name)) {
		return ob;
	}
	// Game Library (Load Mode "Game Library"): after this scene, before the other running ones.
	if (KX_Scene *library = KX_GetActiveEngine()->GetConverter()->GetLibraryScene()) {
		if (library != this) {
			if (KX_GameObject *ob = library->FindInactiveObjectByName(name)) {
				return ob;
			}
		}
	}
	for (KX_Scene *scene : KX_GetActiveEngine()->CurrentScenes()) {
		if (scene == this) {
			continue;
		}
		if (KX_GameObject *ob = scene->FindInactiveObjectByName(name)) {
			return ob;
		}
	}
	return nullptr;
}

KX_GameObject *KX_Scene::FindInactiveObjectByName(const std::string& name) const
{
	const auto it = m_inactiveNameIndex.find(name);
	return (it != m_inactiveNameIndex.end()) ? it->second : nullptr;
}

void KX_Scene::IndexInactiveObject(KX_GameObject *gameobj)
{
	// emplace() never overwrites an existing key, matching the "first match in list order"
	// behaviour of the old linear FindValue() scan when two inactive objects share a name.
	m_inactiveNameIndex.emplace(gameobj->GetName(), gameobj);
}

void KX_Scene::RenameObject(KX_GameObject *gameobj, const std::string& name)
{
	bool inactive = false;
	for (KX_GameObject *other : m_inactivelist) {
		if (other == gameobj) {
			inactive = true;
			break;
		}
	}

	if (!inactive) {
		gameobj->SetName(name);
		return;
	}

	// The template index is keyed by name: drop the old key before the name changes.
	UnindexInactiveObject(gameobj);
	gameobj->SetName(name);
	for (KX_GameObject *other : m_inactivelist) {
		if (other->GetName() == name) {
			m_inactiveNameIndex[name] = other;
			break;
		}
	}
}

void KX_Scene::UnindexInactiveObject(KX_GameObject *gameobj)
{
	const auto it = m_inactiveNameIndex.find(gameobj->GetName());
	if (it == m_inactiveNameIndex.end() || it->second != gameobj) {
		return;
	}
	m_inactiveNameIndex.erase(it);
	// Rare case: another inactive object still shares this name (duplicate-named templates
	// in the inactive layer). Re-index it so FindValue-by-name keeps finding the next one in
	// list order, same as the old linear scan would after removing the first match.
	for (KX_GameObject *other : m_inactivelist) {
		if (other != gameobj && other->GetName() == gameobj->GetName()) {
			m_inactiveNameIndex.emplace(other->GetName(), other);
			break;
		}
	}
}

KX_GameObject *KX_Scene::AddReplicaObject(KX_GameObject *originalobj, KX_GameObject *referenceobj, float lifespan)
{
	m_logicHierarchicalGameObjects.clear();
	m_map_gameobject_to_replica.clear();
	m_groupGameObjects.clear();

	m_ueberExecutionPriority++;

	// Lets create a replica, already at its final place (see KX_ReplicaRootPlacement).
	if (referenceobj) {
		s_replicaRootPlacement.set = true;
		s_replicaRootPlacement.position = referenceobj->NodeGetWorldPosition();
		s_replicaRootPlacement.orientation = referenceobj->NodeGetWorldOrientation();
	}
	KX_GameObject *replica = AddNodeReplicaObject(nullptr, originalobj);
	s_replicaRootPlacement.set = false;

	/* Add a timebomb to this object
	 * lifespan of zero means 'this object lives forever'. */
	if (lifespan > 0.0f) {
		// lifespan is in legacy 50 Hz logic frames, stored as seconds.
		m_tempObjectList.push_back(replica);
		replica->SetLifeTime(lifespan / KX_GameObject::LifeFramesPerSecond);
	}

	// Add to 'rootparent' list (this is the list of top hierarchy objects, updated each frame).
	m_parentlist->Add(CM_AddRef(replica));

	// Recurse replication into children nodes.

	const NodeList& children = originalobj->GetNode()->GetChildren();

	replica->GetNode()->ClearSGChildren();
	for (SG_Node *orgnode : children) {
		SG_Node *childreplicanode = ReplicateChildNode(orgnode);
		if (childreplicanode) {
			replica->GetNode()->AddChild(childreplicanode);
		}
	}

	if (referenceobj) {
		/* At this stage all the objects in the hierarchy have been duplicated,
		 * we can update the scenegraph, we need it for the duplication of logic. */
		const mt::vec3& newpos = referenceobj->NodeGetWorldPosition();
		replica->NodeSetLocalPosition(newpos);

		const mt::mat3& newori = referenceobj->NodeGetWorldOrientation();
		replica->NodeSetLocalOrientation(newori);

		// Get the rootnode's scale.
		const mt::vec3& newscale = referenceobj->GetNode()->GetRootSGParent()->GetLocalScale();
		// Set the replica's relative scale with the rootnode's scale.
		replica->NodeSetRelativeScale(newscale);
	}

	replica->GetNode()->UpdateWorldData();
	// The size is correct, we can add the graphic controller to the physic engine.
	replica->ActivateGraphicController(true);

	// Now replicate logic.
	for (KX_GameObject *gameobj : m_logicHierarchicalGameObjects) {
		gameobj->ReParentLogic();
		RetargetReplicaLogic(gameobj, this);
	}

	// Relink any pointers as necessary, sort of a temporary solution.
	for (KX_GameObject *gameobj : m_logicHierarchicalGameObjects) {
		// This will also relink the actuators in the hierarchy.
		gameobj->Relink(m_map_gameobject_to_replica);
		gameobj->DuplicateBitmapTextMeshes();
		gameobj->AddMeshUser();
		// Always make sure that the bounding box is valid.
		gameobj->UpdateBounds(true);

		if (referenceobj) {
			// Add the object in the layer of the reference object.
			gameobj->SetLayer(referenceobj->GetLayer());
		}
		else {
			// We don't know what layer set, so we set all visible layers in the blender scene.
			gameobj->SetLayer(m_blenderScene->lay);
		}
	}

	// Replicate crosslinks etc. between logic bricks.
	for (KX_GameObject *gameobj : m_logicHierarchicalGameObjects) {
		ReplicateLogic(gameobj);
	}

	// Check if there are objects with dupligroup in the hierarchy.
	std::vector<KX_GameObject *> duplilist;
	for (KX_GameObject *gameobj : m_logicHierarchicalGameObjects) {
		if (gameobj->IsDupliGroup()) {
			// Separate list as m_logicHierarchicalGameObjects is also used by DupliGroupRecurse().
			duplilist.push_back(gameobj);
		}
	}
	for (KX_GameObject *gameobj : duplilist) {
		DupliGroupRecurse(gameobj, 0);
	}

	// Don't release replica here because we are returning it, not done with it...
	return replica;
}

void KX_Scene::RemoveObject(KX_GameObject *gameobj)
{
	// Disconnect child from parent.
	SG_Node *node = gameobj->GetNode();

	if (node) {
		node->DisconnectFromParent();

		// Recursively destruct.
		node->Destruct();
	}
}

void KX_Scene::RemoveDupliGroup(KX_GameObject *gameobj)
{
	if (gameobj->GetInstanceObjects()) {
		for (KX_GameObject *instance : gameobj->GetInstanceObjects()) {
			DelayedRemoveObject(instance);
		}
	}
}

void KX_Scene::DelayedRemoveObject(KX_GameObject *gameobj)
{
	RemoveDupliGroup(gameobj);

	CM_ListAddIfNotFound(m_euthanasyobjects, gameobj);
}

void KX_Scene::RemoveEuthanasyObjects()
{
	bool empty = m_euthanasyobjects.empty();

	/* Don't remove the objects from the euthanasy list here as the child objects of a deleted
	 * parent object are destructed directly from the sgnode in the same time the parent
	 * object is destructed. These child objects must be removed automatically from the
	 * euthanasy list to avoid double deletion in case the user ask to delete the child object
	 * explicitly. NewRemoveObject is the place to do it.
	 */
	while (!m_euthanasyobjects.empty()) {
		RemoveObject(m_euthanasyobjects.front());
	}

	// Check that it was not empty, if so, the profiling process may have invalid objects. Update
	if (!empty) {
		KX_GetActiveEngine()->GetDebugMode()->ForceProfilingUpdate();
	}
}

bool KX_Scene::NewRemoveObject(KX_GameObject *gameobj)
{
	// Deferred deformation must never outlive the object, including between catch-up steps.
	m_pendingAnimationDeformers.erase(gameobj);
	m_animNeedsUpdateCache.erase(gameobj);
	CM_ListRemoveIfFound(m_motionRecordActors, gameobj);
	CM_ListRemoveIfFound(m_motionRecordWalkers, gameobj);
	RemoveMotionReplay(gameobj);
	// Multiplayer: the replication layer forgets the object before it is destroyed.
	if (gameobj->GetNetId() != 0) {
		KX_NetworkManager *network = KX_GetActiveEngine()->GetNetworkManager();
		if (network) {
			network->OnObjectRemoved(gameobj);
		}
	}

	// Remove property from debug list.
	RemoveObjectDebugProperties(gameobj);

	// Particle emitters may use this object as their ground plane (looked for only then: this loop
	// over every object of the scene made removing many objects O(objects x removed)).
	if (gameobj->IsCollisionGround()) {
		for (EXP_ListValue<KX_GameObject> *list : {m_objectlist, m_inactivelist}) {
			for (KX_GameObject *other : list) {
				other->ForgetCollisionGroundObject(gameobj);
			}
		}
	}

	/* Invalidate the python reference, since the object may exist in script lists
	 * its possible that it wont be automatically invalidated, so do it manually here,
	 *
	 * if for some reason the object is added back into the scene python can always get a new Proxy
	 */
	gameobj->InvalidateProxy();

	/* Keep the blender->game object association up to date
	 * note that all the replicas of an object will have the same
	 * blender object, that's why we need to check the game object
	 * as only the deletion of the original object must be recorded.
	 */
	if (gameobj->GetBlenderObject()) {
		// In some case the game object can contains a nullptr blender object e.g default camera.
		m_logicmgr->UnregisterGameObj(gameobj->GetBlenderObject(), gameobj);
	}

	// Remove all sensors/controllers/actuators from logicsystem.

	SCA_SensorList& sensors = gameobj->GetSensors();
	for (SCA_ISensor *sensor : sensors) {
		m_logicmgr->RemoveSensor(sensor);
	}

	SCA_ControllerList& controllers = gameobj->GetControllers();
	for (SCA_IController *controller : controllers) {
		m_logicmgr->RemoveController(controller);
		controller->ReParent(nullptr);
	}

	SCA_ActuatorList& actuators = gameobj->GetActuators();
	for (SCA_IActuator *actuator : actuators) {
		m_logicmgr->RemoveActuator(actuator);
	}
	// The sensors/controllers/actuators must also be released, this is done in ~SCA_IObject.

	// Now remove the timer properties from the time manager.
	for (const auto& pair : gameobj->GetProperties()) {
		EXP_Value *propval = pair.second;
		if (propval->GetProperty("timer")) {
			m_timemgr->RemoveTimeProperty(propval);
		}
	}

	/* If the object is the dupligroup proxy, you have to cleanup all m_dupliGroupObject's in all
	 * instances refering to this group. */
	if (gameobj->GetInstanceObjects()) {
		for (KX_GameObject *instance : gameobj->GetInstanceObjects()) {
			instance->RemoveDupliGroupObject();
		}
	}

	// If this object was part of a group, make sure to remove it from that group's instance list.
	KX_GameObject *group = gameobj->GetDupliGroupObject();
	if (group) {
		group->RemoveInstanceObject(gameobj);
	}

	if (m_obstacleSimulation) {
		m_obstacleSimulation->DestroyObstacleForObj(gameobj);
	}
	RemoveNavMeshObstacle(gameobj);
	m_dynamicNavMeshes.erase(std::remove(m_dynamicNavMeshes.begin(), m_dynamicNavMeshes.end(), gameobj),
	                         m_dynamicNavMeshes.end());

	m_componentManager.UnregisterObject(gameobj);
	m_destructionManager.UnregisterObject(gameobj);

	// Free the bitmap text meshes duplicated for this replica, the converter would keep them until the scene ends.
	if (!gameobj->GetBitmapTextMeshes().empty()) {
		BL_Converter *converter = KX_GetActiveEngine()->GetConverter();
		for (KX_Mesh *mesh : gameobj->GetBitmapTextMeshes()) {
			converter->UnregisterMesh(this, mesh);
		}
	}

	gameobj->RemoveMeshes();

	m_rendererManager->InvalidateViewpoint(gameobj);

	for (KX_Camera *camera : *m_cameralist) {
		camera->UnlinkObject(gameobj);
	}

	bool ret = true;
	if (gameobj == m_flashLight) {
		m_flashLight = nullptr;
	}
	if (m_lightlist->RemoveValue(gameobj)) {
		ret = (gameobj->Release() != nullptr);
	}
	m_gameFieldCount = -1;
	if (m_objectlist->RemoveValue(gameobj)) {
		ret = (gameobj->Release() != nullptr);
	}
	if (m_parentlist->RemoveValue(gameobj)) {
		ret = (gameobj->Release() != nullptr);
	}
	if (m_inactivelist->RemoveValue(gameobj)) {
		UnindexInactiveObject(gameobj);
		ret = (gameobj->Release() != nullptr);
	}
	if (m_fontlist->RemoveValue(gameobj)) {
		ret = (gameobj->Release() != nullptr);
	}
	if (m_speakerlist->RemoveValue(gameobj)) {
		ret = (gameobj->Release() != nullptr);
	}
	if (m_cameralist->RemoveValue(gameobj)) {
		// Nothing may keep pointing at the camera being removed (hiddenFromCamera).
		KX_GameObject::ClearHiddenFromCamera(m_objectlist, static_cast<KX_Camera *>(gameobj));
		ret = (gameobj->Release() != nullptr);
	}
	if (m_renderlist->RemoveValue(gameobj)) {
		ret = (gameobj->Release() != nullptr);
	}

	// WARNING: 'gameobj' maybe be freed now, only compare, don't access.
	CM_ListRemoveIfFound(m_cullinglist, gameobj);
	CM_ListRemoveIfFound(m_animatedlist, gameobj);
	CM_ListRemoveIfFound(m_euthanasyobjects, gameobj);
	CM_ListRemoveIfFound(m_tempObjectList, gameobj);
	CM_ListRemoveIfFound(m_gpuParticleObjects, gameobj);
	CM_ListRemoveIfFound(m_gpuParticleColliderObjects, gameobj);
	if (m_rainAura) {
		m_rainAura->RemoveObject(gameobj);
	}
	if (m_rainShelterMap) {
		m_rainShelterMap->RemoveObject(gameobj);
	}
	if (m_rainSurfaceMask) {
		m_rainSurfaceMask->RemoveObject(gameobj);
	}
	if (m_rainLightning) {
		m_rainLightning->RemoveObject(gameobj);
	}
	CM_ListRemoveIfFound(m_reverbAreaObjects, gameobj);
	if (CM_ListRemoveIfFound(m_staticShadowCasterObjects, gameobj)) {
		m_staticShadowCasterListDirty = true;
	}
	CM_ListRemoveIfFound(m_dynamicShadowCasterObjects, gameobj);

	if (gameobj == m_activeCamera) {
		m_activeCamera = nullptr;
	}

	if (gameobj == m_overrideCullingCamera) {
		m_overrideCullingCamera = nullptr;
	}

	// Return value will be nullptr if the object is actually deleted (all reference gone)
	return ret;
}

KX_Camera *KX_Scene::GetActiveCamera()
{
	// nullptr if not defined.
	return m_activeCamera;
}

const mt::vec3& KX_Scene::GetOptimizationReferencePosition() const
{
	return m_optimizationReferencePosition;
}

static void motion_record_world_matrix(KX_GameObject *gameobj, float mat[4][4])
{
	const mt::mat3& orientation = gameobj->NodeGetWorldOrientation();
	const mt::vec3& scale = gameobj->NodeGetWorldScaling();
	const mt::vec3& position = gameobj->NodeGetWorldPosition();
	memset(mat, 0, sizeof(float[4][4]));
	for (unsigned short col = 0; col < 3; ++col) {
		for (unsigned short row = 0; row < 3; ++row) {
			mat[col][row] = orientation(row, col) * scale[col];
		}
		mat[3][col] = position[col];
	}
	mat[3][3] = 1.0f;
}

void KX_Scene::UpdateMotionRecord()
{
	if (!m_motionRecordActorsFound) {
		m_motionRecordActorsFound = true;
		for (KX_GameObject *gameobj : *m_objectlist) {
			if (gameobj->GetBlenderObject() && BKE_motion_record_is_actor(gameobj->GetBlenderObject())) {
				m_motionRecordActors.push_back(gameobj);
				if (gameobj->GetGameObjectType() != SCA_IObject::OBJ_CAMERA && gameobj->GetSensors().empty() &&
				    gameobj->GetControllers().empty() && (!gameobj->GetComponents() || gameobj->GetComponents()->GetCount() == 0))
				{
					m_motionRecordWalkers.push_back(gameobj);
				}
			}
		}
		/* An actor is the object and all it carries, such as a capsule with its armature. */
		for (unsigned int i = 0, marked = m_motionRecordActors.size(); i < marked; ++i) {
			for (KX_GameObject *child : m_motionRecordActors[i]->GetChildrenRecursive()) {
				if (child->GetBlenderObject() && !BKE_motion_record_is_actor(child->GetBlenderObject())) {
					BKE_motion_record_add_child(child->GetBlenderObject());
					m_motionRecordActors.push_back(child);
				}
			}
		}
		if (BKE_motion_record_layers()) {
			PlayMotionTakeLayers();
		}
	}
	/* Every step: a clip shorter than the sample interval would be lost. */
	for (KX_GameObject *gameobj : m_motionRecordActors) {
		float mat[4][4], parentMat[4][4];
		motion_record_world_matrix(gameobj, mat);
		KX_GameObject *parent = gameobj->GetParent();
		if (parent) {
			motion_record_world_matrix(parent, parentMat);
		}
		BKE_motion_record_sample(gameobj->GetBlenderObject(), mat, parent ? parentMat : nullptr);
		if (gameobj->GetGameObjectType() == SCA_IObject::OBJ_ARMATURE) {
			for (short layer : gameobj->GetPlayingActionLayers()) {
				BKE_motion_record_clip(gameobj->GetBlenderObject(), layer,
				                       gameobj->GetActionName(layer).c_str(), gameobj->GetActionFrame(layer));
			}
		}
	}
}

/* Away from the layers a character uses for its own animation, and from Play Take. */
static const short MOTION_WALK_LAYER = 6;
static const float MOTION_TURN_SPEED = 2.5f;  // Radians per second.

void KX_Scene::UpdateMotionQuickControl(double step)
{
	if (m_motionRecordWalkers.empty()) {
		return;
	}
	SCA_IInputDevice *input = KX_GetActiveEngine()->GetInputDevice();
	const auto pressed = [input](SCA_IInputDevice::SCA_EnumInputs a, SCA_IInputDevice::SCA_EnumInputs b) {
		return (input->GetInput(a).Find(SCA_InputEvent::ACTIVE) || input->GetInput(b).Find(SCA_InputEvent::ACTIVE)) ? 1.0f : 0.0f;
	};
	const float walk = pressed(SCA_IInputDevice::WKEY, SCA_IInputDevice::UPARROWKEY) -
	                   pressed(SCA_IInputDevice::SKEY, SCA_IInputDevice::DOWNARROWKEY);
	const float turn = pressed(SCA_IInputDevice::AKEY, SCA_IInputDevice::LEFTARROWKEY) -
	                   pressed(SCA_IInputDevice::DKEY, SCA_IInputDevice::RIGHTARROWKEY);
	const mt::vec3 move(0.0f, walk * BKE_motion_record_walk_speed() * (float)step, 0.0f);

	for (KX_GameObject *gameobj : m_motionRecordWalkers) {
		if (turn != 0.0f) {
			gameobj->ApplyRotation(mt::vec3(0.0f, 0.0f, turn * MOTION_TURN_SPEED * (float)step), true);
		}
		PHY_ICharacter *character = m_physicsEnvironment->GetCharacterController(gameobj);
		if (character) {
			/* Set even when stopped: a character keeps its last walk direction. */
			character->SetWalkDirection(gameobj->NodeGetWorldOrientation() * move / m_physicsEnvironment->GetNumTimeSubSteps());
		}
		else if (walk != 0.0f) {
			gameobj->ApplyMovement(move, true);
		}

		/* The chosen Action plays on the armature while the actor moves. */
		Object *blenderobj = gameobj->GetBlenderObject();
		IDProperty *action = blenderobj->id.properties ? IDP_GetPropertyFromGroup(blenderobj->id.properties, "ae_rec_action") : nullptr;
		if (!action || action->type != IDP_STRING || !IDP_String(action)[0]) {
			continue;
		}
		KX_GameObject *armature = (gameobj->GetGameObjectType() == SCA_IObject::OBJ_ARMATURE) ? gameobj : nullptr;
		if (!armature) {
			for (KX_GameObject *child : gameobj->GetChildrenRecursive()) {
				if (child->GetGameObjectType() == SCA_IObject::OBJ_ARMATURE) {
					armature = child;
					break;
				}
			}
		}
		if (!armature) {
			continue;
		}
		if (walk == 0.0f && turn == 0.0f) {
			armature->StopAction(MOTION_WALK_LAYER);
		}
		else if (armature->IsActionDone(MOTION_WALK_LAYER)) {
			BL_ActionData *data = static_cast<BL_ActionData *>(GetLogicManager()->GetActionByName(IDP_String(action)));
			if (data) {
				float start, end;
				calc_action_range(data->GetAction(), &start, &end, 0);
				armature->PlayAction(IDP_String(action), start, end, MOTION_WALK_LAYER, 0, 0.0f, BL_Action::ACT_MODE_LOOP);
			}
		}
	}
}

void KX_Scene::UpdateCharacterPostureProperties()
{
	if (!m_hasCharacterPostureProperties) {
		return;
	}
	static const char *names[POSTURE_COUNT] = {"STAND", "CROUCH", "CRAWL", "JUMP_TUCK"};
	for (KX_GameObject *gameobj : *m_objectlist) {
		PHY_ICharacter *character = m_physicsEnvironment->GetCharacterController(gameobj);
		if (!character || character->GetPostureProperty().empty()) {
			continue;
		}
		const std::string& prop = character->GetPostureProperty();
		const char *name = names[character->GetPosture()];
		if (character->GetPosture() == POSTURE_STAND && character->IsRunning() &&
		    !mt::FuzzyZero(character->GetWalkDirection()))
		{
			name = "RUN";
		}
		EXP_Value *old = gameobj->GetProperty(prop);
		if (old && old->GetText() == name) {
			continue; // unchanged: keep Property sensors from seeing a new value
		}
		EXP_Value *value = new EXP_StringValue(name, prop);
		gameobj->SetProperty(prop, value);
		value->Release();
	}
}

void KX_Scene::UpdateOptimizationReference()
{
	if (m_activeCamera) {
		m_optimizationReferencePosition = m_activeCamera->NodeGetWorldPosition();
	}
}

void KX_Scene::SetActiveCamera(KX_Camera *cam)
{
	m_activeCamera = cam;
	UpdateOptimizationReference();
}

int KX_Scene::GetLastCullingTotalObjects() const
{
	return m_lastCullingTotalObjects;
}

int KX_Scene::GetLastCullingTestedObjects() const
{
	return m_lastCullingTestedObjects;
}

int KX_Scene::GetLastCullingVisibleObjects() const
{
	return m_lastCullingVisibleObjects;
}

int KX_Scene::GetLastLightsTotal() const
{
	return m_lastLightsTotal;
}

int KX_Scene::GetLastLightsShadowUpdated() const
{
	return m_lastLightsShadowUpdated;
}

int KX_Scene::GetLastShadowPasses() const
{
	return m_lastShadowPasses;
}

void KX_Scene::SetLastLightsCounters(int total, int shadowUpdated, int shadowPasses)
{
	m_lastLightsTotal = total;
	m_lastLightsShadowUpdated = shadowUpdated;
	m_lastShadowPasses = shadowPasses;
}

KX_Camera *KX_Scene::GetOverrideCullingCamera() const
{
	return m_overrideCullingCamera;
}

void KX_Scene::SetOverrideCullingCamera(KX_Camera *cam)
{
	m_overrideCullingCamera = cam;
}

void KX_Scene::SetCameraOnTop(KX_Camera *cam)
{
	// No release and addref just change camera place.
	m_cameralist->RemoveValue(cam);
	m_cameralist->Add(cam);
}

/* Drop the objects sitting on an invisible LoD level, as PhysicsCullingCallback does for
 * DBVT culling; without this an invisible level only hid the object with DBVT culling on. */
static void CullInvisibleLods(std::vector<KX_GameObject *>& objects, KX_Camera *cam)
{
	objects.erase(std::remove_if(objects.begin(), objects.end(), [cam](KX_GameObject *gameobj) {
		if (gameobj->GetVisibleLOD()) {
			return false;
		}
		gameobj->UpdateVisibleLOD(cam);
		gameobj->GetCullingNode().SetCulled(true);
		return true;
	}), objects.end());
}

/* Counting-only pass of the automatic occlusion: same filter as PhysicsCullingCallback, no side effect. */
struct CullingCount {
	int m_layer;
	bool m_is_shadowbuf;
	int m_visible;
};

static void CountCullingCallback(KX_ClientObjectInfo *objectInfo, void *data)
{
	CullingCount *count = static_cast<CullingCount *>(data);
	KX_GameObject *gameobj = objectInfo->m_gameobject;
	if (gameobj->Renderable(count->m_layer) && (count->m_is_shadowbuf || gameobj->GetVisibleLOD())) {
		count->m_visible++;
	}
}

void KX_Scene::PhysicsCullingCallback(KX_ClientObjectInfo *objectInfo, void *cullingInfo)
{
	CullingInfo *info = static_cast<CullingInfo *>(cullingInfo);
	KX_GameObject *gameobj = objectInfo->m_gameobject;

	if (!gameobj->Renderable(info->m_layer)) {
		return;
	}

	if (!info->m_is_shadowbuf && !gameobj->GetVisibleLOD()) {
		gameobj->UpdateVisibleLOD(info->m_cam);
		return;
	}

	// Make object visible.
	gameobj->GetCullingNode().SetCulled(false);
	info->m_objects.push_back(gameobj);
}

std::vector<KX_GameObject *> KX_Scene::CalculateVisibleMeshes(KX_Camera *cam, RAS_Rasterizer::StereoEye eye, int layer, bool is_shadowbuf)
{
	std::vector<KX_GameObject *> objects;
	objects.reserve(m_renderlist->GetCount());
	const bool drawAll = m_drawAllPasses > 0 && !is_shadowbuf;
	if (drawAll) {
		m_lodWarmLevel = firstDrawAllPasses - m_drawAllPasses;
		--m_drawAllPasses;
	}
	else if (!is_shadowbuf) {
		m_lodWarmLevel = -1;
	}
	if (drawAll || !cam->GetFrustumCulling()) {
		for (KX_GameObject *gameobj : m_renderlist) {
			if (!gameobj->Renderable(layer)) {
				continue;
			}
			gameobj->GetCullingNode().SetCulled(false);
			objects.push_back(gameobj);
		}
		if (!is_shadowbuf) {
			CullInvisibleLods(objects, cam);
			m_lastCullingTotalObjects = m_renderlist->GetCount();
			m_lastCullingTestedObjects = (int)objects.size();
			m_lastCullingVisibleObjects = (int)objects.size();
		}
		return objects;
	}

	return CalculateVisibleMeshes(cam, cam->GetFrustum(eye), layer, is_shadowbuf);
}

void KX_Scene::BeginShadowCulling()
{
	m_shadowCullScope = true;
	m_shadowCullCacheValid = false;
}

void KX_Scene::BuildShadowCullCache()
{
	m_boundingBoxManager->Update(false);

	m_shadowCullCache.clear();
	m_shadowCullCache.reserve(m_renderlist->GetCount());
	for (KX_GameObject *gameobj : m_renderlist) {
		if (!gameobj->Renderable(0)) {
			continue;
		}
		gameobj->UpdateBounds(false);

		const SG_BBox& aabb = gameobj->GetCullingNode().GetAabb();
		const mt::vec3& scale = gameobj->NodeGetWorldScaling();
		const float maxscale = std::max(std::max(fabs(scale.x), fabs(scale.y)), fabs(scale.z));

		ShadowCullEntry entry;
		entry.m_object = gameobj;
		entry.m_layer = gameobj->GetLayer();
		entry.m_trans = gameobj->NodeGetWorldTransform();
		entry.m_center = entry.m_trans * aabb.GetCenter();
		entry.m_radius = maxscale * aabb.GetRadius();
		entry.m_aabbMin = aabb.GetMin();
		entry.m_aabbMax = aabb.GetMax();
		m_shadowCullCache.push_back(entry);
	}

	m_boundingBoxManager->ClearModified();
	m_shadowCullCacheValid = true;
}

const std::vector<KX_Scene::ShadowCullEntry>& KX_Scene::GetShadowCullSnapshot()
{
	if (m_shadowCullScope && !m_shadowCullCacheValid) {
		BuildShadowCullCache();
	}
	return m_shadowCullCache;
}

void KX_Scene::EndShadowCulling()
{
	// The snapshot is built by the first shadow pass, so a frame without one keeps the flag.
	if (m_shadowCullCacheValid) {
		m_shadowDrawAllPending = false;
	}
	m_shadowCullScope = false;
	m_shadowCullCacheValid = false;
	m_shadowCullCache.clear();
}

/// Game Trace "usage": one event the first time each object passes the culling of a camera or a shadow.
static void trace_visible(KX_Scene *scene, const std::vector<KX_GameObject *>& objects, bool shadow)
{
	static std::mutex mutex;
	static std::unordered_set<KX_GameObject *> seen[2];
	static std::unordered_set<std::string> names[2];
	std::lock_guard<std::mutex> lock(mutex);
	for (KX_GameObject *gameobj : objects) {
		// Pointer first: no string work per frame for objects already reported.
		if (!seen[shadow].insert(gameobj).second) {
			continue;
		}
		if (names[shadow].insert(scene->GetName() + '\n' + gameobj->GetName()).second) {
			CM_TraceEvent("visible", "\"scene\":" + CM_TraceStr(scene->GetName()) + ",\"name\":" +
			              CM_TraceStr(gameobj->GetName()) + ",\"pass\":\"" + (shadow ? "shadow" : "camera") + "\"");
		}
	}
}

std::vector<KX_GameObject *> KX_Scene::CalculateVisibleMeshes(KX_Camera *cam, const SG_Frustum& frustum, int layer, bool is_shadowbuf)
{
	std::vector<KX_GameObject *> objects;

	if (is_shadowbuf && m_shadowCullScope) {
		if (!m_shadowCullCacheValid) {
			BuildShadowCullCache();
		}
		// Same sphere-then-box test as KX_CullingHandler, on the snapshot. The objects'
		// culled flags are left alone: the main camera pass rewrites them after the shadows.
		objects.reserve(m_shadowCullCache.size());
		// Shadow Culling off draws every caster of the layer, without the frustum test.
		const bool drawAll = m_shadowDrawAllPending || !KX_GetActiveEngine()->GetShadowCulling();
		for (const ShadowCullEntry& entry : m_shadowCullCache) {
			if (layer != 0 && !(entry.m_layer & layer)) {
				continue;
			}
			if (drawAll) {
				objects.push_back(entry.m_object);
				continue;
			}
			const SG_Frustum::TestType sphereTest = frustum.SphereInsideFrustum(entry.m_center, entry.m_radius);
			bool culled = true;
			if (sphereTest == SG_Frustum::INSIDE) {
				culled = false;
			}
			else if (sphereTest == SG_Frustum::INTERSECT) {
				const mt::mat4 mat = mt::mat4::FromAffineTransform(entry.m_trans);
				culled = (frustum.AabbInsideFrustum(entry.m_aabbMin, entry.m_aabbMax, mat) == SG_Frustum::OUTSIDE);
			}
			if (!culled) {
				objects.push_back(entry.m_object);
			}
		}
		if (CM_TraceOn(CM_TRACE_USAGE)) {
			trace_visible(this, objects, true);
		}
		return objects;
	}

	objects.reserve(m_renderlist->GetCount());
	m_boundingBoxManager->Update(false);

	bool dbvt_culling = false;
	/* DBVT (and its occlusion) only for the main camera: in shadow passes it cost ~14ms (one
	 * software raster per light/cascade). DBVT without occlusion hid the skinned characters,
	 * so shadows use the plain frustum handler, as with occlusion off in the scene. */
	if (m_dbvtCulling && !is_shadowbuf) {
		for (KX_GameObject *gameobj : m_renderlist) {
			/* Reset KX_GameObject m_culled to true before doing culling
			 * since DBVT culling will only set it to false.
			 */
			gameobj->GetCullingNode().SetCulled(true);
			// Update the object bounding volume box.
			gameobj->UpdateBounds(false);
		}

		// Test culling through Bullet, get the clip planes.
		const std::array<mt::vec4, 6>& planes = frustum.GetPlanes();
		const mt::mat4& matrix = frustum.GetMatrix();
		const int *viewport = KX_GetActiveEngine()->GetCanvas()->GetViewPort();
		CullingInfo info(layer, objects, cam, is_shadowbuf);

		/* Automatic occluders: the occlusion raster costs CPU every frame (~0.25 ms measured in
		 * tools/debug/cenas/medir_visibilidade.py), so it runs only while it hides enough objects. Every
		 * AUTO_OCCLUSION_PROBE frames the other mode is run once only to count its visible objects (no
		 * side effect, nothing else is drawn), so switching never causes a heavier frame. */
		static const unsigned int AUTO_OCCLUSION_PROBE = 30;
		int occlusionRes = m_dbvtOcclusionRes;
		const bool autoOcclusion = m_autoOcclusion && occlusionRes;
		/* Only the active camera measures and decides: split screen viewports, mirrors and probe
		 * captures would mix their counts and advance the probe counter several times per frame. */
		const bool autoSample = autoOcclusion && cam == m_activeCamera;
		if (autoOcclusion && !m_autoOcclusionOn) {
			occlusionRes = 0;
		}
		if (autoSample) {
			if (++m_autoOcclusionFrame % AUTO_OCCLUSION_PROBE == 0) {
				CullingCount count{layer, is_shadowbuf, 0};
				m_physicsEnvironment->CullingTest(CountCullingCallback, &count, planes,
				                                  occlusionRes ? 0 : m_dbvtOcclusionRes, viewport, matrix);
				(occlusionRes ? m_autoVisibleWithout : m_autoVisibleWith) = (float)count.m_visible;
			}
		}

		dbvt_culling = m_physicsEnvironment->CullingTest(PhysicsCullingCallback, &info, planes, occlusionRes, viewport, matrix);

		if (dbvt_culling && autoSample) {
			const float visible = (float)objects.size();
			float& average = occlusionRes ? m_autoVisibleWith : m_autoVisibleWithout;
			average = (average < 0.0f) ? visible : average * 0.9f + visible * 0.1f;
			if (m_autoOcclusionFrame % AUTO_OCCLUSION_PROBE == 0 && m_autoVisibleWith >= 0.0f &&
			    m_autoVisibleWithout >= 0.0f)
			{
				// Worth it when it hides at least 15% of what the frustum keeps (and at least 8 objects).
				const float hidden = m_autoVisibleWithout - m_autoVisibleWith;
				const bool worth = hidden >= std::max(8.0f, 0.15f * m_autoVisibleWithout);
				if (worth != m_autoOcclusionOn) {
					m_autoOcclusionOn = worth;
					CM_Message("auto occlusion " << (worth ? "on" : "off") << " in scene " << GetName()
					           << ": visible " << (int)m_autoVisibleWith << " with, "
					           << (int)m_autoVisibleWithout << " without");
				}
			}
		}
	}

	int testedCount;
	if (!dbvt_culling) {
		KX_CullingHandler handler(m_renderlist, frustum, layer);
		objects = handler.Process();
		testedCount = handler.GetLastTestedCount();
		if (!is_shadowbuf) {
			CullInvisibleLods(objects, cam);
		}
	}
	else {
		// Bullet's DBVT culling tests the whole render list through its own tree
		// query, not a per-object linear pass, so there is no exact "tested"
		// subset to report separately from the full list.
		testedCount = m_renderlist->GetCount();
	}

	if (!is_shadowbuf) {
		m_lastCullingTotalObjects = m_renderlist->GetCount();
		m_lastCullingTestedObjects = testedCount;
		m_lastCullingVisibleObjects = (int)objects.size();
	}

	m_boundingBoxManager->ClearModified();

	if (CM_TraceOn(CM_TRACE_USAGE)) {
		trace_visible(this, objects, is_shadowbuf);
	}

	return objects;
}

RAS_DebugDraw& KX_Scene::GetDebugDraw()
{
	return m_debugDraw;
}

void KX_Scene::DrawDebug(const std::vector<KX_GameObject *>& objects,
                         KX_DebugOption showBoundingBox, KX_DebugOption showArmatures)
{
	if (showBoundingBox != KX_DebugOption::DISABLE) {
		for (KX_GameObject *gameobj : objects) {
			const mt::vec3& scale = gameobj->NodeGetWorldScaling();
			const mt::vec3& position = gameobj->NodeGetWorldPosition();
			const mt::mat3& orientation = gameobj->NodeGetWorldOrientation();
			const SG_BBox& box = gameobj->GetCullingNode().GetAabb();
			const mt::vec3& center = box.GetCenter();

			m_debugDraw.DrawAabb(position, orientation, box.GetMin() * scale, box.GetMax() * scale,
				mt::vec4(1.0f, 0.0f, 1.0f, 1.0f));
		
			static const mt::vec3 axes[] = {mt::axisX3, mt::axisY3, mt::axisZ3};
			static const mt::vec4 colors[] = {mt::vec4(1.0f, 0.0f, 0.0f, 1.0f), mt::vec4(0.0f, 1.0f, 0.0f, 1.0f), mt::vec4(0.0f, 0.0f, 1.0f, 1.0f)};
			// Render center in red, green and blue.
			for (unsigned short i = 0; i < 3; ++i) {
				m_debugDraw.DrawLine(orientation * (center * scale) + position,
					orientation * ((center + axes[i]) * scale) + position, colors[i]);
			}
		}
	}

	if (showArmatures != KX_DebugOption::DISABLE) {
		// The side effect of a armature is that it was added in the animated object list.
		for (KX_GameObject *gameobj : m_animatedlist) {
			if (gameobj->GetGameObjectType() == SCA_IObject::OBJ_ARMATURE) {
				BL_ArmatureObject *armature = static_cast<BL_ArmatureObject *>(gameobj);
				if (showArmatures == KX_DebugOption::FORCE || armature->GetDrawDebug()) {
					armature->DrawDebug(m_debugDraw);
				}
			}
		}
	}
}

void KX_Scene::RenderDebugProperties(RAS_DebugDraw& debugDraw, int xindent, int ysize, int& xcoord, int& ycoord, unsigned short propsMax)
{
	static const mt::vec4 white(1.0f, 1.0f, 1.0f, 1.0f);
	static const mt::vec4 valuec(0.0f, 0.8f, 0.4f, 1.0f);
	static const mt::vec4 framec(0.3f, 0.3f, 0.3f, 0.7f);

	// The 'normal' debug props.
	const std::vector<SCA_DebugProp>& debugproplist = GetDebugProperties();

	unsigned short numprop = debugproplist.size();
	if (numprop > propsMax) {
		numprop = propsMax;
	}

	for (unsigned short i = 0; i < numprop; ++i) {
		const SCA_DebugProp& debugProp = debugproplist[i];
		SCA_IObject *gameobj = debugProp.m_obj;
		const std::string objname = gameobj->GetName();
		const std::string& propname = debugProp.m_name;
		if (propname == "__state__") {
			// reserve name for object state
			unsigned int state = gameobj->GetState();
			std::string debugtxt = objname + "." + propname + " = ";
			bool first = true;
			for (int statenum = 1; state; state >>= 1, statenum++) {
				if (state & 1) {
					if (!first) {
						debugtxt += ",";
					}
					debugtxt += std::to_string(statenum);
					first = false;
				}
			}
			debugDraw.RenderText2d(debugtxt, mt::vec2(xcoord + xindent, ycoord), valuec);
			debugDraw.RenderBox2d(mt::vec2((xcoord + xindent) - 1, (ycoord + 2)), mt::vec2(6.1f * debugtxt.length(), 14), framec);
			ycoord += ysize;
		}
		else {
			EXP_Value *propval = gameobj->GetProperty(propname);
			if (propval) {
				const std::string text = propval->GetText();
				const std::string textspace(propname.length(),' ');
				const std::string debugtxt = objname + ": '" + textspace + "' = "; //+ text;
				debugDraw.RenderText2d(debugtxt, mt::vec2(xcoord + xindent, ycoord), white);
				debugDraw.RenderText2d(propname, mt::vec2(xcoord + 6.1f * (objname.length() + 3.5f), ycoord), valuec);
				debugDraw.RenderText2d(text, mt::vec2(xcoord + 6.1f * debugtxt.length() , ycoord), valuec);
				debugDraw.RenderBox2d(mt::vec2((xcoord + xindent)-1, (ycoord+2)),mt::vec2(6.1f * (debugtxt.length() + text.length()),14), framec);
				ycoord += ysize;
			}
		}
	}
}

void KX_Scene::RenderDebugPropertiesImGui(int sceneIndex) {
	KX_DebugMode *debugMode = KX_GetActiveEngine()->GetDebugMode();

	// The 'normal' debug props.
	const std::vector<SCA_DebugProp>& debugproplist = GetDebugProperties();

	for (unsigned short i = 0; i < debugproplist.size(); ++i) {
		const SCA_DebugProp& debugProp = debugproplist[i];
		SCA_IObject *gameobj = debugProp.m_obj;
		const std::string objname = gameobj->GetName();
		const std::string& propname = debugProp.m_name;

		if (propname == "__state__") {
			// reserve name for object state
			unsigned int state = gameobj->GetState();
			std::string debugtxt = "";
			bool first = true;
			for (int statenum = 1; state; state >>= 1, statenum++) {
				if (state & 1) {
					if (!first) {
						debugtxt += ",";
					}
					debugtxt += std::to_string(statenum);
					first = false;
				}
			}
			ImGui::Text("%s.__state__ = ", objname.c_str());
			if (ImGui::IsItemHovered()) {
				ImGui::SetTooltip("__state__ Property: Represents which logic state is active in the object.");
			}
			ImGui::SameLine();
			ImGui::TextColored(ImVec4(0, 180, 40, 255), "%s", debugtxt.c_str());

		}
		/* Draw Property */
		else {
			// Ugly code.. 
			EXP_Value *propval = gameobj->GetProperty(propname);
			if (propval) {
				std::string proptext = propval->GetText();
				// Draw prop.
				ImGui::Text("%s:", objname.c_str());
				ImGui::SameLine(0, 0); ImGui::Text("'"); ImGui::SameLine(0, 0);
				ImGui::TextColored(ImVec4(0, 180, 40, 255), "%s", propname.c_str());
				ImGui::SameLine(0, 0); ImGui::Text("'"); ImGui::SameLine();
				ImGui::Text("="); ImGui::SameLine();

				// Avoid >20 letters on string type ...
				if (propval->GetValueType() == VALUE_DATA_TYPE::VALUE_STRING_TYPE && (proptext.length() > 20)) {
					proptext = proptext.substr(0, 20);
					proptext.append("...");
				}

				ImGui::TextColored(ImVec4(0, 180, 40, 255), "'%s'", proptext.c_str());
				
				if (ImGui::IsItemHovered()) {
					// hint
					ImGui::SetTooltip("Edit value (Left-click)");

					// Open Popup, edit value.
					if (ImGui::IsMouseClicked(0)) {
						//printf("For loop: %i Scene Index: %i ID: %s \n", (i + 1), sceneIndex + i, id.c_str());
						std::string popup = "EditValue##" + objname + propname + std::to_string(sceneIndex);
						debugMode->imgui_debugPropID = popup;
						debugMode->imgui_debugListProp_Index = i;
						debugMode->imgui_sceneProp_Index = sceneIndex;

						ImGui::OpenPopup(popup.c_str());

						// hint
						if (ImGui::IsItemHovered()) {
							ImGui::SetTooltip("Property value = %s", proptext.c_str());
						}
					}
				}
			}	
		}
	}

	/* Here we check if the rendering is done in the right scene, */
	/* invalid if you try to get the value in the wrong scene.    */
	if (sceneIndex != debugMode->imgui_sceneProp_Index) {
		return;
	}

	// Render Popup
	std::string popup = debugMode->imgui_debugPropID;
	if (ImGui::BeginPopup(popup.c_str())) {
		const SCA_DebugProp& debugProp = debugproplist[debugMode->imgui_debugListProp_Index];
		
		SCA_IObject *gameobj = debugProp.m_obj;
		const std::string& propname = debugProp.m_name;

		EXP_Value *propval = gameobj->GetProperty(propname);
		const std::string proptext = propval->GetText();

		// Now we can edit the value.
		std::string id = "Value##" + popup;

		switch (propval->GetValueType()) {
			case VALUE_DATA_TYPE::VALUE_BOOL_TYPE: {
				bool oldprop = (propval->GetNumber() == 1) ? true : false;

				if (ImGui::Checkbox(id.c_str(), &oldprop)) {
					EXP_Value *newval = new EXP_BoolValue(oldprop);
					gameobj->SetProperty(propname, newval);
					newval->Release();
				}
				break;
			}
			case VALUE_DATA_TYPE::VALUE_FLOAT_TYPE: {
				float oldprop = (float)propval->GetNumber();

				if (ImGui::InputFloat(id.c_str(), &oldprop, 0.01f, 1.0f, "%.3f")) {
					EXP_Value *newval = new EXP_FloatValue(oldprop);
					gameobj->SetProperty(propname, newval);
					newval->Release();
				}
				break;
			}
			case VALUE_DATA_TYPE::VALUE_INT_TYPE: {
				int oldprop = (int)propval->GetNumber();

				if (ImGui::InputInt(id.c_str(), &oldprop, 1, 10)) {
					EXP_Value *newval = new EXP_IntValue(oldprop);
					gameobj->SetProperty(propname, newval);
					newval->Release();
				}
				break;
			}
			case VALUE_DATA_TYPE::VALUE_STRING_TYPE: {
				const std::string proptext = propval->GetText();
				char oldprop[1000];
				strncpy(oldprop, proptext.c_str(), sizeof(oldprop) - 1);
				oldprop[sizeof(oldprop) - 1] = '\0';

				ImGui::Text("String: %s", proptext.c_str());

				if (ImGui::InputText(id.c_str(), oldprop, sizeof(oldprop))) {
					EXP_Value *newval = new EXP_StringValue(oldprop, oldprop);
					gameobj->SetProperty(propname, newval);
					newval->Release();
				}
				break;
			}
		}
		ImGui::EndPopup();
	}
}

void KX_Scene::FlushDebugDraw(RAS_Rasterizer *rasty, RAS_ICanvas *canvas)
{
	m_debugDraw.Flush(rasty, canvas);
}

void KX_Scene::KeepDebugDraw()
{
	m_debugDraw.Keep();
}

void KX_Scene::DiscardDebugDraw()
{
	m_debugDraw.Discard();
}

void KX_Scene::LogicBeginFrame(double curtime, double framestep)
{
	// Have a look at temp objects.
	for (KX_GameObject *gameobj : m_tempObjectList) {
		const float timeleft = gameobj->GetLifeTime() - (float)framestep;

		if (timeleft > 0.0f) {
			gameobj->SetLifeTime(timeleft);
		}
		else {
			// Remove obj, remove the object from tempObjectList in NewRemoveObject only.
			DelayedRemoveObject(gameobj);
		}
	}
	m_logicmgr->BeginFrame(curtime, framestep);
}

void KX_Scene::AddAnimatedObject(KX_GameObject *gameobj)
{
	CM_ListAddIfNotFound(m_animatedlist, gameobj);
}

void KX_Scene::AddCullingObject(KX_GameObject *gameobj)
{
	CM_ListAddIfNotFound(m_cullinglist, gameobj);
}

void KX_Scene::RemoveCullingObject(KX_GameObject *gameobj)
{
	CM_ListRemoveIfFound(m_cullinglist, gameobj);
}

/* Visit the same direct game-object children returned by KX_GameObject::GetChildren()
 * without building a temporary vector. Nodes without a client object are inverse-parent
 * links, so walk through them; a node that owns a game object ends this branch. */
template<class Callback>
static bool visit_child_game_objects(const SG_Node *node, Callback&& callback)
{
	const NodeList& children = node->GetChildren();
	for (SG_Node *childNode : children) {
		KX_GameObject *child = static_cast<KX_GameObject *>(childNode->GetClientObject());
		if (child) {
			if (!callback(child)) {
				return false;
			}
		}
		else if (!visit_child_game_objects(childNode, callback)) {
			return false;
		}
	}
	return true;
}

// Shared by both passes: decide whether this object's pose is worth resolving in full this frame
// (culled armatures with all children culled only need their animation time/events tracked).
static bool anim_needs_update(KX_GameObject *gameobj)
{
	// Non-armature updates are fast enough, so just update them
	bool needs_update = gameobj->GetGameObjectType() != SCA_IObject::OBJ_ARMATURE;

	BL_ArmatureObject *armobj = nullptr;
	if (!needs_update) {
		// In this case, we'll check to see if the culling method makes an exception to allow need_update.
		armobj = static_cast<BL_ArmatureObject*>(gameobj);
		if (armobj && armobj->GetCullingMethod() == 1) {
			// GetCullingMethod() == 1 is NONE Culling. Throw the exception ( needs_update = true ).
			needs_update = true;
		}
	}

	if (!needs_update) {
		// If we got here, we're looking to update an armature, so check its children meshes
		// to see if we need to bother with a more expensive pose update
		// Check for meshes that haven't been culled. Stop as soon as a child requires a pose.
		bool hasDeformedChild = false;
		visit_child_game_objects(gameobj->GetNode(), [&needs_update, &hasDeformedChild](KX_GameObject *child) {
			if (!child->GetCullingNode().GetCulled()) {
				needs_update = true;
				return false;
			}
			if (child->GetDeformer()) {
				hasDeformedChild = true;
			}
			return true;
		});

		/* Every deformed child is culled: skip the pose/skinning (CV3) instead of always forcing
		 * it like Blender 2.4x did, but force a full update every CULL_SKIP_FORCE_INTERVAL frames
		 * (BL_ArmatureObject::TickCullSkip) so a frozen AABB can never hide the armature from view
		 * forever -- see the comment on CULL_SKIP_FORCE_INTERVAL for why that risk exists. */
		if (!needs_update && hasDeformedChild && armobj->TickCullSkip()) {
			needs_update = true;
		}
	}

	if (needs_update && armobj) {
		armobj->ResetCullSkip();
	}

	return needs_update;
}

// Pass 1 (profiler category "Animations"): action/fcurve evaluation and pose blending only.
// Writes needs_update into a pre-populated cache entry (never inserts - see UpdateAnimations()),
// which is safe to update concurrently from multiple threads since no rehash can happen.
void KX_Scene::UpdateAnimPoseTask(TaskPool *pool, void *taskdata, int UNUSED(threadid))
{
	KX_Scene::AnimationPoolData *data = (KX_Scene::AnimationPoolData *)BLI_task_pool_userdata(pool);
	double curtime = data->curtime;

	KX_GameObject *gameobj = (KX_GameObject *)taskdata;

	const bool needs_update = anim_needs_update(gameobj);
	// Never insert from a worker thread (operator[] could rehash while other tasks write): the entry
	// was created on the main thread in UpdateAnimations(). A missing entry is a bug, not a new key.
	std::unordered_map<KX_GameObject *, bool>::iterator it = data->scene->m_animNeedsUpdateCache.find(gameobj);
	BLI_assert(it != data->scene->m_animNeedsUpdateCache.end());
	if (it != data->scene->m_animNeedsUpdateCache.end()) {
		it->second = needs_update;
	}

	// If the object is a culled armature, then we manage only the animation time and end of its animations.
	if (gameobj->GetGameObjectType() == SCA_IObject::OBJ_ARMATURE) {
		static_cast<BL_ArmatureObject *>(gameobj)->RestoreBoneRotationBases();
	}
	gameobj->UpdateActionManager(curtime, needs_update);

	// Python bone offsets (setBoneRotationOffset) go on top of the action pose, before skinning.
	if (needs_update && gameobj->GetGameObjectType() == SCA_IObject::OBJ_ARMATURE) {
		static_cast<BL_ArmatureObject *>(gameobj)->ApplyBoneRotationOffsets(curtime);
	}
}

// Pass 2 (profiler category "Skinning"): deformer update (CPU skinning) for objects that pass 1
// marked as needing it. Only depends on this object's own already-resolved pose from pass 1.
void KX_Scene::UpdateAnimDeformTask(TaskPool *UNUSED(pool), void *taskdata, int UNUSED(threadid))
{
	// Calculate how much time was spent on this
	const bool doProfiling = KX_GetActiveEngine()->GetDebugMode()->UseAdvancedProfiling();
	float timeProfiling = doProfiling ? (float)KX_GetActiveEngine()->GetTimeSecondClock() : 0.f;

	KX_GameObject *gameobj = (KX_GameObject *)taskdata;

	KX_GameObject *parent = gameobj->GetParent();

	// Objects are already skinned in parallel: a nested parallel range per mesh only created and
	// freed a task pool each time. Restored below, these threads may be shared with Blender.
	armature_deform_verts_set_threading(false);

	// Only do deformers here if they are not parented to an armature, otherwise the armature will
	// handle updating its children
	if (gameobj->GetDeformer() && (!parent || parent->GetGameObjectType() != SCA_IObject::OBJ_ARMATURE)) {
		gameobj->GetDeformer()->Update();
	}

	visit_child_game_objects(gameobj->GetNode(), [](KX_GameObject *child) {
		if (child->GetDeformer()) {
			child->GetDeformer()->Update();
		}
		return true;
	});

	armature_deform_verts_set_threading(true);

	if (doProfiling) {
		// set time elapsed.
		gameobj->SetDebugTimeProfiling(KX_GameObject::DebugProfilingType::TIME_ANIMATION, timeProfiling);
	}
}

/* One pool task per object locked the scheduler and woke a thread per push: with 400 armatures that
 * was ~21% of the main thread (mostly pthread_mutex_lock). Objects go in blocks instead, a few per
 * thread so uneven objects still balance. Runs `func` for every object, then waits. */
struct AnimTaskChunk {
	KX_GameObject *const *objects;
	size_t count;
	TaskRunFunction func;
};

static void anim_chunk_task(TaskPool *pool, void *taskdata, int threadid)
{
	const AnimTaskChunk *chunk = (const AnimTaskChunk *)taskdata;
	for (size_t i = 0; i < chunk->count; i++) {
		chunk->func(pool, chunk->objects[i], threadid);
	}
}

static void anim_run_in_chunks(TaskPool *pool, TaskRunFunction func, const std::vector<KX_GameObject *>& objects)
{
	if (objects.empty()) {
		return;
	}
	const size_t threads = (size_t)std::max(1, BLI_task_scheduler_num_threads(KX_GetActiveEngine()->GetTaskScheduler()));
	const size_t per_chunk = std::max<size_t>(1, objects.size() / (threads * 4));
	std::vector<AnimTaskChunk> chunks;
	chunks.reserve(objects.size() / per_chunk + 1);
	for (size_t start = 0; start < objects.size(); start += per_chunk) {
		chunks.push_back({objects.data() + start, std::min(per_chunk, objects.size() - start), func});
	}
	for (AnimTaskChunk& chunk : chunks) {
		BLI_task_pool_push(pool, anim_chunk_task, &chunk, false, TASK_PRIORITY_LOW);
	}
#ifdef WITH_PYTHON
	/* A Python driver (shape key) evaluated by a worker takes the GIL: waiting while holding it deadlocks. */
	PyThreadState *pystate = PyGILState_Check() ? PyEval_SaveThread() : nullptr;
#endif
	BLI_task_pool_work_and_wait(pool);
#ifdef WITH_PYTHON
	if (pystate) {
		PyEval_RestoreThread(pystate);
	}
#endif
}

bool KX_Scene::UpdateAnimations(double curtime, bool restrict)
{
	if (restrict) {
		const double animTimeStep = 1.0 / m_blenderScene->r.frs_sec;

		/* Don't update if the time step is too small and if we are not asking for redundant
		 * updates like for different culling passes. */
		if ((curtime - m_previousAnimTime) < animTimeStep && curtime != m_previousAnimTime) {
			return false;
		}

		// Sanity/debug print to make sure we're actually going at the fps we want (should be close to animTimeStep)
		// CM_Debug("Anim fps: " << 1.0 / (curtime - m_previousAnimTime));
		m_previousAnimTime = curtime;
	}

	m_animationPoolData.curtime = curtime;

	// Pre-populate the needs_update cache on the main thread before dispatching: pass 1 (below) only
	// ever assigns to existing keys from multiple threads, never inserts, so no rehash can race.
	// GetDoAnimations() is NOT a pure getter: with setHalfAnimations() it toggles m_bDoAnimations on
	// every call. It must be evaluated exactly once per object per update, and the same result used both
	// to create the cache entry and to dispatch the task. Calling it twice (once per loop) returned false
	// then true for half-animated objects, so their tasks inserted into the unordered_map from worker
	// threads, racing a rehash; the corrupted map then fed garbage/duplicate objects to the deform pass
	// (concurrent ApplyPose -> BKE_pose_where_is -> iksolver on the same pose: crash).
	m_animNeedsUpdateCache.clear();
	std::vector<KX_GameObject *> poseTasks;
	poseTasks.reserve(m_animatedlist.size());
	for (KX_GameObject *gameobj : m_animatedlist) {
		if (!gameobj->IsActionsSuspended() && gameobj->GetDoAnimations()) {
			// emplace() ignores duplicates, so one object never gets two concurrent pose tasks.
			if (m_animNeedsUpdateCache.emplace(gameobj, false).second) {
				poseTasks.push_back(gameobj);
			}
		}
	}

	anim_run_in_chunks(m_animationPool, UpdateAnimPoseTask, poseTasks);

	// Keep work from earlier catch-up steps even if the next pose pass skips this object.
	// Workers have finished; insertions and removal callbacks stay on the main thread.
	for (const auto &entry : m_animNeedsUpdateCache) {
		if (entry.second) {
			m_pendingAnimationDeformers.insert(entry.first);
		}
	}

	// Animation Events: the animation tasks above queue the reached triggers per object, so the
	// Python functions are called only now, on the main thread, once every task finished.
	// Collected first, the callbacks may change the animated objects list.
	std::vector<std::pair<KX_GameObject *, KX_AnimationEventManager::EventCall>> eventCalls;
	std::vector<KX_AnimationEventManager::EventCall> objectCalls;
	for (KX_GameObject *gameobj : m_animatedlist) {
		KX_AnimationEventManager *eventManager = gameobj->GetAnimationEventManager();
		if (!eventManager) {
			continue;
		}

		objectCalls.clear();
		eventManager->TakeEventsToCall(objectCalls);
		for (const KX_AnimationEventManager::EventCall& call : objectCalls) {
			eventCalls.emplace_back(gameobj, call);
		}
	}

#ifdef WITH_PYTHON
	if (!eventCalls.empty()) {
		PyGILState_STATE gilstate = PyGILState_Ensure();

		// Nested when a callback renders to a texture, which updates the animations again.
		const bool wasRunning = m_runningAnimationEvents;
		m_runningAnimationEvents = true;

		for (const std::pair<KX_GameObject *, KX_AnimationEventManager::EventCall>& item : eventCalls) {
			KX_GameObject *gameobj = item.first;
			PyObject *function = item.second.first->GetPyEventFunction();
			// Events used only by an Animation Event sensor have no Python function.
			if (!function) {
				continue;
			}

			// "N" steals the new proxy reference.
			PyObject *args = Py_BuildValue("(Ns)", gameobj->GetProxy(), item.second.second);
			PyObject *ret = args ? PyObject_Call(function, args, nullptr) : nullptr;
			Py_XDECREF(args);

			if (ret) {
				Py_DECREF(ret);
			}
			else {
				EXP_ReportPythonDiagnostic("scene.animation.event", gameobj->GetName().c_str());
				PyErr_Print();
				PyErr_Clear();
			}
		}

		m_runningAnimationEvents = wasRunning;
		PyGILState_Release(gilstate);
	}
#endif  // WITH_PYTHON

	// Armatures stay registered: their pose can be driven by constraints and child deformers even
	// without a KX action. Ordinary objects need this list only while one of their action layers is
	// active. This runs after event callbacks so an action restarted by its final event remains in
	// the list for the next frame.
	m_animatedlist.erase(std::remove_if(m_animatedlist.begin(), m_animatedlist.end(),
	                                    [](KX_GameObject *gameobj) {
		                                    return gameobj->GetGameObjectType() != SCA_IObject::OBJ_ARMATURE &&
		                                           !gameobj->HasActiveActions();
	                                    }),
	                     m_animatedlist.end());

	return true;
}

void KX_Scene::UpdateAnimationDeformers(bool applyToMesh)
{
	if (applyToMesh) {
		const std::vector<KX_GameObject *> deformTasks(m_pendingAnimationDeformers.begin(), m_pendingAnimationDeformers.end());
		anim_run_in_chunks(m_animationPool, UpdateAnimDeformTask, deformTasks);
	}
	m_pendingAnimationDeformers.clear();
}

void KX_Scene::LogicUpdateFrame(double curtime)
{
	// Python components and actuators are separate lines of the profile.
	KX_TimeCategoryLogger& logger = KX_GetActiveEngine()->GetLogger();
	logger.StartLog(KX_KetsjiEngine::tc_components);
	m_componentManager.UpdateComponents();

	logger.StartLog(KX_KetsjiEngine::tc_actuators);
	m_logicmgr->UpdateFrame(curtime);

	// 3D Audio Update. (only for speakers)
	if (m_audio3d_frames >= m_audio3d_update) {
		for (KX_Speaker *speaker : m_speakerlist) {
			// Don't update speakers on inactive layer.
			if ((speaker->GetLayer() & GetBlenderScene()->lay) != 0) {
				speaker->Update();
			}
		}
		UpdateReverbAreas();
		m_audio3d_frames = 0;
	}
  else {
    m_audio3d_frames++;
  }
}

void KX_Scene::LogicEndFrame()
{
	m_logicmgr->EndFrame();

	// Breaks queued by this frame's collisions; the broken objects are removed just below.
	m_destructionManager.Update(KX_GetActiveEngine()->GetFrameStep());

	RemoveEuthanasyObjects();

	//prepare obstacle simulation for new frame
	if (m_obstacleSimulation) {
		m_obstacleSimulation->UpdateObstacles();
	}

	for (KX_NavMeshObject *navmesh : m_dynamicNavMeshes) {
		navmesh->UpdateObstacles(m_navObstacles);
	}

	for (KX_FontObject *font : m_fontlist) {
		font->UpdateTextFromProperty();
	}
}

void KX_Scene::UpdateParents()
{
	// We use the SG dynamic list
	SG_Node *node;

	int updatedNodes = 0;
	while ((node = SG_Node::GetNextScheduled(m_sghead))) {
		if (CM_WorkAuditGet()) {
			CM_WorkAuditCount(true, static_cast<KX_GameObject *>(node->GetClientObject())->GetName());
		}
		node->UpdateWorldData();
		++updatedNodes;
	}
	CM_WorkCount(CM_WORK_SCENE_NODE_UPDATES, updatedNodes);

	// The list must be empty here
	BLI_assert(m_sghead.Empty());
	// Some nodes may be ready for reschedule, move them to schedule list for next time.
	while ((node = SG_Node::GetNextRescheduled(m_sghead))) {
		node->Schedule(m_sghead);
	}
}

void KX_Scene::RenderBuckets(const std::vector<KX_GameObject *>& objects, RAS_Rasterizer::DrawType drawingMode, const mt::mat3x4& cameratransform,
                             RAS_Rasterizer *rasty, RAS_OffScreen *offScreen)
{
	for (KX_GameObject *gameobj : objects) {
		/* This function update all mesh slot info (e.g culling, color, matrix) from the game object.
		 * It's done just before the render to be sure of the object color and visibility. */
		gameobj->UpdateBuckets();
	}

	/* Between passes 2D filters and others bind textures without telling GPU_texture_bind_cached(). */
	GPU_texture_unit_cache_reset();
	m_bucketmanager->SetDepthPrepass((m_depthPrepassOverride >= 0) ? (m_depthPrepassOverride != 0) :
	                                 (m_autoDepthPrepass || (m_blenderScene->gm.lodflag & SCE_DEPTH_PREPASS) != 0));
	if (KX_EngineProfiler::Enabled()) {
		/* GPU time per pass: the span before the pass goes to "pass.other", the pass itself to its own stage. */
		static const int idOther = KX_EngineProfiler::Register("pass.other");
		static const int idPass[RAS_Rasterizer::RAS_DRAW_MAX] = {
			KX_EngineProfiler::Register("pass.wireframe"), KX_EngineProfiler::Register("pass.main"),
			KX_EngineProfiler::Register("pass.renderer"), KX_EngineProfiler::Register("pass.shadow"),
			KX_EngineProfiler::Register("pass.collision")};
		KX_EngineProfiler::GpuStamp(idOther);
		m_bucketmanager->Renderbuckets(drawingMode, cameratransform, rasty, offScreen);
		KX_EngineProfiler::GpuStamp(idPass[drawingMode]);
	}
	else {
		m_bucketmanager->Renderbuckets(drawingMode, cameratransform, rasty, offScreen);
	}
	KX_BlenderMaterial::EndFrame(rasty);
}

void KX_Scene::RenderTextureRenderers(KX_TextureRendererManager::RendererCategory category, RAS_Rasterizer *rasty,
                                      RAS_OffScreen *offScreen, KX_Camera *camera, const RAS_Rect& viewport, const RAS_Rect& area)
{
	m_rendererManager->Render(category, rasty, offScreen, camera, viewport, area);
}

void KX_Scene::UpdateObjectLods(KX_Camera *cam, const std::vector<KX_GameObject *>& objects)
{
	const mt::vec3& cam_pos = cam->NodeGetWorldPosition();
	const float lodfactor = cam->GetLodDistanceFactor();

	if (m_lodWarmLevel >= 0) {
		for (KX_GameObject *gameobj : objects) {
			gameobj->ShowLodLevel(m_lodWarmLevel);
		}
		return;
	}

	for (KX_GameObject *gameobj : objects) {
		gameobj->UpdateLod(this, cam_pos, lodfactor);
	}
}

void KX_Scene::SetLodHysteresis(bool active)
{
	m_isActivedHysteresis = active;
}

bool KX_Scene::IsActivedLodHysteresis() const
{
	return m_isActivedHysteresis;
}

void KX_Scene::SetLodHysteresisValue(int hysteresisvalue)
{
	m_lodHysteresisValue = hysteresisvalue;
}

int KX_Scene::GetLodHysteresisValue() const
{
	return m_lodHysteresisValue;
}

void KX_Scene::UpdateRainAura(double time)
{
	const World *world = m_blenderScene ? m_blenderScene->world : nullptr;
	const bool enabled = world && (world->weather_flag & WO_WEATHER_RAIN) && (world->weather_flag & WO_WEATHER_RAIN_AURA);
	if (!m_rainAura) {
		if (!enabled) {
			return;
		}
		m_rainAura.reset(new KX_RainAura());
	}
	m_rainAura->Update(this, GetActiveCamera(), world, time);
}

KX_RainAura *KX_Scene::GetRainAura() const
{
	return m_rainAura.get();
}

KX_RainSurfaceMask *KX_Scene::GetRainSurfaceMask()
{
	if (!m_rainSurfaceMask) {
		m_rainSurfaceMask.reset(new KX_RainSurfaceMask());
	}
	return m_rainSurfaceMask.get();
}

KX_RainShelterMap *KX_Scene::GetRainShelterMap()
{
	if (!m_rainShelterMap) {
		m_rainShelterMap.reset(new KX_RainShelterMap());
	}
	return m_rainShelterMap.get();
}

void KX_Scene::UpdateRainLightning(double time)
{
	const World *world = m_blenderScene ? m_blenderScene->world : nullptr;
	// World Sound > Effects: the Rain sounds loop while it rains.
	if (world && (world->weather_flag & WO_WEATHER_RAIN) && !(world->weather_sound_mute & WO_WEATHER_RAIN)) {
		KX_AudioManager *audio = KX_GetActiveEngine() ? KX_GetActiveEngine()->GetAudioManager() : nullptr;
		if (audio) {
			// The camera under a rain_shelter (seen by the last rain render): quieter rain.
			audio->ReportRain(m_rainShelterMap && m_rainShelterMap->IsCameraCovered());
		}
	}
	if (!m_rainLightning) {
		if (!world || !(world->weather_flag & WO_WEATHER_RAIN) || !(world->weather_flag & WO_WEATHER_RAIN_LIGHTNING)) {
			return;
		}
		m_rainLightning.reset(new KX_RainLightning());
	}
	m_rainLightning->Update(this, GetActiveCamera(), world, time);
}

void KX_Scene::AddLightningEmitter(KX_GameObject *gameobj)
{
	if (!m_rainLightning) {
		m_rainLightning.reset(new KX_RainLightning());
	}
	m_rainLightning->AddEmitter(gameobj);
}

bool KX_Scene::StrikeLightningAt(KX_GameObject *gameobj, bool bolt)
{
	if (!m_rainLightning || !m_rainLightning->HasEmitter(gameobj)) {
		return false;
	}
	m_rainLightning->StrikeAt(gameobj, bolt);
	return true;
}

KX_RainLightning *KX_Scene::GetRainLightning() const
{
	return m_rainLightning.get();
}

void KX_Scene::StrikeLightning(bool bolt)
{
	if (!m_rainLightning) {
		m_rainLightning.reset(new KX_RainLightning());
	}
	m_rainLightning->Strike(bolt);
}

void KX_Scene::UpdateGpuParticleEmitters(float deltaTime)
{
	for (KX_GameObject *gameobj : m_gpuParticleObjects) {
		// Fase N: simulating an invisible emitter is wasted work with nothing to show for it --
		// skip the whole update, not just the draw. Independent from gpu_particles.enabled,
		// which the object stays visible under (e.g. a wheel that keeps spinning without dust).
		// Also honor frustum culling (Override Culling included) so emitters outside the
		// active camera's view don't keep spawning particles unseen.
		// An Empty emitter has no bounds to cull with (it stays culled), so it always counts as in view.
		if (gameobj->GetVisible() && (!gameobj->GetCullingNode().GetCulled() || gameobj->HasStaticParticles() ||
		                              gameobj->GetMeshList().empty())) {
			gameobj->UpdateParticles(deltaTime);
		}
	}

	for (std::unique_ptr<KX_ParticleBlast> &blast : m_particleBlasts) {
		blast->age += deltaTime;
		for (std::unique_ptr<RAS_ParticleBuffer> &buffer : blast->buffers) {
			if (buffer) {
				buffer->Update(deltaTime, blast->position);
			}
		}
	}
	m_particleBlasts.erase(std::remove_if(m_particleBlasts.begin(), m_particleBlasts.end(),
	                                      [](const std::unique_ptr<KX_ParticleBlast> &blast) { return blast->age > blast->life; }),
	                       m_particleBlasts.end());

	if (m_flashLight && m_flashLife > 0.0f) {
		m_flashAge += deltaTime;
		RAS_ILightObject *light = m_flashLight->GetLightData();
		if (m_flashAge >= m_flashLife) {
			m_flashLife = 0.0f;
			light->m_energy = 0.0f;
		}
		else {
			// Quick rise (first 8%), then a soft fade with a little fire flicker.
			const float t = m_flashAge / m_flashLife;
			const float rise = std::min(1.0f, t / 0.08f);
			const float fall = (1.0f - t) * (1.0f - t);
			const float flicker = 0.85f + 0.15f * std::sin(m_flashAge * 61.0f) * std::sin(m_flashAge * 23.0f);
			light->m_energy = m_flashEnergy * rise * fall * flicker;
		}
	}
}

void KX_Scene::FlashExplosionLight(const mt::vec3 &position, const RangeExplosiveSettings &settings)
{
	if (!m_flashLight) {
		return;
	}
	// Indexed by EXPLOSIVE_PARTICLES_* (Small, Medium, Large, Huge, Tiny), like the burst.
	static const float kScales[5] = {0.5f, 1.0f, 2.0f, 3.5f, 0.25f};
	const float scale = kScales[std::max(0, std::min(4, (int)settings.particle_size))];
	const int style = std::max(0, std::min(3, (int)settings.particle_style));
	const KX_BlastLayer *layers = kBlastStyles[style];
	// Light of each style (Fire, Electric, Concrete, Water) and how strong it is: the fireball
	// ramp is white-hot in the particles, its light is the orange of the flames.
	static const float kLightColor[4][4] = {
		{1.0f, 0.5f, 0.18f, 1.0f}, {0.45f, 0.7f, 1.0f, 1.0f}, {1.0f, 0.62f, 0.32f, 0.45f}, {0.7f, 0.85f, 1.0f, 0.25f}};
	mt::vec3 color(kLightColor[style][0], kLightColor[style][1], kLightColor[style][2]);
	float strength = kLightColor[style][3];
	float duration = 1.0f;
	// Set in the panel (flash_strength > 0): the user's color, strength and duration.
	if (settings.flash_strength > 0.0f) {
		color = mt::vec3(settings.flash_color[0], settings.flash_color[1], settings.flash_color[2]);
		strength = settings.flash_strength;
		duration = std::max(settings.flash_duration, 0.1f);
	}
	// Older files: a user fire color tints the light by the same ratio as the fireball.
	else if (settings.flags & EXPLOSIVE_PARTICLE_COLORS) {
		for (int i = 0; i < 3; ++i) {
			color[i] *= settings.fire_color[i] / std::max(layers[0].color[i], 0.01f);
		}
		const float peak = std::max(color[0], std::max(color[1], color[2]));
		if (peak > 1.0f) {
			color /= peak;
		}
	}

	RAS_ILightObject *light = m_flashLight->GetLightData();
	light->m_color = color;
	// Reach grows with the blast: the radius of the explosion when set, else the size preset.
	light->m_distance = std::max(settings.radius * 2.0f, 8.0f * scale);
	m_flashEnergy = 2.5f * std::sqrt(scale) * strength;
	m_flashLife = (0.3f + 0.25f * scale) * duration;
	m_flashAge = 0.0f;
	// Lift it into the fireball so the floor around is lit, not one hot spot under it.
	m_flashLight->NodeSetWorldPosition(position + mt::vec3(0.0f, 0.0f, 1.0f * scale + 0.5f));
	m_flashLight->NodeUpdate();
}

void KX_Scene::GetExplosionStyleColors(int style, float fire[3], float smoke[3], float spark[3])
{
	const KX_BlastLayer *layers = kBlastStyles[std::max(0, std::min(3, style))];
	float *colors[3] = {fire, smoke, spark};
	for (int i = 0; i < 3; ++i) {
		std::copy(layers[i].color, layers[i].color + 3, colors[i]);
	}
}

void KX_Scene::SpawnParticleExplosion(const mt::vec3 &position, const RangeExplosiveSettings &settings)
{
	// Indexed by EXPLOSIVE_PARTICLES_* (Small, Medium, Large, Huge, Tiny).
	static const float kScales[5] = {0.5f, 1.0f, 2.0f, 3.5f, 0.25f};
	const float scale = kScales[std::max(0, std::min(4, (int)settings.particle_size))];
	const KX_BlastLayer *layers = kBlastStyles[std::max(0, std::min(3, (int)settings.particle_style))];

	// Files saved before the colors/amounts existed use the style preset as is.
	const bool custom = (settings.flags & EXPLOSIVE_PARTICLE_COLORS) != 0;
	const float *colors[3] = {settings.fire_color, settings.smoke_color, settings.spark_color};
	const float amounts[3] = {settings.fire_amount, settings.smoke_amount, settings.spark_amount};
	const float speed = custom ? settings.blast_speed : 1.0f;

	std::unique_ptr<KX_ParticleBlast> blast(new KX_ParticleBlast());
	blast->position = position;
	for (int i = 0; i < 3; ++i) {
		const float life = (custom && i == 1) ? settings.smoke_duration : 1.0f;
		blast->buffers[i] = KX_MakeBlastLayer(layers[i], scale, custom ? colors[i] : nullptr,
		                                      custom ? amounts[i] : 1.0f, speed, life);
		if (blast->buffers[i]) {
			blast->life = std::max(blast->life, blast->buffers[i]->GetLifetime());
		}
	}
	m_particleBlasts.push_back(std::move(blast));
}

void KX_Scene::DrawParticleBlasts(const mt::mat4 &view, const mt::mat4 &projection, unsigned int softDepthTex)
{
	for (std::unique_ptr<KX_ParticleBlast> &blast : m_particleBlasts) {
		for (std::unique_ptr<RAS_ParticleBuffer> &buffer : blast->buffers) {
			if (buffer) {
				buffer->Draw(view, projection, softDepthTex);
			}
		}
	}
}

void KX_Scene::AddGpuParticleObject(KX_GameObject *gameobj)
{
	if (std::find(m_gpuParticleObjects.begin(), m_gpuParticleObjects.end(), gameobj) == m_gpuParticleObjects.end()) {
		m_gpuParticleObjects.push_back(gameobj);
	}
}

void KX_Scene::RemoveGpuParticleObject(KX_GameObject *gameobj)
{
	m_gpuParticleObjects.erase(std::remove(m_gpuParticleObjects.begin(), m_gpuParticleObjects.end(), gameobj),
	                            m_gpuParticleObjects.end());
}

const std::vector<KX_GameObject *> &KX_Scene::GetGpuParticleObjects() const
{
	return m_gpuParticleObjects;
}

void KX_Scene::AddGpuParticleColliderObject(KX_GameObject *gameobj)
{
	if (std::find(m_gpuParticleColliderObjects.begin(), m_gpuParticleColliderObjects.end(), gameobj) == m_gpuParticleColliderObjects.end()) {
		m_gpuParticleColliderObjects.push_back(gameobj);
	}
}

void KX_Scene::RemoveGpuParticleColliderObject(KX_GameObject *gameobj)
{
	m_gpuParticleColliderObjects.erase(std::remove(m_gpuParticleColliderObjects.begin(), m_gpuParticleColliderObjects.end(), gameobj),
	                                    m_gpuParticleColliderObjects.end());
}

const std::vector<KX_GameObject *> &KX_Scene::GetGpuParticleColliderObjects() const
{
	return m_gpuParticleColliderObjects;
}

void KX_Scene::AddReverbAreaObject(KX_GameObject *gameobj)
{
	if (std::find(m_reverbAreaObjects.begin(), m_reverbAreaObjects.end(), gameobj) == m_reverbAreaObjects.end()) {
		m_reverbAreaObjects.push_back(gameobj);
	}
}

void KX_Scene::RemoveReverbAreaObject(KX_GameObject *gameobj)
{
	CM_ListRemoveIfFound(m_reverbAreaObjects, gameobj);
}

/* Influence (0..1) of a reverb area at a world position. The position is taken into the Empty's
 * local space and divided by its half size (empty_drawsize * scale), so the outer bounds are 1
 * on every axis whatever the rotation or non-uniform scale: a sphere becomes an ellipsoid and a
 * box follows its rotation. Full effect up to inner_factor, linear fade out to the edge. */
static float reverb_area_influence(KX_GameObject *areaobj, const RangeReverbAreaSettings &ra, const mt::vec3 &listener)
{
	const Object *blenderobj = areaobj->GetBlenderObject();
	const float drawsize = blenderobj->empty_drawsize;
	const mt::vec3 &scale = areaobj->NodeGetWorldScaling();

	const mt::vec3 local = areaobj->NodeGetWorldOrientation().Transpose() * (listener - areaobj->NodeGetWorldPosition());
	float u[3];
	for (unsigned short i = 0; i < 3; ++i) {
		const float halfsize = std::fabs(scale[i] * drawsize);
		if (halfsize < 1e-6f) {
			return 0.0f;
		}
		u[i] = local[i] / halfsize;
	}

	const float dist = (ra.shape == REVERB_AREA_SHAPE_BOX) ?
		std::max(std::fabs(u[0]), std::max(std::fabs(u[1]), std::fabs(u[2]))) :
		std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);

	/* inner_factor 0 = struct never initialized in the editor (flag set from Python): use the
	 * editor default. */
	const float inner = (ra.inner_factor > 0.0f) ? CLAMPIS(ra.inner_factor, 0.4f, 0.99f) : 0.8f;
	return CLAMPIS((1.0f - dist) / (1.0f - inner), 0.0f, 1.0f);
}

void KX_Scene::UpdateReverbAreas()
{
	if (m_reverbAreaObjects.empty() && !m_reverbAreasActive) {
		return;
	}

	const RangeReverbAreaSettings *best = nullptr;
	float bestInfluence = 0.0f;
	int bestPriority = 0;

	KX_Camera *listener = GetActiveCamera();
	if (listener) {
		const mt::vec3 &listenerPos = listener->NodeGetWorldPosition();
		for (KX_GameObject *areaobj : m_reverbAreaObjects) {
			// Areas on inactive layers are templates for addObject, not placed in the level.
			if ((areaobj->GetLayer() & GetBlenderScene()->lay) == 0) {
				continue;
			}
			const RangeReverbAreaSettings &ra = areaobj->GetBlenderObject()->reverb_area;
			const float influence = reverb_area_influence(areaobj, ra, listenerPos);
			if (influence <= 0.0f) {
				continue;
			}
			// The strongest area wins; priority only breaks ties (e.g. a room nested in a cave,
			// both at full strength), so walking into a fade band never cuts the reverb down.
			const bool stronger = influence > bestInfluence + 1e-4f;
			const bool tieWins = std::fabs(influence - bestInfluence) <= 1e-4f && ra.priority > bestPriority;
			if (!best || stronger || tieWins) {
				best = &ra;
				bestInfluence = influence;
				bestPriority = ra.priority;
			}
		}
	}

	for (KX_Speaker *speaker : m_speakerlist) {
		if ((speaker->GetLayer() & GetBlenderScene()->lay) != 0) {
			speaker->ApplyAreaReverb(best, bestInfluence);
		}
	}

	// World Sound modules with Use Reverb Areas get the same area as the speakers.
	if (KX_AudioManager *audioManager = KX_GetActiveEngine()->GetAudioManager()) {
		audioManager->SetAreaReverb(best, bestInfluence);
	}

	m_reverbAreasActive = !m_reverbAreaObjects.empty();
}

void KX_Scene::AddStaticShadowCasterObject(KX_GameObject *gameobj)
{
	if (std::find(m_staticShadowCasterObjects.begin(), m_staticShadowCasterObjects.end(), gameobj) == m_staticShadowCasterObjects.end()) {
		m_staticShadowCasterObjects.push_back(gameobj);
		m_staticShadowCasterListDirty = true;
	}
}

void KX_Scene::RemoveStaticShadowCasterObject(KX_GameObject *gameobj)
{
	m_staticShadowCasterObjects.erase(std::remove(m_staticShadowCasterObjects.begin(), m_staticShadowCasterObjects.end(), gameobj),
	                                   m_staticShadowCasterObjects.end());
	m_staticShadowCasterListDirty = true;
}

const std::vector<KX_GameObject *> &KX_Scene::GetStaticShadowCasterObjects() const
{
	return m_staticShadowCasterObjects;
}

void KX_Scene::AddDynamicShadowCasterObject(KX_GameObject *gameobj)
{
	if (std::find(m_dynamicShadowCasterObjects.begin(), m_dynamicShadowCasterObjects.end(), gameobj) == m_dynamicShadowCasterObjects.end()) {
		m_dynamicShadowCasterObjects.push_back(gameobj);
	}
}

void KX_Scene::RemoveDynamicShadowCasterObject(KX_GameObject *gameobj)
{
	m_dynamicShadowCasterObjects.erase(std::remove(m_dynamicShadowCasterObjects.begin(), m_dynamicShadowCasterObjects.end(), gameobj),
	                                    m_dynamicShadowCasterObjects.end());
}

const std::vector<KX_GameObject *> &KX_Scene::GetDynamicShadowCasterObjects() const
{
	return m_dynamicShadowCasterObjects;
}

bool KX_Scene::IsStaticShadowCasterListDirty() const
{
	return m_staticShadowCasterListDirty;
}

void KX_Scene::ClearStaticShadowCasterListDirty()
{
	m_staticShadowCasterListDirty = false;
}

void KX_Scene::UpdateObjectActivity()
{
	if (!m_activityCulling) {
		return;
	}

	// Activity culling follows the same reference as the other distance-based
	// optimizations: the active game camera today, and the Player reference when
	// it is introduced. This avoids treating an inactive editor/cutscene camera
	// as a reason to keep objects active.
	KX_Camera *activeCamera = GetActiveCamera();
	if (!activeCamera || !activeCamera->GetActivityCulling()) {
		return;
	}

	// Refresh here because activity is evaluated at the beginning of the
	// simulation frame, before the post-physics refresh used by rendering.
	UpdateOptimizationReference();
	const mt::vec3& referencePosition = GetOptimizationReferencePosition();

	for (KX_GameObject *gameobj : m_cullinglist) {
		const mt::vec3& obpos = gameobj->NodeGetWorldPosition();
		gameobj->UpdateActivity((obpos - referencePosition).LengthSquared());
	}
}

KX_NetworkMessageScene *KX_Scene::GetNetworkMessageScene() const
{
	return m_networkScene;
}

void KX_Scene::SetNetworkMessageScene(KX_NetworkMessageScene *netScene)
{
	m_networkScene = netScene;
}

PHY_IPhysicsEnvironment *KX_Scene::GetPhysicsEnvironment() const
{
	return m_physicsEnvironment;
}

void KX_Scene::SetPhysicsEnvironment(PHY_IPhysicsEnvironment *physEnv)
{
	m_physicsEnvironment = physEnv;
	if (m_physicsEnvironment) {
		KX_CollisionEventManager *collisionmgr = new KX_CollisionEventManager(m_logicmgr, physEnv);
		m_logicmgr->RegisterEventManager(collisionmgr);
	}
}

void KX_Scene::SetGravity(const mt::vec3& gravity)
{
	m_physicsEnvironment->SetGravity(gravity[0], gravity[1], gravity[2]);
	// A change made during an earthquake becomes its new rest value.
	m_earthquakeBaseGravity = gravity;
}

mt::vec3 KX_Scene::GetGravity() const
{
	return m_physicsEnvironment->GetGravity();
}

void KX_Scene::SetSuspendedDelta(double suspendeddelta)
{
	m_suspendedDelta = suspendeddelta;
}

double KX_Scene::GetSuspendedDelta() const
{
	return m_suspendedDelta;
}

Scene *KX_Scene::GetBlenderScene() const
{
	return m_blenderScene;
}

static void MergeScene_LogicBrick(SCA_ILogicBrick *brick, KX_Scene *from, KX_Scene *to)
{
	SCA_LogicManager *logicmgr = to->GetLogicManager();

	brick->Replace_IScene(to);
	brick->Replace_NetworkScene(to->GetNetworkMessageScene());
	brick->SetLogicManager(to->GetLogicManager());

	/* If we end up replacing a KX_CollisionEventManager, we need to make sure
	 * physics controllers are properly in place. In other words, do this
	 * after merging physics controllers.
	 */
	SCA_ISensor *sensor = dynamic_cast<SCA_ISensor *>(brick);
	if (sensor) {
		sensor->Replace_EventManager(logicmgr);
	}

	SCA_2DFilterActuator *filter_actuator = dynamic_cast<SCA_2DFilterActuator *>(brick);
	if (filter_actuator) {
		filter_actuator->SetScene(to, to->Get2DFilterManager());
	}

	// The source scene's obstacle simulation is destroyed with it.
	KX_SteeringActuator *steering_actuator = dynamic_cast<KX_SteeringActuator *>(brick);
	if (steering_actuator) {
		steering_actuator->SetObstacleSimulation(to->GetObstacleSimulation());
	}
}

static void MergeScene_GameObject(KX_GameObject *gameobj, KX_Scene *to, KX_Scene *from)
{
	const SCA_ActuatorList& actuators = gameobj->GetActuators();
	for (SCA_IActuator *actuator : actuators) {
		MergeScene_LogicBrick(actuator, from, to);
	}

	const SCA_SensorList& sensors = gameobj->GetSensors();
	for (SCA_ISensor *sensor : sensors) {
		MergeScene_LogicBrick(sensor, from, to);
	}

	const SCA_ControllerList& controllers = gameobj->GetControllers();
	for (SCA_IController *controller : controllers) {
		MergeScene_LogicBrick(controller, from, to);
	}

	// Graphics controller.
	PHY_IGraphicController *graphicCtrl = gameobj->GetGraphicController();
	if (graphicCtrl) {
		// Should update the m_cullingTree.
		graphicCtrl->SetPhysicsEnvironment(to->GetPhysicsEnvironment());
	}

	PHY_IPhysicsController *physicsCtrl = gameobj->GetPhysicsController();
	if (physicsCtrl) {
		physicsCtrl->SetPhysicsEnvironment(to->GetPhysicsEnvironment());
	}

	// SG_Node can hold a scene reference.
	SG_Node *sg = gameobj->GetNode();
	if (sg) {
		if (sg->GetClientInfo() == from) {
			sg->SetClientInfo(to);

			// Make sure to grab the children too since they might not be tied to a game object.
			const NodeList& children = sg->GetChildren();
			for (SG_Node *child : children) {
				child->SetClientInfo(to);
			}
		}
	}
	switch (gameobj->GetGameObjectType()) {
		// If the object is a light, update it's scene.
		case SCA_IObject::OBJ_LIGHT:
		{
			static_cast<KX_LightObject *>(gameobj)->UpdateScene(to);
			break;
		}
		// All armatures should be in the animated object list to be umpdated.
		case SCA_IObject::OBJ_ARMATURE:
		{
			to->AddAnimatedObject(gameobj);
			break;
		}
		// Force recreation of text users to link them to the merged scene text material.
		case SCA_IObject::OBJ_TEXT:
		{
			gameobj->RemoveMeshes();
			gameobj->AddMeshUser();
			break;
		}
	}

	// Add the object to the scene's logic manager.
	to->GetLogicManager()->RegisterGameObjectName(gameobj->GetName(), gameobj);
	to->GetLogicManager()->RegisterGameObj(gameobj->GetBlenderObject(), gameobj);

	for (KX_Mesh *meshobj : gameobj->GetMeshList()) {
		// Register the mesh object by name and blender object.
		to->GetLogicManager()->RegisterGameMeshName(meshobj->GetName(), gameobj->GetBlenderObject());
		to->GetLogicManager()->RegisterMeshName(meshobj->GetName(), meshobj);
	}
}

bool KX_Scene::MergeScene(KX_Scene *other)
{
	PHY_IPhysicsEnvironment *env = this->GetPhysicsEnvironment();
	PHY_IPhysicsEnvironment *env_other = other->GetPhysicsEnvironment();

	if ((env == nullptr) != (env_other == nullptr)) {
		// TODO - even when both scenes have NONE physics, the other is loaded with bullet enabled, ???
		CM_FunctionError("physics scenes type differ, aborting\n\tsource " << (int)(env != nullptr) << ", target " << (int)(env_other != nullptr));
		return false;
	}

	m_bucketmanager->Merge(other->GetBucketManager(), this);
	m_waterState.hasWater |= other->m_waterState.hasWater;
	m_boundingBoxManager->Merge(other->GetBoundingBoxManager());
	m_rendererManager->Merge(other->GetTextureRendererManager());
	m_componentManager.Merge(other->GetPythonComponentManager());
	m_destructionManager.Merge(other->GetDestructionManager());

	/* Register the merged objects in this scene's obstacle simulation, as the conversion does.
	 * Before the logic bricks: the steering actuators look their obstacle up there. */
	if (m_obstacleSimulation) {
		for (KX_GameObject *gameobj : *other->GetObjectList()) {
			Object *blenderobject = gameobj->GetBlenderObject();
			if (!blenderobject) {
				continue;
			}
			if (blenderobject->gameflag & OB_HASOBSTACLE) {
				m_obstacleSimulation->AddObstacleForObj(gameobj);
			}
			if (blenderobject->type == OB_MESH && (blenderobject->gameflag & OB_NAVMESH)) {
				m_obstacleSimulation->AddObstaclesForNavMesh(static_cast<KX_NavMeshObject *>(gameobj));
			}
		}
	}

	bool occlusion = false;
	for (KX_GameObject *gameobj : *other->GetObjectList()) {
		MergeScene_GameObject(gameobj, this, other);

		// Add properties to debug list for LibLoad objects.
		if (KX_GetActiveEngine()->GetFlag(KX_KetsjiEngine::AUTO_ADD_DEBUG_PROPERTIES)) {
			AddObjectDebugProperties(gameobj);
		}

		if (gameobj->GetOccluder()) {
			occlusion = true;
		}
	}

	// Libload objects also need to activate DbvtOcclusion if have one.
	if (occlusion) {
		this->SetDbvtOcclusionRes(this->GetBlenderScene()->gm.occlusionRes);
	}

	for (KX_GameObject *gameobj : *other->GetInactiveList()) {
		MergeScene_GameObject(gameobj, this, other);
	}

	if (env) {
		env->MergeEnvironment(env_other);
		EXP_ListValue<KX_GameObject> *otherObjects = other->GetObjectList();

		// List of all physics objects to merge (needed by ReplicateConstraints).
		std::vector<KX_GameObject *> physicsObjects;
		for (KX_GameObject *gameobj : otherObjects) {
			if (gameobj->GetPhysicsController()) {
				physicsObjects.push_back(gameobj);
			}
		}

		for (KX_GameObject *gameobj : physicsObjects) {
			// Replicate all constraints in the right physics environment.
			gameobj->ReplicateConstraints(m_physicsEnvironment, physicsObjects);
		}
	}

	m_objectlist->MergeList(other->GetObjectList());
	other->GetObjectList()->ReleaseAndRemoveAll();
	m_gameFieldCount = -1;
	other->m_gameFieldCount = -1;

	m_inactivelist->MergeList(other->GetInactiveList());
	other->GetInactiveList()->ReleaseAndRemoveAll();
	// emplace() keeps this scene's own entries winning on a name clash, matching the order
	// FindInactiveObjectByName() would see them in after the merge (this scene's objects
	// come before other's in m_inactivelist).
	for (const auto& pair : other->m_inactiveNameIndex) {
		m_inactiveNameIndex.emplace(pair.first, pair.second);
	}
	other->m_inactiveNameIndex.clear();

	m_parentlist->MergeList(other->GetRootParentList());
	other->GetRootParentList()->ReleaseAndRemoveAll();

	// Timed objects keep counting down in the target scene.
	m_tempObjectList.insert(m_tempObjectList.end(), other->m_tempObjectList.begin(), other->m_tempObjectList.end());
	other->m_tempObjectList.clear();

	m_lightlist->MergeList(other->GetLightList());
	other->GetLightList()->ReleaseAndRemoveAll();

	m_cameralist->MergeList(other->GetCameraList());
	other->GetCameraList()->ReleaseAndRemoveAll();

	m_fontlist->MergeList(other->GetFontList());
	other->GetFontList()->ReleaseAndRemoveAll();

	m_speakerlist->MergeList(other->GetSpeakerList());
	other->GetSpeakerList()->ReleaseAndRemoveAll();

	m_renderlist->MergeList(other->GetRenderList());
	other->GetRenderList()->ReleaseAndRemoveAll();

	m_gpuParticleObjects.insert(m_gpuParticleObjects.end(), other->m_gpuParticleObjects.begin(), other->m_gpuParticleObjects.end());
	other->m_gpuParticleObjects.clear();

	m_gpuParticleColliderObjects.insert(m_gpuParticleColliderObjects.end(), other->m_gpuParticleColliderObjects.begin(), other->m_gpuParticleColliderObjects.end());
	other->m_gpuParticleColliderObjects.clear();

	m_reverbAreaObjects.insert(m_reverbAreaObjects.end(), other->m_reverbAreaObjects.begin(), other->m_reverbAreaObjects.end());
	other->m_reverbAreaObjects.clear();

	if (other->m_rainLightning) {
		if (!m_rainLightning) {
			m_rainLightning.reset(new KX_RainLightning());
		}
		m_rainLightning->TakeEmitters(*other->m_rainLightning);
	}

	if (!other->m_staticShadowCasterObjects.empty()) {
		m_staticShadowCasterObjects.insert(m_staticShadowCasterObjects.end(), other->m_staticShadowCasterObjects.begin(), other->m_staticShadowCasterObjects.end());
		other->m_staticShadowCasterObjects.clear();
		m_staticShadowCasterListDirty = true;
	}
	m_dynamicShadowCasterObjects.insert(m_dynamicShadowCasterObjects.end(), other->m_dynamicShadowCasterObjects.begin(), other->m_dynamicShadowCasterObjects.end());
	other->m_dynamicShadowCasterObjects.clear();

	// Activity culling and dynamic navigation loop over their own registries.
	m_cullinglist.insert(m_cullinglist.end(), other->m_cullinglist.begin(), other->m_cullinglist.end());
	other->m_cullinglist.clear();
	m_navObstacles.insert(m_navObstacles.end(), other->m_navObstacles.begin(), other->m_navObstacles.end());
	other->m_navObstacles.clear();
	m_dynamicNavMeshes.insert(m_dynamicNavMeshes.end(), other->m_dynamicNavMeshes.begin(), other->m_dynamicNavMeshes.end());
	other->m_dynamicNavMeshes.clear();

	// Grab any timer properties from the other scene.
	SCA_TimeEventManager *timemgr_other = other->GetTimeEventManager();
	std::vector<EXP_Value *> times = timemgr_other->GetTimeValues();

	for (EXP_Value *time : times) {
		m_timemgr->AddTimeProperty(time);
	}

	return true;
}

bool KX_Scene::GetUseLightScatter() const
{
	return m_useLightScattering;
}

void KX_Scene::SetUseLightScatter(bool enable)
{
	m_useLightScattering = enable;
}

KX_2DFilterManager *KX_Scene::Get2DFilterManager() const
{
	return m_filterManager;
}

RAS_OffScreen *KX_Scene::Render2DFilters(RAS_Rasterizer *rasty, RAS_ICanvas *canvas, RAS_OffScreen *inputofs, RAS_OffScreen *targetofs, const float (&sun_screen_pos)[2])
{
	/* These World Properties deliberately remain optional: existing files that do not
	 * have them continue using the authored World settings. Property Actuators write
	 * the KX_WorldInfo values during logic, before this render pass. */
	World *world = m_blenderScene ? m_blenderScene->world : nullptr;
	if (world && m_worldinfo) {
		if (EXP_Value *enabled = m_worldinfo->GetProperty("vfog_enabled")) {
			if (enabled->GetNumber() != 0.0) world->vfog_flag |= WO_VFOG_ENABLE;
			else world->vfog_flag &= ~WO_VFOG_ENABLE;
		}
		if (EXP_Value *density = m_worldinfo->GetProperty("vfog_density")) {
			world->vfog_density = static_cast<float>(density->GetNumber());
		}
	}

	/* The filter was previously created only while loading an enabled World. Keep
	 * its program after disabling it, then reactivate it without a compilation hitch. */
	if (world && (world->vfog_flag & WO_VFOG_ENABLE)) {
		BuildInFilters filters = {};
		filters.useVFog = true;
		filters.vfog_lod = KX_VFogLodDivisor(world);
		m_filterManager->EnsureVFogFilters(filters);
	}
	for (int pass : {RAS_2DFilterManager::FILTERPASS_VFOG, RAS_2DFilterManager::FILTERPASS_VFOG_IMAGE}) {
		if (RAS_2DFilter *vfog = m_filterManager->GetFilterPass(pass, true)) {
			vfog->SetEnabled(world && (world->vfog_flag & WO_VFOG_ENABLE));
		}
	}

	m_filterManager->ReloadChangedSources();
	// Per scene: an overlay scene without volumes keeps its full SSGI.
	RAS_2DFilter::SetSSGIStrengthScale(GetTextureRendererManager()->GetSSGIScale());
	return m_filterManager->RenderFilters(rasty, canvas, inputofs, targetofs, sun_screen_pos);
}

KX_ObstacleSimulation *KX_Scene::GetObstacleSimulation()
{
	return m_obstacleSimulation;
}

void KX_Scene::AddNavMeshObstacle(KX_GameObject *gameobj, float radius)
{
	for (KX_NavMeshObstacle& obstacle : m_navObstacles) {
		if (obstacle.object == gameobj) {
			obstacle.radius = radius;
			return;
		}
	}
	m_navObstacles.push_back({gameobj, radius});
}

void KX_Scene::RemoveNavMeshObstacle(KX_GameObject *gameobj)
{
	m_navObstacles.erase(std::remove_if(m_navObstacles.begin(), m_navObstacles.end(),
	                                    [gameobj](const KX_NavMeshObstacle& obstacle) { return obstacle.object == gameobj; }),
	                     m_navObstacles.end());
}

void KX_Scene::AddDynamicNavMesh(KX_NavMeshObject *navmesh)
{
	if (std::find(m_dynamicNavMeshes.begin(), m_dynamicNavMeshes.end(), navmesh) == m_dynamicNavMeshes.end()) {
		m_dynamicNavMeshes.push_back(navmesh);
	}
}

void KX_Scene::SetObstacleSimulation(KX_ObstacleSimulation *obstacleSimulation)
{
	m_obstacleSimulation = obstacleSimulation;
}

#ifdef WITH_PYTHON

bool KX_Scene::HasDrawingCallbacks(DrawingCallbackType callbackType) const
{
	PyObject *list = m_drawCallbacks[callbackType];
	return list && PyList_GET_SIZE(list) != 0;
}

void KX_Scene::RunDrawingCallbacks(DrawingCallbackType callbackType, KX_Camera *camera)
{
	PyObject *list = m_drawCallbacks[callbackType];
	if (!list || PyList_GET_SIZE(list) == 0) {
		return;
	}

	if (camera) {
		PyObject *args[1] = {camera->GetProxy()};
		EXP_RunPythonCallBackList(list, args, 0, 1);
		Py_DECREF(args[0]);
	}
	else {
		EXP_RunPythonCallBackList(list, nullptr, 0, 0);
	}
}

void KX_Scene::RunOnRemoveCallbacks()
{
	PyObject *list = m_removeCallbacks;
	if (!list || PyList_GET_SIZE(list) == 0) {
		return;
	}

	PyObject *args[1] = { GetProxy() };
	EXP_RunPythonCallBackList(list, args, 0, 1);
	Py_DECREF(args[0]);
}

PyTypeObject KX_Scene::Type = {
	PyVarObject_HEAD_INIT(nullptr, 0)
	"KX_Scene",
	sizeof(EXP_PyObjectPlus_Proxy),
	0,
	py_base_dealloc,
	0,
	0,
	0,
	0,
	py_base_repr,
	0,
	&Sequence,
	&Mapping,
	0, 0, 0, 0, 0, 0,
	Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE,
	0, 0, 0, 0, 0, 0, 0,
	Methods,
	0,
	0,
	&EXP_Value::Type,
	0, 0, 0, 0, 0, 0,
	py_base_new
};

PyMethodDef KX_Scene::Methods[] = {
	EXP_PYMETHODTABLE_KEYWORDS(KX_Scene, addObject),
	EXP_PYMETHODTABLE_KEYWORDS(KX_Scene, convertObject),
	EXP_PYMETHODTABLE(KX_Scene, end),
	EXP_PYMETHODTABLE(KX_Scene, restart),
	EXP_PYMETHODTABLE(KX_Scene, setQualityPreset),
	EXP_PYMETHODTABLE(KX_Scene, getQualityPreset),
	EXP_PYMETHODTABLE(KX_Scene, replace),
	EXP_PYMETHODTABLE(KX_Scene, suspend),
	EXP_PYMETHODTABLE(KX_Scene, resume),
	EXP_PYMETHODTABLE(KX_Scene, play_cutscene),
	EXP_PYMETHODTABLE(KX_Scene, play_take),
	EXP_PYMETHODTABLE(KX_Scene, stop_cutscene),
	EXP_PYMETHODTABLE(KX_Scene, skip_cutscene),
	EXP_PYMETHODTABLE(KX_Scene, restart_cutscene),
	EXP_PYMETHODTABLE(KX_Scene, release_cutscene_trigger),
	EXP_PYMETHODTABLE(KX_Scene, drawObstacleSimulation),
	EXP_PYMETHODTABLE_KEYWORDS(KX_Scene, explode),

	// Sict style access.
	EXP_PYMETHODTABLE(KX_Scene, get),

	{nullptr, nullptr} // Sentinel
};
static PyObject *Map_GetItem(PyObject *self_v, PyObject *item)
{
	KX_Scene *self = static_cast<KX_Scene *>EXP_PROXY_REF(self_v);
	const char *attr_str = _PyUnicode_AsString(item);
	PyObject *pyconvert;

	if (!self) {
		PyErr_SetString(PyExc_SystemError, "val = scene[key]: KX_Scene, " EXP_PROXY_ERROR_MSG);
		return nullptr;
	}

	if (!self->m_attrDict) {
		self->m_attrDict = PyDict_New();
	}

	if (self->m_attrDict && (pyconvert = PyDict_GetItem(self->m_attrDict, item))) {

		if (attr_str) {
			PyErr_Clear();
		}
		Py_INCREF(pyconvert);
		return pyconvert;
	}
	else {
		if (attr_str) {
			PyErr_Format(PyExc_KeyError, "value = scene[key]: KX_Scene, key \"%s\" does not exist", attr_str);
		}
		else {
			PyErr_SetString(PyExc_KeyError, "value = scene[key]: KX_Scene, key does not exist");
		}
		return nullptr;
	}

}

static int Map_SetItem(PyObject *self_v, PyObject *key, PyObject *val)
{
	KX_Scene *self = static_cast<KX_Scene *>EXP_PROXY_REF(self_v);
	const char *attr_str = _PyUnicode_AsString(key);
	if (!attr_str) {
		PyErr_Clear();
	}

	if (!self) {
		PyErr_SetString(PyExc_SystemError, "scene[key] = value: KX_Scene, " EXP_PROXY_ERROR_MSG);
		return -1;
	}

	if (!self->m_attrDict) {
		self->m_attrDict = PyDict_New();
	}

	if (!val) {
		// del ob["key"]
		int del = 0;

		if (self->m_attrDict) {
			del |= (PyDict_DelItem(self->m_attrDict, key) == 0) ? 1 : 0;
		}

		if (del == 0) {
			if (attr_str) {
				PyErr_Format(PyExc_KeyError, "scene[key] = value: KX_Scene, key \"%s\" could not be set", attr_str);
			}
			else {
				PyErr_SetString(PyExc_KeyError, "del scene[key]: KX_Scene, key could not be deleted");
			}
			return -1;
		}
		else if (self->m_attrDict) {
			// PyDict_DelItem sets an error when it fails.
			PyErr_Clear();
		}
	}
	else {
		// ob["key"] = value
		int set = 0;

		// Lazy init.
		if (!self->m_attrDict) {
			self->m_attrDict = PyDict_New();
		}

		if (PyDict_SetItem(self->m_attrDict, key, val) == 0) {
			set = 1;
		}
		else {
			PyErr_SetString(PyExc_KeyError, "scene[key] = value: KX_Scene, key not be added to internal dictionary");
		}

		if (set == 0) {
			// Pythons error value.
			return -1;

		}
	}

	// Success.
	return 0;
}

static int Seq_Contains(PyObject *self_v, PyObject *value)
{
	KX_Scene *self = static_cast<KX_Scene *>EXP_PROXY_REF(self_v);

	if (!self) {
		PyErr_SetString(PyExc_SystemError, "val in scene: KX_Scene, " EXP_PROXY_ERROR_MSG);
		return -1;
	}

	if (!self->m_attrDict) {
		self->m_attrDict = PyDict_New();
	}

	if (self->m_attrDict && PyDict_GetItem(self->m_attrDict, value)) {
		return 1;
	}

	return 0;
}

PyMappingMethods KX_Scene::Mapping = {
	(lenfunc)nullptr, // inquiry mp_length
	(binaryfunc)Map_GetItem, // binaryfunc mp_subscript
	(objobjargproc)Map_SetItem, // objobjargproc mp_ass_subscript
};

PySequenceMethods KX_Scene::Sequence = {
	nullptr, // Cant set the len otherwise it can evaluate as false.
	nullptr, // sq_concat
	nullptr, // sq_repeat
	nullptr, // sq_item
	nullptr, // sq_slice
	nullptr, // sq_ass_item
	nullptr, // sq_ass_slice
	(objobjproc)Seq_Contains, // sq_contains
	(binaryfunc)nullptr, // sq_inplace_concat
	(ssizeargfunc)nullptr, // sq_inplace_repeat
};

PyObject *KX_Scene::pyattr_get_name(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	return PyUnicode_FromStdString(self->GetName());
}

PyObject *KX_Scene::pyattr_get_objects(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	return self->GetObjectList()->GetProxy();
}

PyObject *KX_Scene::pyattr_get_objects_inactive(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	return self->GetInactiveList()->GetProxy();
}

PyObject *KX_Scene::pyattr_get_unconverted_objects(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	// Names scene.convertObject() can still create: left out at load, not Editor Only nor released.
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	BL_Converter *converter = KX_GetActiveEngine()->GetConverter();
	PyObject *list = PyList_New(0);
	Scene *sce_iter;
	Base *base;
	for (SETLOOPER(self->GetBlenderScene(), sce_iter, base)) {
		Object *ob = base->object;
		if (!self->m_logicmgr->FindGameObjByBlendObj(ob) && !(ob->gameflag & OB_TASK_EDITOR_ONLY) &&
		    !converter->IsObjectDataFreed(ob))
		{
			PyObject *name = PyUnicode_FromString(ob->id.name + 2);
			PyList_Append(list, name);
			Py_DECREF(name);
		}
	}
	return list;
}

PyObject *KX_Scene::pyattr_get_lights(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	return self->GetLightList()->GetProxy();
}

PyObject *KX_Scene::pyattr_get_filter_manager(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	KX_2DFilterManager *filterManager = self->Get2DFilterManager();

	return filterManager->GetProxy();
}

PyObject *KX_Scene::pyattr_get_world(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	KX_WorldInfo *world = self->GetWorldInfo();

	if (world->GetName().empty()) {
		Py_RETURN_NONE;
	}
	else {
		return world->GetProxy();
	}
}

PyObject *KX_Scene::pyattr_get_world_sun(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	KX_GameObject *gameobj = static_cast<KX_GameObject *>(self->GetWorldSun());

	if (gameobj) {
		return gameobj->GetProxy();
	}
	else {
		Py_RETURN_NONE;
	}
}

PyObject *KX_Scene::pyattr_get_texts(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	return self->GetFontList()->GetProxy();
}

PyObject *KX_Scene::pyattr_get_speakers(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
  KX_Scene *self = static_cast<KX_Scene *>(self_v);
  return self->GetSpeakerList()->GetProxy();
}

PyObject *KX_Scene::pyattr_get_cameras(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	return self->GetCameraList()->GetProxy();
}

PyObject *KX_Scene::pyattr_get_takes(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	PyObject *list = PyList_New(0);
	for (const MotionTake *take = (MotionTake *)self->GetBlenderScene()->motion_takes.first; take; take = take->next) {
		PyObject *name = PyUnicode_FromString(take->name);
		PyList_Append(list, name);
		Py_DECREF(name);
	}
	return list;
}

PyObject *KX_Scene::pyattr_get_active_camera(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	KX_Camera *cam = self->GetActiveCamera();
	if (cam) {
		return cam->GetProxy();
	}
	else {
		Py_RETURN_NONE;
	}
}

int KX_Scene::pyattr_set_active_camera(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	KX_Camera *camOb;

	if (!ConvertPythonToCamera(self, value, &camOb, false, "scene.active_camera = value: KX_Scene")) {
		return PY_SET_ATTR_FAIL;
	}

	self->SetActiveCamera(camOb);
	return PY_SET_ATTR_SUCCESS;
}

PyObject *KX_Scene::pyattr_get_overrideCullingCamera(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	KX_Camera *cam = self->GetOverrideCullingCamera();
	if (cam) {
		return cam->GetProxy();
	}
	else {
		Py_RETURN_NONE;
	}
}

int KX_Scene::pyattr_set_overrideCullingCamera(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	KX_Camera *cam;

	if (!ConvertPythonToCamera(self, value, &cam, true, "scene.active_camera = value: KX_Scene")) {
		return PY_SET_ATTR_FAIL;
	}

	self->SetOverrideCullingCamera(cam);
	return PY_SET_ATTR_SUCCESS;
}

static std::map<const std::string, KX_Scene::DrawingCallbackType> callbacksTable = {
	{"pre_draw", KX_Scene::PRE_DRAW},
	{"pre_draw_setup", KX_Scene::PRE_DRAW_SETUP},
	{"post_draw", KX_Scene::POST_DRAW},
	{"thread_logic_1", KX_Scene::THREAD_LOGIC_1}
};

PyObject *KX_Scene::pyattr_get_drawing_callback(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);

	const DrawingCallbackType type = callbacksTable[attrdef->m_name];
	if (!self->m_drawCallbacks[type]) {
		self->m_drawCallbacks[type] = PyList_New(0);
	}

	Py_INCREF(self->m_drawCallbacks[type]);

	return self->m_drawCallbacks[type];
}

int KX_Scene::pyattr_set_drawing_callback(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);

	if (!PyList_CheckExact(value)) {
		PyErr_SetString(PyExc_ValueError, "Expected a list");
		return PY_SET_ATTR_FAIL;
	}

	const DrawingCallbackType type = callbacksTable[attrdef->m_name];

	Py_XDECREF(self->m_drawCallbacks[type]);

	Py_INCREF(value);
	self->m_drawCallbacks[type] = value;

	return PY_SET_ATTR_SUCCESS;
}

PyObject *KX_Scene::pyattr_get_remove_callback(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);

	if (!self->m_removeCallbacks) {
		self->m_removeCallbacks = PyList_New(0);
	}

	Py_INCREF(self->m_removeCallbacks);

	return self->m_removeCallbacks;
}

int KX_Scene::pyattr_set_remove_callback(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);

	if (!PyList_CheckExact(value)) {
		PyErr_SetString(PyExc_ValueError, "Expected a list");
		return PY_SET_ATTR_FAIL;
	}

	Py_XDECREF(self->m_removeCallbacks);

	Py_INCREF(value);
	self->m_removeCallbacks = value;

	return PY_SET_ATTR_SUCCESS;
}

PyObject *KX_Scene::pyattr_get_max_debris(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	return PyLong_FromLong(self->m_destructionManager.GetMaxDebris());
}

int KX_Scene::pyattr_set_max_debris(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);
	const long maxDebris = PyLong_AsLong(value);
	if (maxDebris == -1 && PyErr_Occurred()) {
		PyErr_SetString(PyExc_TypeError, "scene.maxDebris = int: KX_Scene, expected an int");
		return PY_SET_ATTR_FAIL;
	}
	if (maxDebris < 0 || maxDebris > 100000) {
		PyErr_SetString(PyExc_ValueError, "scene.maxDebris = int: KX_Scene, expected 0 (no limit) to 100000");
		return PY_SET_ATTR_FAIL;
	}
	self->m_destructionManager.SetMaxDebris(maxDebris);
	return PY_SET_ATTR_SUCCESS;
}

PyObject *KX_Scene::pyattr_get_gravity(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);

	return PyObjectFrom(self->GetGravity());
}

int KX_Scene::pyattr_set_gravity(EXP_PyObjectPlus *self_v, const EXP_PYATTRIBUTE_DEF *attrdef, PyObject *value)
{
	KX_Scene *self = static_cast<KX_Scene *>(self_v);

	mt::vec3 vec;
	if (!PyVecTo(value, vec)) {
		return PY_SET_ATTR_FAIL;
	}

	self->SetGravity(vec);
	return PY_SET_ATTR_SUCCESS;
}

PyAttributeDef KX_Scene::Attributes[] = {
	EXP_PYATTRIBUTE_RO_FUNCTION("name", KX_Scene, pyattr_get_name),
	EXP_PYATTRIBUTE_RO_FUNCTION("objects", KX_Scene, pyattr_get_objects),
	EXP_PYATTRIBUTE_RO_FUNCTION("objectsInactive", KX_Scene, pyattr_get_objects_inactive),
	EXP_PYATTRIBUTE_RO_FUNCTION("unconvertedObjects", KX_Scene, pyattr_get_unconverted_objects),
	EXP_PYATTRIBUTE_RO_FUNCTION("lights", KX_Scene, pyattr_get_lights),
	EXP_PYATTRIBUTE_RO_FUNCTION("texts", KX_Scene, pyattr_get_texts),
    EXP_PYATTRIBUTE_RO_FUNCTION("speakers", KX_Scene, pyattr_get_speakers),
	EXP_PYATTRIBUTE_RO_FUNCTION("cameras", KX_Scene, pyattr_get_cameras),
	EXP_PYATTRIBUTE_RO_FUNCTION("takes", KX_Scene, pyattr_get_takes),
	EXP_PYATTRIBUTE_RO_FUNCTION("filterManager", KX_Scene, pyattr_get_filter_manager),
	EXP_PYATTRIBUTE_RO_FUNCTION("world", KX_Scene, pyattr_get_world),
	EXP_PYATTRIBUTE_RO_FUNCTION("worldSun", KX_Scene, pyattr_get_world_sun),
	EXP_PYATTRIBUTE_RW_FUNCTION("active_camera", KX_Scene, pyattr_get_active_camera, pyattr_set_active_camera),
	EXP_PYATTRIBUTE_RW_FUNCTION("overrideCullingCamera", KX_Scene, pyattr_get_overrideCullingCamera, pyattr_set_overrideCullingCamera),
	EXP_PYATTRIBUTE_RW_FUNCTION("pre_draw", KX_Scene, pyattr_get_drawing_callback, pyattr_set_drawing_callback),
	EXP_PYATTRIBUTE_RW_FUNCTION("post_draw", KX_Scene, pyattr_get_drawing_callback, pyattr_set_drawing_callback),
	EXP_PYATTRIBUTE_RW_FUNCTION("thread_logic_1", KX_Scene, pyattr_get_drawing_callback, pyattr_set_drawing_callback),
	EXP_PYATTRIBUTE_RW_FUNCTION("pre_draw_setup", KX_Scene, pyattr_get_drawing_callback, pyattr_set_drawing_callback),
	EXP_PYATTRIBUTE_RW_FUNCTION("onRemove", KX_Scene, pyattr_get_remove_callback, pyattr_set_remove_callback),
	EXP_PYATTRIBUTE_RW_FUNCTION("gravity", KX_Scene, pyattr_get_gravity, pyattr_set_gravity),
	EXP_PYATTRIBUTE_RW_FUNCTION("maxDebris", KX_Scene, pyattr_get_max_debris, pyattr_set_max_debris),
	EXP_PYATTRIBUTE_BOOL_RO("suspended", KX_Scene, m_suspend),
	EXP_PYATTRIBUTE_BOOL_RW("visible", KX_Scene, m_visible),
	EXP_PYATTRIBUTE_BOOL_RW("shadowWarmup", KX_Scene, m_shadowWarmup),
	EXP_PYATTRIBUTE_BOOL_RO("activityCulling", KX_Scene, m_activityCulling),
	EXP_PYATTRIBUTE_BOOL_RO("dbvt_culling", KX_Scene, m_dbvtCulling),
	EXP_PYATTRIBUTE_NULL // Sentinel
};

EXP_PYMETHODDEF_DOC(KX_Scene, addObject,
                    "addObject(object, other=None, time=0, libpath=None, group=\"Scene\",\n"
                    "          asynchronous=False, load_actions=False, load_scripts=True, verbose=False)\n"
                    "Returns the added object, unless asynchronous LibLoad is triggered (see below).\n"
                    "If object is given by name, it is searched first in this scene's own\n"
                    "inactive layer, then in every other currently running scene's inactive\n"
                    "layer (this also covers objects merged in via LibLoad).\n"
                    "If it still isn't found and libpath is given, that .blend/.range file is\n"
                    "linked (using group/load_actions/load_scripts/verbose the same way as\n"
                    "LibLoad()) and the search is retried before giving up.\n"
                    "By default linking is synchronous and addObject returns the object once\n"
                    "found. If asynchronous=True, addObject instead returns the KX_LibLoadStatus\n"
                    "proxy immediately (like LibLoad()); once loading finishes, call addObject()\n"
                    "again with the same arguments (e.g. from status.onFinish) to get the object.\n")
{
	PyObject *pyob, *pyreference = Py_None;
	KX_GameObject *ob, *reference;

	float time = 0.0f;
	char *libpath = nullptr;
	char *group = (char *)"Scene";
	int asynchronous = 0, load_actions = 0, load_scripts = 1, verbose = 0;

	if (!EXP_ParseTupleArgsAndKeywords(args, kwds, "O|Ofssiiii:addObject",
	                                   {"object", "other", "time", "libpath", "group", "asynchronous", "load_actions", "load_scripts", "verbose", 0},
	                                   &pyob, &pyreference, &time, &libpath, &group, &asynchronous, &load_actions, &load_scripts, &verbose)) {
		return nullptr;
	}

	if (PyUnicode_Check(pyob)) {
		const std::string name = _PyUnicode_AsString(pyob);
		ob = FindInactiveObjectAcrossScenes(name);

		if (!ob) {
			/* Not converted anywhere yet: maybe it was registered in bmain without being
			 * instantiated in any scene (WM_OT_link_to_libload), in which case it can be
			 * converted straight from there, no libpath/disk read needed. */
			ob = KX_GetActiveEngine()->GetConverter()->FindOrConvertMainObject(name, this);
		}

		if (!ob && libpath) {
			char abs_path[FILE_MAX];
			BLI_strncpy(abs_path, libpath, sizeof(abs_path));
			BLI_path_abs(abs_path, KX_GetMainPath().c_str());

			if (!(BLI_access(abs_path, R_OK) == 0) && BLI_path_extension_check(abs_path, ".range")) {
				BLI_path_extension_replace(abs_path, FILE_MAX, ".rasec");
			}

			BL_Converter *converter = KX_GetActiveEngine()->GetConverter();

			if (converter->ExistLibrary(abs_path)) {
				/* Asynchronous call repeated while the library still loads (e.g. every frame of a
				 * loading screen): hand back the same status instead of trying to open it again. */
				KX_LibLoadStatus *pending = converter->GetLibLoadStatus(abs_path);
				if (asynchronous && pending && !pending->IsFinished()) {
					return pending->GetProxy();
				}
				PyErr_Format(PyExc_ValueError, "scene.addObject(object, reference, time, libpath): KX_Scene (first argument): library \"%s\" is already loaded but does not contain an inactive object named \"%s\"", abs_path, name.c_str());
				return nullptr;
			}

			short options = 0;
			if (asynchronous) {
				options |= BL_Converter::LIB_LOAD_ASYNC;
			}
			if (load_actions) {
				options |= BL_Converter::LIB_LOAD_LOAD_ACTIONS;
			}
			if (verbose) {
				options |= BL_Converter::LIB_LOAD_VERBOSE;
			}
			if (load_scripts) {
				options |= BL_Converter::LIB_LOAD_LOAD_SCRIPTS;
			}

			char *err_str = nullptr;
			KX_LibLoadStatus *status = converter->LinkBlendFilePath(abs_path, group, this, &err_str, options);
			if (status) {
				if (asynchronous) {
					return status->GetProxy();
				}
				ob = FindInactiveObjectAcrossScenes(name);
			}
			else if (err_str) {
				PyErr_SetString(PyExc_ValueError, err_str);
				return nullptr;
			}
		}

		if (!ob) {
			PyErr_Format(PyExc_ValueError, "scene.addObject(object, reference, time): KX_Scene (first argument): requested name \"%s\" did not match any inactive KX_GameObject in this or any other running scene%s", name.c_str(), libpath ? ", nor in the linked libpath" : "");
			return nullptr;
		}
	}
	else if (!ConvertPythonToGameObject(m_logicmgr, pyob, &ob, false, "scene.addObject(object, reference, time): KX_Scene (first argument)")) {
		return nullptr;
	}
	else if (!m_inactivelist->SearchValue(ob)) {
		PyErr_Format(PyExc_ValueError, "scene.addObject(object, reference, time): KX_Scene (first argument): object must be in an inactive layer");
		return nullptr;
	}

	if (!ConvertPythonToGameObject(m_logicmgr, pyreference, &reference, true, "scene.addObject(object, reference, time): KX_Scene (second argument)")) {
		return nullptr;
	}

	KX_GameObject *replica = AddReplicaObject(ob, reference, time);

	/* Release here because AddReplicaObject AddRef's
	 * the object is added to the scene so we don't want python to own a reference. */
	replica->Release();
	return replica->GetProxy();
}

EXP_PYMETHODDEF_DOC(KX_Scene, convertObject,
                    "convertObject(name, children=True)\n"
                    "Converts an object of this scene left out at load by its Convert flag (and its\n"
                    "unconverted children). It lands in objects when on an active layer, otherwise in\n"
                    "objectsInactive (ready for addObject). Returns the object; an object already\n"
                    "converted is returned as is.\n")
{
	const char *name;
	int children = 1;
	if (!EXP_ParseTupleArgsAndKeywords(args, kwds, "s|p:convertObject", {"name", "children", 0}, &name, &children)) {
		return nullptr;
	}

	std::string error;
	KX_GameObject *gameobj = KX_GetActiveEngine()->GetConverter()->ConvertSceneObject(this, name, children, error);
	if (!gameobj) {
		PyErr_Format(PyExc_ValueError, "scene.convertObject(): \"%s\": %s", name, error.c_str());
		return nullptr;
	}
	return gameobj->GetProxy();
}

EXP_PYMETHODDEF_DOC(KX_Scene, end,
                    "end(keep=False)\n"
                    "Removes this scene from the game.\n"
                    " keep = Hide and pause the scene instead of destroying it; addScene of it brings it back at once,\n"
                    "   in the state it was left.\n")
{
	int keep = 0;
	static const char *kwlist[] = {"keep", nullptr};
	if (!PyArg_ParseTupleAndKeywords(args, kwds, "|p:end", const_cast<char **>(kwlist), &keep)) {
		return nullptr;
	}

	KX_GetActiveEngine()->RemoveScene(m_sceneName, keep != 0);

	Py_RETURN_NONE;
}

EXP_PYMETHODDEF_DOC(KX_Scene, restart,
                    "restart()\n"
                    "Restarts this scene.\n")
{
	KX_GetActiveEngine()->ReplaceScene(m_sceneName, m_sceneName);

	Py_RETURN_NONE;
}

static const char *kx_quality_preset_names[] = {
	"CUSTOM", "VERY_LOW", "LOW", "MEDIUM", "HIGH", "ULTRA", "AUTO"
};

EXP_PYMETHODDEF_DOC(KX_Scene, setQualityPreset,
                    "setQualityPreset(name)\n"
                    "Sets the global quality preset: 'CUSTOM', 'VERY_LOW', 'LOW', 'MEDIUM', 'HIGH', 'ULTRA' or 'AUTO'.\n"
                    "Steps and samples (SSAO, SSGI, SSR, Light Scattering, clouds, Volumetric Fog) change now;\n"
                    "resolutions, shadows, DOF and sky apply on the next scene.restart() or load.\n")
{
	const char *name;
	if (!PyArg_ParseTuple(args, "s:setQualityPreset", &name)) {
		return nullptr;
	}

	int preset = -1;
	for (int i = 0; i < (int)ARRAY_SIZE(kx_quality_preset_names); ++i) {
		std::string upper = name;
		for (char& c : upper) {
			c = (c == ' ') ? '_' : (char)toupper((unsigned char)c);
		}
		if (upper == kx_quality_preset_names[i]) {
			preset = i;
			break;
		}
	}
	if (preset < 0) {
		PyErr_Format(PyExc_ValueError, "scene.setQualityPreset(name): unknown preset '%s'", name);
		return nullptr;
	}

	Scene *scene = m_blenderScene;
	if (!scene) {
		Py_RETURN_NONE;
	}
	scene->scenefx_settings.quality_preset = (char)preset;
	if (!BKE_scene_quality_preset_apply(scene, preset)) {
		Py_RETURN_NONE;
	}

	/* Live update of the uniforms the built-in filters read every frame. */
	const SCENEFXSettings& fx = scene->scenefx_settings;
	auto pass = [this](int index) { return m_filterManager ? m_filterManager->GetFilterPass(index, true) : nullptr; };
	if (RAS_2DFilter *f = pass(RAS_2DFilterManager::FILTERPASS_SSAO)) {
		if (fx.ssao) f->GetBuildInFilters()->ssao_samples = fx.ssao->samples;
	}
	if (RAS_2DFilter *f = pass(RAS_2DFilterManager::FILTERPASS_SSR)) {
		if (fx.ssr) f->GetBuildInFilters()->ssr_step_max = fx.ssr->step_max;
	}
	for (int index : {(int)RAS_2DFilterManager::FILTERPASS_LIGHTSCATTER, (int)RAS_2DFilterManager::FILTERPASS_LIGHTSCATTER + 1}) {
		if (RAS_2DFilter *f = pass(index)) {
			if (fx.scatter) f->GetBuildInFilters()->scatter_step_max = fx.scatter->stepmax;
		}
	}
	if (scene->id.properties) {
		IDProperty *rays = IDP_GetPropertyFromGroup(scene->id.properties, "ae_ssgi_rays");
		IDProperty *steps = IDP_GetPropertyFromGroup(scene->id.properties, "ae_ssgi_steps");
		for (int index : {(int)RAS_2DFilterManager::FILTERPASS_SSGI, (int)RAS_2DFilterManager::FILTERPASS_SSGI_IMAGE}) {
			if (RAS_2DFilter *f = pass(index)) {
				if (rays && rays->type == IDP_INT) f->GetBuildInFilters()->ssgi_rays = IDP_Int(rays);
				if (steps && steps->type == IDP_INT) f->GetBuildInFilters()->ssgi_steps = IDP_Int(steps);
			}
		}
	}
	if (scene->world) {
		if (RAS_2DFilter *f = pass(RAS_2DFilterManager::FILTERPASS_CLOUDS)) {
			BuildInFilters *p = f->GetBuildInFilters();
			p->cloud_detail = scene->world->cloud_detail;
			p->sky_layer_detail = scene->world->sky_layer_detail;
			p->vcloud_quality = scene->world->vcloud_quality;
		}
	}

	Py_RETURN_NONE;
}

EXP_PYMETHODDEF_DOC(KX_Scene, getQualityPreset,
                    "getQualityPreset()\n"
                    "Returns the global quality preset name ('CUSTOM', 'VERY_LOW', ..., 'AUTO').\n")
{
	int preset = m_blenderScene ? m_blenderScene->scenefx_settings.quality_preset : 0;
	if (preset < 0 || preset >= (int)ARRAY_SIZE(kx_quality_preset_names)) {
		preset = 0;
	}
	return PyUnicode_FromString(kx_quality_preset_names[preset]);
}

EXP_PYMETHODDEF_DOC(KX_Scene, replace,
                    "replace(newScene)\n"
                    "Replaces this scene with another one.\n"
                    "Return True if the new scene exists and scheduled for replacement, False otherwise.\n")
{
	char *name;

	if (!PyArg_ParseTuple(args, "s:replace", &name)) {
		return nullptr;
	}

	if (KX_GetActiveEngine()->ReplaceScene(m_sceneName, name)) {
		Py_RETURN_TRUE;
	}

	Py_RETURN_FALSE;
}

EXP_PYMETHODDEF_DOC(KX_Scene, suspend,
                    "suspend()\n"
                    "Suspends this scene.\n")
{
	Suspend();

	Py_RETURN_NONE;
}

EXP_PYMETHODDEF_DOC(KX_Scene, resume,
                    "resume()\n"
                    "Resumes this scene.\n")
{
	Resume();

	Py_RETURN_NONE;
}

EXP_PYMETHODDEF_DOC(KX_Scene, play_take,
                    "play_take(name)\n"
                    "Plays a Rec Play take on all its actors. Returns True when the take exists.\n")
{
	const char *name;
	if (!PyArg_ParseTuple(args, "s:play_take", &name)) {
		return nullptr;
	}
	return PyBool_FromLong(PlayMotionTake(name));
}

EXP_PYMETHODDEF_DOC(KX_Scene, play_cutscene,
                    "play_cutscene(sequence=0)\n"
                    "Starts the converted native Cutscene sequence and returns True on success.\n")
{
	int sequenceIndex = 0;
	if (!PyArg_ParseTuple(args, "|i:play_cutscene", &sequenceIndex)) {
		return nullptr;
	}

	KX_CutsceneManager *manager = GetCutsceneManager();
	if (!manager) {
		PyErr_SetString(PyExc_RuntimeError, "scene.play_cutscene(): this scene has no converted Cutscene");
		return nullptr;
	}

	if (manager->Start(sequenceIndex)) {
		Py_RETURN_TRUE;
	}

	PyErr_Format(PyExc_ValueError,
	             "scene.play_cutscene(): sequence index %d is out of range",
	             sequenceIndex);
	return nullptr;
}

EXP_PYMETHODDEF_DOC(KX_Scene, stop_cutscene,
                    "stop_cutscene()\n"
                    "Stops the native Cutscene and removes its spawned objects.\n")
{
	if (!GetCutsceneManager()) {
		PyErr_SetString(PyExc_RuntimeError, "scene.stop_cutscene(): this scene has no converted Cutscene");
		return nullptr;
	}

	StopCutscene();
	Py_RETURN_NONE;
}

EXP_PYMETHODDEF_DOC(KX_Scene, skip_cutscene,
                    "skip_cutscene()\n"
                    "Jumps to the end of the playing Cutscene: dialogs, waits, camera paths and fades are\n"
                    "dropped, the other remaining events run (camera restore, unlock, scene change).\n"
                    "Returns False when nothing was playing. Tab or the gamepad Start button do the same\n"
                    "unless range.logic.globalDict['cutscene_skip'] is False.\n")
{
	if (!GetCutsceneManager()) {
		PyErr_SetString(PyExc_RuntimeError, "scene.skip_cutscene(): this scene has no converted Cutscene");
		return nullptr;
	}
	return PyBool_FromLong(SkipCutscene());
}

EXP_PYMETHODDEF_DOC(KX_Scene, restart_cutscene,
                    "restart_cutscene()\n"
                    "Restarts the active native Cutscene and removes its spawned objects.\n")
{
	if (!RestartCutscene()) {
		PyErr_SetString(PyExc_RuntimeError,
		                "scene.restart_cutscene(): this scene has no active converted Cutscene");
		return nullptr;
	}

	Py_RETURN_TRUE;
}

EXP_PYMETHODDEF_DOC(KX_Scene, release_cutscene_trigger,
                    "release_cutscene_trigger(name)\n"
                    "Releases a Cutscene Wait Trigger event waiting for 'name'. Returns True if the\n"
                    "Cutscene was waiting for it now; otherwise the trigger is kept and satisfies the\n"
                    "next Wait Trigger with the same name. A message whose subject is 'name' does the same.\n")
{
	const char *name;
	if (!PyArg_ParseTuple(args, "s:release_cutscene_trigger", &name)) {
		return nullptr;
	}

	KX_CutsceneManager *manager = GetCutsceneManager();
	if (!manager) {
		PyErr_SetString(PyExc_RuntimeError,
		                "scene.release_cutscene_trigger(): this scene has no converted Cutscene");
		return nullptr;
	}

	return PyBool_FromLong(manager->ReleaseTrigger(name));
}

EXP_PYMETHODDEF_DOC(KX_Scene, drawObstacleSimulation,
                    "drawObstacleSimulation()\n"
                    "Draw debug visualization of obstacle simulation.\n")
{
	if (GetObstacleSimulation()) {
		GetObstacleSimulation()->DrawObstacles();
	}

	Py_RETURN_NONE;
}

EXP_PYMETHODDEF_DOC(KX_Scene, explode,
                    "explode(position, radius=5.0, force=20.0, upBias=0.3, occlusion=True, mask=0xFFFF, ignore=None)\n"
                    "Radial impulse force * (1 - distance / radius) on the dynamic objects around position.\n"
                    "Destructibles hit above their breakImpulse break, explosives above their Impact Impulse\n"
                    "detonate next frame. With occlusion, static geometry in the way shields an object.\n"
                    "mask filters the collision groups, ignore is an object or a list of objects left out.\n"
                    "Returns the list of objects reached.\n")
{
	PyObject *pyposition;
	float radius = 5.0f;
	float force = 20.0f;
	float upBias = 0.3f;
	int occlusion = 1;
	int mask = 0xFFFF;
	PyObject *pyignore = Py_None;

	if (!EXP_ParseTupleArgsAndKeywords(args, kwds, "O|fffpiO:explode",
	                                   {"position", "radius", "force", "upBias", "occlusion", "mask", "ignore", 0},
	                                   &pyposition, &radius, &force, &upBias, &occlusion, &mask, &pyignore)) {
		return nullptr;
	}

	mt::vec3 position;
	if (!PyVecTo(pyposition, position)) {
		return nullptr;
	}

	if (mask < 0 || mask > 0xFFFF) {
		PyErr_SetString(PyExc_ValueError, "scene.explode(): KX_Scene, mask must be between 0 and 65535");
		return nullptr;
	}

	std::vector<KX_GameObject *> ignore;
	if (pyignore != Py_None) {
		KX_GameObject *gameobj;
		// A name is a sequence too.
		if (!PyObject_TypeCheck(pyignore, &KX_GameObject::Type) && !PyUnicode_Check(pyignore) && PySequence_Check(pyignore)) {
			const Py_ssize_t size = PySequence_Size(pyignore);
			if (size < 0) {
				return nullptr;
			}
			for (Py_ssize_t i = 0; i < size; ++i) {
				PyObject *item = PySequence_GetItem(pyignore, i);
				if (!item) {
					return nullptr;
				}
				const bool ok = ConvertPythonToGameObject(m_logicmgr, item, &gameobj, false, "scene.explode(): KX_Scene, ignore: ");
				Py_DECREF(item);
				if (!ok) {
					return nullptr;
				}
				ignore.push_back(gameobj);
			}
		}
		else if (ConvertPythonToGameObject(m_logicmgr, pyignore, &gameobj, false, "scene.explode(): KX_Scene, ignore: ")) {
			ignore.push_back(gameobj);
		}
		else {
			return nullptr;
		}
	}

	const std::vector<KX_GameObject *> reached = m_destructionManager.Explode(position, radius, force, upBias, occlusion,
	                                                                          (unsigned short)mask, ignore);

	PyObject *list = PyList_New(reached.size());
	for (unsigned int i = 0, size = reached.size(); i < size; ++i) {
		PyList_SET_ITEM(list, i, reached[i]->GetProxy());
	}
	return list;
}

EXP_PYMETHODDEF_DOC(KX_Scene, get, "")
{
	PyObject *key;
	PyObject *def = Py_None;
	PyObject *ret;

	if (!PyArg_ParseTuple(args, "O|O:get", &key, &def)) {
		return nullptr;
	}

	if (m_attrDict && (ret = PyDict_GetItem(m_attrDict, key))) {
		Py_INCREF(ret);
		return ret;
	}

	Py_INCREF(def);
	return def;
}

bool ConvertPythonToScene(PyObject *value, KX_Scene **scene, bool py_none_ok, const char *error_prefix)
{
	if (value == nullptr) {
		PyErr_Format(PyExc_TypeError, "%s, python pointer nullptr, should never happen", error_prefix);
		*scene = nullptr;
		return false;
	}

	if (value == Py_None) {
		*scene = nullptr;

		if (py_none_ok) {
			return true;
		}
		else {
			PyErr_Format(PyExc_TypeError, "%s, expected KX_Scene or a KX_Scene name, None is invalid", error_prefix);
			return false;
		}
	}

	if (PyUnicode_Check(value)) {
		*scene = KX_GetActiveEngine()->CurrentScenes()->FindValue(std::string(_PyUnicode_AsString(value)));

		if (*scene) {
			return true;
		}
		else {
			PyErr_Format(PyExc_ValueError, "%s, requested name \"%s\" did not match any in game", error_prefix, _PyUnicode_AsString(value));
			return false;
		}
	}

	if (PyObject_TypeCheck(value, &KX_Scene::Type)) {
		*scene = static_cast<KX_Scene *>EXP_PROXY_REF(value);

		// Sets the error.
		if (*scene == nullptr) {
			PyErr_Format(PyExc_SystemError, "%s, " EXP_PROXY_ERROR_MSG, error_prefix);
			return false;
		}

		return true;
	}

	*scene = nullptr;

	if (py_none_ok) {
		PyErr_Format(PyExc_TypeError, "%s, expect a KX_Scene, a string or None", error_prefix);
	}
	else {
		PyErr_Format(PyExc_TypeError, "%s, expect a KX_Scene or a string", error_prefix);
	}

	return false;
}

#endif  // WITH_PYTHON
