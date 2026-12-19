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

# Botoes flutuantes da timeline do Sequencer, mais "apagar fechando o buraco" e "transicao".

import bpy
import bgl
import blf
from bpy.types import Operator
from bpy.props import BoolProperty, IntProperty, StringProperty

from bl_operators import sequencer_fade as fades
from bl_operators import sequencer_effects as effects

# (rotulo, acao)
BAR_TIMELINE = (("+ Imagem", "image"), ("+ Várias imagens", "images"), ("+ Som", "sound"), ("+ Texto", "text"), ("Marcar", "marker"),
                ("Fechar buraco", "gap"),
                ("Legendas", "subtitles"), ("Exportar vídeo", "export"))
BAR_STRIP = (("Cortar", "cut"), ("Duplicar", "duplicate"), ("Apagar", "delete"), ("Apagar e fechar", "ripple"),
             ("Mudo", "mute"), ("Fade", "fade"), ("Transição", "transition"),
             ("Efeitos", "effects"))


class SequencerRippleDelete(Operator):
    """Delete the selected strips and pull the following ones back to close the hole"""

    bl_idname = "sequencer.ripple_delete"
    bl_label = "Delete and Close Gap"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def execute(self, context):
        scene = context.scene
        strips = fades.current_strips(scene)
        selected = [s for s in strips if s.select and not s.lock]
        if not selected:
            self.report({'ERROR'}, "No unlocked strip selected")
            return {'CANCELLED'}
        start = min(s.frame_final_start for s in selected)
        end = max(s.frame_final_end for s in selected)

        bpy.ops.sequencer.delete()

        strips = fades.current_strips(scene)
        # so fecha se nada de imagem continua usando esse trecho (a musica nao conta)
        if any(s.type != 'SOUND' and s.frame_final_start < end and start < s.frame_final_end for s in strips):
            self.report({'INFO'}, "Deleted; another strip still covers that range, gap kept")
            return {'FINISHED'}
        later = sorted((s for s in strips if s.frame_final_start >= end and not getattr(s, "input_count", 0)),
                       key=lambda s: s.frame_final_start)
        if any(s.lock for s in later):
            self.report({'INFO'}, "Deleted; a later strip is locked, gap kept")
            return {'FINISHED'}
        for s in later:
            s.frame_start -= end - start  # os keyframes da strip vao junto
        return {'FINISHED'}


class SequencerTransition(Operator):
    """Cross fade the active strip over the strip that ends where it starts"""

    bl_idname = "sequencer.transition_add"
    bl_label = "Add Transition"
    bl_options = {'REGISTER', 'UNDO'}

    strip: StringProperty(name="Strip", description="Incoming strip; empty uses the active one",
                          options={'SKIP_SAVE'})
    frames: IntProperty(name="Frames", min=2, default=15)

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def execute(self, context):
        scene = context.scene
        ed = scene.sequence_editor
        seq = ed.sequences_all.get(self.strip) if self.strip else ed.active_strip
        if seq is None or seq.type not in {'IMAGE', 'MOVIE', 'TEXT', 'COLOR'} or seq.lock:
            self.report({'ERROR'}, "Select an unlocked image, movie, text or color strip")
            return {'CANCELLED'}
        strips = fades.current_strips(scene)
        start = seq.frame_final_start
        if not any(s != seq and s.type != 'SOUND' and s.frame_final_end == start for s in strips):
            self.report({'ERROR'}, "No strip ends where this one starts")
            return {'CANCELLED'}
        if seq.blend_type not in {'CROSS', 'ALPHA_OVER', 'REPLACE'}:
            self.report({'ERROR'}, "The transition would replace this strip's blend mode")
            return {'CANCELLED'}
        # o zoom sai durante a transicao e volta depois, no canal certo
        zoom = effects.zoom_of(scene, seq)
        zoom_key = None
        if zoom is not None:
            zoom_key = 'ZOOM_OUT' if effects.zoom_is_out(scene, zoom) else 'ZOOM_IN'
        fade = fades.fade_read(scene, seq)
        if fade is None:
            self.report({'ERROR'}, "This strip already has its own animation")
            return {'CANCELLED'}
        frames = min(self.frames, seq.frame_final_end - start - 1 - fade[1])
        if frames < 2:
            self.report({'ERROR'}, "Strip too short for a transition")
            return {'CANCELLED'}
        first, end = start - frames, seq.frame_final_end
        channel = next((c for c in range(seq.channel + 1, 33)
                        if not any(s.channel == c and s.frame_final_start < end and first < s.frame_final_end
                                   for s in strips)), None)
        if channel is not None and zoom_key:
            # o zoom volta acima da strip: precisa de mais um canal livre
            if not any(not any(s.channel == c and s != zoom and s.frame_final_start < end and first < s.frame_final_end
                               for s in strips) for c in range(channel + 1, 33)):
                channel = None
        if channel is None:
            self.report({'ERROR'}, "No free channel above this strip")
            return {'CANCELLED'}

        if zoom_key:
            effects.apply_effect(scene, seq, 'NONE_ZOOM')
        if fade[0] or fade[1]:
            fades.fade_write(scene, seq, 0, 0, fade[2])
        if seq.type == 'MOVIE' and seq.frame_offset_start < frames:
            self.report({'INFO'}, "Not enough footage before the cut: the first frame is held")
        seq.channel = channel
        seq.frame_final_start = first
        seq.blend_type = 'ALPHA_OVER'
        fades.fade_write(scene, seq, frames, fade[1], fade[2])
        if zoom_key:
            effects.apply_effect(scene, seq, zoom_key)
        return {'FINISHED'}


def ui_scale(context):
    system = context.user_preferences.system
    return system.dpi * system.pixel_size / 72.0


def layout_bar(context, labels, x, y, scale):
    """Retangulos (x, y, largura, altura, rotulo, acao) de uma barra com canto inferior esquerdo em x, y."""
    blf.size(0, int(11 * scale), 72)
    height = int(20 * scale)
    rects = []
    for label, action in labels:
        width = int(blf.dimensions(0, label)[0] + 14 * scale)
        rects.append((x, y, width, height, label, action))
        x += width + 2
    return rects


def button_rects(context):
    scene, region = context.scene, context.region
    if not context.window_manager.sequencer_show_floating or scene.sequence_editor is None:
        return []
    scale = ui_scale(context)
    margin = int(8 * scale)
    top = region.height - int(26 * scale)
    rects = layout_bar(context, BAR_TIMELINE, int(30 * scale), top, scale)

    seq = scene.sequence_editor.active_strip
    if seq is None or not seq.select or seq not in list(fades.current_strips(scene)):
        return rects
    v2d = region.view2d
    left, above = v2d.view_to_region(seq.frame_final_start, seq.channel + fades.STRIP_TOP, clip=False)
    right = v2d.view_to_region(seq.frame_final_end, seq.channel, clip=False)[0]
    if right < 0 or left > region.width or above < 0 or above > region.height:
        return rects
    bar = layout_bar(context, BAR_STRIP, 0, 0, scale)
    width = bar[-1][0] + bar[-1][2]
    x = max(margin, min(int(left), region.width - width - margin))
    y = int(above) + int(6 * scale)
    y = min(y, top - int(24 * scale))
    return rects + [(bx + x, y, w, h, label, action) for bx, _by, w, h, label, action in bar]


def draw_buttons():
    context = bpy.context
    region = context.region
    if region is None or region.type != 'WINDOW':
        return
    rects = button_rects(context)
    scale = ui_scale(context)
    bgl.glEnable(bgl.GL_BLEND)
    for x, y, w, h, label, _action in rects:
        bgl.glColor4f(0.12, 0.12, 0.13, 0.94)
        bgl.glRecti(x, y, x + w, y + h)
        bgl.glColor4f(0.45, 0.45, 0.48, 1.0)
        bgl.glBegin(bgl.GL_LINE_LOOP)
        for px, py in ((x, y), (x + w, y), (x + w, y + h), (x, y + h)):
            bgl.glVertex2i(px, py)
        bgl.glEnd()
        blf.size(0, int(11 * scale), 72)
        blf.position(0, x + 7 * scale, y + 6 * scale, 0)
        bgl.glColor4f(0.95, 0.95, 0.95, 1.0)
        blf.draw(0, label)
    bgl.glDisable(bgl.GL_BLEND)
    bgl.glColor4f(0.0, 0.0, 0.0, 1.0)


def run_action(context, action):
    ops = bpy.ops.sequencer
    scene = context.scene
    if action == "image":
        ops.image_strip_add('INVOKE_DEFAULT')
    elif action == "images":
        ops.add_images('INVOKE_DEFAULT')
    elif action == "subtitles":
        ops.import_subtitles('INVOKE_DEFAULT')
    elif action == "export":
        ops.export_video('INVOKE_DEFAULT')
    elif action == "sound":
        ops.sound_strip_add('INVOKE_DEFAULT')
    elif action == "text":
        ops.effect_strip_add('INVOKE_DEFAULT', type='TEXT', frame_start=scene.frame_current,
                             frame_end=scene.frame_current + 75)
    elif action == "marker":
        if any(m.frame == scene.frame_current for m in scene.timeline_markers):
            return {'CANCELLED'}
        scene.timeline_markers.new("F_%d" % scene.frame_current, frame=scene.frame_current)
    elif action == "gap":
        ops.gap_remove()
    elif action == "cut":
        ops.cut(frame=scene.frame_current, type='SOFT', side='BOTH')
    elif action == "duplicate":
        # a imagem com zoom e o efeito dela sao duplicados juntos
        for s in [s for s in fades.current_strips(scene) if s.select]:
            zoom = effects.zoom_of(scene, s)
            if zoom is not None:
                zoom.select = True
        ops.duplicate_move('INVOKE_DEFAULT')
    elif action == "delete":
        ops.delete()
    elif action == "ripple":
        ops.ripple_delete()
    elif action == "mute":
        seq = scene.sequence_editor.active_strip
        mute = not fades.fade_target(scene, seq).mute
        for s in [fades.fade_target(scene, s) for s in fades.current_strips(scene) if s.select]:
            s.mute = mute
    elif action == "fade":
        ops.fade_set(fade_in=15, fade_out=15)
    elif action == "transition":
        ops.transition_add()
    elif action == "effects":
        ops.effect_gallery('INVOKE_DEFAULT')
        return {'CANCELLED'}  # cada efeito escolhido cria o proprio passo de desfazer
    return {'FINISHED'}


class SequencerFloatingClick(Operator):
    """Floating buttons of the sequencer timeline"""

    bl_idname = "sequencer.floating_click"
    bl_label = "Sequencer Button"
    bl_options = {'INTERNAL'}

    action: StringProperty(options={'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        return fades.SequencerFadeDrag.poll(context)

    def invoke(self, context, event):
        mx, my = event.mouse_region_x, event.mouse_region_y
        for x, y, w, h, _label, action in button_rects(context):
            if x <= mx <= x + w and y <= my <= y + h:
                # operadores chamados daqui de dentro nao criam passo de desfazer: criar um por acao.
                # Os que abrem janela ou arraste proprio criam o deles ao terminar.
                try:
                    done = run_action(context, action)
                except RuntimeError as ex:
                    self.report({'ERROR'}, str(ex).replace("Error: ", "").strip())
                    return {'CANCELLED'}
                if done == {'FINISHED'} and action not in {"image", "images", "sound", "duplicate", "subtitles", "export"}:
                    bpy.ops.ed.undo_push(message="Sequencer: " + action)
                context.area.tag_redraw()
                return {'FINISHED'}
        return {'PASS_THROUGH'}


_keymaps = []
_draw_handle = []


def register_extra():
    bpy.types.WindowManager.sequencer_show_floating = BoolProperty(
        name="Floating Buttons", description="Show the buttons over the sequencer timeline", default=True)
    _draw_handle.append(bpy.types.SpaceSequenceEditor.draw_handler_add(draw_buttons, (), 'WINDOW', 'POST_PIXEL'))
    keyconfig = bpy.context.window_manager.keyconfigs.addon
    if keyconfig:
        km = keyconfig.keymaps.new(name="View2D")
        _keymaps.append((km, km.keymap_items.new("sequencer.floating_click", 'LEFTMOUSE', 'PRESS')))


def unregister_extra():
    for handle in _draw_handle:
        bpy.types.SpaceSequenceEditor.draw_handler_remove(handle, 'WINDOW')
    _draw_handle.clear()
    for km, kmi in _keymaps:
        km.keymap_items.remove(kmi)
    _keymaps.clear()
    del bpy.types.WindowManager.sequencer_show_floating


classes = (
    SequencerRippleDelete,
    SequencerTransition,
    SequencerFloatingClick,
)
