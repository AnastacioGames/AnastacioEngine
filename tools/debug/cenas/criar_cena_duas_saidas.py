"""Materials holding both outputs (Classic and PBR) in one node tree.
Run: AnastacioEngine -b --factory-startup --python this.py -- <out.range> <classic|pbr> <single|both|both_rev>
Top row: material not marked "ae_pbr". Bottom row: marked. Columns: see FEATURES.
"single" keeps only the side that must be drawn: it is the reference image for "both"/"both_rev".
"""
import bpy
import sys
from mathutils import Vector

output, scene_mode, variant = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.use_shading_nodes = scene_mode == 'pbr'
world = bpy.data.worlds.new("World")
world.horizon_color = (0.05, 0.05, 0.08)
scene.world = world

FEATURES = ("color", "image", "displace", "offset_pbr", "offset_classic", "glass", "nodes_off")

image = bpy.data.images.new("grid", 256, 256)
image.generated_type = 'COLOR_GRID'
texture = bpy.data.textures.new("grid", 'IMAGE')
texture.image = image
base = bpy.data.materials.new("Base")
base.diffuse_color = (0.1, 0.7, 0.15)


def offset(tree, out, value):
    xyz = tree.nodes.new("ShaderNodeCombineXYZ")
    xyz.inputs["Z"].default_value = value
    tree.links.new(xyz.outputs[0], out.inputs["Vertex Offset"])


def classic_side(tree, feature):
    out = tree.nodes.new("ShaderNodeOutput")
    if feature == "image":
        geo = tree.nodes.new("ShaderNodeGeometry")
        node = tree.nodes.new("ShaderNodeTexture")
        node.texture = texture
        tree.links.new(geo.outputs["UV"], node.inputs["Vector"])
    else:
        node = tree.nodes.new("ShaderNodeMaterial")
        node.material = base
    tree.links.new(node.outputs["Color"], out.inputs["Color"])
    if feature == "offset_classic":
        offset(tree, out, 0.6)


def pbr_side(tree, feature):
    out = tree.nodes.new("ShaderNodeOutputMaterial")
    if feature == "glass":
        bsdf = tree.nodes.new("ShaderNodeBsdfGlass")
    else:
        bsdf = tree.nodes.new("ShaderNodeBsdfPrincipled")
        bsdf.inputs["Base Color"].default_value = (0.8, 0.12, 0.08, 1.0)
        bsdf.inputs["Metallic"].default_value = 0.6
        bsdf.inputs["Roughness"].default_value = 0.25
    tree.links.new(bsdf.outputs[0], out.inputs["Surface"])
    if feature == "image":
        node = tree.nodes.new("ShaderNodeTexImage")
        node.image = image
        tree.links.new(node.outputs["Color"], bsdf.inputs["Base Color"])
    if feature == "displace":
        checker = tree.nodes.new("ShaderNodeTexChecker")
        checker.inputs["Scale"].default_value = 3.0
        coord = tree.nodes.new("ShaderNodeTexCoord")
        tree.links.new(coord.outputs["Generated"], checker.inputs["Vector"])
        tree.links.new(checker.outputs["Fac"], out.inputs["Displacement"])
    if feature == "offset_pbr":
        offset(tree, out, 0.6)


for row, marked in enumerate((False, True)):
    use_pbr = marked or scene_mode == 'pbr'
    for col, feature in enumerate(FEATURES):
        mat = bpy.data.materials.new("%s_%d" % (feature, row))
        mat.diffuse_color = (0.2, 0.3, 0.9)
        mat.use_nodes = True
        tree = mat.node_tree
        tree.nodes.clear()
        sides = [pbr_side, classic_side]
        if variant == 'single':
            sides = [pbr_side if use_pbr else classic_side]
        elif variant == 'both_rev':
            sides.reverse()
        for side in sides:
            side(tree, feature)
        if marked:
            mat["ae_pbr"] = 1
        if feature == "nodes_off":
            mat.use_nodes = False
        bpy.ops.mesh.primitive_uv_sphere_add(location=((col - 3) * 2.3, 0, 3.0 - row * 3.0), segments=48,
                                             ring_count=24, calc_uvs=True)
        bpy.ops.object.shade_smooth()
        bpy.context.object.data.materials.append(mat)

bpy.ops.object.lamp_add(type='SUN', location=(4, -6, 8))
bpy.context.object.rotation_euler = (0.7, 0.3, 0.6)
bpy.ops.object.camera_add(location=(0, -20, 1.5))
cam = bpy.context.object
cam.data.lens = 40
cam.rotation_euler = (Vector((0, 0, 1.5)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = cam
bpy.ops.wm.save_as_mainfile(filepath=output)
