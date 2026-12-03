"""Painel Color Grading (Post Processing): valores neutros nao mudam a imagem, saturacao 0 deixa
cinza, temperatura puxa para o vermelho ou azul. Tipo NONE = so o grading, sem curva de tonemap."""

CENA = '''
import bpy
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete()
sc = bpy.context.scene
mat = bpy.data.materials.new('Cor'); mat.diffuse_color = (0.6, 0.2, 0.1); mat.use_shadeless = True
bpy.ops.mesh.primitive_plane_add(location=(0, 0, 0))
bpy.context.object.scale = (20, 20, 1); bpy.context.object.data.materials.append(mat)
bpy.ops.object.camera_add(location=(0, 0, 10))
sc.camera = bpy.context.object
fx = sc.game_settings
s = sc.scenefx_settings if hasattr(sc, 'scenefx_settings') else fx.scenefx_settings
s.use_tonemap = %s
if s.use_tonemap:
    t = s.tonemap
    t.shadertype = 'NONE'
    assert (t.saturation, t.gain, t.grade_gamma, t.temperature) == (1.0, 1.0, 1.0, 0.0)
    %s
'''


def cor(t, nome, ligado='True', ajuste='pass'):
    j = t.jogo(t.gerar(CENA % (ligado, ajuste), nome=nome))
    j.esperar(frames=20)
    foto = str(t.pasta / (nome + '.png'))
    j.tela(arquivo=foto)
    j.fechar()
    r = t.editor().pedir('py', codigo=(
        "img = bpy.data.images.load(%r); w, h = img.size; i = ((h // 2) * w + w // 2) * 4\n"
        "resultado = [round(v, 3) for v in img.pixels[i:i + 3]]" % foto))
    assert r['ok'], r
    t.nota('%s %s' % (nome, r['resultado']))
    return r['resultado']


def testar(t):
    base = cor(t, 'desligado', 'False')
    neutro = cor(t, 'neutro')
    cinza = cor(t, 'cinza', ajuste='t.saturation = 0.0')
    quente = cor(t, 'quente', ajuste='t.temperature = 1.0')
    assert max(abs(a - b) for a, b in zip(base, neutro)) < 0.02, (base, neutro)
    assert max(cinza) - min(cinza) < 0.02 < max(base) - min(base), (base, cinza)
    assert quente[0] > base[0] + 0.03 and quente[2] < base[2] - 0.005, (base, quente)
