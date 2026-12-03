"""Navmesh dinamica apos LibLoad e LibFree (SCN-06).

AnastacioEngine.exe -b --factory-startup --python este_script -- <pasta>
AnastacioRuntime.exe --server <pasta>/nav_main.range
Resultado em <pasta>/result_nav.json; "passed" e o veredito. "points" e o numero de pontos do caminho
reto de um lado ao outro: 2 sem nada no meio, mais quando um obstaculo recorta a navmesh.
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
    scene.world = bpy.data.worlds.new('NavWorld')
    return scene


def add_navmesh(scene, name, y):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([(-5, -5, 0), (5, -5, 0), (5, 5, 0), (-5, 5, 0)], [], [(0, 1, 2, 3)])
    obj = bpy.data.objects.new(name, mesh)
    scene.objects.link(obj)
    scene.objects.active = obj
    obj.location = (0, y, 0)
    obj.game.physics_type = 'NAVMESH'
    bpy.ops.object.game_property_new(type='BOOL', name='dynamic_navmesh')
    obj.game.properties['dynamic_navmesh'].value = True


def add_obstacle(scene, name, y):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([(-1, -1, 0), (1, -1, 0), (1, 1, 0), (-1, 1, 1)], [], [(0, 1, 2, 3)])
    obj = bpy.data.objects.new(name, mesh)
    scene.objects.link(obj)
    obj.location = (0, y, 0)
    obj.game.physics_type = 'NO_COLLISION'
    obj.game.use_obstacle_create = True
    obj.game.obstacle_radius = 1.5


# Library: a navmesh with its own obstacle, and an obstacle for the main file's navmesh.
scene = new_scene()
add_navmesh(scene, 'LibNav', 30)
add_obstacle(scene, 'LibObstacle', 30)
add_obstacle(scene, 'LibOnMain', 0)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, 'nav_lib.range'))

scene = new_scene()
camera = bpy.data.objects.new('Camera', bpy.data.cameras.new('Camera'))
scene.objects.link(camera)
camera.location = (0, -8, 0)
scene.camera = camera
add_navmesh(scene, 'MainNav', 0)
probe = bpy.data.objects.new('Probe', None)
scene.objects.link(probe)
text = bpy.data.texts.new('nav_review.py')
text.write('''import json
import Range

FRAME = 0
RESULTS = {}

def save():
    with open(Range.logic.expandPath('//result_nav.json'), 'w') as output:
        json.dump(RESULTS, output, indent=1)

def points(name, y):
    navmesh = Range.logic.getCurrentScene().objects[name]
    return len(navmesh.findPath((-4, y, 0), (4, y, 0)))

def tick(cont):
    global FRAME
    FRAME += 1
    scene = Range.logic.getCurrentScene()
    path = Range.logic.expandPath('//nav_lib.range')
    if FRAME == 5:
        RESULTS['main_before'] = points('MainNav', 0)
        Range.logic.LibLoad(path, 'Scene')
    elif FRAME == 40:
        RESULTS['main_loaded'] = points('MainNav', 0)
        RESULTS['lib_loaded'] = points('LibNav', 30)
        # Moving the library obstacle away must restore the library navmesh.
        scene.objects['LibObstacle'].worldPosition = (0, 60, 0)
        save()
    elif FRAME == 80:
        RESULTS['lib_moved_away'] = points('LibNav', 30)
        scene.objects['LibObstacle'].worldPosition = (0, 30, 0)
    elif FRAME == 120:
        RESULTS['lib_moved_back'] = points('LibNav', 30)
        save()
        Range.logic.LibFree(path)
    elif FRAME == 170:
        RESULTS['main_freed'] = points('MainNav', 0)
        RESULTS['passed'] = (RESULTS['main_before'] == 2 and RESULTS['main_loaded'] > 2 and
                             RESULTS['lib_loaded'] > 2 and RESULTS['lib_moved_away'] == 2 and
                             RESULTS['lib_moved_back'] > 2 and RESULTS['main_freed'] == 2)
        save()
        Range.logic.endGame()
''')
scene.objects.active = probe
bpy.ops.logic.sensor_add(type='ALWAYS', name='Always', object='Probe')
bpy.ops.logic.controller_add(type='PYTHON', name='Python', object='Probe')
sensor = probe.game.sensors['Always']
sensor.use_pulse_true_level = True
controller = probe.game.controllers['Python']
controller.mode = 'MODULE'
controller.module = 'nav_review.tick'
controller.link(sensor=sensor)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, 'nav_main.range'))
print('NAV_REVIEW_SAVED', out_dir)
