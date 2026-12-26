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

# Fluxo de criacao no Sequencer: varias imagens de uma vez, legendas .srt e exportar o video.

import os
import re
import traceback

import bpy
from bpy.app.translations import pgettext_iface as iface_
from bpy.types import Menu, Operator, OperatorFileListElement, Panel
from bpy.props import EnumProperty, BoolProperty, CollectionProperty, FloatProperty, IntProperty, StringProperty

from bl_operators import sequencer_effects as effects
from bl_ui import video_icons as vicons
from bl_ui.video_box import boxed

IMAGE_EXT = set(bpy.path.extensions_image) | {".webp"}


def _natural(name):
    return [int(p) if p.isdigit() else p.lower() for p in re.split(r"(\d+)", name)]


def _free_channel(ed, start, end, first=1):
    for channel in range(first, 33):
        if not any(s.channel == channel and s.frame_final_start < end and start < s.frame_final_end
                   for s in ed.sequences):
            return channel
    return None


def _fps(scene):
    return scene.render.fps / scene.render.fps_base


class SequencerAddImages(Operator):
    """Add many images as separate strips, one after the other, starting at the current frame"""

    bl_idname = "sequencer.add_images"
    bl_label = "Add Images as Strips"
    bl_options = {'REGISTER', 'UNDO'}

    directory: StringProperty(subtype='DIR_PATH', options={'SKIP_SAVE'})
    files: CollectionProperty(type=OperatorFileListElement, options={'SKIP_SAVE'})
    seconds: FloatProperty(name="Seconds per Image", min=0.1, default=3.0)
    use_markers: BoolProperty(
        name="Cut at Markers",
        description="Change image at each marker after the current frame; after the last one, use the duration",
        default=False,
    )
    filter_image: BoolProperty(default=True, options={'HIDDEN'})
    filter_folder: BoolProperty(default=True, options={'HIDDEN'})

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        scene = context.scene
        if scene.sequence_editor and scene.sequence_editor.meta_stack:
            self.report({'ERROR'}, iface_("Leave the meta strip first"))
            return {'CANCELLED'}
        folder = bpy.path.abspath(self.directory)
        names = sorted((f.name for f in self.files
                        if os.path.splitext(f.name)[1].lower() in IMAGE_EXT and
                        os.path.isfile(os.path.join(folder, f.name))), key=_natural)
        if not names:
            self.report({'ERROR'}, iface_("No image selected"))
            return {'CANCELLED'}

        length = max(1, int(round(self.seconds * _fps(scene))))
        markers = sorted({m.frame for m in scene.timeline_markers if m.frame > scene.frame_current})
        ranges = []
        start = scene.frame_current
        for _name in names:
            end = start + length
            if self.use_markers:
                end = next((m for m in markers if m > start), end)
            ranges.append((start, end))
            start = end

        ed = scene.sequence_editor_create()
        channel = _free_channel(ed, ranges[0][0], ranges[-1][1])
        if channel is None:
            self.report({'ERROR'}, iface_("No channel free for the whole range"))
            return {'CANCELLED'}
        for seq in ed.sequences_all:
            seq.select = False
        for name, (start, end) in zip(names, ranges):
            seq = ed.sequences.new_image(name[:60], os.path.join(folder, name), channel, start)
            seq.frame_final_duration = end - start
            seq.blend_type = 'ALPHA_OVER'
            seq.select = True
        ed.active_strip = seq
        scene.frame_end = max(scene.frame_end, ranges[-1][1] - 1)
        self.report({'INFO'}, iface_("%d images on channel %d") % (len(names), channel))
        return {'FINISHED'}


_SRT_TIME = re.compile(r"(\d+):(\d\d):(\d\d)[,.](\d{1,3})\s*-->\s*(\d+):(\d\d):(\d\d)[,.](\d{1,3})")


def parse_srt(text):
    """[(inicio em s, fim em s, texto)]"""
    cues = []
    for block in re.split(r"\n\s*\n", text.replace("\r\n", "\n").replace("\r", "\n")):
        lines = block.strip().split("\n")
        for i, line in enumerate(lines):
            match = _SRT_TIME.search(line)
            if not match:
                continue
            h1, m1, s1, ms1, h2, m2, s2, ms2 = match.groups()
            start = int(h1) * 3600 + int(m1) * 60 + int(s1) + int(ms1.ljust(3, "0")) / 1000.0
            end = int(h2) * 3600 + int(m2) * 60 + int(s2) + int(ms2.ljust(3, "0")) / 1000.0
            words = re.sub(r"<[^>]+>|\{[^}]+\}", "", "\n".join(lines[i + 1:])).strip()
            if words and end > start:
                cues.append((start, end, words))
            break
    return cues


class SequencerImportSubtitles(Operator):
    """Create a text strip for each entry of a .srt subtitle file"""

    bl_idname = "sequencer.import_subtitles"
    bl_label = "Import Subtitles (.srt)"
    bl_options = {'REGISTER', 'UNDO'}

    filepath: StringProperty(subtype='FILE_PATH', options={'SKIP_SAVE'})
    filter_glob: StringProperty(default="*.srt", options={'HIDDEN'})
    height: FloatProperty(name="Height", description="Vertical position, 0 is the bottom", min=0.0, max=1.0,
                          default=0.08)

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        scene = context.scene
        if scene.sequence_editor and scene.sequence_editor.meta_stack:
            self.report({'ERROR'}, iface_("Leave the meta strip first"))
            return {'CANCELLED'}
        try:
            with open(bpy.path.abspath(self.filepath), "rb") as handle:
                data = handle.read()
        except OSError as ex:
            self.report({'ERROR'}, str(ex))
            return {'CANCELLED'}
        try:
            text = data.decode("utf-8-sig")
        except UnicodeDecodeError:
            text = data.decode("cp1252", "replace")
        cues = parse_srt(text)
        if not cues:
            self.report({'ERROR'}, iface_("No subtitle found in the file"))
            return {'CANCELLED'}

        ed = scene.sequence_editor_create()
        base = max((s.channel for s in ed.sequences), default=0) + 1
        if base > 32:
            self.report({'ERROR'}, iface_("No free channel for the subtitles"))
            return {'CANCELLED'}
        fps = _fps(scene)
        size = max(12, int(scene.render.resolution_y * 0.055))
        done = 0
        for number, (start, end, words) in enumerate(cues, 1):
            first = scene.frame_start + int(round(start * fps))
            last = max(first + 1, scene.frame_start + int(round(end * fps)))
            channel = _free_channel(ed, first, last, base)
            if channel is None:
                continue
            seq = ed.sequences.new_effect("legenda_%03d" % number, 'TEXT', channel, first, frame_end=last)
            seq.text = words.replace("\n", " ")[:511]
            seq.blend_type = 'ALPHA_OVER'
            seq.font_size = min(size, 1000)
            seq.location = (0.5, self.height)
            seq.align_x, seq.align_y = 'CENTER', 'BOTTOM'
            seq.wrap_width = 0.9
            seq.use_shadow = True
            done += 1
        self.report({'INFO'}, iface_("%d subtitles imported") % done)
        return {'FINISHED'}


def parse_cuts(text):
    """[(tempo em s, arquivo)] de linhas "tempo | arquivo | nota"; tempo em segundos ou min:s; # e comentario."""
    cuts = []
    for number, line in enumerate(text.splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        fields = [f.strip() for f in line.split("|")]
        if len(fields) < 2 or not fields[1]:
            raise ValueError(iface_("Line %d: expected \"time | file\"") % number)
        try:
            seconds = 0.0
            for part in fields[0].replace(",", ".").split(":"):
                seconds = seconds * 60 + float(part)
        except ValueError:
            raise ValueError(iface_("Line %d: invalid time %r") % (number, fields[0]))
        if not 0.0 <= seconds < 1e6 or (cuts and seconds <= cuts[-1][0]):
            raise ValueError(iface_("Line %d: times must grow") % number)
        cuts.append((seconds, fields[1]))
    return cuts


class SequencerImportCuts(Operator):
    """Build the image track from a list of cuts, one "time | image file" per line; images can repeat"""

    bl_idname = "sequencer.import_cuts"
    bl_label = "Import Cut List (.txt)"
    bl_options = {'REGISTER', 'UNDO'}

    filepath: StringProperty(subtype='FILE_PATH', options={'SKIP_SAVE'})
    filter_glob: StringProperty(default="*.txt;*.csv", options={'HIDDEN'})

    def invoke(self, context, event):
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        scene = context.scene
        if scene.sequence_editor and scene.sequence_editor.meta_stack:
            self.report({'ERROR'}, iface_("Leave the meta strip first"))
            return {'CANCELLED'}
        path = bpy.path.abspath(self.filepath)
        try:
            with open(path, "rb") as handle:
                data = handle.read()
            try:
                text = data.decode("utf-8-sig")
            except UnicodeDecodeError:
                text = data.decode("cp1252", "replace")
            cuts = parse_cuts(text)
        except (OSError, ValueError) as ex:
            self.report({'ERROR'}, str(ex))
            return {'CANCELLED'}
        if not cuts:
            self.report({'ERROR'}, iface_("The list is empty"))
            return {'CANCELLED'}

        # as imagens ficam ao lado da lista ou na subpasta "imagens"/"images"
        folder = os.path.dirname(path)
        files = []
        for _seconds, name in cuts:
            found = next((p for p in (os.path.join(folder, sub, name) for sub in ("", "imagens", "images"))
                          if os.path.isfile(p)), None)
            if found is None or os.path.splitext(found)[1].lower() not in IMAGE_EXT:
                self.report({'ERROR'}, iface_("Image not found: %s") % name)
                return {'CANCELLED'}
            files.append(found)

        fps = _fps(scene)
        starts = [scene.frame_start + int(round(seconds * fps)) for seconds, _name in cuts]
        if len(set(starts)) != len(starts):
            self.report({'ERROR'}, iface_("Two cuts fall on the same frame"))
            return {'CANCELLED'}
        # a ultima vai ate o fim da musica; sem musica, dura 3 s
        ed = scene.sequence_editor_create()
        last = max((s.frame_final_end for s in ed.sequences if s.type == 'SOUND'), default=0)
        if last <= starts[-1]:
            last = starts[-1] + int(round(3 * fps))
        ends = starts[1:] + [last]
        channel = _free_channel(ed, starts[0], last)
        if channel is None:
            self.report({'ERROR'}, iface_("No channel free for the whole range"))
            return {'CANCELLED'}
        for seq in ed.sequences_all:
            seq.select = False
        for image, start, end in zip(files, starts, ends):
            seq = ed.sequences.new_image(os.path.basename(image)[:60], image, channel, start)
            seq.frame_final_duration = end - start
            seq.blend_type = 'ALPHA_OVER'
            seq.select = True
        ed.active_strip = seq
        scene.frame_end = max(scene.frame_end, last - 1)
        # as legendas do trecho ficam por cima das imagens
        if not all([effects.texts_on_top(scene, s) for s in ed.sequences if s.type == 'IMAGE' and s.channel == channel]):
            self.report({'WARNING'}, iface_("A text stayed below the images: no free channel above"))
        self.report({'INFO'}, iface_("%d cuts on channel %d") % (len(files), channel))
        return {'FINISHED'}


def _even_size(render, percentage):
    """Largura e altura que ficam pares depois da porcentagem (H.264 exige)."""
    sizes = []
    for axis in ("resolution_x", "resolution_y"):
        size = getattr(render, axis)
        while size > 4 and (size * percentage // 100) % 2:
            size -= 1
        sizes.append(size)
    return sizes


def _set_h264(render, high_quality):
    """H.264 em MP4 com AAC. 10 bits (`H264_10BIT`) evita faixas nas cenas escuras."""
    render.image_settings.file_format = 'FFMPEG'
    render.ffmpeg.format = 'MPEG4'
    render.ffmpeg.codec = 'H264_10BIT' if high_quality else 'H264'
    render.ffmpeg.constant_rate_factor = 'HIGH'
    render.ffmpeg.audio_codec = 'AAC'
    render.ffmpeg.audio_bitrate = 192
    render.use_file_extension = False


def _grain_scene(source, clip_path, out_path, percentage, amount, high_quality):
    """Cena temporaria que le o video ja montado e soma o grao no compositor.

    O compositor nao enxerga o resultado do Sequencer, por isso o grao e uma segunda passada sobre
    o arquivo da primeira. O som vem do proprio arquivo (tira de som), sem ferramenta externa."""
    scene = bpy.data.scenes.new("age_export_grain")
    clip = None
    try:
        clip = bpy.data.movieclips.load(clip_path)
        _setup_grain_scene(scene, source, clip, clip_path, out_path, percentage, amount, high_quality)
    except Exception:
        _ExportChain.cleanup(scene, clip, None)
        raise
    return scene, clip


def _setup_grain_scene(scene, source, clip, clip_path, out_path, percentage, amount, high_quality):
    sr, r = source.render, scene.render
    r.fps, r.fps_base = sr.fps, sr.fps_base
    r.resolution_x, r.resolution_y = _even_size(sr, percentage)
    r.resolution_percentage = percentage
    scene.frame_start, scene.frame_end = source.frame_start, source.frame_end
    for prop in ("view_transform", "look", "exposure", "gamma"):
        try:
            setattr(scene.view_settings, prop, getattr(source.view_settings, prop))
        except (AttributeError, TypeError):
            pass
    scene.display_settings.display_device = source.display_settings.display_device
    r.use_sequencer = False
    r.filepath = out_path
    _set_h264(r, high_quality)

    clip.frame_start = source.frame_start  # o arquivo comeca no primeiro quadro do intervalo
    scene.use_nodes = True
    nodes, links = scene.node_tree.nodes, scene.node_tree.links
    nodes.clear()
    movie = nodes.new('CompositorNodeMovieClip')
    movie.clip = clip
    noise = nodes.new('CompositorNodeTexture')
    noise.texture = bpy.data.textures.new("Film Grain AGE", type='NOISE')
    mix = nodes.new('CompositorNodeMixRGB')
    mix.blend_type = 'OVERLAY'
    mix.inputs[0].default_value = amount
    out = nodes.new('CompositorNodeComposite')
    links.new(movie.outputs['Image'], mix.inputs[1])
    links.new(noise.outputs[1], mix.inputs[2])
    links.new(mix.outputs[0], out.inputs[0])

    scene.sequence_editor_create()
    scene.sequence_editor.sequences.new_sound("age_audio", clip_path, 1, source.frame_start)


class SequencerExportVideo(Operator):
    """Render the sequencer to an MP4 file (H.264 and AAC)"""

    bl_idname = "sequencer.export_video"
    bl_label = "Export Video"
    bl_options = {'REGISTER'}

    filepath: StringProperty(subtype='FILE_PATH', options={'SKIP_SAVE'})
    filter_glob: StringProperty(default="*.mp4", options={'HIDDEN'})
    percentage: IntProperty(name="Size %", description="Percentage of the scene resolution", min=10, max=100,
                            default=100, subtype='PERCENTAGE')
    quality: EnumProperty(
        name="Quality",
        items=[('STANDARD', "Standard (8-bit)", "H.264 8-bit: plays everywhere"),
               ('HIGH', "High (10-bit)", "H.264 10-bit: no banding in dark scenes. YouTube accepts it; some "
                                         "players (Windows Media Player) do not play it")],
        default='STANDARD')
    film_grain: BoolProperty(
        name="Film Grain",
        description="Add film grain in a second pass (the video is rendered twice: about twice the time)",
        default=False)
    grain_amount: FloatProperty(name="Grain Amount", min=0.01, max=1.0, default=0.15)

    use_window: BoolProperty(options={'HIDDEN', 'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        ed = context.scene.sequence_editor
        return ed is not None and len(ed.sequences) > 0

    def invoke(self, context, event):
        self.use_window = True
        if not self.filepath:
            name = os.path.splitext(bpy.path.basename(bpy.data.filepath))[0] or "video"
            self.filepath = os.path.join(os.path.dirname(bpy.data.filepath), name + ".mp4")
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    # -- passadas ------------------------------------------------------------------------------------------------
    def _first_pass(self, scene, path):
        """Configura a cena para o Sequencer. Devolve a funcao que desfaz as mudancas."""
        render = scene.render
        saved = []

        def keep(owner, prop, value):
            saved.append((owner, prop, getattr(owner, prop)))
            setattr(owner, prop, value)

        keep(render, "filepath", path)
        keep(render, "resolution_percentage", self.percentage)
        keep(render, "use_sequencer", True)
        keep(render.image_settings, "file_format", 'FFMPEG')
        keep(render.ffmpeg, "format", 'MPEG4')
        keep(render.ffmpeg, "codec", 'H264_10BIT' if self.quality == 'HIGH' else 'H264')
        keep(render.ffmpeg, "constant_rate_factor", 'HIGH')
        keep(render.ffmpeg, "audio_codec", 'AAC')
        keep(render.ffmpeg, "audio_bitrate", 192)
        keep(render, "use_file_extension", False)
        for axis, size in zip(("resolution_x", "resolution_y"), _even_size(render, self.percentage)):
            if size != getattr(render, axis):
                keep(render, axis, size)

        def restore():
            while saved:
                owner, prop, value = saved.pop()
                setattr(owner, prop, value)
        return restore

    def execute(self, context):
        scene = context.scene
        path = bpy.path.abspath(self.filepath)
        if not path.lower().endswith(".mp4"):
            path += ".mp4"
        if not os.path.isdir(os.path.dirname(path)):
            self.report({'ERROR'}, iface_("Folder not found: %s") % os.path.dirname(path))
            return {'CANCELLED'}
        # com grao, a primeira passada vai para um arquivo temporario ao lado do final
        first = (path[:-4] + ".age_tmp.mp4") if self.film_grain else path
        if self.film_grain and os.path.exists(first):
            os.remove(first)

        restore = self._first_pass(scene, first)
        windowed = self.use_window and not bpy.app.background
        if windowed:
            _ExportChain.start(self, context, scene, restore, first, path)
            return {'FINISHED'}
        try:
            bpy.ops.render.render(animation=True, scene=scene.name)
        finally:
            restore()
        if self.film_grain:
            grain = clip = None
            try:
                grain, clip = _grain_scene(scene, first, path, self.percentage, self.grain_amount,
                                           self.quality == 'HIGH')
                bpy.ops.render.render(animation=True, scene=grain.name)
            finally:
                _ExportChain.cleanup(grain, clip, first)
        return {'FINISHED'}


class _ExportChain:
    """Encadeia as passadas quando o render roda numa janela (a janela nao bloqueia o editor).

    Cada passada e um trabalho do render; um temporizador espera o fim de uma antes de iniciar a proxima."""

    active = None

    @staticmethod
    def cleanup(grain, clip, temp_path):
        try:
            if grain is not None:
                # a cena pode estar pela metade quando a montagem falha
                editor, tree = grain.sequence_editor, grain.node_tree
                sounds = [q.sound for q in editor.sequences if q.type == 'SOUND'] if editor else []
                for tex in [n.texture for n in tree.nodes if n.type == 'TEXTURE' and n.texture] if tree else []:
                    bpy.data.textures.remove(tex)
                bpy.data.scenes.remove(grain)
                for sound in sounds:  # sem isto o projeto guardaria um som apontando para o arquivo temporario
                    if sound.users == 0:
                        bpy.data.sounds.remove(sound)
            if clip is not None:
                bpy.data.movieclips.remove(clip)
        finally:
            if temp_path and os.path.exists(temp_path) and temp_path.endswith(".age_tmp.mp4"):
                try:
                    os.remove(temp_path)
                except OSError:
                    pass

    @classmethod
    def start(cls, op, context, scene, restore, first, final):
        cls.active = state = {"op": op, "scene": scene, "restore": restore, "first": first, "final": final,
                              "stage": "first", "done": False, "cancelled": False, "grain": None, "clip": None,
                              "percentage": op.percentage, "amount": op.grain_amount, "film_grain": op.film_grain,
                              "high_quality": op.quality == 'HIGH'}

        def on_complete(*_args):
            state["done"] = True

        def on_cancel(*_args):
            state["done"] = True
            state["cancelled"] = True

        state["handlers"] = (on_complete, on_cancel)
        bpy.app.handlers.render_complete.append(on_complete)
        bpy.app.handlers.render_cancel.append(on_cancel)
        if 'CANCELLED' in bpy.ops.render.render('INVOKE_DEFAULT', animation=True):
            cls._finish(state)
            return
        bpy.ops.sequencer.export_video_chain('INVOKE_DEFAULT')

    @classmethod
    def _finish(cls, state):
        on_complete, on_cancel = state["handlers"]
        for handlers, fn in ((bpy.app.handlers.render_complete, on_complete),
                             (bpy.app.handlers.render_cancel, on_cancel)):
            if fn in handlers:
                handlers.remove(fn)
        state["restore"]()
        if state.get("screen_scene") is not None:
            state["screen"].scene = state["screen_scene"]
        cls.cleanup(state["grain"], state["clip"], state["first"] if state["film_grain"] else None)
        cls.active = None


class SequencerExportVideoChain(Operator):
    """Wait for the render passes of Export Video"""

    bl_idname = "sequencer.export_video_chain"
    bl_label = "Export Video Passes"
    bl_options = {'INTERNAL'}

    def invoke(self, context, event):
        context.window_manager.modal_handler_add(self)
        self._timer = context.window_manager.event_timer_add(0.5, context.window)
        return {'RUNNING_MODAL'}

    def _end(self, context):
        context.window_manager.event_timer_remove(self._timer)
        state = _ExportChain.active
        if state is not None:
            _ExportChain._finish(state)
        return {'FINISHED'}

    def modal(self, context, event):
        state = _ExportChain.active
        if state is None:
            context.window_manager.event_timer_remove(self._timer)
            return {'FINISHED'}
        # o render so acabou de verdade quando o trabalho sai da lista: a janela ainda usa a cena dele
        if event.type != 'TIMER' or not state["done"] or bpy.app.is_render_running:
            return {'PASS_THROUGH'}
        if state["cancelled"] or state["stage"] == "grain" or not state["film_grain"]:
            return self._end(context)
        # fim da primeira passada: o Sequencer volta ao normal e comeca a passada do grao
        state["restore"]()
        state["stage"], state["done"] = "grain", False
        scene = state["scene"]
        try:
            state["grain"], state["clip"] = _grain_scene(scene, state["first"], state["final"],
                                                        state["percentage"], state["amount"],
                                                        state["high_quality"])
            # o render da janela usa a cena ativa dela: troca para a cena do grao e volta no fim
            state["screen"], state["screen_scene"] = context.screen, context.screen.scene
            context.screen.scene = state["grain"]
            if 'CANCELLED' not in bpy.ops.render.render('INVOKE_DEFAULT', animation=True):
                return {'RUNNING_MODAL'}
            self.report({'ERROR'}, iface_("Could not start the film grain pass"))
        except Exception as exc:  # sem isto os handlers e o arquivo temporario ficariam para tras
            traceback.print_exc()
            self.report({'ERROR'}, "%s: %s" % (iface_("Could not start the film grain pass"), exc))
        return self._end(context)



PROJECT_SIZES = (
    ('WIDE', "16:9", 1920, 1080),
    ('TALL', "9:16", 1080, 1920),
    ('SQUARE', "1:1", 1080, 1080),
    ('PORTRAIT', "4:5", 1080, 1350),
)


class SequencerProjectSize(Operator):
    """Set the video size: wide, vertical, square or portrait"""

    bl_idname = "sequencer.project_size"
    bl_label = "Video Size"
    bl_options = {'REGISTER', 'UNDO'}

    size: EnumProperty(items=[(key, label, "") for key, label, _width, _height in PROJECT_SIZES])

    def execute(self, context):
        render = context.scene.render
        render.resolution_x, render.resolution_y = next((w, h) for key, _l, w, h in PROJECT_SIZES if key == self.size)
        skipped = _keep_proportions(context.scene)
        if skipped:
            self.report({'WARNING'}, iface_("%d pictures stayed stretched: locked or no free channel") % skipped)
        return {'FINISHED'}


# Resolucoes do menu: (titulo do grupo, icone, ((nome, largura, altura), ...))
VIDEO_RESOLUTIONS = (
    ("Horizontal", 'format_wide', (("HD", 1280, 720), ("Full HD - YouTube", 1920, 1080), ("2K QHD", 2560, 1440),
                                   ("4K UHD", 3840, 2160), ("Ultrawide 21:9", 2560, 1080))),
    ("Vertical", 'format_tall', (("HD", 720, 1280), ("Full HD - Reels, TikTok, Shorts", 1080, 1920),
                                 ("4K UHD", 2160, 3840))),
    ("Square and Feed", 'format_square', (("Square 1:1", 1080, 1080), ("Feed 4:5", 1080, 1350))),
)


class SequencerProjectResolution(Operator):
    """Set the video resolution"""

    bl_idname = "sequencer.project_resolution"
    bl_label = "Set Resolution"
    bl_options = {'REGISTER', 'UNDO'}

    x: IntProperty(default=1920, min=4)
    y: IntProperty(default=1080, min=4)

    def execute(self, context):
        render = context.scene.render
        render.resolution_x, render.resolution_y = self.x, self.y
        skipped = _keep_proportions(context.scene)
        if skipped:
            self.report({'WARNING'}, iface_("%d pictures stayed stretched: locked or no free channel") % skipped)
        return {'FINISHED'}


class SEQUENCER_MT_project_resolution(Menu):
    bl_label = "Resolution Presets"

    def draw(self, context):
        layout = self.layout
        for title, icon, sizes in VIDEO_RESOLUTIONS:
            layout.label(text=title, icon_value=vicons.icon(icon))
            for name, x, y in sizes:
                text = "%s (%dx%d)" % (iface_(name), x, y)
                op = layout.operator("sequencer.project_resolution", text=text, translate=False)
                op.x, op.y = x, y
            layout.separator()
        layout.label(text="Custom Resolution:")
        col = layout.column(align=True)
        col.prop(context.scene.render, "resolution_x", text="X")
        col.prop(context.scene.render, "resolution_y", text="Y")


def _keep_proportions(scene):
    """Ao trocar o formato, imagens e videos que ficariam esticados passam a manter a proporcao."""
    ed = scene.sequence_editor
    if ed is None or ed.meta_stack:
        return 0
    render = scene.render
    frame = render.resolution_x / render.resolution_y
    skipped = 0
    for seq in [s for s in ed.sequences if s.type in effects.SOURCE_TYPES and "age_fit" not in s]:
        width, height = effects._pixels(seq)
        if not width or not height or abs(width / height - frame) < 0.01:
            continue
        try:
            if seq.lock:
                raise ValueError()
            effects.set_fit(scene, seq, True)
        except ValueError:
            skipped += 1
    return skipped


class VideoProjectDraw:
    """Desenho do projeto de video, usado no Video Properties"""

    @boxed
    def draw(self, context):
        layout = self.layout
        scene = context.scene
        render = scene.render
        row = layout.row(align=True)
        for key, label, _width, _height in PROJECT_SIZES:
            icon = vicons.icon('format_' + key.lower())
            row.operator("sequencer.project_size", text=label, icon_value=icon).size = key
        layout.label(text="Resolution:", icon='SCENE')
        layout.menu("SEQUENCER_MT_project_resolution", text="%d x %d" % (render.resolution_x, render.resolution_y))
        col = layout.column(align=True)
        col.prop(render, "fps", text="FPS")
        col = layout.column(align=True)
        col.prop(scene, "frame_start", text="Start")
        col.prop(scene, "frame_end", text="End")
        layout.prop(scene, "sequencer_drop_insert")
        layout.operator("sequencer.import_cuts", text="Import Cut List", icon_value=vicons.icon('import'))
        layout.operator("sequencer.export_video", text="Export Video", icon_value=vicons.icon('export'))


class PROPERTIES_PT_video_project(VideoProjectDraw, Panel):
    bl_label = "Video"
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "video"

    @classmethod
    def poll(cls, context):
        return context.window_manager.ae_video_section == 'PROJECT'


classes = (
    PROPERTIES_PT_video_project,
    SequencerProjectSize,
    SequencerProjectResolution,
    SEQUENCER_MT_project_resolution,
    SequencerAddImages,
    SequencerImportSubtitles,
    SequencerImportCuts,
    SequencerExportVideo,
    SequencerExportVideoChain,
)
