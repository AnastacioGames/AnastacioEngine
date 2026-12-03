"""Confere se o culling de atividade continua valendo apos o merge de um LibLoad (SCN-06).

AnastacioEngine.exe -b --factory-startup --python este_script -- <pasta>
AnastacioRuntime.exe --server <pasta>/merge_main.range
Resultado em <pasta>/result_merge.json: com o merge certo, "far" e "control" (ja na cena principal) param
de contar e "near" continua; o campo "passed" traz o veredito.
"""
import os
import sys

import bpy

out_dir = os.path.abspath(sys.argv[sys.argv.index('--') + 1])
os.makedirs(out_dir, exist_ok=True)


def new_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_GAME'
    scene.game_settings.use_frame_rate = True
    scene.game_settings.use_activity_culling = True
    scene.world = bpy.data.worlds.new('MergeWorld')
    return scene


def add_counter(scene, name, x):
    """Counter object with logic culling: "ticks" grows while its logic is active."""
    # A mesh: the converter reads activity culling only for meshes and metaballs.
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([(0, 0, 0), (1, 0, 0), (0, 0, 1)], [], [(0, 1, 2)])
    obj = bpy.data.objects.new(name, mesh)
    scene.objects.link(obj)
    scene.objects.active = obj
    obj.game.physics_type = 'NO_COLLISION'
    obj.location = (x, 0, 0)
    obj.game.activity_culling.use_logic = True
    obj.game.activity_culling.logic_radius = 20.0
    bpy.ops.object.game_property_new(type='INT', name='ticks')
    bpy.ops.logic.sensor_add(type='ALWAYS', name='Always', object=name)
    bpy.ops.logic.controller_add(type='LOGIC_AND', name='And', object=name)
    bpy.ops.logic.actuator_add(type='PROPERTY', name='Count', object=name)
    sensor = obj.game.sensors['Always']
    sensor.use_pulse_true_level = True
    actuator = obj.game.actuators['Count']
    actuator.mode = 'ADD'
    actuator.property = 'ticks'
    actuator.value = '1'
    obj.game.controllers['And'].link(sensor=sensor, actuator=actuator)


# Library: one counter inside and one outside the radius.
scene = new_scene()
add_counter(scene, 'near', 0.0)
add_counter(scene, 'far', 100.0)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, 'merge_lib.range'))

# Main file: a camera with activity culling that loads the library.
scene = new_scene()
camera = bpy.data.objects.new('MergeCamera', bpy.data.cameras.new('MergeCamera'))
scene.objects.link(camera)
camera.location = (0, -8, 0)
camera.rotation_euler = (1.5708, 0, 0)
camera.data.use_object_activity_culling = True
scene.camera = camera
# Control: same setup, converted with the main scene instead of merged.
add_counter(scene, 'control', 100.0)
probe = bpy.data.objects.new('Probe', None)
scene.objects.link(probe)
text = bpy.data.texts.new('merge_review.py')
text.write('''import json
import Range

FRAME = 0
RESULTS = {}

def tick(cont):
    global FRAME
    FRAME += 1
    scene = Range.logic.getCurrentScene()
    if FRAME == 2:
        Range.logic.LibLoad(Range.logic.expandPath('//merge_lib.range'), 'Scene')
    if FRAME in (30, 90):
        RESULTS[str(FRAME)] = {n: scene.objects[n]['ticks'] for n in ('near', 'far', 'control')}
    if FRAME == 90:
        first, last = RESULTS['30'], RESULTS['90']
        # Culled objects stay stopped; the near one keeps counting.
        RESULTS['passed'] = (last['near'] > first['near'] > 0 and
                             last['far'] == first['far'] and last['control'] == first['control'] and
                             last['far'] < first['near'] and last['control'] < first['near'])
        with open(Range.logic.expandPath('//result_merge.json'), 'w') as output:
            json.dump(RESULTS, output)
        Range.logic.endGame()
''')
scene.objects.active = probe
bpy.ops.logic.sensor_add(type='ALWAYS', name='Always', object='Probe')
bpy.ops.logic.controller_add(type='PYTHON', name='Python', object='Probe')
sensor = probe.game.sensors['Always']
sensor.use_pulse_true_level = True
controller = probe.game.controllers['Python']
controller.mode = 'MODULE'
controller.module = 'merge_review.tick'
controller.link(sensor=sensor)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, 'merge_main.range'))
print('MERGE_REVIEW_SAVED', out_dir)
