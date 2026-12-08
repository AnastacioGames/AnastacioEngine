# Bakes a modeled 3D room into the textures of the "Interior" texture coordinate (interior mapping).
#
# Select the room objects: the window is created ready beside the room. The room is seen along world +Y (the front view): the opening is the front of the selection's bounding box, X is its width, Z its
# height, Y its depth. Rendered with Blender Internal:
#   room:    perspective camera at distance c = depth * b / (1 - b) from the opening, so the back wall
#            covers the fraction b of the picture (the projection mtex_interior expects)
#   layers:  orthographic front views (the shader places the card in perspective), transparent around
# Classic material: texture slots with the Interior coordinate, room first, then furniture, then
# curtain. PBR material: the same pictures in presets/glsl_nodes/interior_room.glsl -> Emission.

import os
import tempfile

import bpy
from bpy.props import EnumProperty, FloatProperty
from bpy.types import Operator
from mathutils import Euler, Vector

from . import anastacio_box_impostor, anastacio_impostor_pbr
from .anastacio_material_recipes import TreeBuilder

GEOMETRY = {'MESH', 'CURVE', 'SURFACE', 'FONT', 'META'}
# object property value, suffix of the new texture names
LAYERS = (('ROOM', "_room"), ('MIDDLE', "_room_middle"), ('FRONT', "_room_front"))
# room slot settings kept by a new bake
KEEP = ("scale", "offset", "uv_layer", "interior_dark_rooms", "interior_random_mirror")


# Object property of a window created here (a new bake with it selected updates it) and material
# property of a PBR window material.
WINDOW = "interior_window"
PBR = "interior_bake_pbr"
# Cards of the PBR node, painted in this order: the deepest goes in the first.
PBR_CARDS = (("img_layer1", "Layer1 Depth"), ("img_layer2", "Layer2 Depth"))


def room_objects(context):
    return [o for o in context.selected_objects if o.type in GEOMETRY and WINDOW not in o]


def pbr_chosen(scene):
    choice = scene.interior_bake_material
    return scene.game_settings.use_shading_nodes if choice == 'SCENE' else choice == 'PBR'


def _bounds(objects):
    pts = [o.matrix_world * Vector(c) for o in objects for c in o.bound_box]
    lo = Vector((min(p[i] for p in pts) for i in range(3)))
    hi = Vector((max(p[i] for p in pts) for i in range(3)))
    return lo, hi


def _render(scene, shown, camera, res, aspect, transparent, shadeless, workdir):
    """RGBA float array of one view with only `shown` (and the lamps) rendered."""
    import numpy as np
    r = scene.render
    vs = scene.view_settings
    render_attrs = ("engine", "resolution_x", "resolution_y", "resolution_percentage", "pixel_aspect_x",
                    "pixel_aspect_y", "alpha_mode", "filepath", "use_border", "use_compositing",
                    "use_sequencer")
    view_attrs = ("view_transform", "look", "exposure", "gamma", "use_curve_mapping")
    saved_r = {a: getattr(r, a) for a in render_attrs}
    saved_v = {a: getattr(vs, a) for a in view_attrs}
    saved_format = (r.image_settings.file_format, r.image_settings.color_mode)
    saved_camera = scene.camera
    hidden = [(o, o.hide_render) for o in scene.objects if o.type in GEOMETRY]
    mats = {s.material for o in shown for s in o.material_slots if s.material} if shadeless else set()
    saved_mats = [(m, m.use_shadeless) for m in mats]
    swaps = []
    handle, path = tempfile.mkstemp(suffix=".png", dir=workdir)
    os.close(handle)
    try:
        for o, _ in hidden:
            o.hide_render = o not in shown
        for m, _ in saved_mats:
            m.use_shadeless = True
        # PBR materials render empty in Blender Internal: classic stand-ins while rendering.
        for o in shown:
            swap = anastacio_impostor_pbr.bake_materials(scene, o)
            swap.__enter__()
            swaps.append(swap)
        r.engine = 'BLENDER_RENDER'
        r.resolution_x = r.resolution_y = res
        r.resolution_percentage = 100
        # A non square room fills the square picture: stretched pixels give a W:H field of view.
        r.pixel_aspect_x = max(aspect, 1.0)
        r.pixel_aspect_y = max(1.0 / aspect, 1.0)
        r.alpha_mode = 'TRANSPARENT' if transparent else 'SKY'
        r.use_border = r.use_compositing = r.use_sequencer = False
        r.image_settings.file_format = 'PNG'
        r.image_settings.color_mode = 'RGBA'
        r.filepath = path
        vs.view_transform = 'Default'
        vs.look = 'None'
        vs.exposure = 0.0
        vs.gamma = 1.0
        vs.use_curve_mapping = False
        scene.camera = camera
        bpy.ops.render.render(write_still=True, scene=scene.name)
        image = bpy.data.images.load(path)
        try:
            return np.array(image.pixels[:], np.float32).reshape(res, res, 4)
        finally:
            bpy.data.images.remove(image)
    finally:
        for swap in reversed(swaps):
            swap.__exit__(None, None, None)
        for m, value in saved_mats:
            m.use_shadeless = value
        for o, value in hidden:
            o.hide_render = value
        for a, value in saved_r.items():
            setattr(r, a, value)
        for a, value in saved_v.items():
            setattr(vs, a, value)
        r.image_settings.file_format, r.image_settings.color_mode = saved_format
        scene.camera = saved_camera
        if os.path.isfile(path):
            os.remove(path)


# Datablocks of a bake carry this property with the part ('ROOM', ...): they are found by it, never by
# name, so a texture or image of the user with the same name is left alone.
MARK = "interior_bake"


def _baked_slots(material):
    """{slot index: part} of the slots a previous bake created in this material."""
    if material is None:
        return {}
    return {i: s.texture[MARK] for i, s in enumerate(material.texture_slots)
            if s and s.texture and MARK in s.texture}


def _image(name, pixels, image):
    """The image of a bake with these pixels; `image` is the one of the previous bake, or None."""
    height, width = pixels.shape[0], pixels.shape[1]
    if image is None or MARK not in image or tuple(image.size) != (width, height):
        image = bpy.data.images.new(name, width, height, alpha=True)
        image[MARK] = True
    image.pixels[:] = pixels.ravel().tolist()
    image.pack(as_png=True)
    image.gl_free()  # a new bake must reach the 3D View
    return image


def _texture(name, image, texture):
    """The texture of a bake showing `image`; `texture` is the one of the previous bake, or None."""
    if texture is None or texture.type != 'IMAGE':
        texture = bpy.data.textures.new(name, 'IMAGE')
    texture.image = image
    texture.extension = 'EXTEND'
    texture[MARK] = ""
    return texture


def _pbr_script(material):
    """The Interior Room node of a PBR window material, or None."""
    if material is None or PBR not in material or not material.node_tree:
        return None
    return next((n for n in material.node_tree.nodes if n.bl_idname == "ShaderNodeGLSLScript"), None)


def _old_images(material):
    """{part: image} of the previous bake in this material, classic or PBR."""
    script = _pbr_script(material)
    if script:
        images = (script.get(key) for key in ["img_room"] + [key for key, _ in PBR_CARDS])
        return {i[MARK]: i for i in images if i and MARK in i}
    return {part: material.texture_slots[i].texture.image for i, part in _baked_slots(material).items()
            if material.texture_slots[i].texture.type == 'IMAGE'}


def _setup_nodes(material, text, baked, depth, backwall):
    """baked: [(part, image, layer depth)], cards from the deepest. A previous bake is only updated, so
    the nodes the user added to the tree stay."""
    script = _pbr_script(material)
    new = script is None
    if new:
        material[PBR] = True
        b = TreeBuilder(material)
        coord = b.add("ShaderNodeTexCoord", -450, 0)
        script = b.add("ShaderNodeGLSLScript", -220, 0)
        script.script = text
    tree = material.node_tree
    tree.interface_update(bpy.context)
    values = {"Depth": depth, "Back Wall": backwall}
    cards = [(image, layer) for part, image, layer in baked if part != 'ROOM']
    script["img_room"] = next(image for part, image, _ in baked if part == 'ROOM')
    for i, (key, socket) in enumerate(PBR_CARDS):
        if i < len(cards):
            script[key], values[socket] = cards[i]
        else:
            values[socket] = 0.0  # no card
    script.update()
    tree.interface_update(bpy.context)
    for name, value in values.items():
        script.inputs[name].default_value = value
    if new:
        emission = b.add("ShaderNodeEmission", 60, 0)  # the light is already in the pictures
        out = b.add("ShaderNodeOutputMaterial", 260, 0)
        b.link(coord.outputs["UV"], script.inputs["UV"])
        b.link(script.outputs["Color"], emission.inputs["Color"])
        b.link(emission.outputs["Emission"], out.inputs["Surface"])
    tree.update_tag()


def _new_window(scene, name, width, height, location):
    """A plane facing front view, one room in its 0..1 UV."""
    me = bpy.data.meshes.new(name)
    x, z = width * 0.5, height * 0.5
    me.from_pydata([(-x, 0, -z), (x, 0, -z), (x, 0, z), (-x, 0, z)], [], [(0, 1, 2, 3)])
    me.update()
    me.uv_textures.new("UVMap")
    for loop, uv in zip(me.uv_layers[0].data, ((0, 0), (1, 0), (1, 1), (0, 1))):
        loop.uv = uv
    ob = bpy.data.objects.new(name, me)
    scene.objects.link(ob)
    ob.location = location
    ob[WINDOW] = True
    return ob


def _setup_slots(material, baked, depth, backwall):
    """baked: [(part, texture, layer depth)] in slot order. Our slots are rebuilt in that order."""
    kept = {}
    for i, part in _baked_slots(material).items():
        if part == 'ROOM':
            slot = material.texture_slots[i]
            for a in KEEP:
                value = getattr(slot, a)
                kept[a] = value if isinstance(value, (str, float)) else tuple(value)
    for i in sorted(_baked_slots(material), reverse=True):
        material.texture_slots.clear(i)
    for part, texture, layer in baked:
        texture[MARK] = part
        slot = material.texture_slots.add()
        slot.texture = texture
        slot.texture_coords = 'INTERIOR'
        slot.interior_layer = layer
        if part == 'ROOM':
            slot.interior_depth = depth
            slot.interior_back_wall = backwall
            for a, value in kept.items():
                setattr(slot, a, value)


class OBJECT_OT_bake_interior_room(Operator):
    """Render the selected 3D room into Interior pictures and make the window that shows them. """ \
        """The room is seen in front view (along +Y)"""
    bl_idname = "object.bake_interior_room"
    bl_label = "Bake Interior Room"
    bl_options = {'REGISTER', 'UNDO'}

    resolution: EnumProperty(
        name="Resolution", description="Size of each baked picture in pixels",
        items=(('256', "256 px", ""), ('512', "512 px", ""), ('1024', "1024 px", ""), ('2048', "2048 px", "")),
        default='512')
    lighting: EnumProperty(
        name="Lighting", description="Light of the baked pictures",
        items=(('AUTO', "Auto", "Scene lamps if there are any, else flat colors"),
               ('LIT', "Scene Lamps", "Render with the lamps of the scene"),
               ('FLAT', "Flat", "Colors and textures without lighting")),
        default='AUTO')
    back_wall: FloatProperty(
        name="Back Wall Size", description="Fraction of the picture covered by the back wall",
        min=0.2, max=0.8, default=0.5)

    @classmethod
    def poll(cls, context):
        return context.mode == 'OBJECT' and any(o.type in GEOMETRY for o in context.selected_objects)

    def invoke(self, context, _event):
        return context.window_manager.invoke_props_dialog(self)

    def execute(self, context):
        scene = context.scene
        pbr = pbr_chosen(scene)
        objects = room_objects(context)
        if not any(o.interior_bake_layer == 'ROOM' for o in objects):
            self.report({'ERROR'}, "Select the objects of the room")
            return {'CANCELLED'}
        window = next((o for o in context.selected_objects if WINDOW in o and o.type == 'MESH'), None)
        material = window.active_material if window else None
        replaced = None
        ours = material is not None and (PBR in material or bool(_baked_slots(material)))
        if ours and (PBR in material) != pbr:
            replaced, material = material, None  # our own window changing between classic and PBR
        text = None
        if pbr:
            if material and PBR not in material:
                self.report({'ERROR'}, "PBR needs a window without a material of yours (remove it)")
                return {'CANCELLED'}
            text = anastacio_box_impostor._impostor_text("interior_room.glsl")
            if text is None:
                self.report({'ERROR'}, "interior_room.glsl not found")
                return {'CANCELLED'}
        elif material and (material.use_nodes or PBR in material):
            self.report({'ERROR'}, "The window material uses nodes; use a material without nodes")
            return {'CANCELLED'}

        previous = {} if pbr else _baked_slots(material)
        parts = {o.interior_bake_layer for o in objects}
        if not pbr and material and sum(s is None for s in material.texture_slots) + len(previous) < len(parts):
            self.report({'ERROR'}, "The window material has no free texture slots")
            return {'CANCELLED'}
        old = {part: material.texture_slots[i].texture for i, part in previous.items()}
        old_images = _old_images(replaced or material) if (replaced or material) else {}

        scene.update()
        lo, hi = _bounds(objects)
        width, height, deep = (max(hi[i] - lo[i], 0.0) for i in (0, 2, 1))
        if min(width, height, deep) < 1e-4:
            self.report({'ERROR'}, "The room has no volume (width X, depth Y, height Z)")
            return {'CANCELLED'}
        res = int(self.resolution)
        shadeless = self.lighting == 'FLAT' or (
            self.lighting == 'AUTO' and not any(o.type == 'LAMP' and not o.hide_render for o in scene.objects))
        workdir = bpy.app.tempdir

        cam_data = bpy.data.cameras.new("_InteriorBake")
        cam = bpy.data.objects.new("_InteriorBake", cam_data)
        scene.objects.link(cam)
        cam.rotation_euler = Euler((1.5707963267948966, 0.0, 0.0))
        cam_data.sensor_fit = 'HORIZONTAL'
        cam_data.sensor_width = 32.0
        center_x, center_z = (lo.x + hi.x) * 0.5, (lo.z + hi.z) * 0.5
        rendered = []
        try:
            for value, suffix in LAYERS:
                part = [o for o in objects if o.interior_bake_layer == value]
                if not part:
                    continue
                if value == 'ROOM':
                    distance = deep * self.back_wall / (1.0 - self.back_wall)
                    cam_data.type = 'PERSP'
                    cam_data.lens = cam_data.sensor_width * distance / width
                    layer = 0.0
                else:
                    distance = deep
                    cam_data.type = 'ORTHO'
                    cam_data.ortho_scale = width
                    centers = [sum(_bounds([o])[i].y for i in (0, 1)) * 0.5 for o in part]
                    layer = min(max((sum(centers) / len(centers) - lo.y) / deep, 0.01), 0.99)
                cam.location = (center_x, lo.y - distance, center_z)
                # The room starts at the opening: nothing between it and the camera is drawn.
                cam_data.clip_start = distance * 0.999
                cam_data.clip_end = distance + deep * 1.01
                scene.update()
                pixels = _render(scene, part, cam, res, width / height, value != 'ROOM', shadeless, workdir)
                rendered.append((value, suffix, pixels, layer))
        finally:
            scene.objects.unlink(cam)
            bpy.data.objects.remove(cam)
            bpy.data.cameras.remove(cam_data)

        baked = []
        for value, suffix, pixels, layer in rendered:
            image = _image((window.name if window else "Interior_window") + suffix, pixels, old_images.get(value))
            image[MARK] = value
            baked.append((value, image, layer))

        if window is None:
            # Beside the room, on the plane of its opening.
            window = _new_window(scene, "Interior_window", width, height,
                                 (hi.x + width * 0.75, lo.y, center_z))
        if material is None:
            material = bpy.data.materials.new(window.name)
            material.use_shadeless = True  # the light is already in the pictures
            if window.material_slots:
                window.active_material = material
            else:
                window.data.materials.append(material)
        # Slot order is the paint order: the room, then the cards from the deepest to the nearest.
        baked.sort(key=lambda b: (b[0] != 'ROOM', -b[2]))
        if material.users > 1:
            self.report({'WARNING'}, "The window material is used elsewhere too: it changes there as well")
        room_depth = min(max(deep / height, 0.01), 20.0)
        if pbr:
            _setup_nodes(material, text, baked, room_depth, self.back_wall)
            if not scene.game_settings.use_shading_nodes:
                scene.game_settings.use_shading_nodes = True
                self.report({'WARNING'}, "PBR as Scene Default was turned on for the scene")
        else:
            textures = [(part, _texture(image.name, image, old.get(part)), layer)
                        for part, image, layer in baked]
            _setup_slots(material, textures, room_depth, self.back_wall)
        for o in context.selected_objects:
            o.select = False
        window.select = True
        scene.objects.active = window
        self.report({'INFO'}, "Interior Room: '%s' ready (%s), %d picture(s), %d px, room %.2f x %.2f x %.2f" % (
            window.name, "PBR" if pbr else "Classic", len(baked), res, width, height, deep))
        return {'FINISHED'}


def register_props():
    bpy.types.Object.interior_bake_layer = EnumProperty(
        name="Interior Layer", description="Where this object goes when baking an interior room",
        items=(('ROOM', "Room", "Walls, floor, ceiling and what is painted on them"),
               ('MIDDLE', "Furniture", "Card inside the room, with its own parallax"),
               ('FRONT', "Curtain", "Card near the window, in front of the furniture")),
        default='ROOM')
    bpy.types.Scene.interior_bake_material = EnumProperty(
        name="Material", description="Kind of material of the window",
        items=(('SCENE', "Same as Scene", "PBR if the scene uses PBR as Scene Default, else classic"),
               ('CLASSIC', "Classic", "Texture slots with the Interior coordinate"),
               ('PBR', "PBR", "Node material (turns PBR as Scene Default on)")),
        default='SCENE')


def unregister_props():
    del bpy.types.Object.interior_bake_layer
    del bpy.types.Scene.interior_bake_material


classes = (OBJECT_OT_bake_interior_room,)
