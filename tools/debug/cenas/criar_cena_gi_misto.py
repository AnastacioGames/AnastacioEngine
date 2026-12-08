"""Cena Classic (PBR da cena desligado) com chão PBR, paredes PBR e Classic, para SSGI e Probe Volume GI.

build/bin/AnastacioEngine.exe -b --factory-startup --python tools/debug/cenas/criar_cena_gi_misto.py -- pasta
Salva gi_base.range, gi_ssgi.range e gi_probe.range.
"""

import os
import sys

import bpy
from mathutils import Vector

folder = sys.argv[sys.argv.index('--') + 1]
scene = bpy.context.scene
for ob in list(scene.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.use_shading_nodes = False
world = bpy.data.worlds.new("W")
world.horizon_color = (0.02, 0.02, 0.02)
world.mist_settings.use_mist = False
scene.world = world


def material(name, color, pbr):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = color
    if pbr:
        mat.use_nodes = True
        tree = mat.node_tree
        tree.nodes.clear()
        out = tree.nodes.new("ShaderNodeOutputMaterial")
        bsdf = tree.nodes.new("ShaderNodeBsdfPrincipled")
        bsdf.inputs["Base Color"].default_value = color + (1.0,)
        tree.links.new(bsdf.outputs[0], out.inputs["Surface"])
    return mat


def mesh(name, location, scale, mat):
    bpy.ops.mesh.primitive_cube_add(location=location)
    ob = bpy.context.object
    ob.name = name
    ob.scale = scale
    ob.data.materials.append(mat)


mesh("Floor", (0, 0, -0.2), (8, 5, 0.2), material("chao_pbr", (0.5, 0.5, 0.5), True))
mesh("WallPbr", (-3, 1.5, 1.5), (2, 0.2, 1.5), material("vermelho_pbr", (0.8, 0.03, 0.03), True))
mesh("WallClassic", (3, 1.5, 1.5), (2, 0.2, 1.5), material("verde_classic", (0.03, 0.8, 0.03), False))
sun = bpy.data.lamps.new("Sun", 'SUN')
sun.energy = 1.5
sun_ob = bpy.data.objects.new("Sun", sun)
sun_ob.rotation_euler = Vector((0.0, 1.0, -0.7)).to_track_quat('-Z', 'Y').to_euler()
scene.objects.link(sun_ob)
cam = bpy.data.cameras.new("Cam")
cam.lens = 28.0
cam_ob = bpy.data.objects.new("Cam", cam)
cam_ob.location = (0, -10, 7)
cam_ob.rotation_euler = (Vector((0, 0.5, 0.5)) - cam_ob.location).to_track_quat('-Z', 'Y').to_euler()
scene.objects.link(cam_ob)
scene.camera = cam_ob


def save(name):
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(folder, name), check_existing=False)


save("gi_base.range")
scene.ae_ssgi_use = True
scene.ae_ssgi_strength = 3.0
save("gi_ssgi.range")
scene.ae_ssgi_use = False
empty = bpy.data.objects.new("Probes", None)
empty.empty_draw_type = 'CUBE'
empty.location = (0, 0, 2)
empty.scale = (8, 5, 2.5)
scene.objects.link(empty)
scene.objects.active = empty
bpy.ops.object.game_property_new(type='FLOAT', name="probe_volume")
empty.game.properties["probe_volume"].value = 1.5
empty.game.properties["probe_volume"].name = "probe_volume"
save("gi_probe.range")
