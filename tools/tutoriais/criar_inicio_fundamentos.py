"""Cenas iniciais dos tutoriais som_evento, criar_objetos e animar_porta.

    AnastacioEngine.exe -b --factory-startup --python tools/tutoriais/criar_inicio_fundamentos.py -- som|bola|porta saida.range

Parte da cena padrão: o cubo sai sem o componente (o aluno dá a lógica) e a 3D View olha pela câmera.
  som   o som "pulo" já vem no arquivo (empacotado), para escolher no actuator Sound.
  bola  a esfera "Bola" (Rigid Body) fica na camada 2, que não aparece: o Add Object cria cópias dela.
"""
import os
import sys

import bpy

tipo, saida = sys.argv[sys.argv.index("--") + 1:]
cena = bpy.context.scene
cubo = bpy.data.objects["Cube"]
cubo.location = (0, 0, 1)
for ob in cena.objects:
    ob.select = False
cubo.select = True
cena.objects.active = cubo
while len(cubo.game.components):
    bpy.ops.logic.python_component_remove(index=0)
texto = bpy.data.texts.get("03_jogador_celular.py")
if texto is not None:
    bpy.data.texts.remove(texto)

if tipo == "porta":
    cubo.game.physics_type = 'STATIC'  # a ação move o cubo sem a gravidade atrapalhar
elif tipo == "som":
    pasta = os.path.join(bpy.utils.resource_path('LOCAL'), 'datafiles', 'sounds', 'effects')
    som = bpy.data.sounds.load(os.path.join(pasta, sorted(os.listdir(pasta))[0]))
    som.name = "pulo"
    som.pack()
    som.use_fake_user = True
else:
    camadas = [i == 1 for i in range(20)]
    bpy.ops.mesh.primitive_uv_sphere_add(size=0.4, location=(0, 0, 1))
    bola = cena.objects.active
    bola.name = "Bola"
    bola.game.physics_type = 'RIGID_BODY'
    bola.layers = camadas
    cena.layers = [i == 0 for i in range(20)]
    bola.select = False
    cubo.select = True
    cena.objects.active = cubo

for area in bpy.context.screen.areas:
    if area.type == 'VIEW_3D':
        area.spaces.active.region_3d.view_perspective = 'CAMERA'
bpy.ops.wm.save_as_mainfile(filepath=saida)
