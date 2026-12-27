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

#include "GPU_shader.h"
#include "RAS_StorageVbo.h"
#include "RAS_DisplayArray.h"

#ifdef __EMSCRIPTEN__
/* The GLEW ARB pointer is null on the Web. */
extern "C" void emscripten_glDrawElementsInstanced(GLenum mode, GLsizei count, GLenum type, const void *indices, GLsizei instancecount);
#  undef glDrawElementsInstancedARB
#  define glDrawElementsInstancedARB emscripten_glDrawElementsInstanced

/* WebGL2 has no buffer mapping (the GLEW pointer is null): the sorted indices are written here and sent in
 * FlushIndexMap(). One for all the meshes: each one is mapped and flushed in the same call. */
static std::vector<unsigned int> web_index_map;
#endif

RAS_StorageVbo::RAS_StorageVbo(RAS_DisplayArray *array)
	:m_array(array),
	m_indices(0),
	m_mode(m_array->GetOpenGLPrimitiveType())
{
	glGenBuffers(1, &m_ibo);
	glGenBuffers(1, &m_vbo);
}

RAS_StorageVbo::~RAS_StorageVbo()
{
	glDeleteBuffers(1, &m_ibo);
	glDeleteBuffers(1, &m_vbo);
}

void RAS_StorageVbo::BindVertexBuffer()
{
	glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
}

void RAS_StorageVbo::UnbindVertexBuffer()
{
	glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void RAS_StorageVbo::BindIndexBuffer()
{
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
}

void RAS_StorageVbo::UnbindIndexBuffer()
{
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

template <class Item>
static void copySubData(intptr_t offset, const std::vector<Item>& data)
{
	const unsigned int size = sizeof(Item) * data.size();
	glBufferSubData(GL_ARRAY_BUFFER, offset, size, data.data());
}

void RAS_StorageVbo::CopyVertexData(const RAS_DisplayArrayLayout& layout, unsigned int modifiedFlag)
{
	const RAS_DisplayArray::Format& format = m_array->GetFormat();
	const RAS_DisplayArray::VertexData& data = m_array->m_vertexData;

	if (modifiedFlag & RAS_DisplayArray::POSITION_MODIFIED) {
		copySubData(layout.position, data.positions);
	}
	if (modifiedFlag & RAS_DisplayArray::NORMAL_MODIFIED) {
		copySubData(layout.normal, data.normals);
	}
	if (modifiedFlag & RAS_DisplayArray::TANGENT_MODIFIED) {
		copySubData(layout.tangent, data.tangents);
	}

	if (modifiedFlag & RAS_DisplayArray::UVS_MODIFIED) {
		for (unsigned short i = 0; i < format.uvSize; ++i) {
			copySubData(layout.uvs[i], data.uvs[i]);
		}
	}

	if (modifiedFlag & RAS_DisplayArray::COLORS_MODIFIED) {
		for (unsigned short i = 0; i < format.colorSize; ++i) {
			copySubData(layout.colors[i], data.colors[i]);
		}
	}

	if ((modifiedFlag & RAS_DisplayArray::BONE_MODIFIED) && format.hasBoneData) {
		copySubData(layout.boneIndices, data.boneIndices);
		copySubData(layout.boneWeights, data.boneWeights);
	}

	if ((modifiedFlag & RAS_DisplayArray::POSITION_MODIFIED) && format.hasTessData) {
		copySubData(layout.tessDirs, data.tessDirs);
	}
}

void RAS_StorageVbo::UpdateVertexData(unsigned int modifiedFlag)
{
	glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
	CopyVertexData(m_array->GetLayout(), modifiedFlag);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void RAS_StorageVbo::UpdateSize()
{
	// Indices can change without changing their count (e.g. batch edits).
	m_array->InvalidatePolygonCenters();
	m_indices = m_array->GetPrimitiveIndexCount();

	const RAS_DisplayArrayLayout layout = m_array->GetLayout();
	glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
	glBufferData(GL_ARRAY_BUFFER, layout.size, nullptr, GL_DYNAMIC_DRAW);
	CopyVertexData(layout, RAS_DisplayArray::MESH_MODIFIED);
	glBindBuffer(GL_ARRAY_BUFFER, 0);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, m_indices * sizeof(GLuint), m_array->m_primitiveIndices.data(), GL_DYNAMIC_DRAW);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

unsigned int *RAS_StorageVbo::GetIndexMap()
{
#ifdef __EMSCRIPTEN__
	web_index_map.resize(m_indices);
	return web_index_map.data();
#else
	void *buffer = glMapBufferRange(GL_ELEMENT_ARRAY_BUFFER, 0, m_indices * sizeof(GLuint), GL_MAP_WRITE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT);

	return (unsigned int *)buffer;
#endif
}

bool RAS_StorageVbo::FlushIndexMap()
{
#ifdef __EMSCRIPTEN__
	glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, web_index_map.size() * sizeof(GLuint), web_index_map.data());
	return true;
#else
	return glUnmapBuffer(GL_ELEMENT_ARRAY_BUFFER) == GL_TRUE;
#endif
}

/* A tessellated material only accepts patches. */
static GLenum draw_mode(GLenum mode)
{
#ifndef __EMSCRIPTEN__
	if (mode == GL_TRIANGLES && GPU_tessellation_patches_bound()) {
		return GL_PATCHES;
	}
#endif
	return mode;
}

void RAS_StorageVbo::IndexPrimitives()
{
	glDrawElements(draw_mode(m_mode), m_indices, GL_UNSIGNED_INT, 0);
}

void RAS_StorageVbo::IndexPrimitivesInstancing(unsigned int numinstance)
{
	glDrawElementsInstancedARB(draw_mode(m_mode), m_indices, GL_UNSIGNED_INT, 0, numinstance);
}

void RAS_StorageVbo::IndexPrimitivesBatching(const std::vector<intptr_t>& indices, const std::vector<int>& counts)
{
#ifndef __EMSCRIPTEN__
	if (glMultiDrawElements) {
		glMultiDrawElements(draw_mode(m_mode), counts.data(), GL_UNSIGNED_INT, (const void **)indices.data(), counts.size());
		return;
	}
#endif
	// WebGL / GLES have no glMultiDrawElements: one draw per batch part, same indices.
	for (size_t i = 0; i < counts.size(); ++i) {
		if (counts[i] > 0) {
			glDrawElements(draw_mode(m_mode), counts[i], GL_UNSIGNED_INT, (const void *)indices[i]);
		}
	}
}
