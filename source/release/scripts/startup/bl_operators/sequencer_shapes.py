# ##### BEGIN GPL LICENSE BLOCK #####
#
#  This program is free software; you can redistribute it and/or
#  modify it under the terms of the GNU General Public License
#  as published by the Free Software Foundation; either version 2
#  of the License, or (at your option) any later version.
#
# ##### END GPL LICENSE BLOCK #####

# <pep8 compliant>

"""Biblioteca do Sequencer: formas, setas, marcacoes, quadros, fundos e aberturas desenhados aqui.

Cada item vira um PNG do tamanho do video (transparente em volta) em //age_biblioteca/, e entra na
timeline como uma imagem comum: mover, escalar, animar e transicoes funcionam como nas outras.
"""
import math
import os

try:
    import numpy as np
except ImportError:
    np = None  # only this library needs it; the panel says so

import bpy
import bpy.utils.previews
from bpy.app.translations import pgettext_iface as iface_
from bpy.props import EnumProperty, FloatVectorProperty, StringProperty
from bpy.types import Operator, Panel

from bl_operators import sequencer_fade as fades
from bl_operators import sequencer_float as floating
from bl_ui import video_icons as vicons
from bl_ui.video_box import boxed

FOLDER = "age_biblioteca"
SECONDS = 3.0

WHITE = (1.0, 1.0, 1.0)
RED = (0.92, 0.22, 0.22)
YELLOW = (1.0, 0.83, 0.2)
GREEN = (0.25, 0.8, 0.4)
BLUE = (0.25, 0.6, 1.0)


# -- distancias com sinal (negativo dentro); x, y centrados, unidade = altura do video --------------

def _circle(x, y, r):
    return np.hypot(x, y) - r


def _box(x, y, w, h, r=0.0):
    dx, dy = np.abs(x) - (w - r), np.abs(y) - (h - r)
    return np.hypot(np.maximum(dx, 0), np.maximum(dy, 0)) + np.minimum(np.maximum(dx, dy), 0) - r


def _segment(x, y, x1, y1, x2, y2, width):
    dx, dy = x2 - x1, y2 - y1
    t = np.clip(((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy), 0.0, 1.0)
    return np.hypot(x - x1 - t * dx, y - y1 - t * dy) - width / 2.0


def _polygon(x, y, points):
    distance = np.full(x.shape, np.inf)
    inside = np.zeros(x.shape, dtype=bool)
    previous = points[-1]
    for point in points:
        (x1, y1), (x2, y2) = previous, point
        distance = np.minimum(distance, _segment(x, y, x1, y1, x2, y2, 0.0))
        if y1 != y2:
            inside ^= ((y1 > y) != (y2 > y)) & (x < x1 + (y - y1) / (y2 - y1) * (x2 - x1))
        previous = point
    return np.where(inside, -distance, distance)


def _union(*distances):
    out = distances[0]
    for other in distances[1:]:
        out = np.minimum(out, other)
    return out


def _star(x, y):
    angles = np.pi / 2 + np.arange(10) * np.pi / 5
    return _polygon(x, y, [(np.cos(a) * r, np.sin(a) * r) for a, r in zip(angles, [0.3, 0.125] * 5)])


def _heart(x, y):
    return _union(_circle(x + 0.11, y - 0.07, 0.135), _circle(x - 0.11, y - 0.07, 0.135),
                  _polygon(x, y, [(-0.233, 0.02), (0.0, 0.07), (0.233, 0.02), (0.0, -0.24)]))


def _arrow(angle):
    def distance(x, y):
        c, s = np.cos(angle), np.sin(angle)
        u, v = x * c + y * s, y * c - x * s
        return _polygon(u, v, [(-0.3, 0.055), (0.05, 0.055), (0.05, 0.15), (0.32, 0.0), (0.05, -0.15),
                               (0.05, -0.055), (-0.3, -0.055)])
    return distance


def _ellipse(x, y):
    r = np.hypot(x / 0.45, y / 0.22)
    gradient = np.hypot(x / 0.45 ** 2, y / 0.22 ** 2) / np.maximum(r, 1e-6)
    return np.abs((r - 1.0) / np.maximum(gradient, 1e-6)) - 0.012


def _bubble(x, y):
    return _union(_box(x, y - 0.05, 0.42, 0.2, 0.08), _polygon(x, y, [(-0.22, -0.13), (-0.08, -0.13), (-0.27, -0.3)]))


def _shape(distance, color, alpha=1.0):
    def paint(x, y, pixel, tint):
        coverage = np.clip(0.5 - distance(x, y) / pixel, 0.0, 1.0) * alpha
        out = np.empty(x.shape + (4,), dtype=np.float32)
        out[..., :3] = tint if tint else color
        out[..., 3] = coverage
        return out
    return paint


def _frame(x, y, margin, width, radius=0.0):
    aspect = x.max()  # meia largura do video
    return np.abs(_box(x, y, aspect - margin, 0.5 - margin, radius)) - width / 2.0


def _corners(x, y):
    aspect = x.max()
    ax, ay = np.abs(x), np.abs(y)
    right, top = aspect - 0.06, 0.44
    return _union(_segment(ax, ay, right - 0.14, top, right, top, 0.016),
                  _segment(ax, ay, right, top - 0.14, right, top, 0.016))


def _cinema(x, y):
    return 0.385 - np.abs(y)


def _gradient(bottom, top):
    def paint(x, y, pixel, tint):
        t = np.clip(y + 0.5, 0.0, 1.0)[..., None]
        low, high = np.array(bottom, np.float32), np.array(top, np.float32)
        if tint:
            low, high = np.array(tint, np.float32) * 0.15, np.array(tint, np.float32)
        out = np.ones(x.shape + (4,), dtype=np.float32)
        out[..., :3] = low + (high - low) * t
        return out
    return paint


def _vignette(x, y, pixel, tint):
    r = np.clip(np.hypot(x / x.max(), y / 0.5) - 0.45, 0.0, 1.0)
    out = np.zeros(x.shape + (4,), dtype=np.float32)
    out[..., :3] = tint if tint else (0.0, 0.0, 0.0)
    out[..., 3] = np.clip(r * 1.25, 0.0, 0.95)
    return out


def _dots(x, y, pixel, tint):
    out = _gradient((0.07, 0.08, 0.12), (0.12, 0.13, 0.2))(x, y, pixel, None)
    step = 0.08
    d = np.hypot(np.mod(x, step) - step / 2, np.mod(y, step) - step / 2) - 0.008
    coverage = np.clip(0.5 - d / pixel, 0.0, 1.0)[..., None]
    out[..., :3] += (np.array(tint if tint else (0.3, 0.35, 0.5), np.float32) - out[..., :3]) * coverage
    return out


CATEGORIES = (('SHAPES', "Shapes"), ('ARROWS', "Arrows"), ('MARKS', "Marks"), ('FRAMES', "Frames"),
              ('BACKGROUNDS', "Backgrounds"), ('TITLES', "Openings"))

# chave, categoria, nome, desenho
ITEMS = (
    ('CIRCLE', 'SHAPES', "Circle", _shape(lambda x, y: _circle(x, y, 0.25), WHITE)),
    ('RING', 'SHAPES', "Ring", _shape(lambda x, y: np.abs(_circle(x, y, 0.25)) - 0.018, WHITE)),
    ('SQUARE', 'SHAPES', "Square", _shape(lambda x, y: _box(x, y, 0.23, 0.23), WHITE)),
    ('ROUNDED', 'SHAPES', "Rounded Box", _shape(lambda x, y: _box(x, y, 0.45, 0.2, 0.07), WHITE)),
    ('BAR', 'SHAPES', "Caption Bar", _shape(lambda x, y: _box(x, y + 0.34, 0.75, 0.085, 0.03), (0.0, 0.0, 0.0), 0.65)),
    ('TRIANGLE', 'SHAPES', "Triangle", _shape(lambda x, y: _polygon(x, y, [(-0.27, -0.2), (0.27, -0.2), (0.0, 0.27)]),
                                              WHITE)),
    ('STAR', 'SHAPES', "Star", _shape(_star, YELLOW)),
    ('HEART', 'SHAPES', "Heart", _shape(_heart, RED)),
    ('ARROW_RIGHT', 'ARROWS', "Arrow Right", _shape(_arrow(0.0), RED)),
    ('ARROW_LEFT', 'ARROWS', "Arrow Left", _shape(_arrow(math.pi), RED)),
    ('ARROW_UP', 'ARROWS', "Arrow Up", _shape(_arrow(math.pi / 2), RED)),
    ('ARROW_DOWN', 'ARROWS', "Arrow Down", _shape(_arrow(-math.pi / 2), RED)),
    ('ARROW_DIAGONAL', 'ARROWS', "Diagonal Arrow", _shape(_arrow(-math.pi / 4), RED)),
    ('CHECK', 'MARKS', "Check", _shape(lambda x, y: _union(_segment(x, y, -0.2, 0.0, -0.06, -0.15, 0.07),
                                                           _segment(x, y, -0.06, -0.15, 0.22, 0.16, 0.07)), GREEN)),
    ('CROSSMARK', 'MARKS', "Cross", _shape(lambda x, y: _union(_segment(x, y, -0.18, -0.18, 0.18, 0.18, 0.07),
                                                               _segment(x, y, -0.18, 0.18, 0.18, -0.18, 0.07)), RED)),
    ('HIGHLIGHT', 'MARKS', "Circle Highlight", _shape(_ellipse, YELLOW)),
    ('UNDERLINE', 'MARKS', "Underline", _shape(lambda x, y: _segment(x, y, -0.45, -0.18, 0.45, -0.15, 0.025), YELLOW)),
    ('MARKER', 'MARKS', "Text Marker", _shape(lambda x, y: _box(x, y, 0.5, 0.06, 0.01), YELLOW, 0.45)),
    ('BUBBLE', 'MARKS', "Speech Bubble", _shape(_bubble, WHITE, 0.95)),
    ('BORDER', 'FRAMES', "Thin Border", _shape(lambda x, y: _frame(x, y, 0.05, 0.008), WHITE)),
    ('BORDER_THICK', 'FRAMES', "Thick Border", _shape(lambda x, y: _frame(x, y, 0.025, 0.05), WHITE)),
    ('BORDER_ROUND', 'FRAMES', "Rounded Border", _shape(lambda x, y: _frame(x, y, 0.05, 0.02, 0.09), WHITE)),
    ('CORNERS', 'FRAMES', "Corners", _shape(_corners, WHITE)),
    ('CINEMA', 'FRAMES', "Cinema Bars", _shape(_cinema, (0.0, 0.0, 0.0))),
    ('VIGNETTE', 'FRAMES', "Vignette", _vignette),
    ('BG_BLACK', 'BACKGROUNDS', "Dark", _gradient((0.02, 0.02, 0.03), (0.08, 0.08, 0.1))),
    ('BG_NIGHT', 'BACKGROUNDS', "Night", _gradient((0.02, 0.03, 0.09), (0.11, 0.22, 0.45))),
    ('BG_SUNSET', 'BACKGROUNDS', "Sunset", _gradient((0.96, 0.55, 0.2), (0.32, 0.1, 0.4))),
    ('BG_OCEAN', 'BACKGROUNDS', "Ocean", _gradient((0.01, 0.12, 0.2), (0.1, 0.62, 0.68))),
    ('BG_FOREST', 'BACKGROUNDS', "Forest", _gradient((0.02, 0.08, 0.05), (0.18, 0.45, 0.25))),
    ('BG_PAPER', 'BACKGROUNDS', "Paper", _gradient((0.86, 0.82, 0.73), (0.96, 0.93, 0.86))),
    ('BG_DOTS', 'BACKGROUNDS', "Dots", _dots),
)

# aberturas e encerramentos: fundo da biblioteca e textos (estilo, texto)
TITLES = (
    ('OPEN_NIGHT', "Opening", 'BG_NIGHT', (('TITLE', "Video title"), ('SUBTITLE', "Subtitle"))),
    ('OPEN_SUNSET', "Warm Opening", 'BG_SUNSET', (('HEADLINE', "Video title"), ('SUBTITLE', "Subtitle"))),
    ('END_THANKS', "Ending", 'BG_BLACK', (('TITLE', "Thanks for watching"), ('SUBTITLE', "See you soon"))),
)


def pixels(key, width, height, tint=None):
    """RGBA (linhas de baixo para cima) do item."""
    paint = next(item[3] for item in ITEMS if item[0] == key)
    x, y = np.meshgrid((np.arange(width, dtype=np.float32) + 0.5 - width / 2.0) / height,
                       (np.arange(height, dtype=np.float32) + 0.5) / height - 0.5)
    return paint(x, y, 1.0 / height, tint).astype(np.float32)


def image_file(scene, key, tint=None):
    """Caminho do PNG do item no tamanho do video; cria se faltar."""
    render = scene.render
    width, height = render.resolution_x, render.resolution_y
    suffix = "" if tint is None else "_%02x%02x%02x" % tuple(int(round(c * 255)) for c in tint)
    folder = bpy.path.abspath("//" + FOLDER)
    path = os.path.join(folder, "%s%s_%dx%d.png" % (key.lower(), suffix, width, height))
    if not os.path.isfile(path):
        os.makedirs(folder, exist_ok=True)
        image = bpy.data.images.new(FOLDER, width, height, alpha=True)
        try:
            image.pixels = pixels(key, width, height, tint).ravel().tolist()
            image.filepath_raw = path
            image.file_format = 'PNG'
            image.save()
        finally:
            bpy.data.images.remove(image)
    return path


def _overlapping(scene, start, end):
    return [s for s in fades.current_strips(scene) if s.frame_final_start < end and start < s.frame_final_end]


def _free(used, channels):
    return next((c for c in channels if c not in used), None)


def _add_image(scene, key, label, tint, start, end, channel):
    path = bpy.path.relpath(image_file(scene, key, tint))
    seq = scene.sequence_editor.sequences.new_image(label, path, channel, start)
    seq.frame_final_end = end
    seq.blend_type = 'ALPHA_OVER'
    return seq


def add(scene, key, tint=None):
    """Poe o item no cursor. Formas entram por cima de tudo; fundos, no canal livre mais baixo."""
    ed = scene.sequence_editor_create()
    if ed.meta_stack:
        raise ValueError(iface_("Leave the meta strip first"))
    if not bpy.data.filepath:
        raise ValueError(iface_("Save the project first: the pictures are stored next to it"))
    fps = scene.render.fps / scene.render.fps_base
    start = scene.frame_current
    end = start + max(2, int(round(SECONDS * fps)))
    used = {s.channel for s in _overlapping(scene, start, end)}
    title = next((item for item in TITLES if item[0] == key), None)
    if title is None:
        _key, category, label, _paint = next(item for item in ITEMS if item[0] == key)
        if category == 'BACKGROUNDS':
            channel = _free(used, range(1, 33))
        else:
            channel = _free(used, range(max(used or {0}) + 1, 33))
        if channel is None:
            raise ValueError(iface_("No free channel"))
        return [_add_image(scene, key, iface_(label), tint, start, end, channel)]

    _key, label, background, texts = title
    base = max(used or {0}) + 1
    if base + len(texts) > 32:
        raise ValueError(iface_("No free channel"))
    made = [_add_image(scene, background, iface_(label), None, start, end, base)]
    for index, (style, text) in enumerate(texts):
        seq = ed.sequences.new_effect(iface_(text), 'TEXT', base + 1 + index, start, frame_end=end)
        seq.text = iface_(text)
        floating.apply_style(scene, seq, next(v for k, _l, v in floating.TEXT_STYLES if k == style))
        if index:  # a segunda linha fica logo abaixo do titulo
            seq.location = (0.5, 0.34)
        seq.blend_type = 'ALPHA_OVER'
        made.append(seq)
    ramp = int(round(fps / 2))
    for seq in made:
        fades.fade_write(scene, seq, ramp, ramp, fades.fade_read(scene, seq)[2])
    return made


# -- painel ----------------------------------------------------------------------------------------

_previews = None
_items = {}  # o Blender nao guarda as strings de um enum dinamico


def _thumbnail(key):
    global _previews
    if _previews is None:
        _previews = bpy.utils.previews.new()
    if key not in _previews:
        title = next((item for item in TITLES if item[0] == key), None)
        width, height = 128, 72
        data = pixels(title[2] if title else key, width, height)
        if title:  # duas barras no lugar dos textos
            data[38:47, 24:104] = 1.0
            data[25:30, 40:88] = 1.0
        else:  # fundo escuro, para as formas claras e escuras aparecerem
            alpha = data[..., 3:]
            data[..., :3] = data[..., :3] * alpha + np.array((0.22, 0.23, 0.27), np.float32) * (1.0 - alpha)
            data[..., 3] = 1.0
        preview = _previews.new(key)
        for kind in ("icon", "image"):
            setattr(preview, kind + "_size", (width, height))
            setattr(preview, kind + "_pixels_float", data.ravel().tolist())
    return _previews[key].icon_id


def _found(wm):
    """(chave, nome) da categoria escolhida; com busca, de todas."""
    everything = [(key, category, label) for key, category, label, _paint in ITEMS]
    everything += [(key, 'TITLES', label) for key, label, _background, _texts in TITLES]
    search = wm.ae_shape_search.strip().lower()
    if search:
        return [(key, label) for key, _c, label in everything
                if search in label.lower() or search in iface_(label).lower()]
    return [(key, label) for key, category, label in everything if category == wm.ae_shape_category]


def _enum_items(_self, context):
    found = _found(context.window_manager)
    signature = tuple((key, iface_(label)) for key, label in found)
    if signature not in _items:
        _items[signature] = [(key, label, "", _thumbnail(key), index) for index, (key, label) in enumerate(signature)]
    return _items[signature]


class SequencerShapeAdd(Operator):
    """Add this item of the library at the playhead"""

    bl_idname = "sequencer.shape_add"
    bl_label = "Add from Library"
    bl_options = {'REGISTER', 'UNDO'}

    item: StringProperty(options={'SKIP_SAVE', 'HIDDEN'})
    use_color: bpy.props.BoolProperty(name="Own Color", options={'SKIP_SAVE'})
    color: FloatVectorProperty(name="Color", subtype='COLOR_GAMMA', size=3, min=0.0, max=1.0, default=WHITE)

    def execute(self, context):
        if np is None:
            self.report({'ERROR'}, iface_("The library needs numpy, which is not installed"))
            return {'CANCELLED'}
        scene = context.scene
        try:
            made = add(scene, self.item, tuple(self.color) if self.use_color else None)
        except (ValueError, RuntimeError, OSError, StopIteration) as ex:
            self.report({'ERROR'}, str(ex) or iface_("Unknown item"))
            return {'CANCELLED'}
        ed = scene.sequence_editor
        for seq in ed.sequences_all:
            seq.select = seq in made
        ed.active_strip = made[-1] if len(made) > 1 else made[0]
        return {'FINISHED'}


class PROPERTIES_PT_video_lib_shapes(Panel):
    bl_label = "Library"
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "video"

    @classmethod
    def poll(cls, context):
        return context.window_manager.ae_video_section == 'MEDIA'

    @boxed
    def draw(self, context):
        layout = self.layout
        if np is None:
            layout.label(text="The library needs numpy, which is not installed", icon='ERROR')
            return
        wm = context.window_manager
        layout.prop(wm, "ae_shape_search", text="", icon='VIEWZOOM')
        if not wm.ae_shape_search:
            layout.prop(wm, "ae_shape_category", text="")
        found = _found(wm)
        if not found:
            layout.label(text="Nothing found", icon='INFO')
            return
        layout.template_icon_view(wm, "ae_shape_selected", show_labels=True, scale=6.0, image_aspect=0.5625)
        selected = wm.ae_shape_selected
        if not selected:
            return
        title = any(item[0] == selected for item in TITLES)
        if not title:
            column = layout.column(align=True)
            column.prop(wm, "ae_shape_own_color")
            sub = column.row()
            sub.active = wm.ae_shape_own_color
            sub.prop(wm, "ae_shape_color", text="")
        op = layout.operator("sequencer.shape_add", text="Add to Timeline", icon='ZOOMIN')
        op.item = selected
        if not title and wm.ae_shape_own_color:
            op.use_color = True
            op.color = wm.ae_shape_color


def register_extra():
    wm = bpy.types.WindowManager
    wm.ae_shape_search = StringProperty(name="Search", options={'TEXTEDIT_UPDATE'})
    wm.ae_shape_category = EnumProperty(name="Category", items=[(key, label, "") for key, label in CATEGORIES])
    wm.ae_shape_selected = EnumProperty(name="Item", items=_enum_items)
    wm.ae_shape_own_color = bpy.props.BoolProperty(name="Own Color")
    wm.ae_shape_color = FloatVectorProperty(name="Color", subtype='COLOR_GAMMA', size=3, min=0.0, max=1.0,
                                            default=WHITE)


def unregister_extra():
    global _previews
    for name in ("search", "category", "selected", "own_color", "color"):
        delattr(bpy.types.WindowManager, "ae_shape_" + name)
    if _previews is not None:
        bpy.utils.previews.remove(_previews)
        _previews = None
    _items.clear()


classes = (
    SequencerShapeAdd,
    PROPERTIES_PT_video_lib_shapes,
)
