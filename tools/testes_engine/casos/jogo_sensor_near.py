"""Sensor Near dispara quando um objeto físico entra na distância e solta depois do reset."""

CENA = '''
cube = bpy.data.objects['Cube']
cube.location = (0, 0, 0)
bpy.context.scene.objects.active = cube
bpy.ops.logic.sensor_add(type='NEAR', object=cube.name)
s = cube.game.sensors[-1]; s.name = 'Perto'; s.distance = 3.0; s.reset_distance = 4.0
bpy.ops.logic.controller_add(type='LOGIC_AND', object=cube.name)
c = cube.game.controllers[-1]; c.link(sensor=s)
bpy.ops.mesh.primitive_uv_sphere_add(location=(30, 0, 0))
alvo = bpy.context.object; alvo.name = 'Alvo'
alvo.game.physics_type = 'RIGID_BODY'
alvo.game.use_actor = True
alvo.game.use_collision_bounds = True
'''

LER = "resultado = cena().objects['Cube'].sensors['Perto'].positive"
MOVER = "o = cena().objects['Alvo']; o.worldPosition = [%s, 0, 0]; o.worldLinearVelocity = [0, 0, 0]; resultado = 1"


def testar(t):
    j = t.jogo(t.gerar(CENA))
    j.py(codigo="cena().gravity = [0, 0, 0]; resultado = 1")
    j.esperar(frames=10)
    assert not j.py(codigo=LER), 'Near positivo com o alvo longe'
    j.py(codigo=MOVER % 1.5)
    j.esperar(frames=10)
    assert j.py(codigo=LER), 'Near não disparou com o alvo a 1.5 (distância 3)'
    j.py(codigo=MOVER % 30)
    j.esperar(frames=10)
    assert not j.py(codigo=LER), 'Near não soltou com o alvo longe'
    # o dono do sensor é que se move (cache de transformação do sensor)
    j.py(codigo="o = cena().objects['Alvo']; o.worldPosition = [30, 0, 0]; c = cena().objects['Cube']; c.worldPosition = [0, 0, 0]; resultado = 1")
    j.esperar(frames=10)
    j.py(codigo="cena().objects['Cube'].worldPosition = [29, 0, 0]; resultado = 1")
    j.esperar(frames=10)
    t.nota(j.py(codigo="o=cena().objects['Alvo'].worldPosition; c=cena().objects['Cube']; resultado=str((list(o), list(c.worldPosition), c.sensors['Perto'].distance, c.sensors['Perto'].positive))"))
    assert j.py(codigo=LER), 'Near não disparou quando o dono chegou perto do alvo'
