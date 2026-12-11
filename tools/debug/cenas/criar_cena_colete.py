"""Safety vest example for Material.retroreflection: grey tape by day, glowing white under a flash.
Run: AnastacioEngine -b --factory-startup --python this.py -- <output.range>
In game: day and night alternate every 4 s; SPACE switches by hand (and stops the cycle).
By day the sun comes from far off the line of sight; at night the only strong light is next to the eyes.
"""
import bpy
import math
import os
import random
import sys
from mathutils import Vector

output = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.resolution_x = 1280
scene.game_settings.resolution_y = 720
world = bpy.data.worlds.new("Sky")
world.horizon_color = (0.8, 0.8, 0.8)
world.ambient_color = (0.0, 0.0, 0.0)
scene.world = world


def material(name, color, retro=0.0):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = color
    mat.diffuse_intensity = 0.8
    mat.specular_intensity = 0.0
    mat.specular_color = (1, 1, 1)
    mat.specular_metallic_bsdf = 0.0  # new materials start half metallic
    mat.specular_roughness_bsdf = 0.8
    mat.retroreflection = retro
    mat.retroreflection_angle = 25.0
    return mat


def mesh(name, points, mat, depth):
    """Flat shape in the XZ plane, facing -Y (the camera). Points are counter-clockwise (x, z)."""
    me = bpy.data.meshes.new(name)
    me.from_pydata([(x, 0.0, z) for x, z in points], [], [list(range(len(points)))])
    me.materials.append(mat)
    me.uv_textures.new()
    for loop, uv in zip(me.loops, me.uv_layers[0].data):
        co = me.vertices[loop.vertex_index].co
        uv.uv = (co.x, co.z)  # 1 UV unit = 1 meter
    ob = bpy.data.objects.new(name, me)
    ob.location.y = depth
    scene.objects.link(ob)
    return ob


def outline(name, points, width, mat, depth):
    for i, (a, b) in enumerate(zip(points, points[1:] + points[:1])):
        a, b = Vector(a), Vector(b)
        d = (b - a).normalized()
        n = Vector((-d.y, d.x)) * (width / 2)
        a, b = a - d * (width / 2), b + d * (width / 2)
        mesh("%s%d" % (name, i), [a - n, b - n, b + n, a + n], mat, depth)


# Textures (also saved as PNG next to the output, to use in other materials)
texture_dir = os.path.join(os.path.dirname(os.path.abspath(output)), "texturas")
os.makedirs(texture_dir, exist_ok=True)


def texture(name, size, value):
    image = bpy.data.images.new(name, size, size, alpha=True)
    pixels = []
    for j in range(size):
        for i in range(size):
            v = max(0.0, min(1.0, value(i, j)))
            pixels += (v, v, v, 1.0)
    image.pixels = pixels
    image.filepath_raw = os.path.join(texture_dir, name + ".png")
    image.file_format = 'PNG'
    image.save()
    image.pack(as_png=True)
    tex = bpy.data.textures.new(name, type='IMAGE')
    tex.image = image
    return tex


random.seed(11)
grain = [[random.random() for _ in range(64)] for _ in range(64)]


def beads(i, j):
    """Glass beads: grainy, with a few that glint."""
    r = grain[j // 2][i // 2]
    return 1.0 if r > 0.9 else 0.45 + 0.3 * r


def weave(i, j):
    """Knitted mesh of a safety vest: small holes in offset rows."""
    row = j // 8
    x, y = (i + 4 * (row % 2)) % 8, j % 8
    hole = math.hypot(x - 3.5, (y - 3.5) * 1.4)
    return (0.72 if hole < 2.4 else 0.97) + 0.06 * (grain[j % 64][i % 64] - 0.5)


def folds(i, j):
    """Soft vertical creases, seamless."""
    u, v = 2.0 * math.pi * i / 256, 2.0 * math.pi * j / 256
    return 0.9 + 0.06 * math.sin(3 * u + 1.3 * math.sin(v)) + 0.04 * math.sin(5 * u - 2 * v + 2.0)


def apply(mat, tex, size, diffuse=True):
    """size: meters covered by one tile. Without diffuse the pattern shows only in the returned light."""
    slot = mat.texture_slots.add()
    slot.texture = tex
    slot.texture_coords = 'UV'
    slot.scale = (1.0 / size, 1.0 / size, 1.0)
    slot.use_map_color_diffuse = diffuse
    slot.use_map_color_spec = not diffuse
    slot.blend_type = 'MULTIPLY'


shirt = material("Shirt", (0.75, 0.75, 0.75))
fabric = material("Fabric", (0.6, 0.9, 0.01))
tape = material("Tape", (0.5, 0.52, 0.55), 18.0)  # grey by day: all the glow is returned light
trim = material("Trim", (0.01, 0.01, 0.01))

bead_tex, weave_tex, fold_tex = texture("microesferas", 128, beads), texture("tecido_colete", 128, weave), \
    texture("dobras", 256, folds)
apply(fabric, weave_tex, 0.8)
apply(fabric, fold_tex, 2.6)
apply(tape, bead_tex, 0.8, diffuse=False)
apply(tape, fold_tex, 2.6)
apply(shirt, fold_tex, 1.7)
stitch = material("Stitch", (0.12, 0.13, 0.14))

# shirt and sleeves behind the vest
mesh("Torso", [(-1.0, -1.7), (1.0, -1.7), (1.0, 1.35), (0.45, 1.75), (-0.45, 1.75), (-1.0, 1.35)], shirt, 0.05)
mesh("SleeveL", [(-1.75, -0.9), (-1.35, -1.0), (-0.95, 0.9), (-1.0, 1.35), (-1.35, 1.0)], shirt, 0.04)
mesh("SleeveR", [(1.35, -1.0), (1.75, -0.9), (1.35, 1.0), (1.0, 1.35), (0.95, 0.9)], shirt, 0.04)

vest = [(-1.2, -1.6), (1.2, -1.6), (1.15, -0.1), (1.05, 0.35), (0.8, 0.75), (0.78, 1.2), (0.9, 1.6),
        (0.55, 1.68), (0.42, 1.15), (0.2, 0.92), (0.0, 0.87), (-0.2, 0.92), (-0.42, 1.15), (-0.55, 1.68),
        (-0.9, 1.6), (-0.78, 1.2), (-0.8, 0.75), (-1.05, 0.35), (-1.15, -0.1)]
mesh("Vest", vest, fabric, 0.0)
outline("Trim", vest, 0.06, trim, -0.02)

for i, (low, high) in enumerate(((-0.62, -0.27), (-1.22, -0.87))):
    mesh("Band%d" % i, [(-1.14, low), (1.14, low), (1.14, high), (-1.14, high)], tape, -0.01)

    for n, z in enumerate((low + 0.035, high - 0.035)):  # sewn on
        x = -1.11
        k = 0
        while x < 1.08:
            mesh("Stitch%d_%d_%d" % (i, n, k), [(x, z - 0.006), (x + 0.045, z - 0.006), (x + 0.045, z + 0.006),
                                                (x, z + 0.006)], stitch, -0.015)
            x, k = x + 0.07, k + 1

# printed logo, also reflective: crown and shield with a star
mesh("Crown", [(-0.22, 0.52), (0.22, 0.52), (0.3, 0.78), (0.13, 0.65), (0.0, 0.84), (-0.13, 0.65),
               (-0.3, 0.78)], tape, -0.01)
mesh("Shield", [(0.0, -0.08), (0.3, 0.13), (0.33, 0.45), (-0.33, 0.45), (-0.3, 0.13)], tape, -0.01)
star = []
for i in range(10):
    r, a = (0.17 if i % 2 == 0 else 0.07), math.pi / 2 + i * math.pi / 5
    star.append((r * math.cos(a), 0.22 + r * math.sin(a)))
mesh("Star", star, fabric, -0.02)

# backdrops (shadeless): the script shows the dark one at night
for name, color, depth in (("DaySky", (0.8, 0.8, 0.8), 0.6), ("NightSky", (0.01, 0.007, 0.008), 0.5)):
    sky = material(name, color)
    sky.use_shadeless = True
    mesh(name, [(-8.0, -5.0), (8.0, -5.0), (8.0, 5.0), (-8.0, 5.0)], sky, depth)

bpy.ops.object.camera_add(location=(0.0, -11.6, 0.0), rotation=(math.radians(90), 0, 0))
cam = bpy.context.object
cam.name = "Eye"
cam.data.lens = 55
scene.camera = cam


def sun(name, energy, rotation):
    bpy.ops.object.lamp_add(type='SUN', rotation=rotation)
    ob = bpy.context.object
    ob.name = name
    ob.data.energy = energy
    ob.data.shadow_method = 'NOSHADOW'


# 65 degrees from the line of sight: the tape does not return this light to the eyes
sun("Day", 2.5, (math.radians(25), 0, 0))
# the flash: along the line of sight
sun("Flash", 0.35, (math.radians(90), 0, 0))

text = bpy.data.texts.new("daynight.py")
text.write('''import Range

def main():
    cam = Range.logic.getCurrentController().owner
    keys = Range.logic.keyboard.inputs
    now = Range.logic.getRealTime()
    start = cam.get("start")
    if start is None:
        start = cam["start"] = now
    if Range.logic.KX_INPUT_JUST_ACTIVATED in keys[Range.events.SPACEKEY].queue:
        cam["manual"] = not cam.get("night", False)
    night = cam.get("manual")
    if night is None:
        night = int((now - start) / 4.0) % 2 == 1
    cam["night"] = night
    objects = cam.scene.objects
    objects["Day"].energy = 0.0 if night else 2.5
    objects["Flash"].energy = 0.35 if night else 0.0
    objects["NightSky"].visible = night

main()
''')
scene.objects.active = cam
bpy.ops.logic.sensor_add(type='ALWAYS', object=cam.name)
cam.game.sensors[-1].use_pulse_true_level = True
bpy.ops.logic.controller_add(type='PYTHON', object=cam.name)
cam.game.controllers[-1].text = text
cam.game.sensors[-1].link(cam.game.controllers[-1])
bpy.ops.wm.save_as_mainfile(filepath=output)
