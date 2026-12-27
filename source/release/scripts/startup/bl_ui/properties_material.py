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
from bpy.types import Menu, Panel, UIList
from rna_prop_ui import PropertyPanel
from bpy.app.translations import pgettext_iface as iface_
from range_web import platform_limits


def active_node_mat(mat):
    # TODO, 2.4x has a pipeline section, for 2.5 we need to communicate
    # which settings from node-materials are used
    if mat is not None:
        mat_node = mat.active_node_material
        if mat_node:
            return mat_node
        else:
            return mat

    return None


def check_material(mat):
    if mat is not None:
        if mat.use_nodes:
            if mat.active_node_material is not None:
                return True
            return False
        return True
    return False


def simple_material(mat):
    if (mat is not None) and (not mat.use_nodes):
        return True
    return False


class MATERIAL_MT_sss_presets(Menu):
    bl_label = "SSS Presets"
    preset_subdir = "sss"
    preset_operator = "script.execute_preset"
    draw = Menu.draw_preset


class MATERIAL_MT_specials(Menu):
    bl_label = "Material Specials"

    def draw(self, context):
        layout = self.layout

        layout.operator("object.material_slot_copy", icon='COPY_ID')
        layout.operator("material.copy", icon='COPYDOWN')
        layout.operator("material.paste", icon='PASTEDOWN')

        if context.scene.render.engine == 'BLENDER_GAME':
            layout.separator()
            layout.operator("material.to_pbr_nodes", icon='NODETREE')


class MATERIAL_UL_matslots(UIList):

    def draw_item(self, context, layout, data, item, icon, active_data, active_propname, index):
        # assert(isinstance(item, bpy.types.MaterialSlot)
        # ob = data
        slot = item
        ma = slot.material
        if self.layout_type in {'DEFAULT', 'COMPACT'}:
            if ma:
                layout.prop(ma, "name", text="", emboss=False, icon_value=icon)
            else:
                layout.label(text="", icon_value=icon)
            if ma and not context.scene.render.use_shading_nodes:
                manode = ma.active_node_material
                if manode:
                    layout.label(text=iface_("Node %s") % manode.name, translate=False, icon_value=layout.icon(manode))
                elif ma.use_nodes:
                    layout.label(text="Node <none>")
        elif self.layout_type == 'GRID':
            layout.alignment = 'CENTER'
            layout.label(text="", icon_value=icon)


class MaterialButtonsPanel:
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "material"
    # COMPAT_ENGINES must be defined in each subclass, external engines can add themselves here

    @classmethod
    def poll(cls, context):
        return context.material and (context.scene.render.engine in cls.COMPAT_ENGINES)


def material_category_visible(context, category):
    """Filtros da aba Material valem só no Game; Blender Render mantém a UI histórica."""
    return (context.scene.render.engine != 'BLENDER_GAME' or
            context.window_manager.ae_material_panel_category == category)


class MATERIAL_PT_context_material(MaterialButtonsPanel, Panel):
    bl_label = "Material Slot"
    COMPAT_ENGINES = {'BLENDER_RENDER', 'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        # An exception, don't call the parent poll func because
        # this manages materials for all engine types

        engine = context.scene.render.engine
        return (context.material or context.object) and (engine in cls.COMPAT_ENGINES)

    def draw(self, context):
        mat = context.material
        ob = context.object
        slot = context.material_slot
        space = context.space_data

        if context.scene.render.engine == 'BLENDER_GAME':
            layout = self.layout.box()
            if context.window_manager.ae_material_preview_visible:
                split = layout.split(factor=0.58)
                slot_layout = split.column()
                preview_area = split.row()
                preview = preview_area.column()
                slot_actions = preview_area.column(align=True)
                if mat:
                    preview.template_preview(mat, show_buttons=False)
                    row = preview.row(align=True)
                    row.prop(mat, "preview_render_type", text="", expand=True)
                else:
                    preview.label(text="No material")
            else:
                split = layout.split(factor=0.94)
                slot_layout = split.column()
                slot_actions = split.column(align=True)
        else:
            layout = self.layout.box()
            slot_layout = layout
            slot_actions = None

        if ob:
            is_sortable = (len(ob.material_slots) > 1)

            rows = 1
            if is_sortable:
                rows = 4

            row = slot_layout.row()

            row.template_list("MATERIAL_UL_matslots", "", ob, "material_slots", ob, "active_material_index", rows=rows)

            col = slot_actions if slot_actions is not None else row.column(align=True)
            col.operator("object.material_slot_add", icon='ZOOMIN', text="")
            col.operator("object.material_slot_remove", icon='ZOOMOUT', text="")

            col.menu("MATERIAL_MT_specials", icon='DOWNARROW_HLT', text="")
            preview_icon = ('RESTRICT_VIEW_OFF' if
                            context.window_manager.ae_material_preview_visible else
                            'RESTRICT_VIEW_ON')
            col.prop(context.window_manager, "ae_material_preview_visible",
                     text="", icon=preview_icon, toggle=True)

            if is_sortable:
                col.separator(factor=1)

                col.operator("object.material_slot_move", icon='TRIA_UP', text="").direction = 'UP'
                col.operator("object.material_slot_move", icon='TRIA_DOWN', text="").direction = 'DOWN'

            if ob.mode == 'EDIT':
                row = slot_layout.row(align=True)
                row.operator("object.material_slot_assign", text="Assign")
                row.operator("object.material_slot_select", text="Select")
                row.operator("object.material_slot_deselect", text="Deselect")

        split = layout.split(factor=0.65)

        if ob:
            row = split.row(align=True)
            # Hidden: the -/+ size buttons of the material search already show big previews.
            # Uncomment to get back the button that opens every material of the file in the
            # Asset Browser window ("Current File" still works from the Asset Browser itself).
            # row.operator("screen.asset_browser_show", text="", icon='ASSET_MANAGER').current_file = True
            row.template_ID(ob, "active_material", new="material.new")
            row = split.row()
            if mat:
                row.prop(mat, "use_nodes", icon='NODETREE', text="")

            if slot:
                row.prop(slot, "link", text="")
            else:
                row.label()
        elif mat:
            split.template_ID(space, "pin_id")
            split.separator(factor=1)

        if mat:
            layout.row().prop(mat, "type", expand=True)
            if mat.use_nodes:
                row = layout.row()
                row.label(text="", icon='NODETREE')
                if mat.active_node_material:
                    row.prop(mat.active_node_material, "name", text="")
                else:
                    row.label(text="No material node selected")

        if context.scene.render.engine == 'BLENDER_GAME':
            row = self.layout.row(align=True)
            row.prop(context.window_manager, "ae_material_panel_category", expand=True)


class MATERIAL_PT_game_pbr_shading(MaterialButtonsPanel, Panel):
    bl_label = "Shading"
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        return super().poll(context) and material_category_visible(context, 'SETUP')

    def draw(self, context):
        mat = context.material
        layout = self.layout
        layout.row().prop(mat, "ae_shading", expand=True)
        tree = mat.node_tree
        if mat.ae_shading == 'PBR':
            layout.box().operator("material.to_pbr_nodes", text="Rebuild from Classic", icon='FILE_REFRESH')
        elif tree and any(n.bl_idname == "ShaderNodeOutputMaterial" for n in tree.nodes):
            layout.box().operator("material.to_classic_nodes", text="Rebuild from PBR", icon='FILE_REFRESH')


class MATERIAL_PT_recipes(MaterialButtonsPanel, Panel):
    bl_label = "Quick Material"
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        ob = context.object
        return (ob and ob.type == 'MESH' and
                context.scene.render.engine in cls.COMPAT_ENGINES and
                material_category_visible(context, 'SETUP'))

    def draw(self, context):
        from bl_operators.anastacio_material_recipes import (
            LAYERS, LAYER_LABELS, MASK, MAPPING, MATCAPS, PRESETS,
            material_uses_pbr, matcap_controls, matcap_image_owner, RECIPE_KEY, find_node, get_tiling, node_image)
        from bl_operators.node_effects import preview_icon

        layout = self.layout
        mat = context.material

        box = layout.box()
        box.label(text="Create Material:")
        col = box.column(align=True)
        col.operator("material.recipe_texture_set", icon='IMAGE_DATA')

        box.label(text="Ready-made Materials:", icon='MATERIAL')
        flow = box.column_flow(columns=max(2, context.region.width // 90), align=True)
        for preset in PRESETS:
            cell = flow.column(align=True)
            icon = preview_icon("material_" + preset[0].lower())
            if icon:
                cell.operator_preview("material.recipe_preset", icon_value=icon, scale=3.5,
                                      description=preset[1]).preset = preset[0]
            cell.operator("material.recipe_preset", text=preset[1].split(" (")[0]).preset = preset[0]

        box = layout.box()
        box.label(text="Matcap (no lights needed):")
        flow = box.column_flow(columns=max(2, context.region.width // 90), align=True)
        for name, label in MATCAPS:
            cell = flow.column(align=True)
            icon = preview_icon("matcap_" + name)
            if icon:
                cell.operator_preview("material.recipe_matcap", icon_value=icon, scale=3.5,
                                      description=label).preset = name
            cell.operator("material.recipe_matcap", text=label).preset = name
        box.operator("material.recipe_matcap_image", text="Use My Image...", icon='IMAGE_DATA')

        box = layout.box()
        box.label(text="Layered Materials:")
        row = box.row(align=True)
        for op, thumb, name in (("material.recipe_mask_blend", "material_mask_blend", "Blend by Mask"),
                                ("material.recipe_wet_patches", "material_wet_patches", "Wet Patches")):
            cell = row.column(align=True)
            icon = preview_icon(thumb)
            if icon:
                cell.operator_preview(op, icon_value=icon, scale=3.5)
            cell.operator(op, text=name)

        if not mat or RECIPE_KEY not in mat:
            return

        if mat.get(RECIPE_KEY) == "matcap":
            side = 'PBR' if material_uses_pbr(context, mat) else 'CLASSIC'
            owner = matcap_image_owner(mat, side)
            controls = matcap_controls(mat, side)
            if owner and controls:
                hsv, tint = controls
                box = layout.box()
                box.label(text="Edit Matcap:")
                box.template_ID(owner, "image", open="image.open")
                box.prop(tint.inputs["Color2"], "default_value", text="Tint")
                col = box.column(align=True)
                for socket in hsv.inputs[:3]:
                    col.prop(socket, "default_value", text=socket.name)

        mapping = find_node(mat, MAPPING)
        if mapping:
            row = layout.row()
            row.label(text="Tiling: %.2f" % get_tiling(mapping))
            row.operator("material.recipe_tiling", text="Change", icon='FULLSCREEN_ENTER')

        if mat.get(RECIPE_KEY) == "wet_patches":
            box = layout.box()
            box.label(text="Wet/reflective patches (paint white where they appear)")
            mask = find_node(mat, "AE_wet_mask")
            if mask:
                row = box.row()
                row.operator("material.recipe_paint_mask", icon='BRUSH_DATA')
                img = node_image(mask)
                if img and img.is_dirty:
                    box.label(text="The mask was painted: save it (Image > Save As) or pack it", icon='ERROR')
            return

        if mat.get(RECIPE_KEY) != "mask_blend":
            return

        box = layout.box()
        box.label(text="Layers (paint the mask with these colors)")
        box.label(text="Folder: pick one texture of a set (normal and roughness come along)", icon='INFO')
        brush_colors = ('SOLO_OFF', 'COLOR_RED', 'COLOR_GREEN', 'COLOR_BLUE')
        painting = context.object.mode == 'TEXTURE_PAINT'
        for i, name in enumerate(LAYERS):
            node = find_node(mat, name)
            if node is None:
                continue
            row = box.row(align=True)
            if painting:
                row.operator("material.recipe_brush_color", text="", icon=brush_colors[i]).channel = i
            row.label(text=LAYER_LABELS[i])
            row.operator("material.recipe_layer_set", text="", icon='FILE_FOLDER').layer = i
            if node.bl_idname == "ShaderNodeTexture":
                if node.texture:
                    row.template_ID(node.texture, "image", open="image.open")
            else:
                row.template_ID(node, "image", open="image.open")

        mask = find_node(mat, MASK)
        if mask:
            row = box.row()
            row.operator("material.recipe_paint_mask", icon='BRUSH_DATA')
            img = node_image(mask)
            if img and img.is_dirty:
                box.label(text="The mask was painted: save it (Image > Save As) or pack it", icon='ERROR')


class MATERIAL_PT_preview(MaterialButtonsPanel, Panel):
    bl_label = "Material Preview"
    COMPAT_ENGINES = {'BLENDER_RENDER', 'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        # No Game, o preview fica ao lado de Material Slot no painel superior.
        return (context.scene.render.engine != 'BLENDER_GAME' and
                super().poll(context) and
                material_category_visible(context, 'SETUP'))

    def draw(self, context):
        self.layout.template_preview(context.material)


class MATERIAL_PT_pipeline(MaterialButtonsPanel, Panel):
    bl_label = "Render Pipeline Options"
    bl_options = {'DEFAULT_CLOSED'}
    COMPAT_ENGINES = {'BLENDER_RENDER', 'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return (mat and (not simple_material(mat)) and
                mat.type in {'SURFACE', 'WIRE', 'VOLUME'} and
                engine in cls.COMPAT_ENGINES and material_category_visible(context, 'SURFACE'))

    def draw(self, context):
        layout = self. layout

        mat = context.material
        mat_type = mat.type in {'SURFACE', 'WIRE'}

        box = layout.box()
        box.label(text="Transparency:", icon="IMAGE_RGB_ALPHA")
        row = box.row()
        row.active = mat_type
        row.prop(mat, "use_transparency")
        sub = row.column()
        sub.prop(mat, "offset_z")

        sub.active = mat_type and mat.use_transparency and mat.transparency_method == 'Z_TRANSPARENCY'

        row = box.row()
        row.active = mat.use_transparency or not mat_type
        row.prop(mat, "transparency_method", expand=True)

        layout.separator(factor=1)

        split = layout.split()
        box = split.box()
        box.label(text="Render:", icon="RENDER_STILL")
        col = box.column()

        col.prop(mat, "use_raytrace")
        col.prop(mat, "use_full_oversampling")
        sub = col.column()
        sub.active = mat_type
        sub.prop(mat, "use_sky")
        sub.prop(mat, "invert_z")
        col.prop(mat, "pass_index")

        box = split.box()
        box.label(text="Shadows:", icon="LAMP_SUN")
        col = box.column()
        col.active = mat_type

        col.prop(mat, "use_cast_shadows", text="Cast")
        col.prop(mat, "use_cast_shadows_only", text="Cast Only")
        col.prop(mat, "use_cast_buffer_shadows")
        sub = col.column()
        sub.active = mat.use_cast_buffer_shadows
        sub.prop(mat, "shadow_cast_alpha", text="Casting Alpha")
        col.prop(mat, "use_cast_approximate")


class MATERIAL_PT_diffuse(MaterialButtonsPanel, Panel):
    bl_label = "Diffuse"
    COMPAT_ENGINES = {'BLENDER_RENDER', 'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return (check_material(mat) and mat.type in {'SURFACE', 'WIRE', 'HALO'} and
                engine in cls.COMPAT_ENGINES and material_category_visible(context, 'SURFACE'))

    def draw(self, context):
        layout = self.layout

        mat = active_node_mat(context.material)

        box = layout.box()
        box.label(text="Diffuse:", icon="COLOR")
        split = box.split()

        col = split.column()
        col.prop(mat, "diffuse_color", text="")
        col = split.column()
        col.active = (not mat.use_shadeless)
        col.prop(mat, "diffuse_shader", text="", icon="BRUSH_TEXFILL")
        col = split.column()
        col.active = (not mat.use_shadeless)
        col.prop(mat, "use_diffuse_ramp", text="Ramp")

        col = box.column()
        col.active = (not mat.use_shadeless)
        row = col.row()
        row.prop(mat, "diffuse_intensity", text="Intensity")
        row.prop(mat, "translucency")

        if mat.diffuse_shader == 'MINNAERT':
            col.prop(mat, "darkness")
        elif mat.diffuse_shader == 'TOON':
            row = col.row()
            row.prop(mat, "diffuse_toon_size", text="Size")
            row.prop(mat, "diffuse_toon_smooth", text="Smooth")
        if mat.diffuse_shader in {'FRESNEL', 'LAMBERT_CUSTOM', 'MINNAERT'}:
            row = col.row()
            row.prop(mat, "diffuse_fresnel", text="Size")
            row.prop(mat, "diffuse_fresnel_factor", text="Blend")

        if mat.use_diffuse_ramp:
            ramp_box = layout.box()
            ramp_box.label(text="Ramp:", icon="RNDCURVE")
            col = ramp_box.column()
            col.active = (not mat.use_shadeless)
            col.separator(factor=1)
            col.template_color_ramp(mat, "diffuse_ramp", expand=True)
            col.separator(factor=1)

            row = col.row()
            row.prop(mat, "diffuse_ramp_input", text="Input")
            row.prop(mat, "diffuse_ramp_blend", text="Blend")

            col.prop(mat, "diffuse_ramp_factor", text="Factor")


class MATERIAL_PT_specular(MaterialButtonsPanel, Panel):
    bl_label = "Specular"
    COMPAT_ENGINES = {'BLENDER_RENDER', 'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return (check_material(mat) and mat.type in {'SURFACE', 'WIRE', 'HALO'} and
                engine in cls.COMPAT_ENGINES and material_category_visible(context, 'SURFACE'))

    def draw(self, context):
        layout = self.layout

        mat = active_node_mat(context.material)

        layout.active = (not mat.use_shadeless)

        box = layout.box()
        box.label(text="Specular:", icon="COLOR")
        split = box.split()

        col = split.column()
        col.prop(mat, "specular_color", text="")
        col = split.column()
        col.prop(mat, "specular_shader", text="", icon="BRUSH_SOFTEN")
        col = split.column()
        col.prop(mat, "use_specular_ramp", text="Ramp")

        col = box.column()
        row = col.row()
        row.prop(mat, "specular_intensity", text="Intensity")
        row.prop(mat, "specular_hardness", text="Hardness")
        row = col.row()
        row.prop(mat, "retroreflection")
        sub = row.row()
        sub.active = mat.retroreflection > 0.0
        sub.prop(mat, "retroreflection_angle", text="Width")

        col = box.column()

        if mat.specular_shader == 'TOON':
            row = col.row()
            row.prop(mat, "specular_toon_size", text="Size")
            row.prop(mat, "specular_toon_smooth", text="Smooth")
        elif mat.specular_shader == 'WARDISO':
            row = col.row()
            row.prop(mat, "specular_anisotropy", text="Anisotropy")

        if mat.use_specular_ramp:
            ramp_box = layout.box()
            ramp_box.label(text="Ramp:", icon="RNDCURVE")
            ramp_box.separator(factor=1)
            ramp_box.template_color_ramp(mat, "specular_ramp", expand=True)
            ramp_box.separator(factor=1)

            row = ramp_box.row()
            row.prop(mat, "specular_ramp_input", text="Input")
            row.prop(mat, "specular_ramp_blend", text="Blend")

            ramp_box.prop(mat, "specular_ramp_factor", text="Factor")


class MATERIAL_PT_shading(MaterialButtonsPanel, Panel):
    bl_label = "Shading"
    COMPAT_ENGINES = {'BLENDER_RENDER', 'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return (check_material(mat) and mat.type in {'SURFACE', 'WIRE', 'HALO'} and
                engine in cls.COMPAT_ENGINES and material_category_visible(context, 'SURFACE'))

    def draw(self, context):
        layout = self.layout

        mat = active_node_mat(context.material)
        engine = context.scene.render.engine

        if mat.type in {'SURFACE', 'WIRE', 'HALO'}:
            box = layout.box()
            box.label(text="Shading:", icon="SETTINGS")
            split = box.split()

            col = split.column()
            col.prop(mat, "use_shadeless")
            sub = col.column()
            sub.active = not mat.use_shadeless
            sub.prop(mat, "use_cubic")
            sub.prop(mat, "specular_roughness_bsdf", text="Roughness")
            sub.prop(mat, "specular_metallic_bsdf", text="Metallic")
            sub.prop(mat, "alpha", text="Opacity")
            sub.prop(mat, "specular_ior", text="IOR")
            col = split.column()
            sub = col.column()
            sub.active = not mat.use_shadeless
            # Tangent Shading, Energy Conservation e Slope nao tem efeito no game
            # engine (so leitura no raytracer legado do Blender Internal, nunca no
            # gpu_material.c). Escondidos aqui para o usuario nao mexer a toa.
            if engine != 'BLENDER_GAME':
                sub.prop(mat, "use_tangent_shading")
                sub.prop(mat, "use_energy_conservation", text="Energy Conservation")
            sub.prop(mat, "emit")
            sub.prop(mat, "ambient")
            if engine != 'BLENDER_GAME':
                sub.prop(mat, "specular_slope", text="Slope")
            col.prop(mat, "roughness", text="Turbidity")

            # One row per label/field pair keeps them aligned at any UI scale.
            # The user GLSL is compiled even when Shadeless, so it is never greyed out.
            col = box.column()
            col.label(text="Shader Sources:")
            for label, attr in (("Vertex:", "script_vert"), ("Geometry:", "script_geom"),
                                ("Fragment:", "script_frag")):
                row = col.split()
                row.label(text=label)
                row.template_ID(mat, attr, new="text.new", open="text.open")
            if mat.script_geom:
                col.label(text="Geometry needs GPU support, it is skipped on the web", icon='INFO')


class MATERIAL_PT_node_shader_sources(MaterialButtonsPanel, Panel):
    bl_label = "Node Shader"
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return (mat is not None and mat.use_nodes and engine in cls.COMPAT_ENGINES and
                material_category_visible(context, 'SURFACE'))

    def draw(self, context):
        layout = self.layout
        # The node tree compiles with the sources of the material that owns it, not the ones of a Material node.
        mat = context.material

        layout.label(text="Add nodes in the Node Editor (Shift+A): Vertex, Geometry, Script, Presets", icon='NODETREE')
        col = layout.box().column()
        col.label(text="Shader Sources:", icon='FILE_SCRIPT')
        for label, attr in (("Vertex:", "script_vert"), ("Geometry:", "script_geom"),
                            ("Fragment:", "script_frag")):
            row = col.split()
            row.label(text=label)
            row.template_ID(mat, attr, new="text.new", open="text.open")
        if mat.script_geom:
            col.label(text="Geometry needs GPU support, it is skipped on the web", icon='INFO')
        col.operator("material.show_generated_code", icon='TEXT')

        # "uniform <type> u_<name>;" of the GLSL Script nodes, the same values as the node sockets;
        # one box per node, titled with its script, so each field shows only its own name.
        nodes = mat.node_tree.nodes if mat.node_tree else ()
        for node in nodes:
            if node.bl_idname != 'ShaderNodeGLSLScript':
                continue
            socks = [s for s in node.inputs if s.identifier.startswith("u_") and not s.is_linked]
            if not socks:
                continue
            col = layout.box().column()
            col.label(text="Uniforms: %s" % (node.script.name if node.script else node.name), icon='TEXT')
            for sock in socks:
                row = col.split(factor=0.4)
                row.label(text=sock.name)
                row.prop(sock, "default_value", text="")


class MATERIAL_PT_transp(MaterialButtonsPanel, Panel):
    bl_label = "Transparency"
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return check_material(mat) and (mat.type in {'SURFACE', 'WIRE'}) and (engine in cls.COMPAT_ENGINES)

    def draw(self, context):
        layout = self.layout

        base_mat = context.material
        mat = active_node_mat(context.material)
        rayt = mat.raytrace_transparency

        if simple_material(base_mat):
            layout.prop(base_mat, "use_transparency", text="Enabled")

        box = layout.box()
        box.label(text="Alpha:", icon="IMAGE_RGB_ALPHA")

        if simple_material(base_mat):
            row = box.row()
            row.active = mat.use_transparency
            row.prop(mat, "transparency_method", expand=True)

        split = box.split()
        split.active = base_mat.use_transparency

        col = split.column()
        col.prop(mat, "alpha")
        row = col.row()
        row.active = (base_mat.transparency_method != 'MASK') and (not mat.use_shadeless)
        row.prop(mat, "specular_alpha", text="Specular")

        col = split.column()
        col.active = (not mat.use_shadeless)
        col.prop(rayt, "fresnel")
        sub = col.column()
        sub.active = (rayt.fresnel > 0.0)
        sub.prop(rayt, "fresnel_factor", text="Blend")

        if base_mat.transparency_method == 'RAYTRACE':
            box = layout.box()
            box.label(text="Raytrace:", icon="MOD_MIRROR")
            split = box.split()
            split.active = base_mat.use_transparency

            col = split.column()
            col.prop(rayt, "ior")
            col.prop(rayt, "filter")
            col.prop(rayt, "falloff")
            col.prop(rayt, "depth_max")
            col.prop(rayt, "depth")

            col = split.column()
            col.label(text="Gloss:")
            col.prop(rayt, "gloss_factor", text="Amount")
            sub = col.column()
            sub.active = rayt.gloss_factor < 1.0
            sub.prop(rayt, "gloss_threshold", text="Threshold")
            sub.prop(rayt, "gloss_samples", text="Samples")


class MATERIAL_PT_mirror(MaterialButtonsPanel, Panel):
    bl_label = "Mirror"
    bl_options = {'DEFAULT_CLOSED'}
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return check_material(mat) and (mat.type in {'SURFACE', 'WIRE'}) and (engine in cls.COMPAT_ENGINES)

    def draw(self, context):
        layout = self.layout

        mat = active_node_mat(context.material)
        raym = mat.raytrace_mirror

        layout.prop(raym, "use", text="Enabled")
        layout = layout.column()
        layout.active = raym.use

        box = layout.box()
        box.label(text="Reflection:", icon="MOD_MIRROR")
        split = box.split()

        col = split.column()
        col.prop(raym, "reflect_factor")
        col.prop(mat, "mirror_color", text="")

        col = split.column()
        col.prop(raym, "fresnel")
        sub = col.column()
        sub.active = (raym.fresnel > 0.0)
        sub.prop(raym, "fresnel_factor", text="Blend")

        box = layout.box()
        box.label(text="Falloff & Gloss:", icon="FILTER")
        split = box.split()

        col = split.column()
        col.separator(factor=1)
        col.prop(raym, "depth")
        col.prop(raym, "distance", text="Max Dist")
        col.separator(factor=1)
        sub = col.split(factor=0.4)
        sub.active = (raym.distance > 0.0)
        sub.label(text="Fade To:")
        sub.prop(raym, "fade_to", text="")

        col = split.column()
        col.label(text="Gloss:")
        col.prop(raym, "gloss_factor", text="Amount")
        sub = col.column()
        sub.active = (raym.gloss_factor < 1.0)
        sub.prop(raym, "gloss_threshold", text="Threshold")
        sub.prop(raym, "gloss_samples", text="Samples")
        sub.prop(raym, "gloss_anisotropic", text="Anisotropic")


class MATERIAL_PT_sss(MaterialButtonsPanel, Panel):
    bl_label = "Subsurface Scattering"
    bl_options = {'DEFAULT_CLOSED'}
    COMPAT_ENGINES = {'BLENDER_RENDER', 'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return (check_material(mat) and mat.type in {'SURFACE', 'WIRE', 'HALO'} and
                engine in cls.COMPAT_ENGINES and material_category_visible(context, 'SURFACE'))

    def draw(self, context):
        layout = self.layout

        mat = active_node_mat(context.material)
        sss = mat.subsurface_scattering
        is_game = (context.scene.render.engine == 'BLENDER_GAME')

        if not is_game:
            row = layout.row()
            row.active = (not mat.use_shadeless)
            row.prop(sss, "use", text="Enabled")
            layout = layout.column()
            layout.active = (sss.use) and (not mat.use_shadeless)

            # Presets are tuned for the offline renderer (path length in mm, SSS color);
            # the game only reads Scale and Radius, so they are not shown there.
            row = layout.row().split()
            sub = row.row(align=True).split(align=True, factor=0.75)
            sub.menu("MATERIAL_MT_sss_presets", text=bpy.types.MATERIAL_MT_sss_presets.bl_label)
            sub.operator("material.sss_preset_add", text="", icon='ZOOMIN')
            sub.operator("material.sss_preset_add", text="", icon='ZOOMOUT').remove_active = True

        box = layout.box()
        box.label(text="Scattering:", icon="STRANDS")
        split = box.split()

        if not is_game:
            col = split.column()
            col.prop(sss, "ior")
            col.prop(sss, "scale")
            col.prop(sss, "color", text="")
            col.prop(sss, "radius", text="RGB Radius", expand=True)
            col = split.column()
            sub = col.column(align=True)
            sub.label(text="Blend:")
            sub.prop(sss, "color_factor", text="Color")
            sub.prop(sss, "texture_factor", text="Texture")
            sub.label(text="Scattering Weight:")
            sub.prop(sss, "front")
            sub.prop(sss, "back")
            col.separator(factor=1)
            col.prop(sss, "error_threshold", text="Error")
        else:
            # Enabled lives here, beside Scale, instead of above the box: two columns,
            # one for the toggle and one for the fields it gates.
            col = split.column()
            col.active = (sss.use) and (not mat.use_shadeless)
            col.prop(sss, "scale")
            col.prop(sss, "game_radius", text="RGB Radius", expand=True)
            col = split.column()
            col.active = (not mat.use_shadeless)
            col.prop(sss, "use", text="Enabled")


class MATERIAL_PT_halo(MaterialButtonsPanel, Panel):
    bl_label = "Halo"
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return mat and (mat.type == 'HALO') and (engine in cls.COMPAT_ENGINES)

    def draw(self, context):
        layout = self.layout

        mat = context.material  # don't use node material
        halo = mat.halo

        def number_but(layout, toggle, number, name, color):
            row = layout.row(align=True)
            row.prop(halo, toggle, text="")
            sub = row.column(align=True)
            sub.active = getattr(halo, toggle)
            sub.prop(halo, number, text=name, translate=False)
            if not color == "":
                sub.prop(mat, color, text="")

        box = layout.box()
        box.label(text="Halo:", icon="MATERIAL")
        split = box.split()

        col = split.column()
        col.prop(mat, "alpha")
        col.prop(mat, "diffuse_color", text="")
        col.prop(halo, "seed")

        col = split.column()
        col.prop(halo, "size")
        col.prop(halo, "hardness")
        col.prop(halo, "add")

        box = layout.box()
        box.label(text="Options:", icon="SETTINGS")

        split = box.split()
        col = split.column()
        col.prop(halo, "use_texture")
        col.prop(halo, "use_vertex_normal")
        col.prop(halo, "use_extreme_alpha")
        col.prop(halo, "use_shaded")
        col.prop(halo, "use_soft")

        col = split.column()
        number_but(col, "use_ring", "ring_count", iface_("Rings"), "mirror_color")
        number_but(col, "use_lines", "line_count", iface_("Lines"), "specular_color")
        number_but(col, "use_star", "star_tip_count", iface_("Star Tips"), "")


class MATERIAL_PT_flare(MaterialButtonsPanel, Panel):
    bl_label = "Flare"
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return mat and (mat.type == 'HALO') and (engine in cls.COMPAT_ENGINES)

    def draw(self, context):
        layout = self.layout

        mat = context.material  # don't use node material
        halo = mat.halo

        layout.prop(halo, "use_flare_mode", text="Enabled")
        layout = layout.column()
        layout.active = halo.use_flare_mode

        box = layout.box()
        box.label(text="Flare:", icon="LAMP_SUN")
        split = box.split()

        col = split.column()
        col.prop(halo, "flare_size", text="Size")
        col.prop(halo, "flare_boost", text="Boost")
        col.prop(halo, "flare_seed", text="Seed")

        col = split.column()
        col.prop(halo, "flare_subflare_count", text="Subflares")
        col.prop(halo, "flare_subflare_size", text="Subsize")


class MATERIAL_PT_game_tessellation(MaterialButtonsPanel, Panel):
    bl_label = "Tessellation"
    bl_options = {'DEFAULT_CLOSED'}
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        return (mat and mat.type == 'SURFACE' and context.scene.render.engine in cls.COMPAT_ENGINES and
                material_category_visible(context, 'GAME'))

    def draw(self, context):
        mat = context.material
        game = mat.game_settings
        box = self.layout.box()
        box.prop(game, "tessellation_level")
        sub = box.column()
        sub.active = game.tessellation_level > 0
        sub.prop(game, "tessellation_distance")
        if game.tessellation_level > 0:
            if not any(slot and slot.use_map_tessellation_height and slot.texture_coords == 'UV' and
                       getattr(slot.texture, "image", None) for slot in mat.texture_slots):
                box.label(text="Needs an image texture with Tessellation Height (UV)", icon='ERROR')
            box.label(text="Only in the game; physics keeps the original mesh", icon='INFO')
            platform_limits.draw_note(box, "tessellation")


class MATERIAL_PT_game_settings(MaterialButtonsPanel, Panel):
    bl_label = "Game Settings"
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        return (context.material and context.scene.render.engine in cls.COMPAT_ENGINES and
                material_category_visible(context, 'GAME'))

    def draw(self, context):
        layout = self.layout
        mat = context.material
        game = mat.game_settings  # don't use node material

        split = layout.split()

        box = split.box()
        box.label(text="Rendering:", icon="GAME")
        col = box.column()
        col.prop(game, "use_backface_culling")
        col.prop(game, "invisible")
        # Only the Principled BSDF reads the material value (it may be inside a group).
        if mat.use_nodes and mat.node_tree and any(
                node.type in {'BSDF_PRINCIPLED', 'GROUP'} for node in mat.node_tree.nodes):
            col.prop(mat, "retroreflection")
            col.prop(mat, "retroreflection_angle", text="Width")
        col.prop(game, "physics")
        col.label(text="Face Orientation:")
        col.prop(game, "face_orientation", text="")
        col.label(text="Alpha Blend:")
        col.prop(game, "alpha_blend", text="")

        box = split.box()
        box.label(text="Constant Values:", icon="SETTINGS")
        col = box.column()
        col.prop(mat, "use_constant_material")
        col.prop(mat, "use_constant_lamp")
        col.prop(mat, "use_constant_texture")
        col.prop(mat, "use_constant_texture_uv")
        col.prop(mat, "use_constant_world")
        col.prop(mat, "use_constant_mist")


class MATERIAL_PT_game_water(MaterialButtonsPanel, Panel):
    bl_label = "Water Shader"
    bl_options = {'DEFAULT_CLOSED'}
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        return (context.material and context.scene.render.engine in cls.COMPAT_ENGINES and
                material_category_visible(context, 'GAME'))

    def draw_header(self, context):
        self.layout.prop(context.material.game_settings, "use_water", text="")

    def draw(self, context):
        layout = self.layout
        mat = context.material
        game = mat.game_settings
        layout.active = game.use_water
        simple = game.water_quality == 'SIMPLE'

        layout.prop(game, "water_quality", text="Quality")

        box = layout.box()
        box.label(text="Surface")
        box.prop(mat, "diffuse_color", text="Shallow Color")
        box.prop(game, "water_depth_color")
        col = box.column(align=True)
        col.prop(game, "water_depth_height")
        col.prop(game, "water_light_roughness")
        sub = col.row(align=True)
        sub.active = not simple
        sub.prop(game, "water_chromatic_aberration")
        box.prop(game, "water_reflection")

        box = layout.box()
        box.label(text="Waves")
        col = box.column(align=True)
        col.prop(game, "water_normal_scale")
        col.prop(game, "water_normal_strength")
        col.prop(game, "water_wave_speed")
        col.prop(game, "water_wave_width")
        col.prop(game, "water_wave_height")
        col.prop(game, "water_wave_steepness")
        row = box.row(align=True)
        row.prop(game, "water_wave_direction", index=0, text="Direction X")
        row.prop(game, "water_wave_direction", index=1, text="Y")

        box = layout.box()
        box.label(text="Foam")
        row = box.row(align=True)
        row.prop(game, "water_foam_edges", text="Edges", toggle=True)
        row.prop(game, "water_foam_crests", text="Crests", toggle=True)
        col = box.column(align=True)
        col.prop(game, "water_foam_amount", slider=True)
        col.prop(game, "water_foam_noise_scale")
        sub = col.row(align=True)
        sub.active = not simple
        sub.prop(game, "water_foam_quality", text="Quality")

        box = layout.box()
        box.label("Caustics:")
        col = box.column(align=True)
        col.prop(game, "water_caustics_strength", slider=True)
        col.prop(game, "water_caustics_scale")

        box = layout.box()
        box.prop(game, "use_underwater")
        if game.use_underwater:
            ob = context.object
            col = box.column(align=True)
            if ob:
                col.prop(ob, "water_volume_depth")
            col.prop(game, "water_visibility_distance")
            col.prop(game, "water_distortion")
            col.prop(game, "water_dust", slider=True)
            col.prop(game, "water_lens_drops", slider=True)
            row = box.row(align=True)
            row.prop(game, "use_water_custom_fog", text="Custom Fog")
            sub = row.row()
            sub.active = game.use_water_custom_fog
            sub.prop(game, "water_fog_color", text="")


class MATERIAL_PT_game_foliage(MaterialButtonsPanel, Panel):
    bl_label = "Foliage Shader"
    bl_options = {'DEFAULT_CLOSED'}
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        return (context.material and context.scene.render.engine in cls.COMPAT_ENGINES and
                material_category_visible(context, 'GAME'))

    def draw(self, context):
        layout = self.layout
        mat = context.material

        layout.prop(mat, "use_foliage", text="Enabled")
        layout = layout.column()
        layout.active = mat.use_foliage

        box = layout.box()
        box.label(text="Wind:", icon="FORCE_WIND")
        col = box.column()
        col.prop(mat, "foliage_grass")
        col.prop(mat, "foliage_strength", text="Strength")
        col.prop(mat, "foliage_turbulence", text="Turbulence")

        box = layout.box()
        box.label(text="Optimization:", icon="CAMERA_DATA")
        col = box.column()
        col.prop(mat, "use_foliage_optimization", text="Stop Beyond Distance")
        row = col.row()
        row.active = mat.use_foliage_optimization
        row.prop(mat, "foliage_distance")


class MATERIAL_PT_strand(MaterialButtonsPanel, Panel):
    bl_label = "Strand"
    bl_options = {'DEFAULT_CLOSED'}
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return mat and (mat.type in {'SURFACE', 'WIRE', 'HALO'}) and (engine in cls.COMPAT_ENGINES)

    def draw(self, context):
        layout = self.layout

        mat = context.material  # don't use node material
        tan = mat.strand

        split = layout.split()

        box = split.box()
        box.label(text="Size:", icon="STRANDS")
        col = box.column()
        sub = col.column(align=True)
        sub.prop(tan, "root_size", text="Root")
        sub.prop(tan, "tip_size", text="Tip")
        sub.prop(tan, "size_min", text="Minimum")
        sub.prop(tan, "use_blender_units")
        sub = col.column()
        sub.active = (not mat.use_shadeless)
        sub.prop(tan, "use_tangent_shading")
        col.prop(tan, "shape")

        box = split.box()
        box.label(text="Shading:", icon="SETTINGS")
        col = box.column()
        col.prop(tan, "width_fade")
        ob = context.object
        if ob and ob.type == 'MESH':
            col.prop_search(tan, "uv_layer", ob.data, "uv_textures", text="")
        else:
            col.prop(tan, "uv_layer", text="")
        col.separator(factor=1)
        sub = col.column()
        sub.active = (not mat.use_shadeless)
        sub.label("Surface diffuse:")
        sub = col.column()
        sub.prop(tan, "blend_distance", text="Distance")


class MATERIAL_PT_options(MaterialButtonsPanel, Panel):
    bl_label = "Options"
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return check_material(mat) and (mat.type in {'SURFACE', 'WIRE'}) and (engine in cls.COMPAT_ENGINES)

    def draw(self, context):
        layout = self.layout

        base_mat = context.material
        mat = active_node_mat(base_mat)

        split = layout.split()

        box = split.box()
        box.label(text="Render:", icon="RENDER_STILL")
        col = box.column()
        if simple_material(base_mat):
            col.prop(mat, "use_raytrace")
            col.prop(mat, "use_full_oversampling")
            col.prop(mat, "use_sky")
        col.prop(mat, "use_mist")
        if simple_material(base_mat):
            col.prop(mat, "invert_z")
            sub = col.row()
            sub.prop(mat, "offset_z")
            sub.active = mat.use_transparency and mat.transparency_method == 'Z_TRANSPARENCY'
        sub = col.column(align=True)
        sub.label(text="Light Group:")
        sub.prop(mat, "light_group", text="")
        row = sub.row(align=True)
        row.active = bool(mat.light_group)
        row.prop(mat, "use_light_group_exclusive", text="Exclusive")
        row.prop(mat, "use_light_group_local", text="Local")

        box = split.box()
        box.label(text="Object:", icon="OBJECT_DATA")
        col = box.column()
        col.prop(mat, "use_face_texture")
        sub = col.column()
        sub.active = mat.use_face_texture
        sub.prop(mat, "use_face_texture_alpha")
        col.separator(factor=1)
        col.prop(mat, "use_vertex_color_paint")
        col.prop(mat, "use_vertex_color_light")
        col.prop(mat, "use_object_color")
        col.prop(mat, "use_uv_project")
        if simple_material(base_mat):
            col.prop(mat, "pass_index")

class MATERIAL_PT_game_options(MaterialButtonsPanel, Panel):
    bl_label = "Options"
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return (check_material(mat) and mat.type in {'SURFACE', 'WIRE', 'HALO'} and
                engine in cls.COMPAT_ENGINES and material_category_visible(context, 'GAME'))

    def draw(self, context):
        layout = self.layout

        base_mat = context.material
        mat = active_node_mat(base_mat)

        split = layout.split()

        box = split.box()
        box.label(text="Render:", icon="RENDER_STILL")
        col = box.column()
        # Invert Z Depth and Light Group Exclusive are not shown: only the
        # offline renderer reads them (zbuf.c, convertblender.c).
        if simple_material(base_mat):
            # The game engine applies Z Offset to every material, not only Z transparency.
            col.prop(mat, "offset_z")
        sub = col.column(align=True)

        sub.separator(factor=1.4)

        sub.label(text="Light Group:")
        sub.prop(mat, "light_group", text="")
        row = sub.row(align=True)
        row.active = bool(mat.light_group)
        row.prop(mat, "use_light_group_local", text="Local")

        if mat.type == 'HALO':
            sub = col.column(align=True)
            sub.separator(factor=1.4)
            sub.label(text="Halo Options:")
            sub.prop(mat, "point_size", text="Point Size")

        box = split.box()
        box.label(text="Object:", icon="OBJECT_DATA")
        col = box.column()
        col.prop(mat, "use_mist")
        col.prop(mat, "use_full_sky", text="Use Full Sky")
        col.prop(mat, "use_vertex_color_paint")
        col.prop(mat, "use_vertex_color_light")
        col.prop(mat, "use_object_color")
        col.prop(mat, "use_instancing")
        col.prop(mat, "use_gpu_skinning")
        col.prop(mat, "use_simple_profile")
        if mat.use_instancing and mat.use_gpu_skinning:
            # BL_BlenderShader::UseInstancing() turns instancing off when skinning is on.
            col.label(text="Instancing is ignored with GPU Skinning", icon='ERROR')
        col.prop(mat, "pass_index")

class MATERIAL_PT_shadow(MaterialButtonsPanel, Panel):
    bl_label = "Shadow"
    bl_options = {'DEFAULT_CLOSED'}
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return check_material(mat) and (mat.type in {'SURFACE', 'WIRE'}) and (engine in cls.COMPAT_ENGINES)

    def draw(self, context):
        layout = self.layout

        base_mat = context.material
        mat = active_node_mat(base_mat)

        box = layout.box()
        box.label(text="Shadow:", icon="LAMP_SUN")
        split = box.split()

        col = split.column()
        col.prop(mat, "use_shadows", text="Receive")
        col.prop(mat, "use_transparent_shadows", text="Receive Transparent")
        col.prop(mat, "use_only_shadow", text="Shadows Only")
        sub = col.column()
        sub.active = mat.use_only_shadow
        sub.prop(mat, "shadow_only_type", text="")

        if not simple_material(base_mat):
            col = split.column()

        col.prop(mat, "use_ray_shadow_bias", text="Auto Ray Bias")
        sub = col.column()
        sub.active = (not mat.use_ray_shadow_bias)
        sub.prop(mat, "shadow_ray_bias", text="Ray Bias")

        if simple_material(base_mat):
            col = split.column()

            col.prop(mat, "use_cast_shadows", text="Cast")
            col.prop(mat, "use_cast_shadows_only", text="Cast Only")
            col.prop(mat, "use_cast_buffer_shadows")
        sub = col.column()
        sub.active = mat.use_cast_buffer_shadows
        if simple_material(base_mat):
            sub.prop(mat, "shadow_cast_alpha", text="Casting Alpha")
        sub.prop(mat, "shadow_buffer_bias", text="Buffer Bias")
        if simple_material(base_mat):
            col.prop(mat, "use_cast_approximate")

class MATERIAL_PT_game_shadow(MaterialButtonsPanel, Panel):
    bl_label = "Shadow"
    bl_options = {'DEFAULT_CLOSED'}
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return (check_material(mat) and mat.type in {'SURFACE', 'WIRE', 'HALO'} and
                engine in cls.COMPAT_ENGINES and material_category_visible(context, 'GAME'))

    def draw(self, context):
        layout = self.layout

        base_mat = context.material
        mat = active_node_mat(base_mat)

        box = layout.box()
        box.label(text="Shadow:", icon="LAMP_SUN")
        split = box.split()

        if simple_material(base_mat):
            col = split.column()

            col.prop(mat, "use_cast_shadows", text="Cast")
            col.prop(mat, "use_cast_shadows_only", text="Cast Only")
            sub = col.column()
            sub.active = mat.use_cast_shadows
            sub.prop(mat, "use_colored_shadows", text="Colored")
            sub.prop(mat, "shadow_cast_alpha", text="Casting Alpha", slider=True)
            glow = sub.column()
            glow.active = mat.use_cast_shadows and mat.use_colored_shadows
            glow.prop(mat, "colored_shadow_glow", slider=True)

        col = split.column()
        col.prop(mat, "use_shadows", text="Receive")
        col.prop(mat, "use_two_sided_shadows")
        sub = col.column()
        sub.active = mat.use_shadows
        sub.prop(mat, "use_only_shadow", text="Shadows Only")
        if mat.use_only_shadow and mat.game_settings.alpha_blend in {'OPAQUE', 'CLIP'}:
            sub.label(text="Use Alpha Blend", icon='ERROR')

class MATERIAL_PT_transp_game(MaterialButtonsPanel, Panel):
    bl_label = "Transparency"
    bl_options = {'DEFAULT_CLOSED'}
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return (check_material(mat) and engine in cls.COMPAT_ENGINES and
                material_category_visible(context, 'GAME'))

    def draw(self, context):
        layout = self.layout
        base_mat = context.material
        mat = active_node_mat(base_mat)
        game = base_mat.game_settings  # the converter reads these from the base material
        simple = simple_material(base_mat)

        # Mirrors KX_BlenderMaterial: Alpha Blend picks the render pass; Z Transparency only
        # turns an Opaque material into (unsorted) Alpha Blend, Mask/Raytrace never do.
        use_transp = base_mat.use_transparency
        method = base_mat.transparency_method
        blend = game.alpha_blend
        if use_transp and method == 'Z_TRANSPARENCY' and blend == 'OPAQUE':
            blend = 'ALPHA'
        blended = blend in {'ADD', 'ALPHA', 'ALPHA_SORT'}

        if simple:
            layout.prop(base_mat, "use_transparency", text="Enabled")

        box = layout.box()
        box.label(text="Alpha:", icon="IMAGE_ALPHA")
        col = box.column()
        col.prop(game, "alpha_blend", text="Blend")
        if simple:
            row = col.row()
            row.active = use_transp
            row.prop(base_mat, "transparency_method", expand=True)
            if use_transp and method != 'Z_TRANSPARENCY' and game.alpha_blend == 'OPAQUE':
                col.label(text="Opaque blends without sorting: use Z Transparency", icon='ERROR')

        # Alpha still reaches the shader with Enabled off when Blend is not Opaque.
        col = box.column()
        col.active = use_transp or game.alpha_blend != 'OPAQUE'
        col.prop(mat, "alpha")
        row = col.row()
        row.active = use_transp and method != 'MASK' and not mat.use_shadeless
        row.prop(mat, "specular_alpha", text="Specular")

        box = layout.box()
        box.prop(mat, "use_depth_transparency")
        col = box.column()
        col.active = mat.use_depth_transparency and use_transp and blended
        col.prop(mat, "depth_transp_factor", text="Fade Distance")
        if mat.use_depth_transparency and not (use_transp and blended):
            box.label(text="No effect: needs Enabled and a blending mode", icon='ERROR')

        if simple:
            box = layout.box()
            box.label(text="Fresnel:", icon="MATSPHERE")
            col = box.column(align=True)
            col.active = use_transp and blended
            rayt = mat.raytrace_transparency
            col.prop(rayt, "fresnel", slider=True)
            sub = col.row()
            sub.active = use_transp and blended and rayt.fresnel > 0.0
            sub.prop(rayt, "fresnel_factor", text="Blend", slider=True)

        layout.prop(mat, "offset_z")


class VolumeButtonsPanel:
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "material"
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return mat and (mat.type == 'VOLUME') and (engine in cls.COMPAT_ENGINES)


class MATERIAL_PT_volume_density(VolumeButtonsPanel, Panel):
    bl_label = "Density"
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    def draw(self, context):
        layout = self.layout

        vol = context.material.volume  # don't use node material

        box = layout.box()
        box.label(text="Density:", icon="MOD_FLUIDSIM")
        row = box.row()
        row.prop(vol, "density")
        row.prop(vol, "density_scale")


class MATERIAL_PT_volume_shading(VolumeButtonsPanel, Panel):
    bl_label = "Shading"
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    def draw(self, context):
        layout = self.layout

        vol = context.material.volume  # don't use node material

        box = layout.box()
        box.label(text="Shading:", icon="MOD_SMOKE")
        split = box.split()

        col = split.column()
        col.prop(vol, "scattering")
        col.prop(vol, "asymmetry")
        col.prop(vol, "transmission_color")

        col = split.column()
        sub = col.column(align=True)
        sub.prop(vol, "emission")
        sub.prop(vol, "emission_color", text="")
        sub = col.column(align=True)
        sub.prop(vol, "reflection")
        sub.prop(vol, "reflection_color", text="")


class MATERIAL_PT_volume_lighting(VolumeButtonsPanel, Panel):
    bl_label = "Lighting"
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    def draw(self, context):
        layout = self.layout

        vol = context.material.volume  # don't use node material

        box = layout.box()
        box.label(text="Lighting:", icon="LAMP_SUN")
        split = box.split()

        col = split.column()
        col.prop(vol, "light_method", text="")

        col = split.column()

        if vol.light_method == 'SHADED':
            col.prop(vol, "use_external_shadows")
            col.prop(vol, "use_light_cache")
            sub = col.column()
            sub.active = vol.use_light_cache
            sub.prop(vol, "cache_resolution")
        elif vol.light_method in {'MULTIPLE_SCATTERING', 'SHADED_PLUS_MULTIPLE_SCATTERING'}:
            sub = col.column()
            sub.enabled = True
            sub.active = False
            sub.label("Light Cache Enabled")
            col.prop(vol, "cache_resolution")

            sub = col.column(align=True)
            sub.prop(vol, "ms_diffusion")
            sub.prop(vol, "ms_spread")
            sub.prop(vol, "ms_intensity")


class MATERIAL_PT_volume_transp(VolumeButtonsPanel, Panel):
    bl_label = "Transparency"
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return mat and simple_material(mat) and (mat.type == 'VOLUME') and (engine in cls.COMPAT_ENGINES)

    def draw(self, context):
        layout = self.layout

        mat = context.material  # don't use node material

        box = layout.box()
        box.label(text="Transparency:", icon="IMAGE_ALPHA")
        box.row().prop(mat, "transparency_method", expand=True)


class MATERIAL_PT_volume_integration(VolumeButtonsPanel, Panel):
    bl_label = "Integration"
    COMPAT_ENGINES = {'BLENDER_RENDER'}

    def draw(self, context):
        layout = self.layout

        vol = context.material.volume  # don't use node material

        box = layout.box()
        box.label(text="Integration:", icon="SETTINGS")
        split = box.split()

        col = split.column()
        col.label(text="Step Calculation:")
        col.prop(vol, "step_method", text="")
        col = col.column(align=True)
        col.prop(vol, "step_size")

        col = split.column()
        col.label()
        col.prop(vol, "depth_threshold")


class MATERIAL_PT_volume_options(VolumeButtonsPanel, Panel):
    bl_label = "Options"
    COMPAT_ENGINES = {'BLENDER_RENDER', 'BLENDER_GAME'}
    bl_options = {'DEFAULT_CLOSED'}

    @classmethod
    def poll(cls, context):
        mat = context.material
        engine = context.scene.render.engine
        return (check_material(mat) and mat.type == 'VOLUME' and engine in cls.COMPAT_ENGINES and
                material_category_visible(context, 'SURFACE'))

    def draw(self, context):
        layout = self.layout

        mat = active_node_mat(context.material)

        box = layout.box()
        box.label(text="Options:", icon="SETTINGS")
        split = box.split()

        col = split.column()
        if simple_material(context.material):
            col.prop(mat, "use_raytrace")
            col.prop(mat, "use_full_oversampling")
        col.prop(mat, "use_mist")

        col = split.column()
        col.label(text="Light Group:")
        col.prop(mat, "light_group", text="")
        row = col.row()
        row.active = bool(mat.light_group)
        row.prop(mat, "use_light_group_exclusive", text="Exclusive")


class MATERIAL_PT_custom_props(MaterialButtonsPanel, PropertyPanel, Panel):
    COMPAT_ENGINES = {'BLENDER_RENDER', 'BLENDER_GAME'}
    _context_path = "material"
    _property_type = bpy.types.Material


class MATERIAL_PT_anastacio_atlas(MaterialButtonsPanel, Panel):
    bl_label = "Material Atlas"
    COMPAT_ENGINES = {'BLENDER_RENDER', 'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        ob = context.object
        return (ob is not None and ob.type == 'MESH' and
                context.material and context.scene.render.engine in cls.COMPAT_ENGINES and
                material_category_visible(context, 'SETUP'))

    @staticmethod
    def draw_differences(layout, ob):
        from bl_operators.anastacio_palette_atlas import flag_differences
        ref, differences = flag_differences(ob)
        if ref is None:
            return
        if not differences:
            layout.label("Material options match: ready to bake", icon='FILE_TICK')
            return

        warn = layout.box()
        warn.label("Bake blocked: %d option(s) differ" % len(differences), icon='ERROR')
        for key, label, groups in differences:
            box = warn.box()
            box.label(label, icon='MATERIAL')
            for value, names in groups:
                text = {True: "ON", False: "OFF"}.get(value) or str(value).replace("_", " ").title()
                split = box.split(factor=0.7)
                shown = ", ".join(names[:4]) + (" +%d" % (len(names) - 4) if len(names) > 4 else "")
                split.label("%s:  %s" % (text, shown))
                op = split.operator("material.anastacio_atlas_match", text="All %s" % text)
                op.source = names[0]
                op.key = key
        op = warn.operator("material.anastacio_atlas_match",
                           text="Fix All (copy from '%s')" % ref, icon='FILE_TICK')
        op.source = ref
        op.key = ""
        warn.label("Changes every object that shares these materials", icon='INFO')

    def draw(self, context):
        layout = self.layout
        ob = context.object
        wm = context.window_manager
        has_source = ob.data.get('_anastacio_atlas_source') is not None
        show_info = wm.ae_atlas_show_info

        from bl_operators.anastacio_palette_atlas import classify
        summary = classify(ob) if not has_source else []
        flat = sum(1 for item in summary if item[2])
        bake = len(summary) - flat
        mode = wm.ae_atlas_mode
        if mode == 'AUTO':
            use_palette = bool(summary) and bake == 0
        else:
            use_palette = mode == 'PALETTE'

        layout.prop(wm, "ae_atlas_mode", expand=True)
        split = layout.split(factor=0.8, align=True)
        action_col = split.column(align=True)
        action_col.enabled = ob.mode == 'OBJECT' and (
            use_palette or bool(ob.active_material and ob.active_material.ae_pbr))
        op = action_col.operator("material.anastacio_atlas_auto",
                                 text="Palette Atlas" if use_palette else "Bake Material Atlas",
                                 icon='COLOR' if use_palette else 'RENDER_STILL')
        op.mode = mode
        if has_source:
            restore_col = action_col.column(align=True)
            restore_col.enabled = ob.mode == 'OBJECT'
            restore_col.operator("material.anastacio_atlas_restore", icon='LOOP_BACK')

        info_col = split.column(align=True)
        info_col.prop(wm, "ae_atlas_show_info", text="", icon='INFO', toggle=True)

        if summary:
            row = layout.row()
            row.label("%d material(s): %d palette, %d bake" % (len(summary), flat, bake),
                      icon='INFO')

        if not use_palette and not has_source:
            self.draw_differences(layout, ob)

        if not show_info:
            return

        box = layout.box()
        box.label("Auto: flat colors use Palette, textures use Bake", icon='MATERIAL')
        box.label("Palette is one image shared by the whole scene", icon='INFO')
        for _i, name, is_flat, reason in summary:
            if not is_flat:
                box.label("%s: %s" % (name, reason), icon='TEXTURE')
        box.label("Keeps original mesh and Lightmap UV", icon='INFO')
        box.label("Escape cancels the bake and restores the source", icon='INFO')
        if has_source:
            box.label("Restores the original mesh, including UVs", icon='INFO')
            box.label("Rebake lighting if baked after the atlas", icon='INFO')
        from bl_operators.anastacio_material_recipes import material_uses_pbr
        if any(slot.material and not material_uses_pbr(context, slot.material) for slot in ob.material_slots):
            box.label("Bake needs every material in PBR", icon='INFO')
        if ob.mode != 'OBJECT':
            box.label("Switch to Object Mode", icon='INFO')


classes = (
    MATERIAL_MT_sss_presets,
    MATERIAL_MT_specials,
    MATERIAL_UL_matslots,
    MATERIAL_PT_context_material,
    MATERIAL_PT_game_pbr_shading,
    MATERIAL_PT_recipes,
    MATERIAL_PT_anastacio_atlas,
    MATERIAL_PT_preview,
    MATERIAL_PT_pipeline,
    MATERIAL_PT_diffuse,
    MATERIAL_PT_specular,
    MATERIAL_PT_shading,
    MATERIAL_PT_node_shader_sources,
    MATERIAL_PT_transp,
    MATERIAL_PT_mirror,
    MATERIAL_PT_sss,
    MATERIAL_PT_halo,
    MATERIAL_PT_flare,
    MATERIAL_PT_game_settings,
    MATERIAL_PT_game_water,
    MATERIAL_PT_game_foliage,
    MATERIAL_PT_game_tessellation,
    MATERIAL_PT_strand,
    MATERIAL_PT_options,
    MATERIAL_PT_game_options,
    MATERIAL_PT_shadow,
    MATERIAL_PT_game_shadow,
    MATERIAL_PT_transp_game,
    MATERIAL_PT_volume_density,
    MATERIAL_PT_volume_shading,
    MATERIAL_PT_volume_lighting,
    MATERIAL_PT_volume_transp,
    MATERIAL_PT_volume_integration,
    MATERIAL_PT_volume_options,
    # MATERIAL_PT_custom_props,  # disabled: Custom Properties panel unused
)

bpy.types.WindowManager.ae_atlas_mode = bpy.props.EnumProperty(
    name="Atlas Mode",
    items=[('AUTO', "Auto", "Palette when every material is flat color, Bake otherwise"),
           ('PALETTE', "Palette", "Shared palette image for flat-color materials"),
           ('BAKE', "Bake", "Bake every material to new maps (Cycles)")],
    default='AUTO')
bpy.types.WindowManager.ae_atlas_show_info = bpy.props.BoolProperty(
    name="Show Info",
    description="Show help text for Material Atlas",
    default=False,
)

bpy.types.WindowManager.ae_material_panel_category = bpy.props.EnumProperty(
    name="Material Panels",
    description="Choose which group of material panels is visible",
    items=(
        ('SURFACE', "Surface", "Surface appearance and shader controls"),
        ('GAME', "Game", "Game rendering, foliage, shadows and transparency"),
        ('SETUP', "Setup", "Create, convert, preview and organize materials"),
    ),
    default='SETUP',
)

bpy.types.WindowManager.ae_material_preview_visible = bpy.props.BoolProperty(
    name="Material Preview",
    description="Show the material preview beside the material slots",
    default=False,
)


def _update_specular_tint(self, context):
    mat = self
    if mat.ae_use_specular_tint:
        if tuple(mat.specular_color) == (1.0, 1.0, 1.0):
            mat.specular_color = mat.diffuse_color[:3]
    else:
        mat.specular_color = (1.0, 1.0, 1.0)


bpy.types.Material.ae_use_specular_tint = bpy.props.BoolProperty(
    name="Tint Specular",
    description="Tints the runtime specular highlight with a color instead of pure white "
                 "(useful without textures, where Specular Color has no influence)",
    default=False,
    update=_update_specular_tint,
)

if __name__ == "__main__":  # only for live edit.
    from bpy.utils import register_class
    for cls in classes:
        register_class(cls)
