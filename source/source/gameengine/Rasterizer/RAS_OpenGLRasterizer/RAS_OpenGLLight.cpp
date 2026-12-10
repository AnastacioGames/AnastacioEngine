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
 * Contributor(s): Mitchell Stokes
 *
 * ***** END GPL LICENSE BLOCK *****
 */

#include "GPU_glew.h"

#include <stdio.h>
#include <algorithm>
#include <cmath>


#include "RAS_OpenGLLight.h"
#include "RAS_Rasterizer.h"
#include "RAS_ICanvas.h"

#include "KX_Camera.h"
#include "KX_LightObject.h"
#include "KX_Scene.h"

#include "DNA_lamp_types.h"
#include "DNA_scene_types.h"

#include "GPU_material.h"

#include "BLI_math_vector.h"

RAS_OpenGLLight::RAS_OpenGLLight(RAS_Rasterizer *ras)
	:m_rasterizer(ras),
	m_iesslot(-2),
	m_iesstrength(1.0f)
{
}

RAS_OpenGLLight::~RAS_OpenGLLight()
{
	GPULamp *lamp;
	KX_LightObject *kxlight = (KX_LightObject *)m_light;
	Lamp *la = (Lamp *)kxlight->GetBlenderObject()->data;

	if ((lamp = GetGPULamp())) {
		float obmat[4][4] = {{0}};
		GPU_lamp_update(lamp, 0, 0, obmat);
		GPU_lamp_update_distance(lamp, la->dist, la->att1, la->att2, la->coeff_const, la->coeff_lin, la->coeff_quad);
		GPU_lamp_update_spot(lamp, la->spotsize, la->spotblend);
	}
}

/* What glLightfv does to GL_POSITION/GL_SPOT_DIRECTION: multiply by the current modelview. */
static void light_to_eye_space(const float viewmat[16], const float vec[4], float r_eye[4])
{
	for (int row = 0; row < 4; row++) {
		r_eye[row] = viewmat[row] * vec[0] + viewmat[4 + row] * vec[1] + viewmat[8 + row] * vec[2] +
		             viewmat[12 + row] * vec[3];
	}
}

bool RAS_OpenGLLight::ApplyFixedFunctionLighting(KX_Scene *kxscene, int oblayer, int slot, const float viewmat[16],
                                                 GPUSceneLight *r_light)
{
	KX_Scene *lightscene = (KX_Scene *)m_scene;
	KX_LightObject *kxlight = (KX_LightObject *)m_light;
	float vec[4];
	int scenelayer = ~0;

	if (kxscene && kxscene->GetBlenderScene()) {
		scenelayer = kxscene->GetBlenderScene()->lay;
	}

	/* only use lights in the same layer as the object */
	if (!(m_layer & oblayer)) {
		return false;
	}
	/* only use lights in the same scene, and in a visible layer */
	if (kxscene != lightscene || !(m_layer & scenelayer)) {
		return false;
	}

	const mt::mat4 worldmatrix = mt::mat4::FromAffineTransform(kxlight->NodeGetWorldTransform());


	vec[0] = worldmatrix(0, 3);
	vec[1] = worldmatrix(1, 3);
	vec[2] = worldmatrix(2, 3);
	vec[3] = 1.0f;

	if (m_type == RAS_ILightObject::LIGHT_SUN) {

		vec[0] = worldmatrix(0, 2);
		vec[1] = worldmatrix(1, 2);
		vec[2] = worldmatrix(2, 2);
		//vec[0] = base->object->obmat[2][0];
		//vec[1] = base->object->obmat[2][1];
		//vec[2] = base->object->obmat[2][2];
		vec[3] = 0.0f;
#ifdef WITH_GL_PROFILE_COMPAT
		glLightfv((GLenum)(GL_LIGHT0 + slot), GL_POSITION, vec);
#endif
		light_to_eye_space(viewmat, vec, r_light->position);
		/* GL's derived halfVector for a directional light with a non-local viewer. */
		float half[3] = {r_light->position[0], r_light->position[1], r_light->position[2] + 1.0f};
		normalize_v3(half);
		copy_v3_v3(r_light->halfvector, half);
	}
	else {
		//vec[3] = 1.0;
#ifdef WITH_GL_PROFILE_COMPAT
		glLightfv((GLenum)(GL_LIGHT0 + slot), GL_POSITION, vec);
		glLightf((GLenum)(GL_LIGHT0 + slot), GL_CONSTANT_ATTENUATION, 1.0f);
		glLightf((GLenum)(GL_LIGHT0 + slot), GL_LINEAR_ATTENUATION, m_att1 / m_distance);
		// without this next line it looks backward compatible.
		//attennuation still is acceptable
		glLightf((GLenum)(GL_LIGHT0 + slot), GL_QUADRATIC_ATTENUATION, m_att2 / (m_distance * m_distance));
#endif
		light_to_eye_space(viewmat, vec, r_light->position);
		r_light->constantatt = 1.0f;

		if (m_iesslot == -2) {
			GPULamp *gpulamp = GetGPULamp();
			m_iesslot = gpulamp ? GPU_lamp_ies_slot(gpulamp, &m_iesstrength) : -1;
		}
		if (m_iesslot >= 0) {
			r_light->iesinfo[0] = (float)(m_iesslot + 1);
			r_light->iesinfo[1] = m_iesstrength;
			for (int axis = 0; axis < 3; axis++) {
				float dir[4] = {worldmatrix(0, axis), worldmatrix(1, axis), worldmatrix(2, axis), 0.0f};
				float eyedir[4];
				light_to_eye_space(viewmat, dir, eyedir);
				normalize_v3_v3(r_light->iesaxes[axis], eyedir);
			}
		}
		r_light->linearatt = m_att1 / m_distance;
		r_light->quadraticatt = m_att2 / (m_distance * m_distance);

		if (m_type == RAS_ILightObject::LIGHT_SPOT) {
			vec[0] = -worldmatrix(0, 2);
			vec[1] = -worldmatrix(1, 2);
			vec[2] = -worldmatrix(2, 2);
			//vec[0] = -base->object->obmat[2][0];
			//vec[1] = -base->object->obmat[2][1];
			//vec[2] = -base->object->obmat[2][2];
#ifdef WITH_GL_PROFILE_COMPAT
			glLightfv((GLenum)(GL_LIGHT0 + slot), GL_SPOT_DIRECTION, vec);
			/* m_spotsize is in radians (Lamp.spot_size); GL_SPOT_CUTOFF is the half-angle in degrees,
			 * valid range [0, 90] (or 180 = no cone). */
			glLightf((GLenum)(GL_LIGHT0 + slot), GL_SPOT_CUTOFF, std::min(m_spotsize * (0.5f * 180.0f / 3.14159265f), 90.0f));
			glLightf((GLenum)(GL_LIGHT0 + slot), GL_SPOT_EXPONENT, 128.0f * m_spotblend);
#endif
			vec[3] = 0.0f;
			float eyedir[4];
			light_to_eye_space(viewmat, vec, eyedir);
			copy_v3_v3(r_light->spotdirection, eyedir);
			r_light->spotcutoff = std::min(m_spotsize * (0.5f * 180.0f / 3.14159265f), 90.0f);
			r_light->spotcoscutoff = cosf(r_light->spotcutoff * (3.14159265f / 180.0f));
			r_light->spotexponent = 128.0f * m_spotblend;
		}
		else {
#ifdef WITH_GL_PROFILE_COMPAT
			glLightf((GLenum)(GL_LIGHT0 + slot), GL_SPOT_CUTOFF, 180.0f);
#endif
			r_light->spotcutoff = 180.0f;
			r_light->spotcoscutoff = -1.0f;
		}
	}

	if (m_nodiffuse) {
		vec[0] = vec[1] = vec[2] = vec[3] = 0.0f;
	}
	else {
		vec[0] = m_energy * m_color[0];
		vec[1] = m_energy * m_color[1];
		vec[2] = m_energy * m_color[2];
		vec[3] = 1.0f;
	}

#ifdef WITH_GL_PROFILE_COMPAT
	glLightfv((GLenum)(GL_LIGHT0 + slot), GL_DIFFUSE, vec);
#endif
	copy_v4_v4(r_light->diffuse, vec);
	if (m_nospecular) {
		vec[0] = vec[1] = vec[2] = vec[3] = 0.0f;
	}
	else if (m_nodiffuse) {
		vec[0] = m_energy * m_color[0];
		vec[1] = m_energy * m_color[1];
		vec[2] = m_energy * m_color[2];
		vec[3] = 1.0f;
	}

#ifdef WITH_GL_PROFILE_COMPAT
	glLightfv((GLenum)(GL_LIGHT0 + slot), GL_SPECULAR, vec);
	glEnable((GLenum)(GL_LIGHT0 + slot));
#endif
	copy_v4_v4(r_light->specular, vec);

	return true;
}

GPULamp *RAS_OpenGLLight::GetGPULamp()
{
	KX_LightObject *kxlight = (KX_LightObject *)m_light;

	KX_GameObject *groupObj = kxlight->GetDupliGroupObject();
	Object *blenderGroup = groupObj ? groupObj->GetBlenderObject() : nullptr;
	GPULamp *lamp = GPU_lamp_from_blender(kxlight->GetScene()->GetBlenderScene(), kxlight->GetBlenderObject(), blenderGroup);
	// Shadow size asked from Python; a recreated GPU lamp starts again from the lamp's Size.
	if (lamp && m_shadowMapSize > 0) {
		const int size = GPU_lamp_shadow_size(lamp);
		if (size != 0 && size != m_shadowMapSize) {
			GPU_lamp_shadow_set_size(lamp, m_shadowMapSize);
		}
	}
	return lamp;
}

int RAS_OpenGLLight::GetShadowMapSize()
{
	GPULamp *lamp = GetGPULamp();
	return lamp ? GPU_lamp_shadow_size(lamp) : 0;
}

bool RAS_OpenGLLight::HasShadowBuffer()
{
	GPULamp *lamp;

	if ((lamp = GetGPULamp())) {
		return GPU_lamp_has_shadow_buffer(lamp);
	}
	else {
		return false;
	}
}


bool RAS_OpenGLLight::NeedShadowUpdate()
{
	if (!m_staticShadow) {
		return true;
	}
	return m_requestShadowUpdate;
}

int RAS_OpenGLLight::GetShadowBindCode()
{
	GPULamp *lamp;

	if ((lamp = GetGPULamp())) {
		return GPU_lamp_shadow_bind_code(lamp);
	}
	return -1;
}

mt::mat4 RAS_OpenGLLight::GetViewMat()
{
	GPULamp *lamp = GetGPULamp();
	if (lamp) {
		return mt::mat4(GPU_lamp_get_viewmat(lamp));
	}
	return mt::mat4::Identity();
}

mt::mat4 RAS_OpenGLLight::GetWinMat()
{
	GPULamp *lamp = GetGPULamp();
	if (lamp) {
		return mt::mat4(GPU_lamp_get_winmat(lamp));
	}
	return mt::mat4::Identity();
}

mt::mat4 RAS_OpenGLLight::GetCascadeViewMat(short cascadeIndex)
{
	GPULamp *lamp = GetGPULamp();
	if (lamp && cascadeIndex >= 0 && cascadeIndex < 3) {
		GPULamp *cascadeLamp = (cascadeIndex == 0) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);
		if (cascadeLamp) {
			return mt::mat4(GPU_lamp_get_viewmat(cascadeLamp));
		}
	}
	return mt::mat4::Identity();
}

mt::mat4 RAS_OpenGLLight::GetCascadeWinMat(short cascadeIndex)
{
	GPULamp *lamp = GetGPULamp();
	if (lamp && cascadeIndex >= 0 && cascadeIndex < 3) {
		GPULamp *cascadeLamp = (cascadeIndex == 0) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);
		if (cascadeLamp) {
			return mt::mat4(GPU_lamp_get_winmat(cascadeLamp));
		}
	}
	return mt::mat4::Identity();
}

mt::mat4 RAS_OpenGLLight::GetShadowMatrix()
{
	GPULamp *lamp;

	if ((lamp = GetGPULamp())) {
		return mt::mat4(GPU_lamp_dynpersmat(lamp));
	}

	return mt::mat4::Identity();
}

mt::mat4 RAS_OpenGLLight::GetShadowWorldMatrix()
{
	GPULamp *lamp;

	if ((lamp = GetGPULamp())) {
		return mt::mat4(GPU_lamp_get_persmat(lamp));
	}

	return mt::mat4::Identity();
}

int RAS_OpenGLLight::GetShadowLayer()
{
	GPULamp *lamp;

	if ((lamp = GetGPULamp())) {
		return GPU_lamp_shadow_layer(lamp);
	}
	else {
		return 0;
	}
}

void RAS_OpenGLLight::BindShadowBuffer(RAS_ICanvas *canvas, KX_Camera *cam, mt::mat3x4& camtrans)
{
	GPULamp *lamp;
	float viewmat[4][4], winmat[4][4];
	int winsize;

	/* bind framebuffer */
	lamp = GetGPULamp();
	GPU_lamp_shadow_buffer_bind(lamp, viewmat, &winsize, winmat);

	if (GPU_lamp_shadow_buffer_type(lamp) == LA_SHADMAP_VARIANCE) {
		m_rasterizer->SetShadowMode(RAS_Rasterizer::RAS_SHADOW_VARIANCE);
	}
	else {
		m_rasterizer->SetShadowMode(RAS_Rasterizer::RAS_SHADOW_SIMPLE);
	}

	/* GPU_lamp_shadow_buffer_bind() changes the viewport, so update the canvas */
	canvas->UpdateViewPort(0, 0, winsize, winsize);

	/* setup camera transformation */
	mt::mat4 modelviewmat((float *)viewmat);
	mt::mat4 projectionmat((float *)winmat);

	const mt::mat3x4 trans = mt::mat3x4((float *)viewmat);
	camtrans = trans.Inverse();

	cam->SetModelviewMatrix(modelviewmat, RAS_Rasterizer::RAS_STEREO_LEFTEYE);
	cam->SetProjectionMatrix(projectionmat, RAS_Rasterizer::RAS_STEREO_LEFTEYE);

	cam->NodeSetLocalPosition(camtrans.TranslationVector3D());
	cam->NodeSetLocalOrientation(camtrans.RotationMatrix());
	cam->NodeUpdate();

	/* setup rasterizer transformations */
	m_rasterizer->SetProjectionMatrix(projectionmat);
	m_rasterizer->SetViewMatrix(modelviewmat);
}

void RAS_OpenGLLight::UnbindShadowBuffer()
{
	GPULamp *lamp = GetGPULamp();
	GPU_lamp_shadow_buffer_unbind(lamp);

	m_rasterizer->SetShadowMode(RAS_Rasterizer::RAS_SHADOW_NONE);

	m_requestShadowUpdate = false;
}

bool RAS_OpenGLLight::BeginShadowColor(short cascadeIndex)
{
	GPULamp *lamp = GetGPULamp();
	GPULamp *passLamp = (cascadeIndex == 0 || !lamp) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);
	if (!passLamp || !GPU_lamp_shadow_color_begin(passLamp)) {
		return false;
	}
	m_rasterizer->SetShadowColorPass(true);
	return true;
}

void RAS_OpenGLLight::EndShadowColor(short cascadeIndex, bool drewCasters)
{
	GPULamp *lamp = GetGPULamp();
	GPULamp *passLamp = (cascadeIndex == 0) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);
	m_rasterizer->SetShadowColorPass(false);
	GPU_lamp_shadow_color_end(passLamp, drewCasters);
}

bool RAS_OpenGLLight::ShadowColorDirty(short cascadeIndex)
{
	GPULamp *lamp = GetGPULamp();
	GPULamp *passLamp = (cascadeIndex == 0 || !lamp) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);
	return passLamp && GPU_lamp_shadow_color_dirty(passLamp);
}

bool RAS_OpenGLLight::HasPointShadow()
{
	GPULamp *lamp = GetGPULamp();
	return lamp && GPU_lamp_has_point_shadow(lamp);
}

void RAS_OpenGLLight::BindPointShadowFace(RAS_ICanvas *canvas, short face, KX_Camera *cam, mt::mat3x4& camtrans)
{
	GPULamp *lamp = GetGPULamp();
	float viewmat[4][4], winmat[4][4];
	int viewport[4];

	GPU_lamp_shadow_point_face_bind(lamp, face, viewmat, winmat, viewport);

	m_rasterizer->SetShadowMode(RAS_Rasterizer::RAS_SHADOW_SIMPLE);

	/* GPU_lamp_shadow_point_face_bind() sets the viewport to this face's tile */
	canvas->UpdateViewPort(viewport[0], viewport[1], viewport[2], viewport[3]);

	mt::mat4 modelviewmat((float *)viewmat);
	mt::mat4 projectionmat((float *)winmat);

	const mt::mat3x4 trans = mt::mat3x4((float *)viewmat);
	camtrans = trans.Inverse();

	cam->SetModelviewMatrix(modelviewmat, RAS_Rasterizer::RAS_STEREO_LEFTEYE);
	cam->SetProjectionMatrix(projectionmat, RAS_Rasterizer::RAS_STEREO_LEFTEYE);

	cam->NodeSetLocalPosition(camtrans.TranslationVector3D());
	cam->NodeSetLocalOrientation(camtrans.RotationMatrix());
	cam->NodeUpdate();

	m_rasterizer->SetProjectionMatrix(projectionmat);
	m_rasterizer->SetViewMatrix(modelviewmat);
}

bool RAS_OpenGLLight::HasCascadedShadow()
{
	GPULamp *lamp = GetGPULamp();
	return lamp && GPU_lamp_has_cascaded_shadow(lamp);
}

bool RAS_OpenGLLight::GetFarShadow(int& bindCode, mt::mat4& worldToShadow)
{
	GPULamp *lamp = GetGPULamp();
	if (!lamp || !GPU_lamp_has_shadow_buffer(lamp) || GPU_lamp_shadow_buffer_type(lamp) == LA_SHADMAP_VARIANCE) {
		return false;
	}
	if (GPU_lamp_has_cascaded_shadow(lamp)) {
		/* The last drawn cascade: Medium in two-cascade mode, Low otherwise. */
		lamp = GPU_lamp_get_cascade(lamp, (m_shadowcascadecount == 2) ? 0 : 1);
	}
	bindCode = GPU_lamp_shadow_bind_code(lamp);
	worldToShadow = mt::mat4(GPU_lamp_get_persmat(lamp));
	return bindCode > 0;
}

int RAS_OpenGLLight::GetShadowColorBindCode()
{
	GPULamp *lamp = GetGPULamp();
	if (!lamp || GPU_lamp_has_point_shadow(lamp)) {
		return -1;
	}
	/* Same map as GetFarShadow(): the last cascade. */
	if (GPU_lamp_has_cascaded_shadow(lamp)) {
		lamp = GPU_lamp_get_cascade(lamp, (m_shadowcascadecount == 2) ? 0 : 1);
	}
	return GPU_lamp_shadow_color_bind_code(lamp);
}

void RAS_OpenGLLight::BindCascadeShadowBuffer(RAS_ICanvas *canvas, short cascadeIndex, KX_Camera *cam, mt::mat3x4& camtrans,
                                              const mt::mat4& lightViewMat, const mt::mat4& lightWinMat)
{
	GPULamp *lamp = GetGPULamp();
	GPULamp *cascadeLamp = (cascadeIndex == 0) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);

	float inViewmat[4][4], inWinmat[4][4], viewmat[4][4], winmat[4][4];
	int winsize;

	lightViewMat.Pack(&inViewmat[0][0]);
	lightWinMat.Pack(&inWinmat[0][0]);

	GPU_lamp_shadow_buffer_bind_matrices(cascadeLamp, inViewmat, inWinmat, &winsize, viewmat, winmat);

	if (GPU_lamp_shadow_buffer_type(cascadeLamp) == LA_SHADMAP_VARIANCE) {
		m_rasterizer->SetShadowMode(RAS_Rasterizer::RAS_SHADOW_VARIANCE);
	}
	else {
		m_rasterizer->SetShadowMode(RAS_Rasterizer::RAS_SHADOW_SIMPLE);
	}

	/* GPU_lamp_shadow_buffer_bind_matrices() changes the viewport, so update the canvas */
	canvas->UpdateViewPort(0, 0, winsize, winsize);

	mt::mat4 modelviewmat((float *)viewmat);
	mt::mat4 projectionmat((float *)winmat);

	const mt::mat3x4 trans = mt::mat3x4((float *)viewmat);
	camtrans = trans.Inverse();

	cam->SetModelviewMatrix(modelviewmat, RAS_Rasterizer::RAS_STEREO_LEFTEYE);
	cam->SetProjectionMatrix(projectionmat, RAS_Rasterizer::RAS_STEREO_LEFTEYE);

	cam->NodeSetLocalPosition(camtrans.TranslationVector3D());
	cam->NodeSetLocalOrientation(camtrans.RotationMatrix());
	cam->NodeUpdate();

	m_rasterizer->SetProjectionMatrix(projectionmat);
	m_rasterizer->SetViewMatrix(modelviewmat);
}

void RAS_OpenGLLight::UnbindCascadeShadowBuffer(short cascadeIndex)
{
	GPULamp *lamp = GetGPULamp();
	GPULamp *cascadeLamp = (cascadeIndex == 0) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);
	GPU_lamp_shadow_buffer_unbind(cascadeLamp);

	m_rasterizer->SetShadowMode(RAS_Rasterizer::RAS_SHADOW_NONE);

	m_requestShadowUpdate = false;
}

bool RAS_OpenGLLight::NeedStaticShadowUpdate(short cascadeIndex, const mt::mat4& lightViewMat, const mt::mat4& lightWinMat)
{
	GPULamp *lamp = GetGPULamp();
	GPULamp *cascadeLamp = (cascadeIndex == 0) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);

	if (!cascadeLamp || !GPU_lamp_shadow_static_ensure(cascadeLamp)) {
		return true;
	}

	float viewmat[4][4], winmat[4][4];
	lightViewMat.Pack(&viewmat[0][0]);
	lightWinMat.Pack(&winmat[0][0]);

	return !GPU_lamp_shadow_static_matches(cascadeLamp, viewmat, winmat);
}

void RAS_OpenGLLight::BindStaticShadowBuffer(RAS_ICanvas *canvas, short cascadeIndex, KX_Camera *cam, mt::mat3x4& camtrans,
                                             const mt::mat4& lightViewMat, const mt::mat4& lightWinMat)
{
	GPULamp *lamp = GetGPULamp();
	GPULamp *cascadeLamp = (cascadeIndex == 0) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);

	int winsize;
	GPU_lamp_shadow_static_buffer_bind(cascadeLamp, &winsize);

	m_rasterizer->SetShadowMode(RAS_Rasterizer::RAS_SHADOW_SIMPLE);

	/* GPU_lamp_shadow_static_buffer_bind() changes the viewport, so update the canvas */
	canvas->UpdateViewPort(0, 0, winsize, winsize);

	float viewmat[4][4], winmat[4][4];
	lightViewMat.Pack(&viewmat[0][0]);
	lightWinMat.Pack(&winmat[0][0]);

	mt::mat4 modelviewmat((float *)viewmat);
	mt::mat4 projectionmat((float *)winmat);

	const mt::mat3x4 trans = mt::mat3x4((float *)viewmat);
	camtrans = trans.Inverse();

	cam->SetModelviewMatrix(modelviewmat, RAS_Rasterizer::RAS_STEREO_LEFTEYE);
	cam->SetProjectionMatrix(projectionmat, RAS_Rasterizer::RAS_STEREO_LEFTEYE);

	cam->NodeSetLocalPosition(camtrans.TranslationVector3D());
	cam->NodeSetLocalOrientation(camtrans.RotationMatrix());
	cam->NodeUpdate();

	m_rasterizer->SetProjectionMatrix(projectionmat);
	m_rasterizer->SetViewMatrix(modelviewmat);
}

void RAS_OpenGLLight::UnbindStaticShadowBuffer(short cascadeIndex, const mt::mat4& lightViewMat, const mt::mat4& lightWinMat)
{
	GPULamp *lamp = GetGPULamp();
	GPULamp *cascadeLamp = (cascadeIndex == 0) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);

	GPU_lamp_shadow_static_buffer_unbind(cascadeLamp);

	float viewmat[4][4], winmat[4][4];
	lightViewMat.Pack(&viewmat[0][0]);
	lightWinMat.Pack(&winmat[0][0]);
	GPU_lamp_shadow_static_mark_valid(cascadeLamp, viewmat, winmat);

	m_rasterizer->SetShadowMode(RAS_Rasterizer::RAS_SHADOW_NONE);
}

void RAS_OpenGLLight::CompositeStaticShadow(short cascadeIndex)
{
	GPULamp *lamp = GetGPULamp();
	GPULamp *cascadeLamp = (cascadeIndex == 0) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);
	GPU_lamp_shadow_composite_static(cascadeLamp);
}

void RAS_OpenGLLight::InvalidateStaticShadow()
{
	GPULamp *lamp = GetGPULamp();
	if (!lamp) {
		return;
	}

	GPU_lamp_shadow_static_invalidate(lamp);

	for (short i = 0; i < 2; ++i) {
		GPULamp *cascadeLamp = GPU_lamp_get_cascade(lamp, i);
		if (cascadeLamp) {
			GPU_lamp_shadow_static_invalidate(cascadeLamp);
		}
	}
}

void RAS_OpenGLLight::SetCascadeMatrices(short cascadeIndex, const mt::mat4& lightViewMat, const mt::mat4& lightWinMat)
{
	GPULamp *lamp = GetGPULamp();
	GPULamp *cascadeLamp = (cascadeIndex == 0) ? lamp : GPU_lamp_get_cascade(lamp, cascadeIndex - 1);
	if (!cascadeLamp) {
		return;
	}

	float viewmat[4][4], winmat[4][4];
	lightViewMat.Pack(&viewmat[0][0]);
	lightWinMat.Pack(&winmat[0][0]);
	GPU_lamp_shadow_set_matrices(cascadeLamp, viewmat, winmat);
}

void RAS_OpenGLLight::SetCascadeSplits(float split0, float split1)
{
	GPULamp *lamp = GetGPULamp();
	if (lamp) {
		GPU_lamp_set_cascade_splits(lamp, split0, split1);
	}
}

Image *RAS_OpenGLLight::GetTextureImage(short texslot)
{
	KX_LightObject *kxlight = (KX_LightObject *)m_light;
	Lamp *la = (Lamp *)kxlight->GetBlenderObject()->data;

	if (texslot >= MAX_MTEX || texslot < 0) {
		printf("KX_LightObject::GetTextureImage(): texslot exceeds slot bounds (0-%d)\n", MAX_MTEX - 1);
		return nullptr;
	}

	if (la->mtex[texslot]) {
		return la->mtex[texslot]->tex->ima;
	}

	return nullptr;
}

void RAS_OpenGLLight::Update(const mt::mat3x4& trans, bool hide)
{
	GPULamp *lamp = GetGPULamp();

	if (lamp) {
		float obmat[4][4];
		trans.PackFromAffineTransform(obmat);

		/* Before GPU_lamp_update, which builds the shadow projection from the spot angle: after it, an
		 * Auto Shadow lamp redraws with the previous angle and keeps that map. */
		GPU_lamp_update_spot(lamp, m_spotsize, m_spotblend);
		GPU_lamp_update(lamp, m_layer, hide, obmat);
		GPU_lamp_update_colors(lamp, m_color[0], m_color[1],
		                       m_color[2], m_energy);
		GPU_lamp_update_distance(lamp, m_distance, m_att1, m_att2, m_coeff_const, m_coeff_lin, m_coeff_quad);
	}
}

