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

/** \file gameengine/Rasterizer/RAS_MeshSlot.cpp
 *  \ingroup bgerast
 */

#include "KX_RenderProfileSample.h"

#include "RAS_MeshSlot.h"
#include "RAS_DrawDebugger.h"
#include "RAS_Deformer.h"
#include "RAS_MeshUser.h"
#include "RAS_IMaterial.h"
#include "RAS_DisplayArray.h"
#include "RAS_DisplayArrayStorage.h"
#include "RAS_Mesh.h"

#include <chrono>

#ifdef _MSC_VER
#  pragma warning (disable:4786)
#endif

#ifdef WIN32
#  include <windows.h>
#endif // WIN32

static RAS_DummyNodeData dummyNodeData;

// mesh slot
RAS_MeshSlot::RAS_MeshSlot(RAS_MeshUser *meshUser, RAS_DisplayArrayBucket *arrayBucket)
	:m_node(this, &dummyNodeData, &RAS_MeshSlot::RunNode, nullptr),
	m_displayArrayBucket(arrayBucket),
	m_meshUser(meshUser),
	m_batchPartIndex(-1)
{
}

RAS_MeshSlot::~RAS_MeshSlot()
{
}

RAS_MeshSlot::RAS_MeshSlot(const RAS_MeshSlot& other)
	:m_node(this, &dummyNodeData, &RAS_MeshSlot::RunNode, nullptr),
	m_displayArrayBucket(other.m_displayArrayBucket),
	m_meshUser(other.m_meshUser),
	m_batchPartIndex(other.m_batchPartIndex)
{
}

void RAS_MeshSlot::SetDisplayArrayBucket(RAS_DisplayArrayBucket *arrayBucket)
{
	m_displayArrayBucket = arrayBucket;
}

void RAS_MeshSlot::GenerateTree(RAS_DisplayArrayUpwardNode& root, RAS_UpwardTreeLeafs& leafs)
{
	m_node.SetParent(&root);
	leafs.push_back(&m_node);
}

void RAS_MeshSlot::RunNode(const RAS_MeshSlotNodeTuple& tuple)
{
	// Profiler on: names a draw slow enough to be a hitch (first use compiled by the driver, upload...).
	struct SlowDrawNote
	{
		const RAS_MeshSlotNodeTuple& tuple;
		const bool on = KX_EngineProfiler::Enabled();
		std::chrono::steady_clock::time_point start;
		SlowDrawNote(const RAS_MeshSlotNodeTuple& t) : tuple(t)
		{
			if (on) {
				start = std::chrono::steady_clock::now();
			}
		}
		~SlowDrawNote()
		{
			if (!on) {
				return;
			}
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
			if (ms >= 3.0) {
				char buf[32];
				snprintf(buf, sizeof(buf), "=%.0fms", ms);
				KX_EngineProfiler::Note("draw:" + tuple.m_materialData->m_material->GetName() +
				                        (tuple.m_managerData->m_shaderOverride ? "(override)" : "") + buf);
			}
		}
	} slowDrawNote(tuple);
	RANGE_RENDER_SAMPLE("draw.mesh_slot");
	{
		// Empty block estimates the timer floor for these very short calls.
		RANGE_RENDER_SAMPLE("draw.timer_floor");
	}
	RAS_ManagerNodeData *managerData = tuple.m_managerData;
	RAS_MaterialNodeData *materialData = tuple.m_materialData;
	RAS_DisplayArrayNodeData *displayArrayData = tuple.m_displayArrayData;
	RAS_Rasterizer *rasty = managerData->m_rasty;
	{
		RANGE_RENDER_SAMPLE("draw.object_state");
		rasty->SetClientObject(m_meshUser->GetClientObject());
		rasty->SetFrontFace(m_meshUser->GetFrontFace());
	}

	RAS_DisplayArrayStorage *storage = displayArrayData->m_arrayStorage;

	/* GPU skinning: the plain shadow shader would draw the rest pose (T-pose shadow). */
	RAS_Rasterizer::OverrideShaderType skinRestore = RAS_Rasterizer::RAS_OVERRIDE_SHADER_NONE;
	if (managerData->m_shaderOverride) {
		RAS_Deformer *deformer = m_meshUser->GetDeformer();
		const float *boneMatrices;
		int boneCount;
		if (deformer && deformer->GetBoneMatrices(&boneMatrices, &boneCount)) {
			skinRestore = rasty->BeginOverrideShaderSkinning(boneMatrices, boneCount);
		}
	}

	if (!managerData->m_shaderOverride) {
		{
			RANGE_RENDER_SAMPLE("draw.material_activate");
			materialData->m_material->ActivateMeshUser(m_meshUser, rasty, managerData->m_trans);
		}

		if (materialData->m_zsort && storage) {
			storage->SortPolygons(displayArrayData->m_array,
					managerData->m_trans * mt::mat4::ToAffineTransform(m_meshUser->GetMatrix()));
		}
	}

	{
		RANGE_RENDER_SAMPLE("draw.matrix_push");
		rasty->PushMatrix();
	}

	if (materialData->m_text) {
		std::string name;
		if (RAS_DrawDebugger::InMainPass()) {
			name = materialData->m_material->GetName();
		}
		RAS_DrawDebugger::Draw debugDraw("text", 1, 0, &name, m_meshUser->GetClientObject());
		if (debugDraw.Visible()) {
			rasty->IndexPrimitivesText(this);
		}
	}
	else {
		if (displayArrayData->m_applyMatrix) {
			RANGE_RENDER_SAMPLE("draw.matrix_apply");
			float mat[16];
			rasty->GetTransform(m_meshUser->GetMatrix(), materialData->m_drawingMode, mat);
			rasty->MultMatrix(mat);
			if (managerData->m_shaderOverride) {
				rasty->UpdateOverrideShaderObjectMatrix(mat);
			}
			else if (materialData->m_drawingMode != RAS_IMaterial::RAS_NORMAL) {
				// RAS_HALO/RAS_BILLBOARD: mat above already carries the camera-facing rotation,
				// but that only reaches the vertex shader through the legacy MultMatrix() stack
				// (a no-op under WITH_GL_PROFILE_CORE). Re-upload it as the real object-matrix
				// uniform too, so it isn't lost under core profile.
				materialData->m_material->UpdateObjectMatrix(m_meshUser, rasty, mat);
			}
		}
		{
			RANGE_RENDER_SAMPLE("draw.submit");
			std::string name;
			int triangles = 0;
			if (RAS_DrawDebugger::InMainPass()) {
				name = materialData->m_material->GetName();
				triangles = m_displayArrayBucket->GetDisplayArray()->GetPrimitiveIndexCount() / 3;
			}
			RAS_DrawDebugger::Draw debugDraw("single", 1, triangles, &name, m_meshUser->GetClientObject());
			if (debugDraw.Visible()) {
				storage->IndexPrimitives();
			}
		}
	}
	{
		RANGE_RENDER_SAMPLE("draw.matrix_pop");
		rasty->PopMatrix();
	}
	if (skinRestore != RAS_Rasterizer::RAS_OVERRIDE_SHADER_NONE) {
		rasty->SetOverrideShader(skinRestore);
	}
}
