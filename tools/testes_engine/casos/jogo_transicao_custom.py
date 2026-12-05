"""Transição Custom: pelo atuador (texto apontado, salvo no arquivo) e por nome no Python."""
import time

from jogo_transicao_cena import CENA, cenas, esperar_ate, pixel

CUSTOM = CENA + """
# metade esquerda da tela azul durante o efeito: só este shader faz isso
texto = bpy.data.texts.new('meio.glsl')
texto.write('vec4 transition(vec2 uv)\\n{\\n\\treturn uv.x < 0.75 ? vec4(0.0, 0.0, 1.0, 1.0) : getToColor(uv);\\n}\\n')
bpy.data.texts.new('quebrado.glsl').write('isto nao compila')
bpy.context.screen.scene = a
camera = a.camera
a.objects.active = camera
bpy.ops.logic.sensor_add(type='DELAY', object=camera.name)
bpy.ops.logic.controller_add(type='LOGIC_AND', object=camera.name)
bpy.ops.logic.actuator_add(type='SCENE', object=camera.name)
sensor, controle, atuador = camera.game.sensors[-1], camera.game.controllers[-1], camera.game.actuators[-1]
sensor.delay = 120
atuador.mode = 'SET'
atuador.scene = b
atuador.transition = 'CUSTOM'
atuador.transition_text = texto
atuador.transition_duration = 4.0
sensor.link(controle)
atuador.link(controle)
"""


def testar(t):
    j = t.jogo(t.gerar(CUSTOM))
    for tentativa in range(200):
        if cenas(j) == ['B']:
            break
        time.sleep(0.05)
    time.sleep(1.0)
    cor = pixel(t, j, 'custom_atuador')
    assert cor[2] > 150 and cor[0] < 80 and cor[1] < 80, cor
    time.sleep(3.5)
    cor = pixel(t, j, 'custom_fim')
    assert cor[1] > 150 and cor[2] < 80, cor

    assert j.py(codigo="resultado = logic.transitionScene('A', effect='meio.glsl', duration=4.0)") is True
    inicio = time.time()
    esperar_ate(inicio, 1.5)
    cor = pixel(t, j, 'custom_python')
    assert cor[2] > 150 and cor[0] < 80, cor
    # A cena A tem o atuador com atraso: espera a troca dele para B terminar.
    esperar_ate(inicio, 8.0)
    assert cenas(j) == ['B'], cenas(j)

    # Erro de compilação troca sem efeito.
    assert j.py(codigo="resultado = logic.transitionScene('A', effect='quebrado.glsl', duration=4.0)") is True
    j.esperar(frames=6)
    cor = pixel(t, j, 'custom_quebrado')
    assert cor[0] > 150 and cor[2] < 80, cor
