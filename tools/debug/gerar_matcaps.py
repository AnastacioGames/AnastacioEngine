"""Gera as matcaps do Quick Material (imagens próprias, sem arte de terceiros).

Uso: python tools/debug/gerar_matcaps.py
Grava source/release/scripts/startup/node_effects/matcap_<id>.png (512x512); a mesma imagem é
a miniatura do botão e a textura do material.
"""
import os

import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..",
                   "source", "release", "scripts", "startup", "node_effects")
SIZE = 512

v = (np.arange(SIZE) + 0.5) / SIZE * 2.0 - 1.0
X, Y = np.meshgrid(v, -v)
RADIUS = np.hypot(X, Y)
R = np.maximum(1.0, RADIUS)  # fora do disco repete a borda (sem halo na silhueta)
X, Y = X / R, Y / R
Z = np.sqrt(np.clip(1.0 - X * X - Y * Y, 0.0, 1.0))
N = np.dstack((X, Y, Z))
REFL = 2.0 * Z[..., None] * N - (0.0, 0.0, 1.0)  # reflexo da direção da câmera


def rgb(*c):
    return np.array(c, dtype=float)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def light(vec, direction, power):
    d = rgb(*direction)
    d /= np.linalg.norm(d)
    return (np.clip(vec @ d, 0.0, 1.0) ** power)[..., None]


def fresnel(power):
    return ((1.0 - Z) ** power)[..., None]


def mix(a, b, t):
    return a + (b - a) * t


def environment():
    """Estúdio falso: céu claro, horizonte marcado, chão escuro e duas caixas de luz."""
    up = REFL[..., 1:2]
    sky = mix(rgb(0.75, 0.80, 0.88), rgb(0.28, 0.34, 0.46), smooth(0.0, 0.9, up))
    ground = mix(rgb(0.07, 0.06, 0.06), rgb(0.34, 0.30, 0.27), smooth(-0.1, -0.9, up))
    env = mix(ground, sky, smooth(-0.06, 0.06, up))
    env = env + 0.9 * smooth(0.82, 0.93, light(REFL, (-0.6, 0.6, 0.5), 1.0))
    return env + 0.45 * smooth(0.90, 0.96, light(REFL, (0.85, 0.15, 0.3), 1.0))


def diffuse(color, shadow):
    d = light(N, (-0.4, 0.6, 0.7), 1.0)
    return mix(rgb(*shadow), rgb(*color), d) + light(N, (0.8, -0.4, 0.2), 3.0) * 0.12


def spec(power, strength, direction=(-0.4, 0.55, 0.73)):
    return light(N, direction, power) * strength


def matcaps():
    env = environment()
    yield "chrome", env
    yield "gold", env * rgb(1.0, 0.76, 0.33) * 1.1 + rgb(0.10, 0.06, 0.01)
    yield "car_paint", diffuse((0.80, 0.04, 0.04), (0.10, 0.0, 0.01)) + env * (0.05 + 0.7 * fresnel(2.0)) + spec(90, 0.8)
    yield "black_gloss", rgb(0.015, 0.017, 0.022) + env * (0.10 + 0.8 * fresnel(3.0)) + spec(200, 0.6)
    yield "clay", diffuse((0.80, 0.47, 0.34), (0.22, 0.09, 0.07)) + spec(12, 0.10)
    yield "jade", (diffuse((0.16, 0.66, 0.40), (0.01, 0.12, 0.09)) + fresnel(2.0) * rgb(0.35, 0.85, 0.60) * 0.6
                   + spec(70, 0.7))
    hue = fresnel(0.6)
    tint = mix(mix(rgb(0.95, 0.90, 0.86), rgb(0.98, 0.68, 0.85), smooth(0.05, 0.45, hue)),
               rgb(0.55, 0.78, 0.98), smooth(0.45, 0.85, hue))
    yield "pearl", tint * (0.55 + 0.45 * light(N, (-0.4, 0.6, 0.7), 1.0)) + spec(60, 0.4)
    band = light(N, (-0.45, 0.6, 0.65), 1.0)
    toon = mix(rgb(0.10, 0.22, 0.45), rgb(0.20, 0.50, 0.85), smooth(0.40, 0.42, band))
    toon = mix(toon, rgb(0.55, 0.82, 1.0), smooth(0.88, 0.90, band))
    yield "toon", mix(toon, rgb(0.02, 0.03, 0.08), smooth(0.66, 0.69, fresnel(1.0)))


if __name__ == "__main__":
    for name, img in matcaps():
        data = (np.clip(img, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
        # cantos transparentes para a miniatura; o material só lê até 0.98 do raio
        alpha = (np.clip((1.012 - RADIUS) * SIZE / 2.0, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
        Image.fromarray(np.dstack((data, alpha)), "RGBA").save(os.path.join(OUT, "matcap_%s.png" % name), optimize=True)
        print("ok", name)
