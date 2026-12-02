"""Grass estático: object.grass_build cria uma malha por célula com material foliage (grama)
e o jogo abre e desenha. Confere células, lâminas e draw calls limitados pelas células."""

CENA = '''
import bpy
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.ops.mesh.primitive_plane_add(location=(0, 0, 0))
chao = bpy.context.object
chao.scale = (20, 20, 1)
bpy.ops.object.transform_apply(scale=True)
bpy.context.scene.objects.active = chao
r = bpy.ops.object.grass_build(density=10.0, cell_size=16.0, seed=3)
print('GRASS', r)
lamp = bpy.data.lamps.new('Sol', 'SUN')
sol = bpy.data.objects.new('Sol', lamp)
bpy.context.scene.objects.link(sol)
sol.rotation_euler = (0.7, 0, 0.5)
bpy.ops.object.camera_add(location=(0, -12, 6), rotation=(1.2, 0, 0))
bpy.context.scene.camera = bpy.context.object
'''

ESCONDE = '''
for o in logic.getCurrentScene().objects:
    if o.name == 'Plane':
        o.visible = False
'''

LER = '''
s = logic.getRenderStats()
cel = [o for o in logic.getCurrentScene().objects if o.name.startswith('Grass_') and '_LOD' not in o.name]
resultado = {'celulas': len(cel), 'drawCalls': s['drawCalls'], 'main': s['drawCallsMain']}
'''


def testar(t):
    j = t.jogo(t.gerar(CENA, nome='grass'))
    j.esperar(frames=15)
    j.py(codigo=ESCONDE)
    j.esperar(frames=5)
    r = j.py(codigo=LER)
    j.fechar()
    t.nota('grass %s' % (r,))
    # plano 40x40 m de -20 a 20 com células de 16 m => índices -2..1 = 4x4 = 16 células
    assert r['celulas'] == 16, r
    # o Auto Static Batch agrupa as células; no máximo uma chamada por célula + chão
    # com o ch�o escondido sobram s� as c�lulas: precisam estar sendo desenhadas (antes, hide_render
    # deixava a grama invis�vel e o teste passava com s� o ch�o)
    assert 1 <= r['main'] <= r['celulas'], r
