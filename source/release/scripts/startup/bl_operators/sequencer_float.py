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
from bpy.types import Operator
from bpy.props import BoolProperty, EnumProperty, IntProperty, StringProperty

from bl_operators import sequencer_fade as fades
from bl_operators import sequencer_effects as effects

# (rotulo, acao)
BAR_TIMELINE = (("+ Image", "image"), ("+ Several Images", "images"), ("+ Sound", "sound"), ("+ Text", "text"), ("Blade", "blade"), ("Add Mark", "marker"),
                ("Close Gap", "gap"),
                ("Subtitles", "subtitles"))
BAR_STRIP = (("Cut Strip", "cut"), ("Duplicate", "duplicate"), ("Delete", "delete"), ("Delete and Close Gap", "ripple"),
             ("Mute", "mute"), ("Fade", "fade"), ("Transition", "transition"),
             ("Effects", "effects"))
BAR_ARRANGE = (("◀ Swap", "swap_left"), ("Swap ▶", "swap_right"), ("Move Cut Here", "roll"), ("Start at Cursor", "trim_start"),
               ("End at Cursor", "trim_end"), ("Insert at Cursor", "insert"),
               ("Overwrite at Cursor", "overwrite"))


def close_gap(scene, start, end):
    """Puxa para tras o que vem depois de um trecho que ficou vazio. Devolve o motivo se o buraco ficou."""
    strips = list(fades.current_strips(scene))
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
    return bool(scene.sequence_editor.meta_stack) and any(effects.zoom_of(scene, s) for s in strips)


def _feeds_effect(scene, seq):
    zoom = effects.zoom_of(scene, seq)
    return any(s != zoom and seq in (getattr(s, "input_1", None), getattr(s, "input_2", None))
               for s in fades.current_strips(scene))


def _bare(scene, seq):
    """Tira zoom e fade para a strip poder mudar de tamanho; devolve o que _dress recoloca."""
    zoom = effects.zoom_state(scene, seq)
    if zoom:
        effects.apply_effect(scene, seq, 'NONE_ZOOM')
    fade = fades.fade_read(scene, seq)  # None: animacao propria, fica como esta
    if fade and (fade[0] or fade[1]):
        fades.fade_write(scene, seq, 0, 0, fade[2])
    return zoom, fade


def _dress(scene, seq, zoom, fade, keep_in=True, keep_out=True):
    if fade and (fade[0] or fade[1]):
        room = seq.frame_final_duration - 1
        fade_in = min(fade[0], room) if keep_in else 0
        fade_out = min(fade[1], room - fade_in) if keep_out else 0
        fades.fade_write(scene, seq, fade_in, fade_out, fade[2])
    if zoom:
        effects.put_zoom(scene, seq, zoom)


def _select_only(scene, strips):
    for s in scene.sequence_editor.sequences_all:
        s.select = False
    for s in strips:
        s.select = True


def cut_at(scene, seq, frame):
    """Corta uma strip no quadro; o zoom vale para as duas metades. Devolve a metade direita ou None."""
    if seq.lock or getattr(seq, "input_count", 0) or not seq.frame_final_start < frame < seq.frame_final_end:
        return None
    selected = [s for s in fades.current_strips(scene) if s.select]
    zoom, fade = _bare(scene, seq)
    before = {s.as_pointer() for s in fades.current_strips(scene)}
    channel = seq.channel
    _select_only(scene, [seq])
    bpy.ops.sequencer.cut(frame=frame, type='SOFT', side='BOTH')
    right = next((s for s in fades.current_strips(scene)
                  if s.as_pointer() not in before and s.channel == channel), None)
    _dress(scene, seq, zoom, fade, keep_out=right is None)
    if right is not None:
        _dress(scene, right, zoom, fade, keep_in=False)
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
                  if s.select and not s.lock and not getattr(s, "input_count", 0) and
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
            zoom, fade = _bare(scene, s)
            if self.side == 'START':
                s.frame_final_start = frame
            else:
                s.frame_final_end = frame
            _dress(scene, s, zoom, fade)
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
        seq = ed.active_strip
        strips = list(fades.current_strips(scene))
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
        for strip, (zoom, fade) in zip(changing, saved):
            _dress(scene, strip, zoom, fade)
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
        seq = ed.active_strip
        strips = list(fades.current_strips(scene))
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
            if any(_feeds_effect(scene, s) for s in covered):
                self.report({'ERROR'}, iface_("A strip to be replaced is used by an effect; remove the effect first"))
                return {'CANCELLED'}
            # a strip sai do caminho antes: sobreposta, a engine trocaria de canal a que esta sendo aparada
            seq.frame_start += max(s.frame_final_end for s in strips) + length - old_start
            for s in hit:
                if s in covered:
                    continue
                zoom, fade = _bare(scene, s)
                if s.frame_final_start < frame:
                    s.frame_final_end = frame
                else:
                    s.frame_final_start = end
                _dress(scene, s, zoom, fade)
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
            self.report({'ERROR'}, iface_("Select an unlocked image, movie, text or color strip"))
            return {'CANCELLED'}
        strips = fades.current_strips(scene)
        start = seq.frame_final_start
        if not any(s != seq and s.type != 'SOUND' and s.frame_final_end == start for s in strips):
            self.report({'ERROR'}, iface_("No strip ends where this one starts"))
            return {'CANCELLED'}
        if seq.blend_type not in {'CROSS', 'ALPHA_OVER', 'REPLACE'}:
            self.report({'ERROR'}, iface_("The transition would replace this strip's blend mode"))
            return {'CANCELLED'}
        # o zoom sai durante a transicao e volta depois, no canal certo
        zoom = effects.zoom_of(scene, seq)
        zoom_key = effects.zoom_state(scene, seq)
        fade = fades.fade_read(scene, seq)
        if fade is None:
            self.report({'ERROR'}, iface_("This strip already has its own animation"))
            return {'CANCELLED'}
        frames = min(self.frames, seq.frame_final_end - start - 1 - fade[1])
        if frames < 2:
            self.report({'ERROR'}, iface_("Strip too short for a transition"))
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
            self.report({'ERROR'}, iface_("No free channel above this strip"))
            return {'CANCELLED'}

        if zoom_key:
            effects.apply_effect(scene, seq, 'NONE_ZOOM')
        if fade[0] or fade[1]:
            fades.fade_write(scene, seq, 0, 0, fade[2])
        if seq.type == 'MOVIE' and seq.frame_offset_start < frames:
            self.report({'INFO'}, iface_("Not enough footage before the cut: the first frame is held"))
        seq.channel = channel
        seq.frame_final_start = first
        seq.blend_type = 'ALPHA_OVER'
        fades.fade_write(scene, seq, frames, fade[1], fade[2])
        if zoom_key:
            effects.put_zoom(scene, seq, zoom_key)
        if not effects.texts_on_top(scene, effects.zoom_of(scene, seq) or seq):
            self.report({'WARNING'}, iface_("A text stayed below the image: no free channel above"))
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
        rects.append((x, y, width, height, label, action))
        x += width + 2
    return rects


def _clock(frames, fps):
    seconds = max(0.0, frames / fps)
    return "%d:%04.1f" % (int(seconds // 60), seconds % 60)


def button_rects(context):
    scene, region = context.scene, context.region
    if not context.window_manager.sequencer_show_floating or scene.sequence_editor is None:
        return []
    scale = ui_scale(context)
    margin = int(8 * scale)
    top = region.height - int(26 * scale)
    left_edge = int(30 * scale)
    rows = wrap_bar(layout_bar(context, BAR_TIMELINE, left_edge, top, scale), region.width - left_edge - margin)
    step = int(20 * scale) + 2
    top -= (len(rows) - 1) * step  # as linhas extras descem
    rects = _place(rows, left_edge, top, step)

    seq = scene.sequence_editor.active_strip
    if seq is None or not seq.select or seq not in list(fades.current_strips(scene)):
        return rects
    v2d = region.view2d
    left, above = v2d.view_to_region(seq.frame_final_start, seq.channel + fades.STRIP_TOP, clip=False)
    right = v2d.view_to_region(seq.frame_final_end, seq.channel, clip=False)[0]
    if right < 0 or left > region.width or above < 0 or above > region.height:
        return rects
    # texto troca "Effects" (so de imagem e video) por "Style"
    labels = BAR_STRIP if seq.type != 'TEXT' else BAR_STRIP[:-1] + (("Style", "style"),)
    bar = wrap_bar(layout_bar(context, labels, 0, 0, scale), region.width - 2 * margin)
    arrange = wrap_bar(layout_bar(context, BAR_ARRANGE, 0, 0, scale), region.width - 2 * margin)
    width = max(row[-1][0] + row[-1][2] for row in bar + arrange)
    x = max(margin, min(int(left), region.width - width - margin))
    y = int(above) + int(6 * scale)
    y = min(y, top - (len(bar) + len(arrange) + 1) * step - int(4 * scale))
    fps = scene.render.fps / scene.render.fps_base
    info = iface_("%s  lasts %.1f s") % (_clock(seq.frame_final_start - scene.frame_start, fps),
                               seq.frame_final_duration / fps)
    label = layout_bar(context, ((info, ""),), x, y + (len(bar) + len(arrange)) * step, scale)
    return rects + _place(bar, x, y, step) + _place(arrange, x, y + len(bar) * step, step) + label


def draw_buttons():
    context = bpy.context
    region = context.region
    if region is None or region.type != 'WINDOW':
        return
    rects = button_rects(context)
    scale = ui_scale(context)
    bgl.glEnable(bgl.GL_BLEND)
    for x, y, w, h, label, action in rects:
        hover = _hover == [region.as_pointer(), action]
        if hover:
            bgl.glColor4f(0.30, 0.45, 0.68, 1.0)
        else:
            bgl.glColor4f(0.12, 0.12, 0.13, 0.94)
        bgl.glRecti(x, y, x + w, y + h)
        if hover:
            bgl.glColor4f(0.75, 0.83, 0.95, 1.0)
        else:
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
        chosen = [s for s in fades.current_strips(scene) if s.select]
        if _zoom_in_meta(scene, chosen):
            raise RuntimeError(iface_("Leave the meta strip to cut a strip with zoom"))
        cut = [cut_at(scene, s, scene.frame_current) for s in chosen]
        if not any(cut):
            return {'CANCELLED'}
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
    elif action == "style":
        ops.text_style_popup('INVOKE_DEFAULT')
        return {'CANCELLED'}  # o estilo escolhido cria o proprio passo de desfazer
    elif action == "effects":
        ops.effect_gallery('INVOKE_DEFAULT')
        return {'CANCELLED'}  # cada efeito escolhido cria o proprio passo de desfazer
    return {'FINISHED'}


TEXT_STYLES = (
    ('SUBTITLE', "Subtitle (bottom)", dict(font=0.055, location=(0.5, 0.08), align_x='CENTER', align_y='BOTTOM')),
    ('TITLE', "Title (center)", dict(font=0.11, location=(0.5, 0.5), align_x='CENTER', align_y='CENTER')),
    ('TOP', "Subtitle at the top", dict(font=0.055, location=(0.5, 0.92), align_x='CENTER', align_y='TOP')),
    ('CORNER', "Credit in the corner", dict(font=0.035, location=(0.04, 0.05), align_x='LEFT', align_y='BOTTOM')),
)
STYLE_PROPS = ("font_size", "location", "align_x", "align_y", "wrap_width", "use_shadow", "color", "shadow_color",
               "font")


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
        seq.font_size = max(8, min(1000, int(round(scene.render.resolution_y * values['font']))))
        for name in ("location", "align_x", "align_y"):
            setattr(seq, name, values[name])
        seq.wrap_width = 0.9
        seq.use_shadow = True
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
        return fades.SequencerFadeDrag.poll(context)

    def invoke(self, context, event):
        mx, my = event.mouse_region_x, event.mouse_region_y
        for x, y, w, h, _label, action in button_rects(context):
            if action and x <= mx <= x + w and y <= my <= y + h:
                # operadores chamados daqui de dentro nao criam passo de desfazer: criar um por acao.
                # Os que abrem janela ou arraste proprio criam o deles ao terminar.
                try:
                    done = run_action(context, action)
                except RuntimeError as ex:
                    self.report({'ERROR'}, str(ex).replace("Error: ", "").strip())
                    return {'CANCELLED'}
                if done == {'FINISHED'} and action not in {"image", "images", "sound", "duplicate", "subtitles"}:
                    bpy.ops.ed.undo_push(message="Sequencer: " + action)
                context.area.tag_redraw()
                return {'FINISHED'}
        return {'PASS_THROUGH'}


class SequencerFloatingHover(Operator):
    """Highlight the floating button under the mouse"""

    bl_idname = "sequencer.floating_hover"
    bl_label = "Sequencer Button Highlight"
    bl_options = {'INTERNAL'}

    def invoke(self, context, event):
        area, region = context.area, context.region
        found = [0, ""]
        if (area is not None and area.type == 'SEQUENCE_EDITOR' and region is not None and
                region.type == 'WINDOW' and context.space_data.view_type != 'PREVIEW'):
            mx, my = event.mouse_x - region.x, event.mouse_y - region.y
            for x, y, w, h, _label, action in button_rects(context):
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
    SequencerTransition,
    SequencerTextStyle,
    SequencerTextStylePopup,
    SequencerFloatingClick,
    SequencerFloatingHover,
)
