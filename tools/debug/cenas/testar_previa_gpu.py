# Previa "Rendered" da 3D View no Cycles: compara CPU e GPU (CUDA/HIP) no editor de verdade (janela invisivel).
# Uso: python tools/debug/cenas/testar_previa_gpu.py <pasta> [caso,caso...] [amostras]
# A cena vem do testar_render_gpu.py. A regua de ruido e a diferenca entre dois renders de CPU com sementes diferentes.
import os, subprocess, sys, time
from pathlib import Path

import numpy as np
from PIL import Image

RAIZ = Path(__file__).resolve().parents[3]
out = Path(sys.argv[1]).resolve()
so = sys.argv[2].split(',') if len(sys.argv) > 2 else None
out.mkdir(parents=True, exist_ok=True)
os.environ['ANASTACIO_CONTROLE_PASTA'] = str(out / 'controle')
sys.path.insert(0, str(RAIZ / 'tools/testes_engine'))
import controle

AMOSTRAS = int(sys.argv[3]) if len(sys.argv) > 3 else 64  # poucas amostras = teste leve, em janela pequena
cena = out / 'previa.range'
subprocess.run([str(controle.EDITOR), '-b', '--factory-startup', '-P', str(RAIZ / 'tools/debug/cenas/testar_render_gpu.py'),
                '--python-expr', '''
import bpy
for m in bpy.data.materials: m.use_fake_user = True
img.pack(as_png=True) if 'img' in globals() else bpy.data.images['tex'].pack(as_png=True)
bpy.data.objects['Sphere'].data.materials[0] = bpy.data.materials['d']
bpy.ops.wm.save_as_mainfile(filepath=%r)
''' % str(cena), '--', str(out), 'nenhum'], check=True, stdout=(out / 'cena.log').open('w'), stderr=subprocess.STDOUT)

INICIO = '''
import bpy
from bl_operators import anastacio_lightmap as lm
sc = bpy.context.scene
area = max((a for a in bpy.context.window_manager.windows[0].screen.areas if a.type == 'VIEW_3D'), key=lambda a: a.width * a.height)
v3d = area.spaces.active
rv = v3d.region_3d
bola = bpy.data.objects['Sphere']
'''
ed = None


def py(codigo):
    r = ed.pedir('py', codigo=INICIO + codigo)
    if not r['ok']:
        raise RuntimeError(r.get('traceback') or r['erro'])
    return r['resultado']


def foto(nome):
    arq = out / (nome + '.png')
    r = ed.pedir('tela', arquivo=str(arq))
    if not r['ok']:
        raise RuntimeError(r.get('traceback') or r['erro'])
    im = np.asarray(Image.open(arq).convert('RGB'), np.float32) / 255
    x, y, w, h = regiao
    topo = im.shape[0] - y - h
    # corta a borda e a faixa de texto do topo (tempo e amostra mudam a cada quadro)
    return im[topo + 70:topo + h - 40, x + 60:x + w - 60]


def estavel(nome, limite=60):
    """Espera a previa parar de mudar; devolve a imagem e o tempo ate a ultima mudanca."""
    t0 = ultimo = time.time()
    antes = foto(nome)
    while time.time() - t0 < limite:
        time.sleep(0.25)
        agora = foto(nome)
        if agora.shape != antes.shape or np.abs(agora - antes).max() > 0:
            ultimo = time.time()
        elif time.time() - ultimo > 2.5:
            return agora, ultimo - t0
        antes = agora
    raise RuntimeError('a previa nao parou em %d s' % limite)


BASE = '''
bola.location = (0, 0, 1)
bola.data.materials[0] = bpy.data.materials['d']
sc.cycles.film_transparent = False
sc.cycles.preview_start_resolution = 64
sc.view_settings.exposure = 0
rv.view_perspective = 'CAMERA'
'''
casos = [
    ('difuso', '', ''),
    ('textura', "bola.data.materials[0] = bpy.data.materials['tex']", ''),
    ('vidro', "bola.data.materials[0] = bpy.data.materials['v']", ''),
    ('principled', "bola.data.materials[0] = bpy.data.materials['p']", ''),
    ('volume', "bola.data.materials[0] = bpy.data.materials['vo']", ''),
    ('exposicao', 'sc.view_settings.exposure = 1', ''),
    ('transparente', 'sc.cycles.film_transparent = True', ''),
    # mudancas com a previa ja rodando (200 amostras a mais seguram o render ate a mudanca chegar)
    ('mover', '', 'bola.location = (-1, 0, 1.4)'),
    ('trocar_material', '', "bola.data.materials[0] = bpy.data.materials['g']\nbola.data.update()\nbola.update_tag({'OBJECT', 'DATA'})"),
    ('girar_vista', '', "rv.view_perspective = 'PERSP'\nrv.view_rotation = (0.8, 0.5, 0.2, 0.3)\nrv.view_distance = 9"),
    ('redimensionar', '', "bpy.ops.screen.region_quadview({'window': bpy.context.window_manager.windows[0], 'screen': "
     "bpy.context.window_manager.windows[0].screen, 'area': area, 'region': [r for r in area.regions if r.type == 'WINDOW'][-1]})"),
]


def previa(nome, antes, durante, gpu, seed):
    dev = py(BASE + antes + '''
lm.configure_bake_device(sc, %r)
sc.cycles.seed = %d
sc.cycles.preview_samples = %d
v3d.viewport_shade = 'RENDERED'
resultado = sc.cycles.device
''' % (gpu, seed, AMOSTRAS))
    if durante:
        parada = foto(nome)
        for _ in range(3):  # interrompe e recomeca o render no meio
            py("sc.cycles.preview_samples = %d\nbola.location.x += 0.3" % (AMOSTRAS + 200))
            foto(nome)
            time.sleep(0.1)
        py("sc.cycles.preview_samples = %d\nbola.location = (0, 0, 1)" % AMOSTRAS)
        py(durante)
    im, dt = estavel(nome)
    if durante and np.abs(im - parada).mean() < 0.002:
        raise RuntimeError(nome + ': a mudanca nao apareceu na previa')
    if nome.startswith('redimensionar'):
        py(durante)  # volta a vista unica
    py("v3d.viewport_shade = 'SOLID'")
    return im, dt, dev


falhas = 0
try:
    controle.abrir(str(cena), args_extra=('--debug-cycles', '--verbose', '1') + ('--window-geometry', '0', '0', '900', '640') if AMOSTRAS < 16 else ())
    ed = controle.Editor()
    py('''
v3d.show_only_render = True
for r in area.regions:
    if r.type in {'TOOLS', 'UI'} and r.width > 1:
        ov = {'window': bpy.context.window_manager.windows[0], 'screen': bpy.context.window_manager.windows[0].screen, 'area': area, 'region': r}
        (bpy.ops.view3d.toolshelf if r.type == 'TOOLS' else bpy.ops.view3d.properties)(ov)
''')
    time.sleep(1)
    regiao = py("r = [r for r in area.regions if r.type == 'WINDOW'][-1]\nresultado = [r.x, r.y, r.width, r.height]")
    print('regiao', regiao)
    for nome, antes, durante in casos:
        if so and nome not in so:
            continue
        c0, tc, _ = previa(nome + '_cpu', antes, durante, False, 0)
        c1, _, _ = previa(nome + '_cpu2', antes, durante, False, 1)
        g, tg, dev = previa(nome + '_gpu', antes, durante, True, 0)
        rm = lambda p, q: float(np.sqrt(((p - q) ** 2).mean()))
        ok = dev == 'GPU' and c0.std() > 0.01 and rm(c0, g) <= rm(c0, c1) * 1.1 + 0.004
        falhas += not ok
        print('PREVIA %-16s %s disp=%s tempo cpu %.1f gpu %.1f media %.4f %.4f rmse %.4f (ruido %.4f)' %
              (nome, 'OK ' if ok else 'FALHA', dev, tc, tg, c0.mean(), g.mean(), rm(c0, g), rm(c0, c1)), flush=True)
    print('PREVIA_RESULTADO', 'OK' if not falhas else '%d falha(s)' % falhas)
finally:
    if ed:
        try:
            ed.pedir('fechar')
        except (OSError, ConnectionError):
            pass
    if getattr(controle, 'ultimo_pid', None):
        controle.encerrar(controle.ultimo_pid, 5)
