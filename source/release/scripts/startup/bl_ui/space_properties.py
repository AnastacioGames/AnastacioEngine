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
import bpy
from bl_operators import sequencer_panel
from bl_ui import video_icons as vicons
from bpy.types import Header, Panel


class PROPERTIES_HT_header(Header):
    bl_space_type = 'PROPERTIES'

    def draw(self, context):
        layout = self.layout

        view = context.space_data

        row = layout.row()
        row.template_header()

        # Video Properties nao mostra os contextos de jogo
        if view.use_video_editor:
            return

        # o cabecalho e mais alto (area.c) e os icones grandes; 1.8 e o mesmo valor do C
        big = not context.user_preferences.view.use_small_property_icons
        row.scale_y = 1.8 if big else 1.0
        top_row = layout.row(align=True)
        top_row.scale_x = 1.8 if big else 1.3
        top_row.scale_y = 1.8 if big else 1.3
        top_context = ('RENDER', 'RENDER_LAYER', 'SCENE', 'WORLD', 'WORLD_SOUND', 'CUTSCENE', 'EXPORT', 'INPUT')
        valid_flag = view.context_valid_flag
        for item in view.bl_rna.properties["context"].enum_items:
            if item.identifier in top_context and (valid_flag & (1 << item.value)):
                top_row.prop_enum(view, "context", item.identifier, text="")

class PROPERTIES_PT_navigation_bar(Panel):
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'NAVIGATION_BAR'
    bl_label = "Navigation Bar"
    bl_options = {'HIDE_HEADER'}

    def draw(self, context):
        layout = self.layout

        view = context.space_data

        prefs = context.user_preferences.view
        big = not (prefs.use_small_video_property_icons if view.use_video_editor else
                   prefs.use_small_property_icons)
        layout.scale_x = 2.0 if big else 1.5
        layout.scale_y = 1.8 if big else 1.4

        col = layout.column(align=True)

        top_context = ('RENDER', 'RENDER_LAYER', 'SCENE', 'WORLD', 'WORLD_SOUND', 'CUTSCENE', 'EXPORT', 'INPUT')
        valid_flag = view.context_valid_flag

        # Video Properties tem as proprias secoes na barra lateral
        if view.use_video_editor:
            wm = context.window_manager
            ed = context.scene.sequence_editor
            shown = sequencer_panel.sections_for(ed.active_strip if ed else None)
            shown.add(wm.ae_video_section)
            for section in sequencer_panel.ORDER:
                if section in shown:
                    col.prop_enum(wm, "ae_video_section", section, text="")
            col.separator()
            col.prop(wm, "ae_video_pin", text="", toggle=True,
                     icon_value=vicons.icon('pinned' if wm.ae_video_pin else 'pin'))
            col.separator()
            tutorials = col.column()
            tutorials.operator_context = 'INVOKE_DEFAULT'
            tutorials.operator("wm.range_tutorials_window", text="", icon='HELP').category = "Video Editing"
            col.separator()
            sub = col.column()
            sub.enabled = ed is not None and len(ed.sequences) > 0
            sub.operator("sequencer.export_video", text="", icon_value=vicons.icon('export'))
            return

        for item in view.bl_rna.properties["context"].enum_items:
            if item.identifier in top_context:
                continue
            if valid_flag & (1 << item.value):
                col.prop_enum(view, "context", item.identifier, text="")

def _video_items(table):
    """Itens de um EnumProperty com os icones coloridos (chave, rotulo, dica, icone, numero)."""
    cache = []

    def items(_self, _context):
        if not cache:
            translate = bpy.app.translations
            cache.extend((key, translate.pgettext_iface(label), translate.pgettext_tip(tip), vicons.icon(name), number)
                         for key, label, tip, name, number in table)
        return cache
    return items


bpy.types.WindowManager.ae_video_section = bpy.props.EnumProperty(
    name="Video Section",
    items=_video_items((
        ('PROJECT', "Video Project", "Resolution, FPS, length and export", 'project', 0),
        ('MEDIA', "Media", "Images, videos and sounds of a folder", 'media', 5),
        ('STRIP', "Strip", "Settings of the selected strip", 'strip', 1),
        ('LOOK', "Appearance", "Effects, color and modifiers", 'look', 2),
        ('AUDIO', "Audio", "Sound of the selected strip", 'sound', 3),
        ('PERFORMANCE', "Playback Performance", "Proxy and timecode", 'performance', 4),
        ('TEXT', "Text", "Words, font, color and position of the text", 'text', 6),
        ('ANIM', "Animation", "How the strip comes in and leaves", 'anim', 7),
    )),
)

bpy.types.WindowManager.ae_video_strip_tab = bpy.props.EnumProperty(
    name="Strip Tab",
    items=_video_items((
        ('GENERAL', "General", "Name, position on the timeline, blend and type options", 'general', 0),
        ('FILE', "File", "Source file and trim", 'folder', 1),
        ('POSITION', "Position", "Position, crop and transform", 'position', 2),
    )),
)

bpy.types.WindowManager.ae_video_look_tab = bpy.props.EnumProperty(
    name="Look Tab",
    items=_video_items((
        ('EFFECTS', "Effects", "Effect gallery and zoom", 'effects', 0),
        ('COLOR', "Color", "Color, mirroring and strip filters", 'color', 1),
        ('MODIFIERS', "Modifiers", "Corrections stacked over the strip", 'modifiers', 2),
        ('TRANSITION', "Transition", "How this strip comes in over the previous one", 'transition', 3),
    )),
)


classes = (
    PROPERTIES_HT_header,
    PROPERTIES_PT_navigation_bar,
)

if __name__ == "__main__":  # only for live edit.
    from bpy.utils import register_class
    for cls in classes:
        register_class(cls)
