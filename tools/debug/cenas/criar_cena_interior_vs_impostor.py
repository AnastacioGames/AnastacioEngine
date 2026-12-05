# Compara a coordenada de textura "Interior" com o Box Impostor.
#   AnastacioEngine.exe -b --factory-startup --python este.py -- <variante> <saida.range>
# Variantes de medicao (40 quadrados iguais na tela): textura, interior, camadas, impostor, cubos.
# "predio" / "predio_impostor": 40 cubos com janelas Interior nas faces, reais ou assados no impostor.
# "comparar": o predio de verdade (esquerda) ao lado do impostor dele (direita), camera balancando.
# "comparar_pbr": como "comparar", em PBR com Sol: parede Principled e janelas interior_room.glsl.
# "demo": predio com janelas Interior de perto e predios impostores ao fundo, camera balancando.
import math
import sys

import bpy
from mathutils import Vector

VARIANTE, SAIDA = sys.argv[sys.argv.index('--') + 1:]
N = 512
COLUNAS, LINHAS, PASSO = 8, 5, 2.2


def imagem(nome, funcao):
    img = bpy.data.images.new(nome, N, N, alpha=True)
    px = []
    for j in range(N):
        for i in range(N):
            px += funcao((i + 0.5) / N * 2 - 1, (j + 0.5) / N * 2 - 1)
    img.pixels = px
    img.pack(as_png=True)
    return img


def quarto(x, y):
    m = max(abs(x), abs(y))
    if m < 0.5:  # parede do fundo com um quadro
        if -0.2 < x < 0.2 and 0.0 < y < 0.3:
            return (0.15, 0.35, 0.6, 1) if y < 0.15 else (0.55, 0.75, 0.9, 1)
        return (0.78, 0.68, 0.52, 1)
    luz = 1.15 - 0.45 * m
    if abs(x) > abs(y):
        cor = (0.62, 0.50, 0.40) if x < 0 else (0.55, 0.45, 0.37)
    elif y < 0:  # tabuas
        cor = (0.45, 0.28, 0.15) if int((x / m + 1) * 6) % 2 else (0.52, 0.33, 0.18)
    else:
        cor = (0.85, 0.83, 0.78)
        if m > 0.7 and abs(x) < 0.12:
            return (1.0, 0.95, 0.7, 1)
    return (cor[0] * luz, cor[1] * luz, cor[2] * luz, 1)


def sofa(x, y):
    """Sofa com volume pintado: tampos claros, frente media, lados escuros, pes e sombra no chao."""
    def cor(f):
        return (min(0.62 * f, 1), 0.13 * f, 0.12 * f, 1)

    def caixa(x0, x1, y0, y1, topo, frente):
        """Frente do bloco mais o tampo em perspectiva (estreita para tras)."""
        if x0 < x < x1 and y0 < y <= y1:
            borda = min(x - x0, x1 - x, y1 - y)
            return cor(frente * (0.82 + 0.18 * min(borda / 0.04, 1)) * (0.85 + 0.15 * (y - y0) / (y1 - y0)))
        if y1 < y <= y1 + topo:
            recuo = (y - y1) * 0.35
            if x0 + recuo < x < x1 - recuo:
                return cor(1.3 - 0.2 * (y - y1) / topo)
        return None

    pecas = ((-0.70, -0.54, -0.91, -0.52, 0.07, 0.85),  # bracos (na frente)
             (0.14, 0.30, -0.91, -0.52, 0.07, 0.85),
             (-0.54, -0.205, -0.91, -0.74, 0.12, 0.78),  # duas almofadas do assento
             (-0.195, 0.14, -0.91, -0.74, 0.12, 0.78),
             (-0.56, -0.205, -0.63, -0.27, 0.05, 1.0),  # encosto
             (-0.195, 0.16, -0.63, -0.27, 0.05, 1.0))
    for peca in pecas:
        c = caixa(*peca)
        if c:
            return c
    if -0.70 < x < 0.30 and -0.91 < y < -0.55:  # vaos entre as pecas
        return cor(0.38)
    if -0.96 < y <= -0.91 and (-0.67 < x < -0.62 or 0.22 < x < 0.27):
        return (0.12, 0.07, 0.04, 1)
    d = math.hypot((x + 0.2) / 0.62, (y + 0.945) / 0.055)  # sombra de contato
    if d < 1:
        return (0, 0, 0, 0.65 * min((1 - d) * 2.5, 1))
    return (0, 0, 0, 0)


def cortina(x, y):
    if abs(x) > 0.72 or y > 0.82:
        s = 0.75 + 0.25 * math.sin(x * 40)
        return (0.25 * s, 0.45 * s, 0.35 * s, 1)
    return (0, 0, 0, 0)


def janelas(x, y):
    """Fachada para o impostor e os cubos: 2x2 janelas numa parede."""
    u, v = (x + 1) % 1, (y + 1) % 1
    if 0.18 < u < 0.82 and 0.2 < v < 0.8:
        if abs(u - 0.5) < 0.025 or abs(v - 0.5) < 0.025:
            return (0.2, 0.2, 0.22, 1)
        return (0.35 + 0.3 * v, 0.55 + 0.2 * v, 0.75, 1)
    tijolo = 0.9 if (int(v * 12) + int(u * 6 + 0.5 * (int(v * 12) % 2))) % 2 else 1.0
    return (0.68 * tijolo, 0.38 * tijolo, 0.28 * tijolo, 1)


def textura(img):
    t = bpy.data.textures.new(img.name, 'IMAGE')
    t.image = img
    return t


def material(nome, slots):
    """slots: (textura, coordenada, extras)"""
    m = bpy.data.materials.new(nome)
    m.use_shadeless = True
    for tex, coords, extras in slots:
        s = m.texture_slots.add()
        s.texture = tex
        s.texture_coords = coords
        for chave, valor in extras.items():
            setattr(s, chave, valor)
    return m


def malha(nome, quads, mat):
    """quads: listas de 4 pontos (inferior esquerdo, anti-horario); UV 0..1 em cada um."""
    verts, faces = [], []
    for q in quads:
        faces.append(tuple(range(len(verts), len(verts) + 4)))
        verts += q
    me = bpy.data.meshes.new(nome)
    me.from_pydata(verts, [], faces)
    me.update()
    me.uv_textures.new('UVMap')
    for p in me.polygons:
        for k, li in enumerate(p.loop_indices):
            me.uv_layers[0].data[li].uv = ((0, 0), (1, 0), (1, 1), (0, 1))[k]
    me.materials.append(mat)
    ob = bpy.data.objects.new(nome, me)
    bpy.context.scene.objects.link(ob)
    return ob


def parede(x, z, meio):
    """Quadrado vertical virado para -Y."""
    return [(x - meio, 0, z - meio), (x + meio, 0, z - meio), (x + meio, 0, z + meio), (x - meio, 0, z + meio)]


def cubo(nome, meio, mat):
    h = meio
    faces = [
        [(-h, -h, -h), (h, -h, -h), (h, -h, h), (-h, -h, h)],
        [(h, h, -h), (-h, h, -h), (-h, h, h), (h, h, h)],
        [(h, -h, -h), (h, h, -h), (h, h, h), (h, -h, h)],
        [(-h, h, -h), (-h, -h, -h), (-h, -h, h), (-h, h, h)],
        [(-h, -h, h), (h, -h, h), (h, h, h), (-h, h, h)],
        [(-h, h, -h), (h, h, -h), (h, -h, -h), (-h, -h, -h)],
    ]
    return malha(nome, faces, mat)


def assar_impostor(ob, interior=False):
    bpy.ops.object.select_all(action='DESELECT')
    ob.select = True
    bpy.context.scene.objects.active = ob
    bpy.context.scene.update()
    assert 'FINISHED' in bpy.ops.object.bake_box_impostor(resolution='256', mode='BOX', use_lod=False)
    card = bpy.data.objects[ob.name + '_box_impostor']
    assert card.get('box_impostor_fill', 0) > 0.9, card.get('box_impostor_fill')
    assert not interior or bpy.data.images.get(ob.name + '_imp_interior'), 'sem janelas no impostor'
    bpy.context.scene.objects.unlink(ob)
    return card


def copia(ob, pos):
    c = ob.copy()
    bpy.context.scene.objects.link(c)
    c.location = pos
    return c


bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
scene = bpy.context.scene
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.vsync = 'OFF'
scene.game_settings.use_frame_rate = False
scene.world.mist_settings.use_mist = False
scene.world.horizon_color = (0.05, 0.07, 0.1)

t_quarto, t_sofa, t_cortina = textura(imagem('quarto', quarto)), textura(imagem('sofa', sofa)), \
    textura(imagem('cortina', cortina))
t_janelas = textura(imagem('janelas', janelas))
SLOTS_QUARTO = [(t_quarto, 'INTERIOR', {})]
SLOTS_CAMADAS = SLOTS_QUARTO + [(t_sofa, 'INTERIOR', {'interior_layer': 0.6}),
                                (t_cortina, 'INTERIOR', {'interior_layer': 0.12})]
m_fachada = material('fachada', [(t_janelas, 'UV', {})])

cam_data = bpy.data.cameras.new('camera')
cam_data.lens = 16.0
cam = bpy.data.objects.new('camera', cam_data)
scene.objects.link(cam)
scene.camera = cam


def olhar(pos, alvo):
    cam.location = pos
    cam.rotation_euler = (Vector(alvo) - Vector(pos)).to_track_quat('-Z', 'Y').to_euler()


def balancar(alvo, raio):
    """Camera balancando em volta do alvo, para a paralaxe aparecer sem tocar em nada."""
    texto = bpy.data.texts.new('gira.py')
    texto.from_string('''import math
import Range
from mathutils import Vector

def tick(cont):
    cam = cont.owner
    cam['t'] = cam.get('t', 0.0) + 1.0 / 60.0
    a = 0.7 * math.sin(cam['t'] * 0.6)
    alvo = Vector(%r)
    pos = alvo + Vector((%r * math.sin(a), -%r * math.cos(a), 1.5))
    cam.worldPosition = pos
    cam.worldOrientation = (alvo - pos).to_track_quat('-Z', 'Y').to_matrix()
''' % (alvo, raio, raio))
    scene.game_settings.use_frame_rate = True
    scene.objects.active = cam
    cam.select = True
    bpy.ops.logic.sensor_add(type='ALWAYS', object=cam.name)
    bpy.ops.logic.controller_add(type='PYTHON', object=cam.name)
    sensor, ctrl = cam.game.sensors[-1], cam.game.controllers[-1]
    sensor.use_pulse_true_level = True
    ctrl.mode = 'MODULE'
    ctrl.module = 'gira.tick'
    sensor.link(ctrl)


m_janelas = material('janelas_interior', [(t_quarto, 'INTERIOR', {'scale': (2, 2, 1), 'interior_random_mirror': 1.0,
                                                           'interior_dark_rooms': 0.2})] + SLOTS_CAMADAS[1:])

if VARIANTE in ('predio', 'predio_impostor'):
    centros = [((i - (COLUNAS - 1) / 2) * PASSO, (j - (LINHAS - 1) / 2) * PASSO)
               for i in range(COLUNAS) for j in range(LINHAS)]
    olhar((0, -COLUNAS * PASSO / 2, 0), (0, 0, 0))
    base = cubo('predio', 1.0, m_janelas)
    if VARIANTE == 'predio_impostor':
        base = assar_impostor(base, True)
    for k, (x, z) in enumerate(centros):
        if k:
            copia(base, (x, 1.0, z))
    base.location = (centros[0][0], 1.0, centros[0][1])
elif VARIANTE == 'comparar':
    real = cubo('predio', 2.0, m_janelas)
    card = assar_impostor(cubo('copia', 2.0, m_janelas), True)
    real.location = (-3.0, 0, 0)
    card.location = (3.0, 0, 0)
    olhar((0, -12.0, 1.5), (0, 0, 0))
    balancar((0.0, 0.0, 0.0), 12.0)
elif VARIANTE == 'comparar_pbr':
    from bl_operators import anastacio_interior_bake, anastacio_box_impostor
    scene.game_settings.use_shading_nodes = True
    scene.world.horizon_color = (0.25, 0.32, 0.42)

    def nos(nome):
        m = bpy.data.materials.new(nome)
        m.use_nodes = True
        m.node_tree.nodes.clear()
        return m

    m_parede = nos('parede_pbr')
    bsdf = m_parede.node_tree.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Base Color'].default_value = (0.45, 0.16, 0.09, 1.0)
    bsdf.inputs['Roughness'].default_value = 0.8
    saida = m_parede.node_tree.nodes.new('ShaderNodeOutputMaterial')
    m_parede.node_tree.links.new(bsdf.outputs['BSDF'], saida.inputs['Surface'])
    m_vidro = nos('janela_pbr')
    anastacio_interior_bake._setup_nodes(
        m_vidro, anastacio_box_impostor._impostor_text('interior_room.glsl'),
        [('ROOM', t_quarto.image, 0.0), ('MIDDLE', t_sofa.image, 0.6), ('FRONT', t_cortina.image, 0.12)], 1.0, 0.5)
    arvore = m_vidro.node_tree
    no = next(n for n in arvore.nodes if n.bl_idname == 'ShaderNodeGLSLScript')
    no.inputs['Random Mirror'].default_value = 1.0
    no.inputs['Dark Rooms'].default_value = 0.2
    coord = next(n for n in arvore.nodes if n.bl_idname == 'ShaderNodeTexCoord')
    mapa = arvore.nodes.new('ShaderNodeMapping')
    mapa.inputs['Scale'].default_value = (2, 2, 1)
    arvore.links.new(coord.outputs['UV'], mapa.inputs['Vector'])
    arvore.links.new(mapa.outputs['Vector'], no.inputs['UV'])

    def predio(nome):
        """Cubo de lado 4; cada face lateral e o topo: moldura de parede e uma janela no meio."""
        base = cubo(nome, 2.0, m_parede)
        quads, janela = [], []
        for p_ in base.data.polygons:
            c = [Vector(base.data.vertices[i].co) for i in p_.vertices]
            ponto = lambda a, b: tuple((c[0] * (1 - a) + c[1] * a) * (1 - b) + (c[3] * (1 - a) + c[2] * a) * b)
            corte = (0.0, 0.12, 0.88, 1.0)
            for i in range(3):
                for j in range(3):
                    quads.append([ponto(corte[i], corte[j]), ponto(corte[i + 1], corte[j]),
                                  ponto(corte[i + 1], corte[j + 1]), ponto(corte[i], corte[j + 1])])
                    janela.append(i == 1 and j == 1)
        scene.objects.unlink(base)
        ob = malha(nome + '_', quads, m_parede)
        ob.name = nome
        ob.data.materials.append(m_vidro)
        for p_, e_janela in zip(ob.data.polygons, janela):
            p_.material_index = 1 if e_janela else 0
        return ob

    sol = bpy.data.lamps.new('sol', 'SUN')
    sol.energy = 2.0
    luz = bpy.data.objects.new('sol', sol)
    scene.objects.link(luz)
    luz.rotation_euler = (math.radians(50), 0.0, math.radians(35))
    real = predio('predio')
    card = assar_impostor(predio('copia'), True)
    real.location = (-3.0, 0, 0)
    card.location = (3.0, 0, 0)
    olhar((0, -12.0, 1.5), (0, 0, 0))
    balancar((0.0, 0.0, 0.0), 12.0)
elif VARIANTE != 'demo':
    centros = [((i - (COLUNAS - 1) / 2) * PASSO, (j - (LINHAS - 1) / 2) * PASSO)
               for i in range(COLUNAS) for j in range(LINHAS)]
    # a face da frente de todos fica no plano y = 0; a camera ve COLUNAS * PASSO de largura
    olhar((0, -COLUNAS * PASSO / 2, 0), (0, 0, 0))
    if VARIANTE in ('textura', 'interior', 'camadas'):
        slots = {'textura': [(t_quarto, 'UV', {})], 'interior': SLOTS_QUARTO, 'camadas': SLOTS_CAMADAS}[VARIANTE]
        malha('paredes', [parede(x, z, 1.0) for x, z in centros], material(VARIANTE, slots))
    else:
        base = cubo('predio', 1.0, m_fachada)
        if VARIANTE == 'impostor':
            base = assar_impostor(base)
        else:
            m_fachada.use_instancing = True
        for k, (x, z) in enumerate(centros):
            if k:
                copia(base, (x, 1.0, z))
        base.location = (centros[0][0], 1.0, centros[0][1])
else:
    # predio de perto: fachada de 4 x 3 janelas, cada uma um comodo diferente (espelho e luz apagada)
    sorteio = {'scale': (4, 3, 1), 'interior_random_mirror': 1.0, 'interior_dark_rooms': 0.2}
    slots = [(t_quarto, 'INTERIOR', sorteio)] + SLOTS_CAMADAS[1:]
    vidro = malha('vidro', [[(-9.0, 0, 0), (-1.0, 0, 0), (-1.0, 0, 6), (-9.0, 0, 6)]], material('janela', slots))
    m_moldura = material('moldura', [])
    m_moldura.diffuse_color = (0.35, 0.17, 0.12)
    barras = []
    for i in range(5):
        x = -9.0 + 2.0 * i
        barras.append([(x - 0.18, -0.01, -0.18), (x + 0.18, -0.01, -0.18), (x + 0.18, -0.01, 6.18), (x - 0.18, -0.01, 6.18)])
    for j in range(4):
        z = 2.0 * j
        barras.append([(-9.18, -0.02, z - 0.18), (-0.82, -0.02, z - 0.18), (-0.82, -0.02, z + 0.18), (-9.18, -0.02, z + 0.18)])
    malha('molduras', barras, m_moldura)
    card = assar_impostor(cubo('predio', 1.5, m_fachada))
    card.location = (3.0, 2.0, 1.5)
    for pos in ((6.8, 5.0, 1.5), (2.0, 9.0, 1.5), (8.0, 12.0, 1.5), (-3.0, 14.0, 1.5), (12.0, 8.0, 1.5), (4.0, 17.0, 1.5)):
        copia(card, pos)
    chao = material('chao', [])
    chao.diffuse_color = (0.16, 0.18, 0.2)
    malha('chao', [[(-30, -20, -0.2), (30, -20, -0.2), (30, 30, -0.2), (-30, 30, -0.2)]], chao)
    olhar((-1.0, -11.0, 3.5), (-0.5, 0, 2.8))
    # camera balancando em volta do alvo, para a paralaxe aparecer sem tocar em nada
    texto = bpy.data.texts.new('gira.py')
    texto.from_string('''import math
import Range
from mathutils import Vector

def tick(cont):
    cam = cont.owner
    cam['t'] = cam.get('t', 0.0) + 1.0 / 60.0
    a = 0.7 * math.sin(cam['t'] * 0.6)
    alvo = Vector((-0.5, 0.0, 2.8))
    pos = alvo + Vector((11.0 * math.sin(a), -11.0 * math.cos(a), 0.7))
    cam.worldPosition = pos
    cam.worldOrientation = (alvo - pos).to_track_quat('-Z', 'Y').to_matrix()
''')
    scene.game_settings.use_frame_rate = True
    scene.objects.active = cam
    cam.select = True
    bpy.ops.logic.sensor_add(type='ALWAYS', object=cam.name)
    bpy.ops.logic.controller_add(type='PYTHON', object=cam.name)
    sensor, ctrl = cam.game.sensors[-1], cam.game.controllers[-1]
    sensor.use_pulse_true_level = True
    ctrl.mode = 'MODULE'
    ctrl.module = 'gira.tick'
    sensor.link(ctrl)

bpy.ops.wm.save_as_mainfile(filepath=SAIDA)
