"""Teste de bl_operators/anastacio_player_log.py (saida do Standalone Player no console do editor).

Roda com o Python do sistema, sem editor: python tools/tests/test_player_log.py
Um "player" falso escreve range_runtime.log.txt aos poucos, como o GPG_Ghost.cpp faz no Windows.
"""
import os
import sys
import tempfile
import textwrap
import time

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(RAIZ, "source", "release", "scripts", "startup", "bl_operators"))
import anastacio_player_log as P  # noqa: E402

PLAYER = textwrap.dedent("""
    import sys, time, os
    f = open(os.path.join(sys.argv[1], "range_runtime.log.txt"), "w", buffering=1)  # o player real trunca
    f.write("AnastacioRuntime log started\\n"); time.sleep(0.4)
    f.write("print do jogo\\n"); time.sleep(0.4)
    f.write("linha incompl"); f.flush(); time.sleep(0.4)
    f.write("eta\\nfinal\\n"); f.close()
    sys.exit(3)
""")

with tempfile.TemporaryDirectory() as tmp:
    base = os.path.join(tmp, "base")
    os.makedirs(os.path.join(base, "sessao"))
    with open(os.path.join(base, P.LOG_NAME), "w") as f:
        f.write("LOG ANTIGO\n")
    script = os.path.join(tmp, "player.py")
    with open(script, "w") as f:
        f.write(PLAYER)

    t0 = time.time()
    saida = []
    rc = P.run_player([sys.executable, script, base], session_dir=os.path.join(base, "sessao"),
                      write=lambda s: saida.append((time.time() - t0, s)), force=True, poll=0.05)
    texto = "".join(s for _, s in saida)
    assert rc == 3, rc
    assert "LOG ANTIGO" not in texto, "log antigo nao deve sair"
    assert "print do jogo\n" in texto
    assert "linha incompleta\n" in texto and "linha incompl\n" not in texto, "linha incompleta nao pode sair pela metade"
    assert saida[0][0] < 0.9, "a saida precisa chegar enquanto o player roda"

    saida = []
    rc = P.run_player([sys.executable, "-c", "pass"], session_dir=os.path.join(base, "sessao"),
                      write=saida.append, force=True)
    assert rc == 0 and saida == [], "sem log novo, nada e impresso"
print("OK")
