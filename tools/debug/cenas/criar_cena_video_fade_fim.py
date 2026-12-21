# -*- coding: utf-8 -*-
"""Cena do bug do Video Player: Fade Out some quando o sensor Finished remove a cena do video.

AnastacioEngine.exe -b --factory-startup --python criar_cena_video_fade_fim.py -- PASTA
PASTA precisa ter o teste.mp4; grava PASTA/video_fade_fim.range.
Cena Main (plano vermelho) adiciona a cena Screen_In por cima; Screen_In tem a camera com o
Video Player em tela cheia (Autoplay desligado, Fade In/Out 0.5): Always -> Video Play e
sensor Actuator Finished -> Scene Remove Screen_In.
"""
import os
import sys

import bpy

folder = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
bpy.ops.wm.read_factory_settings(use_empty=False)
main = bpy.context.scene
main.name = "Main"
for ob in list(main.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
main.render.engine = 'BLENDER_GAME'
main.render.resolution_x, main.render.resolution_y = 960, 540
main.game_settings.resolution_x, main.game_settings.resolution_y = 960, 540
main.world = main.world or bpy.data.worlds.new("World")
main.world.horizon_color = (0.05, 0.05, 0.05)


def shadeless(name, color):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = color
    mat.use_shadeless = True
    return mat


def chain(ob, sensor_type, name):
    bpy.ops.logic.sensor_add(type=sensor_type, name=name, object=ob.name)
    bpy.ops.logic.controller_add(type='LOGIC_AND', name=name, object=ob.name)
    sensor, controller = ob.game.sensors[-1], ob.game.controllers[-1]
    sensor.link(controller)
    return sensor, controller


def actuator(ob, controller, kind, name):
    bpy.ops.logic.actuator_add(type=kind, name=name, object=ob.name)
    act = ob.game.actuators[-1]
    act.link(controller)
    return act


def camera(scene):
    bpy.ops.object.camera_add(location=(0, -5, 0), rotation=(1.5707963, 0, 0))
    cam = bpy.context.object
    scene.camera = cam
    return cam


# --- Screen_In: camera com o Video Player ------------------------------------
screen = bpy.data.scenes.new("Screen_In")
screen.render.engine = 'BLENDER_GAME'
screen.world = main.world
bpy.context.window.screen.scene = screen
cam = camera(screen)
cam.name = "Camera.001"
bpy.context.scene.objects.active = cam
cam.select = True
assert 'FINISHED' in bpy.ops.object.video_player_add()
props = next(c for c in cam.game.components if c.name == "VideoPlayer").properties
props["File"].value = "//teste.mp4"
props["Fullscreen"].value = True
props["Autoplay"].value = False
props["Loop"].value = False
props["Skippable"].value = False
props["Fade"].value = 0.5
props["Fade Out"].value = 0.5
sensor, controller = chain(cam, 'ALWAYS', "Inicio")
actuator(cam, controller, 'VIDEO', "Video").mode = 'PLAY'
sensor, controller = chain(cam, 'ACTUATOR', "Fim")
sensor.actuator = "Video"
sensor.mode = 'FINISHED'
act = actuator(cam, controller, 'SCENE', "Remover")
act.mode = 'REMOVE'
act.scene = screen

# --- Main: plano vermelho que adiciona Screen_In ------------------------------
bpy.context.window.screen.scene = main
cam_main = camera(main)
bpy.ops.mesh.primitive_plane_add(location=(0, 0, 0), rotation=(1.5707963, 0, 0))
plane = bpy.context.object
plane.scale = (4, 4, 4)
plane.data.materials.append(shadeless("Vermelho", (0.9, 0.1, 0.1)))
sensor, controller = chain(cam_main, 'ALWAYS', "Overlay")
act = actuator(cam_main, controller, 'SCENE', "Add")
act.mode = 'ADDFRONT'
act.scene = screen

dest = os.path.join(folder, "video_fade_fim.range")
bpy.ops.wm.save_as_mainfile(filepath=dest)
print("SALVO", dest)
