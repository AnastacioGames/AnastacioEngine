"""Heranca de collisionCallbacks e parametros de veiculo nas replicas (OBJ-04/05).

AnastacioEngine.exe -b --factory-startup --python este_script -- <pasta>
AnastacioRuntime.exe --server <pasta>/replica.range
Resultado em <pasta>/result_replica.json; "passed" e o veredito.

A replica recebe uma copia propria da lista de callbacks, que dispara nela, e os parametros de veiculo.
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
scene.world = bpy.data.worlds.new('ReplicaWorld')

text = bpy.data.texts.new('replica_review.py')
text.write('''import json
import Range

FRAME = 0
HITS = []
R = {}
OBJECTS = []

def template_callback(other):
    HITS.append('template')

def extra_callback(other):
    HITS.append('extra')

def tick(cont):
    global FRAME
    FRAME += 1
    scene = Range.logic.getCurrentScene()
    if FRAME == 2:
        template = scene.objectsInactive['Box']
        template.collisionCallbacks.append(template_callback)
        template.setVehicleMaxTorque(321)
        template.setVehicleMaxRPM(7654)
        template.setVehicleGearRatios([3, 2, 1])
        first = scene.addObject('Box', 'SpawnA')
        second = scene.addObject('Box', 'SpawnB')
        first.collisionCallbacks.append(extra_callback)
        R['lengths'] = [len(o.collisionCallbacks) for o in (template, first, second)]
        R['vehicle'] = [second.getVehicleMaxTorque(), second.getVehicleMaxRPM(),
                        list(second.getVehicleGearRatios())]
        R['vehicle_handle'] = second.getVehicle()
        OBJECTS.extend((first, second))
    elif FRAME == 90:
        R['hits'] = {name: HITS.count(name) > 0 for name in ('template', 'extra')}
        # Removing replicas must not unsubscribe the ones spawned afterwards.
        for obj in OBJECTS:
            obj.endObject()
        del OBJECTS[:]
        del HITS[:]
    elif FRAME == 95:
        del HITS[:]
        R['later_length'] = len(scene.addObject('Box', 'SpawnA').collisionCallbacks)
    elif FRAME == 180:
        R['later_hits'] = {name: HITS.count(name) > 0 for name in ('template', 'extra')}
        R['passed'] = (R['lengths'] == [1, 2, 1] and R['later_length'] == 1 and
                       R['vehicle'] == [321.0, 7654.0, [3.0, 2.0, 1.0]] and R['vehicle_handle'] is None and
                       all(R['hits'].values()) and R['later_hits'] == {'template': True, 'extra': False})
        with open(Range.logic.expandPath('//result_replica.json'), 'w') as output:
            json.dump(R, output)
        Range.logic.endGame()
''')


def cube(name, location, physics, layer=0, size=1.0):
    layers = [i == layer for i in range(20)]
    bpy.ops.mesh.primitive_cube_add(radius=size, location=location, layers=layers)
    obj = bpy.context.object
    obj.name = name
    obj.game.physics_type = physics
    return obj


cube('Ground', (0, 0, -10), 'STATIC', size=8.0)
box = cube('Box', (0, 0, 20), 'RIGID_BODY', layer=1, size=0.5)
box.game.use_collision_bounds = True
box.game.collision_bounds_type = 'BOX'

for name, x in (('SpawnA', -3), ('SpawnB', 3)):
    empty = bpy.data.objects.new(name, None)
    scene.objects.link(empty)
    empty.location = (x, 0, 0)

bpy.ops.object.camera_add(location=(0, -30, 0))
camera = bpy.context.object
scene.camera = camera
scene.objects.active = camera
bpy.ops.logic.sensor_add(type='ALWAYS', name='Always', object=camera.name)
bpy.ops.logic.controller_add(type='PYTHON', name='Python', object=camera.name)
sensor = camera.game.sensors['Always']
sensor.use_pulse_true_level = True
controller = camera.game.controllers['Python']
controller.mode = 'MODULE'
controller.module = 'replica_review.tick'
controller.link(sensor=sensor)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, 'replica.range'))
print('REPLICA_SAVED', out_dir)
