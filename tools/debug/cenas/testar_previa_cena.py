# Previa "Rendered" do Cycles numa cena de jogo pesada: CPU x GPU (CUDA/HIP), editor invisivel. O .range original nao e gravado.
# Preparar a copia: AnastacioEngine.exe -b --factory-startup --disable-autoexec <jogo.range> -P testar_previa_cena.py -- <copia.range> <cena> [texturas]
# Testar: python tools/debug/cenas/testar_previa_cena.py <pasta> <copia.range> <amostras> [cpu]
import os, sys, time
try:
    import bpy
except ImportError:
    bpy = None
else:
    import collections, mathutils


def preparar(destino, nome, texturas):
    sc = bpy.data.scenes[nome]
    for w in bpy.context.window_manager.windows:
        w.screen.scene = sc
    sc.render.engine = 'CYCLES'
    sc.cycles.preview_start_resolution = 64
    # tudo que aparece no jogo, em todas as camadas, visto do alto do trecho com mais objetos
    sc.layers = [True] * 20
    malhas = []
    for o in sc.objects:
        o.hide = o.hide_render
        if o.type == 'MESH' and not o.hide:
            malhas.append(o)
    celula = lambda o: (int(o.matrix_world.translation.x // 80), int(o.matrix_world.translation.y // 80))
    cheia = collections.Counter(celula(o) for o in malhas if celula(o) != (0, 0)).most_common(1)[0][0]
    perto = [o for o in malhas if celula(o) == cheia]
    alvo = sum((o.matrix_world.translation for o in perto), mathutils.Vector()) / len(perto)
    cam = bpy.data.objects.new("CamPrevia", bpy.data.cameras.new("CamPrevia"))
    sc.objects.link(cam)
    cam.layers = [True] * 20
    cam.location = alvo + mathutils.Vector((-70, -70, 45))
    cam.rotation_euler = (alvo - cam.location).to_track_quat('-Z', 'Y').to_euler()
    cam.data.clip_end = 5000
    sc.camera = cam
    movel = max((o for o in perto if not o.parent), key=lambda o: len(o.data.polygons))
    sc["movel"] = movel.name
    print("VISTA", len(malhas), "malhas visiveis,", len(perto), "no trecho; tri",
          sum(p.loop_total - 2 for o in malhas for p in o.data.polygons), "movel", movel.name)
    if texturas:
        for m in bpy.data.materials:
            im = next((s.texture.image for s in m.texture_slots if s and s.use and s.use_map_color_diffuse and s.texture
                       and s.texture.type == 'IMAGE' and s.texture.image), None)
            alfa = m.use_transparency or m.game_settings.alpha_blend in {'CLIP', 'ALPHA', 'ALPHA_SORT'}
            cor = tuple(m.diffuse_color) + (1,)
            m.use_nodes = True
            t = m.node_tree
            t.nodes.clear()
            s, d = t.nodes.new("ShaderNodeOutputMaterial"), t.nodes.new("ShaderNodeBsdfDiffuse")
            d.inputs["Color"].default_value = cor
            t.links.new(d.outputs[0], s.inputs["Surface"])
            if im:
                x = t.nodes.new("ShaderNodeTexImage")
                x.image = im
                t.links.new(x.outputs["Color"], d.inputs["Color"])
                if alfa:
                    mix, tr = t.nodes.new("ShaderNodeMixShader"), t.nodes.new("ShaderNodeBsdfTransparent")
                    t.links.new(x.outputs["Alpha"], mix.inputs[0])
                    t.links.new(tr.outputs[0], mix.inputs[1])
                    t.links.new(d.outputs[0], mix.inputs[2])
                    t.links.new(mix.outputs[0], s.inputs["Surface"])
        for o in sc.objects:
            if o.type == 'LAMP' and o.data.type == 'SUN':
                o.data.use_nodes = True
                next(n for n in o.data.node_tree.nodes if n.bl_idname == "ShaderNodeEmission").inputs["Strength"].default_value = 3
    if destino:  # None: so em memoria (testar_bake_cena.py)
        bpy.ops.wm.save_as_mainfile(filepath=destino, copy=True, relative_remap=True)
        print("COPIA", destino, os.path.getsize(destino) >> 20, "MB")


if bpy:
    a = sys.argv[sys.argv.index("--") + 1:]
    preparar(os.path.abspath(a[0]), a[1], len(a) > 2)
    sys.exit(0)

from pathlib import Path
import numpy as np
from PIL import Image
RAIZ = Path(__file__).resolve().parents[3]
out, cena, N = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), int(sys.argv[3])
com_cpu = len(sys.argv) > 4
out.mkdir(parents=True, exist_ok=True)
os.environ['ANASTACIO_CONTROLE_PASTA'] = str(out / 'controle')
sys.path.insert(0, str(RAIZ / 'tools/testes_engine'))
import controle
INICIO = '''
import bpy
from bl_operators import anastacio_lightmap as lm
jan = bpy.context.window_manager.windows[0]
sc = jan.screen.scene
area = max((a for a in jan.screen.areas if a.type == 'VIEW_3D'), key=lambda a: a.width * a.height)
v3d = area.spaces.active
rv = v3d.region_3d
'''
ed = regiao = None


def py(c):
    r = ed.pedir('py', codigo=INICIO + c)
    if not r['ok']:
        raise RuntimeError(r.get('traceback') or r['erro'])
    return r['resultado']


def foto(nome):
    arq = out / (cena.stem + '_' + nome + '.png')
    r = ed.pedir('tela', arquivo=str(arq))
    if not r['ok']:
        raise RuntimeError(r.get('traceback') or r['erro'])
    im = np.asarray(Image.open(arq).convert('RGB'), np.float32) / 255
    x, y, w, h = regiao
    return im[im.shape[0] - y - h:im.shape[0] - y, x:x + w]


def pronta(nome, limite):
    """Espera imagem E texto de progresso pararem: o relogio do texto anda enquanto a cena e montada."""
    t0 = ultimo = time.time()
    antes = foto(nome)
    while time.time() - t0 < limite:
        time.sleep(0.4)
        im = foto(nome)
        if np.abs(im - antes).max() > 0:
            ultimo = time.time()
        elif time.time() - ultimo > 4:
            return im[70:-40, 60:-60], ultimo - t0
        antes = im
    raise RuntimeError(nome + ': a previa nao parou em %d s' % limite)


def ligar(nome, gpu, limite=150):
    dev = py('''
lm.configure_bake_device(sc, %r)
sc.cycles.seed = 0
sc.cycles.preview_samples = %d
v3d.viewport_shade = 'RENDERED'
resultado = sc.cycles.device
''' % (gpu, N))
    im, dt = pronta(nome, limite)
    print('CENA %-12s disp=%s pronta em %.1f s  media %.4f desvio %.4f' % (nome, dev, dt, im.mean(), im.std()), flush=True)
    return im


etapa, erro = 'abrir', 0
try:
    controle.abrir(str(cena), espera=90, args_extra=('--disable-autoexec', '--debug-cycles', '--verbose', '1'))
    ed = controle.Editor()
    ed.socket.settimeout(100)
    py("v3d.show_only_render = True\nv3d.region_3d.view_perspective = 'CAMERA'\nv3d.viewport_shade = 'BOUNDBOX'\nv3d.lock_camera_and_layers = True")
    regiao = py("r = [r for r in area.regions if r.type == 'WINDOW'][-1]\nresultado = [r.x, r.y, r.width, r.height]")
    print('regiao', regiao, py("resultado = sc.name + ' ' + str(len(sc.objects))"), flush=True)
    etapa = 'gpu'
    g = ligar('gpu', True)
    for etapa, cod in (('girar', "import mathutils\nrv.view_perspective = 'PERSP'\nrv.view_location = bpy.data.objects[sc['movel']].matrix_world.translation\nrv.view_distance = 90\nrv.view_rotation = mathutils.Euler((1.1, 0, 0.7)).to_quaternion()"),
                       ('mover', "rv.view_perspective = 'CAMERA'\nbpy.data.objects[sc['movel']].location.z += 8"),
                       ('voltar', "bpy.data.objects[sc['movel']].location.z -= 8")):
        t0 = time.time()
        py(cod)
        im, dt = pronta(etapa, 90)
        print('CENA %-12s pronta em %.1f s  desvio %.4f' % (etapa, dt, im.std()), flush=True)
    for i in range(3):  # desligar e ligar: memoria da placa precisa ser devolvida
        etapa = 'religar%d' % i
        py("v3d.viewport_shade = 'BOUNDBOX'")
        ligar(etapa, True)
    if com_cpu:
        etapa = 'cpu'
        py("v3d.viewport_shade = 'BOUNDBOX'")
        c = ligar('cpu', False, 200)
        r = foto('cpu')[70:-40, 60:-60]
        g2 = np.asarray(Image.open(out / (cena.stem + '_religar2.png')).convert('RGB'), np.float32) / 255
        x, y, w, h = regiao
        g2 = g2[g2.shape[0] - y - h:g2.shape[0] - y, x:x + w][70:-40, 60:-60]
        print('CENA cpu x gpu rmse %.4f  medias %.4f %.4f' % (np.sqrt(((r - g2) ** 2).mean()), r.mean(), g2.mean()))
    print('CENA_RESULTADO OK')
except Exception as e:
    erro = 1
    print('CENA_RESULTADO FALHA em %s: %r' % (etapa, e))
finally:
    if ed and not erro:
        try:
            ed.pedir('fechar')
        except (OSError, ConnectionError):
            pass
    if controle.ultimo_pid:
        controle.encerrar(controle.ultimo_pid, 0 if erro else 5)
sys.exit(erro)
