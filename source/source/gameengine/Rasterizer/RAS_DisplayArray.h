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

/** \file RAS_DisplayArray.h
 *  \ingroup bgerast
 */

#ifndef __RAS_IDISPLAY_ARRAY_H__
#define __RAS_IDISPLAY_ARRAY_H__

#include "RAS_DisplayArrayStorage.h"
#include "RAS_DisplayArrayLayout.h"
#include "RAS_VertexInfo.h"

#include "CM_Update.h"

#include "BLI_math_vector.h"

#include "mathfu.h"

#include <vector>
#include <algorithm>
#include <memory>

class RAS_BatchDisplayArray;
class RAS_StorageVbo;

class RAS_DisplayArray : public CM_UpdateServer<RAS_DisplayArray>
{
	friend RAS_BatchDisplayArray;
	friend RAS_StorageVbo;

public:
	enum PrimitiveType {
		TRIANGLES,
		POINTS,
		LINES,
	};

	enum Type {
		NORMAL,
		BATCHING
	};

	/// Modification categories.
	enum {
		NONE_MODIFIED = 0,
		POSITION_MODIFIED = 1 << 0, // Vertex position modified.
		NORMAL_MODIFIED = 1 << 1, // Vertex normal modified.
		UVS_MODIFIED = 1 << 2, // Vertex UVs modified.
		COLORS_MODIFIED = 1 << 3, // Vertex colors modified.
		TANGENT_MODIFIED = 1 << 4, // Vertex tangent modified.
		BONE_MODIFIED = 1 << 5, // Vertex bone indices/weights modified.
		SIZE_MODIFIED = 1 << 6, // Vertex and index array changed of size.
		STORAGE_INVALID = 1 << 7, // Storage not yet created.
		AABB_MODIFIED = POSITION_MODIFIED,
		MESH_MODIFIED = POSITION_MODIFIED | NORMAL_MODIFIED | UVS_MODIFIED |
						COLORS_MODIFIED | TANGENT_MODIFIED | BONE_MODIFIED,
		ANY_MODIFIED = MESH_MODIFIED | SIZE_MODIFIED | STORAGE_INVALID
	};

	/// Struct used to pass the vertex format to functions.
	struct Format
	{
		uint8_t uvSize;
		uint8_t colorSize;
		bool hasBoneData;
		/// Smooth normal used by tessellated materials.
		bool hasTessData;

		Format() = default;

		/// Operators used to compare the contents (uv size, color size, ...) of two vertex formats.
		inline bool operator== (const Format& other) const
		{
			return (uvSize == other.uvSize && colorSize == other.colorSize && hasBoneData == other.hasBoneData &&
			        hasTessData == other.hasTessData);
		}

		inline bool operator!= (const Format& other) const
		{
			return !(*this == other);
		}
	};

protected:
	/// The display array primitive type.
	PrimitiveType m_type;
	/// The vertex format used.
	Format m_format;

	struct VertexData
	{
		std::vector<mt::vec3_packed> positions;
		std::vector<mt::vec3_packed> normals;
		std::vector<mt::vec4_packed> tangents;
		std::vector<mt::vec2_packed> uvs[RAS_Texture::MaxUnits];
		/// Per-vertex bone deform-group indices (up to 4 influences), used for GPU skinning.
		std::vector<mt::vec4_packed> boneIndices;
		/// Per-vertex bone weights matching boneIndices, renormalized to sum to 1.
		std::vector<mt::vec4_packed> boneWeights;
		std::vector<mt::vec3_packed> tessDirs;

		union Color
		{
			unsigned int m_flat;
			unsigned char m_array[4];
		};

		std::vector<Color> colors[RAS_Texture::MaxUnits];
	} m_vertexData;

	/// The vertex infos unused for rendering, e.g original or soft body index, flag.
	std::vector<RAS_VertexInfo> m_vertexInfos;
	/// The indices used for rendering.
	std::vector<unsigned int> m_primitiveIndices;
	/// The indices of the original triangle independently of the primitive type.
	std::vector<unsigned int> m_triangleIndices;

	/// Maximum original vertex index.
	unsigned int m_maxOrigIndex;

	/** Polygon centers cache used to sort polygons depending on depth.
	 * This list is stored here because we sort per array not per entire mesh.
	 */
	std::vector<mt::vec3, mt::simd_allocator<mt::vec3> > m_polygonCenters;

	/// Positions were edited and tessDirs not yet recomputed.
	bool m_tessDirsDirty = false;

	/// The OpenGL data storage used for rendering.
	RAS_DisplayArrayStorage m_storage;

public:
	RAS_DisplayArray(PrimitiveType type, const Format& format);
	RAS_DisplayArray(const RAS_DisplayArray& other);
	~RAS_DisplayArray();

	inline mt::vec3_packed& GetPosition(const unsigned int index)
	{
		return m_vertexData.positions[index];
	}

	inline mt::vec3_packed& GetNormal(const unsigned int index)
	{
		return m_vertexData.normals[index];
	}

	inline mt::vec4_packed& GetTangent(const unsigned int index)
	{
		return m_vertexData.tangents[index];
	}

	inline mt::vec4_packed& GetBoneIndices(const unsigned int index)
	{
		return m_vertexData.boneIndices[index];
	}

	inline mt::vec4_packed& GetBoneWeights(const unsigned int index)
	{
		return m_vertexData.boneWeights[index];
	}

	/// Only for formats with hasTessData.
	inline const mt::vec3_packed& GetTessDir(const unsigned int index) const
	{
		return m_vertexData.tessDirs[index];
	}

	/// Only for formats with hasTessData.
	inline void SetTessDir(const unsigned int index, const mt::vec3_packed& value)
	{
		m_vertexData.tessDirs[index] = value;
	}

	/// Positions edited one by one: the directions are recomputed once, before they are next used.
	inline void InvalidateTessDirs()
	{
		m_tessDirsDirty = m_format.hasTessData;
	}

	inline void UpdateTessDirs()
	{
		if (m_tessDirsDirty) {
			ComputeTessDirs({this});
		}
	}

	/** Smooth normals from the positions, shared by every vertex at the same place (hard edges and the
	 * borders between the given arrays stay closed). All arrays must have hasTessData. */
	static void ComputeTessDirs(const std::vector<RAS_DisplayArray *>& arrays);

	inline mt::vec2_packed& GetUv(const unsigned int index, const unsigned short layer)
	{
		return m_vertexData.uvs[layer][index];
	}

	inline unsigned char(&GetColor(const unsigned int index, const unsigned short layer))[4]
	{
		return m_vertexData.colors[layer][index].m_array;
	}

	inline unsigned int& GetRawColor(const unsigned int index, const unsigned short layer)
	{
		return m_vertexData.colors[layer][index].m_flat;
	}

	inline void SetPosition(const unsigned int index, const mt::vec3_packed& value)
	{
		m_vertexData.positions[index] = value;
	}

	inline void SetPosition(const unsigned int index, const mt::vec3& value)
	{
		m_vertexData.positions[index] = value;
	}

	inline void SetNormal(const unsigned int index, const mt::vec3_packed& value)
	{
		m_vertexData.normals[index] = value;
	}

	inline void SetNormal(const unsigned int index, const mt::vec3& value)
	{
		m_vertexData.normals[index] = value;
	}
	
	inline void SetTangent(const unsigned int index, const mt::vec4_packed& value)
	{
		m_vertexData.tangents[index] = value;
	}

	inline void SetTangent(const unsigned int index, const mt::vec4& value)
	{
		m_vertexData.tangents[index] = value;
	}

	inline void SetBoneIndices(const unsigned int index, const mt::vec4_packed& value)
	{
		m_vertexData.boneIndices[index] = value;
	}

	inline void SetBoneWeights(const unsigned int index, const mt::vec4_packed& value)
	{
		m_vertexData.boneWeights[index] = value;
	}

	inline void SetUv(const unsigned int index, const unsigned short layer, const mt::vec2_packed& value)
	{
		m_vertexData.uvs[layer][index] = value;
	}

	inline void SetUv(const unsigned int index, const unsigned short layer, const mt::vec2& value)
	{
		m_vertexData.uvs[layer][index] = value;
	}

	inline void SetColor(const unsigned int index, const unsigned short layer, const unsigned char value[4])
	{
		VertexData::Color color;
		copy_v4_v4_uchar(color.m_array, value);
		m_vertexData.colors[layer][index] = color;
	}

	inline void SetColor(const unsigned int index, const unsigned short layer, const unsigned int value)
	{
		m_vertexData.colors[layer][index].m_flat = value;
	}

	inline void SetColor(const unsigned int index, const unsigned short layer, const mt::vec4& col)
	{
		VertexData::Color& color = m_vertexData.colors[layer][index];
		for (unsigned short i = 0; i < 4; ++i) {
			color.m_array[i] = (unsigned char)(col[i] * 255.0f);
		}
	}

	inline unsigned int GetPrimitiveIndex(const unsigned int index) const
	{
		return m_primitiveIndices[index];
	}

	inline unsigned int GetTriangleIndex(const unsigned int index) const
	{
		return m_triangleIndices[index];
	}

	inline const RAS_VertexInfo& GetVertexInfo(const unsigned int index) const
	{
		return m_vertexInfos[index];
	}

	inline RAS_VertexInfo& GetVertexInfo(const unsigned int index)
	{
		return m_vertexInfos[index];
	}

	unsigned int AddVertex(const mt::vec3_packed& pos, const mt::vec3_packed& nor, const mt::vec4_packed& tan,
			mt::vec2_packed uvs[RAS_Texture::MaxUnits], unsigned int colors[RAS_Texture::MaxUnits], unsigned int origIndex, uint8_t flag,
			const mt::vec4_packed& boneIndices, const mt::vec4_packed& boneWeights);
	/// Preallocates storage before a conversion fills the array (avoids repeated reallocations).
	void Reserve(unsigned int vertices, unsigned int primitiveIndices, unsigned int triangleIndices);

	/// Pointers to the vertices appended by AppendVertices(), written in place by the caller.
	struct VertexSpan
	{
		mt::vec3_packed *positions;
		mt::vec3_packed *normals;
		mt::vec4_packed *tangents;
		mt::vec2_packed *uvs[RAS_Texture::MaxUnits];
		unsigned int *colors[RAS_Texture::MaxUnits];
	};
	/** Appends count vertices in bulk (cooked meshes): the caller fills the span and adds each vertex info.
	 * Bone data is zeroed. */
	VertexSpan AppendVertices(unsigned int count);

	inline void AddVertexInfo(unsigned int origIndex, uint8_t flag)
	{
		m_maxOrigIndex = std::max(m_maxOrigIndex, origIndex);
		m_vertexInfos.emplace_back(origIndex, flag);
	}

	inline void AddIndices(const unsigned int *primitives, unsigned int numPrimitives, const unsigned int *triangles,
			unsigned int numTriangles)
	{
		m_primitiveIndices.insert(m_primitiveIndices.end(), primitives, primitives + numPrimitives);
		InvalidatePolygonCenters();
		m_triangleIndices.insert(m_triangleIndices.end(), triangles, triangles + numTriangles);
	}

	/** Draw indices for in-place reordering at conversion (vertex cache order). Only the draw order changes:
	 * the triangle list read by getPolygon() and physics stays as converted. */
	inline unsigned int *GetPrimitiveIndicesForReorder()
	{
		InvalidatePolygonCenters();
		return m_primitiveIndices.data();
	}

	inline void AddPrimitiveIndex(const unsigned int index)
	{
		m_primitiveIndices.push_back(index);
		InvalidatePolygonCenters();
	}

	inline void AddTriangleIndex(const unsigned int origIndex)
	{
		m_triangleIndices.push_back(origIndex);
	}

	void RemoveVertex(unsigned int start, unsigned int end);
	void RemovePrimitiveIndex(unsigned int start, unsigned int end);
	void RemoveTriangleIndex(unsigned int start, unsigned int end);

	void Clear();

	inline unsigned int GetVertexCount() const
	{
		return m_vertexData.positions.size();
	}

	inline unsigned int GetPrimitiveIndexCount() const
	{
		return m_primitiveIndices.size();
	}

	inline unsigned int GetTriangleIndexCount() const
	{
		return m_triangleIndices.size();
	}

	inline unsigned int GetMaxOrigIndex() const
	{
		return m_maxOrigIndex;
	}

	void SortPolygons(const mt::mat3x4& transform, unsigned int *indexmap);
	void InvalidatePolygonCenters();

	/** Copy vertex data from an other display array. Different vertex type is allowed.
	 * \param other The other display array to copy from.
	 * \param flag The flag coresponding to datas to copy.
	 */
	void UpdateFrom(RAS_DisplayArray *other, int flag);

	/// Return the primitive type used for indices.
	PrimitiveType GetPrimitiveType() const;
	/// Return the primitive type used for indices in OpenGL value.
	int GetOpenGLPrimitiveType() const;

	/// Return the vertex format used.
	const Format& GetFormat() const;

	/// Return the vertex memory format used.
	RAS_DisplayArrayLayout GetLayout() const;

	/// Return the type of the display array.
	virtual Type GetType() const;

	RAS_DisplayArrayStorage& GetStorage();
	void ConstructStorage();
};

using RAS_DisplayArrayList = std::vector<RAS_DisplayArray *>;

#endif  // __RAS_IDISPLAY_ARRAY_H__
