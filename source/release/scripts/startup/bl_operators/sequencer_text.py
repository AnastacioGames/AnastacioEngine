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

# Galeria de estilos de texto (com miniaturas) e a barrinha de fonte, cor e tamanho sobre o preview.

import os

import bpy
import bpy.utils.previews
from bpy.app.translations import pgettext_iface as iface_
from bpy.types import Operator
from bpy.props import EnumProperty, StringProperty

from bl_operators import sequencer_float as floating
from bl_operators import sequencer_preview as preview
from bl_ui import video_icons as vicons

BAR = (("A -", "smaller"), ("A +", "bigger"), ("Color", "color"), ("Font", "font"), ("Style", "style"))

_previews = None
_items = []


# -- miniaturas -----------------------------------------------------------------------------------

def render_previews():
    global _previews
    if _previews is not None:
        return
    _previews = bpy.utils.previews.new()
    del _items[:]
    # o render usa o quadro atual da janela: as amostras sao postas nele
    now = bpy.context.scene.frame_current
    temp = bpy.data.scenes.new("_previas")
    try:
        render = temp.render
        render.resolution_x, render.resolution_y, render.resolution_percentage = 320, 180, 100
        render.use_sequencer = True
        render.image_settings.file_format = 'PNG'
        ed = temp.sequence_editor_create()
        back = ed.sequences.new_effect("back", 'COLOR', 1, frame_start=now - 1, frame_end=now + 10)
        back.color = (0.16, 0.22, 0.32)
        for index, (key, label, values) in enumerate(floating.TEXT_STYLES):
            text = ed.sequences.new_effect("text", 'TEXT', 2, frame_start=now - 1, frame_end=now + 10)
            text.blend_type = 'ALPHA_OVER'
            text.text = "Texto"
            floating.apply_style(temp, text, values)
            # na miniatura o texto precisa ser maior que no video para dar para ler
            small = text.font_size
            text.font_size = max(22, int(180 * values['font'] * 2.2))
            for name in ("outline_width", "glow_size", "effect_size"):
                setattr(text, name, getattr(text, name) * text.font_size / small)
            temp.frame_set(now)
            out = os.path.join(bpy.app.tempdir, "text_%s.png" % key)
            render.filepath = out
            bpy.ops.render.render(write_still=True, scene=temp.name)
            _previews.load(key, out, 'IMAGE')
            _items.append((key, iface_(label), "", _previews[key].icon_id, index))
            ed.sequences.remove(text)
    finally:
        bpy.data.scenes.remove(temp, do_unlink=True)


class SequencerTextPreviews(Operator):
    """Draw a sample of each text style"""

    bl_idname = "sequencer.text_previews"
    bl_label = "Show Text Styles"
    bl_options = {'INTERNAL'}

    def execute(self, context):
        render_previews()
        context.area.tag_redraw()
        return {'FINISHED'}


def _enum_items(_self, _context):
    return _items


def _picked(wm, context):
    try:
        if bpy.ops.sequencer.text_style(style=wm.ae_text_style) == {'FINISHED'}:
            bpy.ops.ed.undo_push(message="Sequencer: estilo de texto")
    except RuntimeError:
        pass  # o operador ja mostrou o motivo


def draw_gallery(layout, context):
    wm = context.window_manager
    if _items:
        layout.label(text="Click a style to apply it:")
        layout.template_icon_view(wm, "ae_text_style", show_labels=True, scale=8.0, image_aspect=0.5625)
        # escolher na galeria o mesmo estilo de antes nao chama nada: o botao aplica o que esta nela
        layout.operator("sequencer.text_style", text="Apply to This Text").style = wm.ae_text_style
    else:
        layout.operator("sequencer.text_previews", icon_value=vicons.icon('preview'))
    layout.operator("sequencer.text_style", text="Use this style in all texts").style = 'COPY_ALL'


# -- barrinha sobre o preview ---------------------------------------------------------------------

def bar_rects(context):
    """Botoes em cima (ou embaixo) do texto ativo no preview: (x, y, largura, altura, rotulo, acao)."""
    scene, region = context.scene, context.region
    if (not context.window_manager.sequencer_show_floating or scene.sequence_editor is None or
            region is None or region.type != 'PREVIEW' or context.space_data.display_mode != 'IMAGE'):
        return []
    seq = preview._active(scene)
    if seq is None or seq.type != 'TEXT' or seq.lock or seq not in preview.visible_strips(scene):
        return []
    scale = floating.ui_scale(context)
    margin = int(6 * scale)
    x1, y1, _x2, y2 = preview.box_of(scene, seq)
    left, top = preview.to_region(context, x1, y2)
    bottom = preview.to_region(context, x1, y1)[1]
    row = floating.layout_bar(context, BAR, 0, 0, scale)
    width, height = row[-1][0] + row[-1][2], row[0][3]
    x = max(margin, min(int(left), region.width - width - margin))
    y = int(top) + margin * 2
    if y + height > region.height - margin:
        y = int(bottom) - height - margin * 2
    y = max(margin, min(y, region.height - height - margin))
    return [(x + bx, y, w, h, label, action) for bx, _by, w, h, label, action in row]


def action_at(context, mx, my):
    for x, y, w, h, _label, action in bar_rects(context):
        if x <= mx <= x + w and y <= my <= y + h:
            return action
    return None


def run(context, action):
    """Executa um botao da barrinha; {'FINISHED'} quando mudou algo que precisa de passo de desfazer."""
    seq = preview._active(context.scene)
    if action in {"smaller", "bigger"}:
        step = max(2, int(round(seq.font_size * 0.1)))
        seq.font_size = max(8, min(1000, seq.font_size + (step if action == "bigger" else -step)))
        context.area.tag_redraw()
        return {'FINISHED'}
    bpy.ops.sequencer.text_popup('INVOKE_DEFAULT', kind=action.upper(), strip=seq.name)
    return {'CANCELLED'}  # a janela cria os proprios passos de desfazer


class SequencerTextPopup(Operator):
    """Color, font or style of the text"""

    bl_idname = "sequencer.text_popup"
    bl_label = "Text"
    bl_options = {'INTERNAL'}

    kind: EnumProperty(items=(('COLOR', "Color", ""), ('FONT', "Font", ""), ('STYLE', "Style", "")))
    strip: StringProperty(options={'HIDDEN', 'SKIP_SAVE'})

    def invoke(self, context, event):
        return context.window_manager.invoke_popup(self, width=260)

    def draw(self, context):
        layout = self.layout
        seq = context.scene.sequence_editor.sequences_all.get(self.strip)
        if seq is None or seq.type != 'TEXT':
            return
        if self.kind == 'COLOR':
            layout.label(text="Text Color")
            layout.prop(seq, "color", text="")
            layout.prop(seq, "use_shadow")
            if seq.use_shadow:
                layout.prop(seq, "shadow_color", text="")
        elif self.kind == 'FONT':
            layout.label(text="Font")
            layout.template_ID(seq, "font", open="font.open", unlink="font.unlink")
        else:
            column = layout.column(align=True)
            column.operator_context = 'EXEC_DEFAULT'
            for key, label, _values in floating.TEXT_STYLES:
                column.operator("sequencer.text_style", text=label).style = key

    def execute(self, context):
        return {'FINISHED'}


def register_extra():
    bpy.types.WindowManager.ae_text_style = EnumProperty(name="Text Style", items=_enum_items, update=_picked)


def unregister_extra():
    global _previews
    del bpy.types.WindowManager.ae_text_style
    if _previews is not None:
        bpy.utils.previews.remove(_previews)
        _previews = None
    del _items[:]


classes = (
    SequencerTextPreviews,
    SequencerTextPopup,
)
