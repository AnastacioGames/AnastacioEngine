"""Atuador Scene com Transition: Fade azul entre a cena vermelha e a verde."""
import os
import sys
import time

sys.path.insert(0, os.path.dirname(__file__))

from jogo_transicao_cena import cenas, esperar_ate, pixel

CENA = '''
import bpy

def montar(cena, cor):
    for ob in list(cena.objects):
        cena.objects.unlink(ob)
    mat = bpy.data.materials.new('Mat' + cena.name)
    mat.use_shadeless = True
    mat.diffuse_color = cor
    malha = bpy.data.meshes.new('Plano' + cena.name)
    malha.from_pydata([(-20, -20, 0), (20, -20, 0), (20, 20, 0), (-20, 20, 0)], [], [(0, 1, 2, 3)])
    malha.materials.append(mat)
    cena.objects.link(bpy.data.objects.new('Plano' + cena.name, malha))
    dados = bpy.data.cameras.new('Camera' + cena.name)
    camera = bpy.data.objects.new('Camera' + cena.name, dados)
    camera.location = (0, 0, 5)
    cena.objects.link(camera)
    cena.camera = camera
    cena.render.engine = 'BLENDER_GAME'

a = bpy.context.scene
a.name = 'A'
b = bpy.data.scenes.new('B')
montar(a, (1, 0, 0))
montar(b, (0, 1, 0))
montar(bpy.data.scenes.new('C'), (0, 0, 1))

cam = a.objects['CameraA']
bpy.context.screen.scene = a
a.objects.active = cam
cam.select = True
bpy.ops.object.game_property_new(type='INT', name='ir')
bpy.ops.logic.sensor_add(type='PROPERTY', object=cam.name)
bpy.ops.logic.controller_add(type='LOGIC_AND', object=cam.name)
bpy.ops.logic.actuator_add(type='SCENE', object=cam.name)
sensor, cont, act = cam.game.sensors[-1], cam.game.controllers[-1], cam.game.actuators[-1]
sensor.property = 'ir'
sensor.value = '1'
act.mode = 'SET'
act.scene = b
assert act.transition == 'NONE'
act.transition = 'FADE'
assert act.transition_duration == 1.0
act.transition_duration = 4.0
act.transition_color = (0, 0, 1)
sensor.link(cont)
act.link(cont)
'''


def testar(t):
    j = t.jogo(t.gerar(CENA))
    j.esperar(frames=15)
    j.py(codigo="logic.getCurrentScene().objects['CameraA']['ir'] = 1")
    inicio = time.time()
    esperar_ate(inicio, 2.0)
    cor = pixel(t, j, 'meio')
    assert cor[2] > 150 and cor[0] < 80 and cor[1] < 80, 'no meio do fade, a cor escolhida: %s' % (cor,)
    esperar_ate(inicio, 4.6)
    cor = pixel(t, j, 'fim')
    assert cor[1] > 150 and cor[0] < 80 and cor[2] < 80, cor
    assert cenas(j) == ['B'], cenas(j)
