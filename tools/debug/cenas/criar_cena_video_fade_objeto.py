# -*- coding: utf-8 -*-
"""Video Player On Material com Fade In/Out (alfa de object.color). Uso:
AnastacioEngine.exe -b --factory-startup --python criar_cena_video_fade_objeto.py -- PASTA
PASTA precisa ter o teste.mp4; grava PASTA/video_fade_objeto.range."""
import math, os, sys
import bpy

folder = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
bpy.ops.wm.read_factory_settings(use_empty=False)
scn = bpy.context.scene
for ob in list(scn.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
scn.render.engine = 'BLENDER_GAME'
scn.game_settings.resolution_x, scn.game_settings.resolution_y = 960, 540
scn.world = scn.world or bpy.data.worlds.new("W")
scn.world.horizon_color = (0.05, 0.05, 0.05)
bpy.ops.object.camera_add(location=(0, -6, 0), rotation=(math.radians(90), 0, 0))
scn.camera = bpy.context.object

def plano(nome, z_y, escala):
    bpy.ops.mesh.primitive_plane_add(location=(0, z_y, 0), rotation=(math.radians(90), 0, 0))
    ob = bpy.context.object; ob.name = nome; ob.scale = escala
    return ob

fundo = plano("Fundo", 1.0, (6, 6, 6))
m = bpy.data.materials.new("Vermelho"); m.diffuse_color = (0.9, 0.1, 0.1); m.use_shadeless = True
fundo.data.materials.append(m)
tela = plano("Tela", 0.0, (1.6, 0.9, 1))
mat = bpy.data.materials.new("Tela"); mat.use_shadeless = True
mat.use_object_color = True
mat.use_transparency = True; mat.transparency_method = 'Z_TRANSPARENCY'; mat.alpha = 1.0
tex = bpy.data.textures.new("Tela", 'IMAGE'); tex.image = bpy.data.images.new("ph", 16, 16)
slot = mat.texture_slots.add(); slot.texture = tex; slot.texture_coords = 'UV'
tela.data.materials.append(mat)
scn.objects.active = tela; tela.select = True
ov = bpy.context.copy(); ov.update(object=tela, active_object=tela)
bpy.ops.logic.python_component_register(ov, component_name="anastacio_video.VideoPlayer")
comp = next(c for c in tela.game.components if c.module == "anastacio_video")
comp.properties["File"].value = "//teste.mp4"
comp.properties["Material"].value = "Tela"
comp.properties["Loop"].value = False
comp.properties["Fade"].value = 0.5
comp.properties["Fade Out"].value = 0.5
dest = os.path.join(folder, "video_fade_objeto.range")
bpy.ops.wm.save_as_mainfile(filepath=dest)
print("SALVO", dest)
