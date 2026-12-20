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

# Fade de entrada e saida das strips do Sequencer: alcas nos cantos de cima e operador para scripts.
# O fade sao keyframes comuns em blend_alpha (volume, no audio), entao outras versoes leem o mesmo resultado.

import bpy
import bgl
from bpy.app.translations import pgettext_iface as iface_
from bpy.types import Operator
from bpy.props import IntProperty, StringProperty

# altura da strip dentro do canal (SEQ_STRIP_OFSBOTTOM / SEQ_STRIP_OFSTOP)
STRIP_BOTTOM = 0.2
STRIP_TOP = 0.8
HANDLE_PX = 9


def fade_prop(seq):
    return "volume" if seq.type == 'SOUND' else "blend_alpha"


def fade_target(scene, seq):
    """Com zoom lento, quem aparece (e recebe o fade) e o efeito, nao a strip original muda."""
    # a animacao fica por cima do zoom, que fica por cima da strip; as de baixo ficam mudas
    while seq.mute and seq.type != 'SOUND':
        above = [s for s in current_strips(scene)
                 if s.type == 'TRANSFORM' and s.input_1 == seq and s.name.startswith(("AGE zoom ", "AGE anim "))]
        if not above:
            break
        seq = above[0]
    return seq


def fade_curve(scene, seq):
    seq = fade_target(scene, seq)
    adt = scene.animation_data
    if adt is None or adt.action is None:
        return None
    return adt.action.fcurves.find(seq.path_from_id(fade_prop(seq)))


def fade_read(scene, seq):
    """(entrada, saida, pico) em frames, ou None se a curva foi animada de outro jeito."""
    seq = fade_target(scene, seq)
    fcu = fade_curve(scene, seq)
    if fcu is None:
        return 0, 0, getattr(seq, fade_prop(seq))
    if len(fcu.modifiers) or any(k.interpolation != 'LINEAR' for k in fcu.keyframe_points):
        return None
    pts = [tuple(k.co) for k in fcu.keyframe_points]
    peak = max((y for _x, y in pts), default=0.0)
    if not 2 <= len(pts) <= 4 or peak <= 0.0:
        return None
    zeros = [abs(y) < 1e-4 for _x, y in pts]
    if any(not z and abs(y - peak) > 1e-4 for z, (_x, y) in zip(zeros, pts)):
        return None
    if any(zeros[1:-1]) or not (zeros[0] or zeros[-1]):
        return None
    fade_in = int(round(pts[1][0] - pts[0][0])) if zeros[0] else 0
    fade_out = int(round(pts[-1][0] - pts[-2][0])) if zeros[-1] else 0
    return fade_in, fade_out, peak


def fade_write(scene, seq, fade_in, fade_out, peak):
    seq = fade_target(scene, seq)
    prop = fade_prop(seq)
    start = seq.frame_final_start
    last = seq.frame_final_end - 1
    fade_in = max(0, min(fade_in, last - start))
    fade_out = max(0, min(fade_out, last - start - fade_in))

    fcu = fade_curve(scene, seq)
    if fcu is not None:
        scene.animation_data.action.fcurves.remove(fcu)

    if fade_in or fade_out:
        keys = {}
        if fade_in:
            keys[start] = 0.0
            keys[start + fade_in] = peak
        if fade_out:
            keys[last - fade_out] = peak
            keys[last] = 0.0
        for frame, value in sorted(keys.items()):
            setattr(seq, prop, value)
            seq.keyframe_insert(prop, frame=frame)
        fcu = fade_curve(scene, seq)
        for key in fcu.keyframe_points:
            key.interpolation = 'LINEAR'
        fcu.update()
        setattr(seq, prop, fcu.evaluate(scene.frame_current))
    else:
        setattr(seq, prop, peak)


def current_strips(scene):
    ed = scene.sequence_editor
    if ed is None:
        return []
    return ed.meta_stack[-1].sequences if ed.meta_stack else ed.sequences


class SequencerFadeSet(Operator):
    """Set the fade in and fade out of strips, in frames (-1 keeps the current value)"""

    bl_idname = "sequencer.fade_set"
    bl_label = "Set Strip Fade"
    bl_options = {'REGISTER', 'UNDO'}

    strip: StringProperty(
        name="Strip",
        description="Strip name; empty applies to the selected strips",
        options={'SKIP_SAVE'},
    )
    fade_in: IntProperty(name="Fade In", min=-1, default=15)
    fade_out: IntProperty(name="Fade Out", min=-1, default=15)

    @classmethod
    def poll(cls, context):
        return context.scene is not None and context.scene.sequence_editor is not None

    def execute(self, context):
        scene = context.scene
        if self.strip:
            seq = scene.sequence_editor.sequences_all.get(self.strip)
            strips = [seq] if seq else []
        else:
            strips = [s for s in current_strips(scene) if s.select]
        if not strips:
            self.report({'ERROR'}, iface_("No strip to fade"))
            return {'CANCELLED'}

        done = 0
        for seq in strips:
            if seq.lock:
                self.report({'WARNING'}, iface_("Strip %s is locked") % seq.name)
                continue
            fade = fade_read(scene, seq)
            if fade is None:
                self.report({'WARNING'}, iface_("Strip %s already has its own animation") % seq.name)
                continue
            fade_write(scene, seq,
                       fade[0] if self.fade_in < 0 else self.fade_in,
                       fade[1] if self.fade_out < 0 else self.fade_out,
                       fade[2])
            done += 1
        return {'FINISHED'} if done else {'CANCELLED'}


def handle_positions(v2d, seq, fade):
    """Centro das duas alcas em pixels da regiao."""
    top = seq.channel + STRIP_TOP
    left = v2d.view_to_region(seq.frame_final_start + fade[0], top, clip=False)
    right = v2d.view_to_region(seq.frame_final_end - fade[1], top, clip=False)
    return (left[0] + HANDLE_PX / 2, left[1] - HANDLE_PX / 2), (right[0] - HANDLE_PX / 2, right[1] - HANDLE_PX / 2)


def strip_wide_enough(v2d, seq):
    left = v2d.view_to_region(seq.frame_final_start, seq.channel, clip=False)[0]
    right = v2d.view_to_region(seq.frame_final_end, seq.channel, clip=False)[0]
    return right - left > HANDLE_PX * 4


class SequencerFadeDrag(Operator):
    """Drag a top corner of a strip to fade it"""

    bl_idname = "sequencer.fade_drag"
    bl_label = "Drag Strip Fade"
    bl_options = {'UNDO', 'INTERNAL'}

    @classmethod
    def poll(cls, context):
        space = context.space_data
        return (space is not None and space.type == 'SEQUENCE_EDITOR' and
                context.region is not None and context.region.type == 'WINDOW' and
                context.scene.sequence_editor is not None)

    def invoke(self, context, event):
        scene = context.scene
        v2d = context.region.view2d
        mx, my = event.mouse_region_x, event.mouse_region_y
        for seq in current_strips(scene):
            if seq.lock or not strip_wide_enough(v2d, seq):
                continue
            fade = fade_read(scene, seq)
            if fade is None:
                continue
            for side, (x, y) in enumerate(handle_positions(v2d, seq, fade)):
                if abs(mx - x) <= HANDLE_PX and abs(my - y) <= HANDLE_PX:
                    self.strip_name = seq.name
                    self.side = side
                    self.original = fade
                    context.window_manager.modal_handler_add(self)
                    return {'RUNNING_MODAL'}
        return {'PASS_THROUGH'}

    def apply(self, context, fade_in, fade_out):
        seq = context.scene.sequence_editor.sequences_all[self.strip_name]
        fade_write(context.scene, seq, fade_in, fade_out, self.original[2])
        context.area.header_text_set(iface_("Fade in: %d   Fade out: %d") % (fade_in, fade_out))
        context.area.tag_redraw()

    def finish(self, context):
        context.area.header_text_set()
        context.area.tag_redraw()

    def modal(self, context, event):
        if event.type == 'MOUSEMOVE':
            seq = context.scene.sequence_editor.sequences_all[self.strip_name]
            frame = context.region.view2d.region_to_view(event.mouse_region_x, event.mouse_region_y)[0]
            length = seq.frame_final_end - 1 - seq.frame_final_start
            fade_in, fade_out = self.original[0], self.original[1]
            if self.side == 0:
                fade_in = max(0, min(int(round(frame - seq.frame_final_start)), length - fade_out))
            else:
                fade_out = max(0, min(int(round(seq.frame_final_end - frame)), length - fade_in))
            self.apply(context, fade_in, fade_out)
        elif event.type == 'LEFTMOUSE' and event.value == 'RELEASE':
            self.finish(context)
            return {'FINISHED'}
        elif event.type in {'ESC', 'RIGHTMOUSE'}:
            self.apply(context, self.original[0], self.original[1])
            self.finish(context)
            return {'CANCELLED'}
        return {'RUNNING_MODAL'}


def draw_fades():
    context = bpy.context
    scene = context.scene
    region = context.region
    if region is None or region.type != 'WINDOW' or scene.sequence_editor is None:
        return
    v2d = region.view2d
    origin = v2d.region_to_view(0, 0)
    unit = v2d.region_to_view(100, 100)
    px_x = (unit[0] - origin[0]) / 100.0
    px_y = (unit[1] - origin[1]) / 100.0

    bgl.glEnable(bgl.GL_BLEND)
    for seq in current_strips(scene):
        fade = fade_read(scene, seq)
        if fade is None:
            continue
        start, end = seq.frame_final_start, seq.frame_final_end
        bottom, top = seq.channel + STRIP_BOTTOM, seq.channel + STRIP_TOP

        # rampa: parte escura acima da linha do fade
        for frames, edge, sign in ((fade[0], start, 1), (fade[1], end, -1)):
            if not frames:
                continue
            bgl.glColor4f(0.0, 0.0, 0.0, 0.45)
            bgl.glBegin(bgl.GL_TRIANGLES)
            bgl.glVertex2f(edge, bottom)
            bgl.glVertex2f(edge, top)
            bgl.glVertex2f(edge + sign * frames, top)
            bgl.glEnd()
            bgl.glColor4f(1.0, 1.0, 1.0, 0.8)
            bgl.glBegin(bgl.GL_LINES)
            bgl.glVertex2f(edge, bottom)
            bgl.glVertex2f(edge + sign * frames, top)
            bgl.glEnd()

        if seq.lock or not (seq.select or fade[0] or fade[1]) or not strip_wide_enough(v2d, seq):
            continue
        bgl.glColor4f(1.0, 0.85, 0.25, 1.0)
        for x in (start + fade[0], end - fade[1] - HANDLE_PX * px_x):
            bgl.glBegin(bgl.GL_QUADS)
            bgl.glVertex2f(x, top)
            bgl.glVertex2f(x + HANDLE_PX * px_x, top)
            bgl.glVertex2f(x + HANDLE_PX * px_x, top - HANDLE_PX * px_y)
            bgl.glVertex2f(x, top - HANDLE_PX * px_y)
            bgl.glEnd()
    bgl.glDisable(bgl.GL_BLEND)
    bgl.glColor4f(0.0, 0.0, 0.0, 1.0)


_keymaps = []
_draw_handle = []


def register_extra():
    _draw_handle.append(bpy.types.SpaceSequenceEditor.draw_handler_add(draw_fades, (), 'WINDOW', 'POST_VIEW'))
    keyconfig = bpy.context.window_manager.keyconfigs.addon
    if keyconfig:
        # "View2D" vem antes do atalho de mudar o frame no clique; o poll restringe a timeline do Sequencer
        km = keyconfig.keymaps.new(name="View2D")
        _keymaps.append((km, km.keymap_items.new("sequencer.fade_drag", 'LEFTMOUSE', 'PRESS')))


def unregister_extra():
    for handle in _draw_handle:
        bpy.types.SpaceSequenceEditor.draw_handler_remove(handle, 'WINDOW')
    _draw_handle.clear()
    for km, kmi in _keymaps:
        km.keymap_items.remove(kmi)
    _keymaps.clear()


classes = (
    SequencerFadeSet,
    SequencerFadeDrag,
)
