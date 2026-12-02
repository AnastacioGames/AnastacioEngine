"""Draw Call Debugger: logic.setDrawDebugger / getDrawCalls listam os draws do passe principal
com tempo de GPU, o limite pula os de indice >= N e acha a esfera pesada posta de proposito."""

CENA = '''
import bpy
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
def mat(nome):
    return bpy.data.materials.new(nome)
for i in range(5):
    bpy.ops.mesh.primitive_cube_add(location=(i * 3 - 6, 0, 1))
    bpy.context.object.name = 'Cubo%d' % i
    bpy.context.object.data.materials.append(mat('Mat%d' % i))
bpy.ops.mesh.primitive_uv_sphere_add(segments=500, ring_count=500, size=4, location=(0, 4, 3))
bpy.context.object.name = 'Pesada'
bpy.context.object.data.materials.append(mat('MatPesada'))
lamp = bpy.data.lamps.new('Sol', 'SUN')
sol = bpy.data.objects.new('Sol', lamp)
bpy.context.scene.objects.link(sol)
sol.rotation_euler = (0.7, 0, 0.5)
bpy.ops.object.camera_add(location=(0, -25, 10), rotation=(1.25, 0, 0))
bpy.context.scene.camera = bpy.context.object
'''

LER = '''
resultado = {'draws': logic.getDrawCalls(), 'main': logic.getRenderStats()['drawCallsMain']}
'''


def testar(t):
    j = t.jogo(t.gerar(CENA, nome='draw_debugger'))
    j.esperar(frames=10)
    assert j.py(codigo=LER)['draws'] == [], 'desligado nao lista nada'
    j.py(codigo='logic.setDrawDebugger(True)')
    j.esperar(frames=15)
    todos = j.py(codigo=LER)
    t.nota('todos %s' % todos)
    draws = todos['draws']
    nomes = {d['object'] for d in draws}
    assert len(draws) >= 6 and any('Pesada' in n for n in nomes), draws
    assert not any(d['skipped'] for d in draws)
    if draws[0]['ms'] >= 0:
        caro = max(draws, key=lambda d: d['ms'])
        assert 'Pesada' in caro['object'], 'mais caro devia ser a esfera: %s' % draws
    j.py(codigo='logic.setDrawDebugger(True, 2)')
    j.esperar(frames=15)
    dois = j.py(codigo=LER)
    t.nota('limite 2 %s' % dois)
    assert [d['skipped'] for d in dois['draws']] == [False] * 2 + [True] * (len(draws) - 2), dois
    assert dois['main'] == todos['main'] - (len(draws) - 2), (todos['main'], dois['main'])
    j.py(codigo='logic.setDrawDebugger(False)')
    j.esperar(frames=5)
    fim = j.py(codigo=LER)
    assert fim['draws'] == [] and fim['main'] == todos['main'], fim
    j.fechar()
