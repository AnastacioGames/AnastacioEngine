"""Imagem própria na prévia de ambiente: o caminho escolhido vira o ambiente "Custom Image" (fundo e luz),
trocar a imagem recarrega, e "Use in Game" grava a imagem própria no World."""
from PIL import Image, ImageChops, ImageStat
from rodar import py
from casos.editor_previa_ambiente import CENA, RENDER


def panorama(caminho, cor_cima, cor_baixo):
    img = Image.new('RGB', (512, 256))
    for y in range(256):
        img.paste(cor_cima if y < 128 else cor_baixo, (0, y, 512, y + 1))
    img.save(caminho)


def media(png):
    return ImageStat.Stat(Image.open(png).convert('RGB')).mean


def testar(t):
    azul, vermelho = str(t.pasta / 'azul.png'), str(t.pasta / 'vermelho.png')
    panorama(azul, (20, 60, 255), (10, 20, 120))
    panorama(vermelho, (255, 40, 20), (120, 10, 10))
    e = t.editor(t.gerar(CENA))

    def foto(nome, imagem):
        png = str(t.pasta / (nome + '.png'))
        py(e, "import bpy\nfor a in bpy.context.screen.areas:\n"
              "    if a.type == 'VIEW_3D': a.spaces.active.environment_image = r'%s'\n" % imagem)
        info = py(e, RENDER % ('CUSTOM', 0.0, 1.0, 1.0, False, png))
        return png

    a, v = media(foto('azul', azul)), media(foto('vermelho', vermelho))
    t.nota('azul %s, vermelho %s' % ([round(x) for x in a], [round(x) for x in v]))
    assert a[2] > a[0] + 15, 'a imagem azul não apareceu'
    assert v[0] > v[2] + 15, 'trocar a imagem não recarregou'
    r = py(e, '''
import bpy
for a in bpy.context.screen.areas:
    if a.type == 'VIEW_3D':
        sp = a.spaces.active
        ov = dict(bpy.context.copy(), area=a, region=[x for x in a.regions if x.type == 'WINDOW'][0], space_data=sp)
        bpy.ops.world.use_environment_preview(ov)
w = bpy.context.scene.world
resultado = [sp.environment_preview, w.texture_slots[0].texture.image.name, w.texture_slots[0].texture.image.packed_file is not None]
''')
    t.nota('Use in Game: %s' % (r,))
    assert r[0] == 'SCENE' and r[1] == 'vermelho.png' and r[2], r
