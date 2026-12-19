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
"""Aba Video do Properties: secao Strip.

Os paineis usam o mesmo desenho do painel lateral do Sequencer (space_sequencer.py).
"""
from bpy.types import Panel

from . import space_sequencer as seq

_FILE_TYPES = {'MOVIE', 'IMAGE', 'SCENE', 'MOVIECLIP', 'META'}


class VideoStripPanel:
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "video"


def _in_section(context):
    return context.window_manager.ae_video_section == 'STRIP'


class PROPERTIES_PT_video_strip_tabs(VideoStripPanel, Panel):
    bl_label = "Abas"
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        return _in_section(context)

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


def _strip_panel(name, source, tab, label=None, draw=None, strip_filter=None):
    """Painel da aba `tab` que desenha como o painel `source` do Sequencer."""
    source_poll = source.__dict__.get("poll")

    @classmethod
    def poll(cls, context):
        if not _in_section(context) or context.window_manager.ae_video_strip_tab != tab:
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
)

if __name__ == "__main__":  # only for live edit.
    from bpy.utils import register_class
    for cls in classes:
        register_class(cls)
