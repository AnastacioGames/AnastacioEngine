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
 * Contributor(s): Tristan Porteries.
 *
 * ***** END GPL LICENSE BLOCK *****
 */

/** \file RAS_DisplayArray.cpp
 *  \ingroup bgerast
 */

#include "RAS_DisplayArray.h"
#include "RAS_DisplayArrayStorage.h"
#include "RAS_Mesh.h"

#include "GPU_glew.h"

#include "BLI_math_geom.h"

#include <algorithm>
#include <array>
#include <map>

struct PolygonSort {
	/// Distance from polygon center to camera near plane.
	float m_z;
	/// Index of the first vertex in the polygon.
	unsigned int m_first;

	PolygonSort() = default;

	void Init(unsigned int first, const mt::vec3& center, const mt::vec3& pnorm)
	{
		m_first = first;
		m_z = mt::dot(pnorm, center);
	}

	struct BackToFront {
		bool operator()(const PolygonSort &a, const PolygonSort &b) const
		{
			return a.m_z < b.m_z;
		}
	};
};

RAS_DisplayArray::RAS_DisplayArray(PrimitiveType type, const RAS_DisplayArray::Format& format)
	:m_type(type),
	m_format(format),
	m_maxOrigIndex(0)
{
}

RAS_DisplayArray::RAS_DisplayArray(const RAS_DisplayArray& other)
	:m_type(other.m_type),
	m_format(other.m_format),
	m_vertexData(other.m_vertexData),
	m_vertexInfos(other.m_vertexInfos),
	m_primitiveIndices(other.m_primitiveIndices),
	m_triangleIndices(other.m_triangleIndices),
	m_maxOrigIndex(other.m_maxOrigIndex),
	m_polygonCenters(other.m_polygonCenters),
	m_tessDirsDirty(other.m_tessDirsDirty)
{
}

RAS_DisplayArray::~RAS_DisplayArray()
{
}

unsigned int RAS_DisplayArray::AddVertex(const mt::vec3_packed& pos, const mt::vec3_packed& nor, const mt::vec4_packed& tan,
			mt::vec2_packed uvs[RAS_Texture::MaxUnits], unsigned int colors[RAS_Texture::MaxUnits], unsigned int origIndex, uint8_t flag,
			const mt::vec4_packed& boneIndices, const mt::vec4_packed& boneWeights)
{
	m_vertexData.positions.push_back(pos);
	m_vertexData.normals.push_back(nor);
	m_vertexData.tangents.push_back(tan);

	for (unsigned short i = 0; i < m_format.uvSize; ++i) {
		m_vertexData.uvs[i].push_back(uvs[i]);
	}

	for (unsigned short i = 0; i < m_format.colorSize; ++i) {
		m_vertexData.colors[i].push_back({colors[i]});
	}

	if (m_format.hasBoneData) {
		m_vertexData.boneIndices.push_back(boneIndices);
		m_vertexData.boneWeights.push_back(boneWeights);
	}

	if (m_format.hasTessData) {
		m_vertexData.tessDirs.push_back(mt::vec3_packed(mt::zero3));
	}

	m_maxOrigIndex = std::max(m_maxOrigIndex, origIndex);
	m_vertexInfos.emplace_back(origIndex, flag);

	return m_vertexInfos.size() - 1;
}

RAS_DisplayArray::VertexSpan RAS_DisplayArray::AppendVertices(unsigned int count)
{
	const size_t first = m_vertexData.positions.size();
	VertexSpan span;
	m_vertexData.positions.resize(first + count);
	m_vertexData.normals.resize(first + count);
	m_vertexData.tangents.resize(first + count);
	span.positions = m_vertexData.positions.data() + first;
	span.normals = m_vertexData.normals.data() + first;
	span.tangents = m_vertexData.tangents.data() + first;
	for (unsigned short i = 0; i < RAS_Texture::MaxUnits; ++i) {
		span.uvs[i] = nullptr;
		span.colors[i] = nullptr;
	}
	for (unsigned short i = 0; i < m_format.uvSize; ++i) {
		m_vertexData.uvs[i].resize(first + count);
		span.uvs[i] = m_vertexData.uvs[i].data() + first;
	}
	for (unsigned short i = 0; i < m_format.colorSize; ++i) {
		m_vertexData.colors[i].resize(first + count);
		span.colors[i] = &m_vertexData.colors[i][first].m_flat;
	}
	if (m_format.hasBoneData) {
		m_vertexData.boneIndices.resize(first + count, mt::vec4_packed(mt::zero4));
		m_vertexData.boneWeights.resize(first + count, mt::vec4_packed(mt::zero4));
	}
	if (m_format.hasTessData) {
		m_vertexData.tessDirs.resize(first + count, mt::vec3_packed(mt::zero3));
	}
	return span;
}

void RAS_DisplayArray::Reserve(unsigned int vertices, unsigned int primitiveIndices, unsigned int triangleIndices)
{
	vertices += m_vertexInfos.size();
	m_vertexData.positions.reserve(vertices);
	m_vertexData.normals.reserve(vertices);
	m_vertexData.tangents.reserve(vertices);
	for (unsigned short i = 0; i < m_format.uvSize; ++i) {
		m_vertexData.uvs[i].reserve(vertices);
	}
	for (unsigned short i = 0; i < m_format.colorSize; ++i) {
		m_vertexData.colors[i].reserve(vertices);
	}
	if (m_format.hasBoneData) {
		m_vertexData.boneIndices.reserve(vertices);
		m_vertexData.boneWeights.reserve(vertices);
	}
	if (m_format.hasTessData) {
		m_vertexData.tessDirs.reserve(vertices);
	}
	m_vertexInfos.reserve(vertices);
	m_primitiveIndices.reserve(m_primitiveIndices.size() + primitiveIndices);
	m_triangleIndices.reserve(m_triangleIndices.size() + triangleIndices);
}

template <class List>
void removeRange(List& list, unsigned int start, unsigned int end)
{
	if (end == -1) {
		list.erase(list.begin() + start);
	}
	else {
		list.erase(list.begin() + start, list.begin() + end);
	}
}

void RAS_DisplayArray::RemoveVertex(unsigned int start, unsigned int end)
{
	InvalidatePolygonCenters();
	removeRange(m_vertexData.positions, start, end);
	removeRange(m_vertexData.normals, start, end);
	removeRange(m_vertexData.tangents, start, end);
	for (unsigned short i = 0; i < m_format.uvSize; ++i) {
		removeRange(m_vertexData.uvs[i], start, end);
	}
	for (unsigned short i = 0; i < m_format.colorSize; ++i) {
		removeRange(m_vertexData.colors[i], start, end);
	}
	if (m_format.hasBoneData) {
		removeRange(m_vertexData.boneIndices, start, end);
		removeRange(m_vertexData.boneWeights, start, end);
	}
	if (m_format.hasTessData) {
		removeRange(m_vertexData.tessDirs, start, end);
	}
	removeRange(m_vertexInfos, start, end);
}
void RAS_DisplayArray::RemovePrimitiveIndex(unsigned int start, unsigned int end)
{
	InvalidatePolygonCenters();
	removeRange(m_primitiveIndices, start, end);
}
void RAS_DisplayArray::RemoveTriangleIndex(unsigned int start, unsigned int end)
{
	removeRange(m_triangleIndices, start, end);
}

void RAS_DisplayArray::Clear()
{
	InvalidatePolygonCenters();
	m_vertexData.positions.clear();
	m_vertexData.normals.clear();
	m_vertexData.tangents.clear();

	for (unsigned short i = 0; i < m_format.uvSize; ++i) {
		m_vertexData.uvs[i].clear();
	}

	for (unsigned short i = 0; i < m_format.colorSize; ++i) {
		m_vertexData.colors[i].clear();
	}

	if (m_format.hasBoneData) {
		m_vertexData.boneIndices.clear();
		m_vertexData.boneWeights.clear();
	}
	m_vertexData.tessDirs.clear();

	m_vertexInfos.clear();
	m_primitiveIndices.clear();
	m_triangleIndices.clear();
	m_maxOrigIndex = 0;
}

void RAS_DisplayArray::SortPolygons(const mt::mat3x4& transform, unsigned int *indexmap)
{
	const unsigned int totpoly = GetPrimitiveIndexCount() / 3;

	if (!indexmap || totpoly <= 1 || m_type == LINES || m_type == POINTS) {
		return;
	}

	// Extract camera Z plane.
	const mt::vec3 pnorm(transform[2], transform[5], transform[8]);

	if (m_polygonCenters.size() != totpoly) {
		m_polygonCenters.resize(totpoly, mt::zero3);
		for (unsigned int i = 0; i < totpoly; ++i) {
			// Compute polygon center.
			mt::vec3& center = m_polygonCenters[i];
			for (unsigned short j = 0; j < 3; ++j) {
				/* Note that we don't divide by 3 as it is not needed
				 * to compare polygons. */
				center += mt::vec3(m_vertexData.positions[m_primitiveIndices[i * 3 + j]]);
			}
		}
	}

	std::vector<PolygonSort> sortedPoly(totpoly);
	// Get indices and polygon distance into temporary array.
	for (unsigned int i = 0; i < totpoly; ++i) {
		sortedPoly[i].Init(i * 3, pnorm, m_polygonCenters[i]);
	}

	std::sort(sortedPoly.begin(), sortedPoly.end(), PolygonSort::BackToFront());

	// Get indices from temporary array.
	for (unsigned int i = 0; i < totpoly; ++i) {
		const unsigned int first = sortedPoly[i].m_first;
		for (unsigned short j = 0; j < 3; ++j) {
			indexmap[i * 3 + j] = m_primitiveIndices[first + j];
		}
	}
}

void RAS_DisplayArray::InvalidatePolygonCenters()
{
	m_polygonCenters.clear();
	m_storage.InvalidatePolygonOrder();
}

RAS_DisplayArray::PrimitiveType RAS_DisplayArray::GetPrimitiveType() const
{
	return m_type;
}

int RAS_DisplayArray::GetOpenGLPrimitiveType() const
{
	switch (m_type) {
		case LINES:
		{
			return GL_LINES;
		}
		case POINTS:
		{
			return GL_POINTS;
		}
		case TRIANGLES:
		{
			return GL_TRIANGLES;
		}
	}
	return 0;
}

/* Built and edited meshes have no original vertex normals, so group by position. */
void RAS_DisplayArray::ComputeTessDirs(const std::vector<RAS_DisplayArray *>& arrays)
{
	std::map<std::array<float, 3>, std::array<float, 3> > dirs;
	const auto key = [](const mt::vec3_packed& co) {
		return std::array<float, 3>{{co.data[0], co.data[1], co.data[2]}};
	};

	for (RAS_DisplayArray *array : arrays) {
		if (array->GetType() != RAS_DisplayArray::NORMAL) {
			continue;
		}
		for (unsigned int i = 0, size = array->GetPrimitiveIndexCount(); i + 2 < size; i += 3) {
			mt::vec3_packed co[3];
			float *dir[3];
			for (unsigned short j = 0; j < 3; ++j) {
				co[j] = array->GetPosition(array->GetPrimitiveIndex(i + j));
				dir[j] = dirs.emplace(key(co[j]), std::array<float, 3>{{0.0f, 0.0f, 0.0f}}).first->second.data();
			}

			float fno[3];
			normal_tri_v3(fno, co[0].data, co[1].data, co[2].data);
			accumulate_vertex_normals_tri_v3(dir[0], dir[1], dir[2], fno, co[0].data, co[1].data, co[2].data);
		}
	}

	for (RAS_DisplayArray *array : arrays) {
		array->m_tessDirsDirty = false;
		for (unsigned int i = 0, size = array->GetVertexCount(); i < size; ++i) {
			const auto it = dirs.find(key(array->GetPosition(i)));
			if (it != dirs.end()) {
				mt::vec3_packed dir(mt::vec3(it->second[0], it->second[1], it->second[2]));
				normalize_v3(dir.data);
				array->SetTessDir(i, dir);
			}
		}
	}
}

void RAS_DisplayArray::UpdateFrom(RAS_DisplayArray *other, int flag)
{
	BLI_assert(m_format == other->GetFormat());

	if (flag & POSITION_MODIFIED) {
		m_vertexData.positions = other->m_vertexData.positions;
	}
	if (flag & NORMAL_MODIFIED) {
		m_vertexData.normals = other->m_vertexData.normals;
	}
	if (flag & TANGENT_MODIFIED) {
		m_vertexData.tangents = other->m_vertexData.tangents;
	}
	if (flag & UVS_MODIFIED) {
		for (unsigned short i = 0; i < m_format.uvSize; ++i) {
			m_vertexData.uvs[i] = other->m_vertexData.uvs[i];
		}
	}
	if (flag & COLORS_MODIFIED) {
		for (unsigned short i = 0; i < m_format.colorSize; ++i) {
			m_vertexData.colors[i] = other->m_vertexData.colors[i];
		}
	}
	if ((flag & BONE_MODIFIED) && m_format.hasBoneData) {
		m_vertexData.boneIndices = other->m_vertexData.boneIndices;
		m_vertexData.boneWeights = other->m_vertexData.boneWeights;
	}
	if ((flag & POSITION_MODIFIED) && m_format.hasTessData && other->m_format.hasTessData) {
		other->UpdateTessDirs();
		m_vertexData.tessDirs = other->m_vertexData.tessDirs;
	}

	NotifyUpdate(flag);
}

const RAS_DisplayArray::Format& RAS_DisplayArray::GetFormat() const
{
	return m_format;
}

RAS_DisplayArrayLayout RAS_DisplayArray::GetLayout() const
{
	RAS_DisplayArrayLayout layout;
	intptr_t offset = 0;

	const unsigned int size = GetVertexCount();

	layout.position = offset;
	offset += sizeof(mt::vec3_packed) * size;

	layout.normal = offset;
	offset += sizeof(mt::vec3_packed) * size;
	
	layout.tangent = offset;
	offset += sizeof(mt::vec4_packed) * size;

	for (unsigned short i = 0; i < m_format.uvSize; ++i) {
		layout.uvs[i] = offset;
		offset += sizeof(mt::vec2_packed) * size;
	}

	for (unsigned short i = 0; i < m_format.colorSize; ++i) {
		layout.colors[i] = offset;
		offset += sizeof(unsigned int) * size;
	}

	layout.boneIndices = layout.boneWeights = -1;
	if (m_format.hasBoneData) {
		layout.boneIndices = offset;
		offset += sizeof(mt::vec4_packed) * size;

		layout.boneWeights = offset;
		offset += sizeof(mt::vec4_packed) * size;
	}

	layout.tessDirs = -1;
	if (m_format.hasTessData) {
		layout.tessDirs = offset;
		offset += sizeof(mt::vec3_packed) * size;
	}

	layout.size = offset;

	return layout;
}

RAS_DisplayArray::Type RAS_DisplayArray::GetType() const
{
	return NORMAL;
}

RAS_DisplayArrayStorage& RAS_DisplayArray::GetStorage()
{
	return m_storage;
}

void RAS_DisplayArray::ConstructStorage()
{
	m_storage.Construct(this);
	m_storage.UpdateSize();
}
