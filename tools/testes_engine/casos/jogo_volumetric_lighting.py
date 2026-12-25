"""Volumetric Lighting no jogo: Point, Spot (com sombra no cone) e Sun, na força medida na Range 1.8."""
import subprocess
from PIL import Image, ImageChops, ImageStat
import controle

# brilho médio do vermelho (0-255) medido na Range 1.8 de 20/12, na mesma cena
RANGE18 = {'point': 16.9, 'spot': 7.3, 'sun': 3.1}
SCRIPT = controle.RAIZ / 'tools/debug/cenas/criar_cena_volumetric_lighting.py'


def testar(t):
    r = subprocess.run([str(controle.EDITOR), '-b', '--factory-startup', '--python-exit-code', '1', '--python',
                        str(SCRIPT), '--', str(t.pasta)], capture_output=True, text=True, errors='replace', timeout=60)
    assert r.returncode == 0, (r.stdout + r.stderr)[-1500:]

    for luz, esperado in RANGE18.items():
        fotos = []
        for liga in ('on', 'off'):
            j = t.jogo(t.pasta / ('%s_%s.range' % (luz, liga)), largura=960, altura=540)
            j.esperar(frames=30)
            arq = str(t.pasta / ('%s_%s.png' % (luz, liga)))
            j.tela(arquivo=arq)
            j.fechar()
            fotos.append(Image.open(arq).convert('RGB'))
        brilho = ImageStat.Stat(ImageChops.subtract(*fotos)).mean[0]
        t.nota('%s %.1f (Range %.1f)' % (luz, brilho, esperado))
        assert abs(brilho - esperado) < 0.25 * esperado, '%s: brilho %.1f, na Range %.1f' % (luz, brilho, esperado)
        if luz == 'spot':
            # abaixo do cubo o cone fica na sombra dele
            sombra, luz_lado = fotos[0].getpixel((480, 380))[0], fotos[0].getpixel((400, 380))[0]
            assert sombra < luz_lado, 'cone sem a sombra do cubo: %d x %d' % (sombra, luz_lado)
