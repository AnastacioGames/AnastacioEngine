# PBR support for the impostor bakes. The bakes render with Blender Internal, which draws nothing
# for a PBR (Cycles) node tree: during the bake each PBR material is swapped for a temporary
# shadeless classic one with the same base color and alpha, and the flat impostor quad of a PBR
# object gets a PBR material.

from contextlib import contextmanager

import bpy

from .anastacio_material_recipes import (
    TreeBuilder, _image_uv_layer, _input_value, _nodes_upstream, _transparent_alpha,
    _upstream_images,
)


def is_pbr_material(mat):
    return bool(mat and mat.use_nodes and mat.node_tree and
                any(n.bl_idname == "ShaderNodeOutputMaterial" for n in mat.node_tree.nodes))


def pbr_source(scene, ob):
    """The object's first PBR material when the scene draws PBR, else None (classic bake)."""
    if not scene.game_settings.use_shading_nodes:
        return None
    return next((s.material for s in ob.material_slots if is_pbr_material(s.material)), None)


def _surface(mat):
    """(surface socket, shader node, True when it is a pure emission)."""
    nodes = mat.node_tree.nodes
    outputs = [n for n in nodes if n.bl_idname == "ShaderNodeOutputMaterial"]
    output = nodes.active if nodes.active in outputs else outputs[0]
    socket = output.inputs.get("Surface")
    upstream = _nodes_upstream(socket)
    for idname in ("ShaderNodeBsdfPrincipled", "ShaderNodeBsdfDiffuse", "ShaderNodeBsdfGlossy",
                   "ShaderNodeBsdfGlass", "ShaderNodeEmission"):
        shader = next((n for n in upstream if n.bl_idname == idname), None)
        if shader:
            return socket, shader, idname == "ShaderNodeEmission"
    return socket, None, False


def _color_of(shader):
    """Base color socket of the shader and its value when no image feeds it."""
    if shader is None:
        return None, (0.8, 0.8, 0.8)
    socket = shader.inputs.get("Base Color") or shader.inputs.get("Color")
    if socket is None:
        return None, (0.8, 0.8, 0.8)
    rgb = next((n for n in _nodes_upstream(socket) if n.bl_idname == "ShaderNodeRGB"), None)
    value = rgb.outputs[0].default_value if rgb else socket.default_value
    return socket, tuple(value)[:3]


def _add_slot(mat, ob, image_node, textures):
    tex = bpy.data.textures.new("_impostor_bake", 'IMAGE')
    textures.append(tex)
    tex.image = image_node.image
    slot = mat.texture_slots.add()
    slot.texture = tex
    slot.texture_coords = 'UV'
    slot.uv_layer = _image_uv_layer(image_node, ob)
    slot.use_map_color_diffuse = False

    # Tiling: the image node's own mapping, times a Mapping node feeding it.
    scale = list(image_node.texture_mapping.scale)
    for node in _nodes_upstream(image_node.inputs.get("Vector")):
        if node.bl_idname == "ShaderNodeMapping":
            socket = node.inputs.get("Scale")
            value = socket.default_value if socket else node.scale
            scale = [a * b for a, b in zip(scale, value)]
    slot.scale = scale
    return slot


def _proxy_material(mat, source, ob, textures):
    mat.use_shadeless = True
    surface, shader, _emission = _surface(source)
    color_socket, color = _color_of(shader)
    mat.diffuse_color = color
    mat.diffuse_intensity = 1.0

    images = _upstream_images(color_socket)
    color_slot = None
    if images:
        color_slot = _add_slot(mat, ob, images[0], textures)
        color_slot.use_map_color_diffuse = True
        color_slot.texture.use_alpha = False

    alpha_socket, alpha, invert = _transparent_alpha(surface)
    alpha_images = _upstream_images(alpha_socket)
    if alpha_socket and alpha_socket.is_linked:
        alpha = 1.0
    elif invert:
        alpha = 1.0 - alpha  # the Transparent shader is on the second Mix input
    if alpha_images or alpha < 1.0:
        mat.use_transparency = True
        mat.transparency_method = 'Z_TRANSPARENCY'
        mat.specular_alpha = 0.0
        mat.alpha = alpha
    if alpha_images:
        node = alpha_images[0]
        from_alpha = any(link.from_node == node and link.from_socket.name == "Alpha"
                         for link in alpha_socket.links)
        slot = color_slot if images and images[0] == node and from_alpha else None
        if slot is None:
            slot = _add_slot(mat, ob, node, textures)
        slot.texture.use_alpha = from_alpha
        slot.use_map_alpha = True
        slot.invert = invert and not from_alpha
        mat.alpha = 0.0


@contextmanager
def bake_materials(scene, ob):
    """Swaps the object's PBR materials for classic shadeless stand-ins while rendering."""
    swapped, textures, proxies = [], [], {}
    try:
        if scene.game_settings.use_shading_nodes:
            for slot in ob.material_slots:
                source = slot.material
                if not is_pbr_material(source):
                    continue
                if source.name not in proxies:
                    # Listed before it is filled, so an error still removes it.
                    proxies[source.name] = bpy.data.materials.new("_impostor_bake")
                    _proxy_material(proxies[source.name], source, ob, textures)
                swapped.append((slot, source))
                slot.material = proxies[source.name]
        yield bool(swapped)
    finally:
        for slot, source in swapped:
            slot.material = source
        for mat in proxies.values():
            bpy.data.materials.remove(mat, do_unlink=True)
        for tex in textures:
            bpy.data.textures.remove(tex, do_unlink=True)


class NodeAdder:
    """TreeBuilder's add/link on a tree that already has nodes (TreeBuilder clears it)."""

    def __init__(self, tree):
        self.tree = tree

    def add(self, idname, x, y):
        node = self.tree.nodes.new(idname)
        node.location = (x, y)
        return node

    def link(self, a, b):
        self.tree.links.new(a, b)


def _lighting_of(source):
    """(Principled values, pure emission, emission strength) of the source material."""
    _surface_socket, shader, emission = _surface(source)
    values = {}
    if shader and not emission:
        for name in ("Metallic", "Roughness", "Specular"):
            if shader.inputs.get(name) and not shader.inputs[name].is_linked:
                values[name] = float(_input_value(shader, name, 0.0))
    strength = float(_input_value(shader, "Strength", 1.0)) if emission else 1.0
    return values, emission, strength


def _surface_shader(b, source, color, normal=None):
    """Principled (or Emission) lit like the source, fed by `color`; returns its shader output."""
    values, emission, strength = _lighting_of(source)
    if emission:
        node = b.add("ShaderNodeEmission", 0, -100)
        node.inputs["Strength"].default_value = strength
        b.link(color, node.inputs["Color"])
        return node.outputs["Emission"]
    node = b.add("ShaderNodeBsdfPrincipled", 0, -100)
    for name, value in values.items():
        node.inputs[name].default_value = value
    b.link(color, node.inputs["Base Color"])
    if normal is not None:
        b.link(normal, node.inputs["Normal"])
    return node.outputs["BSDF"]


def build_card_surface(b, source, color, normal):
    """PBR output of the box impostor card (the cutout is the script's discard). Returns the output
    node, whose Vertex Offset takes the Billboard."""
    out = b.add("ShaderNodeOutputMaterial", 450, 0)
    b.link(_surface_shader(b, source, color, normal), out.inputs["Surface"])
    return out


def build_quad_material(mat, image, source):
    """PBR material of the flat impostor: the baked image lit like the source material."""
    b = TreeBuilder(mat)
    tex = b.add("ShaderNodeTexImage", -400, 0, label="Impostor")
    tex.image = image
    b.tree.nodes.active = tex
    shader_out = _surface_shader(b, source, tex.outputs["Color"])
    transparent = b.add("ShaderNodeBsdfTransparent", 0, 150)
    mix = b.add("ShaderNodeMixShader", 300, 0, label="Alpha")
    out = b.add("ShaderNodeOutputMaterial", 500, 0)
    b.link(tex.outputs["Alpha"], mix.inputs["Fac"])
    b.link(transparent.outputs["BSDF"], mix.inputs[1])
    b.link(shader_out, mix.inputs[2])
    b.link(mix.outputs["Shader"], out.inputs["Surface"])

    # The game only blends when the material itself is transparent with alpha below 1.
    mat.use_transparency = True
    mat.transparency_method = 'Z_TRANSPARENCY'
    mat.alpha = 0.999
    mat.game_settings.alpha_blend = 'ALPHA'
