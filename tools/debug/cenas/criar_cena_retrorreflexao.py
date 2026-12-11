"""Night road example for Material.retroreflection (road signs, reflective vest, tape).
Run: AnastacioEngine -b --factory-startup --python this.py -- <output.range> [--frente]
Top row of signs: retroreflection ON. Bottom row: same materials, OFF.
In game, smooth automatic motion (SPACE switches mode, P pauses, Esc quits):
1) the headlight slides away from the camera and back (the effect fades and returns; the small
white ball at the bottom shows where the headlight is);
T turns the effect of the top row off and on (live change through the material Python API);
2) the car (camera + headlight) approaches and weaves, so the effect stays.
"""
import bpy
import math
import random
import sys
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
output = args[0]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.resolution_x = 1280
scene.game_settings.resolution_y = 720
scene.game_settings.use_shading_nodes = False
world = bpy.data.worlds.new("Night")
world.horizon_color = (0.004, 0.006, 0.012)
world.ambient_color = (0.0, 0.0, 0.0)
scene.world = world


def material(name, color, retro=0.0, rough=0.3, spec=0.05, width=20.0):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = color
    mat.diffuse_intensity = 0.8
    mat.specular_color = (1, 1, 1)
    mat.specular_intensity = spec
    mat.specular_shader = 'COOKTORR'
    mat.specular_hardness = 12
    mat.specular_roughness_bsdf = rough
    # new materials start half metallic: its colored highlight would outshine the signs without the effect
    mat.specular_metallic_bsdf = 0.0
    mat.retroreflection = retro
    mat.retroreflection_angle = width
    return mat


def mesh(name, verts, mat, location):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], [list(range(len(verts)))])
    me.materials.append(mat)
    me.uv_textures.new()
    for loop, uv in zip(me.loops, me.uv_layers[0].data):
        co = me.vertices[loop.vertex_index].co
        uv.uv = (co.x, co.z)  # 1 UV unit = 1 meter
    ob = bpy.data.objects.new(name, me)
    ob.location = location
    scene.objects.link(ob)
    return ob


def ngon(sides, radius, start):
    # In the XZ plane, facing -Y (toward the driver).
    return [(radius * math.cos(start + 2 * math.pi * i / sides), 0.0,
             radius * math.sin(start + 2 * math.pi * i / sides)) for i in range(sides)]


def rect(w, h):
    return [(-w / 2, 0, -h / 2), (w / 2, 0, -h / 2), (w / 2, 0, h / 2), (-w / 2, 0, h / 2)]


def honeycomb():
    """Seamless prismatic-sheeting cells: 4 across, dark seams, one glinting facet per cell."""
    width, height, r3 = 256, 222, math.sqrt(3.0)
    shades = (1.0, 0.62, 0.85, 0.5, 0.75, 0.95, 0.55, 0.8)
    pixels = []
    for j in range(height):
        for i in range(width):
            x, y = 4.0 * (i + 0.5) / width, 2.0 * r3 * (j + 0.5) / height
            best = []
            for row in range(-1, 6):  # row height r3 / 2, odd rows shifted half a cell
                cy = row * r3 / 2.0
                shift = 0.5 * (row % 2)
                col = round(x - shift)
                for c in (col - 1, col, col + 1):
                    best.append((math.hypot(x - c - shift, y - cy), (c % 4 + 3 * (row % 4)) % 8,
                                 x - c - shift, y - cy))
            best.sort()
            v = 0.12 if best[1][0] - best[0][0] < 0.09 else 0.6 * shades[best[0][1]]
            if math.hypot(best[0][2] + 0.13, best[0][3] - 0.13) < 0.11:
                v = 1.0  # the glint
            pixels += (v, v, v, 1.0)
    return mask_texture("Honeycomb", width, height, pixels)


def beads():
    """Glass-bead fabric: fine grain with scattered bright points."""
    random.seed(7)
    size = 256
    cells = [[1.0 if random.random() < 0.12 else random.uniform(0.3, 0.6) for _ in range(128)]
             for _ in range(128)]
    pixels = []
    for j in range(size):
        for i in range(size):
            v = cells[j // 2][i // 2]
            pixels += (v, v, v, 1.0)
    return mask_texture("Beads", size, size, pixels)


def mask_texture(name, width, height, pixels):
    image = bpy.data.images.new(name, width, height, alpha=True)
    image.pixels = pixels
    image.pack(as_png=True)
    tex = bpy.data.textures.new(name, type='IMAGE')
    tex.image = image
    return tex


def sheeting(mat, tex, scale=(2.0, 2.31, 1.0)):
    """The pattern goes into the specular color, so only the returned light shows it."""
    slot = mat.texture_slots.add()
    slot.texture = tex
    slot.texture_coords = 'UV'
    slot.scale = scale
    slot.use_map_color_diffuse = False
    slot.use_map_color_spec = True
    slot.blend_type = 'MULTIPLY'


def signs(tag, z, retro):
    white = material("White" + tag, (0.8, 0.8, 0.8), retro)
    red = material("Red" + tag, (0.7, 0.02, 0.02), retro)
    yellow = material("Yellow" + tag, (0.9, 0.6, 0.0), retro)
    green = material("Green" + tag, (0.0, 0.3, 0.1), retro)
    black = material("Black" + tag, (0.01, 0.01, 0.01))
    # stop sign
    mesh("StopBorder" + tag, ngon(8, 0.85, math.pi / 8), white, (-3.2, 0, z))
    mesh("StopFace" + tag, ngon(8, 0.74, math.pi / 8), red, (-3.2, -0.01, z))
    mesh("StopBar" + tag, rect(0.95, 0.24), white, (-3.2, -0.02, z))
    # warning diamond
    mesh("WarnBorder" + tag, ngon(4, 0.95, 0.0), black, (-1.0, 0, z))
    mesh("WarnFace" + tag, ngon(4, 0.86, 0.0), yellow, (-1.0, -0.01, z))
    mesh("WarnMark" + tag, rect(0.16, 0.65), black, (-1.0, -0.02, z + 0.1))
    mesh("WarnDot" + tag, rect(0.16, 0.16), black, (-1.0, -0.02, z - 0.4))
    # direction board
    mesh("Board" + tag, rect(2.0, 1.2), white, (1.5, 0, z))
    mesh("BoardFace" + tag, rect(1.86, 1.06), green, (1.5, -0.01, z))
    arrow = [(-0.65, 0, -0.1), (0.2, 0, -0.1), (0.2, 0, -0.35), (0.7, 0, 0.0),
             (0.2, 0, 0.35), (0.2, 0, 0.1), (-0.65, 0, 0.1)]
    mesh("Arrow" + tag, arrow, white, (1.5, -0.02, z))
    # reflective safety vest
    cloth = material("Vest" + tag, (0.9, 0.25, 0.0), retro * 0.4)
    tape = material("Tape" + tag, (0.6, 0.65, 0.7), retro * 2.0)
    mesh("Vest" + tag, rect(1.0, 1.4), cloth, (3.6, 0, z))
    for i, dz in enumerate((-0.35, 0.0)):
        mesh("Tape%d%s" % (i, tag), rect(1.0, 0.14), tape, (3.6, -0.01, z + dz))


signs("On", 3.0, 4.0)
cells, grain = honeycomb(), beads()
for mat in bpy.data.materials:
    if mat.retroreflection > 0.0:
        if mat.name.startswith(("Vest", "Tape")):
            sheeting(mat, grain, (2.0, 2.0, 1.0))
        else:
            sheeting(mat, cells)
signs("Off", 1.0, 0.0)

road = material("Road", (0.06, 0.06, 0.065))
bpy.ops.mesh.primitive_plane_add(location=(0, -10, 0))
bpy.context.object.scale = (8, 20, 1)
bpy.context.object.data.materials.append(road)
# lane studs (retroreflective) and painted dashes (not)
stud = material("Stud", (0.9, 0.7, 0.1), 3.0)
paint = material("Paint", (0.6, 0.6, 0.6))
for i in range(12):
    y = -22 + i * 2.0
    mesh("Stud%d" % i, rect(0.18, 0.12), stud, (-2.0, y, 0.08))
    bpy.ops.mesh.primitive_plane_add(location=(2.0, y, 0.01))
    bpy.context.object.scale = (0.07, 0.5, 1)
    bpy.context.object.data.materials.append(paint)

bpy.ops.object.camera_add(location=(0.2, -11.0, 2.1), rotation=(math.radians(90), 0, 0))
cam = bpy.context.object
cam.name = "Driver"
cam.data.lens = 35
scene.camera = cam

bpy.ops.object.lamp_add(type='SPOT', location=(0.2, -11.0, 1.9), rotation=(math.radians(90), 0, 0))
head = bpy.context.object
head.name = "Headlight"
lamp = head.data
lamp.energy = 0.7
lamp.distance = 40.0
lamp.falloff_type = 'INVERSE_LINEAR'
lamp.spot_size = math.radians(85)
lamp.spot_blend = 0.6
lamp.shadow_method = 'NOSHADOW'
head.parent = cam
scene.update()
head.matrix_parent_inverse = cam.matrix_world.inverted()

marker = material("Marker", (1, 1, 1))
marker.use_shadeless = True
bpy.ops.mesh.primitive_uv_sphere_add(size=0.12, location=(0.2, -5.0, 0.35))
bpy.context.object.name = "HeadlightMarker"
bpy.context.object.data.materials.append(marker)

text = bpy.data.texts.new("drive.py")
text.write('''import Range
import math

def main():
    cam = Range.logic.getCurrentController().owner
    kb = Range.logic.keyboard.inputs
    ev = Range.events
    pressed = lambda k: Range.logic.KX_INPUT_JUST_ACTIVATED in kb[k].queue
    if pressed(ev.SPACEKEY):
        cam["mode"] = 1 - cam.get("mode", 0)
        cam["t"] = 0.0
    # T: turn the effect of the top row off and on while the game runs
    if pressed(ev.TKEY):
        off = not cam.get("off", False)
        cam["off"] = off
        for ob in cam.scene.objects:
            if ob.name.endswith("On"):
                mat = ob.meshes[0].materials[0]
                if ob.name + "_retro" not in cam:
                    cam[ob.name + "_retro"] = mat.retroreflection
                mat.retroreflection = 0.0 if off else cam[ob.name + "_retro"]
    if pressed(ev.PKEY):
        cam["paused"] = not cam.get("paused", False)
    now = Range.logic.getRealTime()
    if not cam.get("paused", False):
        # real elapsed time, so the speed does not depend on the logic rate
        cam["t"] = cam.get("t", 0.0) + min(now - cam.get("last", now), 0.1)
    cam["last"] = now
    t = cam.get("t", 0.0)
    head = cam.scene.objects["Headlight"]
    side = 0.0
    if cam.get("mode", 0) == 0:
        # 10 s cycle: 0 (next to the eyes) -> 7 m aside -> 0
        side = 3.5 * (1.0 - math.cos(t * 2.0 * math.pi / 10.0))
        cam.worldPosition = (0.2, -11.0, 2.1)
    else:
        cam.worldPosition = (0.2 + 2.5 * math.sin(t * 0.6), -14.0 + 3.0 * math.cos(t * 0.35), 2.1)
    head.localPosition.x = side
    ball = cam.scene.objects["HeadlightMarker"]
    ball.worldPosition = (cam.worldPosition.x + side * 0.4, cam.worldPosition.y + 6.0, 0.75)

main()
''')
scene.objects.active = cam
bpy.ops.logic.sensor_add(type='ALWAYS', object=cam.name)
cam.game.sensors[-1].use_pulse_true_level = True
bpy.ops.logic.controller_add(type='PYTHON', object=cam.name)
cam.game.controllers[-1].text = text
cam.game.sensors[-1].link(cam.game.controllers[-1])
bpy.ops.wm.save_as_mainfile(filepath=output)
