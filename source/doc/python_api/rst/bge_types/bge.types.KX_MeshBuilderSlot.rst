KX_MeshBuilderSlot(EXP_PyObjectPlus)
====================================

base class --- :class:`EXP_PyObjectPlus`

.. class:: KX_MeshBuilderSlot(EXP_PyObjectPlus)

   One material slot of a :class:`KX_MeshBuilder`: the vertices and indices that use one material. Get it from :meth:`KX_MeshBuilder.addSlot` or :attr:`KX_MeshBuilder.slots`.

   .. method:: addVertex(position, normal=None, tangent=None, uvs=None, colors=None)

      Adds a vertex.

      :arg position: position of the vertex.
      :type position: :class:`mathutils.Vector` (3 values)
      :arg normal: normal of the vertex (default: the Z axis).
      :type normal: :class:`mathutils.Vector` (3 values)
      :arg tangent: tangent of the vertex (default: all ones).
      :type tangent: :class:`mathutils.Vector` (4 values)
      :arg uvs: one UV coordinate per UV layer of the builder.
      :type uvs: list of :class:`mathutils.Vector` (2 values)
      :arg colors: one color per color layer of the builder.
      :type colors: list of :class:`mathutils.Vector` (4 values)
      :return: the index of the new vertex.
      :rtype: integer

   .. method:: addIndex(indices)

      Adds indices to the primitive list. For a triangle slot they are also added to the triangle list.

      :arg indices: vertex indices (positive integers).
      :type indices: list of integer

   .. method:: addPrimitiveIndex(indices)

      Adds indices to the primitive list only.

      :arg indices: vertex indices (positive integers).
      :type indices: list of integer

   .. method:: addTriangleIndex(indices)

      Adds indices to the triangle list only.

      :arg indices: vertex indices (positive integers).
      :type indices: list of integer

   .. method:: removeVertex(start, end=-1)

      Removes the vertices from ``start`` up to (not including) ``end``. With ``end`` -1 only the vertex ``start`` is removed. A range outside the vertex list raises ``TypeError``.

      :type start: integer
      :type end: integer

   .. method:: removePrimitiveIndex(start, end=-1)

      Same as :meth:`removeVertex` for the primitive index list.

      :type start: integer
      :type end: integer

   .. method:: removeTriangleIndex(start, end=-1)

      Same as :meth:`removeVertex` for the triangle index list.

      :type start: integer
      :type end: integer

   .. method:: recalculateNormals()

      Recomputes the normals of all the vertices from the faces (smooth: the normals of the faces that share a vertex are added). Raises ``TypeError`` when the number of indices is not valid (not a multiple of 3 for triangles).

   .. attribute:: vertices

      The vertices of the slot (read-only).

      :type: :class:`EXP_ListWrapper` of :class:`KX_VertexProxy`

   .. attribute:: indices

      The primitive indices of the slot (read-only).

      :type: :class:`EXP_ListWrapper` of integer

   .. attribute:: triangleIndices

      The triangle indices of the slot (read-only).

      :type: :class:`EXP_ListWrapper` of integer

   .. attribute:: material

      The material of the slot.

      :type: :class:`KX_BlenderMaterial`

   .. attribute:: uvCount

      Number of UV layers of each vertex (read-only).

      :type: integer

   .. attribute:: colorCount

      Number of color layers of each vertex (read-only).

      :type: integer

   .. attribute:: primitive

      Primitive type of the slot (read-only). The values given to :meth:`KX_MeshBuilder.addSlot` are 0 (triangles), 1 (points) and 2 (lines). Note: this attribute currently returns a boolean (False for triangles, True for points and lines), not the number.

      :type: boolean

