#!/usr/bin/env bash
# Gera a cena do guia multiplayer e roda host + cliente (127.0.0.1) em background, cada um com TEMP e pasta proprios.
# Uso (Git Bash no Windows, ou Linux): tools/debug/cenas/docs_guias/rodar_guia_multiplayer.sh <pasta de saida>
# Linux: sem tela, rode sob xvfb-run -a. ANASTACIO_BIN aponta a pasta dos binarios.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
OUT="$1"
PORT="${GUIA_NET_PORT:-$((20000 + RANDOM % 20000))}"
mkdir -p "$OUT/gen" "$OUT/host" "$OUT/client"
OUT="$(cd "$OUT" && pwd)"
if [ "${OS:-}" = "Windows_NT" ]; then BIN="${ANASTACIO_BIN:-$ROOT/build/bin}"; EXE=.exe
else BIN="${ANASTACIO_BIN:-$ROOT/build-linux-editor/bin}"; EXE=; fi
"$BIN/AnastacioEngine$EXE" -b --factory-startup --python "$HERE/criar_cena_guia_multiplayer.py" -- "$OUT/gen" > "$OUT/gen.log" 2>&1
grep -q "GUIA salvo" "$OUT/gen.log" || { echo "falhou gerar (veja $OUT/gen.log)"; exit 1; }
for r in host client; do cp "$OUT"/gen/*.range "$OUT"/gen/*.py "$OUT/$r/"; done
cd "$BIN" || exit 1
export RANGE_LOG_FILE=1
TEMP="$OUT/host" TMP="$OUT/host" TMPDIR="$OUT/host" GUIA_NET_ROLE=host GUIA_NET_PORT=$PORT timeout 60 ./AnastacioRuntime$EXE -w 320 240 "$OUT/host/guia_multiplayer.range" > "$OUT/host/stdout.txt" 2>&1 &
sleep 1
TEMP="$OUT/client" TMP="$OUT/client" TMPDIR="$OUT/client" GUIA_NET_ROLE=client GUIA_NET_PORT=$PORT timeout 60 ./AnastacioRuntime$EXE -w 320 240 "$OUT/client/guia_multiplayer.range" > "$OUT/client/stdout.txt" 2>&1 &
wait
for r in host client; do echo "== $r"; cat "$OUT/$r/guia_multiplayer_$r.txt"; grep -A8 Traceback "$OUT/$r/range_runtime.log.txt"; done
