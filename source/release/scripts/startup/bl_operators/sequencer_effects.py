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
from bpy.app.translations import pgettext_iface as iface_
from bpy.types import Operator
from bpy.app.handlers import persistent
from bpy.props import BoolProperty, EnumProperty, StringProperty

from bl_operators import sequencer_fade as fades
from bl_ui import video_icons as vicons

EFFECTS = (
    ('NONE', "Original", "Remove the effects"),
    ('BW', "Black and White", "No color"),
    ('VIVID', "Vivid", "Stronger colors"),
    ('WARM', "Warm", "Orange tones"),
    ('COLD', "Cold", "Blue tones"),
    ('DARK', "Dark", "Less light"),
    ('BRIGHT', "Brighter", "More light"),
    ('SEPIA', "Sepia", "Old brown photo"),
    ('VINTAGE', "Vintage", "Faded warm colors"),
    ('CONTRAST', "High Contrast", "Stronger lights and shadows"),
    ('VAPORWAVE', "Vaporwave", "Pink and purple tones"),
    ('MIRROR', "Mirror Picture", "Flip horizontally"),
    ('ZOOM_IN', "Slow Zoom In", "Move closer slowly from start to end"),
    ('ZOOM_OUT', "Slow Zoom Out", "Move away slowly from start to end"),
)
ZOOM = 1.15
MODIFIER = "AGE cor"
ZOOM_PREFIX = "AGE zoom "  # so os efeitos criados aqui sao ajustados automaticamente
TEXT_HOME = "age_text_home"
SOURCE_TYPES = {'IMAGE', 'MOVIE'}
GAINS = {'WARM': (1.15, 1.02, 0.85), 'COLD': (0.85, 1.0, 1.18)}
# (saturacao, gain, lift)
TONES = {
    'SEPIA': (0.0, (1.2, 1.0, 0.75), (1.0, 1.0, 1.0)),
    'VINTAGE': (0.6, (1.1, 1.0, 0.85), (1.08, 1.04, 1.02)),
    'VAPORWAVE': (1.3, (1.15, 0.9, 1.25), (1.05, 0.98, 1.1)),
}


def source_of(seq):
    """A strip de imagem ou video: o proprio, ou a entrada quando o selecionado e o zoom."""
    while seq is not None and seq.type == 'TRANSFORM' and seq.name.startswith((ZOOM_PREFIX, "AGE anim ")):
        seq = seq.input_1
    return seq if seq is not None and seq.type in SOURCE_TYPES else None


def zoom_of(scene, seq):
    for other in fades.current_strips(scene):
        if other.type == 'TRANSFORM' and other.name.startswith(ZOOM_PREFIX) and other.input_1 == seq:
            return other
    return None


# "Manter proporcao": a strip estica a imagem ate o quadro; o efeito Transform desfaz o esticamento.
# Fica na strip so a escolha (FIT). Os fatores aplicados ficam no efeito (FACTORS), para o tamanho poder
# ser lido das curvas mesmo depois de o projeto mudar de formato.
FIT = "age_fit"
FACTORS = "age_fit_factors"
_pixels_cache = {}
# chamados antes de criar ou tirar o efeito de uma strip (as transicoes usam o efeito como entrada)
LAYER_HOOKS = []


def _pixels(seq):
    """(largura, altura) do arquivo da strip, ou (0, 0)."""
    element = seq.elements[0]
    if element.orig_width and element.orig_height:
        return element.orig_width, element.orig_height
    if seq.type == 'MOVIE':
        path, data = seq.filepath, bpy.data.movieclips
    else:
        path, data = os.path.join(seq.directory, element.filename), bpy.data.images
    path = bpy.path.abspath(path)
    if path not in _pixels_cache:
        try:
            block = data.load(path)
            _pixels_cache[path] = tuple(block.size)
            data.remove(block)
        except RuntimeError:
            _pixels_cache[path] = (0, 0)
    return _pixels_cache[path]


def fit_factors(scene, seq):
    """(x, y) que multiplicam o tamanho do efeito para a imagem caber no quadro sem esticar."""
    if not seq.get(FIT):
        return 1.0, 1.0
    width, height = _pixels(seq)
    if seq.use_crop:
        width -= seq.crop.min_x + seq.crop.max_x
        height -= seq.crop.min_y + seq.crop.max_y
    if width <= 0 or height <= 0:
        return 1.0, 1.0
    render = scene.render
    ratio = ((width / height) /
             (render.resolution_x * render.pixel_aspect_x / (render.resolution_y * render.pixel_aspect_y)))
    return (1.0, 1.0 / ratio) if ratio > 1.0 else (ratio, 1.0)


def layer_factors(zoom):
    return tuple(zoom.get(FACTORS, (1.0, 1.0)))


def set_fit(scene, seq, on):
    """Liga ou desliga manter a proporcao, preservando zoom, tamanho e posicao."""
    if bool(seq.get(FIT)) == on:
        return
    if scene.sequence_editor.meta_stack:
        raise ValueError(iface_("Leave the meta strip before changing the size"))
    state = zoom_state(scene, seq)  # ler antes de mudar os fatores
    active = scene.sequence_editor.active_strip
    if active == zoom_of(scene, seq):
        active = seq  # o efeito vai ser recriado
    was_offset = seq.use_translation
    _remove_zoom(scene, seq)
    seq[FIT] = int(on)
    if on:
        seq.use_translation = False  # com deslocamento a imagem nao e esticada
    keep = state is not None and (state[0] is not None or state[2:] != (0.0, 0.0) or abs(state[1] - 1.0) > 1e-4)
    if on or keep:
        try:
            put_zoom(scene, seq, state or (None, 1.0, 0.0, 0.0))
        except ValueError:
            seq[FIT] = int(not on)
            seq.use_translation = was_offset
            if state is not None:
                put_zoom(scene, seq, state)
            raise
    scene.sequence_editor.active_strip = active


def refit(scene, zoom):
    """O formato do projeto ou o recorte mudou: ajusta as escalas do efeito no lugar."""
    seq = zoom.input_1
    if seq is None or not seq.get(FIT):
        return
    old, new = layer_factors(zoom), fit_factors(scene, seq)
    if abs(old[0] - new[0]) < 1e-5 and abs(old[1] - new[1]) < 1e-5:
        return
    for axis, before, after in zip("xy", old, new):
        prop = "scale_start_" + axis
        curve = _scale_curve(scene, zoom, axis)
        if curve is None:
            setattr(zoom, prop, getattr(zoom, prop) * after / before)
            continue
        for key in curve.keyframe_points:
            for point in (key.co, key.handle_left, key.handle_right):
                point[1] *= after / before
        curve.update()
        setattr(zoom, prop, curve.evaluate(scene.frame_current))
    zoom[FACTORS] = new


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


def _scale_curve(scene, zoom, axis="x"):
    adt = scene.animation_data
    return adt.action.fcurves.find(zoom.path_from_id("scale_start_" + axis)) if adt and adt.action else None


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
    return kind, size / layer_factors(zoom)[0], zoom.translate_start_x, zoom.translate_start_y


def set_size(scene, zoom, size):
    """Muda o tamanho do efeito mantendo o zoom lento, se houver."""
    fx, fy = layer_factors(zoom)
    curve = _scale_curve(scene, zoom)
    if curve is None or not curve.keyframe_points:
        zoom.scale_start_x = size * fx
        if not zoom.use_uniform_scale:
            zoom.scale_start_y = size * fy
        return
    ratio = size * fx / max(min(key.co[1] for key in curve.keyframe_points), 1e-6)
    for axis in "xy":
        curve = _scale_curve(scene, zoom, axis)
        if curve is None:
            continue
        for key in curve.keyframe_points:
            for point in (key.co, key.handle_left, key.handle_right):
                point[1] *= ratio
        curve.update()
        setattr(zoom, "scale_start_" + axis, curve.evaluate(scene.frame_current))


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
        raise ValueError(iface_("Leave the meta strip before changing the size"))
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
    for hook in LAYER_HOOKS:
        hook(scene, seq)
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
    for hook in LAYER_HOOKS:
        hook(scene, seq)
    ed = scene.sequence_editor
    start, end = seq.frame_final_start, seq.frame_final_end
    strips = fades.current_strips(scene)
    channel = next((c for c in range(seq.channel + 1, 33)
                    if not any(s.channel == c and s.frame_final_start < end and start < s.frame_final_end
                               for s in strips)), None)
    if channel is None:
        raise ValueError(iface_("No free channel above the strip"))
    fade = fades.fade_read(scene, seq)
    if fade is None:
        raise ValueError(iface_("The strip already has its own opacity animation"))
    if fade[0] or fade[1]:
        fades.fade_write(scene, seq, 0, 0, fade[2])
    zoom = ed.sequences.new_effect((ZOOM_PREFIX + seq.name)[:60], 'TRANSFORM', channel, start,
                                   frame_end=end, seq1=seq)
    zoom.blend_type = 'ALPHA_OVER'
    zoom.blend_alpha = fade[2]
    fit = bool(seq.get(FIT))
    fx, fy = fit_factors(scene, seq)
    zoom.use_uniform_scale = not fit
    if fit:
        zoom[FACTORS] = (fx, fy)
    first, last = (ZOOM, 1.0) if out else (1.0, ZOOM)
    for axis, factor in (("x", fx), ("y", fy))[:2 if fit else 1]:
        prop = "scale_start_" + axis
        if not animate:
            setattr(zoom, prop, ZOOM * factor)
            continue
        for frame, value in ((start, first), (end - 1, last)):
            setattr(zoom, prop, value * factor)
            zoom.keyframe_insert(prop, frame=frame)
        curve = _scale_curve(scene, zoom, axis)
        for key in curve.keyframe_points:
            key.interpolation = 'LINEAR'
        curve.update()
        setattr(zoom, prop, curve.evaluate(scene.frame_current))
    # o original continua sendo a entrada do efeito, mas nao aparece por baixo dele
    seq.mute = True
    if fade[0] or fade[1]:
        fades.fade_write(scene, zoom, fade[0], fade[1], fade[2])
    texts_on_top(scene, zoom)


def texts_on_top(scene, top):
    """A imagem subiu para o canal de top: as legendas do mesmo trecho sobem para continuar visiveis.
    Devolve False se alguma ficou por baixo por falta de canal."""
    strips = list(fades.current_strips(scene))
    hidden = sorted((s for s in strips if (s.type == 'TEXT' and not s.mute or "age_anim_text" in s.keys()) and
                     s != top and s.channel < top.channel and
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
            home = text.get(TEXT_HOME)
            origin = home[0] if home and home[1] == text.channel else text.channel
            text.channel = channel
            text[TEXT_HOME] = (origin, text.channel)
    return done


def texts_home(scene):
    """Devolve ao canal de origem as legendas que texts_on_top subiu e que ja nao precisam estar no alto.
    Legenda movida pelo usuario fica onde esta."""
    strips = list(fades.current_strips(scene))
    for text in strips:
        home = text.get(TEXT_HOME)
        if home is None:
            continue
        origin, raised = home
        if text.channel != raised or text.lock:
            if text.channel != raised:
                del text[TEXT_HOME]
            continue
        busy = any(s != text and s.type != 'SOUND' and not s.mute and
                   (s.channel == origin or s.channel > origin and s.type != 'TEXT' and "age_anim_text" not in s.keys())
                   and s.frame_final_start < text.frame_final_end and text.frame_final_start < s.frame_final_end
                   for s in strips)
        if not busy:
            text.channel = origin
            del text[TEXT_HOME]


def apply_effect(scene, seq, effect, animate=True):
    """Aplica um efeito da galeria. Cor substitui cor; zoom substitui zoom; NONE tira os dois."""
    if scene.sequence_editor.meta_stack:
        raise ValueError(iface_("Leave the meta strip before applying effects"))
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
    if effect == 'NONE' and seq.get(FIT):  # a proporcao nao e um efeito: continua
        put_zoom(scene, seq, (None, 1.0, 0.0, 0.0))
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
    elif effect in TONES:
        saturation, gain, lift = TONES[effect]
        seq.color_saturation = saturation
        balance = seq.modifiers.new(MODIFIER, 'COLOR_BALANCE').color_balance
        balance.gain, balance.lift = gain, lift
    elif effect == 'CONTRAST':
        seq.modifiers.new(MODIFIER, 'BRIGHT_CONTRAST').contrast = 30.0


def sync_zoom(scene):
    """Arrastar ou aparar a imagem move o efeito, mas nao as chaves: refaz o zoom nas bordas novas."""
    if scene.sequence_editor is None:
        return
    for zoom in scene.sequence_editor.sequences_all:
        if zoom.type != 'TRANSFORM' or not zoom.name.startswith(ZOOM_PREFIX):
            continue
        refit(scene, zoom)
        start, end = zoom.frame_final_start, zoom.frame_final_end - 1
        for axis in "xy":
            curve = _scale_curve(scene, zoom, axis)
            if curve is None or len(curve.keyframe_points) != 2:
                continue
            first, last = curve.keyframe_points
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
            self.report({'ERROR'}, iface_("Select an unlocked image or movie strip"))
            return {'CANCELLED'}
        try:
            apply_effect(scene, seq, self.effect)
        except ValueError as ex:
            self.report({'ERROR'}, str(ex))
            return {'CANCELLED'}
        texts_home(scene)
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
        raise ValueError(iface_("Strip file not found"))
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
            _items.append((key, iface_(label), iface_(tip), _previews[name].icon_id, number))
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
        layout.label("Select an image or movie")
        return
    layout.operator("sequencer.effect_previews", text="See effects on this strip", icon_value=vicons.icon('preview'))
    if _items:
        layout.template_icon_view(context.window_manager, "sequencer_effect", show_labels=True, scale=8.0,
                                  image_aspect=_aspect)
    layout.prop(seq, "ae_fit")
    row = layout.row(align=True)
    row.operator("sequencer.effect_apply", text="Zoom +").effect = 'ZOOM_IN'
    row.operator("sequencer.effect_apply", text="Zoom -").effect = 'ZOOM_OUT'
    layout.operator("sequencer.effect_apply", text="Remove Effects", icon_value=vicons.icon('clear')).effect = 'NONE'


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


def _get_fit(self):
    return bool((source_of(self) or self).get(FIT))


def _set_fit(self, value):
    seq = source_of(self)
    if seq is None or seq.lock:
        return
    try:
        set_fit(self.id_data, seq, value)
    except ValueError as ex:
        print("Keep proportions:", ex)


def register_extra():
    bpy.types.Sequence.ae_fit = BoolProperty(
        name="Keep Proportions", description="Fit the picture inside the video without stretching it",
        get=_get_fit, set=_set_fit)
    bpy.app.handlers.scene_update_post.append(_sync_handler)
    bpy.types.WindowManager.sequencer_effect = EnumProperty(name="Effect", items=_enum_items, update=_picked)


def unregister_extra():
    global _previews
    if _sync_handler in bpy.app.handlers.scene_update_post:
        bpy.app.handlers.scene_update_post.remove(_sync_handler)
    del bpy.types.WindowManager.sequencer_effect
    del bpy.types.Sequence.ae_fit
    if _previews is not None:
        bpy.utils.previews.remove(_previews)
        _previews = None


classes = (
    SequencerEffectApply,
    SequencerEffectPreviews,
    SequencerEffectGallery,
)
