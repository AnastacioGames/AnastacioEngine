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
"""Video Properties: secoes Strip, Aparencia, Audio e Desempenho.

Os paineis usam o mesmo desenho do painel lateral do Sequencer (space_sequencer.py).
"""
from bpy.types import Panel

from . import space_sequencer as seq
from bl_operators import sequencer_effects as effects

_FILE_TYPES = {'MOVIE', 'IMAGE', 'SCENE', 'MOVIECLIP', 'META'}
_PROXY_TYPES = {'MOVIE', 'IMAGE', 'SCENE', 'META', 'MULTICAM'}


class VideoStripPanel:
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "video"


def _in_section(context, section, tab=None, tab_prop=None):
    wm = context.window_manager
    if wm.ae_video_section != section:
        return False
    return tab is None or getattr(wm, tab_prop) == tab


class PROPERTIES_PT_video_strip_tabs(VideoStripPanel, Panel):
    bl_label = "Abas"
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        return _in_section(context, 'STRIP')

    def draw(self, context):
        wm = context.window_manager
        self.layout.row().prop(wm, "ae_video_strip_tab", expand=True)

        strip = seq.act_strip(context)
        tab = wm.ae_video_strip_tab

        if strip is None:
            self.layout.label(text="Selecione uma strip na timeline", icon='INFO')
        elif tab == 'FILE' and strip.type not in _FILE_TYPES:
            self.layout.label(text="Esta strip não tem arquivo de origem", icon='INFO')
        elif tab == 'POSITION' and strip.type in {'SOUND', 'TEXT'}:
            if strip.type == 'TEXT':
                self.layout.label(text="A posição do texto fica em Geral", icon='INFO')
            else:
                self.layout.label(text="Áudio não tem posição na imagem", icon='INFO')


class PROPERTIES_PT_video_look_tabs(VideoStripPanel, Panel):
    bl_label = "Abas"
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        return _in_section(context, 'LOOK')

    def draw(self, context):
        wm = context.window_manager
        self.layout.row().prop(wm, "ae_video_look_tab", expand=True)

        strip = seq.act_strip(context)
        if strip is None:
            self.layout.label(text="Selecione uma strip na timeline", icon='INFO')
        elif strip.type == 'SOUND':
            self.layout.label(text="Áudio não tem aparência", icon='INFO')
        elif wm.ae_video_look_tab == 'COLOR' and strip.type == 'TEXT':
            self.layout.label(text="A cor do texto fica em Strip > Geral", icon='INFO')


class PROPERTIES_PT_video_effects(VideoStripPanel, Panel):
    bl_label = "Efeitos"

    @classmethod
    def poll(cls, context):
        strip = seq.act_strip(context)
        return (_in_section(context, 'LOOK', 'EFFECTS', "ae_video_look_tab") and
                strip is not None and strip.type != 'SOUND')

    def draw(self, context):
        effects.draw_gallery(self.layout, context)


class PROPERTIES_PT_video_notice(VideoStripPanel, Panel):
    """Aviso das secoes sem abas, quando nao ha o que mostrar."""
    bl_label = "Aviso"
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        section = context.window_manager.ae_video_section
        strip = seq.act_strip(context)
        if section == 'AUDIO':
            return strip is None or strip.type != 'SOUND'
        if section == 'PERFORMANCE':
            return strip is None or strip.type not in _PROXY_TYPES
        return False

    def draw(self, context):
        if context.window_manager.ae_video_section == 'AUDIO':
            text = "Selecione uma strip de áudio"
        else:
            text = "Selecione uma strip de vídeo ou imagem"
        self.layout.label(text=text, icon='INFO')


def _strip_panel(name, source, tab=None, label=None, draw=None, strip_filter=None,
                 section='STRIP', tab_prop="ae_video_strip_tab"):
    """Painel da secao/aba que desenha como o painel `source` do Sequencer."""
    source_poll = source.__dict__.get("poll")

    @classmethod
    def poll(cls, context):
        if not _in_section(context, section, tab, tab_prop):
            return False
        if source_poll is not None:
            visible = source_poll.__get__(None, cls)(context)
        else:
            visible = seq.act_strip(context) is not None
        return visible and (strip_filter is None or strip_filter(seq.act_strip(context)))

    attrs = {
        "bl_label": label or source.bl_label,
        "has_sequencer": staticmethod(seq.SequencerButtonsPanel.has_sequencer),
        "poll": poll,
        "draw": draw or source.__dict__["draw"],
    }
    if "draw_header" in source.__dict__:
        attrs["draw_header"] = source.__dict__["draw_header"]

    return type(name, (VideoStripPanel, Panel), attrs)


def _draw_file(self, context):
    seq.SEQUENCER_PT_input.draw_source(self, context)
    seq.SEQUENCER_PT_input.draw_trim(self, context)


def _draw_position(self, context):
    seq.SEQUENCER_PT_input.draw_placement(self, context)


def _is_transform(strip):
    return strip.type == 'TRANSFORM'


def _not_transform(strip):
    return strip.type != 'TRANSFORM'


classes = (
    PROPERTIES_PT_video_strip_tabs,
    _strip_panel("PROPERTIES_PT_video_strip_edit", seq.SEQUENCER_PT_edit, 'GENERAL'),
    _strip_panel("PROPERTIES_PT_video_strip_effect", seq.SEQUENCER_PT_effect, 'GENERAL',
                 strip_filter=_not_transform),
    _strip_panel("PROPERTIES_PT_video_strip_scene", seq.SEQUENCER_PT_scene, 'GENERAL'),
    _strip_panel("PROPERTIES_PT_video_strip_mask", seq.SEQUENCER_PT_mask, 'GENERAL'),
    _strip_panel("PROPERTIES_PT_video_strip_file", seq.SEQUENCER_PT_input, 'FILE',
                 draw=_draw_file, strip_filter=lambda strip: strip.type in _FILE_TYPES),
    _strip_panel("PROPERTIES_PT_video_strip_transform", seq.SEQUENCER_PT_effect, 'POSITION',
                 label="Transform", strip_filter=_is_transform),
    _strip_panel("PROPERTIES_PT_video_strip_position", seq.SEQUENCER_PT_input, 'POSITION',
                 label="Deslocamento e recorte", draw=_draw_position),
    PROPERTIES_PT_video_look_tabs,
    PROPERTIES_PT_video_effects,
    _strip_panel("PROPERTIES_PT_video_look_color", seq.SEQUENCER_PT_filter, 'COLOR', label="Cor e filtros",
                 section='LOOK', tab_prop="ae_video_look_tab"),
    _strip_panel("PROPERTIES_PT_video_look_modifiers", seq.SEQUENCER_PT_modifiers, 'MODIFIERS',
                 label="Modificadores", strip_filter=lambda strip: strip.type != 'SOUND',
                 section='LOOK', tab_prop="ae_video_look_tab"),
    PROPERTIES_PT_video_notice,
    _strip_panel("PROPERTIES_PT_video_audio", seq.SEQUENCER_PT_sound, section='AUDIO'),
    _strip_panel("PROPERTIES_PT_video_proxy", seq.SEQUENCER_PT_proxy, section='PERFORMANCE'),
)

if __name__ == "__main__":  # only for live edit.
    from bpy.utils import register_class
    for cls in classes:
        register_class(cls)
