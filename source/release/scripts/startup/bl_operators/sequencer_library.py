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

import os

import bpy
import bpy.utils.previews
from bpy.app.translations import pgettext_iface as iface_
from bpy.types import Operator, Panel
from bpy.props import EnumProperty, IntProperty, StringProperty

from .sequencer_flow import _natural
from .sequencer_media import add_media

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


def _first_page(self, context):
    self.ae_media_page = 1


class SequencerLibraryAdd(Operator):
    """Put this file on the timeline at the playhead; the playhead moves to its end"""

    bl_idname = "sequencer.library_add"
    bl_label = "Add to Timeline"
    bl_options = {'REGISTER', 'UNDO', 'INTERNAL'}

    filepath = StringProperty(subtype='FILE_PATH', options={'SKIP_SAVE'})

    def execute(self, context):
        seq, message = add_media(context.scene, self.filepath)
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
        parent = os.path.dirname(_folder(context).rstrip("/\\"))
        context.scene.ae_media_folder = os.path.join(parent, "")
        return {'FINISHED'}


class PROPERTIES_PT_video_media(Panel):
    bl_label = "Media"
    bl_space_type = 'PROPERTIES'
    bl_region_type = 'WINDOW'
    bl_context = "video"

    @classmethod
    def poll(cls, context):
        return context.window_manager.ae_video_section == 'MEDIA'

    def draw(self, context):
        layout = self.layout
        wm = context.window_manager
        scene = context.scene

        row = layout.row(align=True)
        row.operator("sequencer.library_folder_up", text="", icon='FILE_PARENT')
        row.prop(scene, "ae_media_folder", text="")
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
                op = flow.operator("wm.context_set_string", text=name, icon='FILE_FOLDER', translate=False)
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
            if icon:
                row.label(text=name, icon_value=icon, translate=False)
            else:
                row.label(text=name, icon=_ICONS[kind], translate=False)
            row.operator("sequencer.library_add", text="", icon='ZOOMIN').filepath = path

        if pages > 1:
            row = layout.row()
            row.prop(wm, "ae_media_page")
            row.label(text=iface_("of %d") % pages, translate=False)
        layout.operator("sequencer.library_add_images", icon='IMASEL')


def register_extra():
    bpy.types.Scene.ae_media_folder = StringProperty(
        name="Media Folder", subtype='DIR_PATH', description="Folder listed in the Media section")
    wm = bpy.types.WindowManager
    wm.ae_media_kind = EnumProperty(
        name="Show", update=_first_page,
        items=(('ALL', "All", ""), ('IMAGE', "Images", ""), ('MOVIE', "Videos", ""), ('SOUND', "Audio", "")))
    wm.ae_media_search = StringProperty(name="Search", update=_first_page, options={'TEXTEDIT_UPDATE'})
    wm.ae_media_page = IntProperty(name="Page", default=1, min=1)
    wm.ae_media_selected = EnumProperty(name="File", items=_selected_items)


def unregister_extra():
    global _previews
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
    PROPERTIES_PT_video_media,
)
