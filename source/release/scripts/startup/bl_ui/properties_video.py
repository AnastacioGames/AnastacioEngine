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
from .video_box import boxed
from bl_operators import sequencer_color as color
from bl_operators import sequencer_text as texts
from bl_operators import sequencer_anim as anims
from bl_operators import sequencer_effects as effects
from bl_operators import sequencer_panel
from bl_operators import sequencer_anim as anims
from bl_operators import sequencer_transition as transitions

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
    bl_label = "Tabs"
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
            self.layout.label(text="Select a strip on the timeline", icon='INFO')
        elif tab == 'FILE' and strip.type not in _FILE_TYPES:
            self.layout.label(text="This strip has no source file", icon='INFO')
        elif tab == 'POSITION' and strip.type in {'SOUND', 'TEXT'}:
            if strip.type == 'TEXT':
                self.layout.label(text="The text position is in the Text section", icon='INFO')
            else:
                self.layout.label(text="Sound has no position in the picture", icon='INFO')


class PROPERTIES_PT_video_look_tabs(VideoStripPanel, Panel):
    bl_label = "Tabs"
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        return _in_section(context, 'LOOK')

    def draw(self, context):
        wm = context.window_manager
        self.layout.row().prop(wm, "ae_video_look_tab", expand=True)

        strip = seq.act_strip(context)
        if strip is None:
            self.layout.label(text="Select a strip on the timeline", icon='INFO')
        elif strip.type == 'SOUND':
            self.layout.label(text="Sound has no look", icon='INFO')
        elif wm.ae_video_look_tab == 'COLOR' and strip.type == 'TEXT':
            self.layout.label(text="The text color is in the Text section", icon='INFO')


class PROPERTIES_PT_video_effects(VideoStripPanel, Panel):
    bl_label = "Effects"

    @classmethod
    def poll(cls, context):
        strip = seq.act_strip(context)
        return (_in_section(context, 'LOOK', 'EFFECTS', "ae_video_look_tab") and
                strip is not None and strip.type != 'SOUND')

    @boxed
    def draw(self, context):
        effects.draw_gallery(self.layout, context)


class PROPERTIES_PT_video_transition(VideoStripPanel, Panel):
    bl_label = "Transition"

    @classmethod
    def poll(cls, context):
        strip = seq.act_strip(context)
        return (_in_section(context, 'LOOK', 'TRANSITION', "ae_video_look_tab") and
                strip is not None and strip.type != 'SOUND')

    @boxed
    def draw(self, context):
        transitions.draw_gallery(self.layout, context)


class PROPERTIES_PT_video_adjust(VideoStripPanel, Panel):
    bl_label = "Adjust Colors"

    @classmethod
    def poll(cls, context):
        strip = seq.act_strip(context)
        return (_in_section(context, 'LOOK', 'COLOR', "ae_video_look_tab") and
                strip is not None and strip.type != 'SOUND')

    @boxed
    def draw(self, context):
        color.draw_adjust(self.layout, context)


class PROPERTIES_PT_video_text_styles(VideoStripPanel, Panel):
    bl_label = "Text Styles"

    @classmethod
    def poll(cls, context):
        return _in_section(context, 'TEXT') and context.scene.sequence_editor.active_strip.type == 'TEXT'

    @boxed
    def draw(self, context):
        texts.draw_gallery(self.layout, context)


class PROPERTIES_PT_video_anim(VideoStripPanel, Panel):
    bl_label = "Animation"

    @classmethod
    def poll(cls, context):
        return _in_section(context, 'ANIM')

    @boxed
    def draw(self, context):
        anims.draw_panel(self.layout, context)


class PROPERTIES_PT_video_volume(VideoStripPanel, Panel):
    bl_label = "Volume and Fade"

    @classmethod
    def poll(cls, context):
        strip = seq.act_strip(context)
        return _in_section(context, 'AUDIO') and strip is not None and strip.type == 'SOUND'

    @boxed
    def draw(self, context):
        sequencer_panel.draw_audio(self.layout, context)


class PROPERTIES_PT_video_notice(VideoStripPanel, Panel):
    """Aviso das secoes sem abas, quando nao ha o que mostrar."""
    bl_label = "Notice"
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

    @boxed
    def draw(self, context):
        if context.window_manager.ae_video_section == 'AUDIO':
            text = "Select a sound strip"
        else:
            text = "Select a movie or image strip"
        self.layout.label(text=text, icon='INFO')


def _strip_panel(name, source, tab=None, label=None, draw=None, strip_filter=None,
                 section='STRIP', tab_prop="ae_video_strip_tab", closed=False):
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
        "draw": boxed(draw or source.__dict__["draw"]),
    }
    if closed:
        attrs["bl_options"] = {'DEFAULT_CLOSED'}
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


classes = (
    PROPERTIES_PT_video_strip_tabs,
    _strip_panel("PROPERTIES_PT_video_strip_edit", seq.SEQUENCER_PT_edit, 'GENERAL'),
    _strip_panel("PROPERTIES_PT_video_strip_effect", seq.SEQUENCER_PT_effect, 'GENERAL',
                 strip_filter=lambda strip: strip.type not in {'TRANSFORM', 'TEXT'}),
    PROPERTIES_PT_video_text_styles,
    _strip_panel("PROPERTIES_PT_video_text", seq.SEQUENCER_PT_effect, label="Text",
                 strip_filter=lambda strip: strip.type == 'TEXT', section='TEXT'),
    _strip_panel("PROPERTIES_PT_video_strip_scene", seq.SEQUENCER_PT_scene, 'GENERAL'),
    _strip_panel("PROPERTIES_PT_video_strip_mask", seq.SEQUENCER_PT_mask, 'GENERAL'),
    _strip_panel("PROPERTIES_PT_video_strip_file", seq.SEQUENCER_PT_input, 'FILE',
                 draw=_draw_file, strip_filter=lambda strip: strip.type in _FILE_TYPES),
    _strip_panel("PROPERTIES_PT_video_strip_transform", seq.SEQUENCER_PT_effect, 'POSITION',
                 label="Transform", strip_filter=_is_transform),
    _strip_panel("PROPERTIES_PT_video_strip_position", seq.SEQUENCER_PT_input, 'POSITION',
                 label="Offset and Crop", draw=_draw_position),
    PROPERTIES_PT_video_look_tabs,
    PROPERTIES_PT_video_effects,
    PROPERTIES_PT_video_adjust,
    PROPERTIES_PT_video_transition,
    _strip_panel("PROPERTIES_PT_video_look_color", seq.SEQUENCER_PT_filter, 'COLOR', label="Color and Filters",
                 section='LOOK', tab_prop="ae_video_look_tab"),
    _strip_panel("PROPERTIES_PT_video_look_modifiers", seq.SEQUENCER_PT_modifiers, 'MODIFIERS',
                 label="Modifiers", strip_filter=lambda strip: strip.type != 'SOUND',
                 section='LOOK', tab_prop="ae_video_look_tab"),
    PROPERTIES_PT_video_notice,
    PROPERTIES_PT_video_anim,
    PROPERTIES_PT_video_volume,
    _strip_panel("PROPERTIES_PT_video_audio", seq.SEQUENCER_PT_sound, label="Sound File and Advanced",
                 section='AUDIO', closed=True),
    _strip_panel("PROPERTIES_PT_video_proxy", seq.SEQUENCER_PT_proxy, section='PERFORMANCE'),
)

if __name__ == "__main__":  # only for live edit.
    from bpy.utils import register_class
    for cls in classes:
        register_class(cls)
