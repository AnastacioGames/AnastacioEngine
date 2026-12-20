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
import bpy, os, json, math
from bpy.types import (
    Header,
    Menu,
    Panel,
)
from bpy.props import (
    StringProperty,
    EnumProperty,
    FloatProperty,
    BoolProperty
)
from bpy.app.translations import pgettext_iface as iface_
from bpy.app.translations import contexts as i18n_contexts

def opengl_lamp_buttons(column, lamp):
    split = column.row()

    split.prop(lamp, "use", text="", icon='OUTLINER_OB_LAMP' if lamp.use else 'LAMP_DATA')

    col = split.column()
    col.active = lamp.use
    row = col.row()
    row.label(text="Diffuse:")
    row.prop(lamp, "diffuse_color", text="")
    row = col.row()
    row.label(text="Specular:")
    row.prop(lamp, "specular_color", text="")

    col = split.column()
    col.active = lamp.use
    col.prop(lamp, "direction", text="")


class USERPREF_HT_header(Header):
    bl_space_type = 'USER_PREFERENCES'

    def draw(self, context):
        layout = self.layout

        layout.template_header()

        userpref = context.user_preferences

        layout.operator_context = 'EXEC_AREA'
        layout.operator("wm.save_userpref")

        layout.operator_context = 'INVOKE_DEFAULT'

        if userpref.active_section == 'INPUT':
            layout.operator("wm.keyconfig_import")
            layout.operator("wm.keyconfig_export")
        elif userpref.active_section == 'ADDONS':
            layout.operator("wm.addon_install", icon='FILESEL')
            layout.operator("wm.addon_refresh", icon='FILE_REFRESH')
            layout.menu("USERPREF_MT_addons_online_resources")
        elif userpref.active_section == 'THEMES':
            layout.operator("ui.reset_default_theme")
            layout.operator("wm.theme_install")


class USERPREF_PT_navigation(Panel):
    bl_label = ""
    bl_space_type = 'USER_PREFERENCES'
    bl_region_type = 'NAVIGATION_BAR'
    bl_options = {'HIDE_HEADER'}

    def draw(self, context):
        layout = self.layout

        userpref = context.user_preferences

        # Keep the navigation compact and visually grouped.  The old 1.3x
        # scaling made the sidebar consume too much space before the content
        # could breathe, especially on smaller editor windows.
        # Draw each category in its own panel.  Keeping the enum items
        # explicit preserves the RNA enum and existing translation keys.
        def draw_group(title, sections, icon):
            group = layout.box()
            group.scale_x = 1.05
            group.scale_y = 1.12
            group.label(text=title, icon=icon)
            for section in sections:
                # Only the group header carries the icon; items stay text-only.
                group.prop_enum(userpref, "active_section", section, icon='NONE')

        draw_group("User Preferences:",
                   ('INTERFACE', 'EDITING', 'INPUT', 'ADDONS', 'THEMES'),
                   'SETTINGS')
        draw_group("Game Engine:", ('INPUTSYSTEM',), 'GAME')
        draw_group("System:", ('SYSTEM_GENERAL', 'SYSTEM_FILES'), 'SETTINGS')


class USERPREF_MT_interaction_presets(Menu):
    bl_label = "Presets"
    preset_subdir = "interaction"
    preset_operator = "script.execute_preset"
    draw = Menu.draw_preset


class USERPREF_MT_app_templates(Menu):
    bl_label = "Application Templates"
    preset_subdir = "app_templates"

    def draw_ex(self, context, *, use_splash=False, use_default=False, use_install=False):
        import os

        layout = self.layout

        # now draw the presets
        layout.operator_context = 'EXEC_DEFAULT'

        if use_default:
            props = layout.operator("wm.read_homefile", text="Default")
            props.use_splash = True
            props.app_template = ""
            layout.separator(factor=1)

        template_paths = bpy.utils.app_template_paths()

        # expand template paths
        app_templates = []
        for path in template_paths:
            for d in os.listdir(path):
                if d.startswith(("__", ".")):
                    continue
                template = os.path.join(path, d)
                if os.path.isdir(template):
                    # template_paths_expand.append(template)
                    app_templates.append(d)

        for d in sorted(app_templates):
            props = layout.operator(
                "wm.read_homefile",
                text=bpy.path.display_name(d),
            )
            props.use_splash = True
            props.app_template = d

        if use_install:
            layout.separator(factor=1)
            layout.operator_context = 'INVOKE_DEFAULT'
            props = layout.operator("wm.app_template_install")

    def draw(self, context):
        self.draw_ex(context, use_splash=False, use_default=True, use_install=True)

class USERPREF_MT_appconfigs(Menu):
    bl_label = "AppPresets"
    preset_subdir = "keyconfig"
    preset_operator = "wm.appconfig_activate"

    def draw(self, context):
        self.layout.operator("wm.appconfig_default", text="Blender (default)")

        # now draw the presets
        Menu.draw_preset(self, context)

class USERPREF_PT_interface(Panel):
    bl_space_type = 'USER_PREFERENCES'
    bl_label = "Interface"
    bl_region_type = 'WINDOW'
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        userpref = context.user_preferences
        return (userpref.active_section == 'INTERFACE')

    def draw(self, context):
        layout = self.layout

        userpref = context.user_preferences
        view = userpref.view

        row = layout.row()

        # Each group of settings is drawn as its own boxed panel.
        # Column 1: display
        col = row.column()

        box = col.box()
        box.label(text="Display:")
        box.prop(view, "ui_scale", text="Scale")
        box.prop(view, "ui_line_width", text="Line Width")
        box.prop(view, "icon_style", text="Icons")
        box.prop(view, "screen_selector", text="Screens")
        box.prop(view, "header_size", text="Header Size")
        box.prop(view, "object_origin_size")

        box = col.box()
        box.prop(view, "show_tooltips")
        box.prop(view, "show_tooltips_python")
        box.prop(view, "show_developer_ui")
        box.prop(view, "show_object_info", text="Object Info")
        box.prop(view, "show_large_cursors")
        box.prop(view, "show_view_name", text="View Name")
        box.prop(view, "show_paint_hints", text="Paint Shortcut Hints")
        box.prop(view, "use_horizontal_tabs")
        box.prop(view, "show_playback_fps", text="Playback FPS")
        box.prop(view, "use_global_scene")

        box = col.box()
        box.prop(view, "show_mini_axis", text="Display Mini Axis")
        sub = box.column(align=True)
        sub.active = view.show_mini_axis
        sub.prop(view, "mini_axis_size", text="Size")
        sub.prop(view, "mini_axis_brightness", text="Brightness")

        box = col.box()
        box.label(text="Warnings")
        box.prop(view, "use_quit_dialog")

        # Column 2: viewports
        col = row.column()

        box = col.box()
        box.label(text="View Manipulation:")
        box.prop(view, "use_mouse_depth_cursor")
        box.prop(view, "use_cursor_lock_adjust")
        box.prop(view, "use_mouse_depth_navigate")
        box.prop(view, "use_zoom_to_mouse")
        box.prop(view, "use_rotate_around_active")
        box.prop(view, "use_global_pivot")
        box.prop(view, "use_camera_lock_parent")

        box = col.box()
        box.prop(view, "use_auto_perspective")
        sub = box.column(align=True)
        sub.prop(view, "smooth_view")
        sub.prop(view, "rotation_angle")

        box = col.box()
        box.label(text="2D Viewports:")
        box.prop(view, "view2d_grid_spacing_min", text="Minimum Grid Spacing")
        box.prop(view, "timecode_style")
        box.prop(view, "view_frame_type")
        if view.view_frame_type == 'SECONDS':
            box.prop(view, "view_frame_seconds")
        elif view.view_frame_type == 'KEYFRAMES':
            box.prop(view, "view_frame_keyframes")

        # Column 3: manipulator and menus
        col = row.column()

        box = col.box()
        box.prop(view, "show_manipulator")
        sub = box.column(align=True)
        sub.active = view.show_manipulator
        sub.prop(view, "manipulator_size", text="Size")
        sub.prop(view, "manipulator_handle_size", text="Handle Size")
        sub.prop(view, "manipulator_hotspot", text="Hotspot")

        box = col.box()
        box.label(text="Menus:")
        box.prop(view, "use_mouse_over_open")
        sub = box.column(align=True)
        sub.active = view.use_mouse_over_open
        sub.prop(view, "open_toplevel_delay", text="Top Level")
        sub.prop(view, "open_sublevel_delay", text="Sub Level")

        box = col.box()
        box.label(text="Pie Menus:")
        sub = box.column(align=True)
        sub.prop(view, "pie_animation_timeout")
        sub.prop(view, "pie_initial_timeout")
        sub.prop(view, "pie_menu_radius")
        sub.prop(view, "pie_menu_threshold")
        sub.prop(view, "pie_menu_confirm")

        box = col.box()
        box.prop(view, "show_splash")

        box = col.box()
        box.label(text="App Template:")
        box.label(text="Options intended for use with app-templates only.")
        box.prop(view, "show_layout_ui")
        box.prop(view, "show_view3d_cursor")


class USERPREF_PT_edit(Panel):
    bl_space_type = 'USER_PREFERENCES'
    bl_label = "Edit"
    bl_region_type = 'WINDOW'
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        userpref = context.user_preferences
        return (userpref.active_section == 'EDITING')

    def draw(self, context):
        layout = self.layout

        userpref = context.user_preferences
        edit = userpref.edit

        row = layout.row()

        col = row.column()
        panel = col.box()
        panel.label(text="Link Materials To:")
        panel.prop(edit, "material_link", text="")
        panel = col.box()
        panel.label(text="New Objects:")
        panel.prop(edit, "use_enter_edit_mode")
        panel.label(text="Align To:")
        panel.prop(edit, "object_align", text="")
        panel = col.box()
        panel.label(text="Undo:")
        panel.prop(edit, "use_global_undo")
        panel.prop(edit, "undo_steps", text="Steps")
        panel.prop(edit, "undo_memory_limit", text="Memory Limit")

        row.separator(factor=1)
        row.separator(factor=1)

        col = row.column()
        panel = col.box()
        panel.label(text="Grease Pencil:")
        panel.prop(edit, "grease_pencil_eraser_radius", text="Eraser Radius")
        panel.prop(edit, "grease_pencil_manhattan_distance", text="Manhattan Distance")
        panel.prop(edit, "grease_pencil_euclidean_distance", text="Euclidean Distance")
        panel.prop(edit, "grease_pencil_default_color", text="Default Color")
        panel.prop(edit, "use_grease_pencil_simplify_stroke", text="Simplify Stroke")
        panel = col.box()
        panel.label(text="Playback:")
        panel.prop(edit, "use_negative_frames")
        panel = col.box()
        panel.label(text="Node Editor:")
        panel.prop(edit, "node_margin")
        panel = col.box()
        panel.label(text="Animation Editors:")
        panel.prop(edit, "fcurve_unselected_alpha", text="F-Curve Visibility")

        row.separator(factor=1)
        row.separator(factor=1)

        col = row.column()
        panel = col.box()
        panel.label(text="Keyframing:")
        panel.prop(edit, "use_visual_keying")
        panel.prop(edit, "use_keyframe_insert_needed", text="Only Insert Needed")
        panel.prop(edit, "use_auto_keying", text="Auto Keyframing:")
        panel.prop(edit, "use_auto_keying_warning")
        panel.prop(edit, "use_keyframe_insert_available", text="Only Insert Available")
        panel = col.box()
        panel.label(text="New F-Curve Defaults:")
        panel.prop(edit, "keyframe_new_interpolation_type", text="Interpolation")
        panel.prop(edit, "keyframe_new_handle_type", text="Handles")
        panel.prop(edit, "use_insertkey_xyz_to_rgb", text="XYZ to RGB")
        panel = col.box()
        panel.label(text="Transform:")
        panel.prop(edit, "use_drag_immediately")

        row.separator(factor=1)
        row.separator(factor=1)

        col = row.column()
        panel = col.box()
        panel.label(text="Sculpt Overlay Color:")
        panel.prop(edit, "sculpt_paint_overlay_color", text="")
        panel = col.box()
        panel.label(text="Duplicate Data:")
        panel.prop(edit, "use_duplicate_mesh", text="Mesh")
        panel.prop(edit, "use_duplicate_surface", text="Surface")
        panel.prop(edit, "use_duplicate_curve", text="Curve")
        panel.prop(edit, "use_duplicate_text", text="Text")
        panel.prop(edit, "use_duplicate_metaball", text="Metaball")
        panel.prop(edit, "use_duplicate_armature", text="Armature")
        panel.prop(edit, "use_duplicate_lamp", text="Lamp")
        panel.prop(edit, "use_duplicate_material", text="Material")
        panel.prop(edit, "use_duplicate_texture", text="Texture")
        #col.prop(edit, "use_duplicate_fcurve", text="F-Curve")
        panel.prop(edit, "use_duplicate_action", text="Action")
        panel.prop(edit, "use_duplicate_particle", text="Particle")


class USERPREF_PT_system_general(Panel):
    bl_space_type = 'USER_PREFERENCES'
    bl_label = "System General"
    bl_region_type = 'WINDOW'
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        userpref = context.user_preferences
        return (userpref.active_section == 'SYSTEM_GENERAL')

    def draw(self, context):
        import sys
        layout = self.layout

        userpref = context.user_preferences
        system = userpref.system

        row = layout.row()

        # 1. Column
        col = row.column()
        panel = col.box()
        panel.label(text="General:")
        panel.prop(system, "frame_server_port")
        panel.prop(system, "scrollback", text="Console Scrollback")

        panel = col.box()
        panel.label(text="Sound:")
        panel.row().prop(system, "audio_device", expand=False)
        sub = panel.column()
        sub.active = system.audio_device not in {'NONE', 'Null'}
        sub.prop(system, "audio_channels", text="Channels")
        sub.prop(system, "audio_mixing_buffer", text="Mixing Buffer")
        sub.prop(system, "audio_sample_rate", text="Sample Rate")
        sub.prop(system, "audio_sample_format", text="Sample Format")

        if bpy.app.build_options.cycles:
            addon = userpref.addons.get("cycles")
            if addon is not None:
                panel = col.box()
                panel.label(text="Compute Device:")
                addon.preferences.draw_impl(panel, context)
            del addon

        if hasattr(system, "opensubdiv_compute_type"):
            panel = col.box()
            panel.label(text="OpenSubdiv Compute:")
            panel.row().prop(system, "opensubdiv_compute_type", text="")

        row.separator(factor=1)
        row.separator(factor=1)

        # 2. Column
        col = row.column()
        panel = col.box()
        panel.label(text="OpenGL:")
        panel.prop(system, "gl_clip_alpha", slider=True)
        panel.prop(system, "use_mipmaps")
        panel.prop(system, "use_gpu_mipmap")
        panel.prop(system, "use_16bit_textures")

        panel = col.box()
        panel.label(text="Selection:")
        panel.prop(system, "select_method", text="")
        panel.prop(system, "use_select_pick_depth")

        panel = col.box()
        panel.label(text="Anisotropic Filtering:")
        panel.prop(system, "anisotropic_filter", text="")

        panel = col.box()
        panel.label(text="Window Draw Method:")
        panel.prop(system, "window_draw_method", text="")
        panel.prop(system, "multi_sample", text="")
        if sys.platform == "linux" and system.multi_sample != 'NONE':
            panel.label(text="Might fail for Mesh editing selection!")
        panel.prop(system, "use_region_overlap")

        panel = col.box()
        panel.label(text="Text Draw Options:")
        panel.prop(system, "use_text_antialiasing", text="Anti-aliasing")
        sub = panel.column()
        sub.active = system.use_text_antialiasing
        sub.prop(system, "text_hinting", text="Hinting")

        row.separator(factor=1)
        row.separator(factor=1)

        # 3. Column
        col = row.column()
        panel = col.box()
        panel.label(text="Textures:")
        panel.prop(system, "gl_texture_limit", text="Limit Size")
        panel.prop(system, "texture_time_out", text="Time Out")
        panel.prop(system, "texture_collection_rate", text="Collection Rate")

        panel = col.box()
        panel.label(text="Images Draw Method:")
        panel.prop(system, "image_draw_method", text="")

        panel = col.box()
        panel.label(text="Sequencer/Clip Editor:")
        # currently disabled in the code
        # panel.prop(system, "prefetch_frames")
        panel.prop(system, "memory_cache_limit")

        panel = col.box()
        panel.label(text="Color Picker Type:")
        panel.row().prop(system, "color_picker_type", text="")

        row.separator(factor=1)
        row.separator(factor=1)

        # 4. Column
        col = row.column()
        panel = col.box()
        panel.label(text="Solid OpenGL Lights:")
        split = panel.split(factor=0.1)
        split.label()
        split.label(text="Colors:")
        split.label(text="Direction:")
        for lamp in system.solid_lights[:3]:
            opengl_lamp_buttons(panel, lamp)

        panel = col.box()
        panel.prop(system, "use_weight_color_range", text="Custom Weight Paint Range")
        sub = panel.column()
        sub.active = system.use_weight_color_range
        sub.template_color_ramp(system, "weight_color_range", expand=True)

        panel = col.box()
        panel.label(text="Fonts:")
        panel.prop(system, "font_path_ui")
        panel.prop(system, "font_path_ui_mono")

        if bpy.app.build_options.international:
            panel.prop(system, "use_international_fonts")
            if system.use_international_fonts:
                panel.prop(system, "language")
                sub = panel.row()
                sub.label(text="Translate:", text_ctxt=i18n_contexts.id_windowmanager)
                sub = panel.row(align=True)
                sub.prop(system, "use_translate_interface", text="Interface", toggle=True)
                sub.prop(system, "use_translate_tooltips", text="Tooltips", toggle=True)
                sub.prop(system, "use_translate_new_dataname", text="New Data", toggle=True)


class USERPREF_MT_interface_theme_presets(Menu):
    bl_label = "Presets"
    preset_subdir = "interface_theme"
    preset_operator = "script.execute_preset"
    preset_type = 'XML'
    preset_xml_map = (
        ("user_preferences.themes[0]", "Theme"),
        ("user_preferences.ui_styles[0]", "ThemeStyle"),
    )
    draw = Menu.draw_preset

    def reset_cb(context):
        bpy.ops.ui.reset_default_theme()

    def post_xml_cb(context, filepath):
        # Themes saved before these editors had their own colors: reuse the editor they followed.
        import rna_xml
        import xml.dom.minidom

        document = xml.dom.minidom.parse(filepath)
        theme_xml = document.getElementsByTagName("Theme")[0]
        nodes = {node.nodeName: node for node in theme_xml.childNodes if node.nodeType == node.ELEMENT_NODE}
        for old, new in (("logic_editor", "mindmap_editor"), ("properties", "video_properties")):
            if old in nodes and new not in nodes:
                copy = nodes[old].cloneNode(True)
                copy.tagName = copy.nodeName = new
                wrapper = document.createElement("Theme")
                wrapper.appendChild(copy)
                rna_xml.xml2rna(wrapper, root_rna=context.user_preferences.themes[0])

        _theme_sync_global(context.user_preferences.themes[0])



def _theme_copy_props(dst, src):
    # Copia cores e numeros entre structs de tema (recursivo); ignora o que nao existe nos dois
    for prop in dst.bl_rna.properties:
        ident = prop.identifier
        if ident == "rna_type" or prop.is_readonly or not hasattr(src, ident):
            continue
        try:
            if prop.type == 'POINTER':
                a, b = getattr(dst, ident), getattr(src, ident)
                if a is not None and b is not None:
                    _theme_copy_props(a, b)
            elif prop.type in {'FLOAT', 'INT', 'BOOLEAN'}:
                value = getattr(src, ident)
                if prop.type != 'BOOLEAN' and getattr(prop, "array_length", 0):
                    value = tuple(value)
                setattr(dst, ident, value)
        except Exception:
            pass


def _theme_sync_global(theme):
    # Ao escolher um tema, o Global Theme passa a refletir as cores dele (Properties + widgets)
    names = [p.identifier for p in theme.bl_rna.properties if p.identifier.startswith("global_copy_")]
    saved = {n: getattr(theme, n) for n in names}
    for n in names:
        setattr(theme, n, False)  # nao sobrescreve os editores do preset
    try:
        _theme_copy_props(theme.global_theme, theme.properties.space)
        _theme_copy_props(theme.global_ui, theme.user_interface)
    finally:
        for n, v in saved.items():
            setattr(theme, n, v)


class USERPREF_MT_theme_background_textures(Menu):
    bl_label = "Background Textures"

    def draw(self, context):
        layout = self.layout
        data_path = "user_preferences.themes[0].user_interface.background_tile_image"
        for label, value in (
                ("None", ""),
                ("Solid", "ui_textures/solid.png"),
                ("Clouds", "ui_textures/clouds.png"),
                ("Marble", "ui_textures/marble.png"),
                ("Wood", "ui_textures/wood.png"),
                ("Voronoi", "ui_textures/voronoi.png"),
                ("Stucci", "ui_textures/stucci.png"),
        ):
            props = layout.operator("wm.context_set_string", text=label)
            props.data_path = data_path
            props.value = value


def _theme_color_props(data):
    # Nomes das cores (RGB/RGBA) de um struct do tema
    return [p.identifier for p in data.bl_rna.properties
            if p.type == 'FLOAT' and p.subtype in {'COLOR', 'COLOR_GAMMA'}
            and p.array_length in {3, 4}]


class USERPREF_OT_theme_flash(bpy.types.Operator):
    """Pisca duas vezes na interface o que usa estas cores"""
    bl_idname = "ui.theme_flash"
    bl_label = "Show in Interface"
    bl_options = {'INTERNAL'}

    # caminhos dentro do tema separados por ";", ex.: "view_3d.space"
    path = StringProperty()
    # opcional: só estas cores (separadas por ",")
    names = StringProperty()

    _glow = (1.0, 0.85, 0.2)
    _duration = 1.0
    _running = set()

    def _apply(self, k):
        # k = 1 brilho total, 0 cor original
        for (data, name), orig in self._orig.items():
            val = [o + (g - o) * k for o, g in zip(orig, self._glow)]
            if len(orig) == 4:
                val.append(orig[3] + (1.0 - orig[3]) * k)
            setattr(data, name, val)
        for win in bpy.context.window_manager.windows:
            for area in win.screen.areas:
                area.tag_redraw()

    def invoke(self, context, event):
        key = self.path + "|" + self.names
        if key in self._running:
            return {'CANCELLED'}
        theme = context.user_preferences.themes[0]
        only = set(n for n in self.names.split(",") if n)
        self._orig = {}
        for path in self.path.split(";"):
            try:
                data = theme.path_resolve(path)
            except ValueError:
                continue
            for name in _theme_color_props(data):
                if not only or name in only:
                    self._orig[(data, name)] = tuple(getattr(data, name))
        if not self._orig:
            return {'CANCELLED'}
        self._key = key
        self._running.add(key)
        self._t = 0.0
        wm = context.window_manager
        self._timer = wm.event_timer_add(1.0 / 30.0, context.window)
        wm.modal_handler_add(self)
        self._apply(1.0)
        return {'RUNNING_MODAL'}

    def modal(self, context, event):
        if event.type != 'TIMER':
            return {'PASS_THROUGH'}
        self._t += 1.0 / 30.0
        # duas piscadas: acende, apaga, acende, apaga
        done = self._t >= self._duration
        k = 0.0 if done else 0.5 + 0.5 * math.cos(2.0 * math.pi * 2 * self._t / self._duration)
        self._apply(k)
        if done:
            for (data, name), orig in self._orig.items():
                setattr(data, name, orig)
            context.window_manager.event_timer_remove(self._timer)
            self._running.discard(self._key)
            return {'FINISHED'}
        return {'PASS_THROUGH'}


def _theme_flash_button(header, path, names=""):
    # botão no canto direito do cabeçalho
    right = header.row(align=True)
    right.alignment = 'RIGHT'
    op = right.operator("ui.theme_flash", text="", icon='LAMP')
    op.path = path
    op.names = names


def _theme_box(layout, title, index, flash="", names=""):
    # Box com seta para abrir/fechar; devolve None quando fechado
    wm = bpy.context.window_manager
    box = layout.box()
    opened = wm.theme_box_open[index]
    header = box.row()
    row = header.row(align=True)
    row.alignment = 'LEFT'
    row.prop(wm, "theme_box_open", index=index, text=title, emboss=False,
             icon='TRIA_DOWN' if opened else 'TRIA_RIGHT')
    if flash:
        _theme_flash_button(header, flash, names)
    return box if opened else None


# Cada chave (área/nome) ganha uma posição fixa nos vetores theme_box_open_N
_theme_slots = {}


def _theme_box_key(layout, title, key, flash="", names=""):
    # Igual ao _theme_box, mas a posição vem da chave
    slot = _theme_slots.setdefault(key, len(_theme_slots))
    if slot >= 8 * 32:
        box = layout.box()
        box.label(text=title)
        return box
    wm = bpy.context.window_manager
    prop = "theme_box_open_%d" % (slot // 32)
    index = slot % 32
    box = layout.box()
    opened = getattr(wm, prop)[index]
    header = box.row()
    row = header.row(align=True)
    row.alignment = 'LEFT'
    row.prop(wm, prop, index=index, text=title, emboss=False,
             icon='TRIA_DOWN' if opened else 'TRIA_RIGHT')
    if flash:
        _theme_flash_button(header, flash, names)
    return box if opened else None


def _theme_color_inline(row, data, name):
    # Nome à esquerda e a cor à direita, na mesma linha
    split = row.split(factor=0.35)
    split.label(text=data.bl_rna.properties[name].name + ":")
    split.prop(data, name, text="")


class USERPREF_PT_theme(Panel):
    bl_space_type = 'USER_PREFERENCES'
    bl_label = "Themes"
    bl_region_type = 'WINDOW'
    bl_options = {'HIDE_HEADER'}

    # not essential, hard-coded UI delimiters for the theme layout
    ui_delimiters = {
        'VIEW_3D': {
            "text_grease_pencil",
            "text_keyframe",
            "speaker",
            "freestyle_face_mark",
            "split_normal",
            "bone_solid",
            "paint_curve_pivot",
        },
        'GRAPH_EDITOR': {
            "handle_vertex_select",
        },
        'IMAGE_EDITOR': {
            "paint_curve_pivot",
        },
        'NODE_EDITOR': {
            "layout_node",
        },
        'CLIP_EDITOR': {
            "handle_vertex_select",
        }
    }

    @staticmethod
    def _theme_generic(split, themedata, theme_area, base="", flash_base=None):

        col = split.column()

        global_ui_labels = {
            "wcol_regular": "Regular",
            "wcol_tool": "Tool",
            "wcol_radio": "Radio Buttons",
            "wcol_text": "Text",
            "wcol_option": "Option",
            "wcol_toggle": "Toggle",
            "wcol_num": "Number Field",
            "wcol_numslider": "Value Slider",
            "wcol_box": "Box",
            "wcol_menu": "Menu",
            "wcol_pie_menu": "Pie Menu",
            "wcol_pulldown": "Pulldown",
            "wcol_menu_back": "Menu Back",
            "wcol_tooltip": "Tooltip",
            "wcol_menu_item": "Menu Item",
            "wcol_scroll": "Scroll Bar",
            "wcol_progress": "Progress Bar",
            "wcol_list_item": "List Item",
            "wcol_state": "State",
        }

        def theme_generic_recurse(data, data_label=None, path="", rna=base):
            if theme_area == 'GLOBAL_THEME_UI' and data_label is not None:
                label = global_ui_labels.get(data_label, data_label)
            else:
                label = data.rna_type.name

            path = path + "/" + (data_label or label)
            flash = ""
            if _theme_color_props(data):
                flash = flash_base if (flash_base and not data_label) else rna
            box = _theme_box_key(col, label, theme_area + path, flash=flash)
            row = box.row() if box else None
            if row:
                subsplit = row.split(factor=0.95)

                padding1 = subsplit.split(factor=0.15)
                padding1.column()

                subsplit = row.split(factor=0.85)

                padding2 = subsplit.split(factor=0.15)
                padding2.column()

                colsub_pair = padding1.column(), padding2.column()

            props_type = {}

            for i, prop in enumerate(data.rna_type.properties):
                if prop.identifier == "rna_type":
                    continue

                props_type.setdefault((prop.type, prop.subtype), []).append(prop)

            th_delimiters = USERPREF_PT_theme.ui_delimiters.get(theme_area)
            for props_type, props_ls in sorted(props_type.items()):
                if props_type[0] == 'POINTER':
                    for i, prop in enumerate(props_ls):
                        theme_generic_recurse(getattr(data, prop.identifier), prop.identifier, path,
                                              rna + "." + prop.identifier)
                elif not row:
                    continue
                else:
                    if th_delimiters is None:
                        # simple, no delimiters
                        for i, prop in enumerate(props_ls):
                            colsub_pair[i % 2].row().prop(data, prop.identifier)
                    else:
                        # add hard coded delimiters
                        i = 0
                        for prop in props_ls:
                            colsub = colsub_pair[i]
                            colsub.row().prop(data, prop.identifier)
                            i = (i + 1) % 2
                            if prop.identifier in th_delimiters:
                                if i:
                                    colsub = colsub_pair[1]
                                    colsub.row().label("")
                                colsub_pair[0].row().label("")
                                colsub_pair[1].row().label("")
                                i = 0

        theme_generic_recurse(themedata)

    @staticmethod
    def _theme_widget_style(layout, widget_style):

        row = layout.row()

        subsplit = row.split(factor=0.95)

        padding = subsplit.split(factor=0.15)
        colsub = padding.column()
        colsub = padding.column()
        colsub.row().prop(widget_style, "outline")
        colsub.row().prop(widget_style, "item", slider=True)
        colsub.row().prop(widget_style, "inner", slider=True)
        colsub.row().prop(widget_style, "inner_sel", slider=True)
        colsub.row().prop(widget_style, "roundness")

        subsplit = row.split(factor=0.85)

        padding = subsplit.split(factor=0.15)
        colsub = padding.column()
        colsub = padding.column()
        colsub.row().prop(widget_style, "text")
        colsub.row().prop(widget_style, "text_sel")
        colsub.prop(widget_style, "show_shaded")
        subsub = colsub.column(align=True)
        subsub.active = widget_style.show_shaded
        subsub.prop(widget_style, "shadetop")
        subsub.prop(widget_style, "shadedown")

    @staticmethod
    def _ui_font_style(layout, font_style):

        split = layout.split()

        col = split.column()
        col.label(text="Kerning Style:")
        col.row().prop(font_style, "font_kerning_style", expand=True)
        col.prop(font_style, "points")

        col = split.column()
        col.label(text="Shadow Offset:")
        col.prop(font_style, "shadow_offset_x", text="X")
        col.prop(font_style, "shadow_offset_y", text="Y")

        col = split.column()
        col.prop(font_style, "shadow")
        col.prop(font_style, "shadow_alpha")
        col.prop(font_style, "shadow_value")

        layout.separator(factor=1)

    @staticmethod
    def _theme_state_options(outer, ui):
        ui_state = ui.wcol_state
        col = _theme_box(outer, "State:", 0, flash="user_interface.wcol_state")
        if col:
            col.prop(ui_state, "blend")
            flow = col.column_flow(columns=3)
            for name in ("inner_anim", "inner_anim_sel", "inner_driven", "inner_driven_sel",
                         "inner_key", "inner_key_sel", "inner_overridden", "inner_overridden_sel",
                         "inner_changed", "inner_changed_sel"):
                flow.prop(ui_state, name)

        col = _theme_box(outer, "Styles:", 1)
        if col:
            row = col.row()
            split = row.split(factor=0.5)
            left, right = split.column(), split.column()
            left.prop(ui, "menu_shadow_fac")
            left.prop(ui, "menu_shadow_width")
            left.prop(ui, "icon_alpha")
            right.prop(ui, "widget_emboss")

    @staticmethod
    def _theme_interface_options(col, ui):
        ui_state = ui.wcol_state
        outer = col
        col = _theme_box(outer, "Background Texture:", 2)
        if col:
            row = col.row(align=True)
            row.menu("USERPREF_MT_theme_background_textures", text="Presets")
            row.prop(ui, "background_tile_image", text="")
            row = col.row()
            row.prop(ui, "background_tile_strength")
            row.prop(ui, "background_tile_scale")
            row.prop(ui, "background_tile_tint", text="")
            row = col.row()
            row.prop(ui, "background_tile_menus")
            row.prop(ui, "background_tile_panels")
            row.prop(ui, "background_tile_buttons")
            row.prop(ui, "background_tile_editors")

        # Axis e Icon lado a lado, 3 linhas cada
        pair = outer.split(factor=0.5)
        col = _theme_box(pair.column(), "Axis Colors:", 3, flash="user_interface",
                         names="axis_x,axis_y,axis_z")
        if col:
            for name in ("axis_x", "axis_y", "axis_z"):
                _theme_color_inline(col.row(), ui, name)

        col = _theme_box(pair.column(), "Icon Colors:", 4, flash="user_interface",
                         names="icon_collection,icon_modifier,icon_scene,icon_shading,icon_object,icon_object_data")
        if col:
            for names in (("icon_collection", "icon_modifier"),
                          ("icon_scene", "icon_shading"),
                          ("icon_object", "icon_object_data")):
                row = col.row()
                for name in names:
                    _theme_color_inline(row, ui, name)

    @classmethod
    def poll(cls, context):
        userpref = context.user_preferences
        return (userpref.active_section == 'THEMES')

    def draw(self, context):
        layout = self.layout

        theme = context.user_preferences.themes[0]

        split_themes = layout.split(factor=0.2)

        # Only the presets and the area list sit inside the outer box
        sub = split_themes.box()

        sub.label(text="Presets:")
        subrow = sub.row(align=True)

        subrow.menu("USERPREF_MT_interface_theme_presets", text=USERPREF_MT_interface_theme_presets.bl_label)
        subrow.operator("wm.interface_theme_preset_add", text="", icon='ZOOMIN')
        subrow.operator("wm.interface_theme_preset_add", text="", icon='ZOOMOUT').remove_active = True
        subrow.operator("wm.interface_theme_preset_overwrite", text="", icon='FILE_TICK')
        sub.separator(factor=1)

        sub.prop(theme, "theme_area", expand=True)

        split = split_themes.split()

        if theme.theme_area == 'USER_INTERFACE':
            ui = theme.user_interface
            outer = split.column()

            # Opções gerais em uma coluna; boxes de widget em duas
            self._theme_interface_options(outer, ui)
            ui_cols = outer.split(factor=0.5)
            col = ui_cols.column()
            col_right = ui_cols.column()

            box = _theme_box(col, "Regular:", 5, flash="user_interface.wcol_regular")
            if box:
                self._theme_widget_style(box, ui.wcol_regular)

            box = _theme_box(col, "Tool:", 6, flash="user_interface.wcol_tool")
            if box:
                self._theme_widget_style(box, ui.wcol_tool)

            box = _theme_box(col, "Radio Buttons:", 7, flash="user_interface.wcol_radio")
            if box:
                self._theme_widget_style(box, ui.wcol_radio)

            box = _theme_box(col, "Text:", 8, flash="user_interface.wcol_text")
            if box:
                self._theme_widget_style(box, ui.wcol_text)

            box = _theme_box(col, "Option:", 9, flash="user_interface.wcol_option")
            if box:
                self._theme_widget_style(box, ui.wcol_option)

            box = _theme_box(col, "Toggle:", 10, flash="user_interface.wcol_toggle")
            if box:
                self._theme_widget_style(box, ui.wcol_toggle)

            box = _theme_box(col, "Number Field:", 11, flash="user_interface.wcol_num")
            if box:
                self._theme_widget_style(box, ui.wcol_num)

            box = _theme_box(col, "Value Slider:", 12, flash="user_interface.wcol_numslider")
            if box:
                self._theme_widget_style(box, ui.wcol_numslider)

            box = _theme_box(col, "Box:", 13, flash="user_interface.wcol_box")
            if box:
                self._theme_widget_style(box, ui.wcol_box)

            col = col_right

            box = _theme_box(col, "Menu:", 14, flash="user_interface.wcol_menu")
            if box:
                self._theme_widget_style(box, ui.wcol_menu)

            box = _theme_box(col, "Pie Menu:", 15, flash="user_interface.wcol_pie_menu")
            if box:
                self._theme_widget_style(box, ui.wcol_pie_menu)

            box = _theme_box(col, "Pulldown:", 16, flash="user_interface.wcol_pulldown")
            if box:
                self._theme_widget_style(box, ui.wcol_pulldown)

            box = _theme_box(col, "Menu Back:", 17, flash="user_interface.wcol_menu_back")
            if box:
                self._theme_widget_style(box, ui.wcol_menu_back)

            box = _theme_box(col, "Tooltip:", 18, flash="user_interface.wcol_tooltip")
            if box:
                self._theme_widget_style(box, ui.wcol_tooltip)

            box = _theme_box(col, "Menu Item:", 19, flash="user_interface.wcol_menu_item")
            if box:
                self._theme_widget_style(box, ui.wcol_menu_item)

            box = _theme_box(col, "Scroll Bar:", 20, flash="user_interface.wcol_scroll")
            if box:
                self._theme_widget_style(box, ui.wcol_scroll)

            box = _theme_box(col, "Progress Bar:", 21, flash="user_interface.wcol_progress")
            if box:
                self._theme_widget_style(box, ui.wcol_progress)

            box = _theme_box(col, "List Item:", 22, flash="user_interface.wcol_list_item")
            if box:
                self._theme_widget_style(box, ui.wcol_list_item)

            self._theme_state_options(outer, ui)

        elif theme.theme_area == 'GLOBAL_THEME':
            col = split.column()

            box = _theme_box_key(col, "Copy Global Theme To:", "GLOBAL/copy")
            if box:
                copy_split = box.split(factor=0.5)
                copy_left = copy_split.column()
                copy_right = copy_split.column()
                for name in ("user_interface", "view_3d", "timeline", "graph_editor",
                             "dopesheet", "nla", "image_editor", "sequence_editor", "text_editor"):
                    copy_left.prop(theme, "global_copy_" + name)
                for name in ("node_editor", "logic_editor", "properties", "outliner",
                             "user_preferences", "info", "file_browser", "console", "clip_editor",
                             "mindmap_editor", "video_properties"):
                    copy_right.prop(theme, "global_copy_" + name)

            col.label(text="Shared Theme Space Settings:")
            self._theme_generic(col, theme.global_theme, 'GLOBAL_THEME', "global_theme")

            all_wcol = ";".join("user_interface." + p.identifier
                                for p in theme.user_interface.bl_rna.properties
                                if p.identifier.startswith("wcol_") and p.identifier != "wcol_state")
            box = _theme_box_key(col, "All Widget Colors:", "GLOBAL/widgets", flash=all_wcol)
            if box:
                self._theme_widget_style(box, theme.global_ui.wcol_regular)

            col.label(text="Widget State Colors:")
            self._theme_generic(col, theme.global_ui.wcol_state, 'GLOBAL_THEME', "global_ui.wcol_state",
                                flash_base="user_interface.wcol_state")
        elif theme.theme_area == 'BONE_COLOR_SETS':
            col = split.column()

            for i, ui in enumerate(theme.bone_color_sets, 1):
                box = _theme_box_key(col, iface_(f"Color Set {i:d}"), f"BONE/{i}",
                                     flash="bone_color_sets[%d]" % (i - 1))
                if not box:
                    continue

                row = box.row()

                subsplit = row.split(factor=0.95)

                padding = subsplit.split(factor=0.15)
                colsub = padding.column()
                colsub = padding.column()
                colsub.row().prop(ui, "normal")
                colsub.row().prop(ui, "select")
                colsub.row().prop(ui, "active")

                subsplit = row.split(factor=0.85)

                padding = subsplit.split(factor=0.15)
                colsub = padding.column()
                colsub = padding.column()
                colsub.row().prop(ui, "show_colored_constraints")
        elif theme.theme_area == 'STYLE':
            col = split.column()

            style = context.user_preferences.ui_styles[0]

            for title, key, fs in (("Panel Title:", "panel_title", style.panel_title),
                                   ("Widget:", "widget", style.widget),
                                   ("Widget Label:", "widget_label", style.widget_label)):
                box = _theme_box_key(col, title, "STYLE/" + key)
                if box:
                    self._ui_font_style(box, fs)
        else:
            icon_option = {'PROPERTIES': "use_small_property_icons",
                           'VIDEO_PROPERTIES': "use_small_video_property_icons"}.get(theme.theme_area)
            if icon_option:
                split = split.column()
                split.box().prop(context.user_preferences.view, icon_option)
            self._theme_generic(split, getattr(theme, theme.theme_area.lower()), theme.theme_area,
                                theme.theme_area.lower())


class USERPREF_PT_file(Panel):
    bl_space_type = 'USER_PREFERENCES'
    bl_label = "Files"
    bl_region_type = 'WINDOW'
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        userpref = context.user_preferences
        return (userpref.active_section == 'SYSTEM_FILES')

    def draw(self, context):
        layout = self.layout

        userpref = context.user_preferences
        paths = userpref.filepaths
        system = userpref.system

        row = layout.row()

        # 1. Column
        col = row.column()
        panel = col.box()
        panel.label(text="File Paths:")
        split = panel.split(factor=0.3)
        sub = split.column()
        sub.label(text="Fonts:")
        sub.label(text="Icons:")
        sub.label(text="Textures:")
        sub.label(text="Render Output:")
        sub.label(text="Scripts:")
        sub.label(text="Sounds:")
        sub.label(text="Temp:")
        sub.label(text="Render Cache:")
        sub.label(text="I18n Branches:")
        sub = split.column()
        sub.prop(paths, "font_directory", text="")
        sub.prop(paths, "icon_directory", text="")
        sub.prop(paths, "texture_directory", text="")
        sub.prop(paths, "render_output_directory", text="")
        sub.prop(paths, "script_directory", text="")
        sub.prop(paths, "sound_directory", text="")
        sub.prop(paths, "temporary_directory", text="")
        sub.prop(paths, "render_cache_directory", text="")
        sub.prop(paths, "i18n_branches_directory", text="")

        panel = col.box()
        panel.label(text="External Programs:")
        split = panel.split(factor=0.3)
        sub = split.column()
        sub.label(text="Image Editor:")
        sub.label(text="Animation Player:")
        sub = split.column()
        sub.prop(paths, "image_editor", text="")
        subsplit = sub.split(factor=0.3)
        subsplit.prop(paths, "animation_player_preset", text="")
        subsplit.prop(paths, "animation_player", text="")

        panel = col.box()
        panel.label(text="Auto Execution:")
        panel.prop(system, "use_scripts_auto_execute")
        if system.use_scripts_auto_execute:
            box = panel.box()
            sub = box.row()
            sub.label(text="Excluded Paths:")
            sub.operator("wm.userpref_autoexec_path_add", text="", icon='ZOOMIN', emboss=False)
            for i, path_cmp in enumerate(userpref.autoexec_paths):
                sub = box.row()
                sub.prop(path_cmp, "path", text="")
                sub.prop(path_cmp, "use_glob", text="", icon='FILTER')
                sub.operator("wm.userpref_autoexec_path_remove", text="", icon='X', emboss=False).index = i

        row.separator(factor=1)
        row.separator(factor=1)

        # 2. Column
        col = row.column()
        panel = col.box()
        panel.label(text="Save & Load:")
        panel.prop(paths, "use_relative_paths")
        panel.prop(paths, "use_file_compression")
        panel.prop(paths, "use_load_ui")
        panel.prop(paths, "use_save_preview_images")
        panel.prop(paths, "save_version")
        panel.prop(paths, "recent_files")

        panel = col.box()
        panel.label(text="File Browser:")
        panel.prop(paths, "use_filter_files")
        panel.prop(paths, "show_hidden_files_datablocks")
        panel.prop(paths, "hide_recent_locations")
        panel.prop(paths, "hide_system_bookmarks")
        panel.prop(paths, "show_thumbnails")

        row.separator(factor=1)
        row.separator(factor=1)

        # 3. Column
        col = row.column()
        panel = col.box()
        panel.label(text="Auto Save:")
        panel.prop(paths, "use_keep_session")
        panel.prop(paths, "use_auto_save_temporary_files")
        sub = panel.column()
        sub.active = paths.use_auto_save_temporary_files
        sub.prop(paths, "auto_save_time", text="Timer (mins)")

        panel = col.box()
        panel.label(text="Text Editor:")
        panel.prop(system, "use_tabs_as_spaces")
        split = panel.split(factor=0.3)
        split.label(text="Author:")
        split.prop(system, "author", text="")


class USERPREF_MT_ndof_settings(Menu):
    # accessed from the window key-bindings in C (only)
    bl_label = "3D Mouse Settings"

    def draw(self, context):
        layout = self.layout

        input_prefs = context.user_preferences.inputs

        is_view3d = context.space_data.type == 'VIEW_3D'

        layout.prop(input_prefs, "ndof_sensitivity")
        layout.prop(input_prefs, "ndof_orbit_sensitivity")
        layout.prop(input_prefs, "ndof_deadzone")

        if is_view3d:
            layout.separator(factor=1)
            layout.prop(input_prefs, "ndof_show_guide")

            layout.separator(factor=1)
            layout.label(text="Orbit Style")
            layout.row().prop(input_prefs, "ndof_view_navigate_method", text="")
            layout.row().prop(input_prefs, "ndof_view_rotate_method", text="")
            layout.separator(factor=1)
            layout.label(text="Orbit Options")
            layout.prop(input_prefs, "ndof_rotx_invert_axis")
            layout.prop(input_prefs, "ndof_roty_invert_axis")
            layout.prop(input_prefs, "ndof_rotz_invert_axis")

        # view2d use pan/zoom
        layout.separator(factor=1)
        layout.label(text="Pan Options")
        layout.prop(input_prefs, "ndof_panx_invert_axis")
        layout.prop(input_prefs, "ndof_pany_invert_axis")
        layout.prop(input_prefs, "ndof_panz_invert_axis")
        layout.prop(input_prefs, "ndof_pan_yz_swap_axis")

        layout.label(text="Zoom Options")
        layout.prop(input_prefs, "ndof_zoom_invert")

        if is_view3d:
            layout.separator(factor=1)
            layout.label(text="Fly/Walk Options")
            layout.prop(input_prefs, "ndof_fly_helicopter", icon='NDOF_FLY')
            layout.prop(input_prefs, "ndof_lock_horizon", icon='NDOF_DOM')


class USERPREF_MT_keyconfigs(Menu):
    bl_label = "KeyPresets"
    preset_subdir = "keyconfig"
    preset_operator = "wm.keyconfig_activate"

    def draw(self, context):
        props = self.layout.operator("wm.context_set_value", text="Blender (default)")
        props.data_path = "window_manager.keyconfigs.active"
        props.value = "context.window_manager.keyconfigs.default"

        # now draw the presets
        Menu.draw_preset(self, context)


class USERPREF_PT_input(Panel):
    bl_space_type = 'USER_PREFERENCES'
    bl_label = "Input"
    bl_region_type = 'WINDOW'
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        userpref = context.user_preferences
        return (userpref.active_section == 'INPUT')

    @staticmethod
    def draw_input_prefs(inputs, layout):
        import sys

        # Each group of input settings gets its own boxed panel.
        col = layout.column()

        box = col.box()
        box.label(text="Presets:")
        subrow = box.row(align=True)
        subrow.menu("USERPREF_MT_interaction_presets", text=bpy.types.USERPREF_MT_interaction_presets.bl_label)
        subrow.operator("wm.interaction_preset_add", text="", icon='ZOOMIN')
        subrow.operator("wm.interaction_preset_add", text="", icon='ZOOMOUT').remove_active = True

        box = col.box()
        box.label(text="Mouse:")
        sub = box.column()
        sub.active = (inputs.select_mouse == 'RIGHT')
        sub.prop(inputs, "use_mouse_emulate_3_button")
        box.prop(inputs, "use_mouse_continuous")
        sub = box.column(align=True)
        sub.prop(inputs, "drag_threshold")
        sub.prop(inputs, "tweak_threshold")

        box = col.box()
        box.label(text="Select With:")
        box.row().prop(inputs, "select_mouse", expand=True)

        box = col.box()
        box.label(text="Double Click:")
        box.prop(inputs, "mouse_double_click_time", text="Speed")
        box.prop(inputs, "use_emulate_numpad")

        box = col.box()
        box.label(text="Orbit Style:")
        box.row().prop(inputs, "view_rotate_method", expand=True)

        box = col.box()
        box.label(text="Zoom Style:")
        box.row().prop(inputs, "view_zoom_method", text="")
        if inputs.view_zoom_method in {'DOLLY', 'CONTINUE'}:
            box.row().prop(inputs, "view_zoom_axis", expand=True)
            box.prop(inputs, "invert_mouse_zoom", text="Invert Mouse Zoom Direction")
        box.prop(inputs, "invert_zoom_wheel", text="Invert Wheel Zoom Direction")
        if sys.platform == "darwin":
            box.prop(inputs, "use_trackpad_natural", text="Natural Trackpad Direction")

        box = col.box()
        box.label(text="View Navigation:")
        box.row().prop(inputs, "navigation_mode", expand=True)

        walk = inputs.walk_navigation

        box = col.box()
        box.label(text="Walk Navigation:")
        box.prop(walk, "use_mouse_reverse")
        sub = box.column(align=True)
        sub.prop(walk, "mouse_speed")
        sub.prop(walk, "teleport_time")
        sub = box.column(align=True)
        sub.prop(walk, "walk_speed")
        sub.prop(walk, "walk_speed_factor")

        box = col.box()
        box.prop(walk, "use_gravity")
        sub = box.column(align=True)
        sub.active = walk.use_gravity
        sub.prop(walk, "view_height")
        sub.prop(walk, "jump_height")

        if inputs.use_ndof:
            box = col.box()
            box.label(text="NDOF Device:")
            sub = box.column(align=True)
            sub.prop(inputs, "ndof_sensitivity", text="Pan Sensitivity")
            sub.prop(inputs, "ndof_orbit_sensitivity", text="Orbit Sensitivity")
            sub.prop(inputs, "ndof_deadzone", text="Deadzone")

            box = col.box()
            box.label(text="Navigation Style:")
            box.row().prop(inputs, "ndof_view_navigate_method", expand=True)

            box = col.box()
            box.label(text="Rotation Style:")
            box.row().prop(inputs, "ndof_view_rotate_method", expand=True)

    def draw(self, context):
        from rna_keymap_ui import draw_keymaps

        layout = self.layout

        #import time

        #start = time.time()

        userpref = context.user_preferences

        inputs = userpref.inputs

        split = layout.split(factor=0.25)

        # Input settings
        self.draw_input_prefs(inputs, split)

        # Keymap Settings
        draw_keymaps(context, split.box())

        #print("runtime", time.time() - start)

class USERPREF_MT_input_system_presets(Menu):
    bl_label = "Presets"
    preset_subdir = "inputsystem"
    preset_operator = "script.execute_preset"
    draw = Menu.draw_preset

class USERPREF_PT_input_system(Panel):
    bl_space_type = 'USER_PREFERENCES'
    bl_label = "Input System"
    bl_region_type = 'WINDOW'
    bl_options = {'HIDE_HEADER'}

    @classmethod
    def poll(cls, context):
        userpref = context.user_preferences
        return (userpref.active_section == 'INPUTSYSTEM')

    def draw(self, context):
        # The maps belong to the project (KeyMapping/ next to the .range), so they moved to the Properties editor.
        box = self.layout.box()
        box.label(text="The Input System moved to the Properties editor, Input tab", icon="INFO")
        box.label(text="Each map opens to show its actions, and each action its bindings")


class USERPREF_MT_addons_online_resources(Menu):
    bl_label = "Online Resources"

    # menu to open web-pages with addons development guides
    def draw(self, context):
        layout = self.layout

        layout.operator(
            "wm.url_open", text="Add-ons Catalog", icon='URL',
        ).url = "http://wiki.blender.org/index.php/Extensions:2.6/Py/Scripts"

        layout.separator(factor=1)

        layout.operator(
            "wm.url_open", text="How to share your add-on", icon='URL',
        ).url = "http://wiki.blender.org/index.php/Dev:Py/Sharing"
        layout.operator(
            "wm.url_open", text="Add-on Guidelines", icon='URL',
        ).url = "http://wiki.blender.org/index.php/Dev:2.5/Py/Scripts/Guidelines/Addons"
        layout.operator(
            "wm.url_open", text="API Concepts", icon='URL',
        ).url = bpy.types.WM_OT_doc_view._prefix + "/info_quickstart.html"
        layout.operator(
            "wm.url_open", text="Add-on Tutorial", icon='URL',
        ).url = bpy.types.WM_OT_doc_view._prefix + "/info_tutorial_addon.html"


class USERPREF_PT_addons(Panel):
    bl_space_type = 'USER_PREFERENCES'
    bl_label = "Add-ons"
    bl_region_type = 'WINDOW'
    bl_options = {'HIDE_HEADER'}

    _support_icon_mapping = {
        'OFFICIAL': 'FILE_BLEND',
        'COMMUNITY': 'POSE_DATA',
        'TESTING': 'MOD_EXPLODE',
    }

    @classmethod
    def poll(cls, context):
        userpref = context.user_preferences
        return (userpref.active_section == 'ADDONS')

    @staticmethod
    def is_user_addon(mod, user_addon_paths):
        import os

        if not user_addon_paths:
            for path in (
                    bpy.utils.script_path_user(),
                    bpy.utils.script_path_pref(),
            ):
                if path is not None:
                    user_addon_paths.append(os.path.join(path, "addons"))

        for path in user_addon_paths:
            if bpy.path.is_subdir(mod.__file__, path):
                return True
        return False

    @staticmethod
    def draw_error(layout, message):
        lines = message.split("\n")
        box = layout.box()
        sub = box.row()
        sub.label(lines[0])
        sub.label(icon='ERROR')
        for l in lines[1:]:
            box.label(l)

    def draw(self, context):
        import os
        import addon_utils

        layout = self.layout

        wm = context.window_manager
        prefs = context.user_preferences
        used_ext = {ext.module for ext in prefs.addons}

        addon_user_dirs = tuple(
            p for p in (
                os.path.join(prefs.filepaths.script_directory, "addons"),
                bpy.utils.user_resource('SCRIPTS', "addons"),
            )
            if p
        )

        # collect the categories that can be filtered on
        addons = [
            (mod, addon_utils.module_bl_info(mod))
            for mod in addon_utils.modules(refresh=False)
        ]

        split = layout.split(factor=0.2)
        col = split.column()

        box = col.box()
        box.prop(wm, "addon_search", text="", icon='VIEWZOOM')
        box.label(text="Supported Level")
        box.column(align=True).prop(wm, "addon_support", expand=True)

        box = col.box()
        box.label(text="Categories")
        box.column(align=True).prop(wm, "addon_filter", expand=True)

        col = split.column()

        # set in addon_utils.modules_refresh()
        if addon_utils.error_duplicates:
            box = col.box()
            row = box.row()
            row.label("Multiple add-ons with the same name found!")
            row.label(icon='ERROR')
            box.label("Please delete one of each pair:")
            for (addon_name, addon_file, addon_path) in addon_utils.error_duplicates:
                box.separator(factor=1)
                sub_col = box.column(align=True)
                sub_col.label(addon_name + ":")
                sub_col.label("    " + addon_file)
                sub_col.label("    " + addon_path)

        if addon_utils.error_encoding:
            self.draw_error(
                col,
                "One or more addons do not have UTF-8 encoding\n"
                "(see console for details)",
            )

        filter = wm.addon_filter
        search = wm.addon_search.lower()
        support = wm.addon_support

        # initialized on demand
        user_addon_paths = []

        for mod, info in addons:
            module_name = mod.__name__

            is_enabled = module_name in used_ext

            if info["support"] not in support:
                continue

            # check if addon should be visible with current filters
            if (
                    (filter == "All") or
                    (filter == info["category"]) or
                    (filter == "Enabled" and is_enabled) or
                    (filter == "Disabled" and not is_enabled) or
                    (filter == "User" and (mod.__file__.startswith(addon_user_dirs)))
            ):
                if search and search not in info["name"].lower():
                    if info["author"]:
                        if search not in info["author"].lower():
                            continue
                    else:
                        continue

                # Addon UI Code
                col_box = col.column()
                box = col_box.box()
                colsub = box.column()
                row = colsub.row(align=True)

                row.operator(
                    "wm.addon_expand",
                    icon='TRIA_DOWN' if info["show_expanded"] else 'TRIA_RIGHT',
                    emboss=False,
                ).module = module_name

                row.operator(
                    "wm.addon_disable" if is_enabled else "wm.addon_enable",
                    icon='CHECKBOX_HLT' if is_enabled else 'CHECKBOX_DEHLT', text="",
                    emboss=False,
                ).module = module_name

                sub = row.row()
                sub.active = is_enabled
                sub.label(text="%s: %s" % (info["category"], info["name"]))
                if info["warning"]:
                    sub.label(icon='ERROR')

                # icon showing support level.
                sub.label(icon=self._support_icon_mapping.get(info["support"], 'QUESTION'))

                # Expanded UI (only if additional info is available)
                if info["show_expanded"]:
                    if info["description"]:
                        split = colsub.row().split(factor=0.15)
                        split.label(text="Description:")
                        split.label(text=info["description"])
                    if info["location"]:
                        split = colsub.row().split(factor=0.15)
                        split.label(text="Location:")
                        split.label(text=info["location"])
                    if mod:
                        split = colsub.row().split(factor=0.15)
                        split.label(text="File:")
                        split.label(text=mod.__file__, translate=False)
                    if info["author"]:
                        split = colsub.row().split(factor=0.15)
                        split.label(text="Author:")
                        split.label(text=info["author"], translate=False)
                    if info["version"]:
                        split = colsub.row().split(factor=0.15)
                        split.label(text="Version:")
                        split.label(text=".".join(str(x) for x in info["version"]), translate=False)
                    if info["warning"]:
                        split = colsub.row().split(factor=0.15)
                        split.label(text="Warning:")
                        split.label(text="  " + info["warning"], icon='ERROR')

                    user_addon = USERPREF_PT_addons.is_user_addon(mod, user_addon_paths)
                    tot_row = bool(info["wiki_url"]) + bool(user_addon)

                    if tot_row:
                        split = colsub.row().split(factor=0.15)
                        split.label(text="Internet:")
                        if info["wiki_url"]:
                            split.operator(
                                "wm.url_open", text="Documentation", icon='HELP',
                            ).url = info["wiki_url"]
                        # Only add "Report a Bug" button if tracker_url is set
                        # or the add-on is bundled (use official tracker then).
                        if info.get("tracker_url") or not user_addon:
                            split.operator(
                                "wm.url_open", text="Report a Bug", icon='URL',
                            ).url = info.get(
                                "tracker_url",
                                "https://developer.blender.org/maniphest/task/edit/form/2",
                            )
                        if user_addon:
                            split.operator(
                                "wm.addon_remove", text="Remove", icon='CANCEL',
                            ).module = mod.__name__

                        for i in range(4 - tot_row):
                            split.separator(factor=1)

                    # Show addon user preferences
                    if is_enabled:
                        addon_preferences = prefs.addons[module_name].preferences
                        if addon_preferences is not None:
                            draw = getattr(addon_preferences, "draw", None)
                            if draw is not None:
                                addon_preferences_class = type(addon_preferences)
                                box_prefs = col_box.box()
                                box_prefs.label("Preferences:")
                                addon_preferences_class.layout = box_prefs
                                try:
                                    draw(context)
                                except:
                                    import traceback
                                    traceback.print_exc()
                                    box_prefs.label(text="Error (see console)", icon='ERROR')
                                del addon_preferences_class.layout

        # Append missing scripts
        # First collect scripts that are used but have no script file.
        module_names = {mod.__name__ for mod, info in addons}
        missing_modules = {ext for ext in used_ext if ext not in module_names}

        if missing_modules and filter in {"All", "Enabled"}:
            col.column().separator(factor=1)
            col.column().label(text="Missing script files")

            module_names = {mod.__name__ for mod, info in addons}
            for module_name in sorted(missing_modules):
                is_enabled = module_name in used_ext
                # Addon UI Code
                box = col.column().box()
                colsub = box.column()
                row = colsub.row(align=True)

                row.label(text="", icon='ERROR')

                if is_enabled:
                    row.operator(
                        "wm.addon_disable", icon='CHECKBOX_HLT', text="", emboss=False,
                    ).module = module_name

                row.label(text=module_name, translate=False)


classes = (
    USERPREF_OT_theme_flash,
    USERPREF_HT_header,
    USERPREF_PT_navigation,
    USERPREF_MT_interaction_presets,
    USERPREF_MT_app_templates,
    USERPREF_MT_appconfigs,
    USERPREF_PT_interface,
    USERPREF_PT_edit,
    USERPREF_PT_system_general,
    USERPREF_MT_interface_theme_presets,
    USERPREF_MT_theme_background_textures,
    USERPREF_PT_theme,
    USERPREF_PT_file,
    USERPREF_MT_ndof_settings,
    USERPREF_MT_keyconfigs,
    USERPREF_PT_input,
    USERPREF_MT_input_system_presets,
    USERPREF_PT_input_system,
    USERPREF_MT_addons_online_resources,
    USERPREF_PT_addons,
)

if __name__ == "__main__":  # only for live edit.
    from bpy.utils import register_class
    for cls in classes:
        register_class(cls)
