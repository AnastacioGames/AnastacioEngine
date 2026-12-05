# Bakes a modeled 3D room into the textures of the "Interior" texture coordinate (interior mapping).
#
# Select the room objects, then the window object (active). The room is seen along world +Y (the
# front view): the opening is the front of the selection's bounding box, X is its width, Z its
# height, Y its depth. Rendered with Blender Internal:
#   room:    perspective camera at distance c = depth * b / (1 - b) from the opening, so the back wall
#            covers the fraction b of the picture (the projection mtex_interior expects)
#   layers:  orthographic front views (the shader places the card in perspective), transparent around
# and set up as texture slots of the window's material, room first, then furniture, then curtain.

import os
import tempfile

import bpy
from bpy.props import EnumProperty, FloatProperty
from bpy.types import Operator
from mathutils import Euler, Vector

from . import anastacio_box_impostor, anastacio_impostor_pbr

GEOMETRY = {'MESH', 'CURVE', 'SURFACE', 'FONT', 'META'}
# object property value, suffix of the new texture names
LAYERS = (('ROOM', "_room"), ('MIDDLE', "_room_middle"), ('FRONT', "_room_front"))
# room slot settings kept by a new bake
KEEP = ("scale", "offset", "uv_layer", "interior_dark_rooms", "interior_random_mirror")


def room_objects(context):
    window = context.object
    return [o for o in context.selected_objects if o != window and o.type in GEOMETRY]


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


def _texture(name, pixels, texture):
    """The texture of a bake with these pixels; `texture` is the one of the previous bake, or None."""
    height, width = pixels.shape[0], pixels.shape[1]
    if texture is None or texture.type != 'IMAGE':
        texture = bpy.data.textures.new(name, 'IMAGE')
    image = texture.image
    if image is None or MARK not in image or tuple(image.size) != (width, height):
        image = bpy.data.images.new(name, width, height, alpha=True)
        image[MARK] = True
    image.pixels[:] = pixels.ravel().tolist()
    image.pack(as_png=True)
    image.gl_free()  # a new bake must reach the 3D View
    texture.image = image
    texture.extension = 'EXTEND'
    texture[MARK] = ""
    return texture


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
    """Render the selected 3D room into the Interior textures of the active object (the window). """ \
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
        ob = context.object
        return ob is not None and ob.type == 'MESH' and context.mode == 'OBJECT'

    def invoke(self, context, _event):
        return context.window_manager.invoke_props_dialog(self)

    def execute(self, context):
        scene = context.scene
        window = context.object
        objects = room_objects(context)
        if not any(o.interior_bake_layer == 'ROOM' for o in objects):
            self.report({'ERROR'}, "Select the room objects, then the window object last")
            return {'CANCELLED'}
        if not window.data.uv_textures:
            self.report({'ERROR'}, "'%s' is the window (active object) and has no UV map. "
                        "Select the room, then the window last" % window.name)
            return {'CANCELLED'}
        material = window.active_material
        if material and material.use_nodes:
            self.report({'ERROR'}, "The window material uses nodes; use a material without nodes")
            return {'CANCELLED'}

        previous = _baked_slots(material)
        parts = {o.interior_bake_layer for o in objects}
        if material and sum(s is None for s in material.texture_slots) + len(previous) < len(parts):
            self.report({'ERROR'}, "The window material has no free texture slots")
            return {'CANCELLED'}
        old = {part: material.texture_slots[i].texture for i, part in previous.items()}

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
        baked = []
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
                baked.append((value, _texture(window.name + suffix, pixels, old.get(value)), layer))
        finally:
            scene.objects.unlink(cam)
            bpy.data.objects.remove(cam)
            bpy.data.cameras.remove(cam_data)

        if material is None:
            material = bpy.data.materials.new(window.name + "_window")
            material.use_shadeless = True  # the light is already in the pictures
            if window.material_slots:
                window.active_material = material
            else:
                window.data.materials.append(material)
        # Slot order is the paint order: the room, then the cards from the deepest to the nearest.
        baked.sort(key=lambda b: (b[0] != 'ROOM', -b[2]))
        if material.users > 1:
            self.report({'WARNING'}, "The window material is used elsewhere too: it changes there as well")
        _setup_slots(material, baked, min(max(deep / height, 0.01), 20.0), self.back_wall)
        self.report({'INFO'}, "Interior Room: %d texture(s), %d px, room %.2f x %.2f x %.2f" % (
            len(baked), res, width, height, deep))
        return {'FINISHED'}


def register_props():
    bpy.types.Object.interior_bake_layer = EnumProperty(
        name="Interior Layer", description="Where this object goes when baking an interior room",
        items=(('ROOM', "Room", "Walls, floor, ceiling and what is painted on them"),
               ('MIDDLE', "Furniture", "Card inside the room, with its own parallax"),
               ('FRONT', "Curtain", "Card near the window, in front of the furniture")),
        default='ROOM')


def unregister_props():
    del bpy.types.Object.interior_bake_layer


classes = (OBJECT_OT_bake_interior_room,)
