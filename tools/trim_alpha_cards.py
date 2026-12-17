"""Recorta as areas transparentes de cards/impostores de folhagem (reduz overdraw).

Por padrao (--shape outline) cada card com imagem vira um poligono convexo de no maximo 8 cantos
(ate 12 se encostar na borda da imagem) em volta dos texels com alfa: uma face so, por mais
complexo que seja o desenho. Desenho com buracos ou reentrancias grandes corta menos que a grade;
nesse caso use --shape grid. O contorno exige UV retangular (card comum ou celula de atlas) e
sem repeticao; outros quads caem na grade.

Com --shape grid, cada face de 4 lados dos objetos escolhidos vira uma grade NxN. Uma celula so fica se algum texel
dentro dela (com margem) tiver alfa >= limiar; as celulas vazias somem. Celulas vizinhas que ficam
na mesma linha viram um quad so (--no-merge desliga), entao o custo em triangulos fica pequeno.
Faces que nao sao quads, ou sem imagem com alfa, ficam como estao.

Linha de comando:
    RangeEngine -b arvore.range --python tools/trim_alpha_cards.py -- \
        --out arvore_trim.range [--shape outline|grid] [--corners 8] [--grid 8] [--threshold 0.5] [--margin 1] [--objects Folhas,Card2]
    Sem --objects, processa todo objeto de malha da cena que tenha imagem com alfa.

Dentro do editor (Text Editor > Run Script, em Object Mode):
    processa os objetos selecionados com os valores padrao e nao salva o arquivo.

A imagem vem da textura UV da face (Mesh > UV Texture) ou, na falta dela, do primeiro slot de
textura de imagem do material da face. UV fora de 0..1 e tratado como repeticao.
"""
import sys

import bpy
import bmesh

from bl_operators import anastacio_impostor_trim


# ---------------------------------------------------------------- argumentos

def parse_args():
    opts = {"out": None, "grid": 8, "threshold": 0.5, "margin": 1, "objects": None, "merge": True,
            "shape": "outline", "corners": 8}
    if "--" not in sys.argv:
        return opts, False
    argv = sys.argv[sys.argv.index("--") + 1:]
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "--no-merge":
            opts["merge"] = False
        elif a in ("--out", "--grid", "--threshold", "--margin", "--objects", "--shape", "--corners") \
                and i + 1 < len(argv):
            v = argv[i + 1]
            i += 1
            if a == "--out":
                opts["out"] = v
            elif a == "--shape":
                opts["shape"] = "grid" if v == "grid" else "outline"
            elif a == "--corners":
                opts["corners"] = max(3, int(v))
            elif a == "--grid":
                opts["grid"] = max(1, int(v))
            elif a == "--threshold":
                opts["threshold"] = float(v)
            elif a == "--margin":
                opts["margin"] = max(0, int(v))
            else:
                opts["objects"] = [n for n in v.split(",") if n]
        else:
            print("trim_alpha_cards: argumento ignorado:", a)
        i += 1
    return opts, True


# ---------------------------------------------------------------- mascara de alfa

class AlphaMask(object):
    """Alfa da imagem quantizado em 0..255, lido uma vez por imagem."""

    def __init__(self, image):
        self.w, self.h = image.size
        px = image.pixels[:]  # copia unica: acessar image.pixels[i] em laco e muito lento
        self.alpha = bytearray(int(a * 255.0 + 0.5) for a in px[3::4])

    def any_above(self, u0, v0, u1, v1, limit, margin):
        """True se algum texel do retangulo UV (com margem em texels) tem alfa >= limit."""
        w, h = self.w, self.h
        x0 = int(u0 * w) - margin
        x1 = int(u1 * w) + margin
        y0 = int(v0 * h) - margin
        y1 = int(v1 * h) + margin
        if x1 - x0 + 1 >= w:  # a celula cobre a largura toda
            x0, x1 = 0, w - 1
        if y1 - y0 + 1 >= h:
            y0, y1 = 0, h - 1
        alpha = self.alpha
        for y in range(y0, y1 + 1):
            row = (y % h) * w
            for x in range(x0, x1 + 1):
                if alpha[row + (x % w)] >= limit:
                    return True
        return False


_masks = {}


def mask_for(image):
    if image is None or image.size[0] == 0 or image.size[1] == 0:
        return None
    m = _masks.get(image.name)
    if m is None:
        if not image.has_data:
            image.reload()
        m = AlphaMask(image)
        _masks[image.name] = m
    return m


def material_image(mat):
    if mat is None:
        return None
    for slot in mat.texture_slots:
        if slot and slot.texture and slot.texture.type == 'IMAGE' and slot.texture.image:
            return slot.texture.image
    return None


# ---------------------------------------------------------------- recorte

def lerp(a, b, t):
    return a + (b - a) * t


def bilinear(c, s, t):
    """c = (p00, p10, p11, p01) na ordem dos loops do quad."""
    return lerp(lerp(c[0], c[1], s), lerp(c[3], c[2], s), t)


class CardCorners(object):
    """Dados dos 4 cantos de um card, para interpolar no que for criado dentro dele: posicao, pesos
    dos grupos de vertices, shape keys, todas as UVs e cores de vertice."""

    def __init__(self, bm, face):
        loops = list(face.loops)
        verts = [l.vert for l in loops]
        self.co = [v.co.copy() for v in verts]
        self.deform = bm.verts.layers.deform.active
        self.weights = [dict(v[self.deform].items()) for v in verts] if self.deform else None
        self.shapes = [(layer, [v[layer].copy() for v in verts]) for layer in bm.verts.layers.shape.values()]
        layers = list(bm.loops.layers.uv.values())
        self.uvs = [(layer, [l[layer].uv.copy() for l in loops]) for layer in layers]
        self.colors = [(layer, [l[layer].copy() for l in loops]) for layer in bm.loops.layers.color.values()]

    def new_vert(self, bm, s, t):
        v = bm.verts.new(bilinear(self.co, s, t))
        if self.weights is not None:
            for group in set().union(*self.weights):
                w = bilinear([c.get(group, 0.0) for c in self.weights], s, t)
                if w > 0.0:
                    v[self.deform][group] = w
        for layer, cos in self.shapes:
            v[layer] = bilinear(cos, s, t)
        return v

    def set_loop(self, loop, s, t):
        for layer, uvs in self.uvs:
            loop[layer].uv = bilinear(uvs, s, t)
        for layer, colors in self.colors:
            loop[layer] = bilinear(colors, s, t)


def weld_equal(bm, verts):
    """Solda so os vertices iguais em tudo (posicao, pesos, shape keys): cards sobrepostos com
    pesos diferentes continuam separados."""
    deform = bm.verts.layers.deform.active
    shapes = list(bm.verts.layers.shape.values())

    def quant(values):
        return tuple(int(round(x * 1e5)) for x in values)

    first = {}
    targets = {}
    for v in verts:
        key = [quant(v.co)]
        if deform:
            key.append(tuple(sorted((g, int(round(w * 1e5))) for g, w in v[deform].items())))
        key.extend(quant(v[layer]) for layer in shapes)
        other = first.setdefault(tuple(key), v)
        if other is not v:
            targets[v] = other
    if targets:
        bmesh.ops.weld_verts(bm, targetmap=targets)


def card_outline(mask, uvs, limit, margin, corners):
    """Poligono do contorno em (s, t) do card (0..1 na ordem dos loops), ou None.

    None tambem quando nao da para usar o contorno (UV nao retangular, repeticao)."""
    o, ex, ey = uvs[0], uvs[1] - uvs[0], uvs[3] - uvs[0]
    if (uvs[2] - (uvs[1] + uvs[3] - uvs[0])).length > 1e-4:
        return None, False  # UV nao e paralelogramo
    if abs(ex.x * ey.y - ex.y * ey.x) < 1e-12:
        return None, False
    us = [p.x for p in uvs]
    vs = [p.y for p in uvs]
    if min(us) < -1e-4 or max(us) > 1.0001 or min(vs) < -1e-4 or max(vs) > 1.0001:
        return None, False  # textura repetida no card
    w, h = mask.w, mask.h
    x0, x1 = max(0, int(min(us) * w)), min(w, int(max(us) * w + 0.9999))
    y0, y1 = max(0, int(min(vs) * h)), min(h, int(max(vs) * h + 0.9999))
    sw, sh = x1 - x0, y1 - y0
    if sw < 2 or sh < 2:
        return None, False
    sub = []
    for y in range(y0, y1):
        row = mask.alpha[y * w + x0:y * w + x1]
        sub.extend(1.0 if a >= limit else 0.0 for a in row)
    poly = anastacio_impostor_trim.outline_polygon(sub, sw, sh, max_verts=corners, margin=margin,
                                                    threshold=0.5)
    if poly is None:
        return None, True  # quase nada a cortar
    det = ex.x * ey.y - ex.y * ey.x
    out = []
    for pu, pv in poly:
        du = (x0 + pu * sw) / w - o.x
        dv = (y0 + pv * sh) / h - o.y
        s = (du * ey.y - dv * ey.x) / det
        t = (ex.x * dv - ex.y * du) / det
        out.append((min(1.0, max(0.0, s)), min(1.0, max(0.0, t))))
    # o card pode estar espelhado na UV: mantem a mesma orientacao do quad original
    area = sum(out[i][0] * out[(i + 1) % len(out)][1] - out[(i + 1) % len(out)][0] * out[i][1]
               for i in range(len(out)))
    if area < 0:
        out.reverse()
    return out, True


def trim_object(ob, opts):
    me = ob.data
    bm = bmesh.new()
    bm.from_mesh(me)
    uv_layer = bm.loops.layers.uv.active
    if uv_layer is None:
        bm.free()
        return None
    tex_layer = bm.faces.layers.tex.active
    mats = me.materials
    n = opts["grid"]
    limit = int(opts["threshold"] * 255.0 + 0.5)
    margin = opts["margin"]

    stats = {"faces": 0, "cells": 0, "kept": 0, "new_faces": 0}
    old_faces = []
    new_verts = []

    for face in list(bm.faces):
        if len(face.loops) != 4:
            continue
        image = face[tex_layer].image if tex_layer is not None else None
        if image is None and face.material_index < len(mats):
            image = material_image(mats[face.material_index])
        mask = mask_for(image)
        if mask is None:
            continue

        uvs = [l[uv_layer].uv.copy() for l in face.loops]
        card = CardCorners(bm, face)

        if opts["shape"] == "outline":
            poly, usable = card_outline(mask, uvs, limit, margin, opts["corners"])
            if usable:
                stats["faces"] += 1
                stats["cells"] += 1
                if poly is None:
                    stats["kept"] += 1
                    continue
                n_ = len(poly)
                stats["kept"] += abs(sum(poly[i][0] * poly[(i + 1) % n_][1] - poly[(i + 1) % n_][0] * poly[i][1]
                                         for i in range(n_))) / 2.0
                vs_ = [card.new_vert(bm, s, t) for s, t in poly]
                new_verts.extend(vs_)
                f = bm.faces.new(vs_, face)
                for l, (s, t) in zip(f.loops, poly):
                    card.set_loop(l, s, t)
                stats["new_faces"] += 1
                old_faces.append(face)
                continue

        # grade de UVs compartilhada entre as celulas
        grid_uv = [[bilinear(uvs, i / n, j / n) for i in range(n + 1)] for j in range(n + 1)]

        keep = []
        for j in range(n):
            row = []
            for i in range(n):
                cu = [grid_uv[j][i], grid_uv[j][i + 1], grid_uv[j + 1][i + 1], grid_uv[j + 1][i]]
                u0 = min(p.x for p in cu)
                u1 = max(p.x for p in cu)
                v0 = min(p.y for p in cu)
                v1 = max(p.y for p in cu)
                row.append(mask.any_above(u0, v0, u1, v1, limit, margin))
            keep.append(row)

        stats["faces"] += 1
        stats["cells"] += n * n
        kept = sum(sum(r) for r in keep)
        stats["kept"] += kept
        if kept == n * n:
            continue  # nada a cortar: mantem a face original intacta

        # trechos contiguos por linha -> um quad por trecho
        runs = []
        for j in range(n):
            i = 0
            while i < n:
                if not keep[j][i]:
                    i += 1
                    continue
                start = i
                while i < n and keep[j][i] and (opts["merge"] or i == start):
                    i += 1
                runs.append((j, start, i))

        verts = {}

        def vert(j, i):
            v = verts.get((j, i))
            if v is None:
                v = card.new_vert(bm, i / n, j / n)
                verts[(j, i)] = v
                new_verts.append(v)
            return v

        for j, a, b in runs:
            corners = [(j, a), (j, b), (j + 1, b), (j + 1, a)]
            f = bm.faces.new([vert(*c) for c in corners], face)
            for l, (cj, ci) in zip(f.loops, corners):
                card.set_loop(l, ci / n, cj / n)
            stats["new_faces"] += 1
        old_faces.append(face)

    if old_faces:
        bmesh.ops.delete(bm, geom=old_faces, context=5)  # DEL_FACES (nesta API o contexto e um int)
        weld_equal(bm, [v for v in new_verts if v.is_valid])
        bm.normal_update()
        bm.to_mesh(me)
        me.update()
    bm.free()
    return stats


# ---------------------------------------------------------------- principal

def main():
    opts, from_cli = parse_args()
    scene = bpy.context.scene
    if opts["objects"]:
        obs = [bpy.data.objects[n] for n in opts["objects"] if n in bpy.data.objects]
    elif from_cli:
        obs = [o for o in scene.objects if o.type == 'MESH']
    else:
        if bpy.context.mode != 'OBJECT':
            bpy.ops.object.mode_set(mode='OBJECT')
        obs = [o for o in bpy.context.selected_objects if o.type == 'MESH']

    done = set()
    for ob in obs:
        if ob.data.name in done:  # malha compartilhada: recorta uma vez so
            continue
        done.add(ob.data.name)
        st = trim_object(ob, opts)
        if not st or not st["faces"]:
            print("trim_alpha_cards: %s sem quad com imagem, ignorado" % ob.name)
            continue
        pct = 100.0 * st["kept"] / st["cells"]
        print("trim_alpha_cards: %s: %d quads, %.1f%% da area mantida, %d faces novas"
              % (ob.name, st["faces"], pct, st["new_faces"]))

    if opts["out"]:
        bpy.ops.wm.save_as_mainfile(filepath=opts["out"])
        print("trim_alpha_cards: salvo em", opts["out"])


main()
