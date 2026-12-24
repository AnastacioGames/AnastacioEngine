"""logic.transitionScene(): FADE passa pela cor e CROSSFADE mistura a cena antiga com a nova.
A tela da cena A é vermelha e a da cena B é verde; o HUD (cena sobreposta) não existe aqui."""
import time

from PIL import Image

CENA = '''
import bpy

def montar(cena, cor):
    for ob in list(cena.objects):
        cena.objects.unlink(ob)
    mat = bpy.data.materials.new('Mat' + cena.name)
    mat.use_shadeless = True
    mat.diffuse_color = cor
    malha = bpy.data.meshes.new('Plano' + cena.name)
    malha.from_pydata([(-20, -20, 0), (20, -20, 0), (20, 20, 0), (-20, 20, 0)], [], [(0, 1, 2, 3)])
    malha.materials.append(mat)
    cena.objects.link(bpy.data.objects.new('Plano' + cena.name, malha))
    dados = bpy.data.cameras.new('Camera' + cena.name)
    camera = bpy.data.objects.new('Camera' + cena.name, dados)
    camera.location = (0, 0, 5)
    cena.objects.link(camera)
    cena.camera = camera
    cena.render.engine = 'BLENDER_GAME'

a = bpy.context.scene
a.name = 'A'
b = bpy.data.scenes.new('B')
montar(a, (1, 0, 0))
montar(b, (0, 1, 0))
montar(bpy.data.scenes.new('C'), (0, 0, 1))
'''

DURACAO = 4.0


def pixel(t, j, nome):
    arquivo = str(t.pasta / (nome + '.png'))
    j.tela(arquivo=arquivo)
    # O PNG é gravado em segundo plano: o arquivo aparece antes de estar completo.
    for tentativa in range(100):
        try:
            cor = Image.open(arquivo).convert('RGB').getpixel((640, 360))
            break
        except OSError:
            time.sleep(0.05)
    else:
        raise AssertionError('captura incompleta: ' + arquivo)
    t.nota('%s %s' % (nome, cor))
    return cor


def pixel_ate(t, j, nome, inicio, condicao):
    """Captura até `condicao(cor)`: o motor avança no máximo 0,1 s por frame, por isso em máquinas lentas
    a transição acaba depois do tempo de relógio."""
    while True:
        cor = pixel(t, j, nome)
        if condicao(cor):
            return cor
        assert time.time() < inicio + 30.0, (nome, cor)


def cenas(j):
    return [c['nome'] for c in j.estado()['cenas']]


def transicao(j, nome, efeito, duracao=DURACAO):
    codigo = 'resultado = logic.transitionScene(%r, effect=%r, duration=%r)' % (nome, efeito, duracao)
    return j.py(codigo=codigo)


def esperar_ate(inicio, segundos):
    time.sleep(max(0.0, inicio + segundos - time.time()))


def testar(t):
    j = t.jogo(t.gerar(CENA))
    j.esperar(frames=15)
    antes = pixel(t, j, 'antes')
    assert antes[0] > 150 and antes[1] < 80, antes

    assert transicao(j, 'NaoExiste', 'FADE') is False
    assert transicao(j, 'B', 'NAO_EXISTE') is False

    assert transicao(j, 'B', 'FADE') is True
    inicio = time.time()
    esperar_ate(inicio, DURACAO * 0.25)
    cor = pixel(t, j, 'fade_25')
    assert 40 < cor[0] < antes[0] - 40 and cor[1] < 40, 'cena antiga escurecendo: %s' % (cor,)
    assert cenas(j) == ['B'], cenas(j)
    esperar_ate(inicio, DURACAO * 0.75)
    cor = pixel(t, j, 'fade_75')
    assert cor[0] < 40 and cor[1] > 40, 'cena nova clareando: %s' % (cor,)
    pixel_ate(t, j, 'fade_fim', inicio, lambda c: c[1] > 150 and c[0] < 80)

    assert transicao(j, 'A', 'CROSSFADE') is True
    inicio = time.time()
    esperar_ate(inicio, DURACAO * 0.5)
    cor = pixel(t, j, 'crossfade_50')
    assert cor[0] > 60 and cor[1] > 60, 'as duas cenas misturadas: %s' % (cor,)
    # No fim sobra só a cena nova, sem restos da antiga.
    pixel_ate(t, j, 'crossfade_fim', inicio, lambda c: c[0] > 200 and c[1] < 30)

    # Duração zero é a troca simples.
    assert transicao(j, 'B', 'FADE', 0.0) is True
    j.esperar(frames=3)
    cor = pixel(t, j, 'sem_efeito')
    assert cor[1] > 150 and cor[0] < 80, cor

    # Outra troca no mesmo frame vence: sem efeito, e a transição pedida é descartada.
    j.py(codigo="logic.transitionScene('A', duration=4.0); logic.getCurrentScene().replace('C')")
    j.esperar(frames=6)
    cor = pixel(t, j, 'disputa')
    assert cor[2] > 150 and cor[0] < 80, cor
    assert cenas(j) == ['C'], cenas(j)

    # Outra troca agendada depois de a cena antiga já ter sido copiada também vence.
    j.py(codigo="logic.getCurrentScene().replace('A')")
    j.esperar(frames=6)
    j.py(codigo="""
cena = logic.getCurrentScene()
def outra():
    cena.pre_draw.remove(outra)
    cena.replace('C')
cena.pre_draw.append(outra)
logic.transitionScene('B', effect='CROSSFADE', duration=4.0)
""")
    j.esperar(frames=6)
    cor = pixel(t, j, 'disputa_depois')
    assert cor[2] > 150 and cor[0] < 80, cor
    assert cenas(j) == ['C'], cenas(j)

    # Render desligado logo após o pedido: a cena troca mesmo assim.
    j.py(codigo="logic.transitionScene('A', duration=4.0); logic.setRender(False)")
    time.sleep(0.5)
    nomes = cenas(j)
    j.py(codigo="logic.setRender(True)")
    assert nomes == ['A'], nomes

    # Cada efeito, no meio do caminho, mostra as duas cenas (shader inválido trocaria direto).
    destinos = ['A', 'B']
    j.py(codigo="logic.getCurrentScene().replace('B')")
    j.esperar(frames=6)
    for indice, efeito in enumerate(['WIPE', 'SLIDE', 'CIRCLE', 'BLINDS', 'PIXELIZE', 'DISSOLVE', 'SWIRL', 'CLOCK', 'ZOOM', 'GLITCH']):
        destino = destinos[indice % 2]
        assert transicao(j, destino, efeito, 3.0) is True
        # O motor avança no máximo 0,1 s por frame: em máquinas lentas a transição demora mais
        # que o relógio, por isso captura até ver o meio e o fim em vez de usar instantes fixos.
        inicio = time.time()
        while True:
            pixel(t, j, efeito.lower())
            faixas = Image.open(str(t.pasta / (efeito.lower() + '.png'))).convert('RGB').getextrema()
            if faixas[0][1] > 60 and faixas[1][1] > 60:
                break
            assert time.time() < inicio + 10.0, (efeito, faixas)
        while True:
            cor = pixel(t, j, efeito.lower() + '_fim')
            if cor[indice % 2] > 150 and cor[1 - indice % 2] < 80:
                break
            assert time.time() < inicio + 15.0, (efeito, cor)

