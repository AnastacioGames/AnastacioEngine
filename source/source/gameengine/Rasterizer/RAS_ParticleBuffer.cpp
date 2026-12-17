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
 * The Original Code is Copyright (C) 2026 by Range Engine.
 * All rights reserved.
 *
 * The Original Code is: all of this file.
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file RAS_ParticleBuffer.cpp
 *  \ingroup bgerast
 */

#include "RAS_ParticleBuffer.h"
#include "RAS_WebGLCompat.h"

#include "CM_Message.h"

#include "GPU_glew.h"

#include "BKE_colortools.h"
#include "BKE_global.h"
#include "BKE_image.h"
#include "GPU_draw.h"
#include "GPU_texture.h"
#include "RAS_Texture.h"
#include "RAS_SpriteOutline.h"
#include "IMB_imbuf_types.h"
#include "DNA_color_types.h"
#include "DNA_image_types.h"
#include "DNA_mesh_types.h"
#include "DNA_meshdata_types.h"
#include "DNA_object_types.h"
#include "MEM_guardedalloc.h"

#include "BLI_fileops.h"
#include "BLI_path_util.h"
#include "BLI_string.h"
#include "KX_Globals.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace {

// Hardcoded simulation/emitter parameters for Fase B/C -- no Python API yet (Fase D).
// World up is Z (Blender convention), matching the Fase A test grid's layout.
const float kGravityReal[3]             = {0.0f, 0.0f, -9.8f};
const float kLifetimeReal                = 3.0f;
const float kEmitterPosReal[3]          = {0.0f, 5.0f, 10.0f};
const float kEmitterRadiusReal           = 1.0f;
const float kVelocityBaseReal[3]        = {0.0f, 0.0f, 4.0f};
const float kVelocityRandomnessReal      = 2.0f;
const float kBillboardSizeReal           = 0.35f;

const unsigned int kFloatsPerParticle = 7; // position(3) + velocity(3) + age(1)

} // namespace

std::vector<float> RAS_ParticleBuffer::BuildInitialPool(unsigned int count) const
{
	// Initialize particles far below the world to avoid visible spawning on startup.
	// Stagger age per particle to spread deaths/respawns over ~m_lifetime seconds
	// instead of the whole pool falling as a rigid block and respawning in one burst.
	std::vector<float> initial(count * kFloatsPerParticle);
	for (unsigned int i = 0; i < count; ++i) {
		float *p = &initial[i * kFloatsPerParticle];
		p[0] = 0.0f;
		p[1] = 0.0f;
		p[2] = -10000.0f;
		p[3] = m_velocityBase[0];
		p[4] = m_velocityBase[1];
		p[5] = m_velocityBase[2];
		// A burst emitter starts with the whole pool dead, waiting for its first burst.
		p[6] = m_burstMode ? m_lifetime : ((float)i / (float)count) * m_lifetime;
	}
	return initial;
}

RAS_ParticleBuffer::RAS_ParticleBuffer(unsigned int particleCount)
	:m_quadVbo(0),
	m_particleCount(particleCount),
	m_readIndex(0),
	m_simTime(0.0f),
	m_valid(false)
{
	m_vbo[0] = m_vbo[1] = 0;
	m_vao[0] = m_vao[1] = 0;
	m_drawVao[0] = m_drawVao[1] = 0;

	for (int i = 0; i < 3; ++i) {
		m_gravity[i] = kGravityReal[i];
		m_emitterPos[i] = kEmitterPosReal[i];
		m_velocityBase[i] = kVelocityBaseReal[i];
	}
	m_lifetime = kLifetimeReal;
	m_emitterRadius = kEmitterRadiusReal;
	m_velocityRandomness = kVelocityRandomnessReal;
	m_billboardSize = kBillboardSizeReal;
	m_texture = 0;

	m_useSizeCurve = false;
	m_useColorCurve = false;
	m_sizeCurveTexture = 0;
	m_colorCurveTexture = 0;

	// Matches the shader's previous hardcoded vec4(1.0, 0.2, 0.8, 1.0).
	m_color[0] = 1.0f;
	m_color[1] = 0.2f;
	m_color[2] = 0.8f;
	m_color[3] = 1.0f;

	// Fase G: end-of-life color/size default equal to the start values, so no gradient is
	// visible until a script sets them explicitly -- existing scenes look unchanged.
	for (int i = 0; i < 4; ++i) {
		m_endColor[i] = m_color[i];
	}
	m_endSize = m_billboardSize;

	// Fase G: emissionAngle >= 180 keeps the existing cube-jitter velocity randomization
	// unchanged (see updateVertexSource) -- cone emission is opt-in.
	m_emissionDir[0] = 0.0f;
	m_emissionDir[1] = 0.0f;
	m_emissionDir[2] = 1.0f;
	m_emissionAngle = 180.0f;
}

bool RAS_ParticleBuffer::SetCustomFragShader(const std::string &source)
{
	if (source == m_customFragShader) {
		return true;
	}

	std::shared_ptr<RAS_ParticleShaderCache> newCache = RAS_ParticleShaderCache::Get(source);
	if (!newCache) {
		return false;
	}

	m_customFragShader = source;
	m_shapeDirty = true;
	// Attribute locations (0/1/2) are the same fixed layout in every compiled draw program (see
	// CompileDrawProgram), so the existing draw VAOs stay valid -- only the program/uniform
	// locations need to change.
	m_shaderCache = newCache;
	return true;
}

bool RAS_ParticleBuffer::LoadFragShaderFromPath(const std::string &path)
{
	if (path.empty()) {
		m_fragShaderPath.clear();
		m_fragShaderMTime = 0;
		return SetCustomFragShader(std::string());
	}

	char expanded[1024];
	BLI_strncpy(expanded, path.c_str(), sizeof(expanded));
	BLI_path_abs(expanded, KX_GetMainPath().c_str());

	std::ifstream file(expanded);
	if (!file.is_open()) {
		CM_Error("could not open particle fragment shader file '" << expanded << "'");
		return false;
	}
	std::ostringstream contents;
	contents << file.rdbuf();

	if (!SetCustomFragShader(contents.str())) {
		return false;
	}

	m_fragShaderPath = path;
	BLI_stat_t st;
	m_fragShaderMTime = (BLI_stat(expanded, &st) == 0) ? (long)st.st_mtime : 0;
	m_fragShaderPollAccum = 0.0f;
	return true;
}

void RAS_ParticleBuffer::PollFragShaderReload(float deltaTime)
{
	if (m_fragShaderPath.empty()) {
		return;
	}

	// A handful of stat() calls per second per emitter is negligible next to the GL work
	// Update()/Draw() already do each frame, but there's no reason to hit the filesystem every
	// single frame either.
	m_fragShaderPollAccum += deltaTime;
	if (m_fragShaderPollAccum < 0.5f) {
		return;
	}
	m_fragShaderPollAccum = 0.0f;

	char expanded[1024];
	BLI_strncpy(expanded, m_fragShaderPath.c_str(), sizeof(expanded));
	BLI_path_abs(expanded, KX_GetMainPath().c_str());

	BLI_stat_t st;
	if (BLI_stat(expanded, &st) != 0) {
		// File missing/unreadable (e.g. mid-save) -- keep the last successfully compiled shader
		// and just retry on the next poll instead of falling back to the default look.
		return;
	}
	if ((long)st.st_mtime == m_fragShaderMTime) {
		return;
	}

	// LoadFragShaderFromPath only overwrites m_fragShaderPath/m_fragShaderMTime on success, so a
	// failed reload here leaves both as they were -- the previous shader keeps running and the
	// next poll (still seeing the changed mtime) retries automatically.
	if (!LoadFragShaderFromPath(m_fragShaderPath)) {
		CM_Error("particle fragment shader hot-reload failed for '" << m_fragShaderPath << "', keeping previous shader");
	}
}

RAS_ParticleBuffer::~RAS_ParticleBuffer()
{
	if (m_vao[0]) {
		glDeleteVertexArrays(2, m_vao);
	}
	if (m_drawVao[0]) {
		glDeleteVertexArrays(2, m_drawVao);
	}
	if (m_vbo[0]) {
		glDeleteBuffers(2, m_vbo);
	}
	if (m_quadVbo) {
		glDeleteBuffers(1, &m_quadVbo);
	}
	if (m_sizeCurveTexture) {
		glDeleteTextures(1, &m_sizeCurveTexture);
	}
	if (m_colorCurveTexture) {
		glDeleteTextures(1, &m_colorCurveTexture);
	}
}

void RAS_ParticleBuffer::ApplySettings(const RangeGPUParticleSettings &settings)
{
	SetGravity(settings.gravity);
	SetLifetime(settings.lifetime);
	SetEmitterPos(settings.emitter_position);
	SetEmitterRadius(settings.emitter_radius);
	SetVelocityBase(settings.velocity);
	SetVelocityRandomness(settings.velocity_randomness);
	SetBillboardSize(settings.size);
	SetColor(settings.color);
	SetEndColor(settings.end_color);
	SetEndSize(settings.end_size);
	SetEmissionDirection(settings.emission_direction);
	SetEmissionAngle(settings.emission_angle);
	SetDebugUI(settings.use_debug_ui != 0);
	SetBlendMode(settings.blend_mode);
	SetBillboardMode(settings.billboard_mode);
	SetBackfaceCulling(settings.use_backface_culling != 0);
	SetEnabled(settings.disable_emission == 0);
	SetCollisionMode(settings.collision_mode);
	SetCollisionHeight(settings.collision_height);
	SetCollisionBounce(settings.collision_bounce);
	SetCollisionFriction(settings.collision_friction);
	SetUseVortex(settings.use_vortex != 0);
	SetVortexRotationSpeed(settings.vortex_rotation_speed);
	SetVortexRadiusTop(settings.vortex_radius_top);
	SetVortexHeight(settings.vortex_height);
	SetUseObjectRotation(settings.use_object_rotation != 0);
	SetBurstMode(settings.emission_mode == GPU_PARTICLE_EMISSION_BURST);
	SetBurstInterval(settings.burst_interval);
	SetDrag(settings.drag);
	/* 0 cycles only makes sense with a random start (still variant per sprite): otherwise play once. */
	const float cycles = (settings.flipbook_cycles > 0.0f || settings.flipbook_random) ? settings.flipbook_cycles : 1.0f;
	SetFlipbook(settings.flipbook_cols, settings.flipbook_rows, cycles, settings.flipbook_random != 0);
}

RAS_ParticleBuffer::ConfigureResult RAS_ParticleBuffer::Configure(const RangeGPUParticleSettings &settings, const Mesh *me, const float *model16)
{
	ConfigureResult result;
	ApplySettings(settings);

	// One static particle per vertex of the object's own mesh (base mesh, modifiers not applied),
	// in local space -- the caller feeds the world transform every frame (SetModelMatrix).
	if (settings.emit_from == GPU_PARTICLE_EMIT_VERTICES) {
		if (me && me->mvert && me->totvert > 0) {
			std::vector<float> positions(me->totvert * 3);
			for (int i = 0; i < me->totvert; ++i) {
				positions[i * 3 + 0] = me->mvert[i].co[0];
				positions[i * 3 + 1] = me->mvert[i].co[1];
				positions[i * 3 + 2] = me->mvert[i].co[2];
			}
			SetStaticPositions(positions);
			if (model16) {
				SetModelMatrix(model16);
			}
		}
		else {
			result.noMeshVertices = true;
		}
	}

	if (settings.use_custom_frag_shader && settings.frag_shader_path[0] != '\0') {
		if (!LoadFragShaderFromPath(settings.frag_shader_path)) {
			result.fragShaderFailed = true;
		}
	}

	// Fase Q: built-in look, baked into the engine -- takes priority over the file-based custom
	// shader above if both are somehow set, since it's the one exposed by the Mix panel.
	if (settings.particle_look != GPU_PARTICLE_LOOK_DEFAULT) {
		SetCustomFragShader(RAS_GetBuiltinParticleLookSource(settings.particle_look));
	}
	// Smoke and fire should already be burning when the scene starts.
	SetPrewarm(settings.particle_look == GPU_PARTICLE_LOOK_SMOKE ||
	           settings.particle_look == GPU_PARTICLE_LOOK_FIRE);
	if (settings.emission_mode == GPU_PARTICLE_EMISSION_BURST && (settings.burst_flags & GPU_PARTICLE_BURST_ON_START)) {
		Burst();
	}

	if (settings.texture_path[0] != '\0') {
		LoadTextureFromPath(settings.texture_path);
	}

	if (settings.use_size_curve && settings.size_curve) {
		BakeSizeCurve(settings.size_curve);
	}
	else {
		ClearSizeCurve();
	}
	if (settings.use_color_curve && settings.color_curve) {
		BakeColorCurve(settings.color_curve);
	}
	else {
		ClearColorCurve();
	}
	return result;
}

bool RAS_ParticleBuffer::Create()
{
	m_shaderCache = RAS_ParticleShaderCache::Get(m_customFragShader);
	if (!m_shaderCache) {
		return false;
	}

	const std::vector<float> initial = BuildInitialPool(m_particleCount);

	glGenBuffers(2, m_vbo);
	glGenVertexArrays(2, m_vao);

	const GLsizeiptr bufferSize = (GLsizeiptr)(m_particleCount * kFloatsPerParticle * sizeof(float));
	const GLsizei stride = (GLsizei)(kFloatsPerParticle * sizeof(float));

	for (int i = 0; i < 2; ++i) {
		glBindBuffer(GL_ARRAY_BUFFER, m_vbo[i]);
		glBufferData(GL_ARRAY_BUFFER, bufferSize, (i == 0) ? initial.data() : nullptr, GL_STREAM_COPY);

		glBindVertexArray(m_vao[i]);
		glBindBuffer(GL_ARRAY_BUFFER, m_vbo[i]);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const void *)0);
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void *)(3 * sizeof(float)));
		glEnableVertexAttribArray(2);
		glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, stride, (const void *)(6 * sizeof(float)));
	}
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);

	// Sprite shape (triangle fan, unit quad until RebuildShape trims it) shared by both draw
	// VAOs -- the per-instance particle position/age come from m_vbo[i] instead.
	static const float kQuadCorners[8] = {
		-0.5f, -0.5f,
		 0.5f, -0.5f,
		 0.5f,  0.5f,
		-0.5f,  0.5f,
	};
	glGenBuffers(1, &m_quadVbo);
	glBindBuffer(GL_ARRAY_BUFFER, m_quadVbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(kQuadCorners), kQuadCorners, GL_STATIC_DRAW);
	m_shapeVerts = 4;
	m_shapeDirty = true;

	glGenVertexArrays(2, m_drawVao);
	for (int i = 0; i < 2; ++i) {
		glBindVertexArray(m_drawVao[i]);

		glBindBuffer(GL_ARRAY_BUFFER, m_quadVbo);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (const void *)0);
		RAS_VertexAttribDivisor(0, 0);

		glBindBuffer(GL_ARRAY_BUFFER, m_vbo[i]);
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void *)0);
		RAS_VertexAttribDivisor(1, 1);
		glEnableVertexAttribArray(2);
		glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, stride, (const void *)(6 * sizeof(float)));
		RAS_VertexAttribDivisor(2, 1);
	}
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);

	m_valid = true;
	return true;
}

void RAS_ParticleBuffer::Update(float deltaTime, const mt::vec3 &worldOrigin, const mt::mat3 &worldRot)
{
	if (!m_valid || !m_enabled) {
		return;
	}

	// Create() staggered the ages over the default lifetime, before the object's settings were
	// applied; stagger them again over the real one, else a longer lifetime emits in bursts
	// (every particle respawning within the default lifetime, then nothing for the rest).
	if (m_restagger && !m_static) {
		m_restagger = false;
		const std::vector<float> initial = BuildInitialPool(m_particleCount);
		glBindBuffer(GL_ARRAY_BUFFER, m_vbo[m_readIndex]);
		glBufferSubData(GL_ARRAY_BUFFER, 0, initial.size() * sizeof(float), initial.data());
		glBindBuffer(GL_ARRAY_BUFFER, 0);
	}

	// Pre-warm: run one lifetime at 30 steps/s before the first frame, so a smoke column is
	// already up when the scene starts instead of growing for Lifetime seconds.
	if (m_prewarm && !m_static && !m_burstMode) {
		m_prewarm = false;
		const int steps = std::min(600, (int)std::ceil(m_lifetime * 30.0f));
		for (int i = 0; i < steps; ++i) {
			Update(1.0f / 30.0f, worldOrigin);
		}
	}

	m_simTime += deltaTime;
	PollFragShaderReload(deltaTime);

	if (m_static) {
		return;
	}

	const unsigned int writeIndex = 1 - m_readIndex;

	bool burstNow = false;
	if (m_burstMode) {
		if (m_burstInterval > 0.0f) {
			m_burstTimer += deltaTime;
			if (m_burstTimer >= m_burstInterval) {
				m_burstTimer = std::fmod(m_burstTimer, m_burstInterval);
				m_burstPending = true;
			}
		}
		burstNow = m_burstPending;
		m_burstPending = false;
	}

	// Use Object Rotation: the local-space vectors follow the owner's orientation.
	const mt::mat3 rot = m_useObjectRotation ? worldRot : mt::mat3::Identity();
	const mt::vec3 offset = rot * mt::vec3(m_emitterPos[0], m_emitterPos[1], m_emitterPos[2]);
	const mt::vec3 gravity = rot * mt::vec3(m_gravity[0], m_gravity[1], m_gravity[2]);
	const mt::vec3 velocityBase = rot * mt::vec3(m_velocityBase[0], m_velocityBase[1], m_velocityBase[2]);
	const mt::vec3 emissionDir = rot * mt::vec3(m_emissionDir[0], m_emissionDir[1], m_emissionDir[2]);
	mt::vec3 vortexAxis = rot * mt::vec3(0.0f, 0.0f, 1.0f);
	vortexAxis.Normalize();
	const float emitterPos[3] = {
		worldOrigin[0] + offset[0],
		worldOrigin[1] + offset[1],
		worldOrigin[2] + offset[2]
	};

	glEnable(GL_RASTERIZER_DISCARD);
	glUseProgram(m_shaderCache->GetUpdateProgram());

	glUniform1f(m_shaderCache->GetDeltaTimeLoc(), deltaTime);
	glUniform1f(m_shaderCache->GetLifetimeLoc(), m_lifetime);
	glUniform1f(m_shaderCache->GetEmitterRadiusLoc(), m_emitterRadius);
	glUniform1f(m_shaderCache->GetVelocityRandomnessLoc(), m_velocityRandomness);
	glUniform1f(m_shaderCache->GetTimeLoc(), m_simTime);
	glUniform3fv(m_shaderCache->GetGravityLoc(), 1, gravity.Data());
	glUniform3fv(m_shaderCache->GetEmitterPosLoc(), 1, emitterPos);
	glUniform3fv(m_shaderCache->GetVelocityBaseLoc(), 1, velocityBase.Data());
	glUniform3fv(m_shaderCache->GetEmissionDirLoc(), 1, emissionDir.Data());
	glUniform1f(m_shaderCache->GetEmissionAngleLoc(), m_emissionAngle);
	glUniform1i(m_shaderCache->GetBurstModeLoc(), m_burstMode ? 1 : 0);
	glUniform1i(m_shaderCache->GetBurstNowLoc(), burstNow ? 1 : 0);
	glUniform1f(m_shaderCache->GetDragLoc(), m_drag);

	glUniform1i(m_shaderCache->GetCollisionModeLoc(), (int)m_collisionMode);
	glUniform1f(m_shaderCache->GetCollisionHeightLoc(), m_collisionHeight);
	glUniform1f(m_shaderCache->GetCollisionBounceLoc(), m_collisionBounce);
	glUniform1f(m_shaderCache->GetCollisionFrictionLoc(), m_collisionFriction);

	glUniform1i(m_shaderCache->GetUseVortexLoc(), (int)m_useVortex);
	glUniform1f(m_shaderCache->GetVortexRotationSpeedLoc(), m_vortexRotationSpeed);
	glUniform1f(m_shaderCache->GetVortexRadiusTopLoc(), m_vortexRadiusTop);
	glUniform1f(m_shaderCache->GetVortexHeightLoc(), m_vortexHeight);
	glUniform3fv(m_shaderCache->GetVortexAxisLoc(), 1, vortexAxis.Data());

	if (m_collisionMode == 2 /* GPU_PARTICLE_COLLISION_DEPTH */) {
		// Reuses the dedicated collider depth texture populated by objects flagged
		// use_gpu_particle_collider (KX_KetsjiEngine::RenderCollisionDepthBuffer) -- necessarily
		// one frame behind, since that pass runs during render, after this simulation step.
		// Degrades to no-op (handled in the shader via u_collisionDepthTexValid) when no
		// collider object exists in the scene yet this session.
		float viewProj[16];
		const int valid = GPU_texture_get_global_collider_depth_viewproj(viewProj);
		glUniform1i(m_shaderCache->GetCollisionDepthTexValidLoc(), valid);
		if (valid) {
			glUniformMatrix4fv(m_shaderCache->GetCollisionViewProjLoc(), 1, GL_FALSE, viewProj);
			GPUTexture *depthTex = *GPU_texture_global_collider_depth_ptr();
			glActiveTexture(GL_TEXTURE3);
			glBindTexture(GL_TEXTURE_2D, GPU_texture_opengl_bindcode(depthTex));
			glUniform1i(m_shaderCache->GetCollisionDepthTexLoc(), 3);
			glActiveTexture(GL_TEXTURE0);
		}
	}
	else {
		glUniform1i(m_shaderCache->GetCollisionDepthTexValidLoc(), 0);
	}

	glBindVertexArray(m_vao[m_readIndex]);
	glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, m_vbo[writeIndex]);

	glBeginTransformFeedback(GL_POINTS);
	glDrawArrays(GL_POINTS, 0, m_particleCount);
	glEndTransformFeedback();

	glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);
	glBindVertexArray(0);
	glUseProgram(0);
	glDisable(GL_RASTERIZER_DISCARD);

	m_readIndex = writeIndex;
}

void RAS_ParticleBuffer::Draw(const mt::mat4 &view, const mt::mat4 &projection, unsigned int softDepthTex)
{
	if (!m_valid || !m_enabled) {
		return;
	}

	glUseProgram(m_shaderCache->GetDrawProgram());
	glUniformMatrix4fv(m_shaderCache->GetDrawViewLoc(), 1, GL_FALSE, (const float *)view.Data());
	glUniformMatrix4fv(m_shaderCache->GetDrawProjLoc(), 1, GL_FALSE, (const float *)projection.Data());
	glUniform1f(m_shaderCache->GetDrawLifetimeLoc(), m_lifetime);
	glUniform1f(m_shaderCache->GetDrawSizeLoc(), m_billboardSize);
	glUniform1f(m_shaderCache->GetDrawEndSizeLoc(), m_endSize);
	glUniform4fv(m_shaderCache->GetDrawColorLoc(), 1, m_color);
	glUniform4fv(m_shaderCache->GetDrawEndColorLoc(), 1, m_endColor);
	glUniform1f(m_shaderCache->GetDrawTimeLoc(), m_simTime);
	glUniform1i(m_shaderCache->GetDrawBillboardModeLoc(), (int)m_billboardMode);
	static const float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
	glUniformMatrix4fv(m_shaderCache->GetDrawModelLoc(), 1, GL_FALSE, m_static ? m_model : kIdentity);
	glUniform1i(m_shaderCache->GetDrawStaticLoc(), m_static ? 1 : 0);
	glUniform1i(m_shaderCache->GetDrawUseTextureLoc(), m_texture != 0 ? 1 : 0);
	glUniform4fv(m_shaderCache->GetDrawFlipbookLoc(), 1, m_flipbook);
	if (m_texture != 0) {
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, m_texture);
		glUniform1i(m_shaderCache->GetDrawTextureLoc(), 0);
	}

	glUniform1i(m_shaderCache->GetDrawUseSizeCurveLoc(), m_useSizeCurve ? 1 : 0);
	if (m_useSizeCurve) {
		glActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, m_sizeCurveTexture);
		glUniform1i(m_shaderCache->GetDrawSizeCurveTexLoc(), 1);
	}

	glUniform1i(m_shaderCache->GetDrawUseColorCurveLoc(), m_useColorCurve ? 1 : 0);
	if (m_useColorCurve) {
		glActiveTexture(GL_TEXTURE2);
		glBindTexture(GL_TEXTURE_2D, m_colorCurveTexture);
		glUniform1i(m_shaderCache->GetDrawColorCurveTexLoc(), 2);
	}
	// Soft particles only with a perspective camera (ortho depth is already linear and rare
	// here) and for simulated sprites -- road reflectors are tiny and sit on the geometry.
	const float *proj = (const float *)projection.Data();
	const bool soft = softDepthTex != 0 && !m_static && proj[15] == 0.0f;
	glUniform1i(m_shaderCache->GetDrawSoftValidLoc(), soft ? 1 : 0);
	if (soft) {
		glActiveTexture(GL_TEXTURE4);
		glBindTexture(GL_TEXTURE_2D, softDepthTex);
		glUniform1i(m_shaderCache->GetDrawSoftDepthTexLoc(), 4);
		glUniform2f(m_shaderCache->GetDrawProjZLoc(), proj[10], proj[14]);
		glUniform2f(m_shaderCache->GetDrawSoftOriginLoc(), m_softOriginX, m_softOriginY);
		glUniform1f(m_shaderCache->GetDrawSoftDistanceLoc(), std::max(0.05f, 0.35f * std::max(m_billboardSize, m_endSize)));
	}
	glActiveTexture(GL_TEXTURE0);

	// Keep depth testing (occluded by scene geometry) but don't write depth, so overlapping
	// particles blend instead of z-fighting/occluding each other. Additive (GPU_PARTICLE_BLEND_ADDITIVE
	// in DNA_object_types.h, value 1) glows onto the scene for fire/sparks/electricity presets;
	// alpha (value 0, default) is opaque mix for smoke/dust.
	glEnable(GL_BLEND);
	// Looks tagged PARTICLE_BLEND_PREMULT_ADDITIVE (the built-in fire) always add: SRC_ALPHA,ONE on
	// straight rgb equals ONE,ONE on premultiplied rgb*alpha, and keeps the soft-particle fade
	// (which scales alpha only) working.
	const bool forceAdditive = !m_customFragShader.empty() &&
	                           m_customFragShader.find("PARTICLE_BLEND_PREMULT_ADDITIVE") != std::string::npos;
	if (m_blendMode == 1 || forceAdditive) {
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	}
	else {
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}
	glDepthMask(GL_FALSE);

	if (m_backfaceCulling) {
		glEnable(GL_CULL_FACE);
	}

	if (m_shapeDirty) {
		RebuildShape();
	}
	glBindVertexArray(m_drawVao[m_readIndex]);
	RAS_DrawArraysInstanced(GL_TRIANGLE_FAN, 0, m_shapeVerts, m_particleCount);
	glBindVertexArray(0);

	if (m_backfaceCulling) {
		glDisable(GL_CULL_FACE);
	}

	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	// Blend mexido direto no GL: invalida o cache de GPU_set_material_alpha_blend(),
	// senão o próximo material com o mesmo modo pula a chamada e sai sem blend.
	GPU_set_material_alpha_blend(-1);
	if (m_texture != 0) {
		glBindTexture(GL_TEXTURE_2D, 0);
	}
	if (soft) {
		glActiveTexture(GL_TEXTURE4);
		glBindTexture(GL_TEXTURE_2D, 0);
		glActiveTexture(GL_TEXTURE0);
	}

	glUseProgram(0);
}

bool RAS_ParticleBuffer::Resize(unsigned int newCount)
{
	if (!m_valid || newCount == 0 || m_static) {
		return false;
	}
	if (newCount == m_particleCount) {
		return true;
	}

	const std::vector<float> initial = BuildInitialPool(newCount);
	const GLsizeiptr bufferSize = (GLsizeiptr)(newCount * kFloatsPerParticle * sizeof(float));

	// Respecify both ping-pong buffers in place (same GL names) -- the VAOs built in Create()
	// reference these buffers by ID, not by size, so their attrib bindings stay valid. Buffer 0
	// gets the freshly staggered pool, buffer 1 is left uninitialized (it's a write target on
	// the next Update() call).
	glBindBuffer(GL_ARRAY_BUFFER, m_vbo[0]);
	glBufferData(GL_ARRAY_BUFFER, bufferSize, initial.data(), GL_STREAM_COPY);
	glBindBuffer(GL_ARRAY_BUFFER, m_vbo[1]);
	glBufferData(GL_ARRAY_BUFFER, bufferSize, nullptr, GL_STREAM_COPY);
	glBindBuffer(GL_ARRAY_BUFFER, 0);

	m_particleCount = newCount;
	m_readIndex = 0;
	return true;
}

bool RAS_ParticleBuffer::SetStaticPositions(const std::vector<float> &localPositions)
{
	const unsigned int count = (unsigned int)(localPositions.size() / 3);
	if (!m_valid || count == 0) {
		return false;
	}

	// Same 7-float layout as BuildInitialPool; velocity unused, age 0 (the draw shader ignores
	// age for static buffers, so they never fade or resize).
	std::vector<float> pool(count * kFloatsPerParticle, 0.0f);
	for (unsigned int i = 0; i < count; ++i) {
		pool[i * kFloatsPerParticle + 0] = localPositions[i * 3 + 0];
		pool[i * kFloatsPerParticle + 1] = localPositions[i * 3 + 1];
		pool[i * kFloatsPerParticle + 2] = localPositions[i * 3 + 2];
	}

	const GLsizeiptr bufferSize = (GLsizeiptr)(count * kFloatsPerParticle * sizeof(float));
	for (int i = 0; i < 2; ++i) {
		glBindBuffer(GL_ARRAY_BUFFER, m_vbo[i]);
		glBufferData(GL_ARRAY_BUFFER, bufferSize, pool.data(), GL_STATIC_DRAW);
	}
	glBindBuffer(GL_ARRAY_BUFFER, 0);

	m_particleCount = count;
	m_readIndex = 0;
	m_static = true;
	return true;
}

bool RAS_ParticleBuffer::LoadTextureFromPath(const std::string &path)
{
	if (path.empty()) {
		SetTexture(0, "");
		m_textureAlpha.clear();
		m_textureAlphaW = m_textureAlphaH = 0;
		return true;
	}

	// BKE_image_load_exists dedups by path against already-loaded Image datablocks;
	// GPU_texture_from_blender caches the GPUTexture on the Image itself, so re-loading
	// the same path repeatedly does not reload/re-upload the texture.
	Image *image = BKE_image_load_exists(G.main, path.c_str());
	if (!image) {
		CM_Error("could not load particle texture image '" << path << "'");
		return false;
	}

	GPUTexture *gputex = GPU_texture_from_blender(image, nullptr, RAS_Texture::GetTexture2DType(), false, 0.0, true);
	if (!gputex) {
		CM_Error("could not create GPU texture from particle texture image '" << path << "'");
		return false;
	}

	SetTexture((unsigned int)GPU_texture_opengl_bindcode(gputex), path);

	// Keep the alpha to trim the drawn shape to the sprite (RebuildShape).
	m_textureAlpha.clear();
	m_textureAlphaW = m_textureAlphaH = 0;
	ImBuf *ibuf = BKE_image_acquire_ibuf(image, nullptr, nullptr);
	if (ibuf && ibuf->x > 0 && ibuf->y > 0 && (ibuf->rect || ibuf->rect_float)) {
		const size_t count = (size_t)ibuf->x * ibuf->y;
		m_textureAlpha.resize(count);
		if (ibuf->rect) {
			const unsigned char *px = (const unsigned char *)ibuf->rect;
			for (size_t i = 0; i < count; ++i) {
				m_textureAlpha[i] = px[i * 4 + 3];
			}
		}
		else {
			for (size_t i = 0; i < count; ++i) {
				const float a = ibuf->rect_float[i * 4 + 3];
				m_textureAlpha[i] = (unsigned char)(std::min(std::max(a, 0.0f), 1.0f) * 255.0f + 0.5f);
			}
		}
		m_textureAlphaW = ibuf->x;
		m_textureAlphaH = ibuf->y;
	}
	BKE_image_release_ibuf(image, ibuf, nullptr);
	return true;
}

void RAS_ParticleBuffer::RebuildShape()
{
	m_shapeDirty = false;
	if (!m_quadVbo) {
		return;
	}
	enum { SHAPE_QUAD, SHAPE_ROUND, SHAPE_TEXTURE } kind = SHAPE_QUAD;
	// Only looks whose mask is known: the default sprite and Dissolve use the texture alpha, or a
	// round mask (zero past length(v_uv) = 0.5) without texture; Smoke, Sparkle and Rainbow Trail
	// are always round. Other looks and user scripts may draw anywhere in the quad.
	const std::string &src = m_customFragShader;
	const bool textureLook = src.empty() || src == RAS_GetBuiltinParticleLookSource(GPU_PARTICLE_LOOK_DISSOLVE);
	if (textureLook) {
		kind = (m_texture == 0) ? SHAPE_ROUND : SHAPE_TEXTURE;
	}
	else if (src == RAS_GetBuiltinParticleLookSource(GPU_PARTICLE_LOOK_SMOKE) ||
	         src == RAS_GetBuiltinParticleLookSource(GPU_PARTICLE_LOOK_SPARKLE) ||
	         src == RAS_GetBuiltinParticleLookSource(GPU_PARTICLE_LOOK_RAINBOW_TRAIL))
	{
		kind = SHAPE_ROUND;
	}
	// Measurement switch: ANASTACIO_PARTICLE_TRIM=0 draws the full quad.
	const char *env = getenv("ANASTACIO_PARTICLE_TRIM");
	if (env && env[0] == '0') {
		kind = SHAPE_QUAD;
	}

	const float kPi = 3.14159265358979f;
	std::vector<float> corners;
	if (kind == SHAPE_ROUND) {
		// Octagon around the circle of radius 0.5: 17% less area, the same pixels.
		const float r = 0.5f / cosf(kPi / 8.0f);
		for (int k = 0; k < 8; ++k) {
			const float a = kPi / 8.0f + k * kPi / 4.0f;
			corners.push_back(r * cosf(a));
			corners.push_back(r * sinf(a));
		}
	}
	else if (kind == SHAPE_TEXTURE && !m_textureAlpha.empty()) {
		// Union of every flipbook frame: the same shape is drawn whatever frame is shown.
		int cw, ch;
		const std::vector<unsigned char> u = RAS_SpriteAlphaUnion(m_textureAlpha.data(), m_textureAlphaW,
		    m_textureAlphaH, (int)m_flipbook[0], (int)m_flipbook[1], cw, ch);
		// Mipmaps spread alpha outwards on small/far sprites: keep a few texels around.
		const int margin = std::max(1, std::min(cw, ch) / 128);
		// Any alpha counts: hundreds of overlapping sprites add up even 1/255 fringes.
		corners = RAS_SpriteOutline(u.data(), cw, ch, 8, margin, 0, 0.05f);
		for (float &c : corners) {
			c -= 0.5f;
		}
	}
	if (corners.size() < 6) {
		corners = {-0.5f, -0.5f, 0.5f, -0.5f, 0.5f, 0.5f, -0.5f, 0.5f};
	}

	glBindBuffer(GL_ARRAY_BUFFER, m_quadVbo);
	glBufferData(GL_ARRAY_BUFFER, corners.size() * sizeof(float), corners.data(), GL_STATIC_DRAW);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	m_shapeVerts = (unsigned int)(corners.size() / 2);
}

void RAS_ParticleBuffer::BakeSizeCurve(const CurveMapping *cumap)
{
	const int N = 64;
	float samples[N];

	// curvemapping_evaluateF requires the curve's table to have been built first; it's a
	// no-op if already up to date, so safe to call every bake.
	CurveMapping *mutable_cumap = const_cast<CurveMapping *>(cumap);
	curvemapping_initialize(mutable_cumap);
	for (int i = 0; i < N; ++i) {
		const float t = (float)i / (float)(N - 1);
		samples[i] = curvemapping_evaluateF(cumap, 0, t);
	}

	if (!m_sizeCurveTexture) {
		glGenTextures(1, &m_sizeCurveTexture);
	}
	glBindTexture(GL_TEXTURE_2D, m_sizeCurveTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, N, 1, 0, GL_RED, GL_FLOAT, samples);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);

	m_useSizeCurve = true;
}

void RAS_ParticleBuffer::BakeColorCurve(const CurveMapping *cumap)
{
	CurveMapping *mutable_cumap = const_cast<CurveMapping *>(cumap);
	curvemapping_initialize(mutable_cumap);

	float *table = nullptr;
	int size = 0;
	curvemapping_table_RGBA(cumap, &table, &size);

	if (!m_colorCurveTexture) {
		glGenTextures(1, &m_colorCurveTexture);
	}
	glBindTexture(GL_TEXTURE_2D, m_colorCurveTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, size, 1, 0, GL_RGBA, GL_FLOAT, table);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
	MEM_freeN(table);

	m_useColorCurve = true;
}
