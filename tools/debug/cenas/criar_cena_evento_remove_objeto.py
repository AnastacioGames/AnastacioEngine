"""Callback de Animation Event que remove objetos com outros eventos na fila.

AnastacioEngine.exe -b --factory-startup --python este_script -- <pasta>
AnastacioRuntime.exe --server <pasta>/event_remove.range
Resultado em <pasta>/result_event_remove.json; "passed" e o veredito.

A e B disparam no mesmo frame; o primeiro callback encerra os dois e chama stop_cutscene(), que antes
esvaziava a fila de remocao na hora e derrubava o player. Agora a remocao espera: os quatro callbacks
rodam com objetos validos e os objetos somem depois.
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
scene.world = bpy.data.worlds.new('EventWorld')
bpy.ops.cutscene.sequence_add()

text = bpy.data.texts.new('event_review.py')
text.write('''import json
import Range

FRAME = 0
CALLS = []

def save():
    scene = Range.logic.getCurrentScene()
    left = [name for name in ('A', 'B') if name in scene.objects]
    results = {'calls': CALLS, 'left': left, 'passed': len(CALLS) == 4 and not left}
    with open(Range.logic.expandPath('//result_event_remove.json'), 'w') as output:
        json.dump(results, output)

def event(obj, arg):
    CALLS.append([obj.name, arg])
    if len(CALLS) == 1:
        scene = Range.logic.getCurrentScene()
        scene.objects['A'].endObject()
        scene.objects['B'].endObject()
        scene.stop_cutscene()

def tick(cont):
    global FRAME
    FRAME += 1
    scene = Range.logic.getCurrentScene()
    if FRAME == 2:
        for name in ('A', 'B'):
            scene.objects[name].playAction('Move', 1, 100)
    elif FRAME == 60:
        save()
        Range.logic.endGame()
''')

action = None
for name, x in (('A', -2), ('B', 2)):
    bpy.ops.mesh.primitive_cube_add(location=(x, 0, 0))
    obj = bpy.context.object
    obj.name = name
    obj.game.physics_type = 'NO_COLLISION'
    if action is None:
        obj.keyframe_insert('location', frame=1)
        obj.keyframe_insert('location', frame=100)
        action = obj.animation_data.action
        action.name = 'Move'
        action.use_fake_user = True
        obj.animation_data_clear()
    bpy.ops.object.animation_event_add()
    animation_event = obj.anim_events[len(obj.anim_events) - 1]
    animation_event.anim = action
    animation_event.eventcall = 'event_review.event'
    # Two triggers on the same frame: the second one is queued behind the removal too.
    for index in range(2):
        scene.frame_current = 5
        bpy.ops.object.animation_event_trigger_add(index=len(obj.anim_events) - 1)
        animation_event.triggers[-1].custom_arg = '%s%d' % (name, index)
    scene.frame_current = 1

bpy.ops.object.camera_add(location=(0, -10, 0))
camera = bpy.context.object
scene.camera = camera
scene.objects.active = camera
bpy.ops.logic.sensor_add(type='ALWAYS', name='Always', object=camera.name)
bpy.ops.logic.controller_add(type='PYTHON', name='Python', object=camera.name)
sensor = camera.game.sensors['Always']
sensor.use_pulse_true_level = True
controller = camera.game.controllers['Python']
controller.mode = 'MODULE'
controller.module = 'event_review.tick'
controller.link(sensor=sensor)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, 'event_remove.range'))
print('EVENT_REMOVE_SAVED', out_dir)
