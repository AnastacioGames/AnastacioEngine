"""Miniaturas dos presets de shader e dos materiais prontos (Quick Material), renderizadas no
runtime com os próprios efeitos.

Uso (tudo de uma vez):
  python tools/debug/gerar_miniaturas_shader.py <pasta_temporaria>
Para cada preset monta uma cena (Blender em -b), tira um screenshot no runtime e grava
source/release/scripts/startup/node_effects/shader_<id>.png ou material_<id>.png (256x256).
"""
import math
import os
import random
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
BIN = os.path.join(ROOT, "build", "bin")
OUT = os.path.join(ROOT, "source", "release", "scripts", "startup", "node_effects")
NAMES = ("FUR", "GRASS", "TOON_RIM", "TOON_OUTLINE", "DISSOLVE", "WATER_WAVES", "WIND_LEAVES",
         "TRIPLANAR", "HOLOGRAM")
MATERIALS = ("MAT_PLASTIC", "MAT_METAL", "MAT_GOLD", "MAT_RUBBER", "MAT_WOOD", "MAT_GLASS",
             "MAT_EMISSIVE", "MAT_REFLECTIVE", "MAT_MASK_BLEND", "MAT_WET_PATCHES")
# background (top, bottom), sRGB
BACK = {"default": ((58, 66, 88), (20, 23, 33)),
        "GRASS": ((150, 196, 240), (222, 236, 250)),
        "WATER_WAVES": ((110, 170, 235), (225, 238, 250)),
        "WIND_LEAVES": ((105, 165, 232), (214, 233, 250)),
        "TOON_OUTLINE": ((250, 214, 140), (240, 160, 96)),
        "HOLOGRAM": ((8, 18, 36), (2, 5, 12)),
        "MAT_REFLECTIVE": ((14, 20, 44), (4, 6, 14))}

try:
    import bpy
    from mathutils import Vector, noise
except ImportError:
    bpy = None


# ---------------------------------------------------------------- scene (Blender)
def material(name, color, rough=0.5):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    tree = mat.node_tree
    tree.nodes.clear()
    out = tree.nodes.new("ShaderNodeOutputMaterial")
    bsdf = tree.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = color + (1.0,)
    bsdf.inputs["Roughness"].default_value = rough
    tree.links.new(bsdf.outputs[0], out.inputs["Surface"])
    return mat


def preset_material(key, **values):
    from bl_operators.node import NODE_OT_shader_preset_add as Op
    mat = material(key, (0.8, 0.8, 0.8), 0.4)
    node = Op.apply(mat.node_tree, mat, key, (-300.0, 0.0))
    for name, value in values.items():
        node.inputs[name.replace("_", " ")].default_value = value
    return mat


def finish(mat, smooth=True):
    ob = bpy.context.active_object
    ob.data.materials.append(mat)
    if smooth:
        bpy.ops.object.shade_smooth()
    return ob


def sphere(mat, radius=1.0, loc=(0, 0, 0)):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=96, ring_count=48, size=radius, location=loc)
    return finish(mat)


def monkey(mat, rz=-0.45):
    bpy.ops.mesh.primitive_monkey_add(radius=1.12, location=(0, 0, 0), rotation=(-0.12, 0, rz))
    ob = bpy.context.active_object
    mod = ob.modifiers.new("s", 'SUBSURF')
    mod.levels = 3
    bpy.ops.object.modifier_apply(modifier="s")
    return finish(mat)


def mesh(name, verts, faces, mat, smooth=False):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    for poly in me.polygons:
        poly.use_smooth = smooth
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.objects.link(ob)
    return ob


def backdrop(key, camera):
    top, bottom = BACK.get(key, BACK["default"])
    size = 64
    img = bpy.data.images.new("back", size, size, alpha=True)
    pixels = []
    for y in range(size):
        for x in range(size):
            t = y / (size - 1)
            glow = max(0.0, 1.0 - math.hypot(x / (size - 1) - 0.5, t - 0.55) * 1.8) * 0.16
            pixels += [min(1.0, (b + (a - b) * t) / 255 + glow) for a, b in zip(top, bottom)] + [1.0]
    img.pixels = pixels
    img.pack(as_png=True)
    mat = bpy.data.materials.new("back")
    mat.use_nodes = True
    tree = mat.node_tree
    tree.nodes.clear()
    out = tree.nodes.new("ShaderNodeOutputMaterial")
    tex = tree.nodes.new("ShaderNodeTexImage")
    tex.image = img
    emission = tree.nodes.new("ShaderNodeEmission")
    tree.links.new(tex.outputs["Color"], emission.inputs["Color"])
    tree.links.new(emission.outputs[0], out.inputs["Surface"])
    # a quad facing the camera, behind the subject, filling the frame
    matrix = camera.matrix_world
    half = 30.0 * 16.0 / camera.data.lens
    corners = [(-half, -half), (half, -half), (half, half), (-half, half)]
    ob = mesh("back", [matrix * Vector((x, y, -30.0)) for x, y in corners], [(0, 1, 2, 3)], mat)
    uv = ob.data.uv_textures.new()
    for loop, co in zip(ob.data.uv_layers[uv.name].data, ((0, 0), (1, 0), (1, 1), (0, 1))):
        loop.uv = co


def make_camera(loc, target, lens):
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    bpy.context.scene.objects.link(cam)
    cam.location = loc
    cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    cam.data.lens = lens
    cam.data.clip_end = 200.0
    bpy.context.scene.camera = cam
    bpy.context.scene.update()
    return cam


def sun(direction, color, energy):
    lamp = bpy.data.lamps.new("sun", 'SUN')
    lamp.color = color
    lamp.energy = energy
    ob = bpy.data.objects.new("sun", lamp)
    bpy.context.scene.objects.link(ob)
    ob.rotation_euler = Vector(direction).to_track_quat('Z', 'Y').to_euler()


def subject_fur():
    sphere(preset_material('FUR'), 1.05)


def subject_grass():
    mat = preset_material('GRASS')
    n, radius = 48, 1.55
    verts = [((x / n * 2 - 1) * radius, (y / n * 2 - 1) * radius) for y in range(n + 1) for x in range(n + 1)]
    verts = [(x, y, -0.55 + 0.25 * math.cos(min(1.0, math.hypot(x, y) / radius) * math.pi / 2))
             for x, y in verts]
    faces = []
    for y in range(n):
        for x in range(n):
            i = y * (n + 1) + x
            quad = (i, i + 1, i + n + 2, i + n + 1)
            if all(math.hypot(verts[j][0], verts[j][1]) <= radius for j in quad):
                faces.append(quad)
    mesh("grass", verts, faces, mat, smooth=True)


def subject_toon_rim():
    monkey(preset_material('TOON_RIM'))


def subject_toon_outline():
    bpy.ops.mesh.primitive_torus_add(major_radius=0.85, minor_radius=0.4, major_segments=96,
                                     minor_segments=48, location=(0, 0, 0), rotation=(1.05, 0.35, 0))
    finish(preset_material('TOON_OUTLINE'))


def subject_dissolve():
    monkey(preset_material('DISSOLVE', Color=(0.22, 0.25, 0.33, 1.0), Amount=0.34, Edge_Width=0.09, Speed=0.0,
                           Noise_Scale=2.2))


def subject_water():
    mat = preset_material('WATER_WAVES', Ripple_Scale=1.6, Amplitude=0.16, Wavelength=3.0)
    bpy.ops.mesh.primitive_grid_add(x_subdivisions=200, y_subdivisions=200, radius=14, location=(0, 8, 0))
    finish(mat)


def subject_wind():
    bark = material("bark", (0.16, 0.08, 0.035), 0.8)
    bpy.ops.mesh.primitive_cone_add(vertices=12, radius1=0.17, radius2=0.07, depth=1.9, location=(0, 0, -0.6))
    finish(bark)
    # the wind keeps what is below the Anchor still: the leaf mesh starts above the origin
    mat = preset_material('WIND_LEAVES', Strength=0.12)
    rng = random.Random(4)
    verts, faces = [], []
    while len(faces) < 1100:
        p = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1)))
        if not 0.25 < p.length <= 1.0:
            continue
        c = Vector((p.x * 1.3, p.y * 0.9, p.z * 0.95 + 0.45))
        a = rng.uniform(0, math.tau)
        u = Vector((math.cos(a), rng.uniform(-0.5, 0.5), math.sin(a))).normalized() * 0.15
        v = u.orthogonal().normalized() * 0.065
        i = len(verts)
        verts += [c - u, c - v, c + u, c + v]
        faces.append((i, i + 1, i + 2, i + 3))
    mesh("leaves", verts, faces, mat)


def subject_triplanar():
    mat = preset_material('TRIPLANAR', Color_1=(0.12, 0.05, 0.02, 1.0), Color_2=(0.95, 0.55, 0.16, 1.0),
                          Scale=3.0)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=5, size=1.15, location=(0, 0, 0))
    ob = bpy.context.active_object
    for v in ob.data.vertices:
        v.co *= 1.0 + 0.28 * noise.noise(v.co * 1.35)
    finish(mat)


def subject_hologram():
    monkey(preset_material('HOLOGRAM', Lines=38.0, Gap=-0.35), rz=-0.6)


SUBJECTS = {"FUR": subject_fur, "GRASS": subject_grass, "TOON_RIM": subject_toon_rim,
            "TOON_OUTLINE": subject_toon_outline, "DISSOLVE": subject_dissolve,
            "WATER_WAVES": subject_water, "WIND_LEAVES": subject_wind,
            "TRIPLANAR": subject_triplanar, "HOLOGRAM": subject_hologram}

def image(name, size, pixel):
    img = bpy.data.images.new(name, size, size, alpha=True)
    px = []
    for y in range(size):
        for x in range(size):
            px += list(pixel(x / size, y / size)) + [1.0]
    img.pixels = px
    img.pack(as_png=True)
    return img


def layered_ball():
    """A sphere with its own UV (seam at the back), for masks painted from the 3D point."""
    ball = sphere(material("base", (0.8, 0.8, 0.8)), 1.1)
    bpy.context.scene.objects.active = ball
    me = ball.data
    me.uv_textures.new()
    for poly in me.polygons:
        us = []
        for i in poly.loop_indices:
            co = me.vertices[me.loops[i].vertex_index].co
            us.append(math.atan2(co.x, -co.y) / math.tau + 0.5)
        for u, i in zip(us, poly.loop_indices):
            co = me.vertices[me.loops[i].vertex_index].co
            if max(us) - u > 0.5:
                u += 1.0
            me.uv_layers[0].data[i].uv = (u, math.asin(max(-1.0, min(1.0, co.z / co.length))) / math.pi + 0.5)
    return ball


def surface_point(u, v):
    a, b = (u - 0.5) * math.tau, (v - 0.5) * math.pi
    return Vector((math.sin(a) * math.cos(b), -math.cos(a) * math.cos(b), math.sin(b)))


def smooth(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def subject_mask_blend():
    """Grass, rock, sand and snow mixed by the painted mask."""
    from bl_operators.anastacio_material_recipes import LAYERS, MASK, find_node, node_image
    layered_ball()
    bpy.ops.material.recipe_mask_blend(tiling=3.0, mask_size=64)
    mat = bpy.context.scene.objects.active.active_material

    def grain(base, amount, freq, cracks=False):
        def pixel(u, v):
            # four shifted copies blended: the texture tiles without seams
            k = 1.0
            for du, wu in ((0, 1 - u), (1, u)):
                for dv, wv in ((0, 1 - v), (1, v)):
                    p = Vector((u - du, v - dv, 0.37)) * freq * 4.0
                    n = noise.noise(p) + 0.6 * noise.noise(p * 3.1)
                    crack = cracks and abs(noise.noise(p * 0.8)) < 0.05
                    k += wu * wv * (amount * n * 1.3 - (0.5 if crack else 0.0))
            return [max(0.0, min(1.0, c * k)) for c in base]
        return pixel

    # layer 0 = no paint, then the red, green and blue channels of the mask
    for i, args in enumerate((((0.24, 0.52, 0.12), 0.7, 4.0), ((0.42, 0.40, 0.39), 0.6, 2.2, True),
                              ((0.86, 0.66, 0.32), 0.25, 9.0), ((0.92, 0.95, 1.0), 0.08, 2.0))):
        find_node(mat, LAYERS[i]).image = image("layer%d" % i, 256, grain(*args))

    def paint(u, v):
        p = surface_point(u, v)
        n = 0.22 * noise.noise(p * 3.0) + 0.1 * noise.noise(p * 9.0)
        rock = smooth(-0.04, 0.06, p.x + n - 0.12)
        sand = smooth(-0.04, 0.06, -p.z + n - 0.3)
        snow = smooth(-0.04, 0.06, p.z + n - 0.52)
        return (rock, sand, snow)

    mask = node_image(find_node(mat, MASK))
    mask.scale(256, 256)
    px = []
    for y in range(256):
        for x in range(256):
            px += list(paint(x / 256, y / 256)) + [1.0]
    mask.pixels = px
    mask.pack(as_png=True)


def subject_wet_patches():
    """Dry asphalt with puddles that catch the light."""
    from bl_operators.anastacio_material_recipes import WET_MASK, find_node, node_image
    layered_ball()
    bpy.ops.material.recipe_wet_patches(tiling=3.0, mask_size=64)
    mat = bpy.context.scene.objects.active.active_material
    mask = node_image(find_node(mat, WET_MASK))
    mask.scale(256, 256)
    puddles = ((Vector((0.3, -0.72, 0.5)).normalized(), 0.5), (Vector((-0.55, -0.75, -0.2)).normalized(), 0.38),
               (Vector((0.35, -0.7, -0.55)).normalized(), 0.3))
    px = []
    for y in range(256):
        for x in range(256):
            p = surface_point(x / 256, y / 256)
            n = 0.2 * noise.noise(p * 3.5) + 0.06 * noise.noise(p * 11.0)
            k = max(smooth(-0.02, 0.02, r - (p - c).length + n) for c, r in puddles)
            px += [k, k, k, 1.0]
    mask.pixels = px
    mask.pack(as_png=True)


def subject_material(key):
    """A shader ball with the ready-made material; glass gets a striped bar behind it."""
    preset = key[4:]
    ball = sphere(material("base", (0.8, 0.8, 0.8)), 1.1)
    bpy.context.scene.objects.active = ball
    bpy.ops.material.recipe_preset(preset=preset)
    if preset == "GLASS":
        colors = ((0.9, 0.25, 0.1), (0.95, 0.7, 0.1), (0.1, 0.55, 0.9))
        for i, color in enumerate(colors):
            x = (i - 1) * 0.75
            mesh("bar%d" % i, [(x - 0.22, 1.8, -1.9), (x + 0.22, 1.8, -1.9), (x + 0.22, 1.8, 1.9),
                               (x - 0.22, 1.8, 1.9)], [(0, 1, 2, 3)], material("bar%d" % i, color, 0.9))


def subject_reflective():
    """A safety vest at night, lit from beside the camera: the stripes light up."""
    # the stripes are the ready-made material itself, exactly as the button creates it
    helper = sphere(material("base", (0.8, 0.8, 0.8)))
    bpy.context.scene.objects.active = helper
    bpy.ops.material.recipe_preset(preset="REFLECTIVE")
    stripe = helper.active_material
    bpy.context.scene.objects.unlink(helper)

    def textured(mat, name, paint):
        size = 768
        img = bpy.data.images.new(name, size, size, alpha=True)
        pixels = []
        for py in range(size):
            for px in range(size):
                pixels += paint(px, py, px / size * 2.8 - 1.4, py / size * 2.8 - 1.4) + [1.0]
        img.pixels = pixels
        img.pack(as_png=True)
        tex = mat.node_tree.nodes.new("ShaderNodeTexImage")
        tex.image = img
        bsdf = next(n for n in mat.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
        mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])

    def cloth(px, py, x, z):
        # knit with small holes, soft folds and a dashed seam along the stripes
        hole = ((px + (py // 14 % 2) * 7) % 14 - 7) ** 2 + (py % 14 - 7) ** 2
        k = 0.55 if hole < 14 else (1.12 if hole < 34 else 1.0)
        k *= 1.0 + 0.45 * noise.noise(Vector((x * 2.6, z * 0.9, 0.3))) + 0.12 * noise.noise(Vector((x * 40, z * 40, 0)))
        seams = [abs(z - v) for v in (-0.99, -0.69, -0.49, -0.19)]
        if z > -0.19:
            seams += [abs(abs(x) - v) for v in (0.41, 0.71)]
        if min(seams) < 0.012 and (px + py) % 22 < 14:
            k *= 0.35
        return [min(1.0, c * k) for c in (0.93, 0.36, 0.05)]

    def prisms(px, py, x, z):
        a, b = (px + py) % 18, (px - py) % 18
        k = 0.45 if a < 3 or b < 3 else 0.85 + 0.3 * ((a + b) % 7) / 7.0
        return [min(1.0, c * k) for c in (0.66, 0.68, 0.72)]

    fabric = material("fabric", (0.85, 0.2, 0.01), 0.85)
    fabric.retroreflection = 0.25
    textured(fabric, "cloth", cloth)
    textured(stripe, "prisms", prisms)
    mats = [fabric, stripe, material("trim", (0.03, 0.03, 0.035), 0.8)]

    def inside(x, z):
        width = 1.08
        if z > 0.15:  # armholes, up to the shoulders
            width = 1.08 - 0.3 * math.sin(min(1.0, (z - 0.15) / 0.75) * math.pi / 2)
        top = 1.35 - 0.22 * max(0.0, abs(x) - 0.45)
        neck = 0.25 + (abs(x) / 0.42) * 1.1  # V neck
        return abs(x) <= width and -1.3 <= z <= min(top, neck)

    def zone(x, z):
        if not (inside(x - 0.06, z) and inside(x + 0.06, z) and inside(x, z + 0.06) and inside(x, z - 0.06)):
            return 2  # piping along the edges
        if abs(x) < 0.025:
            return 2  # zipper
        if -0.95 < z < -0.73 or -0.45 < z < -0.23 or (z > -0.23 and 0.45 < abs(x) < 0.67):
            return 1
        return 0

    n = 700
    verts, faces, index = [], [], {}
    kinds = []

    def vert(i, j):
        if (i, j) not in index:
            x, z = i / n * 2.8 - 1.4, j / n * 2.8 - 1.4
            index[i, j] = len(verts)
            verts.append((x, 0.38 * x * x, z))
        return index[i, j]

    for j in range(n):
        for i in range(n):
            x, z = (i + 0.5) / n * 2.8 - 1.4, (j + 0.5) / n * 2.8 - 1.4
            if inside(x, z):
                faces.append((vert(i, j), vert(i + 1, j), vert(i + 1, j + 1), vert(i, j + 1)))
                kinds.append(zone(x, z))
    ob = mesh("vest", verts, faces, mats[0], smooth=True)
    for mat in mats[1:]:
        ob.data.materials.append(mat)
    for poly, kind in zip(ob.data.polygons, kinds):
        poly.material_index = kind
    me_uv = ob.data.uv_textures.new()
    for loop, data in zip(ob.data.loops, ob.data.uv_layers[me_uv.name].data):
        co = ob.data.vertices[loop.vertex_index].co
        data.uv = ((co.x + 1.4) / 2.8, (co.z + 1.4) / 2.8)


SHOT = '''import bge
def tick(cont):
    own = cont.owner
    own["n"] = own.get("n", 0) + 1
    if own["n"] == 40:
        bge.render.makeScreenshot(r"%s")
    if own["n"] == 50:
        bge.logic.endGame()
'''


def build(key, folder):
    scene = bpy.context.scene
    for ob in list(scene.objects):
        scene.objects.unlink(ob)
    scene.render.engine = 'BLENDER_GAME'
    scene.render.resolution_x = scene.render.resolution_y = 900
    scene.game_settings.use_shading_nodes = True
    world = bpy.data.worlds.new("world")
    world.horizon_color = (0.3, 0.34, 0.45)
    scene.world = world

    if key == "WATER_WAVES":
        camera = make_camera((0, -6.0, 2.3), (0, 0, 0.55), 35)
    elif key == "GRASS":
        camera = make_camera((0, -6.0, 2.4), (0, 0, -0.05), 62)
    elif key == "WIND_LEAVES":
        camera = make_camera((0, -7.0, 0.5), (0, 0, 0.15), 62)
    else:
        camera = make_camera((0, -7.0, 1.0), (0, 0, 0), 70)
    backdrop(key, camera)
    if key == "MAT_REFLECTIVE":
        # headlight: the retroreflection needs the light next to the eye
        sun((0.08, -1.0, 0.18), (1.0, 0.96, 0.88), 0.5)
        subject_reflective()
    else:
        sun((0.45, -0.55, 0.7), (1.0, 0.94, 0.84), 1.5)
        sun((-0.8, -0.4, 0.15), (0.55, 0.68, 1.0), 0.6)
        sun((-0.3, 0.8, 0.5), (0.85, 0.9, 1.0), 1.2)
        if key == "MAT_MASK_BLEND":
            subject_mask_blend()
        elif key == "MAT_WET_PATCHES":
            subject_wet_patches()
        elif key in SUBJECTS:
            SUBJECTS[key]()
        else:
            subject_material(key)

    text = bpy.data.texts.new("shot.py")
    text.from_string(SHOT % os.path.join(folder, key).replace("\\", "/"))
    scene.objects.active = camera
    bpy.ops.logic.sensor_add(type='ALWAYS', object=camera.name)
    bpy.ops.logic.controller_add(type='PYTHON', object=camera.name)
    sensor = camera.game.sensors[-1]
    sensor.use_pulse_true_level = True
    controller = camera.game.controllers[-1]
    controller.mode = 'MODULE'
    controller.module = 'shot.tick'
    sensor.link(controller)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(folder, key + ".range"))


# ---------------------------------------------------------------- driver (system Python)
def main(folder, names):
    from PIL import Image

    os.makedirs(folder, exist_ok=True)
    for key in names:
        shot = os.path.join(folder, key + ".png")
        if os.path.exists(shot):
            os.remove(shot)
        subprocess.run([os.path.join(BIN, "AnastacioEngine.exe"), "-b", "--factory-startup", "--python",
                        os.path.abspath(__file__), "--", folder, key], check=True, stdout=subprocess.DEVNULL)
        subprocess.run([os.path.join(BIN, "AnastacioRuntime.exe"), "-w", "900", "900",
                        os.path.join(folder, key + ".range")], timeout=120, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL, check=True)
        img = Image.open(shot).convert("RGB")
        side = min(img.size)
        left, top = (img.width - side) // 2, (img.height - side) // 2
        img = img.crop((left, top, left + side, top + side)).resize((256, 256), Image.LANCZOS)
        name = "material_" + key[4:] if key in MATERIALS else "shader_" + key
        img.save(os.path.join(OUT, name.lower() + ".png"))
        print("ok", key)


if __name__ == "__main__":
    if bpy is None:
        main(os.path.abspath(sys.argv[1]), sys.argv[2:] or NAMES + MATERIALS)
    else:
        args = sys.argv[sys.argv.index("--") + 1:]
        build(args[1], args[0])
