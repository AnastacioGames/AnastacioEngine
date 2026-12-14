"""Gera as miniaturas da faixa de presets das outras árvores do Node Editor
(UI Tree). Só ilustram o preset. As de shader: gerar_miniaturas_shader.py.
As da Logic Tree são 3D: gerar_miniaturas_logica.py.

Uso: python tools/debug/gerar_miniaturas_presets.py
Saída: source/release/scripts/startup/node_effects/<arvore>_<id>.png (256x256)
"""
import os
import numpy as np
from PIL import Image, ImageDraw

from gerar_miniaturas_efeitos import S, SS, OUT


def fundo(c1=(0.10, 0.11, 0.16), c2=(0.24, 0.27, 0.36)):
    y = np.linspace(0, 1, S, dtype=np.float32)[:, None, None]
    return np.broadcast_to(np.array(c2) * (1 - y) + np.array(c1) * y, (S, S, 3)).astype(np.float32)


def icone(desenho, c1=(0.12, 0.14, 0.21), c2=(0.27, 0.31, 0.44)):
    n = S * SS
    f = (fundo(c1, c2) * 255).astype(np.uint8)
    im = Image.fromarray(f).resize((n, n))
    desenho(ImageDraw.Draw(im), n)
    return np.asarray(im.resize((S, S), Image.LANCZOS)).astype(np.float32) / 255


def ui_menu(d, n):
    d.text((n * .5, n * .14), "MY GAME", fill=(255, 215, 110), font_size=int(n * .11), anchor="mm")
    for i, t in enumerate(("Play", "Options", "Quit")):
        y = n * (.32 + i * .19)
        d.rounded_rectangle([n * .22, y, n * .78, y + n * .13], n * .04,
                            fill=(90, 140, 235) if i == 0 else (62, 72, 100))
        d.text((n * .5, y + n * .065), t, fill=(255, 255, 255), font_size=int(n * .075), anchor="mm")


def ui_hud(d, n):
    d.rectangle([0, 0, n, n * .62], fill=(95, 160, 210))
    d.rectangle([0, n * .62, n, n], fill=(80, 145, 70))
    d.rounded_rectangle([n * .05, n * .05, n * .48, n * .12], n * .03, fill=(45, 20, 28))
    d.rounded_rectangle([n * .05, n * .05, n * .34, n * .12], n * .03, fill=(235, 60, 60))
    d.ellipse([n * .62, n * .62, n * .95, n * .95], fill=(25, 25, 35), outline=(220, 220, 220), width=int(n * .01))
    d.line([(n * .785, n * .785), (n * .88, n * .68)], fill=(255, 90, 60), width=int(n * .016))
    for i, t in enumerate(("A", "B")):
        x = n * (.08 + i * .15)
        d.ellipse([x, n * .8, x + n * .12, n * .92], fill=(250, 250, 250))
        d.text((x + n * .06, n * .86), t, fill=(30, 30, 30), font_size=int(n * .07), anchor="mm")
    d.rectangle([n * .84, n * .05, n * .865, n * .14], fill=(255, 255, 255))
    d.rectangle([n * .895, n * .05, n * .92, n * .14], fill=(255, 255, 255))


PRESETS = {
    "ui_menu": lambda: icone(ui_menu, (0.07, 0.05, 0.15), (0.26, 0.15, 0.36)),
    "ui_hud": lambda: icone(ui_hud),
}


def main():
    for nome, f in PRESETS.items():
        img = np.clip(f(), 0, 1)
        Image.fromarray((img * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, nome + ".png"))
        print("ok", nome)


if __name__ == "__main__":
    main()
