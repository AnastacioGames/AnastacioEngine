# ##### BEGIN GPL LICENSE BLOCK #####
#
#  This program is free software; you can redistribute it and/or
#  modify it under the terms of the GNU General Public License
#  as published by the Free Software Foundation; either version 2
#  of the License, or (at your option) any later version.
#
# ##### END GPL LICENSE BLOCK #####

# <pep8 compliant>

# Secao "Media" do Video Properties: os arquivos de uma pasta com miniatura, para por na timeline.
# Um painel nao recebe arraste; para arrastar continua o modo Midia do navegador de arquivos.

import json
import os
import sys
import time

import bpy
import bpy.utils.previews
from bpy.app.handlers import persistent
from bpy.app.translations import pgettext_iface as iface_
from bpy.types import Operator, Panel
from bpy.props import EnumProperty, IntProperty, StringProperty

from .sequencer_flow import _natural
from .sequencer_media import add_media
from bl_ui import video_icons as vicons
from bl_ui.video_box import boxed

PAGE = 30
_ICONS = {'IMAGE': 'FILE_IMAGE', 'MOVIE': 'FILE_MOVIE', 'SOUND': 'FILE_SOUND'}

_previews = None
_listing = [None, []]  # chave, [(nome, caminho, tipo)]
_items = [None, []]    # o Blender nao guarda as strings de um enum dinamico


def _folder(context):
    path = context.scene.ae_media_folder
    if not path and bpy.data.filepath:
        path = "//"
    path = bpy.path.abspath(path) if path else ""
    return path if os.path.isdir(path) else ""


def _kind(name):
    ext = os.path.splitext(name)[1].lower()
    if ext in bpy.path.extensions_image:
        return 'IMAGE'
    if ext in bpy.path.extensions_movie:
        return 'MOVIE'
    if ext in bpy.path.extensions_audio:
        return 'SOUND'
    return None


def _files(context):
    wm = context.window_manager
    folder = _folder(context)
    if not folder:
        return []
    try:
        key = (folder, os.path.getmtime(folder), wm.ae_media_kind, wm.ae_media_search.lower())
        if key != _listing[0]:
            found = []
            for name in sorted(os.listdir(folder), key=_natural):
                kind = _kind(name)
                if (kind is None or name.startswith(".") or key[3] not in name.lower() or
                        key[2] not in {'ALL', kind}):
                    continue
                path = os.path.join(folder, name)
                if os.path.isfile(path):
                    found.append((name, path, kind))
            _listing[0], _listing[1] = key, found
    except OSError:
        return []
    return _listing[1]


def _icon(path, kind):
    """Icone com a miniatura do arquivo (o Blender a carrega em segundo plano); 0 para som."""
    global _previews
    if kind == 'SOUND':
        return 0
    if _previews is None:
        _previews = bpy.utils.previews.new()
    thumb = _previews.get(path)
    if thumb is None:
        thumb = _previews.load(path, path, kind)
    return thumb.icon_id


def _icon_id(name):
    """Numero de um icone da engine, para quem so aceita icon_value."""
    return bpy.types.UILayout.bl_rna.functions["label"].parameters["icon"].enum_items[name].value


def _page(context):
    """Pagina pedida, limitada ao que a lista tem, e os arquivos dela."""
    files = _files(context)
    pages = max(1, (len(files) + PAGE - 1) // PAGE)
    page = min(context.window_manager.ae_media_page, pages)
    return page, pages, files[(page - 1) * PAGE:page * PAGE]


def _selected_items(self, context):
    shown = _page(context)[2]
    key = (_listing[0], tuple(path for _, path, _ in shown))
    if key != _items[0]:
        _items[0] = key
        _items[1] = [(path, name, path, _icon(path, kind) or _ICONS[kind], index)
                     for index, (name, path, kind) in enumerate(shown)]
    return _items[1]


# ---- lugares: volumes, pastas do sistema, favoritos e recentes ----

_places = [0.0, None]  # hora, (volumes, sistema)
RECENT = 10


def _find_places():
    volumes, system = [], []
    names = ("Documents", "Desktop", "Pictures", "Videos", "Music")
    if sys.platform == "win32":
        import ctypes
        mask = ctypes.windll.kernel32.GetLogicalDrives()
        label = ctypes.create_unicode_buffer(261)
        old = ctypes.windll.kernel32.SetErrorMode(1)  # sem aviso do Windows para leitor vazio
        for i in range(26):
            if mask & (1 << i):
                root = "%s:\\" % chr(65 + i)
                ok = ctypes.windll.kernel32.GetVolumeInformationW(root, label, 261, None, None, None, None, 0)
                volumes.append(("%s (%s:)" % (label.value, chr(65 + i)) if ok and label.value else root, root))
        ctypes.windll.kernel32.SetErrorMode(old)
        path = ctypes.create_unicode_buffer(261)
        for name, csidl in zip(names, (0x05, 0x10, 0x27, 0x0e, 0x0d)):
            if ctypes.windll.shell32.SHGetFolderPathW(None, csidl, None, 0, path) == 0:
                system.append((name, path.value))
    else:
        volumes.append(("/", "/"))
        system = [(name, os.path.expanduser("~/" + name)) for name in names]
    return volumes, [(name, path) for name, path in system if os.path.isdir(path)]


def _system_places():
    if _places[1] is None or time.time() - _places[0] > 10.0:
        _places[0], _places[1] = time.time(), _find_places()
    return _places[1]


def _config(name):
    return os.path.join(bpy.utils.user_resource('CONFIG'), name)


def _load():
    """Favoritos e recentes desta secao."""
    try:
        with open(_config("media_places.json"), encoding="utf-8") as f:
            data = json.load(f)
        return {key: [p for p in data.get(key, []) if isinstance(p, str)] for key in ("favorites", "recent")}
    except (OSError, ValueError, AttributeError, TypeError):
        return {"favorites": [], "recent": []}


def _save(data):
    try:
        os.makedirs(bpy.utils.user_resource('CONFIG'), exist_ok=True)
        with open(_config("media_places.json"), "w", encoding="utf-8") as f:
            json.dump(data, f, indent=1)
    except OSError as ex:
        print("Media places:", ex)


def _browser_places(section):
    """Pastas de [Bookmarks] ou [Recent] do navegador de arquivos (so leitura)."""
    found, current, name = [], None, ""
    try:
        with open(_config("bookmarks.txt"), encoding="utf-8", errors="replace") as f:
            for line in f:
                line = line.rstrip("\r\n")
                if line.startswith("["):
                    current, name = line, ""
                elif current == section and line.startswith("!"):
                    name = line[1:]
                elif current == section and line:
                    found.append((name, line))
                    name = ""
    except OSError:
        pass
    return found


def _norm(path):
    return os.path.normcase(os.path.normpath(path))


def _merge(own, browser):
    seen, result = set(), []
    for name, path in own + browser:
        if _norm(path) not in seen and os.path.isdir(path):
            seen.add(_norm(path))
            result.append((name or os.path.basename(path.rstrip("/\\")) or path, path))
    return result


def _remember(folder):
    if folder:
        data = _load()
        data["recent"] = ([folder] + [p for p in data["recent"] if _norm(p) != _norm(folder)])[:RECENT]
        _save(data)


def _draw_places(layout, context, places, icon, removable=()):
    current = _folder(context)
    col = layout.column(align=True)
    for name, path in places:
        row = col.row(align=True)
        op = row.operator("wm.context_set_string", text=name, icon=icon, translate=icon == 'FILE_FOLDER',
                          depress=bool(current) and _norm(current) == _norm(path))
        op.data_path = "scene.ae_media_folder"
        op.value = os.path.join(path, "")
        if _norm(path) in removable:
            row.operator("sequencer.library_favorite", text="", icon_value=vicons.icon('remove')).path = path


def _first_page(self, context):
    self.ae_media_page = 1


class SequencerLibraryAdd(Operator):
    """Put this file on the timeline at the playhead; the playhead moves to its end"""

    bl_idname = "sequencer.library_add"
    bl_label = "Add to Timeline"
    bl_options = {'REGISTER', 'UNDO', 'INTERNAL'}

    filepath = StringProperty(subtype='FILE_PATH', options={'SKIP_SAVE'})
    # preenchidos quando o arquivo e arrastado para a timeline
    frame_start = IntProperty(options={'SKIP_SAVE'})
    channel = IntProperty(min=0, options={'SKIP_SAVE'})

    def execute(self, context):
        start = self.frame_start if self.properties.is_property_set("frame_start") else None
        seq, message = add_media(context.scene, self.filepath, start, self.channel)
        if seq is not None:
            _remember(os.path.dirname(self.filepath))
        if seq is None:
            self.report({'ERROR'}, message)
            return {'CANCELLED'}
        if message:
            self.report({'WARNING'}, message)
        return {'FINISHED'}


class SequencerLibraryAddImages(Operator):
    """Put all the listed images on the timeline, one after the other"""

    bl_idname = "sequencer.library_add_images"
    bl_label = "Add All Images"
    bl_options = {'REGISTER', 'UNDO', 'INTERNAL'}

    @classmethod
    def poll(cls, context):
        return any(kind == 'IMAGE' for _, _, kind in _files(context))

    def execute(self, context):
        names = [name for name, _, kind in _files(context) if kind == 'IMAGE']
        _remember(_folder(context))
        return bpy.ops.sequencer.add_images(directory=_folder(context), files=[{"name": n} for n in names])


class SequencerLibraryFolderUp(Operator):
    """Go to the parent folder"""

    bl_idname = "sequencer.library_folder_up"
    bl_label = "Parent Folder"
    bl_options = {'INTERNAL'}

    @classmethod
    def poll(cls, context):
        return bool(_folder(context))

    def execute(self, context):
        # normpath: na raiz do disco o pai e a propria raiz, e nao "D:" (pasta atual do disco)
        parent = os.path.dirname(os.path.normpath(_folder(context)))
        context.scene.ae_media_folder = os.path.join(parent, "")
        return {'FINISHED'}


class SequencerLibraryBrowse(Operator):
    """Choose the folder listed in the Media section"""

    bl_idname = "sequencer.library_browse"
    bl_label = "Choose Folder"
    bl_options = {'INTERNAL'}

    directory = StringProperty(subtype='DIR_PATH', options={'SKIP_SAVE'})
    filter_folder = bpy.props.BoolProperty(default=True, options={'HIDDEN', 'SKIP_SAVE'})

    def invoke(self, context, event):
        self.directory = _folder(context)
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def execute(self, context):
        if not os.path.isdir(self.directory):
            return {'CANCELLED'}
        context.scene.ae_media_folder = self.directory
        return {'FINISHED'}


class SequencerLibraryFavorite(Operator):
    """Add this folder to the favorites, or remove it"""

    bl_idname = "sequencer.library_favorite"
    bl_label = "Favorite Folder"
    bl_options = {'INTERNAL'}

    path = StringProperty(options={'SKIP_SAVE'})

    def execute(self, context):
        path = self.path or _folder(context)
        if not path:
            return {'CANCELLED'}
        data = _load()
        kept = [p for p in data["favorites"] if _norm(p) != _norm(path)]
        data["favorites"] = kept if self.path else kept + [path]
        _save(data)
        context.area.tag_redraw()
        return {'FINISHED'}


class VideoPlacesPanel:
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "video"

    @classmethod
    def poll(cls, context):
        return context.window_manager.ae_video_section == 'MEDIA'


class PROPERTIES_PT_video_lib_system(VideoPlacesPanel, Panel):
    bl_label = "System"
    bl_options = {'DEFAULT_CLOSED'}

    @boxed
    def draw(self, context):
        _draw_places(self.layout, context, _system_places()[1], 'FILE_FOLDER')


class PROPERTIES_PT_video_lib_favorites(VideoPlacesPanel, Panel):
    bl_label = "Favorites"

    @boxed
    def draw(self, context):
        own = _load()["favorites"]
        places = _merge([("", p) for p in own], _browser_places("[Bookmarks]"))
        _draw_places(self.layout, context, places, 'BOOKMARKS', {_norm(p) for p in own})
        self.layout.operator("sequencer.library_favorite", text="Add Current Folder", icon='ZOOMIN')


class PROPERTIES_PT_video_lib_recent(VideoPlacesPanel, Panel):
    bl_label = "Recents"
    bl_options = {'DEFAULT_CLOSED'}

    @boxed
    def draw(self, context):
        places = _merge([("", p) for p in _load()["recent"]], _browser_places("[Recent]"))
        _draw_places(self.layout, context, places[:RECENT], 'BOOKMARKS')


class PROPERTIES_PT_video_lib_media(Panel):
    bl_label = "Media"
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "video"

    @classmethod
    def poll(cls, context):
        return context.window_manager.ae_video_section == 'MEDIA'

    @boxed
    def draw(self, context):
        layout = self.layout
        wm = context.window_manager
        scene = context.scene

        # os discos ficam no alto do painel: a ordem de paineis separados fica presa ao que o arquivo salvou
        _draw_places(layout, context, _system_places()[0], 'DISK_DRIVE')

        row = layout.row(align=True)
        row.prop(scene, "ae_media_folder", text="")
        row.operator("sequencer.library_folder_up", text="", icon='FILE_PARENT')
        row.operator("sequencer.library_browse", text="", icon='FILESEL')
        layout.row().prop(wm, "ae_media_kind", expand=True)
        layout.prop(wm, "ae_media_search", text="", icon='VIEWZOOM')

        folder = _folder(context)
        if not folder:
            layout.label(text="Choose a folder or save the project", icon='INFO')
            return
        if not scene.ae_media_folder:
            layout.label(text="Showing the project folder", icon='FILE_BLEND')

        try:
            subfolders = sorted((n for n in os.listdir(folder)
                                 if not n.startswith((".", "__")) and os.path.isdir(os.path.join(folder, n))),
                                key=_natural)
        except OSError:
            subfolders = []
        if subfolders:
            flow = layout.column_flow(columns=2, align=True)
            for name in subfolders[:12]:
                op = flow.operator("wm.context_set_string", text=name, icon_value=vicons.icon('folder'), translate=False)
                op.data_path = "scene.ae_media_folder"
                op.value = os.path.join(folder, name, "")

        page, pages, shown = _page(context)
        if not shown:
            layout.label(text="No media in this folder", icon='INFO')
            return

        # miniatura grande do arquivo escolhido; clicar abre a grade da pagina (som nao tem)
        if any(kind != 'SOUND' for _, _, kind in shown):
            layout.template_icon_view(wm, "ae_media_selected", show_labels=True, scale=6.0, image_aspect=0.5625)
            selected = wm.ae_media_selected
            if selected and _kind(selected) != 'SOUND':
                layout.operator("sequencer.library_add", icon='ZOOMIN').filepath = selected

        col = layout.column(align=True)
        for name, path, kind in shown:
            row = col.row(align=True)
            icon = _icon(path, kind)
            row.template_drag_file(path, name, icon or _icon_id(_ICONS[kind]))
            row.operator("sequencer.library_add", text="", icon='ZOOMIN').filepath = path

        if pages > 1:
            row = layout.row()
            row.prop(wm, "ae_media_page")
            row.label(text=iface_("of %d") % pages, translate=False)
        layout.operator("sequencer.library_add_images", icon_value=vicons.icon('images'))


_undo_folders = {}


# a pasta fica salva na cena, mas navegar nao e uma edicao: desfazer nao deve voltar de pasta
@persistent
def _keep_folders(_dummy):
    _undo_folders.clear()
    _undo_folders.update((scene.name, scene.ae_media_folder) for scene in bpy.data.scenes)


@persistent
def _restore_folders(_dummy):
    for scene in bpy.data.scenes:
        folder = _undo_folders.get(scene.name)
        if folder is not None and folder != scene.ae_media_folder:
            scene.ae_media_folder = folder


def _undo_handlers():
    handlers = bpy.app.handlers
    return ((handlers.undo_pre, _keep_folders), (handlers.redo_pre, _keep_folders),
            (handlers.undo_post, _restore_folders), (handlers.redo_post, _restore_folders))


def register_extra():
    for handlers, function in _undo_handlers():
        handlers.append(function)
    bpy.types.Scene.ae_media_folder = StringProperty(
        name="Media Folder", description="Folder listed in the Media section")
    wm = bpy.types.WindowManager
    wm.ae_media_kind = EnumProperty(
        name="Show", update=_first_page,
        items=(('ALL', "All", ""), ('IMAGE', "Images", ""), ('MOVIE', "Videos", ""), ('SOUND', "Audio", "")))
    wm.ae_media_search = StringProperty(name="Search", update=_first_page, options={'TEXTEDIT_UPDATE'})
    wm.ae_media_page = IntProperty(name="Page", default=1, min=1)
    wm.ae_media_selected = EnumProperty(name="File", items=_selected_items)


def unregister_extra():
    global _previews
    for handlers, function in _undo_handlers():
        if function in handlers:
            handlers.remove(function)
    del bpy.types.Scene.ae_media_folder
    for name in ("kind", "search", "page", "selected"):
        delattr(bpy.types.WindowManager, "ae_media_" + name)
    if _previews is not None:
        bpy.utils.previews.remove(_previews)
        _previews = None
    _listing[0] = _items[0] = None


classes = (
    SequencerLibraryAdd,
    SequencerLibraryAddImages,
    SequencerLibraryFolderUp,
    SequencerLibraryBrowse,
    SequencerLibraryFavorite,
    PROPERTIES_PT_video_lib_recent,
    PROPERTIES_PT_video_lib_system,
    PROPERTIES_PT_video_lib_favorites,
    PROPERTIES_PT_video_lib_media,
)
