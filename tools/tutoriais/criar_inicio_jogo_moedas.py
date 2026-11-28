"""Cena inicial do tutorial jogo_moedas (T1 da trilha "Meu primeiro jogo completo").

    AnastacioEngine.exe -b --factory-startup --python tools/tutoriais/criar_inicio_jogo_moedas.py -- saida.range

Parte da cena padrão: o cubo já anda com WASD (componente JogadorCelular). Ele sai apoiado no chão e a
câmera olha de cima, para o jogador e as moedas aparecerem juntos.
"""
import sys

import bpy
from mathutils import Vector

saida = sys.argv[sys.argv.index("--") + 1]
cena = bpy.context.scene
cubo = bpy.data.objects["Cube"]
cubo.location = (0, 0, 1)
camera = bpy.data.objects["Camera"]
camera.location = (0, -15, 13)
camera.rotation_euler = (Vector((0, 1, 0)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
for ob in cena.objects:
    ob.select = False
cena.objects.active = None
for area in bpy.context.screen.areas:
    if area.type == 'VIEW_3D':
        area.spaces.active.region_3d.view_perspective = 'CAMERA'
# --moeda: ponto de partida do T2 (jogo_pontos), com o resultado do T1 e uma moeda só.
if "--moeda" in sys.argv:
    cubo.select = True
    cena.objects.active = cubo
    bpy.ops.object.game_property_new()
    cubo.game.properties[-1].name = "jogador"
    cubo.select = False
    bpy.ops.mesh.primitive_cylinder_add(location=(0, 0, 0))
    moeda = cena.objects.active
    moeda.name = "Moeda"
    moeda.scale = (0.6, 0.6, 0.12)
    moeda.rotation_euler.x = 1.5708
    moeda.location = (0, 5, 1)
    jogo = moeda.game
    jogo.physics_type = 'SENSOR'
    bpy.ops.logic.sensor_add(type='COLLISION')
    jogo.sensors[-1].property = "jogador"
    bpy.ops.logic.controller_add(type='LOGIC_AND')
    bpy.ops.logic.actuator_add(type='EDIT_OBJECT')
    jogo.actuators[-1].mode = 'ENDOBJECT'
    jogo.sensors[-1].link(jogo.controllers[-1])
    jogo.actuators[-1].link(jogo.controllers[-1])
    moeda.select = False
    cena.objects.active = None
# A área de baixo sai em Timeline: o tutorial pede para trocar para Logic Editor.
min(bpy.context.screen.areas, key=lambda a: (a.y, a.x)).type = 'LOGIC_EDITOR' if "--moeda" in sys.argv else 'TIMELINE'
bpy.ops.wm.save_as_mainfile(filepath=saida)
