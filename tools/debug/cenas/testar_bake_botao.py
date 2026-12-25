# Botao "Bake Scene" do lightmap no editor de verdade (janela invisivel): roda em segundo plano, mostra progresso,
# cancela com Esc e devolve a cena (UVs, lampadas, materiais, ajustes) como estava.
# Uso: python tools/debug/cenas/testar_bake_botao.py <pasta> <cpu|gpu> [modos] [volume 0|1]     modos: STATIC,INDIRECT,AO
import os, re, subprocess, sys, time
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[3]
out, gpu = Path(sys.argv[1]).resolve() / sys.argv[2], sys.argv[2] == 'gpu'
modos = sys.argv[3].split(',') if len(sys.argv) > 3 else ['STATIC', 'INDIRECT', 'AO']
volume = len(sys.argv) > 4 and sys.argv[4] == '1'
out.mkdir(parents=True, exist_ok=True)
os.environ['ANASTACIO_CONTROLE_PASTA'] = str(out / 'controle')
sys.path.insert(0, str(RAIZ / 'tools/testes_engine'))
import controle

subprocess.run([str(controle.EDITOR), '-b', '--factory-startup', '-P', str(RAIZ / 'tools/debug/cenas/testar_bake_lote.py'), '--',
                str(out), 'cpu', '12', '40', 'salvar'], check=True, stdout=(out / 'cena.log').open('w'), stderr=subprocess.STDOUT)
BASE = '''
import bpy, hashlib
import numpy as np
from bl_operators import anastacio_lightmap as lm
sc = bpy.context.scene
wm = bpy.context.window_manager
st = sc.ae_lightmap_settings
win = wm.windows[0]
area = max((a for a in win.screen.areas if a.type == 'VIEW_3D'), key=lambda a: a.width * a.height)
ctx = dict(window=win, screen=win.screen, area=area, region=[r for r in area.regions if r.type == 'WINDOW'][-1], scene=sc)
def px(nome):
    i = bpy.data.images.get(nome)
    return hashlib.md5(np.array(i.pixels[:], np.float32).tobytes()).hexdigest() if i else ''
def estado():
    uvs = hashlib.md5()
    for ob in sorted((o for o in sc.objects if o.type == 'MESH'), key=lambda o: o.name):
        me = ob.data
        uvs.update(repr((ob.name, ob.hide_render, [(l.name, l.active, l.active_render) for l in me.uv_textures])).encode())
        if 'Lightmap' in me.uv_layers:
            v = np.empty(len(me.loops) * 2, np.float32)
            me.uv_layers['Lightmap'].data.foreach_get('uv', v)
            uvs.update(v.tobytes())
    return dict(uvs=uvs.hexdigest(), motor=sc.render.engine, amostras=sc.cycles.samples, rebotes=sc.cycles.max_bounces,
                disp=sc.cycles.device, lampadas=sorted((o.name, o.data.name, o.hide_render) for o in sc.objects if o.type == 'LAMP'),
                nos=sorted((m.name, len(m.node_tree.nodes)) for m in bpy.data.materials if m.use_nodes),
                n=[len(bpy.data.lamps), len(bpy.data.images), len(bpy.data.worlds), len(bpy.data.objects), len(bpy.data.materials)],
                imagem=px(sc.ae_lightmap), volume=px(sc.ae_lightvol))
'''
ed, falhas = None, 0


def py(codigo):
    r = ed.pedir('py', codigo=BASE + codigo)
    if not r['ok']:
        raise RuntimeError(r.get('traceback') or r['erro'])
    return r['resultado']


def dizer(ok, texto):
    global falhas
    falhas += not ok
    print('BOTAO', 'OK   ' if ok else 'FALHA', texto, flush=True)


def apertar():
    r = py("resultado = sorted(bpy.ops.scene.ae_lightmap_bake(ctx, 'INVOKE_DEFAULT'))")
    if r != ['RUNNING_MODAL']:
        raise RuntimeError('o botao nao ficou em segundo plano: %s' % r)


def agora():
    return py("resultado = [wm.ae_bake_status, wm.ae_bake_progress, wm.object_bake_status]")


def esperar(limite=90, ate=None, comecou=False):
    """Ate o fim, ou ate a condicao; devolve os progressos vistos e a maior demora de resposta do editor durante um job."""
    vistos, demora, t0 = [], 0, time.time()
    antes = ''
    while time.time() - t0 < limite:
        t = time.time()
        a = agora()
        if a[2] == antes == 'RUNNING':  # fora o preparo, que trava a janela
            demora = max(demora, time.time() - t)
        antes = a[2]
        comecou |= bool(a[0])
        if a[0]:
            vistos.append((a[0], round(a[1], 1)))
        if ate and ate(a):
            return vistos, demora
        if comecou and not a[0]:
            return vistos, demora
        time.sleep(0.02)
    raise RuntimeError('passou do limite: %s' % agora())


def esc():
    for v in ('PRESS', 'RELEASE'):
        r = ed.pedir('evento', tipo='ESC', valor=v, x=800, y=400)
        if not r['ok']:
            raise RuntimeError(r['erro'])


def diferenca(a, b):
    return [k for k in a if a[k] != b[k]]


try:
    controle.abrir(str(out / 'lote.range'), args_extra=('--debug-cycles', '--verbose', '1'))
    ed = controle.Editor()
    log = max((out / 'controle').glob('editor_*.log'), key=lambda p: p.stat().st_mtime)
    py("st.use_gpu, st.resolution, st.use_denoise, st.use_volume, st.use_world = %r, '1024', True, %r, False\nst.volume_spacing = 8" % (gpu, volume))
    for modo in modos:
        virgem = py("st.mode, st.samples = %r, 16\nbpy.ops.scene.ae_lightmap_clear()\nresultado = estado()" % modo)
        # 1. cancelar sem lightmap anterior: nada pode sobrar
        py("st.samples = 400")
        apertar()
        esperar(ate=lambda a: a[2] == 'RUNNING' and a[0])
        time.sleep(0.4)
        t = time.time()
        esc()
        esperar(comecou=True)
        dt = time.time() - t
        py("st.samples = 16")
        d = diferenca(virgem, py("resultado = estado()"))
        dizer(not d, '%s: Esc sem lightmap anterior, parou em %.1f s, mudou: %s' % (modo, dt, d or 'nada'))
        # 2. bake completo
        apertar()
        vistos, demora = esperar()
        cheio = py("resultado = estado()")
        etapas = list(dict.fromkeys(s for s, _ in vistos))
        prog = [p for _, p in vistos]
        d = [k for k in diferenca(virgem, cheio) if k not in ('uvs', 'imagem', 'n', 'volume')]
        dizer(cheio['imagem'] and not d and prog == sorted(prog),
              '%s: bake completo, %d etapas, progresso %.0f a %.0f em %d valores, resposta do editor ate %.2f s, alem do lightmap mudou: %s' %
              (modo, len(etapas), prog[0], max(prog), len(set(prog)), demora, d or 'nada'))
        # 3. cancelar em cada etapa por cima do lightmap pronto: ele e os UVs ficam
        for i in range(len([e for e in etapas if 'Esc' in e])):
            py("st.samples = 60")
            apertar()
            alvo = [e for e in etapas if 'Esc' in e][i]
            try:
                esperar(ate=lambda a: a[0] == alvo and a[2] == 'RUNNING')
            finally:
                esc()
            esperar(comecou=True)
            py("st.samples = 16")
            d = diferenca(cheio, py("resultado = estado()"))
            dizer(not d, '%s: Esc em "%s", mudou: %s' % (modo, alvo, d or 'nada'))
    # cada objeto calculado reserva bake_input no dispositivo; os cancelados ao montar a cena (calculo ~0 s) nao chegam la
    texto = log.read_text(errors='replace')
    placa = len(re.findall(r'device_(?:hip|cuda)\.cpp.*bake_input', texto))
    calculados = sum(float(t) > 0.001 for t in re.findall(r'Bake \S.*: scene .*shading ([\d.e+-]+)s\.', texto))
    dizer(calculados and (placa >= calculados if gpu else not placa), 'dispositivo: %d objetos calculados, %d na placa' % (calculados, placa))
    ruins = [l for l in log.read_text(errors='replace').splitlines() if 'Traceback' in l or 'EXCEPTION' in l or l.startswith('Error')]
    dizer(not ruins, 'log sem erros' if not ruins else 'log: %s' % ruins[:3])
    # fechar o editor no meio do bake
    py("st.samples = 400")
    apertar()
    esperar(ate=lambda a: a[2] == 'RUNNING')
    try:
        ed.pedir('fechar')
    except (OSError, ConnectionError):
        pass
    ed, t = None, time.time()
    while controle.rodando(controle.ultimo_pid) and time.time() - t < 20:
        time.sleep(0.1)
    texto = log.read_text(errors='replace')
    dizer(not controle.rodando(controle.ultimo_pid) and 'EXCEPTION' not in texto and 'Traceback' not in texto,
          'fechar o editor durante o bake: saiu em %.1f s' % (time.time() - t))
    print('BOTAO_RESULTADO', 'OK' if not falhas else '%d falha(s)' % falhas)
finally:
    if ed:
        try:
            ed.pedir('fechar')
        except (OSError, ConnectionError):
            pass
    if getattr(controle, 'ultimo_pid', None):
        controle.encerrar(controle.ultimo_pid, 5)
