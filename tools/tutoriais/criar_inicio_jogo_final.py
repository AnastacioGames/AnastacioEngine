"""Cenas iniciais dos tutoriais jogo_buraco (T5) e jogo_vitoria (T6) da trilha "Meu primeiro jogo completo".

    AnastacioEngine.exe -b --factory-startup --python tools/tutoriais/criar_inicio_jogo_final.py -- entrada.range saida.range [--vitoria]

Para o T5, `entrada` é o jogo_camera com todos os passos feitos; para o T6, o jogo_buraco feito, com
--vitoria, que cria a cena "Vitoria" (texto e Enter para voltar ao jogo). Os blocos saem recolhidos.
"""
import sys

import bpy

args = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.open_mainfile(filepath=args[0])
cena = bpy.data.scenes["Scene"]

if "--vitoria" in args:
    nova = bpy.data.scenes.new("Vitoria")
    nova.render.engine = cena.render.engine
    nova.world = cena.world
    camera = bpy.data.objects.new("CameraVitoria", bpy.data.cameras.new("CameraVitoria"))
    camera.location = (0, -12, 0)
    camera.rotation_euler = (1.5708, 0, 0)
    nova.objects.link(camera)
    nova.camera = camera
    curva = bpy.data.curves.new("TextoVitoria", 'FONT')
    curva.body = "Você venceu!\nEnter: jogar de novo"
    curva.align_x = 'CENTER'
    curva.size = 1.0
    texto = bpy.data.objects.new("TextoVitoria", curva)
    texto.rotation_euler = (1.5708, 0, 0)
    material = bpy.data.materials.new("Ouro")
    material.diffuse_color = (1.0, 0.75, 0.1)
    material.use_shadeless = True
    curva.materials.append(material)
    nova.objects.link(texto)
    bpy.context.screen.scene = nova
    nova.objects.active = camera
    bpy.ops.logic.sensor_add(type='KEYBOARD', object=camera.name)
    bpy.ops.logic.controller_add(type='LOGIC_AND', object=camera.name)
    bpy.ops.logic.actuator_add(type='SCENE', object=camera.name)
    logica = camera.game
    logica.sensors[-1].key = 'RET'
    atuador = logica.actuators[-1]
    atuador.mode = 'SET'
    atuador.scene = cena
    logica.sensors[-1].link(logica.controllers[-1])
    atuador.link(logica.controllers[-1])
    bpy.context.screen.scene = cena

for ob in bpy.data.objects:
    for bloco in list(ob.game.sensors) + list(ob.game.controllers) + list(ob.game.actuators):
        bloco.show_expanded = False
for ob in cena.objects:
    ob.select = False
cena.objects.active = None
min(bpy.context.screen.areas, key=lambda a: (a.y, a.x)).type = 'LOGIC_EDITOR'
bpy.ops.wm.save_as_mainfile(filepath=args[1])
