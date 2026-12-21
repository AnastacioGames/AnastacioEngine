"""Demo de praia da agua (docs/plano-agua-realista.md): por do sol, boias e camera que mergulha.

AnastacioEngine -b --factory-startup --python criar_demo_praia.py -- saida.range

As boias usam KX_GameObject.getWaterHeight; a camera mergulha a cada 10 s e sai com gotas na lente.
"""
import bpy
import random
import sys

sc = bpy.context.scene
sc.render.engine = 'BLENDER_GAME'
for o in list(sc.objects):
    if o.type in {'MESH', 'LAMP'}:
        sc.objects.unlink(o)
rnd = random.Random(7)


def mat(name, color):
    m = bpy.data.materials.new(name)
    m.diffuse_color = color
    m.specular_intensity = 0.05
    return m


def cube(name, loc, scale, m, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(location=loc, rotation=rot)
    o = bpy.context.object
    o.name = name
    o.scale = scale
    o.data.materials.append(m)
    return o


sand = mat("areia", (0.80, 0.62, 0.38))
stone = mat("pedra", (0.22, 0.20, 0.22))
wood = mat("madeira", (0.32, 0.17, 0.08))
red = mat("boia", (0.85, 0.12, 0.05))
white = mat("boia_branca", (0.9, 0.9, 0.85))

# Fundo do mar descendo e a faixa de areia seca (y positivo = terra).
cube("fundo", (0, 0, -2.0), (30, 16, 0.3), sand, (0.16, 0, 0))
cube("praia", (0, 24, -0.1), (30, 9, 0.6), sand, (0.04, 0, 0))
for i in range(14):
    s = rnd.uniform(0.3, 1.3)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, location=(
        rnd.choice((-1, 1)) * rnd.uniform(6, 16), rnd.uniform(-4, 12), rnd.uniform(-1.0, 0.0)))
    o = bpy.context.object
    o.name = "rocha"
    o.scale = (s, s * rnd.uniform(0.7, 1.3), s * rnd.uniform(0.5, 0.9))
    o.rotation_euler = (rnd.random(), rnd.random(), rnd.random())
    o.data.materials.append(stone)
for k in range(8):
    y = 14 - k * 2.0
    for x in (2.4, 3.8):
        cube("estaca", (x, y, -1.2), (0.12, 0.12, 1.9), wood)
    cube("tabua", (3.1, y, 0.75), (1.0, 0.85, 0.06), wood)

bpy.ops.object.water_add(size=60.0, segments=160)
water = sc.objects.active
water.name = "Mar"
water.location = (0, -12, 0)
g = water.active_material.game_settings
g.water_depth_height = 2.2
g.water_depth_color = (0.02, 0.16, 0.2)
g.water_wave_height = 0.18
g.water_wave_direction = (0.2, 1.0)
g.use_underwater = True
g.water_distortion = 0.3
g.water_caustics_strength = 0.6
g.water_dust = 0.4
g.water_lens_drops = 0.8
g.water_foam_quality = "HIGH"

# Por do sol.
w = sc.world or bpy.data.worlds.new("ceu")
sc.world = w
w.use_sky_atmospheric = True  # sol baixo: o ceu vira por do sol sozinho
w.ambient_color = (0.22, 0.16, 0.18)
w.light_settings.use_environment_light = True
w.light_settings.environment_energy = 0.3
w.light_settings.environment_color = 'SKY_COLOR'
lamp = bpy.data.lamps.new("sol", 'SUN')
lamp.color = (1.0, 0.6, 0.3)
lamp.energy = 1.4
sun = bpy.data.objects.new("sol", lamp)
sc.objects.link(sun)
sun.rotation_euler = (1.51, 0.0, 0.3)  # baixo, sobre o mar
sc.world_sun_set = sun

script = bpy.data.texts.new("praia.py")
script.write('''from Range import logic


def boia(cont):
    own = cont.owner
    water = own.scene.objects["Mar"]
    pos = own.worldPosition
    z = water.getWaterHeight(pos.x, pos.y)
    if z is None:
        return
    # Inclina junto com a onda: diferenca de altura a 40 cm para cada lado.
    dx = [water.getWaterHeight(pos.x + d, pos.y) for d in (-0.4, 0.4)]
    dy = [water.getWaterHeight(pos.x, pos.y + d) for d in (-0.4, 0.4)]
    own.worldPosition.z = z
    if None not in dx and None not in dy:
        own.alignAxisToVect(((dx[0] - dx[1]) / 0.8, (dy[0] - dy[1]) / 0.8, 1.0), 2, 1.0)


def camera(cont):
    own = cont.owner
    t = logic.getClockTime() % 10.0
    # 0 a 6 s acima da agua, 6 a 9 s submersa, depois sobe.
    depth = min(max((t - 6.0) * 2.0, 0.0), 1.0) * min(max((9.0 - t) * 2.0, 0.0), 1.0)
    own.worldPosition.z = 2.6 - 3.6 * depth
''')


def run_every_frame(obj, function):
    bpy.context.scene.objects.active = obj
    bpy.ops.logic.sensor_add(type='ALWAYS', object=obj.name)
    sensor = obj.game.sensors[-1]
    sensor.use_pulse_true_level = True
    bpy.ops.logic.controller_add(type='PYTHON', object=obj.name)
    controller = obj.game.controllers[-1]
    controller.mode = 'MODULE'
    controller.module = "praia." + function
    sensor.link(controller)


for i, (x, y) in enumerate(((-3, -6), (-1, -10), (2, -3), (-6, -2), (6, -9))):
    b = cube("boia%d" % i, (x, y, 0), (0.35, 0.35, 0.3), white if i % 2 else red)
    run_every_frame(b, "boia")

cam = sc.camera
cam.location = (-1.0, 9.0, 2.6)
cam.rotation_euler = (1.45, 0.0, 3.14159)
cam.data.lens = 24
run_every_frame(cam, "camera")

bpy.ops.wm.save_as_mainfile(filepath=sys.argv[sys.argv.index("--") + 1])
