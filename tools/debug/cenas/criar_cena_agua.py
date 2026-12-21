"""Cena de teste da agua (docs/plano-agua-realista.md): fundo inclinado, pilares, pedras e Add > Water.

AnastacioEngine -b --factory-startup --python criar_cena_agua.py -- saida.range
"""
import bpy
import sys

sc=bpy.context.scene; sc.render.engine='BLENDER_GAME'
for o in list(sc.objects):
    if o.type=='MESH': sc.objects.unlink(o)
def mat(n,c):
    m=bpy.data.materials.new(n); m.diffuse_color=c; m.specular_intensity=0.1; return m
def cube(n,loc,scale,m,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(location=loc,rotation=rot); o=bpy.context.object; o.name=n; o.scale=scale
    o.data.materials.append(m); return o
sand=mat("areia",(0.75,0.6,0.35)); red=mat("vermelho",(0.8,0.08,0.05)); white=mat("branco",(0.85,0.85,0.85)); stone=mat("pedra",(0.3,0.3,0.32))
cube("fundo",(0,0,-2),(12,12,0.2),sand,(0.19,0,0))
for i,x in enumerate((-4,0,4)):
    for k in range(6): cube("p%d_%d"%(i,k),(x,1+i,-2.5+k*0.8),(0.45,0.45,0.4),red if k%2 else white)
for x,y,s in ((-3,-3,0.8),(3,-2,0.6),(1,-4,0.35),(5,4,1.1)): cube("pedra",(x,y,-1.6),(s,s,s),stone,(0.3,0.5,x))
bpy.ops.object.water_add(size=20.0, segments=96)
w=sc.objects.active; w.location=(0,0,0); g=w.active_material.game_settings
g.water_depth_height=2.5
g.use_underwater=True
g.water_distortion=0.3
g.water_caustics_strength=0.6
g.water_dust=0.5
g.water_reflection='PLANAR_512'
if not any(o.type=='LAMP' for o in sc.objects):
    l=bpy.data.lamps.new("sol",'SUN'); o=bpy.data.objects.new("sol",l); sc.objects.link(o); o.rotation_euler=(0.7,0.3,0.2)
cam = sc.camera
cam.location = (13, -13, 8)
cam.rotation_euler = (1.19, 0.0, 0.785)
cam.data.lens = 28
bpy.ops.wm.save_as_mainfile(filepath=sys.argv[sys.argv.index("--") + 1])
