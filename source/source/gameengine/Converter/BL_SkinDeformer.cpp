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

/** \file gameengine/Converter/BL_SkinDeformer.cpp
 *  \ingroup bgeconv
 */

#ifdef _MSC_VER
#  pragma warning (disable:4786)
#endif

// Eigen3 stuff used for BGEDeformVerts
#include <Eigen/Core>
#include <Eigen/LU>

#include "BL_SkinDeformer.h"
#include <string>
#include "RAS_IMaterial.h"
#include "RAS_DisplayArray.h"
#include "RAS_Mesh.h"
#include "RAS_MeshUser.h"
#include "RAS_BoundingBox.h"
#include "GPU_material.h"
#include "GPU_extensions.h"
#include "CM_Message.h"

#include "DNA_armature_types.h"
#include "DNA_action_types.h"
#include "DNA_material_types.h"
#include "DNA_mesh_types.h"
#include "DNA_meshdata_types.h"
#include "DNA_modifier_types.h"
#include "BLI_utildefines.h"
#include "BKE_armature.h"
#include "BKE_action.h"

extern "C" {
	#include "BKE_lattice.h"
	#include "BKE_deform.h"
}


#include "BLI_blenlib.h"
#include "BLI_math.h"

static short get_deformflags(Object *bmeshobj)
{
	short flags = ARM_DEF_VGROUP;

	ModifierData *md;
	for (md = (ModifierData *)bmeshobj->modifiers.first; md; md = md->next) {
		if (md->type == eModifierType_Armature) {
			flags |= ((ArmatureModifierData *)md)->deformflag;
			break;
		}
	}

	return flags;
}

BL_SkinDeformer::BL_SkinDeformer(KX_GameObject *gameobj,
                                 Object *bmeshobj_old, // Blender object that owns the new mesh
                                 Object *bmeshobj_new, // Blender object that owns the original mesh
                                 RAS_Mesh *mesh,
                                 BL_ArmatureObject *arma)
	:BL_MeshDeformer(gameobj, bmeshobj_old, mesh),
	m_armobj(arma),
	m_lastArmaUpdate(-1),
	m_copyNormals(false),
	m_gpuSkinState(GPUSkinState::UNCHECKED)
{
	// this is needed to ensure correct deformation of mesh:
	// the deformation is done with Blender's armature_deform_verts() function
	// that takes an object as parameter and not a mesh. The object matrice is used
	// in the calculation, so we must use the matrix of the original object to
	// simulate a pure replacement of the mesh.
	copy_m4_m4(m_obmat, bmeshobj_new->obmat);
	m_deformflags = get_deformflags(bmeshobj_new);
}

BL_SkinDeformer::~BL_SkinDeformer()
{
}

void BL_SkinDeformer::Apply(RAS_DisplayArray *array)
{
	for (DisplayArraySlot& slot : m_slots) {
		if (slot.m_displayArray == array) {
			const short modifiedFlag = slot.m_arrayUpdateClient.GetInvalidAndClear();
			if (modifiedFlag != RAS_DisplayArray::NONE_MODIFIED) {
				/// Update vertex data from the original mesh.
				array->UpdateFrom(slot.m_origDisplayArray, modifiedFlag);
			}

			break;
		}
	}
}

void BL_SkinDeformer::BlenderDeformVerts(bool recalcNormal)
{
	float obmat[4][4];  // the original object matrix
	Object *par_arma = m_armobj->GetArmatureObject();

	// save matrix first
	copy_m4_m4(obmat, m_objMesh->obmat);
	// set reference matrix
	copy_m4_m4(m_objMesh->obmat, m_obmat);

	armature_deform_verts(par_arma, m_objMesh, nullptr, (float(*)[3])m_transverts.data(), nullptr, m_bmesh->totvert, m_deformflags, nullptr, nullptr);

	// restore matrix
	copy_m4_m4(m_objMesh->obmat, obmat);

	if (recalcNormal) {
		RecalcNormals();
	}
}

void BL_SkinDeformer::EnsureDfnrToPCCache()
{
	if (!m_dfnrToPC.empty()) {
		return;
	}

	Object *par_arma = m_armobj->GetArmatureObject();
	const unsigned short defbase_tot = BLI_listbase_count(&m_objMesh->defbase);

	m_dfnrToPC.resize(defbase_tot);
	int i;
	bDeformGroup *dg;
	for (i = 0, dg = (bDeformGroup*)m_objMesh->defbase.first; dg; ++i, dg = dg->next) {
		m_dfnrToPC[i] = BKE_pose_channel_find_name(par_arma->pose, dg->name);

		if (m_dfnrToPC[i] && m_dfnrToPC[i]->bone->flag & BONE_NO_DEFORM) {
			m_dfnrToPC[i] = nullptr;
		}
	}
}

void BL_SkinDeformer::BGEDeformVerts(bool recalcNormal, bool fullNormals)
{
	const MDeformVert *dverts = m_bmesh->dvert;
	if (!dverts) {
		return;
	}

	/* The palette folds the armature/mesh space change (pre/post) into each bone matrix, so a vertex
	 * is a plain weighted sum of palette[bone] * co, exactly what the GPU path does. Blending the
	 * same matrices' 3x3 part for the normal keeps the normal in the mesh space even when the
	 * armature and the mesh objects are rotated differently. */
	UpdateBoneMatrixPalette();
	const unsigned short defbase_tot = m_dfnrToPC.size();
	const bool rotateNormals = recalcNormal && !fullNormals;

	for (int i = 0; i < m_bmesh->totvert; ++i) {
		const MDeformVert& dv = dverts[i];
		if (!dv.totweight) {
			continue;
		}

		const Eigen::Vector4f co(m_transverts[i].x, m_transverts[i].y, m_transverts[i].z, 1.0f);
		Eigen::Vector3f pos = Eigen::Vector3f::Zero();
		Eigen::Matrix3f rot = Eigen::Matrix3f::Zero();
		float contrib = 0.0f;

		const MDeformWeight *dw = dv.dw;
		for (unsigned int j = dv.totweight; j != 0; j--, dw++) {
			const unsigned int index = dw->def_nr;
			const float weight = dw->weight;
			if (index >= defbase_tot || !m_dfnrToPC[index] || weight == 0.0f) {
				continue;
			}

			const Eigen::Map<const Eigen::Matrix4f> mat(&m_boneMatrices[index * 16]);
			pos.noalias() += weight * (mat.topLeftCorner<3, 4>() * co);
			if (rotateNormals) {
				rot.noalias() += weight * mat.topLeftCorner<3, 3>();
			}
			contrib += weight;
		}

		/* Only groups without a deform bone (or zero weights): leave the vertex in rest pose, like
		 * Blender's armature_deform_verts, instead of dividing by zero. */
		if (contrib <= 0.0001f) {
			continue;
		}

		pos /= contrib;
		m_transverts[i] = mt::vec3(pos[0], pos[1], pos[2]);

		if (rotateNormals) {
			// Not normalized: the shaders normalize the normal anyway.
			Eigen::Map<Eigen::Vector3f> norm(m_transnors[i].data);
			const Eigen::Vector3f normorg = norm;
			norm.noalias() = rot * normorg;
		}
	}

	if (rotateNormals) {
		m_copyNormals = true;
	}
	else if (recalcNormal) {
		RecalcNormals();
	}
}

void BL_SkinDeformer::UpdateBoneMatrixPalette()
{
	EnsureDfnrToPCCache();
	const unsigned short defbase_tot = m_dfnrToPC.size();

	/* Same armature-space pre/post transform as BGEDeformVerts: folding it into each palette
	 * matrix here means the shader can do a plain linear blend skin (see USE_SKINNING in
	 * gpu_shader_vertex.glsl) and still match the CPU path exactly. */
	const Eigen::Matrix4f post_mat = Eigen::Matrix4f::Map((float*)m_obmat).inverse() * Eigen::Matrix4f::Map((float*)m_armobj->GetArmatureObject()->obmat);
	const Eigen::Matrix4f pre_mat = post_mat.inverse();

	m_boneMatrices.resize(defbase_tot * 16);

	for (unsigned short i = 0; i < defbase_tot; ++i) {
		bPoseChannel *pchan = m_dfnrToPC[i];
		Eigen::Matrix4f mat;
		if (pchan) {
			mat.noalias() = post_mat * Eigen::Matrix4f::Map((float*)pchan->chan_mat) * pre_mat;
		}
		else {
			mat = Eigen::Matrix4f::Identity();
		}
		memcpy(&m_boneMatrices[i * 16], mat.data(), sizeof(float) * 16);
	}
}

bool BL_SkinDeformer::GetBoneMatrices(const float **matrices, int *count) const
{
	/* The CPU paths fill the palette too: handing it to a material with GPU Skinning on would skin
	 * the already skinned vertices a second time. */
	if (m_gpuSkinState != GPUSkinState::ACTIVE || m_boneMatrices.empty()) {
		return false;
	}

	*matrices = m_boneMatrices.data();
	*count = m_boneMatrices.size() / 16;
	return true;
}

bool BL_SkinDeformer::IsGPUSkinned() const
{
	return m_armobj && m_armobj->GetVertDeformType() == ARM_VDEF_BGE_GPU;
}

static bool mesh_has_gpu_skinning_material(Mesh *bmesh)
{
	for (int i = 0; i < bmesh->totcol; ++i) {
		Material *ma = bmesh->mat[i];
		if (ma && (ma->shade_flag & MA_SKINNING)) {
			return true;
		}
	}
	return false;
}

bool BL_SkinDeformer::UseGPUSkinning()
{
	/* Checked once: the deform groups and the materials do not change while the deformer lives, and
	 * warning on every pose update flooded the console (and cost time) for a fallen back mesh. */
	if (m_gpuSkinState == GPUSkinState::UNCHECKED) {
		EnsureDfnrToPCCache();
		Object *armob = m_armobj->GetArmatureObject();
		if (GPU_max_skinning_bones() == 0 || m_dfnrToPC.size() > (size_t)GPU_max_skinning_bones()) {
			CM_Warning("armature \"" << armob->id.name + 2 << "\" deforms mesh \"" << m_bmesh->id.name + 2 << "\" with " <<
					m_dfnrToPC.size() << " vertex groups, exceeding the GPU skinning budget of " << GPU_max_skinning_bones() << " on this GPU" <<
					"; falling back to CPU skinning (RanGE Optimized)");
			m_gpuSkinState = GPUSkinState::FALLBACK;
		}
		else if (!mesh_has_gpu_skinning_material(m_bmesh)) {
			CM_Warning("mesh \"" << m_bmesh->id.name + 2 << "\" is deformed by armature \"" << armob->id.name + 2 <<
					"\" using RanGE GPU Skinning, but none of its materials have \"GPU Skinning\" enabled "
					"(Material Properties > Options); falling back to CPU skinning (RanGE Optimized)");
			m_gpuSkinState = GPUSkinState::FALLBACK;
		}
		else {
			m_gpuSkinState = GPUSkinState::ACTIVE;
		}
	}
	return m_gpuSkinState == GPUSkinState::ACTIVE;
}

void BL_SkinDeformer::UpdateGroupAabbs()
{
	/* Rest-pose box of the vertices of each deform group, plus one for the vertices no bone moves.
	 * A skinned vertex is a weighted average of its bones' transforms of the same point, so it lies
	 * in the union of those boxes transformed by their bones: a cheap, conservative culling box
	 * for GPU skinning, where the CPU never sees the deformed vertices. */
	EnsureDfnrToPCCache();
	const unsigned short defbase_tot = m_dfnrToPC.size();
	m_groupAabbMin.assign(defbase_tot, mt::vec3(FLT_MAX));
	m_groupAabbMax.assign(defbase_tot, mt::vec3(-FLT_MAX));
	m_restAabbMin = mt::vec3(FLT_MAX);
	m_restAabbMax = mt::vec3(-FLT_MAX);

	const MDeformVert *dverts = m_bmesh->dvert;
	for (int i = 0; i < m_bmesh->totvert; ++i) {
		const mt::vec3 co = m_transverts.empty() ? mt::vec3(m_bmesh->mvert[i].co) : mt::vec3(m_transverts[i]);
		bool moved = false;
		if (dverts) {
			const MDeformWeight *dw = dverts[i].dw;
			for (unsigned int j = dverts[i].totweight; j != 0; j--, dw++) {
				const unsigned int index = dw->def_nr;
				if (index < defbase_tot && m_dfnrToPC[index] && dw->weight != 0.0f) {
					m_groupAabbMin[index] = mt::vec3::Min(m_groupAabbMin[index], co);
					m_groupAabbMax[index] = mt::vec3::Max(m_groupAabbMax[index], co);
					moved = true;
				}
			}
		}
		if (!moved) {
			m_restAabbMin = mt::vec3::Min(m_restAabbMin, co);
			m_restAabbMax = mt::vec3::Max(m_restAabbMax, co);
		}
	}
}

void BL_SkinDeformer::UpdateGPUSkinBounds()
{
	mt::vec3 aabbMin = m_restAabbMin;
	mt::vec3 aabbMax = m_restAabbMax;

	for (unsigned short i = 0, size = m_groupAabbMin.size(); i < size; ++i) {
		const mt::vec3& gmin = m_groupAabbMin[i];
		const mt::vec3& gmax = m_groupAabbMax[i];
		if (gmin.x > gmax.x) {
			continue;
		}

		const Eigen::Map<const Eigen::Matrix4f> mat(&m_boneMatrices[i * 16]);
		for (unsigned short c = 0; c < 8; ++c) {
			const Eigen::Vector4f corner((c & 1) ? gmax.x : gmin.x, (c & 2) ? gmax.y : gmin.y, (c & 4) ? gmax.z : gmin.z, 1.0f);
			const Eigen::Vector3f p = mat.topLeftCorner<3, 4>() * corner;
			const mt::vec3 pos(p[0], p[1], p[2]);
			aabbMin = mt::vec3::Min(aabbMin, pos);
			aabbMax = mt::vec3::Max(aabbMax, pos);
		}
	}

	if (aabbMin.x <= aabbMax.x) {
		m_boundingBox->SetAabb(aabbMin, aabbMax);
	}
}

void BL_SkinDeformer::UpdateTransverts()
{
	if (m_transverts.empty()) {
		return;
	}

	// AABB Box : min/max.
	mt::vec3 aabbMin(FLT_MAX);
	mt::vec3 aabbMax(-FLT_MAX);

	const bool autoUpdate = m_gameobj->GetAutoUpdateBounds();

	const std::vector<mt::vec3_packed> tessDirs = ComputeTessDirs();

	// the vertex cache is unique to this deformer, no need to update it
	// if it wasn't updated! We must update all the materials at once
	// because we will not get here again for the other material
	for (const DisplayArraySlot& slot : m_slots) {
		RAS_DisplayArray *array = slot.m_displayArray;
		// for each vertex
		// copy the untransformed data from the original mvert
		for (unsigned int i = 0, size = array->GetVertexCount(); i < size; ++i) {
			const RAS_VertexInfo& vinfo = array->GetVertexInfo(i);
			const mt::vec3 pos = mt::vec3(m_transverts[vinfo.GetOrigIndex()]);
			array->SetPosition(i, pos);

			if (autoUpdate) {
				aabbMin = mt::vec3::Min(aabbMin, pos);
				aabbMax = mt::vec3::Max(aabbMax, pos);
			}
		}
		if (m_copyNormals) {
			for (unsigned int i = 0, size = array->GetVertexCount(); i < size; ++i) {
				const RAS_VertexInfo& vinfo = array->GetVertexInfo(i);
				array->SetNormal(i, m_transnors[vinfo.GetOrigIndex()]);
			}
		}

		if (array->GetFormat().hasTessData) {
			for (unsigned int i = 0, size = array->GetVertexCount(); i < size; ++i) {
				array->SetTessDir(i, tessDirs[array->GetVertexInfo(i).GetOrigIndex()]);
			}
		}

		array->NotifyUpdate(RAS_DisplayArray::POSITION_MODIFIED | RAS_DisplayArray::NORMAL_MODIFIED);
	}

	/* Without auto update the min/max were never accumulated: an inverted box would hide the object
	 * if the bounds get pushed anyway (UpdateBounds(true)). */
	if (autoUpdate) {
		m_boundingBox->SetAabb(aabbMin, aabbMax);
	}

	if (m_copyNormals) {
		m_copyNormals = false;
	}
}

bool BL_SkinDeformer::PoseContentChanged()
{
	Object *armob = m_armobj->GetArmatureObject();
	bPose *pose = armob->pose;

	size_t count = 16;
	if (pose) {
		count += 32 * BLI_listbase_count(&pose->chanbase);
	}

	bool changed = (m_lastPoseSnapshot.size() != count);
	if (changed) {
		m_lastPoseSnapshot.assign(count, 0.0f);
	}

	float *dst = m_lastPoseSnapshot.data();
	auto feed = [&changed, &dst](const float(*mat)[4]) {
		const float *src = &mat[0][0];
		if (!changed && memcmp(dst, src, sizeof(float) * 16) != 0) {
			changed = true;
		}
		memcpy(dst, src, sizeof(float) * 16);
		dst += 16;
	};

	feed(armob->obmat);
	if (pose) {
		for (bPoseChannel *pchan = (bPoseChannel *)pose->chanbase.first; pchan; pchan = pchan->next) {
			feed(pchan->chan_mat);
			feed(pchan->pose_mat);
		}
	}

	return changed;
}

bool BL_SkinDeformer::UpdateInternal(bool shape_applied, bool recalcNormal)
{
	/* See if the armature has been updated for this frame */
	if (PoseUpdated()) {
		/* -1 means ForceUpdate() or first update: skin unconditionally. */
		const bool forced = (m_lastArmaUpdate == -1.0);

		m_armobj->ApplyPose();

		/* CV4: an action holding a key (or an idle armature whose time still advances) bumps the
		 * armature frame every tick. Skip the reskin + VBO upload when the pose matrices did not
		 * change and the input vertices were not rewritten by a shape key. */
		if (!PoseContentChanged() && !forced && !shape_applied) {
			m_lastArmaUpdate = m_armobj->GetLastFrame();
			return false;
		}

		if (!shape_applied) {
			/* store verts locally */
			VerifyStorage();
		}

		bool gpuSkinned = false;

		switch (m_armobj->GetVertDeformType()) {
			case ARM_VDEF_BLENDER: {
				BlenderDeformVerts(recalcNormal);
				break;
			}
			case ARM_VDEF_BGE_CPU: {
				BGEDeformVerts(recalcNormal, false);
				break;
			}
			case ARM_VDEF_BGE_NORMALS_CPU: {
				BGEDeformVerts(recalcNormal, true);
				break;
			}
			case ARM_VDEF_BGE_GPU: {
				if (UseGPUSkinning()) {
					UpdateBoneMatrixPalette();
					gpuSkinned = true;
				}
				else {
					BGEDeformVerts(recalcNormal, false);
				}
				break;
			}
		}

		/* Update the current frame */
		m_lastArmaUpdate = m_armobj->GetLastFrame();

		if (gpuSkinned) {
			/* Vertex positions in the VBO stay in rest pose; only the bone-matrix uniform changes per
			 * frame. Shape keys still change that rest pose: upload it, the shader skins it. */
			m_bDynamic = shape_applied;
			if (shape_applied) {
				UpdateTransverts();
			}

			if (m_gameobj->GetAutoUpdateBounds()) {
				if (shape_applied || m_groupAabbMin.size() != m_dfnrToPC.size()) {
					UpdateGroupAabbs();
				}
				UpdateGPUSkinBounds();
			}
		}
		else {
			/* dynamic vertex, cannot use display list */
			m_bDynamic = true;

			UpdateTransverts();
		}

		/* indicate that the m_transverts and normals are up to date */
		return true;
	}

	return false;
}

bool BL_SkinDeformer::Update(void)
{
	return UpdateInternal(false, true);
}
