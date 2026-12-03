"""Leitura logo apos atribuir worldTransform/localTransform (objeto, filho e pai).

AnastacioEngine.exe -b --factory-startup --python este_script -- <pasta>
AnastacioRuntime.exe --server <pasta>/matrix_sync.range
Resultado em <pasta>/result_matrix.json: "passed" exige valores novos no mesmo frame da atribuicao.
"""
import os
import sys

import bpy

out_dir = os.path.abspath(sys.argv[sys.argv.index('--') + 1])
os.makedirs(out_dir, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.use_frame_rate = True
scene.world = bpy.data.worlds.new('MatrixWorld')
camera = bpy.data.objects.new('Camera', bpy.data.cameras.new('Camera'))
scene.objects.link(camera)
camera.location = (0, -8, 0)
camera.rotation_euler = (1.5708, 0, 0)
scene.camera = camera
parent = bpy.data.objects.new('Parent', None)
scene.objects.link(parent)
child = bpy.data.objects.new('Child', None)
scene.objects.link(child)
child.parent = parent
child.location = (1, 0, 0)
probe = bpy.data.objects.new('Probe', None)
scene.objects.link(probe)
text = bpy.data.texts.new('matrix_sync.py')
text.write('''import json
import math
import Range
from mathutils import Matrix, Vector

FRAME = 0

def matrix(position, angle, scale):
    result = Matrix.Rotation(angle, 4, 'Z') * Matrix.Scale(scale, 4)
    result.translation = position
    return result

def state(obj):
    return [round(v, 4) for v in list(obj.worldPosition) +
            list(obj.worldOrientation * Vector((1, 0, 0))) + list(obj.worldScale)]

def tick(cont):
    global FRAME
    FRAME += 1
    if FRAME != 3:
        return
    scene = Range.logic.getCurrentScene()
    parent = scene.objects['Parent']
    child = scene.objects['Child']
    results = {}

    # Root object: itself and its child, same frame.
    parent.worldTransform = matrix((10, 0, 0), math.pi / 2, 2.0)
    results['world_root'] = state(parent)
    results['world_root_child'] = state(child)
    parent.localTransform = matrix((0, 5, 0), 0.0, 1.0)
    results['local_root'] = state(parent)
    results['local_root_child'] = state(child)
    # Parented object.
    child.worldTransform = matrix((3, 4, 5), math.pi / 2, 3.0)
    results['world_child'] = state(child)
    child.localTransform = matrix((2, 0, 0), 0.0, 1.0)
    results['local_child'] = state(child)

    expected = {
        'world_root': [10, 0, 0, 0, 1, 0, 2, 2, 2],
        'world_root_child': [10, 2, 0, 0, 1, 0, 2, 2, 2],
        'local_root': [0, 5, 0, 1, 0, 0, 1, 1, 1],
        'local_root_child': [1, 5, 0, 1, 0, 0, 1, 1, 1],
        'world_child': [3, 4, 5, 0, 1, 0, 3, 3, 3],
        'local_child': [2, 5, 0, 1, 0, 0, 1, 1, 1],
    }
    results['failed'] = [name for name, values in expected.items()
                         if any(abs(a - b) > 1e-3 for a, b in zip(results[name], values))]
    results['passed'] = not results['failed']
    with open(Range.logic.expandPath('//result_matrix.json'), 'w') as output:
        json.dump(results, output)
    Range.logic.endGame()
''')
scene.objects.active = probe
bpy.ops.logic.sensor_add(type='ALWAYS', name='Always', object='Probe')
bpy.ops.logic.controller_add(type='PYTHON', name='Python', object='Probe')
sensor = probe.game.sensors['Always']
sensor.use_pulse_true_level = True
controller = probe.game.controllers['Python']
controller.mode = 'MODULE'
controller.module = 'matrix_sync.tick'
controller.link(sensor=sensor)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, 'matrix_sync.range'))
print('MATRIX_SYNC_SAVED', out_dir)
