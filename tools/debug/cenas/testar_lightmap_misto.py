"""Baked Lighting em cena Classic com materiais misturados (PBR da cena desligado).

build/bin/AnastacioEngine.exe -b --factory-startup --python tools/debug/cenas/testar_lightmap_misto.py [-- saida.range]
Imprime a cor do rebote no chao na frente de cada parede e confere que os materiais saem intactos.
Com um caminho depois de "--" salva a cena bakeada (e outra _sem.range com o lightmap desligado).
"""

import sys

import bpy
import numpy as np
from mathutils import Vector

scene = bpy.context.scene
for ob in list(scene.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.use_shading_nodes = False
scene.game_settings.resolution_x, scene.game_settings.resolution_y = 960, 540
world = bpy.data.worlds.new("W")
world.horizon_color = (0.05, 0.05, 0.05)
world.mist_settings.use_mist = False
scene.world = world


def pbr_side(mat, color):
    mat.use_nodes = True
    tree = mat.node_tree
    out = tree.nodes.new("ShaderNodeOutputMaterial")
    bsdf = tree.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = color + (1.0,)
    tree.links.new(bsdf.outputs[0], out.inputs["Surface"])


def classic_side(mat):
    mat.use_nodes = True
    tree = mat.node_tree
    source = tree.nodes.new("ShaderNodeMaterial")
    source.material = bpy.data.materials.new(mat.name + "_base")
    source.material.diffuse_color = mat.diffuse_color
    out = tree.nodes.new("ShaderNodeOutput")
    tree.links.new(source.outputs["Color"], out.inputs["Color"])


def material(name, color):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = color
    mat.use_nodes = True
    mat.node_tree.nodes.clear()
    mat.use_nodes = False
    return mat


floor_mat = material("floor_pbr", (0.18, 0.18, 0.18))
pbr_side(floor_mat, (0.18, 0.18, 0.18))
nodes_mat = material("classic_nos_vermelho", (0.8, 0.03, 0.03))
classic_side(nodes_mat)
plain_mat = material("classic_sem_nos_verde", (0.03, 0.8, 0.03))
both_mat = material("dois_lados_amarelo", (0.8, 0.8, 0.03))
classic_side(both_mat)
pbr_side(both_mat, (0.03, 0.03, 0.8))  # lado PBR azul, mas o Classic esta ativo
both_mat["ae_side_now"] = 'CLASSIC'


def mesh(name, add, location, scale, mat):
    add(location=location)
    ob = bpy.context.object
    ob.name = name
    ob.scale = scale
    ob.game.physics_type = 'STATIC'
    ob.data.materials.append(mat)
    return ob


floor = mesh("Floor", bpy.ops.mesh.primitive_plane_add, (0, 0, 0), (8, 8, 1), floor_mat)
for x, mat in ((-5, nodes_mat), (0, plain_mat), (5, both_mat)):
    mesh("Wall_" + mat.name, bpy.ops.mesh.primitive_cube_add, (x, 1.5, 1.5), (1.6, 0.2, 1.5), mat)

sun = bpy.data.lamps.new("Sun", 'SUN')
sun.energy = 1.0
sun_ob = bpy.data.objects.new("Sun", sun)
sun_ob.rotation_euler = Vector((0.0, 1.0, -0.7)).to_track_quat('-Z', 'Y').to_euler()
scene.objects.link(sun_ob)
cam = bpy.data.cameras.new("Cam")
cam.lens = 26.0
cam_ob = bpy.data.objects.new("Cam", cam)
cam_ob.location = (0, -11, 8)
cam_ob.rotation_euler = (Vector((0, 0.5, 0.5)) - cam_ob.location).to_track_quat('-Z', 'Y').to_euler()
scene.objects.link(cam_ob)
scene.camera = cam_ob


def signature(mat):
    if not mat.node_tree:
        return mat.use_nodes
    tree = mat.node_tree
    return (mat.use_nodes, sorted(n.name for n in tree.nodes),
            sorted((l.from_node.name, l.to_node.name, l.to_socket.identifier) for l in tree.links),
            sorted(n.name for n in tree.nodes if getattr(n, "is_active_output", False)))


mats = (floor_mat, nodes_mat, plain_mat, both_mat)
before = [signature(m) for m in mats]

settings = scene.ae_lightmap_settings
settings.mode = 'INDIRECT'
settings.resolution = '512'
settings.samples = 64
settings.margin = 2
settings.use_gpu = False
settings.use_denoise = False
settings.use_world = False
settings.use_volume = False
scene.objects.active = floor
assert bpy.ops.scene.ae_lightmap_bake() == {'FINISHED'}

after = [signature(m) for m in mats]
print("INTACTOS", before == after)
if before != after:
    for m, a, b in zip(mats, before, after):
        if a != b:
            print("MUDOU", m.name, a, b)

image = bpy.data.images[scene.ae_lightmap]
size = image.size[0]
pixels = np.array(image.pixels[:], dtype=np.float32).reshape(size, size, 4)
uv = floor.data.uv_layers["Lightmap"].data
local = [floor.data.vertices[loop.vertex_index].co for loop in floor.data.loops]
corner = {(round(c.x), round(c.y)): Vector(uv[i].uv) for i, c in enumerate(local)}


def floor_light(x, y):
    u, v = (x / 8 + 1) / 2, (y / 8 + 1) / 2
    p = (corner[(-1, -1)] * ((1 - u) * (1 - v)) + corner[(1, -1)] * (u * (1 - v)) +
         corner[(1, 1)] * (u * v) + corner[(-1, 1)] * ((1 - u) * v))
    px, py = int(p.x * size), int(p.y * size)
    block = pixels[py - 3:py + 4, px - 3:px + 4].reshape(-1, 4)
    return np.square(block[:, :3] * block[:, 3, None] * 8.0).mean(axis=0)


for x, mat in ((-5, nodes_mat), (0, plain_mat), (5, both_mat)):
    print("REBOTE", mat.name, ["%.4f" % c for c in floor_light(x, 0.6)])

if '--' in sys.argv:
    out = sys.argv[sys.argv.index('--') + 1]
    bpy.ops.wm.save_as_mainfile(filepath=out, check_existing=False)
    scene.ae_lightmap_use = False
    bpy.ops.wm.save_as_mainfile(filepath=out.replace(".range", "_sem.range"), check_existing=False)
