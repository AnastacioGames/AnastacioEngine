# SPDX-License-Identifier: GPL-2.0-or-later
"""Exploded scene in the 3D View: one sheet per system, drawn above or beside the scene.

Sheet 0 (visual) is the scene itself. The other sheets redraw only what a system sees (collision shapes,
occluders, probes, LOD, lamps) shifted by a gap. Nothing is moved and nothing is saved to the file."""

import math

import bgl
import blf
import bpy
from bpy.app.handlers import persistent
from bpy.app.translations import pgettext_iface as iface_
from bpy.types import Operator, Panel
from mathutils import Matrix, Vector

MAX_OBJECTS = 600
MAX_EDGES = 3000  # a bigger mesh is drawn as its box

SHEETS = (
    # id, name, icon, color
    ('COLLISION', "Collision", 'MOD_PHYSICS', (0.35, 0.95, 0.45)),
    ('OCCLUDERS', "Occluders", 'RESTRICT_RENDER_ON', (1.0, 0.45, 0.25)),
    ('PROBES', "Probes", 'LAMP_HEMI', (0.3, 0.8, 1.0)),
    ('LOD', "LOD / Impostors", 'MOD_DECIM', (0.85, 0.5, 1.0)),
    ('LAMPS', "Lamps", 'LAMP_POINT', (1.0, 0.85, 0.3)),
)
DYNAMIC = (1.0, 0.7, 0.2)
SENSOR = (1.0, 0.4, 0.85)

BOX_EDGES = ((0, 1), (1, 2), (2, 3), (3, 0), (4, 5), (5, 6), (6, 7), (7, 4), (0, 4), (1, 5), (2, 6), (3, 7))

# Corners of each face of a box, in the order of _corners().
BOX_FACES = ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7))
LIGHT = Vector((0.35, -0.5, 0.8)).normalized()

_handles = []


def _lines(points, color, alpha=0.9):
    bgl.glColor4f(color[0], color[1], color[2], alpha)
    bgl.glBegin(bgl.GL_LINES)
    for p in points:
        bgl.glVertex3f(p[0], p[1], p[2])
    bgl.glEnd()


def _corners(lo, hi):
    return [Vector((x, y, z)) for z in (lo[2], hi[2])
            for x, y in ((lo[0], lo[1]), (hi[0], lo[1]), (hi[0], hi[1]), (lo[0], hi[1]))]


def _box(matrix, lo, hi):
    c = [matrix * v for v in _corners(lo, hi)]
    return [c[i] for edge in BOX_EDGES for i in edge]


def _triangles(points, polygons):
    """[(shade, (a, b, c))] of convex polygons, shaded by the face normal so the volume reads."""
    result = []
    for indices in polygons:
        a = points[indices[0]]
        normal = (points[indices[1]] - a).cross(points[indices[2]] - a)
        shade = 0.55 + 0.45 * abs(normal.normalized().dot(LIGHT))
        for i in range(1, len(indices) - 1):
            result.append((shade, (a, points[indices[i]], points[indices[i + 1]])))
    return result


def _box_faces(matrix, lo, hi):
    return _triangles([matrix * v for v in _corners(lo, hi)], BOX_FACES)


def _mesh_faces(ob):
    mesh = ob.data
    if len(mesh.edges) > MAX_EDGES or not mesh.polygons:
        return _box_faces(ob.matrix_world, *_bounds(ob))
    matrix = ob.matrix_world
    return _triangles([matrix * v.co for v in mesh.vertices], [p.vertices for p in mesh.polygons])


def _bounds(ob):
    box = ob.bound_box
    return ([min(v[i] for v in box) for i in range(3)], [max(v[i] for v in box) for i in range(3)])


def _mesh_lines(ob):
    mesh = ob.data
    if len(mesh.edges) > MAX_EDGES or not mesh.edges:
        return _box(ob.matrix_world, *_bounds(ob))
    matrix = ob.matrix_world
    verts = [matrix * v.co for v in mesh.vertices]
    return [verts[i] for edge in mesh.edges for i in edge.vertices]


def _circle(matrix, radius, axis=2, z=0.0, segments=32):
    u, v = ((1, 2), (0, 2), (0, 1))[axis]
    points = []
    for i in range(segments + 1):
        angle = 2.0 * math.pi * i / segments
        p = Vector((0.0, 0.0, 0.0))
        p[u] = math.cos(angle) * radius
        p[v] = math.sin(angle) * radius
        p[axis] = z
        points.append(matrix * p)
    return [points[i + k] for i in range(segments) for k in (0, 1)]


def _collision(ob):
    """(color, lines) of the shape the physics uses, or None."""
    if ob.type != 'MESH':
        return None
    game = ob.game
    kind = game.physics_type
    if kind in {'NO_COLLISION', 'OCCLUDER', 'NAVMESH'}:
        return None
    color = {'STATIC': SHEETS[0][3], 'SENSOR': SENSOR}.get(kind, DYNAMIC)
    lo, hi = _bounds(ob)
    center = [(a + b) * 0.5 for a, b in zip(lo, hi)]
    half = [max((b - a) * 0.5, 0.0) for a, b in zip(lo, hi)]
    # The game centers box, cylinder, cone and capsule on the mesh, except for characters.
    if kind == 'CHARACTER':
        center = [0.0, 0.0, 0.0]
        lo, hi = [-h for h in half], half
    matrix = ob.matrix_world * Matrix.Translation(center)

    # Same choice as the game (CcdPhysicsEnvironment): without bounds, moving bodies and characters are a
    # sphere and the rest uses the triangles. A sphere always has the object radius, never the mesh size.
    if game.use_collision_bounds:
        shape = game.collision_bounds_type
    elif kind == 'CHARACTER' or kind in {'DYNAMIC', 'RIGID_BODY'} or (kind == 'SENSOR' and game.use_actor):
        shape = 'SPHERE'
    else:
        shape = 'TRIANGLE_MESH'

    if shape == 'BOX':
        return color, _box(ob.matrix_world, lo, hi), _box_faces(ob.matrix_world, lo, hi)
    if shape == 'SPHERE':
        matrix, radius = ob.matrix_world, game.radius  # around the object origin, as in the game
        return color, (_circle(matrix, radius, 0) + _circle(matrix, radius, 1) + _circle(matrix, radius, 2)), []
    if shape in {'CYLINDER', 'CONE', 'CAPSULE'}:
        radius = max(half[0], half[1])
        top = half[2] - radius if shape == 'CAPSULE' else half[2]
        top = max(top, 0.0)
        lines = _circle(matrix, radius, z=-top)
        if shape != 'CONE':
            lines += _circle(matrix, radius, z=top)
        for x, y in ((radius, 0.0), (-radius, 0.0), (0.0, radius), (0.0, -radius)):
            tip = (0.0, 0.0, top) if shape == 'CONE' else (x, y, top)
            lines += [matrix * Vector((x, y, -top)), matrix * Vector(tip)]
        if shape == 'CAPSULE':
            for z in (-top, top):
                lines += _arc(matrix, radius, 0, z) + _arc(matrix, radius, 1, z)
        return color, lines, []
    return color, _mesh_lines(ob), _mesh_faces(ob)  # CONVEX_HULL, TRIANGLE_MESH


def _arc(matrix, radius, axis, z, segments=16):
    """Half circle that closes one end of a capsule."""
    side = 1.0 if z > 0.0 else -1.0
    points = []
    for i in range(segments + 1):
        angle = math.pi * i / segments
        p = Vector((0.0, 0.0, z + side * math.sin(angle) * radius))
        p[1 - axis] = math.cos(angle) * radius
        points.append(matrix * p)
    return [points[i + k] for i in range(segments) for k in (0, 1)]


def _occluder(ob):
    if ob.type == 'MESH' and (ob.game.physics_type == 'OCCLUDER' or ob.game.use_occlude_culling):
        return SHEETS[1][3], _mesh_lines(ob), _mesh_faces(ob)
    return None


def _probes(ob):
    if ob.type != 'EMPTY' or "probe_volume" not in ob.game.properties:
        return None
    try:
        spacing = max(float(ob.game.properties["probe_volume"].value) or 4.0, 0.25)
    except ValueError:
        return None
    # Same box as the game: world axes, rotation ignored.
    scale = ob.matrix_world.to_scale()
    half = [max(abs(scale[i]) * ob.empty_draw_size, 0.01) for i in range(3)]
    center = ob.matrix_world.translation
    lo = [center[i] - half[i] for i in range(3)]
    hi = [center[i] + half[i] for i in range(3)]
    lines = _box(Matrix.Identity(4), lo, hi)
    dims = [max(2, int(math.ceil(2.0 * h / spacing - 1e-6)) + 1) for h in half]
    if dims[0] * dims[1] * dims[2] <= 512:
        tick = min(0.15, spacing * 0.1)
        for ix in range(dims[0]):
            for iy in range(dims[1]):
                for iz in range(dims[2]):
                    p = [lo[i] + 2.0 * half[i] * n / (dims[i] - 1) for i, n in enumerate((ix, iy, iz))]
                    for axis in range(3):
                        for sign in (-tick, tick):
                            q = list(p)
                            q[axis] += sign
                            lines.append(Vector(q))
    return SHEETS[2][3], lines, _box_faces(Matrix.Identity(4), lo, hi)


def _lod(ob):
    impostor = "box_impostor_source" in ob
    if ob.type != 'MESH' or (len(ob.lod_levels) < 2 and not impostor):
        return None
    lines = _box(ob.matrix_world, *_bounds(ob))
    if ob.select and not impostor:
        # Switch distances, only for what is selected: they are usually much larger than the object.
        place = Matrix.Translation(ob.matrix_world.translation)
        for level in ob.lod_levels[1:]:
            ring = _circle(place, level.distance, segments=128)
            lines += [p for i in range(0, len(ring), 4) for p in ring[i:i + 2]]  # dashed
    return SHEETS[3][3], lines, _box_faces(ob.matrix_world, *_bounds(ob))


def _lamps(ob):
    if ob.type != 'LAMP':
        return None
    lamp = ob.data
    matrix = ob.matrix_world.normalized()
    p = matrix.translation
    lines = []
    for axis in range(3):
        for sign in (-0.3, 0.3):
            q = p.copy()
            q[axis] += sign
            lines += [p, q]
    if lamp.type in {'POINT', 'HEMI'}:
        place = Matrix.Translation(p)
        lines += _circle(place, lamp.distance, 2) + _circle(place, lamp.distance, 0)
    elif lamp.type == 'SPOT':
        radius = math.tan(min(lamp.spot_size, math.radians(179.0)) * 0.5) * lamp.distance
        lines += _circle(matrix, radius, z=-lamp.distance)
        for x, y in ((radius, 0.0), (-radius, 0.0), (0.0, radius), (0.0, -radius)):
            lines += [p, matrix * Vector((x, y, -lamp.distance))]
    else:
        lines += [p, matrix * Vector((0.0, 0.0, -3.0))]
    return SHEETS[4][3], lines, []


BUILDERS = {'COLLISION': _collision, 'OCCLUDERS': _occluder, 'PROBES': _probes, 'LOD': _lod, 'LAMPS': _lamps}


def _scene_objects(context):
    view = context.space_data
    layers = view.layers if not view.lock_camera_and_layers else context.scene.layers
    selected_only = context.window_manager.scene_layers_selected
    count = 0
    for ob in context.scene.objects:
        if ob.hide or (selected_only and not ob.select):
            continue
        if view.local_view:
            if not any(ob.layers_local_view):
                continue
        elif not any(a and b for a, b in zip(ob.layers, layers)):
            continue
        yield ob
        count += 1
        if count >= MAX_OBJECTS:
            return


# The geometry of each object is kept in GPU display lists and rebuilt only when the object changes: sending
# every vertex from Python on each redraw took almost a second with a hundred dense meshes.
_cache = {}  # object pointer -> {"sig", "lo", "hi", "sheets": {sheet key: (first list, color) or None}}
_mesh_edits = {}  # mesh pointer -> number of edits, for changes that keep the counts and the bounds
_MAX_CACHED = MAX_OBJECTS * 2


def _signature(ob):
    """Everything the builders read from an object."""
    kind = ob.type
    sig = [kind, tuple(tuple(row) for row in ob.matrix_world)]
    if kind == 'MESH':
        game, mesh, box = ob.game, ob.data, ob.bound_box
        sig += [game.physics_type, game.use_collision_bounds, game.collision_bounds_type, game.radius,
                game.use_actor, game.use_occlude_culling, ob.select, "box_impostor_source" in ob,
                mesh.as_pointer(), _mesh_edits.get(mesh.as_pointer(), 0), len(mesh.vertices), len(mesh.edges),
                len(mesh.polygons), tuple(box[0]), tuple(box[6])]
        if len(ob.lod_levels):
            sig += [level.distance for level in ob.lod_levels]
    elif kind == 'LAMP':
        sig += [ob.data.type, ob.data.distance, getattr(ob.data, "spot_size", 0.0)]
    elif kind == 'EMPTY' and "probe_volume" in ob.game.properties:
        sig += [ob.empty_draw_size, str(ob.game.properties["probe_volume"].value)]
    return sig


def _delete(entry):
    for lists in entry["sheets"].values():
        if lists:
            bgl.glDeleteLists(lists[0], 3)


def _free():
    for entry in _cache.values():
        _delete(entry)
    _cache.clear()


def _entry(ob):
    """Cached bounds and lists of an object, emptied when it changed."""
    sig = _signature(ob)
    entry = _cache.get(ob.as_pointer())
    if entry is None or entry["sig"] != sig:
        if entry is not None:
            _delete(entry)
        points = ([ob.matrix_world * Vector(v) for v in ob.bound_box] if ob.type == 'MESH'
                  else [ob.matrix_world.translation.copy()])
        entry = _cache[ob.as_pointer()] = {
            "sig": sig, "sheets": {}, "mesh": ob.type == 'MESH',
            "lo": [min(p[i] for p in points) for i in range(3)],
            "hi": [max(p[i] for p in points) for i in range(3)]}
    return entry


def _compile(item):
    """Three lists in a row: translucent faces, soft halo and crisp outline."""
    color, lines, faces = item
    first = bgl.glGenLists(3)
    bgl.glNewList(first, bgl.GL_COMPILE)
    bgl.glBegin(bgl.GL_TRIANGLES)
    for shade, triangle in faces:
        bgl.glColor4f(color[0] * shade, color[1] * shade, color[2] * shade, 0.22)
        for p in triangle:
            bgl.glVertex3f(p[0], p[1], p[2])
    bgl.glEnd()
    bgl.glEndList()
    for n, alpha in ((1, 0.16), (2, 0.95)):
        bgl.glNewList(first + n, bgl.GL_COMPILE)
        _lines(lines, color, alpha)
        bgl.glEndList()
    return first, color


def _items(key, objects, entries):
    """First list of every object shown on a sheet."""
    result = []
    for ob, entry in zip(objects, entries):
        sheets = entry["sheets"]
        if key not in sheets:
            item = BUILDERS[key](ob)
            sheets[key] = _compile(item) if item else None
        if sheets[key]:
            result.append(sheets[key][0])
    return result


def _layout(context, entries):
    """Offset of each visible sheet and the footprint of the scene."""
    wm = context.window_manager
    boxes = [e for e in entries if e["mesh"]] or entries
    if boxes:
        lo = [min(e["lo"][i] for e in boxes) for i in range(3)]
        hi = [max(e["hi"][i] for e in boxes) for i in range(3)]
    else:
        lo, hi = [0.0, 0.0, 0.0], [0.0, 0.0, 0.0]
    axis = 2 if wm.scene_layers_direction == 'VERTICAL' else 0
    gap = max(hi[axis] - lo[axis], max(hi[i] - lo[i] for i in range(3)) * 0.3, 1.0) * wm.scene_layers_gap
    visible = [sheet for sheet, shown in zip(SHEETS, wm.scene_layers_sheets) if shown]
    offsets = []
    for n, sheet in enumerate(visible, 1):
        offset = Vector((0.0, 0.0, 0.0))
        offset[axis] = gap * n
        offsets.append((sheet, offset))
    return offsets, lo, hi


def _rounded(lo, hi, margin, z):
    """Outline of a rectangle with round corners on the XY plane."""
    x0, y0, x1, y1 = lo[0] - margin, lo[1] - margin, hi[0] + margin, hi[1] + margin
    radius = min(x1 - x0, y1 - y0) * 0.08
    points = []
    for cx, cy, start in ((x1 - radius, y1 - radius, 0.0), (x0 + radius, y1 - radius, 0.5),
                          (x0 + radius, y0 + radius, 1.0), (x1 - radius, y0 + radius, 1.5)):
        for i in range(7):
            angle = math.pi * (start + i / 12.0)
            points.append(Vector((cx + math.cos(angle) * radius, cy + math.sin(angle) * radius, z)))
    return points


def _polygon(mode, points):
    bgl.glBegin(mode)
    for p in points:
        bgl.glVertex3f(p[0], p[1], p[2])
    bgl.glEnd()


def _sheet(outline, lo, hi, margin, color):
    """Translucent plate, stronger toward the far edge, with a faint grid and a glowing border."""
    y0, depth = lo[1] - margin, max(hi[1] - lo[1] + 2.0 * margin, 1e-6)
    bgl.glDepthMask(0)
    bgl.glBegin(bgl.GL_TRIANGLE_FAN)
    for p in outline:
        bgl.glColor4f(color[0], color[1], color[2], 0.04 + 0.12 * (p[1] - y0) / depth)
        bgl.glVertex3f(p[0], p[1], p[2])
    bgl.glEnd()
    z = outline[0][2]
    grid = []
    for n in range(1, 8):
        x = lo[0] - margin + (hi[0] - lo[0] + 2.0 * margin) * n / 8.0
        y = y0 + depth * n / 8.0
        grid += [(x, y0, z), (x, y0 + depth, z), (lo[0] - margin, y, z), (hi[0] + margin, y, z)]
    bgl.glLineWidth(1.0)
    _lines(grid, color, 0.10)
    ring = [outline[(i + k) % len(outline)] for i in range(len(outline)) for k in (0, 1)]
    bgl.glLineWidth(6.0)
    _lines(ring, color, 0.12)
    bgl.glLineWidth(1.5)
    _lines(ring, color, 0.85)
    bgl.glDepthMask(1)


def _shapes(lists, offset):
    """Faces first (translucent), then every outline twice: a soft halo and a crisp core."""
    bgl.glDepthMask(0)
    bgl.glPushMatrix()
    bgl.glTranslatef(offset[0], offset[1], offset[2])
    for first in lists:
        bgl.glCallList(first)
    for n, width in ((1, 5.0), (2, 1.6)):
        bgl.glLineWidth(width)
        for first in lists:
            bgl.glCallList(first + n)
    bgl.glPopMatrix()
    bgl.glDepthMask(1)


# Labels of the last 3D draw, per region: [(outline, text, color, horizontal)], painted by the 2D pass.
_labels = {}


def _draw_view():
    context = bpy.context
    region = context.region
    wm = context.window_manager
    if not getattr(wm, "scene_layers", False):
        _labels.pop(region.as_pointer(), None)
        if _cache:
            _free()  # turned off: nothing kept on the GPU
        return

    if len(_cache) > _MAX_CACHED:
        _free()  # many objects came and went
    objects = list(_scene_objects(context))
    entries = [_entry(ob) for ob in objects]
    offsets, lo, hi = _layout(context, entries)
    labels = _labels[region.as_pointer()] = []
    horizontal = wm.scene_layers_direction == 'HORIZONTAL'

    states = (bgl.GL_BLEND, bgl.GL_DEPTH_TEST, bgl.GL_LINE_SMOOTH)
    enabled = [bgl.glIsEnabled(state) for state in states]
    for state in states:
        bgl.glEnable(state)
    bgl.glBlendFunc(bgl.GL_SRC_ALPHA, bgl.GL_ONE_MINUS_SRC_ALPHA)
    bgl.glHint(bgl.GL_LINE_SMOOTH_HINT, bgl.GL_NICEST)

    margin = max(hi[0] - lo[0], hi[1] - lo[1], 1.0) * 0.05
    if offsets and not horizontal:
        # Dashed guides from the scene to the top sheet, so the sheets read as one stack.
        top = offsets[-1][1][2]
        step = max(top / 60.0, 0.05)
        guides = []
        for x in (lo[0] - margin, hi[0] + margin):
            for y in (lo[1] - margin, hi[1] + margin):
                z = 0.0
                while z < top:
                    guides += [(x, y, lo[2] + z), (x, y, lo[2] + min(z + step * 0.5, top))]
                    z += step
        bgl.glLineWidth(1.0)
        _lines(guides, (0.8, 0.85, 0.95), 0.25)

    for (key, name, _icon, color), offset in offsets:
        outline = [p + offset for p in _rounded(lo, hi, margin, lo[2])]
        sheet_lo, sheet_hi = [lo[i] + offset[i] for i in range(3)], [hi[i] + offset[i] for i in range(3)]
        _sheet(outline, sheet_lo, sheet_hi, margin, color)
        items = _items(key, objects, entries)
        _shapes(items, offset)
        labels.append((outline, "%s  %d" % (iface_(name), len(items)), color, horizontal))

    bgl.glLineWidth(1.0)
    for state, was in zip(states, enabled):
        if not was:
            bgl.glDisable(state)


def _pill(x, y, width, height, color, alpha):
    radius = height * 0.5
    bgl.glColor4f(color[0], color[1], color[2], alpha)
    bgl.glBegin(bgl.GL_POLYGON)
    for cx, start in ((x + width - radius, -0.5), (x + radius, 0.5)):
        for i in range(13):
            angle = math.pi * (start + i / 12.0)
            bgl.glVertex2f(cx + math.cos(angle) * radius, y + radius + math.sin(angle) * radius)
    bgl.glEnd()


def _draw_labels():
    context = bpy.context
    labels = _labels.get(context.region.as_pointer())
    if not labels or not getattr(context.window_manager, "scene_layers", False):
        return
    from bpy_extras.view3d_utils import location_3d_to_region_2d
    scale = context.user_preferences.system.pixel_size
    blf.size(0, int(12 * scale), 72)
    height = 22 * scale
    bgl.glEnable(bgl.GL_BLEND)
    for outline, text, color, horizontal in labels:
        points = [location_3d_to_region_2d(context.region, context.region_data, p) for p in outline]
        points = [p for p in points if p]
        if not points:
            continue
        width = blf.dimensions(0, text)[0] + 30 * scale
        # Beside the stack on the left; under each sheet when they stand side by side.
        anchor = min(points, key=lambda p: p.y if horizontal else p.x)
        x = anchor.x - (width * 0.5 if horizontal else width + 8 * scale)
        y = anchor.y - (height + 6 * scale if horizontal else height * 0.5)
        _pill(x - 1, y - 1, width + 2, height + 2, color, 0.7)
        _pill(x, y, width, height, (0.07, 0.08, 0.11), 0.92)
        _pill(x + 9 * scale, y + height * 0.5 - 4 * scale, 8 * scale, 8 * scale, color, 1.0)
        bgl.glColor4f(0.93, 0.95, 0.98, 1.0)
        blf.position(0, x + 22 * scale, y + 7 * scale, 0)
        blf.draw(0, text)
    bgl.glDisable(bgl.GL_BLEND)
    bgl.glColor4f(0.0, 0.0, 0.0, 1.0)


def _redraw(self, context):
    for window in context.window_manager.windows:
        for area in window.screen.areas:
            if area.type == 'VIEW_3D':
                area.tag_redraw()


class VIEW3D_OT_scene_layers_isolate(Operator):
    """Show only this sheet (click again to show them all)"""
    bl_idname = "view3d.scene_layers_isolate"
    bl_label = "Isolate Sheet"
    bl_options = {'INTERNAL'}

    sheet = bpy.props.StringProperty()

    def execute(self, context):
        wm = context.window_manager
        keys = [s[0] for s in SHEETS]
        only = [key == self.sheet for key in keys]
        wm.scene_layers_sheets = [True] * len(keys) if list(wm.scene_layers_sheets) == only else only
        return {'FINISHED'}


class VIEW3D_PT_scene_layers(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Scene Layers"
    bl_ui_units_x = 11

    def draw(self, context):
        layout = self.layout
        wm = context.window_manager
        layout.prop(wm, "scene_layers", text="Exploded Scene")

        col = layout.column()
        col.active = wm.scene_layers
        col.row().prop(wm, "scene_layers_direction", expand=True)
        col.prop(wm, "scene_layers_gap")
        col.prop(wm, "scene_layers_selected")

        box = col.box().column(align=True)
        for n, (key, name, icon, _color) in enumerate(SHEETS):
            row = box.row(align=True)
            shown = wm.scene_layers_sheets[n]
            row.prop(wm, "scene_layers_sheets", index=n, text=name, icon=icon, toggle=True)
            row.operator("view3d.scene_layers_isolate", text="",
                         icon='RESTRICT_VIEW_OFF' if shown else 'RESTRICT_VIEW_ON').sheet = key


classes = (VIEW3D_OT_scene_layers_isolate, VIEW3D_PT_scene_layers)


@persistent
def _track_meshes(_scene):
    if bpy.data.meshes.is_updated:
        for mesh in bpy.data.meshes:
            if mesh.is_updated or mesh.is_updated_data:
                _mesh_edits[mesh.as_pointer()] = _mesh_edits.get(mesh.as_pointer(), 0) + 1


@persistent
def _forget(_dummy):
    _free()  # another file: the pointers mean other objects
    _mesh_edits.clear()


def register():
    bpy.app.handlers.scene_update_post.append(_track_meshes)
    bpy.app.handlers.load_post.append(_forget)
    for cls in classes:
        bpy.utils.register_class(cls)
    wm = bpy.types.WindowManager
    wm.scene_layers = bpy.props.BoolProperty(
        name="Exploded Scene",
        description="Draw collision, occluders, probes, LOD and lamps on separate sheets, without moving objects",
        update=_redraw)
    wm.scene_layers_direction = bpy.props.EnumProperty(
        name="Separation",
        items=(('VERTICAL', "Vertical", "Sheets above the scene"),
               ('HORIZONTAL', "Horizontal", "Sheets beside the scene, along X")),
        default='VERTICAL', update=_redraw)
    wm.scene_layers_gap = bpy.props.FloatProperty(
        name="Distance", description="Distance between the sheets", default=1.5, min=0.1, max=5.0, update=_redraw)
    wm.scene_layers_selected = bpy.props.BoolProperty(
        name="Only Selected", description="Draw only the selected objects on the sheets", update=_redraw)
    wm.scene_layers_sheets = bpy.props.BoolVectorProperty(
        name="Sheets", size=len(SHEETS), default=(True,) * len(SHEETS), update=_redraw)
    space = bpy.types.SpaceView3D
    _handles.append(space.draw_handler_add(_draw_view, (), "WINDOW", "POST_VIEW"))
    _handles.append(space.draw_handler_add(_draw_labels, (), "WINDOW", "POST_PIXEL"))


def unregister():
    space = bpy.types.SpaceView3D
    while _handles:
        space.draw_handler_remove(_handles.pop(), "WINDOW")
    _labels.clear()
    _forget(None)
    bpy.app.handlers.scene_update_post.remove(_track_meshes)
    bpy.app.handlers.load_post.remove(_forget)
    wm = bpy.types.WindowManager
    del wm.scene_layers_sheets, wm.scene_layers_selected, wm.scene_layers_gap
    del wm.scene_layers_direction, wm.scene_layers
    for cls in reversed(classes):
        bpy.utils.unregister_class(cls)
