"""Cena de teste: TAA + SSAO/SSR/SSGI com camera parada e piso rasante (auditoria do jitter).
Uso: AnastacioEngine.exe -b --factory-startup --python este.py -- saida.range taa,ssao,ssr,ssgi
Lista de efeitos ligados na ordem que quiser (vazio = '-')."""
import sys
import bpy
from mathutils import Vector

saida, lista = sys.argv[sys.argv.index('--') + 1:][:2]
ligados = set(lista.split(','))
scene = bpy.context.scene
for o in list(scene.objects):
    scene.objects.unlink(o)
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.use_shading_nodes = False
scene.game_settings.vsync = 'OFF'
scene.render.resolution_x, scene.render.resolution_y = 960, 540

def mat(nome, cor, rough=0.3):
    m = bpy.data.materials.new(nome)
    m.diffuse_color = cor
    # PBR por material (Principled): o SSGI so age nele (ver criar_cena_gi_misto.py)
    m.use_nodes = True
    tree = m.node_tree
    tree.nodes.clear()
    out = tree.nodes.new('ShaderNodeOutputMaterial')
    bsdf = tree.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Base Color'].default_value = tuple(cor) + (1.0,)
    bsdf.inputs['Roughness'].default_value = rough
    tree.links.new(bsdf.outputs[0], out.inputs['Surface'])
    return m

def adiciona(op, mt, **kw):
    op(**kw)
    ob = bpy.context.object
    ob.data.materials.append(mt)
    return ob

chao = adiciona(bpy.ops.mesh.primitive_plane_add, mat('chao', (0.8, 0.8, 0.8)), location=(0, 0, 0), radius=20)
adiciona(bpy.ops.mesh.primitive_cube_add, mat('c1', (0.9, 0.2, 0.1)), location=(-1.5, 0, 0.5)).scale = (0.5, 0.5, 0.5)
adiciona(bpy.ops.mesh.primitive_cube_add, mat('c2', (0.1, 0.4, 0.9)), location=(1.0, 1.5, 0.75)).scale = (0.75, 0.75, 0.75)
adiciona(bpy.ops.mesh.primitive_uv_sphere_add, mat('esf', (0.9, 0.9, 0.2)), location=(0, -1.5, 0.6), size=0.6)
bpy.ops.object.shade_smooth()

bpy.ops.object.lamp_add(type='SUN', location=(0, 0, 10), rotation=(0.7, 0.2, 0.6))
world = bpy.data.worlds.new('w')
world.horizon_color = (0.4, 0.45, 0.55)
world.zenith_color = (0.2, 0.3, 0.5)
world.mist_settings.use_mist = False
scene.world = world

fx = scene.scenefx_settings
fx.quality_preset = 'MEDIUM'
for nome in ('use_bloom', 'use_fxaa', 'use_tonemap', 'use_dof', 'use_lightscattering'):
    if hasattr(fx, nome):
        setattr(fx, nome, False)
fx.use_ssao = 'ssao' in ligados
fx.use_ssr = 'ssr' in ligados
fx.use_taa = 'taa' in ligados
scene.ae_ssgi_use = 'ssgi' in ligados
if 'ssgi' in ligados:
    scene.ae_ssgi_strength = 3.0
    scene.ae_ssgi_rays, scene.ae_ssgi_steps = 8, 16
    scene.ae_ssgi_radius = 4.0

# camera baixa: o piso fica quase rasante
alvo = Vector((0, 0, 0.4))
bpy.ops.object.camera_add(location=(0, 8, 1.2))
cam = bpy.context.object
cam.data.lens = 35
cam.rotation_euler = (alvo - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = cam
bpy.ops.wm.save_as_mainfile(filepath=saida, check_existing=False)
print('OK', saida, sorted(ligados))
