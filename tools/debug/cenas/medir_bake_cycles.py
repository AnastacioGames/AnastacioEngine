# Mede o bake de lightmap (Cycles) numa cena controlada: tempo e imagem para comparar ruido.
# Uso:
#   AnastacioEngine.exe -b --factory-startup -P tools/debug/cenas/medir_bake_cycles.py -- <pasta> <rotulo> <modo> <gpu 0|1> <samples> <resolucao> <denoise 0|1>
#   modo: INDIRECT | AO | STATIC
# Grava <pasta>/<rotulo>.npy (RGBA float32), <rotulo>_faces.npy (pontos fixos por face) e imprime "BAKE_MEDIDA rotulo segundos".
# Comparar com tools/debug/cenas/comparar_bake_cycles.py.
import bpy, bmesh, sys, os, time, math
import numpy as np

a = sys.argv[sys.argv.index("--") + 1:]
out, tag, mode, gpu, samples, res, den = a[0], a[1], a[2], a[3] == "1", int(a[4]), a[5], a[6] == "1"
os.makedirs(out, exist_ok=True)

for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
sc = bpy.context.scene
sc.render.engine = 'CYCLES'


def material(name, color):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    m.diffuse_color = color
    for n in m.node_tree.nodes:
        if n.bl_idname == "ShaderNodeBsdfDiffuse":
            n.inputs["Color"].default_value = color + (1.0,)
    return m


def add_box(name, size, loc, mat):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    ob.scale = size
    ob.location = loc
    ob.data.materials.append(mat)
    sc.objects.link(ob)
    return ob


branco, vermelho, verde, azul = (material("branco", (0.8, 0.8, 0.8)), material("vermelho", (0.8, 0.1, 0.1)),
                                 material("verde", (0.1, 0.7, 0.1)), material("azul", (0.2, 0.3, 0.9)))
# Sala fechada de 6 x 6 x 3 com abertura (janela) na parede de tras e tres caixas.
add_box("piso", (6, 6, 0.1), (0, 0, -0.05), branco)
add_box("teto", (6, 6, 0.1), (0, 0, 3.05), branco)
add_box("parede_e", (0.1, 6, 3), (-3.05, 0, 1.5), vermelho)
add_box("parede_d", (0.1, 6, 3), (3.05, 0, 1.5), verde)
add_box("parede_f", (6, 0.1, 3), (0, 3.05, 1.5), branco)
add_box("parede_t_baixo", (6, 0.1, 0.8), (0, -3.05, 0.4), branco)
add_box("parede_t_cima", (6, 0.1, 0.8), (0, -3.05, 2.6), branco)
add_box("parede_t_esq", (2, 0.1, 1.4), (-2, -3.05, 1.5), branco)
add_box("parede_t_dir", (2, 0.1, 1.4), (2, -3.05, 1.5), branco)
add_box("caixa1", (1.2, 1.2, 1.2), (-1.2, 0.5, 0.6), azul)
add_box("caixa2", (0.8, 0.8, 2.0), (1.5, 1.0, 1.0), branco)
add_box("caixa3", (0.6, 0.6, 0.6), (0.2, -1.2, 0.3), vermelho)

for nome, tipo, loc, energia in (("sol", 'SUN', (0, -4, 6), 3.0), ("lampada", 'POINT', (0, 0.5, 2.6), 80.0)):
    la = bpy.data.lamps.new(nome, tipo)
    la.energy = energia
    ob = bpy.data.objects.new(nome, la)
    ob.location = loc
    if tipo == 'SUN':
        ob.rotation_euler = (math.radians(50), 0, math.radians(15))
    sc.objects.link(ob)

if sc.world is None:
    sc.world = bpy.data.worlds.new("mundo")
sc.world.horizon_color = (0.4, 0.5, 0.7)

st = sc.ae_lightmap_settings
st.mode = mode
st.use_gpu = gpu
st.samples = samples
st.resolution = res
st.use_denoise = den
st.use_volume = False

t = time.time()
r = bpy.ops.scene.ae_lightmap_bake()
dt = time.time() - t
print("BAKE_RESULTADO", sorted(r))
img = bpy.data.images.get(sc.ae_lightmap)
if img is not None:
    w, h = img.size
    px = np.array(img.pixels[:], np.float32).reshape(h, w, 4)
    np.save(os.path.join(out, tag + ".npy"), px)
    # Irradiancia em 16x16 pontos fixos de cada face, lida pelo UV: comparavel entre execucoes, mesmo
    # com o atlas empacotado em outra ordem. Linhas = faces (objetos em ordem alfabetica).
    lin = (px[..., :3] * px[..., 3:4] * 8.0) ** 2
    g = np.linspace(0.06, 0.94, 16)
    s_, t_ = [v.ravel()[:, None] for v in np.meshgrid(g, g)]
    faces = []
    for ob in sorted((o for o in sc.objects if o.type == 'MESH'), key=lambda o: o.name):
        uvs = ob.data.uv_layers["Lightmap"].data
        for poly in ob.data.polygons:
            c = [np.array(uvs[i].uv) for i in poly.loop_indices]
            uv = (c[0] * (1 - s_) + c[1] * s_) * (1 - t_) + (c[3] * (1 - s_) + c[2] * s_) * t_
            x = np.clip((uv[:, 0] * w).astype(int), 0, w - 1)
            y = np.clip((uv[:, 1] * h).astype(int), 0, h - 1)
            faces.append(lin[y, x])
    np.save(os.path.join(out, tag + "_faces.npy"), np.array(faces, np.float32))
print("BAKE_MEDIDA %s %.2f" % (tag, dt))
