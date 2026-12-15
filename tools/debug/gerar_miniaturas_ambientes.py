"""Miniaturas (esfera cromada) dos HDRIs da prévia de ambiente.
Uso: AnastacioEngine -b --factory-startup --python tools/debug/gerar_miniaturas_ambientes.py"""
import math
import os

import bpy

PASTA = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'source', 'release', 'datafiles',
                     'studiolights')
NOMES = ('forest', 'city', 'courtyard', 'interior', 'night', 'studio', 'sunrise', 'sunset',
         'desert', 'snow', 'space', 'underwater', 'volcano', 'neon', 'fantasy', 'toon', 'city_night', 'mountain_city')
T = 96


def srgb(v):
    v = min(max(v, 0.0), 1.0)
    return v * 12.92 if v < 0.0031308 else 1.055 * v ** (1.0 / 2.4) - 0.055


for nome in NOMES:
    exr = os.path.join(PASTA, nome + '.exr')
    hdr = os.path.isfile(exr)
    ima = bpy.data.images.load(exr if hdr else os.path.join(PASTA, nome + '.jpg'))
    w, h = ima.size
    px = list(ima.pixels)
    saida = []
    for y in range(T):
        for x in range(T):
            soma, dentro = [0.0, 0.0, 0.0], 0
            for sy in (0.25, 0.75):
                for sx in (0.25, 0.75):
                    nx, ny = (x + sx) / T * 2 - 1, (y + sy) / T * 2 - 1
                    r2 = nx * nx + ny * ny
                    if r2 > 1:
                        continue
                    nz = math.sqrt(1 - r2)
                    # reflexo visto de frente: +X é o centro do panorama, atrás da câmera
                    d = (2 * nz * nz - 1, 2 * nz * nx, 2 * nz * ny)
                    u = -math.atan2(d[1], d[0]) / (2 * math.pi) + 0.5
                    v = math.atan2(d[2], math.hypot(d[0], d[1])) / math.pi + 0.5
                    i = (min(int(v * h), h - 1) * w + min(int(u * w), w - 1)) * ima.channels
                    for c in range(3):
                        soma[c] += srgb(px[i + c]) if hdr else px[i + c]  # o .jpg já é sRGB
                    dentro += 1
            n = max(dentro, 1)
            saida += [soma[0] / n, soma[1] / n, soma[2] / n, dentro / 4.0]
    mini = bpy.data.images.new(nome, T, T, alpha=True)
    mini.pixels = saida
    mini.filepath_raw = os.path.join(PASTA, nome + '.png')
    mini.file_format = 'PNG'
    mini.save()
