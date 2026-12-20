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
"""Galeria de transicoes do Sequencer.

A strip que entra comeca mais cedo, num canal acima (como no esmaecer). Os outros tipos acrescentam
efeitos auxiliares so no trecho de sobreposicao. Registro: na que entra, INFO; na que sai, OUT; nos
auxiliares, AUX. Os tres guardam o mesmo numero.
"""
import os
import random

import bpy
import bpy.utils.previews
from bpy.app.handlers import persistent
from bpy.app.translations import pgettext_iface as iface_
from bpy.props import EnumProperty, IntProperty, StringProperty
from bpy.types import Operator

from bl_operators import sequencer_anim as anims
from bl_operators import sequencer_effects as effects
from bl_operators import sequencer_fade as fades
from bl_ui import video_icons as vicons

INFO, OUT, AUX = "age_trans", "age_trans_out", "age_trans_aux"
PREFIX = "AGE trans "

TYPES = (
    ('CROSS', "Cross Fade", "The next picture appears over the previous one"),
    ('GAMMA', "Soft Cross Fade", "Cross fade that keeps the light in the middle"),
    ('BLACK', "Through Black", "Darken and then show the next picture"),
    ('WHITE', "Through White", "Flash to white and then show the next picture"),
    ('BLUR', "Blurred", "Cross fade while out of focus"),
    ('WIPE_LEFT', "Wipe Left", "A line sweeps to the left"),
    ('WIPE_RIGHT', "Wipe Right", "A line sweeps to the right"),
    ('WIPE_UP', "Wipe Up", "A line sweeps up"),
    ('WIPE_DOWN', "Wipe Down", "A line sweeps down"),
    ('IRIS_IN', "Closing Circle", "The next picture comes in from the borders"),
    ('IRIS_OUT', "Opening Circle", "The next picture grows from the center"),
    ('CLOCK', "Clock", "The next picture appears like a clock hand"),
    ('PUSH_LEFT', "Push Left", "The next picture pushes the previous one to the left"),
    ('PUSH_RIGHT', "Push Right", "The next picture pushes the previous one to the right"),
    ('PUSH_UP', "Push Up", "The next picture pushes the previous one up"),
    ('PUSH_DOWN', "Push Down", "The next picture pushes the previous one down"),
    ('ZOOM', "Zoom", "The next picture grows over the previous one"),
    ('SPIN', "Spin", "The next picture arrives spinning"),
)

# (tipo do Wipe, angulo em graus, sentido)
WIPES = {
    'WIPE_LEFT': ('SINGLE', -89.9, 'OUT'),
    'WIPE_RIGHT': ('SINGLE', -89.9, 'IN'),
    'WIPE_UP': ('SINGLE', 0.0, 'OUT'),
    'WIPE_DOWN': ('SINGLE', 0.0, 'IN'),
    'IRIS_IN': ('IRIS', 0.0, 'OUT'),
    'IRIS_OUT': ('IRIS', 0.0, 'IN'),
    'CLOCK': ('CLOCK', 0.0, 'OUT'),
}
PUSHES = {'PUSH_LEFT': (-100, 0), 'PUSH_RIGHT': (100, 0), 'PUSH_UP': (0, 100), 'PUSH_DOWN': (0, -100)}


def _channels_needed(kind):
    if kind == 'CROSS':
        return 0
    if kind in PUSHES or kind in {'ZOOM', 'SPIN'}:
        return 4
    return 2 if kind in {'BLACK', 'WHITE', 'BLUR'} else 1


def helpers(scene, number):
    return [s for s in fades.current_strips(scene) if s.get(AUX) == number]


def number_of(seq):
    """Numero da transicao que traz a strip, ou None."""
    info = None if seq is None else seq.get(INFO)
    return None if info is None else info["id"]


def _pair(scene, number):
    """(a que sai, a que entra). Depois de um corte as metades tem o mesmo registro."""
    strips = list(fades.current_strips(scene))
    incoming = [s for s in strips if number_of(s) == number]
    outgoing = [s for s in strips if s.get(OUT) == number]
    return (max(outgoing, key=lambda s: s.frame_final_end) if outgoing else None,
            min(incoming, key=lambda s: s.frame_final_start) if incoming else None)


def _top(scene, seq):
    return anims.layer_of(scene, seq) or effects.zoom_of(scene, seq) or seq


def _remove_helpers(scene, number):
    ed = scene.sequence_editor
    adt = scene.animation_data
    # de cima para baixo: nunca tirar a entrada de um efeito que ainda existe
    for strip in sorted(helpers(scene, number), key=lambda s: -s.channel):
        if adt is not None and adt.action is not None:
            prefix = strip.path_from_id() + "."
            for curve in [c for c in adt.action.fcurves if c.data_path.startswith(prefix)]:
                adt.action.fcurves.remove(curve)
        ed.sequences.remove(strip)


def _new(scene, number, kind, channel, start, end, **inputs):
    ed = scene.sequence_editor
    strip = ed.sequences.new_effect("%s%s %d" % (PREFIX, kind.lower(), number), kind, channel, start,
                                    frame_end=end, **inputs)
    strip[AUX] = number
    return strip


def _animate(scene, strip, prop, *values):
    """Chaves lineares igualmente espacadas do primeiro ao ultimo quadro do efeito."""
    start, end = strip.frame_final_start, strip.frame_final_end - 1
    for index, value in enumerate(values):
        setattr(strip, prop, value)
        strip.keyframe_insert(prop, frame=start + (end - start) * index / (len(values) - 1))
    curve = scene.animation_data.action.fcurves.find(strip.path_from_id(prop))
    for key in curve.keyframe_points:
        key.interpolation = 'LINEAR'
    curve.update()


def build(scene, number, kind, outgoing, incoming):
    """Cria os efeitos auxiliares do tipo `kind` sobre a sobreposicao das duas strips."""
    if kind == 'CROSS':
        return
    first, end = incoming.frame_final_start, outgoing.frame_final_end
    one, two = _top(scene, outgoing), _top(scene, incoming)
    count = _channels_needed(kind)
    used = {s.channel for s in fades.current_strips(scene)
            if s.frame_final_start < end and first < s.frame_final_end}
    channel = next((c for c in range(max(one.channel, two.channel) + 1, 34 - count)
                    if not used.intersection(range(c, c + count))), None)
    if channel is None:
        raise ValueError(iface_("No free channel above this strip"))

    if kind == 'GAMMA':
        top = _new(scene, number, 'GAMMA_CROSS', channel, first, end, seq1=one, seq2=two)
    elif kind in WIPES:
        top = _new(scene, number, 'WIPE', channel, first, end, seq1=one, seq2=two)
        top.transition_type, angle, top.direction = WIPES[kind]
        top.angle = angle * 3.14159265 / 180.0
        top.blur_width = 0.05
    elif kind in {'BLACK', 'WHITE'}:
        # duas metades: a imagem que sai vai ate a cor, a cor vai ate a que entra
        level = 0.0 if kind == 'BLACK' else 1.0
        middle = first + max(1, (end - first) // 2)
        for half, (a, b) in enumerate(((first, middle), (middle, end))):
            color = _new(scene, number, 'COLOR', channel, a, b)
            color.color = (level, level, level)
            inputs = {'seq1': one, 'seq2': color} if half == 0 else {'seq1': color, 'seq2': two}
            top = _new(scene, number, 'CROSS', channel + 1, a, b, **inputs)
    elif kind == 'BLUR':
        cross = _new(scene, number, 'CROSS', channel, first, end, seq1=one, seq2=two)
        top = _new(scene, number, 'GAUSSIAN_BLUR', channel + 1, first, end, seq1=cross)
        size = scene.render.resolution_x * scene.render.resolution_percentage / 100.0 / 40.0
        for prop in ("size_x", "size_y"):
            _animate(scene, top, prop, 0.0, size, 0.0)
    else:
        # um efeito de uma entrada so ocupa a entrada inteira: cada um recebe um esmaecer parado,
        # que mostra uma das imagens e dura so a sobreposicao
        held = []
        for index in (0, 1):
            cross = _new(scene, number, 'CROSS', channel + index, first, end, seq1=one, seq2=two)
            cross.use_default_fade = False
            cross.effect_fader = float(index)
            held.append(cross)
        under = _new(scene, number, 'TRANSFORM', channel + 2, first, end, seq1=held[0])
        top = _new(scene, number, 'TRANSFORM', channel + 3, first, end, seq1=held[1])
        top.blend_type = 'ALPHA_OVER'
        if kind in PUSHES:
            for axis, amount in zip("xy", PUSHES[kind]):
                if amount:
                    _animate(scene, under, "translate_start_" + axis, 0.0, float(amount))
                    _animate(scene, top, "translate_start_" + axis, float(-amount), 0.0)
        else:
            _animate(scene, top, "scale_start_x", 0.0, 1.0)
            if kind == 'SPIN':
                _animate(scene, top, "rotation_start", 360.0, 0.0)
    effects.texts_on_top(scene, top)


def touch(scene, seq):
    """A strip vai ser refeita (zoom, tamanho, corte): tira os auxiliares, que voltam em restore()."""
    for number in (number_of(seq), seq.get(OUT)):
        if number is None or not helpers(scene, number):
            continue
        _remove_helpers(scene, number)
        incoming = _pair(scene, number)[1]
        if incoming is not None:
            incoming[INFO]["pending"] = 1


def restore(scene):
    if scene.sequence_editor is None:
        return
    for seq in list(fades.current_strips(scene)):
        info = seq.get(INFO)
        if info is None or not info.get("pending"):
            continue
        outgoing, incoming = _pair(scene, info["id"])
        if incoming != seq:
            continue
        info["pending"] = 0
        if outgoing is None or incoming.frame_final_start >= outgoing.frame_final_end:
            continue
        try:
            build(scene, info["id"], info["type"], outgoing, incoming)
        except (ValueError, RuntimeError) as ex:
            print("Transition:", ex)


def _retime(scene):
    """Aparar ou mover muda o trecho do efeito, mas nao as chaves dele."""
    adt = scene.animation_data
    if scene.sequence_editor is None or adt is None or adt.action is None:
        return
    for strip in scene.sequence_editor.sequences_all:
        if strip.type not in {'TRANSFORM', 'GAUSSIAN_BLUR'} or AUX not in strip.keys():
            continue
        start, end = strip.frame_final_start, strip.frame_final_end - 1
        prefix = strip.path_from_id() + "."
        for curve in adt.action.fcurves:
            keys = curve.keyframe_points
            if end <= start or len(keys) < 2 or not curve.data_path.startswith(prefix):
                continue
            old, last = keys[0].co[0], keys[-1].co[0]
            if (abs(old - start) < 0.5 and abs(last - end) < 0.5) or last <= old:
                continue
            for key in keys:
                frame = start + (key.co[0] - old) / (last - old) * (end - start)
                key.co[0] = key.handle_left[0] = key.handle_right[0] = frame
            curve.update()


def _overlaps(a, b):
    return a.frame_final_start < b.frame_final_end and b.frame_final_start < a.frame_final_end


def _drop_copies(scene):
    """Duplicar copia o registro junto: a transicao continua so no original (o nome sem sufixo maior)."""
    if scene.sequence_editor is None:
        return
    strips = list(fades.current_strips(scene))
    records = {}
    for seq in strips:
        if number_of(seq) is not None:
            records.setdefault(number_of(seq), []).append(seq)
    for number, incoming in records.items():
        keeper = min(incoming, key=lambda s: s.name)
        for copy in incoming:
            if copy != keeper:
                del copy[INFO]
        outgoing = [s for s in strips if s.get(OUT) == number]
        near = [s for s in outgoing if _overlaps(s, keeper)]
        if near and len(outgoing) > 1:
            real = min(near, key=lambda s: s.name)
            for copy in outgoing:
                if copy != real:
                    del copy[OUT]


def _drop_orphans(scene):
    """Apagar um dos clipes deixa sobrar os auxiliares que nao o usavam como entrada."""
    if scene.sequence_editor is None:
        return
    numbers = {s[AUX] for s in fades.current_strips(scene) if AUX in s.keys()}
    for number in numbers:
        if None in _pair(scene, number):
            _remove_helpers(scene, number)


@persistent
def _handler(scene):
    anims.restore(scene)  # antes: as transicoes usam o efeito da animacao como entrada
    _drop_copies(scene)
    _drop_orphans(scene)
    restore(scene)
    _retime(scene)


def add(scene, seq, kind, frames):
    """Liga a strip a anterior. Devolve um aviso ou None."""
    if number_of(seq) is not None:
        remove(scene, seq)
    strips = fades.current_strips(scene)
    start = seq.frame_final_start
    found = [s for s in strips
             if s != seq and s.type in {'IMAGE', 'MOVIE', 'TEXT', 'COLOR'} and AUX not in s.keys() and
             anims.AUX not in s.keys() and
             s.frame_final_end == start]
    if not found:
        raise ValueError(iface_("No strip ends where this one starts"))
    outgoing = max(found, key=lambda s: (s.type in {'IMAGE', 'MOVIE'}, s.channel))
    if seq.blend_type not in {'CROSS', 'ALPHA_OVER', 'REPLACE'}:
        raise ValueError(iface_("The transition would replace this strip's blend mode"))
    if kind != 'CROSS' and 'TEXT' in {seq.type, outgoing.type}:
        raise ValueError(iface_("Between texts only the cross fade works"))
    if anims.has_side(seq, 'in'):
        raise ValueError(iface_("This strip has an entrance animation; remove it first"))
    if anims.has_side(outgoing, 'out'):
        raise ValueError(iface_("The previous strip has an exit animation; remove it first"))
    if anims.TYPING(seq) or anims.TYPING(outgoing):
        raise ValueError(iface_("Remove the typewriter animation first"))
    anims.touch(scene, seq)
    anims.touch(scene, outgoing)
    zoom = effects.zoom_of(scene, seq)
    zoom_key = effects.zoom_state(scene, seq)
    fade = fades.fade_read(scene, seq)
    if fade is None:
        raise ValueError(iface_("This strip already has its own animation"))
    frames = min(frames, seq.frame_final_end - start - 1 - fade[1], outgoing.frame_final_duration - 1)
    if frames < 2:
        raise ValueError(iface_("Strip too short for a transition"))
    first, end = start - frames, seq.frame_final_end

    def free(low, skip):
        return next((c for c in range(low, 33)
                     if not any(s.channel == c and s != skip and s.frame_final_start < end and
                                first < s.frame_final_end for s in strips)), None)

    channel = free(seq.channel + 1, seq)
    above = channel
    if channel is not None and zoom_key:
        above = free(channel + 1, zoom)  # o zoom volta acima da strip
    if above is None or above + _channels_needed(kind) > 32:
        raise ValueError(iface_("No free channel above this strip"))

    notice = None
    if seq.type == 'MOVIE' and seq.frame_offset_start < frames:
        notice = iface_("Not enough footage before the cut: the first frame is held")
    number = random.randint(1, 2 ** 30)
    info = {"id": number, "type": kind, "frames": frames, "channel": seq.channel, "blend": seq.blend_type,
            "fade_in": fade[0], "pending": 0}
    if zoom_key:
        effects.apply_effect(scene, seq, 'NONE_ZOOM')
    if fade[0] or fade[1]:
        fades.fade_write(scene, seq, 0, 0, fade[2])
    seq.channel = channel
    seq.frame_final_start = first
    seq.blend_type = 'ALPHA_OVER'
    fades.fade_write(scene, seq, frames if kind == 'CROSS' else 0, fade[1], fade[2])
    if zoom_key:
        effects.put_zoom(scene, seq, zoom_key)
    seq[INFO] = info
    outgoing[OUT] = number
    try:
        anims.restore(scene)
        build(scene, number, kind, outgoing, seq)
    except (ValueError, RuntimeError):
        remove(scene, seq)
        raise
    if not effects.texts_on_top(scene, _top(scene, seq)):
        notice = iface_("A text stayed below the image: no free channel above")
    return notice


def remove(scene, seq):
    """Desfaz a transicao que traz a strip."""
    info = seq.get(INFO)
    if info is None:
        return False
    number = info["id"]
    frames, channel, blend, fade_in = info["frames"], info["channel"], info["blend"], info["fade_in"]
    _remove_helpers(scene, number)
    anims.touch(scene, seq)
    outgoing = _pair(scene, number)[0]
    del seq[INFO]
    for other in fades.current_strips(scene):
        if other.get(OUT) == number:
            del other[OUT]
    zoom_key = effects.zoom_state(scene, seq)
    if zoom_key:
        effects.apply_effect(scene, seq, 'NONE_ZOOM')
    fade = fades.fade_read(scene, seq)
    if fade is not None:
        fades.fade_write(scene, seq, 0, 0, fade[2])
    start = seq.frame_final_start + frames
    if outgoing is not None and abs(outgoing.frame_final_end - start) <= frames:
        start = outgoing.frame_final_end
    seq.frame_final_start = start
    seq.channel = channel
    seq.blend_type = blend
    if fade is not None:
        fades.fade_write(scene, seq, fade_in, fade[1], fade[2])
    if zoom_key:
        effects.put_zoom(scene, seq, zoom_key)
    return True


def _incoming(context):
    ed = context.scene.sequence_editor
    seq = ed.active_strip if ed else None
    return effects.source_of(seq) or anims.base_of(context.scene, seq)


class SequencerTransition(Operator):
    """Join the active strip to the strip that ends where it starts"""

    bl_idname = "sequencer.transition_add"
    bl_label = "Add Transition"
    bl_options = {'REGISTER', 'UNDO'}

    strip: StringProperty(name="Strip", description="Incoming strip; empty uses the active one",
                          options={'SKIP_SAVE'})
    frames: IntProperty(name="Frames", min=2, default=15)
    type: EnumProperty(name="Type", items=TYPES, default='CROSS')

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def execute(self, context):
        scene = context.scene
        ed = scene.sequence_editor
        seq = ed.sequences_all.get(self.strip) if self.strip else _incoming(context)
        if seq is None or seq.type not in {'IMAGE', 'MOVIE', 'TEXT', 'COLOR'} or seq.lock or AUX in seq.keys() \
                or anims.AUX in seq.keys():
            self.report({'ERROR'}, iface_("Select an unlocked image, movie, text or color strip"))
            return {'CANCELLED'}
        try:
            notice = add(scene, seq, self.type, self.frames)
        except (ValueError, RuntimeError) as ex:
            self.report({'ERROR'}, str(ex))
            return {'CANCELLED'}
        ed.active_strip = seq
        if notice:
            self.report({'INFO'}, notice)
        return {'FINISHED'}


class SequencerTransitionRemove(Operator):
    """Remove the transition of the active strip and put the timeline back"""

    bl_idname = "sequencer.transition_remove"
    bl_label = "Remove Transition"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        seq = _incoming(context)
        return seq is not None and seq.get(INFO) is not None

    def execute(self, context):
        seq = _incoming(context)
        if seq.lock:
            self.report({'ERROR'}, iface_("Select an unlocked strip"))
            return {'CANCELLED'}
        remove(context.scene, seq)
        effects.texts_home(context.scene)
        context.scene.sequence_editor.active_strip = seq
        return {'FINISHED'}


# -- miniaturas: cada tipo aplicado a duas imagens nossas, no meio da transicao ------------------

_previews = None
_items = []


def _sample(name, colors, bar):
    """Imagem de exemplo gerada: degrade com uma faixa, para o movimento aparecer."""
    width, height = 160, 90
    image = bpy.data.images.new(name, width, height)
    pixels = []
    for y in range(height):
        for x in range(width):
            mix = x / width
            color = [a + (b - a) * mix for a, b in zip(*colors)]
            if bar - 8 < (x + y // 2) < bar + 8:
                color = [1.0, 1.0, 1.0]
            pixels.extend(color + [1.0])
    image.pixels = pixels
    path = os.path.join(bpy.app.tempdir, name + ".png")
    image.filepath_raw = path
    image.file_format = 'PNG'
    image.save()
    bpy.data.images.remove(image)
    return path


def render_previews():
    global _previews
    if _previews is not None:
        return
    one = _sample("trans_a", ((0.05, 0.15, 0.5), (0.1, 0.6, 0.8)), 50)
    two = _sample("trans_b", ((0.6, 0.15, 0.05), (0.95, 0.65, 0.1)), 120)
    _previews = bpy.utils.previews.new()
    del _items[:]
    # o render usa o quadro atual da janela: as amostras sao postas em volta dele
    now = bpy.context.scene.frame_current
    temp = bpy.data.scenes.new("_previas")
    actions = set(bpy.data.actions)
    try:
        render = temp.render
        render.resolution_x, render.resolution_y, render.resolution_percentage = 160, 90, 100
        render.use_sequencer = True
        render.image_settings.file_format = 'PNG'
        ed = temp.sequence_editor_create()
        for index, (kind, label, tip) in enumerate(TYPES):
            for strip in sorted(ed.sequences, key=lambda s: -s.channel):
                ed.sequences.remove(strip)
            # a transicao ocupa os quadros 10 a 20 da amostra; mostrar um pouco depois do meio,
            # ou antes nas que passam por uma cor, para ainda aparecer a primeira imagem
            start = now - (11 if kind in {'BLACK', 'WHITE'} else 14)
            first = ed.sequences.new_image("a", one, 1, start)
            first.frame_final_duration = 20
            second = ed.sequences.new_image("b", two, 2, start + 20)
            second.frame_final_duration = 20
            add(temp, second, kind, 11)
            temp.frame_set(now)
            out = os.path.join(bpy.app.tempdir, "trans_%s.png" % kind)
            render.filepath = out
            bpy.ops.render.render(write_still=True, scene=temp.name)
            _previews.load(kind, out, 'IMAGE')
            _items.append((kind, iface_(label), iface_(tip), _previews[kind].icon_id, index))
    finally:
        for action in set(bpy.data.actions) - actions:
            bpy.data.actions.remove(action, do_unlink=True)
        bpy.data.scenes.remove(temp, do_unlink=True)


class SequencerTransitionPreviews(Operator):
    """Draw a sample of each transition"""

    bl_idname = "sequencer.transition_previews"
    bl_label = "Show Transitions"

    def execute(self, context):
        render_previews()
        if context.screen:
            for area in context.screen.areas:
                area.tag_redraw()
        return {'FINISHED'}


def _enum_items(_self, _context):
    return _items


def _picked(wm, context):
    try:
        if bpy.ops.sequencer.transition_add(type=wm.ae_transition, frames=wm.ae_transition_frames) == {'FINISHED'}:
            bpy.ops.ed.undo_push(message="Sequencer: transicao")
    except RuntimeError:
        pass  # o operador ja mostrou o motivo


def draw_gallery(layout, context):
    wm = context.window_manager
    seq = _incoming(context)
    layout.prop(wm, "ae_transition_frames")
    if _items:
        layout.label(text="Click a transition to apply it:")
        layout.template_icon_view(wm, "ae_transition", show_labels=True, scale=8.0, image_aspect=0.5625)
    else:
        layout.operator("sequencer.transition_previews", icon_value=vicons.icon('preview'))
    info = None if seq is None else seq.get(INFO)
    if info is not None:
        label = next(label for kind, label, _tip in TYPES if kind == info["type"])
        layout.label(text=iface_("Now: %s") % iface_(label), translate=False)
    row = layout.row(align=True)
    # escolher na galeria o mesmo tipo de antes nao chama nada: o botao aplica o que esta nela
    op = row.operator("sequencer.transition_add", text="Apply to This Strip" if _items else "Cross Fade")
    op.type = wm.ae_transition if _items else 'CROSS'
    op.frames = wm.ae_transition_frames
    row.operator("sequencer.transition_remove", icon_value=vicons.icon('clear'))


def register_extra():
    bpy.types.WindowManager.ae_transition_frames = IntProperty(name="Duration (frames)", min=2, default=15)
    bpy.types.WindowManager.ae_transition = EnumProperty(name="Transition", items=_enum_items, update=_picked)
    effects.LAYER_HOOKS.append(touch)
    anims.BEFORE_DETACH.append(touch)
    bpy.app.handlers.scene_update_post.append(_handler)


def unregister_extra():
    global _previews
    if _handler in bpy.app.handlers.scene_update_post:
        bpy.app.handlers.scene_update_post.remove(_handler)
    if touch in effects.LAYER_HOOKS:
        effects.LAYER_HOOKS.remove(touch)
    if touch in anims.BEFORE_DETACH:
        anims.BEFORE_DETACH.remove(touch)
    del bpy.types.WindowManager.ae_transition
    del bpy.types.WindowManager.ae_transition_frames
    if _previews is not None:
        bpy.utils.previews.remove(_previews)
        _previews = None
    del _items[:]


classes = (
    SequencerTransition,
    SequencerTransitionRemove,
    SequencerTransitionPreviews,
)
