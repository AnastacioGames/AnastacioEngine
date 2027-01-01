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
from bpy.types import Header, Menu, Panel
from bl_ui.properties_grease_pencil_common import (
    GreasePencilDataPanel,
    GreasePencilPaletteColorPanel,
)
from bl_ui.properties_paint_common import UnifiedPaintPanel
from bpy.app.translations import contexts as i18n_contexts


class VIEW3D_HT_header(Header):
    bl_space_type = 'VIEW_3D'

    def draw(self, context):
        layout = self.layout

        scene = context.scene
        view = context.space_data

        obj = context.active_object
        tool_settings = context.tool_settings

        row = layout.row(align=True)
        row.template_header()

        object_mode = 'OBJECT' if obj is None else obj.mode

        if context.area.show_header_menus:
            VIEW3D_MT_editor_menus.draw_collapsible(context, layout)

        act_mode_item = bpy.types.Object.bl_rna.properties["mode"].enum_items[object_mode]

        sub = layout.row()
        sub.operator_menu_enum("object.mode_set", "mode", text=act_mode_item.name, icon=act_mode_item.icon)
        del act_mode_item

        # Object name field, placed right after the Object Mode dropdown so
        # the header reads: menus -> mode -> name -> layers -> lock icon.
        # The 3D View context drops the active object when it is not on a
        # visible layer; keep showing its name (greyed out) after a layer switch.
        name_obj = obj or scene.objects.active
        if name_obj and not obj:
            row = layout.row()
            row.active = False
            row.label(text="", icon='OBJECT_DATA')
            row.prop(name_obj, "name", text="")

        if obj:
            layout.label(text="", icon='OBJECT_DATA')
            layout.prop(obj, "name", text="")

            # Edit Mode: name of the data being edited (mesh, curve...) beside it.
            if object_mode == 'EDIT' and obj.data:
                data_icons = {
                    'MESH': 'MESH_DATA', 'CURVE': 'CURVE_DATA', 'SURFACE': 'SURFACE_DATA',
                    'FONT': 'FONT_DATA', 'META': 'META_DATA', 'ARMATURE': 'ARMATURE_DATA',
                    'LATTICE': 'LATTICE_DATA',
                }
                row = layout.row()
                row.label(text="", icon=data_icons.get(obj.type, 'OBJECT_DATA'))
                row.prop(obj.data, "name", text="")

            # Pose Mode: active bone name right after the armature name.
            if object_mode == 'POSE' and obj.type == 'ARMATURE':
                bone = context.active_bone
                if bone:
                    row = layout.row()
                    row.label(text="", icon='BONE_DATA')
                    row.prop(bone, "name", text="")

        # Viewport shading, pivot point and the manipulator toggles now live
        # only in the floating 3D View controls (bottom-left) to avoid
        # duplicating the same buttons in the header. template_header_3D_mode()
        # (mesh/paint select mode) moved down there too, next to the
        # manipulator toggle it used to sit beside. template_header_3D() also
        # draws the layers grid and the lock-camera-and-layers icon last.
        layout.template_header_3D()
        # Opções dos gizmos da viewport (Navigate, botões no cabeçalho) ficam sempre no cabeçalho.
        layout.popover(panel="VIEW3D_PT_gizmo", icon='DOWNARROW_HLT', text="")
        # Cena explodida por sistema (range_scene_layers.py): liga/desliga e opções.
        row = layout.row(align=True)
        row.prop(context.window_manager, "scene_layers", text="", icon='RENDERLAYERS')
        row.popover(panel="VIEW3D_PT_scene_layers", icon='DOWNARROW_HLT', text="")
        # Cada grupo da barra flutuante vai para o cabeçalho sozinho: jogo (Cook/Play/...) e ferramentas.
        game_in_header = view.show_game_controls_in_header
        tool_in_header = view.show_tool_controls_in_header
        if game_in_header or tool_in_header:
            # Espaços elásticos dos dois lados centralizam os controles (Blender 5).
            if view.use_header_controls_center:
                layout.separator_spacer()
            row = layout.row(align=True)
            if game_in_header:
                row.template_header_3D_game_controls()
            if game_in_header and tool_in_header:
                row.separator()
            if tool_in_header:
                row.template_header_3D_tool_controls()
            if view.use_header_controls_center:
                layout.separator_spacer()

        if obj:
            # Particle edit
            if object_mode == 'PARTICLE_EDIT':
                row = layout.row()
                row.prop(tool_settings.particle_edit, "select_mode", text="", expand=True)
                
        # Pose
        if obj and object_mode == 'POSE':
            row = layout.row(align=True)
            row.operator("pose.copy", text="", icon='COPYDOWN')
            row.operator("pose.paste", text="", icon='PASTEDOWN').flipped = False
            row.operator("pose.paste", text="", icon='PASTEFLIPDOWN').flipped = True

        # GPencil
        if context.gpencil_data and context.gpencil_data.use_stroke_edit_mode:
            row = layout.row(align=True)
            row.operator("gpencil.copy", text="", icon='COPYDOWN')
            row.operator("gpencil.paste", text="", icon='PASTEDOWN')

            # XXX: icon
            layout.prop(context.gpencil_data, "use_onion_skinning", text="Onion Skins", icon='PARTICLE_PATH')

            row = layout.row(align=True)
            row.prop(context.tool_settings.gpencil_sculpt, "use_select_mask")
            row.prop(context.tool_settings.gpencil_sculpt, "selection_alpha", slider=True)

            # Occlude geometry
            if ((view.viewport_shade not in {'BOUNDBOX', 'WIREFRAME'} and (object_mode == 'PARTICLE_EDIT' or (object_mode == 'EDIT' and obj.type == 'MESH'))) or
                    (object_mode in {'WEIGHT_PAINT', 'VERTEX_PAINT'})):
                row = layout.row()
                row.prop(view, "use_occlude_geometry", text="")

        # Layer
        if view.local_view:
            layout.operator("view3d.localview", text="Exit Local View")
        elif object_mode == "OBJECT" and context.object:
            active_object = context.object
            layer_length = len(active_object.layers)
            layer_space = scene if view.lock_camera_and_layers else view

            # Layer Object Is Complex Math To Create One Integer
            layer_bit = 0
            if active_object:
                for bit_index in range(layer_length):
                    if active_object.layers[bit_index]:
                        layer_bit += 2 ** bit_index
                        
        layout.separator_spacer()
        
        # Snap controls are drawn in the floating 3D View controls.
        show_snap = False
        if obj is None:
            show_snap = True
        else:
            if object_mode not in {'SCULPT', 'VERTEX_PAINT', 'WEIGHT_PAINT', 'TEXTURE_PAINT',
                                   'GPENCIL_PAINT', 'GPENCIL_SCULPT', 'GPENCIL_WEIGHT'}:
                show_snap = True
            else:
                from .properties_paint_common import UnifiedPaintPanel
                paint_settings = UnifiedPaintPanel.paint_settings(context)
                
                if paint_settings:
                    brush = paint_settings.brush
                    if brush and brush.stroke_method == 'CURVE':
                        show_snap = True

        if False and show_snap:
            snap_items = bpy.types.ToolSettings.bl_rna.properties['snap_element'].enum_items
            # TODO: Display multiple icons.
            # (Currently only one of the enabled modes icons is displayed)
            icon = snap_items[tool_settings.snap_element].icon
            
            row = layout.row(align=True)
            row.prop(tool_settings, "use_snap", text="")
            
            sub = row.row(align=True)
            sub.popover(
                panel="VIEW3D_PT_snapping",
                icon=icon,
                text="",
            )
        
        # Proportional editing is drawn in the floating 3D View controls.
        if False and obj:
            gpd = context.gpencil_data
            if gpd is not None and obj.type == 'GPENCIL':
                if gpd.use_stroke_edit_mode or gpd.is_stroke_sculpt_mode:
                    row = layout.row(align=True)
                    row.prop(tool_settings, "proportional_edit", icon_only=True)

                    sub = row.row(align=True)
                    sub.active = tool_settings.proportional_edit != 'DISABLED'
                    sub.prop(tool_settings, "proportional_edit_falloff", icon_only=True)

            elif object_mode in {'EDIT', 'PARTICLE_EDIT'}:
                row = layout.row(align=True)
                row.prop(tool_settings, "proportional_edit", icon_only=True)
                sub = row.row(align=True)
                sub.active = tool_settings.proportional_edit != 'DISABLED'
                sub.prop(tool_settings, "proportional_edit_falloff", icon_only=True)

            elif object_mode == 'OBJECT':
                row = layout.row(align=True)
                row.prop(tool_settings, "use_proportional_edit_objects", icon_only=True)
                sub = row.row(align=True)
                sub.active = tool_settings.use_proportional_edit_objects
                sub.prop(tool_settings, "proportional_edit_falloff", icon_only=True)
        else:
            if context.gpencil_data and context.gpencil_data.use_stroke_edit_mode:
                row = layout.row(align=True)
                row.prop(tool_settings, "proportional_edit", icon_only=True)
                sub = row.row(align=True)
                sub.active = tool_settings.proportional_edit != 'DISABLED'
                sub.prop(tool_settings, "proportional_edit_falloff", icon_only=True)
        
        layout.separator_spacer()

        # # OpenGL render
        # row = layout.row(align=True)
        # row.operator("render.opengl", text="", icon='RENDER_STILL')
        # row.operator("render.opengl", text="", icon='RENDER_ANIMATION').animation = True

class VIEW3D_MT_editor_menus(Menu):
    bl_space_type = 'VIEW3D_MT_editor_menus'
    bl_label = ""

    def draw(self, context):
        self.draw_menus(self.layout, context)

    @staticmethod
    def draw_menus(layout, context):
        obj = context.active_object
        mode_string = context.mode
        edit_object = context.edit_object
        gp_edit = context.gpencil_data and context.gpencil_data.use_stroke_edit_mode

        layout.menu("VIEW3D_MT_view")

        # Select Menu
        if gp_edit:
            layout.menu("VIEW3D_MT_select_gpencil")
        elif mode_string in {'PAINT_WEIGHT', 'PAINT_VERTEX', 'PAINT_TEXTURE'}:
            mesh = obj.data
            if mesh.use_paint_mask:
                layout.menu("VIEW3D_MT_select_paint_mask")
            elif mesh.use_paint_mask_vertex and mode_string in {'PAINT_WEIGHT', 'PAINT_VERTEX'}:
                layout.menu("VIEW3D_MT_select_paint_mask_vertex")
        elif mode_string != 'SCULPT':
            layout.menu("VIEW3D_MT_select_%s" % mode_string.lower())

        if gp_edit:
            pass
        elif mode_string == 'OBJECT':
            layout.menu("INFO_MT_add", text="Add")
        elif mode_string == 'EDIT_MESH':
            layout.menu("INFO_MT_mesh_add", text="Add")
        elif mode_string == 'EDIT_CURVE':
            layout.menu("INFO_MT_curve_add", text="Add")
        elif mode_string == 'EDIT_SURFACE':
            layout.menu("INFO_MT_surface_add", text="Add")
        elif mode_string == 'EDIT_METABALL':
            layout.menu("INFO_MT_metaball_add", text="Add")
        elif mode_string == 'EDIT_ARMATURE':
            layout.menu("INFO_MT_edit_armature_add", text="Add")

        if gp_edit:
            layout.menu("VIEW3D_MT_edit_gpencil")
        elif edit_object:
            layout.menu("VIEW3D_MT_edit_%s" % edit_object.type.lower())
            
            # Edit Bone Name.
            if obj.type == 'ARMATURE' and obj.mode in {'EDIT', 'POSE'}:
                    bone = context.active_bone
                    if bone:
                        row = layout.row()
                        row.label(text="", icon='BONE_DATA')
                        row.prop(bone, "name", text="")
        elif obj:
            if mode_string != 'PAINT_TEXTURE':
                layout.menu("VIEW3D_MT_%s" % mode_string.lower())
                # Object name field is drawn later in VIEW3D_HT_header.draw(),
                # after the Object Mode dropdown, to keep header order fixed.

            if mode_string in {'SCULPT', 'PAINT_VERTEX', 'PAINT_WEIGHT', 'PAINT_TEXTURE'}:
                layout.menu("VIEW3D_MT_brush")
            if mode_string == 'SCULPT':
                layout.menu("VIEW3D_MT_hide_mask")
        else:
            layout.menu("VIEW3D_MT_object")


# ********** Menu **********


# ********** Utilities **********


class ShowHideMenu:
    bl_label = "Show/Hide"
    _operator_name = ""

    def draw(self, context):
        layout = self.layout

        layout.operator("%s.reveal" % self._operator_name, text="Show Hidden")
        layout.operator("%s.hide" % self._operator_name, text="Hide Selected").unselected = False
        layout.operator("%s.hide" % self._operator_name, text="Hide Unselected").unselected = True


# Standard transforms which apply to all cases
# NOTE: this doesn't seem to be able to be used directly
class VIEW3D_MT_transform_base(Menu):
    bl_label = "Transform"

    # TODO: get rid of the custom text strings?
    def draw(self, context):
        layout = self.layout

        layout.operator("transform.translate", text="Grab/Move")
        # TODO: sub-menu for grab per axis
        layout.operator("transform.rotate", text="Rotate")
        # TODO: sub-menu for rot per axis
        layout.operator("transform.resize", text="Scale")
        # TODO: sub-menu for scale per axis

        layout.separator(factor=1)

        layout.operator("transform.tosphere", text="To Sphere")
        layout.operator("transform.shear", text="Shear")
        layout.operator("transform.bend", text="Bend")
        layout.operator("transform.push_pull", text="Push/Pull")

        if context.mode != 'OBJECT':
            layout.operator("transform.vertex_warp", text="Warp")
            layout.operator("transform.vertex_random", text="Randomize")


# Generic transform menu - geometry types
class VIEW3D_MT_transform(VIEW3D_MT_transform_base):
    def draw(self, context):
        # base menu
        VIEW3D_MT_transform_base.draw(self, context)

        # generic...
        layout = self.layout
        layout.operator("transform.shrink_fatten", text="Shrink Fatten")

        layout.separator(factor=1)

        layout.operator("transform.translate", text="Move Texture Space").texture_space = True
        layout.operator("transform.resize", text="Scale Texture Space").texture_space = True


# Object-specific extensions to Transform menu
class VIEW3D_MT_transform_object(VIEW3D_MT_transform_base):
    def draw(self, context):
        layout = self.layout

        # base menu
        VIEW3D_MT_transform_base.draw(self, context)

        # object-specific option follow...
        layout.separator(factor=1)

        layout.operator("transform.translate", text="Move Texture Space").texture_space = True
        layout.operator("transform.resize", text="Scale Texture Space").texture_space = True

        layout.separator(factor=1)

        layout.operator_context = 'EXEC_REGION_WIN'
        # XXX see alignmenu() in edit.c of b2.4x to get this working
        layout.operator("transform.transform", text="Align to Transform Orientation").mode = 'ALIGN'

        layout.separator(factor=1)

        layout.operator_context = 'EXEC_AREA'

        layout.operator("object.origin_set", text="Geometry to Origin").type = 'GEOMETRY_ORIGIN'
        layout.operator("object.origin_set", text="Origin to Geometry").type = 'ORIGIN_GEOMETRY'
        layout.operator("object.origin_set", text="Origin to 3D Cursor").type = 'ORIGIN_CURSOR'
        layout.operator("object.origin_set", text="Origin to Center of Mass (Surface)").type = 'ORIGIN_CENTER_OF_MASS'
        layout.operator("object.origin_set", text="Origin to Center of Mass (Volume)").type = 'ORIGIN_CENTER_OF_VOLUME'
        layout.separator(factor=1)

        layout.operator("object.randomize_transform")
        layout.operator("object.align")


# Armature EditMode extensions to Transform menu
class VIEW3D_MT_transform_armature(VIEW3D_MT_transform_base):
    def draw(self, context):
        layout = self.layout

        # base menu
        VIEW3D_MT_transform_base.draw(self, context)

        # armature specific extensions follow...
        obj = context.object
        if obj.type == 'ARMATURE' and obj.mode in {'EDIT', 'POSE'}:
            if obj.data.draw_type == 'BBONE':
                layout.separator(factor=1)

                layout.operator("transform.transform", text="Scale BBone").mode = 'BONE_SIZE'
            elif obj.data.draw_type == 'ENVELOPE':
                layout.separator(factor=1)

                layout.operator("transform.transform", text="Scale Envelope Distance").mode = 'BONE_SIZE'
                layout.operator("transform.transform", text="Scale Radius").mode = 'BONE_ENVELOPE'

        if context.edit_object and context.edit_object.type == 'ARMATURE':
            layout.separator(factor=1)

            layout.operator("armature.align")


class VIEW3D_MT_mirror(Menu):
    bl_label = "Mirror"

    def draw(self, context):
        layout = self.layout

        layout.operator("transform.mirror", text="Interactive Mirror")

        layout.separator(factor=1)

        layout.operator_context = 'INVOKE_REGION_WIN'

        props = layout.operator("transform.mirror", text="X Global")
        props.constraint_axis = (True, False, False)
        props.constraint_orientation = 'GLOBAL'
        props = layout.operator("transform.mirror", text="Y Global")
        props.constraint_axis = (False, True, False)
        props.constraint_orientation = 'GLOBAL'
        props = layout.operator("transform.mirror", text="Z Global")
        props.constraint_axis = (False, False, True)
        props.constraint_orientation = 'GLOBAL'

        if context.edit_object:
            layout.separator(factor=1)

            props = layout.operator("transform.mirror", text="X Local")
            props.constraint_axis = (True, False, False)
            props.constraint_orientation = 'LOCAL'
            props = layout.operator("transform.mirror", text="Y Local")
            props.constraint_axis = (False, True, False)
            props.constraint_orientation = 'LOCAL'
            props = layout.operator("transform.mirror", text="Z Local")
            props.constraint_axis = (False, False, True)
            props.constraint_orientation = 'LOCAL'

            layout.operator("object.vertex_group_mirror")


class VIEW3D_MT_snap(Menu):
    bl_label = "Snap"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.snap_selected_to_grid", text="Selection to Grid")
        layout.operator("view3d.snap_selected_to_cursor", text="Selection to Cursor").use_offset = False
        layout.operator("view3d.snap_selected_to_cursor", text="Selection to Cursor (Offset)").use_offset = True
        layout.operator("view3d.snap_selected_to_active", text="Selection to Active")

        layout.separator(factor=1)

        layout.operator("view3d.snap_cursor_to_selected", text="Cursor to Selected")
        layout.operator("view3d.snap_cursor_to_center", text="Cursor to Center")
        layout.operator("view3d.snap_cursor_to_grid", text="Cursor to Grid")
        layout.operator("view3d.snap_cursor_to_active", text="Cursor to Active")


class VIEW3D_MT_uv_map(Menu):
    bl_label = "UV Mapping"

    def draw(self, context):
        layout = self.layout

        layout.operator("uv.unwrap")

        layout.operator_context = 'INVOKE_DEFAULT'
        layout.operator("uv.smart_project")
        layout.operator("uv.lightmap_pack")
        layout.operator("uv.follow_active_quads")

        layout.separator(factor=1)

        layout.operator_context = 'EXEC_REGION_WIN'
        layout.operator("uv.cube_project")
        layout.operator("uv.cylinder_project")
        layout.operator("uv.sphere_project")

        layout.separator(factor=1)

        layout.operator_context = 'INVOKE_REGION_WIN'
        layout.operator("uv.project_from_view").scale_to_bounds = False
        layout.operator("uv.project_from_view", text="Project from View (Bounds)").scale_to_bounds = True

        layout.separator(factor=1)

        layout.operator("uv.reset")


class VIEW3D_MT_edit_proportional(Menu):
    bl_label = "Proportional Editing"

    def draw(self, context):
        layout = self.layout

        layout.props_enum(context.tool_settings, "proportional_edit")

        layout.separator(factor=1)

        layout.label("Falloff:")
        layout.props_enum(context.tool_settings, "proportional_edit_falloff")


# ********** View menus **********


class VIEW3D_MT_view(Menu):
    bl_label = "View"

    def draw(self, context):
        layout = self.layout
        view = context.space_data

        layout.operator("view3d.properties", icon='MENU_PANEL')
        layout.operator("view3d.toolshelf", icon='MENU_PANEL')

        layout.separator(factor=1)

        layout.operator("view3d.view_selected", icon='ZOOM_SELECTED').use_all_regions = False
        if view.region_quadviews:
            layout.operator("view3d.view_selected", text="View Selected (Quad View)", icon='ZOOM_SELECTED').use_all_regions = True

        layout.operator("view3d.view_all", icon='ZOOM_ALL').center = False
        layout.operator("view3d.localview", text="View Global/Local", icon='WORLD')
        layout.operator("view3d.view_persportho", icon='ORTHO')

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_view_cameras", text="Cameras", icon='CAMERA_DATA')

        layout.separator(factor=1)
        layout.menu("VIEW3D_MT_view_viewpoint", icon='AXIS_TOP')
        layout.menu("VIEW3D_MT_view_navigation", icon='HAND')
        layout.menu("VIEW3D_MT_view_align", icon='LOCKVIEW_ON')

        layout.separator(factor=1)

        layout.operator_context = 'INVOKE_REGION_WIN'
        layout.menu("VIEW3D_MT_view_borders", text="View Borders", icon='BORDER_RECT')

        layout.separator(factor=1)

        layout.operator("view3d.layers", text="Show All Layers", icon='RENDERLAYERS').nr = 0

        layout.separator(factor=1)

        layout.operator("screen.animation_play", text="Playback Animation", icon='PLAY')

        layout.separator(factor=1)

        layout.operator("screen.area_dupli", icon='LINK_AREA')
        layout.operator("screen.region_quadview", icon='SPLITSCREEN')
        layout.operator("screen.screen_full_area", icon='FULLSCREEN_ENTER')
        layout.operator("screen.screen_full_area", text="Toggle Fullscreen Area", icon='FULLSCREEN').use_hide_panels = True


class VIEW3D_MT_view_cameras(Menu):
    bl_label = "Cameras"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.object_as_camera")
        layout.operator("view3d.viewnumpad", text="Active Camera").type = 'CAMERA'


class VIEW3D_MT_view_viewpoint(Menu):
    bl_label = "Viewpoint"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.viewnumpad", text="Camera").type = 'CAMERA'

        layout.separator(factor=1)

        layout.operator("view3d.viewnumpad", text="Top").type = 'TOP'
        layout.operator("view3d.viewnumpad", text="Bottom").type = 'BOTTOM'

        layout.separator(factor=1)

        layout.operator("view3d.viewnumpad", text="Front").type = 'FRONT'
        layout.operator("view3d.viewnumpad", text="Back").type = 'BACK'

        layout.separator(factor=1)

        layout.operator("view3d.viewnumpad", text="Right").type = 'RIGHT'
        layout.operator("view3d.viewnumpad", text="Left").type = 'LEFT'


class VIEW3D_MT_view_navigation(Menu):
    bl_label = "Navigation"

    def draw(self, context):
        from math import pi
        layout = self.layout

        layout.operator_enum("view3d.view_orbit", "type")
        props = layout.operator("view3d.view_orbit", "Orbit Opposite")
        props.type = 'ORBITRIGHT'
        props.angle = pi

        layout.separator(factor=1)

        layout.operator("view3d.view_roll", text="Roll Left").type = 'LEFT'
        layout.operator("view3d.view_roll", text="Roll Right").type = 'RIGHT'

        layout.separator(factor=1)

        layout.operator_enum("view3d.view_pan", "type")

        layout.separator(factor=1)

        layout.operator("view3d.zoom", text="Zoom In").delta = 1
        layout.operator("view3d.zoom", text="Zoom Out").delta = -1
        layout.operator("view3d.zoom_border", text="Zoom Border...")
        layout.operator("view3d.zoom_camera_1_to_1", text="Zoom Camera 1:1")

        layout.separator(factor=1)

        layout.operator("view3d.fly")
        layout.operator("view3d.walk")


class VIEW3D_MT_view_align(Menu):
    bl_label = "Align View"

    def draw(self, context):
        layout = self.layout

        layout.menu("VIEW3D_MT_view_align_selected")

        layout.separator(factor=1)

        layout.operator("view3d.view_all", text="Center Cursor and View All").center = True
        layout.operator("view3d.camera_to_view", text="Align Active Camera to View")
        layout.operator("view3d.camera_to_view_selected", text="Align Active Camera to Selected")
        layout.operator("view3d.view_center_cursor")

        layout.separator(factor=1)

        layout.operator("view3d.view_lock_to_active")
        layout.operator("view3d.view_lock_clear")


class VIEW3D_MT_view_align_selected(Menu):
    bl_label = "Align View to Active"

    def draw(self, context):
        layout = self.layout

        props = layout.operator("view3d.viewnumpad", text="Top")
        props.align_active = True
        props.type = 'TOP'

        props = layout.operator("view3d.viewnumpad", text="Bottom")
        props.align_active = True
        props.type = 'BOTTOM'

        props = layout.operator("view3d.viewnumpad", text="Front")
        props.align_active = True
        props.type = 'FRONT'

        props = layout.operator("view3d.viewnumpad", text="Back")
        props.align_active = True
        props.type = 'BACK'

        props = layout.operator("view3d.viewnumpad", text="Right")
        props.align_active = True
        props.type = 'RIGHT'

        props = layout.operator("view3d.viewnumpad", text="Left")
        props.align_active = True
        props.type = 'LEFT'


class VIEW3D_MT_view_borders(Menu):
    bl_label = "View Borders"

    def draw(self, context):
        layout = self.layout
        layout.operator("view3d.clip_border", text="Clipping Border...")
        layout.operator("view3d.render_border", text="Render Border...").camera_only = False

        layout.separator(factor=1)

        layout.operator("view3d.clear_render_border")


# ********** Select menus, suffix from context.mode **********

class VIEW3D_MT_select_object_more_less(Menu):
    bl_label = "Select More/Less"

    def draw(self, context):
        layout = self.layout

        layout = self.layout

        layout.operator("object.select_more", text="More")
        layout.operator("object.select_less", text="Less")

        layout.separator(factor=1)

        props = layout.operator("object.select_hierarchy", text="Parent")
        props.extend = False
        props.direction = 'PARENT'

        props = layout.operator("object.select_hierarchy", text="Child")
        props.extend = False
        props.direction = 'CHILD'

        layout.separator(factor=1)

        props = layout.operator("object.select_hierarchy", text="Extend Parent")
        props.extend = True
        props.direction = 'PARENT'

        props = layout.operator("object.select_hierarchy", text="Extend Child")
        props.extend = True
        props.direction = 'CHILD'


class VIEW3D_MT_select_object(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border", icon='BORDER_RECT')
        layout.operator("view3d.select_circle", icon='MESH_CIRCLE')

        layout.separator(factor=1)

        layout.operator("object.select_all", icon='RESTRICT_SELECT_OFF').action = 'TOGGLE'
        layout.operator("object.select_all", text="Inverse", icon='ARROW_LEFTRIGHT').action = 'INVERT'

        layout.separator(factor=1)

        layout.operator("object.select_random", text="Random", icon='RNDCURVE')
        layout.operator("object.select_mirror", text="Mirror", icon='MOD_MIRROR')
        layout.operator("object.select_by_layer", text="Select All by Layer", icon='RENDERLAYERS')
        layout.operator_menu_enum("object.select_by_type", "type", text="Select All by Type...", icon='OBJECT_DATA')
        layout.operator("object.select_camera", text="Select Camera", icon='CAMERA_DATA')

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_select_object_more_less", icon='ZOOMIN')

        layout.separator(factor=1)

        layout.operator_menu_enum("object.select_grouped", "type", text="Grouped", icon='GROUP')
        layout.operator_menu_enum("object.select_linked", "type", text="Linked", icon='LINKED')
        layout.operator("object.select_pattern", text="Select Pattern...", icon='SORTALPHA')


class VIEW3D_MT_select_pose_more_less(Menu):
    bl_label = "Select More/Less"

    def draw(self, context):
        layout = self.layout

        layout = self.layout

        props = layout.operator("pose.select_hierarchy", text="Parent")
        props.extend = False
        props.direction = 'PARENT'

        props = layout.operator("pose.select_hierarchy", text="Child")
        props.extend = False
        props.direction = 'CHILD'

        layout.separator(factor=1)

        props = layout.operator("pose.select_hierarchy", text="Extend Parent")
        props.extend = True
        props.direction = 'PARENT'

        props = layout.operator("pose.select_hierarchy", text="Extend Child")
        props.extend = True
        props.direction = 'CHILD'


class VIEW3D_MT_select_pose(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border")
        layout.operator("view3d.select_circle")

        layout.separator(factor=1)

        layout.operator("pose.select_all").action = 'TOGGLE'
        layout.operator("pose.select_all", text="Inverse").action = 'INVERT'
        layout.operator("pose.select_mirror", text="Flip Active")

        layout.separator(factor=1)

        layout.operator("pose.select_constraint_target", text="Constraint Target")
        layout.operator("pose.select_linked", text="Linked")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_select_pose_more_less")

        layout.separator(factor=1)

        layout.operator_menu_enum("pose.select_grouped", "type", text="Grouped")
        layout.operator("object.select_pattern", text="Select Pattern...")


class VIEW3D_MT_select_particle(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border")
        layout.operator("view3d.select_circle")

        layout.separator(factor=1)

        layout.operator("particle.select_all").action = 'TOGGLE'
        layout.operator("particle.select_linked")
        layout.operator("particle.select_all", text="Inverse").action = 'INVERT'

        layout.separator(factor=1)

        layout.operator("particle.select_more")
        layout.operator("particle.select_less")

        layout.separator(factor=1)

        layout.operator("particle.select_random")

        layout.separator(factor=1)

        layout.operator("particle.select_roots", text="Roots")
        layout.operator("particle.select_tips", text="Tips")


class VIEW3D_MT_edit_mesh_select_similar(Menu):
    bl_label = "Select Similar"

    def draw(self, context):
        layout = self.layout

        layout.operator_enum("mesh.select_similar", "type")

        layout.separator(factor=1)

        layout.operator("mesh.select_similar_region", text="Face Regions")


class VIEW3D_MT_edit_mesh_select_by_trait(Menu):
    bl_label = "Select All by Trait"

    def draw(self, context):
        layout = self.layout
        if context.scene.tool_settings.mesh_select_mode[2] is False:
            layout.operator("mesh.select_non_manifold", text="Non Manifold")
        layout.operator("mesh.select_loose", text="Loose Geometry")
        layout.operator("mesh.select_interior_faces", text="Interior Faces")
        layout.operator("mesh.select_face_by_sides", text="Faces by Sides")

        layout.separator(factor=1)

        layout.operator("mesh.select_ungrouped", text="Ungrouped Verts")


class VIEW3D_MT_edit_mesh_select_more_less(Menu):
    bl_label = "Select More/Less"

    def draw(self, context):
        layout = self.layout

        layout.operator("mesh.select_more", text="More")
        layout.operator("mesh.select_less", text="Less")

        layout.separator(factor=1)

        layout.operator("mesh.select_next_item", text="Next Active")
        layout.operator("mesh.select_prev_item", text="Previous Active")


class VIEW3D_MT_edit_mesh_select_linked(Menu):
    bl_label = "Select Linked"

    def draw(self, context):
        layout = self.layout

        layout.operator("mesh.select_linked", text="Linked")
        layout.operator("mesh.shortest_path_select", text="Shortest Path")
        layout.operator("mesh.faces_select_linked_flat", text="Linked Flat Faces")


class VIEW3D_MT_edit_mesh_select_loops(Menu):
    bl_label = "Select Loops"

    def draw(self, context):
        layout = self.layout

        layout.operator("mesh.loop_multi_select", text="Edge Loops").ring = False
        layout.operator("mesh.loop_multi_select", text="Edge Rings").ring = True

        layout.separator(factor=1)

        layout.operator("mesh.loop_to_region")
        layout.operator("mesh.region_to_loop")


class VIEW3D_MT_select_edit_mesh(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border")
        layout.operator("view3d.select_circle")

        layout.separator(factor=1)

        # primitive
        layout.operator("mesh.select_all").action = 'TOGGLE'
        layout.operator("mesh.select_all", text="Inverse").action = 'INVERT'

        layout.separator(factor=1)

        # numeric
        layout.operator("mesh.select_random", text="Random")
        layout.operator("mesh.select_nth")

        layout.separator(factor=1)

        # geometric
        layout.operator("mesh.edges_select_sharp", text="Sharp Edges")

        layout.separator(factor=1)

        # other ...
        layout.menu("VIEW3D_MT_edit_mesh_select_similar")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_mesh_select_by_trait")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_mesh_select_more_less")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_mesh_select_loops")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_mesh_select_linked")

        layout.separator(factor=1)

        layout.operator("mesh.select_axis", text="Side of Active")
        layout.operator("mesh.select_mirror", text="Mirror")


class VIEW3D_MT_select_edit_curve(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border")
        layout.operator("view3d.select_circle")

        layout.separator(factor=1)

        layout.operator("curve.select_all").action = 'TOGGLE'
        layout.operator("curve.select_all", text="Inverse").action = 'INVERT'

        layout.separator(factor=1)

        layout.operator("curve.select_random")
        layout.operator("curve.select_nth")
        layout.operator("curve.select_linked", text="Select Linked")
        layout.operator("curve.select_similar", text="Select Similar")

        layout.separator(factor=1)

        layout.operator("curve.de_select_first")
        layout.operator("curve.de_select_last")
        layout.operator("curve.select_next")
        layout.operator("curve.select_previous")

        layout.separator(factor=1)

        layout.operator("curve.select_more")
        layout.operator("curve.select_less")


class VIEW3D_MT_select_edit_surface(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border")
        layout.operator("view3d.select_circle")

        layout.separator(factor=1)

        layout.operator("curve.select_all").action = 'TOGGLE'
        layout.operator("curve.select_all", text="Inverse").action = 'INVERT'

        layout.separator(factor=1)

        layout.operator("curve.select_random")
        layout.operator("curve.select_nth")
        layout.operator("curve.select_linked", text="Select Linked")
        layout.operator("curve.select_similar", text="Select Similar")

        layout.separator(factor=1)

        layout.operator("curve.select_row")

        layout.separator(factor=1)

        layout.operator("curve.select_more")
        layout.operator("curve.select_less")


class VIEW3D_MT_select_edit_text(Menu):
    # intentional name mismatch
    # select menu for 3d-text doesn't make sense
    bl_label = "Edit"

    def draw(self, context):
        layout = self.layout

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.operator("font.text_paste", text="Paste")
        layout.operator("font.text_cut", text="Cut")
        layout.operator("font.text_copy", text="Copy")

        layout.separator(factor=1)

        layout.operator("font.text_paste_from_file")

        layout.separator(factor=1)

        layout.operator("font.select_all")


class VIEW3D_MT_select_edit_metaball(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border")
        layout.operator("view3d.select_circle")

        layout.separator(factor=1)

        layout.operator("mball.select_all").action = 'TOGGLE'
        layout.operator("mball.select_all", text="Inverse").action = 'INVERT'

        layout.separator(factor=1)

        layout.operator("mball.select_random_metaelems")

        layout.separator(factor=1)

        layout.operator_menu_enum("mball.select_similar", "type", text="Similar")


class VIEW3D_MT_select_edit_lattice(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border")
        layout.operator("view3d.select_circle")

        layout.separator(factor=1)

        layout.operator("lattice.select_all").action = 'TOGGLE'
        layout.operator("lattice.select_all", text="Inverse").action = 'INVERT'

        layout.separator(factor=1)

        layout.operator("lattice.select_mirror")
        layout.operator("lattice.select_random")

        layout.separator(factor=1)

        layout.operator("lattice.select_ungrouped", text="Ungrouped Verts")


class VIEW3D_MT_select_edit_armature(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border")
        layout.operator("view3d.select_circle")

        layout.separator(factor=1)

        layout.operator("armature.select_all").action = 'TOGGLE'
        layout.operator("armature.select_all", text="Inverse").action = 'INVERT'
        layout.operator("armature.select_mirror", text="Mirror").extend = False

        layout.separator(factor=1)

        layout.operator("armature.select_more", text="More")
        layout.operator("armature.select_less", text="Less")

        layout.separator(factor=1)

        props = layout.operator("armature.select_hierarchy", text="Parent")
        props.extend = False
        props.direction = 'PARENT'

        props = layout.operator("armature.select_hierarchy", text="Child")
        props.extend = False
        props.direction = 'CHILD'

        layout.separator(factor=1)

        props = layout.operator("armature.select_hierarchy", text="Extend Parent")
        props.extend = True
        props.direction = 'PARENT'

        props = layout.operator("armature.select_hierarchy", text="Extend Child")
        props.extend = True
        props.direction = 'CHILD'

        layout.operator_menu_enum("armature.select_similar", "type", text="Similar")
        layout.operator("object.select_pattern", text="Select Pattern...")


class VIEW3D_MT_select_gpencil(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("gpencil.select_border")
        layout.operator("gpencil.select_circle")

        layout.separator(factor=1)

        layout.operator("gpencil.select_all", text="(De)select All").action = 'TOGGLE'
        layout.operator("gpencil.select_all", text="Inverse").action = 'INVERT'

        layout.separator(factor=1)

        layout.operator("gpencil.select_linked", text="Linked")
        layout.operator_menu_enum("gpencil.select_grouped", "type", text="Grouped")

        layout.separator(factor=1)

        layout.operator("gpencil.select_first")
        layout.operator("gpencil.select_last")

        layout.separator(factor=1)

        layout.operator("gpencil.select_more")
        layout.operator("gpencil.select_less")


class VIEW3D_MT_select_paint_mask(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border")
        layout.operator("view3d.select_circle")

        layout.separator(factor=1)

        layout.operator("paint.face_select_all").action = 'TOGGLE'
        layout.operator("paint.face_select_all", text="Inverse").action = 'INVERT'

        layout.separator(factor=1)

        layout.operator("paint.face_select_linked", text="Linked")


class VIEW3D_MT_select_paint_mask_vertex(Menu):
    bl_label = "Select"

    def draw(self, context):
        layout = self.layout

        layout.operator("view3d.select_border")
        layout.operator("view3d.select_circle")

        layout.separator(factor=1)

        layout.operator("paint.vert_select_all").action = 'TOGGLE'
        layout.operator("paint.vert_select_all", text="Inverse").action = 'INVERT'

        layout.separator(factor=1)

        layout.operator("paint.vert_select_ungrouped", text="Ungrouped Verts")


class VIEW3D_MT_angle_control(Menu):
    bl_label = "Angle Control"

    @classmethod
    def poll(cls, context):
        settings = UnifiedPaintPanel.paint_settings(context)
        if not settings:
            return False

        brush = settings.brush
        tex_slot = brush.texture_slot

        return tex_slot.has_texture_angle and tex_slot.has_texture_angle_source

    def draw(self, context):
        layout = self.layout

        settings = UnifiedPaintPanel.paint_settings(context)
        brush = settings.brush

        sculpt = (context.sculpt_object is not None)

        tex_slot = brush.texture_slot

        layout.prop(tex_slot, "use_rake", text="Rake")

        if brush.brush_capabilities.has_random_texture_angle and tex_slot.has_random_texture_angle:
            if sculpt:
                if brush.sculpt_capabilities.has_random_texture_angle:
                    layout.prop(tex_slot, "use_random", text="Random")
            else:
                layout.prop(tex_slot, "use_random", text="Random")


# XXX: INFO_MT_ names used to keep backwards compatibility (Add-ons etc. that hook into the menu)
class INFO_MT_mesh_add(Menu):
    bl_idname = "INFO_MT_mesh_add"
    bl_label = "Mesh"

    def draw(self, context):
        from .space_view3d_toolbar import VIEW3D_PT_tools_add_object

        layout = self.layout

        layout.operator_context = 'INVOKE_REGION_WIN'

        VIEW3D_PT_tools_add_object.draw_add_mesh(layout)


class INFO_MT_curve_add(Menu):
    bl_idname = "INFO_MT_curve_add"
    bl_label = "Curve"

    def draw(self, context):
        from .space_view3d_toolbar import VIEW3D_PT_tools_add_object
        layout = self.layout

        layout.operator_context = 'INVOKE_REGION_WIN'

        VIEW3D_PT_tools_add_object.draw_add_curve(layout)


class INFO_MT_surface_add(Menu):
    bl_idname = "INFO_MT_surface_add"
    bl_label = "Surface"

    def draw(self, context):
        from .space_view3d_toolbar import VIEW3D_PT_tools_add_object
        layout = self.layout

        layout.operator_context = 'INVOKE_REGION_WIN'

        VIEW3D_PT_tools_add_object.draw_add_surface(layout)


class INFO_MT_metaball_add(Menu):
    bl_idname = "INFO_MT_metaball_add"
    bl_label = "Metaball"

    def draw(self, context):
        layout = self.layout

        layout.operator_context = 'INVOKE_REGION_WIN'
        layout.operator_enum("object.metaball_add", "type")


class INFO_MT_edit_curve_add(Menu):
    bl_idname = "INFO_MT_edit_curve_add"
    bl_label = "Add"

    def draw(self, context):
        is_surf = context.active_object.type == 'SURFACE'

        layout = self.layout
        layout.operator_context = 'EXEC_REGION_WIN'

        if is_surf:
            INFO_MT_surface_add.draw(self, context)
        else:
            INFO_MT_curve_add.draw(self, context)


class INFO_MT_edit_armature_add(Menu):
    bl_idname = "INFO_MT_edit_armature_add"
    bl_label = "Armature"

    def draw(self, context):
        layout = self.layout

        layout.operator_context = 'EXEC_REGION_WIN'
        layout.operator("armature.bone_primitive_add", text="Single Bone", icon='BONE_DATA')


class INFO_MT_armature_add(Menu):
    bl_idname = "INFO_MT_armature_add"
    bl_label = "Armature"

    def draw(self, context):
        layout = self.layout

        layout.operator_context = 'EXEC_REGION_WIN'
        layout.operator("object.armature_add", text="Single Bone", icon='BONE_DATA')


class INFO_MT_lamp_add(Menu):
    bl_idname = "INFO_MT_lamp_add"
    bl_label = "Lamp"

    def draw(self, context):
        layout = self.layout

        layout.operator_context = 'INVOKE_REGION_WIN'
        layout.operator_enum("object.lamp_add", "type")
        layout.separator()
        layout.operator("object.fake_lamp_gpu_add", text="Fake (GPU Particle)", icon='PARTICLES')


class INFO_MT_camera_add(Menu):
    bl_idname = "INFO_MT_camera_add"
    bl_label = "Camera"

    def draw(self, context):
        layout = self.layout
        layout.operator_context = 'EXEC_REGION_WIN'
        layout.operator("object.camera_add", text="Camera", icon='OUTLINER_OB_CAMERA')


class INFO_MT_game_force_field_add(Menu):
    # Only the field types the game engine simulates (KX_Scene::UpdateGameFields).
    bl_idname = "INFO_MT_game_force_field_add"
    bl_label = "Force Field"

    def draw(self, context):
        layout = self.layout
        layout.operator_context = 'EXEC_REGION_WIN'
        for ident, label, icon in (
                ('FORCE', "Force", 'FORCE_FORCE'),
                ('WIND', "Wind", 'FORCE_WIND'),
                ('VORTEX', "Vortex", 'FORCE_VORTEX'),
                ('TURBULENCE', "Turbulence", 'FORCE_TURBULENCE'),
        ):
            layout.operator("object.effector_add", text=label, icon=icon).type = ident


class INFO_MT_game_constraints_add(Menu):
    bl_idname = "INFO_MT_game_constraints_add"
    bl_label = "Constraints"

    def draw(self, context):
        layout = self.layout
        layout.operator_context = 'EXEC_REGION_WIN'
        for preset, label, description in (
                ('HINGE', "Hinge", ""),
                ('LIMITED_HINGE', "Limited Hinge (6DOF)", ""),
                ('SLIDER', "Slider (6DOF)", ""),
                ('BALL', "Ball Socket", ""),
                ('CONE_TWIST', "Cone Twist (6DOF)", "")):
            operator = layout.operator("object.game_constraint_preset_add", text=label, icon='CONSTRAINT')
            operator.preset = preset
        layout.separator()
        layout.operator("object.rigid_body_joint_component_add", text="Rigid Body Joint Component", icon='SCRIPT')


class INFO_MT_add(Menu):
    bl_label = "Add"

    def draw(self, context):
        rd = context.scene.render.engine
        layout = self.layout

        # note, don't use 'EXEC_SCREEN' or operators won't get the 'v3d' context.

        # Note: was EXEC_AREA, but this context does not have the 'rv3d', which prevents
        #       "align_view" to work on first call (see [#32719]).
        layout.operator_context = 'EXEC_REGION_WIN'

        # layout.operator_menu_enum("object.mesh_add", "type", text="Mesh", icon='OUTLINER_OB_MESH')
        layout.menu("INFO_MT_mesh_add", icon='OUTLINER_OB_MESH')
        if context.scene.render.engine == 'BLENDER_GAME':
            layout.operator("object.water_add", icon='MOD_WAVE')

        # layout.operator_menu_enum("object.curve_add", "type", text="Curve", icon='OUTLINER_OB_CURVE')
        layout.menu("INFO_MT_curve_add", icon='OUTLINER_OB_CURVE')
        # layout.operator_menu_enum("object.surface_add", "type", text="Surface", icon='OUTLINER_OB_SURFACE')
        layout.menu("INFO_MT_surface_add", icon='OUTLINER_OB_SURFACE')
        layout.menu("INFO_MT_metaball_add", text="Metaball", icon='OUTLINER_OB_META')
        layout.operator("object.text_add", text="Text", icon='OUTLINER_OB_FONT')
        layout.separator(factor=1)

        layout.menu("INFO_MT_armature_add", icon='OUTLINER_OB_ARMATURE')
        layout.operator("object.add", text="Lattice", icon='OUTLINER_OB_LATTICE').type = 'LATTICE'
        layout.operator_menu_enum("object.empty_add", "type", text="Empty", icon='OUTLINER_OB_EMPTY')
        layout.separator(factor=1)

        layout.operator("object.speaker_add", text="Speaker", icon='OUTLINER_OB_SPEAKER')
        layout.operator_menu_enum("object.reverb_area_add", "preset", text="Reverb Area", icon='SOUND')
        layout.menu("INFO_MT_game_constraints_add", text="Constraints", icon='CONSTRAINT')
        if hasattr(bpy.types, "INFO_MT_fog_add"):
            layout.menu("INFO_MT_fog_add", text="Fog", icon='MOD_SMOKE')
        layout.separator(factor=1)

        if INFO_MT_camera_add.is_extended():
            layout.menu("INFO_MT_camera_add", icon='OUTLINER_OB_CAMERA')
        else:
            INFO_MT_camera_add.draw(self, context)

        layout.menu("INFO_MT_lamp_add", icon='OUTLINER_OB_LAMP')
        if rd == "BLENDER_GAME" and hasattr(bpy.types, "OBJECT_OT_probe_volume_add"):
            layout.operator("object.probe_volume_add", text="Light Probe Volume", icon='MESH_GRID')
        layout.separator(factor=1)

        if rd != "BLENDER_GAME":
            layout.operator_menu_enum("object.effector_add", "type", text="Force Field", icon='OUTLINER_OB_FORCE_FIELD')
        else:
            layout.menu("INFO_MT_game_force_field_add", icon='OUTLINER_OB_FORCE_FIELD')
        layout.separator(factor=1)

        if len(bpy.data.groups) > 10:
            layout.operator_context = 'INVOKE_REGION_WIN'
            layout.operator("object.group_instance_add", text="Group Instance...", icon='OUTLINER_OB_GROUP_INSTANCE')
        else:
            layout.operator_menu_enum(
                "object.group_instance_add",
                "group",
                text="Group Instance",
                icon='OUTLINER_OB_GROUP_INSTANCE',
            )


class VIEW3D_MT_undo_redo(Menu):
    bl_label = "Undo/Redo"
    _operator_name = ""

    def draw(self, context):
        layout = self.layout

        layout.operator("ed.undo")
        layout.operator("ed.redo")

        layout.separator(factor=1)

        layout.operator("ed.undo_history")


class VIEW3D_MT_object_relations(Menu):
    bl_label = "Relations"

    def draw(self, context):
        layout = self.layout

        layout.operator("object.proxy_make", text="Make Proxy...")

        layout.operator("object.make_dupli_face")

        layout.separator(factor=1)

        layout.operator_menu_enum("object.make_local", "type", text="Make Local...")
        layout.menu("VIEW3D_MT_make_single_user")

        layout.separator(factor=1)

        layout.operator("object.data_transfer")
        layout.operator("object.datalayout_transfer")


class VIEW3D_MT_object(Menu):
    bl_context = "objectmode"
    bl_label = "Object"

    def draw(self, context):
        layout = self.layout
        view = context.space_data
        is_local_view = (view.local_view is not None)

        layout.menu("VIEW3D_MT_undo_redo", icon='LOOP_BACK')

        layout.separator(factor=1)

        layout.operator("object.delete", text="Delete...", icon='X').use_global = False

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_transform_object", icon='MANIPUL')
        layout.menu("VIEW3D_MT_mirror", icon='MOD_MIRROR')
        layout.menu("VIEW3D_MT_object_clear", icon='PANEL_CLOSE')
        layout.menu("VIEW3D_MT_object_apply", icon='FILE_TICK')

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_object_parent", icon='CONSTRAINT')
        layout.menu("VIEW3D_MT_object_group", icon='GROUP')
        layout.menu("VIEW3D_MT_snap", icon='SNAP_ON')

        layout.separator(factor=1)

        layout.operator("object.duplicate_move", icon='MOD_ARRAY')
        layout.operator("object.duplicate_move_linked", icon='LINKED')
        layout.operator("object.join", icon='AUTOMERGE_ON')
        if is_local_view:
            layout.operator_context = 'EXEC_REGION_WIN'
            layout.operator("object.move_to_layer", text="Move out of Local View", icon='RENDERLAYERS')
            layout.operator_context = 'INVOKE_REGION_WIN'
        else:
            layout.operator("object.move_to_layer", text="Move to Layer...", icon='RENDERLAYERS')

        layout.separator(factor=1)
        layout.menu("VIEW3D_MT_make_links", text="Make Links...", icon='LINK_BLEND')
        layout.menu("VIEW3D_MT_object_relations", icon='OOPS')
        layout.menu("VIEW3D_MT_object_constraints", icon='CONSTRAINT_DATA')
        layout.menu("VIEW3D_MT_object_track", icon='CAMERA_DATA')

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_object_animation", icon='ANIM')

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_object_quick_effects", icon='MOD_PARTICLES')

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_object_game", icon='GAME')

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_object_showhide", icon='RESTRICT_VIEW_OFF')

        layout.operator_menu_enum("object.convert", "target", icon='FILE_REFRESH')


class VIEW3D_MT_object_animation(Menu):
    bl_label = "Animation"

    def draw(self, context):
        layout = self.layout

        layout.operator("anim.keyframe_insert_menu", text="Insert Keyframe...")
        layout.operator("anim.keyframe_delete_v3d", text="Delete Keyframes...")
        layout.operator("anim.keyframe_clear_v3d", text="Clear Keyframes...")
        layout.operator("anim.keying_set_active_set", text="Change Keying Set...")

        layout.separator(factor=1)

        layout.operator("nla.bake", text="Bake Action...")


class VIEW3D_MT_object_clear(Menu):
    bl_label = "Clear"

    def draw(self, context):
        layout = self.layout

        layout.operator("object.location_clear", text="Location").clear_delta = False
        layout.operator("object.rotation_clear", text="Rotation").clear_delta = False
        layout.operator("object.scale_clear", text="Scale").clear_delta = False

        layout.separator(factor=1)

        layout.operator("object.origin_clear", text="Origin")


class VIEW3D_MT_object_specials(Menu):
    bl_label = "Specials"

    @classmethod
    def poll(cls, context):
        # add more special types
        return context.object

    def draw(self, context):
        layout = self.layout

        scene = context.scene
        obj = context.object

        if obj.type == 'CAMERA':
            layout.operator_context = 'INVOKE_REGION_WIN'

            if obj.data.type == 'PERSP':
                props = layout.operator("wm.context_modal_mouse", text="Camera Lens Angle")
                props.data_path_iter = "selected_editable_objects"
                props.data_path_item = "data.lens"
                props.input_scale = 0.1
                if obj.data.lens_unit == 'MILLIMETERS':
                    props.header_text = "Camera Lens Angle: %.1fmm"
                else:
                    props.header_text = "Camera Lens Angle: %.1f\u00B0"

            else:
                props = layout.operator("wm.context_modal_mouse", text="Camera Lens Scale")
                props.data_path_iter = "selected_editable_objects"
                props.data_path_item = "data.ortho_scale"
                props.input_scale = 0.01
                props.header_text = "Camera Lens Scale: %.3f"

            if not obj.data.dof_object:
                view = context.space_data
                if view and view.camera == obj and view.region_3d.view_perspective == 'CAMERA':
                    props = layout.operator("ui.eyedropper_depth", text="DOF Distance (Pick)")
                else:
                    props = layout.operator("wm.context_modal_mouse", text="DOF Distance")
                    props.data_path_iter = "selected_editable_objects"
                    props.data_path_item = "data.dof_distance"
                    props.input_scale = 0.02
                    props.header_text = "DOF Distance: %.3f"
                del view

        if obj.type in {'CURVE', 'FONT'}:
            layout.operator_context = 'INVOKE_REGION_WIN'

            props = layout.operator("wm.context_modal_mouse", text="Extrude Size")
            props.data_path_iter = "selected_editable_objects"
            props.data_path_item = "data.extrude"
            props.input_scale = 0.01
            props.header_text = "Extrude Size: %.3f"

            props = layout.operator("wm.context_modal_mouse", text="Width Size")
            props.data_path_iter = "selected_editable_objects"
            props.data_path_item = "data.offset"
            props.input_scale = 0.01
            props.header_text = "Width Size: %.3f"

        if obj.type == 'EMPTY':
            layout.operator_context = 'INVOKE_REGION_WIN'

            props = layout.operator("wm.context_modal_mouse", text="Empty Draw Size")
            props.data_path_iter = "selected_editable_objects"
            props.data_path_item = "empty_draw_size"
            props.input_scale = 0.01
            props.header_text = "Empty Draw Size: %.3f"

        if obj.type == 'LAMP':
            lamp = obj.data

            layout.operator_context = 'INVOKE_REGION_WIN'

            if scene.render.use_shading_nodes:
                emission_node = None
                if lamp.node_tree:
                    for node in lamp.node_tree.nodes:
                        if getattr(node, "type", None) == 'EMISSION':
                            emission_node = node
                            break

                if emission_node is not None:
                    props = layout.operator("wm.context_modal_mouse", text="Strength")
                    props.data_path_iter = "selected_editable_objects"
                    props.data_path_item = "data.node_tree" \
                                           ".nodes[\"" + emission_node.name + "\"]" \
                                           ".inputs[\"Strength\"].default_value"
                    props.header_text = "Lamp Strength: %.3f"
                    props.input_scale = 0.1

                if lamp.type == 'AREA':
                    props = layout.operator("wm.context_modal_mouse", text="Size X")
                    props.data_path_iter = "selected_editable_objects"
                    props.data_path_item = "data.size"
                    props.header_text = "Lamp Size X: %.3f"

                    if lamp.shape == 'RECTANGLE':
                        props = layout.operator("wm.context_modal_mouse", text="Size Y")
                        props.data_path_iter = "selected_editable_objects"
                        props.data_path_item = "data.size_y"
                        props.header_text = "Lamp Size Y: %.3f"

                elif lamp.type in {'SPOT', 'POINT', 'SUN'}:
                    props = layout.operator("wm.context_modal_mouse", text="Size")
                    props.data_path_iter = "selected_editable_objects"
                    props.data_path_item = "data.shadow_soft_size"
                    props.header_text = "Lamp Size: %.3f"
            else:
                props = layout.operator("wm.context_modal_mouse", text="Energy")
                props.data_path_iter = "selected_editable_objects"
                props.data_path_item = "data.energy"
                props.header_text = "Lamp Energy: %.3f"

                if lamp.type in {'SPOT', 'AREA', 'POINT'}:
                    props = layout.operator("wm.context_modal_mouse", text="Falloff Distance")
                    props.data_path_iter = "selected_editable_objects"
                    props.data_path_item = "data.distance"
                    props.input_scale = 0.1
                    props.header_text = "Lamp Falloff Distance: %.1f"

            if lamp.type == 'SPOT':
                layout.separator(factor=1)
                props = layout.operator("wm.context_modal_mouse", text="Spot Size")
                props.data_path_iter = "selected_editable_objects"
                props.data_path_item = "data.spot_size"
                props.input_scale = 0.01
                props.header_text = "Spot Size: %.2f"

                props = layout.operator("wm.context_modal_mouse", text="Spot Blend")
                props.data_path_iter = "selected_editable_objects"
                props.data_path_item = "data.spot_blend"
                props.input_scale = -0.01
                props.header_text = "Spot Blend: %.2f"

                if not scene.render.use_shading_nodes:
                    props = layout.operator("wm.context_modal_mouse", text="Clip Start")
                    props.data_path_iter = "selected_editable_objects"
                    props.data_path_item = "data.shadow_buffer_clip_start"
                    props.input_scale = 0.05
                    props.header_text = "Clip Start: %.2f"

                    props = layout.operator("wm.context_modal_mouse", text="Clip End")
                    props.data_path_iter = "selected_editable_objects"
                    props.data_path_item = "data.shadow_buffer_clip_end"
                    props.input_scale = 0.05
                    props.header_text = "Clip End: %.2f"

        layout.separator(factor=1)

        props = layout.operator("object.isolate_type_render")
        props = layout.operator("object.hide_render_clear_all")


class VIEW3D_MT_object_apply(Menu):
    bl_label = "Apply"

    def draw(self, context):
        layout = self.layout

        props = layout.operator("object.transform_apply", text="Location", text_ctxt=i18n_contexts.default)
        props.location, props.rotation, props.scale = True, False, False

        props = layout.operator("object.transform_apply", text="Rotation", text_ctxt=i18n_contexts.default)
        props.location, props.rotation, props.scale = False, True, False

        props = layout.operator("object.transform_apply", text="Scale", text_ctxt=i18n_contexts.default)
        props.location, props.rotation, props.scale = False, False, True
        props = layout.operator("object.transform_apply", text="Rotation & Scale", text_ctxt=i18n_contexts.default)
        props.location, props.rotation, props.scale = False, True, True

        layout.separator(factor=1)

        layout.operator(
            "object.transforms_to_deltas",
            text="Location to Deltas",
            text_ctxt=i18n_contexts.default,
        ).mode = 'LOC'
        layout.operator(
            "object.transforms_to_deltas",
            text="Rotation to Deltas",
            text_ctxt=i18n_contexts.default,
        ).mode = 'ROT'
        layout.operator(
            "object.transforms_to_deltas",
            text="Scale to Deltas",
            text_ctxt=i18n_contexts.default,
        ).mode = 'SCALE'

        layout.operator(
            "object.transforms_to_deltas",
            text="All Transforms to Deltas",
            text_ctxt=i18n_contexts.default,
        ).mode = 'ALL'
        layout.operator("object.anim_transforms_to_deltas")

        layout.separator(factor=1)

        layout.operator(
            "object.visual_transform_apply",
            text="Visual Transform",
            text_ctxt=i18n_contexts.default,
        )
        layout.operator(
            "object.convert",
            text="Visual Geometry to Mesh",
            text_ctxt=i18n_contexts.default,
        ).target = 'MESH'
        layout.operator("object.duplicates_make_real")


class VIEW3D_MT_object_parent(Menu):
    bl_label = "Parent"

    def draw(self, context):
        layout = self.layout

        layout.operator_enum("object.parent_set", "type")

        layout.separator(factor=1)

        layout.operator_enum("object.parent_clear", "type")


class VIEW3D_MT_object_track(Menu):
    bl_label = "Track"

    def draw(self, context):
        layout = self.layout

        layout.operator_enum("object.track_set", "type")

        layout.separator(factor=1)

        layout.operator_enum("object.track_clear", "type")


class VIEW3D_MT_object_group(Menu):
    bl_label = "Group"

    def draw(self, context):
        layout = self.layout

        layout.operator("group.create")
        # layout.operator_menu_enum("group.objects_remove", "group")  # BUGGY
        layout.operator("group.objects_remove")
        layout.operator("group.objects_remove_all")

        layout.separator(factor=1)

        layout.operator("group.objects_add_active")
        layout.operator("group.objects_remove_active")


class VIEW3D_MT_object_constraints(Menu):
    bl_label = "Constraints"

    def draw(self, context):
        layout = self.layout

        layout.operator("object.constraint_add_with_targets")
        layout.operator("object.constraints_copy")

        layout.separator(factor=1)

        layout.operator("object.constraints_clear")


class VIEW3D_MT_object_quick_effects(Menu):
    bl_label = "Quick Effects"

    def draw(self, context):
        layout = self.layout

        layout.operator("object.quick_fur")
        layout.operator("object.quick_explode")
        layout.operator("object.quick_smoke")
        layout.operator("object.quick_fluid")


class VIEW3D_MT_object_showhide(Menu):
    bl_label = "Show/Hide"

    def draw(self, context):
        layout = self.layout

        layout.operator("object.hide_view_clear", text="Show Hidden")

        layout.separator(factor=1)

        layout.operator("object.hide_view_set", text="Hide Selected").unselected = False
        layout.operator("object.hide_view_set", text="Hide Unselected").unselected = True


class VIEW3D_MT_make_single_user(Menu):
    bl_label = "Make Single User"

    def draw(self, context):
        layout = self.layout

        props = layout.operator("object.make_single_user", text="Object")
        props.object = True
        props.obdata = props.material = props.texture = props.animation = False

        props = layout.operator("object.make_single_user", text="Object & Data")
        props.object = props.obdata = True
        props.material = props.texture = props.animation = False

        props = layout.operator("object.make_single_user", text="Object & Data & Materials+Tex")
        props.object = props.obdata = props.material = props.texture = True
        props.animation = False

        props = layout.operator("object.make_single_user", text="Materials+Tex")
        props.material = props.texture = True
        props.object = props.obdata = props.animation = False

        props = layout.operator("object.make_single_user", text="Object Animation")
        props.animation = True
        props.object = props.obdata = props.material = props.texture = False


class VIEW3D_MT_make_links(Menu):
    bl_label = "Make Links"

    def draw(self, context):
        layout = self.layout
        operator_context_default = layout.operator_context

        if len(bpy.data.scenes) > 10:
            layout.operator_context = 'INVOKE_REGION_WIN'
            layout.operator("object.make_links_scene", text="Objects to Scene...", icon='OUTLINER_OB_EMPTY')
        else:
            layout.operator_context = 'EXEC_REGION_WIN'
            layout.operator_menu_enum("object.make_links_scene", "scene", text="Objects to Scene")

        layout.operator_context = 'EXEC_REGION_WIN'
        layout.operator("object.game_library_link", text="Objects to Game Library", icon='MEMORY')

        layout.separator(factor=1)

        layout.operator_context = operator_context_default

        layout.operator_enum("object.make_links_data", "type")  # inline

        layout.operator("object.join_uvs")  # stupid place to add this!


class VIEW3D_MT_object_game(Menu):
    bl_label = "Game"

    def draw(self, context):
        layout = self.layout

        layout.operator("object.logic_bricks_copy", text="Copy Logic Bricks")
        layout.operator("object.game_physics_copy", text="Copy Physics Properties")

        layout.separator(factor=1)

        layout.operator("object.game_property_copy", text="Replace Properties").operation = 'REPLACE'
        layout.operator("object.game_property_copy", text="Merge Properties").operation = 'MERGE'
        layout.operator_menu_enum("object.game_property_copy", "property", text="Copy Properties...")

        layout.separator(factor=1)

        layout.operator("object.game_property_clear")


class VIEW3D_MT_brush(Menu):
    bl_label = "Brush"

    def draw(self, context):
        layout = self.layout

        settings = UnifiedPaintPanel.paint_settings(context)
        brush = getattr(settings, "brush", None)

        ups = context.tool_settings.unified_paint_settings
        layout.prop(ups, "use_unified_size", text="Unified Size")
        layout.prop(ups, "use_unified_strength", text="Unified Strength")
        if context.image_paint_object or context.vertex_paint_object:
            layout.prop(ups, "use_unified_color", text="Unified Color")
        layout.separator(factor=1)

        # skip if no active brush
        if not brush:
            layout.label(text="No Brushes currently available", icon='INFO')
            return

        # brush paint modes
        layout.menu("VIEW3D_MT_brush_paint_modes")

        # brush tool
        if context.sculpt_object:
            layout.operator("brush.reset")
            layout.prop_menu_enum(brush, "sculpt_tool")
        elif context.image_paint_object:
            layout.prop_menu_enum(brush, "image_tool")
        elif context.vertex_paint_object or context.weight_paint_object:
            layout.prop_menu_enum(brush, "vertex_tool")

        # TODO: still missing a lot of brush options here

        # sculpt options
        if context.sculpt_object:

            sculpt_tool = brush.sculpt_tool

            layout.separator(factor=1)
            layout.operator_menu_enum("brush.curve_preset", "shape", text="Curve Preset")
            layout.separator(factor=1)

            if sculpt_tool != 'GRAB':
                layout.prop_menu_enum(brush, "stroke_method")

                if sculpt_tool in {'DRAW', 'PINCH', 'INFLATE', 'LAYER', 'CLAY'}:
                    layout.prop_menu_enum(brush, "direction")

                if sculpt_tool == 'LAYER':
                    layout.prop(brush, "use_persistent")
                    layout.operator("sculpt.set_persistent_base")


class VIEW3D_MT_brush_paint_modes(Menu):
    bl_label = "Enabled Modes"

    def draw(self, context):
        layout = self.layout

        settings = UnifiedPaintPanel.paint_settings(context)
        brush = settings.brush

        layout.prop(brush, "use_paint_sculpt", text="Sculpt")
        layout.prop(brush, "use_paint_vertex", text="Vertex Paint")
        layout.prop(brush, "use_paint_weight", text="Weight Paint")
        layout.prop(brush, "use_paint_image", text="Texture Paint")


class VIEW3D_MT_paint_vertex(Menu):
    bl_label = "Paint"

    def draw(self, context):
        layout = self.layout

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.operator("paint.vertex_color_set")
        layout.operator("paint.vertex_color_smooth")
        layout.operator("paint.vertex_color_dirt")
        layout.operator("paint.vertex_color_from_weight")

        layout.separator(factor=1)

        layout.operator("paint.vertex_color_invert", text="Invert")
        layout.operator("paint.vertex_color_levels", text="Levels")
        layout.operator("paint.vertex_color_hsv", text="Hue Saturation Value")
        layout.operator("paint.vertex_color_brightness_contrast", text="Bright/Contrast")


class VIEW3D_MT_hook(Menu):
    bl_label = "Hooks"

    def draw(self, context):
        layout = self.layout
        layout.operator_context = 'EXEC_AREA'
        layout.operator("object.hook_add_newob")
        layout.operator("object.hook_add_selob").use_bone = False
        layout.operator("object.hook_add_selob", text="Hook to Selected Object Bone").use_bone = True

        if [mod.type == 'HOOK' for mod in context.active_object.modifiers]:
            layout.separator(factor=1)

            layout.operator_menu_enum("object.hook_assign", "modifier")
            layout.operator_menu_enum("object.hook_remove", "modifier")

            layout.separator(factor=1)

            layout.operator_menu_enum("object.hook_select", "modifier")
            layout.operator_menu_enum("object.hook_reset", "modifier")
            layout.operator_menu_enum("object.hook_recenter", "modifier")


class VIEW3D_MT_vertex_group(Menu):
    bl_label = "Vertex Groups"

    def draw(self, context):
        layout = self.layout

        layout.operator_context = 'EXEC_AREA'
        layout.operator("object.vertex_group_assign_new")

        ob = context.active_object
        if ob.mode == 'EDIT' or (ob.mode == 'WEIGHT_PAINT' and ob.type == 'MESH' and ob.data.use_paint_mask_vertex):
            if ob.vertex_groups.active:
                layout.separator(factor=1)

                layout.operator("object.vertex_group_assign", text="Assign to Active Group")
                layout.operator(
                    "object.vertex_group_remove_from",
                    text="Remove from Active Group",
                ).use_all_groups = False
                layout.operator("object.vertex_group_remove_from", text="Remove from All").use_all_groups = True

        if ob.vertex_groups.active:
            layout.separator(factor=1)

            layout.operator_menu_enum("object.vertex_group_set_active", "group", text="Set Active Group")
            layout.operator("object.vertex_group_remove", text="Remove Active Group").all = False
            layout.operator("object.vertex_group_remove", text="Remove All Groups").all = True


class VIEW3D_MT_paint_weight(Menu):
    bl_label = "Weights"

    def draw(self, context):
        layout = self.layout

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.operator("paint.weight_from_bones", text="Assign Automatic From Bones").type = 'AUTOMATIC'
        layout.operator("paint.weight_from_bones", text="Assign From Bone Envelopes").type = 'ENVELOPES'

        layout.separator(factor=1)

        layout.operator("object.vertex_group_normalize_all", text="Normalize All")
        layout.operator("object.vertex_group_normalize", text="Normalize")

        layout.separator(factor=1)

        layout.operator("object.vertex_group_mirror", text="Mirror")
        layout.operator("object.vertex_group_invert", text="Invert")
        layout.operator("object.vertex_group_clean", text="Clean")

        layout.separator(factor=1)

        layout.operator("object.vertex_group_quantize", text="Quantize")
        layout.operator("object.vertex_group_levels", text="Levels")
        layout.operator("object.vertex_group_smooth", text="Smooth")

        props = layout.operator("object.data_transfer", text="Transfer Weights")
        props.use_reverse_transfer = True
        props.data_type = 'VGROUP_WEIGHTS'

        layout.operator("object.vertex_group_limit_total", text="Limit Total")
        layout.operator("object.vertex_group_fix", text="Fix Deforms")

        layout.separator(factor=1)

        layout.operator("paint.weight_set")


class VIEW3D_MT_sculpt(Menu):
    bl_label = "Sculpt"

    def draw(self, context):
        layout = self.layout

        tool_settings = context.tool_settings
        sculpt = tool_settings.sculpt

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.prop(sculpt, "use_symmetry_x")
        layout.prop(sculpt, "use_symmetry_y")
        layout.prop(sculpt, "use_symmetry_z")

        layout.separator(factor=1)

        layout.prop(sculpt, "lock_x")
        layout.prop(sculpt, "lock_y")
        layout.prop(sculpt, "lock_z")

        layout.separator(factor=1)

        layout.prop(sculpt, "use_threaded", text="Threaded Sculpt")
        layout.prop(sculpt, "show_low_resolution")
        layout.prop(sculpt, "show_brush")
        layout.prop(sculpt, "use_deform_only")
        layout.prop(sculpt, "show_diffuse_color")
        layout.prop(sculpt, "show_mask")


class VIEW3D_MT_hide_mask(Menu):
    bl_label = "Hide/Mask"

    def draw(self, context):
        layout = self.layout

        props = layout.operator("paint.hide_show", text="Show All")
        props.action = 'SHOW'
        props.area = 'ALL'

        props = layout.operator("paint.hide_show", text="Hide Bounding Box")
        props.action = 'HIDE'
        props.area = 'INSIDE'

        props = layout.operator("paint.hide_show", text="Show Bounding Box")
        props.action = 'SHOW'
        props.area = 'INSIDE'

        props = layout.operator("paint.hide_show", text="Hide Masked")
        props.area = 'MASKED'
        props.action = 'HIDE'

        layout.separator(factor=1)

        props = layout.operator("paint.mask_flood_fill", text="Invert Mask")
        props.mode = 'INVERT'

        props = layout.operator("paint.mask_flood_fill", text="Fill Mask")
        props.mode = 'VALUE'
        props.value = 1

        props = layout.operator("paint.mask_flood_fill", text="Clear Mask")
        props.mode = 'VALUE'
        props.value = 0

        props = layout.operator("view3d.select_border", text="Box Mask")
        props = layout.operator("paint.mask_lasso_gesture", text="Lasso Mask")


class VIEW3D_MT_particle(Menu):
    bl_label = "Particle"

    def draw(self, context):
        layout = self.layout

        particle_edit = context.tool_settings.particle_edit

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.operator("particle.delete")

        layout.separator(factor=1)

        layout.operator("particle.mirror")

        layout.operator("particle.remove_doubles")

        layout.separator(factor=1)

        if particle_edit.select_mode == 'POINT':
            layout.operator("particle.subdivide")

        layout.operator("particle.unify_length")
        layout.operator("particle.rekey")
        layout.operator("particle.weight_set")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_particle_showhide")


class VIEW3D_MT_particle_specials(Menu):
    bl_label = "Specials"

    def draw(self, context):
        layout = self.layout

        particle_edit = context.tool_settings.particle_edit

        layout.operator("particle.rekey")

        layout.separator(factor=1)

        layout.operator("particle.delete")

        layout.separator(factor=1)

        layout.operator("particle.remove_doubles")
        layout.operator("particle.unify_length")

        if particle_edit.select_mode == 'POINT':
            layout.operator("particle.subdivide")

        layout.operator("particle.weight_set")

        layout.separator(factor=1)

        layout.operator("particle.mirror")

        if particle_edit.select_mode == 'POINT':
            layout.separator(factor=1)
            layout.operator("particle.select_roots")
            layout.operator("particle.select_tips")

            layout.separator(factor=1)

            layout.operator("particle.select_random")

            layout.separator(factor=1)

            layout.operator("particle.select_more")
            layout.operator("particle.select_less")

            layout.separator(factor=1)

            layout.operator("particle.select_all").action = 'TOGGLE'
            layout.operator("particle.select_linked")
            layout.operator("particle.select_all", text="Inverse").action = 'INVERT'


class VIEW3D_MT_particle_showhide(ShowHideMenu, Menu):
    _operator_name = "particle"


class VIEW3D_MT_pose(Menu):
    bl_label = "Pose"

    def draw(self, context):
        layout = self.layout

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_transform_armature")

        layout.menu("VIEW3D_MT_pose_transform")
        layout.menu("VIEW3D_MT_pose_apply")

        layout.menu("VIEW3D_MT_snap")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_object_animation")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_pose_slide")
        layout.menu("VIEW3D_MT_pose_propagate")

        layout.separator(factor=1)

        layout.operator("pose.copy")
        layout.operator("pose.paste").flipped = False
        layout.operator("pose.paste", text="Paste X-Flipped Pose").flipped = True

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_pose_library")
        layout.menu("VIEW3D_MT_pose_motion")
        layout.menu("VIEW3D_MT_pose_group")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_object_parent")
        layout.menu("VIEW3D_MT_pose_ik")
        layout.menu("VIEW3D_MT_pose_constraints")

        layout.separator(factor=1)

        layout.operator_context = 'EXEC_AREA'
        layout.operator("pose.autoside_names", text="AutoName Left/Right").axis = 'XAXIS'
        layout.operator("pose.autoside_names", text="AutoName Front/Back").axis = 'YAXIS'
        layout.operator("pose.autoside_names", text="AutoName Top/Bottom").axis = 'ZAXIS'

        layout.operator("pose.flip_names")

        layout.operator("pose.quaternions_flip")

        layout.separator(factor=1)

        layout.operator_context = 'INVOKE_AREA'
        layout.operator("armature.armature_layers", text="Change Armature Layers...")
        layout.operator("pose.bone_layers", text="Change Bone Layers...")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_pose_showhide")
        layout.menu("VIEW3D_MT_bone_options_toggle", text="Bone Settings")


class VIEW3D_MT_pose_transform(Menu):
    bl_label = "Clear Transform"

    def draw(self, context):
        layout = self.layout

        layout.operator("pose.transforms_clear", text="All")

        layout.separator(factor=1)

        layout.operator("pose.loc_clear", text="Location")
        layout.operator("pose.rot_clear", text="Rotation")
        layout.operator("pose.scale_clear", text="Scale")

        layout.separator(factor=1)

        layout.operator("pose.user_transforms_clear", text="Reset Unkeyed")


class VIEW3D_MT_pose_slide(Menu):
    bl_label = "In-Betweens"

    def draw(self, context):
        layout = self.layout

        layout.operator("pose.push")
        layout.operator("pose.relax")
        layout.operator("pose.breakdown")


class VIEW3D_MT_pose_propagate(Menu):
    bl_label = "Propagate"

    def draw(self, context):
        layout = self.layout

        layout.operator("pose.propagate").mode = 'WHILE_HELD'

        layout.separator(factor=1)

        layout.operator("pose.propagate", text="To Next Keyframe").mode = 'NEXT_KEY'
        layout.operator("pose.propagate", text="To Last Keyframe (Make Cyclic)").mode = 'LAST_KEY'

        layout.separator(factor=1)

        layout.operator("pose.propagate", text="On Selected Keyframes").mode = 'SELECTED_KEYS'

        layout.separator(factor=1)

        layout.operator("pose.propagate", text="On Selected Markers").mode = 'SELECTED_MARKERS'


class VIEW3D_MT_pose_library(Menu):
    bl_label = "Pose Library"

    def draw(self, context):
        layout = self.layout

        layout.operator("poselib.browse_interactive", text="Browse Poses...")

        layout.separator(factor=1)

        layout.operator("poselib.pose_add", text="Add Pose...")
        layout.operator("poselib.pose_rename", text="Rename Pose...")
        layout.operator("poselib.pose_remove", text="Remove Pose...")


class VIEW3D_MT_pose_motion(Menu):
    bl_label = "Motion Paths"

    def draw(self, context):
        layout = self.layout

        layout.operator("pose.paths_calculate", text="Calculate")
        layout.operator("pose.paths_clear", text="Clear")


class VIEW3D_MT_pose_group(Menu):
    bl_label = "Bone Groups"

    def draw(self, context):
        layout = self.layout

        pose = context.active_object.pose

        layout.operator_context = 'EXEC_AREA'
        layout.operator("pose.group_assign", text="Assign to New Group").type = 0

        if pose.bone_groups:
            active_group = pose.bone_groups.active_index + 1
            layout.operator("pose.group_assign", text="Assign to Group").type = active_group

            layout.separator(factor=1)

            # layout.operator_context = 'INVOKE_AREA'
            layout.operator("pose.group_unassign")
            layout.operator("pose.group_remove")


class VIEW3D_MT_pose_ik(Menu):
    bl_label = "Inverse Kinematics"

    def draw(self, context):
        layout = self.layout

        layout.operator("pose.ik_add")
        layout.operator("pose.ik_clear")


class VIEW3D_MT_pose_constraints(Menu):
    bl_label = "Constraints"

    def draw(self, context):
        layout = self.layout

        layout.operator("pose.constraint_add_with_targets", text="Add (With Targets)...")
        layout.operator("pose.constraints_copy")
        layout.operator("pose.constraints_clear")


class VIEW3D_MT_pose_showhide(ShowHideMenu, Menu):
    _operator_name = "pose"


class VIEW3D_MT_pose_apply(Menu):
    bl_label = "Apply"

    def draw(self, context):
        layout = self.layout

        layout.operator("pose.armature_apply")
        layout.operator("pose.visual_transform_apply")


class VIEW3D_MT_pose_specials(Menu):
    bl_label = "Specials"

    def draw(self, context):
        layout = self.layout

        layout.operator("paint.weight_from_bones", text="Assign Automatic from Bones").type = 'AUTOMATIC'
        layout.operator("paint.weight_from_bones", text="Assign from Bone Envelopes").type = 'ENVELOPES'

        layout.separator(factor=1)

        layout.operator("pose.select_constraint_target")
        layout.operator("pose.flip_names")

        layout.separator(factor=1)

        layout.operator("pose.paths_calculate")
        layout.operator("pose.paths_clear")
        layout.operator("pose.user_transforms_clear")
        layout.operator("pose.user_transforms_clear", text="Clear User Transforms (All)").only_selected = False
        layout.operator("pose.relax")

        layout.separator(factor=1)

        layout.operator_menu_enum("pose.autoside_names", "axis")


class BoneOptions:
    def draw(self, context):
        layout = self.layout

        options = [
            "show_wire",
            "use_deform",
            "use_envelope_multiply",
            "use_inherit_rotation",
            "use_inherit_scale",
        ]

        if context.mode == 'EDIT_ARMATURE':
            bone_props = bpy.types.EditBone.bl_rna.properties
            data_path_iter = "selected_bones"
            opt_suffix = ""
            options.append("lock")
        else:  # pose-mode
            bone_props = bpy.types.Bone.bl_rna.properties
            data_path_iter = "selected_pose_bones"
            opt_suffix = "bone."

        for opt in options:
            props = layout.operator("wm.context_collection_boolean_set", text=bone_props[opt].name,
                                    text_ctxt=i18n_contexts.default)
            props.data_path_iter = data_path_iter
            props.data_path_item = opt_suffix + opt
            props.type = self.type


class VIEW3D_MT_bone_options_toggle(Menu, BoneOptions):
    bl_label = "Toggle Bone Options"
    type = 'TOGGLE'


class VIEW3D_MT_bone_options_enable(Menu, BoneOptions):
    bl_label = "Enable Bone Options"
    type = 'ENABLE'


class VIEW3D_MT_bone_options_disable(Menu, BoneOptions):
    bl_label = "Disable Bone Options"
    type = 'DISABLE'


# ********** Edit Menus, suffix from ob.type **********


class VIEW3D_MT_edit_mesh(Menu):
    bl_label = "Mesh"

    def draw(self, context):
        layout = self.layout

        tool_settings = context.tool_settings

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_mesh_delete")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_transform")
        layout.menu("VIEW3D_MT_mirror")
        layout.menu("VIEW3D_MT_snap")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_uv_map", text="UV Unwrap...")

        layout.separator(factor=1)

        layout.operator("mesh.duplicate_move")
        layout.menu("VIEW3D_MT_edit_mesh_extrude")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_mesh_vertices")
        layout.menu("VIEW3D_MT_edit_mesh_edges")
        layout.menu("VIEW3D_MT_edit_mesh_faces")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_mesh_normals")
        layout.menu("VIEW3D_MT_edit_mesh_clean")

        layout.separator(factor=1)

        layout.operator("mesh.symmetrize")
        layout.operator("mesh.symmetry_snap")
        layout.operator("mesh.bisect")
        layout.operator_menu_enum("mesh.sort_elements", "type", text="Sort Elements...")

        layout.separator(factor=1)

        layout.prop(tool_settings, "use_mesh_automerge")
        layout.menu("VIEW3D_MT_edit_proportional")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_mesh_showhide")


class VIEW3D_MT_edit_mesh_specials(Menu):
    bl_label = "Specials"

    def draw(self, context):
        layout = self.layout

        layout.operator_context = 'INVOKE_REGION_WIN'

        layout.operator("mesh.subdivide", text="Subdivide").smoothness = 0.0
        layout.operator("mesh.subdivide", text="Subdivide Smooth").smoothness = 1.0

        layout.separator(factor=1)

        layout.operator("mesh.merge", text="Merge...")
        layout.operator("mesh.remove_doubles")

        layout.separator(factor=1)

        layout.operator("mesh.hide", text="Hide").unselected = False
        layout.operator("mesh.reveal", text="Reveal")
        layout.operator("mesh.select_all", text="Select Inverse").action = 'INVERT'

        layout.separator(factor=1)

        layout.operator("mesh.flip_normals")
        layout.operator("mesh.vertices_smooth", text="Smooth")
        layout.operator("mesh.vertices_smooth_laplacian", text="Laplacian Smooth")

        layout.separator(factor=1)

        layout.operator("mesh.inset")
        layout.operator("mesh.bevel", text="Bevel")
        layout.operator("mesh.bridge_edge_loops")

        layout.separator(factor=1)

        layout.operator("mesh.faces_shade_smooth")
        layout.operator("mesh.faces_shade_flat")

        layout.separator(factor=1)

        layout.operator("mesh.blend_from_shape")
        layout.operator("mesh.shape_propagate_to_all")
        layout.operator("mesh.shortest_path_select")
        layout.operator("mesh.sort_elements")
        layout.operator("mesh.symmetrize")
        layout.operator("mesh.symmetry_snap")


class VIEW3D_MT_edit_mesh_select_mode(Menu):
    bl_label = "Mesh Select Mode"

    def draw(self, context):
        layout = self.layout

        layout.operator_context = 'INVOKE_REGION_WIN'
        layout.operator("mesh.select_mode", text="Vertex", icon='VERTEXSEL').type = 'VERT'
        layout.operator("mesh.select_mode", text="Edge", icon='EDGESEL').type = 'EDGE'
        layout.operator("mesh.select_mode", text="Face", icon='FACESEL').type = 'FACE'


class VIEW3D_MT_edit_mesh_extrude(Menu):
    bl_label = "Extrude"

    _extrude_funcs = {
        'VERT': lambda layout:
            layout.operator("mesh.extrude_vertices_move", text="Vertices Only"),
        'EDGE': lambda layout:
            layout.operator("mesh.extrude_edges_move", text="Edges Only"),
        'FACE': lambda layout:
            layout.operator("mesh.extrude_faces_move", text="Individual Faces"),
        'REGION': lambda layout:
            layout.operator("view3d.edit_mesh_extrude_move_normal", text="Region"),
        'REGION_VERT_NORMAL': lambda layout:
            layout.operator("view3d.edit_mesh_extrude_move_shrink_fatten", text="Region (Vertex Normals)"),
    }

    @staticmethod
    def extrude_options(context):
        mesh = context.object.data
        select_mode = context.tool_settings.mesh_select_mode

        menu = []
        if mesh.total_face_sel:
            menu += ['REGION', 'REGION_VERT_NORMAL', 'FACE']
        if mesh.total_edge_sel and (select_mode[0] or select_mode[1]):
            menu += ['EDGE']
        if mesh.total_vert_sel and select_mode[0]:
            menu += ['VERT']

        # should never get here
        return menu

    def draw(self, context):
        layout = self.layout
        layout.operator_context = 'INVOKE_REGION_WIN'

        for menu_id in self.extrude_options(context):
            self._extrude_funcs[menu_id](layout)


class VIEW3D_MT_edit_mesh_vertices(Menu):
    bl_label = "Vertices"

    def draw(self, context):
        layout = self.layout
        layout.operator_context = 'INVOKE_REGION_WIN'

        with_bullet = bpy.app.build_options.bullet

        layout.operator("mesh.merge")
        layout.operator("mesh.remove_doubles")
        props = layout.operator("mesh.rip_move")
        props.MESH_OT_rip.use_fill = False
        props = layout.operator("mesh.rip_move", text="Rip Fill")
        props.MESH_OT_rip.use_fill = True
        layout.operator("mesh.rip_edge_move")
        layout.operator("mesh.split")
        layout.operator_menu_enum("mesh.separate", "type")
        layout.operator("mesh.vert_connect_path", text="Connect Vertex Path")
        layout.operator("mesh.vert_connect", text="Connect Vertices")
        layout.operator("transform.vert_slide", text="Slide")

        layout.separator(factor=1)

        layout.operator("mesh.mark_sharp", text="Mark Sharp Edges").use_verts = True
        props = layout.operator("mesh.mark_sharp", text="Clear Sharp Edges")
        props.use_verts = True
        props.clear = True

        layout.separator(factor=1)

        layout.operator("mesh.bevel").vertex_only = True
        if with_bullet:
            layout.operator("mesh.convex_hull")
        layout.operator("mesh.vertices_smooth")

        layout.operator("mesh.blend_from_shape")

        layout.operator("object.vertex_group_smooth")
        layout.operator("mesh.shape_propagate_to_all")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_vertex_group")
        layout.menu("VIEW3D_MT_hook")

        layout.separator(factor=1)

        layout.operator("object.vertex_parent_set")


class VIEW3D_MT_edit_mesh_edges_data(Menu):
    bl_label = "Edge Data"

    def draw(self, context):
        layout = self.layout

        with_freestyle = bpy.app.build_options.freestyle

        layout.operator_context = 'INVOKE_REGION_WIN'

        layout.operator("transform.edge_crease")
        layout.operator("transform.edge_bevelweight")

        layout.separator(factor=1)

        layout.operator("mesh.mark_seam").clear = False
        layout.operator("mesh.mark_seam", text="Clear Seam").clear = True

        layout.separator(factor=1)

        layout.operator("mesh.mark_sharp")
        layout.operator("mesh.mark_sharp", text="Clear Sharp").clear = True

        layout.separator(factor=1)

        if with_freestyle:
            layout.operator("mesh.mark_freestyle_edge").clear = False
            layout.operator("mesh.mark_freestyle_edge", text="Clear Freestyle Edge").clear = True
            layout.separator(factor=1)


class VIEW3D_MT_edit_mesh_edges(Menu):
    bl_label = "Edges"

    def draw(self, context):
        layout = self.layout

        layout.operator_context = 'INVOKE_REGION_WIN'

        layout.operator("mesh.edge_face_add")
        layout.operator("mesh.subdivide")
        layout.operator("mesh.subdivide_edgering")
        layout.operator("mesh.unsubdivide")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_mesh_edges_data")

        layout.separator(factor=1)

        layout.operator("mesh.edge_rotate", text="Rotate Edge CW").use_ccw = False
        layout.operator("mesh.edge_rotate", text="Rotate Edge CCW").use_ccw = True

        layout.separator(factor=1)

        layout.operator("mesh.bevel").vertex_only = False
        layout.operator("mesh.edge_split")
        layout.operator("mesh.bridge_edge_loops")

        layout.separator(factor=1)

        layout.operator("transform.edge_slide")
        layout.operator("mesh.loop_multi_select", text="Edge Loops").ring = False
        layout.operator("mesh.loop_multi_select", text="Edge Rings").ring = True
        layout.operator("mesh.loop_to_region")
        layout.operator("mesh.region_to_loop")


class VIEW3D_MT_edit_mesh_faces(Menu):
    bl_label = "Faces"
    bl_idname = "VIEW3D_MT_edit_mesh_faces"

    def draw(self, context):
        layout = self.layout

        with_freestyle = bpy.app.build_options.freestyle

        layout.operator_context = 'INVOKE_REGION_WIN'

        layout.operator("mesh.flip_normals")
        layout.operator("mesh.edge_face_add")
        layout.operator("mesh.fill")
        layout.operator("mesh.fill_grid")
        layout.operator("mesh.beautify_fill")
        layout.operator("mesh.inset")
        layout.operator("mesh.bevel").vertex_only = False
        layout.operator("mesh.solidify")
        layout.operator("mesh.intersect")
        layout.operator("mesh.intersect_boolean")
        layout.operator("mesh.wireframe")

        layout.separator(factor=1)

        if with_freestyle:
            layout.operator("mesh.mark_freestyle_face").clear = False
            layout.operator("mesh.mark_freestyle_face", text="Clear Freestyle Face").clear = True
            layout.separator(factor=1)

        layout.operator("mesh.poke")
        props = layout.operator("mesh.quads_convert_to_tris")
        props.quad_method = props.ngon_method = 'BEAUTY'
        layout.operator("mesh.tris_convert_to_quads")
        layout.operator("mesh.face_split_by_edges")

        layout.separator(factor=1)

        layout.operator("mesh.faces_shade_smooth")
        layout.operator("mesh.faces_shade_flat")

        layout.operator("mesh.normals_make_consistent", text="Recalculate Normals").inside = False

        layout.separator(factor=1)

        layout.operator("mesh.edge_rotate", text="Rotate Edge CW").use_ccw = False

        layout.separator(factor=1)

        layout.operator("mesh.uvs_rotate")
        layout.operator("mesh.uvs_reverse")
        layout.operator("mesh.colors_rotate")
        layout.operator("mesh.colors_reverse")


class VIEW3D_MT_edit_mesh_normals(Menu):
    bl_label = "Normals"

    def draw(self, context):
        layout = self.layout

        layout.operator("mesh.normals_make_consistent", text="Recalculate Outside").inside = False
        layout.operator("mesh.normals_make_consistent", text="Recalculate Inside").inside = True

        layout.separator(factor=1)

        layout.operator("mesh.flip_normals")


class VIEW3D_MT_edit_mesh_clean(Menu):
    bl_label = "Clean Up"

    def draw(self, context):
        layout = self.layout

        layout.operator("mesh.delete_loose")

        layout.separator(factor=1)

        layout.operator("mesh.decimate")
        layout.operator("mesh.dissolve_degenerate")
        layout.operator("mesh.dissolve_limited")
        layout.operator("mesh.face_make_planar")

        layout.separator(factor=1)

        layout.operator("mesh.vert_connect_nonplanar")
        layout.operator("mesh.vert_connect_concave")
        layout.operator("mesh.remove_doubles")
        layout.operator("mesh.fill_holes")


class VIEW3D_MT_edit_mesh_delete(Menu):
    bl_label = "Delete"

    def draw(self, context):
        layout = self.layout

        layout.operator_enum("mesh.delete", "type")

        layout.separator(factor=1)

        layout.operator("mesh.dissolve_verts")
        layout.operator("mesh.dissolve_edges")
        layout.operator("mesh.dissolve_faces")

        layout.separator(factor=1)

        layout.operator("mesh.dissolve_limited")

        layout.separator(factor=1)

        layout.operator("mesh.edge_collapse")
        layout.operator("mesh.delete_edgeloop", text="Edge Loops")


class VIEW3D_MT_edit_mesh_showhide(ShowHideMenu, Menu):
    _operator_name = "mesh"


class VIEW3D_MT_edit_gpencil_delete(Menu):
    bl_label = "Delete"

    def draw(self, context):
        layout = self.layout

        layout.operator_enum("gpencil.delete", "type")

        layout.separator(factor=1)

        layout.operator("gpencil.dissolve")

        layout.separator(factor=1)

        layout.operator("gpencil.active_frames_delete_all")


# Edit Curve
# draw_curve is used by VIEW3D_MT_edit_curve and VIEW3D_MT_edit_surface


def draw_curve(self, context):
    layout = self.layout

    layout.menu("VIEW3D_MT_undo_redo")

    layout.separator(factor=1)

    layout.menu("VIEW3D_MT_edit_curve_delete")

    layout.separator(factor=1)

    layout.menu("VIEW3D_MT_transform")
    layout.menu("VIEW3D_MT_mirror")
    layout.menu("VIEW3D_MT_snap")

    layout.separator(factor=1)

    layout.operator("curve.extrude_move")
    layout.operator("curve.spin")
    layout.operator("curve.duplicate_move")

    layout.separator(factor=1)

    layout.operator("curve.split")
    layout.operator("curve.separate")
    layout.operator("curve.make_segment")
    layout.operator("curve.cyclic_toggle")

    layout.separator(factor=1)

    layout.menu("VIEW3D_MT_edit_curve_ctrlpoints")
    layout.menu("VIEW3D_MT_edit_curve_segments")

    layout.separator(factor=1)

    layout.menu("VIEW3D_MT_edit_curve_clean")

    layout.separator(factor=1)

    layout.menu("VIEW3D_MT_edit_proportional")

    layout.separator(factor=1)

    layout.menu("VIEW3D_MT_edit_curve_showhide")


class VIEW3D_MT_edit_curve(Menu):
    bl_label = "Curve"

    draw = draw_curve


class VIEW3D_MT_edit_curve_ctrlpoints(Menu):
    bl_label = "Control Points"

    def draw(self, context):
        layout = self.layout

        edit_object = context.edit_object

        if edit_object.type == 'CURVE':
            layout.operator("transform.tilt")
            layout.operator("curve.tilt_clear")

            layout.separator(factor=1)

            layout.operator_menu_enum("curve.handle_type_set", "type")
            layout.operator("curve.normals_make_consistent")

            layout.separator(factor=1)

        layout.menu("VIEW3D_MT_hook")

        layout.separator(factor=1)

        layout.operator("object.vertex_parent_set")


class VIEW3D_MT_edit_curve_segments(Menu):
    bl_label = "Segments"

    def draw(self, context):
        layout = self.layout

        layout.operator("curve.subdivide")
        layout.operator("curve.switch_direction")


class VIEW3D_MT_edit_curve_clean(Menu):
    bl_label = "Clean Up"

    def draw(self, context):
        layout = self.layout

        layout.operator("curve.decimate")


class VIEW3D_MT_edit_curve_specials(Menu):
    bl_label = "Specials"

    def draw(self, context):
        layout = self.layout

        layout.operator("curve.subdivide")
        layout.operator("curve.switch_direction")
        layout.operator("curve.spline_weight_set")
        layout.operator("curve.radius_set")

        layout.separator(factor=1)

        layout.operator("curve.smooth")
        layout.operator("curve.smooth_weight")
        layout.operator("curve.smooth_radius")
        layout.operator("curve.smooth_tilt")


class VIEW3D_MT_edit_curve_delete(Menu):
    bl_label = "Delete"

    def draw(self, context):
        layout = self.layout

        layout.operator_enum("curve.delete", "type")

        layout.separator(factor=1)

        layout.operator("curve.dissolve_verts")


class VIEW3D_MT_edit_curve_showhide(ShowHideMenu, Menu):
    _operator_name = "curve"


class VIEW3D_MT_edit_surface(Menu):
    bl_label = "Surface"

    draw = draw_curve


class VIEW3D_MT_edit_font(Menu):
    bl_label = "Text"

    def draw(self, context):
        layout = self.layout

        # Break convention of having undo menu here,
        # instead place in "Edit" menu, matching the text menu.

        layout.menu("VIEW3D_MT_edit_text_chars")

        layout.separator(factor=1)

        layout.operator("font.style_toggle", text="Toggle Bold").style = 'BOLD'
        layout.operator("font.style_toggle", text="Toggle Italic").style = 'ITALIC'

        layout.separator(factor=1)

        layout.operator("font.style_toggle", text="Toggle Underline").style = 'UNDERLINE'
        layout.operator("font.style_toggle", text="Toggle Small Caps").style = 'SMALL_CAPS'


class VIEW3D_MT_edit_text_chars(Menu):
    bl_label = "Special Characters"

    def draw(self, context):
        layout = self.layout

        layout.operator("font.text_insert", text="Copyright").text = "\u00A9"
        layout.operator("font.text_insert", text="Registered Trademark").text = "\u00AE"

        layout.separator(factor=1)

        layout.operator("font.text_insert", text="Degree Sign").text = "\u00B0"
        layout.operator("font.text_insert", text="Multiplication Sign").text = "\u00D7"
        layout.operator("font.text_insert", text="Circle").text = "\u008A"

        layout.separator(factor=1)

        layout.operator("font.text_insert", text="Superscript 1").text = "\u00B9"
        layout.operator("font.text_insert", text="Superscript 2").text = "\u00B2"
        layout.operator("font.text_insert", text="Superscript 3").text = "\u00B3"

        layout.separator(factor=1)

        layout.operator("font.text_insert", text="Double >>").text = "\u00BB"
        layout.operator("font.text_insert", text="Double <<").text = "\u00AB"
        layout.operator("font.text_insert", text="Promillage").text = "\u2030"

        layout.separator(factor=1)

        layout.operator("font.text_insert", text="Dutch Florin").text = "\u00A4"
        layout.operator("font.text_insert", text="British Pound").text = "\u00A3"
        layout.operator("font.text_insert", text="Japanese Yen").text = "\u00A5"

        layout.separator(factor=1)

        layout.operator("font.text_insert", text="German S").text = "\u00DF"
        layout.operator("font.text_insert", text="Spanish Question Mark").text = "\u00BF"
        layout.operator("font.text_insert", text="Spanish Exclamation Mark").text = "\u00A1"


class VIEW3D_MT_edit_meta(Menu):
    bl_label = "Metaball"

    def draw(self, context):
        layout = self.layout

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.operator("mball.delete_metaelems", text="Delete...")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_transform")
        layout.menu("VIEW3D_MT_mirror")
        layout.menu("VIEW3D_MT_snap")

        layout.separator(factor=1)

        layout.operator("mball.duplicate_metaelems")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_proportional")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_meta_showhide")


class VIEW3D_MT_edit_meta_showhide(Menu):
    bl_label = "Show/Hide"

    def draw(self, context):
        layout = self.layout

        layout.operator("mball.reveal_metaelems", text="Show Hidden")
        layout.operator("mball.hide_metaelems", text="Hide Selected").unselected = False
        layout.operator("mball.hide_metaelems", text="Hide Unselected").unselected = True


class VIEW3D_MT_edit_lattice(Menu):
    bl_label = "Lattice"

    def draw(self, context):
        layout = self.layout

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_transform")
        layout.menu("VIEW3D_MT_mirror")
        layout.menu("VIEW3D_MT_snap")
        layout.operator_menu_enum("lattice.flip", "axis")

        layout.separator(factor=1)

        layout.operator("lattice.make_regular")

        layout.separator(factor=1)

        layout.operator("object.vertex_parent_set")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_proportional")


class VIEW3D_MT_edit_armature(Menu):
    bl_label = "Armature"

    def draw(self, context):
        layout = self.layout

        edit_object = context.edit_object
        arm = edit_object.data

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.operator("armature.delete")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_transform_armature")
        layout.menu("VIEW3D_MT_mirror")
        layout.menu("VIEW3D_MT_snap")
        layout.menu("VIEW3D_MT_edit_armature_roll")

        layout.separator(factor=1)

        layout.operator("armature.extrude_move")

        if arm.use_mirror_x:
            layout.operator("armature.extrude_forked")

        layout.operator("armature.duplicate_move")
        layout.operator("armature.merge")
        layout.operator("armature.fill")
        layout.operator("armature.split")
        layout.operator("armature.separate")

        layout.separator(factor=1)

        layout.operator("armature.subdivide", text="Subdivide")
        layout.operator("armature.switch_direction", text="Switch Direction")

        layout.separator(factor=1)

        layout.operator_context = 'EXEC_AREA'
        layout.operator("armature.symmetrize")
        layout.operator("armature.autoside_names", text="AutoName Left/Right").type = 'XAXIS'
        layout.operator("armature.autoside_names", text="AutoName Front/Back").type = 'YAXIS'
        layout.operator("armature.autoside_names", text="AutoName Top/Bottom").type = 'ZAXIS'
        layout.operator("armature.flip_names")

        layout.separator(factor=1)

        layout.operator_context = 'INVOKE_DEFAULT'
        layout.operator("armature.armature_layers")
        layout.operator("armature.bone_layers")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_armature_parent")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_bone_options_toggle", text="Bone Settings")


class VIEW3D_MT_armature_specials(Menu):
    bl_label = "Specials"

    def draw(self, context):
        layout = self.layout

        layout.operator_context = 'INVOKE_REGION_WIN'

        layout.operator("armature.subdivide", text="Subdivide")
        layout.operator("armature.switch_direction", text="Switch Direction")

        layout.separator(factor=1)

        layout.operator_context = 'EXEC_REGION_WIN'
        layout.operator("armature.autoside_names", text="AutoName Left/Right").type = 'XAXIS'
        layout.operator("armature.autoside_names", text="AutoName Front/Back").type = 'YAXIS'
        layout.operator("armature.autoside_names", text="AutoName Top/Bottom").type = 'ZAXIS'
        layout.operator("armature.flip_names", text="Flip Names")
        layout.operator("armature.symmetrize")


class VIEW3D_MT_edit_armature_parent(Menu):
    bl_label = "Parent"

    def draw(self, context):
        layout = self.layout

        layout.operator("armature.parent_set", text="Make")
        layout.operator("armature.parent_clear", text="Clear")


class VIEW3D_MT_edit_armature_roll(Menu):
    bl_label = "Bone Roll"

    def draw(self, context):
        layout = self.layout

        layout.operator_menu_enum("armature.calculate_roll", "type")

        layout.separator(factor=1)

        layout.operator("transform.transform", text="Set Roll").mode = 'BONE_ROLL'
        layout.operator("armature.roll_clear")


class VIEW3D_MT_edit_armature_delete(Menu):
    bl_label = "Delete"

    def draw(self, context):
        layout = self.layout

        layout.operator("armature.delete", text="Delete Bones")

        layout.separator(factor=1)

        layout.operator("armature.dissolve", text="Dissolve")


# ********** GPencil Stroke Edit menu **********


class VIEW3D_MT_edit_gpencil(Menu):
    bl_label = "GPencil"

    def draw(self, context):
        tool_settings = context.tool_settings

        layout = self.layout

        layout.menu("VIEW3D_MT_undo_redo")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_gpencil_delete")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_gpencil_transform")
        layout.operator("transform.mirror", text="Mirror")
        layout.menu("GPENCIL_MT_snap")

        layout.separator(factor=1)

        layout.operator("gpencil.brush_paint", text="Sculpt Strokes").wait_for_input = True
        layout.prop_menu_enum(tool_settings.gpencil_sculpt, "tool", text="Sculpt Brush")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_object_animation")   # NOTE: provides keyingset access...
        layout.menu("VIEW3D_MT_edit_gpencil_interpolate")

        layout.separator(factor=1)

        layout.operator("gpencil.duplicate_move", text="Duplicate")
        layout.operator("gpencil.stroke_subdivide", text="Subdivide")

        layout.separator(factor=1)

        layout.operator_menu_enum("gpencil.stroke_join", "type", text="Join...")
        layout.operator("gpencil.stroke_flip", text="Flip Direction")

        layout.separator(factor=1)

        layout.operator("gpencil.copy", text="Copy")
        layout.operator("gpencil.paste", text="Paste")

        layout.separator(factor=1)

        layout.menu("VIEW3D_MT_edit_proportional")

        layout.separator(factor=1)

        layout.operator("gpencil.reveal")
        layout.operator("gpencil.hide", text="Show Active Layer Only").unselected = True
        layout.operator("gpencil.hide", text="Hide Active Layer").unselected = False

        layout.separator(factor=1)

        layout.operator_menu_enum("gpencil.move_to_layer", "layer", text="Move to Layer")
        layout.operator("gpencil.stroke_change_color", text="Move to Color")
        layout.operator_menu_enum("gpencil.stroke_arrange", "direction", text="Arrange Strokes...")

        layout.separator(factor=1)

        layout.operator_menu_enum("gpencil.convert", "type", text="Convert to Geometry...")


class VIEW3D_MT_edit_gpencil_transform(Menu):
    bl_label = "Transform"

    def draw(self, context):
        layout = self.layout

        layout.operator("transform.translate")
        layout.operator("transform.rotate")
        layout.operator("transform.resize", text="Scale")

        layout.separator(factor=1)

        layout.operator("transform.bend", text="Bend")
        layout.operator("transform.shear", text="Shear")
        layout.operator("transform.tosphere", text="To Sphere")
        layout.operator("transform.transform", text="Shrink Fatten").mode = 'GPENCIL_SHRINKFATTEN'

        layout.separator(factor=1)

        layout.operator("gpencil.reproject")


class VIEW3D_MT_edit_gpencil_interpolate(Menu):
    bl_label = "Interpolate"

    def draw(self, context):
        layout = self.layout

        layout.operator("gpencil.interpolate", text="Interpolate")
        layout.operator("gpencil.interpolate_sequence", text="Sequence")


# ********** Panel **********


class VIEW3D_PT_grease_pencil(GreasePencilDataPanel, Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "View"

    # NOTE: this is just a wrapper around the generic GP Panel


class VIEW3D_PT_grease_pencil_palettecolor(GreasePencilPaletteColorPanel, Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "View"

    # NOTE: this is just a wrapper around the generic GP Panel


class VIEW3D_PT_view3d_properties(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "View"
    bl_label = "View"

    def draw(self, context):
        layout = self.layout

        view = context.space_data

        col = layout.column()
        col.active = bool(view.region_3d.view_perspective != 'CAMERA' or view.region_quadviews)
        col.prop(view, "lens")
        col.label(text="Lock to Object:")
        col.prop(view, "lock_object", text="")
        lock_object = view.lock_object
        if lock_object:
            if lock_object.type == 'ARMATURE':
                col.prop_search(view, "lock_bone", lock_object.data,
                                "edit_bones" if lock_object.mode == 'EDIT'
                                else "bones",
                                text="")
        else:
            col.prop(view, "lock_cursor", text="Lock to Cursor")

        col = layout.column()
        col.prop(view, "lock_camera")

        col = layout.column(align=True)
        col.label(text="Clip:")
        col.prop(view, "clip_start", text="Start")
        col.prop(view, "clip_end", text="End")

        subcol = col.column(align=True)
        subcol.enabled = not view.lock_camera_and_layers
        subcol.label(text="Local Camera:")
        subcol.prop(view, "camera", text="")

        col = layout.column()
        col.prop(view, "show_transform_values")


class VIEW3D_PT_view3d_cursor(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "View"
    bl_label = "3D Cursor"

    def draw(self, context):
        layout = self.layout

        view = context.space_data
        layout.column().prop(view, "cursor_location", text="Location")

class VIEW3D_PT_view3d_stereo(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "View"
    bl_label = "Stereoscopy"
    bl_options = {'DEFAULT_CLOSED'}

    @classmethod
    def poll(cls, context):
        scene = context.scene
        return scene.render.use_multiview

    def draw(self, context):
        layout = self.layout
        view = context.space_data

        basic_stereo = context.scene.render.views_format == 'STEREO_3D'

        col = layout.column()
        col.row().prop(view, "stereo_3d_camera", expand=True)

        col.label(text="Display:")
        row = col.row()
        row.active = basic_stereo
        row.prop(view, "show_stereo_3d_cameras")
        row = col.row()
        row.active = basic_stereo
        split = row.split()
        split.prop(view, "show_stereo_3d_convergence_plane")
        split = row.split()
        split.prop(view, "stereo_3d_convergence_plane_alpha", text="Alpha")
        split.active = view.show_stereo_3d_convergence_plane
        row = col.row()
        split = row.split()
        split.prop(view, "show_stereo_3d_volume")
        split = row.split()
        split.prop(view, "stereo_3d_volume_alpha", text="Alpha")

class VIEW3D_PT_background_image(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "View"
    bl_label = "Background Images"
    bl_options = {'DEFAULT_CLOSED'}

    def draw_header(self, context):
        view = context.space_data

        self.layout.prop(view, "show_background_images", text="")

    def draw(self, context):
        layout = self.layout

        view = context.space_data
        use_multiview = context.scene.render.use_multiview

        col = layout.column()
        col.operator("view3d.background_image_add", text="Add Image")

        for i, bg in enumerate(view.background_images):
            layout.active = view.show_background_images
            box = layout.box()
            row = box.row(align=True)
            row.prop(bg, "show_expanded", text="", emboss=False)
            if bg.source == 'IMAGE' and bg.image:
                row.prop(bg.image, "name", text="", emboss=False)
            elif bg.source == 'MOVIE_CLIP' and bg.clip:
                row.prop(bg.clip, "name", text="", emboss=False)
            else:
                row.label(text="Not Set")

            if bg.show_background_image:
                row.prop(bg, "show_background_image", text="", emboss=False, icon='RESTRICT_VIEW_OFF')
            else:
                row.prop(bg, "show_background_image", text="", emboss=False, icon='RESTRICT_VIEW_ON')

            row.operator("view3d.background_image_remove", text="", emboss=False, icon='X').index = i

            box.prop(bg, "view_axis", text="Axis")

            if bg.show_expanded:
                row = box.row()
                row.prop(bg, "source", expand=True)

                has_bg = False
                if bg.source == 'IMAGE':
                    row = box.row()
                    row.template_ID(bg, "image", open="image.open")
                    if bg.image is not None:
                        box.template_image(bg, "image", bg.image_user, compact=True)
                        has_bg = True

                        if use_multiview and bg.view_axis in {'CAMERA', 'ALL'}:
                            box.prop(bg.image, "use_multiview")

                            column = box.column()
                            column.active = bg.image.use_multiview

                            column.label(text="Views Format:")
                            column.row().prop(bg.image, "views_format", expand=True)

                            sub = column.box()
                            sub.active = bg.image.views_format == 'STEREO_3D'
                            sub.template_image_stereo_3d(bg.image.stereo_3d_format)

                elif bg.source == 'MOVIE_CLIP':
                    box.prop(bg, "use_camera_clip")

                    column = box.column()
                    column.active = not bg.use_camera_clip
                    column.template_ID(bg, "clip", open="clip.open")

                    if bg.clip:
                        column.template_movieclip(bg, "clip", compact=True)

                    if bg.use_camera_clip or bg.clip:
                        has_bg = True

                    column = box.column()
                    column.active = has_bg
                    column.prop(bg.clip_user, "proxy_render_size", text="")
                    column.prop(bg.clip_user, "use_render_undistorted")

                if has_bg:
                    col = box.column()
                    col.prop(bg, "opacity", slider=True)
                    col.row().prop(bg, "draw_depth", expand=True)

                    if bg.view_axis in {'CAMERA', 'ALL'}:
                        col.row().prop(bg, "frame_method", expand=True)

                    box = col.box()
                    row = box.row()
                    row.prop(bg, "offset_x", text="X")
                    row.prop(bg, "offset_y", text="Y")

                    row = box.row()
                    row.prop(bg, "use_flip_x")
                    row.prop(bg, "use_flip_y")

                    row = box.row()
                    if bg.view_axis != 'CAMERA':
                        row.prop(bg, "rotation")
                        row.prop(bg, "size")

# ********** Popover **********

class VIEW3D_PT_layer(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Layer"
    bl_ui_units_x = 10

    def draw(self, context):
        layout = self.layout
        layout.label("Layers")
        layout.template_layer_layout_object(2, 2)


class VIEW3D_PT_game_layers(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Pinned Game Layers"
    bl_ui_units_x = 10

    def draw(self, context):
        layout = self.layout
        gs = context.scene.game_settings
        row = layout.row()
        row.label("Pinned Game Layers", icon='PINNED')
        if any(gs.start_layers):
            row.operator("view3d.game_layers_unpin", text="", icon='X', emboss=False)
        layout.template_layer_layout_game(2, 2)
        if not any(gs.start_layers):
            layout.label("None pinned: Play uses the visible layers")


class VIEW3D_OT_game_layers_unpin(bpy.types.Operator):
    """Unpin all game layers (Play uses the visible layers again)"""
    bl_idname = "view3d.game_layers_unpin"
    bl_label = "Unpin Game Layers"
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        context.scene.game_settings.start_layers = [False] * 20
        return {'FINISHED'}


class VIEW3D_PT_shading(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Shading"
    bl_ui_units_x = 23

    @classmethod
    def get_shading(cls, context):
        # Get settings from 3D viewport or OpenGL render engine
        view = context.space_data
        if view.type == 'VIEW_3D':
            return view.shading
        else:
            return context.scene.display.shading

    def draw(self, context):
        layout = self.layout

        view = context.space_data
        scene = context.scene
        obj = context.object
        fx_settings = view.fx_settings

        solid_like = view.viewport_shade not in {'BOUNDBOX', 'WIREFRAME'}

        # Duas colunas: em uma só, o popover não cabe na tela quando abre a partir da barra flutuante de baixo.
        row = layout.row()
        left = row.column()
        right = row.column()

        # Seções como no Blender 5, com o conteúdo do jogo.
        left.label(text="Viewport Shading")
        # Todos os modos, inclusive Texture e Bounding Box, que não têm botão na barra.
        left.prop(view, "viewport_shade", text="")
        col = left.column()
        col.label(text="Lighting")
        if view.viewport_shade == 'MATERIAL':
            draw_environment_preview(col, view)
        else:
            col.prop(view, "show_world")

        col = right.column()
        col.label(text="Game Preview")
        if solid_like:
            col.prop(view, "show_mist")
            sub = col.column()
            sub.active = view.region_3d.view_perspective == 'CAMERA'
            # use_dof is the Blender Render viewport DOF; the game draws Camera > Game FX, which is use_camera_dof.
            sub.prop(fx_settings, "use_camera_dof", text="Depth Of Field")
            if scene.render.engine != 'BLENDER_GAME':
                sub.prop(fx_settings, "use_dof", text="Viewport DOF (Blender)")
            sub.prop(fx_settings, "use_camera_motion_blur")
            sub.prop(fx_settings, "use_camera_lens")
            col.prop(fx_settings, "use_game_compositor")
            col.prop(fx_settings, "use_game_2d_filters")
            col.prop(fx_settings, "use_game_taa")
            col.prop(fx_settings, "use_game_ssgi")
            col.prop(fx_settings, "use_game_particles")
            col.prop(context.scene, "range_ui_preview")
            col.prop(context.scene, "range_video_preview")
        col.prop(view, "show_invisible_lods")

        right.separator()
        col = right.column()
        col.label(text="Display")
        if solid_like:
            col.prop(view, "show_backface_culling")
        if view.viewport_shade in {'MATERIAL', 'TEXTURED'}:
            col.prop(view, "show_tessellation")
            col.prop(view, "use_world_cube")
            col.prop(view, "use_adaptive_quality")
        col.prop(view, "show_icon_components", text="Component Icons")

        if view.viewport_shade == 'SOLID':
            left.prop(view, "show_textured_solid")
            left.prop(view, "use_matcap")
            if view.use_matcap:
                left.template_icon_view(view, "matcap_icon")
        if view.viewport_shade == 'TEXTURED' or context.mode == 'PAINT_TEXTURE':
            if scene.render.use_shading_nodes:
                left.prop(view, "show_textured_shadeless")

        if view.viewport_shade not in {'BOUNDBOX', 'WIREFRAME'}:
            if obj and obj.mode == 'EDIT':
                left.prop(view, "show_occlude_wire")


class VIEW3D_PT_empty_hud_base:
    """Popovers do Empty HUD (barra no topo da viewport quando o objeto ativo é um Empty)."""
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_ui_units_x = 14

    @classmethod
    def poll(cls, context):
        ob = context.active_object
        return ob is not None and ob.type == 'EMPTY'


class VIEW3D_PT_empty_hud_empty(VIEW3D_PT_empty_hud_base, Panel):
    bl_label = "Empty"

    def draw(self, context):
        layout = self.layout
        ob = context.active_object

        layout.prop(ob, "empty_draw_type", text="Display")
        layout.prop(ob, "empty_draw_size", text="Size")
        if ob.empty_draw_type == 'IMAGE':
            layout.template_ID(ob, "data", open="image.open", unlink="object.unlink_data")
            layout.prop(ob, "color", text="Transparency", index=3, slider=True)
            row = layout.row(align=True)
            row.prop(ob, "empty_image_offset", text="Offset X", index=0)
            row.prop(ob, "empty_image_offset", text="Y", index=1)
        layout.separator()
        view = context.space_data
        layout.prop(view, "show_empty_hud", text="Empty HUD")
        row = layout.row(align=True)
        row.prop(view, "show_empty_hud_empty", text="Empty", toggle=True)
        row.prop(view, "show_empty_hud_reverb", text="Reverb", toggle=True)
        row.prop(view, "show_empty_hud_lightning", text="Lightning", toggle=True)


class VIEW3D_PT_empty_hud_reverb(VIEW3D_PT_empty_hud_base, Panel):
    bl_label = "Reverb Area"

    def draw(self, context):
        layout = self.layout
        ob = context.active_object
        ra = ob.reverb_area

        layout.prop(ob, "use_reverb_area", text="Reverb Area")
        col = layout.column()
        col.active = ob.use_reverb_area
        col.prop(ra, "preset")
        col.prop(ra, "shape")
        col.prop(ob, "empty_draw_size", text="Size")
        col.prop(ra, "inner_factor", slider=True)
        col.prop(ra, "priority")
        row = col.row(align=True)
        row.prop(ra, "use_filter")
        sub = row.row(align=True)
        sub.active = ra.use_filter
        sub.prop(ra, "filter_type", text="")


class VIEW3D_PT_empty_hud_lightning(VIEW3D_PT_empty_hud_base, Panel):
    bl_label = "Lightning"

    def draw(self, context):
        layout = self.layout
        ob = context.active_object
        ls = ob.lightning

        layout.prop(ob, "use_lightning", text="Lightning")
        col = layout.column()
        col.active = ob.use_lightning
        row = col.row(align=True)
        row.prop(ls, "shape", text="")
        row.prop(ob, "empty_draw_size", text="Size")
        col.prop(ls, "target")
        sub = col.column()
        sub.active = ls.target is None
        sub.prop(ls, "height")
        sub.prop(ls, "use_hit_ground")
        col.row().prop(ls, "mode", expand=True)
        if ls.mode == 'AUTOMATIC':
            col.prop(ls, "rate")
            col.prop(ls, "big_chance", slider=True)


class VIEW3D_PT_light_hud_base:
    """Popovers do Light HUD (barra no topo da viewport quando o objeto ativo é uma luz)."""
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_ui_units_x = 14

    @classmethod
    def poll(cls, context):
        ob = context.active_object
        return ob is not None and ob.type == 'LAMP'


class VIEW3D_PT_light_hud_light(VIEW3D_PT_light_hud_base, Panel):
    bl_label = "Light"

    def draw(self, context):
        layout = self.layout
        lamp = context.active_object.data

        layout.row().prop(lamp, "type", expand=True)
        row = layout.row()
        row.prop(lamp, "color", text="")
        if lamp.type == 'HEMI':
            row.prop(lamp, "second_color", text="")
        layout.prop(lamp, "energy")

        if lamp.type in {'POINT', 'SPOT'}:
            row = layout.row()
            row.prop(lamp, "falloff_type", text="")
            row.prop(lamp, "distance")
            if lamp.falloff_type == 'LINEAR_QUADRATIC_WEIGHTED':
                row = layout.row(align=True)
                row.prop(lamp, "linear_attenuation", slider=True, text="Linear")
                row.prop(lamp, "quadratic_attenuation", slider=True, text="Quadratic")
            elif lamp.falloff_type == 'INVERSE_COEFFICIENTS':
                row = layout.row(align=True)
                row.prop(lamp, "constant_coefficient", text="Const")
                row.prop(lamp, "linear_coefficient", text="Linear")
                row.prop(lamp, "quadratic_coefficient", text="Quad")
            elif lamp.falloff_type == 'INVSQUARE_CUTOFF':
                row = layout.row(align=True)
                row.prop(lamp, "radius", text="Radius")
                row.prop(lamp, "cutoff_threshold", text="CutOff")
        elif lamp.type in {'AREA', 'HEMI'}:
            layout.prop(lamp, "distance")

        if lamp.type == 'SPOT':
            row = layout.row(align=True)
            row.prop(lamp, "spot_size", text="Cone")
            row.prop(lamp, "spot_blend", text="Blend", slider=True)
        elif lamp.type == 'AREA':
            layout.row().prop(lamp, "shape", expand=True)
            row = layout.row(align=True)
            row.prop(lamp, "size", text="Size X" if lamp.shape == 'RECTANGLE' else "Size")
            if lamp.shape == 'RECTANGLE':
                row.prop(lamp, "size_y", text="Y")

        row = layout.row()
        row.prop(lamp, "use_specular")
        row.prop(lamp, "use_diffuse")


class VIEW3D_PT_light_hud_shadow(VIEW3D_PT_light_hud_base, Panel):
    bl_label = "Shadow"

    @classmethod
    def poll(cls, context):
        ob = context.active_object
        return ob is not None and ob.type == 'LAMP' and ob.data.type in {'POINT', 'SUN', 'SPOT', 'AREA'}

    def draw(self, context):
        layout = self.layout
        lamp = context.active_object.data

        layout.prop(lamp, "use_shadow", text="Use Shadow")
        col = layout.column()
        col.active = lamp.use_shadow
        if lamp.type == 'POINT':
            col.label(text="Point shadow costs 6 render passes per frame", icon='ERROR')

        row = col.row()
        row.prop(lamp, "shadow_color", text="")
        if lamp.type != 'POINT':
            row.prop(lamp, "static_shadow")
        if lamp.type == 'SUN':
            col.prop(lamp, "use_csm_shadow", text="Cascaded Shadow Mapping")
            col.prop(lamp, "shadow_blend", text="Shadow Fade", slider=True)
            col.prop(lamp, "shadow_frustum_size", text="Frustum Size")
        if hasattr(lamp, "shadow_size_preset") and not (lamp.type == 'SUN' and lamp.use_csm_shadow):
            col.prop(lamp, "shadow_size_preset", text="Size")
            if lamp.shadow_size_preset == 'CUSTOM':
                col.prop(lamp, "shadow_buffer_size", text="Custom Size")
        if lamp.type != 'POINT':
            row = col.row(align=True)
            row.prop_enum(lamp, "shadow_filter", "NONE", text="Hard")
            row.prop_enum(lamp, "shadow_filter", "PCF", text="Soft")
            row.prop_enum(lamp, "shadow_filter", "PCF_PENUMBRA", text="Realistic")
        row = col.row(align=True)
        row.prop(lamp, "shadow_buffer_bias", text="Bias")
        row.prop(lamp, "shadow_buffer_slope_bias", text="Slope")
        row = col.row(align=True)
        row.prop(lamp, "shadow_buffer_clip_start", text="Clip Start")
        row.prop(lamp, "shadow_buffer_clip_end", text="Clip End")
        if lamp.type in {'SPOT', 'POINT'}:
            col.prop(lamp, "use_auto_shadow_update", text="Auto Update")


class VIEW3D_PT_light_hud_display(VIEW3D_PT_light_hud_base, Panel):
    bl_label = "Display"

    def draw(self, context):
        layout = self.layout
        lamp = context.active_object.data

        if lamp.type == 'SPOT':
            layout.prop(lamp, "show_cone")
        if lamp.type in {'POINT', 'SUN', 'SPOT'}:
            layout.prop(lamp, "show_shadow_box",
                        text="Show Shadow Sphere" if lamp.type == 'POINT' else "Show Shadow Box")
        layout.prop(lamp, "use_negative")
        layout.prop(lamp, "use_own_layer", text="This Layer Only")
        view = context.space_data
        layout.prop(view, "show_light_hud", text="Light HUD")
        row = layout.row(align=True)
        row.prop(view, "show_light_hud_light", text="Light", toggle=True)
        row.prop(view, "show_light_hud_shadow", text="Shadow", toggle=True)
        row.prop(view, "show_light_hud_display", text="Display", toggle=True)


class VIEW3D_PT_camera_hud_base:
    """Popovers do Camera HUD (barra no topo da viewport em vista de câmera)."""
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_ui_units_x = 14

    @classmethod
    def poll(cls, context):
        cam = context.space_data.camera
        return cam is not None and cam.type == 'CAMERA'


class VIEW3D_PT_camera_hud_lens(VIEW3D_PT_camera_hud_base, Panel):
    bl_label = "Lens"

    def draw(self, context):
        layout = self.layout
        cam = context.space_data.camera.data

        row = layout.row()
        row.prop_enum(cam, "type", 'PERSP')
        row.prop_enum(cam, "type", 'ORTHO')

        col = layout.column()
        if cam.type == 'ORTHO':
            col.prop(cam, "ortho_scale")
        else:
            row = col.row()
            row.prop(cam, "angle" if cam.lens_unit == 'FOV' else "lens")
            row.prop(cam, "lens_unit", text="")

        row = layout.row(align=True)
        row.prop(cam, "clip_start", text="Near")
        row.prop(cam, "clip_end", text="Far")
        row = layout.row(align=True)
        row.prop(cam, "shift_x", text="Shift X")
        row.prop(cam, "shift_y", text="Y")
        row = layout.row(align=True)
        row.prop(cam, "sensor_width", text="Sensor")
        row.prop(cam, "sensor_fit", text="")


class VIEW3D_PT_camera_hud_focus(VIEW3D_PT_camera_hud_base, Panel):
    bl_label = "Focus"

    def draw(self, context):
        layout = self.layout
        cam = context.space_data.camera.data
        fx = cam.game_fx

        layout.prop(fx, "focus_mode", expand=True)
        if fx.focus_mode == 'MANUAL':
            layout.prop(cam.gpu_dof, "focus_distance", text="Distance")
        elif fx.focus_mode == 'OBJECT':
            layout.prop(cam, "dof_object", text="Object")
        elif fx.focus_mode == 'PROPERTY':
            layout.prop(fx, "focus_property", text="Property")
        else:
            layout.prop(fx, "focus_screen")
        row = layout.row(align=True)
        row.prop(fx, "focus_range", text="Range")
        row.prop(fx, "focus_smooth", text="Smooth")

        layout.separator()
        layout.label(text="Tracking")
        layout.prop(fx, "track_mode", expand=True)
        if fx.track_mode != 'OFF':
            col = layout.column(align=True)
            col.prop(fx, "track_speed")
            col.prop(fx, "track_limit")
            col.prop(fx, "track_deadzone")


class VIEW3D_PT_camera_hud_effects(VIEW3D_PT_camera_hud_base, Panel):
    bl_label = "Effects"

    def draw(self, context):
        layout = self.layout
        view = context.space_data
        cam = view.camera.data
        fx = cam.game_fx
        view_fx = view.fx_settings

        layout.label(text="Depth of Field")
        layout.prop(fx, "use_dof")
        if fx.use_dof:
            layout.prop(fx, "dof_quality", expand=True)
            col = layout.column(align=True)
            col.prop(fx, "dof_blur")
            col.prop(cam.gpu_dof, "blades")

        layout.prop(fx, "use_speed_blur")
        if fx.use_speed_blur:
            col = layout.column(align=True)
            col.prop(fx, "speed_blur_strength")
            col.prop(fx, "speed_blur_max_speed")
        layout.prop(fx, "use_directional_blur")
        if fx.use_directional_blur:
            col = layout.column(align=True)
            col.prop(fx, "directional_blur_strength")
            col.prop(fx, "directional_blur_max")

        layout.separator()
        layout.label(text="Lens")
        row = layout.row()
        row.prop(fx, "use_cat_eye", text="Bokeh", toggle=True)
        row.prop(fx, "use_chromatic", text="Aberration", toggle=True)
        row.prop(fx, "use_vignette", text="Vignette", toggle=True)
        if fx.use_chromatic:
            layout.prop(fx, "chromatic_strength")
        if fx.use_vignette:
            col = layout.column(align=True)
            col.prop(fx, "vignette_strength")
            col.prop(fx, "vignette_radius")
            col.prop(fx, "fisheye_strength")

        layout.separator()
        layout.label(text="Shake")
        col = layout.column(align=True)
        col.prop(fx, "shake_amplitude", text="Amplitude")
        col.prop(fx, "shake_frequency", text="Frequency")

        layout.separator()
        layout.label(text="Preview in Viewport")
        col = layout.column(align=True)
        col.prop(view_fx, "use_camera_dof")
        col.prop(view_fx, "use_camera_motion_blur")
        col.prop(view_fx, "use_camera_lens")


class VIEW3D_PT_camera_hud_display(VIEW3D_PT_camera_hud_base, Panel):
    bl_label = "Display"

    def draw(self, context):
        layout = self.layout
        cam = context.space_data.camera.data

        row = layout.row()
        row.prop(cam, "show_passepartout", text="Passepartout")
        sub = row.row()
        sub.active = cam.show_passepartout
        sub.prop(cam, "passepartout_alpha", text="Alpha", slider=True)
        layout.prop(cam, "show_safe_areas")
        layout.prop_menu_enum(cam, "show_guide")
        row = layout.row()
        row.prop(cam, "show_limits", text="Limits")
        row.prop(cam, "show_mist", text="Mist")
        layout.prop(cam, "draw_size", text="Size")
        view = context.space_data
        layout.prop(view, "show_camera_hud", text="Camera HUD")
        row = layout.row(align=True)
        row.prop(view, "show_camera_hud_lens", text="Lens", toggle=True)
        row.prop(view, "show_camera_hud_focus", text="Focus", toggle=True)
        row.prop(view, "show_camera_hud_effects", text="Effects", toggle=True)
        row.prop(view, "show_camera_hud_display", text="Display", toggle=True)
        row.prop(view, "show_camera_hud_viewport", text="Viewport", toggle=True)


class VIEW3D_PT_camera_hud_viewport(VIEW3D_PT_camera_hud_base, Panel):
    bl_label = "Viewport"

    def draw(self, context):
        layout = self.layout
        cam = context.space_data.camera.data
        viewport = cam.viewport

        layout.prop(cam, "use_viewport", text="Custom Viewport")
        col = layout.column()
        col.active = cam.use_viewport

        for items in (
            (('FULL', "Full Screen"), ('PICTURE_IN_PICTURE', "Picture-in-Picture")),
            (('LEFT', "Left"), ('RIGHT', "Right"), ('TOP', "Top"), ('BOTTOM', "Bottom")),
            (('TOP_LEFT', "Top Left"), ('TOP_RIGHT', "Top Right")),
            (('BOTTOM_LEFT', "Bottom Left"), ('BOTTOM_RIGHT', "Bottom Right")),
        ):
            row = col.row(align=True)
            for preset, text in items:
                row.operator("camera.game_viewport_preset", text=text).preset = preset

        row = col.row(align=True)
        row.prop(viewport, "left_ratio", text="Left")
        row.prop(viewport, "right_ratio", text="Right")
        row = col.row(align=True)
        row.prop(viewport, "bottom_ratio", text="Bottom")
        row.prop(viewport, "top_ratio", text="Top")
        if viewport.left_ratio >= viewport.right_ratio or viewport.bottom_ratio >= viewport.top_ratio:
            col.label(text="Left/Bottom must be lower than Right/Top", icon='ERROR')


class VIEW3D_PT_overlay(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Overlay"
    bl_ui_units_x = 12

    def draw(self, context):
        layout = self.layout

        with_freestyle = bpy.app.build_options.freestyle
        view = context.space_data
        scene = context.scene
        mesh = context.active_object.data if context.active_object else None
        curve = mesh
        statvis = context.tool_settings.statvis

        prefs = context.user_preferences.view
        layout.label(text="Viewport Overlays")

        # Antes ficavam soltos no cabeçalho: Real-time shading e Show Only Render.
        row = layout.row(align=True)
        row.prop(view, "realtime_viewport_shading", text="Realtime", icon='RESTRICT_RENDER_OFF', toggle=True)
        row.prop(view, "show_only_render", text="Only Render",
                 icon='RESTRICT_VIEW_ON' if view.show_only_render else 'RESTRICT_VIEW_OFF', toggle=True)

        layout.separator()

        # Guides (Blender 5): grade, eixos e escala.
        layout.label(text="Guides")
        split = layout.split(factor=0.5)
        split.prop(view, "show_floor", text="Grid")
        row = split.row(align=True)
        row.prop(view, "show_axis_x", text="X", toggle=True)
        row.prop(view, "show_axis_y", text="Y", toggle=True)
        row.prop(view, "show_axis_z", text="Z", toggle=True)
        sub = layout.column(align=True)
        sub.active = bool(view.show_floor or view.region_quadviews or not view.region_3d.is_perspective)
        row = sub.row(align=True)
        row.prop(view, "grid_scale", text="Scale")
        subsub = row.row(align=True)
        subsub.active = scene.unit_settings.system == 'NONE'
        subsub.prop(view, "grid_subdivisions", text="Subdivisions")
        subsub = sub.row(align=True)
        subsub.active = view.show_floor
        subsub.prop(view, "grid_lines", text="Floor Lines")

        layout.separator()

        # Text: nome da vista e do objeto no canto da viewport.
        layout.label(text="Text")
        split = layout.split(factor=0.5)
        col = split.column()
        col.prop(prefs, "show_view_name", text="View Name")
        col.prop(view, "show_stats", text="Statistics")
        split.column().prop(prefs, "show_object_info", text="Object Info")
        layout.prop(view, "show_camera_hud", text="Camera HUD")
        row = layout.row(align=True)
        row.prop(view, "show_camera_hud_lens", text="Lens", toggle=True)
        row.prop(view, "show_camera_hud_focus", text="Focus", toggle=True)
        row.prop(view, "show_camera_hud_effects", text="Effects", toggle=True)
        row.prop(view, "show_camera_hud_display", text="Display", toggle=True)
        row.prop(view, "show_camera_hud_viewport", text="Viewport", toggle=True)
        layout.prop(view, "show_light_hud", text="Light HUD")
        row = layout.row(align=True)
        row.prop(view, "show_light_hud_light", text="Light", toggle=True)
        row.prop(view, "show_light_hud_shadow", text="Shadow", toggle=True)
        row.prop(view, "show_light_hud_display", text="Display", toggle=True)
        layout.prop(view, "show_empty_hud", text="Empty HUD")
        row = layout.row(align=True)
        row.prop(view, "show_empty_hud_empty", text="Empty", toggle=True)
        row.prop(view, "show_empty_hud_reverb", text="Reverb", toggle=True)
        row.prop(view, "show_empty_hud_lightning", text="Lightning", toggle=True)

        layout.separator()

        layout.label(text="Objects")
        split = layout.split(factor=0.5)
        col = split.column()
        col.prop(view, "show_outline_selected", text="Outline Selected")
        col.prop(view, "show_relationship_lines", text="Relationship Lines")
        col = split.column()
        col.prop(view, "show_all_objects_origin", text="Origins (All)")
        if hasattr(context.window_manager, "range_component_gizmos"):
            layout.prop(context.window_manager, "range_component_gizmos", text="Components")

        layout.separator()

        # Mesh Overlay
        if context.active_object and context.mode == 'EDIT_MESH':
            split = layout.split()
            split.use_property_split = True
            split.use_property_decorate = False

            col = split.column()
            sub = col.column(align=True)
            sub.prop(mesh, "show_faces", text="Faces")
            sub.prop(mesh, "show_edges", text="Edges")
            sub.prop(mesh, "show_edge_crease", text="Creases")
            sub.prop(mesh, "show_edge_seams", text="Seams")
            sub.prop(mesh, "show_weight", text="Weight")
            sub.prop(mesh, "show_edge_sharp", text="Sharp", text_ctxt=i18n_contexts.plural)
            sub.prop(mesh, "show_edge_bevel_weight", text="Bevel")
            if with_freestyle:
                sub.prop(mesh, "show_freestyle_edge_marks", text="Edge Marks")
                sub.prop(mesh, "show_freestyle_face_marks", text="Face Marks")

            col = split.column()
            sub = col.column(align=True)
            sub.prop(mesh, "show_extra_edge_length", text="Length")
            sub.prop(mesh, "show_extra_edge_angle", text="Angle")
            sub = col.column(align=True)
            sub.prop(mesh, "show_extra_face_area", text="Area")
            sub.prop(mesh, "show_extra_face_angle", text="Angle")

            layout.separator()

            col = layout.column(align=True)
            col.label(text="Normals")
            row = col.row(align=True)

            row.prop(mesh, "show_normal_vertex", text="", icon='VERTEXSEL')
            row.prop(mesh, "show_normal_loop", text="", icon='LOOPSEL')
            row.prop(mesh, "show_normal_face", text="", icon='FACESEL')

            sub = row.row(align=True)
            sub.active = mesh.show_normal_vertex or mesh.show_normal_face or mesh.show_normal_loop
            sub.prop(scene.tool_settings, "normal_size", text="Size")

            layout.separator()

            if context.user_preferences.view.show_developer_ui:
                layout.prop(mesh, "show_extra_indices")

            layout.separator()

        # Curve Overlay
        if context.active_object and context.mode == 'EDIT_CURVE':
            col = layout.column()
            col.use_property_split = True
            col.use_property_decorate = False

            sub = col.column(align=True)
            sub.prop(curve, "show_handles", text="Handles")
            sub.prop(curve, "show_normal_face", text="Normals")

            layout.prop(scene.tool_settings, "normal_size", text="Size")

            layout.separator()
        
        # Motion Treck
        layout.prop(view, "show_reconstruction", text="Motion Tracking")
        if view.show_reconstruction:
            col = layout.column()
            col.use_property_split = True
            col.use_property_decorate = False
            
            sub = col.column(align=True)
            sub.prop(view, "show_camera_path", text="Camera Path")
            sub.prop(view, "show_bundle_names", text="3D Marker Names")

            col = layout.column(align=True)
            col.label(text="Tracks")
            row = col.row(align=True)
            row.prop(view, "tracks_draw_type", text="")
            row.prop(view, "tracks_draw_size", text="Size")

            layout.separator()
        
        # Mesh Stat Visualizer
        if context.active_object and context.mode == 'EDIT_MESH':
            layout.prop(mesh, "show_statvis", text="Mesh Analysis")
            if mesh.show_statvis:
                row = layout.row(align=True)
                row.label("Type")
                row.prop(statvis, "type", text="")
                statvis_type = statvis.type
                if statvis_type == 'OVERHANG':
                    row = layout.row(align=True)
                    row.prop(statvis, "overhang_min", text="")
                    row.prop(statvis, "overhang_max", text="")
                    layout.row().prop(statvis, "overhang_axis", expand=True)
                elif statvis_type == 'THICKNESS':
                    row = layout.row(align=True)
                    row.prop(statvis, "thickness_min", text="")
                    row.prop(statvis, "thickness_max", text="")
                    layout.prop(statvis, "thickness_samples")
                elif statvis_type == 'INTERSECT':
                    pass
                elif statvis_type == 'DISTORT':
                    row = layout.row(align=True)
                    row.prop(statvis, "distort_min", text="")
                    row.prop(statvis, "distort_max", text="")
                elif statvis_type == 'SHARP':
                    row = layout.row(align=True)
                    row.prop(statvis, "sharp_min", text="")
                    row.prop(statvis, "sharp_max", text="")

            layout.separator()


class VIEW3D_PT_gizmo(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Gizmo"
    bl_ui_units_x = 8

    def draw(self, context):
        layout = self.layout
        view = context.space_data
        prefs = context.user_preferences.view

        # Só Viewport Gizmos; mover/girar/escala são botões soltos junto ao toggle do gizmo.
        layout.label(text="Viewport Gizmos")
        row = layout.row(align=True)
        row.prop(prefs, "show_mini_axis", text="Navigate")
        sub = row.row(align=True)
        sub.active = prefs.show_mini_axis
        sub.prop(prefs, "mini_axis_size", text="Size")
        layout.prop(view, "show_game_controls_in_header", text="Game Buttons in Header")
        layout.prop(view, "show_tool_controls_in_header", text="Tool Buttons in Header")
        if view.show_game_controls_in_header or view.show_tool_controls_in_header:
            layout.prop(view, "use_header_controls_center", text="Center Controls in Header")
        layout.prop(view, "show_floating_debug_controls", text="Floating Debug Controls")
        layout.prop(prefs, "show_paint_hints", text="Paint Shortcut Hints")

        # Demais opções do menu do botão direito no cabeçalho.
        area = context.area
        layout.separator()
        layout.prop(area, "use_collapse_header_menus", text="Collapse Menus")
        layout.prop(area, "use_hide_header_menus", text="Hide Menus")
        layout.separator()
        # O padrão do popover é a região da janela; estes agem no cabeçalho.
        layout.operator_context = 'INVOKE_DEFAULT'
        layout.operator("screen.region_flip", text="Flip Header")
        layout.operator("screen.screen_full_area",
                        text="Tile Area" if context.screen.show_fullscreen else "Maximize Area")


class VIEW3D_PT_pivot_point(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Pivot Point"
    bl_ui_units_x = 8

    def draw(self, context):
        view = context.space_data
        obj = context.active_object
        mode = context.mode

        layout = self.layout
        col = layout.column()
        col.label(text="Transform Pivot Point")
        col.prop(view, "pivot_point", expand=True)

        if (obj is None) or (mode in {'OBJECT', 'POSE', 'WEIGHT_PAINT'}):
            col.separator()

            col.prop(
                view,
                "use_pivot_point_align",
                text="Only Locations",
                toggle=False
            )


_OBJECT_TYPE_ITEMS = (
    ('MESH', "Mesh", 'OUTLINER_OB_MESH'),
    ('CURVE', "Curve", 'OUTLINER_OB_CURVE'),
    ('SURFACE', "Surface", 'OUTLINER_OB_SURFACE'),
    ('META', "Meta", 'OUTLINER_OB_META'),
    ('FONT', "Text", 'OUTLINER_OB_FONT'),
    ('ARMATURE', "Armature", 'OUTLINER_OB_ARMATURE'),
    ('LATTICE', "Lattice", 'OUTLINER_OB_LATTICE'),
    ('EMPTY', "Empty", 'OUTLINER_OB_EMPTY'),
    ('LAMP', "Light", 'OUTLINER_OB_LAMP'),
    ('CAMERA', "Camera", 'OUTLINER_OB_CAMERA'),
    ('SPEAKER', "Speaker", 'OUTLINER_OB_SPEAKER'),
)


class VIEW3D_OT_object_type_toggle(bpy.types.Operator):
    """Toggle selectability or visibility of all objects of this type"""
    bl_idname = "view3d.object_type_toggle"
    bl_label = "Toggle Object Type"
    bl_options = {'REGISTER', 'UNDO'}

    object_type = bpy.props.StringProperty()
    attribute = bpy.props.EnumProperty(items=(('hide_select', "Select", ""), ('hide', "Visibility", "")))

    def execute(self, context):
        objs = [ob for ob in context.scene.objects if ob.type == self.object_type]
        if not objs:
            return {'CANCELLED'}
        # Se algum está liberado, trava/esconde todos; senão libera todos.
        value = not all(getattr(ob, self.attribute) for ob in objs)
        for ob in objs:
            setattr(ob, self.attribute, value)
            if value and ob.select:
                ob.select = False
        return {'FINISHED'}


class VIEW3D_PT_object_type_visibility(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Selectability & Visibility"
    bl_ui_units_x = 9

    def draw(self, context):
        layout = self.layout
        layout.label(text="Selectability & Visibility")

        by_type = {}
        for ob in context.scene.objects:
            by_type.setdefault(ob.type, []).append(ob)

        col = layout.column(align=True)
        for type_id, label, icon in _OBJECT_TYPE_ITEMS:
            objs = by_type.get(type_id)
            row = col.row(align=True)
            row.active = bool(objs)
            row.label(text=label, icon=icon)
            locked = bool(objs) and all(ob.hide_select for ob in objs)
            hidden = bool(objs) and all(ob.hide for ob in objs)
            op = row.operator("view3d.object_type_toggle", text="", emboss=False,
                              icon='RESTRICT_SELECT_ON' if locked else 'RESTRICT_SELECT_OFF')
            op.object_type = type_id
            op.attribute = 'hide_select'
            op = row.operator("view3d.object_type_toggle", text="", emboss=False,
                              icon='RESTRICT_VIEW_ON' if hidden else 'RESTRICT_VIEW_OFF')
            op.object_type = type_id
            op.attribute = 'hide'


class VIEW3D_OT_proportional_toggle(bpy.types.Operator):
    """Turn proportional editing on or off, keeping the last mode (Connected, Projected)"""
    bl_idname = "view3d.proportional_toggle"
    bl_label = "Proportional Editing"
    bl_options = {'REGISTER', 'UNDO'}

    _last_mode = 'ENABLED'

    def execute(self, context):
        ts = context.tool_settings
        if ts.proportional_edit == 'DISABLED':
            ts.proportional_edit = VIEW3D_OT_proportional_toggle._last_mode
        else:
            VIEW3D_OT_proportional_toggle._last_mode = ts.proportional_edit
            ts.proportional_edit = 'DISABLED'
        return {'FINISHED'}


class VIEW3D_PT_proportional_edit(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Proportional Editing"
    bl_ui_units_x = 8

    def draw(self, context):
        layout = self.layout
        ts = context.tool_settings

        layout.label(text="Proportional Editing")
        col = layout.column(align=True)
        col.prop(ts, "proportional_edit_falloff", expand=True)

        layout.separator()
        mode = ts.proportional_edit
        col = layout.column()
        col.active = mode != 'DISABLED'
        # Connected/Projected como opções do modo ligado (Blender 5).
        for value, label in (('CONNECTED', "Connected Only"), ('PROJECTED', "Projected from View")):
            op = col.operator("wm.context_set_enum", text=label,
                              icon='CHECKBOX_HLT' if mode == value else 'CHECKBOX_DEHLT', emboss=False)
            op.data_path = "tool_settings.proportional_edit"
            op.value = 'ENABLED' if mode == value else value
        col.prop(ts, "proportional_size", text="Proportional Size")


class VIEW3D_PT_snapping(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Snapping"

    def draw(self, context):
        toolsettings = context.tool_settings
        snap_elements = toolsettings.snap_element
        obj = context.active_object
        object_mode = 'OBJECT' if obj is None else obj.mode

        layout = self.layout
        col = layout.column()

        # Ordem do Blender 5: Snap Base, Snap Target em lista, depois as opções.
        col.label(text="Snap Base")
        row = col.row(align=True)
        row.active = snap_elements != {'INCREMENT'}
        row.prop(toolsettings, "snap_target", expand=True)

        col.label(text="Snap Target")
        sub = col.column(align=True)
        sub.prop(toolsettings, "snap_element", expand=True)

        col.separator()
        if 'INCREMENT' in snap_elements:
            col.prop(toolsettings, "use_snap_grid_absolute", text="Absolute Increment Snap")

        if snap_elements != {'INCREMENT'}:
            if obj:
                if object_mode == 'EDIT':
                    col.prop(toolsettings, "use_snap_self")
                if object_mode in {'OBJECT', 'POSE', 'EDIT'}:
                    col.prop(toolsettings, "use_snap_align_rotation", text="Align Rotation to Target")
            col.prop(toolsettings, "use_snap_backface_culling")

            col.separator()
            col.label(text="Target Selection")
            col.prop(toolsettings, "use_snap_selectable", icon='RESTRICT_SELECT_OFF', toggle=True)

            if 'FACE' in snap_elements:
                col.prop(toolsettings, "use_snap_project", text="Project Elements")

            if 'VOLUME' in snap_elements:
                col.prop(toolsettings, "use_snap_peel_object")

class VIEW3D_PT_meshdisplay(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Mesh Display"
    bl_ui_units_x = 8

    @classmethod
    def poll(cls, context):
        # The active object check is needed because of local-mode
        return (context.active_object and (context.mode == 'EDIT_MESH'))

    def draw(self, context):
        layout = self.layout
        with_freestyle = bpy.app.build_options.freestyle

        mesh = context.active_object.data
        scene = context.scene

        split = layout.split()

        col = split.column()
        col.label(text="Overlays:")
        col.prop(mesh, "show_faces", text="Faces")
        col.prop(mesh, "show_edges", text="Edges")
        col.prop(mesh, "show_edge_crease", text="Creases")
        if with_freestyle:
            col.prop(mesh, "show_edge_seams", text="Seams")

        layout.prop(mesh, "show_weight")

        col = split.column()
        col.label()
        if not with_freestyle:
            col.prop(mesh, "show_edge_seams", text="Seams")
        col.prop(mesh, "show_edge_sharp", text="Sharp", text_ctxt=i18n_contexts.plural)
        col.prop(mesh, "show_edge_bevel_weight", text="Bevel")
        if with_freestyle:
            col.prop(mesh, "show_freestyle_edge_marks", text="Edge Marks")
            col.prop(mesh, "show_freestyle_face_marks", text="Face Marks")

        col = layout.column()

        col.separator(factor=1)
        col.label(text="Normals:")
        row = col.row(align=True)

        row.prop(mesh, "show_normal_vertex", text="", icon='VERTEXSEL')
        row.prop(mesh, "show_normal_loop", text="", icon='LOOPSEL')
        row.prop(mesh, "show_normal_face", text="", icon='FACESEL')

        sub = row.row(align=True)
        sub.active = mesh.show_normal_vertex or mesh.show_normal_face or mesh.show_normal_loop
        sub.prop(scene.tool_settings, "normal_size", text="Size")

        col.separator(factor=1)
        split = layout.split()
        col = split.column()
        col.label(text="Edge Info:")
        col.prop(mesh, "show_extra_edge_length", text="Length")
        col.prop(mesh, "show_extra_edge_angle", text="Angle")
        col = split.column()
        col.label(text="Face Info:")
        col.prop(mesh, "show_extra_face_area", text="Area")
        col.prop(mesh, "show_extra_face_angle", text="Angle")
        if context.user_preferences.view.show_developer_ui:
            layout.prop(mesh, "show_extra_indices")

# ********** End Popovers **********

class VIEW3D_PT_transform_orientations(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'HEADER'
    bl_label = "Transform Orientations"
    bl_ui_units_x = 8

    def draw(self, context):
        layout = self.layout
        layout.label(text="Transform Orientations")

        scene = context.scene
        orientation = scene.current_orientation

        # Lista aberta como no Blender 5 (inclui as orientações criadas pelo usuário).
        row = layout.row()
        col = row.column(align=True)
        col.prop(scene, "transform_orientation", expand=True)
        row.operator("transform.create_orientation", text="", icon='ZOOMIN', emboss=False).use = True

        if orientation:
            row = layout.row(align=False)
            row.prop(orientation, "name", text="")
            row.operator("transform.delete_orientation", text="", icon='X', emboss=False)
            
class VIEW3D_PT_layer_names(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "Layers"
    bl_label = "Layers"

    def draw(self, context):
        layout = self.layout
        scene = context.scene
        space = context.space_data
        view = scene if space.lock_camera_and_layers else space
        game = scene.game_settings

        counts = [0] * 20
        for ob in scene.objects:
            for i, used in enumerate(ob.layers):
                if used:
                    counts[i] += 1

        col = layout.column(align=True)
        for item in scene.layer_names:
            i = item.index
            row = col.row(align=True)
            row.prop(view, "layers", index=i, text="", toggle=True,
                     icon='RESTRICT_VIEW_OFF' if view.layers[i] else 'RESTRICT_VIEW_ON')
            sub = row.row(align=True)
            sub.ui_units_x = 1.5
            sub.alignment = 'RIGHT'
            sub.label(text="%d" % (i + 1))
            row.prop(item, "name", text="")
            sub = row.row(align=True)
            sub.ui_units_x = 1.5
            sub.alignment = 'RIGHT'
            sub.label(text="%d" % counts[i] if counts[i] else "-")
            pinned = game.start_layers[i]
            row.prop(game, "start_layers", index=i, text="", toggle=True, emboss=pinned,
                     icon='PINNED' if pinned else 'UNPINNED')


class VIEW3D_PT_quad_view(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "View"
    bl_label = "Quad View"
    bl_options = {'DEFAULT_CLOSED'}

    def draw(self, context):
        layout = self.layout

        view = context.space_data

        layout.operator("screen.region_quadview", text="Toggle Quad View")

        if view.region_quadviews:
            region = view.region_quadviews[2]
            col = layout.column()
            col.prop(region, "lock_rotation")
            row = col.row()
            row.enabled = region.lock_rotation
            row.prop(region, "show_sync_view")
            row = col.row()
            row.enabled = region.lock_rotation and region.show_sync_view
            row.prop(region, "use_box_clip")


class VIEW3D_PT_etch_a_ton(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "View"
    bl_label = "Skeleton Sketching"
    bl_options = {'DEFAULT_CLOSED'}

    @classmethod
    def poll(cls, context):
        scene = context.space_data
        ob = context.active_object
        return scene and ob and ob.type == 'ARMATURE' and ob.mode == 'EDIT'

    def draw_header(self, context):
        layout = self.layout
        tool_settings = context.scene.tool_settings

        layout.prop(tool_settings, "use_bone_sketching", text="")

    def draw(self, context):
        layout = self.layout

        tool_settings = context.scene.tool_settings

        col = layout.column()

        col.prop(tool_settings, "use_etch_quick")
        col.prop(tool_settings, "use_etch_overdraw")

        col.separator(factor=1)

        col.prop(tool_settings, "etch_convert_mode")

        if tool_settings.etch_convert_mode == 'LENGTH':
            col.prop(tool_settings, "etch_length_limit")
        elif tool_settings.etch_convert_mode == 'ADAPTIVE':
            col.prop(tool_settings, "etch_adaptive_limit")
        elif tool_settings.etch_convert_mode == 'FIXED':
            col.prop(tool_settings, "etch_subdivision_number")
        elif tool_settings.etch_convert_mode == 'RETARGET':
            col.prop(tool_settings, "etch_template")
            col.prop(tool_settings, "etch_roll_mode")

            col.separator(factor=1)

            colsub = col.column(align=True)
            colsub.prop(tool_settings, "use_etch_autoname")
            sub = colsub.column(align=True)
            sub.enabled = not tool_settings.use_etch_autoname
            sub.prop(tool_settings, "etch_number")
            sub.prop(tool_settings, "etch_side")

        col.separator(factor=1)

        col.operator("sketch.convert", text="Convert to Bones")
        col.operator("sketch.delete", text="Delete Strokes")


class VIEW3D_PT_context_properties(Panel):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = "Item"
    bl_label = "Properties"
    bl_options = {'DEFAULT_CLOSED'}

    def _active_context_member(context):
        obj = context.object
        if obj:
            mode = obj.mode
            if mode == 'POSE':
                return "active_pose_bone"
            elif mode == 'EDIT' and obj.type == 'ARMATURE':
                return "active_bone"
            else:
                return "object"

        return ""

    @classmethod
    def poll(cls, context):
        import rna_prop_ui
        member = cls._active_context_member(context)

        if member:
            context_member, member = rna_prop_ui.rna_idprop_context_value(context, member, object)
            return context_member and rna_prop_ui.rna_idprop_has_properties(context_member)

        return False

    def draw(self, context):
        import rna_prop_ui
        member = VIEW3D_PT_context_properties._active_context_member(context)

        if member:
            # Draw with no edit button
            rna_prop_ui.draw(self.layout, context, member, object, False)


_environment_thumbs = None


def environment_thumbs():
    """Chrome ball thumbnails of the preview HDRIs (datafiles/studiolights/<name>.png)."""
    global _environment_thumbs
    if _environment_thumbs is None:
        import os
        import bpy.utils.previews
        _environment_thumbs = bpy.utils.previews.new()
        folder = os.path.join(bpy.utils.resource_path('LOCAL'), "datafiles", "studiolights")
        items = bpy.types.SpaceView3D.bl_rna.properties["environment_preview"].enum_items
        for item in items:
            path = os.path.join(folder, item.identifier.lower() + ".png")
            if os.path.isfile(path):
                # load the pixels now: the deferred loading is not always run by popovers
                _environment_thumbs.load(item.identifier, path, 'IMAGE').image_size[:]
    return _environment_thumbs


def draw_environment_preview(layout, view):
    """Lighting of the Material shading: Scene World or one of the built in HDRIs (view only)."""
    current = view.environment_preview
    thumbs = environment_thumbs()
    col = layout.column()
    col.prop(view, "environment_preview", text="")

    grid = col.grid_flow(row_major=True, num_columns=4, even_columns=True, even_rows=True)
    for item in view.bl_rna.properties["environment_preview"].enum_items:
        thumb = thumbs.get(item.identifier)
        if thumb is None:
            continue
        cell = grid.column(align=True)
        op = cell.operator_preview("wm.context_set_enum", icon_value=thumb.icon_id, scale=2.5,
                                   description=item.name)
        op.data_path = "space_data.environment_preview"
        op.value = item.identifier

    row = col.row(align=True)
    row.operator("view3d.environment_image_load", icon='FILE_FOLDER')
    if view.environment_image:
        import os
        col.label(text=os.path.basename(view.environment_image), icon='FILE_IMAGE')
    if current == 'CUSTOM':
        import os
        from bpy.path import abspath
        if not os.path.isfile(abspath(view.environment_image)):
            col.label(text="Pick a panorama image (2:1)", icon='ERROR')

    if current == 'SCENE':
        col.prop(view, "show_world")
        return

    col.prop(view, "environment_scene_lights")
    sub = col.column(align=True)
    sub.prop(view, "environment_rotation")
    sub.prop(view, "environment_strength")
    sub.prop(view, "environment_opacity")
    sub.prop(view, "environment_blur")
    col.row().prop(view, "environment_quality", expand=True)

    box = col.box()
    box.operator("world.use_environment_preview", icon='WORLD')
    from range_web import platform_limits
    platform_limits.draw_note(box, "env_hdri")


classes = (
    VIEW3D_HT_header,
    VIEW3D_MT_editor_menus,
    VIEW3D_MT_transform,
    VIEW3D_MT_transform_base,
    VIEW3D_MT_transform_object,
    VIEW3D_MT_transform_armature,
    VIEW3D_MT_mirror,
    VIEW3D_MT_snap,
    VIEW3D_MT_uv_map,
    VIEW3D_MT_edit_proportional,
    VIEW3D_MT_view,
    VIEW3D_MT_view_cameras,
    VIEW3D_MT_view_navigation,
    VIEW3D_MT_view_align,
    VIEW3D_MT_view_align_selected,
    VIEW3D_MT_view_viewpoint,
    VIEW3D_MT_view_borders,
    VIEW3D_MT_select_object,
    VIEW3D_MT_select_object_more_less,
    VIEW3D_MT_select_pose,
    VIEW3D_MT_select_pose_more_less,
    VIEW3D_MT_select_particle,
    VIEW3D_MT_edit_mesh,
    VIEW3D_MT_edit_mesh_select_similar,
    VIEW3D_MT_edit_mesh_select_by_trait,
    VIEW3D_MT_edit_mesh_select_more_less,
    VIEW3D_MT_select_edit_mesh,
    VIEW3D_MT_select_edit_curve,
    VIEW3D_MT_select_edit_surface,
    VIEW3D_MT_select_edit_text,
    VIEW3D_MT_select_edit_metaball,
    VIEW3D_MT_select_edit_lattice,
    VIEW3D_MT_select_edit_armature,
    VIEW3D_MT_select_gpencil,
    VIEW3D_MT_select_paint_mask,
    VIEW3D_MT_select_paint_mask_vertex,
    VIEW3D_MT_angle_control,
    INFO_MT_mesh_add,
    INFO_MT_curve_add,
    INFO_MT_surface_add,
    INFO_MT_metaball_add,
    INFO_MT_edit_curve_add,
    INFO_MT_edit_armature_add,
    INFO_MT_armature_add,
    INFO_MT_game_constraints_add,
    INFO_MT_lamp_add,
    INFO_MT_camera_add,
    INFO_MT_game_force_field_add,
    INFO_MT_add,
    VIEW3D_MT_undo_redo,
    VIEW3D_MT_object_relations,
    VIEW3D_MT_object,
    VIEW3D_MT_object_animation,
    VIEW3D_MT_object_clear,
    VIEW3D_MT_object_specials,
    VIEW3D_MT_object_apply,
    VIEW3D_MT_object_parent,
    VIEW3D_MT_object_track,
    VIEW3D_MT_object_group,
    VIEW3D_MT_object_constraints,
    VIEW3D_MT_object_quick_effects,
    VIEW3D_MT_object_showhide,
    VIEW3D_MT_make_single_user,
    VIEW3D_MT_make_links,
    VIEW3D_MT_object_game,
    VIEW3D_MT_brush,
    VIEW3D_MT_brush_paint_modes,
    VIEW3D_MT_paint_vertex,
    VIEW3D_MT_hook,
    VIEW3D_MT_vertex_group,
    VIEW3D_MT_paint_weight,
    VIEW3D_MT_sculpt,
    VIEW3D_MT_hide_mask,
    VIEW3D_MT_particle,
    VIEW3D_MT_particle_specials,
    VIEW3D_MT_particle_showhide,
    VIEW3D_MT_pose,
    VIEW3D_MT_pose_transform,
    VIEW3D_MT_pose_slide,
    VIEW3D_MT_pose_propagate,
    VIEW3D_MT_pose_library,
    VIEW3D_MT_pose_motion,
    VIEW3D_MT_pose_group,
    VIEW3D_MT_pose_ik,
    VIEW3D_MT_pose_constraints,
    VIEW3D_MT_pose_showhide,
    VIEW3D_MT_pose_apply,
    VIEW3D_MT_pose_specials,
    VIEW3D_MT_bone_options_toggle,
    VIEW3D_MT_bone_options_enable,
    VIEW3D_MT_bone_options_disable,
    VIEW3D_MT_edit_mesh_specials,
    VIEW3D_MT_edit_mesh_select_mode,
    VIEW3D_MT_edit_mesh_select_linked,
    VIEW3D_MT_edit_mesh_select_loops,
    VIEW3D_MT_edit_mesh_extrude,
    VIEW3D_MT_edit_mesh_vertices,
    VIEW3D_MT_edit_mesh_edges,
    VIEW3D_MT_edit_mesh_edges_data,
    VIEW3D_MT_edit_mesh_faces,
    VIEW3D_MT_edit_mesh_normals,
    VIEW3D_MT_edit_mesh_clean,
    VIEW3D_MT_edit_mesh_delete,
    VIEW3D_MT_edit_mesh_showhide,
    VIEW3D_MT_edit_gpencil,
    VIEW3D_MT_edit_gpencil_delete,
    VIEW3D_MT_edit_curve,
    VIEW3D_MT_edit_curve_ctrlpoints,
    VIEW3D_MT_edit_curve_segments,
    VIEW3D_MT_edit_curve_clean,
    VIEW3D_MT_edit_curve_specials,
    VIEW3D_MT_edit_curve_delete,
    VIEW3D_MT_edit_curve_showhide,
    VIEW3D_MT_edit_surface,
    VIEW3D_MT_edit_font,
    VIEW3D_MT_edit_text_chars,
    VIEW3D_MT_edit_meta,
    VIEW3D_MT_edit_meta_showhide,
    VIEW3D_MT_edit_lattice,
    VIEW3D_MT_edit_armature,
    VIEW3D_MT_armature_specials,
    VIEW3D_MT_edit_armature_parent,
    VIEW3D_MT_edit_armature_roll,
    VIEW3D_MT_edit_armature_delete,
    VIEW3D_MT_edit_gpencil_transform,
    VIEW3D_MT_edit_gpencil_interpolate,
    VIEW3D_PT_grease_pencil,
    VIEW3D_PT_grease_pencil_palettecolor,
    VIEW3D_PT_view3d_properties,
    VIEW3D_PT_view3d_cursor,
    VIEW3D_PT_view3d_stereo,
    VIEW3D_PT_background_image,
    VIEW3D_PT_layer,
    VIEW3D_PT_game_layers,
    VIEW3D_OT_game_layers_unpin,
    VIEW3D_PT_shading,
    VIEW3D_PT_camera_hud_lens,
    VIEW3D_PT_camera_hud_focus,
    VIEW3D_PT_camera_hud_effects,
    VIEW3D_PT_camera_hud_display,
    VIEW3D_PT_camera_hud_viewport,
    VIEW3D_PT_light_hud_light,
    VIEW3D_PT_light_hud_shadow,
    VIEW3D_PT_light_hud_display,
    VIEW3D_PT_empty_hud_empty,
    VIEW3D_PT_empty_hud_reverb,
    VIEW3D_PT_empty_hud_lightning,
    VIEW3D_PT_overlay,
    VIEW3D_PT_gizmo,
    VIEW3D_PT_pivot_point,
    VIEW3D_OT_object_type_toggle,
    VIEW3D_PT_object_type_visibility,
    VIEW3D_OT_proportional_toggle,
    VIEW3D_PT_proportional_edit,
    VIEW3D_PT_snapping,
    VIEW3D_PT_meshdisplay,
    VIEW3D_PT_transform_orientations,
    VIEW3D_PT_layer_names,
    VIEW3D_PT_quad_view,
    VIEW3D_PT_etch_a_ton,
    VIEW3D_PT_context_properties,
)


if __name__ == "__main__":  # only for live edit.
    from bpy.utils import register_class
    for cls in classes:
        register_class(cls)
