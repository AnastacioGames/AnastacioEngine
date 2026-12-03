"""Tela preta com "x16" (AA 16x e filtro anisotropico 16x) na placa de video desta maquina.

Criar:  AnastacioEngine.exe -b --factory-startup --python este_script -- <pasta>
Rodar:  python este_script --rodar <pasta>   (player invisivel, uma execucao por caso)
"""
import json
import os
import sys
import time

CASES = [(samples, hdr) for hdr in ('HDR_NONE', 'HDR_HALF_FLOAT', 'HDR_FULL_FLOAT') for samples in (4, 8, 16)]

GAME = '''import json
import bgl
import Range

FRAME = 0
R = {}

def gl_int(name):
    buf = bgl.Buffer(bgl.GL_INT, 1)
    bgl.glGetIntegerv(name, buf)
    return buf[0]

def tick(cont):
    global FRAME
    FRAME += 1
    path = Range.logic.expandPath('//' + cont.owner['tag'])
    if FRAME == 2:
        Range.render.setAnisotropicFiltering(16)
        R['renderer'] = bgl.glGetString(bgl.GL_RENDERER)
        R['max_samples'] = gl_int(0x8D57)
        R['aniso'] = Range.render.getAnisotropicFiltering()
    elif FRAME == 30:
        Range.render.makeScreenshot(path + '_a.png')
    elif FRAME == 40:
        # Recreates every off screen with the sample count in use.
        Range.render.setRenderScale(0.5)
    elif FRAME == 70:
        Range.render.makeScreenshot(path + '_b.png')
    elif FRAME == 90:
        with open(path + '.json', 'w') as output:
            json.dump(R, output)
        Range.logic.endGame()
'''


def create(out_dir):
    import bpy

    os.makedirs(out_dir, exist_ok=True)
    for samples, hdr in CASES:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        scene = bpy.context.scene
        scene.render.engine = 'BLENDER_GAME'
        scene.game_settings.samples = 'SAMPLES_%d' % samples
        scene.game_settings.hdr = hdr
        scene.world = bpy.data.worlds.new('World')
        scene.world.horizon_color = (0, 0, 0)
        bpy.data.texts.new('x16_review.py').write(GAME)

        image = bpy.data.images.new('checker', 256, 256)
        image.generated_type = 'UV_GRID'
        image.pack(as_png=True)
        texture = bpy.data.textures.new('checker', 'IMAGE')
        texture.image = image
        material = bpy.data.materials.new('white')
        material.use_shadeless = True
        material.diffuse_color = (1, 1, 1)
        slot = material.texture_slots.add()
        slot.texture = texture
        slot.texture_coords = 'UV'
        bpy.ops.mesh.primitive_plane_add(radius=3, rotation=(0.0, 0.0, 0.3))
        plane = bpy.context.object
        plane.data.uv_textures.new()
        plane.data.materials.append(material)

        bpy.ops.object.camera_add(location=(0, 0, 10))
        camera = bpy.context.object
        scene.camera = camera
        bpy.ops.object.game_property_new(type='STRING', name='tag')
        tag = '%s_%d' % (hdr, samples)
        camera.game.properties['tag'].value = tag
        bpy.ops.logic.sensor_add(type='ALWAYS', name='Always', object=camera.name)
        bpy.ops.logic.controller_add(type='PYTHON', name='Python', object=camera.name)
        sensor = camera.game.sensors['Always']
        sensor.use_pulse_true_level = True
        controller = camera.game.controllers['Python']
        controller.mode = 'MODULE'
        controller.module = 'x16_review.tick'
        controller.link(sensor=sensor)
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, tag + '.range'))


def run(out_dir):
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'testes_engine'))
    import controle

    env = dict(os.environ, RANGE_NO_CRASH_DIALOG='1')
    for samples, hdr in CASES:
        tag = '%s_%d' % (hdr, samples)
        pid = controle.iniciar_invisivel([str(controle.RUNTIME), os.path.join(out_dir, tag + '.range')],
                                         os.path.join(out_dir, tag + '.log'), env)
        limit = time.time() + 40
        while time.time() < limit and controle.rodando(pid):
            time.sleep(1)
        hung = controle.rodando(pid)
        controle.encerrar(pid)
        result = os.path.join(out_dir, tag + '.json')
        info = json.load(open(result)) if os.path.exists(result) else None
        print(tag, 'HUNG' if hung else 'exit', info)


if __name__ == '__main__':
    if '--rodar' in sys.argv:
        run(os.path.abspath(sys.argv[sys.argv.index('--rodar') + 1]))
    else:
        create(os.path.abspath(sys.argv[sys.argv.index('--') + 1]))
