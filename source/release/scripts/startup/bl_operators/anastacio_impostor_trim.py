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
