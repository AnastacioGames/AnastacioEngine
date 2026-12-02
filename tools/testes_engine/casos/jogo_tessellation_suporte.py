"""Deteccao de Tessellation (GL 4.0): getRenderStats()['tessellationSupported'] e 0 ou 1.
Primeiro passo do prototipo; nao ha shader de tessellation ainda."""

CENA = '''
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.ops.mesh.primitive_plane_add(location=(0, 0, 0))
bpy.ops.object.camera_add(location=(0, 0, 8))
bpy.context.scene.camera = bpy.context.object
'''


def testar(t):
    j = t.jogo(t.gerar(CENA))
    j.esperar(frames=5)
    r = j.py(codigo="resultado = logic.getRenderStats().get('tessellationSupported')")
    j.fechar()
    t.nota('tessellationSupported = %s' % r)
    assert r in (0, 1), r
