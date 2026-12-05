# Janelas Interior Mapping no Impostor de Caixa: o render do bake nao conhece a coordenada Interior,
# entao o bake guarda, por texel, onde esta a janela, e box_impostor_interior.glsl traca o comodo no
# card com as mesmas imagens do material. Formato do "imap" no cabecalho do shader.

import math

import bpy
from mathutils import Matrix, Vector

BANDS = 4
EMPTY = 2047  # signed code of 0: no window


def room_slots(material):
    """(room slot, [layer slots]) of a material, or None. Same rule as GPU_material: layers follow the
    last room slot below them."""
    if material is None or material.use_nodes:
        return None
    room, layers = None, []
    for i, slot in enumerate(material.texture_slots):
        if not (slot and material.use_textures[i] and slot.texture_coords == 'INTERIOR'):
            continue
        tex = slot.texture
        if not (tex and tex.type == 'IMAGE' and tex.image):
            continue
        if slot.interior_layer <= 0.0:
            room, layers = slot, []
        elif room is not None:
            layers.append(slot)
    return (room, layers) if room is not None else None


def find(ob):
    """First material of ob with an Interior room: (material, room, layers), or None."""
    for ms in ob.material_slots:
        found = room_slots(ms.material)
        if found:
            return (ms.material,) + found
    return None


def _grid(slot, uv):
    """The room grid coordinate of a UV, as mtex_interior computes it."""
    c, s = math.cos(slot.rotation), math.sin(slot.rotation)
    x, y = uv[0] - 0.5, uv[1] - 0.5
    x, y = x * c - y * s + 0.5, x * s + y * c + 0.5
    return Vector((x * slot.scale.x + slot.offset.x, y * slot.scale.y + slot.offset.y))


def _face_maps(ob, material, room, center, views):
    """Evaluated mesh of ob: BVH and, per (face, view), the affine map from face coordinates (meters,
    cube center at 0) to the room grid as (diagonal, offset). Also how many faces were refused."""
    import bmesh
    from mathutils.bvhtree import BVHTree
    sca = ob.matrix_world.decompose()[2]
    indices = {i for i, ms in enumerate(ob.material_slots) if ms.material == material}
    me = ob.to_mesh(bpy.context.scene, True, 'PREVIEW')
    maps, refused = {}, 0
    try:
        bm = bmesh.new()
        bm.from_mesh(me)
        bm.faces.ensure_lookup_table()
        bvh = BVHTree.FromBMesh(bm)
        # Without a name in the slot the game reads the render UV map.
        name = room.uv_layer or next((t.name for t in me.uv_textures if t.active_render), "")
        uvs = bm.loops.layers.uv.get(name) or bm.loops.layers.uv.active
        for f in bm.faces:
            if f.material_index not in indices or uvs is None:
                continue
            pts = [Vector((l.vert.co.x * sca.x, l.vert.co.y * sca.y, l.vert.co.z * sca.z)) - center
                   for l in f.loops]
            grid = [_grid(room, l[uvs].uv) for l in f.loops]
            normal = Vector((f.normal.x / (sca.x or 1.0), f.normal.y / (sca.y or 1.0),
                             f.normal.z / (sca.z or 1.0))).normalized()
            view = max(range(6), key=lambda k: normal.dot(Vector(views[k][0])))
            n, u, v = (Vector(a) for a in views[view])
            if normal.dot(n) < 0.99:
                refused += 1
                continue
            flat = [Vector((p.dot(u), p.dot(v))) for p in pts]
            e = Matrix(((flat[1].x - flat[0].x, flat[2].x - flat[0].x),
                        (flat[1].y - flat[0].y, flat[2].y - flat[0].y)))
            g = Matrix(((grid[1].x - grid[0].x, grid[2].x - grid[0].x),
                        (grid[1].y - grid[0].y, grid[2].y - grid[0].y)))
            if abs(e.determinant()) < 1e-12:
                continue
            m = g * e.inverted()
            # Only upright (or mirrored) windows: U along the face's horizontal, V along its vertical.
            tol = 0.01 * max(abs(m[0][0]), abs(m[1][1]))
            if abs(m[0][1]) > tol or abs(m[1][0]) > tol or min(abs(m[0][0]), abs(m[1][1])) < 1e-9:
                refused += 1
                continue
            diag = Vector((m[0][0], m[1][1]))
            off = Vector((grid[0].x - diag.x * flat[0].x, grid[0].y - diag.y * flat[0].y))
            # Every corner on the same map (a quad with one UV moved is not a window).
            if any(abs(diag.x * p.x + off.x - g.x) > 0.01 or abs(diag.y * p.y + off.y - g.y) > 0.01
                   for p, g in zip(flat, grid)):
                refused += 1
                continue
            maps[(f.index, view)] = (diag, off)
        bm.free()
    finally:
        bpy.data.meshes.remove(me)
    return bvh, maps, refused


def _pack(cell, a, b):
    """Two 12 bit numbers into RGB (alpha stays 1: the image upload must not touch the bytes)."""
    cell[0] = (a >> 4) / 255.0
    cell[1] = (((a & 15) << 4) | (b >> 8)) / 255.0
    cell[2] = (b & 255) / 255.0


def _clamp12(v):
    return min(max(int(math.floor(v + 0.5)), 0), 4095)


def bake_map(ob, res, center, half, found, views):
    """(imap array (rows, cols, 4), window texels, refused faces)."""
    import numpy as np
    material, room, layers = found
    bvh, maps, refused = _face_maps(ob, material, room, center, views)
    sca = ob.matrix_world.decompose()[2]
    inv = Vector((1.0 / sca.x if sca.x else 0.0, 1.0 / sca.y if sca.y else 0.0,
                  1.0 / sca.z if sca.z else 0.0))
    w, h = res * 3, res * 2
    bands = np.zeros((BANDS, h, w, 4), np.float32)
    bands[..., 3] = 1.0
    _pack(bands[1].transpose(2, 0, 1), EMPTY, EMPTY)
    window = np.zeros((h, w), bool)
    signed = lambda x: _clamp12((x / half + 1.0) * 2047.0)
    for k, view in enumerate(views):
        n, u, v = (Vector(a) for a in view)
        d = -n
        d_l = Vector((d.x * inv.x, d.y * inv.y, d.z * inv.z))
        if d_l.length < 1e-12:
            continue
        d_l.normalize()
        x0, y0 = (k % 3) * res, (k // 3) * res
        for py in range(res):
            fv = (2.0 * (py + 0.5) / res - 1.0) * half
            for px in range(res):
                fu = (2.0 * (px + 0.5) / res - 1.0) * half
                o = center + u * fu + v * fv + n * (half * 1.01)
                hit, _nor, index, _dist = bvh.ray_cast(Vector((o.x * inv.x, o.y * inv.y, o.z * inv.z)), d_l)
                if hit is None or (index, k) not in maps:
                    continue
                diag, off = maps[(index, k)]
                at = Vector((hit.x * sca.x, hit.y * sca.y, hit.z * sca.z)) - center
                cell = (math.floor(diag.x * at.dot(u) + off.x), math.floor(diag.y * at.dot(v) + off.y))
                y, x = y0 + py, x0 + px
                _pack(bands[0, y, x], signed((cell[0] + 0.5 - off.x) / diag.x),
                      signed((cell[1] + 0.5 - off.y) / diag.y))
                _pack(bands[1, y, x], signed(0.5 / diag.x), signed(0.5 / diag.y))
                _pack(bands[2, y, x], _clamp12(cell[0] + 2048), _clamp12(cell[1] + 2048))
                window[y, x] = True
        # One texel of slack around each window, so its edge is decided by the exact test in the shader.
        mine = window[y0:y0 + res, x0:x0 + res].copy()
        cells = bands[:3, y0:y0 + res, x0:x0 + res]
        source = cells.copy()
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            ys, yd = slice(max(dy, 0), res + min(dy, 0)), slice(max(-dy, 0), res + min(-dy, 0))
            xs, xd = slice(max(dx, 0), res + min(dx, 0)), slice(max(-dx, 0), res + min(-dx, 0))
            grow = np.zeros((res, res), bool)
            grow[yd, xd] = mine[ys, xs]
            grow &= ~window[y0:y0 + res, x0:x0 + res]
            moved = np.zeros_like(source)
            moved[:, yd, xd] = source[:, ys, xs]
            cells[:, grow] = moved[:, grow]
            window[y0:y0 + res, x0:x0 + res] |= grow
    # Constants (12 bit, 0..1 or an integer), 2 per texel of the first row of the last strip.
    unit = lambda x: _clamp12(x * 4095.0)
    card = layers[:2]
    depths = [unit(s.interior_layer) for s in card] + [0] * (2 - len(card))
    tiles = [(int(round(s.interior_atlas_x)), int(round(s.interior_atlas_y))) for s in card]
    tiles += [(1, 1)] * (2 - len(card))
    constants = [(unit(room.interior_depth / 16.0), unit(room.interior_back_wall)),
                 (unit(room.interior_dark_rooms), unit(room.interior_random_mirror)),
                 (_clamp12(room.interior_atlas_x), _clamp12(room.interior_atlas_y)),
                 (depths[0], depths[1])] + tiles
    for i, (a, b) in enumerate(constants):
        _pack(bands[3, 0, i], a, b)
    return bands.reshape(BANDS * h, w, 4), int(window.sum()), refused


def images(found):
    """Images the card node reads: room, layer1, layer2 (None without that layer)."""
    _material, room, layers = found
    out = [room.texture.image] + [s.texture.image for s in layers[:2]]
    return out + [None] * (3 - len(out))
