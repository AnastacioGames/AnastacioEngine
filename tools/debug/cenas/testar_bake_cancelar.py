# Cancela com Esc um bake de varios objetos no editor de verdade (janela invisivel), em momentos diferentes.
# Depois de cada cancelamento o mesmo bake tem que rodar ate o fim e dar a imagem do bake sem interrupcao.
# Uso: python tools/debug/cenas/testar_bake_cancelar.py <pasta> <cpu|gpu> [objetos] [mil faces]
import os, re, subprocess, sys, time
from pathlib import Path
import numpy as np

RAIZ = Path(__file__).resolve().parents[3]
out, gpu = Path(sys.argv[1]).resolve() / sys.argv[2], sys.argv[2] == 'gpu'
n, mil = int(sys.argv[3]) if len(sys.argv) > 3 else 60, sys.argv[4] if len(sys.argv) > 4 else '400'
out.mkdir(parents=True, exist_ok=True)
os.environ['ANASTACIO_CONTROLE_PASTA'] = str(out / 'controle')
sys.path.insert(0, str(RAIZ / 'tools/testes_engine'))
import controle

subprocess.run([str(controle.EDITOR), '-b', '--factory-startup', '-P', str(RAIZ / 'tools/debug/cenas/testar_bake_lote.py'), '--',
                str(out), 'cpu', str(n), mil, 'salvar'], check=True, stdout=(out / 'cena.log').open('w'), stderr=subprocess.STDOUT)
ed, falhas = None, 0
BASE = '''
import bpy
from bl_operators import anastacio_lightmap as lm
sc = bpy.context.scene
win = bpy.context.window_manager.windows[0]
area = max((a for a in win.screen.areas if a.type == 'VIEW_3D'), key=lambda a: a.width * a.height)
ctx = dict(window=win, screen=win.screen, area=area, region=[r for r in area.regions if r.type == 'WINDOW'][-1],
           scene=sc, object=sc.objects.active, active_object=sc.objects.active, selected_objects=[o for o in sc.objects if o.select])
img = bpy.data.images['alvo']
'''


def py(codigo):
    r = ed.pedir('py', codigo=BASE + codigo)
    if not r['ok']:
        raise RuntimeError(r.get('traceback') or r['erro'])
    return r['resultado']


def feitos():
    """Objetos assados ate agora, pelo log do Cycles: (nome, montou a cena?)."""
    return re.findall(r'Bake (alvo\d+): scene (built|reused)', log.read_text(errors='replace'))


def comecar(limpar=True):
    if limpar:
        py("img.pixels = [0.0] * len(img.pixels)")
    antes = len(feitos())
    r = py("resultado = sorted(bpy.ops.object.bake(ctx, 'INVOKE_DEFAULT', type='DIFFUSE', pass_filter={'DIRECT', 'INDIRECT'},"
           " margin=0, use_clear=False))")
    if r != ['RUNNING_MODAL']:
        raise RuntimeError('o bake nao comecou: %s' % r)
    return antes


def parar_de_crescer(espera):
    ult, t = len(feitos()), time.time()
    while time.time() - t < espera:
        time.sleep(0.05)
        if len(feitos()) != ult:
            ult, t = len(feitos()), time.time()
    return ult


def imagem():
    arq = out / 'img.npy'
    py("import numpy as np\nnp.save(%r, np.array(img.pixels[:], np.float32))" % str(arq))
    return np.load(str(arq)).reshape(-1, 4)


def completo():
    antes, t = comecar(), time.time()
    while len(feitos()) - antes < n and time.time() - t < 60:
        time.sleep(0.05)
    parar_de_crescer(1.0)
    novos = feitos()[antes:]
    return imagem(), len(novos), sum(m == 'built' for _, m in novos)


def memoria():
    r = subprocess.run(['tasklist', '/FI', 'PID eq %d' % pid, '/FO', 'CSV', '/NH'], capture_output=True, text=True).stdout
    return int(re.sub(r'\D', '', r.strip().split('","')[-1])) / 1024


def dizer(ok, texto):
    global falhas
    falhas += not ok
    print('CANCELAR', 'OK   ' if ok else 'FALHA', texto, flush=True)


try:
    controle.abrir(str(out / 'lote.range'), args_extra=('--debug-cycles', '--verbose', '1'))
    ed = controle.Editor()
    pid = py('import os\nresultado = os.getpid()')
    log = max((out / 'controle').glob('editor_*.log'), key=lambda p: p.stat().st_mtime)
    print('CANCELAR dispositivo', py("lm.configure_bake_device(sc, %r)\nresultado = sc.cycles.device" % gpu), flush=True)
    ref, q, montou = completo()
    dizer(q == n and montou == 1 and (ref[:, 3] > .5).any(), 'bake completo: %d de %d objetos, cena montada %d vez(es), %.0f MB' % (q, n, montou, memoria()))
    # montagem da cena; comeco; meio; perto do fim
    for nome, alvo in (('montando a cena', 0), ('no 2o objeto', 2), ('no meio', n // 2), ('no meio de novo', n // 2), ('perto do fim', n - 5)):
        antes, t = comecar(False), time.time()  # por cima do bake completo
        if alvo == 0:
            time.sleep(0.15)
        while len(feitos()) - antes < alvo and time.time() - t < 60:
            time.sleep(0.005)
        for v in ('PRESS', 'RELEASE'):
            r = ed.pedir('evento', tipo='ESC', valor=v, x=800, y=400)
            if not r['ok']:
                raise RuntimeError(r['erro'])
        no_esc = len(feitos()) - antes
        assou = parar_de_crescer(1.5) - antes
        parcial = imagem()
        im, q, montou = completo()
        d = float(np.abs(im - ref).max())
        intacta = float(np.abs(parcial - ref).max())
        dizer(assou <= no_esc + 2 and intacta == 0 and q == n and montou == 1 and d == 0,
              'Esc %s: parou em %d de %d (no Esc: %d), imagem anterior %s; novo bake: %d objetos, diferenca %.6f, %.0f MB' %
              (nome, assou, n, no_esc, 'intacta' if intacta == 0 else 'alterada (%.4f)' % intacta, q, d, memoria()))
    texto = log.read_text(errors='replace')
    ruins = [l for l in texto.splitlines() if re.search(r'EXCEPTION|Traceback|not freed|^Error', l)]
    dizer(not ruins, 'log sem erros' if not ruins else 'log: %s' % ruins[:3])
    print('CANCELAR_RESULTADO', 'OK' if not falhas else '%d falha(s)' % falhas)
finally:
    if ed:
        try:
            ed.pedir('fechar')
        except (OSError, ConnectionError):
            pass
    if getattr(controle, 'ultimo_pid', None):
        controle.encerrar(controle.ultimo_pid, 5)
