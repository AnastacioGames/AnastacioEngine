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
#  You should have received a copy of the GNU General Public License
#  along with this program; if not, write to the Free Software Foundation,
#  Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
#
# ##### END GPL LICENSE BLOCK #####

# <pep8 compliant>

"""Baked lighting (lightmap) for the Game PBR (Shading Nodes) path.

One atlas for the whole scene: every static mesh gets a UV layer named "Lightmap" packed together, and
Cycles bakes into a single image the light that the game does not compute live:
  - the bounces of every lamp (INDIRECT), with the lamps rebuilt to match the game falloff/units;
  - the direct light of the World and of emissive meshes (lamps hidden), which the lightmap replaces
    in the game (it takes the place of the probe/World diffuse).
In the default INDIRECT mode, direct lamp light and its shadows stay dynamic in the game shader. The AO
mode stores a grayscale occlusion factor and applies it only to the ambient diffuse contribution in game.

The image is stored as RGBM (gamma 2, range 8) in an 8-bit PNG packed in the file, so it also works on
the Web/Android export. node_bsdf_principled reads it through node_shader_gpu_lightmap (C), which looks
for the scene properties "ae_lightmap" (image name) and "ae_lightmap_use".
"""

import math

import bpy
from bpy.props import BoolProperty, EnumProperty, FloatProperty, FloatVectorProperty, IntProperty, StringProperty
from bpy.types import Operator
from mathutils import Matrix

UV_NAME = "Lightmap"
IMAGE_NAME = "AE_Lightmap"
VOLUME_IMAGE_NAME = "AE_LightVolume"
VOLUME_MAX_PROBES = 32  # per axis
NODE_NAME = "AE_lightmap_bake"
RGBM_RANGE = 8.0
MODE_INDIRECT = 'INDIRECT'
MODE_AO = 'AO'
MODE_STATIC = 'STATIC'
REASON_EXCLUDED = "Excluded from bake"

# Cycles units -> game units, measured with a light-only DIFFUSE bake of a white plane:
# Sun strength 1 gives 1/pi, a point light with "Constant" falloff strength 1 gives 1/(4 pi^2),
# a uniform World of radiance 1 gives 1 (same as the game probe/World diffuse).
SUN_SCALE = math.pi
POINT_SCALE = 4.0 * math.pi * math.pi


def tag_lightmap_materials(scene=None, context=None):
    """The baked image and its mode are compiled into the Game PBR material graph."""
    for mat in bpy.data.materials:
        if mat.use_nodes:
            mat.update_tag()


def classic_bake_color(mat):
    """Cor que o lado Classic devolve nos rebotes (aproximada: sem texturas)."""
    tree = mat.node_tree
    for node in tree.nodes:
        if node.bl_idname != "ShaderNodeOutput":
            continue
        socket = node.inputs["Color"]
        if not socket.is_linked:
            return tuple(socket.default_value)[:3]
        source = socket.links[0].from_node
        if source.bl_idname in {"ShaderNodeMaterial", "ShaderNodeExtendedMaterial"} and source.material:
            mat = source.material
        break
    return tuple(c * mat.diffuse_intensity for c in mat.diffuse_color)


def add_classic_bake_outputs(context, materials, added):
    """O Cycles só lê a saída PBR: material que o jogo desenha como Classic ganha uma temporária
    com a sua cor. Anota em added o que remove_classic_bake_outputs precisa desfazer."""
    from .anastacio_material_recipes import material_uses_pbr
    for mat in materials:
        if material_uses_pbr(context, mat):
            continue
        tree = mat.node_tree
        active = [n for n in tree.nodes
                  if n.bl_idname == "ShaderNodeOutputMaterial" and n.is_active_output]
        diffuse = tree.nodes.new("ShaderNodeBsdfDiffuse")
        added.append((tree, (diffuse,), active))
        diffuse.inputs["Color"].default_value = classic_bake_color(mat) + (1.0,)
        output = tree.nodes.new("ShaderNodeOutputMaterial")
        added[-1] = (tree, (diffuse, output), active)
        tree.links.new(diffuse.outputs[0], output.inputs["Surface"])
        for node in active:
            node.is_active_output = False
        output.is_active_output = True


def remove_classic_bake_outputs(added):
    for tree, nodes, active in added:
        for node in nodes:
            tree.nodes.remove(node)
        for node in active:
            node.is_active_output = True


def clear_light_volume(scene):
    """Deactivate the volume when the committed bake mode does not produce one."""
    image = bpy.data.images.get(scene.ae_lightvol)
    if image:
        image.use_fake_user = False
        if image.users == 0:
            bpy.data.images.remove(image)
    scene.ae_lightvol = ""
    scene.ae_lightvol_use = False


def lightmap_exclusion_reason(scene, ob):
    """One reason an object will not receive the *next* scene lightmap bake."""
    if ob.type != 'MESH' or not ob.data.polygons:
        return "Not a mesh with faces"
    if ob.hide_render:
        return "Hidden in render"
    if not any(ob.layers[i] and scene.layers[i] for i in range(20)):
        return "Outside the active scene layers"
    if ob.game.physics_type not in {'STATIC', 'NO_COLLISION', 'OCCLUDER', 'NAVMESH'}:
        return "Dynamic physics (use Static to bake)"
    if ob.game.controllers:
        return "Has logic controllers"
    if not ob.ae_lightmap_include:
        return REASON_EXCLUDED
    if not any(slot.material and slot.material.use_nodes for slot in ob.material_slots):
        return "Requires a node material"
    return None


def lightmap_objects(scene):
    """Static meshes that receive the lightmap; selection does not limit the scene bake."""
    return [ob for ob in scene.objects if ob.type == 'MESH' and
            lightmap_exclusion_reason(scene, ob) is None]


def lightmap_excluded_counts(scene):
    """Reasons shown in the panel before baking; count only mesh objects with faces."""
    counts = {}
    for ob in scene.objects:
        if ob.type == 'MESH' and ob.data.polygons:
            reason = lightmap_exclusion_reason(scene, ob)
            if reason:
                counts[reason] = counts.get(reason, 0) + 1
    return counts


def get_lightmap_include(ob):
    return not (bool(ob.get("ae_lightmap_exclude")) or
                "ae_lightmap_exclude" in ob.game.properties)


def set_lightmap_include(ob, include):
    # Keep old files' explicit game-property exclusion readable and editable in the new UI.
    if include:
        if "ae_lightmap_exclude" in ob:
            del ob["ae_lightmap_exclude"]
        index = ob.game.properties.find("ae_lightmap_exclude")
        if index != -1:
            ob.game.properties.remove(index)
    else:
        ob["ae_lightmap_exclude"] = True


def moving_objects(scene, static):
    """Meshes that move in the game (outside the lightmap): hidden while baking so they neither shadow
    the static scene nor tint the light volume, which lights them later."""
    return [ob for ob in scene.objects if ob.type == 'MESH' and not ob.hide_render and ob not in static and
            (ob.game.physics_type not in {'STATIC', 'NO_COLLISION', 'OCCLUDER', 'NAVMESH'} or ob.game.controllers)]


def volume_grid(objects, spacing):
    """Probe grid over the world bounds of the static meshes: (min, cell size, counts). Probe i sits at the
    cell center min + (i + 0.5) * cell, so the probes stay inside a room whose walls are the bounds."""
    import numpy as np
    lo = np.full(3, 1e30)
    hi = np.full(3, -1e30)
    for ob in objects:
        # from the vertices: bound_box is stale after make_lightmap_uvs rescales the mesh
        co = np.empty(len(ob.data.vertices) * 3, dtype=np.float64)
        ob.data.vertices.foreach_get("co", co)
        m = np.array(ob.matrix_world)
        w = co.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]
        lo = np.minimum(lo, w.min(axis=0))
        hi = np.maximum(hi, w.max(axis=0))
    lo, hi = lo.tolist(), hi.tolist()
    ext = [b - a for a, b in zip(lo, hi)]
    dims = [max(1, min(VOLUME_MAX_PROBES, int(math.ceil(e / spacing - 1e-3)))) for e in ext]
    cell = [max(e, 1e-3) / d for e, d in zip(ext, dims)]
    return lo, cell, dims


def fill_buried_probes(pixels, dims):
    """Probes inside a closed mesh (a sofa, a thick wall) see only back faces and bake black, which would
    darken objects passing near them. They take the average of their lit neighbors instead (in place)."""
    import numpy as np
    nx, ny, nz = dims
    # (k, j, face, i, rgb) -> (k, j, i, face, rgb)
    vol = pixels.reshape(nz, ny, 6, nx, 4)[..., :3].transpose(0, 1, 3, 2, 4).copy()
    lum = vol.max(axis=(3, 4))
    lit = lum > 0.05 * max(float(lum.mean()), 1e-6)
    for _ in range(max(dims)):
        if lit.all() or not lit.any():
            break
        acc = np.zeros_like(vol)
        cnt = np.zeros(lit.shape)
        for axis in range(3):
            for step in (-1, 1):
                src = np.roll(vol * lit[..., None, None], step, axis)
                n = np.roll(lit.astype(np.float64), step, axis)
                # no wrap-around at the grid border
                edge = [slice(None)] * 3
                edge[axis] = 0 if step == 1 else -1
                src[tuple(edge)] = 0.0
                n[tuple(edge)] = 0.0
                acc += src
                cnt += n
        grow = ~lit & (cnt > 0)
        vol[grow] = acc[grow] / cnt[grow][:, None, None]
        lit = lit | grow
    out = pixels.reshape(nz, ny, 6, nx, 4)
    out[..., :3] = vol.transpose(0, 1, 3, 2, 4)


def make_volume_mesh(scene, grid):
    """Temporary mesh: a 2 cm cube per probe whose six faces each cover one texel of the volume image
    (x = face * nx + i, y = k * ny + j, faces +X -X +Y -Y +Z -Z). A Cycles DIFFUSE bake of a face gives
    the irradiance from that direction: the ambient cube read by lightvol_sample (GLSL)."""
    from mathutils import Vector
    lo, cell, (nx, ny, nz) = grid
    width, height = nx * 6, ny * nz
    axes = (Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1)))
    h = 0.01
    verts, faces, uvs = [], [], []
    for k in range(nz):
        for j in range(ny):
            for i in range(nx):
                c = Vector([lo[a] + ((i, j, k)[a] + 0.5) * cell[a] for a in range(3)])
                for face in range(6):
                    a, s = face // 2, (1.0 if face % 2 == 0 else -1.0)
                    u, v = axes[(a + 1) % 3], axes[(a + 2) % 3]
                    if s < 0:
                        u, v = v, u
                    base = c + axes[a] * (s * h)
                    first = len(verts)
                    for du, dv in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                        verts.append(base + (u * du + v * dv) * h)
                        uvs.append(((face * nx + i + 0.5 + 0.45 * du) / width,
                                    (k * ny + j + 0.5 + 0.45 * dv) / height))
                    faces.append((first, first + 1, first + 2, first + 3))
    me = bpy.data.meshes.new("AE_lightvol_probes")
    me.from_pydata(verts, [], faces)
    me.uv_textures.new(name=UV_NAME)
    uv = me.uv_layers[0].data
    for loop in me.loops:
        uv[loop.index].uv = uvs[loop.vertex_index]
    mat = bpy.data.materials.new("AE_lightvol_probes")
    mat.use_nodes = True
    me.materials.append(mat)
    ob = bpy.data.objects.new("AE_lightvol_probes", me)
    scene.objects.link(ob)
    ob.layers = scene.layers
    vis = ob.cycles_visibility
    vis.diffuse = vis.glossy = vis.transmission = vis.scatter = vis.shadow = False
    return ob, mat, (width, height)


def scale_matrix(scale):
    m = Matrix.Identity(4)
    for i in range(3):
        m[i][i] = scale[i] if abs(scale[i]) > 1e-6 else 1.0
    return m


def select_only(scene, objects):
    for ob in scene.objects:
        ob.select = False
    for ob in objects:
        ob.select = True
    scene.objects.active = objects[0]


def lightmap_scale(ob):
    """Per-object texel density multiplier (Object.ae_lightmap_scale, default 1)."""
    return max(0.01, float(getattr(ob, "ae_lightmap_scale", 1.0)))


def native_library(name, setup):
    """Engine helper library (source/intern/<name>) next to the executable, or None."""
    import ctypes
    import os
    import sys
    path = os.path.join(os.path.dirname(bpy.app.binary_path),
                        name + ".dll" if sys.platform == "win32" else "lib" + name + ".so")
    if not os.path.isfile(path):
        return None
    try:
        lib = ctypes.CDLL(path)
    except OSError:
        return None
    setup(lib)
    return lib


XATLAS_BRUTE_FORCE = 0  # 1: brute-force chart placement, measured slower with no gain


def loop_triangles(me):
    """Triangles of every polygon as mesh loop indices (flat int64 array). Triangles directly; quads and
    n-gons by Blender's tessellation (a fan of a concave polygon covers area outside it: xatlas then
    folds it over other islands). Falls back to fans when bmesh drops an invalid face (its face indices
    would no longer match the mesh)."""
    import numpy as np
    start = np.empty(len(me.polygons), dtype=np.int64)
    total = np.empty(len(me.polygons), dtype=np.int64)
    me.polygons.foreach_get("loop_start", start)
    me.polygons.foreach_get("loop_total", total)
    tri = total == 3
    t = start[tri]
    out = [np.stack([t, t + 1, t + 2], axis=1).reshape(-1)]
    if not tri.all():
        import bmesh
        bm = bmesh.new()
        bm.from_mesh(me)
        if len(bm.faces) == len(me.polygons):
            # bmesh keeps the face order and the loop order of each face: loop = loop_start + position
            for f in bm.faces:
                base = int(start[f.index])
                for i, l in enumerate(f.loops):
                    l.index = base + i
            out.append(np.array([l.index for t3 in bm.calc_tessface() if len(t3[0].face.loops) > 3
                                 for l in t3], dtype=np.int64))
        else:
            s_start, n = start[~tri], total[~tri] - 2
            poly = np.repeat(np.arange(len(s_start)), n)
            k = np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n) + 1
            out.append(np.stack([s_start[poly], s_start[poly] + k, s_start[poly] + k + 1], axis=1).reshape(-1))
        bm.free()
    return np.concatenate(out)


def xatlas_pack(objects, size, margin_px):
    """Charts and packs the "Lightmap" UV layer of all objects with xatlas (ae_uvatlas): charts follow
    the mesh shape and fill the atlas tightly, so the same resolution gives more texels per meter.
    Sizes are in world units (object scale and Object.ae_lightmap_scale). False if unavailable."""
    import ctypes
    import numpy as np
    lib = native_library("ae_uvatlas", lambda lib: setattr(lib.ae_uvatlas, "argtypes", (
        ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p,
        ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_void_p)))
    if lib is None:
        return False
    positions, indices, corners, vert_counts, tri_counts = [], [], [], [], []
    for ob in objects:
        me = ob.data
        co = np.empty(len(me.vertices) * 3, dtype=np.float32)
        me.vertices.foreach_get("co", co)
        co = co.reshape(-1, 3)
        m = np.array(ob.matrix_world, dtype=np.float32)
        co = (co @ m[:3, :3].T) * lightmap_scale(ob)
        loop_vert = np.empty(len(me.loops), dtype=np.int64)
        me.loops.foreach_get("vertex_index", loop_vert)
        tris = loop_triangles(me)
        positions.append(co)
        indices.append(loop_vert[tris].astype(np.uint32))
        corners.append(tris)
        vert_counts.append(len(co))
        tri_counts.append(len(tris) // 3)
    pos = np.ascontiguousarray(np.concatenate(positions), dtype=np.float32)
    idx = np.ascontiguousarray(np.concatenate(indices), dtype=np.uint32)
    vc = np.array(vert_counts, dtype=np.int32)
    tc = np.array(tri_counts, dtype=np.int32)
    out = np.zeros(len(idx) * 2, dtype=np.float32)
    err = lib.ae_uvatlas(len(objects), vc.ctypes.data, pos.ctypes.data, tc.ctypes.data, idx.ctypes.data,
                         size, max(1, int(margin_px)), XATLAS_BRUTE_FORCE, out.ctypes.data)
    if err != 0:
        print("AE lightmap: xatlas failed (%d), using Lightmap Pack" % err)
        return False
    out = out.reshape(-1, 2)
    offset = 0
    results = []
    for ob, tris in zip(objects, corners):
        me = ob.data
        uv = np.zeros(len(me.loops) * 2, dtype=np.float32)
        part = out[offset:offset + len(tris)]
        uv.reshape(-1, 2)[tris] = part
        offset += len(tris)
        # a loop shared by triangles that xatlas put in different charts can hold only one UV: then the
        # polygon would stretch across the atlas; keep Lightmap Pack instead
        if np.abs(uv.reshape(-1, 2)[tris] - part).max(initial=0.0) > 1e-6:
            print("AE lightmap: xatlas split a polygon of %s across charts, using Lightmap Pack" % ob.name)
            return False
        results.append((me, uv))
    for me, uv in results:
        me.uv_layers[UV_NAME].data.foreach_set("uv", uv)
        me.update()
    return True


def read_uvs(ob):
    import numpy as np
    uv = np.empty(len(ob.data.loops) * 2, dtype=np.float32)
    ob.data.uv_layers[UV_NAME].data.foreach_get("uv", uv)
    return uv


def uv_area(objects, uvs=None):
    """Fraction of the atlas covered by the "Lightmap" UVs (same triangles given to xatlas)."""
    import numpy as np
    total = 0.0
    for i, ob in enumerate(objects):
        me = ob.data
        uv = (uvs[i] if uvs else read_uvs(ob)).reshape(-1, 2)
        t = loop_triangles(me).reshape(-1, 3)
        a, b, c = uv[t[:, 0]], uv[t[:, 1]], uv[t[:, 2]]
        total += 0.5 * np.abs((b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (c[:, 0] - a[:, 0]) * (b[:, 1] - a[:, 1])).sum()
    return total


def make_lightmap_uvs(scene, objects, size, margin_px=4):
    """Adds/refreshes the "Lightmap" UV layer and packs all objects in one atlas. Meshes shared by
    several objects are made single-user (each object needs its own place in the atlas)."""
    for ob in objects:
        if ob.data.users > 1:
            ob.data = ob.data.copy()
    for ob in objects:
        me = ob.data
        layer = me.uv_textures.get(UV_NAME) or me.uv_textures.new(name=UV_NAME)
        render = next((uv for uv in me.uv_textures if uv.active_render), None)
        me.uv_textures.active = layer
        if render is None or render == layer:
            # keep the material UV (first other layer) as the render one
            other = next((uv for uv in me.uv_textures if uv != layer), None)
            if other:
                other.active_render = True

    # both packers run (Lightmap Pack takes milliseconds) and the one that covers more of the atlas wins:
    # xatlas for curved meshes, Lightmap Pack for rooms of big rectangles
    xatlas_uvs = None
    if xatlas_pack(objects, size, margin_px):
        xatlas_uvs = [read_uvs(ob) for ob in objects]
    for ob in objects:
        me = ob.data
        # the packer measures faces in mesh space: apply the object scale meanwhile so a stretched
        # wall gets as many texels per meter as a small box
        # (times the per-object lightmap scale, to give an object more or fewer texels)
        me.transform(scale_matrix(ob.scale * lightmap_scale(ob)))

    # fallback without ae_uvatlas: Blender's Lightmap Pack (one box per face group, more empty space)
    # margin in texels of the atlas: each chart is contracted by this on every side, so two charts are
    # 2*margin_px apart and the dilation after the bake has room without bleeding into the neighbour.
    # (the operator turns the percentage into a divisor of the packed size)
    margin_pct = min(1.0, max(0.3, 100.0 * margin_px / float(size)))
    select_only(scene, objects)
    bpy.ops.uv.lightmap_pack(PREF_CONTEXT='ALL_OBJECTS', PREF_PACK_IN_ONE=True, PREF_NEW_UVLAYER=False,
                             PREF_APPLY_IMAGE=False, PREF_IMG_PX_SIZE=size, PREF_BOX_DIV=12,
                             PREF_MARGIN_DIV=margin_pct)

    for ob in objects:
        ob.data.transform(scale_matrix(ob.scale * lightmap_scale(ob)).inverted())

    if xatlas_uvs:
        pack_area = uv_area(objects)
        xatlas_area = uv_area(objects, xatlas_uvs)
        print("AE lightmap: atlas coverage xatlas %.0f%%, Lightmap Pack %.0f%%" %
              (100 * xatlas_area, 100 * pack_area))
        if xatlas_area >= pack_area:
            for ob, uv in zip(objects, xatlas_uvs):
                ob.data.uv_layers[UV_NAME].data.foreach_set("uv", uv)
                ob.data.update()
        print("AE lightmap: UV packer used: %s" % ("xatlas" if xatlas_area >= pack_area else "Lightmap Pack"))
    else:
        print("AE lightmap: UV packer used: Lightmap Pack (xatlas unavailable or failed)")


def emulate_game_lamp(ob):
    """Temporary Cycles copy of a lamp that lights like the game shader (scene_light_dir): Sun = energy,
    Point/Spot = energy / (1 + att1 d/D + att2 d^2/D^2), built with Light Falloff + Math nodes."""
    la = ob.data.copy()
    la.use_nodes = True
    nt = la.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputLamp")
    emit = nt.nodes.new("ShaderNodeEmission")
    emit.inputs["Color"].default_value = tuple(la.color) + (1.0,)
    nt.links.new(emit.outputs["Emission"], out.inputs["Surface"])
    if la.type in {'SUN', 'HEMI'}:
        emit.inputs["Strength"].default_value = SUN_SCALE * la.energy
    else:
        def math_node(op, a, b):
            m = nt.nodes.new("ShaderNodeMath")
            m.operation = op
            for i, v in enumerate((a, b)):
                if isinstance(v, float):
                    m.inputs[i].default_value = v
                else:
                    nt.links.new(v, m.inputs[i])
            return m.outputs[0]

        dist = nt.nodes.new("ShaderNodeLightFalloff")
        dist.inputs["Strength"].default_value = 1.0
        dist.inputs["Smooth"].default_value = 0.0
        d = dist.outputs["Linear"]  # = distance with strength 1
        D = max(la.distance, 1e-4)
        att1 = la.linear_attenuation / D
        att2 = la.quadratic_attenuation / (D * D)
        q = math_node('ADD', math_node('ADD', math_node('MULTIPLY', d, att1),
                                       math_node('MULTIPLY', math_node('MULTIPLY', d, d), att2)), 1.0)
        falloff = nt.nodes.new("ShaderNodeLightFalloff")
        falloff.inputs["Smooth"].default_value = 0.0
        nt.links.new(math_node('DIVIDE', POINT_SCALE * la.energy, q), falloff.inputs["Strength"])
        nt.links.new(falloff.outputs["Constant"], emit.inputs["Strength"])
        la.shadow_soft_size = min(la.shadow_soft_size, 0.1)
    if la.use_negative:
        emit.inputs["Strength"].default_value = 0.0
    original = ob.data
    ob.data = la
    return original, la


def configure_bake_device(scene, use_gpu):
    """Select the actual Cycles bake device and return the user settings to restore."""
    import _cycles
    addon = bpy.context.user_preferences.addons.get("cycles")
    if addon is None:
        return None
    prefs = addon.preferences
    old = (prefs.compute_device_type, scene.cycles.device,
           {d.id: d.use for d in prefs.devices})
    if use_gpu:
        # OpenCL is not tried: on the RX 6800M it baked slower than the CPU (82.6 s x 54.7 s, docs/cycles-bake-medicao.md).
        for kind in ('CUDA', 'HIP'):
            if not any(d[1] == kind for d in _cycles.available_devices(kind)):
                continue
            prefs.compute_device_type = kind
            prefs.get_devices()
            gpus = [d for d in prefs.devices if d.type == kind]
            # Prefer a dedicated card over integrated graphics. On old OpenCL drivers the same physical
            # Radeon can appear twice; use one device so it is not scheduled twice by Cycles.
            dedicated = [d for d in gpus if not d.name.endswith("Graphics")]
            selected = (dedicated or gpus)[:1] if kind == 'OPENCL' else (dedicated or gpus)
            if selected:
                for d in prefs.devices:
                    d.use = d in selected
                scene.cycles.device = 'GPU'
                print("AE lightmap: Cycles bake device %s (%s)" %
                      (kind, ", ".join(d.name for d in selected)))
                return old
    scene.cycles.device = 'CPU'
    print("AE lightmap: Cycles bake device CPU")
    return old


def restore_bake_device(scene, old):
    if old is None:
        return
    prefs = bpy.context.user_preferences.addons["cycles"].preferences
    prefs.compute_device_type = old[0]
    prefs.get_devices()
    for d in prefs.devices:
        if d.id in old[2]:
            d.use = old[2][d.id]
    scene.cycles.device = old[1]


def oidn_library():
    """ae_denoise (Intel Open Image Denoise wrapper, source/intern/ae_denoise) next to the executable, or None."""
    import ctypes
    return native_library("ae_denoise", lambda lib: setattr(
        lib.ae_denoise, "argtypes", (ctypes.c_void_p, ctypes.c_int, ctypes.c_int)))


def denoise_oidn(lib, pixels, mask, size):
    """AI denoise of the whole atlas; texels outside the charts keep their value (masked out later)."""
    import numpy as np
    rgb = np.ascontiguousarray(pixels.reshape(size, size, 4)[..., :3], dtype=np.float32)
    if lib.ae_denoise(rgb.ctypes.data, size, size) != 0:
        return None
    out = pixels.reshape(size, size, 4).copy()
    inside = mask.reshape(size, size) > 0.5
    out[inside, :3] = rgb[inside]
    return out.reshape(-1, 4)


def denoise(pixels, mask, size, radius=1, passes=2):
    """Masked box blur: averages only texels of baked charts, so the light of one wall never leaks into the
    chart next to it on the atlas. Cheap stand-in until OIDN is wired in."""
    import numpy as np
    rgb = pixels.reshape(size, size, 4)[..., :3].copy()
    w = (mask.reshape(size, size) > 0.5).astype(np.float32)
    for _ in range(passes):
        acc = np.zeros_like(rgb)
        cnt = np.zeros_like(w)
        for dy in range(-radius, radius + 1):
            for dx in range(-radius, radius + 1):
                sw = np.roll(np.roll(w, dy, 0), dx, 1)
                acc += np.roll(np.roll(rgb * w[..., None], dy, 0), dx, 1)
                cnt += sw
        rgb = np.where(cnt[..., None] > 0, acc / np.maximum(cnt, 1e-6)[..., None], rgb)
    out = pixels.reshape(size, size, 4).copy()
    out[..., :3] = rgb
    return out.reshape(-1, 4)


def dilate(pixels, mask, size, passes, keep_empty=None):
    """Edge padding: grows the baked charts outward texel by texel (each new texel = mean of its valid
    8-neighbours), so bilinear filtering and mipmaps at chart borders read lit texels instead of black.
    Returns (pixels, mask) with the grown texels marked valid."""
    import numpy as np
    rgb = pixels.reshape(size, size, 4)[..., :3].copy()
    valid = mask.reshape(size, size) > 0.5
    blocked = keep_empty.reshape(size, size) if keep_empty is not None else np.zeros_like(valid)
    offsets = [(dy, dx) for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dy or dx]
    for _ in range(passes):
        w = valid.astype(np.float32)
        pad_w = np.pad(w, 1)
        pad_c = np.pad(rgb * w[..., None], ((1, 1), (1, 1), (0, 0)))
        acc = np.zeros_like(rgb)
        cnt = np.zeros_like(w)
        for dy, dx in offsets:
            acc += pad_c[1 + dy:1 + dy + size, 1 + dx:1 + dx + size]
            cnt += pad_w[1 + dy:1 + dy + size, 1 + dx:1 + dx + size]
        grow = (~valid) & (cnt > 0) & (~blocked)
        if not grow.any():
            break
        rgb[grow] = acc[grow] / cnt[grow][:, None]
        valid = valid | grow
    out = pixels.reshape(size, size, 4).copy()
    out[..., :3] = rgb
    out[..., 3] = valid
    return out.reshape(-1, 4), valid.reshape(-1).astype(np.float32)


def save_lightmap_uvs(objects):
    """The "Lightmap" UVs and active layers, to undo make_lightmap_uvs when the bake is cancelled: the
    previous lightmap image only matches the previous UVs."""
    saved = []
    for ob in objects:
        layers = ob.data.uv_textures
        render = next((uv.name for uv in layers if uv.active_render), None)
        saved.append((ob, read_uvs(ob) if UV_NAME in layers else None,
                      layers.active.name if layers.active else None, render))
    return saved


def restore_lightmap_uvs(saved):
    for ob, uvs, active, render in saved:
        me = ob.data
        layer = me.uv_textures.get(UV_NAME)
        if layer is None:
            continue
        if uvs is None:
            me.uv_textures.remove(layer)
        else:
            me.uv_layers[UV_NAME].data.foreach_set("uv", uvs)
        if active and active in me.uv_textures:
            me.uv_textures.active = me.uv_textures[active]
        if render and render in me.uv_textures:
            me.uv_textures[render].active_render = True
        me.update()


class BakeCancelled(Exception):
    pass


def bake_progress(percent, status):
    """Bar in the Info header (drawn by INFO_HT_header). The bake blocks the UI, so the window is
    redrawn by hand at each step; status "" hides the bar."""
    wm = bpy.context.window_manager
    wm.ae_bake_progress = percent
    wm.ae_bake_status = status
    if bpy.app.background:
        return
    if status:
        print("AE lightmap: %3d%% %s" % (percent, status))
    try:
        bpy.ops.wm.redraw_timer(type='DRAW_WIN_SWAP', iterations=1)
    except RuntimeError:
        pass


def encode_rgbm(pixels, alpha_mask):
    """Linear irradiance -> RGBM (gamma 2, range 8). Texels outside the charts get alpha 0."""
    import numpy as np
    px = pixels.reshape(-1, 4)
    g = np.sqrt(np.clip(px[:, :3], 0.0, RGBM_RANGE * RGBM_RANGE)) / RGBM_RANGE
    a = np.clip(np.ceil(g.max(axis=1) * 255.0) / 255.0, 1.0 / 255.0, 1.0)
    out = np.empty_like(px)
    out[:, :3] = g / a[:, None]
    out[:, 3] = np.where(alpha_mask > 0.5, a, 0.0)
    out[alpha_mask <= 0.5, :3] = 0.0
    return out


class SCENE_OT_lightmap_bake(Operator):
    """Bake lighting for the static meshes into one automatic atlas used by Game PBR materials. """ \
        """Esc cancels and keeps the previous lightmap"""
    bl_idname = "scene.ae_lightmap_bake"
    bl_label = "Bake Scene"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        return context.scene and context.mode == 'OBJECT'

    def execute(self, context):
        """Scripts and background mode: blocks until the bake is done."""
        steps = self.bake_steps(context)
        result = None
        try:
            while True:
                kwargs, percent, percent_end, status = steps.send(result)
                bake_progress(percent, status)
                try:
                    result = bpy.ops.object.bake(**kwargs)
                except RuntimeError as ex:
                    steps.throw(ex)  # the scene is restored there
        except StopIteration as end:
            return end.value

    def invoke(self, context, event):
        """Button: each Cycles bake runs as a job, the window stays alive and Esc cancels."""
        wm = context.window_manager
        if bpy.app.background:
            return self.execute(context)
        if wm.object_bake_status == 'RUNNING' or wm.ae_bake_status:
            self.report({'WARNING'}, "A bake is already running")
            return {'CANCELLED'}
        self.steps = self.bake_steps(context)
        self.started = self.stop = False
        # the work starts in the first timer event: object.bake must install its Esc handler after ours
        self.timer = wm.event_timer_add(0.1, context.window)
        wm.modal_handler_add(self)
        return {'RUNNING_MODAL'}

    def advance(self, context, result):
        """Runs the main thread part up to the next Cycles bake and starts it. The operator result when done."""
        try:
            kwargs, self.percent, self.percent_end, self.status = self.steps.send(result)
            bake_progress(self.percent, self.status + " (Esc: cancel)")
            if bpy.ops.object.bake('INVOKE_DEFAULT', **kwargs) != {'RUNNING_MODAL'}:
                self.steps.send({'CANCELLED'})  # raises the error of a failed bake
        except StopIteration as end:
            return self.finish(context, end.value)
        except BakeCancelled:
            self.report({'INFO'}, "Bake cancelled, the previous lightmap was kept")
            return self.finish(context, {'CANCELLED'})
        except Exception as ex:
            import traceback
            traceback.print_exc()
            self.report({'ERROR'}, str(ex))
            return self.finish(context, {'CANCELLED'})
        return None

    def finish(self, context, result):
        if self.timer:
            context.window_manager.event_timer_remove(self.timer)
            self.timer = None
        self.steps = None
        return result

    def modal(self, context, event):
        # Every event stays here: the scene holds temporary lamps and nodes and a thread is reading it.
        # Esc reaches object.bake first, which stops the job.
        wm = context.window_manager
        if event.type == 'ESC':
            self.stop = True
        if event.type != 'TIMER':
            return {'RUNNING_MODAL'}
        if not self.started:
            self.started = True
            return self.advance(context, None) or {'RUNNING_MODAL'}
        state = wm.object_bake_status
        if state == 'RUNNING':
            percent = self.percent + (self.percent_end - self.percent) * wm.object_bake_progress
            if abs(percent - wm.ae_bake_progress) >= 0.5:
                wm.ae_bake_progress = percent
                for area in context.screen.areas:
                    if area.type == 'INFO':
                        area.tag_redraw()
            return {'RUNNING_MODAL'}
        if self.stop or state == 'CANCELLED':
            result = None
        else:
            result = {'FINISHED'} if state == 'FINISHED' else {'CANCELLED'}
        return self.advance(context, result or 'STOP') or {'RUNNING_MODAL'}

    def cancel(self, context):
        # window closed or file loaded: put the scene back, unless the bake thread is still using it
        if self.steps and context.window_manager.object_bake_status != 'RUNNING':
            self.steps.close()
        self.finish(context, None)

    def bake_steps(self, context):
        """The whole bake as a generator. Yields (object.bake arguments, percent, end percent, status) and
        receives the operator result, or 'STOP' to cancel."""
        import numpy as np
        scene = context.scene
        settings = scene.ae_lightmap_settings
        mode = settings.mode
        objects = lightmap_objects(scene)
        if not objects:
            self.report({'WARNING'}, "No static mesh with a node material to bake")
            return {'CANCELLED'}
        import addon_utils
        addon_utils.enable("cycles", default_set=False)

        bake_progress(2, "Lightmap UVs")
        # objects created or moved by a script are only placed where Cycles sees them after an update
        scene.update()
        size = int(settings.resolution)
        old_uvs = save_lightmap_uvs(objects)
        make_lightmap_uvs(scene, objects, size, max(2, settings.margin))
        done = False

        materials = {slot.material for ob in objects for slot in ob.material_slots
                     if slot.material and slot.material.use_nodes}
        added = []
        classic_outputs = []
        for mat in materials:
            node = mat.node_tree.nodes.new("ShaderNodeTexImage")
            node.name = NODE_NAME
            added.append((mat, node, mat.node_tree.nodes.active))
            mat.node_tree.nodes.active = node

        render = scene.render
        old = (render.engine, scene.cycles.samples if hasattr(scene, "cycles") else 0,
               scene.cycles.max_bounces, scene.cycles.diffuse_bounces)
        render.engine = 'CYCLES'
        scene.cycles.samples = settings.samples
        scene.cycles.max_bounces = max(scene.cycles.max_bounces, 4)
        scene.cycles.diffuse_bounces = max(scene.cycles.diffuse_bounces, 4)
        old_device = configure_bake_device(scene, settings.use_gpu)
        lamps = [ob for ob in scene.objects if ob.type == 'LAMP' and not ob.hide_render]
        hidden = moving_objects(scene, objects)
        swapped = []
        probe_ob = probe_mat = probe_target = None
        volume_passes = []
        old_world = scene.world
        temporary_world = None
        ao_state = None
        try:
            add_classic_bake_outputs(context, materials, classic_outputs)
            for ob in hidden:
                ob.hide_render = True
            if mode == MODE_AO:
                if scene.world is None:
                    temporary_world = bpy.data.worlds.new("AE_AO_Bake_World")
                    scene.world = temporary_world
                light = scene.world.light_settings
                ao_state = (light.use_ambient_occlusion, light.ao_factor, light.distance)
                light.use_ambient_occlusion = True
                light.ao_factor = settings.ao_strength
                light.distance = settings.ao_distance
            elif settings.use_volume:
                grid = volume_grid(objects, settings.volume_spacing)
                probe_ob, probe_mat, probe_size = make_volume_mesh(scene, grid)
                node = probe_mat.node_tree.nodes.new("ShaderNodeTexImage")
                probe_mat.node_tree.nodes.active = node
                probe_target = ([probe_ob], [(probe_mat, node, None)], probe_size, 0,
                                max(settings.samples * 32, 512))  # few texels: cheap
                scene.update()

            # where each pass ends in the progress bar: where the next one starts
            if mode == MODE_AO:
                marks = (8, 80)
            elif mode == MODE_STATIC:
                marks = (8, 20, 55, 80)
            else:
                marks = (8, 18, 45, 55, 80) if probe_target else (8, 45, 80)

            def bake_target(passes, target, percent, status, bake_type='DIFFUSE'):
                targets, nodes, (width, height), margin, samples = target
                select_only(scene, targets)
                scene.cycles.samples = samples
                # a fresh transparent image per pass: rewriting .pixels of the bake target makes Cycles
                # bake into a stale buffer; alpha stays 0 where no chart was baked
                work = bpy.data.images.new("AE_lightmap_work", width, height, alpha=True, float_buffer=True)
                work.generated_color = (0.0, 0.0, 0.0, 0.0)
                try:
                    for mat, node, active in nodes:
                        node.image = work
                    kwargs = dict(type=bake_type, margin=margin, use_clear=False)
                    if passes is not None:
                        kwargs['pass_filter'] = passes
                    # the active UV layer is "Lightmap"
                    result_status = yield kwargs, percent, next(m for m in marks if m > percent), status
                    if result_status == 'STOP':
                        raise BakeCancelled()
                    if result_status != {'FINISHED'}:
                        raise RuntimeError("The Cycles bake failed; no lightmap was saved. "
                                           "If the GPU was enabled, disable it and bake on the CPU.")
                    result = np.array(work.pixels[:], dtype=np.float32)
                finally:
                    for mat, node, active in nodes:
                        node.image = None
                    bpy.data.images.remove(work)
                return result

            lightmap_target = (objects, added, (size, size), settings.margin, settings.samples)

            def bake(passes, percent, status):
                # the light volume gets the same passes (same lamps), so moving objects match the lightmap
                if probe_target:
                    volume_passes.append((yield from bake_target(
                        passes, probe_target, percent, status + " (light volume)")))
                    percent += 10
                return (yield from bake_target(passes, lightmap_target, percent, status))

            if mode == MODE_AO:
                total = yield from bake_target(None, lightmap_target, 8, "Baking ambient occlusion", 'AO')
                total = total.reshape(-1, 4).copy()
                # Cycles' AO pass is a linear visibility factor. Keep it grayscale; Strength is an
                # artistic blend from unoccluded (1) to the measured result.
                ao = np.clip(total[:, :3].mean(axis=1), 0.0, 1.0)
                total[:, :3] = ao[:, None]
            else:
                # 1. bounces of the game lamps
                for ob in lamps:
                    swapped.append((ob, ) + emulate_game_lamp(ob))

                if mode == MODE_STATIC:
                    # The atlas receives the complete diffuse lighting, including shadows cast by
                    # static geometry. The volume remains indirect-only because moving objects still
                    # receive direct lamps at runtime.
                    if probe_target:
                        volume_passes.append((yield from bake_target(
                            {'INDIRECT'}, probe_target, 8, "Gerando luz indireta (volume de luz)")))
                    total = yield from bake_target(
                        {'DIRECT', 'INDIRECT'}, lightmap_target, 20, "Baking static lighting and shadows")
                    total = total.reshape(-1, 4).copy()

                    # DIRECT is additive. Removing the pass with lamps hidden keeps lamp direct light
                    # while honoring the World Light switch (and removes direct emissive contribution).
                    for ob in lamps:
                        ob.hide_render = True
                    if settings.use_world:
                        if probe_target:
                            volume_passes.append((yield from bake_target(
                                {'DIRECT'}, probe_target, 55, "Gerando luz do Mundo (volume de luz)")))
                    else:
                        world_direct = yield from bake_target(
                            {'DIRECT'}, lightmap_target, 55, "Removing World light from the static bake")
                        total[:, :3] = np.maximum(
                            0.0, total[:, :3] - world_direct.reshape(-1, 4)[:, :3])
                    for ob in lamps:
                        ob.hide_render = False
                else:
                    indirect = yield from bake({'INDIRECT'}, 8, "Gerando rebotes das luzes")
                    # 2. World and emissive meshes, direct (the game lamps stay live)
                    for ob in lamps:
                        ob.hide_render = True
                    direct = ((yield from bake({'DIRECT'}, 45, "Gerando luz do Mundo")) if settings.use_world
                              else np.zeros_like(indirect))
                    for ob in lamps:
                        ob.hide_render = False

                    total = indirect.reshape(-1, 4).copy()
                    total[:, :3] += direct.reshape(-1, 4)[:, :3]

                for ob, original, temp in swapped:
                    ob.data = original
                    bpy.data.lamps.remove(temp)
                swapped = []
            mask = total[:, 3].copy()
            # (0,0) and the wrapped corners stay empty: meshes without the UV layer read there
            corners = np.zeros((size, size), dtype=bool)
            corners[:2, :2] = corners[:2, -2:] = corners[-2:, :2] = corners[-2:, -2:] = True
            mask[corners.reshape(-1)] = 0.0
            atlas_coverage = 100.0 * float(np.count_nonzero(mask > 0.5)) / float(size * size)
            # fill the gutters before denoising so OIDN does not pull black into the chart borders
            bake_progress(80, "Denoising" if settings.use_denoise else "Filling margins")
            pad = max(4, settings.margin * 2)
            total[mask <= 0.5, :3] = 0.0
            total, grown = dilate(total, mask, size, pad, corners)
            if settings.use_denoise:
                lib = oidn_library()
                result = denoise_oidn(lib, total, mask, size) if lib else None
                total = result if result is not None else denoise(total, mask, size)
                print("AE lightmap: denoise", "OIDN" if result is not None else "box blur")
            if mode == MODE_AO:
                ao = np.clip(total[:, :3].mean(axis=1), 0.0, 1.0)
                ao = np.clip(1.0 - settings.ao_strength * (1.0 - ao), 0.0, 1.0)
                total[:, :3] = ao[:, None]
            # denoise only trusted the charts: rebuild the padding from the denoised chart texels
            total[mask <= 0.5, :3] = 0.0
            total, mask = dilate(total, mask, size, pad, corners)
            encoded = encode_rgbm(total, mask)
            if probe_target:
                vol = volume_passes[0].reshape(-1, 4).copy()
                for extra in volume_passes[1:]:
                    vol[:, :3] += extra.reshape(-1, 4)[:, :3]
                fill_buried_probes(vol, grid[2])
                volume_encoded = encode_rgbm(vol, np.ones(len(vol), dtype=np.float32))
            done = True
        finally:
            bake_progress(0, "")
            for ob in hidden:
                ob.hide_render = False
            if probe_ob:
                me = probe_ob.data
                bpy.data.objects.remove(probe_ob)
                bpy.data.meshes.remove(me)
                bpy.data.materials.remove(probe_mat)
            for ob, original, temp in swapped:
                ob.data = original
                bpy.data.lamps.remove(temp)
            for ob in lamps:
                ob.hide_render = False
            remove_classic_bake_outputs(classic_outputs)
            for mat, node, active in added:
                mat.node_tree.nodes.remove(node)
                if active:
                    mat.node_tree.nodes.active = active
            restore_bake_device(scene, old_device)
            if ao_state and scene.world:
                light = scene.world.light_settings
                light.use_ambient_occlusion, light.ao_factor, light.distance = ao_state
            if temporary_world:
                scene.world = old_world
                bpy.data.worlds.remove(temporary_world)
            render.engine = old[0]
            scene.cycles.samples = old[1] or scene.cycles.samples
            scene.cycles.max_bounces = old[2]
            scene.cycles.diffuse_bounces = old[3]
            if not done:
                restore_lightmap_uvs(old_uvs)

        image = bpy.data.images.get(scene.ae_lightmap) or bpy.data.images.get(IMAGE_NAME)
        if image and (image.size[0] != size or image.size[1] != size):
            bpy.data.images.remove(image)
            image = None
        if image is None:
            image = bpy.data.images.new(IMAGE_NAME, size, size, alpha=True)
        image.colorspace_settings.name = 'Non-Color'
        image.alpha_mode = 'STRAIGHT'
        image.use_alpha = True
        image.pixels = encoded.reshape(-1).tolist()
        image.pack(as_png=True)
        image.use_fake_user = True

        scene.ae_lightmap = image.name
        scene.ae_lightmap_use = True
        scene.ae_lightmap_mode = mode
        scene.ae_lightmap_atlas_coverage = atlas_coverage

        if probe_target:
            width, height = probe_size
            vimage = bpy.data.images.get(scene.ae_lightvol) or bpy.data.images.get(VOLUME_IMAGE_NAME)
            if vimage and tuple(vimage.size) != (width, height):
                bpy.data.images.remove(vimage)
                vimage = None
            if vimage is None:
                vimage = bpy.data.images.new(VOLUME_IMAGE_NAME, width, height, alpha=True)
            vimage.colorspace_settings.name = 'Non-Color'
            vimage.alpha_mode = 'STRAIGHT'
            vimage.use_alpha = True
            vimage.pixels = volume_encoded.reshape(-1).tolist()
            vimage.pack(as_png=True)
            vimage.use_fake_user = True
            scene.ae_lightvol = vimage.name
            scene.ae_lightvol_grid = list(grid[0]) + list(grid[1]) + [float(d) for d in grid[2]]
            scene.ae_lightvol_use = True
            print("AE lightmap: light volume %dx%dx%d probes" % tuple(grid[2]))
        else:
            clear_light_volume(scene)
        # recompile the game materials with the new texture
        tag_lightmap_materials()
        mode_names = {
            MODE_INDIRECT: "Indirect + Dynamic Shadows",
            MODE_AO: "Ambient Occlusion",
            MODE_STATIC: "Static Lighting + Shadows",
        }
        mode_name = mode_names.get(mode, "Baked Lighting")
        self.report({'INFO'}, "%s baked: %d objects, %dx%d" % (mode_name, len(objects), size, size))
        return {'FINISHED'}


class SCENE_OT_lightmap_clear(Operator):
    """Remove the baked lightmap (image and "Lightmap" UV layers); materials go back to the probe/World """ \
        """ambient"""
    bl_idname = "scene.ae_lightmap_clear"
    bl_label = "Clear Lightmap"
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        scene = context.scene
        image = bpy.data.images.get(scene.ae_lightmap)
        if image:
            image.use_fake_user = False
            if image.users == 0:
                bpy.data.images.remove(image)
        for ob in scene.objects:
            if ob.type == 'MESH':
                layer = ob.data.uv_textures.get(UV_NAME)
                if layer:
                    ob.data.uv_textures.remove(layer)
        scene.ae_lightmap = ""
        scene.ae_lightmap_use = False
        scene.ae_lightmap_mode = MODE_INDIRECT
        scene.ae_lightmap_atlas_coverage = -1.0
        clear_light_volume(scene)
        tag_lightmap_materials()
        return {'FINISHED'}


class AnastacioLightmapSettings(bpy.types.PropertyGroup):
    mode: EnumProperty(
        name="Bake Mode",
        description="Lighting result produced by the next bake",
        items=((MODE_INDIRECT, "Indirect + Dynamic Shadows",
                "Bakes indirect and World light; direct lights and shadows stay dynamic"),
               (MODE_AO, "Ambient Occlusion",
                "Bakes contact occlusion and applies it only to ambient diffuse lighting"),
               (MODE_STATIC, "Static Lighting + Shadows",
                "Bakes direct and indirect diffuse lighting, with shadows, for static objects")),
        default=MODE_INDIRECT)
    resolution: EnumProperty(
        name="Resolution",
        description="Lightmap atlas size (one texture for the whole scene)",
        items=(('256', "256", ""), ('512', "512", ""), ('1024', "1024", ""), ('2048', "2048", ""), ('4096', "4096", "")),
        default='1024')
    use_denoise: BoolProperty(
        name="Denoise", description="Smooths noise inside each island (allows fewer samples)",
        default=True)
    use_gpu: BoolProperty(
        name="GPU", description="Bakes on the graphics card when Cycles finds a supported one (CUDA, or HIP in builds with AMD support); "
        "usually faster than the CPU", default=True)
    samples: IntProperty(
        name="Samples", description="Cycles samples per texel (more = less noise, slower bake). The default of 32 is meant for Denoise on; raise it if you turn Denoise off",
        default=32, min=8, max=8192)
    margin: IntProperty(
        name="Margin", description="Pixels that extend the baked islands (avoids dark seams)",
        default=4, min=0, max=32)
    ao_distance: FloatProperty(
        name="Distance", description="Maximum world distance searched for ambient occlusion",
        default=3.0, min=0.01, max=1000.0, soft_max=50.0, subtype='DISTANCE', unit='LENGTH')
    ao_strength: FloatProperty(
        name="Strength", description="Amount of baked ambient occlusion (1 is physically neutral)",
        default=1.0, min=0.0, max=2.0, soft_max=1.0)
    use_world: BoolProperty(
        name="World Light",
        description="Also bakes the sky/World and emissive meshes (the lightmap replaces the probe/World "
                    "diffuse lighting in game)",
        default=True)
    use_volume: BoolProperty(
        name="Light Volume",
        description="Also bakes a grid of light probes that lights moving objects (outside the lightmap) "
                    "with the same bounced light",
        default=True)
    volume_spacing: FloatProperty(
        name="Probe Spacing", description="Distance between the light volume probes",
        default=1.0, min=0.1, max=100.0, subtype='DISTANCE', unit='LENGTH')


classes = (
    AnastacioLightmapSettings,
    SCENE_OT_lightmap_bake,
    SCENE_OT_lightmap_clear,
)


def register_props():
    bpy.types.Object.ae_lightmap_scale = FloatProperty(
        name="Lightmap Scale",
        description="Texel density of this object in the lightmap atlas (2 = twice as sharp, 0.5 = half)",
        default=1.0, min=0.05, max=16.0, soft_min=0.1, soft_max=8.0)
    bpy.types.Object.ae_lightmap_include = BoolProperty(
        name="Receive Baked Lighting",
        description="Receives the next lightmap when eligible; excluded static meshes can still cast baked shadows",
        get=get_lightmap_include, set=set_lightmap_include)
    bpy.types.Scene.ae_lightmap_settings = bpy.props.PointerProperty(type=AnastacioLightmapSettings)
    # Plain scene properties: read by name from C (node_shader_gpu_lightmap).
    bpy.types.Scene.ae_lightmap = StringProperty(
        name="Lightmap Image", description="Baked lightmap atlas used by the game PBR materials")
    bpy.types.Scene.ae_lightmap_use = BoolProperty(
        name="Use Lightmap",
        description="Lights static meshes with the baked lightmap (works on Desktop, Web and Android)",
        default=False, update=tag_lightmap_materials)
    bpy.types.Scene.ae_lightmap_mode = StringProperty(
        name="Baked Lighting Mode",
        description="Mode stored in the current lightmap; changing Bake Mode does not change it",
        default=MODE_INDIRECT, options={'HIDDEN'})
    bpy.types.Scene.ae_lightmap_atlas_coverage = FloatProperty(
        name="Atlas Coverage", description="Percentage of image pixels covered by the baked UV islands",
        default=-1.0, min=-1.0, max=100.0, options={'HIDDEN'})
    bpy.types.Scene.ae_lightvol = StringProperty(
        name="Light Volume Image", description="Baked light volume (ambient cube per probe) for moving objects")
    bpy.types.Scene.ae_lightvol_use = BoolProperty(
        name="Use Light Volume",
        description="Lights moving objects with the baked light volume (6 texture reads per pixel)",
        default=False, update=tag_lightmap_materials)
    bpy.types.WindowManager.ae_bake_progress = FloatProperty(
        name="Bake Progress", subtype='PERCENTAGE', min=0.0, max=100.0, options={'SKIP_SAVE'})
    bpy.types.WindowManager.ae_bake_status = StringProperty(options={'SKIP_SAVE'})
    bpy.types.Scene.ae_lightvol_grid = FloatVectorProperty(
        name="Light Volume Grid", description="Minimum xyz, cell size xyz and probe counts xyz",
        size=9, options={'HIDDEN'})


def unregister_props():
    del bpy.types.WindowManager.ae_bake_status
    del bpy.types.WindowManager.ae_bake_progress
    del bpy.types.Object.ae_lightmap_scale
    del bpy.types.Object.ae_lightmap_include
    del bpy.types.Scene.ae_lightvol_grid
    del bpy.types.Scene.ae_lightvol_use
    del bpy.types.Scene.ae_lightvol
    del bpy.types.Scene.ae_lightmap_mode
    del bpy.types.Scene.ae_lightmap_atlas_coverage
    del bpy.types.Scene.ae_lightmap_use
    del bpy.types.Scene.ae_lightmap
    del bpy.types.Scene.ae_lightmap_settings
