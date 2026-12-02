"""Cena PARADA p/ medir o Depth Pre-Pass: campo de grama (lâminas sobrepostas, shader pesado) + Sun com sombra CSM.

AnastacioEngine.exe -b --factory-startup --python criar_cena_depth_prepass.py -- saida.range prepass(0|1) modo(opaco|clip) [camadas]
  modo opaco = lâminas opacas (o prepass elimina o shading escondido)
  modo clip  = lâminas com Alpha Clip (discard: early-Z limitado)
  camadas    = quantas grades de lâminas empilhadas em profundidade (overdraw), padrão 12
O player grava DPP_RESULT (JSON) e fecha sozinho depois de DPP_FRAMES quadros. Nada se move.
"""
import bpy
import math
import sys
from mathutils import Vector

args = sys.argv[sys.argv.index('--') + 1:]
out, prepass, mode = args[0], args[1] == '1', args[2]
layers = int(args[3]) if len(args) > 3 else 12

scene = bpy.context.scene
for obj in list(scene.objects):
    bpy.data.objects.remove(obj, do_unlink=True)
scene.render.engine = 'BLENDER_GAME'
gs = scene.game_settings
gs.use_shading_nodes = True
gs.vsync = 'OFF'
gs.use_frame_rate = False
gs.use_depth_prepass = prepass
scene.render.resolution_x = 1920
scene.render.resolution_y = 1080
scene.render.resolution_percentage = 100
scene.world.mist_settings.use_mist = False

# Material "grama": ruído em cadeia (custo de fragmento) + Principled verde
mat = bpy.data.materials.new('grama')
mat.use_nodes = True
nt = mat.node_tree
nodes, links = nt.nodes, nt.links
nodes.clear()
out_n = nodes.new('ShaderNodeOutputMaterial')
bsdf = nodes.new('ShaderNodeBsdfPrincipled')
tex = nodes.new('ShaderNodeTexCoord')
prev = tex.outputs['Generated']
last = None
for i in range(6):
    n = nodes.new('ShaderNodeTexNoise')
    n.inputs['Scale'].default_value = 8.0 + i * 5
    n.inputs['Detail'].default_value = 8.0
    links.new(prev, n.inputs['Vector'])
    last = n
    prev = n.outputs['Color']
ramp = nodes.new('ShaderNodeMixRGB')
ramp.inputs['Color1'].default_value = (0.05, 0.35, 0.05, 1)
ramp.inputs['Color2'].default_value = (0.45, 0.8, 0.15, 1)
links.new(last.outputs['Fac'], ramp.inputs['Fac'])
links.new(ramp.outputs['Color'], bsdf.inputs['Base Color'])
bsdf.inputs['Roughness'].default_value = 0.6
if mode == 'clip':
    tr = nodes.new('ShaderNodeBsdfTransparent')
    mx = nodes.new('ShaderNodeMixShader')
    links.new(last.outputs['Fac'], mx.inputs[0])
    links.new(tr.outputs[0], mx.inputs[1])
    links.new(bsdf.outputs[0], mx.inputs[2])
    links.new(mx.outputs[0], out_n.inputs[0])
else:
    links.new(bsdf.outputs[0], out_n.inputs[0])
mat.game_settings.alpha_blend = 'CLIP' if mode == 'clip' else 'OPAQUE'

ground_mat = bpy.data.materials.new('chao')
ground_mat.diffuse_color = (0.3, 0.2, 0.1)
bpy.ops.mesh.primitive_plane_add(radius=60, location=(0, 0, 0))
g = scene.objects.active
g.data.materials.append(ground_mat)

# Lâmina: plano estreito em pé, 8 triângulos
bpy.ops.mesh.primitive_grid_add(x_subdivisions=2, y_subdivisions=4, radius=0.5, location=(0, 0, 0))
blade = scene.objects.active
blade.data.materials.append(mat)
blade.scale = (0.12, 1.0, 0.5)
blade.rotation_euler = (math.radians(90), 0, 0)
bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
scene.objects.unlink(blade)

import random
random.seed(7)
count = 0
for layer in range(layers):
    for ix in range(-14, 15):
        for iy in range(-6, 7):
            o = bpy.data.objects.new('g%05d' % count, blade.data)
            o.location = (ix * 0.45 + random.uniform(-0.2, 0.2), 4 + layer * 0.9 + iy * 0.0 + random.uniform(-0.3, 0.3) + (iy * 0.0), 0.25)
            o.rotation_euler = (0, 0, random.uniform(0, math.pi))
            o.scale = (1, 1, random.uniform(0.8, 1.6))
            o.game.physics_type = 'NO_COLLISION'
            scene.objects.link(o)
            count += 1
print('DPP lâminas', count)

lamp = bpy.data.lamps.new('sol', 'SUN')
lamp.use_shadow = True
lamp.use_csm_shadow = True
lo = bpy.data.objects.new('sol', lamp)
lo.rotation_euler = (math.radians(45), math.radians(-20), 0)
scene.objects.link(lo)

cam = bpy.data.objects.new('camera', bpy.data.cameras.new('camera'))
cam.location = (0, -1, 1.2)
cam.data.lens = 16
cam.data.clip_end = 200
cam.rotation_euler = (Vector((0, 12, 0.4)) - Vector(cam.location)).to_track_quat('-Z', 'Y').to_euler()
scene.objects.link(cam)
scene.camera = cam

text = bpy.data.texts.new('dpp_test.py')
text.write('''import bge, json, os
frame = 0
samples = []
LAST = int(os.environ.get('DPP_FRAMES', '600'))
def tick(cont):
    global frame
    frame += 1
    s = bge.logic.getRenderStats()
    samples.append(dict(frame=frame, draws=s['drawCalls'], fps=bge.logic.getAverageFrameRate()))
    if frame == LAST:
        with open(os.environ['DPP_RESULT'], 'w') as dest:
            json.dump(samples, dest)
        bge.logic.endGame()
''')
scene.objects.active = cam
bpy.ops.logic.sensor_add(type='ALWAYS', name='tick', object=cam.name)
bpy.ops.logic.controller_add(type='PYTHON', name='test', object=cam.name)
cam.game.sensors['tick'].use_pulse_true_level = True
c = cam.game.controllers['test']
c.mode = 'MODULE'
c.module = 'dpp_test.tick'
cam.game.sensors['tick'].link(c)
bpy.ops.wm.save_as_mainfile(filepath=out, check_existing=False)
