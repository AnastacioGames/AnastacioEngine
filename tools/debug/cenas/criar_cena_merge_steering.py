"""Steering Actuator e simulacao de obstaculos apos LibLoad.

AnastacioEngine.exe -b --factory-startup --python este_script -- <pasta>
AnastacioRuntime.exe --server <pasta>/steering_main.range
Resultado em <pasta>/result_steering.json: o agente da biblioteca ("lib") deve desviar do obstaculo
da cena principal como o agente de controle; "side" e o maior desvio lateral de cada um.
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
    scene.game_settings.obstacle_simulation = 'RVO_RAYS'
    scene.world = bpy.data.worlds.new('SteeringWorld')
    return scene


def add_mesh(scene, name, location, obstacle=True):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([(-.5, -.5, 0), (.5, -.5, 0), (.5, .5, 0), (-.5, .5, 1)], [], [(0, 1, 2, 3)])
    obj = bpy.data.objects.new(name, mesh)
    scene.objects.link(obj)
    obj.location = location
    obj.game.physics_type = 'NO_COLLISION'
    obj.game.use_obstacle_create = obstacle
    obj.game.obstacle_radius = 1.0
    return obj


def add_agent(scene, name, y):
    target = add_mesh(scene, name + 'Target', (6, y, 0), obstacle=False)
    agent = add_mesh(scene, name, (-6, y, 0))
    scene.objects.active = agent
    bpy.ops.logic.sensor_add(type='ALWAYS', name='Always', object=name)
    bpy.ops.logic.controller_add(type='LOGIC_AND', name='And', object=name)
    bpy.ops.logic.actuator_add(type='STEERING', name='Seek', object=name)
    sensor = agent.game.sensors['Always']
    sensor.use_pulse_true_level = True
    actuator = agent.game.actuators['Seek']
    actuator.mode = 'SEEK'
    actuator.target = target
    actuator.distance = 0.5
    actuator.velocity = 3.0
    actuator.acceleration = 100.0
    actuator.turn_speed = 360.0
    actuator.self_terminated = False
    agent.game.controllers['And'].link(sensor=sensor, actuator=actuator)


scene = new_scene()
add_agent(scene, 'lib', 0.0)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, 'steering_lib.range'))

scene = new_scene()
camera = bpy.data.objects.new('Camera', bpy.data.cameras.new('Camera'))
scene.objects.link(camera)
camera.location = (0, -8, 0)
scene.camera = camera
add_mesh(scene, 'WallLib', (0, 0.2, 0))
add_agent(scene, 'control', 30.0)
add_mesh(scene, 'WallControl', (0, 30.2, 0))
probe = bpy.data.objects.new('Probe', None)
scene.objects.link(probe)
text = bpy.data.texts.new('steering_review.py')
text.write('''import json
import Range

FRAME = 0
SIDE = {'lib': 0.0, 'control': 0.0}
END = {}

def tick(cont):
    global FRAME
    FRAME += 1
    scene = Range.logic.getCurrentScene()
    if FRAME == 2:
        Range.logic.LibLoad(Range.logic.expandPath('//steering_lib.range'), 'Scene')
    for name, y in (('lib', 0.0), ('control', 30.0)):
        if name in scene.objects:
            position = scene.objects[name].worldPosition
            SIDE[name] = max(SIDE[name], abs(position.y - y))
            END[name] = round(position.x, 2)
    if FRAME == 400:
        results = {'side': SIDE, 'end_x': END}
        results['passed'] = SIDE['control'] > 0.5 and SIDE['lib'] > 0.5 and END['lib'] > 4
        with open(Range.logic.expandPath('//result_steering.json'), 'w') as output:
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
controller.module = 'steering_review.tick'
controller.link(sensor=sensor)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, 'steering_main.range'))
print('STEERING_REVIEW_SAVED', out_dir)
