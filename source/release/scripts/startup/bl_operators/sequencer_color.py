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
"""Ajuste manual de cor da strip, em controles deslizantes.

Os valores ficam em modificadores proprios ("AGE ajuste ..."), separados do visual da galeria de efeitos:
trocar de efeito nao apaga o ajuste. A transparencia usa o pico do fade, para nao brigar com as chaves dele.
"""
import bpy
from bpy.types import Operator
from bpy.props import EnumProperty, FloatProperty, StringProperty

from bl_operators import sequencer_effects as effects
from bl_operators import sequencer_fade as fades
from bl_ui import video_icons as vicons

LIGHT = "AGE ajuste luz"
SATURATION = "AGE ajuste saturacao"
TEMPERATURE = "AGE ajuste temperatura"
TEMPERATURE_GAIN = 0.25  # variacao de vermelho e azul no maximo do controle

# efeitos especiais: tipo do modificador, nome na tela e os controles que aparecem ligado
SPECIALS = (
    ('CHROMA_KEY', "AGE tela verde", "Green Screen", ("key_color", "tolerance", "softness", "spill")),
    ('PIXELATE', "AGE pixelizar", "Pixelate", ("size",)),
    ('VHS', "AGE vhs", "VHS", ("strength",)),
)


def color_strip(seq):
    """Quem recebe a cor: com zoom, a imagem de entrada; nos outros casos a propria strip."""
    return effects.source_of(seq) or seq


def _touch(seq):
    # curvas mudadas por script nao invalidam o preview: regravar uma propriedade da strip invalida
    seq.color_multiply = seq.color_multiply


def _modifier(seq, name, kind):
    return seq.modifiers.get(name) or seq.modifiers.new(name, kind)


def _drop(seq, name):
    mod = seq.modifiers.get(name)
    if mod is not None:
        seq.modifiers.remove(mod)
        _touch(seq)


def _get_light(attr):
    def get(self):
        mod = color_strip(self).modifiers.get(LIGHT)
        return getattr(mod, attr) if mod is not None else 0.0
    return get


def _set_light(attr, other):
    def set(self, value):
        seq = color_strip(self)
        mod = seq.modifiers.get(LIGHT)
        if value == 0.0 and (mod is None or getattr(mod, other) == 0.0):
            _drop(seq, LIGHT)
            return
        setattr(_modifier(seq, LIGHT, 'BRIGHT_CONTRAST'), attr, value)
        _touch(seq)
    return set


def _get_saturation(self):
    mod = color_strip(self).modifiers.get(SATURATION)
    if mod is None:
        return 0.0
    # na curva de saturacao do Hue Correct, 0.5 e neutro
    return (mod.curve_mapping.curves[1].points[0].location[1] - 0.5) * 200.0


def _set_saturation(self, value):
    seq = color_strip(self)
    if value == 0.0:
        _drop(seq, SATURATION)
        return
    mapping = _modifier(seq, SATURATION, 'HUE_CORRECT').curve_mapping
    for point in mapping.curves[1].points:
        point.location[1] = 0.5 + value / 200.0
    mapping.update()
    _touch(seq)


def _get_temperature(self):
    mod = color_strip(self).modifiers.get(TEMPERATURE)
    if mod is None:
        return 0.0
    return (mod.color_balance.gain[0] - 1.0) / TEMPERATURE_GAIN * 100.0


def _set_temperature(self, value):
    seq = color_strip(self)
    if value == 0.0:
        _drop(seq, TEMPERATURE)
        return
    amount = value / 100.0 * TEMPERATURE_GAIN
    _modifier(seq, TEMPERATURE, 'COLOR_BALANCE').color_balance.gain = (1.0 + amount, 1.0, 1.0 - amount)
    _touch(seq)


def _get_transparency(self):
    fade = fades.fade_read(self.id_data, self)
    target = fades.fade_target(self.id_data, self)
    peak = fade[2] if fade is not None else target.blend_alpha
    return max(0.0, (1.0 - peak) * 100.0)


def _set_transparency(self, value):
    scene = self.id_data
    fade = fades.fade_read(scene, self)
    if fade is None:  # animacao feita a mao: nao sobrescrever
        return
    fades.fade_write(scene, self, fade[0], fade[1], 1.0 - value / 100.0)


def draw_adjust(layout, context):
    scene = context.scene
    seq = scene.sequence_editor.active_strip
    col = layout.column(align=True)
    col.prop(seq, "ae_exposure", slider=True)
    col.prop(seq, "ae_contrast", slider=True)
    col.prop(seq, "ae_saturation", slider=True)
    col.prop(seq, "ae_temperature", slider=True)
    col = layout.column(align=True)
    if fades.fade_read(scene, seq) is None:
        col.label(text="This strip has its own opacity animation", icon='INFO')
    else:
        col.prop(seq, "ae_transparency", slider=True)
    col.prop(fades.fade_target(scene, seq), "blend_type", text="Blend")
    layout.operator("sequencer.adjust_reset", text="Reset Adjustments", icon_value=vicons.icon('reset'))
    layout.label(text="Special Effects")
    target = color_strip(seq)
    for kind, name, label, attrs in SPECIALS:
        mod = target.modifiers.get(name)
        box = layout.box() if mod is not None else layout
        box.operator("sequencer.special_effect", text=label, depress=mod is not None).kind = kind
        if mod is not None:
            col = box.column(align=True)
            for attr in attrs:
                col.prop(mod, attr)


class SequencerSpecialEffect(Operator):
    """Turn this effect on or off in the strip"""

    bl_idname = "sequencer.special_effect"
    bl_label = "Special Effect"
    bl_options = {'REGISTER', 'UNDO', 'INTERNAL'}

    kind = EnumProperty(items=[(kind, label, "") for kind, _, label, _ in SPECIALS])
    strip = StringProperty(options={'SKIP_SAVE', 'HIDDEN'})  # vazio: a strip ativa

    poll = classmethod(lambda cls, context: SequencerAdjustReset.poll(context))

    def execute(self, context):
        ed = context.scene.sequence_editor
        seq = ed.sequences_all.get(self.strip) if self.strip else ed.active_strip
        if seq is None or seq.type == 'SOUND':
            self.report({'ERROR'}, "Choose an image, video or text strip")
            return {'CANCELLED'}
        target = color_strip(seq)
        name = next(name for kind, name, _, _ in SPECIALS if kind == self.kind)
        if target.modifiers.get(name) is not None:
            _drop(target, name)
        else:
            target.modifiers.new(name, self.kind)
            # o que ficar transparente precisa mostrar a strip de baixo
            if self.kind == 'CHROMA_KEY' and seq.blend_type in {'REPLACE', 'CROSS'}:
                seq.blend_type = 'ALPHA_OVER'
            _touch(target)
        return {'FINISHED'}


class SequencerAdjustReset(Operator):
    """Put exposure, contrast, saturation, temperature and transparency back to the original"""

    bl_idname = "sequencer.adjust_reset"
    bl_label = "Reset Adjustments"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        ed = context.scene.sequence_editor
        return ed is not None and ed.active_strip is not None and ed.active_strip.type != 'SOUND'

    def execute(self, context):
        seq = context.scene.sequence_editor.active_strip
        for name in (LIGHT, SATURATION, TEMPERATURE):
            _drop(color_strip(seq), name)
        _set_transparency(seq, 0.0)
        return {'FINISHED'}


def _slider(name, get, set, low=-100.0, high=100.0):
    return FloatProperty(name=name, min=low, max=high, precision=0, step=100, get=get, set=set)


def register_extra():
    seq = bpy.types.Sequence
    seq.ae_exposure = _slider("Exposure", _get_light("bright"), _set_light("bright", "contrast"))
    seq.ae_contrast = _slider("Contrast", _get_light("contrast"), _set_light("contrast", "bright"))
    seq.ae_saturation = _slider("Saturation", _get_saturation, _set_saturation)
    seq.ae_temperature = _slider("Temperature", _get_temperature, _set_temperature)
    # ate 99: com pico zero o fade deixa de ser reconhecido
    seq.ae_transparency = _slider("Transparency", _get_transparency, _set_transparency, 0.0, 99.0)


def unregister_extra():
    seq = bpy.types.Sequence
    for name in ("ae_exposure", "ae_contrast", "ae_saturation", "ae_temperature", "ae_transparency"):
        delattr(seq, name)


classes = (
    SequencerAdjustReset,
    SequencerSpecialEffect,
)
