"""Gera as cenas de criar_cena_interior_vs_impostor.py, roda cada uma invisivel (vsync desligado) e
tira o limite de 60 quadros e mede o tempo medio de frame. Intercala as variantes em 5 rodadas e mostra a mediana.
  python tools/debug/medir_interior_vs_impostor.py"""
import statistics, subprocess, sys, time
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(RAIZ / 'tools/testes_engine'))
import controle

GERADOR = RAIZ / 'tools/debug/cenas/criar_cena_interior_vs_impostor.py'
SAIDA = RAIZ / 'demo'
VARIANTES = ('textura', 'interior', 'camadas', 'cubos', 'impostor', 'predio', 'predio_impostor')

LIGAR = '''
import time, bgl
logic.setRenderRate(2000.0)  # sem o limite de 60 quadros por segundo
logic.setLogicTicRate(2000.0)
logic.setMaxLogicFrame(1)
def conta():
    logic.quadros.append(time.perf_counter())
logic.quadros = []
logic.getCurrentScene().post_draw.append(conta)
resultado = bgl.glGetString(bgl.GL_RENDERER) if hasattr(bgl, 'glGetString') else '?'
'''
LER = '''
q = logic.quadros
resultado = [(q[-1] - q[0]) * 1000.0 / (len(q) - 1), len(q)]
logic.quadros = []
'''


def gerar(variante):
    destino = SAIDA / ('%s.range' % variante)
    r = subprocess.run([str(controle.EDITOR), '-b', '--factory-startup', '--python-exit-code', '1', '--python',
                        str(GERADOR), '--', variante, str(destino)], capture_output=True, text=True,
                       errors='replace', timeout=600)
    if r.returncode or not destino.exists():
        raise SystemExit((r.stdout + r.stderr)[-3000:])
    return destino


def main():
    SAIDA.mkdir(exist_ok=True)
    arquivos = {v: gerar(v) for v in VARIANTES + ('demo', 'comparar')}
    tempos = {v: [] for v in VARIANTES}
    for rodada in range(5):
        for v in (VARIANTES if rodada % 2 == 0 else VARIANTES[::-1]):
            j = controle.abrir_jogo(arquivos[v], largura=1920, altura=1080)
            try:
                j.esperar(frames=120)
                placa = j.py(codigo=LIGAR)
                time.sleep(4)
                j.py(codigo=LER)  # descarta
                time.sleep(5)
                ms, n = j.py(codigo=LER)
                tempos[v].append(ms)
                if rodada == 0:
                    j.tela(arquivo=str(SAIDA / (v + '.png')))
                    time.sleep(1)
                print(rodada, v, '%.3f ms (%d quadros)' % (ms, n), placa, flush=True)
            finally:
                j.fechar()
                controle.encerrar(controle.ultimo_pid, espera=15)
    for v in VARIANTES:
        print('%-9s mediana %.3f ms  (%.3f a %.3f)' % (v, statistics.median(tempos[v]), min(tempos[v]), max(tempos[v])))


if __name__ == '__main__':
    main()
