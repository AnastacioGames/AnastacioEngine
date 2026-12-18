"""API Python do jogo: world.environmentRotation / environmentStrength (KX_WorldInfo) giram e clareiam o HDRI
do World em tempo de execução, sem recompilar shader."""
from PIL import Image, ImageChops, ImageStat

CENA = '''
import bpy
from bl_operators.anastacio_world_environment import apply_environment
apply_environment(bpy.context, bpy.utils.resource_path('LOCAL') + '/datafiles/studiolights/city.exr', None, None, None)
'''


def testar(t):
    j = t.jogo(t.gerar(CENA, nome='api'), largura=640, altura=360)
    j.esperar(frames=30)
    fotos = {}

    def foto(nome):
        j.esperar(frames=10)
        fotos[nome] = str(t.pasta / (nome + '.png'))
        j.tela(arquivo=fotos[nome])

    leitura = j.py(codigo="w = cena().world\nresultado = [w.environmentRotation, w.environmentStrength]")
    assert abs(leitura[0]) < 1e-4 and abs(leitura[1] - 1.0) < 1e-4, leitura
    foto('zero')
    j.py(codigo="cena().world.environmentRotation = 3.14159")
    foto('girado')
    j.py(codigo="cena().world.environmentRotation = 0.0")
    foto('volta')
    j.py(codigo="cena().world.environmentStrength = 3.0")
    foto('forte')
    lido = j.py(codigo="resultado = cena().world.environmentStrength")
    d = lambda a, b: ImageStat.Stat(ImageChops.difference(Image.open(fotos[a]).convert('L'),
                                                          Image.open(fotos[b]).convert('L'))).mean[0]
    t.nota('zero x girado %.1f, zero x volta %.1f, zero x forte %.1f, strength lida %s'
           % (d('zero', 'girado'), d('zero', 'volta'), d('zero', 'forte'), lido))
    assert d('zero', 'girado') > 5, 'environmentRotation sem efeito no jogo'
    assert d('zero', 'volta') < 2, 'voltar a rotação não restaurou a imagem'
    assert d('zero', 'forte') > 5, 'environmentStrength sem efeito no jogo'
    assert abs(lido - 3.0) < 1e-4, lido
