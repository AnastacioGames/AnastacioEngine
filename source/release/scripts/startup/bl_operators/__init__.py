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

# support reloading sub-modules
from __future__ import annotations

if "bpy" in locals():
    from importlib import reload
    _modules_loaded[:] = [reload(val) for val in _modules_loaded]
    del reload

_modules = [
    "add_mesh_torus",
    "anim",
    "camera",
    "clip",
    "console",
    "file",
    "image",
    "anastacio_cook",
    "anastacio_motion_record",
    "anastacio_prepare_textures",
    "anastacio_performance_report",
    "anastacio_prepare_audio",
    "anastacio_sound_record",
    "anastacio_scene_doctor",
    "anastacio_lod_auto",
    "anastacio_box_impostor",
    "anastacio_interior_bake",
    "anastacio_fuse_character",
    "anastacio_hlod",
    "anastacio_collision_proxy",
    "anastacio_explosive",
    "anastacio_grass",
    "anastacio_water",
    "anastacio_lightmap",
    "anastacio_ssgi",
    "anastacio_text_atlas",
    "anastacio_world_environment",
    "anastacio_palette_atlas",
    "anastacio_locale",
    "anastacio_material_recipes",
    "anastacio_screencast",
    "anastacio_track",
    "anastacio_transition_preview",
    "logic_to_python",
    "logic_presets",
    "mask",
    "mesh",
    "node",
    "node_effects",
    "node_files",
    "node_meshmap",
    "object_align",
    "object",
    "object_randomize_transform",
    "object_quick_effects",
    "presets",
    "rigidbody",
    "screen_play_rendered_anim",
    "sequencer",
    "sequencer_color",
    "sequencer_effects",
    "sequencer_anim",
    "sequencer_audio_fx",
    "sequencer_panel",
    "sequencer_transition",
    "sequencer_fade",
    "sequencer_float",
    "sequencer_flow",
    "sequencer_media",
    "sequencer_library",
    "sequencer_preview",
    "sequencer_text",
    "sequencer_shapes",
    "uvcalc_follow_active",
    "uvcalc_lightmap",
    "uvcalc_smart_project",
    "vertexpaint_dirt",
    "view3d",
    "wm",
]

import bpy

if bpy.app.build_options.freestyle:
    _modules.append("freestyle")

# One by one: a module that fails to import (missing dependency, typo) must not take the others with it.
_modules_loaded = []
for _name in _modules:
    try:
        __import__(name=__name__, fromlist=[_name])
        _modules_loaded.append(globals()[_name])
    except Exception:
        import traceback
        print("%s: module %r was not loaded:" % (__name__, _name))
        traceback.print_exc()
del _name


def register():
    from bpy.utils import register_class
    for mod in _modules_loaded:
        for cls in mod.classes:
            register_class(cls)
        if hasattr(mod, "register_extra"):
            mod.register_extra()
        # properties that need the classes above (e.g. a PointerProperty to a PropertyGroup)
        if hasattr(mod, "register_props"):
            mod.register_props()


def unregister():
    from bpy.utils import unregister_class
    for mod in reversed(_modules_loaded):
        if hasattr(mod, "unregister_extra"):
            mod.unregister_extra()
        if hasattr(mod, "unregister_props"):
            mod.unregister_props()
        for cls in reversed(mod.classes):
            if getattr(cls, "is_registered", False):
                unregister_class(cls)
