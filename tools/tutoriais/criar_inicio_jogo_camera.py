"""Cena inicial do tutorial jogo_camera (T4 da trilha "Meu primeiro jogo completo").

    AnastacioEngine.exe -b --factory-startup --python tools/tutoriais/criar_inicio_jogo_camera.py -- t3_final.range saida.range

t3_final.range é a cena do jogo_pular com todos os passos feitos (as soluções de solucoes_tutoriais.py).
Os blocos saem recolhidos, para os novos aparecerem na área baixa do Logic Bricks.
"""
import sys

import bpy

entrada, saida = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.open_mainfile(filepath=entrada)
cena = bpy.context.scene
for ob in cena.objects:
    ob.select = False
    for bloco in list(ob.game.sensors) + list(ob.game.controllers) + list(ob.game.actuators):
        bloco.show_expanded = False
cena.objects.active = None
min(bpy.context.screen.areas, key=lambda a: (a.y, a.x)).type = 'LOGIC_EDITOR'
bpy.ops.wm.save_as_mainfile(filepath=saida)
