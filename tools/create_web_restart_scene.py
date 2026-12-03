"""Run with RangeEngine -b --python tools/create_web_restart_scene.py -- <pasta>.

Par de cenas para tools/web/verify-restart.cjs: a.range reinicia duas vezes e abre b.range,
que pede um arquivo inexistente. globalDict["n"] conta as cargas e precisa sobreviver.

Tambem gera, em subpastas: pyloop/ (o mesmo par, mas b.range roda um loop principal em Python
que chama restartGame de dentro dele) e stress/ (s.range reinicia 30 vezes com luz, fisica e som).
"""
import bpy
import math
import os
import struct
import sys
import wave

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

PYMAIN = '''import Range
d = Range.logic.globalDict
for i in range(10):
    Range.logic.NextFrame()
if d["n"] < 5:
    Range.logic.restartGame()
else:
    Range.logic.startGame("//nao_existe.range")
Range.logic.NextFrame()
'''

STRESS = '''import Range, aud
o = Range.logic.getCurrentController().owner
d = Range.logic.globalDict
if "t" not in o:
    o["t"] = 0
    d["n"] = d.get("n", 0) + 1
    print("[web-restart] BOOT S n=%d" % d["n"], flush=True)
    aud.Device().play(aud.Sound(Range.logic.expandPath("//beep.wav")).loop(-1))
o["t"] += 1
if o["t"] == 20:
    if d["n"] < 30:
        Range.logic.restartGame()
    else:
        Range.logic.startGame("//nao_existe.range")
'''


def save_pair(folder, pyloop):
    os.makedirs(folder, exist_ok=True)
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
        if pyloop and name == 'b':
            bpy.data.texts.new('main.py').write(PYMAIN)
            scene['__main__'] = 'main.py'
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(folder, name + '.range'))
        print('[web-restart] saved', name)


def save_stress(folder):
    os.makedirs(folder, exist_ok=True)
    w = wave.open(os.path.join(folder, 'beep.wav'), 'wb')
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(22050)
    w.writeframes(b''.join(struct.pack('<h', int(3000 * math.sin(i * 0.1))) for i in range(22050)))
    w.close()

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_GAME'
    scene.world = bpy.data.worlds.new('World')
    scene.world.horizon_color = (0.1, 0.1, 0.4)
    image = bpy.data.images.new('grid', 256, 256)
    image.generated_type = 'COLOR_GRID'
    image.pack(as_png=True)
    material = bpy.data.materials.new('mat')
    texture = bpy.data.textures.new('tex', 'IMAGE')
    texture.image = image
    material.texture_slots.add().texture = texture
    bpy.ops.mesh.primitive_cube_add(location=(0, 0, 0), rotation=(0.4, 0.2, 0.6))
    cube = bpy.context.object
    cube.data.materials.append(material)
    cube.game.physics_type = 'RIGID_BODY'
    bpy.ops.mesh.primitive_plane_add(radius=8, location=(0, 0, -2))
    lamp = bpy.data.objects.new('Sun', bpy.data.lamps.new('Sun', 'SUN'))
    scene.objects.link(lamp)
    lamp.rotation_euler = (0.6, 0.3, 0)
    camera = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
    scene.objects.link(camera)
    camera.location = (0, -8, 1)
    camera.rotation_euler = (1.45, 0, 0)
    scene.camera = camera
    script = bpy.data.texts.new('stress.py')
    script.write(STRESS)
    bpy.ops.logic.sensor_add(type='ALWAYS', object=camera.name)
    sensor = camera.game.sensors[-1]
    sensor.use_pulse_true_level = True
    bpy.ops.logic.controller_add(type='PYTHON', object=camera.name)
    controller = camera.game.controllers[-1]
    controller.text = script
    sensor.link(controller)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(folder, 's.range'))
    print('[web-restart] saved stress')


save_pair(out, False)
save_pair(os.path.join(out, 'pyloop'), True)
save_stress(os.path.join(out, 'stress'))
