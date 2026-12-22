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

# Mover texto e imagem, e mudar o tamanho do texto, arrastando direto no preview do Sequencer.
# As posicoes aqui sao em fracao do quadro: (0, 0) embaixo a esquerda, (1, 1) em cima a direita.

import bpy
import bgl
from bpy.app.translations import pgettext_iface as iface_
from bpy.types import Operator
from bpy.props import BoolProperty, StringProperty

from bl_operators import sequencer_fade as fades
from bl_operators import sequencer_anim as anims
from bl_operators import sequencer_effects as effects
from bl_operators import sequencer_float as floating

SNAP = 0.012
HANDLE = 7  # pixels


def _view_size(context):
    render = context.scene.render
    scale = render.resolution_percentage / 100.0 if context.space_data.proxy_render_size == 'SCENE' else 1.0
    return (render.resolution_x * render.pixel_aspect_x / render.pixel_aspect_y * scale,
            render.resolution_y * scale)


def to_frame(context, x, y):
    vx, vy = context.region.view2d.region_to_view(x, y)
    width, height = _view_size(context)
    return vx / width + 0.5, vy / height + 0.5


def to_region(context, fx, fy):
    width, height = _view_size(context)
    return context.region.view2d.view_to_region((fx - 0.5) * width, (fy - 0.5) * height, clip=False)


def _zoom(scene, seq):
    return effects.zoom_of(scene, seq) if seq.type in effects.SOURCE_TYPES else None


def box_of(scene, seq):
    """(x1, y1, x2, y2) aproximado do que a strip desenha, ou None se ela nao pode ser movida."""
    box = _source_box(scene, seq)
    zoom = _zoom(scene, seq)
    if zoom is None:
        return box
    # o efeito Transform escala em volta do centro do quadro e depois desloca
    sx = zoom.scale_start_x
    sy = sx if zoom.use_uniform_scale else zoom.scale_start_y
    x, y = zoom.translate_start_x / 100.0, zoom.translate_start_y / 100.0
    return (0.5 + (box[0] - 0.5) * sx + x, 0.5 + (box[1] - 0.5) * sy + y,
            0.5 + (box[2] - 0.5) * sx + x, 0.5 + (box[3] - 0.5) * sy + y)


def _source_box(scene, seq):
    render = scene.render
    width, height = float(render.resolution_x), float(render.resolution_y)
    if seq.type == 'TEXT':
        size = float(seq.font_size)
        rows = [max(1, len(row)) * size * 0.6 for row in seq.text.split("\n")]
        limit = seq.wrap_width * width if seq.wrap_width else max(rows)
        lines = sum(max(1, int(row / max(limit, 1.0) + 0.999)) for row in rows)
        w, h = min(max(rows), limit) / width, lines * size * 1.2 / height
        x, y = seq.location
        x -= {'LEFT': 0.0, 'CENTER': w / 2, 'RIGHT': w}[seq.align_x]
        y -= {'BOTTOM': 0.0, 'CENTER': h / 2, 'TOP': h}[seq.align_y]
        return x, y, x + w, y + h
    if seq.type in {'IMAGE', 'MOVIE'}:
        if not seq.use_translation:
            return 0.0, 0.0, 1.0, 1.0
        element = seq.elements[0] if seq.type == 'IMAGE' else None
        w = (element.orig_width if element and element.orig_width else width) / width
        h = (element.orig_height if element and element.orig_height else height) / height
        if seq.use_crop:
            w -= (seq.crop.min_x + seq.crop.max_x) / width
            h -= (seq.crop.min_y + seq.crop.max_y) / height
        x, y = seq.transform.offset_x / width, seq.transform.offset_y / height
        return x, y, x + w, y + h
    return None


def visible_strips(scene):
    """Strips de texto e imagem que aparecem no quadro atual, da de cima para a de baixo."""
    frame = scene.frame_current
    found = []
    for seq in fades.current_strips(scene):
        if not seq.frame_final_start <= frame < seq.frame_final_end:
            continue
        target, channel = seq, seq.channel
        if seq.name.startswith(effects.ZOOM_PREFIX) or anims.AUX in seq.keys():
            target = anims.base_of(scene, seq)  # a strip fica muda debaixo do zoom e da animacao
            if target is None or seq.mute or seq.lock:
                continue
        elif seq.mute:
            continue
        if target.type in {'TEXT', 'IMAGE', 'MOVIE'} and not target.lock and \
                target not in [other for _c, other in found]:
            found.append((channel, target))
    return [seq for _channel, seq in sorted(found, key=lambda item: item[0], reverse=True)]


def strip_at(scene, x, y):
    for seq in visible_strips(scene):
        x1, y1, x2, y2 = box_of(scene, seq)
        if x1 <= x <= x2 and y1 <= y <= y2:
            return seq
    return None


def _position(scene, seq):
    zoom = _zoom(scene, seq)
    if zoom is not None:
        return zoom.translate_start_x / 100.0, zoom.translate_start_y / 100.0
    if seq.type == 'TEXT':
        return tuple(seq.location)
    if not seq.use_translation:
        return 0.0, 0.0
    return (seq.transform.offset_x / scene.render.resolution_x,
            seq.transform.offset_y / scene.render.resolution_y)


def move_strip(scene, seq, x, y):
    zoom = _zoom(scene, seq)
    if zoom is not None:
        # mexer no deslocamento da imagem cortaria o que sai do quadro antes de escalar
        zoom.translate_start_x, zoom.translate_start_y = x * 100.0, y * 100.0
    elif seq.type == 'TEXT':
        seq.location = (x, y)
    else:
        seq.use_translation = True
        seq.transform.offset_x = int(round(x * scene.render.resolution_x))
        seq.transform.offset_y = int(round(y * scene.render.resolution_y))


def on_handle(context, seq, mx, my):
    """O mouse esta na alca de tamanho (canto de cima a direita)?"""
    if seq is None or seq.lock or seq not in visible_strips(context.scene):
        return False
    _x1, _y1, x2, y2 = box_of(context.scene, seq)
    hx, hy = to_region(context, x2, y2)
    return abs(mx - hx) <= HANDLE and abs(my - hy) <= HANDLE


def _can_move(scene, seq):
    # sem translacao a imagem e esticada no quadro: ligar so e igual quando o tamanho ja bate
    if seq.type == 'TEXT' or seq.use_translation or _zoom(scene, seq) is not None:
        return True
    if seq.type != 'IMAGE':
        return False
    element = seq.elements[0]
    return (element.orig_width, element.orig_height) == (scene.render.resolution_x, scene.render.resolution_y)


def crop_handles(scene, seq):
    """Meio de cada borda, (lado, x, y) em fracao do quadro; so imagem e video."""
    if seq is None or seq.lock or seq.type not in {'IMAGE', 'MOVIE'} or seq not in visible_strips(scene):
        return []
    x1, y1, x2, y2 = box_of(scene, seq)
    cx, cy = (x1 + x2) / 2, (y1 + y2) / 2
    return [('min_x', x1, cy), ('max_x', x2, cy), ('min_y', cx, y1), ('max_y', cx, y2)]


def crop_at(context, seq, mx, my):
    for side, x, y in crop_handles(context.scene, seq):
        hx, hy = to_region(context, x, y)
        if abs(mx - hx) <= HANDLE and abs(my - hy) <= HANDLE:
            return side
    return None


def source_size(scene, seq):
    element = seq.elements[0] if seq.type == 'IMAGE' else None
    if element is not None and element.orig_width:
        return element.orig_width, element.orig_height
    return scene.render.resolution_x, scene.render.resolution_y


def can_crop(scene, seq):
    # sem Offset o recorte estica o que sobra no quadro inteiro; ligar o Offset so nao muda nada no mesmo tamanho
    return seq.use_translation or source_size(scene, seq) == (scene.render.resolution_x, scene.render.resolution_y)


def crop_state(seq):
    """Tudo que o recorte mexe, para poder desfazer no cancelamento."""
    crop = (seq.crop.min_x, seq.crop.max_x, seq.crop.min_y, seq.crop.max_y) if seq.use_crop else None
    offset = (seq.transform.offset_x, seq.transform.offset_y) if seq.use_translation else None
    return crop, offset


def apply_crop(scene, seq, state, side, pixels):
    """Recorta `pixels` a mais (negativo devolve) no lado `side`, partindo de `state`; o resto nao sai do lugar."""
    values = list(state[0] or (0, 0, 0, 0))
    offset = list(state[1] or (0, 0))
    index = ('min_x', 'max_x', 'min_y', 'max_y').index(side)
    width, height = source_size(scene, seq)
    limit = (width if index < 2 else height) - values[index ^ 1] - 1
    value = max(0, min(limit, values[index] + int(round(pixels))))
    if side == 'min_x':
        offset[0] += value - values[index]
    elif side == 'min_y':
        offset[1] += value - values[index]
    values[index] = value
    seq.use_translation = True
    seq.use_crop = True
    seq.crop.min_x, seq.crop.max_x, seq.crop.min_y, seq.crop.max_y = values
    seq.transform.offset_x, seq.transform.offset_y = offset


def restore_crop(seq, state):
    if state[0] is None:
        seq.use_crop = False
    else:
        seq.use_crop = True
        seq.crop.min_x, seq.crop.max_x, seq.crop.min_y, seq.crop.max_y = state[0]
    if state[1] is None:
        seq.use_translation = False
    else:
        seq.use_translation = True
        seq.transform.offset_x, seq.transform.offset_y = state[1]


_guides = []  # linhas do snap em uso: ('X' ou 'Y', fracao)


class SequencerPreviewMove(Operator):
    """Drag a text or image in the preview (it snaps to the center), or its corner to resize it"""

    bl_idname = "sequencer.preview_move"
    bl_label = "Move in Preview"
    bl_options = {'UNDO'}

    @classmethod
    def poll(cls, context):
        return (context.space_data is not None and context.space_data.type == 'SEQUENCE_EDITOR' and
                context.space_data.display_mode == 'IMAGE' and context.region is not None and
                context.region.type == 'PREVIEW' and context.scene.sequence_editor is not None)

    def invoke(self, context, event):
        scene = context.scene
        mx, my = event.mouse_region_x, event.mouse_region_y
        size = proxy_action_at(context, mx, my)
        if size:
            context.space_data.proxy_render_size = size
            context.area.tag_redraw()
            return {'CANCELLED'}  # so a vista muda: nada para desfazer
        active = _active(scene)
        from bl_operators import sequencer_text as texts
        action = texts.action_at(context, mx, my)
        if action:
            return texts.run(context, action)
        if on_handle(context, active, mx, my):
            # o texto cresce em volta do ponto dele (location) e a imagem em volta do centro; o ponto fica parado
            if active.type == 'TEXT':
                ax, ay = to_region(context, *active.location)
                self.size = active.font_size
            else:
                state = effects.zoom_state(scene, active)
                if state is None and scene.sequence_editor.meta_stack:
                    self.report({'INFO'}, iface_("Leave the meta strip to resize"))
                    return {'CANCELLED'}
                x, y = _position(scene, active) if state else (0.0, 0.0)
                ax, ay = to_region(context, 0.5 + x, 0.5 + y)
                self.size = state[1] if state else 1.0
                self.created = False
            self.strip = active.name
            self.anchor = (ax, ay)
            self.reach = max(1.0, ((mx - ax) ** 2 + (my - ay) ** 2) ** 0.5)
            context.window_manager.modal_handler_add(self)
            return {'RUNNING_MODAL'}
        self.size = 0
        self.side = crop_at(context, active, mx, my)
        if self.side:
            if not can_crop(scene, active):
                self.report({'INFO'}, iface_("Turn on Offset in this strip to crop it (its size differs from the video)"))
                return {'FINISHED'}
            self.strip = active.name
            self.start = to_frame(context, mx, my)
            self.before = crop_state(active)
            self.moved = False
            context.window_manager.modal_handler_add(self)
            return {'RUNNING_MODAL'}
        x, y = to_frame(context, mx, my)
        seq = strip_at(scene, x, y)
        if seq is None:
            return {'PASS_THROUGH'}
        for other in scene.sequence_editor.sequences_all:
            other.select = False
        seq.select = True
        scene.sequence_editor.active_strip = seq
        if not _can_move(scene, seq):
            self.report({'INFO'}, iface_("Turn on Offset in this strip to move it (its size differs from the video)"))
            return {'FINISHED'}
        self.strip = seq.name
        self.start = (x, y)
        self.origin = _position(scene, seq)
        self.box = box_of(scene, seq)
        self.translated = seq.type == 'TEXT' or seq.use_translation or _zoom(scene, seq) is not None
        self.moved = False
        context.window_manager.modal_handler_add(self)
        context.area.tag_redraw()
        return {'RUNNING_MODAL'}

    def finish(self, context, result):
        _guides.clear()
        context.area.header_text_set()
        context.area.tag_redraw()
        return result

    def modal(self, context, event):
        scene = context.scene
        seq = scene.sequence_editor.sequences_all.get(self.strip)
        if seq is None:
            return self.finish(context, {'CANCELLED'})
        if self.side:
            return self.crop(context, event, seq)
        if self.size:
            return self.resize(context, event, seq)
        if event.type in {'RIGHTMOUSE', 'ESC'}:
            if self.moved:
                move_strip(scene, seq, *self.origin)
                if not self.translated:
                    seq.use_translation = False
            return self.finish(context, {'CANCELLED'})
        if event.type == 'LEFTMOUSE' and event.value == 'RELEASE':
            return self.finish(context, {'FINISHED'})
        if event.type != 'MOUSEMOVE':
            return {'RUNNING_MODAL'}

        region = context.region
        x, y = to_frame(context, event.mouse_x - region.x, event.mouse_y - region.y)
        dx, dy = x - self.start[0], y - self.start[1]
        px, py = to_region(context, self.start[0] + dx, self.start[1] + dy)
        sx, sy = to_region(context, *self.start)
        if not self.moved and abs(px - sx) < 3 and abs(py - sy) < 3:
            return {'RUNNING_MODAL'}
        self.moved = True

        _guides.clear()
        x1, y1, x2, y2 = self.box
        if not event.ctrl:
            center = (x1 + x2) / 2 + dx
            if abs(center - 0.5) < SNAP:
                dx += 0.5 - center
                _guides.append(('X', 0.5))
            center = (y1 + y2) / 2 + dy
            if abs(center - 0.5) < SNAP:
                dy += 0.5 - center
                _guides.append(('Y', 0.5))
        move_strip(scene, seq, self.origin[0] + dx, self.origin[1] + dy)
        context.area.header_text_set(iface_("Position %.3f, %.3f  |  Ctrl: no snap  |  Right click: cancel") %
                                     _position(scene, seq))
        context.area.tag_redraw()
        return {'RUNNING_MODAL'}


    def crop(self, context, event, seq):
        if event.type in {'RIGHTMOUSE', 'ESC'}:
            if self.moved:
                restore_crop(seq, self.before)
            return self.finish(context, {'CANCELLED'})
        if event.type == 'LEFTMOUSE' and event.value == 'RELEASE':
            return self.finish(context, {'FINISHED'} if self.moved else {'CANCELLED'})
        if event.type == 'MOUSEMOVE':
            scene = context.scene
            region = context.region
            x, y = to_frame(context, event.mouse_x - region.x, event.mouse_y - region.y)
            zoom = _zoom(scene, seq)
            scale = zoom.scale_start_x if zoom is not None else 1.0
            if self.side.endswith('x'):
                pixels = (x - self.start[0]) * scene.render.resolution_x / scale
            else:
                if zoom is not None and not zoom.use_uniform_scale:
                    scale = zoom.scale_start_y
                pixels = (y - self.start[1]) * scene.render.resolution_y / scale
            if self.side.startswith('max'):
                pixels = -pixels  # arrastar para dentro recorta
            if not self.moved and abs(pixels) < 2:
                return {'RUNNING_MODAL'}
            self.moved = True
            apply_crop(scene, seq, self.before, self.side, pixels)
            crop = seq.crop
            context.area.header_text_set(iface_("Crop: left %d, right %d, bottom %d, top %d  |  Right click: cancel") %
                                         (crop.min_x, crop.max_x, crop.min_y, crop.max_y))
            context.area.tag_redraw()
        return {'RUNNING_MODAL'}

    def resize(self, context, event, seq):
        if seq.type != 'TEXT':
            return self.resize_image(context, event, seq)
        if event.type in {'RIGHTMOUSE', 'ESC'}:
            seq.font_size = self.size
            return self.finish(context, {'CANCELLED'})
        if event.type == 'LEFTMOUSE' and event.value == 'RELEASE':
            return self.finish(context, {'FINISHED'})
        if event.type == 'MOUSEMOVE':
            region = context.region
            dx = event.mouse_x - region.x - self.anchor[0]
            dy = event.mouse_y - region.y - self.anchor[1]
            size = self.size * (dx * dx + dy * dy) ** 0.5 / self.reach
            seq.font_size = max(8, min(1000, int(round(size))))
            context.area.header_text_set(iface_("Text size: %d  |  Right click: cancel") % seq.font_size)
            context.area.tag_redraw()
        return {'RUNNING_MODAL'}

    def resize_image(self, context, event, seq):
        scene = context.scene
        cancel = event.type in {'RIGHTMOUSE', 'ESC'}
        if cancel or (event.type == 'LEFTMOUSE' and event.value == 'RELEASE'):
            zoom = effects.zoom_of(scene, seq)
            if zoom is not None:
                if cancel and not self.created:
                    effects.set_size(scene, zoom, self.size)
                # sem zoom, sem deslocamento e no tamanho original, o efeito nao serve para nada
                state = effects.zoom_state(scene, seq)
                if (cancel and self.created) or (not cancel and state[0] is None and state[2:] == (0.0, 0.0) and
                                                 abs(state[1] - 1.0) < 1e-4 and
                                                 not seq.get(effects.FIT)):
                    effects.remove_zoom(scene, seq)
                if cancel and self.created:
                    for name, channel in sorted(self.texts, key=lambda item: item[1]):
                        scene.sequence_editor.sequences_all[name].channel = channel
            return self.finish(context, {'CANCELLED'} if cancel else {'FINISHED'})
        if event.type == 'MOUSEMOVE':
            region = context.region
            dx = event.mouse_x - region.x - self.anchor[0]
            dy = event.mouse_y - region.y - self.anchor[1]
            size = self.size * (dx * dx + dy * dy) ** 0.5 / self.reach
            if not event.ctrl and abs(size - 1.0) < 0.03:
                size = 1.0
            size = max(0.05, min(10.0, size))
            zoom = effects.zoom_of(scene, seq)
            if zoom is None:
                if abs(size - self.size) < 0.01:
                    return {'RUNNING_MODAL'}
                # criar o efeito pode subir legendas: cancelar devolve cada uma ao canal dela
                self.texts = [(s.name, s.channel) for s in scene.sequence_editor.sequences if s.type == 'TEXT']
                try:
                    zoom = effects.resize_start(scene, seq)
                except ValueError as ex:
                    self.report({'ERROR'}, str(ex))
                    return self.finish(context, {'CANCELLED'})
                self.created = True
                scene.sequence_editor.active_strip = seq
                seq.select = True
            effects.set_size(scene, zoom, size)
            context.area.header_text_set(iface_("Size: %d%%  |  Ctrl: no snap at 100%%  |  Right click: cancel") %
                                         round(size * 100))
            context.area.tag_redraw()
        return {'RUNNING_MODAL'}


def _active(scene):
    """A strip ativa; quando e o efeito de tamanho ou zoom, a imagem debaixo dele."""
    seq = scene.sequence_editor.active_strip
    if seq is None or not seq.select:
        return None
    return effects.source_of(seq) if seq.name.startswith(effects.ZOOM_PREFIX) else seq


# qualidade do preview: botoes sobre a imagem (o menu Proxy render size do cabecalho continua la)
PROXY_BAR = (("Preview quality", ""), ("Full", "proxy_FULL"), ("100%", "proxy_PROXY_100"), ("75%", "proxy_PROXY_75"),
             ("50%", "proxy_PROXY_50"), ("25%", "proxy_PROXY_25"))


def proxy_rects(context):
    region = context.region
    if (region is None or region.type != 'PREVIEW' or context.scene.sequence_editor is None or
            context.space_data.display_mode != 'IMAGE' or not context.window_manager.sequencer_show_floating):
        return []
    scale = floating.ui_scale(context)
    margin = int(8 * scale)
    row = floating.layout_bar(context, PROXY_BAR, margin, 0, scale)
    y = region.height - row[0][3] - margin
    return [(x, y, w, h, label, action) for x, _y, w, h, label, action in row]


def proxy_action_at(context, mx, my):
    for x, y, w, h, _label, action in proxy_rects(context):
        if action and x <= mx <= x + w and y <= my <= y + h:
            return action[len("proxy_"):]
    return None


def draw_proxy_bar(context):
    scale = floating.ui_scale(context)
    current = context.space_data.proxy_render_size
    for x, y, w, h, label, action in proxy_rects(context):
        floating.draw_button(context.region, x, y, w, h, label, action, scale,
                             chosen=bool(action) and action == "proxy_" + current)
    bgl.glDisable(bgl.GL_BLEND)
    bgl.glColor4f(0.0, 0.0, 0.0, 1.0)


def draw_overlay():
    context = bpy.context
    region = context.region
    scene = context.scene
    if (region is None or region.type != 'PREVIEW' or scene.sequence_editor is None or
            context.space_data.display_mode != 'IMAGE'):
        return
    draw_proxy_bar(context)
    if context.screen.is_animation_playing:
        return
    if context.window_manager.sequencer_show_thirds:
        bgl.glColor4f(0.75, 0.75, 0.75, 1.0)
        for value in (1.0 / 3.0, 2.0 / 3.0):
            _lines(bgl.GL_LINES, [to_region_pixels(context, p) for p in ((value, 0.0), (value, 1.0))])
            _lines(bgl.GL_LINES, [to_region_pixels(context, p) for p in ((0.0, value), (1.0, value))])
        bgl.glColor4f(0.0, 0.0, 0.0, 1.0)
    seq = _active(scene)
    if seq is None or seq not in visible_strips(scene):
        return
    draw_text_bar(context)
    x1, y1, x2, y2 = box_of(scene, seq)
    bgl.glColor4f(1.0, 0.65, 0.2, 1.0)
    _lines(bgl.GL_LINE_LOOP, [to_region_pixels(context, p) for p in ((x1, y1), (x2, y1), (x2, y2), (x1, y2))])
    if not seq.lock:
        hx, hy = to_region_pixels(context, (x2, y2))
        bgl.glRecti(int(hx) - HANDLE, int(hy) - HANDLE, int(hx) + HANDLE, int(hy) + HANDLE)
    half = HANDLE // 2
    for _side, x, y in crop_handles(scene, seq):
        hx, hy = to_region_pixels(context, (x, y))
        bgl.glRecti(int(hx) - half, int(hy) - half, int(hx) + half, int(hy) + half)
    bgl.glColor4f(0.3, 0.8, 1.0, 1.0)
    for axis, value in _guides:
        ends = ((value, 0.0), (value, 1.0)) if axis == 'X' else ((0.0, value), (1.0, value))
        _lines(bgl.GL_LINES, [to_region_pixels(context, p) for p in ends])
    bgl.glColor4f(0.0, 0.0, 0.0, 1.0)


def draw_text_bar(context):
    from bl_operators import sequencer_text as texts  # importa este modulo: so aqui dentro
    scale = floating.ui_scale(context)
    for x, y, w, h, label, action in texts.bar_rects(context):
        floating.draw_button(context.region, x, y, w, h, label, action, scale)


def to_region_pixels(context, point):
    return context.region.view2d.view_to_region(
        (point[0] - 0.5) * _view_size(context)[0], (point[1] - 0.5) * _view_size(context)[1], clip=False)


def _lines(mode, points):
    bgl.glBegin(mode)
    for x, y in points:
        bgl.glVertex2i(int(x), int(y))
    bgl.glEnd()


class SequencerPreviewText(Operator):
    """Double click a text in the preview to edit it"""

    bl_idname = "sequencer.preview_text"
    bl_label = "Edit Text"
    bl_options = {'REGISTER', 'UNDO'}

    text: StringProperty(name="Text", options={'SKIP_SAVE'})
    strip: StringProperty(options={'HIDDEN', 'SKIP_SAVE'})

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def invoke(self, context, event):
        from bl_operators import sequencer_text as texts
        if texts.action_at(context, event.mouse_region_x, event.mouse_region_y):
            return {'PASS_THROUGH'}
        seq = strip_at(context.scene, *to_frame(context, event.mouse_region_x, event.mouse_region_y))
        if seq is None or seq.type != 'TEXT' or seq.lock:
            return {'PASS_THROUGH'}
        self.strip = seq.name
        self.text = seq.text
        return context.window_manager.invoke_props_dialog(self, width=400)

    def draw(self, context):
        self.layout.prop(self, "text", text="")

    def execute(self, context):
        seq = context.scene.sequence_editor.sequences_all.get(self.strip)
        if seq is None or seq.type != 'TEXT' or seq.lock:
            return {'CANCELLED'}
        seq.text = self.text
        return {'FINISHED'}


_keymaps = []
_draw_handle = []


def register_extra():
    bpy.types.WindowManager.sequencer_show_thirds = BoolProperty(
        name="Rule of Thirds", description="Show composition guides over the preview", default=False)
    _draw_handle.append(bpy.types.SpaceSequenceEditor.draw_handler_add(draw_overlay, (), 'PREVIEW', 'POST_PIXEL'))
    keyconfig = bpy.context.window_manager.keyconfigs.addon
    if keyconfig:
        km = keyconfig.keymaps.new(name="SequencerPreview", space_type='SEQUENCE_EDITOR')
        _keymaps.append((km, km.keymap_items.new("sequencer.preview_text", 'LEFTMOUSE', 'DOUBLE_CLICK')))
        _keymaps.append((km, km.keymap_items.new("sequencer.preview_move", 'LEFTMOUSE', 'PRESS')))


def unregister_extra():
    for handle in _draw_handle:
        bpy.types.SpaceSequenceEditor.draw_handler_remove(handle, 'PREVIEW')
    _draw_handle.clear()
    for km, kmi in _keymaps:
        km.keymap_items.remove(kmi)
    _keymaps.clear()
    del bpy.types.WindowManager.sequencer_show_thirds


classes = (
    SequencerPreviewMove,
    SequencerPreviewText,
)
