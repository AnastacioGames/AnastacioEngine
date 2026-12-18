"""Rotação do HDRI no World (Sky > Environment Image): girar world.environment_rotation direto, sem passar
pela prévia da 3D View, tem de mudar o fundo no jogo."""
from PIL import Image, ImageChops, ImageStat

CENA = '''
import bpy
from bl_operators.anastacio_world_environment import apply_environment
w = bpy.context.scene.world
apply_environment(bpy.context, bpy.utils.resource_path('LOCAL') + '/datafiles/studiolights/city.exr', None, None, None)
w.environment_rotation = %f
'''


def testar(t):
    fotos = {}
    for nome, rot in (('zero', 0.0), ('meia', 1.5708), ('volta', 3.14159)):
        j = t.jogo(t.gerar(CENA % rot, nome=nome), largura=640, altura=360)
        j.esperar(frames=30)
        fotos[nome] = str(t.pasta / (nome + '.png'))
        j.tela(arquivo=fotos[nome])
    diff = lambda a, b: ImageStat.Stat(ImageChops.difference(Image.open(fotos[a]).convert('L'),
                                                             Image.open(fotos[b]).convert('L'))).mean[0]
    t.nota('zero x meia %.1f, zero x volta %.1f' % (diff('zero', 'meia'), diff('zero', 'volta')))
    assert diff('zero', 'meia') > 5, 'rotação do World sem efeito no jogo'
    assert diff('zero', 'volta') > 5, 'rotação do World sem efeito no jogo (180 graus)'
