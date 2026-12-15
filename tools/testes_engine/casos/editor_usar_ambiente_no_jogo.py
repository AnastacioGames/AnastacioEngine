"""Botão "Use in Game" da prévia de ambiente: grava o ambiente escolhido no World e o jogo mostra o fundo
com a rotação e a força escolhidas."""
from PIL import Image, ImageChops, ImageStat
from rodar import py

PREPARAR = '''
import bpy
for a in bpy.context.screen.areas:
    if a.type == 'VIEW_3D':
        sp = a.spaces.active
        sp.viewport_shade = 'MATERIAL'
        sp.environment_preview = %r
        sp.environment_rotation = %f
        sp.environment_strength = %f
        ov = dict(bpy.context.copy(), area=a, region=[r for r in a.regions if r.type == 'WINDOW'][0], space_data=sp)
        bpy.ops.world.use_environment_preview(ov)
w = bpy.context.scene.world
bpy.ops.wm.save_as_mainfile(filepath=r'%s')
resultado = [sp.environment_preview, w.use_sky_real, round(w.environment_rotation, 3), round(w.environment_strength, 3),
             w.texture_slots[0].texture.image.name, w.texture_slots[0].texture.image.packed_file is not None]
'''


def media(png):
    return ImageStat.Stat(Image.open(png).convert('L')).mean[0]


def testar(t):
    fotos = {}
    for nome, env, rot, forca in (('base', 'CITY', 0.0, 1.0), ('girado', 'CITY', 3.14159, 1.0),
                                  ('forte', 'CITY', 0.0, 3.0), ('deserto', 'DESERT', 0.0, 1.0)):
        e = t.editor(t.gerar("bpy.context.scene.world.sky_type = 'ATMOSPHERIC'"))
        arquivo = str(t.pasta / (nome + '.range'))
        info = py(e, PREPARAR % (env, rot, forca, arquivo))
        t.nota('%s: %s' % (nome, info))
        assert info[0] == 'SCENE' and info[1] and info[5], info
        j = t.jogo(arquivo, largura=640, altura=360)
        j.esperar(frames=30)
        fotos[nome] = str(t.pasta / (nome + '.png'))
        j.tela(arquivo=fotos[nome])
    diff = lambda a, b: ImageStat.Stat(ImageChops.difference(Image.open(fotos[a]).convert('L'),
                                                             Image.open(fotos[b]).convert('L'))).mean[0]
    t.nota('médias ' + ', '.join('%s %.1f' % (n, media(p)) for n, p in fotos.items()))
    assert diff('base', 'deserto') > 10, 'o ambiente escolhido não chegou ao jogo'
    assert diff('base', 'girado') > 5, 'rotação sem efeito no jogo'
    assert media(fotos['forte']) > media(fotos['base']) + 5, 'força sem efeito no jogo'
