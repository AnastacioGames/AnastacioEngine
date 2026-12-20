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
"""Video Properties que segue a strip selecionada, e os controles de volume e fade do som."""
import bpy
from bpy.app.handlers import persistent
from bpy.props import BoolProperty, EnumProperty, FloatProperty, IntProperty
from bpy.app.translations import pgettext_tip

from bl_operators import sequencer_anim as anims
from bl_operators import sequencer_audio_fx as audio_fx
from bl_operators import sequencer_effects as effects
from bl_operators import sequencer_fade as fades
from bl_ui import video_icons as vicons

# ordem em que aparecem na coluna
ORDER = ('PROJECT', 'MEDIA', 'TEXT', 'ANIM', 'STRIP', 'LOOK', 'AUDIO', 'PERFORMANCE')
# secoes que o painel nunca troca sozinho: quem esta acrescentando arquivos continua neles
_STAY = {'MEDIA'}


def sections_for(strip):
    """Secoes que fazem sentido para a strip ativa (None: nenhuma)."""
    if strip is None:
        return {'PROJECT', 'MEDIA'}
    kind = anims.base_of(strip.id_data, strip).type
    found = {'PROJECT', 'MEDIA', 'STRIP'}
    if kind == 'SOUND':
        found.add('AUDIO')
    else:
        found.add('LOOK')
    if kind in anims.KINDS:
        found.add('ANIM')
    if kind == 'TEXT':
        found.add('TEXT')
    if kind in {'MOVIE', 'IMAGE', 'SCENE', 'META', 'MULTICAM'}:
        found.add('PERFORMANCE')
    return found


def _main_section(strip):
    return {'TEXT': 'TEXT', 'SOUND': 'AUDIO'}.get(anims.base_of(strip.id_data, strip).type, 'STRIP')


_last = None


@persistent
def _follow(scene):
    global _last
    wm = bpy.context.window_manager
    # as miniaturas sao renderizadas em cenas temporarias: so vale a cena que esta na tela
    if wm is None or (wm.windows and all(w.screen.scene != scene for w in wm.windows)):
        return
    ed = scene.sequence_editor
    strip = ed.active_strip if ed else None
    key = None if strip is None else (scene.name, anims.base_of(scene, strip).name)
    if key == _last:
        return
    _last = key

    current = wm.ae_video_section
    if not wm.ae_video_pin and current not in _STAY:
        if strip is None:
            wm.ae_video_section = 'PROJECT'
        elif current == 'PROJECT' or current not in sections_for(strip):
            wm.ae_video_section = _main_section(strip)
    for window in wm.windows:
        for area in window.screen.areas:
            if area.type == 'PROPERTIES':
                area.tag_redraw()


def _strip_scene(seq):
    return seq.id_data


def _get_volume(seq):
    fade = fades.fade_read(_strip_scene(seq), seq)
    return seq.volume if fade is None else fade[2]


def _set_volume(seq, value):
    scene = _strip_scene(seq)
    fade = fades.fade_read(scene, seq)
    if fade is None:
        seq.volume = value
    else:
        fades.fade_write(scene, seq, fade[0], fade[1], value)


def _fade_get(index):
    def get(seq):
        fade = fades.fade_read(_strip_scene(seq), seq)
        return 0 if fade is None else fade[index]
    return get


def _fade_set(index):
    def set(seq, value):
        scene = _strip_scene(seq)
        fade = fades.fade_read(scene, seq)
        if fade is None or seq.lock:
            return
        values = list(fade)
        values[index] = value
        fades.fade_write(scene, seq, *values)
    return set


def draw_audio(layout, context):
    strip = context.scene.sequence_editor.active_strip
    layout.prop(strip, "mute", toggle=True, icon_value=vicons.icon('mute' if strip.mute else 'volume'))
    col = layout.column(align=True)
    col.enabled = not strip.lock
    if fades.fade_read(context.scene, strip) is None:
        col.label(text="This strip has its own volume animation", icon='INFO')
        col.prop(strip, "volume")
    else:
        col.prop(strip, "ae_volume", slider=True)
        col.prop(strip, "ae_fade_in")
        col.prop(strip, "ae_fade_out")
    col = layout.column(align=True)
    col.prop(strip, "pitch")
    col.prop(strip, "pan")
    audio_fx.draw(layout, context)


def register_extra():
    seq = bpy.types.Sequence
    seq.ae_volume = FloatProperty(name="Volume", min=0.0, soft_max=2.0, max=100.0, get=_get_volume, set=_set_volume)
    seq.ae_fade_in = IntProperty(name="Fade In (frames)", min=0, get=_fade_get(0), set=_fade_set(0))
    seq.ae_fade_out = IntProperty(name="Fade Out (frames)", min=0, get=_fade_get(1), set=_fade_set(1))
    bpy.types.WindowManager.ae_video_pin = BoolProperty(
        name="Pin Section", description="Keep this section when another strip is selected")
    for attr in HEADER_ENUMS:
        setattr(bpy.types.WindowManager, "ae_seq_" + attr, _header_enum(attr))
    bpy.app.handlers.scene_update_post.append(_follow)


# Os botoes "expand" do cabecalho pegam o icone do item do enum; estas copias dos enums do Sequencer
# trazem os icones coloridos e leem/gravam a propriedade original.
HEADER_ENUMS = {
    "view_type": (("SEQUENCER", "Sequencer", 'hd_sequencer', 1), ("PREVIEW", "Image Preview", 'hd_preview', 2),
                  ("SEQUENCER_PREVIEW", "Sequencer and Image Preview", 'hd_split', 3)),
    "display_mode": (("IMAGE", "Image Preview", 'hd_preview', 1), ("WAVEFORM", "Luma Waveform", 'hd_wave', 2),
                     ("VECTOR_SCOPE", "Chroma Vectorscope", 'hd_vector', 3), ("HISTOGRAM", "Histogram", 'hd_histogram', 4)),
    "preview_channels": (("COLOR_ALPHA", "Color and Alpha", 'hd_alpha', 1), ("COLOR", "Color", 'hd_rgb', 0)),
}
_header_items = {}


def _header_enum(attr):
    table = HEADER_ENUMS[attr]

    def items(self, context):
        # a lista fica guardada: o Blender nao copia as strings de um enum dinamico
        _header_items[attr] = [(key, pgettext_tip(label), pgettext_tip(label), vicons.icon(icon), number)
                               for key, label, icon, number in table]
        return _header_items[attr]

    def get(self):
        value = getattr(bpy.context.space_data, attr, None)
        return next((number for key, label, icon, number in table if key == value), table[0][3])

    def set_(self, number):
        for key, label, icon, value in table:
            if value == number:
                setattr(bpy.context.space_data, attr, key)

    return EnumProperty(name=attr.replace("_", " ").title(), items=items, get=get, set=set_)


def unregister_extra():
    if _follow in bpy.app.handlers.scene_update_post:
        bpy.app.handlers.scene_update_post.remove(_follow)
    del bpy.types.WindowManager.ae_video_pin
    for attr in HEADER_ENUMS:
        delattr(bpy.types.WindowManager, "ae_seq_" + attr)
    del bpy.types.Sequence.ae_fade_out
    del bpy.types.Sequence.ae_fade_in
    del bpy.types.Sequence.ae_volume


classes = ()
