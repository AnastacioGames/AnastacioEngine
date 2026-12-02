"""Grass com LOD por célula: lod_distance liga níveis nativos (todas as lâminas, 1 de 3, vazia).
A troca de malha acontece só no desenho, então medimos pelo desenho: com LOD as células além de
Fade Distance saem (menos draw calls e menos vértices) em relação à mesma cena sem LOD."""

CENA = '''
import bpy
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.ops.mesh.primitive_plane_add(location=(0, 0, 0))
chao = bpy.context.object
chao.scale = (20, 20, 1)
bpy.ops.object.transform_apply(scale=True)
bpy.context.scene.objects.active = chao
bpy.ops.object.grass_build(density=10.0, cell_size=16.0, seed=3, distance=105.0, lod_distance=%(lod)s)
lamp = bpy.data.lamps.new('Sol', 'SUN')
sol = bpy.data.objects.new('Sol', lamp)
bpy.context.scene.objects.link(sol)
sol.rotation_euler = (0.7, 0, 0.5)
bpy.ops.object.camera_add(location=(0, 0, 100), rotation=(0, 0, 0))
bpy.context.object.data.clip_end = 400.0
bpy.context.scene.camera = bpy.context.object
'''

ESCONDE = '''
for o in logic.getCurrentScene().objects:
    if o.name == 'Plane':
        o.visible = False
'''

LER = '''
s = logic.getRenderStats()
resultado = {k: s[k] for k in ('drawCalls', 'drawCallsMain') if k in s}
sc = logic.getCurrentScene()
resultado['objs'] = len(sc.objects)
resultado['lod'] = len([o for o in sc.objects if o.lodManager])
resultado['cull'] = (s['cullingTotal'], s['cullingVisible'])
'''


def medir(t, lod, nome):
    j = t.jogo(t.gerar(CENA % {'lod': lod}, nome=nome))
    j.esperar(frames=40)
    j.py(codigo=ESCONDE)
    j.esperar(frames=6)
    r = j.py(codigo=LER)
    j.tela(arquivo=str(t.pasta / ('%s.png' % nome)))
    j.fechar()
    return r


def testar(t):
    sem = medir(t, '0.0', 'grass_sem_lod')
    com = medir(t, '102.0', 'grass_com_lod')
    t.nota('sem LOD %s | com LOD %s' % (sem, com))
    # c�mera 100 m acima do centro v� as 16 c�lulas: 4 a 100,6 m (malha cheia), 8 a 103,2 m (LOD1, lod 102 m) e
    # 4 a 105,6 m (invis�veis, Fade Distance 105 m): 16 draws sem LOD, 12 com LOD
    assert com['lod'] == 16, com
    assert sem['drawCallsMain'] == 16, sem
    assert com['drawCallsMain'] <= sem['drawCallsMain'] - 4, (sem, com)
