"""Run with RangeEngine -b --python tools/create_web_restart_scene.py -- <pasta>.

Par de cenas para tools/web/verify-restart.cjs: a.range reinicia duas vezes e abre b.range,
que pede um arquivo inexistente. globalDict["n"] conta as cargas e precisa sobreviver.
"""
import bpy
import os
import sys

out = sys.argv[sys.argv.index('--') + 1]
os.makedirs(out, exist_ok=True)

SCRIPT = '''import Range
obj = Range.logic.getCurrentController().owner
d = Range.logic.globalDict
if "t" not in obj:
    obj["t"] = 0
    d["n"] = d.get("n", 0) + 1
    print("[web-restart] BOOT %s n=%%d" %% d["n"], flush=True)
obj["t"] += 1
if obj["t"] == 60:
    %s
'''
NEXT = {
    'a': 'Range.logic.restartGame() if d["n"] < 3 else Range.logic.startGame("//b.range")',
    'b': 'Range.logic.startGame("//nao_existe.range")',
}

for name in ('b', 'a'):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_GAME'
    scene.game_settings.resolution_x = 320
    scene.game_settings.resolution_y = 240

    bpy.ops.mesh.primitive_cube_add(location=(0, 0, 0))
    cube = bpy.context.object
    cube.game.physics_type = 'NO_COLLISION'
    script = bpy.data.texts.new('probe.py')
    script.write(SCRIPT % (name.upper(), NEXT[name]))
    bpy.ops.logic.sensor_add(type='ALWAYS', object=cube.name)
    sensor = cube.game.sensors[-1]
    sensor.use_pulse_true_level = True
    bpy.ops.logic.controller_add(type='PYTHON', object=cube.name)
    controller = cube.game.controllers[-1]
    controller.text = script
    sensor.link(controller)

    camera = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
    scene.objects.link(camera)
    camera.location = (0, -8, 0)
    camera.rotation_euler = (1.5708, 0, 0)
    scene.camera = camera
    scene.update()
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, name + '.range'))
    print('[web-restart] saved', name)
