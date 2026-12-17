r"""Cena de teste: recorte automatico do impostor de LOD (Scene.lod_impostor_trim, anastacio_impostor_trim.py).

Uma arvore de copa irregular (tronco + esferas) ganha um nivel de LOD Billboard + Multi-Angle Atlas
(8 vistas, 256 px). O bake e feito pelo proprio botao (object.bake_lod_impostor), com o recorte ligado
ou desligado. A arvore e copiada em grade e a camera fica longe o bastante para todas virarem impostor,
com os quadros se sobrepondo na tela.

    AnastacioEngine -b --factory-startup --python criar_cena_impostor_recorte.py -- saida.range log.txt 1|0|4|8|16 [arvores=400]

1 = recorte com contorno justo (padrao), 4/8/16 = recorte em grade, 0 = quad inteiro. O bake grava saida_dir/Arvore_impostor.png; a imagem e empacotada.
O jogo grava em log.txt (ou em $MEDIR_LOG) frame_ms medio e o perfil, e fecha sozinho depois de 13 s
(os 3 primeiros descartados). SOMBRA=1 no ambiente liga a sombra do sol (2048 px). O console do bake imprime as faces do quad do impostor.
"""
import bpy
import os
import random
import sys
from math import radians, sqrt
from mathutils import Vector

args = sys.argv[sys.argv.index('--') + 1:]
out, log, modo = args[0], args[1].replace('\\', '/'), args[2]
trim = modo != '0'
n = int(args[3]) if len(args) > 3 else 400

scene = bpy.context.scene
for ob in list(scene.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.use_shading_nodes = False
world = bpy.data.worlds.new('Ceu')
world.horizon_color = (0.55, 0.7, 0.9)
world.mist_settings.use_mist = False
scene.world = world
random.seed(3)


def material(nome, cor):
    m = bpy.data.materials.new(nome)
    m.diffuse_color = cor
    m.specular_intensity = 0.05
    return m


# arvore de copa irregular: tronco e algumas esferas espalhadas (silhueta com vaos)
bpy.ops.mesh.primitive_cylinder_add(vertices=10, radius=0.15, depth=2.4, location=(0, 0, 1.2))
tree = bpy.context.object
tree.data.materials.append(material('Tronco', (0.3, 0.17, 0.07)))
copa = material('Copa', (0.08, 0.4, 0.1))
partes = [tree]
for _ in range(7):
    p = Vector((random.uniform(-1.1, 1.1), random.uniform(-1.1, 1.1), random.uniform(2.2, 3.6)))
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, size=random.uniform(0.35, 0.6), location=p)
    bpy.context.object.data.materials.append(copa)
    partes.append(bpy.context.object)
for o in scene.objects:
    o.select = o in partes
scene.objects.active = tree
bpy.ops.object.join()
scene.cursor_location = (0, 0, 0)
bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
tree.name = 'Arvore'

# quadro provisorio do nivel 1 (o bake troca por um quad proprio)
bpy.ops.mesh.primitive_plane_add(radius=1, location=(0, 0, 0))
card = bpy.context.object
card.name = 'CardProvisorio'
card.layers = [k == 5 for k in range(20)]

lamp = bpy.data.objects.new('Sol', bpy.data.lamps.new('Sol', 'SUN'))
scene.objects.link(lamp)
lamp.rotation_euler = (radians(45), radians(20), 0)
if os.environ.get('SOMBRA') == '1':
    # sol com sombra cobrindo a floresta toda (as arvores e o impostor projetam no chao)
    lamp.data.shadow_method = 'RAY_SHADOW'  # o sol do jogo usa o shadow buffer com este valor
    lamp.data.shadow_buffer_size = 2048
    lamp.data.shadow_frustum_size = 70.0
    lamp.data.shadow_buffer_clip_end = 200.0
    lamp.location = (0, 26, 40)

scene.objects.active = tree
bpy.ops.object.lod_add()
lv = tree.lod_levels[1]
lv.object = card
lv.distance = 1.0
lv.use_mesh = True
lv.use_billboard = True
lv.use_atlas = True

# o bake grava a imagem ao lado do .range: salva antes para ter a pasta
bpy.ops.wm.save_as_mainfile(filepath=out, check_existing=False)
scene.lod_impostor_bake_angles = '8'
scene.lod_impostor_bake_resolution = '256'
scene.lod_impostor_trim = trim
scene.lod_impostor_trim_grid = 'OUTLINE' if modo == '1' else (modo if trim else '8')
scene.objects.active = tree
tree.select = True
res = bpy.ops.object.bake_lod_impostor(index=1)
quad = tree.lod_levels[1].object
faces_impostor = len(quad.data.polygons)
area = sum(p.area for p in quad.data.polygons)
for img in bpy.data.images:
    if img.name.endswith('_impostor.png') and not img.packed_file:
        img.pack()
bpy.data.objects.remove(card, do_unlink=True)

lado = int(sqrt(n - 1)) + 1
passo = 2.6
for i in range(n):
    ob = tree if i == 0 else tree.copy()
    if i:
        scene.objects.link(ob)
    ob.location = ((i % lado - (lado - 1) / 2.0) * passo + random.uniform(-0.6, 0.6),
                   (i // lado) * passo + random.uniform(-0.6, 0.6), 0)
    ob.rotation_euler = (0, 0, random.uniform(0, 6.283))
    ob.game.physics_type = 'NO_COLLISION'

chao = material('Chao', (0.45, 0.38, 0.22))
bpy.ops.mesh.primitive_plane_add(radius=lado * passo, location=(0, lado * passo / 2.0, 0))
bpy.context.object.data.materials.append(chao)

cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
scene.objects.link(cam)
cam.data.type = 'PERSP'
cam.data.lens = 35
cam.data.clip_end = lado * passo * 4
cam.location = (0, -6.0, 3.0)
alvo = Vector((0, lado * passo * 0.4, 2.0))
cam.rotation_euler = (alvo - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = cam

gs = scene.game_settings
gs.use_frame_rate = False
gs.vsync = 'OFF'
gs.resolution_x, gs.resolution_y = 1280, 720

MEDIDOR = r'''import bge, os, time
LOG = os.environ.get("MEDIR_LOG") or %r
s = {}

def tick(cont):
    if not s:
        s.update(start=time.perf_counter(), n=0, t0=None, prof={}, draws=0)
        bge.logic.getCurrentScene().pre_draw.append(frame)

def frame():
    now = time.perf_counter()
    if "done" in s:
        return
    t = now - s["start"]
    if t < 3.0:
        return
    if s["t0"] is None:
        s["t0"] = now
        return
    s["n"] += 1
    for k, v in bge.logic.getProfileInfo().items():
        s["prof"][k] = s["prof"].get(k, 0.0) + v[0]
    s["draws"] += bge.logic.getRenderStats().get("drawCalls", 0)
    if t >= 13.0:
        c = s["n"]
        with open(LOG, "w") as f:
            f.write("frame_ms=%%.3f fps=%%.1f frames=%%d drawCalls=%%.0f\n" %% (
                (now - s["t0"]) * 1000 / c, c / (now - s["t0"]), c, s["draws"] / c))
            for k, v in sorted(s["prof"].items(), key=lambda i: -i[1]):
                f.write("%%s=%%.3f\n" %% (k, v / c))
        s["done"] = True
        bge.logic.endGame()
''' % log

bpy.data.texts.new('medir.py').write(MEDIDOR)
scene.objects.active = cam
bpy.ops.logic.sensor_add(type='ALWAYS', name='sempre', object=cam.name)
bpy.ops.logic.controller_add(type='PYTHON', name='py', object=cam.name)
cam.game.sensors['sempre'].use_pulse_true_level = True
ctrl = cam.game.controllers['py']
ctrl.mode = 'MODULE'
ctrl.module = 'medir.tick'
cam.game.sensors['sempre'].link(ctrl)

bpy.ops.wm.save_as_mainfile(filepath=out, check_existing=False)
print("CENA OK", out, "bake", res, "recorte", modo, "arvores", n,
      "faces do impostor", faces_impostor, "area %.2f m2" % area)
