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

/** \file KX_SimulationPipeline.cpp
 *  \ingroup ketsji
 */

#include "KX_SimulationPipeline.h"
#include "KX_KetsjiEngine.h"
#include "KX_Scene.h"
#include "KX_Camera.h"
#include "KX_LightObject.h"
#include "EXP_ListValue.h"
#include "KX_Globals.h"
#include "KX_NetworkManager.h"
#include "EXP_ListValue.h"
#include "PHY_IPhysicsEnvironment.h"

#include "BKE_motion_record.h"

KX_SimulationPipeline::KX_SimulationPipeline(KX_KetsjiEngine *engine)
	:m_engine(engine)
{
}

void KX_SimulationPipeline::Update(bool deformAnimations)
{
	/* Multiplayer: one Update() is one fixed logic step = one network tick (the manager turns the fixed
	 * timestep on while a session is open). Before the step the received state is applied to the objects;
	 * after it, the server captures the objects and sends. */
	KX_NetworkManager *network = m_engine->GetNetworkManager();
	if (network && network->IsActive()) {
		network->BeginTick();
	}

	/* Rec Play: the world waits for the countdown, so the take starts from the first pose. */
	if (BKE_motion_record_countdown() > 0.0) {
		BKE_motion_record_countdown_advance(m_engine->GetFrameStep());
		const bool waiting = BKE_motion_record_countdown() > 0.0;
		for (KX_Scene *scene : m_engine->GetScenes()) {
			if (waiting) {
				scene->Suspend();
			}
			else {
				scene->Resume();
			}
		}
	}

	const bool recording = BKE_motion_record_is_active();
	bool recordClockRuns = false;

	// for each scene, call the proceed functions
	for (KX_Scene *scene : m_engine->GetScenes()) {
		m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_overhead);
		KX_SetActiveScene(scene);
		/* Suspension holds the physics and logic processing for an
		 * entire scene. Objects can be suspended individually, and
		 * the settings for that precede the logic and physics
		 * update. */
		m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_services);

		scene->UpdateObjectActivity();

		if (!scene->IsSuspended()) {
			// Cutscene time advances by the scaled game step and only while the scene
			// runs, so suspend and time scale pause/slow it with the rest (CLK-04). The scene retains
			// crossed events until the native action dispatcher consumes them.
			m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_logic);
			scene->UpdateCutscene(m_engine->GetFrameStep());
			scene->DispatchCutsceneEvents();

			// Process sensors, and controllers
			scene->LogicBeginFrame(m_engine->GetLogicTime(), m_engine->GetFrameStep());
		}
		else {
			m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_overhead);
			scene->SetSuspendedDelta(scene->GetSuspendedDelta() + m_engine->GetAnimationStep());
		}

		if (!scene->IsSuspended()) {
			scene->RunDrawingCallbacks(KX_Scene::THREAD_LOGIC_1, nullptr);
		}

		if (m_engine->NeedsParents()) {
			if (!scene->IsSuspended()) {
				// Scenegraph needs to be updated again, because Logic Controllers
				// can affect the local matrices.
				m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_scenegraph_logic);
				scene->UpdateParents();
			}
		}

		if (!scene->IsSuspended()) {
			// Process components and actuators (the scene logs each one in its own category)
			// Do some cleanup work for this logic frame
			m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_components);
			scene->LogicUpdateFrame(m_engine->GetLogicTime());
		}

		if (!scene->IsSuspended()) {
			m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_logic);
			scene->LogicEndFrame();
		}

		// Actuators can affect the scenegraph
		if (m_engine->NeedsParents()) {
			if (!scene->IsSuspended()) {
				m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_scenegraph_actuators);
				scene->UpdateParents();
			}
		}

		/* Animations after the logic, as in BGE/UPBGE: an action on delta_location must still move an
		 * object whose script sets worldPosition every frame (the delta is applied on top of it).
		 * If we do not need Animations yet pass them. */
		if (m_engine->NeedsAnimation()) {

			if (!scene->IsSuspended()) {
				m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_animations);
				m_engine->UpdateAnimations(scene);
				m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_animations_deform);
				/* A headless server (--server) keeps the poses (bone parents, logic) but skips the mesh
				 * skinning: nobody sees the vertices and it was most of the idle server's CPU. */
				if (deformAnimations || m_engine->IsServerMode()) {
					// A restricted last pose pass can still have deformation pending from an
					// earlier step. Servers discard that work instead of retaining it forever.
					scene->UpdateAnimationDeformers(!m_engine->IsServerMode());
				}
				// Kinematic bodies and bone parents need the animated matrices before the physics step.
				if (m_engine->NeedsParents()) {
					m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_scenegraph);
					scene->UpdateParents();
				}
			}
		}

		if (!scene->IsSuspended()) {
			if (recording) {
				scene->UpdateMotionQuickControl(m_engine->GetFrameStep());
			}

			m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_physics);
			// Before physics so the shaken gravity is what this frame's solve uses.
			scene->UpdateEarthquake(m_engine->GetFrameTime());
			scene->UpdateGameFields();

			// Perform physics calculations on the scene. This can involve
			// many iterations of the physics solver.
			if (m_engine->GetFlags() & KX_KetsjiEngine::FIXED_FRAMERATE) {
				scene->GetPhysicsEnvironment()->ProceedDeltaTimeCar(m_engine->GetPhysicsTime(), m_engine->GetPhysicsTime());
			} else {
				//this mode is softer physics
				scene->GetPhysicsEnvironment()->ProceedDeltaTime(m_engine->GetPhysicsTime(), m_engine->GetPhysicsTime());
			}
		}
		if (!scene->IsSuspended()) {

			// Game Trace sector rail: after physics and logic, so it wins over gameplay cameras.
			scene->UpdateTraceRail();

			// Publish one shared player/camera reference after physics. Distance-based
			// systems (currently foliage wind) all consume this same frame position.
			scene->UpdateOptimizationReference();

			// Posture Property of characters (STAND, CROUCH, ...), for Property sensors.
			scene->UpdateCharacterPostureProperties();

			// Run after physics so the active camera has its final frame position;
			// the scenegraph pass below publishes the light transform for rendering.
			scene->UpdateAutoWorldSun();

			scene->UpdateMotionReplays(m_engine->GetFrameStep());

			m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_scenegraph_physics);
			scene->UpdateParents();

			// Rec Play: final transforms of this step.
			if (recording) {
				scene->UpdateMotionRecord();
				recordClockRuns = true;
			}

			// Focus sensor, focus tracking and shake of the active camera, on final transforms.
			KX_Camera *activeCamera = scene->GetActiveCamera();
			if (activeCamera) {
				activeCamera->UpdateGameFX(m_engine->GetFrameTime());
			}

			// Fase I.2: step every object's GPU particle emitter once per frame (not once
			// per camera -- see RenderCamera). Placed last, after UpdateParents(), so each
			// emitter reads its owning object's freshest world transform.
			m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_particles);
			scene->UpdateGpuParticleEmitters(m_engine->GetPhysicsTime());
			scene->UpdateRainAura(m_engine->GetFrameTime());
			scene->UpdateRainLightning(m_engine->GetFrameTime());
			// Lamps with the "light_flicker" game property (fire, candles, torches).
			for (KX_LightObject *light : *scene->GetLightList()) {
				light->UpdateFlicker(m_engine->GetFrameTime());
			}
		}
		else if (KX_Camera *activeCamera = scene->GetActiveCamera()) {
			// Python can still move the camera of a suspended scene: keep its depth of field in focus.
			activeCamera->UpdateSuspendedFocus(m_engine->GetFrameTime());
		}
	}

	// Once per step, so every actor of every scene shares one clock.
	if (recordClockRuns) {
		BKE_motion_record_advance(m_engine->GetFrameStep());
	}

	// What follows the scenes is not the last scene's particle update.
	m_engine->GetLogger().StartLog(KX_KetsjiEngine::tc_overhead);
	if (network && network->IsActive()) {
		network->EndTick();
	}
}
