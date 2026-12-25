# Cenas do Volumetric Lighting (Render > Post Processing). O mesmo script roda na AGE e na Range 1.8, para comparar.
#   <editor>.exe -b --factory-startup --python criar_cena_volumetric_lighting.py -- pasta [prefixo]
# Gera <prefixo><luz>_<on|off>.range (luz: point, spot, sun). Com AE_FOTO=arquivo.png no ambiente, o jogo tira a
# foto no quadro 40 e fecha.
import bpy
import os
import sys

args = sys.argv[sys.argv.index('--') + 1:]
pasta, prefixo = args[0], (args[1] if len(args) > 1 else '')

FOTO = '''
import os
try:
    from Range import logic, render
except ImportError:
    from bge import logic, render
own = logic.getCurrentController().owner
own['n'] = own.get('n', 0) + 1
arq = os.environ.get('AE_FOTO')
if arq and own['n'] == 40:
    render.makeScreenshot(arq)
if arq and own['n'] == 46:
    logic.endGame()
'''


def montar(luz, ligado):
    bpy.ops.wm.read_factory_settings()
    sc = bpy.context.scene
    for ob in list(sc.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    sc.render.engine = 'BLENDER_GAME'
    sc.world = bpy.data.worlds.new('escuro')
    sc.world.horizon_color = (0.0, 0.0, 0.0)
    sc.world.ambient_color = (0.0, 0.0, 0.0)
    for nome in ('use_bloom', 'use_tonemap', 'use_color_grading', 'use_fxaa', 'use_ssao', 'use_ssr', 'use_light_scatter'):
        if hasattr(sc.scenefx_settings, nome):
            setattr(sc.scenefx_settings, nome, False)
    mat = bpy.data.materials.new('cinza')
    mat.diffuse_color = (0.3, 0.3, 0.3)
    mat.specular_intensity = 0.0
    bpy.ops.mesh.primitive_plane_add(radius=12, location=(0, 0, 0))
    bpy.context.object.data.materials.append(mat)
    bpy.ops.mesh.primitive_plane_add(radius=12, location=(0, 8, 0), rotation=(1.5708, 0, 0))
    bpy.context.object.data.materials.append(mat)
    bpy.ops.mesh.primitive_cube_add(radius=0.6, location=(0, 0, 3))
    bpy.context.object.data.materials.append(mat)
    if luz == 'point':
        bpy.ops.object.lamp_add(type='POINT', location=(-2.5, 0, 3))
        bpy.context.object.data.distance = 3
    elif luz == 'spot':
        bpy.ops.object.lamp_add(type='SPOT', location=(0, 0, 7))
        la = bpy.context.object.data
        la.distance = 9
        la.spot_size = 1.0
        la.spot_blend = 0.15
        la.shadow_buffer_clip_end = 20
        la.use_shadow = True
    else:
        bpy.ops.object.lamp_add(type='SUN', location=(4, 0, 8), rotation=(0, 0.9, 0))
        la = bpy.context.object.data
        la.shadow_buffer_clip_end = 40
        la.shadow_frustum_size = 15
        la.use_shadow = True
        bpy.ops.mesh.primitive_cube_add(radius=1.5, location=(1, 2, 5))
        bpy.context.object.data.materials.append(mat)
    la = bpy.context.scene.objects[[o.name for o in sc.objects if o.type == 'LAMP'][0]].data
    la.energy = 1.0
    la.color = (1.0, 0.8, 0.5)
    bpy.ops.object.camera_add(location=(0, -14, 4), rotation=(1.5208, 0, 0))
    cam = bpy.context.object
    sc.camera = cam
    sc.objects.active = cam
    bpy.ops.logic.sensor_add(type='ALWAYS', object=cam.name)
    bpy.ops.logic.controller_add(type='PYTHON', object=cam.name)
    s, c = cam.game.sensors[0], cam.game.controllers[0]
    s.use_pulse_true_level = True
    c.text = bpy.data.texts.new('foto.py')
    c.text.write(FOTO)
    s.link(c)
    sc.scenefx_settings.use_volumetric = ligado
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(pasta, '%s%s_%s.range' % (prefixo, luz, 'on' if ligado else 'off')))


for luz in ('point', 'spot', 'sun'):
    for ligado in (False, True):
        montar(luz, ligado)
