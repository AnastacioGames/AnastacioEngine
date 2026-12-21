# SPDX-License-Identifier: GPL-2.0-or-later
"""Add > Water: a grid with a ready water material (docs/plano-agua-realista.md)."""
import bpy
from bpy.props import FloatProperty, IntProperty


class OBJECT_OT_water_add(bpy.types.Operator):
    bl_idname = "object.water_add"
    bl_label = "Water"
    bl_description = "Add an animated water surface at the 3D cursor"
    bl_options = {'REGISTER', 'UNDO'}

    size = FloatProperty(name="Width", default=16.0, min=0.01, subtype='DISTANCE')
    segments = IntProperty(name="Segments", default=64, min=1, max=250,
                           description="Waves move the vertices: large surfaces need more segments")

    @classmethod
    def poll(cls, context):
        return context.mode == 'OBJECT' and context.scene.render.engine == 'BLENDER_GAME'

    def execute(self, context):
        segments = self.segments
        stride = segments + 1
        coords = [(x / segments, y / segments) for y in range(stride) for x in range(stride)]
        vertices = [((u - 0.5) * self.size, (v - 0.5) * self.size, 0) for u, v in coords]
        faces = [(a, a + 1, a + stride + 1, a + stride)
                 for y in range(segments)
                 for a in range(y * stride, y * stride + segments)]
        mesh = bpy.data.meshes.new("Water")
        mesh.from_pydata(vertices, [], faces)
        mesh.update()
        mesh.uv_textures.new()
        uv = mesh.uv_layers.active.data
        for loop in mesh.loops:
            uv[loop.index].uv = coords[loop.vertex_index]

        material = bpy.data.materials.new("Water")
        material.diffuse_color = (0.52, 0.84, 0.80)
        material.game_settings.use_water = True
        material.game_settings.physics = False
        material.use_cast_shadows = False
        mesh.materials.append(material)

        bpy.ops.object.select_all(action='DESELECT')
        obj = bpy.data.objects.new("Water", mesh)
        context.scene.objects.link(obj)
        obj.location = context.scene.cursor_location
        obj.layers = [context.scene.layers[i] for i in range(20)]
        obj.select = True
        context.scene.objects.active = obj
        obj.game.physics_type = 'NO_COLLISION'
        return {'FINISHED'}


classes = (OBJECT_OT_water_add,)
