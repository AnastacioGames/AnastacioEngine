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
    # Vértices e polígonos obtidos antes de mesh.destruct(): exceção, não memória liberada.
    mortos = j.py(codigo="""
m = cena().objects['Cube'].meshes[0]
v = m.getVertex(0, 0); p = m.getPolygon(0); uvs = v.uvs; pv = p.vertices
m.destruct()
mortos = []
for nome, usar in (('UV', lambda: v.UV), ('XYZ', lambda: v.XYZ), ('getXYZ', lambda: v.getXYZ()),
                   ('uvs', lambda: uvs[0]), ('poly', lambda: p.material_id), ('metodo', lambda: p.getNumVertex()),
                   ('vertices', lambda: pv[0])):
    try:
        usar()
    except (SystemError, RuntimeError):
        mortos.append(nome)
resultado = mortos
""")
    assert len(mortos) == 7, mortos
    j.esperar(frames=5)
    # Um milhão de amostras/passos por pixel travava o desenho: agora fica limitado; NaN é recusado.
    nans = j.py(codigo="""
f = cena().filterManager
f.changeSSAOValues(True, 1000000, 1.0, 1.0, 1.0)
f.changeLightScatterValues(True, 1000000, 0.15, 0.75, 0.2)
f.changeSSRValues(True, 1000000, 0.1, 10.0)
nans = 0
for usar in (f.changeSSAOValues, f.changeLightScatterValues, f.changeSSRValues):
    try:
        usar(True, float('nan'), 1.0, 1.0)
    except ValueError:
        nans += 1
resultado = nans
""")
    assert nans == 3, nans
    j.esperar(frames=5)
