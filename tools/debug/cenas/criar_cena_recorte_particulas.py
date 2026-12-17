r"""Cena de teste: recorte do sprite das particulas GPU (RAS_ParticleBuffer::RebuildShape).

Tres emissores densos e grandes na frente da camera, com muitos sprites sobrepostos (overdraw):
    textura  - look padrao com textura de nuvem irregular, flipbook 2x2 (contorno justo da textura)
    redondo  - look padrao sem textura (octogono em volta do disco)
    fumaca   - look Smoke (octogono em volta do disco)

    AnastacioEngine -b --factory-startup --python criar_cena_recorte_particulas.py -- saida.range log.txt textura|redondo|fumaca

No jogo, ANASTACIO_PARTICLE_TRIM=0 desenha o quad inteiro (para comparar). O jogo grava em log.txt
(ou $MEDIR_LOG) frame_ms medio e o perfil, medidos de 3 s a 13 s, e fecha sozinho.
"""
import bpy
import math
import os
import random
import sys
from mathutils import Vector

args = sys.argv[sys.argv.index('--') + 1:]
saida, log, modo = args[0], args[1].replace('\\', '/'), args[2]
pasta = os.path.dirname(os.path.abspath(saida))
random.seed(7)

scene = bpy.context.scene
for ob in list(scene.objects):
    scene.objects.unlink(ob)
scene.render.engine = 'BLENDER_GAME'
gs = scene.game_settings
gs.use_frame_rate = False
gs.vsync = 'OFF'
gs.resolution_x, gs.resolution_y = 1280, 720
world = scene.world or bpy.data.worlds.new('World')
scene.world = world
world.horizon_color = (0.5, 0.6, 0.75)
world.mist_settings.use_mist = False

if modo == 'textura':
    # 2x2 quadros de 128 px, cada um uma nuvem de bolhas que ocupa so parte do quadro
    COLS = ROWS = 2
    CEL = 128
    W, H = COLS * CEL, ROWS * CEL
    px = [0.0] * (W * H * 4)
    for f in range(COLS * ROWS):
        ox, oy = (f % COLS) * CEL, (f // COLS) * CEL
        bolhas = [(CEL / 2 + random.uniform(-22, 22), CEL / 2 + random.uniform(-14, 14), random.uniform(12, 24))
                  for _ in range(7)]
        for y in range(CEL):
            for x in range(CEL):
                a = 0.0
                for bx, by, br in bolhas:
                    a = max(a, min(1.0, (br - math.hypot(x + 0.5 - bx, y + 0.5 - by)) / 6.0))
                if a > 0.0:
                    i = ((oy + y) * W + ox + x) * 4
                    px[i:i + 4] = [0.9, 0.9, 0.92, a * 0.6]
    img = bpy.data.images.new('nuvem_atlas', W, H, alpha=True)
    img.pixels = px
    img.filepath_raw = os.path.join(pasta, 'nuvem_atlas.png')
    img.file_format = 'PNG'
    img.save()

# chao de referencia
chao_me = bpy.data.meshes.new('chao')
chao_me.from_pydata([(-30, -30, 0), (30, -30, 0), (30, 30, 0), (-30, 30, 0)], [], [(0, 1, 2, 3)])
scene.objects.link(bpy.data.objects.new('chao', chao_me))

cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
scene.objects.link(cam)
cam.data.lens = 28
cam.location = (0, -9, 2.5)
cam.rotation_euler = (Vector((0, 0, 2.5)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera = cam

for k, x in enumerate((-3.0, 0.0, 3.0)):
    ob = bpy.data.objects.new('Emissor%d' % k, None)
    ob.location = (x, 0, 0)
    scene.objects.link(ob)
    ob.use_gpu_particles = True
    gp = ob.gpu_particles
    gp.particle_count = 600
    gp.lifetime = 4.0
    gp.emitter_radius = 1.0
    gp.velocity = (0.0, 0.0, 1.2)
    gp.velocity_randomness = 0.5
    gp.emission_direction = (0, 0, 1)  # sem direcao nenhuma particula aparece
    gp.emission_angle = 25
    gp.gravity = (0.0, 0.0, 0.0)
    gp.size = 2.5
    gp.end_size = 3.5
    gp.color = (0.9, 0.9, 0.95, 0.5)
    gp.end_color = (0.9, 0.9, 0.95, 0.3)
    gp.blend_mode = 'ALPHA'
    if modo == 'textura':
        gp.texture = '//nuvem_atlas.png'
        gp.flipbook_columns = 2
        gp.flipbook_rows = 2
        gp.flipbook_cycles = 0.0
        gp.use_flipbook_random = True
    elif modo == 'fumaca':
        gp.particle_look = 'SMOKE'

MEDIDOR = r'''import bge, os, time
LOG = os.environ.get("MEDIR_LOG") or %r
s = {}

def tick(cont):
    if not s:
        s.update(start=time.perf_counter(), n=0, t0=None, prof={})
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
    if t >= 13.0:
        c = s["n"]
        with open(LOG, "w") as f:
            f.write("frame_ms=%%.3f fps=%%.1f frames=%%d\n" %% ((now - s["t0"]) * 1000 / c, c / (now - s["t0"]), c))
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

bpy.ops.wm.save_as_mainfile(filepath=saida, check_existing=False)
print('CENA OK', saida, modo)
