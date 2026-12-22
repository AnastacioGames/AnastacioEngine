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

# Botoes flutuantes da timeline do Sequencer e a edicao deles: apagar fechando o buraco, transicao,
# aparar no cursor, inserir/sobrescrever e a lamina.

import bpy
import bgl
import blf
from bpy.app.translations import pgettext_iface as iface_
from bpy.types import Menu, Operator
from bpy.props import BoolProperty, EnumProperty, FloatProperty, IntProperty, StringProperty

from bl_operators import sequencer_anim as anims
from bl_operators import sequencer_fade as fades
from bl_operators import sequencer_effects as effects
from bl_operators import sequencer_transition as transitions
from bl_ui import video_icons as vicons

# (rotulo, acao)
BAR_TIMELINE = (("+ Add", "add"), ("Undo", "undo"), ("Redo", "redo"), ("Blade", "blade"), ("Close Gap", "gap"),
                ("Fit All", "fit"), ("More", "more_timeline"))
BAR_STRIP = (("Cut Strip", "cut"), ("Duplicate", "duplicate"), ("Delete", "delete"), ("Delete and Close Gap", "ripple"),
             ("Speed", "speed"), ("Fade", "fade"), ("Transition", "transition"), ("Effects", "effects"),
             ("More", "more_strip"))

# botoes que abrem um menu
BAR_MENUS = {"add": "SEQUENCER_MT_float_add", "more_timeline": "SEQUENCER_MT_float_more",
             "more_strip": "SEQUENCER_MT_float_strip", "speed": "SEQUENCER_MT_float_speed"}
SPEEDS = (0.25, 0.5, 1.0, 1.5, 2.0, 4.0)


# icone de cada botao (as acoes que nao estao aqui usam o proprio nome)
ACTION_ICONS = {"sound": "note", "text": "title", "mute": "mute", "style": "text"}


def action_icon(action):
    name = ACTION_ICONS.get(action, action)
    return name if name in vicons.ICONS else None


def close_gap(scene, start, end):
    """Puxa para tras o que vem depois de um trecho que ficou vazio. Devolve o motivo se o buraco ficou."""
    strips = [s for s in fades.current_strips(scene) if anims.AUX not in s.keys()]  # os da animacao sao refeitos
    # com musica no trecho, a legenda segue a musica: fica no lugar e nao impede fechar
    music = any(s.type == 'SOUND' and s.frame_final_start < end and start < s.frame_final_end for s in strips)
    still = {'SOUND', 'TEXT'} if music else {'SOUND'}
    # so fecha se nada de imagem continua usando esse trecho (a musica nao conta)
    if any(s.type not in still and s.frame_final_start < end and start < s.frame_final_end for s in strips):
        return "another strip still covers that range, gap kept"
    later = sorted((s for s in strips if s.frame_final_start >= end and not getattr(s, "input_count", 0) and
                    not (music and s.type == 'TEXT')),
                   key=lambda s: s.frame_final_start)
    if any(s.lock for s in later):
        return "a later strip is locked, gap kept"
    # puxar uma strip para cima de outra que fica parada faria a engine troca-la de canal
    if any(a.channel == b.channel and a.frame_final_start - (end - start) < b.frame_final_end
           for a in later for b in strips if b not in later and b.frame_final_end <= a.frame_final_start):
        return "a following strip would hit another one, gap kept"
    for s in later:
        s.frame_start -= end - start  # os keyframes da strip vao junto
    return None


def _zoom_in_meta(scene, strips):
    """Dentro de uma meta o zoom nao pode ser refeito: recusar antes de mudar qualquer coisa."""
    return bool(scene.sequence_editor.meta_stack) and any(effects.zoom_of(scene, s) or anims.INFO in s.keys()
                                                          for s in strips)


def _feeds_effect(scene, seq):
    zoom = effects.zoom_of(scene, seq)
    return any(s != zoom and seq in (getattr(s, "input_1", None), getattr(s, "input_2", None))
               for s in fades.current_strips(scene))


def _bare(scene, seq):
    """Tira animacao, zoom e fade para a strip poder mudar de tamanho; devolve o que _dress recoloca."""
    anim = anims.take(scene, seq)
    zoom = effects.zoom_state(scene, seq)
    if zoom:
        effects.apply_effect(scene, seq, 'NONE_ZOOM')
    fade = fades.fade_read(scene, seq)  # None: animacao propria, fica como esta
    if fade and (fade[0] or fade[1]):
        fades.fade_write(scene, seq, 0, 0, fade[2])
    return zoom, fade, anim


def _dress(scene, seq, zoom, fade, anim=None, keep_in=True, keep_out=True):
    if fade and (fade[0] or fade[1]):
        room = seq.frame_final_duration - 1
        fade_in = min(fade[0], room) if keep_in else 0
        fade_out = min(fade[1], room - fade_in) if keep_out else 0
        fades.fade_write(scene, seq, fade_in, fade_out, fade[2])
    if zoom:
        effects.put_zoom(scene, seq, zoom)
    anims.put(scene, seq, anim, keep_in, keep_out)


def _select_only(scene, strips):
    for s in scene.sequence_editor.sequences_all:
        s.select = False
    for s in strips:
        s.select = True


def cut_at(scene, seq, frame):
    """Corta uma strip no quadro; o zoom vale para as duas metades. Devolve a metade direita ou None."""
    seq = anims.base_of(scene, seq)
    if seq.lock or getattr(seq, "input_count", 0) or not seq.frame_final_start < frame < seq.frame_final_end:
        return None
    # os efeitos sao refeitos no corte: guardar so as strips do usuario
    selected = [s for s in fades.current_strips(scene) if s.select and s.type != 'TRANSFORM' and
                anims.AUX not in s.keys()]
    transitions.touch(scene, seq)
    zoom, fade, anim = _bare(scene, seq)
    before = {s.as_pointer() for s in fades.current_strips(scene)}
    channel = seq.channel
    _select_only(scene, [seq])
    bpy.ops.sequencer.cut(frame=frame, type='SOFT', side='BOTH')
    right = next((s for s in fades.current_strips(scene)
                  if s.as_pointer() not in before and s.channel == channel), None)
    # o corte atualiza a cena no meio do caminho e a transicao e refeita cedo demais: soltar de novo
    transitions.touch(scene, seq)
    _dress(scene, seq, zoom, fade, anim, keep_out=right is None)
    if right is not None:
        if transitions.INFO in right.keys():
            del right[transitions.INFO]  # a transicao fica na metade que comeca nela
        if anims.INFO in right.keys():
            del right[anims.INFO]
        _dress(scene, right, zoom, fade, anim, keep_in=False)
    _select_only(scene, [s for s in selected if s != seq] + [right or seq])
    scene.sequence_editor.active_strip = right or seq
    return right


class SequencerTrim(Operator):
    """Trim the selected strips at the current frame and close the hole"""

    bl_idname = "sequencer.trim_to_cursor"
    bl_label = "Trim to Cursor"
    bl_options = {'REGISTER', 'UNDO'}

    side: EnumProperty(items=(('START', "Start", ""), ('END', "End", "")))
    ripple: BoolProperty(name="Close Gap", default=True)

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def execute(self, context):
        scene = context.scene
        frame = scene.frame_current
        strips = [s for s in fades.current_strips(scene)
                  if s.select and not s.lock and not getattr(s, "input_count", 0) and anims.AUX not in s.keys() and
                  s.frame_final_start < frame < s.frame_final_end]
        if not strips:
            self.report({'ERROR'}, iface_("Put the playhead inside the selected strip"))
            return {'CANCELLED'}
        if _zoom_in_meta(scene, strips):
            self.report({'ERROR'}, iface_("Leave the meta strip to trim a strip with zoom"))
            return {'CANCELLED'}
        if self.side == 'START':
            start, end = min(s.frame_final_start for s in strips), frame
        else:
            start, end = frame, max(s.frame_final_end for s in strips)
        for s in strips:
            saved = _bare(scene, s)
            if self.side == 'START':
                s.frame_final_start = frame
            else:
                s.frame_final_end = frame
            _dress(scene, s, *saved)
        if self.ripple:
            kept = close_gap(scene, start, end)
            if kept:
                self.report({'INFO'}, iface_("Trimmed; %s") % iface_(kept))
            elif self.side == 'START':
                scene.frame_current = start
        return {'FINISHED'}


class SequencerCutToCursor(Operator):
    """Move the nearest cut of the active strip to the current frame; the neighbor follows, nothing else moves"""

    bl_idname = "sequencer.cut_to_cursor"
    bl_label = "Move Cut Here"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def execute(self, context):
        scene = context.scene
        ed = scene.sequence_editor
        seq = anims.base_of(scene, ed.active_strip)
        strips = [s for s in fades.current_strips(scene) if anims.AUX not in s.keys()]
        if seq is None or seq not in strips or seq.lock or getattr(seq, "input_count", 0):
            self.report({'ERROR'}, iface_("Select an unlocked strip"))
            return {'CANCELLED'}
        frame = scene.frame_current
        at_start = abs(frame - seq.frame_final_start) <= abs(frame - seq.frame_final_end)
        edge = seq.frame_final_start if at_start else seq.frame_final_end
        other = next((s for s in strips if s != seq and s.channel == seq.channel and
                      not getattr(s, "input_count", 0) and
                      (s.frame_final_end if at_start else s.frame_final_start) == edge), None)
        left, right = (other, seq) if at_start else (seq, other)
        if frame == edge:
            return {'CANCELLED'}
        if other is not None and other.lock:
            self.report({'ERROR'}, iface_("The neighbor strip is locked"))
            return {'CANCELLED'}
        if ((left is not None and frame <= left.frame_final_start) or
                (right is not None and frame >= right.frame_final_end)):
            self.report({'ERROR'}, iface_("Put the playhead between the start of one strip and the end of the next"))
            return {'CANCELLED'}
        if other is None:
            # sem vizinha: a ponta anda sozinha, se o caminho estiver livre
            low, high = (frame, edge) if at_start else (edge, frame)
            if any(s != seq and s.channel == seq.channel and s.frame_final_start < high and low < s.frame_final_end
                   for s in strips):
                self.report({'ERROR'}, iface_("Another strip is in the way"))
                return {'CANCELLED'}
        changing = [s for s in (left, right) if s is not None]
        if _zoom_in_meta(scene, changing):
            self.report({'ERROR'}, iface_("Leave the meta strip to move the cut of a strip with zoom"))
            return {'CANCELLED'}
        saved = [_bare(scene, s) for s in changing]
        # primeiro encolhe, depois cresce: sobrepostas, a engine trocaria uma de canal
        steps = [(left, "frame_final_end"), (right, "frame_final_start")]
        if frame > edge:
            steps.reverse()
        for strip, prop in steps:
            if strip is not None:
                setattr(strip, prop, frame)
        for strip, state in zip(changing, saved):
            _dress(scene, strip, *state)
        return {'FINISHED'}


class SequencerPlace(Operator):
    """Move the active strip to the current frame, pushing the next ones or replacing what is there"""

    bl_idname = "sequencer.place_at_cursor"
    bl_label = "Place at Cursor"
    bl_options = {'REGISTER', 'UNDO'}

    mode: EnumProperty(items=(('INSERT', "Insert", ""), ('OVERWRITE', "Overwrite", "")))

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def execute(self, context):
        scene = context.scene
        ed = scene.sequence_editor
        seq = anims.base_of(scene, ed.active_strip)
        strips = [s for s in fades.current_strips(scene) if anims.AUX not in s.keys()]
        if seq is None or seq not in strips or seq.lock or getattr(seq, "input_count", 0):
            self.report({'ERROR'}, iface_("Select an unlocked strip"))
            return {'CANCELLED'}
        frame = scene.frame_current
        old_start, old_end = seq.frame_final_start, seq.frame_final_end
        length = old_end - old_start
        others = [s for s in strips if s != seq and not getattr(s, "input_count", 0)]
        if frame == old_start:
            return {'CANCELLED'}
        if _zoom_in_meta(scene, strips):
            self.report({'ERROR'}, iface_("Leave the meta strip first: a strip in it has zoom"))
            return {'CANCELLED'}

        if self.mode == 'INSERT':
            if old_start < frame < old_end:
                self.report({'ERROR'}, iface_("The playhead is inside the strip being moved"))
                return {'CANCELLED'}
            if any(s.channel == seq.channel and s.frame_final_start < frame < s.frame_final_end for s in others):
                self.report({'ERROR'}, iface_("Put the playhead on a cut (or cut there first)"))
                return {'CANCELLED'}
            if any(s.lock and s.frame_final_end > min(frame, old_start) for s in others):
                self.report({'ERROR'}, iface_("A locked strip is in the way"))
                return {'CANCELLED'}
            # a strip espera no fim enquanto o lugar antigo fecha e o novo abre
            seq.frame_start += max(s.frame_final_end for s in strips) + length - old_start
            if close_gap(scene, old_start, old_end) is None and frame >= old_end:
                frame -= length
            for s in sorted((s for s in others if s.frame_final_start >= frame),
                            key=lambda s: s.frame_final_start, reverse=True):
                s.frame_start += length
        else:
            end = frame + length
            hit = [s for s in others
                   if s.channel == seq.channel and s.frame_final_start < end and frame < s.frame_final_end]
            if any(s.lock for s in hit):
                self.report({'ERROR'}, iface_("A locked strip is in the way"))
                return {'CANCELLED'}
            if any(s.frame_final_start < frame and s.frame_final_end > end for s in hit):
                self.report({'ERROR'}, iface_("It would land in the middle of a longer strip; cut it first"))
                return {'CANCELLED'}
            covered = [s for s in hit if s.frame_final_start >= frame and s.frame_final_end <= end]
            for s in covered:
                anims.take(scene, s)
            if any(_feeds_effect(scene, s) for s in covered):
                self.report({'ERROR'}, iface_("A strip to be replaced is used by an effect; remove the effect first"))
                return {'CANCELLED'}
            # a strip sai do caminho antes: sobreposta, a engine trocaria de canal a que esta sendo aparada
            seq.frame_start += max(s.frame_final_end for s in strips) + length - old_start
            for s in hit:
                if s in covered:
                    continue
                saved = _bare(scene, s)
                if s.frame_final_start < frame:
                    s.frame_final_end = frame
                else:
                    s.frame_final_start = end
                _dress(scene, s, *saved)
            if covered:
                for s in covered:
                    if effects.zoom_of(scene, s) is not None:
                        effects.apply_effect(scene, s, 'NONE_ZOOM')
                _select_only(scene, covered)
                bpy.ops.sequencer.delete()
        seq.frame_start += frame - seq.frame_final_start
        _select_only(scene, [seq])
        ed.active_strip = seq
        scene.frame_end = max(scene.frame_end, max(s.frame_final_end for s in fades.current_strips(scene)) - 1)
        return {'FINISHED'}


class SequencerBlade(Operator):
    """Click on a strip to cut it there; right click or Esc leaves"""

    bl_idname = "sequencer.blade"
    bl_label = "Blade"
    bl_options = {'INTERNAL'}

    @classmethod
    def poll(cls, context):
        return fades.SequencerFadeDrag.poll(context)

    def invoke(self, context, event):
        context.window.cursor_modal_set('KNIFE')
        context.area.header_text_set(iface_("Blade: click a strip to cut it  |  Esc or right click: leave"))
        context.window_manager.modal_handler_add(self)
        return {'RUNNING_MODAL'}

    def finish(self, context):
        context.window.cursor_modal_restore()
        context.area.header_text_set()
        return {'FINISHED'}

    def modal(self, context, event):
        if event.type in {'RIGHTMOUSE', 'ESC'} and event.value == 'PRESS':
            return self.finish(context)
        if event.type != 'LEFTMOUSE' or event.value != 'PRESS':
            return {'PASS_THROUGH'}
        region = context.region
        x, y = event.mouse_x - region.x, event.mouse_y - region.y
        if not (0 <= x < region.width and 0 <= y < region.height):
            return self.finish(context)
        scene = context.scene
        v2d = region.view2d
        exact, row = v2d.region_to_view(x, y)
        frame = int(round(exact))
        # gruda no cursor e nos marcadores
        near = 8 * ui_scale(context)
        for target in [scene.frame_current] + [m.frame for m in scene.timeline_markers]:
            if abs(v2d.view_to_region(target, row, clip=False)[0] - x) <= near:
                frame = target
                break
        seq = next((s for s in fades.current_strips(scene)
                    if s.channel == int(row) and not getattr(s, "input_count", 0) and
                    s.frame_final_start < frame < s.frame_final_end), None)
        if seq is None:
            # imagem com zoom: clicar no efeito corta a imagem de baixo
            zoom = next((s for s in fades.current_strips(scene)
                         if s.channel == int(row) and s.name.startswith(effects.ZOOM_PREFIX) and
                         s.frame_final_start < frame < s.frame_final_end), None)
            seq = effects.source_of(zoom) if zoom is not None else None
        if seq is not None and _zoom_in_meta(scene, [seq]):
            self.report({'ERROR'}, iface_("Leave the meta strip to cut a strip with zoom"))
        elif seq is not None:
            try:
                if cut_at(scene, seq, frame) is not None:
                    bpy.ops.ed.undo_push(message="Sequencer: blade")
            except RuntimeError as ex:
                self.report({'ERROR'}, str(ex).replace("Error: ", "").strip())
            context.area.tag_redraw()
        return {'RUNNING_MODAL'}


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
        for s in [s for s in strips if s.select and anims.AUX in s.keys()]:
            anims.base_of(scene, s).select = True  # apagar o efeito da animacao apaga a strip dele
        selected = [s for s in strips if s.select and not s.lock]
        if not selected:
            self.report({'ERROR'}, iface_("No unlocked strip selected"))
            return {'CANCELLED'}
        start = min(s.frame_final_start for s in selected)
        end = max(s.frame_final_end for s in selected)

        bpy.ops.sequencer.delete()

        kept = close_gap(scene, start, end)
        if kept:
            self.report({'INFO'}, iface_("Deleted; %s") % iface_(kept))
        return {'FINISHED'}


def ui_scale(context):
    system = context.user_preferences.system
    return system.dpi * system.pixel_size / 72.0


def wrap_bar(rects, max_width):
    """Divide uma barra em linhas que cabem em max_width; cada linha comeca no x da primeira."""
    rows = []
    for x, y, w, h, label, action in rects:
        if not rows or rows[-1][-1][0] + rows[-1][-1][2] + 2 + w - rows[0][0][0] > max_width:
            rows.append([(rects[0][0], y, w, h, label, action)])
        else:
            last = rows[-1][-1]
            rows[-1].append((last[0] + last[2] + 2, y, w, h, label, action))
    return rows


def _place(rows, x, y, step):
    """Poe as linhas de baixo para cima a partir de x, y (a primeira linha fica em cima)."""
    return [(x + bx - row[0][0], y + (len(rows) - 1 - number) * step, w, h, label, action)
            for number, row in enumerate(rows) for bx, _by, w, h, label, action in row]


def layout_bar(context, labels, x, y, scale):
    """Retangulos (x, y, largura, altura, rotulo, acao) de uma barra com canto inferior esquerdo em x, y."""
    blf.size(0, int(11 * scale), 72)
    height = int(20 * scale)
    rects = []
    for label, action in labels:
        label = iface_(label)
        width = int(blf.dimensions(0, label)[0] + 14 * scale)
        if action_icon(action):
            width += int(17 * scale)
        rects.append((x, y, width, height, label, action))
        x += width + 2
    return rects


def _clock(frames, fps):
    seconds = max(0.0, frames / fps)
    return "%d:%04.1f" % (int(seconds // 60), seconds % 60)


def button_rects(context):
    scene, region = context.scene, context.region
    if not context.window_manager.sequencer_show_floating:
        return []
    scale = ui_scale(context)
    margin = int(8 * scale)
    top = region.height - int(26 * scale)
    left_edge = int(30 * scale)
    rows = wrap_bar(layout_bar(context, BAR_TIMELINE, left_edge, top, scale), region.width - left_edge - margin)
    step = int(20 * scale) + 2
    top -= (len(rows) - 1) * step  # as linhas extras descem
    rects = _place(rows, left_edge, top, step)

    seq = scene.sequence_editor.active_strip if scene.sequence_editor else None
    if seq is None or not seq.select or seq not in list(fades.current_strips(scene)):
        return rects
    v2d = region.view2d
    left, above = v2d.view_to_region(seq.frame_final_start, seq.channel + fades.STRIP_TOP, clip=False)
    right = v2d.view_to_region(seq.frame_final_end, seq.channel, clip=False)[0]
    if right < 0 or left > region.width or above < 0 or above > region.height:
        return rects
    # texto troca "Effects" (so de imagem e video) por "Style"
    # texto troca "Effects" por "Style"; so video tem velocidade
    labels = tuple(("Style", "style") if action == "effects" and seq.type == 'TEXT' else (label, action)
                   for label, action in BAR_STRIP if action != "speed" or anims.base_of(scene, seq).type == 'MOVIE')
    bar = wrap_bar(layout_bar(context, labels, 0, 0, scale), region.width - 2 * margin)
    width = max(row[-1][0] + row[-1][2] for row in bar)
    x = max(margin, min(int(left), region.width - width - margin))
    y = int(above) + int(6 * scale)
    y = min(y, top - (len(bar) + 1) * step - int(4 * scale))
    fps = scene.render.fps / scene.render.fps_base
    info = iface_("%s  lasts %.1f s") % (_clock(seq.frame_final_start - scene.frame_start, fps),
                               seq.frame_final_duration / fps)
    label = layout_bar(context, ((info, ""),), x, y + len(bar) * step, scale)
    return rects + _place(bar, x, y, step) + label


def draw_button(region, x, y, w, h, label, action, scale, chosen=False):
    bgl.glEnable(bgl.GL_BLEND)
    hover = _hover == [region.as_pointer(), action]
    if chosen:
        bgl.glColor4f(0.85, 0.52, 0.12, 1.0)
    elif hover:
        bgl.glColor4f(0.30, 0.45, 0.68, 1.0)
    else:
        bgl.glColor4f(0.12, 0.12, 0.13, 0.94)
    bgl.glRecti(x, y, x + w, y + h)
    if hover or chosen:
        bgl.glColor4f(0.75, 0.83, 0.95, 1.0)
    else:
        bgl.glColor4f(0.45, 0.45, 0.48, 1.0)
    bgl.glBegin(bgl.GL_LINE_LOOP)
    for px, py in ((x, y), (x + w, y), (x + w, y + h), (x, y + h)):
        bgl.glVertex2i(px, py)
    bgl.glEnd()
    blf.size(0, int(11 * scale), 72)
    left = x + 7 * scale
    name = action_icon(action)
    if name:
        vicons.draw(name, x + 4 * scale, y + 2 * scale, int(16 * scale))
        left += 17 * scale
    blf.position(0, left, y + 6 * scale, 0)
    bgl.glColor4f(0.95, 0.95, 0.95, 1.0)
    blf.draw(0, label)


def draw_buttons():
    context = bpy.context
    region = context.region
    if region is None or region.type != 'WINDOW':
        return
    rects = button_rects(context)
    scale = ui_scale(context)
    bgl.glEnable(bgl.GL_BLEND)
    ed = context.scene.sequence_editor
    if ed is None or not len(fades.current_strips(context.scene)):
        hint = iface_("Drag videos, images or sounds here")
        blf.size(0, int(14 * scale), 72)
        width, height = blf.dimensions(0, hint)
        blf.position(0, (region.width - width) / 2, (region.height - height) / 2, 0)
        bgl.glColor4f(0.75, 0.75, 0.78, 1.0)
        blf.draw(0, hint)
    for x, y, w, h, label, action in rects:
        draw_button(region, x, y, w, h, label, action, scale)
    bgl.glDisable(bgl.GL_BLEND)
    bgl.glColor4f(0.0, 0.0, 0.0, 1.0)


def run_action(context, action):
    ops = bpy.ops.sequencer
    scene = context.scene
    if action in {"undo", "redo"}:
        # nada de usar o contexto depois: desfazer recarrega a cena
        getattr(bpy.ops.ed, action)()
        return {'CANCELLED'}
    if action == "video":
        ops.movie_strip_add('INVOKE_DEFAULT')
    elif action == "image":
        ops.image_strip_add('INVOKE_DEFAULT')
    elif action == "images":
        ops.add_images('INVOKE_DEFAULT')
    elif action == "subtitles":
        ops.import_subtitles('INVOKE_DEFAULT')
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
        chosen = []
        for s in [s for s in fades.current_strips(scene) if s.select]:
            s = anims.base_of(scene, s) if anims.AUX in s.keys() else s
            if s not in chosen:
                chosen.append(s)
        if _zoom_in_meta(scene, chosen):
            raise RuntimeError(iface_("Leave the meta strip to cut a strip with zoom"))
        cut = [cut_at(scene, s, scene.frame_current) for s in chosen]
        if not any(cut):
            return {'CANCELLED'}
    elif action in {"zoom_in", "zoom_out", "fit"}:
        if action == "fit":
            ops.view_all()
        elif action == "zoom_in":
            bpy.ops.view2d.zoom_in()
        else:
            # o zoom_out nao tem exec no C: sem INVOKE ele nao faz nada
            bpy.ops.view2d.zoom_out('INVOKE_DEFAULT')
        return {'CANCELLED'}  # so a vista muda: nada para desfazer
    elif action == "blade":
        ops.blade('INVOKE_DEFAULT')
        return {'CANCELLED'}  # cada corte cria o proprio passo de desfazer
    elif action in {"swap_left", "swap_right"}:
        ops.swap(side='LEFT' if action == "swap_left" else 'RIGHT')
    elif action in {"trim_start", "trim_end"}:
        return ops.trim_to_cursor(side='START' if action == "trim_start" else 'END')
    elif action == "roll":
        return ops.cut_to_cursor()
    elif action in {"insert", "overwrite"}:
        return ops.place_at_cursor(mode=action.upper())
    elif action == "duplicate":
        # a imagem com zoom e o efeito dela sao duplicados juntos
        for s in [s for s in fades.current_strips(scene) if s.select]:
            if anims.AUX in s.keys():
                s.select = False  # a copia refaz a propria animacao
                anims.base_of(scene, s).select = True
        for s in [s for s in fades.current_strips(scene) if s.select]:
            zoom = effects.zoom_of(scene, s)
            if zoom is not None:
                zoom.select = True
        ops.duplicate_move('INVOKE_DEFAULT')
    elif action == "delete":
        for s in [s for s in fades.current_strips(scene) if s.select and anims.AUX in s.keys()]:
            anims.base_of(scene, s).select = True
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
    elif action == "style":
        ops.text_style_popup('INVOKE_DEFAULT')
        return {'CANCELLED'}  # o estilo escolhido cria o proprio passo de desfazer
    elif action == "effects":
        ops.effect_gallery('INVOKE_DEFAULT')
        return {'CANCELLED'}  # cada efeito escolhido cria o proprio passo de desfazer
    return {'FINISHED'}


def _style(font, location, align_x='CENTER', align_y='BOTTOM', color=(1.0, 1.0, 1.0), shadow=(0.0, 0.0, 0.0),
           outline=None, glow=None, effect='NONE'):
    return dict(font=font, location=location, align_x=align_x, align_y=align_y, color=color, shadow=shadow,
                outline=outline, glow=glow, effect=effect)


TEXT_STYLES = (
    ('SUBTITLE', "Subtitle (bottom)", _style(0.055, (0.5, 0.08))),
    ('TITLE', "Title (center)", _style(0.11, (0.5, 0.5), align_y='CENTER')),
    ('TOP', "Subtitle at the top", _style(0.055, (0.5, 0.92), align_y='TOP')),
    ('CORNER', "Credit in the corner", _style(0.035, (0.04, 0.05), align_x='LEFT')),
    ('YELLOW', "Yellow subtitle", _style(0.06, (0.5, 0.08), color=(1.0, 0.85, 0.1))),
    ('HEADLINE', "Headline", _style(0.14, (0.5, 0.5), align_y='CENTER', color=(1.0, 0.55, 0.1),
                                    shadow=(0.15, 0.02, 0.0))),
    ('NEON', "Neon", _style(0.11, (0.5, 0.5), align_y='CENTER', color=(0.3, 1.0, 0.95), shadow=(0.8, 0.0, 0.6))),
    ('SOFT', "Soft caption", _style(0.05, (0.5, 0.18), color=(1.0, 0.94, 0.8), shadow=(0.2, 0.15, 0.1))),
    ('IMPACT', "Impact", _style(0.15, (0.5, 0.5), align_y='CENTER', shadow=(0.85, 0.05, 0.05))),
    ('DARK', "Dark smoke", _style(0.14, (0.5, 0.4), align_y='CENTER', color=(0.75, 0.72, 0.8),
                                  outline=(0.0, 0.0, 0.0), effect='SMOKE')),
    ('FIRE', "On fire", _style(0.15, (0.5, 0.4), align_y='CENTER', color=(1.0, 0.85, 0.35),
                               outline=(0.35, 0.02, 0.0), glow=(1.0, 0.35, 0.0), effect='FIRE')),
    ('GOLD', "Golden sparks", _style(0.14, (0.5, 0.5), align_y='CENTER', color=(1.0, 0.82, 0.3),
                                     outline=(0.35, 0.2, 0.0), glow=(0.55, 0.3, 0.0), effect='SPARKS')),
)


def apply_style(scene, seq, values):
    seq.font_size = max(8, min(1000, int(round(scene.render.resolution_y * values['font']))))
    for name in ("location", "align_x", "align_y"):
        setattr(seq, name, values[name])
    for name, value in (("color", values['color']), ("shadow_color", values['shadow'])):
        setattr(seq, name, (tuple(value) + (1.0,))[:len(getattr(seq, name))])
    seq.wrap_width = 0.9
    seq.use_shadow = True
    # medidas em pixels acompanham o tamanho da letra
    size = seq.font_size
    seq.shadow_offset, seq.shadow_blur = (0.04, 0.04), 0.0
    for name, width, amount in (("outline", "outline_width", 0.05), ("glow", "glow_size", 0.3)):
        setattr(seq, "use_" + name, values[name] is not None)
        setattr(seq, width, max(1.0, size * amount))
        if values[name] is not None:
            setattr(seq, name + "_color", tuple(values[name]) + (1.0,))
    seq.text_effect = values['effect']
    seq.effect_size, seq.effect_speed = size * 0.8, 1.0
    seq.smoke_color, seq.fire_color, seq.spark_color = (0.35, 0.315, 0.4025), (1.0, 0.5, 0.0), (1.0, 0.75, 0.2)


STYLE_PROPS = ("font_size", "location", "align_x", "align_y", "wrap_width", "use_shadow", "color", "shadow_color",
               "shadow_offset", "shadow_blur", "use_outline", "outline_color", "outline_width", "use_glow",
               "glow_color", "glow_size", "text_effect", "effect_size", "effect_speed",
               "smoke_color", "fire_color", "spark_color", "font")


class SequencerTextStyle(Operator):
    """Apply a text style to the active text, or copy the style of the active text to all the others"""

    bl_idname = "sequencer.text_style"
    bl_label = "Text Style"
    bl_options = {'REGISTER', 'UNDO'}

    style: EnumProperty(items=[(key, label, "") for key, label, _values in TEXT_STYLES] +
                        [('COPY_ALL', "Use this style in all texts", "")])

    @classmethod
    def poll(cls, context):
        ed = context.scene.sequence_editor
        return ed is not None and ed.active_strip is not None and ed.active_strip.type == 'TEXT'

    def execute(self, context):
        scene = context.scene
        seq = scene.sequence_editor.active_strip
        if self.style == 'COPY_ALL':
            others = [s for s in scene.sequence_editor.sequences_all if s.type == 'TEXT' and s != seq and not s.lock]
            for other in others:
                for name in STYLE_PROPS:
                    if hasattr(seq, name):
                        setattr(other, name, getattr(seq, name))
            self.report({'INFO'}, iface_("Style copied to %d texts") % len(others))
            return {'FINISHED'}
        if seq.lock:
            self.report({'ERROR'}, iface_("The strip is locked"))
            return {'CANCELLED'}
        values = next(v for key, _label, v in TEXT_STYLES if key == self.style)
        apply_style(scene, seq, values)
        return {'FINISHED'}


class SequencerTextStylePopup(Operator):
    """Choose a style for the active text"""

    bl_idname = "sequencer.text_style_popup"
    bl_label = "Text Styles"
    bl_options = {'INTERNAL'}

    @classmethod
    def poll(cls, context):
        return SequencerTextStyle.poll(context)

    def draw(self, context):
        layout = self.layout
        layout.label(text="Text Style", icon='FONT_DATA')
        column = layout.column(align=True)
        column.operator_context = 'EXEC_DEFAULT'
        for key, label, _values in TEXT_STYLES:
            column.operator("sequencer.text_style", text=label).style = key
        layout.operator_context = 'EXEC_DEFAULT'
        layout.operator("sequencer.text_style", text="Use this style in all texts").style = 'COPY_ALL'

    def invoke(self, context, event):
        return context.window_manager.invoke_popup(self, width=260)

    def execute(self, context):
        return {'FINISHED'}


class SequencerFloatingClick(Operator):
    """Floating buttons of the sequencer timeline"""

    bl_idname = "sequencer.floating_click"
    bl_label = "Sequencer Button"
    bl_options = {'INTERNAL'}

    action: StringProperty(options={'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        # vale tambem na timeline vazia, onde ainda nao ha sequence_editor
        space = context.space_data
        return (space is not None and space.type == 'SEQUENCE_EDITOR' and
                context.region is not None and context.region.type == 'WINDOW')

    def invoke(self, context, event):
        mx, my = event.mouse_region_x, event.mouse_region_y
        for x, y, w, h, _label, action in button_rects(context):
            if action and x <= mx <= x + w and y <= my <= y + h:
                if action in {"undo", "redo"}:
                    try:
                        run_action(context, action)
                    except RuntimeError:
                        pass  # nada para desfazer ou refazer
                    return {'FINISHED'}
                if action in BAR_MENUS:
                    # abrir so ao soltar: aberto no clique, o soltar ja escolhe o item sob o mouse
                    self.menu = BAR_MENUS[action]
                    context.window_manager.modal_handler_add(self)
                    return {'RUNNING_MODAL'}
                return _press(self, context, action)
        return {'PASS_THROUGH'}

    def modal(self, context, event):
        if event.type == 'LEFTMOUSE' and event.value == 'RELEASE':
            bpy.ops.wm.call_menu('INVOKE_DEFAULT', name=self.menu)
            return {'FINISHED'}
        if event.type in {'ESC', 'RIGHTMOUSE'}:
            return {'CANCELLED'}
        return {'RUNNING_MODAL'}


def _press(self, context, action):
    """Executa o botao. Operadores chamados daqui de dentro nao criam passo de desfazer: criar um por acao.
    Os que abrem janela ou arraste proprio criam o deles ao terminar."""
    try:
        done = run_action(context, action)
    except RuntimeError as ex:
        self.report({'ERROR'}, str(ex).replace("Error: ", "").strip())
        return {'CANCELLED'}
    if done == {'FINISHED'} and action not in {"video", "image", "images", "sound", "duplicate", "subtitles"}:
        bpy.ops.ed.undo_push(message="Sequencer: " + action)
    context.area.tag_redraw()
    return {'FINISHED'}


class SequencerFloatingAction(Operator):
    """Action of a floating button menu"""

    bl_idname = "sequencer.floating_action"
    bl_label = "Sequencer Button"
    bl_options = {'INTERNAL'}

    action: StringProperty(options={'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def execute(self, context):
        return _press(self, context, self.action)


def movie_of(context):
    seq = context.scene.sequence_editor.active_strip
    if seq is None:
        return None
    seq = anims.base_of(context.scene, seq)
    return seq if seq.type == 'MOVIE' else None


class SequencerSetSpeed(Operator):
    """Play the active video faster or slower; the strip gets shorter or longer"""

    bl_idname = "sequencer.set_speed"
    bl_label = "Speed"
    bl_options = {'REGISTER', 'UNDO'}

    speed: FloatProperty(name="Speed", default=1.0, min=0.1, max=10.0)
    strip: StringProperty(name="Strip", description="Strip name; empty uses the active strip",
                          options={'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def execute(self, context):
        scene = context.scene
        if self.strip:
            named = fades.current_strips(scene).get(self.strip)
            if named is None:
                self.report({'ERROR'}, iface_("Strip not found"))
                return {'CANCELLED'}
            # so troca a selecao depois de saber que serve
            seq = anims.base_of(scene, named)
            seq = seq if seq.type == 'MOVIE' else None
            if seq is not None and not seq.lock:
                scene.sequence_editor.active_strip = named
        else:
            seq = movie_of(context)
        if seq is None:
            self.report({'ERROR'}, iface_("Select a video strip"))
            return {'CANCELLED'}
        if seq.lock:
            self.report({'ERROR'}, iface_("The strip is locked"))
            return {'CANCELLED'}
        if abs(seq.playback_speed - self.speed) < 0.001:
            return {'CANCELLED'}
        if _zoom_in_meta(scene, [seq]):
            self.report({'ERROR'}, iface_("Leave the meta strip to change the speed of a strip with zoom"))
            return {'CANCELLED'}
        end = seq.frame_final_end
        grow = int(seq.frame_final_duration * seq.playback_speed / self.speed + 0.999) - seq.frame_final_duration
        later = []
        if grow > 0:
            # mais lento: o que vem depois anda para a frente, para nao ficar por cima
            others = [s for s in fades.current_strips(scene) if s != seq and anims.AUX not in s.keys() and
                      not getattr(s, "input_count", 0) and s.frame_final_start >= end]
            if any(s.channel == seq.channel and s.frame_final_start < end + grow for s in others):
                later = sorted((s for s in others if s.type != 'SOUND'),
                               key=lambda s: s.frame_final_start, reverse=True)
            if any(s.lock for s in later):
                self.report({'ERROR'}, iface_("A later strip is locked"))
                return {'CANCELLED'}
        transitions.touch(scene, seq)
        # o som de cada video que anda vai junto, para nao sair de sincronia
        videos = [s for s in fades.current_strips(scene)
                  if s.type == 'MOVIE' and s != seq and s.frame_final_start >= end]
        starts = {s.name: s.frame_start for s in videos}
        sounds = [(s, v) for v in videos for s in fades.current_strips(scene)
                  if s.type == 'SOUND' and not s.lock and s.frame_final_start >= end and s.sound and
                  bpy.path.abspath(s.sound.filepath) == bpy.path.abspath(v.filepath)]
        saved = _bare(scene, seq)
        for s in later:
            s.frame_start += grow
        seq.playback_speed = self.speed
        _dress(scene, seq, *saved)
        if seq.frame_final_end < end:
            kept = close_gap(scene, seq.frame_final_end, end)
            if kept:
                self.report({'INFO'}, iface_(kept))
        done = set()
        for sound, video in sounds:
            shift = video.frame_start - starts[video.name]
            if shift and sound.name not in done:
                sound.frame_start += shift
                done.add(sound.name)
        return {'FINISHED'}


class _FloatMenu:
    items = ()

    def draw(self, context):
        layout = self.layout
        layout.operator_context = 'EXEC_DEFAULT'
        for label, action in self.items:
            if label is None:
                layout.separator(factor=1)
            else:
                layout.operator("sequencer.floating_action", text=label).action = action


class SEQUENCER_MT_float_add(_FloatMenu, Menu):
    bl_label = "Add"
    items = (("Video", "video"), ("Image", "image"), ("Several Images", "images"), ("Sound", "sound"),
             ("Text", "text"), ("Subtitles", "subtitles"))


class SEQUENCER_MT_float_more(_FloatMenu, Menu):
    bl_label = "More"
    items = (("Add Mark", "marker"), ("Zoom -", "zoom_out"), ("Zoom +", "zoom_in"))


class SEQUENCER_MT_float_strip(_FloatMenu, Menu):
    bl_label = "More"
    items = (("Mute", "mute"), (None, None), ("\u25c0 Swap", "swap_left"), ("Swap \u25b6", "swap_right"), (None, None),
             ("Start at Cursor", "trim_start"), ("End at Cursor", "trim_end"), ("Move Cut Here", "roll"), (None, None),
             ("Insert at Cursor", "insert"), ("Overwrite at Cursor", "overwrite"))


class SEQUENCER_MT_float_speed(Menu):
    bl_label = "Speed"

    def draw(self, context):
        layout = self.layout
        layout.operator_context = 'EXEC_DEFAULT'
        seq = movie_of(context)
        for speed in SPEEDS:
            current = seq is not None and abs(seq.playback_speed - speed) < 0.001
            layout.operator("sequencer.set_speed", text="%gx" % speed, translate=False,
                            icon='RADIOBUT_ON' if current else 'RADIOBUT_OFF').speed = speed


class SequencerFloatingHover(Operator):
    """Highlight the floating button under the mouse"""

    bl_idname = "sequencer.floating_hover"
    bl_label = "Sequencer Button Highlight"
    bl_options = {'INTERNAL'}

    def invoke(self, context, event):
        area, region = context.area, context.region
        found = [0, ""]
        rects = []
        if area is not None and area.type == 'SEQUENCE_EDITOR' and region is not None:
            if region.type == 'WINDOW' and context.space_data.view_type != 'PREVIEW':
                rects = button_rects(context)
            elif region.type == 'PREVIEW':
                from bl_operators import sequencer_text as texts
                from bl_operators import sequencer_preview as previews
                rects = texts.bar_rects(context) + previews.proxy_rects(context)
        if rects:
            mx, my = event.mouse_x - region.x, event.mouse_y - region.y
            for x, y, w, h, _label, action in rects:
                if action and x <= mx <= x + w and y <= my <= y + h:
                    found = [region.as_pointer(), action]
                    break
        if found != _hover:
            old = _hover[0]
            _hover[:] = found
            # redesenha a timeline que ganhou e a que perdeu o realce
            for other in context.screen.areas:
                if other.type == 'SEQUENCE_EDITOR' and any(r.as_pointer() in {old, found[0]} for r in other.regions):
                    other.tag_redraw()
        return {'PASS_THROUGH'}


_keymaps = []
_draw_handle = []
_hover = [0, ""]  # regiao e acao do botao sob o mouse


def register_extra():
    bpy.types.WindowManager.sequencer_show_floating = BoolProperty(
        name="Floating Buttons", description="Show the buttons over the sequencer timeline", default=True)
    _draw_handle.append(bpy.types.SpaceSequenceEditor.draw_handler_add(draw_buttons, (), 'WINDOW', 'POST_PIXEL'))
    keyconfig = bpy.context.window_manager.keyconfigs.addon
    if keyconfig:
        km = keyconfig.keymaps.new(name="View2D")
        _keymaps.append((km, km.keymap_items.new("sequencer.floating_click", 'LEFTMOUSE', 'PRESS')))
        # no keymap da janela para ver tambem o mouse saindo da timeline
        km = keyconfig.keymaps.new(name="Window")
        _keymaps.append((km, km.keymap_items.new("sequencer.floating_hover", 'MOUSEMOVE', 'ANY')))


def unregister_extra():
    for handle in _draw_handle:
        bpy.types.SpaceSequenceEditor.draw_handler_remove(handle, 'WINDOW')
    _draw_handle.clear()
    for km, kmi in _keymaps:
        km.keymap_items.remove(kmi)
    _keymaps.clear()
    del bpy.types.WindowManager.sequencer_show_floating


classes = (
    SequencerTrim,
    SequencerCutToCursor,
    SequencerPlace,
    SequencerBlade,
    SequencerRippleDelete,
    SequencerTextStyle,
    SequencerTextStylePopup,
    SequencerFloatingClick,
    SequencerFloatingAction,
    SequencerSetSpeed,
    SEQUENCER_MT_float_add,
    SEQUENCER_MT_float_more,
    SEQUENCER_MT_float_strip,
    SEQUENCER_MT_float_speed,
    SequencerFloatingHover,
)
