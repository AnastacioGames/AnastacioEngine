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
import bpy
from bpy.props import EnumProperty
from bpy.types import Header, Operator, Panel, Menu, UIList


def _is_asset_browser(space):
    # A file selector opened from the Asset Browser reuses its area, so it is a
    # regular file selector (drives, bookmarks...) while an operator is active.
    return space.browse_mode == 'ASSETS' and space.active_operator is None


class FILEBROWSER_OT_rec_studio_tab(Operator):
    """Show only this kind of item in the Rec Studio library"""
    bl_idname = "file.rec_studio_tab"
    bl_label = "Rec Studio Tab"
    bl_options = {'INTERNAL'}

    tab = EnumProperty(items=(('GROUP', "Scenery", ""),
                              ('OBJECT', "Characters", ""),
                              ('ACTION', "Actions", "")))

    def execute(self, context):
        # filter_id is a set: its buttons toggle, but a tab must replace the others.
        context.space_data.params.filter_id = {self.tab}
        return {'FINISHED'}


class FILEBROWSER_HT_header(Header):
    bl_space_type = 'FILE_BROWSER'

    def draw(self, context):
        layout = self.layout

        st = context.space_data
        params = st.params

        if st.active_operator is None:
            layout.template_header()

        # In a video screen (one with a Sequencer) the file browser is a media browser.
        video = (st.active_operator is None and
                 any(area.type == 'SEQUENCE_EDITOR' for area in context.screen.areas))

        if _is_asset_browser(st):
            if video:
                layout.operator("sequencer.media_filter", text="Mídia", icon='SEQUENCE').kind = 'ALL'
            self.draw_asset_browser(context)
            return

        if video and params:
            self.draw_media(context)
            return

        layout.menu("FILEBROWSER_MT_view")

        row = layout.row(align=True)
        row.operator("file.previous", text="", icon='BACK')
        row.operator("file.next", text="", icon='FORWARD')
        row.operator("file.parent", text="", icon='FILE_PARENT')
        row.operator("file.refresh", text="", icon='FILE_REFRESH')

        layout.operator_context = 'EXEC_DEFAULT'
        layout.operator("file.directory_new", icon='NEWFOLDER', text="")

        layout.operator_context = 'INVOKE_DEFAULT'

        # can be None when save/reload with a file selector open
        if params:
            is_lib_browser = params.use_library_browsing

            layout.prop(params, "display_type", expand=True, text="")
            layout.prop(params, "sort_method", expand=True, text="")
            layout.prop(params, "show_hidden", text="", icon='FILE_HIDDEN')

        layout.separator_spacer()

        layout.template_running_jobs()

        if params:
            layout.prop(params, "use_filter", text="", icon='FILTER')

            row = layout.row(align=True)
            row.active = params.use_filter
            row.prop(params, "use_filter_folder", text="")

            if params.filter_glob:
                # if st.active_operator and hasattr(st.active_operator, "filter_glob"):
                #     row.prop(params, "filter_glob", text="")
                row.label(params.filter_glob)
            else:
                row.prop(params, "use_filter_blender", text="")
                row.prop(params, "use_filter_backup", text="")
                row.prop(params, "use_filter_image", text="")
                row.prop(params, "use_filter_movie", text="")
                row.prop(params, "use_filter_script", text="")
                row.prop(params, "use_filter_font", text="")
                row.prop(params, "use_filter_sound", text="")
                row.prop(params, "use_filter_text", text="")

            if is_lib_browser:
                row.prop(params, "use_filter_blendid", text="")
                if params.use_filter_blendid:
                    row.separator()
                    row.prop(params, "filter_id_category", text="")

            row.separator()
            row.prop(params, "filter_search", text="", icon='VIEWZOOM')

    def draw_media(self, context):
        # The area is narrow: icons only. Folder and file name fields are in the bar below the header.
        layout = self.layout
        params = context.space_data.params
        shown = (params.use_filter_image, params.use_filter_movie, params.use_filter_sound)
        configured = params.use_filter and params.display_type == 'THUMBNAIL' and not params.use_filter_blender

        # Back to the Asset Browser (the "Media" button of its header comes here).
        layout.prop_enum(context.space_data, "browse_mode", 'ASSETS', text="", icon='ASSET_MANAGER')

        layout.operator("sequencer.media_add", text="", icon='ZOOMIN')

        row = layout.row(align=True)
        for kind, text, icon, state in (('ALL', "Tudo", 'NONE', (True, True, True)),
                                        ('IMAGE', "", 'FILE_IMAGE', (True, False, False)),
                                        ('MOVIE', "", 'FILE_MOVIE', (False, True, False)),
                                        ('SOUND', "", 'FILE_SOUND', (False, False, True))):
            row.operator("sequencer.media_filter", text=text, icon=icon,
                         depress=configured and shown == state).kind = kind

        row = layout.row(align=True)
        row.operator("file.parent", text="", icon='FILE_PARENT')
        row.operator("file.refresh", text="", icon='FILE_REFRESH')
        row.operator("sequencer.media_project_folder", text="", icon='FILE_BLEND')
        layout.operator("sequencer.media_add_folder", text="", icon='IMASEL')

        layout.prop(params, "filter_search", text="", icon='VIEWZOOM')
        layout.separator_spacer()
        layout.template_running_jobs()

    def draw_asset_browser(self, context):
        layout = self.layout
        st = context.space_data
        params = st.params

        if context.screen.name.startswith("Rec Studio"):
            # Plain tabs, no technical menus.
            if params:
                row = layout.row(align=True)
                row.scale_x = 1.5
                for tab, text, icon in (('GROUP', "Scenery", 'WORLD'),
                                        ('OBJECT', "Characters", 'POSE_HLT'),
                                        ('ACTION', "Actions", 'ACTION')):
                    row.operator("file.rec_studio_tab", text=text, icon=icon,
                                 depress=params.filter_id == {tab}).tab = tab
                layout.prop(params, "filter_search", text="", icon='VIEWZOOM')
            return

        layout.menu("FILEBROWSER_MT_asset_view")

        row = layout.row(align=True)
        row.operator("file.parent", text="", icon='FILE_PARENT')
        row.operator("file.refresh", text="", icon='FILE_REFRESH')

        if params and st.asset_current_file:
            # Current File: only the materials of this file, applied as they are.
            layout.prop(params, "display_type", expand=True, text="")
            layout.label(text="Current File: Materials", icon='MATERIAL')
            layout.prop(params, "filter_search", text="", icon='VIEWZOOM')
        elif params:
            layout.prop(params, "display_type", expand=True, text="")
            row = layout.row(align=True)
            row.prop(params, "use_link", text="Link" if params.use_link else "Append",
                     icon='LINK_BLEND' if params.use_link else 'APPEND_BLEND', toggle=True)

            row = layout.row(align=True)
            row.prop_enum(params, "filter_id", 'OBJECT', text="")
            row.prop_enum(params, "filter_id", 'GROUP', text="")
            row.prop_enum(params, "filter_id", 'MATERIAL', text="")
            row.separator()
            row.prop(params, "filter_search", text="", icon='VIEWZOOM')

        layout.separator_spacer()

        layout.template_running_jobs()


class FILEBROWSER_UL_dir(UIList):
    def draw_item(self, context, layout, data, item, icon, active_data, active_propname, index):
        direntry = item
        # space = context.space_data
        icon = 'NONE'
        if active_propname == "system_folders_active":
            icon = 'DISK_DRIVE'
        if active_propname == "system_bookmarks_active":
            icon = 'BOOKMARKS'
        if active_propname == "bookmarks_active":
            icon = 'BOOKMARKS'
        if active_propname == "recent_folders_active":
            icon = 'FILE_FOLDER'
        if active_propname == "asset_libraries_active":
            icon = 'ASSET_MANAGER'

        if self.layout_type in {'DEFAULT', 'COMPACT'}:
            row = layout.row(align=True)
            row.enabled = direntry.is_valid
            # Non-editable entries would show grayed-out, which is bad in this specific case, so switch to mere label.
            if direntry.is_property_readonly("name"):
                row.label(text=direntry.name, icon=icon)
            else:
                row.prop(direntry, "name", text="", emboss=False, icon=icon)

        elif self.layout_type == 'GRID':
            layout.alignment = 'CENTER'
            layout.prop(direntry, "path", text="")

class FILEBROWSER_PT_bookmarks_volumes(Panel):
    bl_space_type = 'FILE_BROWSER'
    bl_region_type = 'TOOLS'
    bl_options = {'DEFAULT_CLOSED'}
    bl_category = "Bookmarks"
    bl_label = "Volumes"

    @classmethod
    def poll(cls, context):
        return not _is_asset_browser(context.space_data)

    def draw(self, context):
        layout = self.layout
        space = context.space_data

        if space.system_folders:
            row = layout.row()
            row.template_list("FILEBROWSER_UL_dir", "system_folders", space, "system_folders",
                              space, "system_folders_active", item_dyntip_propname="path", rows=1, maxrows=10)


class FILEBROWSER_PT_bookmarks_system(Panel):
    bl_space_type = 'FILE_BROWSER'
    bl_region_type = 'TOOLS'
    bl_category = "Bookmarks"
    bl_label = "System"

    @classmethod
    def poll(cls, context):
        return not _is_asset_browser(context.space_data) and not context.user_preferences.filepaths.hide_system_bookmarks

    def draw(self, context):
        layout = self.layout
        space = context.space_data

        if space.system_bookmarks:
            row = layout.row()
            row.template_list("FILEBROWSER_UL_dir", "system_bookmarks", space, "system_bookmarks",
                              space, "system_bookmarks_active", item_dyntip_propname="path", rows=1, maxrows=10)


class FILEBROWSER_MT_bookmarks_context_menu(Menu):
    bl_label = "Bookmarks Specials"

    def draw(self, context):
        layout = self.layout
        layout.operator("file.bookmark_cleanup", icon='X', text="Cleanup")

        layout.separator()
        layout.operator("file.bookmark_move", icon='TRIA_UP_BAR', text="Move To Top").direction = 'TOP'
        layout.operator("file.bookmark_move", icon='TRIA_DOWN_BAR', text="Move To Bottom").direction = 'BOTTOM'


class FILEBROWSER_PT_bookmarks_favorites(Panel):
    bl_space_type = 'FILE_BROWSER'
    bl_region_type = 'TOOLS'
    bl_category = "Bookmarks"
    bl_label = "Favorites"

    @classmethod
    def poll(cls, context):
        return not _is_asset_browser(context.space_data)

    def draw(self, context):
        layout = self.layout
        space = context.space_data

        if space.bookmarks:
            row = layout.row()
            num_rows = len(space.bookmarks)
            row.template_list("FILEBROWSER_UL_dir", "bookmarks", space, "bookmarks",
                              space, "bookmarks_active", item_dyntip_propname="path",
                              rows=(2 if num_rows < 2 else 4), maxrows=10)

            col = row.column(align=True)
            col.operator("file.bookmark_add", icon='ZOOMIN', text="")
            col.operator("file.bookmark_delete", icon='ZOOMOUT', text="")
            col.menu("FILEBROWSER_MT_bookmarks_context_menu", icon='DOWNARROW_HLT', text="")

            if num_rows > 1:
                col.separator()
                col.operator("file.bookmark_move", icon='TRIA_UP', text="").direction = 'UP'
                col.operator("file.bookmark_move", icon='TRIA_DOWN', text="").direction = 'DOWN'
        else:
            layout.operator("file.bookmark_add", icon='ZOOMIN')


class FILEBROWSER_PT_bookmarks_recents(Panel):
    bl_space_type = 'FILE_BROWSER'
    bl_region_type = 'TOOLS'
    bl_category = "Bookmarks"
    bl_options = {'DEFAULT_CLOSED'}
    bl_label = "Recents"

    @classmethod
    def poll(cls, context):
        return not _is_asset_browser(context.space_data) and not context.user_preferences.filepaths.hide_recent_locations

    def draw(self, context):
        layout = self.layout
        space = context.space_data

        if space.recent_folders:
            row = layout.row()
            row.template_list("FILEBROWSER_UL_dir", "recent_folders", space, "recent_folders",
                              space, "recent_folders_active", item_dyntip_propname="path", rows=1, maxrows=10)

            col = row.column(align=True)
            col.operator("file.reset_recent", icon='X', text="")


class FILEBROWSER_PT_advanced_filter(Panel):
    bl_space_type = 'FILE_BROWSER'
    bl_region_type = 'TOOLS'
    bl_category = "Filter"
    bl_label = "Advanced Filter"

    @classmethod
    def poll(cls, context):
        # only useful in append/link (library) context currently...
        space = context.space_data
        return not _is_asset_browser(space) and space.params.use_library_browsing

    def draw(self, context):
        layout = self.layout
        space = context.space_data
        params = space.params

        if params and params.use_library_browsing:
            layout.prop(params, "use_filter_blendid")
            if params.use_filter_blendid:
                layout.separator()
                col = layout.column()
                col.prop(params, "filter_id")


class FILEBROWSER_PT_asset_libraries(Panel):
    bl_space_type = 'FILE_BROWSER'
    bl_region_type = 'TOOLS'
    bl_category = "Assets"
    bl_label = "Asset Libraries"

    @classmethod
    def poll(cls, context):
        return _is_asset_browser(context.space_data)

    def draw(self, context):
        layout = self.layout
        space = context.space_data

        # Materials of the open file, shown without saving or marking anything.
        layout.prop(space, "asset_current_file", toggle=True)

        row = layout.row()
        if space.asset_libraries:
            row.template_list("FILEBROWSER_UL_dir", "asset_libraries", space, "asset_libraries",
                              space, "asset_libraries_active", item_dyntip_propname="path",
                              rows=2, maxrows=10)
        else:
            row.label(text="No library yet: add a folder")

        col = row.column(align=True)
        col.operator("file.asset_library_add", icon='ZOOMIN', text="")
        col.operator("file.asset_library_remove", icon='ZOOMOUT', text="")

        layout.operator("file.asset_library_browse", text="Add Library Folder...", icon='FILE_FOLDER')

        layout.separator()
        row = layout.row(align=True)
        row.operator("file.asset_previews_generate", text="Generate Previews", icon='IMAGE_COL')
        row.prop(context.window_manager, "asset_previews_auto", text="Auto")


class FILEBROWSER_PT_asset_directory(Panel):
    bl_space_type = 'FILE_BROWSER'
    bl_region_type = 'TOOLS'
    bl_category = "Assets"
    bl_label = "Folder"

    @classmethod
    def poll(cls, context):
        space = context.space_data
        # Current File has no folder.
        return _is_asset_browser(space) and space.params and not space.asset_current_file

    def draw(self, context):
        layout = self.layout
        params = context.space_data.params
        # The path bar above the files edits the folder; a browse button here would open
        # a second file selector, which is not allowed inside a File Browser.
        layout.label(text=params.directory, icon='FILE_FOLDER')
        layout.operator("file.bookmark_add", text="Bookmark Folder", icon='BOOKMARKS')


class FILEBROWSER_MT_asset_view(Menu):
    bl_label = "View"

    def draw(self, context):
        layout = self.layout
        params = context.space_data.params

        if params:
            layout.prop_menu_enum(params, "display_size")
            layout.prop_menu_enum(params, "sort_method")

        layout.separator()

        layout.menu("INFO_MT_area")


class FILEBROWSER_MT_view(Menu):
    bl_label = "View"

    def draw(self, context):
        layout = self.layout
        st = context.space_data
        params = st.params

        layout.prop_menu_enum(params, "display_size")
        layout.prop_menu_enum(params, "recursion_level")

        layout.separator()

        layout.menu("INFO_MT_area")


classes = (
    FILEBROWSER_OT_rec_studio_tab,
    FILEBROWSER_HT_header,
    FILEBROWSER_UL_dir,
    FILEBROWSER_PT_bookmarks_volumes,
    FILEBROWSER_PT_bookmarks_system,
    FILEBROWSER_MT_bookmarks_context_menu,
    FILEBROWSER_PT_bookmarks_favorites,
    FILEBROWSER_PT_bookmarks_recents,
    FILEBROWSER_PT_advanced_filter,
    FILEBROWSER_PT_asset_libraries,
    FILEBROWSER_PT_asset_directory,
    FILEBROWSER_MT_asset_view,
    FILEBROWSER_MT_view,
)

if __name__ == "__main__":  # only for live edit.
    from bpy.utils import register_class
    for cls in classes:
        register_class(cls)