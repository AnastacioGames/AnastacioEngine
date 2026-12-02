"""Contador de draw calls por passe: logic.getRenderStats() (drawCallsMain/Shadow/Renderer/
Collision/Other) deve somar o total e a sombra da Sun so conta quando use_shadow esta ligado."""

CENA = '''
import bpy
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.ops.mesh.primitive_plane_add(location=(0, 0, 0))
bpy.context.object.scale = (30, 30, 1)
for i in range(20):
    bpy.ops.mesh.primitive_cube_add(location=(i * 2.5 - 24, 0, 1))
lamp = bpy.data.lamps.new('Sol', 'SUN')
lamp.use_shadow = %s
lamp.shadow_frustum_size = 40
sol = bpy.data.objects.new('Sol', lamp)
bpy.context.scene.objects.link(sol)
sol.location = (0, 0, 10)
sol.rotation_euler = (0.7, 0, 0.5)
bpy.ops.object.camera_add(location=(0, -30, 12), rotation=(1.2, 0, 0))
bpy.context.scene.camera = bpy.context.object
'''

LER = '''
s = logic.getRenderStats()
resultado = {k: s[k] for k in ('drawCalls', 'drawCallsMain', 'drawCallsShadow',
             'drawCallsRenderer', 'drawCallsCollision', 'drawCallsOther')}
'''


def medir(t, sombra, nome):
    j = t.jogo(t.gerar(CENA % sombra, nome=nome))
    j.esperar(frames=15)
    r = j.py(codigo=LER)
    j.fechar()
    t.nota('%s %s' % (nome, r))
    return r


def testar(t):
    com = medir(t, 'True', 'com_sombra')
    sem = medir(t, 'False', 'sem_sombra')
    assert com['drawCallsMain'] > 0, 'Main deve ser > 0: %s' % com
    assert com['drawCallsShadow'] > 0, 'Shadow deve ser > 0 com sombra: %s' % com
    assert sem['drawCallsShadow'] == 0, 'Shadow deve ser 0 sem sombra: %s' % sem
    for r in (com, sem):
        soma = sum(r[k] for k in ('drawCallsMain', 'drawCallsShadow', 'drawCallsRenderer',
                                  'drawCallsCollision', 'drawCallsOther'))
        assert soma == r['drawCalls'], 'soma %s != total %s' % (soma, r)
