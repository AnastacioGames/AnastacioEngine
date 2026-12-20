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
"""Animacoes de entrada e saida das strips do Sequencer.

A receita fica na strip (INFO). Movimento: um efeito Transform por cima da strip (ou do zoom), com a
entrada muda. Maquina de escrever: textos curtos em sequencia, num canal acima. Tudo o que e criado
aqui guarda o numero da receita (AUX) e pode ser tirado (detach) e refeito (attach) a partir dela.
"""
import random

import blf
import bpy
from bpy.app.handlers import persistent
from bpy.app.translations import pgettext_iface as iface_
from bpy.props import EnumProperty, IntProperty, StringProperty
from bpy.types import Operator

from bl_operators import sequencer_effects as effects
from bl_operators import sequencer_fade as fades

INFO, AUX = "age_anim", "age_anim_aux"
PREFIX = "AGE anim "
KINDS = {'TEXT', 'IMAGE', 'MOVIE', 'COLOR'}
SIDES = ('in', 'out')
TYPES = (
    ('NONE', "None", "No animation", 0),
    ('FADE', "Fade", "Appear or vanish gradually", 1),
    ('APPEAR', "Rise", "Fade while moving up a little", 2),
    ('SLIDE', "Slide", "Move in from one side", 3),
    ('SLIDE_BOUNCE', "Slide with Bounce", "Move in and bounce at the end", 4),
    ('SCALE', "Scale", "Grow from a point", 5),
    ('SCALE_BOUNCE', "Scale with Bounce", "Grow and bounce at the end", 6),
    ('EXPAND', "Expand", "Open sideways", 7),
    ('TYPE', "Typewriter", "Text only: one letter after another", 8),
)
DIRECTIONS = (
    ('LEFT', "Left", "", 0),
    ('RIGHT', "Right", "", 1),
    ('UP', "Top", "", 2),
    ('DOWN', "Bottom", "", 3),
)
_OFFSETS = {'LEFT': (-100.0, 0.0), 'RIGHT': (100.0, 0.0), 'UP': (0.0, 100.0), 'DOWN': (0.0, -100.0)}
_FADES = {'FADE', 'APPEAR'}
_DEFAULT = {"in": 'NONE', "out": 'NONE', "in_frames": 15, "out_frames": 15, "in_dir": 0, "out_dir": 0}

# chamados antes de tirar o efeito de uma strip (as transicoes usam o efeito como entrada)
BEFORE_DETACH = []
# motivo da ultima recusa feita por um botao, para o painel mostrar: (strip, texto)
message = ("", "")


def _key(table, number):
    return next(item[0] for item in table if item[3] == number)


def _number(table, key):
    return next(item[3] for item in table if item[0] == key)


def helpers(scene, number):
    return [s for s in fades.current_strips(scene) if s.get(AUX) == number]


def base_of(scene, seq):
    """A strip do usuario por tras de um efeito ou texto auxiliar."""
    if seq is None:
        return None
    number = seq.get(AUX)
    if number is not None:
        for other in fades.current_strips(scene):
            info = other.get(INFO)
            if info is not None and info["id"] == number:
                return other
    while seq.type == 'TRANSFORM' and (seq.name.startswith(effects.ZOOM_PREFIX) or seq.name.startswith(PREFIX)):
        seq = seq.input_1
    return seq


def layer_of(scene, seq):
    """O efeito de movimento da strip, ou None."""
    info = seq.get(INFO)
    if info is None:
        return None
    return next((s for s in helpers(scene, info["id"]) if s.type == 'TRANSFORM'), None)


def has_side(seq, side):
    info = seq.get(INFO)
    return info is not None and info[side] != 'NONE'


def TYPING(seq):
    info = seq.get(INFO)
    return info is not None and _typing(info)


def _typing(info):
    return 'TYPE' in (info["in"], info["out"])


def _moves(info):
    return any(info[side] not in {'NONE', 'FADE'} for side in SIDES)


def _free_channel(scene, above, start, end):
    strips = fades.current_strips(scene)
    channel = next((c for c in range(above + 1, 33)
                    if not any(s.channel == c and s.frame_final_start < end and start < s.frame_final_end
                               for s in strips)), None)
    if channel is None:
        raise ValueError(iface_("No free channel above the strip"))
    return channel


def _signature(scene, seq):
    """Tudo o que, mudando, obriga a refazer a animacao."""
    info = seq.get(INFO)
    parts = [seq.frame_final_start, seq.frame_final_end, effects.zoom_of(scene, seq) is not None]
    parts += [info[key] for key in sorted(_DEFAULT)]
    parts.append(_anchor(scene, seq) if _moves(info) else None)
    if _typing(info):
        parts += [seq.text, seq.font_size, tuple(seq.location), tuple(seq.color), seq.use_shadow,
                  tuple(seq.shadow_color), seq.align_x, seq.align_y, seq.font.filepath if seq.font else "",
                  seq.blend_type, scene.render.resolution_x]
    return repr(parts)


# -- movimento -----------------------------------------------------------------------------------

def _path(kind, direction):
    """Entrada, de 0 a 1: (posicao no tempo, escala x, escala y, deslocamento x, y)."""
    dx, dy = _OFFSETS[direction]
    if kind == 'APPEAR':
        return ((0, 1, 1, 0, -10), (1, 1, 1, 0, 0))
    if kind == 'SLIDE':
        return ((0, 1, 1, dx, dy), (1, 1, 1, 0, 0))
    if kind == 'SLIDE_BOUNCE':
        return ((0, 1, 1, dx, dy), (0.6, 1, 1, -0.08 * dx, -0.08 * dy), (0.8, 1, 1, 0.03 * dx, 0.03 * dy),
                (1, 1, 1, 0, 0))
    if kind == 'SCALE':
        return ((0, 0, 0, 0, 0), (1, 1, 1, 0, 0))
    if kind == 'SCALE_BOUNCE':
        return ((0, 0, 0, 0, 0), (0.6, 1.15, 1.15, 0, 0), (0.8, 0.95, 0.95, 0, 0), (1, 1, 1, 0, 0))
    if kind == 'EXPAND':
        return ((0, 0, 1, 0, 0), (1, 1, 1, 0, 0))
    return ()


def _anchor(scene, seq):
    """O ponto que fica parado quando a escala muda, em fracao do quadro."""
    if seq.type == 'TEXT':
        return tuple(seq.location)
    zoom = effects.zoom_of(scene, seq)
    if zoom is None:
        return 0.5, 0.5
    return 0.5 + zoom.translate_start_x / 100.0, 0.5 + zoom.translate_start_y / 100.0


def _animate_layer(scene, seq, layer, info):
    start, end = seq.frame_final_start, seq.frame_final_end - 1
    both = all(info[side] not in {'NONE', 'FADE'} for side in SIDES)
    room = max(1, (end - start) // 2 if both else end - start)
    ax, ay = _anchor(scene, seq)
    keys = {}  # quadro -> (valores, suavizacao do trecho que comeca nele)
    for side in SIDES:
        path = _path(info[side], _key(DIRECTIONS, info[side + "_dir"]))
        frames = min(info[side + "_frames"], room)
        bounce = len(path) > 2
        for u, sx, sy, dx, dy in path:
            frame = start + u * frames if side == 'in' else end - u * frames
            easing = 'EASE_IN_OUT' if bounce else ('EASE_OUT' if side == 'in' else 'EASE_IN')
            # o ultimo ponto da entrada abre o trecho parado; a escala fica presa no ponto da strip
            keys[round(frame)] = ((sx, sy, dx + (ax - 0.5) * (1 - sx) * 100.0,
                                   dy + (ay - 0.5) * (1 - sy) * 100.0), easing)
    props = ("scale_start_x", "scale_start_y", "translate_start_x", "translate_start_y")
    for frame, (values, _easing) in sorted(keys.items()):
        for prop, value in zip(props, values):
            setattr(layer, prop, value)
            layer.keyframe_insert(prop, frame=frame)
    for prop in props:
        curve = scene.animation_data.action.fcurves.find(layer.path_from_id(prop))
        for point in curve.keyframe_points:
            point.interpolation = 'SINE'
            point.easing = keys[round(point.co[0])][1]
        curve.update()
        setattr(layer, prop, curve.evaluate(scene.frame_current))


def _attach_motion(scene, seq, info):
    fade = fades.fade_read(scene, seq)
    if fade is None:
        raise ValueError(iface_("This strip already has its own animation"))
    info["fade"] = [fade[0], fade[1]]
    if _moves(info):
        start, end = seq.frame_final_start, seq.frame_final_end
        base = effects.zoom_of(scene, seq) or seq
        channel = _free_channel(scene, base.channel, start, end)
        if fade[0] or fade[1]:
            fades.fade_write(scene, seq, 0, 0, fade[2])
        ed = scene.sequence_editor
        layer = ed.sequences.new_effect("%s%d" % (PREFIX, info["id"]), 'TRANSFORM', channel, start,
                                        frame_end=end, seq1=base)
        layer[AUX] = info["id"]
        if seq.type == 'TEXT':
            layer["age_anim_text"] = 1
        layer.blend_type = 'ALPHA_OVER'
        layer.blend_alpha = fade[2]
        layer.use_uniform_scale = False
        base.mute = True
        _animate_layer(scene, seq, layer, info)
        effects.texts_on_top(scene, layer)
    room = seq.frame_final_duration - 1
    fade_in = min(info["in_frames"], room) if info["in"] in _FADES else fade[0]
    fade_out = min(info["out_frames"], room) if info["out"] in _FADES else fade[1]
    fades.fade_write(scene, seq, fade_in, fade_out, fade[2])


# -- maquina de escrever -------------------------------------------------------------------------

def _text_width(seq, text):
    """Largura do texto em pixels, no tamanho do projeto."""
    if seq.font is None:
        return len(text) * 0.602 * seq.font_size  # a fonte padrao e monoespacada
    font = blf.load(bpy.path.abspath(seq.font.filepath))
    blf.size(font, seq.font_size, 72)
    return blf.dimensions(font, text)[0]


def _steps(text, frames):
    """[(duracao, quantas letras)] para escrever o texto em `frames` quadros."""
    count = len(text)
    steps = min(count, max(1, frames))
    edges = [round(frames * i / steps) for i in range(steps + 1)]
    return [(edges[i + 1] - edges[i], round(count * i / steps)) for i in range(steps) if edges[i + 1] > edges[i]]


def _attach_typing(scene, seq, info):
    text = seq.text
    width = scene.render.resolution_x
    full = _text_width(seq, text)
    if not text:
        raise ValueError(iface_("The text is empty"))
    if seq.wrap_width and full > seq.wrap_width * width:
        raise ValueError(iface_("Typewriter works only with a single line of text"))
    start, end = seq.frame_final_start, seq.frame_final_end
    both = info["in"] == info["out"] == 'TYPE'
    room = max(1, (end - start) // 2 if both else end - start - 1)
    # (duracao, texto); trechos sem letra nenhuma ficam vazios na timeline
    parts = []
    if info["in"] == 'TYPE':
        parts += [(length, text[:n]) for length, n in _steps(text, min(info["in_frames"], room))]
    out = []
    if info["out"] == 'TYPE':
        out = [(length, text[:n]) for length, n in _steps(text, min(info["out_frames"], room))][::-1]
    middle = end - start - sum(p[0] for p in parts) - sum(p[0] for p in out)
    if middle > 0:
        parts.append((middle, text))
    parts += out

    channel = _free_channel(scene, seq.channel, start, end)
    left = seq.location[0]
    if seq.align_x == 'CENTER':
        left -= full / 2.0 / width
    elif seq.align_x == 'RIGHT':
        left -= full / width
    frame = start
    ed = scene.sequence_editor
    for length, part in parts:
        if part.strip():
            strip = ed.sequences.new_effect("%s%d" % (PREFIX, info["id"]), 'TEXT', channel, frame,
                                            frame_end=frame + length)
            strip[AUX] = info["id"]
            strip.text = part
            for prop in ("font", "font_size", "color", "shadow_color", "use_shadow", "align_y", "wrap_width",
                         "blend_alpha"):
                setattr(strip, prop, getattr(seq, prop))
            strip.blend_type = seq.blend_type if seq.blend_type != 'REPLACE' else 'ALPHA_OVER'
            strip.align_x = 'LEFT'
            strip.location = (left, seq.location[1])
        frame += length
    seq.mute = True


# -- tirar e refazer -----------------------------------------------------------------------------

def detach(scene, seq):
    """Tira o que foi criado para a animacao; a receita fica na strip."""
    info = seq.get(INFO)
    if info is None or not info.get("built"):
        return
    for hook in BEFORE_DETACH:
        hook(scene, seq)
    made = helpers(scene, info["id"])
    fade = fades.fade_read(scene, seq)
    adt = scene.animation_data
    for strip in made:
        if adt is not None and adt.action is not None:
            prefix = strip.path_from_id() + "."
            for curve in [c for c in adt.action.fcurves if c.data_path.startswith(prefix)]:
                adt.action.fcurves.remove(curve)
        scene.sequence_editor.sequences.remove(strip)
    if not _typing(info):
        zoom = effects.zoom_of(scene, seq)
        base = zoom or seq
        if made:
            base.mute = False
        if fade is not None:
            stored = info.get("fade", (0, 0))
            fades.fade_write(scene, seq, stored[0] if info["in"] in _FADES else fade[0],
                             stored[1] if info["out"] in _FADES else fade[1], fade[2])
    else:
        seq.mute = False
    info["built"] = ""


def attach(scene, seq):
    info = seq[INFO]
    if _typing(info):
        _attach_typing(scene, seq, info)
    else:
        _attach_motion(scene, seq, info)
    info["built"] = _signature(scene, seq)
    info["failed"] = ""


def touch(scene, seq):
    """A strip vai ganhar ou perder o zoom: tira a animacao, que o handler refaz."""
    detach(scene, seq)


def take(scene, seq):
    """Tira a animacao e a receita (para cortar ou aparar). Devolve o que put() recoloca, ou None."""
    info = seq.get(INFO)
    if info is None:
        return None
    detach(scene, seq)
    data = {key: info[key] for key in _DEFAULT}
    del seq[INFO]
    return data


def put(scene, seq, data, keep_in=True, keep_out=True):
    if data is None:
        return
    info = dict(data)
    if not keep_in:
        info["in"] = 'NONE'
    if not keep_out:
        info["out"] = 'NONE'
    if info["in"] == info["out"] == 'NONE':
        return
    info.update(id=random.randint(1, 2 ** 30), built="", failed="")
    seq[INFO] = info
    try:
        attach(scene, seq)
    except (ValueError, RuntimeError) as ex:
        info = seq[INFO]
        info["failed"] = _signature(scene, seq)
        print("Animation:", ex)


def set_animation(scene, seq, side, kind=None, frames=None, direction=None):
    """Muda um lado ('in' ou 'out') da animacao. Levanta ValueError se nao der."""
    if scene.sequence_editor.meta_stack:
        raise ValueError(iface_("Leave the meta strip before animating"))
    seq = base_of(scene, seq)
    if seq is None or seq.type not in KINDS or seq.lock:
        raise ValueError(iface_("Select an unlocked image, movie, text or color strip"))
    old = seq.get(INFO)
    old = None if old is None else {key: old[key] for key in _DEFAULT}
    new = dict(old or _DEFAULT)
    if old is None:  # duracao e direcao escolhidas antes do tipo
        for key in _DEFAULT:
            if "age_anim_" + key in seq.keys():
                new[key] = seq["age_anim_" + key]
    if kind is not None:
        new[side] = kind
    if frames is not None:
        new[side + "_frames"] = max(2, frames)
    if direction is not None:
        new[side + "_dir"] = _number(DIRECTIONS, direction)
    other = 'out' if side == 'in' else 'in'
    if new[side] != 'NONE':
        if side == 'in' and "age_trans" in seq.keys():
            raise ValueError(iface_("This strip comes in with a transition; remove it first"))
        if side == 'out' and "age_trans_out" in seq.keys():
            raise ValueError(iface_("This strip leaves with a transition; remove it first"))
    if new[side] == 'TYPE':
        if seq.type != 'TEXT':
            raise ValueError(iface_("Typewriter is for text strips"))
        if "age_trans" in seq.keys() or "age_trans_out" in seq.keys():
            raise ValueError(iface_("Remove the transition of this text first"))
        if new[other] not in {'NONE', 'TYPE'}:
            raise ValueError(iface_("Typewriter cannot be combined with another animation"))
    elif new[side] != 'NONE' and new[other] == 'TYPE':
        raise ValueError(iface_("Typewriter cannot be combined with another animation"))

    take(scene, seq)
    if new["in"] == new["out"] == 'NONE':
        return
    new.update(id=random.randint(1, 2 ** 30), built="", failed="")
    seq[INFO] = new
    try:
        attach(scene, seq)
    except (ValueError, RuntimeError):
        del seq[INFO]
        put(scene, seq, old)
        raise


def restore(scene):
    """Refaz o que foi tirado, o que mudou de tamanho e as copias duplicadas; apaga o que sobrou."""
    if scene.sequence_editor is None:
        return
    strips = list(fades.current_strips(scene))
    owners = {}
    for seq in strips:
        info = seq.get(INFO)
        if info is not None and AUX not in seq.keys():
            owners.setdefault(info["id"], []).append(seq)
    for number, found in owners.items():
        if len(found) < 2:
            continue
        # duplicada: cada copia passa a ter o proprio numero, e leva o efeito que ja e dela
        for copy in sorted(found, key=lambda s: (s.frame_final_start, s.channel))[1:]:
            fresh = random.randint(1, 2 ** 30)
            copy[INFO]["id"] = fresh
            copy[INFO]["built"] = ""
            zoom = effects.zoom_of(scene, copy)
            mine = [s for s in strips if s.get(AUX) == number and s.type == 'TRANSFORM' and
                    s.input_1 in (copy, zoom)]
            for layer in mine:
                layer[AUX] = fresh
            if mine:
                copy[INFO]["built"] = "?"
    alive = set()
    for seq in list(fades.current_strips(scene)):
        info = seq.get(INFO)
        if info is None or AUX in seq.keys():
            continue
        alive.add(info["id"])
        signature = _signature(scene, seq)
        missing = (_typing(info) or _moves(info)) and not helpers(scene, info["id"])
        if (info.get("built") == signature and not missing) or info.get("failed") == signature:
            continue
        try:
            detach(scene, seq)
            attach(scene, seq)
        except (ValueError, RuntimeError) as ex:
            seq[INFO]["failed"] = signature
            print("Animation:", ex)
    orphans = [s for s in fades.current_strips(scene) if AUX in s.keys() and s[AUX] not in alive]
    for strip in sorted(orphans, key=lambda s: -s.channel):
        scene.sequence_editor.sequences.remove(strip)


@persistent
def _handler(scene):
    restore(scene)
    ed = scene.sequence_editor
    active = ed.active_strip if ed else None
    if active is not None and AUX in active.keys():
        # clicar no que a animacao criou seleciona a strip dela, onde estao os controles
        owner = base_of(scene, active)
        if owner != active:
            owner.select = True
            ed.active_strip = owner


# -- botoes e scripts ----------------------------------------------------------------------------

class SequencerAnimationSet(Operator):
    """Set the entrance or exit animation of a strip"""

    bl_idname = "sequencer.animation_set"
    bl_label = "Set Strip Animation"
    bl_options = {'REGISTER', 'UNDO'}

    strip: StringProperty(name="Strip", description="Empty uses the active strip", options={'SKIP_SAVE'})
    side: EnumProperty(name="Side", items=(('in', "Entrance", ""), ('out', "Exit", "")))
    type: EnumProperty(name="Type", items=TYPES)
    frames: IntProperty(name="Frames", min=2, default=15)
    direction: EnumProperty(name="Direction", items=DIRECTIONS)

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def execute(self, context):
        scene = context.scene
        ed = scene.sequence_editor
        seq = ed.sequences_all.get(self.strip) if self.strip else ed.active_strip
        try:
            set_animation(scene, seq, self.side, self.type, self.frames, self.direction)
        except (ValueError, RuntimeError) as ex:
            self.report({'ERROR'}, str(ex))
            return {'CANCELLED'}
        effects.texts_home(scene)
        return {'FINISHED'}


def draw_panel(layout, context):
    ed = context.scene.sequence_editor
    seq = base_of(context.scene, ed.active_strip) if ed else None
    if seq is None or seq.type not in KINDS:
        layout.label(text="Select an image, video or text on the timeline", icon='INFO')
        return
    wm = context.window_manager
    layout.row().prop(wm, "ae_anim_side", expand=True)
    side = wm.ae_anim_side
    name = "ae_anim_" + side
    col = layout.column()
    col.enabled = not seq.lock
    kind = getattr(seq, name)
    grid = col.column(align=True)
    items = [item for item in TYPES if item[0] != 'TYPE' or seq.type == 'TEXT']
    for index in range(0, len(items), 2):
        row = grid.row(align=True)
        for item in items[index:index + 2]:
            row.prop_enum(seq, name, item[0])
    if kind != 'NONE':
        col.prop(seq, name + "_frames")
    if kind in {'SLIDE', 'SLIDE_BOUNCE'}:
        col.label(text="From:" if side == 'in' else "To:")
        col.row().prop(seq, name + "_dir", expand=True)
    if message[0] == seq.name and message[1]:
        layout.label(text=message[1], icon='ERROR', translate=False)
    elif seq.get(INFO) is not None and seq[INFO].get("failed"):
        layout.label(text="The animation could not be rebuilt: free a channel", icon='ERROR')


def _accessors(side, field, default, table=None):
    key = side if field == "type" else side + "_" + field

    def get(self):
        seq = base_of(self.id_data, self)
        info = None if seq is None else seq.get(INFO)
        if info is None:
            return default
        return info[key] if field != "type" else _number(table, info[key])

    def set(self, value):
        global message
        scene = self.id_data
        argument = {"type": "kind", "frames": "frames", "dir": "direction"}[field]
        if table is not None:
            value = _key(table, value)
        try:
            set_animation(scene, self, side, **{argument: value})
            message = ("", "")
        except (ValueError, RuntimeError) as ex:
            message = (self.name, str(ex))

    # duracao e direcao de um lado sem animacao: guardar sem criar nada
    def set_idle(self, value):
        seq = base_of(self.id_data, self)
        if seq is not None and seq.get(INFO) is None:
            seq["age_anim_" + key] = value
        else:
            set(self, value)

    def get_idle(self):
        seq = base_of(self.id_data, self)
        if seq is not None and seq.get(INFO) is None:
            return seq.get("age_anim_" + key, default)
        return get(self)

    return (get, set) if field == "type" else (get_idle, set_idle)


def register_extra():
    seq = bpy.types.Sequence
    for side, title in (('in', "Entrance"), ('out', "Exit")):
        get, set = _accessors(side, "type", 0, TYPES)
        setattr(seq, "ae_anim_" + side, EnumProperty(name=title, items=TYPES, get=get, set=set))
        get, set = _accessors(side, "frames", 15)
        setattr(seq, "ae_anim_%s_frames" % side, IntProperty(name="Duration (frames)", min=2, get=get, set=set))
        get, set = _accessors(side, "dir", 0, DIRECTIONS)
        setattr(seq, "ae_anim_%s_dir" % side, EnumProperty(name="From" if side == 'in' else "To",
                                                           items=DIRECTIONS, get=get, set=set))
    bpy.types.WindowManager.ae_anim_side = EnumProperty(
        name="Animation", items=(('in', "Entrance", "How the strip appears"), ('out', "Exit", "How the strip leaves")))
    effects.LAYER_HOOKS.append(touch)
    bpy.app.handlers.scene_update_post.append(_handler)


def unregister_extra():
    if _handler in bpy.app.handlers.scene_update_post:
        bpy.app.handlers.scene_update_post.remove(_handler)
    if touch in effects.LAYER_HOOKS:
        effects.LAYER_HOOKS.remove(touch)
    del bpy.types.WindowManager.ae_anim_side
    for side in SIDES:
        for name in ("ae_anim_" + side, "ae_anim_%s_frames" % side, "ae_anim_%s_dir" % side):
            delattr(bpy.types.Sequence, name)


classes = (
    SequencerAnimationSet,
)
