import bpy
from bpy.types import Panel, Operator, UIList, PropertyGroup
from bpy.props import StringProperty, BoolProperty, EnumProperty, IntProperty, FloatVectorProperty
from bpy.app.translations import pgettext_tip as tip_

# Cache para a lista de ícones (evita recriar a lista toda vez e deixar a UI lenta)
_icon_enum_items = None

def get_icon_enum_items(self, context):
    global _icon_enum_items
    if _icon_enum_items is None:
        # Extrai a lista de ícones disponíveis no Blender (mesma lógica do development_icon_get.py)
        icons = bpy.types.UILayout.bl_rna.functions["prop"].parameters["icon"].enum_items.keys()
        _icon_enum_items = []
        for i, icon in enumerate(icons):
            if icon != 'NONE':
                # Colocar o nome do ícone no 2º parâmetro permite buscar digitando
                _icon_enum_items.append((icon, icon, "", icon, i))
    return _icon_enum_items

# ==============================================================================
# COR DOS CABEÇALHOS (mesma ideia da cor dos Logic Bricks)
# ==============================================================================
# Cinza padrão da caixa, igual ao default dos sensores (43/255).
HEADER_DEFAULT_COLOR = (0.17, 0.17, 0.17)
# Função escondida: mude para True para mostrar o quadrado de cor nos cabeçalhos.
SHOW_HEADER_COLOR = False

class FLOWMENU_HeaderColor(PropertyGroup):
    # name = nome completo da Game Property do cabeçalho (único no objeto)
    color: FloatVectorProperty(name="Color", subtype='COLOR_GAMMA', size=3,
                                min=0.0, max=1.0, default=HEADER_DEFAULT_COLOR,
                                description="Custom color for this header")

def find_header_color(ob, key):
    colors = getattr(ob, "game_header_colors", None)
    if colors is None:
        return None
    return colors.get(key)

def set_box_color(box, color):
    # box_color_set existe só em builds com o suporte em C
    if color is not None and hasattr(box, "box_color_set"):
        box.box_color_set(color)

class OBJECT_OT_game_header_color_add(Operator):
    bl_idname = "object.game_header_color_add"
    bl_label = "Header Color"
    bl_description = "Enable a custom color for this header"
    bl_options = {'REGISTER', 'UNDO'}

    key: StringProperty()

    def execute(self, context):
        ob = context.active_object
        if not ob or find_header_color(ob, self.key) is not None:
            return {'CANCELLED'}
        item = ob.game_header_colors.add()
        item.name = self.key
        return {'FINISHED'}

# ==============================================================================
# OPERATOR: ADD HEADER 
# ==============================================================================
class OBJECT_OT_game_header_add(Operator):
    bl_idname = "object.game_header_add"
    bl_label = "Add Header"
    bl_description = "Create a Bool Game Property in the format C_Header/Title/Icon"

    title: StringProperty(name="Title", default="Header")
    icon: EnumProperty(name="Icon", items=get_icon_enum_items)
    expanded: BoolProperty(name="Expanded", default=True)

    def draw(self, context):
        layout = self.layout
        layout.prop(self, "title")
        # O EnumProperty já desenha os ícones sozinho. Passar icon=self.icon gera conflitos na Range Engine!
        layout.prop(self, "icon")
        layout.prop(self, "expanded")

    def execute(self, context):
        ob = context.active_object
        if not ob or not getattr(ob, "game", None):
            self.report({'WARNING'}, tip_("Active object has no 'game'."))
            return {'CANCELLED'}

        gp = ob.game.properties
        try:
            icon = self.icon.strip() or "GRIP"
            name = "C_Header/{}/{}".format(self.title, icon)
            bpy.ops.object.game_property_new(name=name, type='BOOL')
        except Exception as e:
            self.report({'ERROR'}, tip_("Failed to create property: %s") % e)
            return {'CANCELLED'}

        try:
            new_prop = gp[-1]
            new_prop.value = bool(self.expanded)
        except Exception:
            pass

        return {'FINISHED'}

    def invoke(self, context, event):
        # Define o ícone padrão via código, já que um Enum dinâmico não aceita 'default'
        try:
            self.icon = "GRIP"
        except Exception:
            pass
        return context.window_manager.invoke_props_dialog(self)


class OBJECT_OT_game_header_edit(Operator):
    bl_idname = "object.game_header_edit"
    bl_label = "Edit Header"
    bl_description = "Change the title and icon of this header"
    bl_options = {'REGISTER', 'UNDO'}

    index: IntProperty()
    title: StringProperty(name="Title", default="Header")
    icon: EnumProperty(name="Icon", items=get_icon_enum_items)

    def draw(self, context):
        layout = self.layout
        layout.prop(self, "title")
        layout.prop(self, "icon")

    def _prop(self, context):
        ob = context.active_object
        if not ob or not getattr(ob, "game", None):
            return None
        gp = ob.game.properties
        return gp[self.index] if 0 <= self.index < len(gp) else None

    def execute(self, context):
        prop = self._prop(context)
        if prop is None:
            return {'CANCELLED'}
        title = self.title.replace("/", " ").strip() or "Header"
        old_name = prop.name
        prop.name = "C_Header/{}/{}".format(title, self.icon or "GRIP")
        # A cor do cabeçalho é guardada pelo nome da propriedade
        hc = find_header_color(prop.id_data, old_name)
        if hc is not None:
            hc.name = prop.name
        return {'FINISHED'}

    def invoke(self, context, event):
        prop = self._prop(context)
        if prop is None:
            return {'CANCELLED'}
        parts = prop.name.split("/")
        self.title = parts[1] if len(parts) > 1 else "Header"
        try:
            self.icon = parts[2] if len(parts) > 2 else "GRIP"
        except Exception:
            self.icon = "GRIP"
        return context.window_manager.invoke_props_dialog(self)


# ==============================================================================
# PAINEL CUSTOMIZADO: PROPERTIES 
# ==============================================================================
class CUSTOM_PT_game_properties(Panel):
    bl_label = "Object's Properties"
    bl_options = {'DEFAULT_CLOSED'}
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "game"
    bl_idname = "GAME_PT_game_properties_custom"
    bl_order = 1000

    @classmethod
    def poll(cls, context):
        ob = context.active_object
        return ob and ob.game

    def _is_header(self, name):
        return name.startswith("C_Header/")

    def _split_tag(self, name, default_title, default_icon):
        parts = name.split("/")
        title = parts[1] if len(parts) > 1 else default_title
        icon = parts[2] if len(parts) > 2 else default_icon
        return title, icon

    def _draw_order_buttons(self, row, index):
        sub = row.row(align=True)
        mv = sub.operator("object.game_property_move", text="", icon='TRIA_UP')
        mv.index = index
        mv.direction = 'UP'
        mv = sub.operator("object.game_property_move", text="", icon='TRIA_DOWN')
        mv.index = index
        mv.direction = 'DOWN'
        row.operator("object.game_property_remove", text="", icon='X', emboss=False).index = index

    def _draw_prop_row(self, parent, prop, index, color=None):
        # Mesmo layout da barra lateral do Logic Bricks (space_logic.py)
        box = parent.box()
        set_box_color(box, color)
        row = box.row()
        row.prop(prop, "name", text="")
        row.prop(prop, "type", text="")
        row.prop(prop, "value", text="")
        row.prop(prop, "show_debug", text="", toggle=True, icon='INFO')
        self._draw_order_buttons(row, index)

    def _draw_header_row(self, box, prop, index):
        row = box.row(align=True)
        is_open = bool(prop.value)
        row.prop(prop, "value", text="", emboss=False,
                 icon='TRIA_DOWN' if is_open else 'TRIA_RIGHT')
        title, icon = self._split_tag(prop.name, "HEADER", "FULLSCREEN")
        row.label(text=title, icon=icon)
        row.operator("object.game_header_edit", text="", icon='GREASEPENCIL', emboss=False).index = index

        # Quadrado de cor pequeno, como no cabeçalho dos Logic Bricks
        color = None
        if not SHOW_HEADER_COLOR:
            self._draw_order_buttons(row, index)
            return is_open, color
        hc = find_header_color(prop.id_data, prop.name)
        sub = row.row(align=True)
        sub.ui_units_x = 1.0
        if hc is not None:
            color = hc.color
            sub.prop(hc, "color", text="")
            set_box_color(box, color)
        else:
            sub.operator("object.game_header_color_add", text="", icon='COLOR',
                         emboss=False).key = prop.name
        self._draw_order_buttons(row, index)
        return is_open, color

    def _draw_text_props(self, layout, game):
        # Propriedades "Text" e "Text-Res" de objetos de texto,
        # igual à barra lateral do Logic Bricks (space_logic.py)
        prop_index = game.properties.find("Text")
        prop_index_res = game.properties.find("Text-Res")

        if prop_index == -1:
            props = layout.operator("object.game_property_new", text="Add Text Game Property", icon='PLUS')
            props.name = "Text"
            props.type = 'STRING'
            return

        layout.operator("object.game_property_remove", text="Remove Text Game Property", icon='X').index = prop_index

        box = layout.box()
        row = box.row()
        sub = row.row()
        sub.enabled = False
        prop = game.properties[prop_index]
        sub.prop(prop, "name", text="", icon='FONT_DATA')
        row.prop(prop, "type", text="")
        row.label(text="See Text Object")

        sub = row.row(align=True)
        if prop_index_res == -1:
            props = sub.operator("object.game_property_new", text="", icon='PLUS')
            props.name = "Text-Res"
            props.type = 'FLOAT'
            return

        sub.operator("object.game_property_remove", text="", icon='X').index = prop_index_res
        row = box.row()
        sub = row.row()
        sub.enabled = False
        prop = game.properties[prop_index_res]
        sub.prop(prop, "name", text="", icon='FONT_DATA')
        row.prop(prop, "value", text="Resolution")
        row.label(text="Text Resolution(0.1-18)")

    def draw(self, context):
        layout = self.layout
        ob = context.active_object
        game = ob.game
        is_font = (ob.type == 'FONT')

        if is_font:
            layout.prop(ob.data, "use_game_text_preview")
            if ob.data.use_game_text_preview:
                layout.prop(ob.data, "use_game_text_hide_curve")
            self._draw_text_props(layout, game)

        row = layout.row(align=False)
        op = row.operator("object.game_property_new", text="Add Game Property", icon='PLUS')
        op.name = ""
        row.operator("object.game_header_add", text="Add Header", icon='PLUS')

        props_list = [
            (i, p) for i, p in enumerate(game.properties)
            if not (is_font and p.name in {"Text", "Text-Res"})
        ]
        if not props_list:
            return

        has_any_header = any(self._is_header(p.name) for _, p in props_list)

        if not has_any_header:
            for i, prop in props_list:
                self._draw_prop_row(layout, prop, i)
            return

        current_col = None
        group_open = True
        group_color = None

        for i, prop in props_list:
            if self._is_header(prop.name):
                box = layout.box()
                group_open, group_color = self._draw_header_row(box, prop, i)
                current_col = box.column() if group_open else None
                continue

            if current_col is None:
                if not group_open:
                    continue
                box = layout.box()
                box.label(text="Ungrouped Properties", icon="LINENUMBERS_ON")
                current_col = box.column()

            self._draw_prop_row(current_col, prop, i, group_color)

# ==============================================================================
# PAINEL CUSTOMIZADO: EXISTING COMPONENTS (Portado do Component Helper)
# ==============================================================================
class FLOWMENU_ListItem(PropertyGroup):
    name = StringProperty(name="Component", default="")

class FLOWMENU_UL_ComponentList(UIList):
    def draw_item(self, context, layout, data, item, icon, active_data, active_propname, index):
        parts = item.name.split(".")
        classNm = parts[-1] if len(parts) > 0 else item.name
        script = ".".join(parts[:-1]) + ".py" if len(parts) > 1 else "In .Range File"
        
        layout.label(text=classNm, translate=False, icon="GAME")
        layout.label(text=script, translate=False, icon="TEXT")

class FLOWMENU_OT_component_list_refresh(Operator):
    bl_idname = "wm.flowmenu_component_list_refresh"
    bl_label = "Refresh the Component List"
    bl_description = "Searches internal and external files for Python Components"
    
    def execute(self, context):
        scene = context.scene
        wm = context.window_manager
        
        try:
            from .functions.get_modules import get_modules, get_modules_in_range
            from .functions.set_scripts_dir import set_scripts_dir
            
            dict_modules = get_modules_in_range(scene)
            dict_modules.update(get_modules(set_scripts_dir()))
            
            wm.collection_modules.clear()
            for module in dict_modules:
                item = wm.collection_modules.add()
                item.value = module

            if len(wm.collection_modules) > 0 and wm.collection_modules_active >= len(wm.collection_modules):
                wm.collection_modules_active = 0
            
            # Força a atualização da lista de classes caso o índice não seja alterado
            # (Ex: continuou no 0, então o callback de update não dispara sozinho)
            from .functions.get_modules import update_classes_list
            wm["last_module_index"] = -1  # Força a liberação da trava
            wm.collection_classes.clear()
            update_classes_list(None, context)
                    
        except ImportError:
            pass
                                
        return {"FINISHED"}

class FLOWMENU_OT_component_list_add(Operator):
    bl_idname = "wm.flowmenu_component_list_add"
    bl_label = "Add Selected Component"
    bl_description = "Adds the selected component to the active object"
    
    def execute(self, context):
        wm = context.window_manager
        scene = context.scene
        
        idx_mod = wm.collection_modules_active
        idx_class = wm.collection_classes_active
        
        if len(wm.collection_modules) > idx_mod and len(wm.collection_classes) > idx_class:
            mod_name = wm.collection_modules[idx_mod].value
            cls_name = wm.collection_classes[idx_class].value
            
            try:
                from .functions.get_modules import get_modules, get_modules_in_range
                from .functions.set_scripts_dir import set_scripts_dir
                
                dict_modules = get_modules_in_range(scene)
                dict_modules.update(get_modules(set_scripts_dir()))
                
                if mod_name in dict_modules and cls_name in dict_modules[mod_name]:
                    nm = dict_modules[mod_name][cls_name]
                    
                    import sys
                    import bpy
                    blend_dir = bpy.path.abspath("//")
                    if blend_dir and blend_dir not in sys.path:
                        sys.path.append(blend_dir)
                        
                    bpy.ops.logic.python_component_register(component_name=nm)
                else:
                    self.report({'ERROR'}, tip_("Component path not found."))
            except Exception as e:
                self.report({'ERROR'}, tip_("Script error: check the console for missing imports or syntax errors."))
                print("[Component Manager] Failed to register: {}".format(e))
        else:
            self.report({'WARNING'}, tip_("No component selected or list is empty."))
            
        return {"FINISHED"}