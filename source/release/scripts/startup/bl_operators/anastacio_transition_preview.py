# SPDX-License-Identifier: GPL-2.0-or-later
"""Preview of the Scene actuator transitions over the 3D View, with the same GLSL as the game."""

import os
import time
import traceback
import zlib

import bgl
import bpy

LOOPS = 2
HOLD = 0.4  # seconds still on the first and last picture
SIZE = (384, 216)  # of the example pictures and of the preview box at 72 dpi

_HEADER = """
#version 120
varying vec2 uv_varying;
uniform sampler2D from_texture;
uniform sampler2D to_texture;
uniform float progress;
uniform float ratio;
uniform vec3 transition_color;
vec4 getFromColor(vec2 uv) { return texture2D(from_texture, uv); }
vec4 getToColor(vec2 uv) { return texture2D(to_texture, uv); }
"""

_MAIN = """
void main(void)
{
    gl_FragColor = vec4(transition(uv_varying).rgb, 1.0);
}
"""

_VERTEX = """
#version 120
varying vec2 uv_varying;
void main(void)
{
    uv_varying = gl_MultiTexCoord0.st;
    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
}
"""

_TEMPLATE = """// Custom scene transition: define vec4 transition(vec2 uv), as in gl-transitions.
// uv goes from 0 to 1, progress from 0 (old scene) to 1 (new scene).
// Also given: float ratio (width / height), vec3 transition_color,
// getFromColor(uv) (old scene) and getToColor(uv) (new scene).
// Write floats with a point (1.0, not 1): the Web version requires it.

vec4 transition(vec2 uv)
{
\tfloat distance_to_center = length((uv - 0.5) * vec2(ratio, 1.0));
\tfloat radius = progress * length(vec2(ratio, 1.0)) * 0.5;
\tif (distance_to_center < radius) {
\t\treturn getToColor(uv);
\t}
\treturn getFromColor(uv);
}
"""

_running = None
_last = None  # last preview, for the automated test


def effect_source(name):
    """Block "//EFFECT name" of anastacio_transitions.glsl, or None."""
    path = _module_file("anastacio_transitions.glsl")
    if path:
        with open(path, encoding="utf-8") as handle:
            blocks = handle.read().split("//EFFECT ")[1:]
        for block in blocks:
            title, _, body = block.partition("\n")
            if title.strip() == name:
                return body
    return None


def _print_log(get_log, name):
    """Why a shader of the user did not compile or link, in the console."""
    size = bgl.Buffer(bgl.GL_INT, 1)
    text = bgl.Buffer(bgl.GL_BYTE, 4096)
    get_log(name, 4096, size, text)
    print("Transition shader:\n" + bytes(c & 255 for c in text[:size[0]]).decode("utf-8", "replace"))


def _compile(source):
    program = bgl.glCreateProgram()
    status = bgl.Buffer(bgl.GL_INT, 1)
    for kind, text in ((bgl.GL_VERTEX_SHADER, _VERTEX), (bgl.GL_FRAGMENT_SHADER, source)):
        shader = bgl.glCreateShader(kind)
        bgl.glShaderSource(shader, text)
        bgl.glCompileShader(shader)
        bgl.glGetShaderiv(shader, bgl.GL_COMPILE_STATUS, status)
        if status[0] != bgl.GL_TRUE:
            _print_log(bgl.glGetShaderInfoLog, shader)
            bgl.glDeleteShader(shader)
            bgl.glDeleteProgram(program)
            return 0
        bgl.glAttachShader(program, shader)
        bgl.glDeleteShader(shader)
    bgl.glLinkProgram(program)
    bgl.glGetProgramiv(program, bgl.GL_LINK_STATUS, status)
    if status[0] != bgl.GL_TRUE:
        _print_log(bgl.glGetProgramInfoLog, program)
        bgl.glDeleteProgram(program)
        return 0
    return program


def _module_file(name):
    for base in bpy.utils.script_paths("modules"):
        path = os.path.join(base, name)
        if os.path.isfile(path):
            return path
    return None


def _example_image(second):
    """RGBA bytes, bottom row first: the picture with the big A or with the big B.
    Made by tools/gerar_imagens_transicao.py."""
    path = _module_file("anastacio_transition_%s.bin" % ("b" if second else "a"))
    with open(path, "rb") as handle:
        pixels = zlib.decompress(handle.read())
    # glTexImage2D reads the whole picture: a short file would make the driver read past the buffer
    if len(pixels) != SIZE[0] * SIZE[1] * 4:
        raise ValueError("Wrong size: " + path)
    return pixels


def _texture(second):
    width, height = SIZE
    pixels = list(_example_image(second))
    data = bgl.Buffer(bgl.GL_BYTE, len(pixels), pixels)  # unsigned in this bgl
    name = bgl.Buffer(bgl.GL_INT, 1)
    bgl.glGenTextures(1, name)
    bgl.glBindTexture(bgl.GL_TEXTURE_2D, name[0])
    bgl.glTexImage2D(bgl.GL_TEXTURE_2D, 0, bgl.GL_RGBA, width, height, 0, bgl.GL_RGBA, bgl.GL_UNSIGNED_BYTE, data)
    for parameter, value in ((bgl.GL_TEXTURE_MIN_FILTER, bgl.GL_LINEAR), (bgl.GL_TEXTURE_MAG_FILTER, bgl.GL_LINEAR),
                             (bgl.GL_TEXTURE_WRAP_S, bgl.GL_CLAMP_TO_EDGE),
                             (bgl.GL_TEXTURE_WRAP_T, bgl.GL_CLAMP_TO_EDGE)):
        bgl.glTexParameteri(bgl.GL_TEXTURE_2D, parameter, value)
    bgl.glBindTexture(bgl.GL_TEXTURE_2D, 0)
    return name


class Preview:
    def __init__(self, source, duration, color, area=0):
        self.area = area  # as_pointer() of the only 3D View that draws it
        self.source = source
        self.duration = duration
        self.color = color
        self.program = None  # built on the first draw, with the GL context current
        self.textures = []
        self.failed = False
        self.error = ''
        self.frames = 0
        self.start = time.time()

    def progress(self):
        t = (time.time() - self.start) % (self.duration + 2 * HOLD)
        return min(max((t - HOLD) / self.duration, 0.0), 1.0)

    def done(self):
        return self.failed or time.time() - self.start >= LOOPS * (self.duration + 2 * HOLD)

    def draw(self):
        if bpy.context.area.as_pointer() != self.area:
            return
        # The interface caches the bound textures (fonts, icons): everything touched is put back.
        bgl.glPushAttrib(bgl.GL_ALL_ATTRIB_BITS)
        try:
            self._draw()
            self.frames += 1
        except Exception:
            self.failed = True
            self.error = traceback.format_exc()
            print(self.error)
        finally:
            bgl.glPopAttrib()

    def _draw(self):
        region = bpy.context.region
        if self.program is None:
            self.program = _compile(self.source)
            if not self.program:
                self.failed = True
                return
            for second in (False, True):  # one by one: free() reaches the first if the second fails
                self.textures.append(_texture(second))
        if not self.program:
            return

        scale = bpy.context.user_preferences.system.dpi / 72.0
        width = int(min(SIZE[0] * scale, region.width * 0.8, region.height * 0.8 * 16 / 9))
        height = width * 9 // 16
        x = (region.width - width) // 2
        y = (region.height - height) // 2

        previous = bgl.Buffer(bgl.GL_INT, 1)
        bgl.glGetIntegerv(bgl.GL_CURRENT_PROGRAM, previous)
        # dark frame around the box
        bgl.glUseProgram(0)
        bgl.glDisable(bgl.GL_TEXTURE_2D)
        bgl.glColor3f(0.08, 0.08, 0.09)
        bgl.glRecti(x - 4, y - 4, x + width + 4, y + height + 4)

        bgl.glUseProgram(self.program)
        try:
            self._quad(x, y, width, height)
        finally:
            bgl.glUseProgram(previous[0])

    def _quad(self, x, y, width, height):
        for unit, uniform in enumerate(("from_texture", "to_texture")):
            bgl.glActiveTexture(bgl.GL_TEXTURE0 + unit)
            bgl.glBindTexture(bgl.GL_TEXTURE_2D, self.textures[unit][0])
            bgl.glUniform1i(bgl.glGetUniformLocation(self.program, uniform), unit)
        bgl.glUniform1f(bgl.glGetUniformLocation(self.program, "progress"), self.progress())
        bgl.glUniform1f(bgl.glGetUniformLocation(self.program, "ratio"), width / max(height, 1.0))
        bgl.glUniform3f(bgl.glGetUniformLocation(self.program, "transition_color"), *self.color)

        bgl.glBegin(bgl.GL_QUADS)
        for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
            bgl.glTexCoord2f(u, v)
            bgl.glVertex2f(x + u * width, y + v * height)
        bgl.glEnd()

        for unit in (1, 0):
            bgl.glActiveTexture(bgl.GL_TEXTURE0 + unit)
            bgl.glBindTexture(bgl.GL_TEXTURE_2D, 0)

    def free(self):
        if self.program:
            bgl.glDeleteProgram(self.program)
        for name in self.textures:
            bgl.glDeleteTextures(1, name)
        self.textures = []
        self.program = 0


class LOGIC_OT_scene_transition_preview(bpy.types.Operator):
    """Play the transition twice over the 3D View, with example pictures (Esc or click stops)"""
    bl_idname = "logic.scene_transition_preview"
    bl_label = "Preview Transition"

    @classmethod
    def poll(cls, context):
        return getattr(context, "scene_actuator", None) is not None

    def invoke(self, context, event):
        global _running
        actuator = context.scene_actuator
        if _running is not None:
            _running._finish(context)
        areas = [a for a in context.screen.areas if a.type == 'VIEW_3D']
        if not areas:
            self.report({'WARNING'}, "Open a 3D View to see the preview")
            return {'CANCELLED'}
        if actuator.transition == 'CUSTOM':
            body = actuator.transition_text and actuator.transition_text.as_string() + "\n"
        else:
            body = effect_source(actuator.transition)
        if body is None:
            self.report({'WARNING'}, "Transition effect not found")
            return {'CANCELLED'}
        self.preview = Preview(_HEADER + body + _MAIN, max(actuator.transition_duration, 0.1),
                               tuple(actuator.transition_color), areas[0].as_pointer())
        self.handle = bpy.types.SpaceView3D.draw_handler_add(self.preview.draw, (), 'WINDOW', 'POST_PIXEL')
        self.timer = context.window_manager.event_timer_add(1.0 / 60.0, context.window)
        context.window_manager.modal_handler_add(self)
        _running = self
        global _last
        _last = self.preview
        self._redraw(context)
        return {'RUNNING_MODAL'}

    def modal(self, context, event):
        if _running is not self:
            return {'FINISHED'}
        stop = event.type == 'ESC' or (event.type in {'LEFTMOUSE', 'RIGHTMOUSE'} and event.value == 'PRESS')
        if stop or (event.type == 'TIMER' and (self.preview.done() or self._area(context) is None)):
            if self.preview.failed:
                self.report({'WARNING'}, "Preview failed, see the console" if self.preview.error else
                            "The transition shader did not compile, see the console")
            self._finish(context)
            return {'FINISHED'}
        if event.type == 'TIMER':
            self._redraw(context)
        return {'PASS_THROUGH'}

    def cancel(self, context):
        self._finish(context)

    def _finish(self, context):
        global _running
        if _running is not self:
            return
        _running = None
        bpy.types.SpaceView3D.draw_handler_remove(self.handle, 'WINDOW')
        self.preview.free()
        if context.window_manager:
            context.window_manager.event_timer_remove(self.timer)
        self._redraw(context)

    @classmethod
    def unregister(cls):
        # Reload scripts or exit while playing: no handler, timer or GL object stays behind.
        if _running is not None:
            _running._finish(bpy.context)

    def _area(self, context):
        if context.screen:
            for area in context.screen.areas:
                if area.type == 'VIEW_3D' and area.as_pointer() == self.preview.area:
                    return area
        return None

    def _redraw(self, context):
        area = self._area(context)
        if area is not None:
            area.tag_redraw()


class LOGIC_OT_scene_transition_new_text(bpy.types.Operator):
    """Create a text with an example transition, ready to edit"""
    bl_idname = "logic.scene_transition_new_text"
    bl_label = "New Transition Shader"
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        return getattr(context, "scene_actuator", None) is not None

    def execute(self, context):
        text = bpy.data.texts.new("transition.glsl")
        text.write(_TEMPLATE)
        context.scene_actuator.transition_text = text
        self.report({'INFO'}, "Edit the text %s in a Text Editor" % text.name)
        return {'FINISHED'}


classes = (
    LOGIC_OT_scene_transition_preview,
    LOGIC_OT_scene_transition_new_text,
)
