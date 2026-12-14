"""Miniaturas 3D das receitas da Logic Tree e da UI Tree (mesma câmera, luz e paleta).

Uso:
  build/bin/AnastacioEngine.exe -b --factory-startup -P tools/debug/gerar_miniaturas_logica.py -- <pasta>
  python tools/debug/gerar_miniaturas_logica.py <pasta>
Nomes depois da pasta refazem só esses. O primeiro comando renderiza com Cycles (fundo transparente); o segundo põe o fundo e grava em
source/release/scripts/startup/node_effects/<arvore>_<id>.png (256x256).
"""
import math
import os
import sys

NOMES = ("logic_walk", "logic_jump", "logic_collect", "logic_health", "logic_door", "logic_platform",
         "ui_menu", "ui_hud", "ui_progress", "ui_label", "ui_gauge", "ui_minimap", "ui_dialogue", "ui_mic",
         "ui_tuner")

try:
    import bpy
    from mathutils import Vector
except ImportError:
    bpy = None


# ---------------------------------------------------------------- cena (Blender)
def lin(c):
    return tuple(((x / 255) / 12.92 if x / 255 <= 0.04045 else (((x / 255) + 0.055) / 1.055) ** 2.4)
                 for x in c)


def mat(nome, cor, rough=0.45, metal=0.0, emit=0.0):
    m = bpy.data.materials.get(nome)
    if m:
        return m
    m = bpy.data.materials.new(nome)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    rgb = lin(cor) + (1.0,)
    if emit:
        s = nt.nodes.new("ShaderNodeEmission")
        s.inputs["Color"].default_value = rgb
        s.inputs["Strength"].default_value = emit
    else:
        s = nt.nodes.new("ShaderNodeBsdfPrincipled")
        s.inputs["Base Color"].default_value = rgb
        s.inputs["Roughness"].default_value = rough
        s.inputs["Metallic"].default_value = metal
    nt.links.new(s.outputs[0], out.inputs["Surface"])
    return m


def acabar(o, m, bevel=0.0, liso=True):
    o.data.materials.append(m)
    if bevel:
        b = o.modifiers.new("b", "BEVEL")
        b.width = bevel
        b.segments = 4
        b.limit_method = "ANGLE"
    if liso:
        for p in o.data.polygons:
            p.use_smooth = True
    return o


def malha(nome, verts, faces, m, bevel=0.0, liso=False):
    me = bpy.data.meshes.new(nome)
    me.from_pydata(verts, [], faces)
    me.update()
    o = bpy.data.objects.new(nome, me)
    bpy.context.scene.objects.link(o)
    return acabar(o, m, bevel, liso)


def caixa(pos, tam, m, bevel=0.08, rz=0.0):
    x, y, z = (t / 2 for t in tam)
    v = [(sx * x, sy * y, sz * z) for sz in (-1, 1) for sy in (-1, 1) for sx in (-1, 1)]
    f = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    o = malha("caixa", v, f, m, bevel, liso=True)
    o.location = pos
    o.rotation_euler.z = rz
    o.data.use_auto_smooth = True
    return o


def bola(pos, raio, m):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=48, ring_count=24, size=raio, location=pos)
    return acabar(bpy.context.object, m)


def cilindro(pos, raio, alt, m, rot=(0, 0, 0), bevel=0.03):
    bpy.ops.mesh.primitive_cylinder_add(vertices=64, radius=raio, depth=alt, location=pos, rotation=rot)
    o = acabar(bpy.context.object, m, bevel)
    o.data.use_auto_smooth = True
    return o


def toro(pos, raio, grosso, m, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_torus_add(major_radius=raio, minor_radius=grosso, major_segments=64,
                                     minor_segments=24, location=pos, rotation=rot)
    return acabar(bpy.context.object, m)


def prisma(pontos, esp, m, pos, rot=(0, 0, 0), bevel=0.08):
    """Extrusão de um contorno desenhado no plano XZ (espessura em Y)."""
    n = len(pontos)
    v = [(x, -esp / 2, z) for x, z in pontos] + [(x, esp / 2, z) for x, z in pontos]
    f = [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))]
    f += [(i, i + n, (i + 1) % n + n, (i + 1) % n) for i in range(n)]
    o = malha("prisma", v, f, m, bevel, liso=True)
    o.data.use_auto_smooth = True
    o.location = pos
    o.rotation_euler = rot
    return o


def texto(txt, pos, tam, m, rot=(0, 0, 0)):
    cu = bpy.data.curves.new("t", "FONT")
    cu.body = txt
    cu.size = tam
    cu.align_x = "CENTER"
    cu.align_y = "CENTER"
    cu.extrude = 0.012
    cu.offset = 0.003
    o = bpy.data.objects.new("t", cu)
    bpy.context.scene.objects.link(o)
    o.location = pos
    o.rotation_euler = rot
    cu.materials.append(m)
    return o


def paleta():
    return {
        "chao": mat("chao", (92, 101, 128), 0.7),
        "base": mat("base", (58, 64, 84), 0.7),
        "heroi": mat("heroi", (255, 168, 38), 0.35),
        "rosto": mat("rosto", (35, 38, 52), 0.3),
        "claro": mat("claro", (222, 228, 240), 0.4),
        "texto": mat("texto", (40, 45, 62), 0.6),
        "ouro": mat("ouro", (255, 196, 50), 0.28, 0.85),
        "vermelho": mat("vermelho", (235, 58, 80), 0.3),
        "verde": mat("verde", (70, 205, 120), 0.4),
        "azul": mat("azul", (70, 145, 255), 0.35),
        "madeira": mat("madeira", (168, 104, 58), 0.55),
        "luz": mat("luz", (120, 190, 255), emit=2.2),
    }


def ilha(p, tam=(4.0, 4.0), pos=(0, 0, 0)):
    x, y, z = pos
    caixa((x, y, z - 0.14), (tam[0], tam[1], 0.28), p["chao"], 0.1)
    caixa((x, y, z - 0.50), (tam[0] * 0.86, tam[1] * 0.86, 0.45), p["base"], 0.12)


def heroi(p, pos, s=1.0, olha=math.pi / 4):
    """Boneco simples: corpo em cápsula, cabeça e visor voltados para a câmera."""
    x, y, z = pos
    r = 0.36 * s
    cilindro((x, y, z + 0.62 * s), r, 0.55 * s, p["heroi"], bevel=r * 0.6)
    bola((x, y, z + 1.32 * s), 0.34 * s, p["heroi"])
    fx, fy = math.sin(olha), -math.cos(olha)
    for lado in (-1, 1):
        ox, oy = math.cos(olha) * 0.12 * s * lado, math.sin(olha) * 0.12 * s * lado
        bola((x + fx * 0.31 * s + ox, y + fy * 0.31 * s + oy, z + 1.36 * s), 0.055 * s, p["rosto"])
    for lado in (-1, 1):
        ox, oy = math.cos(olha) * 0.17 * s * lado, math.sin(olha) * 0.17 * s * lado
        cilindro((x + ox, y + oy, z + 0.2 * s), 0.13 * s, 0.4 * s, p["rosto"], bevel=0.06 * s)


# direções na tela da câmera isométrica: D = direita, F = para perto da câmera
D = (0.7071, 0.7071)
F = (0.7071, -0.7071)


def tela(d, f, z=0.0):
    return (D[0] * d + F[0] * f, D[1] * d + F[1] * f, z)


def cena_walk(p):
    ilha(p)
    heroi(p, tela(0, -1.2), 1.15)
    for letra, d, f in (("W", 0, 0.1), ("A", -0.98, 1.3), ("S", 0, 1.3), ("D", 0.98, 1.3)):
        x, y, _ = tela(d, f)
        ativa = letra == "W"
        caixa((x, y, 0.2), (0.82, 0.82, 0.4), p["heroi" if ativa else "claro"], 0.11, rz=math.pi / 4)
        texto(letra, (x, y, 0.415), 0.55, p["texto"], rot=(0, 0, math.pi / 4))


def cena_jump(p):
    ilha(p)
    for d, alt in ((-1.45, 0.45), (1.45, 0.95)):
        caixa(tela(d, 0, alt / 2), (1.0, 1.0, alt), p["azul"], 0.1, rz=math.pi / 4)
    for i in range(1, 9):
        t = i / 9
        if 0.38 < t < 0.66:
            continue
        d = -1.45 + 2.9 * t
        z = 0.75 + 0.5 * t + 4 * 1.45 * t * (1 - t)
        bola(tela(d, 0, z), 0.085, p["claro"])
    heroi(p, tela(0.05, 0, 2.0), 1.0)


def moeda(p, pos, r, giro):
    rot = (math.pi / 2, 0, giro)
    cilindro(pos, r, r * 0.22, p["ouro"], rot, r * 0.05)
    n = Vector((math.sin(giro), -math.cos(giro), 0))
    frente = Vector(pos) + n * (r * 0.13)
    toro(frente, r * 0.74, r * 0.07, p["ouro"], rot)
    estrela = []
    for i in range(10):
        a = math.pi / 2 + i * math.pi / 5
        rr = r * (0.48 if i % 2 == 0 else 0.22)
        estrela.append((math.cos(a) * rr, math.sin(a) * rr))
    prisma(estrela, r * 0.08, p["claro"], frente, (0, 0, giro), 0.008)


def cena_collect(p):
    ilha(p)
    heroi(p, tela(-1.1, 0.35), 1.1, olha=math.pi / 2)
    moeda(p, tela(0.65, 0.1, 1.45), 0.92, math.pi / 4)
    cilindro(tela(0.65, 0.1, 0.02), 0.55, 0.03, p["base"])
    for d, f, z in ((1.55, 0.9, 0.55), (-0.2, -1.1, 2.35), (1.6, -0.7, 2.3)):
        moeda(p, tela(d, f, z), 0.27, math.pi / 4)


def coracao(s):
    pts = []
    for i in range(64):
        t = i / 64 * 2 * math.pi
        x = 16 * math.sin(t) ** 3
        z = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        pts.append((x / 16 * s, z / 16 * s))
    return pts


def cena_health(p):
    ilha(p)
    prisma(coracao(1.3), 0.55, p["vermelho"], tela(0, -0.4, 2.05), (0, 0, math.pi / 4), 0.2)
    # barra de vida: 6 segmentos, 4 cheios
    for i in range(6):
        caixa(tela(-1.45 + i * 0.58, 1.15, 0.2), (0.48, 0.45, 0.4),
              p["verde" if i < 4 else "base"], 0.09, rz=math.pi / 4)


def cena_door(p):
    ilha(p)
    g = math.pi / 4
    c = tela(0.65, -0.35)
    for lado in (-0.84, 0.84):
        caixa((c[0] + D[0] * lado, c[1] + D[1] * lado, 1.25), (0.28, 0.42, 2.5), p["claro"], 0.07, rz=g)
    caixa((c[0], c[1], 2.62), (1.96, 0.42, 0.28), p["claro"], 0.07, rz=g)
    caixa((c[0], c[1], 1.22), (1.4, 0.16, 2.42), p["madeira"], 0.04, rz=g)
    for z in (0.72, 1.78):
        caixa(tela(0.65, -0.25, z), (0.98, 0.06, 0.8), p["madeira"], 0.03, rz=g)
    bola(tela(1.08, -0.12, 1.18), 0.11, p["ouro"])
    # chave
    k = Vector(tela(-1.25, 0.55, 1.25))
    eixo = Vector((D[0], D[1], 0))
    toro(k - eixo * 0.38, 0.32, 0.11, p["ouro"], (math.pi / 2, 0, g))
    cilindro(k + eixo * 0.32, 0.1, 0.85, p["ouro"], (0, math.pi / 2, g))
    for d, a in ((0.45, 0.34), (0.68, 0.24)):
        q = k + eixo * d
        caixa((q.x, q.y, q.z - a / 2 - 0.04), (0.14, 0.14, a), p["ouro"], 0.04, rz=g)


def seta(p, d, sentido):
    pts = [(-0.45, -0.13), (0.02, -0.13), (0.02, -0.36), (0.45, 0.0),
           (0.02, 0.36), (0.02, 0.13), (-0.45, 0.13)]
    o = prisma([(x * sentido, z) for x, z in pts], 0.16, p["luz"], tela(d, 0, 0.75),
               (math.pi / 2, 0, math.pi / 4), 0.03)
    return o


def cena_platform(p):
    for d in (-1.75, 1.75):
        ilha(p, (1.25, 1.6), tela(d, 0))
    caixa(tela(0, 0, 0.55), (1.45, 1.45, 0.34), p["azul"], 0.1, rz=math.pi / 4)
    caixa(tela(0, 0, 0.33), (1.0, 1.0, 0.1), p["luz"], 0.03, rz=math.pi / 4)
    heroi(p, tela(0, 0, 0.72), 1.05)
    for s in (-1, 1):
        seta(p, 1.65 * s, s)


# telas de interface: painel em pé, de frente para a câmera; (u, z) no painel, camada acima da face
def peca(p, m, u, z, larg, alt, camada=0, bevel=0.05):
    caixa(tela(u, -0.18 + 0.03 * camada, z), (larg, 0.08, alt), p[m], bevel, rz=math.pi / 4)


def disco(p, m, u, z, raio, camada=0):
    cilindro(tela(u, -0.15 + 0.03 * camada, z), raio, 0.1, p[m], (math.pi / 2, 0, math.pi / 4))


def letreiro(p, m, txt, u, z, tam, camada=2):
    texto(txt, tela(u, -0.13 + 0.03 * camada, z), tam, p[m], rot=(math.pi / 2, 0, math.pi / 4))


def painel(p, larg, alt, z):
    ilha(p, (3.2, 3.2))
    caixa(tela(0, -0.34, z), (larg, 0.24, alt), p["claro"], 0.1, rz=math.pi / 4)


def cena_menu(p):
    painel(p, 2.5, 2.9, 1.6)
    peca(p, "rosto", 0, 1.6, 2.28, 2.68, 0, 0.04)
    letreiro(p, "ouro", "MY GAME", 0, 2.62, 0.43)
    for i, (txt, m) in enumerate((("Play", "azul"), ("Options", "base"), ("Quit", "base"))):
        z = 1.93 - 0.6 * i
        peca(p, m, 0, z, 1.75, 0.46, 2, 0.12)
        letreiro(p, "claro", txt, 0, z + 0.045, 0.36, 4)


def cena_hud(p):
    painel(p, 3.5, 2.5, 1.45)
    peca(p, "azul", 0, 1.45, 3.28, 2.28, 0, 0.04)
    peca(p, "verde", 0, 0.66, 3.2, 0.62, 1, 0.03)
    peca(p, "rosto", -0.82, 2.3, 1.36, 0.28, 2, 0.1)
    peca(p, "vermelho", -1.02, 2.3, 0.9, 0.2, 3, 0.07)
    for u in (1.18, 1.4):
        peca(p, "claro", u, 2.28, 0.12, 0.34, 2, 0.04)
    disco(p, "claro", 1.02, 0.96, 0.52, 2)
    disco(p, "rosto", 1.02, 0.96, 0.45, 3)
    disco(p, "heroi", 1.02, 0.96, 0.11, 5)
    disco(p, "vermelho", 1.22, 1.15, 0.07, 5)
    for u, txt in ((-1.22, "A"), (-0.62, "B")):
        disco(p, "claro", u, 0.72, 0.25, 3)
        letreiro(p, "texto", txt, u, 0.815, 0.34, 5)
    heroi(p, tela(-0.05, 0.02, 0.62), 0.62)


def tela_jogo(p, larg=3.3, alt=2.3):
    """Painel com um céu escuro, para as peças soltas do HUD ficarem grandes."""
    painel(p, larg, alt, 1.45)
    peca(p, "rosto", 0, 1.45, larg - 0.22, alt - 0.22, 0, 0.04)


def cena_progress(p):
    tela_jogo(p)
    peca(p, "base", 0, 1.45, 2.7, 0.62, 2, 0.14)
    peca(p, "vermelho", -0.38, 1.45, 1.8, 0.44, 3, 0.1)


def cena_label(p):
    tela_jogo(p)
    peca(p, "base", 0, 1.45, 2.7, 0.9, 2, 0.14)
    letreiro(p, "claro", "Vida 80", 0, 1.53, 0.66, 4)


def cena_gauge(p):
    tela_jogo(p)
    disco(p, "claro", 0, 1.45, 0.98, 1)
    disco(p, "base", 0, 1.45, 0.87, 2)
    for i in range(9):
        a = math.radians(225 - 33.75 * i)
        disco(p, "vermelho" if i > 6 else "claro", 0.68 * math.cos(a), 1.45 + 0.68 * math.sin(a), 0.07, 4)
    for i in range(1, 8):
        disco(p, "heroi", i * 0.075, 1.45 + i * 0.062, 0.07 - i * 0.004, 5)
    disco(p, "heroi", 0, 1.45, 0.15, 6)


def cena_minimap(p):
    tela_jogo(p)
    disco(p, "claro", 0, 1.45, 0.98, 1)
    disco(p, "verde", 0, 1.45, 0.88, 2)
    peca(p, "chao", 0.1, 1.45, 0.26, 1.6, 3, 0.05)
    peca(p, "chao", 0, 1.3, 1.6, 0.24, 4, 0.05)
    disco(p, "heroi", 0.1, 1.3, 0.14, 7)
    for u, z in ((-0.45, 1.8), (0.5, 1.02)):
        disco(p, "vermelho", u, z, 0.1, 7)


def cena_dialogue(p):
    tela_jogo(p)
    heroi(p, tela(0.75, 0.05, 1.37), 0.66)
    peca(p, "claro", 0, 0.92, 2.8, 0.9, 3, 0.14)
    peca(p, "azul", -0.82, 1.38, 0.85, 0.3, 4, 0.1)
    letreiro(p, "claro", "NPC", -0.82, 1.41, 0.24, 6)
    letreiro(p, "texto", "Hello!", -0.2, 0.94, 0.42, 5)


def cena_mic(p):
    tela_jogo(p)
    peca(p, "claro", -0.9, 1.68, 0.42, 0.78, 3, 0.2)
    peca(p, "base", -0.9, 1.07, 0.1, 0.36, 2, 0.04)
    peca(p, "base", -0.9, 0.86, 0.5, 0.1, 3, 0.04)
    for i, h in enumerate((0.45, 0.85, 1.35, 1.0, 0.6)):
        peca(p, "vermelho" if h > 1.2 else "verde", -0.15 + i * 0.3, 0.82 + h / 2, 0.2, h, 3, 0.07)


def cena_tuner(p):
    tela_jogo(p)
    letreiro(p, "claro", "A", 0, 1.9, 0.9, 3)
    peca(p, "base", 0, 1.05, 2.6, 0.22, 2, 0.08)
    peca(p, "verde", 0, 1.05, 0.5, 0.22, 3, 0.06)
    peca(p, "heroi", 0.12, 1.05, 0.14, 0.62, 5, 0.06)


def renderizar(pasta, nomes=NOMES):
    for nome in nomes:
        bpy.ops.wm.read_factory_settings(use_empty=True)
        sc = bpy.context.scene
        sc.render.engine = "CYCLES"
        sc.cycles.samples = 160
        sc.cycles.film_transparent = True
        sc.render.resolution_x = sc.render.resolution_y = 512
        sc.render.resolution_percentage = 100
        sc.render.image_settings.file_format = "PNG"
        sc.render.image_settings.color_mode = "RGBA"
        sc.view_settings.view_transform = "Default"
        w = bpy.data.worlds.new("w")
        sc.world = w
        w.use_nodes = True
        bg = w.node_tree.nodes["Background"]
        bg.inputs["Color"].default_value = lin((150, 165, 205)) + (1.0,)
        bg.inputs["Strength"].default_value = 1.1

        cam = bpy.data.cameras.new("c")
        cam.type = "ORTHO"
        cam.ortho_scale = 5.6
        c = bpy.data.objects.new("c", cam)
        sc.objects.link(c)
        el = math.radians(30)
        alvo = Vector((0, 0, 0.8))
        dire = Vector((F[0] * math.cos(el), F[1] * math.cos(el), math.sin(el)))
        c.location = alvo + dire * 20
        c.rotation_euler = (-dire).to_track_quat("-Z", "Y").to_euler()
        sc.camera = c

        for forca, rot, tam, cor in ((2.6, (math.radians(48), 0, math.radians(5)), 0.25, (255, 244, 228)),
                                     (0.9, (math.radians(60), 0, math.radians(140)), 0.5, (120, 160, 255))):
            sol = bpy.data.lamps.new("s", "SUN")
            sol.shadow_soft_size = tam
            sol.use_nodes = True
            e = sol.node_tree.nodes["Emission"]
            e.inputs["Strength"].default_value = forca
            e.inputs["Color"].default_value = lin(cor) + (1.0,)
            o = bpy.data.objects.new("s", sol)
            o.rotation_euler = rot
            sc.objects.link(o)

        globals()["cena_" + nome.split("_", 1)[1]](paleta())
        if nome.startswith("ui_"):  # telas maiores para o texto ser lido na faixa
            cam.ortho_scale = 4.7
            c.location.z += 0.4
        sc.render.filepath = os.path.join(pasta, nome + ".png")
        bpy.ops.render.render(write_still=True)


# ---------------------------------------------------------------- fundo (PIL)
def compor(pasta, nomes=NOMES):
    import numpy as np
    from PIL import Image, ImageFilter
    saida = os.path.join(os.path.dirname(__file__), "..", "..", "source", "release", "scripts",
                         "startup", "node_effects")
    n = 512
    y, x = np.mgrid[0:n, 0:n].astype(np.float32) / (n - 1)
    r = np.clip(np.hypot(x - 0.5, y - 0.45) / 0.72, 0, 1)[..., None]
    fundo = np.array((58, 66, 92)) * (1 - r) + np.array((24, 27, 40)) * r
    fundo = Image.fromarray(fundo.astype(np.uint8)).convert("RGBA")
    for nome in nomes:
        im = Image.open(os.path.join(pasta, nome + ".png")).convert("RGBA")
        sombra = Image.new("RGBA", (n, n), (8, 9, 16, 0))
        a = im.getchannel("A").point(lambda v: v * 0.45)
        desloc = Image.new("L", (n, n), 0)
        desloc.paste(a, (0, 18))
        sombra.putalpha(desloc.filter(ImageFilter.GaussianBlur(14)))
        out = Image.alpha_composite(Image.alpha_composite(fundo, sombra), im)
        out.convert("RGB").resize((256, 256), Image.LANCZOS).save(
            os.path.join(saida, nome + ".png"))


if __name__ == "__main__":
    if bpy:
        args = sys.argv[sys.argv.index("--") + 1:]
        renderizar(args[0], args[1:] or NOMES)
    else:
        compor(sys.argv[1], sys.argv[2:] or NOMES)
