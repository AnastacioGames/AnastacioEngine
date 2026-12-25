# Render F12 do Cycles em CPU e GPU (CUDA/HIP), por recurso. Compara com a mesma semente; a regua de ruido
# e a diferenca entre dois renders de CPU com sementes diferentes.
# Uso: AnastacioEngine.exe -b --factory-startup -P tools/debug/cenas/testar_render_gpu.py -- <pasta> [caso,caso...]
import bpy, sys, os, time, math
import numpy as np
from bl_operators import anastacio_lightmap as lm

a = sys.argv[sys.argv.index("--") + 1:]
out, so = a[0], (a[1].split(',') if len(a) > 1 else None)
os.makedirs(out, exist_ok=True)
sc = bpy.context.scene
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
r, cy = sc.render, sc.cycles
r.engine = 'CYCLES'
r.resolution_x, r.resolution_y, r.resolution_percentage = 320, 180, 100
r.tile_x = r.tile_y = 256
r.image_settings.file_format, r.image_settings.color_depth = 'OPEN_EXR', '32'
cy.samples = 64


def material(nome, tipo, **ent):
    m = bpy.data.materials.new(nome)
    m.use_nodes = True
    t = m.node_tree
    t.nodes.clear()
    s, b = t.nodes.new("ShaderNodeOutputMaterial"), t.nodes.new(tipo)
    t.links.new(b.outputs[0], s.inputs["Volume" if "Volume" in tipo else "Surface"])
    for k, v in ent.items():
        b.inputs[k].default_value = v
    return m, t, b


chao, t, b = material("chao", "ShaderNodeBsdfDiffuse")
ck = t.nodes.new("ShaderNodeTexChecker")
ck.inputs["Scale"].default_value = 8
t.links.new(ck.outputs[0], b.inputs["Color"])
bpy.ops.mesh.primitive_plane_add(radius=6)
bpy.context.object.data.materials.append(chao)
bpy.ops.mesh.primitive_uv_sphere_add(segments=48, ring_count=24, location=(0, 0, 1))
bola = bpy.context.object
bpy.ops.object.shade_smooth()
bola.data.materials.append(None)
bpy.ops.mesh.primitive_cube_add(radius=0.5, location=(1.9, 0.6, 0.5))
bpy.context.object.data.materials.append(material("verm", "ShaderNodeBsdfDiffuse", Color=(0.8, 0.1, 0.1, 1))[0])
bpy.ops.object.lamp_add(type='AREA', location=(3, -3, 5), rotation=(0.65, 0.0, 0.8))
l = bpy.context.object.data
l.size, l.use_nodes = 1.5, True
[n for n in l.node_tree.nodes if n.bl_idname == "ShaderNodeEmission"][0].inputs["Strength"].default_value = 600
bpy.ops.object.camera_add(location=(0, -6.5, 2.6), rotation=(math.radians(76), 0, 0))
cam = sc.camera = bpy.context.object

img = bpy.data.images.new("tex", 512, 512)
y, x = np.mgrid[0:512, 0:512]
k = ((x // 64 + y // 64) % 2).astype(np.float32)
img.pixels = np.stack([k, x / 511.0, y / 511.0, np.ones_like(k)], -1).astype(np.float32).ravel()

BR = (0.8, 0.8, 0.8, 1)


def textura():
    m, t, b = material("tex", "ShaderNodeBsdfDiffuse")
    tx, tc = t.nodes.new("ShaderNodeTexImage"), t.nodes.new("ShaderNodeTexCoord")
    tx.image, tx.projection = img, 'BOX'
    t.links.new(tc.outputs["Generated"], tx.inputs[0])
    t.links.new(tx.outputs[0], b.inputs["Color"])
    return m


def cabelo(liga):
    if liga:
        ps = bola.modifiers.new("cabelo", 'PARTICLE_SYSTEM').particle_system.settings
        ps.type, ps.count, ps.hair_length = 'HAIR', 1500, 0.4
    else:
        bola.modifiers.clear()


def borrao(liga):
    r.use_motion_blur = liga
    if liga:
        for f, z in ((0, 0.6), (2, 1.6)):
            bola.location.z = z
            bola.keyframe_insert("location", frame=f)
        sc.frame_set(1)
    else:
        bola.animation_data_clear()
        bola.location.z = 1


def dof(liga):
    cam.data.dof_distance = 4.0
    cam.data.cycles.aperture_type, cam.data.cycles.aperture_size = 'RADIUS', 0.25 if liga else 0.0


def denoise(liga):
    r.layers[0].cycles.use_denoising = liga


def ramificado(liga):
    cy.progressive = 'BRANCHED_PATH' if liga else 'PATH'
    cy.aa_samples = 16


def tiles(liga):
    r.tile_x = r.tile_y = 64 if liga else 256


S = "ShaderNode"
casos = [
    ('difuso', material("d", S + "BsdfDiffuse", Color=BR)[0], None),
    ('textura', textura(), None),
    ('metal', material("g", S + "BsdfGlossy", Color=BR, Roughness=0.2)[0], None),
    ('vidro', material("v", S + "BsdfGlass", Color=(0.9, 1, 0.95, 1), Roughness=0.0)[0], None),
    ('principled', material("p", S + "BsdfPrincipled", Metallic=0.4, Roughness=0.3, Clearcoat=0.5)[0], None),
    ('sss', material("s", S + "SubsurfaceScattering", Color=(0.8, 0.4, 0.3, 1), Scale=0.3)[0], None),
    ('volume', material("vo", S + "VolumeScatter", Color=BR, Density=1.5)[0], None),
    ('transparente', material("t", S + "BsdfTransparent", Color=(0.5, 0.7, 1, 1))[0], None),
    ('emissao', material("e", S + "Emission", Color=(1, 0.7, 0.3, 1), Strength=4.0)[0], None),
    ('cabelo', material("d2", S + "BsdfDiffuse", Color=(0.5, 0.3, 0.1, 1))[0], cabelo),
    ('borrao', material("d3", S + "BsdfDiffuse", Color=BR)[0], borrao),
    ('dof', material("d4", S + "BsdfDiffuse", Color=BR)[0], dof),
    ('tiles64', material("d5", S + "BsdfDiffuse", Color=BR)[0], tiles),
    ('ramificado', material("d6", S + "BsdfDiffuse", Color=BR)[0], ramificado),
    ('denoise', material("d7", S + "BsdfDiffuse", Color=BR)[0], denoise),
]


def render(nome, gpu, seed):
    old = lm.configure_bake_device(sc, gpu)
    dev = cy.device
    try:
        cy.seed = seed
        r.filepath = os.path.join(out, nome)
        t0 = time.time()
        bpy.ops.render.render(write_still=True)
        dt = time.time() - t0
    finally:
        lm.restore_bake_device(sc, old)
    im = bpy.data.images.load(r.filepath + ".exr")
    p = np.array(im.pixels[:], np.float32).reshape(180, 320, -1)[..., :3]
    bpy.data.images.remove(im)
    os.remove(r.filepath + ".exr") if so is None else None
    return np.minimum(np.nan_to_num(p, nan=99.0), 100.0), dt, dev


falhas = 0
for nome, mat, fn in casos:
    if so and nome not in so:
        continue
    bola.data.materials[0] = mat
    if fn:
        fn(True)
    try:
        (c0, tc, _), (c1, _, _), (g, tg, dev) = render(nome + "_cpu", False, 0), render(nome + "_cpu2", False, 1), render(nome + "_gpu", True, 0)
        rm = lambda p, q: float(np.sqrt(((np.minimum(p, 4) - np.minimum(q, 4)) ** 2).mean()))
        # medias por bloco de 20x20: pega diferenca sistematica que o ruido esconde
        bl = lambda p: np.minimum(p, 4).reshape(9, 20, 16, 20, 3).mean((1, 3))
        viés, ruido = np.abs(bl(c0) - bl(g)).max(), np.abs(bl(c0) - bl(c1)).max()
        ok = dev == 'GPU' and c0.std() > 0.01 and rm(c0, g) <= rm(c0, c1) * 1.1 + 0.002 and viés <= ruido * 1.5 + 0.005
        falhas += not ok
        print("RENDER %-12s %s disp=%s tempo cpu %.1f gpu %.1f media %.4f %.4f  rmse %.4f (ruido %.4f)  bloco %.4f (ruido %.4f)" %
              (nome, "OK " if ok else "FALHA", dev, tc, tg, c0.mean(), g.mean(), rm(c0, g), rm(c0, c1), viés, ruido))
    except Exception as e:
        falhas += 1
        print("RENDER %-12s FALHA excecao %r" % (nome, e))
    sys.stdout.flush()
    if fn:
        fn(False)
print("RENDER_RESULTADO", "OK" if not falhas else "%d falha(s)" % falhas)
