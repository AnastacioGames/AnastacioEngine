"""Cena de teste: Alpha Blend + Geometry Instancing, 3 instancias sobrepostas com Object Color diferente.
Uso: AnastacioEngine.exe -b --factory-startup --python este.py -- saida.range far_first|near_first
Se o desenho e ordenado, as duas ordens de criacao dao a mesma imagem."""
import sys
import bpy
from mathutils import Vector

saida, ordem = sys.argv[sys.argv.index('--') + 1:][:2]
scene = bpy.context.scene
for o in list(scene.objects):
    scene.objects.unlink(o)
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.use_shading_nodes = False
scene.render.resolution_x, scene.render.resolution_y = 640, 360

world = bpy.data.worlds.new('w')
world.horizon_color = (0.05, 0.05, 0.05)
world.mist_settings.use_mist = False
scene.world = world

bpy.ops.mesh.primitive_plane_add(location=(0, 0, 0))
base = bpy.context.object
mesh = base.data
scene.objects.unlink(base)
bpy.data.objects.remove(base)
# plano em X/Z, de frente para a camera (que olha para +Y)
mesh.transform(__import__('mathutils').Matrix.Rotation(1.5707963, 4, 'X'))

mat = bpy.data.materials.new('alpha_inst')
mat.use_shadeless = True
mat.use_object_color = True
mat.use_transparency = True
mat.transparency_method = 'Z_TRANSPARENCY'
mat.alpha = 0.5
mat.game_settings.alpha_blend = 'ALPHA'
mat.use_instancing = True
mat.game_settings.use_backface_culling = False
mesh.materials.append(mat)

# (cor, y, x): y maior = mais longe da camera em (0,-10,0)
dados = [((1, 0, 0, 1), 0.0, -0.8), ((0, 1, 0, 1), 3.0, 0.0), ((0, 0, 1, 1), 6.0, 0.8)]
if ordem == 'near_first':
    dados = dados
else:
    dados = list(reversed(dados))
for i, (cor, y, x) in enumerate(dados):
    ob = bpy.data.objects.new('inst_%d' % i, mesh)
    ob.location = (x, y, 0)
    ob.color = cor
    ob.scale = (1.5, 1.5, 1.5)
    scene.objects.link(ob)

sun = bpy.data.objects.new('sun', bpy.data.lamps.new('sun', 'SUN'))
sun.rotation_euler = (0.8, 0.2, 0.5)
scene.objects.link(sun)
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam'))
cam.data.lens = 35
cam.location = (0, -10, 0)
scene.objects.link(cam)
scene.update()
cam.rotation_euler = (Vector((0, 0, 0)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = cam

# fim automatico por seguranca (o teste fecha o jogo pelo controle)
bpy.ops.wm.save_as_mainfile(filepath=saida, check_existing=False)
print('OK', saida, ordem)
