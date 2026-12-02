"""CCD por objeto (Physics > Continuous Collision): bola pequena a 150 m/s contra parede fina atravessa sem CCD
e para na parede com CCD (ae_ccd_motion_threshold lido pelo conversor)."""

CENA = '''
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.context.scene.game_settings.physics_gravity = 0.0
bpy.ops.mesh.primitive_cube_add(location=(5, 0, 0))
w = bpy.context.object
w.name = 'Parede'
w.scale = (0.01, 5, 5)
w.game.physics_type = 'STATIC'
bpy.ops.mesh.primitive_uv_sphere_add(location=(0, 0, 0), size=0.1)
b = bpy.context.object
b.name = 'Bola'
b.game.physics_type = 'RIGID_BODY'
b.game.use_collision_bounds = True
b.game.collision_bounds_type = 'SPHERE'
b.game.mass = 1.0
%s
bpy.ops.object.camera_add(location=(2, -12, 0), rotation=(1.5707963, 0, 0))
bpy.context.scene.camera = bpy.context.object
'''

MEDIR = '''
b = cena().objects['Bola']
b.setLinearVelocity([150, 0, 0], False)
resultado = 1
'''
X = "resultado = cena().objects['Bola'].worldPosition[0]"


def correr(t, extra, nome):
    j = t.jogo(t.gerar(CENA % extra, nome=nome))
    j.esperar(frames=3)
    j.py(codigo=MEDIR)
    xs = []
    for _ in range(6):
        j.esperar(frames=10)
        xs.append(round(j.py(codigo=X), 2))
    t.nota('%s %s' % (nome, xs))
    x = xs[-1]
    j.fechar()
    return x


def testar(t):
    sem = correr(t, '', 'sem_ccd')
    com = correr(t, 'b.ae_ccd_motion_threshold = 0.05\nb.ae_ccd_swept_radius = 0.05', 'com_ccd')
    t.nota('x sem CCD=%.2f, com CCD=%.2f' % (sem, com))
    assert sem > 5.3, 'sem CCD a bola deveria atravessar a parede fina (x=%s)' % sem
    assert com < 4.9, 'com CCD a bola deveria parar na parede (x=%s)' % com
