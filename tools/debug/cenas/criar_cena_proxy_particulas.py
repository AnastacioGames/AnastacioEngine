"""Proxy de particulas retido apos o objeto sair da cena, e referencias do cullingBox.

AnastacioEngine.exe -b --factory-startup --python este_script -- <pasta>
Rodar o player com OpenGL (as particulas nao existem em --server) sobre <pasta>/particle_proxy.range.
Resultado em <pasta>/result_particles.json.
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
scene.world = bpy.data.worlds.new('ParticleWorld')
camera = bpy.data.objects.new('Camera', bpy.data.cameras.new('Camera'))
scene.objects.link(camera)
camera.location = (0, -8, 0)
camera.rotation_euler = (1.5708, 0, 0)
scene.camera = camera
mesh = bpy.data.meshes.new('Emitter')
mesh.from_pydata([(0, 0, 0), (1, 0, 0), (0, 0, 1)], [], [(0, 1, 2)])
emitter = bpy.data.objects.new('Emitter', mesh)
scene.objects.link(emitter)
emitter.use_gpu_particles = True
probe = bpy.data.objects.new('Probe', None)
scene.objects.link(probe)
text = bpy.data.texts.new('particle_proxy.py')
text.write('''import json
import sys
import Range

FRAME = 0
RESULTS = {}
KEPT = []

def attempt(name, call):
    try:
        RESULTS[name] = repr(call())
    except Exception as error:
        RESULTS[name] = type(error).__name__

def save():
    with open(Range.logic.expandPath('//result_particles.json'), 'w') as output:
        json.dump(RESULTS, output, indent=1)

def tick(cont):
    global FRAME
    FRAME += 1
    scene = Range.logic.getCurrentScene()
    if FRAME == 3:
        emitter = scene.objects['Emitter']
        before = sys.getrefcount(emitter)
        for i in range(100):
            emitter.cullingBox
        RESULTS['cullingBox_ref_growth'] = sys.getrefcount(emitter) - before
        particles = emitter.particles
        KEPT.append(particles)
        view = emitter.cullingBox.min
        KEPT.append(view)
        attempt('alive_view', lambda: view.x)
        attempt('alive_size', lambda: particles.size)
        attempt('alive_burst', particles.burst)
        save()
        emitter.endObject()
    elif FRAME == 6:
        particles = KEPT[0]
        attempt('removed_get', lambda: particles.size)
        save()
        attempt('removed_set', lambda: setattr(particles, 'size', 0.5))
        save()
        attempt('removed_burst', particles.burst)
        save()
        attempt('removed_view_get', lambda: KEPT[1].x)
        attempt('removed_view_set', lambda: setattr(KEPT[1], 'x', -1.0))
        RESULTS['completed'] = True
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
controller.module = 'particle_proxy.tick'
controller.link(sensor=sensor)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, 'particle_proxy.range'))
print('PARTICLE_PROXY_SAVED', out_dir)
