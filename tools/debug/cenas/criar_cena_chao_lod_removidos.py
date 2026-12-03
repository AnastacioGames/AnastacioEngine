"""Chao das particulas removido (OBJ-06) e LibFree com lodManager de biblioteca (OBJ-07).

AnastacioEngine.exe -b --factory-startup --python este_script -- <pasta>
Rodar o player com OpenGL (as particulas nao existem em --server) sobre <pasta>/ground.range
e <pasta>/lod_main.range. Resultados em result_ground.json e result_lod.json; "passed" e o veredito.
"""
import os
import sys

import bpy

out_dir = os.path.abspath(sys.argv[sys.argv.index('--') + 1])
os.makedirs(out_dir, exist_ok=True)


def new_scene(with_camera=True):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_GAME'
    scene.game_settings.use_frame_rate = True
    scene.world = bpy.data.worlds.new('ReviewWorld')
    if with_camera:
        camera = bpy.data.objects.new('Camera', bpy.data.cameras.new('Camera'))
        scene.objects.link(camera)
        camera.location = (0, -20, 0)
        camera.rotation_euler = (1.5708, 0, 0)
        scene.camera = camera
    return scene


def add_mesh(scene, name, size):
    mesh = bpy.data.meshes.new(name + 'Mesh')
    mesh.from_pydata([(0, 0, 0), (size, 0, 0), (0, 0, size)], [], [(0, 1, 2)])
    mesh.materials.append(bpy.data.materials.new(name + 'Material'))
    obj = bpy.data.objects.new(name, mesh)
    scene.objects.link(obj)
    obj.game.physics_type = 'NO_COLLISION'
    return obj


def add_script(scene, filename, source):
    probe = bpy.data.objects.new('Probe', None)
    scene.objects.link(probe)
    text = bpy.data.texts.new(filename + '.py')
    text.write(source)
    scene.objects.active = probe
    bpy.ops.logic.sensor_add(type='ALWAYS', name='Always', object='Probe')
    bpy.ops.logic.controller_add(type='PYTHON', name='Python', object='Probe')
    sensor = probe.game.sensors['Always']
    sensor.use_pulse_true_level = True
    controller = probe.game.controllers['Python']
    controller.mode = 'MODULE'
    controller.module = filename + '.tick'
    controller.link(sensor=sensor)


def save(filename):
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, filename))


# OBJ-06: the emitter keeps its last ground height once the ground object is gone.
scene = new_scene()
ground = bpy.data.objects.new('Ground', None)
scene.objects.link(ground)
ground.location = (0, 0, 2)
emitter = add_mesh(scene, 'Emitter', 1)
emitter.use_gpu_particles = True
emitter.gpu_particles.collision_mode = 'GROUND'
emitter.gpu_particles.collision_ground_object = ground
add_script(scene, 'ground_review', '''import json
import Range

FRAME = 0
RESULTS = {}

def tick(cont):
    global FRAME
    FRAME += 1
    scene = Range.logic.getCurrentScene()
    particles = scene.objects['Emitter'].particles
    if FRAME == 5:
        RESULTS['following'] = particles.collisionHeight
        scene.objects['Ground'].endObject()
    elif FRAME == 10:
        # With no ground object left, the script value must stay.
        particles.collisionHeight = -5.0
    elif FRAME == 20:
        RESULTS['after_removal'] = particles.collisionHeight
        RESULTS['passed'] = RESULTS['following'] == 2.0 and RESULTS['after_removal'] == -5.0
        with open(Range.logic.expandPath('//result_ground.json'), 'w') as output:
            json.dump(RESULTS, output)
        Range.logic.endGame()
''')
save('ground.range')

# OBJ-07: library with a two level LOD object.
scene = new_scene(with_camera=False)
base = add_mesh(scene, 'LibLod', 1)
low = add_mesh(scene, 'LibLow', 2)
low.location = (50, 0, 0)
scene.objects.active = base
bpy.ops.object.lod_add()
bpy.ops.object.lod_add()
base.lod_levels[1].object = low
base.lod_levels[1].distance = 5
save('lod_lib.range')

# Main file: its own meshes receive the library's lodManager, then the library is freed.
scene = new_scene()
add_mesh(scene, 'Near', 1)
add_mesh(scene, 'Far', 1).location = (3, 0, 0)
add_script(scene, 'lod_review', '''import json
import Range

FRAME = 0
RESULTS = {}

def save():
    with open(Range.logic.expandPath('//result_lod.json'), 'w') as output:
        json.dump(RESULTS, output, indent=1)

def meshes(obj):
    return [mesh.name for mesh in obj.meshes]

def tick(cont):
    global FRAME
    FRAME += 1
    scene = Range.logic.getCurrentScene()
    path = Range.logic.expandPath('//lod_lib.range')
    if FRAME == 2:
        Range.logic.LibLoad(path, 'Scene')
    elif FRAME == 5:
        manager = scene.objects['LibLod'].lodManager
        # "Far" is beyond the second level distance, "Near" is forced to stay on the first.
        scene.objects['Far'].lodManager = manager
        scene.objects['Near'].lodManager = manager
        scene.objects['Near'].lodLevelMax = 0
    elif FRAME == 15:
        for name in ('Near', 'Far'):
            RESULTS[name + '_before'] = meshes(scene.objects[name])
        save()
        Range.logic.LibFree(path)
    elif FRAME == 30:
        for name in ('Near', 'Far'):
            obj = scene.objects[name]
            RESULTS[name + '_lod_kept'] = obj.lodManager is not None
            RESULTS[name + '_after'] = meshes(obj)
        RESULTS['passed'] = not (RESULTS['Near_lod_kept'] or RESULTS['Far_lod_kept'])
        save()
        Range.logic.endGame()
''')
save('lod_main.range')
print('GROUND_LOD_SAVED', out_dir)
