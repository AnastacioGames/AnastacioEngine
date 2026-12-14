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

# <pep8-80 compliant>
from __future__ import annotations

import bpy
import nodeitems_utils
from bpy.types import (
    Operator,
    PropertyGroup,
)
from bpy.props import (
    BoolProperty,
    CollectionProperty,
    EnumProperty,
    IntProperty,
    StringProperty,
)


class NodeSetting(PropertyGroup):
    value: StringProperty(
        name="Value",
        description="Python expression to be evaluated "
        "as the initial node setting",
        default="",
    )


# Base class for node 'Add' operators
class NodeAddOperator:

    type: StringProperty(
        name="Node Type",
        description="Node type",
    )
    use_transform: BoolProperty(
        name="Use Transform",
        description="Start transform operator after inserting the node",
        default=False,
    )
    settings: CollectionProperty(
        name="Settings",
        description="Settings to be applied on the newly created node",
        type=NodeSetting,
        options={'SKIP_SAVE'},
    )

    @staticmethod
    def store_mouse_cursor(context, event):
        space = context.space_data
        tree = space.edit_tree

        # convert mouse position to the View2D for later node placement
        if context.region.type == 'WINDOW':
            # convert mouse position to the View2D for later node placement
            space.cursor_location_from_region(
                event.mouse_region_x, event.mouse_region_y)
        else:
            space.cursor_location = tree.view_center

    # XXX explicit node_type argument is usually not necessary,
    # but required to make search operator work:
    # add_search has to override the 'type' property
    # since it's hardcoded in bpy_operator_wrap.c ...
    def create_node(self, context, node_type=None):
        space = context.space_data
        tree = space.edit_tree

        if node_type is None:
            node_type = self.type

        # select only the new node
        for n in tree.nodes:
            n.select = False

        node = tree.nodes.new(type=node_type)

        for setting in self.settings:
            # XXX catch exceptions here?
            value = eval(setting.value)

            try:
                setattr(node, setting.name, value)
            except AttributeError as e:
                self.report(
                    {'ERROR_INVALID_INPUT'},
                    "Node has no attribute " + setting.name)
                print(str(e))
                # Continue despite invalid attribute

        node.select = True
        tree.nodes.active = node
        node.location = space.cursor_location
        return node

    @classmethod
    def poll(cls, context):
        space = context.space_data
        # needs active node editor and a tree to add nodes to
        return ((space.type == 'NODE_EDITOR') and
                space.edit_tree and not space.edit_tree.library)

    # Default execute simply adds a node
    def execute(self, context):
        if self.properties.is_property_set("type"):
            self.create_node(context)
            return {'FINISHED'}
        else:
            return {'CANCELLED'}

    # Default invoke stores the mouse position to place the node correctly
    # and optionally invokes the transform operator
    def invoke(self, context, event):
        self.store_mouse_cursor(context, event)
        result = self.execute(context)

        if self.use_transform and ('FINISHED' in result):
            # removes the node again if transform is canceled
            bpy.ops.node.translate_attach_remove_on_cancel('INVOKE_DEFAULT')

        return result


# Simple basic operator for adding a node
class NODE_OT_add_node(NodeAddOperator, Operator):
    '''Add a node to the active tree'''
    bl_idname = "node.add_node"
    bl_label = "Add Node"
    bl_options = {'REGISTER', 'UNDO'}


# Add a node and link it to an existing socket
class NODE_OT_add_and_link_node(NodeAddOperator, Operator):
    '''Add a node to the active tree and link to an existing socket'''
    bl_idname = "node.add_and_link_node"
    bl_label = "Add and Link Node"
    bl_options = {'REGISTER', 'UNDO'}

    link_socket_index: IntProperty(
        name="Link Socket Index",
        description="Index of the socket to link",
    )

    def execute(self, context):
        space = context.space_data
        ntree = space.edit_tree

        node = self.create_node(context)
        if not node:
            return {'CANCELLED'}

        to_socket = getattr(context, "link_to_socket", None)
        if to_socket:
            ntree.links.new(node.outputs[self.link_socket_index], to_socket)

        from_socket = getattr(context, "link_from_socket", None)
        if from_socket:
            ntree.links.new(from_socket, node.inputs[self.link_socket_index])

        return {'FINISHED'}


class NODE_OT_add_search(NodeAddOperator, Operator):
    '''Add a node to the active tree'''
    bl_idname = "node.add_search"
    bl_label = "Search and Add Node"
    bl_options = {'REGISTER', 'UNDO'}
    bl_property = "node_item"

    _enum_item_hack = []

    # Create an enum list from node items
    def node_enum_items(self, context):
        enum_items = NODE_OT_add_search._enum_item_hack
        enum_items.clear()

        for index, item in enumerate(nodeitems_utils.node_items_iter(context)):
            if isinstance(item, nodeitems_utils.NodeItem):
                nodetype = getattr(bpy.types, item.nodetype, None)
                if nodetype:
                    enum_items.append(
                        (str(index),
                         item.label,
                         nodetype.bl_rna.description,
                         index,
                         ))
        return enum_items

    # Look up the item based on index
    def find_node_item(self, context):
        node_item = int(self.node_item)
        for index, item in enumerate(nodeitems_utils.node_items_iter(context)):
            if index == node_item:
                return item
        return None

    node_item: EnumProperty(
        name="Node Type",
        description="Node type",
        items=NODE_OT_add_search.node_enum_items,
    )

    def execute(self, context):
        item = self.find_node_item(context)

        # no need to keep
        self._enum_item_hack.clear()

        if item:
            # apply settings from the node item
            for setting in item.settings.items():
                ops = self.settings.add()
                ops.name = setting[0]
                ops.value = setting[1]

            self.create_node(context, item.nodetype)

            if self.use_transform:
                bpy.ops.node.translate_attach_remove_on_cancel(
                    'INVOKE_DEFAULT')

            return {'FINISHED'}
        else:
            return {'CANCELLED'}

    def invoke(self, context, event):
        self.store_mouse_cursor(context, event)
        # Delayed execution in the search popup
        context.window_manager.invoke_search_popup(self)
        return {'CANCELLED'}


class NODE_OT_add_linked(NodeAddOperator, Operator):
    '''Add a node compatible with a dropped link and connect it'''
    bl_idname = "node.add_linked"
    bl_label = "Add Linked Node"
    bl_options = {'REGISTER', 'UNDO'}
    bl_property = "node_item"

    _enum_item_hack = []
    _items = []

    node_name: StringProperty(name="Node", options={'SKIP_SAVE'})
    socket_identifier: StringProperty(name="Socket", options={'SKIP_SAVE'})
    from_output: BoolProperty(name="From Output", options={'SKIP_SAVE'})

    def find_socket(self, context):
        node = context.space_data.edit_tree.nodes.get(self.node_name)
        if node is None:
            return None
        sockets = node.outputs if self.from_output else node.inputs
        for sock in sockets:
            if sock.identifier == self.socket_identifier:
                return sock
        return None

    def node_enum_items(self, context):
        enum_items = NODE_OT_add_linked._enum_item_hack
        enum_items.clear()
        for index, item in enumerate(NODE_OT_add_linked._items):
            nodetype = getattr(bpy.types, item.nodetype, None)
            description = nodetype.bl_rna.description if nodetype else ""
            enum_items.append((str(index), item.label, description, index))
        return enum_items

    node_item: EnumProperty(
        name="Node Type",
        description="Node type",
        items=NODE_OT_add_linked.node_enum_items,
    )

    def execute(self, context):
        tree = context.space_data.edit_tree
        sock = self.find_socket(context)
        items = NODE_OT_add_linked._items
        index = int(self.node_item) if self.node_item else -1
        if sock is None or not (0 <= index < len(items)):
            return {'CANCELLED'}
        item = items[index]
        self._enum_item_hack.clear()

        for setting in item.settings.items():
            ops = self.settings.add()
            ops.name = setting[0]
            ops.value = setting[1]
        node = self.create_node(context, item.nodetype)

        # new node beside the cursor, on the side the link comes from
        if not self.from_output:
            node.location.x -= node.width
        node.location.y += 20

        key = nodeitems_utils.socket_key(sock)
        targets = node.inputs if self.from_output else node.outputs
        for target in targets:
            if target.enabled and nodeitems_utils.socket_key(target) == key:
                if self.from_output:
                    tree.links.new(sock, target)
                else:
                    tree.links.new(target, sock)
                break
        return {'FINISHED'}

    def invoke(self, context, event):
        sock = self.find_socket(context)
        if sock is None:
            return {'CANCELLED'}
        self.store_mouse_cursor(context, event)

        tree = context.space_data.edit_tree
        key = nodeitems_utils.socket_key(sock)
        side = 0 if self.from_output else 1
        items = NODE_OT_add_linked._items
        items.clear()
        for item in nodeitems_utils.node_items_iter(context):
            if isinstance(item, nodeitems_utils.NodeItem):
                types = nodeitems_utils.node_socket_types(tree, item.nodetype)
                if key in types[side]:
                    items.append(item)
        if not items:
            return {'CANCELLED'}
        context.window_manager.invoke_search_popup(self)
        return {'CANCELLED'}


class NODE_OT_collapse_hide_unused_toggle(Operator):
    '''Toggle collapsed nodes and hide unused sockets'''
    bl_idname = "node.collapse_hide_unused_toggle"
    bl_label = "Collapse and Hide Unused Sockets"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        space = context.space_data
        # needs active node editor and a tree
        return ((space.type == 'NODE_EDITOR') and
                (space.edit_tree and not space.edit_tree.library))

    def execute(self, context):
        space = context.space_data
        tree = space.edit_tree

        for node in tree.nodes:
            if node.select:
                hide = (not node.hide)

                node.hide = hide
                # Note: connected sockets are ignored internally
                for socket in node.inputs:
                    socket.hide = hide
                for socket in node.outputs:
                    socket.hide = hide

        return {'FINISHED'}


class NODE_OT_tree_path_parent(Operator):
    '''Go to parent node tree'''
    bl_idname = "node.tree_path_parent"
    bl_label = "Parent Node Tree"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        space = context.space_data
        # needs active node editor and a tree
        return (space.type == 'NODE_EDITOR' and len(space.path) > 1)

    def execute(self, context):
        space = context.space_data

        space.path.pop()

        return {'FINISHED'}


class NODE_OT_damage_mix_add(Operator):
    """Mix the material's surface with bare/rusty metal where the object """ \
        """was hit (Damage node mask, game engine)"""
    bl_idname = "node.damage_mix_add"
    bl_label = "Add Damage Mix"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        ob = context.object
        return ob is not None and ob.active_material is not None

    def execute(self, context):
        mat = context.object.active_material
        mat.use_nodes = True
        tree = mat.node_tree
        nodes, links = tree.nodes, tree.links

        output = None
        for node in nodes:
            if node.type == 'OUTPUT_MATERIAL' and node.is_active_output:
                output = node
                break
        if output is None:
            output = nodes.new("ShaderNodeOutputMaterial")
            output.location = (300.0, 0.0)
        surface = output.inputs["Surface"]

        if surface.is_linked:
            paint_socket = surface.links[0].from_socket
            if paint_socket.node.bl_idname == "ShaderNodeMixShader" and \
                    paint_socket.node.label == "Damage Mix":
                self.report({'INFO'}, "The material already has a Damage Mix")
                return {'CANCELLED'}
        else:
            paint = nodes.new("ShaderNodeBsdfPrincipled")
            paint.location = output.location.x - 600.0, output.location.y
            paint_socket = paint.outputs[0]

        x, y = output.location
        output.location = x + 200.0, y

        damage = nodes.new("ShaderNodeDamage")
        damage.location = x - 400.0, y + 300.0
        damage.inputs["Softness"].default_value = 0.5

        metal = nodes.new("ShaderNodeBsdfPrincipled")
        metal.label = "Damaged Metal"
        metal.location = x - 400.0, y - 250.0
        metal.inputs["Base Color"].default_value = (0.32, 0.13, 0.05, 1.0)
        metal.inputs["Metallic"].default_value = 1.0
        metal.inputs["Roughness"].default_value = 0.65

        mix = nodes.new("ShaderNodeMixShader")
        mix.label = "Damage Mix"
        mix.location = x, y

        links.new(damage.outputs["Mask"], mix.inputs["Fac"])
        links.new(paint_socket, mix.inputs[1])
        links.new(metal.outputs[0], mix.inputs[2])
        links.new(mix.outputs[0], surface)
        return {'FINISHED'}


# Shader presets (game engine): each preset is an editable node group, open it (Tab) to see how
# it works. The groups only use nodes that exist in both shading systems and give plain values
# (Color, Alpha, Offset), so they plug into any material.

_SHADER_PRESETS = (
    ('FUR', "Fur", "Fur Shells strands with a root to tip color (Alpha Clip)"),
    ('GRASS', "Grass", "Long Fur Shells strands for grass on a ground mesh (Alpha Clip)"),
    ('TOON_RIM', "Toon + Rim", "Flat color with a rim light from the Fresnel"),
    ('TOON_OUTLINE', "Toon Outline", "Color with an inverted hull outline"),
    ('DISSOLVE', "Dissolve", "Noise dissolve with a glowing edge (Alpha Clip)"),
    ('WATER_WAVES', "Water Waves",
     "Vertex waves (Offset goes to the Material Output Vertex Offset) and a Fresnel tint"),
    ('WIND_LEAVES', "Wind Leaves",
     "Leaves swaying in the wind (Offset goes to the Material Output Vertex Offset)"),
    ('TRIPLANAR', "Triplanar", "Texture projected from the three axes, no UV map needed"),
    ('HOLOGRAM', "Hologram", "Moving scan lines with a rim glow (Alpha Clip)"),
)


def shader_presets():
    return _SHADER_PRESETS


def _preset_group(name, inputs, outputs):
    group = bpy.data.node_groups.new(name, 'ShaderNodeTree')
    for socket_type, socket_name, value in inputs:
        socket = group.inputs.new(socket_type, socket_name)
        if value is not None:
            socket.default_value = value
    for socket_type, socket_name in outputs:
        group.outputs.new(socket_type, socket_name)
    gin = group.nodes.new("NodeGroupInput")
    gin.location = (-600.0, 0.0)
    gout = group.nodes.new("NodeGroupOutput")
    gout.location = (400.0, 0.0)
    return group, gin, gout


# Frames inside the preset groups: one column per part, so the frames never overlap.
_FRAME_ORDER = ('IN', 'VERTEX', 'GEOMETRY', 'COLOR', 'OUT')
_FRAME_COLORS = {
    'IN': (0.25, 0.35, 0.5),
    'VERTEX': (0.2, 0.45, 0.3),
    'GEOMETRY': (0.5, 0.3, 0.5),
    'COLOR': (0.5, 0.4, 0.2),
    'OUT': (0.45, 0.25, 0.25),
}
_FRAME_LABELS = {
    'IN': "Inputs: values shown on the group node",
    'VERTEX': "Vertex: moves the mesh (vertex shader)",
    'GEOMETRY': "Geometry: builds the layers / the hull (geometry shader)",
    'COLOR': "Colour: mixes the colours (fragment shader)",
    'OUT': "Output: what the group gives to the material",
}
_FRAME_VERTEX_NODES = {"ShaderNodeVertexWave", "ShaderNodeVertexWind", "ShaderNodeVertexOffset"}
_FRAME_GEOMETRY_NODES = {"ShaderNodeFurShells", "ShaderNodeOutline", "ShaderNodeShellLayer"}
_FRAME_PART = "preset_part"


def _preset_frames(group, labels=None):
    """Organise a preset group in labelled, coloured frames (inputs, vertex, geometry,
    colour, output). `labels` replaces the text of a part."""
    parts = {kind: [] for kind in _FRAME_ORDER}
    for node in group.nodes:
        if node.bl_idname == "NodeFrame":
            continue
        kind = node.get(_FRAME_PART)
        if kind is not None:
            del node[_FRAME_PART]
        elif node.bl_idname == "NodeGroupInput":
            kind = 'IN'
        elif node.bl_idname == "NodeGroupOutput":
            kind = 'OUT'
        elif node.bl_idname in _FRAME_VERTEX_NODES:
            kind = 'VERTEX'
        elif node.bl_idname in _FRAME_GEOMETRY_NODES:
            kind = 'GEOMETRY'
        else:
            kind = 'COLOR'
        parts[kind].append(node)

    x = 0.0
    for kind in _FRAME_ORDER:
        nodes = parts[kind]
        if not nodes:
            continue
        # keep the layout of the part, moved to its own column
        min_x = min(n.location.x for n in nodes)
        max_x = max(n.location.x for n in nodes)
        for n in nodes:
            n.location.x = x + (n.location.x - min_x)
        frame = group.nodes.new("NodeFrame")
        frame.label = (labels or {}).get(kind, _FRAME_LABELS[kind])
        frame.use_custom_color = True
        frame.color = _FRAME_COLORS[kind]
        frame.label_size = 16
        for n in nodes:
            n.parent = frame
        x += (max_x - min_x) + 340.0


def _preset_node(group, idname, location, part=None, **values):
    node = group.nodes.new(idname)
    node.location = location
    if part is not None:
        # the frame of the node, when its type does not tell (see _preset_frames)
        node[_FRAME_PART] = part
    for key, value in values.items():
        if key in node.inputs:
            node.inputs[key].default_value = value
        else:
            setattr(node, key, value)
    return node


def _build_fur(name, length, layers, density, root, tip):
    group, gin, gout = _preset_group(
        name,
        (('NodeSocketColor', "Root Color", root), ('NodeSocketColor', "Tip Color", tip)),
        (('NodeSocketColor', "Color"), ('NodeSocketFloat', "Alpha")))
    links = group.links
    # Length and Layers build the geometry stage: change them on the Fur Shells node itself.
    fur = _preset_node(group, "ShaderNodeFurShells", (-300.0, -150.0),
                       Length=length, Layers=layers, Density=density)
    mix = _preset_node(group, "ShaderNodeMixRGB", (100.0, 100.0))
    links.new(fur.outputs["Layer"], mix.inputs["Fac"])
    links.new(gin.outputs["Root Color"], mix.inputs["Color1"])
    links.new(gin.outputs["Tip Color"], mix.inputs["Color2"])
    links.new(mix.outputs["Color"], gout.inputs["Color"])
    links.new(fur.outputs["Alpha"], gout.inputs["Alpha"])
    _preset_frames(group, {
        'IN': "Inputs: colour at the root and at the tip of the strands",
        'GEOMETRY': "Geometry: Fur Shells repeats the mesh in layers",
        'COLOR': "Colour: root to tip by the layer",
        'OUT': "Output: Color to the shader, Alpha cuts the strands",
    })
    return group


# GLSL of the presets (GLSL Script nodes). Unlit on purpose: same look with the PBR nodes and the
# old Extended Material. Normal and Incoming come from the Geometry node, in world space.
_TOON_GLSL = """// Toon light: two flat tones, a hard highlight and a rim.
void main(vec3 Normal, vec3 Incoming, vec4 Color, vec4 Shadow, vec4 Rim_Color, float Rim_Size,
          out vec4 Result)
{
	vec3 n = normalize(gl_FrontFacing ? Normal : -Normal);
	vec3 v = normalize(Incoming);
	vec3 l = normalize(vec3(0.45, -0.55, 0.7)); // toon light direction, world space
	float lit = smoothstep(0.08, 0.11, dot(n, l));
	vec3 col = mix(Shadow.rgb, Color.rgb, lit);
	float spec = smoothstep(0.955, 0.965, dot(n, normalize(l + v)));
	col = mix(col, vec3(1.0), spec * 0.8);
	float facing = 1.0 - max(dot(n, v), 0.0);
	float rim = smoothstep(1.0 - Rim_Size, 1.03 - Rim_Size, facing) * step(0.001, Rim_Size);
	col = mix(col, Rim_Color.rgb, rim * (0.35 + 0.65 * lit));
	Result = vec4(col, 1.0);
}
"""

_HOLOGRAM_GLSL = """// Hologram: scan lines going up, a glowing rim and a little flicker.
void main(vec3 Position, vec3 Normal, vec3 Incoming, vec4 Color, vec4 Rim_Color, float Lines,
          float Speed, float Gap, out vec4 Result, out float Alpha)
{
	vec3 n = normalize(Normal);
	vec3 v = normalize(Incoming);
	float rim = pow(1.0 - abs(dot(n, v)), 2.0);
	float wave = sin(Position.z * Lines - TIME * Speed * 3.0);
	float sweep = smoothstep(0.9, 1.0, sin(Position.z * 3.0 - TIME * Speed));
	float flicker = 0.92 + 0.08 * sin(TIME * 37.0) * sin(TIME * 11.0);
	vec3 col = Color.rgb * (0.55 + 0.45 * smoothstep(-0.2, 1.0, wave));
	col = mix(col, Rim_Color.rgb, clamp(rim * 0.9 + sweep, 0.0, 1.0));
	Result = vec4(col * flicker, 1.0);
	Alpha = step(Gap, max(wave, rim * 1.6 - 0.8));
}
"""

_WATER_GLSL = """// Water: moving ripples, deep colour from above, sky colour at grazing angles and sun glints.
float height(vec2 p, float t)
{
	return sin(p.x * 1.7 + t) * 0.5 + sin(p.y * 2.3 - t * 1.3) * 0.35 +
	       sin((p.x + p.y) * 3.1 + t * 1.9) * 0.2 + sin((p.x * 0.6 - p.y) * 5.3 - t * 2.4) * 0.1;
}

void main(vec3 Position, vec3 Normal, vec3 Incoming, vec4 Deep, vec4 Shallow, vec4 Sky, float Ripple_Scale, float Speed,
          out vec4 Result)
{
	vec2 p = Position.xy * Ripple_Scale;
	float t = TIME * Speed;
	float h = height(p, t);
	vec2 slope = vec2(height(p + vec2(0.05, 0.0), t) - h, height(p + vec2(0.0, 0.05), t) - h) / 0.05;
	vec3 n = normalize(Normal);
	vec3 v = normalize(Incoming);
	float facing = clamp(abs(dot(n, v)), 0.0, 1.0);
	float fresnel = clamp(pow(1.0 - facing, 3.0) + slope.y * 0.12, 0.0, 1.0);
	vec3 col = mix(Deep.rgb, Shallow.rgb, clamp(0.5 + h * 0.55, 0.0, 1.0));
	col = mix(col, Sky.rgb, fresnel);
	float glint = pow(clamp(dot(normalize(vec3(-slope, 3.0)), normalize(vec3(0.35, 0.45, 0.82))), 0.0, 1.0), 90.0);
	col += vec3(glint * 0.8);
	Result = vec4(col, 1.0);
}
"""


def _preset_script(group, filename, code, location):
    text = bpy.data.texts.get(filename)
    if text is None or text.as_string().strip() != code.strip():
        text = bpy.data.texts.new(filename)
        text.from_string(code)
    node = group.nodes.new("ShaderNodeGLSLScript")
    node.location = location
    node.script = text
    node.update()
    return node


def _link_view(group, node, location=(-600.0, -100.0)):
    geometry = _preset_node(group, "ShaderNodeNewGeometry", location)
    group.links.new(geometry.outputs["Normal"], node.inputs["Normal"])
    group.links.new(geometry.outputs["Incoming"], node.inputs["Incoming"])


def _link_inputs(group, gin, node, names):
    for group_name, node_name in names:
        group.links.new(gin.outputs[group_name], node.inputs[node_name])


def _toon_nodes(group, gin, location):
    toon = _preset_script(group, "toon.glsl", _TOON_GLSL, location)
    _link_view(group, toon)
    _link_inputs(group, gin, toon, (("Color", "Color"), ("Shadow Color", "Shadow"),
                                    ("Rim Color", "Rim_Color"), ("Rim Size", "Rim_Size")))
    return toon


def _build_toon_rim(name):
    group, gin, gout = _preset_group(
        name,
        (('NodeSocketColor', "Color", (0.9, 0.22, 0.12, 1.0)),
         ('NodeSocketColor', "Shadow Color", (0.3, 0.04, 0.08, 1.0)),
         ('NodeSocketColor', "Rim Color", (1.0, 0.85, 0.5, 1.0)),
         ('NodeSocketFloat', "Rim Size", 0.35)),
        (('NodeSocketColor', "Color"),))
    toon = _toon_nodes(group, gin, (-100.0, 50.0))
    group.links.new(toon.outputs["Result"], gout.inputs["Color"])
    _preset_frames(group, {
        'IN': "Inputs: light tone, shadow tone, rim colour and size",
        'COLOR': "Colour: toon light in GLSL (edit the Text toon.glsl)",
        'OUT': "Output: Color, unlit",
    })
    return group


def _build_toon_outline(name):
    group, gin, gout = _preset_group(
        name,
        (('NodeSocketColor', "Color", (0.15, 0.45, 0.95, 1.0)),
         ('NodeSocketColor', "Shadow Color", (0.04, 0.12, 0.4, 1.0)),
         ('NodeSocketColor', "Rim Color", (0.7, 0.9, 1.0, 1.0)),
         ('NodeSocketFloat', "Rim Size", 0.2),
         ('NodeSocketColor', "Outline Color", (0.0, 0.0, 0.0, 1.0))),
        (('NodeSocketColor', "Color"),))
    links = group.links
    toon = _toon_nodes(group, gin, (-300.0, 50.0))
    # Width builds the geometry stage: change it on the Outline node itself.
    outline = _preset_node(group, "ShaderNodeOutline", (-300.0, 250.0), Width=0.035)
    mix = _preset_node(group, "ShaderNodeMixRGB", (100.0, 50.0))
    links.new(outline.outputs["Fac"], mix.inputs["Fac"])
    links.new(toon.outputs["Result"], mix.inputs["Color1"])
    links.new(gin.outputs["Outline Color"], mix.inputs["Color2"])
    links.new(mix.outputs["Color"], gout.inputs["Color"])
    _preset_frames(group, {
        'IN': "Inputs: toon colours and the outline colour",
        'GEOMETRY': "Geometry: inverted hull (needs Backface Culling)",
        'COLOR': "Colour: toon light; the hull gets the outline colour",
        'OUT': "Output: Color, unlit",
    })
    return group


def _build_dissolve(name):
    group, gin, gout = _preset_group(
        name,
        (('NodeSocketColor', "Color", (0.8, 0.8, 0.8, 1.0)),
         ('NodeSocketColor', "Edge Color", (1.0, 0.35, 0.0, 1.0)),
         ('NodeSocketFloat', "Amount", 0.45),
         ('NodeSocketFloat', "Edge Width", 0.08),
         ('NodeSocketFloat', "Noise Scale", 3.0),
         ('NodeSocketFloat', "Speed", 0.8)),
        (('NodeSocketColor', "Color"), ('NodeSocketFloat', "Alpha"),
         ('NodeSocketColor', "Emission"), ('NodeSocketFloat', "Glow")))
    links = group.links
    noise = _preset_node(group, "ShaderNodeTexNoise", (-800.0, 200.0))
    links.new(gin.outputs["Noise Scale"], noise.inputs["Scale"])
    # the noise stays around 0.3..0.7: stretch it so Amount 0 is whole and 1 is gone
    sub = _preset_node(group, "ShaderNodeMath", (-600.0, 200.0), operation='SUBTRACT')
    sub.inputs[1].default_value = 0.25
    stretch = _preset_node(group, "ShaderNodeMath", (-450.0, 200.0), operation='MULTIPLY')
    stretch.inputs[1].default_value = 2.0
    stretch.use_clamp = True
    alpha = _preset_node(group, "ShaderNodeMath", (-150.0, 250.0), operation='GREATER_THAN')
    edge_level = _preset_node(group, "ShaderNodeMath", (-350.0, -100.0), operation='ADD')
    edge = _preset_node(group, "ShaderNodeMath", (-150.0, 0.0), operation='LESS_THAN')
    mix = _preset_node(group, "ShaderNodeMixRGB", (100.0, 50.0))
    glow = _preset_node(group, "ShaderNodeMixRGB", (100.0, -200.0))
    glow.inputs["Color1"].default_value = (0.0, 0.0, 0.0, 1.0)
    links.new(noise.outputs["Fac"], sub.inputs[0])
    links.new(sub.outputs[0], stretch.inputs[0])
    links.new(stretch.outputs[0], alpha.inputs[0])
    # threshold = Amount + 0.38 * sin(time * Speed): dissolves and comes back; Speed 0 leaves Amount
    time = _preset_node(group, "ShaderNodeTime", (-900.0, -150.0))
    rate = _preset_node(group, "ShaderNodeMath", (-750.0, -150.0), operation='MULTIPLY')
    swing = _preset_node(group, "ShaderNodeMath", (-620.0, -150.0), operation='SINE')
    half = _preset_node(group, "ShaderNodeMath", (-500.0, -150.0), operation='MULTIPLY')
    half.inputs[1].default_value = 0.38
    level = _preset_node(group, "ShaderNodeMath", (-380.0, -150.0), operation='ADD')
    links.new(time.outputs["Time"], rate.inputs[0])
    links.new(gin.outputs["Speed"], rate.inputs[1])
    links.new(rate.outputs[0], swing.inputs[0])
    links.new(swing.outputs[0], half.inputs[0])
    links.new(half.outputs[0], level.inputs[0])
    links.new(gin.outputs["Amount"], level.inputs[1])
    links.new(level.outputs[0], alpha.inputs[1])
    links.new(level.outputs[0], edge_level.inputs[0])
    links.new(gin.outputs["Edge Width"], edge_level.inputs[1])
    links.new(stretch.outputs[0], edge.inputs[0])
    links.new(edge_level.outputs[0], edge.inputs[1])
    links.new(edge.outputs[0], mix.inputs["Fac"])
    links.new(gin.outputs["Color"], mix.inputs["Color1"])
    links.new(gin.outputs["Edge Color"], mix.inputs["Color2"])
    links.new(edge.outputs[0], glow.inputs["Fac"])
    links.new(gin.outputs["Edge Color"], glow.inputs["Color2"])
    links.new(mix.outputs["Color"], gout.inputs["Color"])
    links.new(alpha.outputs[0], gout.inputs["Alpha"])
    links.new(glow.outputs["Color"], gout.inputs["Emission"])
    links.new(edge.outputs[0], gout.inputs["Glow"])
    _preset_frames(group, {
        'IN': "Inputs: Amount 0 (whole) to 1 (gone); Speed 0 stops the animation",
        'COLOR': "Colour: noise above Amount stays, the band at the cut glows",
        'OUT': "Output: Color, Alpha cuts the holes, Emission lights the edge",
    })
    return group


def _build_water_waves(name):
    group, gin, gout = _preset_group(
        name,
        (('NodeSocketColor', "Deep Color", (0.0, 0.08, 0.2, 1.0)),
         ('NodeSocketColor', "Shallow Color", (0.02, 0.38, 0.45, 1.0)),
         ('NodeSocketColor', "Sky Color", (0.6, 0.8, 0.95, 1.0)),
         ('NodeSocketFloat', "Ripple Scale", 3.0),
         ('NodeSocketFloat', "Amplitude", 0.08),
         ('NodeSocketFloat', "Wavelength", 2.0),
         ('NodeSocketFloat', "Speed", 1.5)),
        (('NodeSocketColor', "Color"), ('NodeSocketVector', "Offset")))
    links = group.links
    wave = _preset_node(group, "ShaderNodeVertexWave", (-250.0, -150.0))
    wave2 = _preset_node(group, "ShaderNodeVertexWave", (-250.0, -400.0),
                         Direction=(0.3, 1.0, 0.0))
    add = _preset_node(group, "ShaderNodeVectorMath", (50.0, -250.0), part='VERTEX',
                       operation='ADD')
    for node in (wave, wave2):
        links.new(gin.outputs["Amplitude"], node.inputs["Amplitude"])
        links.new(gin.outputs["Wavelength"], node.inputs["Wavelength"])
        links.new(gin.outputs["Speed"], node.inputs["Speed"])
    coord = _preset_node(group, "ShaderNodeTexCoord", (-550.0, 250.0))
    water = _preset_script(group, "water.glsl", _WATER_GLSL, (-100.0, 200.0))
    links.new(coord.outputs["Object"], water.inputs["Position"])
    _link_view(group, water)
    _link_inputs(group, gin, water, (("Deep Color", "Deep"), ("Shallow Color", "Shallow"),
                                     ("Sky Color", "Sky"), ("Ripple Scale", "Ripple_Scale"),
                                     ("Speed", "Speed")))
    links.new(wave.outputs["Offset"], add.inputs[0])
    links.new(wave2.outputs["Offset"], add.inputs[1])
    links.new(water.outputs["Result"], gout.inputs["Color"])
    links.new(add.outputs["Vector"], gout.inputs["Offset"])
    _preset_frames(group, {
        'IN': "Inputs: water colours, ripples and waves",
        'VERTEX': "Vertex: two waves (the mesh needs subdivisions)",
        'COLOR': "Colour: ripples, sky reflection and glints (Text water.glsl)",
        'OUT': "Output: Color (unlit), Offset to Vertex Offset",
    })
    return group


def _build_wind_leaves(name):
    group, gin, gout = _preset_group(
        name,
        (('NodeSocketColor', "Color", (0.1, 0.35, 0.05, 1.0)),
         ('NodeSocketColor', "Light Color", (0.45, 0.7, 0.15, 1.0)),
         ('NodeSocketFloat', "Strength", 0.1),
         ('NodeSocketFloat', "Speed", 1.5),
         ('NodeSocketFloat', "Scale", 1.0)),
        (('NodeSocketColor', "Color"), ('NodeSocketVector', "Offset")))
    links = group.links
    # Anchor (on the Wind node) is the height that stays still: the trunk does not move.
    wind = _preset_node(group, "ShaderNodeVertexWind", (-250.0, -200.0))
    noise = _preset_node(group, "ShaderNodeTexNoise", (-250.0, 200.0), Scale=8.0)
    mix = _preset_node(group, "ShaderNodeMixRGB", (0.0, 150.0))
    for socket in ("Strength", "Speed", "Scale"):
        links.new(gin.outputs[socket], wind.inputs[socket])
    links.new(noise.outputs["Fac"], mix.inputs["Fac"])
    links.new(gin.outputs["Color"], mix.inputs["Color1"])
    links.new(gin.outputs["Light Color"], mix.inputs["Color2"])
    links.new(mix.outputs["Color"], gout.inputs["Color"])
    links.new(wind.outputs["Offset"], gout.inputs["Offset"])
    _preset_frames(group, {
        'IN': "Inputs: leaf colours and the wind",
        'VERTEX': "Vertex: Wind sways the mesh above the Anchor height",
        'COLOR': "Colour: noise patches between the two greens",
        'OUT': "Output: Color to the shader, Offset to Vertex Offset",
    })
    return group


def _build_triplanar(name):
    group, gin, gout = _preset_group(
        name,
        (('NodeSocketColor', "Color 1", (0.35, 0.3, 0.25, 1.0)),
         ('NodeSocketColor', "Color 2", (0.7, 0.65, 0.55, 1.0)),
         ('NodeSocketFloat', "Scale", 4.0)),
        (('NodeSocketColor', "Color"), ('NodeSocketFloat', "Fac")))
    links = group.links
    coord = _preset_node(group, "ShaderNodeTexCoord", (-900.0, 0.0))
    pos = _preset_node(group, "ShaderNodeSeparateRGB", (-700.0, 250.0))
    nor = _preset_node(group, "ShaderNodeSeparateRGB", (-700.0, -350.0))
    links.new(coord.outputs["Object"], pos.inputs[0])
    links.new(coord.outputs["Normal"], nor.inputs[0])

    # One texture per axis, each one seen along that axis. Swap them for Image Textures
    # to project a picture.
    textures = []
    weights = []
    for i, (axis, a, b) in enumerate((("X", 1, 2), ("Y", 0, 2), ("Z", 0, 1))):
        y = 400.0 - i * 300.0
        plane = _preset_node(group, "ShaderNodeCombineRGB", (-500.0, y))
        links.new(pos.outputs[a], plane.inputs[0])
        links.new(pos.outputs[b], plane.inputs[1])
        tex = _preset_node(group, "ShaderNodeTexChecker", (-300.0, y))
        tex.label = "Side " + axis
        links.new(plane.outputs[0], tex.inputs["Vector"])
        links.new(gin.outputs["Scale"], tex.inputs["Scale"])
        weight = _preset_node(group, "ShaderNodeMath", (-500.0, -500.0 - i * 180.0),
                              operation='ABSOLUTE')
        weight.label = "Weight " + axis
        links.new(nor.outputs[i], weight.inputs[0])
        textures.append(tex)
        weights.append(weight)

    # fac = (X * wx + Y * wy + Z * wz) / (wx + wy + wz), as two mixes
    sum_yz = _preset_node(group, "ShaderNodeMath", (-300.0, -600.0), operation='ADD')
    fac_y = _preset_node(group, "ShaderNodeMath", (-100.0, -600.0), operation='DIVIDE')
    sum_all = _preset_node(group, "ShaderNodeMath", (-100.0, -800.0), operation='ADD')
    fac_x = _preset_node(group, "ShaderNodeMath", (100.0, -800.0), operation='DIVIDE')
    links.new(weights[1].outputs[0], sum_yz.inputs[0])
    links.new(weights[2].outputs[0], sum_yz.inputs[1])
    links.new(weights[1].outputs[0], fac_y.inputs[0])
    links.new(sum_yz.outputs[0], fac_y.inputs[1])
    links.new(sum_yz.outputs[0], sum_all.inputs[0])
    links.new(weights[0].outputs[0], sum_all.inputs[1])
    links.new(weights[0].outputs[0], fac_x.inputs[0])
    links.new(sum_all.outputs[0], fac_x.inputs[1])

    mix_yz = _preset_node(group, "ShaderNodeMixRGB", (100.0, 0.0))
    mix_all = _preset_node(group, "ShaderNodeMixRGB", (300.0, 0.0))
    links.new(fac_y.outputs[0], mix_yz.inputs["Fac"])
    links.new(textures[2].outputs["Fac"], mix_yz.inputs["Color1"])
    links.new(textures[1].outputs["Fac"], mix_yz.inputs["Color2"])
    links.new(fac_x.outputs[0], mix_all.inputs["Fac"])
    links.new(mix_yz.outputs["Color"], mix_all.inputs["Color1"])
    links.new(textures[0].outputs["Fac"], mix_all.inputs["Color2"])

    color = _preset_node(group, "ShaderNodeMixRGB", (500.0, 100.0))
    links.new(mix_all.outputs["Color"], color.inputs["Fac"])
    links.new(gin.outputs["Color 1"], color.inputs["Color1"])
    links.new(gin.outputs["Color 2"], color.inputs["Color2"])
    links.new(color.outputs["Color"], gout.inputs["Color"])
    links.new(mix_all.outputs["Color"], gout.inputs["Fac"])
    _preset_frames(group, {
        'IN': "Inputs: the two colours and the size of the pattern",
        'COLOR': "Colour: one texture per axis, blended by the face direction",
        'OUT': "Output: Color to the shader, Fac is the blended pattern",
    })
    return group


def _build_hologram(name):
    group, gin, gout = _preset_group(
        name,
        (('NodeSocketColor', "Color", (0.0, 0.45, 1.0, 1.0)),
         ('NodeSocketColor', "Rim Color", (0.6, 1.0, 1.0, 1.0)),
         ('NodeSocketFloat', "Lines", 40.0),
         ('NodeSocketFloat', "Speed", 2.0),
         ('NodeSocketFloat', "Gap", -0.1)),
        (('NodeSocketColor', "Color"), ('NodeSocketFloat', "Alpha")))
    links = group.links
    coord = _preset_node(group, "ShaderNodeTexCoord", (-500.0, 0.0))
    holo = _preset_script(group, "hologram.glsl", _HOLOGRAM_GLSL, (-100.0, 50.0))
    links.new(coord.outputs["Object"], holo.inputs["Position"])
    _link_view(group, holo)
    _link_inputs(group, gin, holo, (("Color", "Color"), ("Rim Color", "Rim_Color"),
                                    ("Lines", "Lines"), ("Speed", "Speed"), ("Gap", "Gap")))
    links.new(holo.outputs["Result"], gout.inputs["Color"])
    links.new(holo.outputs["Alpha"], gout.inputs["Alpha"])
    _preset_frames(group, {
        'IN': "Inputs: colours, lines, speed, Gap (-1 solid, 1 empty)",
        'COLOR': "Colour: scan lines and rim in GLSL (Text hologram.glsl)",
        'OUT': "Output: Color (unlit), Alpha cuts the lines",
    })
    return group


_PRESET_BUILDERS = {
    'FUR': lambda name: _build_fur(name, 0.12, 16, 140.0,
                                   (0.12, 0.05, 0.02, 1.0), (0.95, 0.7, 0.4, 1.0)),
    'GRASS': lambda name: _build_fur(name, 0.35, 20, 30.0,
                                     (0.02, 0.1, 0.01, 1.0), (0.5, 0.85, 0.15, 1.0)),
    'TOON_RIM': _build_toon_rim,
    'TOON_OUTLINE': _build_toon_outline,
    'DISSOLVE': _build_dissolve,
    'WATER_WAVES': _build_water_waves,
    'WIND_LEAVES': _build_wind_leaves,
    'TRIPLANAR': _build_triplanar,
    'HOLOGRAM': _build_hologram,
}

# Presets that already carry their light: wired to an Emission shader (PBR) or straight to the
# old Output, without passing through the material lighting.
_PRESET_UNLIT = {'TOON_RIM', 'TOON_OUTLINE', 'WATER_WAVES', 'HOLOGRAM'}
# Groups made by an older version of the presets are kept in the file but not reused.
_PRESET_VERSION = 2
# Mark on the nodes a preset puts in the material, so the next preset replaces them.
_PRESET_MARK = "shader_preset"


def shader_preset_group(preset):
    """The node group of a preset, built the first time."""
    name = dict((p[0], p[1]) for p in _SHADER_PRESETS)[preset]
    for group in bpy.data.node_groups:
        if (group.bl_idname == 'ShaderNodeTree' and group.get("preset_id") == preset and
                group.get("preset_version") == _PRESET_VERSION):
            return group
    group = _PRESET_BUILDERS[preset](name)
    group["preset_id"] = preset
    group["preset_version"] = _PRESET_VERSION
    return group


class NODE_OT_shader_preset_add(Operator):
    """Add a shader preset as an editable node group (game engine)"""
    bl_idname = "node.shader_preset_add"
    bl_label = "Add Shader Preset"
    bl_options = {'REGISTER', 'UNDO'}

    preset: EnumProperty(name="Preset", items=_SHADER_PRESETS)

    @classmethod
    def poll(cls, context):
        space = context.space_data
        return (space is not None and space.type == 'NODE_EDITOR' and
                space.tree_type == 'ShaderNodeTree' and space.edit_tree is not None)

    @staticmethod
    def material_output(tree):
        """The output the material uses: the active one (Material Output or the old Output), else the first."""
        outputs = [n for n in tree.nodes if n.type in {'OUTPUT_MATERIAL', 'OUTPUT'}]
        return next((n for n in outputs if getattr(n, "is_active_output", False)), outputs[0] if outputs else None)

    @staticmethod
    def remove_presets(tree):
        """Take out the previous preset and its helper nodes."""
        for node in [n for n in tree.nodes if _PRESET_MARK in n]:
            tree.nodes.remove(node)

    @staticmethod
    def base_shader(tree, output):
        """The material's own shader, linked back to the output when the removed preset took its place."""
        links = tree.links
        if output.type == 'OUTPUT_MATERIAL':
            surface = output.inputs["Surface"]
            if surface.is_linked:
                return surface.links[0].from_node
            shader = next((n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED'), None)
            if shader is None:
                shader = tree.nodes.new("ShaderNodeBsdfPrincipled")
                shader.location = (output.location.x - 300.0, output.location.y)
            links.new(shader.outputs[0], surface)
            return shader
        shader = next((n for n in tree.nodes if n.type in {'MATERIAL', 'MATERIAL_EXT'}), None)
        if shader is not None:
            for name in ("Color", "Alpha"):
                if not output.inputs[name].is_linked:
                    links.new(shader.outputs[name], output.inputs[name])
        return shader

    @staticmethod
    def wire(tree, node, preset):
        """Connect every output of the preset group to the material, replacing a previous preset."""
        output = NODE_OT_shader_preset_add.material_output(tree)
        if output is None:
            return
        links = tree.links
        outputs = node.outputs

        def helper(idname, x, y):
            new = tree.nodes.new(idname)
            new.location = (x, y)
            new[_PRESET_MARK] = True
            return new

        shader = NODE_OT_shader_preset_add.base_shader(tree, output)
        # The user's own setup (a Mix Shader, say) may have no colour input: a lit preset then
        # takes a Principled of the tree, or a new one, to the output.
        if (output.type == 'OUTPUT_MATERIAL' and preset not in _PRESET_UNLIT and
                not any(name in shader.inputs for name in ("Base Color", "Color"))):
            shader = next((n for n in tree.nodes if n.type == 'BSDF_PRINCIPLED'), None)
            if shader is None:
                shader = tree.nodes.new("ShaderNodeBsdfPrincipled")
                shader.location = (output.location.x - 300.0, output.location.y - 300.0)
        if "Offset" in outputs and "Vertex Offset" in output.inputs:
            if not output.inputs["Vertex Offset"].is_linked:
                links.new(outputs["Offset"], output.inputs["Vertex Offset"])

        if output.type == 'OUTPUT':
            if preset in _PRESET_UNLIT or shader is None:
                links.new(outputs["Color"], output.inputs["Color"])
            else:
                links.new(outputs["Color"], shader.inputs["Color"])
                if "Glow" in outputs and "Emit" in shader.inputs:
                    links.new(outputs["Glow"], shader.inputs["Emit"])
            if "Alpha" in outputs:
                links.new(outputs["Alpha"], output.inputs["Alpha"])
            return

        surface = output.inputs["Surface"]
        x, y = output.location
        output.location.x += 260.0
        if preset in _PRESET_UNLIT:
            emission = helper("ShaderNodeEmission", x - 120.0, y)
            links.new(outputs["Color"], emission.inputs["Color"])
            shader_socket = emission.outputs[0]
        else:
            for name in ("Base Color", "Color"):
                if name in shader.inputs:
                    links.new(outputs["Color"], shader.inputs[name])
                    break
            if "Emission" in outputs and "Emission" in shader.inputs:
                links.new(outputs["Emission"], shader.inputs["Emission"])
            shader_socket = shader.outputs[0]
        if "Alpha" in outputs:
            mix = helper("ShaderNodeMixShader", x + 60.0, y)
            transparent = helper("ShaderNodeBsdfTransparent", x - 120.0, y + 140.0)
            links.new(outputs["Alpha"], mix.inputs[0])
            links.new(transparent.outputs[0], mix.inputs[1])
            links.new(shader_socket, mix.inputs[2])
            shader_socket = mix.outputs[0]
        links.new(shader_socket, surface)

    @staticmethod
    def apply(tree, mat, preset, location):
        """Put a preset in a material tree, wired and with the material settings it needs."""
        group = shader_preset_group(preset)
        NODE_OT_shader_preset_add.remove_presets(tree)
        for node in tree.nodes:
            node.select = False
        node = tree.nodes.new("ShaderNodeGroup")
        node.node_tree = group
        node.location = location
        node.select = True
        node[_PRESET_MARK] = True
        tree.nodes.active = node

        # Presets with an Alpha cut pixels out: the material needs Alpha Clip.
        if isinstance(mat, bpy.types.Material):
            game = mat.game_settings
            if "Alpha" in node.outputs:
                if game.alpha_blend == 'OPAQUE':
                    game.alpha_blend = 'CLIP'
                    mat[_PRESET_MARK] = True
            elif _PRESET_MARK in mat:
                if game.alpha_blend == 'CLIP':
                    game.alpha_blend = 'OPAQUE'
                del mat[_PRESET_MARK]
            culling = _PRESET_MARK + "_culling"
            if preset == 'TOON_OUTLINE':
                if not game.use_backface_culling:
                    game.use_backface_culling = True
                    mat[culling] = True
            elif culling in mat:
                game.use_backface_culling = False
                del mat[culling]
        NODE_OT_shader_preset_add.wire(tree, node, preset)
        return node

    def execute(self, context):
        space = context.space_data
        self.apply(space.edit_tree, getattr(space, "id", None), self.preset, space.cursor_location)
        return {'FINISHED'}


def glsl_node_library():
    """GLSL node files (presets/glsl_nodes/*.glsl): (path, name, category, description)."""
    import os
    found = []
    for folder in bpy.utils.preset_paths("glsl_nodes"):
        for fname in sorted(os.listdir(folder)):
            if not fname.lower().endswith(".glsl"):
                continue
            path = os.path.join(folder, fname)
            info = {"name": os.path.splitext(fname)[0], "category": "Custom", "description": ""}
            try:
                with open(path, encoding="utf-8") as f:
                    for line in f:
                        s = line.strip()
                        if not s:
                            continue
                        if not s.startswith("//"):
                            break
                        s = s[2:].strip()
                        for tag in ("name", "category", "description"):
                            if s.startswith("@" + tag + " "):
                                info[tag] = s[len(tag) + 2:].strip()
            except (OSError, UnicodeDecodeError):
                # unreadable or not UTF-8: left out of the menu
                continue
            found.append((path, info["name"], info["category"], info["description"]))
    return found


class NODE_OT_glsl_node_add(Operator):
    """Add a GLSL node from a .glsl file of the node library (game engine)"""
    bl_idname = "node.glsl_node_add"
    bl_label = "Add GLSL Node"
    bl_options = {'REGISTER', 'UNDO'}

    filepath: StringProperty(name="File", subtype='FILE_PATH')

    @classmethod
    def poll(cls, context):
        space = context.space_data
        return (space is not None and space.type == 'NODE_EDITOR' and
                space.tree_type == 'ShaderNodeTree' and space.edit_tree is not None)

    @classmethod
    def description(cls, context, properties):
        for path, _name, _cat, desc in glsl_node_library():
            if path == properties.filepath and desc:
                return desc
        return cls.__doc__

    def execute(self, context):
        import os
        try:
            with open(self.filepath, encoding="utf-8") as f:
                source = f.read()
        except (OSError, UnicodeDecodeError) as ex:
            self.report({'ERROR'}, "Cannot read %s: %s" % (self.filepath, ex))
            return {'CANCELLED'}
        # The code is copied into the .range: the game does not need the library file. A Text made
        # from the same file with the same code is shared; an edited one is left alone.
        source_path = os.path.normcase(os.path.abspath(self.filepath))
        text = None
        for t in bpy.data.texts:
            if t.get("glsl_node_file") == source_path and t.as_string() == source:
                text = t
                break
        if text is None:
            text = bpy.data.texts.new(os.path.basename(self.filepath))
            text.from_string(source)
            text["glsl_node_file"] = source_path
            try:
                # Saving the .glsl outside the engine updates this Text (glsl_node_reload.py).
                from glsl_node_reload import mark_text
                mark_text(text, source_path, source)
            except ImportError:
                pass

        space = context.space_data
        tree = space.edit_tree
        for node in tree.nodes:
            node.select = False
        node = tree.nodes.new("ShaderNodeGLSLScript")
        node.script = text
        # Sockets right away (the tree would only update on the next redraw).
        tree.interface_update(context)
        node.location = space.cursor_location
        node.select = True
        tree.nodes.active = node
        return {'FINISHED'}


# Enum items must stay alive while Blender uses them.
_glsl_image_items = []


def _glsl_image_enum(self, context):
    _glsl_image_items[:] = [("NONE", "None", "No image: the param reads transparent black", 0)]
    for i, image in enumerate(sorted(bpy.data.images, key=lambda im: im.name)):
        _glsl_image_items.append((image.name, image.name, "", i + 1))
    return _glsl_image_items


class NODE_OT_glsl_image_set(Operator):
    """Choose the image of an "@param <name>: image" of a GLSL node"""
    bl_idname = "node.glsl_image_set"
    bl_label = "Choose Image"
    bl_options = {'REGISTER', 'UNDO'}
    bl_property = "image"

    node_name: StringProperty(name="Node")
    param: StringProperty(name="Param")
    image: EnumProperty(name="Image", items=_glsl_image_enum)

    def node(self, context):
        space = context.space_data
        tree = getattr(space, "edit_tree", None)
        return tree, (tree.nodes.get(self.node_name) if tree else None)

    def invoke(self, context, event):
        context.window_manager.invoke_search_popup(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        tree, node = self.node(context)
        key = "img_" + self.param
        if node is None or key not in node.keys():
            return {'CANCELLED'}
        image = bpy.data.images.get(self.image) if self.image != 'NONE' else None
        if image is None:
            # The node puts back an empty slot on update.
            del node[key]
        else:
            node[key] = image
        # Recompiles the material with the new sampler.
        tree.interface_update(context)
        return {'FINISHED'}


class MATERIAL_OT_show_generated_code(Operator):
    """Write the generated vertex, geometry and fragment GLSL of the material to Text """ \
        """datablocks (game engine)"""
    bl_idname = "material.show_generated_code"
    bl_label = "Show Generated Code"
    bl_options = {'REGISTER'}

    _STAGES = (("fragment", ".frag"), ("vertex", ".vert"), ("geometry", ".geom"))

    @staticmethod
    def material(context):
        mat = getattr(context, "material", None)
        if mat is None:
            space = context.space_data
            if space is not None and space.type == 'NODE_EDITOR':
                mat = space.id
        return mat if isinstance(mat, bpy.types.Material) else None

    @classmethod
    def poll(cls, context):
        return cls.material(context) is not None

    def execute(self, context):
        if bpy.app.background:
            self.report({'ERROR'}, "The shader needs a window to compile")
            return {'CANCELLED'}
        import gpu
        mat = self.material(context)
        try:
            shader = gpu.export_shader(context.scene, mat)
        except RuntimeError:
            self.report({'ERROR'}, "The shader did not compile, see the console for the error")
            return {'CANCELLED'}

        texts = []
        for key, ext in self._STAGES:
            # Text names hold 63 characters
            name = mat.name[:44] + "_generated" + ext
            code = shader.get(key)
            text = bpy.data.texts.get(name)
            if not code:
                # a stage that is gone (geometry) must not keep the code of an older run
                if text is not None:
                    text.clear()
                    text.write("// The material \"%s\" has no %s stage.\n" % (mat.name, key))
                continue
            if text is None:
                text = bpy.data.texts.new(name)
            text.clear()
            text.write("// Generated from the material \"%s\" (%s stage). A copy to read: editing it "
                       "changes nothing.\n" % (mat.name, key))
            if key == "fragment":
                text.write("// The node code is at the end, after the library functions.\n")
            text.write(code)
            text.current_line_index = 0
            texts.append(text)

        # show them in the Text Editors that are open: fragment first, then vertex and geometry
        shown = 0
        for area in context.screen.areas:
            if area.type == 'TEXT_EDITOR' and shown < len(texts):
                area.spaces.active.text = texts[shown]
                area.tag_redraw()
                shown += 1
        self.report({'INFO'}, "Generated code in the Text Editor: " + ", ".join(t.name for t in texts))
        return {'FINISHED'}


class NODE_OT_auto_arrange(Operator):
    """Arrange the nodes of the current tree following the links.
    Logic Tree: each flow is a row of sensor, controller and actuator columns, the next flow below"""
    bl_idname = "node.auto_arrange"
    bl_label = "Auto Arrange"
    bl_options = {'REGISTER', 'UNDO'}

    gap_x = 60.0
    gap_y = 30.0
    gap_flow = 80.0

    @classmethod
    def poll(cls, context):
        space = context.space_data
        return space and space.type == 'NODE_EDITOR' and space.edit_tree is not None

    def execute(self, context):
        tree = context.space_data.edit_tree
        if tree.bl_idname == "RangeUITree":
            return {'FINISHED'} if self.arrange_ui(tree) else {'CANCELLED'}
        logic = tree.bl_idname == "RangeLogicTree"
        # each frame is arranged on its own (child locations are relative to the frame)
        groups = {}
        for n in tree.nodes:
            if n.type != 'FRAME':
                groups.setdefault(n.parent.name if n.parent else "", []).append(n)
        done = False
        for nodes in groups.values():
            names = {n.name for n in nodes}
            outs = {n.name: [] for n in nodes}
            ins = {n.name: [] for n in nodes}
            for l in tree.links:
                a, b = l.from_node.name, l.to_node.name
                if a in names and b in names and a != b:
                    outs[a].append(b)
                    ins[b].append(a)
            if logic:
                self.arrange_logic(nodes, outs, ins)
            else:
                self.arrange_flow(nodes, outs)
            done = True
        return {'FINISHED'} if done else {'CANCELLED'}

    @staticmethod
    def longest(nodes, nxt):
        """longest path following nxt (cycles are cut)"""
        memo, visiting = {}, set()

        def depth(name):
            if name in memo:
                return memo[name]
            if name in visiting:
                return 0
            visiting.add(name)
            d = 0
            for t in nxt[name]:
                d = max(d, depth(t) + 1)
            visiting.discard(name)
            memo[name] = d
            return d

        for n in nodes:
            depth(n.name)
        return memo

    def place_columns(self, columns, right, top, link_of):
        """columns[0] is the rightmost; each column follows the order of the nodes it links to"""
        order = {}
        x = right
        bottom = top
        for c, column in enumerate(columns):
            if not column:
                continue
            if c == 0:
                column.sort(key=lambda n: -n.location.y)
            else:
                def key(n):
                    tgt = [order[t] for t in link_of[n.name] if t in order]
                    return (sum(tgt) / len(tgt)) if tgt else 1e9
                column.sort(key=key)
            width = max(n.dimensions.x for n in column)
            x -= width
            y = top
            for i, n in enumerate(column):
                order[n.name] = i
                n.location = (x + (width - n.dimensions.x), y)
                y -= n.dimensions.y + self.gap_y
            bottom = min(bottom, y)
            x -= self.gap_x
        return bottom

    def arrange_flow(self, nodes, outs):
        col = self.longest(nodes, outs)
        right = max(n.location.x + n.dimensions.x for n in nodes)
        top = max(n.location.y for n in nodes)
        columns = [[] for _ in range(max(col.values()) + 1)]
        for n in nodes:
            columns[col[n.name]].append(n)
        self.place_columns(columns, right, top, outs)

    def arrange_logic(self, nodes, outs, ins):
        def role(n):
            kind = getattr(n, "kind", "")
            return 0 if kind == "sensor" else 2 if kind in ("actuator", "controller") else 1

        # gates (And/Or/Not, reroute) can chain: one middle column per step from the sensors
        by = {n.name: n for n in nodes}
        mid = [n for n in nodes if role(n) == 1]
        mins = {n.name: [s for s in ins[n.name] if role(by[s]) == 1] for n in mid}
        depth = self.longest(mid, mins)
        nmid = max(depth.values()) + 1 if depth else 1
        ncols = nmid + 2

        def column(n):
            r = role(n)
            return 0 if r == 0 else ncols - 1 if r == 2 else 1 + depth[n.name]

        # flows = groups of linked nodes; nodes alone also become a flow
        seen, flows = set(), []
        for n in nodes:
            if n.name in seen:
                continue
            stack, flow = [n.name], []
            seen.add(n.name)
            while stack:
                cur = stack.pop()
                flow.append(by[cur])
                for o in outs[cur] + ins[cur]:
                    if o not in seen:
                        seen.add(o)
                        stack.append(o)
            flows.append(flow)
        flows.sort(key=lambda f: -max(n.location.y for n in f))

        # same column widths for every flow, like the logic bricks panel
        widths = [0.0] * ncols
        for n in nodes:
            widths[column(n)] = max(widths[column(n)], n.dimensions.x)
        left = min(n.location.x for n in nodes)
        right = left + sum(widths) + self.gap_x * (ncols - 1)
        top = max(n.location.y for n in nodes)

        for flow in flows:
            # columns from the right (actuators) to the left (sensors)
            columns = [[] for _ in range(ncols)]
            for n in flow:
                columns[ncols - 1 - column(n)].append(n)
            x = right
            y_bottom = top
            order = {}
            for c, col_nodes in enumerate(columns):
                width = widths[ncols - 1 - c]
                x -= width
                if c == 0:
                    col_nodes.sort(key=lambda n: -n.location.y)
                else:
                    def key(n):
                        tgt = [order[t] for t in outs[n.name] if t in order]
                        return (sum(tgt) / len(tgt)) if tgt else 1e9
                    col_nodes.sort(key=key)
                y = top
                for i, n in enumerate(col_nodes):
                    order[n.name] = i
                    n.location = (x, y)
                    y -= n.dimensions.y + self.gap_y
                y_bottom = min(y_bottom, y)
                x -= self.gap_x
            top = y_bottom - self.gap_flow

    def arrange_ui(self, tree):
        """UI Tree: widgets inside the screen frames are the screen layout and stay put;
        only the action nodes outside the frames go in a column right of the screens,
        each one at the height of the widget that triggers it"""
        def absolute_y(n):
            y = n.location.y
            p = n.parent
            while p:
                y += p.location.y
                p = p.parent
            return y

        frames = [n for n in tree.nodes if n.type == 'FRAME']
        free = [n for n in tree.nodes if n.type != 'FRAME' and n.parent is None]
        if not free:
            return False
        names = {n.name for n in free}
        source_y = {}
        for l in tree.links:
            b = l.to_node.name
            if b in names and l.from_node.name not in names:
                source_y.setdefault(b, []).append(absolute_y(l.from_node))
        if frames:
            left = max(f.location.x + f.dimensions.x for f in frames) + self.gap_x * 1.5
            top = max(f.location.y for f in frames)
        else:
            left = min(n.location.x for n in free)
            top = max(n.location.y for n in free)

        def key(n):
            ys = source_y.get(n.name)
            return (0, -max(ys)) if ys else (1, -n.location.y)

        free.sort(key=key)
        y_prev = top + self.gap_y
        for n in free:
            ys = source_y.get(n.name)
            want = max(ys) + n.dimensions.y * 0.5 if ys else y_prev
            y = min(want, y_prev)
            n.location = (left, y)
            y_prev = y - n.dimensions.y - self.gap_y
        return True

classes = (
    NodeSetting,

    MATERIAL_OT_show_generated_code,
    NODE_OT_damage_mix_add,
    NODE_OT_shader_preset_add,
    NODE_OT_glsl_node_add,
    NODE_OT_glsl_image_set,

    NODE_OT_add_and_link_node,
    NODE_OT_add_linked,
    NODE_OT_add_node,
    NODE_OT_add_search,
    NODE_OT_auto_arrange,
    NODE_OT_collapse_hide_unused_toggle,
    NODE_OT_tree_path_parent,
)
