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
# ##### END GPL LICENSE BLOCK #####

# <pep8 compliant>

# Navegador de midia do video: o navegador de arquivos mostrando imagens, videos e audios com miniatura
# (o cabecalho fica em bl_ui/space_filebrowser.py).

import os

import bpy
from bpy.app.translations import pgettext_iface as iface_
from bpy.types import Operator, OperatorFileListElement
from bpy.props import BoolProperty, CollectionProperty, EnumProperty, IntProperty

from .sequencer_flow import IMAGE_EXT, _fps, _free_channel, _natural

IMAGE_SECONDS = 3.0


class SequencerMediaFilter(Operator):
    """Show the images, videos and sounds of the folder, with thumbnails"""

    bl_idname = "sequencer.media_filter"
    bl_label = "Media Browser"
    bl_options = {'INTERNAL'}

    kind: EnumProperty(items=(('ALL', "All", ""), ('IMAGE', "Images", ""),
                              ('MOVIE', "Videos", ""), ('SOUND', "Audio", "")))

    @classmethod
    def poll(cls, context):
        space = context.space_data
        return space is not None and space.type == 'FILE_BROWSER' and space.active_operator is None

    def execute(self, context):
        space = context.space_data
        if space.browse_mode != 'FILES':
            space.browse_mode = 'FILES'
        params = space.params
        if params is None:
            return {'CANCELLED'}
        params.use_filter = True
        params.use_filter_folder = True
        for name in ("blender", "backup", "script", "font", "text", "blendid"):
            setattr(params, "use_filter_" + name, False)
        params.use_filter_image = self.kind in {'ALL', 'IMAGE'}
        params.use_filter_movie = self.kind in {'ALL', 'MOVIE'}
        params.use_filter_sound = self.kind in {'ALL', 'SOUND'}
        params.display_type = 'THUMBNAIL'
        context.area.tag_redraw()
        return {'FINISHED'}


class SequencerMediaProjectFolder(Operator):
    """Go to the folder of the open file"""

    bl_idname = "sequencer.media_project_folder"
    bl_label = "Project Folder"
    bl_options = {'INTERNAL'}

    @classmethod
    def poll(cls, context):
        space = context.space_data
        return bool(bpy.data.filepath) and space is not None and space.type == 'FILE_BROWSER'

    def execute(self, context):
        context.space_data.params.directory = os.path.dirname(bpy.data.filepath) + os.sep
        return {'FINISHED'}


def _image_ok(path):
    # new_image aceita qualquer arquivo; abrir como imagem recusa o invalido
    before = set(bpy.data.images)
    try:
        image = bpy.data.images.load(path, check_existing=True)
    except RuntimeError:
        return False
    ok = image.size[0] > 0
    if image not in before:
        bpy.data.images.remove(image)
    return ok


def _move_to_free_channel(ed, seq, first):
    """Poe a strip no primeiro canal em que o intervalo inteiro dela esta livre."""
    for channel in range(first, 33):
        if not any(s != seq and s.channel == channel and s.frame_final_start < seq.frame_final_end and
                   seq.frame_final_start < s.frame_final_end for s in ed.sequences):
            seq.channel = channel
            return True
    return False


def add_media(scene, path, frame=None, channel=0):
    """Poe o arquivo no cursor, no primeiro canal livre. Devolve (strip, aviso ou None) ou (None, motivo)."""
    ext = os.path.splitext(path)[1].lower()
    if ext in bpy.path.extensions_image:
        kind = 'IMAGE'
    elif ext in bpy.path.extensions_movie:
        kind = 'MOVIE'
    elif ext in bpy.path.extensions_audio:
        kind = 'SOUND'
    else:
        return None, iface_("Choose an image, video or sound file")
    if scene.sequence_editor and scene.sequence_editor.meta_stack:
        return None, "Leave the meta strip first"
    if kind == 'IMAGE' and not _image_ok(path):
        return None, iface_("Could not open the file")

    ed = scene.sequence_editor_create()
    start = scene.frame_current if frame is None else frame
    name = os.path.basename(path)[:60]
    length = max(1, int(round(IMAGE_SECONDS * _fps(scene))))
    # audio a partir do canal 1; imagem e video acima dele
    first = 1 if kind == 'SOUND' else 2

    # canal provisorio: a duracao de video e som so aparece depois de criar a strip
    probe = _free_channel(ed, start, 2 ** 30, first) or _free_channel(ed, start, start + 1, first)
    if probe is None:
        return None, iface_("No free channel")
    try:
        if kind == 'IMAGE':
            seq = ed.sequences.new_image(name, path, probe, start)
            seq.frame_final_duration = length
        elif kind == 'MOVIE':
            seq = ed.sequences.new_movie(name, path, probe, start)
        else:
            seq = ed.sequences.new_sound(name, path, probe, start)
    except RuntimeError as ex:
        return None, str(ex)
    if seq.frame_final_duration < 1:
        ed.sequences.remove(seq)
        return None, iface_("Could not open the file")

    end = seq.frame_final_end
    if not (channel and _move_to_free_channel(ed, seq, channel) or _move_to_free_channel(ed, seq, first)):
        ed.sequences.remove(seq)
        return None, iface_("No free channel")
    if kind != 'SOUND':
        seq.blend_type = 'ALPHA_OVER'

    for other in ed.sequences_all:
        other.select = False
    seq.select = True
    ed.active_strip = seq

    note = None
    if kind == 'MOVIE':
        channel = _free_channel(ed, start, 2 ** 30, 1) or _free_channel(ed, start, end, 1)
        if channel is not None:
            try:
                sound = ed.sequences.new_sound(name, path, channel, start)
            except RuntimeError:
                sound = None  # video sem som
            if sound is not None:
                if sound.frame_final_duration < 1:
                    ed.sequences.remove(sound)
                else:
                    sound.select = True
                    # o video anda um quadro do arquivo por quadro da cena; o som anda em segundos
                    rate = seq.frame_final_duration * _fps(scene) / sound.frame_final_duration
                    video_fps = int(round(rate))
                    # 29.97, 23.976...: fps inteiro com base 1.001
                    base = 1.001 if abs(rate - video_fps / 1.001) < abs(rate - video_fps) else 1.0
                    if abs(sound.frame_final_duration - seq.frame_final_duration) > _fps(scene) / 2:
                        if len(ed.sequences) == 2 and 1 <= video_fps <= 120:
                            # primeiro video da timeline: a cena passa ao FPS dele, como no arraste
                            scene.render.fps, scene.render.fps_base = video_fps, base
                            ed.sequences.remove(sound)
                            try:
                                sound = ed.sequences.new_sound(name, path, channel, start)
                            except RuntimeError:
                                sound = None
                                note = iface_("Could not add the sound of the video")
                            else:
                                sound.select = True
                        else:
                            note = iface_("Video and sound have different lengths: check the scene FPS")
                    if sound is not None:
                        # com a duracao real do som, o canal escolhido pelo fim do video pode nao servir
                        if _move_to_free_channel(ed, sound, 1):
                            end = max(end, sound.frame_final_end)
                        else:
                            ed.sequences.remove(sound)
                            note = iface_("No free channel for the sound of the video")

    scene.frame_end = max(scene.frame_end, end - 1)
    scene.frame_current = end
    return seq, note


class SequencerAddDropped(Operator):
    """Put each dropped file on the timeline, one after the other"""

    bl_idname = "sequencer.add_dropped"
    bl_label = "Add Dropped Files"
    bl_options = {'REGISTER', 'UNDO'}

    files: CollectionProperty(type=OperatorFileListElement, options={'SKIP_SAVE'})
    frame_start: IntProperty(name="Start Frame", options={'SKIP_SAVE'})

    def execute(self, context):
        scene = context.scene
        # o audio fica no comeco do grupo, por baixo das imagens: entra por ultimo, voltando o cursor
        paths = sorted((item.name for item in self.files), key=lambda p: _natural(os.path.basename(p)))
        sounds = [p for p in paths if os.path.splitext(p)[1].lower() in bpy.path.extensions_audio]
        start = max(self.frame_start, scene.frame_start)
        previous = scene.frame_current
        scene.frame_current = start
        # "inserir": o que comeca dali em diante sai do caminho e volta depois do que foi solto
        later, far = [], 0
        ed = scene.sequence_editor
        if scene.sequencer_drop_insert and ed is not None and not ed.meta_stack:
            later = sorted((s for s in ed.sequences if s.frame_final_start >= start and not getattr(s, "input_count", 0)),
                           key=lambda s: s.frame_final_start, reverse=True)
            if any(s.lock for s in later):
                self.report({'WARNING'}, iface_("A later strip is locked: added without inserting"))
                later = []
            if later:
                far = max(s.frame_final_end for s in ed.sequences) - start + 100000
                for s in later:
                    s.frame_start += far
        end = start
        added, problems, strips = 0, [], []
        for path in [p for p in paths if p not in sounds] + [None] + sounds:
            if path is None:
                end = scene.frame_current
                scene.frame_current = start
                continue
            seq, message = add_media(scene, path)
            if seq is not None:
                added += 1
                strips.extend(s for s in scene.sequence_editor.sequences if s.select)
            if message:
                problems.append("%s: %s" % (os.path.basename(path), message))
        scene.frame_current = max([end] + [s.frame_final_end for s in strips]) if added else previous
        length = scene.frame_current - start if added else 0
        for s in reversed(later):
            s.frame_start -= far - length
        for seq in strips:
            seq.select = True
        if problems:
            self.report({'WARNING'}, iface_("%d added. %s") % (added, "; ".join(problems[:3])))
        elif added:
            self.report({'INFO'}, iface_("%d files added") % added)
        return {'FINISHED'} if added else {'CANCELLED'}


class SequencerMediaAdd(Operator):
    """Put the selected file on the timeline at the playhead; the playhead moves to its end"""

    bl_idname = "sequencer.media_add"
    bl_label = "Add to Timeline"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        space = context.space_data
        return (space is not None and space.type == 'FILE_BROWSER' and
                space.params is not None and space.params.filename != "")

    def execute(self, context):
        params = context.space_data.params
        path = os.path.join(bpy.path.abspath(params.directory), params.filename)
        if not os.path.isfile(path):
            self.report({'ERROR'}, iface_("Choose a file first"))
            return {'CANCELLED'}
        seq, message = add_media(context.scene, path)
        if seq is None:
            self.report({'ERROR'}, message)
            return {'CANCELLED'}
        if message:
            self.report({'WARNING'}, message)
        return {'FINISHED'}


class SequencerMediaAddFolder(Operator):
    """Put all the images of this folder on the timeline, one after the other (the search applies)"""

    bl_idname = "sequencer.media_add_folder"
    bl_label = "Add All Images"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        space = context.space_data
        return space is not None and space.type == 'FILE_BROWSER' and space.params is not None

    def execute(self, context):
        params = context.space_data.params
        folder = bpy.path.abspath(params.directory)
        search = params.filter_search.strip("*").lower()
        try:
            listed = os.listdir(folder)
        except OSError as ex:
            self.report({'ERROR'}, str(ex))
            return {'CANCELLED'}
        names = [n for n in listed
                 if os.path.splitext(n)[1].lower() in IMAGE_EXT and not n.startswith(".") and search in n.lower()]
        if not names:
            self.report({'ERROR'}, iface_("No image in this folder"))
            return {'CANCELLED'}
        return bpy.ops.sequencer.add_images(directory=folder, files=[{"name": n} for n in names])


def register_extra():
    bpy.types.Scene.sequencer_drop_insert = BoolProperty(
        name="Insert on Drop", default=False,
        description="Dropped files push the following strips forward instead of going to a free channel")


def unregister_extra():
    del bpy.types.Scene.sequencer_drop_insert


classes = (
    SequencerAddDropped,
    SequencerMediaFilter,
    SequencerMediaProjectFolder,
    SequencerMediaAdd,
    SequencerMediaAddFolder,
)
