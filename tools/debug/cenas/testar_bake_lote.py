# Bake de varios objetos numa cena fixa e pesada, gerada aqui (nao depende de nenhum .range do jogo).
# Mostra o custo por objeto e se o bake em lote (cena do Cycles montada uma vez) da a mesma imagem.
# AnastacioEngine.exe -b --factory-startup -P testar_bake_lote.py -- <pasta> <cpu|gpu> <objetos> [faces do cenario em milhares] [modos]
#   modos (separados por virgula):
#     lote     um unico bake com todos os objetos
#     um       um bake por objeto, na mesma imagem: monta a cena de novo a cada um; e a referencia
#     -oculto  sufixo (um-oculto, lote-oculto): um alvo escondido no render; o lote tem que cair no caminho antigo
#     -le      sufixo: um material da cena le a imagem que esta sendo assada; idem
#     salvar   nao assa: grava <pasta>/lote.range, com a imagem "alvo" pronta (usado por testar_bake_cancelar.py)
import bpy, sys, os, time
import numpy as np
from bl_operators import anastacio_lightmap as lm

a = sys.argv[sys.argv.index("--") + 1:]
out, gpu, n = a[0], a[1] == 'gpu', int(a[2])
mil = int(a[3]) if len(a) > 3 else 1500
modos = a[4].split(',') if len(a) > 4 else ['um', 'lote']
os.makedirs(out, exist_ok=True)
ATLAS, SPP = 512, 32
rnd = np.random.RandomState(7)

import addon_utils
addon_utils.enable("cycles", default_set=False)
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)
sc = bpy.context.scene
sc.render.engine = 'CYCLES'
sc.render.tile_x = sc.render.tile_y = 256


def grade(nome, lado, tam, altura, mat):
    """Terreno ondulado de lado x lado faces."""
    v = lado + 1
    x, y = np.meshgrid(np.linspace(-tam, tam, v), np.linspace(-tam, tam, v))
    z = altura * np.sin(x * 1.7) * np.cos(y * 1.3)
    i = (np.arange(lado)[:, None] * v + np.arange(lado)[None]).ravel()
    faces = np.stack([i, i + 1, i + v + 1, i + v], -1)
    me = bpy.data.meshes.new(nome)
    me.vertices.add(v * v)
    me.vertices.foreach_set("co", np.stack([x, y, z], -1).astype(np.float32).ravel())
    me.loops.add(len(faces) * 4)
    me.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
    me.polygons.add(len(faces))
    me.polygons.foreach_set("loop_start", np.arange(0, len(faces) * 4, 4, dtype=np.int32))
    me.polygons.foreach_set("loop_total", np.full(len(faces), 4, np.int32))
    me.update(calc_edges=True)
    me.materials.append(mat)
    ob = bpy.data.objects.new(nome, me)
    sc.objects.link(ob)
    return ob


def material(nome, cor):
    m = bpy.data.materials.new(nome)
    m.use_nodes = True
    [x for x in m.node_tree.nodes if x.bl_idname == "ShaderNodeBsdfDiffuse"][0].inputs["Color"].default_value = cor + (1.0,)
    return m


mats = [material("m%d" % i, tuple(float(c) for c in rnd.uniform(0.2, 0.9, 3))) for i in range(8)]
# cenario: 100 malhas proprias, so fazem sombra e rebatem luz
lado = max(2, int(np.sqrt(mil * 1000 / 100)))
for i in range(100):
    ob = grade("cenario%03d" % i, lado, 2.0, 0.25, mats[i % 8])
    ob.location = ((i % 10 - 4.5) * 4, (i // 10 - 4.5) * 4, 0)
# alvos: caixas pequenas com UV fixo, cada uma numa celula do atlas
celulas = max(12, int(np.ceil(np.sqrt(n))))  # objetos pequenos no atlas, como numa pista
VERT = [(x, y, z) for x in (-.5, .5) for y in (-.5, .5) for z in (-.5, .5)]
FACE = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
alvos = []
for i in range(n):
    me = bpy.data.meshes.new("alvo%04d" % i)
    me.from_pydata(VERT, [], FACE)
    me.uv_textures.new(name="Lightmap")
    uv = me.uv_layers["Lightmap"].data
    for f in range(6):
        for k, (s, t) in enumerate(((.05, .05), (.95, .05), (.95, .95), (.05, .95))):
            uv[f * 4 + k].uv = ((i % celulas + (f % 3 + s) / 3) / celulas, (i // celulas + (f // 3 + t) / 2) / celulas)
    me.materials.append(mats[i % 8])
    ob = bpy.data.objects.new("alvo%04d" % i, me)
    ob.location = [float(v) for v in rnd.uniform(-15, 15, 2)] + [float(rnd.uniform(0.6, 1.5))]
    ob.rotation_euler = [float(v) for v in rnd.uniform(0, 3, 3)]
    sc.objects.link(ob)
    alvos.append(ob)
la = bpy.data.lamps.new("sol", 'SUN')
la.energy = 3.0
sol = bpy.data.objects.new("sol", la)
sol.rotation_euler = (0.8, 0.1, 0.4)
sc.objects.link(sol)
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
sc.objects.link(cam)
sc.camera = cam
sc.update()

lm.configure_bake_device(sc, gpu)
cy = sc.cycles
cy.samples, cy.seed, cy.max_bounces, cy.diffuse_bounces = SPP, 0, 4, 4
nos = []
for m in mats:
    x = m.node_tree.nodes.new("ShaderNodeTexImage")
    m.node_tree.nodes.active = x
    nos.append(x)
print("LOTE cena: %d faces de cenario, %d alvos, dispositivo %s" % (lado * lado * 100, n, cy.device))


def assar(modo):
    tipo, _, variante = modo.partition('-')
    img = bpy.data.images.new("alvo_" + modo, ATLAS, ATLAS, alpha=True, float_buffer=True)
    img.generated_color = (0, 0, 0, 0)
    for x in nos:
        x.image = img
    extra = None
    if variante == 'oculto':
        alvos[0].hide_render = True
    if variante == 'le':  # um material do mundo do teste, fora dos alvos, usa a imagem
        extra = material("leitor", (1, 1, 1))
        x = extra.node_tree.nodes.new("ShaderNodeTexImage")
        x.image = img
        dif = [y for y in extra.node_tree.nodes if y.bl_idname == "ShaderNodeBsdfDiffuse"][0]
        extra.node_tree.links.new(x.outputs["Color"], dif.inputs["Color"])
        bpy.data.objects["cenario000"].material_slots[0].material = extra
    sc.update()
    t = time.time()
    ok = True
    for grupo in ([[o] for o in alvos] if tipo == 'um' else [alvos]):
        lm.select_only(sc, grupo)
        ok &= bpy.ops.object.bake(type='DIFFUSE', pass_filter={'DIRECT', 'INDIRECT'}, margin=0, use_clear=False) == {'FINISHED'}
    dt = time.time() - t
    if variante == 'oculto':
        alvos[0].hide_render = False
    if extra:
        bpy.data.objects["cenario000"].material_slots[0].material = mats[0]
    px = np.array(img.pixels[:], np.float32).reshape(ATLAS, ATLAS, 4)
    np.save(os.path.join(out, "lote_%s_%s.npy" % (a[1], modo)), px)
    cob = px[..., 3] > 0.5
    print("LOTE %s %s %.1f s (%.2f s por objeto) terminou=%s texels %d media %.4f nan %d" % (
        a[1], modo, dt, dt / n, ok, cob.sum(), px[cob][:, :3].mean() if cob.any() else -1, np.isnan(px).sum()))
    sys.stdout.flush()
    return px


if modos == ['salvar']:
    img = bpy.data.images.new("alvo", ATLAS, ATLAS, alpha=True, float_buffer=True)
    img.generated_color = (0, 0, 0, 0)
    for x in nos:
        x.image = img
    lm.select_only(sc, alvos)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out, "lote.range"))
    modos = []
feito = {m: assar(m) for m in modos}
for m in modos:
    ref = m.replace('lote', 'um')
    if m != ref and ref in feito:
        d = np.abs(feito[m] - feito[ref])
        print("LOTE %s x %s: maior diferenca %.6f, texels diferentes %d" % (m, ref, d.max(), (d.max(-1) > 1e-6).sum()))
