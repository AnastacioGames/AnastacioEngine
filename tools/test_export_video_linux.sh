#!/usr/bin/env bash
# Teste da exportacao de video no Linux: 8 bits, 10 bits (libx264 10 bits) e 10 bits com grao.
# Uso:  bash tools/test_export_video_linux.sh [caminho/do/AnastacioEngine] [pasta_de_saida]
# Sem argumentos procura o editor em build-linux-editor/bin e build/bin. Precisa de ffprobe para conferir o
# formato de pixel e a contagem de quadros (sem ele, so confere que os arquivos foram criados).
# Sai com 0 se tudo passou, 1 se algo falhou, 2 se nao achou o motor.
set -u
RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOTOR="${1:-}"
if [ -z "$MOTOR" ]; then
    for c in "$RAIZ/build-linux-editor/bin/AnastacioEngine" "$RAIZ/build/bin/AnastacioEngine"; do
        [ -x "$c" ] && MOTOR="$c" && break
    done
fi
if [ -z "$MOTOR" ] || [ ! -x "$MOTOR" ]; then
    echo "[TESTE] motor nao encontrado. Compile (docs/linux-build.md) ou passe o caminho como 1o argumento." >&2
    exit 2
fi
SAIDA="${2:-$(mktemp -d -t age_export_test_XXXXXX)}"
command -v ffprobe >/dev/null || echo "[TESTE] aviso: ffprobe nao encontrado (sudo apt install ffmpeg para a conferencia completa)"
echo "[TESTE] motor: $MOTOR"
"$MOTOR" -b -P "$RAIZ/tools/test_export_video.py" -- "$SAIDA" 2>&1 | grep -a "\[TESTE\]\|Traceback\|Error"
exit "${PIPESTATUS[0]}"
