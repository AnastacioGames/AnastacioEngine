/*
 * ***** BEGIN GPL LICENSE BLOCK *****
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file KX_DentDeformer.cpp
 *  \ingroup ketsji
 */

#include "KX_DentDeformer.h"

#include "RAS_BoundingBoxManager.h"
#include "RAS_DisplayArray.h"
#include "RAS_Mesh.h"

#include "BLI_math_geom.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <map>

/// Smooth falloff, 1 at the center and 0 at the radius with zero slope on both ends.
static float falloff(float distance, float radius)
{
	if (distance >= radius) {
		return 0.0f;
	}
	const float t = 1.0f - distance / radius;
	return t * t * (3.0f - 2.0f * t);
}

/// Rotates n by the rotation taking the direction from to the direction to.
static mt::vec3 rotate_between(const mt::vec3& n, const mt::vec3& from, const mt::vec3& to)
{
	const float fromLength = from.Length();
	const float toLength = to.Length();
	if (fromLength < FLT_EPSILON || toLength < FLT_EPSILON) {
		return n;
	}
	const mt::vec3 a = from / fromLength;
	const mt::vec3 b = to / toLength;
	const mt::vec3 c = mt::cross(a, b);
	const float s = c.Length();
	if (s < 1e-6f) {
		return n;
	}
	const float d = mt::dot(a, b);
	const mt::vec3 axis = c / s;
	// Rodrigues.
	return n * d + mt::cross(axis, n) * s + axis * (mt::dot(axis, n) * (1.0f - d));
}

/// Area weighted face normals summed on each vertex of a triangle array.
static void face_sums(RAS_DisplayArray *array, std::vector<mt::vec3>& sums)
{
	sums.assign(array->GetVertexCount(), mt::zero3);
	if (array->GetPrimitiveType() != RAS_DisplayArray::TRIANGLES) {
		return;
	}
	for (unsigned int i = 0, size = array->GetPrimitiveIndexCount(); i + 2 < size; i += 3) {
		const unsigned int i0 = array->GetPrimitiveIndex(i);
		const unsigned int i1 = array->GetPrimitiveIndex(i + 1);
		const unsigned int i2 = array->GetPrimitiveIndex(i + 2);
		const mt::vec3 p0(array->GetPosition(i0));
		const mt::vec3 p1(array->GetPosition(i1));
		const mt::vec3 p2(array->GetPosition(i2));
		// Length = twice the area.
		const mt::vec3 normal = mt::cross(p1 - p0, p2 - p0);
		sums[i0] += normal;
		sums[i1] += normal;
		sums[i2] += normal;
	}
}

KX_DentDeformer::KX_DentDeformer(RAS_Mesh *mesh, RAS_BoundingBoxManager *boundingBoxManager)
	:RAS_Deformer(mesh),
	m_bendAngle(0.0f),
	m_hitCount(0),
	m_dented(false)
{
	InitializeDisplayArrays();

	// Like every RAS_Deformer: RAS_Mesh::AddMeshUser needs a bounding box (see KX_ImpostorAtlasDeformer).
	m_boundingBox = boundingBoxManager->CreateBoundingBox();
	m_boundingBox->CopyAabb(m_mesh->GetBoundingBox());

	unsigned int numVertices = 0;
	for (const DisplayArraySlot& slot : m_slots) {
		numVertices = std::max(numVertices, slot.m_displayArray->GetMaxOrigIndex() + 1);
	}
	m_restPositions.assign(numVertices, mt::zero3);
	m_restNormals.assign(numVertices, mt::zero3);
	m_offsets.assign(numVertices, mt::zero3);

	m_slotRestNormals.resize(m_slots.size());
	m_slotRestTangents.resize(m_slots.size());
	m_slotRestFaceSums.resize(m_slots.size());
	for (unsigned int s = 0; s < m_slots.size(); ++s) {
		RAS_DisplayArray *array = m_slots[s].m_displayArray;
		std::vector<mt::vec3>& normals = m_slotRestNormals[s];
		normals.resize(array->GetVertexCount());
		std::vector<mt::vec4>& tangents = m_slotRestTangents[s];
		tangents.resize(array->GetVertexCount());
		for (unsigned int i = 0, size = array->GetVertexCount(); i < size; ++i) {
			const unsigned int orig = array->GetVertexInfo(i).GetOrigIndex();
			normals[i] = mt::vec3(array->GetNormal(i));
			tangents[i] = mt::vec4(array->GetTangent(i));
			if (orig < numVertices) {
				m_restPositions[orig] = mt::vec3(array->GetPosition(i));
				m_restNormals[orig] += normals[i];
			}
		}
		face_sums(array, m_slotRestFaceSums[s]);
	}

	for (mt::vec3& normal : m_restNormals) {
		normal = normal.SafeNormalized(mt::axisZ3);
	}

	bool tess = false;
	for (const DisplayArraySlot& slot : m_slots) {
		tess |= slot.m_displayArray->GetFormat().hasTessData;
	}
	if (!tess) {
		return;
	}

	std::map<std::array<float, 3>, unsigned int> groups;
	m_tessGroups.resize(numVertices);
	for (unsigned int v = 0; v < numVertices; ++v) {
		const mt::vec3& co = m_restPositions[v];
		m_tessGroups[v] = groups.emplace(std::array<float, 3>{{co.x, co.y, co.z}}, groups.size()).first->second;
	}
	TessSums(m_tessRestSums);

	m_slotRestTessDirs.resize(m_slots.size());
	for (unsigned int s = 0; s < m_slots.size(); ++s) {
		RAS_DisplayArray *array = m_slots[s].m_displayArray;
		if (!array->GetFormat().hasTessData) {
			continue;
		}
		for (unsigned int i = 0, size = array->GetVertexCount(); i < size; ++i) {
			m_slotRestTessDirs[s].push_back(mt::vec3(array->GetTessDir(i)));
		}
	}
}

void KX_DentDeformer::TessSums(std::vector<mt::vec3>& sums) const
{
	// There are never more groups than original vertices.
	std::vector<mt::vec3_packed> dirs(m_tessGroups.size(), mt::vec3_packed(mt::zero3));
	for (const DisplayArraySlot& slot : m_slots) {
		RAS_DisplayArray *array = slot.m_displayArray;
		if (array->GetPrimitiveType() != RAS_DisplayArray::TRIANGLES) {
			continue;
		}
		for (unsigned int i = 0, size = array->GetPrimitiveIndexCount(); i + 2 < size; i += 3) {
			mt::vec3_packed co[3];
			float *dir[3];
			for (unsigned short j = 0; j < 3; ++j) {
				const unsigned int index = array->GetPrimitiveIndex(i + j);
				co[j] = array->GetPosition(index);
				dir[j] = dirs[m_tessGroups[array->GetVertexInfo(index).GetOrigIndex()]].data;
			}
			float fno[3];
			normal_tri_v3(fno, co[0].data, co[1].data, co[2].data);
			accumulate_vertex_normals_tri_v3(dir[0], dir[1], dir[2], fno, co[0].data, co[1].data, co[2].data);
		}
	}

	sums.resize(dirs.size());
	for (unsigned int i = 0, size = dirs.size(); i < size; ++i) {
		sums[i] = mt::vec3(dirs[i]);
	}
}

KX_DentDeformer::~KX_DentDeformer()
{
}

void KX_DentDeformer::Apply(RAS_DisplayArray *UNUSED(array))
{
}

bool KX_DentDeformer::Update()
{
	return false;
}

void KX_DentDeformer::UpdateBuckets()
{
}

bool KX_DentDeformer::AddDent(const mt::mat3x4& trans, const mt::vec3& point, const mt::vec3& displacement,
                              float radius, float maxDepth)
{
	if (radius <= 0.0f || maxDepth <= 0.0f || displacement.LengthSquared() < FLT_EPSILON * FLT_EPSILON) {
		return false;
	}

	const mt::mat3x4 invtrans = trans.Inverse();
	const mt::vec3 origin = trans * mt::zero3;
	const mt::vec3 invOrigin = invtrans * mt::zero3;
	// The same world displacement in local space.
	const mt::vec3 localDisplacement = invtrans * displacement - invOrigin;

	bool moved = false;
	for (unsigned int v = 0, size = m_offsets.size(); v < size; ++v) {
		const mt::vec3 world = trans * (m_restPositions[v] + m_offsets[v]);
		const float weight = falloff((world - point).Length(), radius);
		if (weight <= 0.0f) {
			continue;
		}

		mt::vec3& offset = m_offsets[v];
		const mt::vec3 previous = offset;
		offset += localDisplacement * weight;

		const float worldDepth = ((trans * offset) - origin).Length();
		if (worldDepth > maxDepth) {
			offset *= maxDepth / worldDepth;
		}
		// Already at max depth: nothing to upload.
		if ((offset - previous).LengthSquared() > 1e-12f) {
			moved = true;
		}
	}

	if (moved) {
		UpdateArrays();
	}
	return moved;
}

bool KX_DentDeformer::AddBlastDent(const mt::mat3x4& trans, const mt::vec3& center, float radius, float force,
                                   float threshold, float depth, float maxDepth)
{
	if (radius <= 0.0f || maxDepth <= 0.0f || depth <= 0.0f) {
		return false;
	}

	const mt::mat3x4 invtrans = trans.Inverse();
	const mt::vec3 origin = trans * mt::zero3;
	const mt::vec3 invOrigin = invtrans * mt::zero3;

	bool moved = false;
	for (unsigned int v = 0, size = m_offsets.size(); v < size; ++v) {
		const mt::vec3 world = trans * (m_restPositions[v] + m_offsets[v]);
		const mt::vec3 away = world - center;
		const float distance = away.Length();
		if (distance >= radius) {
			continue;
		}

		const float excess = force * (1.0f - distance / radius) - threshold;
		if (excess <= 0.0f) {
			continue;
		}

		// Only the side facing the blast is pushed in.
		const mt::vec3 direction = away.SafeNormalized(mt::axisZ3);
		const mt::vec3 worldNormal = ((trans * m_restNormals[v]) - origin).SafeNormalized(mt::axisZ3);
		const float facing = -mt::dot(worldNormal, direction);
		if (facing <= 0.0f) {
			continue;
		}

		mt::vec3& offset = m_offsets[v];
		const mt::vec3 previous = offset;
		offset += (invtrans * (direction * (excess * depth * facing)) - invOrigin);

		const float worldDepth = ((trans * offset) - origin).Length();
		if (worldDepth > maxDepth) {
			offset *= maxDepth / worldDepth;
		}
		// Already at max depth: nothing to upload.
		if ((offset - previous).LengthSquared() > 1e-12f) {
			moved = true;
		}
	}

	if (moved) {
		UpdateArrays();
	}
	return moved;
}

/// Rodrigues rotation of v around the unit axis k.
static mt::vec3 rotate(const mt::vec3& v, const mt::vec3& k, float angle)
{
	const float c = std::cos(angle);
	const float s = std::sin(angle);
	return v * c + mt::cross(k, v) * s + k * (mt::dot(k, v) * (1.0f - c));
}

bool KX_DentDeformer::AddBend(const mt::mat3x4& trans, const mt::vec3& point, const mt::vec3& direction, int axis,
                              float angle, float maxAngle)
{
	if (m_restPositions.empty() || axis < 0 || axis > 2) {
		return false;
	}
	const float step = std::min(angle, maxAngle - m_bendAngle);
	if (step <= 1e-5f) {
		return false;
	}

	const mt::mat3x4 invtrans = trans.Inverse();
	const mt::vec3 invOrigin = invtrans * mt::zero3;
	mt::vec3 along = mt::zero3;
	along[axis] = 1.0f;

	// Push across the long axis only.
	mt::vec3 push = invtrans * direction - invOrigin;
	push -= along * mt::dot(push, along);
	push = push.SafeNormalized(mt::zero3);
	if (push.LengthSquared() == 0.0f) {
		return false;
	}
	// Turning around along x push tips the long axis towards push.
	const mt::vec3 hinge = mt::cross(along, push).SafeNormalized(mt::zero3);

	const mt::vec3 pivot = invtrans * point;
	const float pivotHeight = pivot[axis];
	float minHeight = FLT_MAX, maxHeight = -FLT_MAX;
	for (const mt::vec3& rest : m_restPositions) {
		minHeight = std::min(minHeight, rest[axis]);
		maxHeight = std::max(maxHeight, rest[axis]);
	}
	// Short smooth zone so the fold does not crease the mesh.
	const float blend = std::max((maxHeight - minHeight) * 0.08f, 1e-4f);

	/* V fold at the hit: both ends stay put and the hit point sinks along push.
	 * Each side turns by the angle that keeps its end in place, the two summing to step. */
	const float upper = std::max(maxHeight - pivotHeight, 0.0f);
	const float lower = std::max(pivotHeight - minHeight, 0.0f);
	float upperAngle, lowerAngle, sink;
	if (lower < blend) {
		// Hit at the bottom end: the rest of the bar tips over.
		upperAngle = step;
		lowerAngle = 0.0f;
		sink = 0.0f;
	}
	else if (upper < blend) {
		upperAngle = 0.0f;
		lowerAngle = -step;
		sink = 0.0f;
	}
	else {
		sink = step / (1.0f / upper + 1.0f / lower);
		upperAngle = -std::atan(sink / upper);
		lowerAngle = std::atan(sink / lower);
	}

	bool moved = false;
	for (unsigned int v = 0, size = m_offsets.size(); v < size; ++v) {
		const float height = m_restPositions[v][axis] - pivotHeight;
		const float t = std::abs(height) / blend;
		const float weight = (t >= 1.0f) ? 1.0f : t * t * (3.0f - 2.0f * t);
		const float turn = ((height > 0.0f) ? upperAngle : lowerAngle) * weight;
		const mt::vec3 current = m_restPositions[v] + m_offsets[v];
		const mt::vec3 turned = pivot + rotate(current - pivot, hinge, turn) + push * sink;
		m_offsets[v] = turned - m_restPositions[v];
		moved = true;
	}

	if (moved) {
		m_bendAngle += step;
		UpdateArrays();
	}
	return moved;
}

void KX_DentDeformer::AddHit(const mt::mat3x4& trans, const mt::vec3& point, float radius, float strength)
{
	if (radius <= 0.0f || strength <= 0.0f) {
		return;
	}
	const mt::mat3x4 invtrans = trans.Inverse();
	const mt::vec3 local = invtrans * point;
	// Radius in local units (scaled objects).
	const float scale = (invtrans * (point + mt::axisX3) - local).Length();
	const float localRadius = radius * scale;
	strength = std::min(strength, 1.0f);

	for (int i = 0; i < m_hitCount; ++i) {
		float *hit = m_hits[i];
		const float distance = (mt::vec3(hit[0], hit[1], hit[2]) - local).Length();
		if (distance < std::max(hit[3], localRadius) * 0.5f) {
			hit[3] = std::max(hit[3], localRadius);
			m_hitStrengths[i] = 1.0f - (1.0f - m_hitStrengths[i]) * (1.0f - strength);
			return;
		}
	}

	int slot = m_hitCount;
	if (slot == MAX_HITS) {
		slot = 0;
		for (int i = 1; i < MAX_HITS; ++i) {
			if (m_hitStrengths[i] < m_hitStrengths[slot]) {
				slot = i;
			}
		}
	}
	else {
		++m_hitCount;
	}
	m_hits[slot][0] = local.x;
	m_hits[slot][1] = local.y;
	m_hits[slot][2] = local.z;
	m_hits[slot][3] = localRadius;
	m_hitStrengths[slot] = strength;
}

const float (*KX_DentDeformer::GetHits() const)[4]
{
	return m_hits;
}

const float *KX_DentDeformer::GetHitStrengths() const
{
	return m_hitStrengths;
}

int KX_DentDeformer::GetHitCount() const
{
	return m_hitCount;
}

void KX_DentDeformer::GetTriangles(std::vector<mt::vec3>& positions)
{
	for (const DisplayArraySlot& slot : m_slots) {
		RAS_DisplayArray *array = slot.m_displayArray;
		if (array->GetPrimitiveType() != RAS_DisplayArray::TRIANGLES) {
			continue;
		}
		for (unsigned int i = 0, size = array->GetPrimitiveIndexCount(); i + 2 < size; i += 3) {
			for (unsigned int j = 0; j < 3; ++j) {
				positions.push_back(mt::vec3(array->GetPosition(array->GetPrimitiveIndex(i + j))));
			}
		}
	}
}

void KX_DentDeformer::Reset()
{
	if (!m_dented) {
		return;
	}
	std::fill(m_offsets.begin(), m_offsets.end(), mt::zero3);
	m_bendAngle = 0.0f;
	m_hitCount = 0;
	UpdateArrays();
	m_dented = false;
}

bool KX_DentDeformer::IsDented() const
{
	return m_dented;
}

void KX_DentDeformer::UpdateArrays()
{
	m_dented = true;

	mt::vec3 aabbMin(FLT_MAX);
	mt::vec3 aabbMax(-FLT_MAX);

	std::vector<mt::vec3> faceSums;
	for (unsigned int s = 0; s < m_slots.size(); ++s) {
		RAS_DisplayArray *array = m_slots[s].m_displayArray;
		const unsigned int vertexCount = array->GetVertexCount();

		for (unsigned int i = 0; i < vertexCount; ++i) {
			const unsigned int orig = array->GetVertexInfo(i).GetOrigIndex();
			if (orig >= m_offsets.size()) {
				continue;
			}
			const mt::vec3 position = m_restPositions[orig] + m_offsets[orig];
			array->SetPosition(i, position);
			aabbMin = mt::vec3::Min(aabbMin, position);
			aabbMax = mt::vec3::Max(aabbMax, position);
		}

		face_sums(array, faceSums);
		const std::vector<mt::vec3>& restNormals = m_slotRestNormals[s];
		const std::vector<mt::vec4>& restTangents = m_slotRestTangents[s];
		const std::vector<mt::vec3>& restFaceSums = m_slotRestFaceSums[s];
		for (unsigned int i = 0; i < vertexCount; ++i) {
			array->SetNormal(i, rotate_between(restNormals[i], restFaceSums[i], faceSums[i]));
			const mt::vec4& tangent = restTangents[i];
			const mt::vec3 rotated = rotate_between(tangent.xyz(), restFaceSums[i], faceSums[i]);
			array->SetTangent(i, mt::vec4(rotated, tangent.w));
		}

		array->NotifyUpdate(RAS_DisplayArray::POSITION_MODIFIED | RAS_DisplayArray::NORMAL_MODIFIED |
		                    RAS_DisplayArray::TANGENT_MODIFIED);
	}

	// After every array has its positions: faces of all materials count.
	if (!m_tessGroups.empty()) {
		std::vector<mt::vec3> sums;
		TessSums(sums);
		for (unsigned int s = 0; s < m_slots.size(); ++s) {
			RAS_DisplayArray *array = m_slots[s].m_displayArray;
			const std::vector<mt::vec3>& restDirs = m_slotRestTessDirs[s];
			for (unsigned int i = 0, size = restDirs.size(); i < size; ++i) {
				const unsigned int group = m_tessGroups[array->GetVertexInfo(i).GetOrigIndex()];
				// Uploaded with the positions (POSITION_MODIFIED above).
				array->SetTessDir(i, mt::vec3_packed(rotate_between(restDirs[i], m_tessRestSums[group], sums[group])));
			}
		}
	}

	if (aabbMin.x <= aabbMax.x) {
		m_boundingBox->ExtendAabb(aabbMin, aabbMax);
	}
}
