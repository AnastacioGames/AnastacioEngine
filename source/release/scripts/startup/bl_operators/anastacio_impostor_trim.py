# ##### BEGIN GPL LICENSE BLOCK #####
#
#  This program is free software; you can redistribute it and/or
#  modify it under the terms of the GNU General Public License
#  as published by the Free Software Foundation; either version 2
#  of the License, or (at your option) any later version.
#
# ##### END GPL LICENSE BLOCK #####

"""Trims the empty parts of a baked LOD impostor quad (less overdraw).

The quad is split into a grid; a cell is kept only if some texel inside it, plus a margin, is
not transparent in ANY view of the atlas (the runtime swaps views on the same quad, so the
mask is the union of every cell). Kept cells on the same row become one quad. UVs stay 0..1
per view, which is what KX_ImpostorAtlasDeformer maps into the current atlas cell, so the
runtime needs nothing new.

Pure Python on flat float lists: no bpy here, so it can be tested outside the editor.
"""

# Alpha at or below this is treated as empty. Low on purpose: the quad may use alpha blending,
# where faint edges still show.
ALPHA_EMPTY = 2.0 / 255.0


def alpha_union(pixels, atlas_w, atlas_h, cols, rows):
    """Per-texel max alpha over every view of an atlas (RGBA floats, bottom row first).

    Returns (alpha list of cell_w * cell_h, cell_w, cell_h)."""
    cell_w, cell_h = atlas_w // cols, atlas_h // rows
    alpha = pixels[3::4]
    union = [0.0] * (cell_w * cell_h)
    for i in range(cols * rows):
        x0 = (i % cols) * cell_w
        y0 = (i // cols) * cell_h
        for y in range(cell_h):
            start = (y0 + y) * atlas_w + x0
            base = y * cell_w
            union[base:base + cell_w] = map(max, union[base:base + cell_w], alpha[start:start + cell_w])
    return union, cell_w, cell_h


def kept_runs(alpha, width, height, grid, margin=None, merge=True):
    """Kept grid cells as (row, first_col, end_col) runs, rows and columns in 0..grid.

    Returns None when every cell is kept (nothing to trim)."""
    if margin is None:
        # Mipmaps spread alpha outwards when the impostor is far away: keep a few texels around.
        margin = max(1, min(width, height) // 128)
    keep = []
    for j in range(grid):
        y0 = max(0, j * height // grid - margin)
        y1 = min(height, (j + 1) * height // grid + margin)
        row = []
        for i in range(grid):
            x0 = max(0, i * width // grid - margin)
            x1 = min(width, (i + 1) * width // grid + margin)
            row.append(any(max(alpha[y * width + x0:y * width + x1]) > ALPHA_EMPTY for y in range(y0, y1)))
        keep.append(row)
    if all(all(r) for r in keep):
        return None
    runs = []
    for j in range(grid):
        i = 0
        while i < grid:
            if not keep[j][i]:
                i += 1
                continue
            start = i
            i += 1
            while merge and i < grid and keep[j][i]:
                i += 1
            runs.append((j, start, i))
    return runs


def trimmed_quad(runs, grid, corner):
    """Vertices, faces and per-face-corner UVs of the trimmed quad.

    corner(u, v) gives the vertex position of image coordinate (u, v) in 0..1. Grid points are
    shared between faces, so the result stays one connected surface."""
    verts, uvs_of_vert, index = [], [], {}

    def vert(j, i):
        key = (j, i)
        k = index.get(key)
        if k is None:
            u, v = i / grid, j / grid
            k = index[key] = len(verts)
            verts.append(corner(u, v))
            uvs_of_vert.append((u, v))
        return k

    faces = []
    for j, a, b in runs:
        faces.append((vert(j, a), vert(j, b), vert(j + 1, b), vert(j + 1, a)))
    face_uvs = [[uvs_of_vert[k] for k in f] for f in faces]
    return verts, faces, face_uvs


# --- Tight outline: one convex polygon of few vertices around the silhouette ---------------------

def _cross(o, a, b):
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def _convex_hull(points):
    """Counter-clockwise convex hull (monotone chain), no repeated end point."""
    pts = sorted(set(points))
    if len(pts) < 3:
        return pts
    lower, upper = [], []
    for p in pts:
        while len(lower) >= 2 and _cross(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)
    for p in reversed(pts):
        while len(upper) >= 2 and _cross(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)
    return lower[:-1] + upper[:-1]


def _polygon_area(poly):
    n = len(poly)
    return 0.5 * sum(poly[i][0] * poly[(i + 1) % n][1] - poly[(i + 1) % n][0] * poly[i][1] for i in range(n))


def _line_hit(p1, p2, p3, p4):
    """Intersection of the lines p1-p2 and p3-p4 with the parameters along each, or None."""
    d1 = (p2[0] - p1[0], p2[1] - p1[1])
    d2 = (p4[0] - p3[0], p4[1] - p3[1])
    den = d1[0] * d2[1] - d1[1] * d2[0]
    if abs(den) < 1e-12:
        return None
    t = ((p3[0] - p1[0]) * d2[1] - (p3[1] - p1[1]) * d2[0]) / den
    s = ((p3[0] - p1[0]) * d1[1] - (p3[1] - p1[1]) * d1[0]) / den
    return (p1[0] + t * d1[0], p1[1] + t * d1[1]), t, s


def _reduce_hull(poly, max_verts):
    """Fewer vertices, still containing the hull: an edge is dropped by extending its two
    neighbour edges until they meet; each step drops the edge that adds the least area."""
    poly = list(poly)
    while len(poly) > max_verts:
        n = len(poly)
        best = None
        for i in range(n):
            a, b, c, d = poly[i - 1], poly[i], poly[(i + 1) % n], poly[(i + 2) % n]
            hit = _line_hit(a, b, d, c)
            if hit is None:
                continue
            q, t, s = hit
            if t < 1.0 or s < 1.0:  # the extended edges must meet outside, past b and c
                continue
            added = 0.5 * abs(_cross(b, q, c))
            if best is None or added < best[0]:
                best = (added, i, q)
        if best is None:
            break
        _, i, q = best
        j = (i + 1) % n
        poly[i] = q
        del poly[j]
    return poly


def _clip_to_rect(poly, w, h):
    """Sutherland-Hodgman against 0..w x 0..h (the mask is inside, so it stays covered)."""
    for axis, limit, keep_below in ((0, 0.0, False), (0, float(w), True), (1, 0.0, False), (1, float(h), True)):
        out = []
        n = len(poly)
        for k in range(n):
            p, q = poly[k], poly[(k + 1) % n]
            pin = p[axis] <= limit if keep_below else p[axis] >= limit
            qin = q[axis] <= limit if keep_below else q[axis] >= limit
            if pin:
                out.append(p)
            if pin != qin:
                f = (limit - p[axis]) / (q[axis] - p[axis])
                out.append((p[0] + f * (q[0] - p[0]), p[1] + f * (q[1] - p[1])))
        poly = out
        if not poly:
            break
    # drop points that landed on top of each other
    clean = []
    for p in poly:
        if not clean or abs(p[0] - clean[-1][0]) + abs(p[1] - clean[-1][1]) > 1e-6:
            clean.append(p)
    if len(clean) > 1 and abs(clean[0][0] - clean[-1][0]) + abs(clean[0][1] - clean[-1][1]) <= 1e-6:
        clean.pop()
    return clean


def outline_polygon(alpha, width, height, max_verts=8, margin=None, min_gain=0.05, threshold=ALPHA_EMPTY):
    """Convex polygon, counter-clockwise in UV 0..1, around every non-empty texel (plus margin).

    Usually max_verts vertices; up to 4 more where it is clipped to the image border.
    Returns None when it would save less than min_gain of the quad area."""
    if margin is None:
        margin = max(1, min(width, height) // 128)
    points = []
    for y in range(height):
        row = alpha[y * width:(y + 1) * width]
        xs = [x for x, a in enumerate(row) if a > threshold]
        if not xs:
            continue
        for x in (xs[0], xs[-1]):
            # texel corners pushed out by the margin
            points += [(x - margin, y - margin), (x + 1 + margin, y - margin),
                       (x - margin, y + 1 + margin), (x + 1 + margin, y + 1 + margin)]
    if not points:
        return None
    hull = _reduce_hull(_convex_hull(points), max(3, max_verts))
    poly = _clip_to_rect(hull, width, height)
    if len(poly) < 3 or _polygon_area(poly) > (1.0 - min_gain) * width * height:
        return None
    return [(x / width, y / height) for x, y in poly]


def outline_mesh(poly, corner):
    """Vertices, the single n-gon face and its corner UVs for an outline_polygon result."""
    verts = [corner(u, v) for u, v in poly]
    face = tuple(range(len(poly)))
    return verts, [face], [list(poly)]
