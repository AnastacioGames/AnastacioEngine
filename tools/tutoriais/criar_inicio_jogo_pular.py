"""Cena inicial do tutorial jogo_pular (T3 da trilha "Meu primeiro jogo completo").

    AnastacioEngine.exe -b --factory-startup --python tools/tutoriais/criar_inicio_jogo_pular.py -- t2_final.range saida.range

t2_final.range é a cena do jogo_pontos com todos os passos feitos (as soluções de solucoes_tutoriais.py).
Aqui o pulo do componente sai desligado (Jump Speed 0): o aluno monta o pulo com Logic Bricks.
"""
import sys

import bpy

entrada, saida = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.open_mainfile(filepath=entrada)
cena = bpy.context.scene
cubo = cena.objects["Cube"]
cubo.game.components[0].properties["Jump Speed"].value = 0.0
# Blocos do T1/T2 recolhidos: a área do Logic Bricks é baixa e os novos precisam aparecer.
for ob in cena.objects:
    ob.select = False
    for bloco in list(ob.game.sensors) + list(ob.game.controllers) + list(ob.game.actuators):
        bloco.show_expanded = False
cena.objects.active = None
min(bpy.context.screen.areas, key=lambda a: (a.y, a.x)).type = 'LOGIC_EDITOR'
bpy.ops.wm.save_as_mainfile(filepath=saida)
