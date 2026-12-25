# Bake de texturas de imagem no Cycles em CPU e GPU (CUDA/HIP), comparado texel a texel (UV fixo).
# Uso: AnastacioEngine.exe -b --factory-startup -P tools/debug/cenas/testar_bake_texturas.py -- <pasta>
# Cobre formatos (8/16 bits, cinza, JPG, EXR half/float), filtros, extensao, alfa, projecao BOX e ambiente HDRI.
import bpy, sys, os
import numpy as np
from bl_operators import anastacio_lightmap as lm

out = sys.argv[sys.argv.index("--") + 1]
os.makedirs(out, exist_ok=True)
N = 128
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
sc = bpy.context.scene
sc.render.engine = 'CYCLES'

# padrao assimetrico: degrade, xadrez e alfa
y, x = np.mgrid[0:64, 0:64] / 63.0
px = np.stack([x, y, ((x * 8).astype(int) + (y * 8).astype(int)) % 2 * 0.8, 0.25 + 0.75 * x], -1).astype(np.float32)
src = bpy.data.images.new("src", 64, 64, alpha=True, float_buffer=True)
src.pixels = px.ravel().tolist()


def salvar(nome, fmt, modo, prof):
    s = sc.render.image_settings
    s.file_format, s.color_mode, s.color_depth = fmt, modo, prof
    p = os.path.join(out, nome)
    src.save_render(p, sc)
    return bpy.data.images.load(p)


imgs = {
    'png8': salvar("t8.png", 'PNG', 'RGBA', '8'), 'png16': salvar("t16.png", 'PNG', 'RGBA', '16'),
    'cinza8': salvar("c8.png", 'PNG', 'BW', '8'), 'jpg': salvar("t.jpg", 'JPEG', 'RGB', '8'),
    'exr_half': salvar("h.exr", 'OPEN_EXR', 'RGBA', '16'), 'exr_float': salvar("f.exr", 'OPEN_EXR', 'RGBA', '32'),
    'exr_cinza': salvar("fc.exr", 'OPEN_EXR', 'BW', '32'), 'gerada': src,
}
casos = [(k, i, 'Linear', 'REPEAT', 'FLAT') for k, i in sorted(imgs.items())]
casos += [('closest', imgs['png8'], 'Closest', 'REPEAT', 'FLAT'), ('cubic', imgs['png8'], 'Cubic', 'REPEAT', 'FLAT'),
          ('clip', imgs['png8'], 'Linear', 'CLIP', 'FLAT'), ('extend', imgs['png8'], 'Linear', 'EXTEND', 'FLAT'),
          ('box', imgs['png8'], 'Linear', 'REPEAT', 'BOX')]

bpy.ops.mesh.primitive_plane_add()
ob = bpy.context.object
ob.data.uv_textures.new("UV")
for l, uv in zip(ob.data.uv_layers[0].data, ((0, 0), (1, 0), (1, 1), (0, 1))):
    l.uv = uv
mat = bpy.data.materials.new("m")
mat.use_nodes = True
ob.data.materials.append(mat)
alvo = bpy.data.images.new("alvo", N, N, alpha=True, float_buffer=True)


def montar(img, interp, ext, proj, alfa=False):
    t = mat.node_tree
    t.nodes.clear()
    saida, em = t.nodes.new("ShaderNodeOutputMaterial"), t.nodes.new("ShaderNodeEmission")
    t.links.new(em.outputs[0], saida.inputs[0])
    tc, mp, tx = t.nodes.new("ShaderNodeTexCoord"), t.nodes.new("ShaderNodeMapping"), t.nodes.new("ShaderNodeTexImage")
    mp.inputs["Scale"].default_value, mp.inputs["Location"].default_value = (2.3, 1.7, 1.3), (-0.4, -0.3, 0.2)  # sai de 0-1: exercita a extensao
    t.links.new(tc.outputs["UV" if proj == 'FLAT' else "Object"], mp.inputs[0])
    t.links.new(mp.outputs[0], tx.inputs[0])
    tx.image, tx.interpolation, tx.extension, tx.projection = img, interp, ext, proj
    t.links.new(tx.outputs["Alpha" if alfa else "Color"], em.inputs[0])
    b = t.nodes.new("ShaderNodeTexImage")
    b.image = alvo
    t.nodes.active = b


def bake(gpu, tipo='EMIT', samples=1):
    old = lm.configure_bake_device(sc, gpu)
    try:
        sc.cycles.samples = samples
        alvo.pixels = [0.0] * (N * N * 4)
        r = bpy.ops.object.bake(type=tipo, margin=0, use_clear=True)
        return r, np.array(alvo.pixels[:], np.float32).reshape(N, N, 4)[..., :3], sc.cycles.device
    finally:
        lm.restore_bake_device(sc, old)


falhas = 0


def comparar(nome, tipo='EMIT', samples=1, lim=0.01):
    global falhas
    ra, a, _ = bake(False, tipo, samples)
    rb, b, dev = bake(True, tipo, samples)
    d = np.abs(a - b)
    ok = dev == 'GPU' and ra == rb == {'FINISHED'} and a.std() > 0.01 and d.mean() < lim and abs(a.mean() - b.mean()) < lim / 2
    falhas += not ok
    print("TEXTURA %-12s %s disp=%s media cpu %.4f gpu %.4f  dif media %.5f p99 %.5f max %.4f" %
          (nome, "OK " if ok else "FALHA", dev, a.mean(), b.mean(), d.mean(), np.percentile(d, 99), d.max()))


for nome, img, interp, ext, proj in casos:
    montar(img, interp, ext, proj)
    comparar(nome)
montar(imgs['png8'], 'Linear', 'REPEAT', 'FLAT', alfa=True)
comparar('alfa')

# ambiente com imagem iluminando um difuso (com sombra de um cubo)
bpy.ops.mesh.primitive_cube_add(radius=0.3, location=(0.3, 0.2, 0.5))
bpy.ops.object.select_all(action='DESELECT')
ob.select = True
sc.objects.active = ob
t = mat.node_tree
t.nodes.clear()
saida, df, b = t.nodes.new("ShaderNodeOutputMaterial"), t.nodes.new("ShaderNodeBsdfDiffuse"), t.nodes.new("ShaderNodeTexImage")
t.links.new(df.outputs[0], saida.inputs[0])
b.image = alvo
t.nodes.active = b
w = sc.world or bpy.data.worlds.new("w")
sc.world = w
w.use_nodes = True
env = w.node_tree.nodes.new("ShaderNodeTexEnvironment")
env.image = imgs['exr_float']
bg = [n for n in w.node_tree.nodes if n.bl_idname == "ShaderNodeBackground"][0]
w.node_tree.links.new(env.outputs[0], bg.inputs[0])
comparar('ambiente', 'COMBINED', 256, 0.02)
print("TEXTURAS_RESULTADO", "OK" if not falhas else "%d falha(s)" % falhas)
