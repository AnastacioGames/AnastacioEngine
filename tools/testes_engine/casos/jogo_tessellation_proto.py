"""Prototipo de Tessellation: plano grande com a propriedade de jogo range_tess_proto.
Com 0 o plano e normal; com 1 (e GPU_tessellation_supported) a engine desenha com GL_PATCHES e
displacement por seno. O teste exige que as duas telas difiram e mede getProfileInfo."""
from PIL import Image

LIMIAR = 0.1  # diferenca media por canal (0-255) minima entre as duas telas

CENA = '''
import math
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
bpy.ops.mesh.primitive_plane_add(radius=30, location=(0, 0, 0))
plano = bpy.context.object
plano.name = "chao_tess"
mat = bpy.data.materials.new("chao")
mat.diffuse_color = (0.6, 0.7, 0.5)
plano.data.materials.append(mat)
bpy.ops.object.game_property_new(type='INT', name='range_tess_proto')
plano.game.properties['range_tess_proto'].value = %(valor)d
bpy.ops.object.lamp_add(type='SUN', location=(5, -5, 20))
bpy.context.object.rotation_euler = (math.radians(50), 0, math.radians(30))
bpy.ops.object.camera_add(location=(0, -25, 12))
cam = bpy.context.object
cam.rotation_euler = (math.radians(70), 0, 0)
bpy.context.scene.camera = cam
'''

LER = '''
p = logic.getProfileInfo()
resultado = {k: v[0] for k, v in p.items()}
'''


def abrir_img(arq):
    import time
    for _ in range(20):
        try:
            return Image.open(arq).convert('RGB')
        except OSError:
            time.sleep(0.3)
    raise AssertionError('imagem nao abriu: %s' % arq)


def rodar(t, valor, nome):
    j = t.jogo(t.gerar(CENA % {'valor': valor}, nome=nome))
    j.esperar(frames=60)
    arq = str(t.pasta / (nome + '.png'))
    j.tela(arquivo=arq)
    soma, n = {}, 6
    for _ in range(n):
        j.esperar(frames=20)
        r = j.py(codigo=LER)
        for k, v in r.items():
            try:
                soma[k] = soma.get(k, 0.0) + float(v)
            except Exception:
                pass
    j.fechar()
    return {k: round(v / n, 3) for k, v in soma.items()}, arq


def testar(t):
    # checagem de suporte numa cena rapida (a mesma cena, valor 0)
    j = t.jogo(t.gerar(CENA % {'valor': 0}, nome='tess_suporte'))
    j.esperar(frames=5)
    sup = j.py(codigo="resultado = logic.getRenderStats().get('tessellationSupported')")
    j.fechar()
    if not sup:
        t.nota('tessellationSupported = %s: GPU sem Tessellation, teste apenas passa' % sup)
        return
    p0, a0 = rodar(t, 0, 'tess_off')
    p1, a1 = rodar(t, 1, 'tess_on')
    t.nota('range_tess_proto=0 perfil: %s' % p0)
    t.nota('range_tess_proto=1 perfil: %s' % p1)
    i0, i1 = abrir_img(a0), abrir_img(a1)
    assert i0.size == i1.size, (i0.size, i1.size)
    d0, d1 = list(i0.getdata()), list(i1.getdata())
    tot = sum(abs(a[c] - b[c]) for a, b in zip(d0, d1) for c in range(3))
    dif = tot / (len(d0) * 3.0)
    t.nota('diferenca media de pixels = %.3f (limiar %.1f)' % (dif, LIMIAR))
    assert dif > LIMIAR, dif
