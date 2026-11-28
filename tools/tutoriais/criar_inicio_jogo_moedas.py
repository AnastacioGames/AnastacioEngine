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
# A área de baixo sai em Timeline: o tutorial pede para trocar para Logic Editor.
min(bpy.context.screen.areas, key=lambda a: (a.y, a.x)).type = 'TIMELINE'
bpy.ops.wm.save_as_mainfile(filepath=saida)
