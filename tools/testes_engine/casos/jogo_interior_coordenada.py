"""Coordenada de textura "Interior": uma foto de comodo em perspectiva de um ponto, num plano.
Com a camera no ponto de onde a "foto" foi tirada, a tela tem de repetir a foto; de lado, as
paredes aparecem em paralaxe. Repete com o plano girado e esticado, e com grade 2x2 de comodos.
Por fim, camadas (movel e cortina) em cartoes dentro do comodo, que seguem o slot do comodo."""
import time
from PIL import Image

# fundo azul no centro (metade do lado), esquerda vermelha, direita verde, piso amarelo, teto magenta
CENA = '''
import mathutils
N = 256
img = bpy.data.images.new("quarto", N, N)
px = []
for j in range(N):
    for i in range(N):
        x, y = (i + 0.5) / N * 2 - 1, (j + 0.5) / N * 2 - 1
        if max(abs(x), abs(y)) < 0.5: c = (0.0, 0.0, 1.0)
        elif abs(x) > abs(y): c = (1.0, 0.0, 0.0) if x < 0 else (0.0, 1.0, 0.0)
        else: c = (1.0, 1.0, 0.0) if y < 0 else (1.0, 0.0, 1.0)
        px += [c[0], c[1], c[2], 1.0]
img.pixels = px
img.pack(as_png=True)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.context.scene.render.engine = 'BLENDER_GAME'
bpy.ops.mesh.primitive_plane_add(radius=1, location=(0, 0, 0))
p = bpy.context.object
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.uv.unwrap()
bpy.ops.object.mode_set(mode='OBJECT')
uvs = p.data.uv_layers.active.data
for loop in p.data.loops:
    co = p.data.vertices[loop.vertex_index].co
    uvs[loop.index].uv = ((co.x + 1) / 2, (co.y + 1) / 2)
tex = bpy.data.textures.new("quarto", 'IMAGE')
tex.image = img
mat = bpy.data.materials.new("interior")
mat.use_shadeless = True
slot = mat.texture_slots.add()
slot.texture = tex
slot.texture_coords = 'INTERIOR'
slot.interior_depth = 1.0
slot.interior_back_wall = 0.5
%(extra)s
slot.scale = (%(grade)d, %(grade)d, 1)
p.data.materials.append(mat)
cam_data = bpy.data.cameras.new("c")
cam_data.lens = 16.0
cam = bpy.data.objects.new("c", cam_data)
bpy.context.scene.objects.link(cam)
bpy.context.scene.camera = cam
rot = mathutils.Euler(%(giro)r).to_matrix()
p.rotation_euler = %(giro)r
p.scale = (%(escala)f, %(escala)f, 1)
cam.location = rot * mathutils.Vector(%(camera)r)
cam.rotation_euler = %(giro)r
'''

# camada: retangulo (x0, x1, y0, y1) opaco em coordenadas -1..1 da secao do comodo, resto transparente
CAMADA = '''
def camada(nome, cor, ret, profundidade):
    im = bpy.data.images.new(nome, N, N, alpha=True)
    px = []
    for j in range(N):
        for i in range(N):
            x, y = (i + 0.5) / N * 2 - 1, (j + 0.5) / N * 2 - 1
            px += list(cor) + [1.0] if ret[0] < x < ret[1] and ret[2] < y < ret[3] else [0.0, 0.0, 0.0, 0.0]
    im.pixels = px
    im.pack(as_png=True)
    t = bpy.data.textures.new(nome, 'IMAGE')
    t.image = im
    s = mat.texture_slots.add()
    s.texture = t
    s.texture_coords = 'INTERIOR'
    s.interior_layer = profundidade
'''
# na ordem da pilha: a mais funda primeiro
MOVEL = ((-0.6, 0.2, -1.0, 0.0), 0.6, 'branco')
CORTINA = ((0.4, 1.0, -1.0, 1.0), 0.15, 'preto')

# pontos (u, v) da foto, v para cima
PONTOS = {'azul': (0.5, 0.5), 'vermelho': (0.1, 0.5), 'verde': (0.9, 0.5),
          'amarelo': (0.5, 0.1), 'magenta': (0.5, 0.9), 'azul ': (0.3, 0.3), 'azul  ': (0.7, 0.7)}


def nome_cor(c):
    r, g, b = [v > 128 for v in c]
    return {(0, 0, 1): 'azul', (1, 0, 0): 'vermelho', (0, 1, 0): 'verde',
            (1, 1, 0): 'amarelo', (1, 0, 1): 'magenta',
            (1, 1, 1): 'branco', (0, 0, 0): 'preto'}.get((r, g, b), str(c))


def abrir(arq):
    # o jogo pode ainda estar gravando o PNG: tenta ate decodificar inteiro
    for _ in range(30):
        try:
            return Image.open(arq).convert('RGB')
        except (OSError, SyntaxError):
            time.sleep(0.3)
    return Image.open(arq).convert('RGB')


def rodar(t, nome, grade=1, giro=(0.0, 0.0, 0.0), escala=1.0, camera=(0.0, 0.0, 2.0), extra=''):
    j = t.jogo(t.gerar(CENA % {'grade': grade, 'giro': giro, 'escala': escala, 'camera': camera, 'extra': extra}, nome=nome))
    j.esperar(frames=5)
    arq = str(t.pasta / (nome + '.png'))
    j.tela(arquivo=arq)
    im = abrir(arq)
    j.fechar()
    return im


def conferir(t, nome, im, metade, centros=((0.0, 0.0),)):
    w, h = im.size
    # lente 16 / sensor 32: o plano de lado 2*metade a distancia d ocupa metade/d da largura
    lado = w * metade
    erros = []
    for cx, cy in centros:
        for cor, (u, v) in PONTOS.items():
            x = w / 2 + cx * lado + (u - 0.5) * lado / len(centros) ** 0.5
            y = h / 2 - cy * lado - (v - 0.5) * lado / len(centros) ** 0.5
            lido = nome_cor(im.getpixel((int(x), int(y))))
            if lido != cor.strip():
                erros.append((nome, (cx, cy), cor.strip(), lido))
    return erros


def esperado(x, y, cam, grade, camadas=()):
    """Cor vista no ponto (x, y) do plano (lado 2) pela camera em cam; profundidade = lado do comodo."""
    cw = 2.0 / grade
    p = [((v + 1) / cw % 1) * 2 - 1 for v in (x, y)]
    d = [(x - cam[0]) * 2 / cw, (y - cam[1]) * 2 / cw, cam[2] / cw]
    ts = [((1 if d[i] > 0 else -1) - p[i]) / d[i] for i in (0, 1) if d[i]]
    t = min(ts + [1 / d[2]])
    for (x0, x1, y0, y1), prof, cor in reversed(camadas):  # a mais proxima primeiro
        if prof / d[2] < t:  # antes de bater numa parede
            q = [p[i] + d[i] * prof / d[2] for i in (0, 1)]
            if x0 < q[0] < x1 and y0 < q[1] < y1:
                return cor
    z = d[2] * t
    escala = 1 / (1 + z)  # back wall 0.5
    u, v = [(p[i] + d[i] * t) * escala for i in (0, 1)]
    if max(abs(u), abs(v)) < 0.5:
        return 'azul'
    if abs(u) > abs(v):
        return 'vermelho' if u < 0 else 'verde'
    return 'amarelo' if v < 0 else 'magenta'


def comparar(im, cam, grade, camadas=()):
    """Pixels longe das bordas das paredes (vizinhanca de 2 px de uma cor so) que nao batem."""
    w, h = im.size
    # a camera ve metade da largura = distancia (lente 16, sensor 32)
    px = lambda i, j: (cam[0] + ((i + 0.5) / w * 2 - 1) * cam[2], cam[1] - ((j + 0.5) - h / 2) / (w / 2) * cam[2])
    ruins, total = [], 0
    for j in range(0, h, 2):
        for i in range(0, w, 2):
            viz = [px(i + a, j + b) for a in (-2, 0, 2) for b in (-2, 0, 2)]
            if any(max(abs(x), abs(y)) >= 1 for x, y in viz):
                continue
            cores = {esperado(x, y, cam, grade, camadas) for x, y in viz}
            if len(cores) == 1:
                total += 1
                lido = nome_cor(im.getpixel((i, j)))
                if lido not in cores:
                    ruins.append((i, j, cores.pop(), lido))
    return ruins, total


def testar(t):
    # camera no ponto da foto: distancia = profundidade do comodo = 2
    frente = rodar(t, 'frente')
    erros = conferir(t, 'frente', frente, 0.5)
    t.nota('frente %d erros' % len(erros))
    assert not erros, erros
    # plano girado e esticado 2x, camera junto: a mesma imagem
    girado = rodar(t, 'girado', giro=(1.2, 0.4, 0.9), escala=2.0, camera=(0.0, 0.0, 4.0))
    erros = conferir(t, 'girado', girado, 0.5)
    t.nota('girado %d erros' % len(erros))
    assert not erros, erros
    # de lado: o centro da janela deixa de ser a parede do fundo
    lado = rodar(t, 'lado', camera=(1.9, 0.0, 2.0))
    w, h = lado.size
    cores = {nome_cor(lado.getpixel((x, h // 2))) for x in range(0, w, 4)}
    t.nota('lado %s' % sorted(cores))
    assert 'azul' in cores and ('vermelho' in cores or 'verde' in cores), cores
    # grade 2x2 com a camera fora de qualquer alinhamento: cada pixel contra um tracado de raio em Python
    cam = (0.31, 0.17, 2.0)
    grade = rodar(t, 'grade', grade=2, camera=cam)
    ruins, total = comparar(grade, cam, 2)
    t.nota('grade %d de %d pixels fora' % (len(ruins), total))
    assert len(ruins) < total / 5000, (len(ruins), ruins[:5])  # so pontas de parede com 1 px
    # luz apagada em todos os comodos
    escuro = rodar(t, 'escuro', extra='slot.interior_dark_rooms = 1.0')
    c = escuro.getpixel((escuro.size[0] // 2, escuro.size[1] // 2))
    assert 10 < c[2] < 90, c
    # espelhar: com forca 1, metade dos comodos (sorteio) troca esquerda e direita
    espelho = rodar(t, 'espelho', grade=4, extra='slot.interior_random_mirror = 1.0', camera=(0.31, 0.17, 2.0))
    # atlas 2 x 1: cada comodo mostra so metade da imagem (a esquerda nao tem verde, a direita nao tem vermelho)
    atlas = rodar(t, 'atlas', grade=4, extra='slot.interior_atlas_x = 2', camera=(0.31, 0.17, 2.0))
    # movel e cortina: as camadas nao definem escala, herdam a grade 2x2 do slot do comodo
    extra = CAMADA + "".join("camada(%r, %r, %r, %r)\n" % (c, rgb, ret, prof) for (ret, prof, c), rgb in
                             ((MOVEL, (1.0, 1.0, 1.0)), (CORTINA, (0.0, 0.0, 0.0))))
    camadas = rodar(t, 'camadas', grade=2, camera=cam, extra=extra)
    ruins, total = comparar(camadas, cam, 2, (MOVEL, CORTINA))
    t.nota('camadas %d de %d pixels fora' % (len(ruins), total))
    assert len(ruins) < total / 2000, (len(ruins), ruins[:8])
