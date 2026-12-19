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

# Galeria de efeitos do Sequencer: miniaturas feitas com o proprio quadro da strip.
# Cor e espelho usam propriedades e modificadores da strip; o zoom usa o efeito Transform.

import os

import bpy
import bpy.utils.previews
from bpy.types import Operator, Panel
from bpy.app.handlers import persistent
from bpy.props import EnumProperty, StringProperty

from bl_operators import sequencer_fade as fades

EFFECTS = (
    ('NONE', "Original", "Remove os efeitos"),
    ('BW', "Preto e branco", "Sem cor"),
    ('VIVID', "Vivo", "Cores mais fortes"),
    ('WARM', "Quente", "Tons de laranja"),
    ('COLD', "Frio", "Tons de azul"),
    ('DARK', "Escuro", "Menos luz"),
    ('BRIGHT', "Claro", "Mais luz"),
    ('MIRROR', "Espelhar", "Inverte na horizontal"),
    ('ZOOM_IN', "Zoom lento (aproximar)", "Aproxima devagar do começo ao fim"),
    ('ZOOM_OUT', "Zoom lento (afastar)", "Afasta devagar do começo ao fim"),
)
ZOOM = 1.15
MODIFIER = "AGE cor"
ZOOM_PREFIX = "AGE zoom "  # so os efeitos criados aqui sao ajustados automaticamente
SOURCE_TYPES = {'IMAGE', 'MOVIE'}
GAINS = {'WARM': (1.15, 1.02, 0.85), 'COLD': (0.85, 1.0, 1.18)}


def source_of(seq):
    """A strip de imagem ou video: o proprio, ou a entrada quando o selecionado e o zoom."""
    if seq is not None and seq.type == 'TRANSFORM' and seq.name.startswith(ZOOM_PREFIX):
        seq = seq.input_1
    return seq if seq is not None and seq.type in SOURCE_TYPES else None


def zoom_of(scene, seq):
    for other in fades.current_strips(scene):
        if other.type == 'TRANSFORM' and other.name.startswith(ZOOM_PREFIX) and other.input_1 == seq:
            return other
    return None


def _reset_color(seq):
    mod = seq.modifiers.get(MODIFIER)
    if mod is not None:
        seq.modifiers.remove(mod)
    seq.color_saturation = 1.0
    seq.color_multiply = 1.0
    seq.use_flip_x = False


def zoom_is_out(scene, zoom):
    adt = scene.animation_data
    curve = adt.action.fcurves.find(zoom.path_from_id("scale_start_x")) if adt and adt.action else None
    return curve is not None and curve.keyframe_points[0].co[1] > curve.keyframe_points[-1].co[1]


def _scale_curve(scene, zoom):
    adt = scene.animation_data
    return adt.action.fcurves.find(zoom.path_from_id("scale_start_x")) if adt and adt.action else None


def zoom_state(scene, seq):
    """(tipo, tamanho, x, y) do efeito sobre a strip, ou None. O tipo e None quando so ha tamanho, sem zoom lento.
    x e y sao o deslocamento do centro em porcentagem do quadro."""
    zoom = zoom_of(scene, seq)
    if zoom is None:
        return None
    curve = _scale_curve(scene, zoom)
    if curve is None or not curve.keyframe_points:
        kind, size = None, zoom.scale_start_x
    else:
        kind = 'ZOOM_OUT' if zoom_is_out(scene, zoom) else 'ZOOM_IN'
        size = min(key.co[1] for key in curve.keyframe_points)
    return kind, size, zoom.translate_start_x, zoom.translate_start_y


def set_size(scene, zoom, size):
    """Muda o tamanho do efeito mantendo o zoom lento, se houver."""
    curve = _scale_curve(scene, zoom)
    if curve is None or not curve.keyframe_points:
        zoom.scale_start_x = size
        return
    ratio = size / max(min(key.co[1] for key in curve.keyframe_points), 1e-6)
    for key in curve.keyframe_points:
        for point in (key.co, key.handle_left, key.handle_right):
            point[1] *= ratio
    curve.update()
    zoom.scale_start_x = curve.evaluate(scene.frame_current)


def put_zoom(scene, seq, state):
    """Recoloca o que zoom_state leu, numa strip que esta sem o efeito."""
    kind, size, x, y = state
    _add_zoom(scene, seq, kind == 'ZOOM_OUT', kind is not None)
    zoom = zoom_of(scene, seq)
    set_size(scene, zoom, size)
    zoom.translate_start_x, zoom.translate_start_y = x, y
    return zoom


def resize_start(scene, seq):
    """O efeito que guarda o tamanho da strip, criado (tamanho 1) se ainda nao existe."""
    if scene.sequence_editor.meta_stack:
        raise ValueError("Saia da meta strip antes de mudar o tamanho")
    zoom = zoom_of(scene, seq)
    if zoom is None:
        zoom = put_zoom(scene, seq, (None, 1.0, 0.0, 0.0))
    return zoom


def remove_zoom(scene, seq):
    _remove_zoom(scene, seq)


def _remove_zoom(scene, seq):
    zoom = zoom_of(scene, seq)
    if zoom is None:
        return
    fade = fades.fade_read(scene, zoom)
    if fade is not None:
        if fade[0] or fade[1]:
            fades.fade_write(scene, zoom, 0, 0, fade[2])
    adt = scene.animation_data
    if adt is not None and adt.action is not None:
        prefix = zoom.path_from_id() + "."
        for curve in [c for c in adt.action.fcurves if c.data_path.startswith(prefix)]:
            adt.action.fcurves.remove(curve)
    ed = scene.sequence_editor
    ed.sequences.remove(zoom)
    seq.mute = False
    if fade is not None and (fade[0] or fade[1]):
        fades.fade_write(scene, seq, fade[0], fade[1], fade[2])
    seq.select = True
    ed.active_strip = seq


def _add_zoom(scene, seq, out, animate=True):
    ed = scene.sequence_editor
    start, end = seq.frame_final_start, seq.frame_final_end
    strips = fades.current_strips(scene)
    channel = next((c for c in range(seq.channel + 1, 33)
                    if not any(s.channel == c and s.frame_final_start < end and start < s.frame_final_end
                               for s in strips)), None)
    if channel is None:
        raise ValueError("Não há canal livre acima da strip")
    fade = fades.fade_read(scene, seq)
    if fade is None:
        raise ValueError("A strip já tem animação própria de opacidade")
    if fade[0] or fade[1]:
        fades.fade_write(scene, seq, 0, 0, fade[2])
    zoom = ed.sequences.new_effect((ZOOM_PREFIX + seq.name)[:60], 'TRANSFORM', channel, start,
                                   frame_end=end, seq1=seq)
    zoom.blend_type = 'ALPHA_OVER'
    zoom.blend_alpha = fade[2]
    zoom.use_uniform_scale = True
    first, last = (ZOOM, 1.0) if out else (1.0, ZOOM)
    if animate:
        for frame, value in ((start, first), (end - 1, last)):
            zoom.scale_start_x = value
            zoom.keyframe_insert("scale_start_x", frame=frame)
        curve = scene.animation_data.action.fcurves.find(zoom.path_from_id("scale_start_x"))
        for key in curve.keyframe_points:
            key.interpolation = 'LINEAR'
        curve.update()
        zoom.scale_start_x = curve.evaluate(scene.frame_current)
    else:
        zoom.scale_start_x = ZOOM
    # o original continua sendo a entrada do efeito, mas nao aparece por baixo dele
    seq.mute = True
    if fade[0] or fade[1]:
        fades.fade_write(scene, zoom, fade[0], fade[1], fade[2])
    texts_on_top(scene, zoom)


def texts_on_top(scene, top):
    """A imagem subiu para o canal de top: as legendas do mesmo trecho sobem para continuar visiveis.
    Devolve False se alguma ficou por baixo por falta de canal."""
    strips = list(fades.current_strips(scene))
    hidden = sorted((s for s in strips if s.type == 'TEXT' and s.channel < top.channel and
                     s.frame_final_start < top.frame_final_end and top.frame_final_start < s.frame_final_end),
                    key=lambda s: (s.channel, s.frame_final_start))
    done = True
    for text in hidden:
        channel = next((c for c in range(top.channel + 1, 33)
                        if not any(s != text and s.channel == c and s.frame_final_start < text.frame_final_end and
                                   text.frame_final_start < s.frame_final_end for s in strips)), None)
        if channel is None or text.lock:
            done = False
        else:
            text.channel = channel
    return done


def apply_effect(scene, seq, effect, animate=True):
    """Aplica um efeito da galeria. Cor substitui cor; zoom substitui zoom; NONE tira os dois."""
    if scene.sequence_editor.meta_stack:
        raise ValueError("Saia da meta strip antes de aplicar efeitos")
    if effect in {'ZOOM_IN', 'ZOOM_OUT'}:
        old = zoom_state(scene, seq)  # o tamanho e a posicao escolhidos continuam valendo
        _remove_zoom(scene, seq)
        _add_zoom(scene, seq, effect == 'ZOOM_OUT', animate)
        if old is not None:
            zoom = zoom_of(scene, seq)
            set_size(scene, zoom, old[1])
            zoom.translate_start_x, zoom.translate_start_y = old[2], old[3]
        return
    if effect in {'NONE', 'NONE_ZOOM'}:
        _remove_zoom(scene, seq)
    if effect == 'NONE_ZOOM':  # so o zoom: a cor fica
        return
    _reset_color(seq)
    if effect == 'BW':
        seq.color_saturation = 0.0
    elif effect == 'VIVID':
        seq.color_saturation = 1.6
    elif effect == 'DARK':
        seq.color_multiply = 0.65
    elif effect == 'BRIGHT':
        seq.color_multiply = 1.35
    elif effect == 'MIRROR':
        seq.use_flip_x = True
    elif effect in GAINS:
        mod = seq.modifiers.new(MODIFIER, 'COLOR_BALANCE')
        mod.color_balance.gain = GAINS[effect]


def sync_zoom(scene):
    """Arrastar ou aparar a imagem move o efeito, mas nao as chaves: refaz o zoom nas bordas novas."""
    adt = scene.animation_data
    if scene.sequence_editor is None or adt is None or adt.action is None:
        return
    for zoom in scene.sequence_editor.sequences_all:
        if zoom.type != 'TRANSFORM' or not zoom.name.startswith(ZOOM_PREFIX):
            continue
        curve = adt.action.fcurves.find(zoom.path_from_id("scale_start_x"))
        if curve is None or len(curve.keyframe_points) != 2:
            continue
        first, last = curve.keyframe_points
        start, end = zoom.frame_final_start, zoom.frame_final_end - 1
        if (first.co[0], last.co[0]) == (start, end) or end <= start:
            continue
        for key, frame in ((first, start), (last, end)):
            key.co[0] = key.handle_left[0] = key.handle_right[0] = frame
        curve.update()


@persistent
def _sync_handler(scene):
    sync_zoom(scene)


class SequencerEffectApply(Operator):
    """Apply an effect of the gallery to an image or movie strip"""

    bl_idname = "sequencer.effect_apply"
    bl_label = "Apply Effect"
    bl_options = {'REGISTER', 'UNDO'}

    strip: StringProperty(name="Strip", description="Empty uses the active strip", options={'SKIP_SAVE'})
    effect: EnumProperty(name="Effect", items=EFFECTS)

    @classmethod
    def poll(cls, context):
        return context.scene.sequence_editor is not None

    def execute(self, context):
        scene = context.scene
        ed = scene.sequence_editor
        seq = source_of(ed.sequences_all.get(self.strip) if self.strip else ed.active_strip)
        if seq is None or seq.lock:
            self.report({'ERROR'}, "Selecione uma strip de imagem ou vídeo, sem trava")
            return {'CANCELLED'}
        try:
            apply_effect(scene, seq, self.effect)
        except ValueError as ex:
            self.report({'ERROR'}, str(ex))
            return {'CANCELLED'}
        return {'FINISHED'}


# -- miniaturas ----------------------------------------------------------------------------------

_previews = None
_items = []
_generation = 0
_aspect = 1.0  # altura / largura das miniaturas geradas


def _preview_source(scene, seq):
    """(caminho, quadro do arquivo) da imagem que a strip mostra agora."""
    frame = min(max(scene.frame_current, seq.frame_final_start), seq.frame_final_end - 1)
    index = int(frame - seq.frame_start)
    if seq.type == 'MOVIE':
        return bpy.path.abspath(seq.filepath), max(0, index)
    element = seq.strip_elem_from_frame(int(frame)) or seq.elements[0]
    return bpy.path.abspath(os.path.join(seq.directory, element.filename)), 0


def render_previews(scene, seq):
    """Renderiza uma miniatura por efeito numa cena temporaria, sem tocar na cena do usuario."""
    global _previews, _generation, _aspect
    path, offset = _preview_source(scene, seq)
    if not os.path.isfile(path):
        raise ValueError("Arquivo da strip não encontrado")
    if _previews is not None:
        bpy.utils.previews.remove(_previews)
    _previews = bpy.utils.previews.new()
    _generation += 1
    del _items[:]

    # o render usa o quadro atual da janela: a copia precisa existir nele
    frame = scene.frame_current
    temp = bpy.data.scenes.new("_previas")
    actions = set(bpy.data.actions)
    try:
        render = temp.render
        width = 200
        render.resolution_x = width
        render.resolution_y = max(2, int(width * scene.render.resolution_y / scene.render.resolution_x))
        render.resolution_percentage = 100
        _aspect = min(1.0, max(0.25, render.resolution_y / width))
        render.use_sequencer = True
        render.image_settings.file_format = 'PNG'
        ed = temp.sequence_editor_create()
        for number, (key, label, tip) in enumerate(EFFECTS):
            for other in list(ed.sequences):
                if other.type == 'TRANSFORM':
                    ed.sequences.remove(other)
            for other in list(ed.sequences):
                ed.sequences.remove(other)
            if seq.type == 'MOVIE':
                copy = ed.sequences.new_movie("m", path, 1, frame - offset)
            else:
                copy = ed.sequences.new_image("m", path, 1, frame)
            # a miniatura usa a imagem inteira, esticada para o tamanho pequeno
            copy.use_translation = False
            apply_effect(temp, copy, key, animate=False)
            temp.frame_set(frame)
            out = os.path.join(bpy.app.tempdir, "fx_%d_%s.png" % (_generation, key))
            render.filepath = out
            bpy.ops.render.render(write_still=True, scene=temp.name)
            name = "%d_%s" % (_generation, key)
            _previews.load(name, out, 'IMAGE')
            _items.append((key, label, tip, _previews[name].icon_id, number))
    finally:
        for action in set(bpy.data.actions) - actions:
            bpy.data.actions.remove(action, do_unlink=True)
        bpy.data.scenes.remove(temp, do_unlink=True)


def _enum_items(_self, _context):
    return _items


def _picked(wm, context):
    if wm.sequencer_effect:
        try:
            if bpy.ops.sequencer.effect_apply(effect=wm.sequencer_effect) == {'FINISHED'}:
                bpy.ops.ed.undo_push(message="Sequencer: efeito")
        except RuntimeError:
            pass  # o operador ja mostrou o motivo


def draw_gallery(layout, context):
    ed = context.scene.sequence_editor
    seq = source_of(ed.active_strip) if ed else None
    if seq is None:
        layout.label("Selecione uma imagem ou vídeo")
        return
    layout.operator("sequencer.effect_previews", text="Ver efeitos nesta strip", icon='IMAGE_COL')
    if _items:
        layout.template_icon_view(context.window_manager, "sequencer_effect", show_labels=True, scale=8.0,
                                  image_aspect=_aspect)
    row = layout.row(align=True)
    row.operator("sequencer.effect_apply", text="Zoom +").effect = 'ZOOM_IN'
    row.operator("sequencer.effect_apply", text="Zoom -").effect = 'ZOOM_OUT'
    layout.operator("sequencer.effect_apply", text="Tirar efeitos", icon='X').effect = 'NONE'


class SequencerEffectPreviews(Operator):
    """Make a thumbnail of each effect using the current frame of the active strip"""

    bl_idname = "sequencer.effect_previews"
    bl_label = "Show Effect Previews"

    @classmethod
    def poll(cls, context):
        ed = context.scene.sequence_editor
        return ed is not None and source_of(ed.active_strip) is not None

    def execute(self, context):
        try:
            render_previews(context.scene, source_of(context.scene.sequence_editor.active_strip))
        except (ValueError, RuntimeError) as ex:
            self.report({'ERROR'}, str(ex))
            return {'CANCELLED'}
        for area in context.screen.areas:
            if area.type in {'SEQUENCE_EDITOR', 'PROPERTIES'}:
                area.tag_redraw()
        return {'FINISHED'}


class SequencerEffectGallery(Operator):
    """Choose an effect for the active strip by looking at the result"""

    bl_idname = "sequencer.effect_gallery"
    bl_label = "Effects"

    def invoke(self, context, event):
        if bpy.ops.sequencer.effect_previews() != {'FINISHED'}:
            return {'CANCELLED'}
        return context.window_manager.invoke_popup(self, width=260)

    def draw(self, context):
        draw_gallery(self.layout, context)

    def execute(self, context):
        return {'FINISHED'}


class SequencerEffectPanel(Panel):
    bl_idname = "SEQUENCER_PT_effect_gallery"
    bl_label = "Efeitos"
    bl_space_type = 'SEQUENCE_EDITOR'
    bl_region_type = 'UI'

    @classmethod
    def poll(cls, context):
        return context.space_data.view_type in {'SEQUENCER', 'SEQUENCER_PREVIEW'}

    def draw(self, context):
        draw_gallery(self.layout, context)


def register_extra():
    bpy.app.handlers.scene_update_post.append(_sync_handler)
    bpy.types.WindowManager.sequencer_effect = EnumProperty(name="Efeito", items=_enum_items, update=_picked)


def unregister_extra():
    global _previews
    if _sync_handler in bpy.app.handlers.scene_update_post:
        bpy.app.handlers.scene_update_post.remove(_sync_handler)
    del bpy.types.WindowManager.sequencer_effect
    if _previews is not None:
        bpy.utils.previews.remove(_previews)
        _previews = None


classes = (
    SequencerEffectApply,
    SequencerEffectPreviews,
    SequencerEffectGallery,
    SequencerEffectPanel,
)
