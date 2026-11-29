# Cena de teste: Rain (Volumetric, com Lightning) + Clouds - Volumetric, como no relato do
# Skorge (grade de quadrados brancos no ceu durante o raio, so no Play).
# Uso:
#   AnastacioEngine.exe -b --factory-startup --python criar_cena_chuva_raio_nuvens.py -- <cena.range>
import os
import sys

import bpy
from mathutils import Vector

out = os.path.abspath(sys.argv[sys.argv.index("--") + 1])

scene = bpy.context.scene
for ob in list(scene.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
scene.render.engine = 'BLENDER_GAME'

world = bpy.data.worlds.new("World")
scene.world = world
world.sky_type = 'GRADIENT'
world.horizon_color = (0.45, 0.52, 0.6)
world.zenith_color = (0.12, 0.2, 0.32)
world.mist_settings.use_mist = False

w = world.weather_settings
w.use_clouds = False
w.use_sky_layers = False
w.use_rain = True
w.use_rain_droplets = True
w.rain_style = 'VOLUMETRIC'
w.rain_intensity = 0.25
w.rain_darken = 0.39
w.use_rain_ripple = True
w.use_rain_splash = True
w.rain_splash_size = 3.5
w.use_rain_lightning = True
w.rain_lightning_rate = 7.0
w.rain_lightning_distance = 80.0

w.use_volumetric_clouds = True
w.vcloud_quality = 'MEDIUM'
w.vcloud_coverage = 0.34
w.vcloud_scale = 0.12
w.vcloud_speed = 1.0
w.vcloud_shadow_enable = True
w.vcloud_shadow_strength = 0.5

mat = bpy.data.materials.new("Chao")
mat.diffuse_color = (0.35, 0.37, 0.4)
bpy.ops.mesh.primitive_plane_add(radius=15, location=(0, 0, 0))
plane = scene.objects.active
plane.name = "Plane"
plane.data.materials.append(mat)

mat_cube = bpy.data.materials.new("Cubo")
mat_cube.diffuse_color = (0.8, 0.35, 0.1)
bpy.ops.mesh.primitive_cube_add(radius=0.5, location=(0, 0, 0.5))
cube = scene.objects.active
cube.name = "Cube"
cube.data.materials.append(mat_cube)

sun = bpy.data.objects.new("Sun", bpy.data.lamps.new("Sun", 'SUN'))
sun.location = (0, 20, 12)
sun.rotation_euler = Vector((0, 20, 12)).to_track_quat('Z', 'Y').to_euler()
scene.objects.link(sun)

cam = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
cam.data.lens = 20
cam.location = (0, -8, 2.5)
cam.rotation_euler = (Vector((0, 4, 4)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
scene.objects.link(cam)
scene.camera = cam

bpy.ops.wm.save_as_mainfile(filepath=out, check_existing=False)
print("CENA_OK", out)
