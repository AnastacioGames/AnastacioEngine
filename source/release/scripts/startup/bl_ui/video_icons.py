# ##### BEGIN GPL LICENSE BLOCK #####
#
#  This program is free software; you can redistribute it and/or
#  modify it under the terms of the GNU General Public License
#  as published by the Free Software Foundation; either version 2
#  of the License, or (at your option) any later version.
#
#  This program is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#  GNU General Public License for more details.
#
# ##### END GPL LICENSE BLOCK #####

# <pep8 compliant>

# Icones coloridos do Video Properties e do Sequencer, desenhados aqui com formas simples numa grade 32x32
# (origem embaixo a esquerda). icon(nome) serve para o layout; draw(nome, ...) para os botoes em bgl.
# Um PNG video_icons_png/<nome>.png (quadrado, fundo transparente) substitui o desenho do mesmo nome.

import atexit
import os
import struct
import zlib

import bgl
import bpy.utils.previews

WHITE = (0.93, 0.93, 0.95)
GRAY = (0.62, 0.64, 0.70)
RED = (0.95, 0.30, 0.30)
ORANGE = (1.0, 0.58, 0.15)
YELLOW = (1.0, 0.83, 0.22)
GREEN = (0.30, 0.82, 0.42)
TEAL = (0.20, 0.82, 0.78)
BLUE = (0.25, 0.62, 1.0)
PURPLE = (0.72, 0.47, 1.0)
PINK = (1.0, 0.45, 0.68)
DARK = (0.16, 0.17, 0.20)


# -- formas: cada uma devolve (teste(x, y), cor) ---------------------------------------------------

def box(x1, y1, x2, y2, color):
    return lambda x, y: x1 <= x <= x2 and y1 <= y <= y2, color


def disc(cx, cy, r, color):
    return lambda x, y: (x - cx) ** 2 + (y - cy) ** 2 <= r * r, color


def ring(cx, cy, r, width, color):
    return lambda x, y: (r - width) ** 2 <= (x - cx) ** 2 + (y - cy) ** 2 <= r * r, color


def line(x1, y1, x2, y2, width, color):
    dx, dy = x2 - x1, y2 - y1
    length = float(dx * dx + dy * dy) or 1.0

    def test(x, y):
        t = max(0.0, min(1.0, ((x - x1) * dx + (y - y1) * dy) / length))
        return (x - x1 - t * dx) ** 2 + (y - y1 - t * dy) ** 2 <= width * width / 4.0
    return test, color


def poly(color, *points):
    def test(x, y):
        inside = False
        previous = points[-1]
        for point in points:
            if (point[1] > y) != (previous[1] > y):
                if x < point[0] + (y - point[1]) / (previous[1] - point[1]) * (previous[0] - point[0]):
                    inside = not inside
            previous = point
        return inside
    return test, color


def star(cx, cy, r, color):
    return lambda x, y: abs(x - cx) ** 0.6 + abs(y - cy) ** 0.6 <= r ** 0.6, color


def _plus(cx, cy, r, color):
    return [line(cx - r, cy, cx + r, cy, 4, color), line(cx, cy - r, cx, cy + r, 4, color)]


def _picture(x1, y1, x2, y2):
    w, h = x2 - x1, y2 - y1
    return [box(x1, y1, x2, y2, BLUE), disc(x1 + w * 0.3, y1 + h * 0.7, h * 0.13, YELLOW),
            poly(GREEN, (x1, y1), (x1 + w * 0.4, y1 + h * 0.55), (x1 + w * 0.65, y1 + h * 0.25),
                 (x1 + w * 0.8, y1 + h * 0.45), (x2, y1 + h * 0.15), (x2, y1))]


def _note(dx, dy, color):
    return [disc(10 + dx, 8 + dy, 5, color), disc(23 + dx, 11 + dy, 5, color),
            line(14 + dx, 8 + dy, 14 + dx, 25 + dy, 3, color), line(27 + dx, 11 + dy, 27 + dx, 28 + dy, 3, color),
            line(14 + dx, 24 + dy, 27 + dx, 27 + dy, 5, color)]


def _speaker(color):
    return [box(3, 11, 10, 21, color), poly(color, (9, 11), (18, 3), (18, 29), (9, 21))]


def _clip(x1, x2, color, y1=9, y2=23):
    return [box(x1, y1, x2, y2, color)]


def _bin(color):
    return [box(8, 3, 24, 22, color), box(5, 23, 27, 27, color), box(12, 27, 20, 30, color),
            line(12, 7, 12, 18, 2, DARK), line(16, 7, 16, 18, 2, DARK), line(20, 7, 20, 18, 2, DARK)]


def _arrow(x1, x2, y, color, width=4):
    tip = 6 if x2 > x1 else -6
    return [line(x1, y, x2 - tip, y, width, color), poly(color, (x2 - tip, y + 6), (x2, y), (x2 - tip, y - 6))]


def _letter_a(x, y, w, h, color):
    """Um A com a barra do meio."""
    return [line(x + 2, y + 2, x + w / 2.0, y + h - 2, 4.5, color), line(x + w - 2, y + 2, x + w / 2.0, y + h - 2, 4.5, color),
            line(x + w * 0.28, y + h * 0.35, x + w * 0.72, y + h * 0.35, 3.5, color)]


def _frame(x1, y1, x2, y2, color):
    cx, cy = (x1 + x2) / 2.0, (y1 + y2) / 2.0
    return [box(x1, y1, x2, y2, WHITE), box(x1 + 2.5, y1 + 2.5, x2 - 2.5, y2 - 2.5, color),
            poly(WHITE, (cx - 4, cy - 5), (cx + 6, cy), (cx - 4, cy + 5))]


ICONS = {
    # secoes
    'project': [box(3, 4, 29, 21, GRAY), poly(YELLOW, (3, 22), (9, 22), (13, 29), (7, 29)),
                poly(YELLOW, (15, 22), (21, 22), (25, 29), (19, 29)), box(3, 19, 29, 23, ORANGE),
                poly(WHITE, (12, 7), (22, 11.5), (12, 16))],
    'media': _picture(2, 5, 30, 27),
    'strip': _clip(2, 17, BLUE, 19, 27) + _clip(12, 30, ORANGE, 5, 13) + [line(9, 2, 9, 30, 2.5, RED)],
    'look': [disc(16, 16, 14, (0.86, 0.72, 0.52)), disc(22, 8, 4.5, DARK), disc(10, 20, 3.4, RED),
             disc(17, 24, 3.4, YELLOW), disc(24, 19, 3.4, BLUE), disc(9, 11, 3.4, GREEN)],
    'sound': _speaker(TEAL) + [line(22, 11, 24, 16, 2.5, YELLOW), line(24, 16, 22, 21, 2.5, YELLOW),
                               line(26, 7, 29.5, 16, 2.5, ORANGE), line(29.5, 16, 26, 25, 2.5, ORANGE)],
    'performance': [disc(16, 14, 14, GRAY), disc(16, 14, 11, DARK), disc(7.5, 15, 2, GREEN), disc(16, 22, 2, YELLOW),
                    disc(24.5, 15, 2, RED), line(16, 12, 23, 19, 3, ORANGE), disc(16, 12, 3, WHITE)],
    'text': [poly(PINK, (2, 4), (12, 29), (20, 29), (30, 4), (23, 4), (16, 22), (9, 4)), box(10, 10, 22, 15, PINK)],
    'anim': [poly(PURPLE, (21, 26), (31, 16), (21, 6), (11, 16)), line(2, 16, 9, 16, 3, YELLOW),
             line(3, 23, 12, 23, 3, ORANGE), line(3, 9, 12, 9, 3, ORANGE)],
    'pin': [poly(GRAY, (11, 29), (21, 29), (19, 26), (19, 19), (25, 14), (7, 14), (13, 19), (13, 26)),
            line(16, 14, 16, 2, 2.5, GRAY)],
    'pinned': [poly(RED, (11, 29), (21, 29), (19, 26), (19, 19), (25, 14), (7, 14), (13, 19), (13, 26)),
               line(16, 14, 16, 2, 2.5, WHITE)],
    # formatos do projeto: moldura na proporcao de cada um
    'format_wide': _frame(1, 7, 31, 25, BLUE),
    'format_tall': _frame(7, 1, 25, 31, PINK),
    'format_square': _frame(4, 4, 28, 28, GREEN),
    'format_portrait': _frame(5, 2, 27, 30, ORANGE),
    # abas
    'font': _letter_a(-1, 4, 22, 25, WHITE) + [ring(24, 10, 7, 3.5, TEAL), line(30, 17, 30, 3, 3.5, TEAL)],
    'general': [disc(16, 16, 14, BLUE), disc(16, 23, 2.8, WHITE), box(13.5, 7, 18.5, 18, WHITE)],
    'folder': [poly(ORANGE, (2, 5), (2, 27), (12, 27), (15, 23), (30, 23), (30, 5)), box(2, 5, 30, 19, YELLOW)],
    'position': _arrow(16, 31, 16, BLUE, 3) + _arrow(16, 1, 16, BLUE, 3) + [
        line(16, 7, 16, 25, 3, GREEN), poly(GREEN, (10, 24), (16, 31), (22, 24)),
        poly(GREEN, (10, 8), (16, 1), (22, 8)), disc(16, 16, 3.5, WHITE)],
    'effects': [star(13, 14, 13, PURPLE), star(25, 25, 7, YELLOW)],
    'color': [disc(16, 21, 8, RED), disc(10.5, 11.5, 8, GREEN), disc(21.5, 11.5, 8, BLUE)],
    'modifiers': [poly(PINK, (16, 2), (31, 10), (16, 18), (1, 10)), poly(DARK, (16, 7), (31, 15), (16, 23), (1, 15)),
                  poly(YELLOW, (16, 9), (31, 17), (16, 25), (1, 17)), poly(DARK, (16, 14), (31, 22), (16, 30), (1, 22)),
                  poly(TEAL, (16, 16), (31, 24), (16, 31), (1, 24))],
    'transition': [box(11, 3, 29, 21, BLUE), box(3, 11, 21, 29, ORANGE)],
    # botoes
    'add': [disc(16, 16, 14, GREEN)] + _plus(16, 16, 8, WHITE),
    'remove': [disc(16, 16, 14, ORANGE), line(8, 16, 24, 16, 4, WHITE)],
    'clear': [disc(16, 16, 14, RED), line(10, 10, 22, 22, 4, WHITE), line(10, 22, 22, 10, 4, WHITE)],
    'folder_up': [poly(ORANGE, (2, 5), (2, 27), (12, 27), (15, 23), (30, 23), (30, 5)), box(2, 5, 30, 19, YELLOW),
                  poly(DARK, (10, 12), (16, 18), (22, 12)), line(16, 7, 16, 13, 4, DARK)],
    'preview': [poly(WHITE, (1, 16), (9, 24), (16, 26), (23, 24), (31, 16), (23, 8), (16, 6), (9, 8)),
                disc(16, 16, 7.5, BLUE), disc(16, 16, 3.5, DARK), disc(18, 19, 1.8, WHITE)],
    'reset': [ring(16, 16, 12, 4, TEAL), box(19, 16, 31, 31, None), poly(TEAL, (18, 31), (30, 25), (19, 18))],
    'import': [poly(BLUE, (3, 3), (29, 3), (29, 14), (24, 14), (24, 8), (8, 8), (8, 14), (3, 14)),
               line(16, 30, 16, 18, 5, GREEN), poly(GREEN, (8, 20), (24, 20), (16, 11))],
    'export': [box(3, 4, 20, 26, GRAY), box(6, 7, 17, 13, DARK), box(6, 17, 17, 23, DARK)] + _arrow(13, 31, 15, GREEN, 5),
    'mute': _speaker(GRAY) + [line(21, 11, 30, 21, 3, RED), line(21, 21, 30, 11, 3, RED)],
    'volume': _speaker(TEAL) + [line(22, 11, 24, 16, 2.5, YELLOW), line(24, 16, 22, 21, 2.5, YELLOW)],
    # barra flutuante
    'image': _picture(2, 8, 25, 27) + [disc(23, 9, 8, DARK)] + _plus(23, 9, 5, GREEN),
    'images': _picture(8, 13, 30, 29) + [box(1, 3, 25, 23, DARK)] + _picture(3, 5, 23, 21),
    'note': _note(0, 0, TEAL),
    'title': [box(3, 23, 29, 29, PINK), box(13, 3, 19, 25, PINK)],
    'blade': [line(9, 12, 26, 29, 3, WHITE), line(23, 12, 6, 29, 3, WHITE), ring(8, 8, 6, 3, RED),
              ring(24, 8, 6, 3, RED)],
    'marker': [line(8, 2, 8, 30, 3, WHITE), poly(RED, (9, 29), (28, 23), (9, 16))],
    'gap': _arrow(1, 14, 16, YELLOW) + _arrow(31, 18, 16, YELLOW),
    'subtitles': [box(2, 6, 30, 26, GRAY), box(6, 10, 18, 13.5, DARK), box(21, 10, 26, 13.5, DARK),
                  box(6, 16, 11, 19.5, DARK), box(14, 16, 26, 19.5, DARK)],
    'zoom_in': [line(19, 13, 29, 3, 5, ORANGE), ring(13, 19, 12, 3, BLUE)] + _plus(13, 19, 5, WHITE),
    'zoom_out': [line(19, 13, 29, 3, 5, ORANGE), ring(13, 19, 12, 3, BLUE), line(8, 19, 18, 19, 4, WHITE)],
    'fit': _arrow(16, 31, 16, TEAL) + _arrow(16, 1, 16, TEAL) + [box(1, 5, 4, 27, GRAY), box(28, 5, 31, 27, GRAY)],
    'cut': _clip(1, 13, BLUE) + _clip(19, 31, BLUE) + [line(16, 2, 16, 30, 3, RED)],
    'duplicate': [box(11, 11, 29, 29, BLUE), box(3, 3, 21, 21, DARK), box(4.5, 4.5, 19.5, 19.5, GREEN)],
    'delete': _bin(RED),
    'ripple': [box(3, 3, 17, 20, RED), box(1, 21, 19, 24, RED), box(7, 24, 13, 28, RED)] + _arrow(31, 19, 12, YELLOW),
    'fade': [poly(PURPLE, (2, 5), (30, 27), (30, 5))],
    'trim_start': [box(12, 9, 30, 23, BLUE), line(8, 3, 8, 29, 3, YELLOW), poly(YELLOW, (1, 22), (8, 16), (1, 10))],
    'trim_end': [box(2, 9, 20, 23, BLUE), line(24, 3, 24, 29, 3, YELLOW), poly(YELLOW, (31, 22), (24, 16), (31, 10))],
    'swap_left': _clip(14, 30, ORANGE, 17, 27) + _clip(2, 18, BLUE, 3, 9) + _arrow(14, 1, 17, WHITE, 3),
    'swap_right': _clip(2, 18, ORANGE, 17, 27) + _clip(14, 30, BLUE, 3, 9) + _arrow(18, 31, 17, WHITE, 3),
    'roll': [box(1, 10, 14, 22, BLUE), box(18, 10, 31, 22, ORANGE), line(16, 4, 16, 28, 3, WHITE)],
    'insert': _clip(1, 9, BLUE, 4, 14) + _clip(23, 31, BLUE, 4, 14) + [box(11, 4, 21, 14, GREEN),
                                                                      line(16, 30, 16, 22, 4, GREEN),
                                                                      poly(GREEN, (9, 23), (23, 23), (16, 16))],
    'overwrite': _clip(1, 31, BLUE, 4, 14) + [box(9, 4, 23, 14, ORANGE), line(16, 30, 16, 22, 4, ORANGE),
                                              poly(ORANGE, (9, 23), (23, 23), (16, 16))],
    'smaller': _letter_a(4, 2, 17, 21, PINK) + [line(20, 27, 31, 27, 4, ORANGE)],
    'bigger': _letter_a(0, 1, 25, 28, PINK) + _plus(25, 25, 5.5, GREEN),
    # cabecalho do Sequencer
    'hd_start': [box(4, 5, 9, 27, WHITE), poly(BLUE, (28, 4), (10, 16), (28, 28))],
    'hd_play': [poly(GREEN, (7, 3), (29, 16), (7, 29))],
    'hd_pause': [box(6, 4, 13, 28, ORANGE), box(19, 4, 26, 28, ORANGE)],
    'hd_range': [box(14, 26, 18, 31, WHITE), disc(16, 14, 13, TEAL), disc(16, 14, 9.5, DARK),
                 line(16, 14, 16, 21, 3, WHITE), line(16, 14, 21, 14, 3, YELLOW)],
    'hd_lock': [ring(16, 20, 9, 3.5, GRAY), box(6, 3, 26, 19, YELLOW), disc(16, 12, 3, DARK), box(14.5, 6, 17.5, 12, DARK)],
    'hd_sequencer': _clip(2, 18, BLUE, 22, 29) + _clip(10, 30, ORANGE, 12, 19) + _clip(2, 22, GREEN, 2, 9),
    'hd_preview': [box(1, 4, 31, 28, GRAY), box(4, 7, 28, 25, BLUE), poly(WHITE, (12, 10), (23, 16), (12, 22))],
    'hd_split': [box(2, 17, 30, 30, BLUE), poly(WHITE, (13, 19.5), (21, 23.5), (13, 27.5))] +
                _clip(2, 19, ORANGE, 9, 14) + _clip(11, 30, GREEN, 2, 7),
    'hd_snap': [ring(16, 13, 13, 7, RED), box(0, 13, 32, 32, None), box(3, 13, 10, 24, RED), box(22, 13, 29, 24, RED),
                box(3, 24, 10, 30, WHITE), box(22, 24, 29, 30, WHITE)],
    'hd_buttons': [box(2, 18, 15, 29, GREEN), box(18, 18, 30, 29, BLUE), box(2, 4, 15, 15, ORANGE),
                   box(18, 4, 30, 15, PINK)],
    'hd_wave': [box(2, 2, 30, 30, DARK), line(3, 9, 9, 24, 3, GREEN), line(9, 24, 15, 8, 3, GREEN),
                line(15, 8, 21, 27, 3, GREEN), line(21, 27, 29, 11, 3, GREEN)],
    'hd_vector': [ring(16, 16, 15, 2.5, GRAY), line(16, 16, 24, 23, 3.5, RED), line(16, 16, 6, 20, 3.5, GREEN),
                  line(16, 16, 18, 5, 3.5, BLUE), disc(16, 16, 3, WHITE)],
    'hd_histogram': [box(2, 3, 30, 6, GRAY), box(4, 6, 9, 15, RED), box(10, 6, 15, 28, YELLOW),
                     box(17, 6, 22, 21, GREEN), box(23, 6, 28, 12, BLUE)],
    'hd_alpha': [box(2, 2, 30, 30, GRAY), box(2, 16, 16, 30, WHITE), box(16, 2, 30, 16, WHITE), disc(13, 19, 8, RED),
                 disc(21, 13, 8, BLUE)],
    'hd_rgb': [box(2, 2, 30, 30, DARK), disc(16, 20, 7, RED), disc(11, 12, 7, GREEN), disc(21, 12, 7, BLUE)],
    'hd_copy': [box(4, 10, 21, 30, GRAY), box(11, 2, 28, 22, BLUE), line(15, 16, 24, 16, 2.5, WHITE),
                line(15, 10, 24, 10, 2.5, WHITE)],
    'hd_paste': [box(4, 3, 24, 28, ORANGE), box(10, 25, 18, 31, GRAY), box(12, 1, 30, 20, WHITE),
                 line(16, 14, 26, 14, 2.5, DARK), line(16, 8, 26, 8, 2.5, DARK)],
    'hd_refresh': [ring(16, 16, 13, 4.5, GREEN), poly(None, (16, 16), (32, 25), (32, 7)),
                   poly(GREEN, (20, 18), (32, 18), (27, 8))],
    'hd_overlay': _picture(2, 11, 21, 29) + [box(11, 3, 30, 20, PURPLE), box(14, 6, 27, 17, DARK)],
    'hd_render': [box(2, 5, 30, 23, GRAY), box(9, 22, 19, 28, GRAY), disc(16, 14, 8, DARK), disc(16, 14, 5, BLUE),
                  disc(18, 16, 1.8, WHITE)],
    'hd_render_anim': [box(2, 3, 30, 29, GRAY), box(8, 6, 24, 26, DARK)] +
                      [box(x, y, x + 2.5, y + 3, DARK) for x in (3.5, 26) for y in (6, 12, 18, 24)] +
                      [poly(RED, (12, 10), (22, 16), (12, 22))],
}


def pixels(name, size):
    """Lista RGBA (float) do icone, com 3x3 amostras por pixel para as bordas ficarem lisas."""
    shapes = ICONS[name]
    out = []
    step = 32.0 / size
    for row in range(size):
        for column in range(size):
            total = [0.0, 0.0, 0.0]
            hits = 0
            for sy in range(3):
                for sx in range(3):
                    x, y = (column + (sx + 0.5) / 3.0) * step, (row + (sy + 0.5) / 3.0) * step
                    color = None
                    for test, value in shapes:
                        if test(x, y):
                            color = value  # None recorta
                    if color is not None:
                        hits += 1
                        total = [a + b for a, b in zip(total, color)]
            out.extend([c / hits for c in total] + [hits / 9.0] if hits else (0.0, 0.0, 0.0, 0.0))
    return out


PNG_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "video_icons_png")

_previews = []
_buffers = {}


def read_png(path):
    """(largura, altura, pixels RGBA de baixo para cima) de um PNG RGBA de 8 bits, sem entrelacado; None se for outro.

    Lido aqui porque o sistema de miniaturas amplia todo arquivo para 256x256, e os icones demoravam a aparecer."""
    try:
        with open(path, "rb") as f:
            data = f.read()
        if data[:8] != b"\x89PNG\r\n\x1a\n":
            return None
        width, height, depth, kind, _method, _filter, interlace = struct.unpack(">IIBBBBB", data[16:29])
        if (depth, kind, interlace) != (8, 6, 0) or not 0 < width <= 128 or not 0 < height <= 128:
            return None
        packed, at = [], 8
        while at < len(data):
            length = struct.unpack(">I", data[at:at + 4])[0]
            if data[at + 4:at + 8] == b"IDAT":
                packed.append(data[at + 8:at + 8 + length])
            at += length + 12
        raw = zlib.decompress(b"".join(packed))
        stride = width * 4
        previous = bytearray(stride)
        rows = []
        for y in range(height):
            start = y * (stride + 1)
            mode = raw[start]
            row = bytearray(raw[start + 1:start + 1 + stride])
            for i in range(stride):
                left = row[i - 4] if i >= 4 else 0
                up = previous[i]
                if mode == 1:
                    row[i] = (row[i] + left) & 255
                elif mode == 2:
                    row[i] = (row[i] + up) & 255
                elif mode == 3:
                    row[i] = (row[i] + (left + up) // 2) & 255
                elif mode == 4:
                    corner = previous[i - 4] if i >= 4 else 0
                    base = left + up - corner
                    a, b, c = abs(base - left), abs(base - up), abs(base - corner)
                    row[i] = (row[i] + (left if a <= b and a <= c else up if b <= c else corner)) & 255
            rows.append(row)
            previous = row
    except (OSError, struct.error, zlib.error, IndexError):
        return None
    return width, height, [value / 255.0 for row in reversed(rows) for value in row]


# pequenos no cabecalho, leem melhor no desenho chapado do que no PNG
FLAT = {'hd_sequencer', 'hd_preview', 'hd_split'}


def _preview(name):
    if not _previews:
        collection = bpy.utils.previews.new()
        _previews.append(collection)
        atexit.register(bpy.utils.previews.remove, collection)
    collection = _previews[0]
    if name not in collection:
        path = os.path.join(PNG_DIR, name + ".png")
        png = None if name in FLAT else read_png(path)
        if png is None and name not in FLAT and os.path.isfile(path):
            collection.load(name, path, 'IMAGE')
        else:
            width, height, data = png or (32, 32, pixels(name, 32))
            preview = collection.new(name)
            for kind in ("icon", "image"):
                setattr(preview, kind + "_size", (width, height))
                setattr(preview, kind + "_pixels_float", data)
    return collection[name]


def icon(name):
    """Numero do icone para icon_value e para os itens de EnumProperty."""
    return _preview(name).icon_id


def shrink(data, width, height, size):
    """Reduz pixels RGBA para size x size pela media, pesando a cor pela transparencia."""
    out = []
    for row in range(size):
        y1, y2 = row * height // size, max((row + 1) * height // size, row * height // size + 1)
        for column in range(size):
            x1, x2 = column * width // size, max((column + 1) * width // size, column * width // size + 1)
            red = green = blue = alpha = 0.0
            for y in range(y1, y2):
                for i in range((y * width + x1) * 4, (y * width + x2) * 4, 4):
                    a = data[i + 3]
                    red += data[i] * a
                    green += data[i + 1] * a
                    blue += data[i + 2] * a
                    alpha += a
            count = (y2 - y1) * (x2 - x1)
            out.extend((red / alpha, green / alpha, blue / alpha, alpha / count) if alpha else (0.0, 0.0, 0.0, 0.0))
    return out


def _bar_pixels(name, size):
    if os.path.isfile(os.path.join(PNG_DIR, name + ".png")):
        preview = _preview(name)
        width, height = preview.image_size
        if width and height:
            return shrink(list(preview.image_pixels_float), width, height, size)
    return pixels(name, size)


def draw(name, x, y, size):
    """Desenha o icone em bgl, com o canto inferior esquerdo em x, y (pixels da regiao)."""
    buffer = _buffers.get((name, size))
    if buffer is None:
        buffer = _buffers[(name, size)] = bgl.Buffer(bgl.GL_FLOAT, size * size * 4, _bar_pixels(name, size))
    bgl.glRasterPos2i(int(x), int(y))
    bgl.glDrawPixels(size, size, bgl.GL_RGBA, bgl.GL_FLOAT, buffer)
