"""Cena de teste: Alpha com Geometry Instancing x Alpha comum, sobrepostos.
Uso: AnastacioEngine.exe -b --factory-startup --python este.py -- saida.range inst_perto|inst_longe
inst_perto: o plano vermelho (instancing) esta mais perto da camera que o azul (comum).
inst_longe: o contrario. Ordenado por profundidade, o PERTO fica sempre por cima do LONGE."""
import sys
import bpy
import mathutils
from mathutils import Vector

saida, caso = sys.argv[sys.argv.index('--') + 1:][:2]
scene = bpy.context.scene
for o in list(scene.objects):
    scene.objects.unlink(o)
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.use_shading_nodes = False
world = bpy.data.worlds.new('w')
world.horizon_color = (0.05, 0.05, 0.05)
world.mist_settings.use_mist = False
scene.world = world

bpy.ops.mesh.primitive_plane_add(location=(0, 0, 0))
base = bpy.context.object
mesh = base.data
scene.objects.unlink(base)
bpy.data.objects.remove(base)
mesh.transform(mathutils.Matrix.Rotation(1.5707963, 4, 'X'))

def material(nome, instancing):
    m = bpy.data.materials.new(nome)
    m.use_shadeless = True
    m.use_object_color = True
    m.use_transparency = True
    m.transparency_method = 'Z_TRANSPARENCY'
    m.alpha = 0.5
    m.game_settings.alpha_blend = 'ALPHA'
    m.game_settings.use_backface_culling = False
    m.use_instancing = instancing
    return m

mesh_inst = mesh
mesh_inst.materials.append(material('inst', True))
mesh_reg = mesh.copy()
mesh_reg.materials.clear()
mesh_reg.materials.append(material('reg', False))

y_inst, y_reg = (0.0, 4.0) if caso == 'inst_perto' else (4.0, 0.0)
for nome, me, y, x, cor in (('A_inst', mesh_inst, y_inst, -0.6, (1, 0, 0, 1)),
                            ('B_reg', mesh_reg, y_reg, 0.6, (0, 0, 1, 1))):
    ob = bpy.data.objects.new(nome, me)
    ob.location = (x, y, 0)
    ob.color = cor
    ob.scale = (1.5, 1.5, 1.5)
    scene.objects.link(ob)

sun = bpy.data.objects.new('sun', bpy.data.lamps.new('sun', 'SUN'))
scene.objects.link(sun)
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam'))
cam.data.lens = 35
cam.location = (0, -10, 0)
scene.objects.link(cam)
scene.update()
cam.rotation_euler = (Vector((0, 0, 0)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = cam
bpy.ops.wm.save_as_mainfile(filepath=saida, check_existing=False)
print('OK', saida, caso)
