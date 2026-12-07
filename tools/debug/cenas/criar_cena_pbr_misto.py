"""Classic scene mixing materials (prototype "ae_pbr").
Run: AnastacioEngine -b --factory-startup --python this.py -- <output.range>
Left: Classic material. Middle: Principled marked "ae_pbr". Right: same Principled, not marked (control).
"""
import bpy
import sys
from mathutils import Vector

output = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.resolution_x = 960
scene.game_settings.resolution_y = 540
scene.game_settings.use_shading_nodes = False
world = bpy.data.worlds.new("World")
world.horizon_color = (0.15, 0.18, 0.25)
scene.world = world


def classic(name, color):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = color
    return mat


def principled(name, marked):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    tree = mat.node_tree
    tree.nodes.clear()
    out = tree.nodes.new("ShaderNodeOutputMaterial")
    node = tree.nodes.new("ShaderNodeBsdfPrincipled")
    node.inputs["Base Color"].default_value = (0.8, 0.12, 0.08, 1.0)
    node.inputs["Metallic"].default_value = 0.6
    node.inputs["Roughness"].default_value = 0.25
    tree.links.new(node.outputs[0], out.inputs["Surface"])
    if marked:
        mat["ae_pbr"] = 1.0  # float, like the Custom Properties panel
    return mat


mats = [classic("ClassicRed", (0.8, 0.12, 0.08)), principled("PbrMarked", True), principled("PbrUnmarked", False)]
for i, mat in enumerate(mats):
    bpy.ops.mesh.primitive_uv_sphere_add(location=((i - 1) * 2.5, 0, 1), segments=48, ring_count=24)
    bpy.ops.object.shade_smooth()
    bpy.context.object.data.materials.append(mat)

bpy.ops.mesh.primitive_plane_add(location=(0, 0, 0))
bpy.context.object.scale = (10, 10, 1)
bpy.context.object.data.materials.append(classic("Ground", (0.35, 0.35, 0.35)))

bpy.ops.object.lamp_add(type='SUN', location=(4, -6, 8))
bpy.context.object.rotation_euler = (0.7, 0.3, 0.6)

bpy.ops.object.camera_add(location=(0, -8, 3.5))
cam = bpy.context.object
cam.rotation_euler = (Vector((0, 0, 1)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = cam
bpy.ops.wm.save_as_mainfile(filepath=output)
