"""UI Tree (protótipo): menus 2D montados no Node Editor.

Cada Screen (um Frame marcado com ui_screen) é uma tela do jogo; os nós
Button dentro dele são os botões, na mesma posição relativa.  Frames comuns
continuam servindo só para organizar.  As saídas do Button são eventos (mouse enter/exit,
press, release, click) e se ligam a nós de ação.  "Bake UI" grava tudo no
texto ui_tree_data.py, que o módulo range_ui_runtime lê no runtime.
"""

import bpy
import nodeitems_utils
from mathutils import Vector
from bpy.props import (BoolProperty, EnumProperty, FloatProperty,
                       FloatVectorProperty, IntProperty, StringProperty)
from bpy.types import Node, NodeSocket, NodeTree, Operator, Panel
from nodeitems_utils import NodeCategory, NodeItem


DATA_TEXT = "ui_tree_data.py"
EVENTS = ("On Enter", "On Exit", "On Over", "On Press", "On Release", "On Click")


class UITree(NodeTree):
    """Menu 2D desenhado por cima do render do jogo"""
    bl_idname = "RangeUITree"
    bl_label = "UI Tree"
    bl_icon = "MENU_PANEL"
    range_experimental = True  # cabeçalho do Node Editor mostra (Experimental)

    preview_state = EnumProperty(
        name="Preview", default="NORMAL",
        description="State shown on the selected buttons in the editor",
        items=(("NORMAL", "Normal", ""), ("HOVER", "Hover", ""), ("PRESSED", "Pressed", "")),
        update=lambda self, context: _redraw_node_editors(context))
    show_layers = BoolProperty(
        name="Layers View", default=False,
        description="Show the screen as stacked sheets in perspective, the front one being drawn over the others",
        update=lambda self, context: _redraw_node_editors(context))


    layers_direction = EnumProperty(
        name="Separation", default="DIAGONAL",
        description="How the sheets of the Layers View are spread apart",
        items=(("DIAGONAL", "Diagonal", "Each sheet a step to the right and below"),
               ("HORIZONTAL", "Horizontal", "Side by side, the front one on the right"),
               ("VERTICAL", "Vertical", "One above the other, the front one at the bottom"),
               ("ORBIT", "3D", "Turn the stack freely with the middle mouse button over the view")),
        update=lambda self, context: _redraw_node_editors(context))
    show_layer_list = BoolProperty(
        name="Layer List", default=False,
        description="List the widgets of the screen here, the front one first, to pick them and change their layer")
    layers_size = IntProperty(
        name="View Size", default=100, min=40, max=200, subtype="PERCENTAGE",
        description="Size of the Layers View (or drag its top-left corner)",
        update=lambda self, context: _redraw_node_editors(context))
    expand_list = BoolProperty(name="Layers", default=True, description="Show or hide the layer list")
    expand_widget = BoolProperty(name="Widget", default=True, description="Show or hide the widget options")
    # Deslocamento a partir do canto inferior direito, em pixels.
    layers_yaw = FloatProperty(default=35.0, min=-75.0, max=75.0)
    layers_pitch = FloatProperty(default=20.0, min=-60.0, max=60.0)
    layers_x = IntProperty(default=0, min=0)
    layers_y = IntProperty(default=0, min=0)


def _redraw_node_editors(context):
    for area in context.screen.areas:
        if area.type == "NODE_EDITOR":
            area.tag_redraw()


class UIEventSocket(NodeSocket):
    bl_idname = "RangeUIEventSocket"
    bl_label = "Event"

    def draw(self, context, layout, node, text):
        layout.label(text)

    def draw_color(self, context, node):
        return (1.0, 0.6, 0.1, 1.0)


class UINode:
    @classmethod
    def poll(cls, ntree):
        return ntree.bl_idname == UITree.bl_idname


def _color(name, default):
    return FloatVectorProperty(name=name, subtype="COLOR", size=4,
                               min=0.0, max=1.0, default=default)


# Ordem da grade 3x3 (como aparece no painel).
ANCHORS = ("TOP_LEFT", "TOP", "TOP_RIGHT", "LEFT", "CENTER", "RIGHT",
           "BOTTOM_LEFT", "BOTTOM", "BOTTOM_RIGHT")


def _keep_image(self, context):
    # O nó guarda só o nome: sem fake user a imagem não seria salva no arquivo.
    image = bpy.data.images.get(self.image_name)
    if image is not None:
        image.use_fake_user = True


KEY_HELP = "Key in locale/translations.csv; the text follows the game language (empty or unknown key = uses the text typed here)"


class UIWidgetNode(UINode):
    """Base dos widgets: o nó fica recolhido e serve de alça; o widget é a
    prévia desenhada embaixo dele, com largura = largura do nó e altura =
    Height."""
    bl_width_min = 20.0  # deixa a alça recolhida (width_hidden) estreita
    bl_width_max = 4096.0  # a largura do nó é a do widget na tela

    button_height = FloatProperty(name="Height", default=40.0, min=8.0, soft_max=200.0,
                                  description="Widget height (the width is the node's)")
    anchor = EnumProperty(
        name="Anchor", default="CENTER",
        description="Window point the widget follows when the Screen keeps its aspect",
        items=[(a, a.replace("_", " ").title(), "") for a in ANCHORS])

    layer = IntProperty(
        name="Layer", default=0, soft_min=-10, soft_max=10,
        description="Higher numbers are drawn in front, negative ones go behind. "
                    "With the same number the automatic order applies: panels, images, other widgets, buttons")

    def init(self, context):
        self.width = 200
        self.hide = True
        self.width_hidden = 20.0

    def draw_size(self, layout):
        row = layout.row(align=True)
        row.prop(self, "width", text="Width")
        row.prop(self, "button_height")

    def draw_label(self):
        # Recolhido, o nó é só a alça: sem texto para não cobrir a prévia.
        return " " if self.hide else self.bl_label


class UIButtonNode(UIWidgetNode, Node):
    bl_idname = "RangeUIButton"
    bl_label = "Button"

    text = StringProperty(name="Text", default="Button")
    translation_key = StringProperty(name="Translation Key", description=KEY_HELP)
    image_name = StringProperty(name="Image", update=_keep_image, description="Shown instead of the button background. In the game it is read from the file: use a relative path (//)")
    image_tint = _color("Tint", (1.0, 1.0, 1.0, 1.0))
    image_hover_tint = _color("Hover Tint", (1.0, 1.0, 1.0, 1.0))
    image_press_tint = _color("Pressed Tint", (0.7, 0.7, 0.7, 1.0))
    color = _color("Color", (0.20, 0.22, 0.26, 0.90))
    hover_color = _color("Hover", (0.30, 0.45, 0.75, 0.95))
    press_color = _color("Pressed", (0.15, 0.30, 0.55, 1.0))
    text_color = _color("Text Color", (1.0, 1.0, 1.0, 1.0))
    radius = FloatProperty(name="Roundness", default=1.0, min=0.0, max=1.0,
                           subtype="FACTOR", description="0 = square, 1 = capsule")
    border = FloatProperty(name="Border", default=0.0, min=0.0, max=0.3,
                           description="Border thickness, as a fraction of the height")
    border_color = _color("Border Color", (1.0, 1.0, 1.0, 0.8))
    text_size = FloatProperty(name="Text Size", default=0.45, min=0.1, max=1.0,
                              description="Text size, as a fraction of the height")
    font = StringProperty(
        name="Font", subtype="FILE_PATH",
        description="TTF/OTF file (empty = engine font). In the game it is read from the file: use a relative path (//) and ship it with the game")
    align = EnumProperty(name="Align", default="CENTER", items=(
        ("LEFT", "Left", ""), ("CENTER", "Center", ""), ("RIGHT", "Right", "")))
    shadow = BoolProperty(name="Shadow", default=False)
    disabled_color = _color("Disabled", (0.25, 0.25, 0.25, 0.6))
    enabled_prop = StringProperty(
        name="Enabled If", description="Bool property of the script owner; false = button disabled (gray, no events). Empty = always enabled")
    selected_prop = StringProperty(
        name="Selected If", description="Bool property of the script owner; true = button highlighted (e.g. chosen option)")
    hover_scale = FloatProperty(name="Hover Scale", default=1.06, min=0.5, max=2.0,
                                description="Button scale with the mouse over it")
    press_scale = FloatProperty(name="Press Scale", default=0.95, min=0.5, max=2.0,
                                description="Button scale while pressed (sinks)")
    anim_time = FloatProperty(name="Anim Time", default=0.12, min=0.0, max=2.0,
                              description="Color and scale transition time, in seconds (0 = instant)")

    def init(self, context):
        UIWidgetNode.init(self, context)
        for name in EVENTS:
            self.outputs.new(UIEventSocket.bl_idname, name)

    def draw_buttons(self, context, layout):
        layout.prop(self, "text", text="")

    def draw_buttons_ext(self, context, layout):
        layout.prop(self, "text")
        layout.prop(self, "translation_key")
        self.draw_size(layout)
        layout.prop_search(self, "image_name", bpy.data, "images")
        col = layout.column(align=True)
        if self.image():
            for prop in ("image_tint", "image_hover_tint", "image_press_tint"):
                col.prop(self, prop)
            layout.operator(RANGE_OT_ui_tree_image_aspect.bl_idname, icon="IMAGE_COL")
            col = layout.column(align=True)
        else:
            for prop in ("color", "hover_color", "press_color"):
                col.prop(self, prop)
        col.prop(self, "text_color")
        layout.prop(self, "font")
        layout.prop(self, "radius", slider=True)
        row = layout.row(align=True)
        row.prop(self, "border")
        row.prop(self, "border_color", text="")
        layout.prop(self, "text_size", slider=True)
        layout.row().prop(self, "align", expand=True)
        layout.prop(self, "shadow")
        col = layout.column(align=True)
        col.label("Animation:")
        col.prop(self, "hover_scale")
        col.prop(self, "press_scale")
        col.prop(self, "anim_time")

    def image(self):
        return bpy.data.images.get(self.image_name) if self.image_name else None

    def style(self):
        image = self.image()
        if image and image.filepath:
            # Com imagem (só a de arquivo: o jogo lê do disco) as cores de estado viram tinta, e a animação é a mesma.
            return self.base_style(image.filepath, self.image_tint, self.image_hover_tint,
                                   self.image_press_tint, (0.45, 0.45, 0.45, 0.7))
        return self.base_style("", self.color, self.hover_color, self.press_color, self.disabled_color)

    def base_style(self, image, color, hover, press, disabled):
        return {
            "image": image,
            "color": tuple(color), "hover": tuple(hover),
            "press": tuple(press), "text_color": tuple(self.text_color),
            "radius": self.radius, "border": self.border,
            "border_color": tuple(self.border_color), "text_size": self.text_size,
            "align": self.align, "shadow": self.shadow, "font": self.font,
            "disabled": tuple(disabled),
            "hover_scale": self.hover_scale, "press_scale": self.press_scale,
            "anim_time": self.anim_time,
        }


class UIHudNode(UIWidgetNode):
    """Widget de HUD: mostra propriedades de jogo de um objeto."""
    object_name = StringProperty(
        name="Object", description="Object with the properties (empty = script owner)")

    def draw_buttons(self, context, layout):
        layout.prop_search(self, "object_name", context.scene, "objects", text="")


class UIProgressBase(UIHudNode):
    """Comum à Progress Bar e ao Microphone Meter.  Um nó registrado não pode
    herdar de outro nó registrado: a classe do pai deixa de ser achada."""

    prop_name = StringProperty(name="Property", default="vida")
    min_value = FloatProperty(name="Min", default=0.0)
    max_value = FloatProperty(name="Max", default=100.0)
    bg_color = _color("Background", (0.0, 0.0, 0.0, 0.55))
    fill_color = _color("Fill", (0.25, 0.85, 0.35, 1.0))
    use_low_color = BoolProperty(name="Low Color", default=True,
                                 description="Blends toward this color as the bar empties")
    low_color = _color("Low", (0.9, 0.15, 0.1, 1.0))
    direction = EnumProperty(name="Direction", default="RIGHT", items=(
        ("RIGHT", "Right", ""), ("LEFT", "Left", ""), ("UP", "Up", ""), ("DOWN", "Down", "")))
    radius = FloatProperty(name="Roundness", default=0.4, min=0.0, max=1.0, subtype="FACTOR")

    def init(self, context):
        UIWidgetNode.init(self, context)
        self.button_height = 24.0

    def draw_buttons_ext(self, context, layout):
        layout.prop_search(self, "object_name", context.scene, "objects")
        layout.prop(self, "prop_name")
        row = layout.row(align=True)
        row.prop(self, "min_value")
        row.prop(self, "max_value")
        self.draw_size(layout)
        col = layout.column(align=True)
        col.prop(self, "bg_color")
        col.prop(self, "fill_color")
        row = layout.row(align=True)
        row.prop(self, "use_low_color")
        row.prop(self, "low_color", text="")
        layout.row().prop(self, "direction", expand=True)
        layout.prop(self, "radius", slider=True)

    def widget(self):
        return {
            "kind": "BAR", "property": self.prop_name,
            "min": self.min_value, "max": self.max_value,
            "bg": tuple(self.bg_color), "fill": tuple(self.fill_color),
            "use_low": self.use_low_color, "low": tuple(self.low_color),
            "direction": self.direction, "radius": self.radius,
        }

    def preview_values(self):
        return {self.prop_name: self.min_value + 0.7 * (self.max_value - self.min_value)}


class UIProgressBarNode(UIProgressBase, Node):
    bl_idname = "RangeUIProgressBar"
    bl_label = "Progress Bar"


class UILabelNode(UIHudNode, Node):
    bl_idname = "RangeUILabel"
    bl_label = "Label"

    text_format = StringProperty(
        name="Format", default="{velocidade:.0f} km/h",
        description="Text with properties in braces, e.g. {vida:.0f}, Lap {volta}/3")
    translation_key = StringProperty(name="Translation Key", description=KEY_HELP)
    text_color = _color("Color", (1.0, 1.0, 1.0, 1.0))
    text_size = FloatProperty(name="Text Size", default=0.8, min=0.1, max=1.0)
    font = StringProperty(
        name="Font", subtype="FILE_PATH",
        description="TTF/OTF file (empty = engine font). In the game it is read from the file: use a relative path (//) and ship it with the game")
    align = EnumProperty(name="Align", default="LEFT", items=(
        ("LEFT", "Left", ""), ("CENTER", "Center", ""), ("RIGHT", "Right", "")))
    shadow = BoolProperty(name="Shadow", default=True)

    def draw_buttons_ext(self, context, layout):
        layout.prop_search(self, "object_name", context.scene, "objects")
        layout.prop(self, "text_format")
        layout.prop(self, "translation_key")
        self.draw_size(layout)
        layout.prop(self, "font")
        layout.prop(self, "text_color")
        layout.prop(self, "text_size", slider=True)
        layout.row().prop(self, "align", expand=True)
        layout.prop(self, "shadow")

    def widget(self):
        return {
            "kind": "LABEL", "format": self.text_format, "key": self.translation_key, "color": tuple(self.text_color),
            "text_size": self.text_size, "align": self.align, "shadow": self.shadow,
            "font": self.font,
        }

    def preview_values(self):
        return {}


_FIT_ITEMS = (
    ("STRETCH", "Stretch", "Fills the rectangle, deforming the image"),
    ("CONTAIN", "Contain", "Whole image visible, keeps the proportion"),
    ("COVER", "Cover", "Fills the rectangle keeping the proportion (crops the excess)"))


class UIPanelNode(UIHudNode, Node):
    """Retângulo de fundo (atrás dos botões, caixa de diálogo...)."""
    bl_idname = "RangeUIPanel"
    bl_label = "Panel"

    color = _color("Color", (0.05, 0.06, 0.08, 0.75))
    radius = FloatProperty(name="Roundness", default=0.1, min=0.0, max=1.0, subtype="FACTOR")
    border = FloatProperty(name="Border", default=0.0, min=0.0, max=0.1,
                           description="Border thickness, as a fraction of the shorter side")
    border_color = _color("Border Color", (1.0, 1.0, 1.0, 0.5))
    image_name = StringProperty(name="Image", update=_keep_image, description="Drawn over the color (frame, texture). In the game it is read from the file: use a relative path (//)")
    image_tint = _color("Image Tint", (1.0, 1.0, 1.0, 1.0))
    fit = EnumProperty(name="Fit", default="STRETCH", items=_FIT_ITEMS)

    def init(self, context):
        UIWidgetNode.init(self, context)
        self.button_height = 200.0

    def draw_buttons(self, context, layout):
        layout.prop(self, "color", text="")

    def draw_buttons_ext(self, context, layout):
        self.draw_size(layout)
        layout.prop(self, "color")
        layout.prop(self, "radius", slider=True)
        row = layout.row(align=True)
        row.prop(self, "border")
        row.prop(self, "border_color", text="")
        layout.prop_search(self, "image_name", bpy.data, "images")
        layout.prop(self, "image_tint")
        layout.row().prop(self, "fit", expand=True)

    def image(self):
        return bpy.data.images.get(self.image_name) if self.image_name else None

    def widget(self):
        image = self.image()
        return {"kind": "PANEL", "color": tuple(self.color), "radius": self.radius,
                "border": self.border, "border_color": tuple(self.border_color),
                "path": image.filepath if image else "", "tint": tuple(self.image_tint),
                "fit": self.fit, "size": tuple(image.size) if image else (0, 0)}

    def preview_values(self):
        return {}


class UIImageNode(UIHudNode, Node):
    """Imagem (logo, ícone).  No jogo é lida do arquivo: use caminho
    relativo (//) e não deixe a imagem só empacotada."""
    bl_idname = "RangeUIImage"
    bl_label = "Image"

    image_name = StringProperty(name="Image", update=_keep_image)
    tint = _color("Tint", (1.0, 1.0, 1.0, 1.0))
    fit = EnumProperty(name="Fit", default="STRETCH", items=_FIT_ITEMS)
    backdrop = BoolProperty(name="Backdrop", default=False,
                            description="Fills the whole window and is drawn behind everything else on the screen")

    def init(self, context):
        UIWidgetNode.init(self, context)
        self.button_height = 100.0

    def draw_buttons(self, context, layout):
        layout.prop_search(self, "image_name", bpy.data, "images", text="")

    def draw_buttons_ext(self, context, layout):
        layout.prop_search(self, "image_name", bpy.data, "images")
        self.draw_size(layout)
        layout.prop(self, "tint")
        layout.row().prop(self, "fit", expand=True)
        layout.prop(self, "backdrop")
        layout.operator(RANGE_OT_ui_tree_image_aspect.bl_idname, icon="IMAGE_COL")

    def image(self):
        return bpy.data.images.get(self.image_name) if self.image_name else None

    def widget(self):
        image = self.image()
        return {"kind": "IMAGE", "path": image.filepath if image else "",
                "tint": tuple(self.tint), "fit": self.fit, "backdrop": self.backdrop,
                "size": tuple(image.size) if image else (0, 0)}

    def preview_values(self):
        return {}


class UIMinimapNode(UIHudNode, Node):
    """Mini mapa: imagem do mapa vista de cima e marcadores que seguem a
    posição dos objetos.  Object = jogador (seta); os outros marcadores são
    os objetos com a propriedade Marker Property ou com o prefixo no nome."""
    bl_idname = "RangeUIMinimap"
    bl_label = "Minimap"

    image_name = StringProperty(name="Image", update=_keep_image, description="Map seen from above (empty = only the background)")
    tint = _color("Tint", (1.0, 1.0, 1.0, 1.0))
    world_min = FloatVectorProperty(name="World Min", size=2, default=(-50.0, -50.0),
                                    description="World X/Y at the lower left corner of the image")
    world_max = FloatVectorProperty(name="World Max", size=2, default=(50.0, 50.0),
                                    description="World X/Y at the upper right corner of the image")
    zoom = FloatProperty(name="Zoom Radius", default=0.0, min=0.0, soft_max=500.0, unit="LENGTH",
                         description="World distance visible from the player to the edge "
                                     "(0 = whole map, fixed)")
    tilt = FloatProperty(name="Camera Tilt", default=0.0, min=0.0, max=1.0472, subtype="ANGLE",
                         description="0 = map seen from above; higher = seen from behind the player, "
                                     "in perspective (use with Zoom Radius and Rotate with Player)")
    rotate = BoolProperty(name="Rotate with Player", default=False,
                          description="The map turns so the player always faces up (needs Zoom Radius)")
    # A ordem guarda o valor salvo: o antigo Round (0) vira Circle.
    shape = EnumProperty(name="Shape", default="CIRCLE",
                         items=(("CIRCLE", "Circle", "Always round, centered in the widget"),
                                ("SQUARE", "Square", "Always square, centered in the widget"),
                                ("RECTANGLE", "Rectangle", "Fills the widget"),
                                ("ELLIPSE", "Ellipse", "Round, stretched to the widget")))
    radius = FloatProperty(name="Roundness", default=0.1, min=0.0, max=1.0, subtype="FACTOR")
    bg_color = _color("Background", (0.05, 0.06, 0.08, 0.75))
    border_style = EnumProperty(name="Border Style", default="SOFT",
                                items=(("NONE", "None", "Clean cut, no border"),
                                       ("SOLID", "Solid", "Border with a color"),
                                       ("SOFT", "Soft", "Transparent fade at the edge")))
    edge_softness = FloatProperty(name="Edge Softness", default=0.08, min=0.0, max=0.5, subtype="FACTOR",
                                  description="Width of the fade to transparent at the edge, "
                                              "as a fraction of the shorter side")
    border = FloatProperty(name="Border", default=0.02, min=0.0, max=0.1,
                           description="Border thickness, as a fraction of the shorter side")
    border_color = _color("Border Color", (1.0, 1.0, 1.0, 0.8))
    player_color = _color("Player", (1.0, 0.85, 0.1, 1.0))
    player_size = FloatProperty(name="Player Size", default=0.08, min=0.01, max=0.5, subtype="FACTOR")
    marker_prop = StringProperty(name="Marker Property", default="minimap",
                                 description="Objects with this game property get a marker")
    marker_prefix = StringProperty(name="Marker Prefix",
                                   description="Objects whose name starts with this get a marker")
    marker_color = _color("Markers", (1.0, 0.25, 0.2, 1.0))
    marker_size = FloatProperty(name="Marker Size", default=0.04, min=0.01, max=0.5, subtype="FACTOR")
    clamp_markers = BoolProperty(name="Keep Markers on Edge", default=True,
                                 description="Markers out of the visible area stay on the edge")

    def init(self, context):
        UIWidgetNode.init(self, context)
        self.width = 160
        self.button_height = 160.0

    def draw_buttons_ext(self, context, layout):
        layout.prop_search(self, "object_name", context.scene, "objects", text="Player")
        layout.prop_search(self, "image_name", bpy.data, "images")
        layout.prop(self, "tint")
        col = layout.column(align=True)
        col.prop(self, "world_min")
        col.prop(self, "world_max")
        row = layout.row(align=True)
        row.operator(RANGE_OT_ui_tree_minimap_bake_image.bl_idname, icon="RENDER_STILL")
        row.operator(RANGE_OT_ui_tree_minimap_fit.bl_idname, icon="FULLSCREEN_ENTER")
        self.draw_size(layout)
        layout.operator(RANGE_OT_ui_tree_image_aspect.bl_idname, icon="IMAGE_COL")
        layout.prop(self, "zoom")
        row = layout.row()
        row.active = self.zoom > 0.0
        row.prop(self, "rotate")
        row = layout.row()
        row.active = self.zoom > 0.0
        row.prop(self, "tilt", slider=True)
        layout.prop(self, "shape")
        if self.shape in ("SQUARE", "RECTANGLE"):
            layout.prop(self, "radius", slider=True)
        layout.prop(self, "bg_color")
        layout.prop(self, "border_style")
        if self.border_style == "SOFT":
            layout.prop(self, "edge_softness", slider=True)
        elif self.border_style == "SOLID":
            row = layout.row(align=True)
            row.prop(self, "border")
            row.prop(self, "border_color", text="")
        row = layout.row(align=True)
        row.prop(self, "player_color", text="")
        row.prop(self, "player_size")
        layout.prop(self, "marker_prop")
        layout.prop(self, "marker_prefix")
        row = layout.row(align=True)
        row.prop(self, "marker_color", text="")
        row.prop(self, "marker_size")
        layout.prop(self, "clamp_markers")

    def image(self):
        return bpy.data.images.get(self.image_name) if self.image_name else None

    def widget(self):
        image = self.image()
        return {
            "kind": "MINIMAP", "path": image.filepath if image else "",
            "tint": tuple(self.tint), "world_min": tuple(self.world_min),
            "world_max": tuple(self.world_max), "zoom": self.zoom, "rotate": self.rotate, "tilt": self.tilt,
            "shape": self.shape, "radius": self.radius, "bg": tuple(self.bg_color),
            "soft": self.edge_softness if self.border_style == "SOFT" else 0.0,
            "border": self.border if self.border_style == "SOLID" else 0.0, "border_color": tuple(self.border_color),
            "player_color": tuple(self.player_color), "player_size": self.player_size,
            "marker_prop": self.marker_prop, "marker_prefix": self.marker_prefix,
            "marker_color": tuple(self.marker_color), "marker_size": self.marker_size,
            "clamp": self.clamp_markers,
        }

    def preview_values(self):
        return {}

    def preview_markers(self):
        """Exemplo para a prévia: jogador no meio, dois marcadores perto."""
        (x0, y0), (x1, y1) = self.world_min, self.world_max
        cx, cy, sx, sy = (x0 + x1) * 0.5, (y0 + y1) * 0.5, (x1 - x0), (y1 - y0)
        return [(cx, cy, 0.0, True), (cx + sx * 0.15, cy + sy * 0.1, 0.0, False),
                (cx - sx * 0.2, cy - sy * 0.05, 0.0, False)]


class UIGaugeNode(UIHudNode, Node):
    """Velocímetro circular ligado a uma propriedade."""
    bl_idname = "RangeUIGauge"
    bl_label = "Gauge"

    prop_name = StringProperty(name="Property", default="velocidade")
    min_value = FloatProperty(name="Min", default=0.0)
    max_value = FloatProperty(name="Max", default=200.0)
    arc = FloatProperty(name="Arc", default=270.0, min=30.0, max=360.0,
                        description="Arc opening, in degrees")
    thickness = FloatProperty(name="Thickness", default=0.18, min=0.02, max=1.0, subtype="FACTOR")
    bg_color = _color("Background", (0.0, 0.0, 0.0, 0.55))
    fill_color = _color("Fill", (1.0, 0.55, 0.1, 1.0))
    use_low_color = BoolProperty(name="Low Color", default=False)
    low_color = _color("Low", (0.25, 0.85, 0.35, 1.0))
    needle = BoolProperty(name="Needle", default=True)
    needle_color = _color("Needle Color", (1.0, 1.0, 1.0, 1.0))
    text_format = StringProperty(name="Format", default="{velocidade:.0f}")
    text_color = _color("Text Color", (1.0, 1.0, 1.0, 1.0))

    def init(self, context):
        UIWidgetNode.init(self, context)
        self.width = 160
        self.button_height = 160.0

    def draw_buttons_ext(self, context, layout):
        layout.prop_search(self, "object_name", context.scene, "objects")
        layout.prop(self, "prop_name")
        row = layout.row(align=True)
        row.prop(self, "min_value")
        row.prop(self, "max_value")
        self.draw_size(layout)
        layout.prop(self, "arc")
        layout.prop(self, "thickness", slider=True)
        col = layout.column(align=True)
        col.prop(self, "bg_color")
        col.prop(self, "fill_color")
        row = layout.row(align=True)
        row.prop(self, "use_low_color")
        row.prop(self, "low_color", text="")
        row = layout.row(align=True)
        row.prop(self, "needle")
        row.prop(self, "needle_color", text="")
        layout.prop(self, "text_format")
        layout.prop(self, "text_color")

    def widget(self):
        return {
            "kind": "GAUGE", "property": self.prop_name,
            "min": self.min_value, "max": self.max_value, "arc": self.arc,
            "thickness": self.thickness, "bg": tuple(self.bg_color),
            "fill": tuple(self.fill_color), "use_low": self.use_low_color,
            "low": tuple(self.low_color), "needle": self.needle,
            "needle_color": tuple(self.needle_color), "format": self.text_format,
            "text_color": tuple(self.text_color),
        }

    def preview_values(self):
        return {self.prop_name: self.min_value + 0.6 * (self.max_value - self.min_value)}


class UIDialogueNode(UIHudNode, Node):
    """Caixa de diálogo: quebra o texto na largura, pagina pela altura e
    escreve letra a letra; Enter/Espaço/clique (ou botão A) completa a
    página e depois avança."""
    bl_idname = "RangeUIDialogue"
    bl_label = "Dialogue Box"

    source = EnumProperty(name="Source", default="TEXT", items=(
        ("TEXT", "Text", "The text typed here ({prop} shows properties)"),
        ("PROPERTY", "Property", "String property of the Object: empty hides the box, the end of the dialogue empties it"),
        ("TEXT_OBJECT", "Text Object", "Text of the Text object chosen in Object (hidden in 3D while the box shows it)")))
    text = StringProperty(
        name="Text", default="Olá, viajante! Este texto quebra sozinho na largura da caixa.|Use | para começar outra página.",
        description="Dialogue text: | starts a new page, \\n a new line, {prop} shows a property")
    prop_name = StringProperty(name="Property", default="dialogo",
                               description="String property with the text")
    speaker = StringProperty(name="Speaker Name", description="Name shown above the text ({prop} works); empty = no name")
    speed = FloatProperty(name="Speed", default=40.0, min=0.0, soft_max=200.0,
                          description="Letters per second (0 = the whole page at once)")
    letter_sound = StringProperty(name="Letter Sound", subtype="FILE_PATH",
                                  description="Short sound played while the letters appear (// = the .range folder)")
    color = _color("Color", (0.04, 0.05, 0.10, 0.85))
    radius = FloatProperty(name="Roundness", default=0.15, min=0.0, max=1.0, subtype="FACTOR")
    border = FloatProperty(name="Border", default=0.01, min=0.0, max=0.1,
                           description="Border thickness, as a fraction of the shorter side")
    border_color = _color("Border Color", (1.0, 1.0, 1.0, 0.6))
    text_color = _color("Text Color", (1.0, 1.0, 1.0, 1.0))
    speaker_color = _color("Speaker Color", (1.0, 0.8, 0.3, 1.0))
    text_size = FloatProperty(name="Text Size", default=18.0, min=4.0, soft_max=80.0,
                              description="Letter size, in editor units (scales with the screen)")
    line_spacing = FloatProperty(name="Line Spacing", default=1.3, min=0.8, max=3.0)
    padding = FloatProperty(name="Padding", default=14.0, min=0.0, soft_max=60.0,
                            description="Space between the border and the text, in editor units")
    shadow = BoolProperty(name="Shadow", default=True)

    def init(self, context):
        UIWidgetNode.init(self, context)
        self.width = 400
        self.button_height = 110.0
        for name in DIALOGUE_EVENTS:
            self.outputs.new(UIEventSocket.bl_idname, name)

    def draw_buttons(self, context, layout):
        layout.prop(self, "source", text="")

    def draw_buttons_ext(self, context, layout):
        box = layout.box()
        box.label("Text", icon="FONT_DATA")
        box.row().prop(self, "source", expand=True)
        if self.source == "TEXT":
            box.prop(self, "text", text="")
            box.label("| = new page,  \\n = new line", icon="INFO")
        elif self.source == "PROPERTY":
            box.prop_search(self, "object_name", context.scene, "objects")
            box.prop(self, "prop_name")
        else:
            box.prop_search(self, "object_name", context.scene, "objects", text="Text Object")
        box.prop(self, "speaker")
        box = layout.box()
        box.label("Typewriter", icon="TIME")
        box.prop(self, "speed")
        box.prop(self, "letter_sound", text="Sound")
        box = layout.box()
        box.label("Look", icon="COLOR")
        self.draw_size(box)
        col = box.column(align=True)
        for prop in ("color", "text_color", "speaker_color"):
            col.prop(self, prop)
        box.prop(self, "radius", slider=True)
        row = box.row(align=True)
        row.prop(self, "border")
        row.prop(self, "border_color", text="")
        col = box.column(align=True)
        col.prop(self, "text_size")
        col.prop(self, "line_spacing")
        col.prop(self, "padding")
        box.prop(self, "shadow")

    def widget(self):
        return {"kind": "DIALOGUE", "source": self.source,
                "text": self.text if self.source == "TEXT" else "",
                "property": self.prop_name if self.source == "PROPERTY" else "",
                "speaker": self.speaker, "speed": self.speed, "sound": self.letter_sound,
                "color": tuple(self.color), "radius": self.radius, "border": self.border,
                "border_color": tuple(self.border_color), "text_color": tuple(self.text_color),
                "speaker_color": tuple(self.speaker_color), "text_size": self.text_size,
                "line_spacing": self.line_spacing, "padding": self.padding,
                "shadow": self.shadow, "design_h": self.button_height}

    def preview_values(self):
        return {}


DIALOGUE_EVENTS = ("On Page", "On Finish")


class UIControlNode(UIHudNode):
    """Controle que o jogador mexe e que grava numa propriedade de jogo;
    a saída On Change dispara quando o valor muda."""

    def init(self, context):
        UIWidgetNode.init(self, context)
        self.button_height = 30.0
        self.outputs.new(UIEventSocket.bl_idname, "On Change")


class UIToggleNode(UIControlNode, Node):
    bl_idname = "RangeUIToggle"
    bl_label = "Toggle"

    prop_name = StringProperty(name="Property", default="som",
                               description="Bool property toggled by the click")
    text = StringProperty(name="Text", default="Som")
    color = _color("Color", (0.20, 0.22, 0.26, 0.90))
    on_color = _color("On Color", (0.30, 0.65, 1.0, 1.0))
    text_color = _color("Text Color", (1.0, 1.0, 1.0, 1.0))
    radius = FloatProperty(name="Roundness", default=0.3, min=0.0, max=1.0, subtype="FACTOR")
    text_size = FloatProperty(name="Text Size", default=0.6, min=0.1, max=1.0)
    audio = EnumProperty(name="Audio", default="NONE", items=(
        ("NONE", "None", "Only writes the property"),
        ("SOUND", "Sound On/Off", "On = game sound on; off = muted")))

    def draw_buttons(self, context, layout):
        layout.prop(self, "text", text="")

    def draw_buttons_ext(self, context, layout):
        layout.prop_search(self, "object_name", context.scene, "objects")
        layout.prop(self, "prop_name")
        layout.prop(self, "text")
        layout.prop(self, "audio")
        self.draw_size(layout)
        col = layout.column(align=True)
        for prop in ("color", "on_color", "text_color"):
            col.prop(self, prop)
        layout.prop(self, "radius", slider=True)
        layout.prop(self, "text_size", slider=True)

    def widget(self):
        return {"kind": "TOGGLE", "property": self.prop_name, "text": self.text,
                "color": tuple(self.color), "on_color": tuple(self.on_color),
                "text_color": tuple(self.text_color), "radius": self.radius,
                "text_size": self.text_size, "audio": self.audio}

    def preview_values(self):
        return {self.prop_name: True}


class UISliderNode(UIControlNode, Node):
    bl_idname = "RangeUISlider"
    bl_label = "Slider"

    prop_name = StringProperty(name="Property", default="volume",
                               description="Numeric property set by dragging")
    min_value = FloatProperty(name="Min", default=0.0)
    max_value = FloatProperty(name="Max", default=1.0)
    bg_color = _color("Track", (0.0, 0.0, 0.0, 0.55))
    fill_color = _color("Fill", (0.30, 0.65, 1.0, 1.0))
    knob_color = _color("Knob", (0.9, 0.9, 0.95, 1.0))
    audio = EnumProperty(name="Audio", default="NONE", items=(
        ("NONE", "None", "Only writes the property"),
        ("VOLUME", "Master Volume", "The value (between Min and Max) becomes the game's master volume")))

    def draw_buttons_ext(self, context, layout):
        layout.prop_search(self, "object_name", context.scene, "objects")
        layout.prop(self, "prop_name")
        row = layout.row(align=True)
        row.prop(self, "min_value")
        row.prop(self, "max_value")
        layout.prop(self, "audio")
        self.draw_size(layout)
        col = layout.column(align=True)
        for prop in ("bg_color", "fill_color", "knob_color"):
            col.prop(self, prop)

    def widget(self):
        return {"kind": "SLIDER", "property": self.prop_name,
                "min": self.min_value, "max": self.max_value,
                "bg": tuple(self.bg_color), "fill": tuple(self.fill_color),
                "knob": tuple(self.knob_color), "audio": self.audio}

    def preview_values(self):
        return {self.prop_name: self.min_value + 0.5 * (self.max_value - self.min_value)}


class UIMicMeterNode(UIProgressBase, Node):
    """Barra com o nível da voz no microfone (liga o microfone; na Web, depois de um clique)."""
    bl_idname = "RangeUIMicMeter"
    bl_label = "Microphone Meter"

    def init(self, context):
        UIProgressBase.init(self, context)
        self.prop_name = "microphone"
        self.min_value = 0.0
        self.max_value = 1.0
        self.use_low_color = False

    def draw_buttons(self, context, layout):
        pass  # o nível vem do microfone, não de um objeto

    def draw_buttons_ext(self, context, layout):
        layout.label("Shows the voice level (0..1)", icon='REC')
        UIProgressBase.draw_buttons_ext(self, context, layout)

    def widget(self):
        data = UIProgressBase.widget(self)
        data["source"] = "MIC"
        return data


class UITunerNode(UIHudNode, Node):
    """Afinador: mostra a nota do microfone e quantos cents ela está desafinada."""
    bl_idname = "RangeUITuner"
    bl_label = "Tuner"

    a4 = FloatProperty(name="A4 (Hz)", default=440.0, min=400.0, max=480.0,
                       description="Reference frequency of the note A4")
    tolerance = FloatProperty(name="Tolerance", default=5.0, min=1.0, max=50.0,
                              description="Cents from the exact note still shown as in tune")
    bg_color = _color("Background", (0.05, 0.06, 0.08, 0.8))
    in_tune_color = _color("In Tune", (0.25, 0.9, 0.35, 1.0))
    off_color = _color("Out of Tune", (1.0, 0.55, 0.1, 1.0))
    text_color = _color("Text Color", (1.0, 1.0, 1.0, 1.0))

    def init(self, context):
        UIWidgetNode.init(self, context)
        self.width = 300
        self.button_height = 140.0

    def draw_buttons(self, context, layout):
        layout.prop(self, "a4")

    def draw_buttons_ext(self, context, layout):
        layout.prop(self, "a4")
        layout.prop(self, "tolerance")
        self.draw_size(layout)
        col = layout.column(align=True)
        for prop in ("bg_color", "in_tune_color", "off_color", "text_color"):
            col.prop(self, prop)

    def widget(self):
        return {"kind": "TUNER", "source": "PITCH", "a4": self.a4, "tolerance": self.tolerance,
                "bg": tuple(self.bg_color), "in_tune": tuple(self.in_tune_color),
                "off": tuple(self.off_color), "text_color": tuple(self.text_color)}

    def preview_values(self):
        return {"note": "A4", "cents": 3.0}


HUD_NODES = (UIProgressBarNode, UILabelNode, UIPanelNode, UIImageNode, UIMinimapNode, UIGaugeNode,
             UIToggleNode, UISliderNode, UIDialogueNode, UIMicMeterNode, UITunerNode)


class UIActionNode(UINode):
    """Base das ações: uma entrada de evento e um parâmetro de texto."""
    param_label = ""

    value = StringProperty(name="Value")

    def init(self, context):
        # Vários botões podem disparar a mesma ação (ex.: um som de hover).
        self.inputs.new(UIEventSocket.bl_idname, "Event").link_limit = 4095

    def draw_buttons(self, context, layout):
        if self.param_label:
            layout.prop(self, "value", text=self.param_label)

    def payload(self):
        return self.value


class UIPrintNode(UIActionNode, Node):
    bl_idname = "RangeUIPrint"
    bl_label = "Print"
    action = "PRINT"
    param_label = "Text"


class UIMessageNode(UIActionNode, Node):
    bl_idname = "RangeUIMessage"
    bl_label = "Send Message"
    action = "MESSAGE"
    param_label = "Subject"


class UIScreenNode(UIActionNode, Node):
    bl_idname = "RangeUIScreen"
    bl_label = "Go To Screen"
    action = "SCREEN"
    param_label = "Screen"  # vazio esconde o menu


class UISceneNode(UIActionNode, Node):
    bl_idname = "RangeUIScene"
    bl_label = "Change Scene"
    action = "SCENE"
    param_label = "Scene"

    def draw_buttons(self, context, layout):
        layout.prop_search(self, "value", bpy.data, "scenes", text=self.param_label)


class UIQuitNode(UIActionNode, Node):
    bl_idname = "RangeUIQuit"
    bl_label = "Quit Game"
    action = "QUIT"


class UISetPropertyNode(UIActionNode, Node):
    bl_idname = "RangeUISetProperty"
    bl_label = "Set Property"
    action = "SET_PROP"

    prop_name = StringProperty(name="Property", description="Game property of the script owner")

    def draw_buttons(self, context, layout):
        layout.prop(self, "prop_name", text="")
        layout.prop(self, "value", text="=")

    def payload(self):
        return (self.prop_name, self.value)


class UISoundNode(UIActionNode, Node):
    bl_idname = "RangeUISound"
    bl_label = "Play Sound"
    action = "SOUND"

    filepath = StringProperty(name="File", subtype="FILE_PATH",
                              description="Sound played on the event (// = the .range folder)")
    volume = FloatProperty(name="Volume", default=1.0, min=0.0, soft_max=2.0)

    def draw_buttons(self, context, layout):
        layout.prop(self, "filepath", text="")
        layout.prop(self, "volume")

    def payload(self):
        return (self.filepath, self.volume)


class UIAddPropertyNode(UIActionNode, Node):
    bl_idname = "RangeUIAddProperty"
    bl_label = "Add Property"
    action = "ADD_PROP"

    prop_name = StringProperty(name="Property", description="Numeric property of the script owner")

    def draw_buttons(self, context, layout):
        layout.prop(self, "prop_name", text="")
        layout.prop(self, "value", text="+")

    def payload(self):
        return (self.prop_name, self.value)


class UITogglePropertyNode(UIActionNode, Node):
    bl_idname = "RangeUIToggleProperty"
    bl_label = "Toggle Property"
    action = "TOGGLE_PROP"
    param_label = "Property"


class UIShowDialogueNode(UIActionNode, Node):
    """Põe o texto numa propriedade: a de um Dialogue Box (Source =
    Property) ou a "Text" de um objeto Text com Setup Dialogue.  Um botão
    abre a conversa sem script."""
    bl_idname = "RangeUIShowDialogue"
    bl_label = "Show Dialogue"
    action = "DIALOGUE"

    object_name = StringProperty(
        name="Object", description="Object that gets the text (empty = script owner)")
    prop_name = StringProperty(name="Property", default="dialogo",
                               description="Property read by the Dialogue Box (Text for a Text object)")

    def draw_buttons(self, context, layout):
        layout.prop_search(self, "object_name", context.scene, "objects", text="")
        layout.prop(self, "prop_name", text="")
        layout.prop(self, "value", text="")

    def payload(self):
        return (self.object_name, self.prop_name, self.value)


class UIRunPythonNode(UIActionNode, Node):
    """Chama modulo.funcao(ui); ui.owner é o dono do script."""
    bl_idname = "RangeUIRunPython"
    bl_label = "Run Python"
    action = "PYTHON"
    param_label = "Function"


class UIMicrophoneOnNode(UIActionNode, Node):
    """Liga o microfone. Na Web o navegador só pede permissão depois de um clique/toque."""
    bl_idname = "RangeUIMicrophoneOn"
    bl_label = "Enable Microphone"
    action = "MIC_ON"


ACTION_NODES = (UIPrintNode, UIMessageNode, UIScreenNode, UISceneNode, UIQuitNode,
                UISoundNode, UISetPropertyNode, UIAddPropertyNode, UITogglePropertyNode,
                UIShowDialogueNode, UIRunPythonNode, UIMicrophoneOnNode)


def _abs_location(node):
    x, y = node.location
    parent = node.parent
    while parent is not None:
        x += parent.location.x
        y += parent.location.y
        parent = parent.parent
    return x, y


def _actions_for(socket):
    actions = []
    for link in socket.links:
        target = link.to_node
        if target.bl_idname == "NodeReroute":
            # Reroute só repassa: segue para os nós ligados depois dele.
            actions.extend(_actions_for(target.outputs[0]))
            continue
        if getattr(target, "action", None):
            actions.append((target.action, target.payload()))
    return actions


def _is_screen(node):
    return node.bl_idname == "NodeFrame" and node.ui_screen


def _canvas(frame, scene):
    """Retângulo da tela do jogo (x, y do topo, largura, altura), em unidades
    da view.  O desenho do Frame em C (drawnode.c) faz o mesmo: Screen não
    cresce com os filhos e a altura segue a proporção da resolução."""
    x, y = _abs_location(frame)
    render = scene.render
    return x, y, frame.width, frame.width * render.resolution_y / render.resolution_x


def bake_tree(tree, scene):
    screens = []
    for frame in tree.nodes:
        if not _is_screen(frame):
            continue
        fx, fy, fw, fh = _canvas(frame, scene)
        buttons = []
        widgets = []
        for node in tree.nodes:
            if node.parent != frame:
                continue
            # Nó de ação, Reroute ou Frame dentro da Screen não é widget nem botão.
            if not isinstance(node, UIHudNode) and node.bl_idname != UIButtonNode.bl_idname:
                continue
            nx, ny = _abs_location(node)
            # Retângulo normalizado na tela: x da esquerda, y do topo.
            rect = ((nx - fx) / fw, (fy - ny) / fh, node.width / fw, node.button_height / fh)
            if isinstance(node, UIHudNode):
                data = node.widget()
                data["rect"] = rect
                data["object"] = node.object_name
                data["anchor"] = node.anchor
                data["layer"] = node.layer
                if isinstance(node, (UIControlNode, UIDialogueNode)):
                    data["events"] = {s.name: _actions_for(s) for s in node.outputs if s.is_linked}
                widgets.append(data)
                continue
            if node.bl_idname != UIButtonNode.bl_idname:
                continue
            buttons.append({
                "name": node.text or node.name,
                "text": node.text,
                "key": node.translation_key,
                "rect": rect,
                "layer": node.layer,
                "style": node.style(),
                "anchor": node.anchor,
                "enabled_prop": node.enabled_prop,
                "selected_prop": node.selected_prop,
                "events": {s.name: _actions_for(s) for s in node.outputs if s.is_linked},
            })
        screens.append({"name": frame.label or frame.name, "location": (fx, fy),
                        "hud": frame.ui_hud, "buttons": buttons, "widgets": widgets,
                        "fade": frame.ui_fade, "block_hud": frame.ui_block_hud,
                        "freeze_hud": frame.ui_freeze_hud, "scale_mode": frame.ui_scale_mode,
                        "depth": frame.ui_depth, "enter": frame.ui_enter,
                        "design": (fw, fh), "camera": frame.ui_camera if frame.ui_hud else "",
                        "sounds": {"hover": frame.ui_hover_sound, "click": frame.ui_click_sound}})
    # A tela inicial é a Screen mais acima e à esquerda no editor.
    screens.sort(key=lambda s: (-s["location"][1], s["location"][0]))
    return {"tree": tree.name, "screens": screens}


def write_bake(tree, scene):
    data = bake_tree(tree, scene)
    text = bpy.data.texts.get(DATA_TEXT) or bpy.data.texts.new(DATA_TEXT)
    text.from_string("# Gerado por Bake UI (UI Tree). Não editar.\nDATA = %r\n" % data)
    return data


def _baked_tree():
    """A UI Tree que vai para o jogo: a do último Bake ou, se ainda não houve
    Bake, a única UI Tree do arquivo."""
    text = bpy.data.texts.get(DATA_TEXT)
    if text is not None:
        import ast
        try:
            name = ast.literal_eval(text.as_string().split("DATA = ", 1)[1])["tree"]
        except (IndexError, KeyError, ValueError, SyntaxError):
            name = None
        tree = bpy.data.node_groups.get(name) if name else None
        if tree is not None and tree.bl_idname == UITree.bl_idname:
            return tree
    trees = [t for t in bpy.data.node_groups if t.bl_idname == UITree.bl_idname]
    return trees[0] if len(trees) == 1 else None


@bpy.app.handlers.persistent
def _auto_bake(_scene):
    """Bake automático ao apertar P e ao salvar (o export salva o arquivo):
    o jogo nunca roda com um menu velho."""
    # Uma UI Tree só é usada pelo Node Editor: sem fake user ela some ao salvar
    # depois que o editor mostra outra árvore.
    for ui_tree in bpy.data.node_groups:
        if ui_tree.bl_idname == "RangeUITree" and not ui_tree.use_fake_user:
            ui_tree.use_fake_user = True
    tree = _baked_tree()
    if tree is None:
        return
    try:
        write_bake(tree, bpy.context.scene)
    except Exception as exc:  # um Bake quebrado não pode impedir de jogar/salvar
        print("[UI Tree] Automatic bake failed: %s" % exc)


class RANGE_OT_ui_tree_bake(Operator):
    """Write the UI Tree menus to the ui_tree_data.py text for the game"""
    bl_idname = "node.range_ui_tree_bake"
    bl_label = "Bake UI"

    @classmethod
    def poll(cls, context):
        tree = getattr(context.space_data, "edit_tree", None)
        return tree is not None and tree.bl_idname == UITree.bl_idname

    def execute(self, context):
        data = write_bake(context.space_data.edit_tree, context.scene)
        count = sum(len(s["buttons"]) for s in data["screens"])
        self.report({'INFO'}, bpy.app.translations.pgettext_tip("UI: %d screen(s), %d button(s)") % (len(data["screens"]), count))
        return {'FINISHED'}


def _active_frame(context):
    node = context.space_data.edit_tree.nodes.active
    return node if node is not None and _is_screen(node) else None


class RANGE_OT_ui_tree_image_aspect(Operator):
    """Fit the widget height to the image aspect"""
    bl_idname = "node.range_ui_tree_image_aspect"
    bl_label = "Fit Image Aspect"

    def execute(self, context):
        node = context.active_node
        image = node.image() if isinstance(node, (UIImageNode, UIMinimapNode, UIButtonNode, UIPanelNode)) else None
        if image is None or not image.size[0]:
            return {'CANCELLED'}
        node.button_height = node.width * image.size[1] / image.size[0]
        return {'FINISHED'}


class RANGE_OT_ui_tree_minimap_fit(Operator):
    """Set World Min/Max to the area of the selected objects (or of all meshes)"""
    bl_idname = "node.range_ui_tree_minimap_fit"
    bl_label = "Fit to Scene"

    def execute(self, context):
        node = context.active_node
        if not isinstance(node, UIMinimapNode):
            return {'CANCELLED'}
        objects = [o for o in context.scene.objects if o.select] or _map_objects(context.scene, node)
        bounds = _bounds(objects)
        if bounds is None:
            return {'CANCELLED'}
        node.world_min, node.world_max = bounds
        return {'FINISHED'}


def _is_marker(obj, node):
    """Jogador e marcadores do nó: andam no jogo, não entram na imagem."""
    if obj.name == node.object_name:
        return True
    if node.marker_prop and node.marker_prop in obj.game.properties:
        return True
    return bool(node.marker_prefix) and obj.name.startswith(node.marker_prefix)


def _map_objects(scene, node):
    """Malhas visíveis que formam o mapa (pista, chão, prédios)."""
    return [o for o in scene.objects if o.type == "MESH" and o.is_visible(scene)
            and not o.hide_render and not _is_marker(o, node)]


def _bounds(objects, margin=0.0):
    xs, ys = [], []
    for obj in objects:
        for corner in obj.bound_box:
            p = obj.matrix_world * Vector(corner)
            xs.append(p.x)
            ys.append(p.y)
    if not xs:
        return None
    mx = (max(xs) - min(xs)) * margin
    my = (max(ys) - min(ys)) * margin
    return (min(xs) - mx, min(ys) - my), (max(xs) + mx, max(ys) + my)


# O jogo lê o PNG do disco: sem .range salvo ele iria para a pasta temporária,
# que some ao fechar o editor, e o mapa ficaria branco.
UNSAVED_MAP_ERROR = "Save the .range first: the map image is stored next to it"


def bake_minimap_image(scene, node, size=1024):
    """Foto ortográfica de cima das malhas do mapa (sem jogador nem
    marcadores), com fundo transparente.  Salva o PNG ao lado do .range,
    liga a imagem ao nó e acerta World Min/Max para a área exata da foto.
    Devolve o caminho salvo ou levanta RuntimeError."""
    import os
    if not bpy.data.filepath:
        raise RuntimeError(bpy.app.translations.pgettext_tip(UNSAVED_MAP_ERROR))
    objects = _map_objects(scene, node)
    # Sem margem: a borda da foto é o chão, e o clamp da textura o estende
    # para fora em vez de mostrar uma faixa transparente.
    bounds = _bounds(objects)
    if bounds is None:
        raise RuntimeError("Nenhuma malha visível para o mapa")
    (x0, y0), (x1, y1) = bounds
    sx, sy = max(x1 - x0, 1e-3), max(y1 - y0, 1e-3)
    top = max((o.matrix_world * Vector(c)).z for o in objects for c in o.bound_box)

    folder = os.path.dirname(bpy.path.abspath(bpy.data.filepath))
    base = os.path.splitext(os.path.basename(bpy.data.filepath))[0]
    filename = "%s_minimap.png" % bpy.path.clean_name(base)
    path = os.path.join(folder, filename)

    r = scene.render
    saved = (r.engine, r.resolution_x, r.resolution_y, r.resolution_percentage, r.alpha_mode,
             r.filepath, r.image_settings.file_format, r.image_settings.color_mode,
             r.use_border, scene.camera)
    hidden = [o for o in scene.objects if not o.hide_render and o.type == "MESH" and o not in objects]
    # Câmera e sol olhando de cima: o especular cobriria o mapa todo de branco.
    shiny = [o.data for o in scene.objects if o.type == "LAMP" and o.data.use_specular]
    cam_data = bpy.data.cameras.new("MinimapBake")
    cam = bpy.data.objects.new("MinimapBake", cam_data)
    lamp = None
    try:
        scene.objects.link(cam)
        cam.layers = scene.layers
        cam_data.type = "ORTHO"
        cam_data.ortho_scale = max(sx, sy)
        cam_data.clip_start, cam_data.clip_end = 0.1, top + 10000.0
        cam.location = ((x0 + x1) * 0.5, (y0 + y1) * 0.5, top + 50.0)
        cam.rotation_euler = (0.0, 0.0, 0.0)  # olha para -Z, +Y no alto da foto
        if not any(o.type == "LAMP" and o.is_visible(scene) for o in scene.objects):
            lamp = bpy.data.objects.new("MinimapBakeLight", bpy.data.lamps.new("MinimapBakeLight", "HEMI"))
            scene.objects.link(lamp)
            lamp.layers = scene.layers
        for o in hidden:
            o.hide_render = True
        for lamp_data in shiny:
            lamp_data.use_specular = False
        scene.camera = cam
        r.engine = "BLENDER_RENDER"
        # Proporção da foto = proporção da área: a imagem cobre World Min/Max exatos.
        long_side = max(sx, sy)
        r.resolution_x = max(16, int(round(size * sx / long_side)))
        r.resolution_y = max(16, int(round(size * sy / long_side)))
        r.resolution_percentage = 100
        r.use_border = False
        r.alpha_mode = "TRANSPARENT"
        r.image_settings.file_format = "PNG"
        r.image_settings.color_mode = "RGBA"
        r.filepath = path
        bpy.ops.render.render(write_still=True, scene=scene.name)
    finally:
        for o in hidden:
            o.hide_render = False
        for lamp_data in shiny:
            lamp_data.use_specular = True
        (r.engine, r.resolution_x, r.resolution_y, r.resolution_percentage, r.alpha_mode,
         r.filepath, r.image_settings.file_format, r.image_settings.color_mode,
         r.use_border, scene.camera) = saved
        scene.objects.unlink(cam)
        bpy.data.objects.remove(cam)
        bpy.data.cameras.remove(cam_data)
        if lamp is not None:
            lamp_data = lamp.data
            scene.objects.unlink(lamp)
            bpy.data.objects.remove(lamp)
            bpy.data.lamps.remove(lamp_data)

    image = next((i for i in bpy.data.images
                  if bpy.path.abspath(i.filepath) == path), None)
    if image is None:
        image = bpy.data.images.load(path)
    else:
        image.reload()
    image.filepath = "//" + filename  # o jogo lê do arquivo, relativo ao .range
    image.use_fake_user = True  # o nó guarda só o nome: sem usuário a imagem some ao salvar
    node.image_name = image.name
    node.world_min, node.world_max = (x0, y0), (x1, y1)
    return path


class RANGE_OT_ui_tree_minimap_bake_image(Operator):
    """Take a top-down picture of the scene (without the player and markers) and use it as the map image"""
    bl_idname = "node.range_ui_tree_minimap_bake_image"
    bl_label = "Bake Map Image"

    def execute(self, context):
        node = context.active_node
        if not isinstance(node, UIMinimapNode):
            return {'CANCELLED'}
        try:
            path = bake_minimap_image(context.scene, node)
        except RuntimeError as exc:
            self.report({'ERROR'}, str(exc))
            return {'CANCELLED'}
        self.report({'INFO'}, bpy.app.translations.pgettext_tip("Map saved to %s") % path)
        return {'FINISHED'}


# Estilos do Add > Minimap: (shape, border, zoom em fração do mapa, rotate,
# tilt, largura, altura, posição no HUD 640x360, âncora).
MINIMAP_STYLES = {
    "RADAR": ("CIRCLE", "SOFT", 0.3, True, 0.0, 150, 150, (474, -16), "TOP_RIGHT"),
    "FULL": ("SQUARE", "SOLID", 0.0, False, 0.0, 150, 150, (474, -16), "TOP_RIGHT"),
    "GPS": ("RECTANGLE", "SOFT", 0.25, True, 0.87, 220, 130, (404, -214), "BOTTOM_RIGHT"),
}


def _hud_frame(tree):
    """HUD Screen da árvore; cria uma abaixo do que já existe se não houver."""
    frame = next((n for n in tree.nodes if _is_screen(n) and n.ui_hud), None)
    if frame is not None:
        return frame
    bottom = min((n.location.y - n.height for n in tree.nodes if n.parent is None), default=150.0)
    frame = tree.nodes.new("NodeFrame")
    frame.name = frame.label = "HUD"
    frame.ui_screen = frame.ui_hud = True
    frame.shrink = False
    frame.width = 640.0
    frame.location = (0.0, bottom - 150.0)
    return frame


def add_minimap(context, player, style="RADAR", bake_image=True):
    """Tudo que o mini mapa precisa, a partir do objeto do jogador: UI Tree
    (a existente ou uma nova), HUD Screen, nó Minimap, imagem do mapa,
    lógica da UI e Bake.  Devolve o nó."""
    scene = context.scene
    tree = _baked_tree() or next((t for t in bpy.data.node_groups if t.bl_idname == UITree.bl_idname), None)
    if tree is None:
        tree = bpy.data.node_groups.new("UI", UITree.bl_idname)
    tree.use_fake_user = True  # árvore sem usuário some ao salvar
    frame = _hud_frame(tree)
    shape, border, zoom, rotate, tilt, w, h, (x, y), anchor = MINIMAP_STYLES[style]
    node = tree.nodes.new(UIMinimapNode.bl_idname)
    node.parent = frame
    node.location = (x, y)
    node.width, node.button_height = w, h
    node.anchor = anchor
    node.object_name = player.name
    node.shape, node.border_style = shape, border
    node.rotate, node.tilt = rotate, tilt
    for other in tree.nodes:
        other.select = False
    node.select = True
    tree.nodes.active = node
    # Sem foto nova: usa a de outro mini mapa da árvore, com a mesma área.
    other = next((n for n in tree.nodes if isinstance(n, UIMinimapNode)
                  and n != node and n.image()), None)
    if bake_image:
        bake_minimap_image(scene, node)
    elif other is not None:
        node.image_name = other.image_name
        node.world_min, node.world_max = other.world_min, other.world_max
    else:
        bounds = _bounds(_map_objects(scene, node))
        if bounds is not None:
            node.world_min, node.world_max = bounds
    (x0, y0), (x1, y1) = node.world_min, node.world_max
    node.zoom = max(x1 - x0, y1 - y0) * zoom
    owner = scene.camera
    if owner is None:
        owner = bpy.data.objects.new("UI", None)
        scene.objects.link(owner)
    setup_game_logic(owner, tree)
    write_bake(tree, scene)
    return node


class RANGE_OT_add_minimap(Operator):
    """Add a minimap to the HUD that follows the active object (the player): map image, UI Tree node and game logic"""
    bl_idname = "object.range_add_minimap"
    bl_label = "Minimap"
    bl_options = {'REGISTER', 'UNDO'}

    style = EnumProperty(name="Style", default="RADAR", items=(
        ("RADAR", "Radar", "Round, follows and turns with the player, soft edge"),
        ("FULL", "Whole Map", "Square, the whole map without turning"),
        ("GPS", "GPS 3D", "Rectangle seen from behind the player, in perspective")))
    bake_image = BoolProperty(name="Bake Map Image", default=True,
                              description="Take a top-down picture of the scene for the map")

    @classmethod
    def poll(cls, context):
        return context.active_object is not None and context.mode == "OBJECT"

    def execute(self, context):
        if self.bake_image and not bpy.data.filepath:
            self.report({'ERROR'}, bpy.app.translations.pgettext_tip(UNSAVED_MAP_ERROR))
            return {'CANCELLED'}
        try:
            node = add_minimap(context, context.active_object, self.style, self.bake_image)
        except RuntimeError as exc:
            self.report({'ERROR'}, str(exc))
            return {'CANCELLED'}
        self.report({'INFO'}, "Mini mapa adicionado na UI Tree '%s' (marque outros objetos com a "
                              "propriedade '%s')" % (node.id_data.name, node.marker_prop))
        return {'FINISHED'}


def _draw_add_minimap(self, context):
    if context.scene.render.engine == "BLENDER_GAME":
        self.layout.operator_menu_enum(RANGE_OT_add_minimap.bl_idname, "style",
                                       text="Minimap", icon="WORLD")


MINIMAP_COLOR_PROP = "minimap_color"


def _minimap_prop_name():
    """A propriedade que os nós Minimap procuram; `minimap` é o padrão."""
    for tree in bpy.data.node_groups:
        if tree.bl_idname == UITree.bl_idname:
            for node in tree.nodes:
                if isinstance(node, UIMinimapNode) and node.marker_prop:
                    return node.marker_prop
    return "minimap"


def _set_game_prop(ob, name, typ, value):
    """Cria, troca ou (value None) apaga uma propriedade de jogo de `ob`."""
    props = ob.game.properties
    scene = bpy.context.scene
    active = scene.objects.active
    scene.objects.active = ob
    if value is None:
        if name in props:
            bpy.ops.object.game_property_remove(index=props.find(name))
    else:
        if name not in props:
            bpy.ops.object.game_property_new(type=typ, name=name)
        props[name].value = value
    scene.objects.active = active


def _minimap_show_get(self):
    return _minimap_prop_name() in self.game.properties


def _minimap_show_set(self, value):
    _set_game_prop(self, _minimap_prop_name(), "BOOL", True if value else None)


def _minimap_use_color_get(self):
    return MINIMAP_COLOR_PROP in self.game.properties


def _minimap_use_color_set(self, value):
    _set_game_prop(self, MINIMAP_COLOR_PROP, "STRING", "#ffffff" if value else None)


def _minimap_color_get(self):
    prop = self.game.properties.get(MINIMAP_COLOR_PROP)
    try:
        value = prop.value.lstrip("#")
        return tuple(int(value[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    except (AttributeError, ValueError):
        return (1.0, 1.0, 1.0)


def _minimap_color_set(self, value):
    text = "#%02x%02x%02x" % tuple(int(round(c * 255.0)) for c in value)
    _set_game_prop(self, MINIMAP_COLOR_PROP, "STRING", text)


class OBJECT_PT_range_minimap(Panel):
    bl_label = "Minimap"
    bl_space_type = "PROPERTIES"
    bl_region_type = "WINDOW"
    bl_context = "object"
    bl_options = {"DEFAULT_CLOSED"}

    @classmethod
    def poll(cls, context):
        return (context.object is not None and context.scene.render.engine == "BLENDER_GAME" and
                context.window_manager.ae_object_panel_category == "GAME")

    def draw(self, context):
        layout = self.layout
        ob = context.object
        layout.prop(ob, "range_minimap_show")
        row = layout.row(align=True)
        row.active = ob.range_minimap_show
        row.prop(ob, "range_minimap_use_color")
        sub = row.row(align=True)
        sub.active = ob.range_minimap_use_color
        sub.prop(ob, "range_minimap_color", text="")


class RANGE_OT_ui_tree_capture(Operator):
    """Render the scene camera and use it as the active Frame's backdrop"""
    bl_idname = "node.range_ui_tree_capture"
    bl_label = "Capture Camera"

    @classmethod
    def poll(cls, context):
        return RANGE_OT_ui_tree_bake.poll(context) and _active_frame(context) is not None

    def execute(self, context):
        import os
        frame = _active_frame(context)
        scene = context.scene
        if scene.camera is None:
            self.report({'ERROR'}, bpy.app.translations.pgettext_tip("The scene has no camera"))
            return {'CANCELLED'}
        bpy.ops.render.opengl()
        path = os.path.join(bpy.app.tempdir, "ui_backdrop_%s.png" % bpy.path.clean_name(frame.name))
        bpy.data.images["Render Result"].save_render(path)
        name = "UI Backdrop %s" % frame.name
        image = bpy.data.images.get(name)
        if image is None:
            image = bpy.data.images.load(path)
            image.name = name
        else:
            image.filepath = path
            image.reload()
        image.pack()
        frame.ui_backdrop = image.name
        return {'FINISHED'}


def add_template(tree, kind, origin=(0.0, 0.0)):
    """Monta uma tela pronta na UI Tree: MENU = Menu (Jogar/Opções/Sair) +
    Opcoes (Som, Volume, Voltar); HUD = vida e velocímetro.  Devolve os
    Frames criados."""
    ox, oy = origin

    def frame(name, x, y, hud=False):
        node = tree.nodes.new("NodeFrame")
        node.name = node.label = name
        node.ui_screen = True
        node.ui_hud = hud
        node.ui_scale_mode = "KEEP"
        node.shrink = False
        node.location = (ox + x, oy + y)
        node.width, node.height = 640, 360
        return node

    def widget(cls, parent, x, y, width, height=None):
        node = tree.nodes.new(cls.bl_idname)
        node.parent = parent
        node.location = (x, y)  # relativo ao Frame, y para baixo é negativo
        node.width = width
        if height is not None:
            node.button_height = height
        return node

    def action(cls, value, x, y, *sources):
        node = tree.nodes.new(cls.bl_idname)
        node.value = value
        node.location = (ox + x, oy + y)
        for source, event in sources:
            tree.links.new(source.outputs[event], node.inputs[0])
        return node

    if kind == "HUD":
        hud = frame("HUD", 0, 0, hud=True)
        bar = widget(UIProgressBarNode, hud, 20, -20, 220, 24)
        life = widget(UILabelNode, hud, 20, -48, 220, 24)
        life.text_format = "Vida {vida:.0f}"
        gauge = widget(UIGaugeNode, hud, 480, -190, 140, 140)
        unit = widget(UILabelNode, hud, 480, -330, 140, 24)
        unit.text_format = "km/h"
        unit.align = "CENTER"
        for node in (bar, life):
            node.anchor = "TOP_LEFT"
        for node in (gauge, unit):
            node.anchor = "BOTTOM_RIGHT"
        # Pause (embaixo no meio, bom para toque): volta ao menu e esconde o HUD.
        pause = widget(UIButtonNode, hud, 296, -304, 48, 44)
        pause.text = "II"
        pause.anchor = "BOTTOM"
        action(UIScreenNode, "Menu", 800, 0, (pause, "On Click"))
        hud_off = action(UISetPropertyNode, "False", 800, -100, (pause, "On Click"))
        hud_off.prop_name = "ui_hud"
        # A e B: botões de ação comuns. Enquanto apertados, botao_a/botao_b
        # ficam True; o script do jogo lê a propriedade.
        for i, name in enumerate(("A", "B")):
            button = widget(UIButtonNode, hud, 20 + i * 80, -292, 64, 56)
            button.text = name
            button.anchor = "BOTTOM_LEFT"
            prop = "botao_" + name.lower()
            down = action(UISetPropertyNode, "True", 800, -250 - i * 200, (button, "On Press"))
            up = action(UISetPropertyNode, "False", 800, -350 - i * 200, (button, "On Release"))
            down.prop_name = up.prop_name = prop
        # Conversa: a caixa lê "dialogo" (vazio = escondida).  O Show
        # Dialogue fica solto de exemplo: ligue num botão, ou faça
        # own["dialogo"] = "..." num script ou com o atuador Property.
        talk = widget(UIDialogueNode, hud, 180, -180, 280, 100)
        talk.source = "PROPERTY"
        talk.speaker = "NPC"
        talk.text_size = 14.0
        talk.padding = 10.0
        talk.anchor = "BOTTOM"
        show = tree.nodes.new(UIShowDialogueNode.bl_idname)
        show.location = (ox + 800, oy - 700)
        show.value = "Olá! Esta é a caixa de diálogo do HUD.|Enter, Espaço ou clique avançam."
        return [hud]

    menu = frame("Menu", 0, 0)
    options = frame("Opcoes", 0, -500)
    widget(UIPanelNode, menu, 200, -100, 240, 180).border = 0.01
    play = widget(UIButtonNode, menu, 220, -120, 200)
    play.text = "Jogar"
    opt = widget(UIButtonNode, menu, 220, -170, 200)
    opt.text = "Opções"
    quit_ = widget(UIButtonNode, menu, 220, -220, 200)
    quit_.text = "Sair"
    sound = widget(UIToggleNode, options, 200, -100, 240, 30)
    sound.audio = "SOUND"
    volume = widget(UISliderNode, options, 200, -160, 240, 30)
    volume.audio = "VOLUME"
    label = widget(UILabelNode, options, 200, -195, 240, 24)
    label.text_format = "Volume {volume:.0%}"
    label.align = "CENTER"
    back = widget(UIButtonNode, options, 220, -280, 200)
    back.text = "Voltar"
    for screen in (menu, options):
        screen.ui_fade = 0.25
    # Jogar esconde o menu e liga o HUD (se houver).
    action(UIScreenNode, "", 800, 0, (play, "On Click"))
    hud_on = action(UISetPropertyNode, "True", 800, -100, (play, "On Click"))
    hud_on.prop_name = "ui_hud"
    action(UIScreenNode, "Opcoes", 800, -200, (opt, "On Click"))
    action(UIQuitNode, "", 800, -300, (quit_, "On Click"))
    action(UIScreenNode, "Menu", 800, -600, (back, "On Click"))
    return [menu, options]


GAME_PROPS = (("ui_screen", "STRING", "Menu"), ("ui_hud", "BOOL", False),
              ("ui_block_hud", "BOOL", True), ("ui_freeze_hud", "BOOL", False),
              ("som", "BOOL", True), ("volume", "FLOAT", 0.8),
              ("vida", "FLOAT", 100.0), ("velocidade", "FLOAT", 0.0),
              ("botao_a", "BOOL", False), ("botao_b", "BOOL", False),
              ("dialogo", "STRING", ""))


def setup_game_logic(obj, tree=None):
    """Always (pulso) + Python Module range_ui_runtime.main no objeto, e as
    propriedades que o template usa.  Não repete o que já existe."""
    game = obj.game
    scene = bpy.context.scene
    active = scene.objects.active
    # sensor_add/game_property_new pedem objeto ativo; sem ele o poll falha.
    scene.objects.active = obj
    try:
        if not any(c.type == "PYTHON" and c.mode == "MODULE" and c.module == "range_ui_runtime.main"
                   for c in game.controllers):
            bpy.ops.logic.sensor_add(type="ALWAYS", name="UI Tree", object=obj.name)
            bpy.ops.logic.controller_add(type="PYTHON", name="UI Tree", object=obj.name)
            sensor, controller = game.sensors[-1], game.controllers[-1]
            sensor.use_pulse_true_level = True
            controller.mode = "MODULE"
            controller.module = "range_ui_runtime.main"
            sensor.link(controller)
        tree = tree or _baked_tree()
        # Com a árvore à vista, só cria as propriedades que algum nó usa: quem
        # renomeou "som"/"volume" não ganha as originais de volta.
        used = None
        if tree is not None:
            used = {getattr(n, "prop_name", None) for n in tree.nodes}
        for name, kind, value in GAME_PROPS:
            if name in game.properties:
                continue
            if used is not None and not name.startswith("ui_") and name not in used:
                continue
            bpy.ops.object.game_property_new(type=kind, name=name)
            game.properties[name].value = value
        # Só HUD, sem menu: nenhum botão vai ligar o HUD nem abrir a tela
        # "Menu" dos valores padrão, então ele começa visível.
        if tree is not None and not any(_is_screen(n) and not n.ui_hud for n in tree.nodes):
            game.properties["ui_hud"].value = True
            game.properties["ui_screen"].value = ""
    finally:
        scene.objects.active = active

class RANGE_OT_ui_tree_template(Operator):
    """Add ready-made screens to the UI Tree (menu with options or HUD)"""
    bl_idname = "node.range_ui_tree_template"
    bl_label = "Add Template"
    bl_options = {'REGISTER', 'UNDO'}

    kind = EnumProperty(name="Template", items=(
        ("MENU", "Menu + Options", "Play/Options/Quit menu and an options screen with sound and volume"),
        ("HUD", "HUD", "Health bar, speedometer, Pause/A/B buttons and a dialogue box")))

    @classmethod
    def poll(cls, context):
        return RANGE_OT_ui_tree_bake.poll(context)

    def execute(self, context):
        tree = context.space_data.edit_tree
        # Abaixo do que já existe, para não sobrepor.
        bottom = min((n.location.y - n.height for n in tree.nodes if n.parent is None), default=0.0)
        origin = (0.0, bottom - 150.0 if tree.nodes else 0.0)
        for node in tree.nodes:
            node.select = False
        had_menu = any(_is_screen(n) and not n.ui_hud for n in tree.nodes)
        frames = add_template(tree, self.kind, origin)
        tree.nodes.active = frames[0]
        # Add > Minimap numa árvore só com HUD deixa ui_screen vazio; sem isto o
        # primeiro menu nunca abriria.  Com menu anterior, a escolha é do usuário.
        camera = context.scene.camera
        if self.kind == "MENU" and not had_menu and camera is not None:
            props = camera.game.properties
            if "ui_screen" in props and not props["ui_screen"].value:
                props["ui_screen"].value = frames[0].name
                if "ui_hud" in props:
                    props["ui_hud"].value = False
        self.report({'INFO'}, "UI: %d tela(s) adicionada(s)" % len(frames))
        return {'FINISHED'}


# Peças soltas do HUD, na faixa de presets: (nó, posição no HUD 640x360, largura, altura, âncora, nome, dica).
HUD_WIDGETS = {
    "PROGRESS": (UIProgressBarNode, (20, -20), 220, 24, "TOP_LEFT", "Progress Bar", "Health, fuel or loading bar"),
    "LABEL": (UILabelNode, (20, -52), 220, 24, "TOP_LEFT", "Label", "Text that can show game properties"),
    "GAUGE": (UIGaugeNode, (480, -190), 140, 140, "BOTTOM_RIGHT", "Gauge", "Speedometer or meter with a needle"),
    "MINIMAP": (UIMinimapNode, (474, -16), 150, 150, "TOP_RIGHT", "Minimap",
                "Map of the scene that follows an object (set it in the node)"),
    "DIALOGUE": (UIDialogueNode, (180, -180), 280, 100, "BOTTOM", "Dialogue Box", "Box for conversations"),
    "MIC": (UIMicMeterNode, (20, -88), 220, 24, "TOP_LEFT", "Microphone Meter", "Level of the microphone"),
    "TUNER": (UITunerNode, (170, -20), 300, None, "TOP", "Tuner", "Shows the musical note heard by the microphone"),
}


class RANGE_OT_ui_tree_hud_widget(Operator):
    """Add a widget to the HUD screen of the UI Tree"""
    bl_idname = "node.range_ui_tree_hud_widget"
    bl_label = "Add HUD Widget"
    bl_options = {'REGISTER', 'UNDO'}

    kind = EnumProperty(name="Widget", items=tuple((k, v[5], v[6]) for k, v in HUD_WIDGETS.items()))

    @classmethod
    def poll(cls, context):
        return RANGE_OT_ui_tree_bake.poll(context)

    def execute(self, context):
        tree = context.space_data.edit_tree
        node_type, (x, y), width, height, anchor = HUD_WIDGETS[self.kind][:5]
        frame = _hud_frame(tree)
        # Repetiu o botão: não empilhar um em cima do outro.
        taken = {(round(n.location.x), round(n.location.y)) for n in tree.nodes if n.parent == frame}
        while (x, y) in taken:
            x, y = x + 16, y - 16
        for other in tree.nodes:
            other.select = False
        node = tree.nodes.new(node_type.bl_idname)
        node.parent = frame
        node.location = (x, y)
        node.width = width
        if height is not None:
            node.button_height = height
        node.anchor = anchor
        node.select = True
        tree.nodes.active = node
        return {'FINISHED'}


class RANGE_OT_ui_tree_setup_logic(Operator):
    """Hook the UI into the game: Always + Python (range_ui_runtime.main) and the properties ui_screen, ui_hud, som, volume, vida and velocidade on the scene camera"""
    bl_idname = "node.range_ui_tree_setup_logic"
    bl_label = "Setup Game Logic"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        return context.scene.camera is not None

    def execute(self, context):
        setup_game_logic(context.scene.camera, getattr(context.space_data, "edit_tree", None))
        self.report({'INFO'}, bpy.app.translations.pgettext_tip("UI attached to camera %s") % context.scene.camera.name)
        return {'FINISHED'}


def _draw_backdrops():
    import bgl
    context = bpy.context
    tree = getattr(context.space_data, "edit_tree", None)
    if tree is None or tree.bl_idname != UITree.bl_idname:
        return
    # A vista do Node Editor está em unidades * escala da UI.
    scale = context.user_preferences.system.ui_scale  # U.dpi_fac
    for frame in tree.nodes:
        if not _is_screen(frame):
            continue
        x, y, w, h = (v * scale for v in _canvas(frame, context.scene))
        x0, x1, y0, y1 = x, x + w, y - h, y
        image = bpy.data.images.get(frame.ui_backdrop) if frame.ui_backdrop else None
        if image is not None and not image.gl_load():
            bgl.glEnable(bgl.GL_TEXTURE_2D)
            bgl.glBindTexture(bgl.GL_TEXTURE_2D, image.bindcode[0])
            bgl.glColor4f(1.0, 1.0, 1.0, 1.0)
            bgl.glBegin(bgl.GL_QUADS)
            for u, v, px, py in ((0, 0, x0, y0), (1, 0, x1, y0), (1, 1, x1, y1), (0, 1, x0, y1)):
                bgl.glTexCoord2f(u, v)
                bgl.glVertex2f(px, py)
            bgl.glEnd()
            bgl.glDisable(bgl.GL_TEXTURE_2D)


def _draw_order(node):
    """A mesma ordem do jogo para um nó de widget (os de ação não são desenhados)."""
    import range_ui_draw
    if isinstance(node, UIPanelNode):
        kind = "PANEL"
    elif isinstance(node, (UIImageNode, UIMinimapNode)):
        kind = "IMAGE"
    elif isinstance(node, UIControlNode):
        kind = "SLIDER"
    elif isinstance(node, UIDialogueNode):
        kind = "DIALOGUE"
    else:
        kind = "BUTTON" if node.bl_idname == UIButtonNode.bl_idname else ""
    return range_ui_draw.draw_order(kind, getattr(node, "layer", 0), getattr(node, "backdrop", False))


def _draw_previews():
    import bgl
    import blf
    import range_ui_draw
    tree = getattr(bpy.context.space_data, "edit_tree", None)
    if tree is None or tree.bl_idname != UITree.bl_idname:
        return
    # Na ordem do jogo: a de criação dos nós não decide quem fica por cima.
    nodes = sorted(tree.nodes, key=_draw_order)
    for node in nodes:
        is_hud = isinstance(node, UIHudNode)
        if not is_hud and node.bl_idname != UIButtonNode.bl_idname:
            continue
        scale = bpy.context.user_preferences.system.ui_scale  # U.dpi_fac
        x, y = _abs_location(node)
        w, h = node.width * scale, node.button_height * scale
        x, y = x * scale, y * scale - h
        if is_hud:
            # Prévia com valor de exemplo (barra em 70%, propriedades = 0).
            bindcode = 0
            if isinstance(node, (UIImageNode, UIMinimapNode, UIPanelNode)):
                image = node.image()
                if image is not None and not image.gl_load():
                    bindcode = image.bindcode[0]
            markers = node.preview_markers() if isinstance(node, UIMinimapNode) else None
            data = node.widget()
            if data.get("key"):
                data["format"] = data["key"]  # a tradução só existe no jogo
            range_ui_draw.draw_widget(bgl, blf, data, node.preview_values(),
                                      x, y, w, h, bindcode=bindcode, markers=markers)
        else:
            state = tree.preview_state if node.select else "NORMAL"
            image = node.image()
            bindcode = image.bindcode[0] if image is not None and not image.gl_load() else 0
            range_ui_draw.draw_button(bgl, blf, node.style(), node.translation_key or node.text,
                                      x, y, w, h, state, bindcode=bindcode)
        if node.layer:
            # Número à vista só em quem saiu do automático.
            blf.size(0, int(11 * scale), 72)
            text = "Layer %d" % node.layer
            tw = blf.dimensions(0, text)[0]
            bgl.glColor4f(0.0, 0.0, 0.0, 0.75)
            bgl.glRectf(x + w - tw - 8 * scale, y, x + w, y + 15 * scale)
            bgl.glColor4f(1.0, 0.8, 0.3, 1.0)
            blf.position(0, x + w - tw - 4 * scale, y + 4 * scale, 0)
            blf.draw(0, text)
        if node.select:
            bgl.glColor4f(1.0, 0.6, 0.2, 1.0)
            bgl.glBegin(bgl.GL_LINE_LOOP)
            for px, py in ((x, y), (x + w, y), (x + w, y + h), (x, y + h)):
                bgl.glVertex2f(px, py)
            bgl.glEnd()


_SHEET_NAMES = {0: "Panels", 1: "Images", 2: "Widgets", 3: "Dialogues", 4: "Controls", 5: "Buttons"}


def _layer_screen(tree):
    """Tela mostrada: a ativa (ou a do widget ativo), senão a primeira."""
    active = tree.nodes.active
    if active is not None and not _is_screen(active):
        active = active.parent
    screens = [n for n in tree.nodes if _is_screen(n)]
    return active if active in screens else (screens[0] if screens else None)


def _layer_sheets(tree, frame):
    """{chave de ordem: [nós]} dos widgets da tela."""
    sheets = {}
    for node in tree.nodes:
        if node.parent == frame and (isinstance(node, UIHudNode) or node.bl_idname == UIButtonNode.bl_idname):
            sheets.setdefault(_draw_order(node), []).append(node)
    return sheets


def _sheet_name(key):
    return "Backdrop" if key[0] == 0 else "Layer %d: %s" % (key[1], _SHEET_NAMES[key[2]])


class RANGE_OT_ui_tree_layers_drag(Operator):
    """Na Layers View: clique seleciona o widget, arraste move a folha, botão do meio gira"""
    bl_idname = "node.range_ui_layers_drag"
    bl_label = "Move Layer"
    bl_options = {"INTERNAL", "UNDO"}  # só a troca de camada e a seleção terminam em FINISHED

    def invoke(self, context, event):
        tree = getattr(context.space_data, "edit_tree", None)
        region = context.region
        if tree is None or tree.bl_idname != UITree.bl_idname or not tree.show_layers or region is None:
            return {"PASS_THROUGH"}
        import range_layers_view
        part = range_layers_view.hit(region, event.mouse_region_x, event.mouse_region_y)
        if part is None:
            return {"PASS_THROUGH"}
        self.tree = tree.name
        self.button = event.type
        self.before = tree.layers_direction, tree.layers_yaw, tree.layers_pitch, tree.layers_size, tree.layers_x, tree.layers_y
        self.start = (event.mouse_x, event.mouse_y)
        if event.type == "MIDDLEMOUSE":
            self.mode = "ORBIT"
            if tree.layers_direction == "ORBIT":
                self.angles = tree.layers_yaw, tree.layers_pitch
            else:
                self.angles = range_layers_view.YAW, range_layers_view.PITCH
        elif part == "BODY":
            layout, under = _layers_at(context, event)
            if not under:
                return {"CANCELLED"}  # clique na vista não chega aos nós
            self.mode = "SHEET"
            self.point = event.mouse_region_x, event.mouse_region_y
            self.index = under[0][0]
        else:
            self.mode = "RESIZE" if part == "GRIP" else "MOVE"
            self.origin = range_layers_view.drag_start(region, tree)
        context.window_manager.modal_handler_add(self)
        return {"RUNNING_MODAL"}

    def modal(self, context, event):
        import range_layers_view
        tree = getattr(context.space_data, "edit_tree", None)
        if tree is None or tree.name != self.tree:  # trocaram de árvore no meio do arraste
            return self.finish(context, {"CANCELLED"})
        dx, dy = event.mouse_x - self.start[0], event.mouse_y - self.start[1]
        if event.type == "MOUSEMOVE":
            if self.mode == "ORBIT":
                if dx or dy:
                    limit_yaw, limit_pitch = range_layers_view.YAW_MAX, range_layers_view.PITCH_MAX
                    tree.layers_yaw = max(-limit_yaw, min(limit_yaw, self.angles[0] + dx * 0.4))
                    tree.layers_pitch = max(-limit_pitch, min(limit_pitch, self.angles[1] - dy * 0.4))
                    tree.layers_direction = "ORBIT"
            elif self.mode == "SHEET":
                layout = _sheet_layout.get(context.region.as_pointer())
                if layout is not None:
                    steps = range_layers_view.depth_steps(layout[2], dx, dy)
                    context.area.header_text_set("Move layer: %+d  (Esc cancels)" % steps)
                    keys = layout[1]
                    if self.index < len(keys) and keys[self.index][0]:  # o Backdrop não sai do fundo
                        first = sum(1 for key in keys if key[0] == 0)
                        target = max(first, min(self.index + steps, len(keys) - 1))
                        _lifted[context.region.as_pointer()] = self.index, dx, dy, target
            else:
                range_layers_view.drag_move(tree, self.origin, self.mode == "RESIZE", dx, dy)
            context.area.tag_redraw()
        elif event.type in {"ESC", "RIGHTMOUSE"}:
            (tree.layers_direction, tree.layers_yaw, tree.layers_pitch,
             tree.layers_size, tree.layers_x, tree.layers_y) = self.before
            return self.finish(context, {"CANCELLED"})
        elif event.type == self.button and event.value == "RELEASE":
            if self.mode != "SHEET":
                return self.finish(context, {"CANCELLED"})
            return self.finish(context, self.release(context, tree, dx, dy))
        return {"RUNNING_MODAL"}

    def finish(self, context, result):
        if context.area is not None:
            if self.mode == "SHEET":
                _lifted.clear()
                context.area.header_text_set()
            context.area.tag_redraw()
        return result

    def release(self, context, tree, dx, dy):
        """Clique: seleciona o widget sob o mouse. Arraste: muda a camada da folha."""
        import range_layers_view
        layout = _sheet_layout.get(context.region.as_pointer())
        frame = tree.nodes.get(layout[0]) if layout is not None else None
        if frame is None:
            return {"CANCELLED"}
        keys, placed, size = layout[1:]
        sheets = _layer_sheets(tree, frame)
        if sorted(sheets) != keys or (self.mode == "SHEET" and self.index >= len(keys)):  # a árvore mudou
            return {"CANCELLED"}
        if abs(dx) + abs(dy) <= 4:
            canvas = _canvas(frame, context.scene)
            for index, u, v in range_layers_view.sheets_at(placed, size, *self.point):
                for node in reversed(sheets[keys[index]]):
                    x, y, w, h = _widget_rect(canvas, keys[index], node)
                    if x <= u <= x + w and y <= v <= y + h:
                        for other in tree.nodes:
                            other.select = other == node
                        tree.nodes.active = node
                        return {"FINISHED"}
            return {"CANCELLED"}
        changes = _layers_for_move(keys, self.index, self.index + range_layers_view.depth_steps(placed, dx, dy))
        nodes = [(node, layer) for index, layer in changes.items() for node in sheets[keys[index]]]
        for node, layer in nodes:
            node.layer = layer
        _hover.pop(context.region.as_pointer(), None)
        return {"FINISHED"} if nodes else {"CANCELLED"}


class RANGE_OT_ui_tree_layers_hover(Operator):
    """Destaca a folha da Layers View sob o mouse"""
    bl_idname = "node.range_ui_layers_hover"
    bl_label = "Highlight Layer"
    bl_options = {"INTERNAL"}

    def invoke(self, context, event):
        tree = getattr(context.space_data, "edit_tree", None)
        if tree is not None and tree.bl_idname == UITree.bl_idname and tree.show_layers and context.region:
            key = context.region.as_pointer()
            under = _layers_at(context, event)[1]
            index = under[0][0] if under else None
            if _hover.get(key) != index:
                _hover[key] = index
                context.area.tag_redraw()
        return {"PASS_THROUGH"}


class RANGE_OT_ui_tree_layers_select(Operator):
    """Seleciona este widget"""
    bl_idname = "node.range_ui_layers_select"
    bl_label = "Select Widget"
    bl_options = {"INTERNAL"}

    name = StringProperty()

    def execute(self, context):
        tree = context.space_data.edit_tree
        node = tree.nodes.get(self.name)
        if node is None:
            return {"CANCELLED"}
        for other in tree.nodes:
            other.select = other == node
        tree.nodes.active = node
        context.area.tag_redraw()
        return {"FINISHED"}


def _foldout(box, tree, prop, text):
    """Cabeçalho com a setinha; devolve se o conteúdo está aberto."""
    opened = getattr(tree, prop)
    row = box.row()
    row.alignment = "LEFT"
    row.prop(tree, prop, text=text, icon="TRIA_DOWN" if opened else "TRIA_RIGHT", emboss=False)
    return opened


def _draw_layer_list(layout, tree):
    frame = _layer_screen(tree)
    if frame is None:
        return
    sheets = _layer_sheets(tree, frame)
    box = layout.box()
    if not _foldout(box, tree, "expand_list", "Layers (front on top)"):
        return
    for key in sorted(sheets, reverse=True):
        col = box.column(align=True)
        col.label(_sheet_name(key))
        for node in reversed(sheets[key]):
            text = getattr(node, "text", "") or getattr(node, "text_format", "") or node.name
            row = col.row(align=True)
            row.operator(RANGE_OT_ui_tree_layers_select.bl_idname, text=text,
                         icon="RADIOBUT_ON" if node.select else "RADIOBUT_OFF").name = node.name
            if key[0]:  # Backdrop não tem camada
                sub_row = row.row(align=True)
                sub_row.scale_x = 0.5
                sub_row.prop(node, "layer", text="")


def _widget_rect(canvas, key, node):
    """(x, y, largura, altura) do widget nas coordenadas da folha."""
    fx, fy, fw, fh = canvas
    if key[0] == 0:  # Backdrop
        return 0.0, 0.0, fw, fh
    nx, ny = _abs_location(node)
    h = node.button_height
    return nx - fx, fh - (fy - ny) - h, node.width, h


def _layers_for_move(keys, i, j):
    """Novas camadas para a folha i passar à posição j.

    keys são as chaves de ordem (backdrop, camada, tipo) já ordenadas; devolve
    {índice: camada} só de quem muda. O Backdrop fica sempre no fundo e nenhuma
    folha passa a ter a mesma chave de outra."""
    first = sum(1 for key in keys if key[0] == 0)
    if i < first:
        return {}
    j = max(first, min(j, len(keys) - 1))
    if i == j:
        return {}
    order = list(range(first, len(keys)))
    order.remove(i)
    order.insert(j - first, i)
    at = j - first
    rank = keys[i][2]
    below = keys[order[at - 1]][1:] if at else None
    above = keys[order[at + 1]][1:] if at + 1 < len(order) else None
    layer = keys[i][1]
    if below is not None and (layer, rank) <= below:
        layer = below[0] if rank > below[1] else below[0] + 1
    elif below is None and (layer, rank) >= above:
        layer = above[0] if rank < above[1] else above[0] - 1
    result = {i: layer} if layer != keys[i][1] else {}
    last = (layer, rank)
    for k in order[at + 1:]:  # quem está acima sobe o necessário
        current = keys[k][1:]
        if current <= last:
            value = last[0] if current[1] > last[1] else last[0] + 1
            result[k] = value
            current = (value, current[1])
        last = current
    return result


# Por região: (tela, chaves, folhas na tela, tamanho da folha), para o mouse.
_sheet_layout = {}
_hover = {}
_lifted = {}  # por região, a folha sendo arrastada: (índice, dx, dy, destino)


def _layers_at(context, event):
    """(layout, folhas sob o mouse) da Layers View desta região."""
    layout = _sheet_layout.get(context.region.as_pointer())
    if layout is None:
        return None, []
    import range_layers_view
    return layout, range_layers_view.sheets_at(layout[2], layout[3], event.mouse_region_x, event.mouse_region_y)


def _draw_sheet(frame, scene, key, nodes):
    """Os widgets de uma folha, nas coordenadas da tela."""
    import bgl
    import blf
    import range_layers_view
    import range_ui_draw
    canvas = _canvas(frame, scene)
    for node in nodes:
        x, y, w, h = _widget_rect(canvas, key, node)
        image = node.image() if hasattr(node, "image") else None
        bindcode = image.bindcode[0] if image is not None and not image.gl_load() else 0
        if isinstance(node, UIHudNode):
            data = node.widget()
            if data.get("key"):
                data["format"] = data["key"]
            markers = node.preview_markers() if isinstance(node, UIMinimapNode) else None
            range_ui_draw.draw_widget(bgl, blf, data, node.preview_values(),
                                      x, y, w, h, bindcode=bindcode, markers=markers)
        else:
            range_ui_draw.draw_button(bgl, blf, node.style(), node.translation_key or node.text,
                                      x, y, w, h, "NORMAL", bindcode=bindcode)
        if node.select:
            bgl.glColor4f(1.0, 0.6, 0.2, 1.0)
            range_layers_view.outline(bgl, x, y, w, h)


def _draw_layers_view():
    """Janelinha no canto do Node Editor: a tela separada em folhas em
    perspectiva, na ordem do jogo (a da frente por último)."""
    import range_layers_view
    context = bpy.context
    tree = getattr(context.space_data, "edit_tree", None)
    if tree is None or tree.bl_idname != UITree.bl_idname:
        return  # a vista de outra árvore (Logic Tree) usa o mesmo retângulo
    range_layers_view.clear(context.region)
    pointer = context.region.as_pointer()
    _sheet_layout.pop(pointer, None)
    if not tree.show_layers:
        _hover.pop(pointer, None)
        return
    frame = _layer_screen(tree)
    if frame is None:
        return
    sheets = _layer_sheets(tree, frame)
    if not sheets:
        return
    import range_ui_draw
    range_ui_draw.set_alpha(1.0)
    fx, fy, fw, fh = _canvas(frame, context.scene)
    keys = sorted(sheets)
    placed = range_layers_view.draw(
        context.region, tree, "Layers: %s" % (frame.label or frame.name), (fw, fh),
        [(_sheet_name(key),
          lambda key=key: _draw_sheet(frame, context.scene, key, sheets[key]))
         for key in keys],
        highlight=_lifted[pointer][3] if pointer in _lifted else _hover.get(pointer),
        lifted=_lifted[pointer][:3] if pointer in _lifted else None)
    if placed is not None:
        _sheet_layout[pointer] = frame.name, keys, placed, (fw, fh)


def _draw_editor():
    _draw_backdrops()
    _draw_previews()


def _hud_frame_rect(context, region, rv3d):
    """Retângulo (x, y, largura, altura) em pixels onde o HUD aparece: o quadro
    da câmera na visão de câmera, senão a região inteira."""
    cam = context.scene.camera
    if rv3d.view_perspective == "CAMERA" and cam is not None and cam.type == "CAMERA":
        from bpy_extras.view3d_utils import location_3d_to_region_2d
        corners = [location_3d_to_region_2d(region, rv3d, cam.matrix_world * c)
                   for c in cam.data.view_frame(context.scene)]
        if all(c is not None for c in corners):
            xs, ys = [c.x for c in corners], [c.y for c in corners]
            w, h = max(xs) - min(xs), max(ys) - min(ys)
            if w > 8 and h > 8:
                return min(xs), min(ys), w, h
    return 0.0, 0.0, float(region.width), float(region.height)


def _hud_markers(node, scene):
    """Marcadores reais do Minimap, como o jogo os monta: objetos com a propriedade
    ou o prefixo, na cor `minimap_color` (#rrggbb) se houver; o jogador por último.
    Sem nenhum objeto na cena, o exemplo da prévia do Node Editor."""
    import math
    player = scene.objects.get(node.object_name) if node.object_name else None
    markers = []
    for obj in scene.objects:
        if obj is player or not _is_marker(obj, node):
            continue
        color = None
        prop = obj.game.properties.get("minimap_color")
        text = prop.value if prop is not None and prop.type == "STRING" else ""
        value = text.lstrip("#")
        if len(value) == 6:
            try:
                color = tuple(int(value[i:i + 2], 16) / 255.0 for i in (0, 2, 4)) + (1.0,)
            except ValueError:
                color = None
        p = obj.matrix_world.translation
        markers.append((p.x, p.y, 0.0, False, color))
    if player is not None:
        p = player.matrix_world.translation
        fx, fy = player.matrix_world.to_3x3().col[1][:2]
        markers.append((p.x, p.y, math.atan2(fy, fx) - math.pi * 0.5, True, None))
    return markers or node.preview_markers()


def _hud_values(node, scene):
    """Valores do widget: propriedades de jogo do Object (ou da câmera, que leva
    o script) quando existem; senão o exemplo da prévia do Node Editor."""
    values = node.preview_values()
    owner = bpy.data.objects.get(node.object_name) if node.object_name else scene.camera
    if owner is not None:
        values.update({p.name: p.value for p in owner.game.properties})
    return values


def _draw_viewport_hud():
    """Mostra na 3D View o HUD da UI Tree (telas marcadas como HUD), como o jogo
    o desenha.  Só visual: sem eventos, sem animação."""
    context = bpy.context
    scene = context.scene
    if not getattr(scene, "range_ui_preview", False):
        return
    region, rv3d = context.region, context.region_data
    if region is None or rv3d is None:
        return
    # Uma UI Tree só: sem ler o texto do bake a cada redesenho.
    trees = [t for t in bpy.data.node_groups if t.bl_idname == UITree.bl_idname]
    tree = trees[0] if len(trees) == 1 else _baked_tree()
    if tree is None:
        return
    import bgl
    import blf
    import range_ui_draw
    left, bottom, width, height = _hud_frame_rect(context, region, rv3d)
    bgl.glPushAttrib(bgl.GL_ALL_ATTRIB_BITS)
    pushed = False
    try:
        bgl.glUseProgram(0)
        bgl.glDisable(bgl.GL_LIGHTING)
        bgl.glDisable(bgl.GL_TEXTURE_2D)
        bgl.glDisable(bgl.GL_DEPTH_TEST)
        bgl.glEnable(bgl.GL_SCISSOR_TEST)
        # O scissor é em coordenadas da janela e entra no que já recortava a região.
        sx, sy = int(region.x + max(left, 0.0)), int(region.y + max(bottom, 0.0))
        sw = int(min(left + width, region.width) - max(left, 0.0)) + 1
        sh = int(min(bottom + height, region.height) - max(bottom, 0.0)) + 1
        bgl.glScissor(sx, sy, max(sw, 1), max(sh, 1))
        bgl.glPushMatrix()
        pushed = True
        bgl.glTranslatef(left, bottom, 0.0)
        range_ui_draw.set_alpha(1.0)
        for frame in tree.nodes:
            if not _is_screen(frame) or not frame.ui_hud:
                continue
            # HUD de uma câmera específica (split screen) só aparece com ela ativa.
            if frame.ui_camera and (scene.camera is None or scene.camera.name != frame.ui_camera):
                continue
            fx, fy, fw, fh = _canvas(frame, scene)
            children = [n for n in tree.nodes if n.parent == frame and
                        (isinstance(n, UIHudNode) or n.bl_idname == UIButtonNode.bl_idname)]
            children.sort(key=_draw_order)
            for node in children:
                nx, ny = _abs_location(node)
                rect = ((nx - fx) / fw, (fy - ny) / fh, node.width / fw, node.button_height / fh)
                x, y, w, h = range_ui_draw.place(rect, frame.ui_scale_mode, (fw, fh),
                                                 node.anchor, width, height)
                if getattr(node, "backdrop", False):
                    x, y, w, h = 0.0, 0.0, width, height
                image = node.image() if hasattr(node, "image") else None
                bindcode = image.bindcode[0] if image is not None and not image.gl_load() else 0
                if isinstance(node, UIHudNode):
                    data = node.widget()
                    if data.get("key"):
                        data["format"] = data["key"]
                    markers = _hud_markers(node, scene) if isinstance(node, UIMinimapNode) else None
                    range_ui_draw.draw_widget(bgl, blf, data, _hud_values(node, scene),
                                              x, y, w, h, bindcode=bindcode, markers=markers)
                else:
                    range_ui_draw.draw_button(bgl, blf, node.style(), node.translation_key or node.text,
                                              x, y, w, h, "NORMAL", bindcode=bindcode)
    except Exception as exc:  # a prévia nunca pode derrubar o desenho da viewport
        print("[UI Tree] HUD preview failed: %s" % exc)
    finally:
        if pushed:
            bgl.glPopMatrix()
        bgl.glPopAttrib()


def _tag_view3d(self, context):
    for window in context.window_manager.windows:
        for area in window.screen.areas:
            if area.type == "VIEW_3D":
                area.tag_redraw()


class UITreePanel:
    bl_space_type = "NODE_EDITOR"
    bl_label = "UI Tree"

    @classmethod
    def poll(cls, context):
        return RANGE_OT_ui_tree_bake.poll(context)

    def draw(self, context):
        layout = self.layout
        layout.operator(RANGE_OT_ui_tree_bake.bl_idname, icon="FILE_REFRESH")
        row = layout.row(align=True)
        row.operator(RANGE_OT_ui_tree_template.bl_idname, text="Menu", icon="ZOOMIN").kind = "MENU"
        row.operator(RANGE_OT_ui_tree_template.bl_idname, text="HUD", icon="ZOOMIN").kind = "HUD"
        layout.operator(RANGE_OT_ui_tree_setup_logic.bl_idname, icon="LOGIC")
        layout.row().prop(context.space_data.edit_tree, "preview_state", expand=True)
        tree = context.space_data.edit_tree
        row = layout.row(align=True)
        row.prop(tree, "show_layers", toggle=True, icon="RENDERLAYERS")
        row.prop(tree, "show_layer_list", toggle=True, icon="COLLAPSEMENU")
        if tree.show_layers:
            col = layout.column(align=True)
            for pair in (("DIAGONAL", "HORIZONTAL"), ("VERTICAL", "ORBIT")):
                row = col.row(align=True)
                for item in pair:
                    row.prop_enum(tree, "layers_direction", item)
            layout.prop(tree, "layers_size", slider=True)
        if tree.show_layer_list:
            _draw_layer_list(layout, tree)
        frame = _active_frame(context)
        if frame is not None:
            box = layout.box()
            box.label("Tela: %s" % (frame.label or frame.name))
            box.prop(frame, "ui_hud")
            if frame.ui_hud:
                box.prop_search(frame, "ui_camera", context.scene, "objects", text="Camera")
            box.prop(frame, "ui_scale_mode", text="")
            box.prop(frame, "ui_depth", slider=True)
            box.prop(frame, "ui_enter")
            if not frame.ui_hud:
                box.prop(frame, "ui_fade")
                box.prop(frame, "ui_block_hud")
                box.prop(frame, "ui_freeze_hud")
                box.prop(frame, "ui_hover_sound", text="Hover")
                box.prop(frame, "ui_click_sound", text="Click")
            box.prop_search(frame, "ui_backdrop", bpy.data, "images", text="")
            box.operator(RANGE_OT_ui_tree_capture.bl_idname, icon="RENDER_STILL")
        node = context.active_node
        if isinstance(node, UIWidgetNode) and node.select:
            box = layout.box()
            if _foldout(box, context.space_data.edit_tree, "expand_widget", "Widget: %s" % node.bl_label):
                if getattr(node, "backdrop", False):
                    box.label("Backdrop: always behind")
                else:
                    box.prop(node, "layer")
                    box.label("Higher number = in front")
                box.label("Anchor:")
                col = box.column(align=True)
                for i in range(0, 9, 3):
                    row = col.row(align=True)
                    for anchor in ANCHORS[i:i + 3]:
                        # TL, T, TR, L, C, R, BL, B, BR
                        row.prop_enum(node, "anchor", anchor,
                                      text="".join(part[0] for part in anchor.split("_")))
                if isinstance(node, UIButtonNode):
                    box.prop(node, "enabled_prop")
                    box.prop(node, "selected_prop")
                    box.prop(node, "disabled_color")
        layout.label("Game: Always (pulse) + Python")
        layout.label("Module: range_ui_runtime.main")
        layout.label("Menu: ui_screen property")
        layout.label("HUD: ui_hud property (bool)")
        layout.label("Keyboard/gamepad: arrows + Enter")


class NODE_PT_range_ui_tree(UITreePanel, Panel):
    bl_region_type = "UI"


class NODE_PT_range_ui_tree_tools(UITreePanel, Panel):
    """Mesmo painel na prateleira T: vira um botão da barra flutuante
    (Horizontal Tabs, botão no cabeçalho)."""
    bl_region_type = "TOOLS"
    bl_category = "UI Tree"


class UICategory(NodeCategory):
    @classmethod
    def poll(cls, context):
        return context.space_data.tree_type == UITree.bl_idname


CATEGORIES = [
    UICategory("RANGE_UI_WIDGETS", "Widgets", items=[
        NodeItem("NodeFrame", label="Screen", settings={
            "ui_screen": "True", "label": "'Screen'", "width": "640.0", "shrink": "False"}),
        NodeItem("NodeFrame", label="HUD Screen", settings={
            "ui_screen": "True", "ui_hud": "True", "label": "'HUD'", "width": "640.0",
            "shrink": "False"}),
        NodeItem(UIButtonNode.bl_idname),
        NodeItem(UIToggleNode.bl_idname),
        NodeItem(UISliderNode.bl_idname),
        NodeItem(UIPanelNode.bl_idname),
        NodeItem(UIImageNode.bl_idname),
        NodeItem("NodeFrame"),
    ]),
    UICategory("RANGE_UI_HUD", "HUD", items=[
        NodeItem(UIProgressBarNode.bl_idname),
        NodeItem(UILabelNode.bl_idname),
        NodeItem(UIGaugeNode.bl_idname),
        NodeItem(UIMinimapNode.bl_idname),
        NodeItem(UIDialogueNode.bl_idname),
        NodeItem(UIMicMeterNode.bl_idname),
        NodeItem(UITunerNode.bl_idname),
    ]),
    UICategory("RANGE_UI_ACTIONS", "Actions",
               items=[NodeItem(cls.bl_idname) for cls in ACTION_NODES]),
]

CLASSES = (UITree, UIEventSocket, UIButtonNode) + HUD_NODES + ACTION_NODES + (
    RANGE_OT_ui_tree_bake, RANGE_OT_ui_tree_image_aspect, RANGE_OT_ui_tree_minimap_fit,
    RANGE_OT_ui_tree_minimap_bake_image, RANGE_OT_add_minimap, OBJECT_PT_range_minimap,
    RANGE_OT_ui_tree_capture,
    RANGE_OT_ui_tree_template, RANGE_OT_ui_tree_hud_widget, RANGE_OT_ui_tree_setup_logic,
    RANGE_OT_ui_tree_layers_drag, RANGE_OT_ui_tree_layers_hover, RANGE_OT_ui_tree_layers_select,
    NODE_PT_range_ui_tree,
    NODE_PT_range_ui_tree_tools)

_draw_handles = []
_view3d_handles = []
_keymaps = []


def register():
    for cls in CLASSES:
        bpy.utils.register_class(cls)
    bpy.types.NodeFrame.ui_backdrop = StringProperty(
        name="Backdrop", description="Backdrop image of this screen in the editor (not used in the game)")
    bpy.types.NodeFrame.ui_screen = BoolProperty(
        name="Screen", description="In a UI Tree, this Frame is a game screen")
    bpy.types.NodeFrame.ui_hud = BoolProperty(
        name="HUD", description="HUD screen: always visible, under the menu")
    bpy.types.NodeFrame.ui_camera = StringProperty(
        name="Camera",
        description="HUD drawn only inside this camera's viewport (split screen); empty = whole window")
    bpy.types.NodeFrame.ui_scale_mode = EnumProperty(
        name="Scale Mode", default="STRETCH",
        description="How the screen adapts to a window with another aspect",
        items=(("STRETCH", "Stretch", "Stretches with the window (relative positions)"),
               ("KEEP", "Keep Aspect", "Keeps the aspect; each widget follows its anchor")))
    bpy.types.NodeFrame.ui_depth = FloatProperty(
        name="Depth", default=0.0, min=0.0, max=1.0, subtype="FACTOR",
        description="Layers shift with the mouse, the front ones more (0 = off; Backdrop never moves)")
    bpy.types.NodeFrame.ui_enter = BoolProperty(
        name="Layered Entrance", description="Layers slide in one after another when the screen appears")
    bpy.types.NodeFrame.ui_fade = FloatProperty(
        name="Fade", default=0.15, min=0.0, max=3.0,
        description="Fade time when showing/hiding this screen, in seconds")
    bpy.types.NodeFrame.ui_block_hud = BoolProperty(
        name="Block HUD Input", default=True,
        description="While this screen is open, clicks and keys do not reach the HUD below (e.g. dialogue boxes)")
    bpy.types.NodeFrame.ui_freeze_hud = BoolProperty(
        name="Freeze HUD", default=False,
        description="While this screen is open, the HUD dialogue boxes stop typing")
    bpy.types.NodeFrame.ui_hover_sound = StringProperty(
        name="Hover Sound", subtype="FILE_PATH",
        description="Default sound for the mouse over any button on this screen")
    bpy.types.NodeFrame.ui_click_sound = StringProperty(
        name="Click Sound", subtype="FILE_PATH",
        description="Default sound for clicking any button on this screen")
    bpy.types.Object.range_minimap_show = BoolProperty(
        name="Show on Minimap", get=_minimap_show_get, set=_minimap_show_set,
        description="This object gets a marker on the minimap")
    bpy.types.Object.range_minimap_use_color = BoolProperty(
        name="Own Color", get=_minimap_use_color_get, set=_minimap_use_color_set,
        description="Use a marker color for this object instead of the node's Markers color")
    bpy.types.Object.range_minimap_color = FloatVectorProperty(
        name="Marker Color", subtype="COLOR", size=3, min=0.0, max=1.0,
        get=_minimap_color_get, set=_minimap_color_set,
        description="Marker color of this object (game property minimap_color, #rrggbb)")
    nodeitems_utils.register_node_categories("RANGE_UI_TREE", CATEGORIES)
    bpy.types.INFO_MT_add.append(_draw_add_minimap)
    space = bpy.types.SpaceNodeEditor
    _draw_handles.append(space.draw_handler_add(_draw_editor, (), "WINDOW", "PRE_VIEW"))
    _draw_handles.append(space.draw_handler_add(_draw_layers_view, (), "WINDOW", "POST_PIXEL"))
    keyconfig = bpy.context.window_manager.keyconfigs.addon
    if keyconfig is not None:  # sem janela (--background) não há keymap
        keymap = keyconfig.keymaps.new(name="Node Editor", space_type="NODE_EDITOR")
        for idname, event, value in ((RANGE_OT_ui_tree_layers_drag.bl_idname, "LEFTMOUSE", "PRESS"),
                                     (RANGE_OT_ui_tree_layers_hover.bl_idname, "MOUSEMOVE", "ANY")):
            _keymaps.append((keymap, keymap.keymap_items.new(idname, event, value, any=True)))
        # O botão do meio é da navegação 2D, que vem antes do keymap do Node Editor:
        # só no mesmo keymap o giro passa na frente (fora da vista, o operador deixa passar).
        view2d = keyconfig.keymaps.new(name="View2D")
        _keymaps.append((view2d, view2d.keymap_items.new(
            RANGE_OT_ui_tree_layers_drag.bl_idname, "MIDDLEMOUSE", "PRESS")))
    bpy.types.Scene.range_ui_preview = BoolProperty(
        name="UI Tree HUD", default=False, update=_tag_view3d,
        description="Show the UI Tree HUD screens in the 3D View, as the game draws them")
    _view3d_handles.append(bpy.types.SpaceView3D.draw_handler_add(
        _draw_viewport_hud, (), "WINDOW", "POST_PIXEL"))
    for handlers in (bpy.app.handlers.game_pre, bpy.app.handlers.save_pre):
        if _auto_bake not in handlers:
            handlers.append(_auto_bake)


def unregister():
    import range_layers_view
    range_layers_view.free()
    for handlers in (bpy.app.handlers.game_pre, bpy.app.handlers.save_pre):
        if _auto_bake in handlers:
            handlers.remove(_auto_bake)
    while _keymaps:
        keymap, item = _keymaps.pop()
        keymap.keymap_items.remove(item)
    while _draw_handles:
        bpy.types.SpaceNodeEditor.draw_handler_remove(_draw_handles.pop(), "WINDOW")
    while _view3d_handles:
        bpy.types.SpaceView3D.draw_handler_remove(_view3d_handles.pop(), "WINDOW")
    del bpy.types.Scene.range_ui_preview
    del bpy.types.Object.range_minimap_show
    del bpy.types.Object.range_minimap_use_color
    del bpy.types.Object.range_minimap_color
    del bpy.types.NodeFrame.ui_backdrop
    del bpy.types.NodeFrame.ui_screen
    del bpy.types.NodeFrame.ui_hud
    del bpy.types.NodeFrame.ui_fade
    del bpy.types.NodeFrame.ui_block_hud
    del bpy.types.NodeFrame.ui_freeze_hud
    del bpy.types.NodeFrame.ui_depth
    del bpy.types.NodeFrame.ui_enter
    del bpy.types.NodeFrame.ui_scale_mode
    del bpy.types.NodeFrame.ui_camera
    del bpy.types.NodeFrame.ui_hover_sound
    del bpy.types.NodeFrame.ui_click_sound
    bpy.types.INFO_MT_add.remove(_draw_add_minimap)
    nodeitems_utils.unregister_node_categories("RANGE_UI_TREE")
    for cls in reversed(CLASSES):
        bpy.utils.unregister_class(cls)
