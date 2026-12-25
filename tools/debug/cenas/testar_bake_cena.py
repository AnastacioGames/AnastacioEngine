# Bake de lightmap (Cycles) numa cena de jogo pesada, CPU x GPU. Trabalha so em memoria: o .range nao e gravado.
# AnastacioEngine.exe -b --factory-startup --disable-autoexec <jogo.range> -P testar_bake_cena.py -- <pasta> <cena> <modo> <cpu|gpu> ...
#   objetos <cpu|gpu> <n1,n2>          operador real (STATIC, atlas 1024, 32 amostras) em n objetos, o resto da cena faz sombra;
#                                      a diferenca entre n1 e n2 da o custo por objeto
#   junta   <cpu|gpu> <atlas> <spp>    todas as malhas unidas num objeto, uma celula do atlas por face; grava o .npy para comparar
import bpy, sys, os, time
import numpy as np
from bl_operators import anastacio_lightmap as lm
aqui = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(aqui, "testar_previa_cena.py"), encoding="utf-8").read().split("\nif bpy:")[0])
a = sys.argv[sys.argv.index("--") + 1:]
out, nome, modo, gpu = a[0], a[1], a[2], a[3] == 'gpu'
preparar(None, nome, True)
sc = bpy.context.scene
sc.render.tile_x = sc.render.tile_y = 256
elegiveis = lm.lightmap_objects(sc)
print("BAKE elegiveis", len(elegiveis), "excluidos", lm.lightmap_excluded_counts(sc))
sys.stdout.flush()


def objetos(ns):
    st = sc.ae_lightmap_settings
    st.mode, st.use_gpu, st.samples, st.resolution, st.use_denoise, st.use_volume = 'STATIC', gpu, 32, '1024', True, False
    ordem = sorted(elegiveis, key=lambda o: (len(o.data.polygons), o.name))
    for n in ns:
        escolha = {ordem[int(i)].name for i in np.linspace(len(ordem) * 0.1, len(ordem) * 0.9, n)}
        for o in elegiveis:
            o.ae_lightmap_include = o.name in escolha
        t = time.time()
        r = bpy.ops.scene.ae_lightmap_bake()
        print("BAKE objetos %d %s %s %.1f s cobertura %.0f%%" % (n, a[3], sorted(r), time.time() - t, sc.ae_lightmap_atlas_coverage))
        sys.stdout.flush()


def junta(atlas, spp):
    t = time.time()
    malhas = [o for o in sc.objects if o.type == 'MESH' and not o.hide_render and o.data.polygons]
    lm.select_only(sc, malhas)
    bpy.ops.object.join()
    ob = sc.objects.active
    me = ob.data
    P = len(me.polygons)
    ini, tot = np.empty(P, np.int32), np.empty(P, np.int32)
    me.polygons.foreach_get("loop_start", ini)
    me.polygons.foreach_get("loop_total", tot)
    lado = int(np.ceil(np.sqrt(P)))
    uv = np.zeros((len(me.loops), 2), np.float32)
    pol = np.repeat(np.arange(P), tot)
    idx = np.repeat(ini, tot) + (np.arange(len(pol)) - np.repeat(np.cumsum(tot) - tot, tot))
    k, n = idx - ini[pol], tot[pol]
    ang = 2 * np.pi * (k + 0.5) / n
    canto = np.stack([0.5 - np.cos(ang) * 0.65, 0.5 - np.sin(ang) * 0.65], -1)  # quadrado para n = 4
    canto = np.clip(canto, 0.03, 0.97)
    uv[idx] = (np.stack([pol % lado, pol // lado], -1) + canto) / lado
    camada = me.uv_textures.get("Lightmap") or me.uv_textures.new(name="Lightmap")
    me.uv_textures.active = camada
    me.uv_layers["Lightmap"].data.foreach_set("uv", uv.ravel())
    img = bpy.data.images.new("alvo", atlas, atlas, alpha=True, float_buffer=True)
    img.generated_color = (0, 0, 0, 0)
    for m in {s.material for s in ob.material_slots if s.material}:
        x = m.node_tree.nodes.new("ShaderNodeTexImage")
        x.image = img
        m.node_tree.nodes.active = x
    print("BAKE junta: %d malhas, %d faces, %d materiais, preparo %.1f s" % (len(malhas), P, len(ob.material_slots), time.time() - t))
    sys.stdout.flush()
    old = lm.configure_bake_device(sc, gpu)
    cy = sc.cycles
    cy.samples, cy.seed, cy.max_bounces, cy.diffuse_bounces = spp, 0, 4, 4
    t = time.time()
    r = bpy.ops.object.bake(type='DIFFUSE', pass_filter={'DIRECT', 'INDIRECT'}, margin=0, use_clear=False)
    dt = time.time() - t
    px = np.array(img.pixels[:], np.float32).reshape(atlas, atlas, 4)
    np.save(os.path.join(out, "junta_%s.npy" % a[3]), px)
    ok = px[..., 3] > 0.5
    print("BAKE junta %s disp=%s %s %.1f s  texels %d (%.0f%%) media %.4f nan %d" % (
        a[3], cy.device, sorted(r), dt, ok.sum(), 100 * ok.mean(), px[ok][:, :3].mean(), np.isnan(px).sum()))


objetos([int(v) for v in a[4].split(',')]) if modo == 'objetos' else junta(int(a[4]), int(a[5]))
