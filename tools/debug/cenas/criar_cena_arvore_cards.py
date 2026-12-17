r"""Cena de teste: arvores feitas de cards de folha com alfa (alpha clip), para medir o ganho do
tools/trim_alpha_cards.py (recorte das areas transparentes dos cards, menos overdraw).

Cada arvore tem tronco e ~90 cards de 1,6 m com uma textura de folhas gerada aqui (256 px, cerca de
65% transparente). Todas as arvores compartilham a mesma malha. A camera fica perto, na altura das
copas, para as folhas cobrirem a tela toda: o caso em que o overdraw pesa.

Passo a passo (PowerShell, na raiz do repositorio; troque D:\temp\cards por uma pasta da sessao):

    $d = 'D:\temp\cards'; New-Item -ItemType Directory -Force $d | Out-Null
    # 1. cena original
    & .\build\bin\AnastacioEngine.exe -b --factory-startup --python .\tools\debug\cenas\criar_cena_arvore_cards.py -- "$d\original.range" "$d\original.txt"
    # 2. copia recortada (grade 8, limiar 0.5)
    & .\build\bin\AnastacioEngine.exe -b "$d\original.range" --python .\tools\trim_alpha_cards.py -- --out "$d\recortada.range" --objects Arvore000
    # 3. medir as duas (10 s cada, fecha sozinho); MEDIR_LOG escolhe o arquivo de saida
    $env:MEDIR_LOG = "$d\original.txt";  & .\build\bin\AnastacioRuntime.exe "$d\original.range"
    $env:MEDIR_LOG = "$d\recortada.txt"; & .\build\bin\AnastacioRuntime.exe "$d\recortada.range"
    Remove-Item Env:MEDIR_LOG

Argumentos: saida.range log.txt [numero_de_arvores=9] [cards_por_arvore=90]
O log traz frame_ms medio (descarta os 3 primeiros segundos), drawCalls e o perfil por categoria;
compare frame_ms entre original e recortada (no perfil, o custo de desenho pode cair em "Filters2D").

Medido em 2026-12-17 (Linux, Mesa llvmpipe, 1280x720, padrao 9 arvores x 90 cards): o recorte manteve
42% da area; frame 290-313 ms -> 192-197 ms (-35%), imagem igual (9 pixels diferentes em 921600).
Rode as duas na mesma resolucao e com a
janela do mesmo tamanho, sem outro programa pesando na GPU.
"""
import bpy
import random
import sys
from math import radians, sqrt, cos, sin, pi
from mathutils import Vector, Matrix

args = sys.argv[sys.argv.index('--') + 1:]
out, log = args[0], args[1].replace('\\', '/')
n_arvores = int(args[2]) if len(args) > 2 else 9
n_cards = int(args[3]) if len(args) > 3 else 90

scene = bpy.context.scene
for ob in list(scene.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.use_shading_nodes = False

world = bpy.data.worlds.new('Ceu')
world.horizon_color = (0.55, 0.7, 0.9)
world.mist_settings.use_mist = False
scene.world = world

random.seed(7)

# ---------------------------------------------------------------- textura de folhas

TAM = 256


def gerar_folhas():
    """Tufo de folhas elipticas no meio da imagem; o resto (bordas e vaos) fica com alfa 0."""
    px = [0.0] * (TAM * TAM * 4)
    folhas = []
    for _ in range(34):
        ang = random.uniform(0, 2 * pi)
        r = random.uniform(0, 0.30) * TAM
        folhas.append((TAM / 2 + cos(ang) * r, TAM / 2 + sin(ang) * r,
                       random.uniform(18, 30), random.uniform(7, 11), random.uniform(0, pi),
                       random.uniform(0.6, 1.0)))
    for cx, cy, a, b, rot, tom in folhas:
        c, s = cos(rot), sin(rot)
        x0, x1 = int(max(0, cx - a)), int(min(TAM - 1, cx + a))
        y0, y1 = int(max(0, cy - a)), int(min(TAM - 1, cy + a))
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                dx, dy = x - cx, y - cy
                u = (dx * c + dy * s) / a
                v = (-dx * s + dy * c) / b
                d = u * u + v * v
                if d <= 1.0:
                    i = (y * TAM + x) * 4
                    luz = tom * (0.75 + 0.25 * (1.0 - d))
                    px[i:i + 4] = [0.12 * luz, 0.45 * luz, 0.10 * luz, 1.0]
    img = bpy.data.images.new('Folhas', TAM, TAM, alpha=True)
    img.pixels = px
    img.pack(as_png=True)
    transp = sum(1 for a in px[3::4] if a < 0.5) * 100.0 / (TAM * TAM)
    return img, transp


img, transp = gerar_folhas()

tex = bpy.data.textures.new('Folhas', 'IMAGE')
tex.image = img
tex.use_interpolation = True

folha = bpy.data.materials.new('Folha')
folha.diffuse_color = (1, 1, 1)
folha.specular_intensity = 0.0
folha.use_transparency = True
folha.transparency_method = 'Z_TRANSPARENCY'
folha.alpha = 0.0
folha.game_settings.alpha_blend = 'CLIP'
folha.game_settings.use_backface_culling = False
slot = folha.texture_slots.add()
slot.texture = tex
slot.texture_coords = 'UV'
slot.use_map_alpha = True

tronco_mat = bpy.data.materials.new('Tronco')
tronco_mat.diffuse_color = (0.30, 0.17, 0.07)
chao_mat = bpy.data.materials.new('Chao')
chao_mat.diffuse_color = (0.45, 0.38, 0.22)

# ---------------------------------------------------------------- malha da arvore

verts, faces = [], []
for _ in range(n_cards):
    # centro do card numa copa elipsoide, orientacao aleatoria
    while True:
        p = Vector((random.uniform(-1, 1), random.uniform(-1, 1), random.uniform(-1, 1)))
        if p.length <= 1.0:
            break
    centro = Vector((p.x * 1.6, p.y * 1.6, 3.4 + p.z * 1.3))
    rot = (Matrix.Rotation(random.uniform(0, 2 * pi), 3, 'Z') *
           Matrix.Rotation(random.uniform(-0.8, 0.8), 3, 'X'))
    h = 0.8
    base = len(verts)
    for q in ((-h, 0, -h), (h, 0, -h), (h, 0, h), (-h, 0, h)):
        verts.append(centro + rot * Vector(q))
    faces.append((base, base + 1, base + 2, base + 3))

me = bpy.data.meshes.new('Arvore')
me.from_pydata([tuple(v) for v in verts], [], faces)
me.materials.append(folha)
me.materials.append(tronco_mat)
uvtex = me.uv_textures.new('UV')
uv = me.uv_layers[uvtex.name].data
for poly in me.polygons:
    for k, li in enumerate(poly.loop_indices):
        uv[li].uv = ((0, 0), (1, 0), (1, 1), (0, 1))[k]
    uvtex.data[poly.index].image = img
me.update()

# tronco: cilindro simples juntado na mesma malha (material 1)
bpy.ops.mesh.primitive_cylinder_add(vertices=10, radius=0.18, depth=3.0, location=(0, 0, 1.5))
tr = bpy.context.object
tr.data.materials.append(tronco_mat)
ob0 = bpy.data.objects.new('Arvore000', me)
scene.objects.link(ob0)
for o in scene.objects:
    o.select = o in (tr, ob0)
scene.objects.active = ob0
bpy.ops.object.join()
me = ob0.data

lado = int(sqrt(n_arvores - 1)) + 1
passo = 3.2
for i in range(n_arvores):
    ob = ob0 if i == 0 else bpy.data.objects.new('Arvore%03d' % i, me)
    if i:
        scene.objects.link(ob)
    ob.location = ((i % lado - (lado - 1) / 2.0) * passo + random.uniform(-0.5, 0.5),
                   (i // lado) * passo + random.uniform(-0.5, 0.5), 0)
    ob.rotation_euler = (0, 0, random.uniform(0, 2 * pi))
    ob.game.physics_type = 'NO_COLLISION'

bpy.ops.mesh.primitive_plane_add(radius=30, location=(0, 5, 0))
bpy.context.object.data.materials.append(chao_mat)

bpy.ops.object.lamp_add(type='SUN', location=(0, 0, 30), rotation=(radians(45), radians(20), 0))

# camera perto, na altura das copas, olhando para o meio do bosque
cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
scene.objects.link(cam)
cam.data.type = 'PERSP'
cam.data.lens = 16
cam.location = (0, -3.5, 3.4)
alvo = Vector((0, (lado - 1) * passo / 2.0, 3.2))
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
print("CENA OK", out, "arvores", n_arvores, "cards/arvore", n_cards,
      "textura %.0f%% transparente" % transp, "tris/arvore", sum(len(p.vertices) - 2 for p in me.polygons))
