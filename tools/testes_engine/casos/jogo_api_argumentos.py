"""Argumentos errados na API Python não derrubam o jogo."""

CENA = '''
cube = bpy.data.objects['Cube']
cube.game.physics_type = 'RIGID_BODY'
vazio = bpy.data.objects.new('Vazio', None)
bpy.context.scene.objects.link(vazio)
bpy.context.scene.objects.active = vazio
bpy.ops.logic.actuator_add(type='STEERING', object='Vazio')
'''


def testar(t):
    j = t.jogo(t.gerar(CENA))
    j.esperar(frames=5)
    # A própria forma física: a antiga era liberada antes de ser usada de novo.
    j.py(codigo="c = cena().objects['Cube']\nfor i in range(3):\n    c.replacePhysicsShape(c)")
    j.esperar(frames=5)
    # Slot de textura fora do intervalo ou vazio: exceção, não crash.
    erros = j.py(codigo="""
m = cena().objects['Cube'].meshes[0].materials[0]
erros = []
for slot in (-1, 0, 7, 8, 1000000):
    try:
        m.getTextureBindcode(slot)
    except ValueError:
        erros.append(slot)
resultado = erros
""")
    assert [s for s in erros if s != 0] == [-1, 7, 8, 1000000], erros  # o slot 0 pode ter textura
    j.esperar(frames=5)
    # None limpa a navmesh do atuador de steering (derrubava o jogo).
    assert j.py(codigo="""
a = cena().objects['Vazio'].actuators[0]
a.navmesh = None
resultado = a.navmesh is None
""")
    j.esperar(frames=5)
