# Janelas Interior Mapping no Impostor de Caixa: o render do bake nao conhece a coordenada Interior,
# entao o bake guarda, por texel, onde esta a janela, e box_impostor_interior.glsl traca o comodo no
# card com as mesmas imagens do material. Formato do "imap" no cabecalho do shader.

import math
from types import SimpleNamespace

import bpy
from mathutils import Matrix, Vector

from .anastacio_material_recipes import _nodes_upstream

BANDS = 4
EMPTY = 2047  # signed code of 0: no window


# Value sockets of interior_room.glsl the impostor reads: they must exist and not be linked.
NODE_VALUES = ("Depth", "Back Wall", "Dark Rooms", "Random Mirror", "Layer1 Depth", "Layer2 Depth")


def _room_node(material):
    """The interior_room.glsl node of a PBR material that reaches its output, or None."""
    tree = material.node_tree
    for out in (tree.nodes if tree else ()):
        if out.bl_idname == "ShaderNodeOutputMaterial":
            for node in _nodes_upstream(out.inputs.get("Surface")):
                if node.bl_idname == "ShaderNodeGLSLScript" and node.script and not node.mute                         and node.script.name.startswith("interior_room"):
                    return node
    return None


def unreadable(material):
    """True for a PBR window the impostor cannot copy."""
    return bool(material and material.use_nodes and _room_node(material) and _node_slots(material) is None)


def _node_uv(node):
    """(uv map name, scale, offset) feeding the node: UVs, optionally through one Mapping node without
    rotation. None when the impostor cannot follow what is linked."""
    scale, offset = Vector((1.0, 1.0)), Vector((0.0, 0.0))
    socket = node.inputs.get("UV")
    if socket is None or not socket.is_linked:
        return None
    link = socket.links[0]
    source = link.from_node
    if source.bl_idname == "ShaderNodeMapping":
        vector, loc, rot, size = (source.inputs[n] for n in ("Vector", "Location", "Rotation", "Scale"))
        if loc.is_linked or rot.is_linked or size.is_linked or not vector.is_linked                 or any(abs(a) > 1e-6 for a in rot.default_value) or source.vector_type not in {'POINT', 'TEXTURE'}:
            return None
        loc, size = loc.default_value, size.default_value
        if source.vector_type == 'POINT':
            scale, offset = Vector((size[0], size[1])), Vector((loc[0], loc[1]))
        else:
            if not (size[0] and size[1]):
                return None
            scale = Vector((1.0 / size[0], 1.0 / size[1]))
            offset = Vector((-loc[0] / size[0], -loc[1] / size[1]))
        link = source.inputs[0].links[0]
        source = link.from_node
    if source.bl_idname == "ShaderNodeTexCoord" and link.from_socket.name == "UV":
        return "", scale, offset
    if source.bl_idname == "ShaderNodeUVMap":
        return source.uv_map, scale, offset
    return None


def _node_slots(material):
    """The PBR window as the same (room, [layers]) a classic material gives, or None."""
    node = _room_node(material)
    if node is None or any(n not in node.inputs or node.inputs[n].is_linked for n in NODE_VALUES):
        return None
    uv = _node_uv(node)
    image = node.get("img_room")
    if uv is None or image is None:
        return None
    value = lambda name: node.inputs[name].default_value

    def slot(image, layer):
        return SimpleNamespace(
            texture=SimpleNamespace(image=image), interior_layer=layer, uv_layer=uv[0], rotation=0.0,
            scale=uv[1], offset=uv[2], interior_depth=value("Depth"), interior_back_wall=value("Back Wall"),
            interior_dark_rooms=value("Dark Rooms"), interior_random_mirror=value("Random Mirror"),
            interior_atlas_x=1, interior_atlas_y=1)

    layers = [slot(node.get(key), value(depth)) for key, depth in
              (("img_layer1", "Layer1 Depth"), ("img_layer2", "Layer2 Depth"))
              if node.get(key) and value(depth) > 0.0]
    return slot(image, 0.0), layers


def room_slots(material):
    """(room slot, [layer slots]) of a material, classic or PBR, or None. Classic follows GPU_material:
    layers follow the last room slot below them."""
    if material is None:
        return None
    if material.use_nodes:
        return _node_slots(material)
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
    """(imap array (rows, cols, 4), window texels, refused faces, mask of the window texels)."""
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
    exact = np.zeros((h, w), bool)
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
        exact[y0:y0 + res, x0:x0 + res] = window[y0:y0 + res, x0:x0 + res]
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
    return bands.reshape(BANDS * h, w, 4), int(window.sum()), refused, exact


def bleed_wall(color, window, res, texels=4):
    """Paints the wall color over the first texels of each window of the color atlas (in place): the
    shader draws the room there, but filtering the wall's edge must not pick up the window's color."""
    import numpy as np
    for k in range(6):
        y0, x0 = (k // 3) * res, (k % 3) * res
        cell = color[y0:y0 + res, x0:x0 + res]
        # The render is antialiased: the wall texels touching a window already carry its color.
        paint = window[y0:y0 + res, x0:x0 + res].copy()
        for axis in (0, 1):
            wide = paint.copy()
            wide[(slice(1, None), slice(None))[axis], (slice(None), slice(1, None))[axis]] |=                 paint[(slice(None, -1), slice(None))[axis], (slice(None), slice(None, -1))[axis]]
            wide[(slice(None, -1), slice(None))[axis], (slice(None), slice(None, -1))[axis]] |=                 paint[(slice(1, None), slice(None))[axis], (slice(None), slice(1, None))[axis]]
            paint = wide
        paint &= cell[..., 3] > 0.5
        known = ~paint & (cell[..., 3] > 0.5)
        for _ in range(texels):
            before, source = known.copy(), cell[..., :3].copy()
            for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                ys, yd = slice(max(dy, 0), res + min(dy, 0)), slice(max(-dy, 0), res + min(-dy, 0))
                xs, xd = slice(max(dx, 0), res + min(dx, 0)), slice(max(-dx, 0), res + min(-dx, 0))
                grow = before[ys, xs] & ~known[yd, xd] & paint[yd, xd]
                cell[yd, xd, :3][grow] = source[ys, xs][grow]
                known[yd, xd] |= grow


def images(found):
    """Images the card node reads: room, layer1, layer2 (None without that layer)."""
    _material, room, layers = found
    out = [room.texture.image] + [s.texture.image for s in layers[:2]]
    return out + [None] * (3 - len(out))
