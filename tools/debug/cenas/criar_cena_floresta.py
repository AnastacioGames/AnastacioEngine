"""Floresta de teste: muitas arvores iguais (malha compartilhada), para ver se o custo por frame
vem da CPU (por objeto) ou da geometria.

    AnastacioEngine.exe -b --factory-startup --python criar_cena_floresta.py -- saida.range N MODO BATCH log.txt
MODO:  full  = arvore com tronco e copa (~500 triangulos)
       plano = so um quadrado por arvore (2 triangulos), o minimo que um impostor desenharia
BATCH: nada | auto (Auto Static Batch da cena) | inst (Geometry Instancing no material)

O jogo grava em log.txt o tempo medio de frame e o perfil, e fecha sozinho depois de 10 s
(os 3 primeiros segundos sao descartados).
"""
import bpy
import random
import sys
from math import radians, sqrt
from mathutils import Vector

out, n, modo, batch, log = sys.argv[sys.argv.index('--') + 1:][:5]
n = int(n)
log = log.replace('\\', '/')

scene = bpy.context.scene
for ob in list(scene.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
scene.render.engine = 'BLENDER_GAME'


def material(nome, cor):
    m = bpy.data.materials.new(nome)
    m.diffuse_color = cor
    if batch == 'inst':
        m.use_instancing = True
    return m


verde = material("Copa", (0.05, 0.35, 0.08))
chao_mat = bpy.data.materials.new("Chao")
chao_mat.diffuse_color = (0.55, 0.45, 0.25)

if modo == 'plano':
    me = bpy.data.meshes.new("Arvore")
    me.from_pydata([(-1, 0, 0), (1, 0, 0), (1, 0, 4), (-1, 0, 4)], [], [(0, 1, 2, 3)])
    me.materials.append(verde)
    me.update()
else:
    bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=0.2, depth=1.5, location=(0, 0, 0.75))
    tronco = bpy.context.object
    tronco.data.materials.append(material("Tronco", (0.25, 0.12, 0.04)))
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, size=1.2, location=(0, 0, 2.6))
    copa = bpy.context.object
    copa.data.materials.append(verde)
    tronco.select = True
    copa.select = True
    scene.objects.active = tronco
    bpy.ops.object.join()
    scene.cursor_location = (0, 0, 0)
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    me = tronco.data
    bpy.data.objects.remove(tronco, do_unlink=True)

random.seed(1)
lado = int(sqrt(n - 1)) + 1
passo = 4.0
meio = lado * passo / 2
for i in range(n):
    ob = bpy.data.objects.new("Arv%05d" % i, me)
    ob.location = ((i % lado) * passo - meio + random.uniform(-1, 1),
                   (i // lado) * passo + random.uniform(-1, 1), 0)
    ob.scale = (random.uniform(0.8, 1.2),) * 3
    ob.game.physics_type = 'NO_COLLISION'
    scene.objects.link(ob)

bpy.ops.mesh.primitive_plane_add(radius=meio + 20, location=(0, meio, 0))
bpy.context.object.data.materials.append(chao_mat)

bpy.ops.object.lamp_add(type='SUN', location=(0, 0, 50), rotation=(radians(40), radians(25), 0))

# Camera alta, atras da primeira fileira, olhando a floresta inteira.
cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
scene.objects.link(cam)
cam.location = (0, -meio * 0.9, meio * 0.9)
cam.rotation_euler = (Vector((0, meio * 0.8, 0)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
cam.data.lens = 18
cam.data.clip_end = meio * 8
scene.camera = cam

gs = scene.game_settings
gs.use_frame_rate = False
gs.vsync = 'OFF'
gs.use_auto_static_batch = (batch == 'auto')
gs.resolution_x, gs.resolution_y = 1280, 720

MEDIDOR = r'''import bge, time
LOG = %r
s = {}

def tick(cont):
    if not s:
        s.update(start=time.perf_counter(), n=0, t0=None, prof={}, draws=0)
        # um frame por desenho; o sensor roda na frequencia da logica, nao serve para contar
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
    if t >= 10.0:
        c = s["n"]
        with open(LOG, "w") as f:
            f.write("frame_ms=%%.3f frames=%%d objetos=%%d drawCalls=%%.0f\n" %% (
                (now - s["t0"]) * 1000 / c, c, len(bge.logic.getCurrentScene().objects), s["draws"] / c))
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
print("CENA OK", out, n, modo, batch, "tris/arvore", sum(len(p.vertices) - 2 for p in me.polygons))
