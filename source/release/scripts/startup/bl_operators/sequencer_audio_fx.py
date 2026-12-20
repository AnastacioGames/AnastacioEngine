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
"""Efeitos de audio da strip de som: voz, grave, agudo e normalizar.

O arquivo original nao e alterado: o resultado vai para um WAV novo, e a strip guarda de onde veio
(ae_fx_source) para poder trocar o efeito ou voltar ao original sem acumular.
"""
import os

import bpy
from bpy.app.translations import pgettext_tip as tip_
from bpy.props import BoolProperty, EnumProperty, FloatProperty, StringProperty
from bpy.types import Operator

from bl_operators import anastacio_sound_record as rec
from bl_operators import sequencer_fade as fades

aud = rec.aud

# (preset do aud.voice_fx, rotulo)
EFFECTS = (
    ('NONE', "None"),
    ('ECHO', "Echo"),
    ('CAVE', "Cave"),
    ('RADIO', "Radio"),
    ('ROBOT', "Robot"),
    ('CHIPMUNK', "Thin Voice"),
    ('GIANT', "Deep Voice"),
    ('REVERSE', "Reverse"),
)


def _available():
    return aud is not None and hasattr(aud, "voice_fx")


def _active(context):
    ed = context.scene.sequence_editor
    strip = ed.active_strip if ed else None
    return strip if strip is not None and strip.type == 'SOUND' and strip.sound is not None else None


def _source_sound(strip):
    """Sound original da strip (o atual, se ela ainda nao tem efeito)."""
    path = strip.ae_fx_source
    if not path:
        return strip.sound
    # o nome vale mais que o caminho: "Salvar como" ajusta o caminho do Sound, nao o texto guardado
    snd = bpy.data.sounds.get(strip.ae_fx_source_name)
    if snd is not None:
        return snd
    return bpy.data.sounds.load(path, check_existing=True)


def _process(strip, sound):
    a = rec._aud_of(sound)
    if strip.ae_fx_effect != 'NONE':
        a = aud.voice_fx(a, strip.ae_fx_effect, strip.ae_fx_amount)
    if strip.ae_fx_bass > 0.0:
        a = a.mix(a.lowpass(250.0).volume(2.0 * strip.ae_fx_bass))
    if strip.ae_fx_treble > 0.0:
        a = a.mix(a.highpass(3000.0).volume(2.0 * strip.ae_fx_treble))
    if strip.ae_fx_normalize:
        a = aud.edit(a, 0.0, -1.0, 0.0, 0.0, True)
    return a


def _changes(strip):
    return (strip.ae_fx_effect != 'NONE' or strip.ae_fx_bass > 0.0 or
            strip.ae_fx_treble > 0.0 or strip.ae_fx_normalize)


def _speed(strip_effect, amount):
    """Fator de duracao das vozes que mudam o pitch (ver VoiceFX.cpp)."""
    if strip_effect == 'CHIPMUNK':
        return 1.0 + 0.6 * amount
    if strip_effect == 'GIANT':
        return 1.0 - 0.35 * amount
    return 1.0


def _span(context, strip, source, ratio, reverse):
    """(inicio, duracao) do trecho da strip, em quadros do som que vai entrar."""
    offset = (strip.frame_offset_start + strip.animation_offset_start) * strip.ae_fx_ratio
    duration = strip.frame_final_duration * strip.ae_fx_ratio
    if reverse != strip.ae_fx_reversed:
        fps = context.scene.render.fps / context.scene.render.fps_base
        # invertido: o trecho passa a ser contado a partir do fim do original
        offset = max(aud.duration(rec._aud_of(source)) * fps - offset - duration, 0.0)
    return offset / ratio, duration / ratio


def _swap(context, strip, sound, offset, duration):
    """Poe o som na strip mantendo o lugar e os fades."""
    scene = context.scene
    start = strip.frame_final_start
    previous = strip.frame_final_duration
    fade = fades.fade_read(scene, strip)
    strip.sound = sound
    strip.frame_offset_start = 0
    strip.frame_offset_end = 0
    strip.animation_offset_start = 0
    strip.animation_offset_end = 0
    strip.update(True)
    length = strip.frame_duration
    offset = min(int(round(offset)), max(length - 1, 0))
    duration = min(max(int(round(duration)), 1), length - offset)
    strip.frame_start = start - offset
    strip.frame_offset_start = offset
    strip.frame_offset_end = length - offset - duration
    strip.update()
    # fades sao keyframes em quadros fixos: acompanham a nova duracao
    if fade is not None and (fade[0] or fade[1]):
        scale = duration / previous
        fades.fade_write(scene, strip, int(round(fade[0] * scale)), int(round(fade[1] * scale)), fade[2])
    scene.sequence_editor.active_strip = strip


class SEQUENCER_OT_audio_fx_set(Operator):
    """Choose the effect (Apply writes it to the clip)"""
    bl_idname = "sequencer.audio_fx_set"
    bl_label = "Choose Effect"
    bl_options = {'REGISTER', 'UNDO'}

    effect = EnumProperty(items=[(key, label, "") for key, label in EFFECTS])

    @classmethod
    def poll(cls, context):
        strip = _active(context)
        return strip is not None and not strip.lock

    def execute(self, context):
        _active(context).ae_fx_effect = self.effect
        return {'FINISHED'}


class SEQUENCER_OT_audio_fx_preview(Operator):
    """Listen to this clip with the effects, without changing it"""
    bl_idname = "sequencer.audio_fx_preview"
    bl_label = "Listen"

    stop = BoolProperty(options={'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        return _available() and _active(context) is not None

    def execute(self, context):
        if self.stop:
            rec.stop_preview()
            return {'FINISHED'}
        strip = _active(context)
        fps = context.scene.render.fps / context.scene.render.fps_base
        try:
            source = _source_sound(strip)
            a = _process(strip, source)
            # trecho da strip no som processado
            offset, duration = _span(context, strip, source, _speed(strip.ae_fx_effect, strip.ae_fx_amount),
                                     strip.ae_fx_effect == 'REVERSE')
            a = aud.edit(a, offset / fps, (offset + duration) / fps)
            rec.play_preview(a)
        except Exception as e:
            self.report({'ERROR'}, str(e))
            return {'CANCELLED'}
        return {'FINISHED'}


class SEQUENCER_OT_audio_fx_apply(Operator):
    """Write the effects to a new WAV and use it in this clip (the original file is kept)"""
    bl_idname = "sequencer.audio_fx_apply"
    bl_label = "Apply"
    bl_options = {'REGISTER', 'UNDO'}

    remove = BoolProperty(options={'SKIP_SAVE'})
    # para scripts e IA: sem eles valem a strip ativa e os ajustes que ela ja tem
    strip = StringProperty(name="Strip", description="Sound strip name; empty uses the active strip",
                           options={'SKIP_SAVE'})
    effect = EnumProperty(name="Effect", items=[(key, label, "") for key, label in EFFECTS], options={'SKIP_SAVE'})
    amount = FloatProperty(name="Intensity", default=0.7, min=0.0, max=1.0, options={'SKIP_SAVE'})
    bass = FloatProperty(name="Bass", min=0.0, max=1.0, options={'SKIP_SAVE'})
    treble = FloatProperty(name="Treble", min=0.0, max=1.0, options={'SKIP_SAVE'})
    normalize = BoolProperty(name="Normalize", options={'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        return _available() and context.scene.sequence_editor is not None

    def execute(self, context):
        ed = context.scene.sequence_editor
        if self.strip:
            strip = fades.current_strips(context.scene).get(self.strip)
            if strip is None:
                self.report({'ERROR'}, tip_("Strip not found"))
                return {'CANCELLED'}
        else:
            strip = _active(context)
        if strip is None or strip.type != 'SOUND' or strip.sound is None or strip.lock:
            self.report({'ERROR'}, tip_("Select an unlocked sound strip"))
            return {'CANCELLED'}
        ed.active_strip = strip
        # se der errado, os ajustes mostrados voltam a ser os do audio que esta na strip
        previous = {name: getattr(strip, "ae_fx_" + name)
                    for name in ("effect", "amount", "bass", "treble", "normalize")}
        for name in previous:
            if self.properties.is_property_set(name):
                setattr(strip, "ae_fx_" + name, getattr(self, name))
        rec.stop_preview()
        if self.remove:
            strip.ae_fx_effect = 'NONE'
            strip.ae_fx_bass = strip.ae_fx_treble = 0.0
            strip.ae_fx_normalize = False
        if not _changes(strip) and not strip.ae_fx_source:
            self.report({'INFO'}, tip_("No effect chosen"))
            return {'CANCELLED'}
        try:
            source = _source_sound(strip)
            reverse = strip.ae_fx_effect == 'REVERSE'
            if _changes(strip):
                ratio = _speed(strip.ae_fx_effect, strip.ae_fx_amount)
                folder, saved = rec._sounds_dir()
                base = os.path.splitext(os.path.basename(source.filepath))[0] or source.name
                path = os.path.join(folder, rec._free_name(folder, base + "_fx"))
                aud.save_wav(_process(strip, source), path)
                sound = rec._load_sound(path, saved)
                sound.use_mono = source.use_mono
            else:
                ratio = 1.0
                sound = source
            offset, duration = _span(context, strip, source, ratio, reverse)
        except Exception as e:
            for name, value in previous.items():
                setattr(strip, "ae_fx_" + name, value)
            self.report({'ERROR'}, str(e))
            return {'CANCELLED'}

        if not strip.ae_fx_source and sound != source:
            # o original precisa sobreviver a salvar e reabrir para Remover funcionar
            source.use_fake_user = True
            strip.ae_fx_source = source.filepath
            strip.ae_fx_source_name = source.name
        _swap(context, strip, sound, offset, duration)
        strip.ae_fx_ratio = ratio
        strip.ae_fx_reversed = reverse
        if sound == source:
            strip.ae_fx_source = ""
            strip.ae_fx_source_name = ""
        self.report({'INFO'}, tip_("Original sound restored") if sound == source else tip_("Effect applied"))
        return {'FINISHED'}


def draw(layout, context):
    strip = _active(context)
    if strip is None or not _available():
        return
    box = layout.box()
    box.label(text="Effects", icon='MODIFIER')
    col = box.column(align=True)
    col.enabled = not strip.lock
    row = None
    for index, (key, label) in enumerate(EFFECTS):
        if index % 2 == 0:
            row = col.row(align=True)
        chosen = strip.ae_fx_effect == key
        row.operator("sequencer.audio_fx_set", text=label,
                     icon='RADIOBUT_ON' if chosen else 'RADIOBUT_OFF').effect = key
    col = box.column(align=True)
    col.enabled = not strip.lock
    if strip.ae_fx_effect not in {'NONE', 'REVERSE'}:
        col.prop(strip, "ae_fx_amount", slider=True)
    col.prop(strip, "ae_fx_bass", slider=True)
    col.prop(strip, "ae_fx_treble", slider=True)
    box.prop(strip, "ae_fx_normalize")
    row = box.row(align=True)
    row.operator("sequencer.audio_fx_preview", text="Listen", icon='PLAY_AUDIO')
    row.operator("sequencer.audio_fx_preview", text="", icon='PAUSE').stop = True
    row = box.row(align=True)
    row.operator("sequencer.audio_fx_apply", text="Apply", icon='FILE_TICK')
    if strip.ae_fx_source:
        row.operator("sequencer.audio_fx_apply", text="Remove", icon='X').remove = True


def register_extra():
    seq = bpy.types.Sequence
    seq.ae_fx_effect = EnumProperty(name="Effect", items=[(key, label, "") for key, label in EFFECTS])
    seq.ae_fx_amount = FloatProperty(name="Intensity", default=0.7, min=0.0, max=1.0, subtype='FACTOR')
    seq.ae_fx_bass = FloatProperty(name="Bass", default=0.0, min=0.0, max=1.0, subtype='FACTOR')
    seq.ae_fx_treble = FloatProperty(name="Treble", default=0.0, min=0.0, max=1.0, subtype='FACTOR')
    seq.ae_fx_normalize = BoolProperty(name="Normalize", description="Volume by the peak")
    seq.ae_fx_source = StringProperty(options={'HIDDEN'})
    seq.ae_fx_source_name = StringProperty(options={'HIDDEN'})
    seq.ae_fx_ratio = FloatProperty(default=1.0, options={'HIDDEN'})
    seq.ae_fx_reversed = BoolProperty(options={'HIDDEN'})


def unregister_extra():
    seq = bpy.types.Sequence
    for name in ("effect", "amount", "bass", "treble", "normalize", "source", "source_name", "ratio", "reversed"):
        delattr(seq, "ae_fx_" + name)


classes = (
    SEQUENCER_OT_audio_fx_set,
    SEQUENCER_OT_audio_fx_preview,
    SEQUENCER_OT_audio_fx_apply,
)
