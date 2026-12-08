#!/usr/bin/env python3
"""Empacota um jogo .range + RangeRuntime (Emscripten) numa pasta hospedavel.

Equivalente Web de tools/linux/package-runtime.sh. Nao compila nada: consome
build-web/bin/RangeRuntime.{js,wasm,data} ja gerados pelo preset web-runtime.

Saida (<out>/<name>/):
  index.html          pagina de producao (progresso, erro visivel, clique para jogar)
  RangeRuntime.*      runtime copiado do build
  game/<jogo>.range   jogo (+ arquivos extras, ao lado, no FS virtual "/")
  manifest.json       schema, hashes, tamanhos, requisitos e avisos
  SHA256SUMS.txt
  serve.py            servidor local com MIME correto (teste antes de hospedar)
  HOSTING.md          requisitos de hospedagem

Uso:
  python tools/web/package-web.py --game meu_jogo.range --name meu-jogo --version 0.1.0 --zip
"""

import argparse
import datetime
import hashlib
import html as html_lib
import json
import re
import shutil
import sys
import unicodedata
import zipfile
from pathlib import Path

SCHEMA_VERSION = 1
REPO_ROOT = Path(__file__).resolve().parents[2]
RUNTIME_FILES = ("RangeRuntime.js", "RangeRuntime.wasm", "RangeRuntime.data")
PERF_FILE = "frame-time-perf.js"
NAME_RE = re.compile(r"^[A-Za-z0-9._-]+$")
COLOR_RE = re.compile(r"^#[0-9a-fA-F]{6}$")
DEFAULT_ACCENT = "#e8862a"
SPLASH_EXTS = (".png", ".jpg", ".jpeg", ".webp", ".gif")
# So servem para quem hospeda a pasta; ficam fora do ZIP (serve.py ainda guarda um caminho desta maquina).
ZIP_SKIP = ("serve.py", "HOSTING.md")
# Limites do itch.io para jogo HTML5, ja extraido (https://itch.io/docs/creators/html5).
ITCH_MAX_FILES = 1000
ITCH_MAX_TOTAL = 500 * 1000 * 1000
ITCH_MAX_FILE = 200 * 1000 * 1000
ITCH_MAX_PATH = 240
# Extras mantem o nome original (o jogo os abre pelo caminho, ex.: LibLoad("3rd person.range")):
# aceita espaco e acentos; recusa so o que quebra FS (\\ e controle).
EXTRA_PART_RE = re.compile(r"^[^\x00-\x1f\\\\]+$")


def die(msg):
    print(f"erro: {msg}", file=sys.stderr)
    sys.exit(1)


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def check_game(path):
    if not path.is_file():
        die(f"jogo nao encontrado: {path}")
    with open(path, "rb") as f:
        head = f.read(12)
    # .range/.blend: "BLENDER" + ponteiro (_/-) + endian (v/V) + versao; pode estar comprimido (gzip).
    if not (head.startswith(b"BLENDER") or head.startswith(b"\x1f\x8b")):
        die(f"{path.name} nao parece um arquivo .range/.blend valido")


def check_runtime(runtime_dir):
    missing = [n for n in RUNTIME_FILES if not (runtime_dir / n).is_file()]
    if missing:
        die(
            f"runtime Web incompleto em {runtime_dir}: falta {', '.join(missing)}. "
            "Compile antes: cmake --build --preset web-runtime --target RangeRuntime"
        )
    with open(runtime_dir / "RangeRuntime.wasm", "rb") as f:
        if f.read(4) != b"\0asm":
            die("RangeRuntime.wasm nao tem o cabecalho WebAssembly")


def runtime_warnings(runtime_dir):
    warnings = []
    js = (runtime_dir / "RangeRuntime.js").read_bytes()
    if b"SAFE_HEAP" in js or b"safeSetHeap" in js or b"SAFE_HEAP_STORE" in js:
        warnings.append(
            "Runtime compilado com SAFE_HEAP/ASSERTIONS (build de depuracao): mais lento e maior. "
            "Use um preset Web de release antes de publicar."
        )
    if (runtime_dir / "RangeRuntime.data").stat().st_size > 50 * 1024 * 1024:
        warnings.append("Download inicial acima de 50 MiB (orcamento sugerido em web-profile-validation-plan.md).")
    return warnings


INDEX_TEMPLATE = """<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>__TITLE__</title>
<link rel="icon" href="data:,">
<style>
  html, body { margin: 0; height: 100%; background: #111; color: #ddd; font-family: system-ui, sans-serif; }
  #stage { position: relative; width: 100%; height: 100%; display: flex; align-items: center; justify-content: center; }
  canvas { max-width: 100%; max-height: 100%; background: #000; outline: none; }
  #overlay { position: absolute; inset: 0; display: flex; flex-direction: column; gap: 14px;
             align-items: center; justify-content: center; background: rgba(0,0,0,.85); text-align: center; padding: 16px; }
  #overlay[hidden] { display: none; }
  button { font-size: 18px; padding: 12px 32px; border: 0; border-radius: 6px; background: __ACCENT__; color: __ACCENT_TEXT__; cursor: pointer; }
  button:disabled { background: #555; color: #999; cursor: default; }
  progress { width: min(360px, 80vw); accent-color: __ACCENT__; }
  #gpu { font-size: 11px; opacity: .6; }
  #error { color: #ff8a80; white-space: pre-wrap; max-width: 90vw; }
  #log { display: none; position: fixed; left: 0; right: 0; bottom: 0; max-height: 35%; overflow: auto; margin: 0;
         background: rgba(0,0,0,.8); color: #9f9; font: 11px monospace; padding: 6px; white-space: pre-wrap; }
  body.debug #log { display: block; }
  #fs { position: fixed; left: calc(8px + env(safe-area-inset-left, 0px)); top: calc(8px + env(safe-area-inset-top, 0px)); z-index: 10; font-size: 14px; padding: 8px 12px;
        background: rgba(0,0,0,.5); color: #fff; border: 1px solid rgba(255,255,255,.35); }
  #fs[hidden] { display: none; }
  #touch-toggle { position: fixed; right: calc(8px + env(safe-area-inset-right, 0px));
                  top: calc(8px + env(safe-area-inset-top, 0px)); z-index: 30;
                  min-width: 48px; min-height: 44px; padding: 6px 8px; background: rgba(0,0,0,.5); color: #fff;
                  border: 1px solid rgba(255,255,255,.35); touch-action: manipulation; }
  #touch-toggle[hidden] { display: none; }
  #touch-toggle svg { display: block; width: 30px; height: 30px; fill: none; stroke: currentColor; stroke-width: 1.8;
                      stroke-linecap: round; stroke-linejoin: round; }
  #touch-toggle .off { display: none; }
  #touch-toggle[aria-pressed="false"] .on { opacity: .45; }
  #touch-toggle[aria-pressed="false"] .off { display: inline; }
  #touch { position: fixed; inset: 0; z-index: 20; pointer-events: none; --u: clamp(46px, 12vmin, 80px);
           --sl: env(safe-area-inset-left, 0px); --sr: env(safe-area-inset-right, 0px);
           --sb: env(safe-area-inset-bottom, 0px);
           user-select: none; -webkit-user-select: none; -webkit-touch-callout: none; }
  #touch[hidden] { display: none; }
  #touch .zone, #touch .btn, #touch .dpad { position: absolute; pointer-events: auto; touch-action: none; }
  #touch .zone { bottom: 0; width: 45%; height: 70%; }
  #touch .zone.left { left: 0; }
  #touch .zone.right { right: 0; }
  #touch .base { position: absolute; box-sizing: border-box; width: calc(var(--u) * 2); height: calc(var(--u) * 2);
                 bottom: calc(var(--sb) + var(--u) * .8); border-radius: 50%;
                 background: rgba(255,255,255,.12); border: 2px solid rgba(255,255,255,.4); }
  #touch .left .base { left: calc(var(--sl) + var(--u) * .8); }
  #touch .right .base { right: calc(var(--sr) + var(--u) * .8); }
  #touch .knob { position: absolute; left: 50%; top: 50%; width: calc(var(--u) * .9); height: calc(var(--u) * .9);
                 margin: calc(var(--u) * -.45) 0 0 calc(var(--u) * -.45); border-radius: 50%;
                 background: rgba(255,255,255,.45); }
  #touch .btn { box-sizing: border-box; width: calc(var(--u) * 1.1); height: calc(var(--u) * 1.1); border-radius: 50%;
                display: flex; align-items: center; justify-content: center; font: bold 20px system-ui, sans-serif;
                color: rgba(255,255,255,.85); background: rgba(255,255,255,.15); border: 2px solid rgba(255,255,255,.4); }
  #touch .btn.small { width: calc(var(--u) * .7); height: calc(var(--u) * .7); font-size: 14px; }
  #touch .btn.wide { width: calc(var(--u) * 1.5); height: calc(var(--u) * 1.5); font-size: 28px; }
  #touch .dpad { box-sizing: border-box; width: calc(var(--u) * 2.4); height: calc(var(--u) * 2.4);
                 left: calc(var(--sl) + var(--u) * .7); bottom: calc(var(--sb) + var(--u) * .7);
                 border-radius: 50%; background: rgba(255,255,255,.06); }
  #touch .dpad i { position: absolute; width: calc(var(--u) * .8); height: calc(var(--u) * .8); border-radius: 6px;
                   background: rgba(255,255,255,.25); }
  #touch .zone.on .knob, #touch .btn.on, #touch .dpad i.on { background: rgba(232,134,42,.7); }
  #mic-note { position: fixed; left: 50%; top: calc(12px + env(safe-area-inset-top, 0px)); transform: translateX(-50%);
    z-index: 20; padding: 10px 16px; border-radius: 10px; background: rgba(0,0,0,.75); color: #fff;
    font: 15px system-ui, sans-serif; pointer-events: none; }
  #mic-note[hidden] { display: none; }
__SPLASH_CSS__</style>
</head>
<body>
<div id="stage">
  <canvas id="canvas" tabindex="0" width="__WIDTH__" height="__HEIGHT__" oncontextmenu="event.preventDefault()"></canvas>
  <div id="overlay">
    <h2 id="title">__TITLE__</h2>
    <progress id="progress" max="100" value="0"></progress>
    <div id="status">Carregando...</div>
    <button id="play" disabled>Jogar</button>
    <button id="vr" disabled hidden>Entrar em VR</button>
    <button id="reload" hidden>Recarregar pagina</button>
    <div id="error" hidden></div>
    <div id="gpu"></div>
  </div>
</div>
<button id="fs" hidden>Tela cheia</button>
<button id="touch-toggle" hidden aria-controls="touch" aria-pressed="true" aria-label="Controles: ligados" title="Controles: ligados"><svg viewBox="0 0 24 24" aria-hidden="true"><g class="on"><path d="M7 7h10a5 5 0 0 1 5 5.5l-.4 3.4a2.4 2.4 0 0 1-4.3 1.2L15.5 15h-7l-1.8 2.1a2.4 2.4 0 0 1-4.3-1.2L2 12.500A5 5 0 0 1 7 7z"/><path d="M8 9.5v3M6.500 11h3M15.5 10h.01M17.5 12h.01"/></g><path class="off" d="M4 3l16 18"/></svg></button>
<div id="touch" hidden></div>
<div id="mic-note" hidden></div>
<pre id="log"></pre>
__PERF_SCRIPT__
<script>
(function () {
  var GAME = "__GAME__";
  var EXTRAS = __EXTRAS__;
  var VERSION = "__VERSION__";
  var MICROPHONE = __MICROPHONE__;  // --microphone: aviso de permissao do microfone
  var CARDBOARD = __CARDBOARD__;  // --cardboard: botao VR sempre visivel, sem controle de toque
  var el = function (id) { return document.getElementById(id); };
  // O runtime troca o titulo da aba pelo nome do .range ao abrir a janela; o da pagina prevalece.
  var pageTitle = document.title;
  new MutationObserver(function () { if (document.title !== pageTitle) document.title = pageTitle; })
    .observe(document.querySelector("title"), { childList: true });
  var debug = /[?&]debug=1/.test(location.search);
  // ?report=1: grava o Performance Report (GAME_TRACE) e manda ao serve.py do PC, que gera o report.html.
  var report = /[?&]report=1/.test(location.search), REPORT_DIR = "/game_trace";
  function sendReport() {
    if (!report || !Module.FS) return;
    var files = {};
    ["trace.jsonl", "shaders.txt", "objects.txt"].forEach(function (n) {
      try { files[n] = Module.FS.readFile(REPORT_DIR + "/" + n, { encoding: "utf8" }); } catch (e) {}
    });
    if (!files["trace.jsonl"]) return;
    var body = JSON.stringify({ id: REPORT_ID, ua: navigator.userAgent, gpu: GPU, files: files });
    fetch("__report", { method: "POST", body: body }).catch(function () {});
  }
  var REPORT_ID = new Date().toISOString().replace(/[:.]/g, "-");
  if (report) {
    setInterval(sendReport, 10000);
    window.addEventListener("pagehide", sendReport);
    document.addEventListener("visibilitychange", function () { if (document.hidden) sendReport(); });
  }
  if (debug) document.body.classList.add("debug");
  function log(s) { if (debug) el("log").textContent += s + "\\n"; }

  // GPU que o navegador usa para o WebGL (notebook com 2 placas costuma cair na integrada).
  var GPU = "";
  try {
    var g = document.createElement("canvas").getContext("webgl2"), gi = g && g.getExtension("WEBGL_debug_renderer_info");
    if (g) GPU = String(g.getParameter(gi ? gi.UNMASKED_RENDERER_WEBGL : g.RENDERER));
    if (g && g.getExtension("WEBGL_lose_context")) g.getExtension("WEBGL_lose_context").loseContext();
  } catch (e) {}
  if (GPU) { el("gpu").textContent = "GPU: " + GPU; log("[gpu] " + GPU); }

  var failed = false;
  function fail(msg) {
    if (failed) return;
    failed = true;
    if (pf) pf.failure = String(msg);
    el("progress").hidden = true;
    el("play").hidden = true;
    el("status").textContent = "Nao foi possivel iniciar o jogo.";
    var e = el("error");
    e.hidden = false;
    e.textContent = msg + "\\n\\nRecarregue a pagina para tentar novamente. Use ?debug=1 para ver o log.";
    el("overlay").hidden = false;
    stopTouch();
  }

  function fetchInto(url, fsName) {
    return fetch(url + "?v=" + encodeURIComponent(VERSION)).then(function (r) {
      if (!r.ok) throw new Error(url + ": HTTP " + r.status);
      return r.arrayBuffer();
    }).then(function (buf) {
      var parts = fsName.split("/"), dir = "/";
      for (var i = 0; i < parts.length - 1; i++) {
        try { Module.FS_createPath(dir, parts[i], true, true); } catch (e) {}
        dir += parts[i] + "/";
      }
      Module.FS_createDataFile(dir, parts[parts.length - 1], new Uint8Array(buf), true, false);
      log("[fs] /" + fsName + " (" + buf.byteLength + " bytes)");
    });
  }

  var ready = false, started = false;
  // "Entrar em VR": o mesmo que Jogar, mais tela cheia, paisagem travada e tela sempre acesa. A cena precisa ter
  // Stereo Side-by-Side (e, para a cabeca seguir o celular, "VR Head Tracking"); o runtime centraliza a direcao
  // "para frente" na primeira leitura do sensor.
  var wakeLock = null;
  function enterVR() {
    if (started || !ready) return;
    tryStart();
    if (fsSupported && !isFullscreen()) toggleFullscreen();
    else if (screen.orientation && screen.orientation.lock) screen.orientation.lock("landscape").catch(function () {});
    if (navigator.wakeLock && navigator.wakeLock.request)
      navigator.wakeLock.request("screen").then(function (l) { wakeLock = l; }).catch(function () {});
  }
  document.addEventListener("visibilitychange", function () {
    if (started && wakeLock && document.visibilityState === "visible" && navigator.wakeLock)
      navigator.wakeLock.request("screen").then(function (l) { wakeLock = l; }).catch(function () {});
  });
  function tryStart() {
    if (started || !ready) return;
    started = true;
    requestMotionPermission();
    el("overlay").hidden = true;
    el("fs").hidden = !fsSupported;
    startTouch();
    el("canvas").focus();
  }

  // Tela cheia: a pagina inteira (overlay de perf/log continuam visiveis). O canvas mantem a resolucao
  // de desenho e so e escalado por CSS, preservando a proporcao (o mapeamento de toque/mouse segue certo).
  // iPhone nao tem Fullscreen API para elementos fora de <video>: o botao fica oculto la. No APK Android
  // (MainActivity acrescenta "RangeWebView/" ao user agent) a Activity ja e imersiva: botao oculto tambem.
  var root = document.documentElement;
  var inAndroidApp = /\\bRangeWebView\\//.test(navigator.userAgent);
  var fsSupported = !inAndroidApp && !!(root.requestFullscreen || root.webkitRequestFullscreen);
  // O WebView do Android nao tem pointer lock: o pedido do runtime (cursor oculto) rejeita com "UnknownError ...
  // report this bug to chromium" e a pagina mostrava erro. No APK o pedido vira no-op; toque/arrasto seguem pelo
  // cursor virtual do runtime, como sem pointer lock no navegador.
  if (inAndroidApp && window.Element && Element.prototype.requestPointerLock)
    Element.prototype.requestPointerLock = function () { return Promise.resolve(); };
  function isFullscreen() { return !!(document.fullscreenElement || document.webkitFullscreenElement); }
  // Proporcao do jogo. O runtime cria a janela com a resolucao do .range (pode diferir de __WIDTH__x__HEIGHT__), e
  // depois o SDL (janela redimensionavel) troca canvas.width/height pelo tamanho CSS a cada resize. Medir a proporcao
  // por eles a cada vez deformava a imagem ao girar (achatada ou cortada). Aqui so vale uma troca de tamanho com
  // proporcao diferente da do CSS atual, ou seja, pedida pelo jogo e nao pelo SDL acompanhando o CSS.
  var canvasAspect = el("canvas").width / el("canvas").height;
  if (window.MutationObserver) new MutationObserver(function () {
    var c = el("canvas"), a = c.width / c.height, r = c.getBoundingClientRect();
    if (!(a > 0) || Math.abs(a / canvasAspect - 1) < 0.01) return;
    if (c.style.width && r.height > 0 && Math.abs(a / (r.width / r.height) - 1) < 0.01) return;
    canvasAspect = a;
    fitCanvas();
  }).observe(el("canvas"), { attributes: true, attributeFilter: ["width", "height"] });
  function fitCanvas() {
    var c = el("canvas");
    // No APK a pagina ja ocupa a tela toda: o canvas sempre se ajusta a ela, em paisagem ou retrato.
    if (!isFullscreen() && !inAndroidApp) { c.style.width = c.style.height = ""; return; }
    var w = Math.min(window.innerWidth, window.innerHeight * canvasAspect);
    c.style.width = Math.floor(w) + "px";
    c.style.height = Math.floor(w / canvasAspect) + "px";
  }
  function toggleFullscreen() {
    if (isFullscreen()) {
      (document.exitFullscreen || document.webkitExitFullscreen).call(document);
      return;
    }
    var req = root.requestFullscreen ? root.requestFullscreen() : root.webkitRequestFullscreen();
    Promise.resolve(req).then(function () {
      var c = el("canvas");
      // Android/Chrome so permite travar a orientacao em tela cheia; falha em silencio nos demais.
      if (c.width > c.height && screen.orientation && screen.orientation.lock)
        return screen.orientation.lock("landscape");
    }).catch(function () {});
  }
  function onFullscreenChange() {
    el("fs").textContent = isFullscreen() ? "Sair da tela cheia" : "Tela cheia";
    fitCanvas();
    el("canvas").focus();
  }
  // Sensores de movimento -> bge.logic.motion (KX_PythonMotion.cpp le Module.rangeMotion).
  // Os eixos do aparelho (x direita, y topo, z para fora da tela em retrato) sao girados para os da tela
  // atual, para "inclinar a direita" continuar sendo +x em paisagem. Gravidade no sentido do W3C: aponta
  // para cima (aparelho deitado de face para cima da z ~ +9.8).
  var motion = { t: 0, gyro: [0, 0, 0], accel: [0, 0, 0], gravity: [0, 0, 0], orient: [0, 0, 0] };
  var motionLogAt = 0;
  var iosMotion = /iPhone|iPad|iPod/.test(navigator.userAgent) ||
                  (navigator.platform === "MacIntel" && navigator.maxTouchPoints > 1);
  function screenAngle() {
    var a = screen.orientation && typeof screen.orientation.angle === "number" ? screen.orientation.angle
          : (typeof window.orientation === "number" ? window.orientation : 0);
    return a * Math.PI / 180;
  }
  function toScreen(x, y, z) {
    var a = screenAngle(), c = Math.cos(a), s = Math.sin(a);
    return [x * c - y * s, x * s + y * c, z];
  }
  function onDeviceMotion(e) {
    var g = e.accelerationIncludingGravity, r = e.rotationRate, lin = e.acceleration;
    if (!g || g.x === null) return;
    var accel = toScreen(g.x, g.y, g.z);
    var grav;
    if (lin && lin.x !== null) grav = toScreen(g.x - lin.x, g.y - lin.y, g.z - lin.z);
    else {
      // Sem aceleracao linear separada: passa-baixa sobre a leitura com gravidade.
      grav = motion.t ? motion.gravity : accel.slice();
      for (var i = 0; i < 3; i++) grav[i] += 0.1 * (accel[i] - grav[i]);
    }
    var d = Math.PI / 180;
    // rotationRate em graus/s. Chrome/WebView preenchem alpha=x, beta=y, gamma=z (conferido com sensor
    // emulado, verify-motion.cjs); Safari segue a especificacao (alpha=z, beta=x, gamma=y), nao testado.
    var ra = r && r.alpha !== null ? [(r.alpha || 0) * d, (r.beta || 0) * d, (r.gamma || 0) * d] : null;
    motion.gyro = !ra ? [0, 0, 0] : iosMotion ? toScreen(ra[1], ra[2], ra[0]) : toScreen(ra[0], ra[1], ra[2]);
    motion.accel = accel;
    motion.gravity = grav;
    motion.t = performance.now();
    if (ra) fuseHead(motion.gyro, motion.gravity);
    touchTilt();
    if (debug && motion.t - motionLogAt > 1000) {
      motionLogAt = motion.t;
      log("[motion] accel " + accel.map(function (v) { return v.toFixed(2); }).join(" ") +
          " | gyro " + motion.gyro.map(function (v) { return v.toFixed(2); }).join(" ") +
          " | orient " + motion.orient.map(function (v) { return v.toFixed(0); }).join(" "));
    }
  }
  function qmul(a, b) {
    return [a[0] * b[0] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3],
            a[0] * b[1] + a[1] * b[0] + a[2] * b[3] - a[3] * b[2],
            a[0] * b[2] - a[1] * b[3] + a[2] * b[0] + a[3] * b[1],
            a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0]];
  }
  function screenQuat() {
    var sc = -screenAngle() * Math.PI / 360;
    return [Math.cos(sc), 0, 0, Math.sin(sc)];
  }
  // Pose da cabeca por fusao giroscopio + gravidade (filtro complementar), nos eixos da tela (= da camera).
  // O Euler do deviceorientation e o AbsoluteOrientationSensor do Android saltam perto de olhar para cima; a
  // integracao do giroscopio nao tem esse ponto. O yaw so vem do giroscopio (deriva devagar; recenter() corrige).
  var fusion = null, fusionAt = 0;
  function fuseHead(gyro, up) {
    var now = performance.now(), n = Math.sqrt(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]);
    if (n < 1) return;
    var u = [up[0] / n, up[1] / n, up[2] / n];
    if (!fusion) {
      // menor arco de u (na camera) ate o +z do mundo: so o yaw fica arbitrario
      var w = 1 + u[2], q0 = w < 1e-6 ? [0, 1, 0, 0] : [w, u[1], -u[0], 0];
      var l = Math.sqrt(q0[0] * q0[0] + q0[1] * q0[1] + q0[2] * q0[2] + q0[3] * q0[3]);
      fusion = [q0[0] / l, q0[1] / l, q0[2] / l, q0[3] / l];
      fusionAt = now;
      motion.quat = fusion.slice();
      return;
    }
    var dt = Math.min(0.1, Math.max(0, (now - fusionAt) / 1000));
    fusionAt = now;
    var q = fusion;
    // "cima" do mundo visto da camera: q^-1 * (0,0,1)
    var ex = 2 * (q[1] * q[3] - q[0] * q[2]), ey = 2 * (q[2] * q[3] + q[0] * q[1]), ez = 1 - 2 * (q[1] * q[1] + q[2] * q[2]);
    var k = 2.0; // ganho da correcao pela gravidade (1/s)
    var wx = gyro[0] + k * (ez * u[1] - ey * u[2]);
    var wy = gyro[1] + k * (ex * u[2] - ez * u[0]);
    var wz = gyro[2] + k * (ey * u[0] - ex * u[1]);
    var ang = Math.sqrt(wx * wx + wy * wy + wz * wz) * dt, h = ang / 2;
    var sn = ang > 1e-9 ? Math.sin(h) / (ang / dt) : 0;
    var dq = [Math.cos(h), wx * sn, wy * sn, wz * sn];
    q = qmul(q, dq);
    var m = Math.sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    fusion = [q[0] / m, q[1] / m, q[2] / m, q[3] / m];
    motion.quat = fusion.slice();
  }
  function onDeviceOrientation(e) {
    if (e.alpha === null && e.beta === null) return;
    motion.orient = [e.alpha || 0, e.beta || 0, e.gamma || 0];
    if (fusion) return;
    // Pose da cabeca para VR (bge.logic.motion.headOrientation): W3C R = Rz(alpha)*Rx(beta)*Ry(gamma) leva o
    // aparelho ao mundo (x leste, y norte, z cima, igual ao Blender), e os eixos do aparelho ja sao os da camera
    // do Blender (x direita, y cima, olha para -z). Rz(-angulo da tela) segue a tela em paisagem. [w, x, y, z]
    var d = Math.PI / 360;
    var al = (e.alpha || 0) * d, be = (e.beta || 0) * d, ga = (e.gamma || 0) * d;
    motion.quat = qmul(qmul(qmul([Math.cos(al), 0, 0, Math.sin(al)], [Math.cos(be), Math.sin(be), 0, 0]),
                            [Math.cos(ga), 0, Math.sin(ga), 0]), screenQuat());
  }
  window.addEventListener("devicemotion", onDeviceMotion);
  window.addEventListener("deviceorientation", onDeviceOrientation);
  // iOS so entrega os eventos depois de permissao pedida num gesto do usuario (o clique em Jogar).
  function requestMotionPermission() {
    [window.DeviceMotionEvent, window.DeviceOrientationEvent].forEach(function (E) {
      if (E && typeof E.requestPermission === "function")
        E.requestPermission().catch(function (e) { console.warn("[web] sensores recusados: " + e); });
    });
  }

  // Controle na tela -> gamepad 0 do runtime (DEV_JoystickEvents.cpp le Module.rangePad a cada quadro).
  // axes na ordem do SDL GameController (LX, LY, RX, RY, gatilho E, gatilho D; -1..1, gatilhos 0..1);
  // buttons e mascara de bits na ordem de SDL_GameControllerButton (A=1, B=2, X=4, Y=8, ...).
  // keys: teclas e botoes do mouse segurados pelo toque, em codigos de bge.events (DEV_InputDevice.cpp os junta aos
  // fisicos). look: quanto o stick de olhar girou desde o ultimo quadro, em fracoes da janela; GHOST_SystemSDL.cpp o
  // consome e move o cursor virtual como um arrastar de dedo (jogos com mouse-look giram sem mudanca).
  var pad = { active: false, axes: [0, 0, 0, 0, 0, 0], buttons: 0, keys: [], look: [0, 0] };

  // Overlay do controle na tela: cada controle segue um dedo (pointerId), entao mover e apertar ao mesmo tempo
  // funciona. Toques fora dos controles seguem para o canvas (arrastar para olhar continua). Aparece em tela de
  // toque (pointer: coarse) ou com ?touch=1; ?touch=0 esconde; ?touchlayout= e ?touchstick= trocam a config.
  var TOUCH = __TOUCH__;
  var DPAD_UP = 1 << 11, DPAD_DOWN = 1 << 12, DPAD_LEFT = 1 << 13, DPAD_RIGHT = 1 << 14;
  var STICK_DEADZONE = 0.1;
  var touchLayouts = {
    stick: [{ type: "stick", side: "left", axes: [0, 1] },
            { type: "button", bit: 0, label: "A", at: [-0.75, 0.55] },
            { type: "button", bit: 1, label: "B", at: [0.75, -0.55] }],
    dpad: [{ type: "dpad" },
           { type: "button", bit: 0, label: "A", at: [0, 1] }, { type: "button", bit: 1, label: "B", at: [1, 0] },
           { type: "button", bit: 2, label: "X", at: [-1, 0] }, { type: "button", bit: 3, label: "Y", at: [0, -1] }],
    twin: [{ type: "stick", side: "left", axes: [0, 1] }, { type: "stick", side: "right", axes: [2, 3] }],
    // Alvo tecla (jogos que leem teclado): keys = [cima, baixo, esquerda, direita]; key = tecla do botao.
    wasd: [{ type: "stick", side: "left", keys: ["WKEY", "SKEY", "AKEY", "DKEY"] },
           { type: "button", key: "SPACEKEY", label: "\\u2423", at: [0, 0] }],
    arrows: [{ type: "dpad", keys: ["UPARROWKEY", "DOWNARROWKEY", "LEFTARROWKEY", "RIGHTARROWKEY"] },
             { type: "button", key: "SPACEKEY", label: "\\u2423", at: [-0.75, 0.55] },
             { type: "button", key: "RETKEY", label: "\\u23ce", at: [0.75, -0.55] }],
    // Primeira pessoa com teclado e mouse: stick direito move o mouse (olhar em volta); pulo e clique acima dele.
    fps: [{ type: "stick", side: "left", keys: ["WKEY", "SKEY", "AKEY", "DKEY"] },
          { type: "stick", side: "right", look: 1.5 },
          { type: "button", key: "SPACEKEY", label: "\\u2423", at: [0.3, -2] },
          { type: "button", key: "LEFTMOUSE", label: "\\u25ce", at: [-2, -1.4] }]
  };
  // Corrida (gamepad 0): direcao no eixo X do stick esquerdo, pedais nos gatilhos (axis 5 acelera, 4 freia), A/B/X/Y,
  // START (bit 6) e RB (bit 10) pequenos no topo. O botao "switch" troca o jeito de virar - stick, setas ou inclinar
  // o aparelho - e a escolha fica guardada no aparelho. O jogo le sempre o mesmo gamepad.
  var raceButtons = [
    { type: "button", axis: 5, label: "\\u25b2", size: "wide", at: [0.55, 0.35] },
    { type: "button", axis: 4, label: "\\u25bc", at: [-1.1, 0.55] },
    { type: "button", bit: 3, label: "Y", at: [0.75, -1.3] }, { type: "button", bit: 0, label: "A", at: [-0.6, -0.9] },
    { type: "button", bit: 1, label: "B", at: [-2.3, 0.55] }, { type: "button", bit: 2, label: "X", at: [-1.9, -0.9] },
    { type: "button", bit: 6, label: "II", size: "small", top: true, at: [0.9, 0.9] },
    { type: "button", bit: 10, label: "\\u25a3", size: "small", top: true, at: [-0.1, 0.9] },
    { type: "switch", layouts: ["race", "race_arrows", "race_tilt"], labels: ["\\u25ce", "\\u25c4\\u25ba", "\\u27f3"],
      size: "small", top: true, at: [-1.1, 0.9] }];
  touchLayouts.race = [{ type: "stick", side: "left", axes: [0, 1] }].concat(raceButtons);
  touchLayouts.race_arrows = [
    { type: "button", axis: 0, value: -1, label: "\\u25c4", size: "wide", left: true, at: [-0.9, 0.35] },
    { type: "button", axis: 0, value: 1, label: "\\u25ba", size: "wide", left: true, at: [0.9, 0.35] }].concat(raceButtons);
  touchLayouts.race_tilt = [{ type: "tilt", axis: 0, full: 0.5 }].concat(raceButtons);
  // Ordem de SCA_IInputDevice::SCA_EnumInputs a partir de RETKEY (= 7), a mesma de bge.events. So as teclas
  // que fazem sentido num controle na tela; verify-touch.cjs confere W, SPACE e UPARROW com o bge.events.
  var KEY_NAMES = ("RET SPACE PADASTER COMMA MINUS PERIOD ZERO ONE TWO THREE FOUR FIVE SIX SEVEN EIGHT NINE " +
    "A B C D E F G H I J K L M N O P Q R S T U V W X Y Z CAPSLOCK LEFTCTRL LEFTALT RIGHTALT RIGHTCTRL RIGHTSHIFT " +
    "LEFTSHIFT ESC TAB LINEFEED BACKSPACE DEL SEMICOLON QUOTE ACCENTGRAVE SLASH BACKSLASH EQUAL LEFTBRACKET " +
    "RIGHTBRACKET LEFTARROW DOWNARROW RIGHTARROW UPARROW").split(" ");
  // Botoes do mouse (SCA_EnumInputs, os de bge.events), para jogos que atiram no clique.
  var MOUSE_CODES = { LEFTMOUSE: 116, MIDDLEMOUSE: 117, RIGHTMOUSE: 118 };
  function keyCode(name) {
    var mouse = MOUSE_CODES[String(name).toUpperCase()];
    if (mouse) return mouse;
    var i = KEY_NAMES.indexOf(String(name).toUpperCase().replace(/KEY$/, ""));
    if (i < 0) { log("[touch] tecla desconhecida: " + name); return 0; }
    return 7 + i;
  }
  // Direcao digital de um stick/d-pad no alvo tecla: codes = [cima, baixo, esquerda, direita].
  function heldKeys(codes, up, down, left, right) {
    var held = [];
    if (up) held.push(codes[0]);
    if (down) held.push(codes[1]);
    if (left) held.push(codes[2]);
    if (right) held.push(codes[3]);
    return held;
  }
  var touchControls = [], touchLogAt = 0, touchLogButtons = "", activeTouchLayout = null;
  function touchParam(name) {
    var m = new RegExp("[?&]" + name + "=(\\\\w+)").exec(location.search);
    return m ? m[1] : null;
  }
  function node(tag, cls, text) {
    var n = document.createElement(tag);
    n.className = cls;
    if (text) n.textContent = text;
    return n;
  }
  function updatePad() {
    var axes = [0, 0, 0, 0, 0, 0], bits = 0, keys = [];
    touchControls.forEach(function (c) {
      if (c.axes) { axes[c.axes[0]] = c.value[0]; axes[c.axes[1]] = c.value[1]; }
      // Botao ou sensor num eixo so (gatilho, seta de direcao, inclinar): soma, para duas setas se anularem.
      if (c.axis != null) axes[c.axis] = Math.max(-1, Math.min(1, axes[c.axis] + c.amount));
      bits |= c.bits;
      keys = keys.concat(c.held);
    });
    pad.axes = axes;
    pad.buttons = bits;
    pad.keys = keys;
    var now = performance.now();
    if (debug && (bits + ":" + keys !== touchLogButtons || now - touchLogAt > 250)) {
      touchLogAt = now;
      touchLogButtons = bits + ":" + keys;
      log("[touch] axes " + axes.map(function (v) { return v.toFixed(2); }).join(" ") + " | buttons " + bits +
          " | keys " + keys.join(","));
    }
  }
  // Um dedo por controle, preso a ele por pointer capture: arrastar para fora nao solta nem pega outro controle.
  function bindPointer(target, ctl, down, move) {
    var id = null;
    function end(e) {
      if (e.pointerId !== id) return;
      id = null;
      ctl.reset();
      updatePad();
    }
    target.addEventListener("pointerdown", function (e) {
      e.preventDefault();
      if (id !== null) return;
      id = e.pointerId;
      try { target.setPointerCapture(id); } catch (x) {}
      down(e);
      updatePad();
    });
    target.addEventListener("pointermove", function (e) {
      if (e.pointerId !== id) return;
      move(e);
      updatePad();
    });
    target.addEventListener("pointerup", end);
    target.addEventListener("pointercancel", end);
    target.addEventListener("lostpointercapture", end);
    ctl.release = function () {
      var was = id;
      id = null;
      if (was !== null) try { target.releasePointerCapture(was); } catch (x) {}
      ctl.reset();
    };
  }
  // Stick fixo: o centro e a posicao de repouso. Dinamico: a base vai para onde o dedo tocou dentro da zona.
  // Alvos: axes (gamepad 0), keys (quatro teclas) ou look (mouse; o numero e o giro em janelas por segundo).
  // Controle da lista personalizada (editor visual): centro em unidades de --u a partir do canto "anchor"
  // (b/t + l/r). No topo conta a partir de 56px, abaixo do botao "Controles". size: lado do controle em --u.
  function placeAt(n, anchor, pos, size) {
    var u = function (v) { return " + var(--u) * " + (v - size / 2) + ")"; };
    var right = anchor.charAt(1) === "r", top = anchor.charAt(0) === "t";
    n.style.left = right ? "auto" : "calc(var(--sl)" + u(pos[0]);
    n.style.right = right ? "calc(var(--sr)" + u(pos[0]) : "auto";
    n.style.top = top ? "calc(env(safe-area-inset-top, 0px) + 56px" + u(pos[1]) : "auto";
    n.style.bottom = top ? "auto" : "calc(var(--sb)" + u(pos[1]);
  }
  function makeStick(c, dynamic) {
    var zone = node("div", "zone " + c.side), base = node("div", "base"), knob = node("div", "knob");
    base.appendChild(knob);
    zone.appendChild(base);
    if (c.pos) placeAt(base, c.side === "right" ? "br" : "bl", c.pos, 2);
    var home = base.style.cssText;
    var codes = c.keys ? c.keys.map(keyCode) : null;
    var ctl = { node: zone, axes: codes || c.look ? null : c.axes, look: +c.look || 0, value: [0, 0], bits: 0,
                held: [] }, cx = 0, cy = 0, r = 1;
    function aim(e) {
      var dx = e.clientX - cx, dy = e.clientY - cy, len = Math.sqrt(dx * dx + dy * dy);
      if (len > r) { dx *= r / len; dy *= r / len; }
      knob.style.transform = "translate(" + dx + "px," + dy + "px)";
      var n = Math.min(1, len / r);
      var k = n <= STICK_DEADZONE ? 0 : (n - STICK_DEADZONE) / (1 - STICK_DEADZONE) / n;
      ctl.value = [dx / r * k, dy / r * k];
      // Alvo tecla: cada eixo vira tecla depois de meio curso (diagonal aperta as duas).
      if (codes) ctl.held = heldKeys(codes, ctl.value[1] < -0.5, ctl.value[1] > 0.5, ctl.value[0] < -0.5, ctl.value[0] > 0.5);
    }
    ctl.reset = function () {
      ctl.value = [0, 0];
      ctl.held = [];
      knob.style.transform = "";
      base.style.cssText = home;
      zone.classList.remove("on");
    };
    bindPointer(zone, ctl, function (e) {
      var b = base.getBoundingClientRect();
      r = b.width / 2;
      var z = zone.getBoundingClientRect();
      // Base personalizada fora da zona: tocar nela usa a posicao desenhada (dinamico puxaria o centro).
      if (dynamic && e.clientX >= z.left && e.clientX <= z.right && e.clientY >= z.top && e.clientY <= z.bottom) {
        var x = Math.max(r, Math.min(z.width - r, e.clientX - z.left));
        var y = Math.max(r, Math.min(z.height - r, e.clientY - z.top));
        base.style.left = x - r + "px";
        base.style.top = y - r + "px";
        base.style.right = base.style.bottom = "auto";
        cx = z.left + x;
        cy = z.top + y;
      } else {
        cx = b.left + r;
        cy = b.top + r;
      }
      zone.classList.add("on");
      aim(e);
    }, aim);
    return ctl;
  }
  // D-pad de 8 direcoes pelo angulo do dedo em relacao ao centro (diagonal aperta os dois botoes).
  function makeDpad(c) {
    var box = node("div", "dpad"), arms = {};
    [["up", DPAD_UP, 0.8, 0], ["down", DPAD_DOWN, 0.8, 1.6], ["left", DPAD_LEFT, 0, 0.8], ["right", DPAD_RIGHT, 1.6, 0.8]]
      .forEach(function (a) {
        var i = node("i", "");
        i.style.left = "calc(var(--u) * " + a[2] + ")";
        i.style.top = "calc(var(--u) * " + a[3] + ")";
        box.appendChild(i);
        arms[a[1]] = i;
      });
    if (c.pos) placeAt(box, c.anchor, c.pos, 2.4);
    var codes = c.keys ? c.keys.map(keyCode) : null;
    var ctl = { node: box, value: null, bits: 0, held: [] };
    function aim(e) {
      var b = box.getBoundingClientRect(), r = b.width / 2;
      var dx = (e.clientX - b.left - r) / r, dy = (e.clientY - b.top - r) / r, len = Math.sqrt(dx * dx + dy * dy);
      var bits = 0;
      if (len > 0.2) {
        dx /= len;
        dy /= len;
        if (dy < -0.38) bits |= DPAD_UP;
        if (dy > 0.38) bits |= DPAD_DOWN;
        if (dx < -0.38) bits |= DPAD_LEFT;
        if (dx > 0.38) bits |= DPAD_RIGHT;
      }
      ctl.bits = codes ? 0 : bits;
      ctl.held = codes ? heldKeys(codes, bits & DPAD_UP, bits & DPAD_DOWN, bits & DPAD_LEFT, bits & DPAD_RIGHT) : [];
      for (var k in arms) arms[k].classList.toggle("on", !!(bits & k));
    }
    ctl.reset = function () { aim({ clientX: NaN, clientY: NaN }); };
    bindPointer(box, ctl, aim, aim);
    return ctl;
  }
  // Botoes em volta de um centro no canto inferior direito; "at" em unidades de --u (x para a direita, y para baixo).
  // left: centro no canto inferior esquerdo; top: no canto de cima. Alvos: key (tecla), bit (botao do gamepad) ou
  // axis (eixo do gamepad, com value; gatilho = 1).
  function placeButton(b, c) {
    if (c.size) b.classList.add(c.size);
    if (c.pos) return placeAt(b, c.anchor, c.pos, c.size === "small" ? 0.7 : c.size === "wide" ? 1.5 : 1.1);
    if (c.left) b.style.left = "calc(var(--sl) + var(--u) * " + (1.35 + c.at[0]) + ")";
    else b.style.right = "calc(var(--sr) + var(--u) * " + (1.35 - c.at[0]) + ")";
    // Abaixo do botao "Controles" (#touch-toggle, 44px + 8px no canto superior direito) e do notch.
    if (c.top) b.style.top = "calc(env(safe-area-inset-top, 0px) + 56px + var(--u) * " + (c.at[1] - 0.6) + ")";
    else b.style.bottom = "calc(var(--sb) + var(--u) * " + (1.35 - c.at[1]) + ")";
  }
  function makeButton(c) {
    var code = c.key ? keyCode(c.key) : 0;
    var b = node("div", "btn", c.label || String(c.key || "").replace(/KEY$/, ""));
    var ctl = { node: b, value: null, bits: 0, held: [], axis: c.axis, amount: 0 };
    placeButton(b, c);
    ctl.reset = function () { ctl.bits = 0; ctl.held = []; ctl.amount = 0; b.classList.remove("on"); };
    bindPointer(b, ctl, function () {
      if (code) ctl.held = [code];
      else if (c.axis != null) ctl.amount = c.value || 1;
      else ctl.bits = 1 << c.bit;
      b.classList.add("on");
    }, function () {});
    return ctl;
  }
  // Inclinar o aparelho como eixo: a gravidade aponta para cima (W3C), entao abaixar a borda direita da x negativo.
  // full: seno da inclinacao que da o curso todo (0.5 = 30 graus). Sem sensor o eixo fica em zero.
  function makeTilt(c) {
    var ctl = { node: node("div", ""), value: null, bits: 0, held: [], axis: c.axis, amount: 0 };
    ctl.poll = function () {
      var g = motion.gravity, len = Math.sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
      var v = motion.t && len > 1 ? -g[0] / len / (c.full || 0.5) : 0;
      ctl.amount = Math.abs(v) < 0.08 ? 0 : Math.max(-1, Math.min(1, v));
    };
    ctl.reset = function () { ctl.amount = 0; };
    ctl.release = ctl.reset;
    return ctl;
  }
  function touchTilt() {
    var moved = false;
    touchControls.forEach(function (c) { if (c.poll) { c.poll(); moved = true; } });
    if (moved) updatePad();
  }
  // Botao que troca o layout inteiro pelo proximo da lista e guarda a escolha (localStorage) para a proxima visita.
  var TOUCH_SAVED = "rangeTouchLayout";
  function makeSwitch(c, current) {
    var at = Math.max(0, c.layouts.indexOf(current));
    var b = node("div", "btn", (c.labels || [])[at] || "\\u21c4");
    var ctl = { node: b, value: null, bits: 0, held: [] };
    placeButton(b, c);
    ctl.reset = function () {};
    ctl.release = ctl.reset;
    b.addEventListener("pointerup", function (e) {
      e.preventDefault();
      var next = c.layouts[(at + 1) % c.layouts.length];
      try { localStorage.setItem(TOUCH_SAVED, next); } catch (x) {}
      if (next.indexOf("tilt") >= 0) requestMotionPermission();
      clearTouch();
      buildTouch(next);
    });
    return ctl;
  }
  function startTouch() {
    var show = touchParam("touch");
    // TOUCH.layout: nome de um layout pronto ou a lista de controles (config do projeto, T3).
    var chosen = touchParam("touchlayout") || TOUCH.layout;
    var layout = Array.isArray(chosen) ? chosen : touchLayouts[chosen];
    var coarse = !!(window.matchMedia && window.matchMedia("(pointer: coarse)").matches);
    if (!layout || show === "0" || (show !== "1" && !coarse) || touchControls.length) return;
    // Escolha guardada pelo botao de troca: vale se o layout do projeto a oferece.
    var saved = null;
    try { saved = localStorage.getItem(TOUCH_SAVED); } catch (x) {}
    if (!touchParam("touchlayout") &&
        layout.some(function (c) { return c.type === "switch" && c.layouts.indexOf(saved) >= 0; })) chosen = saved;
    buildTouch(chosen);
  }
  function clearTouch() {
    releaseTouch();
    cancelAnimationFrame(lookRequest);
    lookRequest = null;
    lookAt = 0;
    pad.look = [0, 0];
    touchControls.forEach(function (c) { if (c.node.parentNode) c.node.parentNode.removeChild(c.node); });
    touchControls = [];
  }
  function buildTouch(chosen) {
    activeTouchLayout = chosen;
    var layout = Array.isArray(chosen) ? chosen : touchLayouts[chosen];
    var dynamic = (touchParam("touchstick") || TOUCH.stick) !== "fixed";
    layout.forEach(function (c) {
      var ctl = c.type === "stick" ? makeStick(c, dynamic) : c.type === "dpad" ? makeDpad(c) :
                c.type === "tilt" ? makeTilt(c) : c.type === "switch" ? makeSwitch(c, chosen) : makeButton(c);
      touchControls.push(ctl);
      el("touch").appendChild(ctl.node);
    });
    el("touch").hidden = false;
    pad.active = true;
    syncTouchToggle();
    if (touchControls.some(function (c) { return c.look; })) lookRequest = requestAnimationFrame(lookFrame);
    log("[touch] controle na tela: " + (Array.isArray(chosen) ? "personalizado" : chosen) +
        (dynamic ? " (stick dinamico)" : ""));
  }
  // Stick de olhar: acumula o giro a cada quadro da pagina; o runtime zera pad.look ao consumir. Curva quadratica:
  // pouco desvio mira fino, desvio todo gira rapido.
  var lookAt = 0, lookRequest = null;
  function lookFrame(now) {
    var dt = lookAt ? Math.min(0.1, (now - lookAt) / 1000) : 0;
    lookAt = now;
    touchControls.forEach(function (c) {
      if (!c.look) return;
      pad.look[0] += c.value[0] * Math.abs(c.value[0]) * c.look * dt;
      pad.look[1] += c.value[1] * Math.abs(c.value[1]) * c.look * dt;
    });
    if (pad.active) lookRequest = requestAnimationFrame(lookFrame);
    else lookAt = 0;
  }
  // Soltar tudo quando a pagina perde o foco ou some: sem isso um dedo "preso" seguia andando ao voltar.
  function releaseTouch() {
    if (!touchControls.length) return;
    touchControls.forEach(function (c) { c.release(); });
    updatePad();
  }
  function stopTouch() {
    clearTouch();
    pad.active = false;
    el("touch").hidden = true;
    syncTouchToggle();
  }
  function syncTouchToggle() {
    var b = el("touch-toggle");
    b.hidden = activeTouchLayout === null || failed;
    b.title = pad.active ? "Controles: ligados" : "Controles: desligados";
    b.setAttribute("aria-label", b.title);
    b.setAttribute("aria-pressed", String(pad.active));
  }
  el("touch-toggle").addEventListener("click", function () {
    if (pad.active) stopTouch();
    else if (activeTouchLayout !== null && !failed) buildTouch(activeTouchLayout);
    el("canvas").focus();
  });
  window.addEventListener("blur", releaseTouch);
  window.addEventListener("pagehide", releaseTouch);
  window.addEventListener("orientationchange", releaseTouch);
  document.addEventListener("visibilitychange", function () { if (document.hidden) releaseTouch(); });

  // Audio: com a pagina escondida (app em segundo plano, outra aba) o jogo para, mas o Web Audio seguia
  // tocando a musica. Suspende o contexto ao esconder e retoma ao voltar (so o que esta pagina suspendeu).
  // Module.rangeAudio e a saida AudioWorklet (plugins/webaudio); Module.SDL2 e o fallback ScriptProcessor.
  var audioHeld = false;
  function syncAudio() {
    var M = window.Module, ctx = M && ((M.rangeAudio && M.rangeAudio.ctx) || (M.SDL2 && M.SDL2.audioContext));
    if (!ctx) return;
    if (!ctx.rangeWatched) {
      ctx.rangeWatched = true;
      // O SDL chama resume() sozinho enquanto espera o primeiro gesto; escondido, volta a suspender.
      ctx.addEventListener("statechange", function () { if ((document.hidden || appHidden) && audioHeld) syncAudio(); });
    }
    if (document.hidden || appHidden) {
      if (ctx.state === "running") {
        audioHeld = true;
        ctx.suspend();
        log("[event] audio suspenso (pagina escondida)");
      }
    } else if (audioHeld) {
      audioHeld = false;
      ctx.resume();
      log("[event] audio retomado");
    }
  }
  document.addEventListener("visibilitychange", syncAudio);
  // O app Android (WebView) nem sempre dispara visibilitychange no onPause; ele avisa por aqui.
  var appHidden = false;
  window.rangeAppHidden = function (hidden) { appHidden = !!hidden; syncAudio(); };

  // Microfone (plugins/webaudio/WebMicrophone.cpp, Module.rangeMic): pendente por mais de 1 s pede um
  // toque (o AudioContext so roda depois de um gesto); negado explica onde liberar. ?micnote=0 desliga.
  if (MICROPHONE && !/[?&]micnote=0/.test(location.search)) {
    var micSince = 0;
    setInterval(function () {
      var M = window.Module && window.Module.rangeMic, note = el("mic-note"), text = "";
      if (M && !M.closed) {
        var ctx = window.Module.rangeAudio && window.Module.rangeAudio.ctx;
        var pending = M.state === 1 || (M.state === 2 && ctx && ctx.state !== "running");
        if (pending) {
          micSince = micSince || Date.now();
          if (Date.now() - micSince > 1000) text = "\\uD83C\\uDFA4 Toque para ativar o microfone";
        }
        else micSince = 0;
        if (M.state === 3) text = "Microfone bloqueado: libere nas configura\\u00e7\\u00f5es";
      } else micSince = 0;
      if (note.textContent !== text) note.textContent = text;
      note.hidden = !text;
    }, 250);
  }

  el("fs").addEventListener("click", toggleFullscreen);
  document.addEventListener("fullscreenchange", onFullscreenChange);
  document.addEventListener("webkitfullscreenchange", onFullscreenChange);
  window.addEventListener("resize", fitCanvas);
  if (inAndroidApp) fitCanvas();

  // Alguns avisos da emulacao GL saem direto por console.error (antes do printErr).
  var _consoleError = console.error.bind(console);
  console.error = function () {
    var t = arguments.length ? String(arguments[0]) : "";
    if (/using emscripten GL (immediate mode )?emulation/.test(t)) console.warn.apply(console, arguments);
    else _consoleError.apply(null, arguments);
  };

  window.Module = {
    canvas: el("canvas"),
    arguments: __PLAYER_ARGS__.concat([GAME]),
    rangeMotion: motion,
    rangePad: pad,
    print: function (t) { log("[out] " + t); console.log(t); },
    printErr: function (t) {
      log("[err] " + t);
      // Avisos conhecidos e inofensivos da emulacao GL legada do emscripten.
      if (/using emscripten GL (immediate mode )?emulation/.test(t)) console.warn(t); else console.error(t);
    },
    onAbort: function (w) {
      if (pf) pf.runtimeAborted = String(w);
      fail("O runtime foi interrompido: " + w);
    },
    setStatus: function (t) {
      if (failed) return;
      var m = /(.+) \\((\\d+(?:\\.\\d+)?)\\/(\\d+)\\)/.exec(t);
      if (m) { el("progress").value = 100 * m[2] / m[3]; el("status").textContent = "Baixando dados do jogo..."; }
      else if (t) el("status").textContent = t;
    },
    preRun: [function () {
      if (report && window.ENV) {
        try { Module.FS.mkdirTree(REPORT_DIR); } catch (e) {}
        ENV.GAME_TRACE = REPORT_DIR;
        ENV.GAME_TRACE_MODULES = "load,usage,frames,work,scripts,runtime";
        ENV.RANGE_SHADER_LOG = REPORT_DIR + "/shaders.txt";
      }
      Module.addRunDependency("game-files");
      var jobs = [fetchInto("game/" + GAME, GAME)];
      EXTRAS.forEach(function (n) {
        jobs.push(fetchInto("game/" + n.split("/").map(encodeURIComponent).join("/"), n));
      });
      Promise.all(jobs).then(function () {
        Module.removeRunDependency("game-files");
      }).catch(function (e) { fail("Falha ao baixar arquivos do jogo: " + e.message); });
    }],
    // Quit Game do jogo: no APK fecha a Activity; no navegador a pagina nao pode se fechar, entao avisa.
    onRangeQuit: function () {
      log("[event] jogo encerrado (Quit Game)");
      sendReport();
      if (window.RangeAndroid && window.RangeAndroid.exit) { window.RangeAndroid.exit(); return; }
      el("progress").hidden = true;
      el("play").hidden = true;
      el("vr").hidden = true;
      el("reload").hidden = false;
      el("status").textContent = "Jogo encerrado.";
      el("overlay").hidden = false;
      stopTouch();
      // O runtime parou, mas o Web Audio seguia tocando o ultimo som (ex.: chuva em loop).
      var M = window.Module, ctx = M && ((M.rangeAudio && M.rangeAudio.ctx) || (M.SDL2 && M.SDL2.audioContext));
      if (ctx && ctx.state !== "closed") ctx.close().catch(function () {});
    },
    onRuntimeInitialized: function () {
      if (pf) pf.runtimeInitialized = true;
      log("[event] runtime inicializado");
      markReady();
    }
  };

  window.addEventListener("error", function (ev) { fail("Erro: " + ev.message); });
  window.addEventListener("unhandledrejection", function (ev) {
    var msg = ev.reason && ev.reason.message ? ev.reason.message : String(ev.reason);
    // Pedido de pointer lock recusado (Esc recente, iframe, navegador sem suporte): o jogo segue sem trava.
    if (/pointer ?lock|exited the lock/i.test(msg)) { ev.preventDefault(); console.warn("[web] pointer lock recusado: " + msg); return; }
    fail("Erro: " + msg);
  });

  // O jogo so comeca a ser mostrado apos um clique: libera foco de teclado e permite audio (politica de autoplay).
  var script = document.createElement("script");
  script.src = "RangeRuntime.js?v=" + encodeURIComponent(VERSION);
  script.onerror = function () { fail("RangeRuntime.js nao foi encontrado no servidor."); };
  // Liberar o botao so quando o runtime terminou de inicializar (onRuntimeInitialized): com rede lenta o
  // script carrega antes do .data/.wasm e o botao ficava ativo cedo demais (achado no GitHub Pages).
  function markReady() {
    if (failed || ready) return;
    ready = true;
    el("progress").hidden = true;
    el("status").textContent = "Pronto.";
    el("play").disabled = false;
    // Visor so faz sentido em aparelho de toque (ou com ?vr=1).
    if (CARDBOARD || /[?&]vr=1/.test(location.search) || (window.matchMedia && matchMedia("(pointer: coarse)").matches)) {
      el("vr").hidden = false;
      el("vr").disabled = false;
    }
  }
  el("play").addEventListener("click", tryStart);
  el("vr").addEventListener("click", enterVR);
  el("reload").addEventListener("click", function () { location.reload(); });
  // Contexto WebGL perdido (GPU reiniciada, celular sem memoria): o runtime nao recria os objetos de GPU, entao
  // o jogo morria em silencio (canvas com rosto triste, audio tocando). Avisa e oferece recarregar.
  el("canvas").addEventListener("webglcontextlost", function () {
    if (!started) return;
    log("[event] contexto WebGL perdido");
    el("progress").hidden = true;
    el("play").hidden = true;
    el("vr").hidden = true;
    el("reload").hidden = false;
    el("status").textContent = "A tela do jogo foi perdida (GPU reiniciada). Recarregue para continuar.";
    el("overlay").hidden = false;
    stopTouch();
    // suspend, nao close: o runtime segue vivo e o audio dele quebrava com "AudioContext is closed".
    var M = window.Module, ctx = M && ((M.rangeAudio && M.rangeAudio.ctx) || (M.SDL2 && M.SDL2.audioContext));
    if (ctx && ctx.state === "running") ctx.suspend().catch(function () {});
  }, false);

  // Pre-voo: eventos estruturados do runtime tem precedencia; o parser de console
  // permanece apenas para binarios antigos e caminhos que ainda nao emitem eventos.
  var preflight = /[?&]preflight=1/.test(location.search);
  var pf = { shaders: [], python: [], diagnostics: [], contextLost: false, runtimeInitialized: false,
             runtimeAborted: "", failure: "" };
  var pfOpenShader = null, pfPyOpen = false, pfSeen = {}, pfStructuredShader = false;
  var pfStructuredPyKinds = {};
  function pfAddPy(rec) {
    // O mesmo erro se repete a cada frame do controller; um registro por causa basta.
    // Heuristica de console nao duplica um erro que ja chegou como evento estruturado.
    if (!rec.structured && pfStructuredPyKinds[rec.kind]) return;
    var key = rec.kind + "|" + (rec.module || "") + "|" + (rec.file || "") + "|" + (rec.origin || "") + "|" + rec.text;
    if (!pfSeen[key]) { pfSeen[key] = true; pf.python.push(rec); }
  }
  function pfAddShader(rec) {
    var key = rec.operation + "|" + rec.stage + "|" + (rec.material || "") + "|" + rec.log;
    if (!pfSeen[key]) { pfSeen[key] = true; pf.shaders.push(rec); }
  }
  function pfDiagnostic(rec) {
    if (!rec || rec.version !== 1 || typeof rec.category !== "string") return;
    pf.diagnostics.push(rec);
    if (rec.category === "shader" && rec.severity === "error") {
      pfStructuredShader = true;
      pfAddShader({ material: rec.origin || "", stage: rec.stage || "", operation: rec.operation || "",
                    log: rec.log || "", structured: true });
    }
    else if (rec.category === "python" && rec.severity === "error") {
      var kind = rec.exception_type || "Exception";
      pfStructuredPyKinds[kind] = true;
      var mod = "";
      var mm = /(?:ModuleNotFoundError|ImportError).*?['"]([\\w.]+)['"]/.exec(rec.message || "");
      if (mm) mod = mm[1];
      pfAddPy({ kind: kind, module: mod, file: "", text: rec.message || "", origin: rec.origin || "",
                context: rec.context || "", traceback: rec.traceback || "", structured: true });
    }
  }
  function pfLine(t) {
    t = t.replace(/\\x1b\\[[0-9;]*m/g, "");
    // O log do compilador GLSL chega em linhas soltas depois do cabecalho; outra linha fecha.
    if (pfOpenShader) {
      if (/^\\s*(ERROR|WARNING):/.test(t)) { pfOpenShader.log += "\\n" + t; return; }
      pfOpenShader = null;
    }
    var m = /(ModuleNotFoundError|ImportError)\\b.*?['"]([\\w.]+)['"]/.exec(t);
    if (m) { pfAddPy({ kind: m[1], module: m[2], file: "", text: t }); return; }
    m = /FileNotFoundError.*?['"]([^'"]+)['"]/.exec(t);
    if (m) { pfAddPy({ kind: "FileNotFoundError", file: m[1], text: t }); return; }
    if (/Traceback \\(most recent/.test(t) || /Python\\W*.*script error/i.test(t)) { pfPyOpen = true; return; }
    if (pfPyOpen) {
      m = /^([\\w.]*(Error|Exception))\\b/.exec(t);
      if (m) { pfPyOpen = false; pfAddPy({ kind: m[1], text: t, file: "" }); return; }
    }
    if (!pfStructuredShader && /shader/i.test(t) && /\\b(fail(?:ed|ure)?|error|unable|cannot|invalid|unsuccessful)\\b/i.test(t)) {
      var rec = { material: "", stage: /vertex/i.test(t) ? "vertex" : /fragment/i.test(t) ? "fragment" : "?", log: t,
                  structured: false };
      pfAddShader(rec);
      pfOpenShader = rec;
    }
  }
  function pfProbeGL() {
    try {
      var c = document.createElement("canvas");
      var gl = c.getContext("webgl2");
      if (gl) return { version: 2, missing_extensions: [] };
      return { version: c.getContext("webgl") ? 1 : 0, missing_extensions: [],
               error: "WebGL 2 indisponivel" };
    } catch (e) { return { version: 0, missing_extensions: [], error: String(e) }; }
  }
  function hex(buf) {
    return Array.prototype.map.call(new Uint8Array(buf), function (b) { return ("0" + b.toString(16)).slice(-2); }).join("");
  }
  function pfFiles() {
    return fetch("manifest.json?v=" + encodeURIComponent(VERSION), { cache: "no-store" })
      .then(function (r) {
        if (!r.ok) throw new Error("HTTP " + r.status);
        return r.json();
      }).then(function (man) {
        if (!man || typeof man.files !== "object") throw new Error("manifesto sem lista de arquivos");
        return man;
      }).catch(function (e) {
        return { files: {}, preflight_manifest_error: String(e) };
      })
      .then(function (man) {
        if (man.preflight_manifest_error) {
          return [{ name: "manifest.json", status: null, mime: "", error: man.preflight_manifest_error }];
        }
        var names = Object.keys(man.files || {}).filter(function (n) {
          return n !== "manifest.json" && n !== "SHA256SUMS.txt";
        });
        return Promise.all(names.map(function (n) {
          var rec = { name: n, status: null, mime: "", error: "", expected_sha256: man.files[n].sha256 };
          return fetch(n.split("/").map(encodeURIComponent).join("/") + "?v=" + encodeURIComponent(VERSION), { cache: "no-store" }).then(function (r) {
            rec.status = r.status;
            rec.mime = (r.headers.get("content-type") || "").split(";")[0];
            return r.arrayBuffer();
          }).then(function (buf) {
            if (window.crypto && crypto.subtle) return crypto.subtle.digest("SHA-256", buf).then(function (d) { rec.sha256 = hex(d); });
          }).catch(function (e) { rec.error = String(e); }).then(function () { return rec; });
        }));
      });
  }
  function pfBuild(files) {
    return { schema: "range-web-preflight", schema_version: 2,
             cross_origin_isolated: !!window.crossOriginIsolated,
             webgl: pfProbeGL(), files: files, context_lost: pf.contextLost,
             runtime_initialized: pf.runtimeInitialized, runtime_aborted: pf.runtimeAborted,
             runtime_failure: pf.failure,
             diagnostics: pf.diagnostics, shader_errors: pf.shaders, python_errors: pf.python };
  }
  if (preflight) {
    document.body.classList.add("debug");
    var _print = Module.print, _printErr = Module.printErr;
    Module.print = function (t) { pfLine(String(t)); _print(t); };
    Module.printErr = function (t) { pfLine(String(t)); _printErr(t); };
    Module.onDiagnostic = pfDiagnostic;
    el("canvas").addEventListener("webglcontextlost", function () { pf.contextLost = true; }, false);
    var pfFilesCache = null;
    window.rangePreflight = function () {
      var p = pfFilesCache ? Promise.resolve(pfFilesCache) : pfFiles().then(function (f) { return (pfFilesCache = f); });
      return p.then(pfBuild);
    };
    var box = document.createElement("pre");
    box.id = "preflight";
    box.style.cssText = "position:fixed;top:0;right:0;max-width:45%;max-height:60%;overflow:auto;margin:0;" +
                        "background:rgba(0,0,0,.85);color:#8cf;font:11px monospace;padding:6px;z-index:9";
    document.body.appendChild(box);
    var pfRefresh = function () {
      window.rangePreflight().then(function (r) { box.textContent = JSON.stringify(r, null, 2); });
    };
    setInterval(pfRefresh, 2000);
    pfRefresh();
    // &post=1: o editor (range_web/preflight_run.py) espera o relatorio em POST /__preflight.
    if (/[?&]post=1/.test(location.search)) {
      var pfDelay = Number((/[?&]delay=(\\d+)/.exec(location.search) || [0, 12])[1]) * 1000;
      setTimeout(function () {
        window.rangePreflight().then(function (r) {
          return fetch("__preflight", { method: "POST", body: JSON.stringify(r) });
        });
      }, pfDelay);
    }
  }

  document.body.appendChild(script);
})();
</script>
</body>
</html>
"""


SERVE_PY = r'''#!/usr/bin/env python3
"""Servidor local para testar o pacote Web: python serve.py [porta] (0 = porta livre)"""
import functools
import http.server
import os
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
# Gerador do Performance Report (repo da engine); sem ele so os dados brutos ficam em reports/.
REPORT_TOOL = os.environ.get("RANGE_REPORT_TOOL") or __REPORT_TOOL__
if REPORT_TOOL and not os.path.isfile(REPORT_TOOL):
    REPORT_TOOL = None


class Handler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        ".wasm": "application/wasm",
        ".js": "text/javascript",
        ".data": "application/octet-stream",
        ".range": "application/octet-stream",
    }

    def end_headers(self):
        self.send_header("Cache-Control", "no-cache")
        super().end_headers()

    def do_POST(self):
        """?report=1: recebe o Performance Report do celular e gera reports/<id>/report.html."""
        if self.path.split("?")[0].rstrip("/").endswith("__report"):
            import json, re, subprocess
            data = json.loads(self.rfile.read(int(self.headers.get("Content-Length", 0))))
            folder = os.path.join(ROOT, "reports", re.sub(r"[^\w.-]", "_", data.get("id", "run")))
            os.makedirs(folder, exist_ok=True)
            for name, text in data.get("files", {}).items():
                if name in ("trace.jsonl", "shaders.txt", "objects.txt"):
                    with open(os.path.join(folder, name), "w", encoding="utf-8", newline="") as f:
                        f.write(text)
            with open(os.path.join(folder, "device.txt"), "w", encoding="utf-8") as f:
                f.write(data.get("ua", "") + "\n" + "GPU: " + data.get("gpu", "") + "\n")
            if REPORT_TOOL:
                subprocess.run([sys.executable, REPORT_TOOL, folder], capture_output=True)
            print("[report] " + folder, flush=True)
        self.send_response(204)
        self.end_headers()


port = int(sys.argv[1]) if len(sys.argv) > 1 else 8080  # 0 escolhe uma porta livre
handler = functools.partial(Handler, directory=ROOT)
server = http.server.ThreadingHTTPServer(("", port), handler)
print(f"Servindo em http://localhost:{server.server_address[1]}/  (Ctrl+C para parar)", flush=True)
server.serve_forever()
'''

HOSTING_MD = """# Hospedagem do pacote Web

Este pacote e estatico: basta servir a pasta por HTTP(S). Nao abra `index.html` por `file://`.

- Teste local: `python serve.py 8080` e abra http://localhost:8080/
- MIME: `.wasm` como `application/wasm` (senao o navegador recusa a compilacao em streaming).
- Compressao: habilite gzip/brotli para `.wasm`, `.js` e `.data` no servidor; reduz muito o download.
  Medido: `.wasm` 20,3 MiB -> 8,0 MiB, `.data` 24,8 MiB -> 8,4 MiB, `.js` 0,9 MiB -> 0,2 MiB (gzip nivel 6);
  o download total cai de ~46 MiB para ~17 MiB.
- Receitas: Netlify/Cloudflare Pages ja comprimem e servem `application/wasm` sozinhos. GitHub Pages tambem
  (gzip). itch.io: envie o zip (`--zip`) como projeto HTML, com `index.html` na raiz. nginx: `gzip on;
  gzip_types application/wasm application/javascript application/octet-stream;` e `types { application/wasm wasm; }`.
  Apache: `AddType application/wasm .wasm` e `AddOutputFilterByType DEFLATE application/wasm application/javascript application/octet-stream`.
- Conferir apos publicar: `curl -sI -H "Accept-Encoding: gzip" <url>/RangeRuntime.wasm` deve mostrar
  `content-type: application/wasm` e `content-encoding: gzip` (ou `br`).
- Cache: os arquivos sao referenciados com `?v=<versao>`; ao publicar uma versao nova, mude a versao
  (`--version`) para nao misturar arquivos antigos e novos.
- COOP/COEP: **nao sao necessarios**. Este runtime nao usa pthreads/SharedArrayBuffer.
- Requisito do navegador: WebGL 2 (Chrome/Edge/Firefox recentes em computador). Mobile nao validado.
- Save: usa IndexedDB do navegador, isolado por origem (dominio). Limpar dados do site apaga os saves.
- Diagnostico: adicione `?debug=1` na URL para ver o log do runtime na pagina.
- `manifest.json` lista hashes e avisos do pacote; `SHA256SUMS.txt` permite conferir a integridade.
"""


# Controle na tela personalizado (touch_layout.json, feito no editor visual). Unica fonte do formato: o editor
# carrega este arquivo para validar antes de gravar.
TOUCH_FILE_VERSION = 1
TOUCH_FILE_LIMIT = 64 * 1024
TOUCH_MAX_CONTROLS = 24
TOUCH_ANCHORS = ("bl", "br", "tl", "tr")
TOUCH_KEYS = tuple(n + "KEY" for n in (
    "RET SPACE PADASTER COMMA MINUS PERIOD ZERO ONE TWO THREE FOUR FIVE SIX SEVEN EIGHT NINE "
    "A B C D E F G H I J K L M N O P Q R S T U V W X Y Z CAPSLOCK LEFTCTRL LEFTALT RIGHTALT RIGHTCTRL RIGHTSHIFT "
    "LEFTSHIFT ESC TAB LINEFEED BACKSPACE DEL SEMICOLON QUOTE ACCENTGRAVE SLASH BACKSLASH EQUAL LEFTBRACKET "
    "RIGHTBRACKET LEFTARROW DOWNARROW RIGHTARROW UPARROW").split())
TOUCH_MOUSE = ("LEFTMOUSE", "MIDDLEMOUSE", "RIGHTMOUSE")


def _number(value, low, high, what):
    # not (low <= v <= high) tambem recusa NaN
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not low <= value <= high:
        raise ValueError(f"{what} must be a number from {low} to {high}")
    return value


def _one_of(value, options, what):
    # type() evita que true passe por 1
    if not any(type(value) is type(o) and value == o for o in options):
        raise ValueError(f"{what} is invalid: {value!r}")
    return value


def _touch_pos(control, what):
    pos = control.get("pos")
    if not isinstance(pos, list) or len(pos) != 2:
        raise ValueError(f"{what}: pos must be [x, y]")
    return [round(float(_number(v, -2, 20, f"{what}: pos")), 3) for v in pos]


def _touch_keys(control, what):
    keys = control["keys"]
    if not isinstance(keys, list) or len(keys) != 4:
        raise ValueError(f"{what}: keys must be [up, down, left, right]")
    return [_one_of(k, TOUCH_KEYS + TOUCH_MOUSE, f"{what}: key") for k in keys]


def _touch_control(c, what):
    if not isinstance(c, dict):
        raise ValueError(f"{what} must be an object")
    kind = _one_of(c.get("type"), ("stick", "dpad", "button", "tilt"), f"{what}: type")
    if kind == "tilt":
        return {"type": kind, "axis": _one_of(c.get("axis"), (0, 1, 2, 3), f"{what}: axis"),
                "full": _number(c.get("full", 0.5), 0.1, 1, f"{what}: full")}
    out = {"type": kind, "pos": _touch_pos(c, what)}
    if kind == "stick":
        out["side"] = _one_of(c.get("side"), ("left", "right"), f"{what}: side")
        if sum(name in c for name in ("axes", "keys", "look")) != 1:
            raise ValueError(f"{what}: a stick needs exactly one of axes, keys or look")
        if "axes" in c:
            axes = c["axes"]
            if axes not in ([0, 1], [2, 3]) or not all(type(a) is int for a in axes):
                raise ValueError(f"{what}: axes must be [0, 1] or [2, 3]")
            out["axes"] = list(axes)
        elif "keys" in c:
            out["keys"] = _touch_keys(c, what)
        else:
            out["look"] = _number(c["look"], 0.1, 5, f"{what}: look")
        return out
    out["anchor"] = _one_of(c.get("anchor"), TOUCH_ANCHORS, f"{what}: anchor")
    if kind == "dpad":
        if "keys" in c:
            out["keys"] = _touch_keys(c, what)
        return out
    if "size" in c:
        out["size"] = _one_of(c["size"], ("small", "wide"), f"{what}: size")
    if "label" in c:
        label = c["label"]
        if (not isinstance(label, str) or len(label) > 4
                or any(ord(ch) < 32 or 0xd800 <= ord(ch) < 0xe000 for ch in label)):
            raise ValueError(f"{what}: label must be up to 4 characters")
        out["label"] = label
    if sum(name in c for name in ("bit", "axis", "key")) != 1:
        raise ValueError(f"{what}: a button needs exactly one of bit, axis or key")
    if "bit" in c:
        out["bit"] = _one_of(c["bit"], tuple(range(15)), f"{what}: bit")
    elif "axis" in c:
        out["axis"] = _one_of(c["axis"], tuple(range(6)), f"{what}: axis")
        out["value"] = _one_of(c.get("value", 1), (-1, 1), f"{what}: value")
    else:
        out["key"] = _one_of(c["key"], TOUCH_KEYS + TOUCH_MOUSE, f"{what}: key")
    return out


def validate_touch_layout(data):
    """Devolve {"version", "controls"} so com os campos conhecidos; ValueError diz o que esta errado."""
    if not isinstance(data, dict) or type(data.get("version")) is not int or data["version"] != TOUCH_FILE_VERSION:
        raise ValueError(f'the file must be an object with "version": {TOUCH_FILE_VERSION}')
    controls = data.get("controls")
    if not isinstance(controls, list) or not 1 <= len(controls) <= TOUCH_MAX_CONTROLS:
        raise ValueError(f"controls must be a list with 1 to {TOUCH_MAX_CONTROLS} items")
    out = [_touch_control(c, f"control {i + 1}") for i, c in enumerate(controls)]
    sides = [c["side"] for c in out if c["type"] == "stick"]
    if len(sides) != len(set(sides)):
        raise ValueError("only one stick on each side")
    if sum(c["type"] == "tilt" for c in out) > 1:
        raise ValueError("only one tilt control")
    out.sort(key=lambda c: c["type"] != "stick")  # a zona do stick e grande: fica por baixo dos botoes
    return {"version": TOUCH_FILE_VERSION, "controls": out}


def parse_touch_layout(raw):
    """bytes de um touch_layout.json -> dicionario validado."""
    if len(raw) > TOUCH_FILE_LIMIT:
        raise ValueError("touch layout file is too large")
    try:
        data = json.loads(raw.decode("utf-8-sig"))
    except (UnicodeDecodeError, ValueError, RecursionError) as exc:
        raise ValueError(f"not a valid JSON file: {exc}")
    return validate_touch_layout(data)


def script_json(value):
    """JSON seguro dentro de <script>: um rotulo nao fecha o bloco."""
    bs = chr(92)
    return json.dumps(value).replace("<", bs + "u003c").replace(">", bs + "u003e").replace("&", bs + "u0026")


def accent_text(color):
    """Preto ou branco: o que tiver mais contraste (WCAG) sobre a cor do botao."""
    def linear(c):
        c = int(c, 16) / 255
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    lum = 0.2126 * linear(color[1:3]) + 0.7152 * linear(color[3:5]) + 0.0722 * linear(color[5:7])
    dark = 0.0056  # luminancia do #111
    return "#111" if (lum + 0.05) / (dark + 0.05) >= 1.05 / (lum + 0.05) else "#fff"


def splash_css(name, version):
    if not name:
        return ""
    return ('  #overlay { background: linear-gradient(rgba(0,0,0,.35), rgba(0,0,0,.75)), '
            'url("%s?v=%s") center / cover no-repeat, #111; text-shadow: 0 1px 4px #000; }\n'
            '  #overlay button { text-shadow: none; }\n' % (name, version))


def write_zip(pkg, archive):
    """ZIP para hospedagem (itch.io): index.html na raiz, sem os arquivos de servidor, com manifest.json e
    SHA256SUMS.txt proprios. A pasta do pacote nao muda. Imprime "ITCH <codigo> <valor>" por limite estourado."""
    manifest = json.loads((pkg / "manifest.json").read_text(encoding="utf-8"))
    for n in ZIP_SKIP:
        manifest["files"].pop(n, None)
    manifest_bytes = (json.dumps(manifest, indent=2) + "\n").encode("utf-8")
    sums = {rel: info["sha256"] for rel, info in manifest["files"].items()}
    sums["manifest.json"] = hashlib.sha256(manifest_bytes).hexdigest()
    sums_bytes = "".join(f"{sums[rel]}  {rel}\n" for rel in sorted(sums)).encode("utf-8")
    generated = {"manifest.json": manifest_bytes, "SHA256SUMS.txt": sums_bytes}

    sizes = {rel: info["bytes"] for rel, info in manifest["files"].items()}
    sizes.update((rel, len(data)) for rel, data in generated.items())
    archive.parent.mkdir(parents=True, exist_ok=True)
    partial = archive.with_name(archive.name + ".tmp")
    with zipfile.ZipFile(partial, "w", zipfile.ZIP_DEFLATED) as z:
        for rel in sorted(sizes):
            if rel in generated:
                z.writestr(rel, generated[rel])
            else:
                z.write(pkg / rel, rel)
    partial.replace(archive)

    for code, value, limit in (("files", len(sizes), ITCH_MAX_FILES),
                               ("total", sum(sizes.values()), ITCH_MAX_TOTAL),
                               ("file", max(sizes.values()), ITCH_MAX_FILE),
                               ("path", max(map(len, sizes)), ITCH_MAX_PATH)):
        if value > limit:
            print(f"ITCH {code} {value}")


def safe_name(name):
    """Nome aceito pelo FS virtual: tira acentos e troca espaco/caractere invalido por '_'."""
    ascii_name = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode("ascii")
    stem, dot, ext = re.sub(r"[^A-Za-z0-9._-]", "_", ascii_name).rpartition(".")
    if not dot:
        stem, ext = ext, ""
    if not stem.strip("._"):
        stem = "game"  # nome so com caracteres nao ASCII
    return stem + dot + ext


def extra_rel(path, root):
    """Caminho do extra no FS virtual: relativo a `root` se estiver dentro dele, senao o nome."""
    if root:
        try:
            return path.resolve().relative_to(root.resolve()).as_posix()
        except ValueError:
            pass
    return path.name


# Opcoes de depuracao que o player respeita via -g; o jogo publicado sai sem elas,
# mesmo que o .range tenha sido salvo com o overlay ligado.
EXPORT_HIDDEN_DEBUG = ("show_framerate", "show_profile", "show_properties", "show_render_queries")


def player_args(keep_debug):
    if keep_debug:
        return []
    args = []
    for name in EXPORT_HIDDEN_DEBUG:
        args += ["-g", name, "=", "0"]
    return args


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game", required=True, type=Path, help="arquivo .range do jogo")
    ap.add_argument("--extra", action="append", default=[], type=Path,
                    help="arquivo extra colocado ao lado do .range (ex.: modulo .py); repetivel")
    ap.add_argument("--extra-list", type=Path,
                    help="arquivo UTF-8 com um --extra por linha (jogos grandes estouram a linha de comando no Windows)")
    ap.add_argument("--extra-root", type=Path,
                    help="pasta base: extras dentro dela mantem o caminho relativo no FS virtual")
    ap.add_argument("--runtime-dir", type=Path, default=REPO_ROOT / "build-web" / "bin")
    ap.add_argument("--out-dir", type=Path, default=REPO_ROOT / "build-web" / "dist")
    ap.add_argument("--name", help="nome do pacote (padrao: nome do .range)")
    ap.add_argument("--title", help="titulo da pagina (padrao: nome)")
    ap.add_argument("--version", default="0.0.0")
    ap.add_argument("--width", type=int, default=960)
    ap.add_argument("--height", type=int, default=540)
    ap.add_argument("--perf", action="store_true",
                    help="inclui frame-time-perf.js (ativo so com ?perf=1 na URL)")
    ap.add_argument("--zip", action="store_true",
                    help="tambem gera <name>-<version>-web.zip (index.html na raiz, pronto para o itch.io)")
    ap.add_argument("--zip-out", type=Path, help="caminho do ZIP (implica --zip)")
    ap.add_argument("--splash", type=Path, help="imagem de fundo da tela de carregamento (png, jpg, webp, gif)")
    ap.add_argument("--accent", default=DEFAULT_ACCENT, help="cor do botao Jogar, #rrggbb")
    ap.add_argument("--touch-layout", choices=["none", "stick", "dpad", "twin", "wasd", "arrows", "fps", "race"],
                    default="stick",
                    help="controle na tela em aparelhos de toque: stick/dpad/twin viram gamepad 0; wasd/arrows "
                         "apertam teclas; fps = WASD, stick direito move o mouse, pulo e clique "
                         "(padrao: stick + botoes A/B)")
    ap.add_argument("--touch-stick", choices=["dynamic", "fixed"], default="dynamic",
                    help="stick dinamico (nasce onde o dedo toca) ou fixo")
    ap.add_argument("--touch-file", type=Path,
                    help="controle personalizado (touch_layout.json); substitui --touch-layout")
    ap.add_argument("--debug-overlays", action="store_true",
                    help="mantem framerate/profile, propriedades de debug e render queries como estao no .range "
                         "(padrao: desligados no jogo exportado)")
    ap.add_argument("--cardboard", action="store_true",
                    help="preset VR Cardboard: sem controle na tela (o toque vira gatilho), botao 'Entrar em VR' "
                         "sempre visivel; o APK gerado deste pacote sai em paisagem")
    ap.add_argument("--microphone", action="store_true",
                    help="o jogo usa o microfone: aviso de permissao na pagina e RECORD_AUDIO no APK gerado")
    args = ap.parse_args()
    if args.extra_list:
        lines = args.extra_list.read_text(encoding="utf-8").splitlines()
        args.extra += [Path(line) for line in lines if line.strip()]
    if args.cardboard:
        args.touch_layout = "none"

    game_name = safe_name(args.game.name)
    if game_name != args.game.name:
        print(f"Nome do jogo ajustado para o FS virtual: {game_name}")
    name = args.name or safe_name(args.game.stem)
    if not NAME_RE.match(name):
        die("--name so pode ter letras, numeros, ponto, sublinhado ou hifen")
    if not NAME_RE.match(args.version):
        die("--version so pode ter letras, numeros, ponto, sublinhado ou hifen")
    if not NAME_RE.match(game_name) or game_name.startswith("."):
        die(f"nome do arquivo do jogo invalido para o FS virtual: {args.game.name}")
    for x in args.extra:
        if not x.is_file():
            die(f"arquivo extra nao encontrado: {x}")
        rel = extra_rel(x, args.extra_root)
        if not all(EXTRA_PART_RE.match(part) and part.strip() == part and part not in (".", "..") for part in rel.split("/")):
            die(f"nome de arquivo extra invalido: {rel}")
    names = [game_name] + [extra_rel(x, args.extra_root) for x in args.extra]
    if len(set(names)) != len(names):
        die("nomes duplicados entre jogo e extras (colidiriam no FS virtual)")

    if not COLOR_RE.match(args.accent):
        die("--accent precisa ser #rrggbb")
    splash_name = ""
    if args.splash:
        if args.splash.suffix.lower() not in SPLASH_EXTS:
            die(f"--splash precisa ser {', '.join(SPLASH_EXTS)}")
        if not args.splash.is_file():
            die(f"imagem de carregamento nao encontrada: {args.splash}")
        splash_name = "splash" + args.splash.suffix.lower()

    touch = {"layout": args.touch_layout, "stick": args.touch_stick}
    controls = None
    if args.touch_file and not args.cardboard:
        if not args.touch_file.is_file():
            die(f"controle personalizado nao encontrado: {args.touch_file}")
        try:
            controls = parse_touch_layout(args.touch_file.read_bytes())["controls"]
        except ValueError as exc:
            die(f"{args.touch_file.name}: {exc}")
        touch["layout"] = "custom"

    check_game(args.game)
    check_runtime(args.runtime_dir)
    warnings = runtime_warnings(args.runtime_dir)

    pkg = args.out_dir / name
    tmp = args.out_dir / f".{name}.tmp"
    if tmp.exists():
        shutil.rmtree(tmp)
    (tmp / "game").mkdir(parents=True)

    for n in RUNTIME_FILES:
        shutil.copy2(args.runtime_dir / n, tmp / n)
    if args.perf:
        shutil.copy2(Path(__file__).with_name(PERF_FILE), tmp / PERF_FILE)
    shutil.copy2(args.game, tmp / "game" / game_name)
    for x in args.extra:
        dst = tmp / "game" / extra_rel(x, args.extra_root)
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(x, dst)
    if splash_name:
        shutil.copy2(args.splash, tmp / splash_name)

    title = args.title or name
    html = (INDEX_TEMPLATE
            .replace("__ACCENT__", args.accent)
            .replace("__ACCENT_TEXT__", accent_text(args.accent))
            .replace("__SPLASH_CSS__", splash_css(splash_name, args.version))
            .replace("__GAME__", game_name)
            .replace("__EXTRAS__", json.dumps([extra_rel(x, args.extra_root) for x in args.extra]))
            .replace("__PERF_SCRIPT__", '<script src="%s"></script>' % PERF_FILE if args.perf else "")
            .replace("__VERSION__", args.version)
            .replace("__CARDBOARD__", "true" if args.cardboard else "false")
            .replace("__MICROPHONE__", "true" if args.microphone else "false")
            .replace("__PLAYER_ARGS__", json.dumps(player_args(args.debug_overlays)))
            .replace("__TOUCH__", script_json(dict(touch, layout=controls) if controls else touch))
            .replace("__WIDTH__", str(args.width))
            .replace("__HEIGHT__", str(args.height))
            # Por ultimo: um titulo com "__GAME__" nao pode ser trocado de novo.
            .replace("__TITLE__", html_lib.escape(title, quote=False)))
    (tmp / "index.html").write_text(html, encoding="utf-8", newline="\n")
    report_tool = REPO_ROOT / "source" / "release" / "scripts" / "modules" / "anastacio_perf_report.py"
    (tmp / "serve.py").write_text(SERVE_PY.replace("__REPORT_TOOL__", repr(str(report_tool))),
                                  encoding="utf-8", newline="\n")
    (tmp / "HOSTING.md").write_text(HOSTING_MD, encoding="utf-8", newline="\n")

    files = {}
    for p in sorted(tmp.rglob("*")):
        if p.is_file():
            files[p.relative_to(tmp).as_posix()] = {"bytes": p.stat().st_size, "sha256": sha256(p)}

    manifest = {
        "schema_version": SCHEMA_VERSION,
        "name": name,
        "title": title,
        "version": args.version,
        "created_utc": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
        "entry_game": f"game/{game_name}",
        "requirements": {"webgl": 2, "threads": False, "cross_origin_isolation": False},
        "touch_controls": dict(touch, controls=controls) if controls else touch,
        "cardboard": args.cardboard,
        "microphone": args.microphone,
        "runtime": {n: files[n] for n in RUNTIME_FILES},
        "files": files,
        "warnings": warnings,
    }
    (tmp / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8", newline="\n")

    lines = [f"{sha256(p)}  {p.relative_to(tmp).as_posix()}" for p in sorted(tmp.rglob("*")) if p.is_file()]
    (tmp / "SHA256SUMS.txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")

    # Substituicao controlada: so troca o pacote anterior depois do novo estar completo.
    if pkg.exists():
        shutil.rmtree(pkg)
    tmp.rename(pkg)

    print(f"Pacote criado: {pkg}")
    total = sum(f["bytes"] for f in files.values())
    print(f"Tamanho total: {total / (1 << 20):.1f} MiB em {len(files)} arquivos")
    for w in warnings:
        print(f"AVISO: {w}")

    if args.zip or args.zip_out:
        archive = args.zip_out or args.out_dir / f"{name}-{args.version}-web.zip"
        write_zip(pkg, archive)
        archive.with_name(archive.name + ".sha256").write_text(
            f"{sha256(archive)}  {archive.name}\n", encoding="utf-8", newline="\n")
        print(f"ZIP: {archive}")


if __name__ == "__main__":
    main()
