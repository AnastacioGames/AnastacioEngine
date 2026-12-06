#!/usr/bin/env python3
"""Cria os icones coloridos das abas Desktop / Web / Android do Export (WEB_TAB, DESKTOP_TAB, ANDROID_TAB).

Copia WEB, DESKTOP e ANDROID, pinta com degrade vertical e grava nos slots 301-303 do UI_icons.h:
- .dat de 16 e 32 px (icones padrao, embutidos no executavel);
- celulas dos atlas icons_blender5 e icons_upbge.
Os icones originais continuam brancos nos outros lugares. Rodar de novo e idempotente.

Uso: python tools/icons/make_export_tab_icons.py
"""
import os
import struct
import sys

from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools", "upbge_icons"))
import build_upbge_icon_atlas as common  # noqa: E402

DATA = os.path.join(ROOT, "source", "release", "datafiles")
# nome do original, nome novo, slot no UI_icons.h, cor de cima, cor de baixo
ICONS = (
    ("web", "web_tab", "WEB", "WEB_TAB", (255, 196, 92), (232, 112, 24)),
    ("desktop", "desktop_tab", "DESKTOP", "DESKTOP_TAB", (122, 190, 255), (48, 108, 214)),
    ("android", "android_tab", "ANDROID", "ANDROID_TAB", (176, 232, 104), (40, 190, 110)),
)


def tint(img, top, bottom):
    """Cor por degrade (de cima para baixo) modulada pelo brilho do desenho; o alfa fica igual."""
    img = img.convert("RGBA")
    out = Image.new("RGBA", img.size)
    px, dst = img.load(), out.load()
    w, h = img.size
    for y in range(h):
        t = y / max(1, h - 1)
        base = [top[i] + (bottom[i] - top[i]) * t for i in range(3)]
        for x in range(w):
            r, g, b, a = px[x, y]
            lum = (0.3 * r + 0.59 * g + 0.11 * b) / 255.0
            k = 0.55 + 0.45 * lum
            dst[x, y] = (int(base[0] * k), int(base[1] * k), int(base[2] * k), a)
    return out


def main():
    names = common.parse_header(common.RANGE_HEADER)
    index = {name: i for i, (_, name) in enumerate(names)}
    for dat_name, new_dat, src, dst, top, bottom in ICONS:
        if dst not in index:
            sys.exit("Falta DEF_ICON_COLOR(%s) no UI_icons.h" % dst)
        for size in (16, 32):
            folder = common.RANGE_ICON_DIRS[size]
            raw = open(os.path.join(folder, "icon%d_%s.dat" % (size, dat_name)), "rb").read()
            w, h, _, _, cw, ch = struct.unpack("<6I", raw[:24])
            icon = Image.frombytes("RGBA", (w, h), raw[24:24 + w * h * 4])
            # linhas do .dat vao de baixo para cima: vira para pintar com o degrade certo
            icon = tint(icon.transpose(Image.FLIP_TOP_BOTTOM), top, bottom).transpose(Image.FLIP_TOP_BOTTOM)
            margin = 10 * size // 32
            i = index[dst]
            x = (i % common.GRID_COLS) * (size + margin) + margin
            y = (i // common.GRID_COLS) * (size + margin) + margin
            with open(os.path.join(folder, "icon%d_%s.dat" % (size, new_dat)), "wb") as f:
                f.write(struct.pack("<6I", w, h, x, y, cw, ch) + icon.tobytes())
            for atlas_dir in ("icons_blender5", "icons_upbge"):
                path = os.path.join(DATA, atlas_dir, "blender_icons%d.png" % size)
                atlas = Image.open(path).convert("RGBA")
                cell = atlas.crop(common.cell_box(index[src], size, atlas.height))
                atlas.paste(tint(cell, top, bottom), common.cell_box(i, size, atlas.height)[:2])
                atlas.save(path)


if __name__ == "__main__":
    main()
