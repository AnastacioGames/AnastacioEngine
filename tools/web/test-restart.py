#!/usr/bin/env python3
"""Gera, empacota e roda os testes de reinicio/troca de jogo na Web: PC, Chrome do celular ou APK.

Uso:
  python tools/web/test-restart.py --target desktop   (Chrome ja aberto com --remote-debugging-port=9333)
  python tools/web/test-restart.py --target phone     (celular no cabo, depuracao USB, tela desbloqueada)
  python tools/web/test-restart.py --target apk       (idem; gera e instala um APK por cenario)
"""

import argparse
import functools
import http.server
import os
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
WORK = ROOT / "build-web" / "restart-tests"
# cenario: (pasta das cenas, jogo, extras, segundos)
CASES = {
    "restart": ("", "a.range", ["b.range"], 60),
    "pyloop": ("pyloop", "a.range", ["b.range"], 60),
    "stress": ("stress", "s.range", ["beep.wav"], 240),
}
APP_ID = "com.anastaciogames.restarttest"


def run(*cmd, **kw):
    return subprocess.run([str(c) for c in cmd], check=True, **kw)


def find_adb():
    local = Path(os.environ.get("LOCALAPPDATA", "")) / "Android/Sdk/platform-tools/adb.exe"
    adb = shutil.which("adb") or (str(local) if local.is_file() else None)
    if not adb:
        sys.exit("ERRO: adb nao encontrado")
    return adb


def check_awake(adb):
    power = run(adb, "shell", "dumpsys", "power", capture_output=True, text=True).stdout
    if "mWakefulness=Awake" not in power:
        sys.exit("ERRO: tela do celular apagada (a pagina congela). Desbloqueie e rode de novo.")


def serve(folder):
    class Quiet(http.server.SimpleHTTPRequestHandler):
        extensions_map = dict(http.server.SimpleHTTPRequestHandler.extensions_map, **{".wasm": "application/wasm"})

        def log_message(self, *args):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=str(folder)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server


def devtools_forward(adb, socket):
    return run(adb, "forward", "tcp:0", "localabstract:" + socket, capture_output=True, text=True).stdout.strip()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--target", choices=["desktop", "phone", "apk"], default="desktop")
    ap.add_argument("--editor", type=Path, default=ROOT / "build" / "bin" / "AnastacioEngine.exe")
    ap.add_argument("--runtime-dir", type=Path, default=ROOT / "build-web-release" / "bin")
    ap.add_argument("--port", default="9333", help="porta CDP do Chrome do PC (--target desktop)")
    ap.add_argument("cases", nargs="*", help="restart, pyloop, stress (padrao: todos)")
    args = ap.parse_args()
    cases = args.cases or list(CASES)

    adb = find_adb() if args.target != "desktop" else None
    if adb and "\tdevice" not in run(adb, "devices", capture_output=True, text=True).stdout:
        sys.exit("ERRO: nenhum celular autorizado no adb")

    scenes = WORK / "scenes"
    shutil.rmtree(WORK, ignore_errors=True)
    run(args.editor, "-b", "--factory-startup", "--python", ROOT / "tools" / "create_web_restart_scene.py",
        "--", scenes, stdout=subprocess.DEVNULL)

    failed = []
    for case in cases:
        if adb:
            check_awake(adb)
        sub, game, extras, seconds = CASES[case]
        cmd = [sys.executable, ROOT / "tools" / "web" / "package-web.py", "--game", scenes / sub / game,
               "--name", case, "--runtime-dir", args.runtime_dir, "--out-dir", WORK / "dist"]
        for extra in extras:
            cmd += ["--extra", scenes / sub / extra]
        run(*cmd, stdout=subprocess.DEVNULL)
        package = WORK / "dist" / case

        server, port, url = None, args.port, None
        if args.target == "apk":
            # Todos os cenarios usam o mesmo app: fecha o anterior para nao testar o pacote velho.
            run(adb, "shell", "am", "force-stop", APP_ID)
            run(sys.executable, ROOT / "tools" / "web" / "package-android.py", "--web", package,
                "--app-id", APP_ID, "--name", "Restart " + case, "--out-dir", WORK / "apk" / case, "--install")
            time.sleep(5)
            pid = run(adb, "shell", "pidof", APP_ID, capture_output=True, text=True).stdout.strip()
            port = devtools_forward(adb, "webview_devtools_remote_" + pid)
            url = "https://appassets.androidplatform.net/assets/www/index.html"
        else:
            server = serve(package)
            url = "http://127.0.0.1:%d/" % server.server_port
            if args.target == "phone":
                url = "http://localhost:%d/" % server.server_port
                tcp = "tcp:%d" % server.server_port
                run(adb, "reverse", tcp, tcp, stdout=subprocess.DEVNULL)
                run(adb, "shell", "am start -a android.intent.action.VIEW -d '%s' com.android.chrome" % url,
                    stdout=subprocess.DEVNULL)
                time.sleep(3)
                port = devtools_forward(adb, "chrome_devtools_remote")

        if subprocess.run(["node", str(ROOT / "tools" / "web" / "verify-restart.cjs"), url, port,
                           str(seconds), case]).returncode:
            failed.append(case)

        if server:
            server.shutdown()
            server.server_close()
        if adb:
            subprocess.run([adb, "forward", "--remove", "tcp:" + port])
            if server:
                subprocess.run([adb, "reverse", "--remove", "tcp:%d" % server.server_port])

    print("FALHOU: " + ", ".join(failed) if failed else "Todos os cenarios passaram.")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
