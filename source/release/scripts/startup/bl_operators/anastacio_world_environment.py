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

# "Use in Game" of the environment preview of the 3D View: writes the chosen environment (HDRI or
# game background) into the World of the scene, so the game shows it as background, reflection and
# ambient light, with the rotation, strength and blur of the preview.

import os
import bpy
from bpy.types import Operator
from bpy.props import BoolProperty, StringProperty


def environment_image_path(identifier, view=None):
    if identifier == 'CUSTOM':
        path = bpy.path.abspath(view.environment_image) if view else ""
        return path if os.path.isfile(path) else None
    folder = os.path.join(bpy.utils.resource_path('LOCAL'), "datafiles", "studiolights")
    for ext in (".exr", ".jpg"):
        path = os.path.join(folder, identifier.lower() + ext)
        if os.path.isfile(path):
            return path
    return None


def is_srgb_file(path):
    return not path.lower().endswith((".exr", ".hdr"))


def environment_slot(world):
    """The texture slot of the world that holds the image environment, or None."""
    for slot in world.texture_slots:
        if slot is not None and slot.texture is not None and slot.texture_coords == 'EQUIRECT':
            return slot
    return None


def apply_environment(context, path, rotation=None, strength=None, blur=None):
    """Writes the panorama at `path` into the World of the scene (created when missing): background,
    reflection and ambient light. None keeps the value the World has now. Returns the world."""
    scene = context.scene
    world = scene.world
    if world is None:
        world = bpy.data.worlds.new("World")
        scene.world = world

    image = bpy.data.images.load(path, check_existing=True)
    if not image.packed_file:
        image.pack()

    slot = environment_slot(world)
    if slot is None:
        slot = world.texture_slots.add()
    texture = slot.texture
    if texture is None or texture.type != 'IMAGE':
        texture = bpy.data.textures.new("Environment " + os.path.splitext(os.path.basename(path))[0].title(), 'IMAGE')
        slot.texture = texture
    texture.image = image
    slot.texture_coords = 'EQUIRECT'
    slot.use_map_horizon = True
    slot.use_map_blend = False
    slot.use_map_zenith_up = False
    slot.use_map_zenith_down = False
    if blur is not None:
        slot.lod_bias = blur

    world.use_sky_paper = False
    world.use_sky_blend = False
    world.use_sky_real = True
    world.use_sky_atmospheric = False  # the atmospheric sky would paint over the image
    world.use_nodes = False
    world.light_settings.use_environment_light = True
    world.light_settings.environment_color = 'SKY_TEXTURE'
    if rotation is not None:
        world.environment_rotation = rotation
    if strength is not None:
        world.environment_strength = strength
    world.horizon_color = average_color(path, is_srgb_file(path))
    # a 3D View still previewing another HDRI would hide this one
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type == 'VIEW_3D':
                area.spaces.active.environment_preview = 'SCENE'
    return world


def average_color(path, srgb):
    """Mean color (linear) of the image, from a 32x16 copy: the flat ambient of materials without nodes."""
    small = bpy.data.images.load(path, check_existing=False)
    try:
        small.scale(32, 16)
        pixels = small.pixels[:]
        channels = small.channels
        count = len(pixels) // channels
        mean = [sum(pixels[c::channels]) / count for c in range(3)]
    finally:
        bpy.data.images.remove(small)
    if srgb:
        mean = [max(v, 0.0) ** 2.2 for v in mean]
    return mean


class WORLD_OT_use_environment_preview(Operator):
    """Write the environment of the 3D View preview into the World of the scene (the game shows it)"""
    bl_idname = "world.use_environment_preview"
    bl_label = "Use in Game"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        view = context.space_data
        return (view is not None and view.type == 'VIEW_3D' and context.scene is not None
                and view.environment_preview != 'SCENE')

    def execute(self, context):
        view = context.space_data
        identifier = view.environment_preview
        path = environment_image_path(identifier, view)
        if path is None:
            self.report({'ERROR'}, "Environment image not found")
            return {'CANCELLED'}
        world = apply_environment(context, path, view.environment_rotation, view.environment_strength,
                                  view.environment_blur * 8.0)
        # the game has no use for the preview: show the result in the scene at once
        view.environment_preview = 'SCENE'
        self.report({'INFO'}, "World '%s' now uses the environment %s" % (world.name, identifier.title()))
        return {'FINISHED'}


class WORLD_OT_environment_apply(Operator):
    """Use this environment as the background, reflection and ambient light of the World"""
    bl_idname = "world.environment_apply"
    bl_label = "Apply Environment"
    bl_options = {'REGISTER', 'UNDO'}

    identifier = StringProperty(options={'HIDDEN'})

    @classmethod
    def poll(cls, context):
        return context.scene is not None

    def execute(self, context):
        path = environment_image_path(self.identifier)
        if path is None:
            self.report({'ERROR'}, "Environment image not found")
            return {'CANCELLED'}
        apply_environment(context, path)
        return {'FINISHED'}


class WORLD_OT_environment_from_file(Operator):
    """Use a panorama image (equirectangular, 2:1) as the environment of the World"""
    bl_idname = "world.environment_from_file"
    bl_label = "Load Image"
    bl_options = {'REGISTER', 'UNDO'}

    filepath = StringProperty(subtype='FILE_PATH')
    filter_image = BoolProperty(default=True, options={'HIDDEN'})
    filter_folder = BoolProperty(default=True, options={'HIDDEN'})

    @classmethod
    def poll(cls, context):
        return context.scene is not None

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        path = bpy.path.abspath(self.filepath)
        if not os.path.isfile(path):
            self.report({'ERROR'}, "Image not found")
            return {'CANCELLED'}
        apply_environment(context, path)
        return {'FINISHED'}


class WORLD_OT_environment_remove(Operator):
    """Remove the image environment from the World (the sky and colors of the World come back)"""
    bl_idname = "world.environment_remove"
    bl_label = "Remove Image"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        world = context.scene.world if context.scene else None
        return world is not None and environment_slot(world) is not None

    def execute(self, context):
        world = context.scene.world
        for index, candidate in enumerate(world.texture_slots):
            if candidate is not None and candidate.texture is not None and candidate.texture_coords == 'EQUIRECT':
                world.texture_slots.clear(index)
                break
        world.light_settings.environment_color = 'PLAIN'
        return {'FINISHED'}


class VIEW3D_OT_environment_image_load(Operator):
    """Pick a panorama image (equirectangular, 2:1) from the computer as the environment of the 3D View"""
    bl_idname = "view3d.environment_image_load"
    bl_label = "Load Image"

    filepath = StringProperty(subtype='FILE_PATH')
    filter_image = BoolProperty(default=True, options={'HIDDEN'})
    filter_folder = BoolProperty(default=True, options={'HIDDEN'})

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        path = bpy.path.abspath(self.filepath)
        if not os.path.isfile(path):
            self.report({'ERROR'}, "Image not found")
            return {'CANCELLED'}
        # the file browser takes the context: use the 3D View in focus or, if none, all of the screen
        space = context.space_data
        if space is not None and space.type == 'VIEW_3D':
            views = [space]
        else:
            views = [s for a in context.screen.areas if a.type == 'VIEW_3D' for s in a.spaces
                     if s.type == 'VIEW_3D']
        if not views:
            self.report({'ERROR'}, "No 3D View to apply the image")
            return {'CANCELLED'}
        for view in views:
            view.environment_image = path
        return {'FINISHED'}


classes = (
    VIEW3D_OT_environment_image_load,
    WORLD_OT_use_environment_preview,
    WORLD_OT_environment_apply,
    WORLD_OT_environment_from_file,
    WORLD_OT_environment_remove,
)


def register():
    for cls in classes:
        bpy.utils.register_class(cls)


def unregister():
    for cls in classes:
        bpy.utils.unregister_class(cls)
