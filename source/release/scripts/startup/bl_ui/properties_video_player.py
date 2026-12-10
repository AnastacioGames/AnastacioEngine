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

# Painel Video Player da aba Object (categoria Game): liga o componente anastacio_video.VideoPlayer no objeto
# e edita os campos dele. Os valores ficam nas propriedades do proprio componente, que o jogo le no start().

import bpy
from bpy.types import Operator, Panel

MODULE = "anastacio_video"
COMPONENT = "VideoPlayer"


def video_component(ob):
    if ob is None:
        return None
    return next((c for c in ob.game.components if c.module == MODULE and c.name == COMPONENT), None)


def copy_videos(game_dir, report=None):
    """Copia para game_dir/videos os videos dos Video Players que ficariam fora do jogo exportado.

    game_dir e a pasta que o jogo enxerga como "//" (data/ no RangeArmor, a pasta do executavel no
    Save As Runtime). Video que ja esta dentro dela vai junto e nao e copiado. O runtime procura em
    //videos/ pelo nome do arquivo quando o caminho escrito nao existe. Devolve quantos copiou."""
    import os
    import shutil

    game_dir = os.path.normcase(os.path.abspath(game_dir))
    dest_dir = os.path.join(game_dir, "videos")
    copied = {}
    for ob in bpy.data.objects:
        component = video_component(ob)
        if component is None or "File" not in component.properties:
            continue
        value = component.properties["File"].value
        if not value:
            continue
        src = os.path.normcase(os.path.abspath(bpy.path.abspath(value, library=ob.library)))
        if not os.path.isfile(src):
            if report:
                report({'WARNING'}, "Video Player of %s: file not found: %s" % (ob.name, value))
            continue
        files = [src]
        subs = component.properties["Subtitles"].value if "Subtitles" in component.properties else ""
        if subs:
            subs = os.path.normcase(os.path.abspath(bpy.path.abspath(subs, library=ob.library)))
            if os.path.isfile(subs):
                files.append(subs)
            elif report:
                report({'WARNING'}, "Video Player of %s: subtitles not found: %s" % (ob.name, subs))
        elif os.path.isfile(os.path.splitext(src)[0] + ".srt"):
            files.append(os.path.splitext(src)[0] + ".srt")
        for src in files:
            _copy_into(src, game_dir, dest_dir, copied, report)
    return len(copied)


def _copy_into(src, game_dir, dest_dir, copied, report):
    """Copia src para dest_dir, a nao ser que ja esteja dentro de game_dir."""
    import os
    import shutil
    try:
        inside = os.path.commonpath([src, game_dir]) == game_dir
    except ValueError:  # outra unidade no Windows
        inside = False
    if inside:
        return
    name = os.path.basename(src)
    if copied.get(name.lower(), src) != src:
        if report:
            report({'WARNING'}, "Two different files are named %s; only one goes in the game" % name)
        return
    dest = os.path.join(dest_dir, name)
    if name.lower() not in copied:
        os.makedirs(dest_dir, exist_ok=True)
        if (not os.path.isfile(dest) or os.path.getsize(dest) != os.path.getsize(src) or
                os.path.getmtime(dest) < os.path.getmtime(src)):
            shutil.copy2(src, dest)
        copied[name.lower()] = src


def video_texture_slot(mat):
    """Slot de textura de imagem que o video substitui no jogo (o primeiro do material)."""
    if mat is None:
        return None
    return next((ts for ts in mat.texture_slots if ts and ts.texture and ts.texture.type == 'IMAGE'), None)


def ensure_video_texture(mat):
    """Garante uma textura de imagem no material, que e onde o video aparece no jogo."""
    if video_texture_slot(mat) is not None:
        return
    img = bpy.data.images.get("Video Placeholder") or bpy.data.images.new("Video Placeholder", 16, 16)
    tex = bpy.data.textures.new("Video", 'IMAGE')
    tex.image = img
    slot = mat.texture_slots.add()
    slot.texture = tex
    slot.texture_coords = 'UV'


def create_video_material(ob):
    """Material novo, sem sombra e com a textura do video, aplicado no objeto."""
    mat = bpy.data.materials.new("Video " + ob.name)
    mat.use_shadeless = True
    ensure_video_texture(mat)
    if ob.type == 'MESH':
        if not ob.data.uv_textures:
            ob.data.uv_textures.new()
        if ob.data.materials:
            ob.data.materials[ob.active_material_index] = mat
        else:
            ob.data.materials.append(mat)
    return mat


def _override(context, ob):
    override = context.copy()
    override.update(object=ob, active_object=ob)
    return override


class OBJECT_OT_video_player_add(Operator):
    """Play a video on this object's material or as a fullscreen cutscene"""
    bl_idname = "object.video_player_add"
    bl_label = "Add Video Player"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        return context.object is not None and video_component(context.object) is None

    def execute(self, context):
        ob = context.object
        result = bpy.ops.logic.python_component_register(_override(context, ob),
                                                         component_name=MODULE + "." + COMPONENT)
        if 'FINISHED' not in result or video_component(ob) is None:
            self.report({'ERROR'}, "Could not add the Video Player component")
            return {'CANCELLED'}
        # Objeto com material comeca na tela dele; sem material, como cutscene em tela cheia.
        props = video_component(ob).properties
        props["Fade Out"].value = 0.5
        if ob.active_material:
            props["Material"].value = ob.active_material.name
        else:
            props["Fullscreen"].value = True
        return {'FINISHED'}


class OBJECT_OT_video_player_remove(Operator):
    """Remove the Video Player from this object"""
    bl_idname = "object.video_player_remove"
    bl_label = "Remove Video Player"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        return video_component(context.object) is not None

    def execute(self, context):
        ob = context.object
        index = list(ob.game.components).index(video_component(ob))
        bpy.ops.logic.python_component_remove(_override(context, ob), index=index)
        return {'FINISHED'}


class OBJECT_OT_video_player_split_fade(Operator):
    """Use one value for the fade in and another for the fade out"""
    bl_idname = "object.video_player_split_fade"
    bl_label = "Split Fade In/Out"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        ob = context.object
        component = video_component(ob)
        # reload needs an editable object (not linked from a library)
        return component is not None and ob.library is None and "Fade Out" not in component.properties

    def execute(self, context):
        ob = context.object
        component = video_component(ob)
        fade = component.properties["Fade"].value
        index = list(ob.game.components).index(component)
        result = bpy.ops.logic.python_component_reload(_override(context, ob), index=index)
        props = video_component(ob).properties
        if 'FINISHED' not in result or "Fade Out" not in props:
            self.report({'ERROR'}, "Could not reload the Video Player component")
            return {'CANCELLED'}
        props["Fade Out"].value = fade
        return {'FINISHED'}


class OBJECT_OT_video_player_mode(Operator):
    """Where the video plays"""
    bl_idname = "object.video_player_mode"
    bl_label = "Video Player Mode"
    bl_options = {'REGISTER', 'UNDO'}

    mode = bpy.props.EnumProperty(items=(
        ('FULLSCREEN', "Fullscreen Cutscene", "Draw the video over the whole screen, no material or camera needed"),
        ('MATERIAL', "On Material", "Play the video on a material of this object; creates one with an image "
                                   "texture when the object has none ready"),
    ))

    @classmethod
    def poll(cls, context):
        return video_component(context.object) is not None

    def execute(self, context):
        ob = context.object
        props = video_component(ob).properties
        if self.mode == 'FULLSCREEN':
            props["Fullscreen"].value = True
            return {'FINISHED'}
        props["Fullscreen"].value = False
        if ob.type != 'MESH':
            return {'FINISHED'}
        name = props["Material"].value
        mat = bpy.data.materials.get(name) if name else ob.active_material
        if mat is None or mat.name not in ob.data.materials:
            mat = create_video_material(ob)
            self.report({'INFO'}, "Created material %s for the video" % mat.name)
        props["Material"].value = mat.name
        return {'FINISHED'}


SRT_EXAMPLE = """1
00:00:00,500 --> 00:00:03,000
First subtitle: from 0.5 s to 3 s

2
00:00:03,500 --> 00:00:06,000
Two lines in one subtitle:
the second line goes below

3
00:00:06,500 --> 00:00:09,000
<i>Tags like italics are ignored</i>
"""


class OBJECT_OT_video_player_subtitles_example(Operator):
    """Create a .srt next to the video with example subtitles and open it in the Text Editor"""
    bl_idname = "object.video_player_subtitles_example"
    bl_label = "Create Example"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        component = video_component(context.object)
        return component is not None and bool(component.properties["File"].value)

    def execute(self, context):
        import os
        ob = context.object
        props = video_component(ob).properties
        video = bpy.path.abspath(props["File"].value)
        path = os.path.splitext(video)[0] + ".srt"
        if os.path.isfile(path):
            self.report({'INFO'}, "%s already exists, opened it" % os.path.basename(path))
        else:
            try:
                with open(path, "w", encoding="utf-8") as handle:
                    handle.write(SRT_EXAMPLE)
            except OSError as exc:
                self.report({'ERROR'}, "Could not write %s: %s" % (path, exc))
                return {'CANCELLED'}
            self.report({'INFO'}, "Created %s" % os.path.basename(path))
        stored = path
        if bpy.data.is_saved:
            try:
                stored = bpy.path.relpath(path)
            except ValueError:  # outra unidade no Windows
                pass
        props["Subtitles"].value = stored
        # abre no Text Editor; Alt+S la salva de volta no .srt
        text = next((t for t in bpy.data.texts if t.filepath and
                     os.path.normcase(bpy.path.abspath(t.filepath)) == os.path.normcase(path)), None)
        if text is None:
            text = bpy.data.texts.load(path)
        for area in context.screen.areas:
            if area.type == 'TEXT_EDITOR':
                area.spaces.active.text = text
                break
        return {'FINISHED'}


class OBJECT_OT_video_player_texture(Operator):
    """Add an image texture to the material so the video has where to play"""
    bl_idname = "object.video_player_texture"
    bl_label = "Add Video Texture"
    bl_options = {'REGISTER', 'UNDO'}

    material = bpy.props.StringProperty()

    def execute(self, context):
        mat = bpy.data.materials.get(self.material)
        if mat is None:
            return {'CANCELLED'}
        ensure_video_texture(mat)
        ob = context.object
        if ob is not None and ob.type == 'MESH' and not ob.data.uv_textures:
            ob.data.uv_textures.new()   # the video texture is mapped by UV
        return {'FINISHED'}


class OBJECT_OT_video_player_file(Operator):
    """Choose the video file"""
    bl_idname = "object.video_player_file"
    bl_label = "Choose Video"
    bl_options = {'REGISTER', 'UNDO'}

    filepath: bpy.props.StringProperty(subtype='FILE_PATH')
    field: bpy.props.StringProperty(default="File", options={'HIDDEN'})
    filter_glob: bpy.props.StringProperty(default="", options={'HIDDEN'})
    filter_movie: bpy.props.BoolProperty(default=True, options={'HIDDEN'})
    filter_folder: bpy.props.BoolProperty(default=True, options={'HIDDEN'})
    relative_path: bpy.props.BoolProperty(name="Relative Path", default=True,
                                          description="Store the path relative to the .range file")

    @classmethod
    def poll(cls, context):
        return video_component(context.object) is not None

    def invoke(self, context, event):
        if self.field == "Subtitles":
            self.filter_movie = False
            self.filter_glob = "*.srt"
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        path = self.filepath
        if self.relative_path and bpy.data.is_saved:
            try:
                path = bpy.path.relpath(path)
            except ValueError:  # outra unidade no Windows
                pass
        video_component(context.object).properties[self.field].value = path
        return {'FINISHED'}


class OBJECT_PT_video_player(Panel):
    bl_label = "Video Player"
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "object"
    COMPAT_ENGINES = {'BLENDER_GAME'}

    @classmethod
    def poll(cls, context):
        return (context.object is not None and
                context.scene.render.engine in cls.COMPAT_ENGINES and
                context.window_manager.ae_object_panel_category == 'GAME')

    def draw(self, context):
        layout = self.layout
        ob = context.object
        component = video_component(ob)
        if component is None:
            layout.operator("object.video_player_add", icon='FILE_MOVIE')
            return

        draw_video_player(layout, ob, component)
        layout.operator("object.video_player_remove", icon='X')


def draw_video_player(layout, ob, component):
    """Video Player fields; also the draw_ui of the component box (anastacio_video)."""
    props = component.properties
    missing = [name for name in ("File", "Fullscreen", "Material") if name not in props]
    if missing:
        layout.label(text="Component out of date, add it again", icon='ERROR')
        return

    def field(col, name, text=None):
        if name in props:
            col.prop(props[name], "value", text=text if text is not None else name)

    fullscreen = props["Fullscreen"].value

    box = layout.box()
    box.label(text="Video:", icon='FILE_MOVIE')
    row = box.row(align=True)
    row.prop(props["File"], "value", text="File")
    row.operator("object.video_player_file", text="", icon='FILESEL')
    row = box.row(align=True)
    row.operator("object.video_player_mode", text="Fullscreen Cutscene", icon='FULLSCREEN_ENTER',
                 depress=fullscreen).mode = 'FULLSCREEN'
    sub = row.row(align=True)
    sub.enabled = ob.type == 'MESH'
    sub.operator("object.video_player_mode", text="On Material", icon='MATERIAL',
                 depress=not fullscreen).mode = 'MATERIAL'
    if not fullscreen:
        if ob.type == 'MESH':
            box.prop_search(props["Material"], "value", ob.data, "materials", text="Material")
            name = props["Material"].value
            mat = bpy.data.materials.get(name) if name else ob.active_material
            if mat is None:
                box.label(text="The object needs a material to show the video", icon='ERROR')
            elif video_texture_slot(mat) is None or not ob.data.uv_textures:
                row = box.row()
                text = ("Material has no image texture" if video_texture_slot(mat) is None
                        else "Mesh has no UV map")
                row.label(text=text, icon='ERROR')
                row.operator("object.video_player_texture", icon='TEXTURE').material = mat.name
        else:
            field(box, "Material")

    box = layout.box()
    split = box.split()
    col = split.column()
    col.label(text="Playback:", icon='PLAY')
    field(col, "Autoplay")
    field(col, "Loop")
    field(col, "Speed")

    col = split.column()
    col.label(text="Sound:", icon='SOUND')
    field(col, "Play Sound")
    sub = col.column()
    sub.active = "Play Sound" in props and props["Play Sound"].value
    field(sub, "Volume")
    if not fullscreen:
        field(sub, "3D Sound")

    if fullscreen:
        box = layout.box()
        split = box.split()
        col = split.column()
        col.label(text="Cutscene:", icon='CAMERA_DATA')
        field(col, "Pause Scene")
        field(col, "Fill Screen")
        if "Fade Out" in props:
            field(col, "Fade", text="Fade In")
            field(col, "Fade Out", text="Fade Out" if props["Fade Out"].value >= 0.0 else "Fade Out (= In)")
        else:
            field(col, "Fade")
            col.operator("object.video_player_split_fade")
        col = split.column()
        col.label(text="Skip:", icon='FF')
        field(col, "Skippable")
        sub = col.column()
        sub.active = "Skippable" in props and props["Skippable"].value
        field(sub, "Skip Key", text="Key")

    if "Subtitles" in props:
        box = layout.box()
        box.label(text="Subtitles:", icon='FONT_DATA')
        row = box.row(align=True)
        row.prop(props["Subtitles"], "value", text="File")
        op = row.operator("object.video_player_file", text="", icon='FILESEL')
        op.field = "Subtitles"
        row = box.row()
        field(row, "Subtitle Size", text="Size")
        row.operator("object.video_player_subtitles_example", icon='TEXT')
        if not props["Subtitles"].value:
            box.label(text="Empty: uses a .srt with the video's name, if there is one", icon='INFO')


classes = (
    OBJECT_OT_video_player_add,
    OBJECT_OT_video_player_remove,
    OBJECT_OT_video_player_split_fade,
    OBJECT_OT_video_player_mode,
    OBJECT_OT_video_player_subtitles_example,
    OBJECT_OT_video_player_texture,
    OBJECT_OT_video_player_file,
    OBJECT_PT_video_player,
)

if __name__ == "__main__":  # only for live edit.
    from bpy.utils import register_class
    for cls in classes:
        register_class(cls)
