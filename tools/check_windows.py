"""Checklist automatica para rodar no Windows (ou Linux) com um build/pacote da Engine.

Uso:  python tools/check_windows.py --bin D:\\caminho\\build\\bin
      python tools/check_windows.py --bin ... --so-passos traducoes,player_log

Cada passo imprime PASSOU, FALHOU ou PULOU e o resumo final sai com codigo 1 se algo falhou.
Passos: docs (check_api_docs), cascata, traducoes (editor -b), api_runtime (runtime --server),
player_log (print() do Standalone real no stdout).
Roteiro completo e partes manuais: docs/checklist-testes-windows.md
"""
import argparse
import os
import subprocess
import sys
import tempfile
import time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = ".exe" if sys.platform == "win32" else ""
RES = []


def rodar(cmd, timeout=600, cwd=RAIZ):
    try:
        p = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, errors="replace", timeout=timeout)
        return p.returncode, (p.stdout or "") + (p.stderr or "")
    except subprocess.TimeoutExpired as e:
        return 124, "tempo esgotado em %ss\n%s" % (timeout, e.stdout or "")
    except OSError as e:
        return 127, "nao executou: %s" % e


def marca(nome, ok, detalhe=""):
    estado = "PASSOU" if ok is True else "PULOU" if ok is None else "FALHOU"
    RES.append((nome, estado))
    print("[%s] %s %s" % (estado, nome, detalhe))


def criar_cena(editor, pasta):
    cena = os.path.join(pasta, "vazio.range")
    expr = "import bpy; bpy.ops.wm.save_as_mainfile(filepath=r'%s')" % cena
    rodar([editor, "-b", "--factory-startup", "--python-expr", expr], timeout=180)
    return cena if os.path.exists(cena) else None


def passo_docs(a):
    rc, out = rodar([sys.executable, "tools/check_api_docs.py"])
    marca("docs: referencia Python x C++", rc == 0, "" if rc == 0 else out[-400:])


def passo_cascata(a):
    rc, out = rodar([sys.executable, "tools/check_cascata.py"])
    marca("cascata: check_cascata", rc == 0, "" if rc == 0 else out[-400:])


def passo_traducoes(a):
    editor = os.path.join(a.bin, "AnastacioEngine" + EXE)
    if not os.path.exists(editor):
        return marca("traducoes no editor", None, "sem " + editor)
    rc, out = rodar([editor, "-b", "--factory-startup", "--python", "tools/check_traducoes_editor.py"], 900)
    linhas = [l for l in out.splitlines() if l.startswith("RESULT")]
    print("\n".join(linhas))
    marca("traducoes no editor", rc == 0 and bool(linhas), "" if linhas else out[-400:])


def passo_api_runtime(a):
    editor = os.path.join(a.bin, "AnastacioEngine" + EXE)
    rt = os.path.join(a.bin, "AnastacioRuntime" + EXE)
    if not (os.path.exists(editor) and os.path.exists(rt)):
        return marca("api no runtime", None, "faltam os executaveis em --bin")
    with tempfile.TemporaryDirectory() as d:
        cena = criar_cena(editor, d)
        if not cena:
            return marca("api no runtime", False, "nao criou a cena")
        saida = os.path.join(d, "saida.txt")
        rodar([rt, "--server", "-p", os.path.join(RAIZ, "tools", "check_api_runtime.py"), cena, "-", saida], 300)
        txt = open(saida, errors="replace").read() if os.path.exists(saida) else ""
    diverge = [l for l in txt.splitlines() if "DIVERGE" in l or ("FALHOU" in l and "physics controller" not in l)]  # cena vazia nao tem fisica
    for l in diverge[:20]:
        print("   ", l)
    marca("api no runtime", bool(txt) and not diverge, "%d linhas, %d divergencias" % (len(txt.splitlines()), len(diverge)))


JOGO = """import sys, bge
for i in range(120):
    print("PLAYER_LINHA_%d" % i)
print("PLAYER_FIM")
"""


def passo_player_log(a):
    editor = os.path.join(a.bin, "AnastacioEngine" + EXE)
    rt = os.path.join(a.bin, "AnastacioRuntime" + EXE)
    if not (os.path.exists(editor) and os.path.exists(rt)):
        return marca("player: print() no stdout", None, "faltam os executaveis em --bin")
    with tempfile.TemporaryDirectory() as d:
        cena = criar_cena(editor, d)
        if not cena:
            return marca("player: print() no stdout", False, "nao criou a cena")
        jogo = os.path.join(d, "jogo.py")
        open(jogo, "w").write(JOGO)
        rc, out = rodar([rt, "--server", "-p", jogo, cena], 180)
        n = sum(1 for i in range(120) if "PLAYER_LINHA_%d\n" % i in out.replace("\r", ""))
        marca("player: print() no stdout", n == 120 and "PLAYER_FIM" in out, "%d/120 linhas, rc=%s" % (n, rc))


PASSOS = [("docs", passo_docs), ("cascata", passo_cascata), ("traducoes", passo_traducoes),
          ("api_runtime", passo_api_runtime), ("player_log", passo_player_log)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=os.path.join(RAIZ, "build", "bin"), help="pasta com AnastacioEngine e AnastacioRuntime")
    ap.add_argument("--so-passos", default="", help="lista separada por virgula")
    a = ap.parse_args()
    so = {s for s in a.so_passos.split(",") if s}
    for nome, f in PASSOS:
        if so and nome not in so:
            continue
        try:
            f(a)
        except Exception as e:  # um passo quebrado nao pode esconder os outros
            marca(nome, False, "excecao %s: %s" % (type(e).__name__, e))
    print("\nResumo:")
    for n, e in RES:
        print("  %-8s %s" % (e, n))
    sys.exit(1 if any(e == "FALHOU" for _, e in RES) else 0)


if __name__ == "__main__":
    main()
