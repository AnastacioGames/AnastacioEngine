"""Safety vest with one Principled BSDF material: the Retroreflection Mask says where the tape is.
Run: AnastacioEngine -b --factory-startup --python this.py -- <output.range>
In game: day and night alternate every 4 s; SPACE switches by hand (and stops the cycle).
The two textures (color and mask) are also saved as PNG in "texturas", next to the output.
"""
import bpy
import math
import os
import random
import sys

output = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'BLENDER_GAME'
scene.game_settings.resolution_x = 1280
scene.game_settings.resolution_y = 720
scene.game_settings.use_shading_nodes = True
world = bpy.data.worlds.new("Sky")
world.horizon_color = (0.0, 0.0, 0.0)
world.ambient_color = (0.0, 0.0, 0.0)
scene.world = world

VEST = [(-1.2, -1.6), (1.2, -1.6), (1.15, -0.1), (1.05, 0.35), (0.8, 0.75), (0.78, 1.2), (0.9, 1.6),
        (0.55, 1.68), (0.42, 1.15), (0.2, 0.92), (0.0, 0.87), (-0.2, 0.92), (-0.42, 1.15), (-0.55, 1.68),
        (-0.9, 1.6), (-0.78, 1.2), (-0.8, 0.75), (-1.05, 0.35), (-1.15, -0.1)]
LOW, HIGH = (-1.25, -1.65), (1.25, 1.73)  # area of the vest covered by the textures
BANDS = ((-0.62, -0.27), (-1.22, -0.87))
CROWN = [(-0.22, 0.52), (0.22, 0.52), (0.3, 0.78), (0.13, 0.65), (0.0, 0.84), (-0.13, 0.65), (-0.3, 0.78)]
SHIELD = [(0.0, -0.08), (0.3, 0.13), (0.33, 0.45), (-0.33, 0.45), (-0.3, 0.13)]
STAR = [((0.17 if i % 2 == 0 else 0.07) * math.cos(math.pi / 2 + i * math.pi / 5),
         0.22 + (0.17 if i % 2 == 0 else 0.07) * math.sin(math.pi / 2 + i * math.pi / 5)) for i in range(10)]


def inside(point, polygon):
    x, z = point
    hit = False
    for (ax, az), (bx, bz) in zip(polygon, polygon[1:] + polygon[:1]):
        if (az > z) != (bz > z) and x < ax + (z - az) / (bz - az) * (bx - ax):
            hit = not hit
    return hit


def edge_distance(point, polygon):
    x, z = point
    best = 9.0
    for (ax, az), (bx, bz) in zip(polygon, polygon[1:] + polygon[:1]):
        dx, dz = bx - ax, bz - az
        t = max(0.0, min(1.0, ((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz)))
        best = min(best, math.hypot(x - ax - t * dx, z - az - t * dz))
    return best


random.seed(11)
grain = [[random.random() for _ in range(256)] for _ in range(256)]


def paint(x, z, i, j):
    """(color, mask) of the vest at a point in meters."""
    folds = 0.92 + 0.05 * math.sin(7.0 * x + 1.3 * math.sin(2.4 * z)) + 0.03 * math.sin(12.0 * x - 4.0 * z + 2.0)
    if edge_distance((x, z), VEST) < 0.035:
        return (0.05, 0.05, 0.05), 0.0
    band = next((b for b in BANDS if b[0] <= z <= b[1]), None)
    logo = inside((x, z), CROWN) or (inside((x, z), SHIELD) and not inside((x, z), STAR))
    if band or logo:
        if band and min(z - band[0], band[1] - z) < 0.045 and min(z - band[0], band[1] - z) > 0.03 \
                and (x % 0.07) < 0.045:
            return (0.22, 0.23, 0.25), 0.0  # stitching
        r = grain[j][i]
        bead = 1.0 if r > 0.9 else 0.5 + 0.35 * r  # glass beads: only the returned light shows them
        return tuple(c * folds for c in (0.62, 0.65, 0.69)), bead
    # knitted mesh: small holes in offset rows
    row = int(z / 0.045)
    u, v = ((x + 0.0225 * (row % 2)) / 0.045) % 1.0, (z / 0.045) % 1.0
    hole = 0.74 if math.hypot(u - 0.5, v - 0.5) < 0.28 else 1.0
    return tuple(c * folds * hole for c in (0.75, 0.93, 0.08)), 0.0


texture_dir = os.path.join(os.path.dirname(os.path.abspath(output)), "texturas")
os.makedirs(texture_dir, exist_ok=True)


def save_image(name, size, pixels):
    image = bpy.data.images.new(name, size, size, alpha=True)
    image.pixels = pixels
    image.filepath_raw = os.path.join(texture_dir, name + ".png")
    image.file_format = 'PNG'
    image.save()
    image.pack(as_png=True)
    return image


SIZE = 512
color_pixels, mask_pixels = [], []
for j in range(SIZE):
    for i in range(SIZE):
        x = LOW[0] + (i + 0.5) / SIZE * (HIGH[0] - LOW[0])
        z = LOW[1] + (j + 0.5) / SIZE * (HIGH[1] - LOW[1])
        color, mask = paint(x, z, i // 2, j // 2)
        color_pixels += (color[0], color[1], color[2], 1.0)
        mask_pixels += (mask, mask, mask, 1.0)
color_image = save_image("colete_cor", SIZE, color_pixels)
mask_image = save_image("colete_mascara", SIZE, mask_pixels)


def principled(name, color):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    nodes.clear()
    bsdf = nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Base Color'].default_value = (color[0], color[1], color[2], 1.0)
    bsdf.inputs['Roughness'].default_value = 0.9
    bsdf.inputs['Specular'].default_value = 0.1
    out = nodes.new('ShaderNodeOutputMaterial')
    out.location = (300, 0)
    mat.node_tree.links.new(bsdf.outputs[0], out.inputs[0])
    return mat, bsdf


def image_node(mat, image, color_space, location):
    node = mat.node_tree.nodes.new('ShaderNodeTexImage')
    node.image = image
    node.color_space = color_space
    node.location = location
    return node


vest, vest_bsdf = principled("Vest", (0.8, 0.8, 0.8))
vest.retroreflection = 7.0  # for the whole material: the mask limits it to the tape and logo
vest.retroreflection_angle = 25.0
links = vest.node_tree.links
links.new(image_node(vest, color_image, 'COLOR', (-400, 200)).outputs['Color'], vest_bsdf.inputs['Base Color'])
links.new(image_node(vest, mask_image, 'NONE', (-400, -300)).outputs['Color'],
          vest_bsdf.inputs['Retroreflection Mask'])


def mesh(name, points, mat, depth):
    """Flat shape in the XZ plane, facing -Y (the camera). Points are counter-clockwise (x, z)."""
    me = bpy.data.meshes.new(name)
    me.from_pydata([(x, 0.0, z) for x, z in points], [], [list(range(len(points)))])
    me.materials.append(mat)
    me.uv_textures.new()
    for loop, uv in zip(me.loops, me.uv_layers[0].data):
        co = me.vertices[loop.vertex_index].co
        uv.uv = ((co.x - LOW[0]) / (HIGH[0] - LOW[0]), (co.z - LOW[1]) / (HIGH[1] - LOW[1]))
    ob = bpy.data.objects.new(name, me)
    ob.location.y = depth
    scene.objects.link(ob)
    return ob


shirt = principled("Shirt", (0.55, 0.55, 0.55))[0]
mesh("Torso", [(-1.0, -1.7), (1.0, -1.7), (1.0, 1.35), (0.45, 1.75), (-0.45, 1.75), (-1.0, 1.35)], shirt, 0.05)
mesh("SleeveL", [(-1.75, -0.9), (-1.35, -1.0), (-0.95, 0.9), (-1.0, 1.35), (-1.35, 1.0)], shirt, 0.04)
mesh("SleeveR", [(1.35, -1.0), (1.75, -0.9), (1.35, 1.0), (1.0, 1.35), (0.95, 0.9)], shirt, 0.04)
mesh("VestMesh", VEST, vest, 0.0)

# backdrops (plain emission): the script shows the dark one at night
for name, color, depth in (("DaySky", (0.8, 0.8, 0.8), 0.6), ("NightSky", (0.01, 0.007, 0.008), 0.5)):
    sky = bpy.data.materials.new(name)
    sky.use_nodes = True
    sky.node_tree.nodes.clear()
    emission = sky.node_tree.nodes.new('ShaderNodeEmission')
    emission.inputs['Color'].default_value = (color[0], color[1], color[2], 1.0)
    out = sky.node_tree.nodes.new('ShaderNodeOutputMaterial')
    sky.node_tree.links.new(emission.outputs[0], out.inputs[0])
    mesh(name, [(-8.0, -5.0), (8.0, -5.0), (8.0, 5.0), (-8.0, 5.0)], sky, depth)

bpy.ops.object.camera_add(location=(0.0, -11.6, 0.0), rotation=(math.radians(90), 0, 0))
cam = bpy.context.object
cam.name = "Eye"
cam.data.lens = 55
scene.camera = cam

DAY, NIGHT = 2.5, 0.35


def sun(name, energy, rotation):
    bpy.ops.object.lamp_add(type='SUN', rotation=rotation)
    ob = bpy.context.object
    ob.name = name
    ob.data.energy = energy
    ob.data.shadow_method = 'NOSHADOW'


# 65 degrees from the line of sight: the tape does not return this light to the eyes
sun("Day", DAY, (math.radians(25), 0, 0))
# the flash: along the line of sight
sun("Flash", NIGHT, (math.radians(90), 0, 0))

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
        night = int((now - start) / 4.0) %% 2 == 1
    cam["night"] = night
    objects = cam.scene.objects
    objects["Day"].energy = 0.0 if night else %r
    objects["Flash"].energy = %r if night else 0.0
    objects["NightSky"].visible = night

main()
''' % (DAY, NIGHT))
scene.objects.active = cam
bpy.ops.logic.sensor_add(type='ALWAYS', object=cam.name)
cam.game.sensors[-1].use_pulse_true_level = True
bpy.ops.logic.controller_add(type='PYTHON', object=cam.name)
cam.game.controllers[-1].text = text
cam.game.sensors[-1].link(cam.game.controllers[-1])
bpy.ops.wm.save_as_mainfile(filepath=output)
