KX_MeshBuilder(EXP_PyObjectPlus)
================================

base class --- :class:`EXP_PyObjectPlus`

.. class:: KX_MeshBuilder(EXP_PyObjectPlus)

   Builds a new mesh from Python, vertex by vertex. Create one, add a slot for each material, fill the slots, then call :meth:`finish` to get the :class:`KX_Mesh`.

   .. code-block:: python

      from bge import logic, types
      from mathutils import Vector

      scene = logic.getCurrentScene()
      builder = types.KX_MeshBuilder("triangle", scene)
      slot = builder.addSlot(material)
      for pos in (Vector((0, 0, 0)), Vector((1, 0, 0)), Vector((0, 1, 0))):
          slot.addVertex(pos)
      slot.addIndex([0, 1, 2])
      mesh = builder.finish()

   .. method:: __init__(name, scene, uvs=None, colors=None)

      :arg name: name of the new mesh.
      :type name: string
      :arg scene: scene of the mesh.
      :type scene: :class:`KX_Scene`
      :arg uvs: names of the UV layers (at most the number of texture units). The mesh always has at least one.
      :type uvs: list of string
      :arg colors: names of the color layers. The mesh always has at least one.
      :type colors: list of string

   .. staticmethod:: FromMesh(name, mesh)

      Creates a builder that starts with the slots of an existing mesh.

      :arg name: name of the new mesh.
      :type name: string
      :arg mesh: the mesh to copy.
      :type mesh: :class:`KX_Mesh`
      :rtype: :class:`KX_MeshBuilder`

   .. method:: addSlot(material, primitive=0)

      Adds a slot for a material.

      :arg material: the material of the slot.
      :type material: :class:`KX_BlenderMaterial`
      :arg primitive: 0 - triangles, 1 - points, 2 - lines. Any other value raises ``TypeError``.
      :type primitive: integer
      :rtype: :class:`KX_MeshBuilderSlot`

   .. method:: finish()

      Creates the mesh from the slots. Raises ``TypeError`` when there is no slot or when a slot has an invalid number of indices.

      :rtype: :class:`KX_Mesh`

   .. attribute:: slots

      The slots of the builder (read-only).

      :type: :class:`EXP_ListValue` of :class:`KX_MeshBuilderSlot`

