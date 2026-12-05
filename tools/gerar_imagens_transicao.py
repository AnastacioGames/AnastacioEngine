# SPDX-License-Identifier: GPL-2.0-or-later
"""Gera as imagens de exemplo (A e B) da prévia de transições. Precisa do Pillow.

Grava release/scripts/modules/anastacio_transition_{a,b}.bin: RGBA comprimido com zlib,
linha de baixo primeiro, para o editor enviar direto ao OpenGL.
Com um argumento, salva também PNGs nessa pasta para conferir.
"""
import os
import sys
import zlib

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONTE = os.path.join(RAIZ, 'source', 'release', 'datafiles', 'roboto_medium.ttf')
DESTINO = os.path.join(RAIZ, 'source', 'release', 'scripts', 'modules')

LARGURA, ALTURA = 384, 216  # o mesmo SIZE do operador
S = 4  # desenhado maior e reduzido, para as bordas ficarem lisas

OURO = ((0.0, (255, 241, 184)), (0.35, (240, 196, 92)), (0.55, (176, 128, 42)),
        (0.75, (232, 188, 86)), (1.0, (150, 104, 32)))


def degrade(paradas, t):
    for (t0, c0), (t1, c1) in zip(paradas, paradas[1:]):
        if t <= t1:
            k = min(max((t - t0) / (t1 - t0), 0.0), 1.0)
            return tuple(int(a + (b - a) * k + 0.5) for a, b in zip(c0, c1))
    return paradas[-1][1]


def ouro(tamanho, topo, base):
    """Faixa dourada vertical entre as linhas topo e base."""
    coluna = Image.new('RGB', (1, tamanho[1]))
    coluna.putdata([degrade(OURO, (y - topo) / (base - topo)) for y in range(tamanho[1])])
    return coluna.resize(tamanho)


def losango(d, x, y, r):
    d.polygon([(x, y - r), (x + r, y), (x, y + r), (x - r, y)], fill=255)


def imagem(letra, centro, borda):
    w, h = LARGURA * S, ALTURA * S
    # fundo: claro atrás da letra, escuro nos cantos
    raio = Image.radial_gradient('L').resize((int(w * 1.3), int(h * 1.7)))
    raio = raio.crop(((raio.width - w) // 2, (raio.height - h) // 2 + 16 * S,
                      (raio.width - w) // 2 + w, (raio.height - h) // 2 + 16 * S + h))
    img = Image.composite(Image.new('RGB', (w, h), borda), Image.new('RGB', (w, h), centro), raio)

    # detalhes dourados: moldura dupla, cantos e divisória
    mascara = Image.new('L', (w, h), 0)
    d = ImageDraw.Draw(mascara)
    d.rectangle([8 * S, 8 * S, w - 8 * S - 1, h - 8 * S - 1], outline=255, width=2 * S)
    d.rectangle([13 * S, 13 * S, w - 13 * S - 1, h - 13 * S - 1], outline=150, width=S)
    for x, sx in ((19 * S, 1), (w - 19 * S, -1)):
        for y, sy in ((19 * S, 1), (h - 19 * S, -1)):
            d.line([(x, y), (x + sx * 30 * S, y)], fill=255, width=2 * S)
            d.line([(x, y), (x, y + sy * 30 * S)], fill=255, width=2 * S)
            losango(d, x + sx * 8 * S, y + sy * 8 * S, 4 * S)
    for x, sx in ((w // 2 - 118 * S, 1), (w // 2 + 118 * S, -1)):
        losango(d, x, 178 * S, 4 * S)
        d.line([(x - sx * 40 * S, 178 * S), (x - sx * 8 * S, 178 * S)], fill=255, width=S)
    for x in (62 * S, w - 62 * S):
        losango(d, x, 88 * S, 9 * S)
        for dy in (-24, 24):
            losango(d, x, (88 + dy) * S, 4 * S)
    img.paste(ouro((w, h), 0, h), (0, 0), mascara)

    # letra e nome, com sombra
    for texto, tamanho, y in ((letra, 168, 90), ('Anastacio Engine', 23, 178)):
        fonte = ImageFont.truetype(FONTE, tamanho * S)
        mascara = Image.new('L', (w, h), 0)
        d = ImageDraw.Draw(mascara)
        contorno = 3 * S if texto == letra else 0
        d.text((w // 2, y * S), texto, font=fonte, fill=255, anchor='mm', stroke_width=contorno // 2,
               stroke_fill=255)
        topo, base = d.textbbox((w // 2, y * S), texto, font=fonte, anchor='mm')[1::2]
        sombra = ImageChops.offset(mascara, 2 * S, 3 * S).filter(ImageFilter.GaussianBlur(3 * S))
        img.paste((0, 0, 0), (0, 0), sombra.point(lambda v: v * 7 // 10))
        if contorno:  # fio claro em volta da letra
            fio = mascara.filter(ImageFilter.MaxFilter(contorno | 1))
            img.paste((255, 236, 170), (0, 0), fio)
        img.paste(ouro((w, h), topo, base), (0, 0), mascara)
    return img.resize((LARGURA, ALTURA), Image.LANCZOS)


def main():
    imagens = (('a', imagem('A', (38, 78, 150), (8, 14, 38))),
               ('b', imagem('B', (140, 30, 60), (32, 6, 20))))
    for nome, img in imagens:
        dados = img.convert('RGBA').transpose(Image.FLIP_TOP_BOTTOM).tobytes()
        with open(os.path.join(DESTINO, 'anastacio_transition_%s.bin' % nome), 'wb') as saida:
            saida.write(zlib.compress(dados, 9))
        if len(sys.argv) > 1:
            img.save(os.path.join(sys.argv[1], nome + '.png'))
    if len(sys.argv) > 1:
        ambas = Image.new('RGB', (1556, 432), (20, 20, 20))
        for i, (nome, img) in enumerate(imagens):
            ambas.paste(img.resize((768, 432), Image.LANCZOS), (i * 788, 0))
        ambas.save(os.path.join(sys.argv[1], 'ambas.png'))


if __name__ == '__main__':
    main()
