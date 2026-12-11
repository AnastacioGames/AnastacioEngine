#!/bin/bash
# Testes dos recursos novos no pacote Linux extraído (complementa o testar-release.sh).
#   xvfb-run -a bash tools/linux/testar-recursos.sh <pasta do pacote extraido> <pasta de saida>
# Roda com Xvfb/Mesa no CI (.github/workflows/linux-release.yml) ou num desktop. As capturas de tela do jogo
# ficam na pasta de saída; com Mesa por software elas pegam erro de shader e tela preta, não desempenho.
set -uo pipefail
root="$(cd "${1:?pasta do pacote}" && pwd)"
mkdir -p "${2:?pasta de saida}"; out="$(cd "$2" && pwd)"
mkdir -p "$out/gi" "$out/ktx2" "$out/dds"
repo="$(cd "$(dirname "$0")/../.." && pwd)"
cenas="$repo/tools/debug/cenas"
editor="$root/AnastacioEngine"
runtime="$root/AnastacioRuntime"
log="$out/resultado-recursos.txt"
: > "$log"
failed=0
ok()   { echo "OK    $*" | tee -a "$log"; }
fail() { echo "FALHA $*" | tee -a "$log"; failed=1; }
erros='Traceback|compile error|GPUShader:.*(error|fail)|Segmentation fault'

run() {  # nome, comando...
    local name="$1"; shift
    if (cd "$out" && timeout 600 "$@") > "$out/$name.log" 2>&1 && ! grep -qE 'Traceback' "$out/$name.log"; then
        ok "$name"
    else
        fail "$name (ver $name.log)"; tail -25 "$out/$name.log"
    fi
}
bg=("$editor" -b --factory-startup --python-exit-code 1)

jogo() {  # nome, arquivo .range: roda 25 s com janela, captura a tela e procura erro de shader
    local name="$1" file="$2"
    [ -f "$file" ] || { fail "$name: cena não criada"; return; }
    "$runtime" "$file" > "$out/$name.log" 2>&1 &
    local pid=$!
    sleep 25
    command -v import >/dev/null && import -window root "$out/$name.png" 2>/dev/null
    if kill -0 "$pid" 2>/dev/null; then
        kill "$pid"; wait "$pid" 2>/dev/null
        if grep -qE "$erros" "$out/$name.log"; then fail "$name: erro no log"; grep -E "$erros" "$out/$name.log" | head
        else ok "$name rodou 25 s sem erro no log"; fi
    else
        wait "$pid"; fail "$name: o player fechou sozinho (código $?)"; tail -25 "$out/$name.log"
    fi
}

# PBR e Classic juntos, lightmap, atlas e GI em cena Classic
run pbr_cena "${bg[@]}" --python "$cenas/criar_cena_pbr_misto.py" -- "$out/pbr_misto.range"
run pbr_seletor "$editor" -b "$out/pbr_misto.range" --python-exit-code 1 \
    --python "$cenas/testar_pbr_por_material.py" -- "$out/pbr_seletor.range"
run lightmap_misto "${bg[@]}" --python "$cenas/testar_lightmap_misto.py" -- "$out/lightmap.range"
run atlas_convertido "${bg[@]}" --python "$cenas/testar_atlas_convertido.py"
run gi_cena "${bg[@]}" --python "$cenas/criar_cena_gi_misto.py" -- "$out/gi"
run retro_cena "${bg[@]}" --python "$cenas/criar_cena_retrorreflexao.py" -- "$out/retro.range"
jogo jogo_pbr "$out/pbr_misto.range"
jogo jogo_lightmap "$out/lightmap.range"
jogo jogo_ssgi "$out/gi/gi_ssgi.range"
jogo jogo_probe "$out/gi/gi_probe.range"
jogo jogo_retro "$out/retro.range"

# KTX2 e DDS (pendente no roadmap para o Linux)
run ktx2_escrever "${bg[@]}" --python "$cenas/testar_ktx2_marca.py" -- write "$out/ktx2"
run ktx2_ler "${bg[@]}" --python "$cenas/testar_ktx2_marca.py" -- check "$out/ktx2"
run dds "${bg[@]}" --python "$cenas/criar_cena_dds.py" -- "$out/dds"

# Export Web do pacote
run web_cena "${bg[@]}" --python "$repo/tools/linux/release_smoke_scene.py" -- "$out/web.range" "$out/web.txt"
run web_export "$editor" -b "$out/web.range" --python-exit-code 1 --python "$repo/tools/web/validate-web.py" -- \
    --export --out-dir "$out/web-pacote"

# Export to Desktop: exporta um projeto e roda o jogo exportado
proj="$out/projeto"; mkdir -p "$proj/data"
run desktop_cena "${bg[@]}" --python "$repo/tools/linux/release_smoke_scene.py" -- "$proj/data/jogo.range" "$out/desktop.txt"
run desktop_export "$editor" -b "$proj/data/jogo.range" --python-exit-code 1 --python "$repo/tools/linux/export_desktop_test.py"
rm -f "$out/desktop.txt"
jogo_dir="$(find "$proj/release" -mindepth 1 -maxdepth 1 -type d -name '*Linux64*' 2>/dev/null | head -n1)"
if [ -n "$jogo_dir" ]; then
    find "$jogo_dir" -maxdepth 3 | head -40 > "$out/desktop-arquivos.txt"
    exe="$(find "$jogo_dir" -maxdepth 1 -type f -perm -u+x | head -n1)"
    if [ -n "$exe" ]; then
        (cd "$jogo_dir" && timeout 90 "$exe") > "$out/desktop_jogo.log" 2>&1
        grep -q '^ok ' "$out/desktop.txt" 2>/dev/null && ok "jogo exportado rodou e fechou sozinho" \
            || { fail "jogo exportado (ver desktop_jogo.log)"; tail -25 "$out/desktop_jogo.log"; }
    else
        fail "Export to Desktop sem executável na pasta do jogo"; cat "$out/desktop-arquivos.txt"
    fi
else
    fail "Export to Desktop não gerou pasta Linux64"
fi

echo "---" | tee -a "$log"
cat "$log"
exit $failed
