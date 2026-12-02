"""Sonda: LOD nativo troca a malha de um cubo conforme a distância da câmera?"""

CENA = '''
import bpy
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.ops.mesh.primitive_cube_add(location=(0, 0, 0))
cubo = bpy.context.object
cubo.name = 'Cubo'
bpy.ops.mesh.primitive_uv_sphere_add(location=(0, 0, 0))
esf = bpy.context.object
esf.name = 'Esf'
esf.layers = [k == 19 for k in range(20)]
raiz = bpy.data.objects.new('Raiz', None)
bpy.context.scene.objects.link(raiz)
cubo.parent = raiz
esf.hide_render = True
esf.game.physics_type = 'NO_COLLISION'
cubo.game.physics_type = 'NO_COLLISION'
for k in range(16):
    c = cubo if k == 0 else cubo.copy()
    if k:
        bpy.context.scene.objects.link(c)
        c.location = (k * 3.0 - 24.0, 0, 0)
        c.parent = raiz
    bpy.context.scene.objects.active = c
    bpy.ops.object.lod_add()
    nivel = c.lod_levels[len(c.lod_levels) - 1]
    nivel.object = esf
    nivel.use_mesh = True
    nivel.distance = 20.0
bpy.ops.object.camera_add(location=(0, -40, 0), rotation=(1.5708, 0, 0))
bpy.context.scene.camera = bpy.context.object
'''

LER = '''
c = [o for o in logic.getCurrentScene().objects if o.name == 'Cubo'][0]
resultado = (c.meshes[0].name, [l.mesh.name for l in c.lodManager.levels])
'''


def testar(t):
    j = t.jogo(t.gerar(CENA, nome='lod_basico'))
    j.esperar(frames=30)
    r = j.py(codigo=LER)
    j.fechar()
    t.nota('lod basico %s' % (r,))
    assert 'Sphere' in r[0] or 'Esf' in r[0], r
