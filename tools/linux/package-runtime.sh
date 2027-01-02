#!/usr/bin/env bash
# Empacota uma instalacao ja validada do AnastacioRuntime para Linux x86_64.

set -euo pipefail

if [ "$(uname -s)" != "Linux" ]; then
  printf 'Este script deve ser executado em Linux.\n' >&2
  exit 2
fi

if [ "$#" -ne 1 ]; then
  printf 'Uso: %s <versao>\n' "$0" >&2
  exit 2
fi

version="$1"
case "$version" in
  *[!A-Za-z0-9._-]*|'')
    printf 'A versao deve conter apenas letras, numeros, ponto, sublinhado ou hifen.\n' >&2
    exit 2
    ;;
esac

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
runtime_dir="${BIN_DIR:-$repo_root/build-linux/bin}"   # BIN_DIR=build-linux-editor/bin para o editor
extra_dir="${EXTRA_BIN_DIR:-}"                          # o outro dir (editor OU runtime) para empacotar os dois juntos
dist_dir="$repo_root/build-linux/dist"
package_name="AnastacioEngine-${version}-linux-x86_64"
staging_dir="$dist_dir/$package_name"
archive="$dist_dir/$package_name.tar.xz"

if [ ! -x "$runtime_dir/AnastacioRuntime" ] && [ ! -x "$runtime_dir/AnastacioEngine" ]; then
	printf 'AnastacioRuntime/AnastacioEngine nao encontrado em %s. Execute cmake --install primeiro.\n' "$runtime_dir" >&2
  exit 1
fi

if [ -n "$extra_dir" ] && [ ! -x "$extra_dir/AnastacioRuntime" ] && [ ! -x "$extra_dir/AnastacioEngine" ]; then
	printf 'EXTRA_BIN_DIR=%s nao tem AnastacioRuntime nem AnastacioEngine. Confira o cmake --install desse preset.\n' "$extra_dir" >&2
  exit 1
fi

if [ ! -f "$repo_root/source/COPYING" ]; then
  printf 'Arquivo de licenca ausente: %s\n' "$repo_root/source/COPYING" >&2
  exit 1
fi

rm -rf "$staging_dir"
mkdir -p "$staging_dir"
cp -a "$runtime_dir/." "$staging_dir/"
if [ -n "$extra_dir" ]; then
  # -n (no-clobber): so adiciona o que falta (o outro executavel e seus arquivos exclusivos),
  # sem sobrescrever nada que ja veio do runtime_dir principal.
  cp -an "$extra_dir/." "$staging_dir/"
fi
# cmake --install does not remove an old output after OUTPUT_NAME changes. Do
# not let stale pre-rename binaries accidentally become part of a new release.
rm -f "$staging_dir/RangeEngine" "$staging_dir/RangeRuntime"
cp "$repo_root/source/COPYING" "$staging_dir/COPYING"
# Icone e atalho do menu/dock. O PNG e o mesmo cubo dourado que o recurso do
# executavel Windows e o icone de janela X11; o executavel ELF nao o embute.
cp "$repo_root/source/release/windows/icons/anastacio-engine-cube-splash-v2.png" \
	"$repo_root/source/release/linux/install-desktop.sh" "$staging_dir/"
cp "$repo_root/source/release/linux/RangeEngine.desktop" "$staging_dir/AnastacioEngine.desktop"
# Ferramentas de build (geradores de codigo) e estado local do ImGui nao vao para o usuario.
rm -f "$staging_dir/datatoc" "$staging_dir/datatoc_icon" "$staging_dir/makesdna" "$staging_dir/makesrna" \
  "$staging_dir/msgfmt" "$staging_dir/imgui.ini" "$staging_dir/\\imgui.ini"
# Addon nao usado (so um .rar), nao entra no pacote.
rm -f "$staging_dir"/[0-9].[0-9]*/scripts/addons/Range_Components_Label.rar
# web/ (runtime Web, empacotadores e template Android): sem ela Export Web e Build APK nao funcionam.
# O runtime Web e o mesmo do Windows; WEB_RUNTIME_DIR aponta para a saida do preset web-runtime-release.
# SKIP_WEB=1 pula essa etapa (ex.: maquina sem o CPython wasm32 cross-compilado); o pacote sai sem web/.
if [ "${SKIP_WEB:-0}" != "1" ]; then
  python3 "$repo_root/tools/stage_release_web.py" "$staging_dir" \
    --runtime-dir "${WEB_RUNTIME_DIR:-$repo_root/build-web-release/bin}"
else
  printf 'SKIP_WEB=1: pacote sem web/ (Export Web/Build APK ficam indisponiveis nesta copia).\n' >&2
fi

missing=""
[ -x "$staging_dir/AnastacioRuntime" ] || missing="AnastacioRuntime"
[ -x "$staging_dir/AnastacioEngine" ] || missing="${missing:+$missing e }AnastacioEngine"
[ -f "$staging_dir/anastacio-engine-cube-splash-v2.png" ] || missing="${missing:+$missing e }icone AnastacioEngine"
if [ -n "$missing" ]; then
  printf 'AVISO: pacote sem %s. Para publicar um release completo, compile os dois presets\n' "$missing" >&2
	printf '(linux-runtime e linux-editor) e passe BIN_DIR + EXTRA_BIN_DIR apontando pra cada bin/.\n' >&2
fi

# Torna o pacote portatil: embute o Python 3.11 isolado em <versao>/python e troca o RUNPATH absoluto
# (/opt/anastacio-python311/lib) por $ORIGIN/lib. Sem isso o binario so abre na maquina de build
# ("libpython3.11.so.1.0: cannot open shared object file").
python_root="${PYTHON_ROOT_DIR:-/opt/anastacio-python311}"
if [ ! -e "$python_root/lib/libpython3.11.so.1.0" ]; then
  printf 'Python isolado nao encontrado em %s (rode tools/linux/install-python311.sh).\n' "$python_root" >&2
  exit 1
fi
# O executavel procura a stdlib em <versao>/python (ex.: 2.79/python/lib/python3.11); fora dali o
# Python so acha "encodings" se /opt/anastacio-python311 existir, ou seja, so na maquina de build.
version_dir="$(find "$staging_dir" -mindepth 1 -maxdepth 1 -type d -name '[0-9].[0-9]*' | head -n1)"
if [ -z "$version_dir" ]; then
  printf 'Pasta de versao (ex.: 2.79) ausente em %s.\n' "$staging_dir" >&2
  exit 1
fi
bundle_python="$version_dir/python"
rm -rf "$bundle_python"
mkdir -p "$bundle_python"
cp -a "$python_root/lib" "$bundle_python/lib"
find "$bundle_python" -type d \( -name test -o -name tests -o -name __pycache__ \) -prune -exec rm -rf {} +

# Patch direto na string do ELF (sem depender de patchelf/chrpath); a nova string e menor e o resto vira NUL.
python3 - "$staging_dir" "$python_root/lib" <<'PY'
import os, sys
root, old = sys.argv[1], sys.argv[2].encode()
new = b"$ORIGIN/lib"
assert len(new) <= len(old), "RUNPATH novo maior que o antigo"
patched = 0
for dirpath, _, files in os.walk(root):
    for name in files:
        path = os.path.join(dirpath, name)
        if os.path.islink(path) or not os.path.isfile(path):
            continue
        with open(path, "rb") as f:
            if f.read(4) != b"\x7fELF":
                continue
            f.seek(0)
            data = f.read()
        if old + b"\0" not in data:
            continue
        data = data.replace(old + b"\0", new + b"\0" * (len(old) - len(new) + 1))
        with open(path, "wb") as f:
            f.write(data)
        patched += 1
        print("RUNPATH ajustado:", os.path.relpath(path, root))
# Desde a mudanca nos CMakeLists o link ja grava $ORIGIN/lib (libpython copiado para bin/lib); o patch acima
# so age em builds antigos com o RUNPATH absoluto, por isso patched == 0 e aceitavel.
PY

# O export do RangeArmor (editor e painel) roda os scripts com <versao>/python/bin/python3.11; sem ele o
# export nao acha interpretador (musikai/Fumangy, 0.5.3). Copiado depois do patch acima porque o RUNPATH
# dele precisa ser $ORIGIN/../lib (a libpython fica em <versao>/python/lib), nao $ORIGIN/lib.
mkdir -p "$bundle_python/bin"
cp -L "$python_root/bin/python3.11" "$bundle_python/bin/python3.11"
python3 - "$bundle_python/bin/python3.11" "$python_root/lib" <<'PY'
import sys
path, old = sys.argv[1], sys.argv[2].encode()
new = b"$ORIGIN/../lib"
data = open(path, "rb").read()
if old + b"\0" in data:
    assert len(new) <= len(old), "RUNPATH novo maior que o antigo"
    data = data.replace(old + b"\0", new + b"\0" * (len(old) - len(new) + 1))
    open(path, "wb").write(data)
PY
chmod 755 "$bundle_python/bin/python3.11"
ln -sf python3.11 "$bundle_python/bin/python3"
if ! "$bundle_python/bin/python3.11" -c 'import encodings, json, zipfile' >/dev/null 2>&1; then
  printf 'python3.11 embutido em %s nao roda sozinho.\n' "$bundle_python/bin" >&2
  exit 1
fi

# Confere que libpython (lib/, RUNPATH $ORIGIN/lib do CMake) e a stdlib vao juntos.
mkdir -p "$staging_dir/lib"
[ -e "$staging_dir/lib/libpython3.11.so.1.0" ] || cp -L "$python_root/lib/libpython3.11.so.1.0" "$staging_dir/lib/"
if [ ! -e "$bundle_python/lib/python3.11/encodings/__init__.py" ]; then
  printf 'stdlib do Python ausente em %s.\n' "$bundle_python" >&2
  exit 1
fi
if [ ! -e "$staging_dir/lib/libpython3.11.so.1.0" ]; then
  printf 'libpython3.11.so.1.0 ausente do pacote.
' >&2
  exit 1
fi

# Empacota em lib/ as .so da distro (diretas e indiretas) de que os executaveis e os modulos do Python
# dependem; sem isso o pacote so abre com os mesmos nomes de pacote do Ubuntu 24.04 (Fumangy, 2026-09-29).
# Ficam no sistema: glibc, libstdc++/libgcc_s, GL/driver, X11/xcb/Wayland, audio e servicos do desktop.
# libva, libvdpau e libOpenCL vao junto (sao carregadores genericos; o driver fica no sistema): faltavam em Ubuntu 22.04/26.04,
# Debian 12 e Fedora limpos. libgbm fica: e do Mesa e todo desktop com video tem.
# A glibc nao pode ir junto: o pacote continua exigindo a glibc da maquina de build (ver docs/linux-build.md).
system_libs='^(ld-linux.*|lib(c|m|dl|pthread|rt|resolv|util|anl|nsl|mvec)|libstdc\+\+|libgcc_s|libGL|libGLX.*|libGLdispatch|libEGL|libOpenGL|libglapi|libgbm|libdrm.*|libX11|libX11-xcb|libxcb.*|libxshmfence|libwayland-.*|libxkbcommon.*|libcuda|libnvidia.*|libasound|libpulse.*|libfontconfig|libexpat|libdbus-1|libsystemd|libudev|libcom_err|libgpg-error)\.so'
# Excecao que vai no pacote: o libavdevice do FFmpeg pede libxcb-shape (e libjack, fora da lista acima)
# e um desktop limpo pode nao ter (0.8.0: o editor nem abria sem libjack.so.0).
bundle_anyway='^libxcb-shape\.so'
ldd_targets=()
while IFS= read -r -d '' f; do
  head -c4 "$f" | grep -q 'ELF' && ldd_targets+=("$f")
done < <(find "$staging_dir" -type f \( -name 'Anastacio*' -o -name '*.so' -o -name '*.so.*' \) -print0)
bundled=0
while read -r soname path; do
  if ! printf '%s\n' "$soname" | grep -Eq "$bundle_anyway"; then
    printf '%s\n' "$soname" | grep -Eq "$system_libs" && continue
  fi
  case "$path" in "$staging_dir"/*) continue ;; esac
  [ -e "$staging_dir/lib/$soname" ] && continue
  cp -L "$path" "$staging_dir/lib/$soname"
  bundled=$((bundled + 1))
done < <(LD_LIBRARY_PATH="$staging_dir/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  ldd "${ldd_targets[@]}" 2>/dev/null | awk '$2 == "=>" && $3 ~ /^\// {print $1, $3}' | sort -u -k1,1)
printf 'Bibliotecas da distro empacotadas em lib/: %s\n' "$bundled"
if LD_LIBRARY_PATH="$staging_dir/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
  ldd "${ldd_targets[@]}" 2>/dev/null | grep -q 'not found'; then
  printf 'Dependencia nao encontrada na maquina de build:\n' >&2
	LD_LIBRARY_PATH="$staging_dir/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
    ldd "${ldd_targets[@]}" 2>/dev/null | grep 'not found' | sort -u >&2
  exit 1
fi

# DT_RUNPATH so vale para as dependencias diretas; as .so empacotadas nao acham umas as outras em lib/.
# DT_RPATH do executavel vale para a arvore toda, entao troca a tag (0x1d -> 0x0f) nos dois executaveis.
python3 - "$staging_dir" <<'PY'
import os, struct, sys
root = sys.argv[1]
for name in ("AnastacioEngine", "AnastacioRuntime"):
    path = os.path.join(root, name)
    if not os.path.isfile(path):
        continue
    with open(path, "r+b") as f:
        data = bytearray(f.read())
        assert data[:4] == b"\x7fELF" and data[4] == 2, name + ": esperado ELF 64 bits"
        phoff, = struct.unpack_from("<Q", data, 0x20)
        phentsize, phnum = struct.unpack_from("<HH", data, 0x36)
        changed = False
        for i in range(phnum):
            p = phoff + i * phentsize
            p_type, = struct.unpack_from("<I", data, p)
            if p_type != 2:  # PT_DYNAMIC
                continue
            off, = struct.unpack_from("<Q", data, p + 8)
            size, = struct.unpack_from("<Q", data, p + 32)
            for e in range(off, off + size, 16):
                tag, = struct.unpack_from("<q", data, e)
                if tag == 0:
                    break
                if tag == 0x1d:
                    struct.pack_into("<q", data, e, 0x0f)
                    changed = True
        if changed:
            f.seek(0)
            f.write(data)
            print("RUNPATH -> RPATH:", name)
PY

mkdir -p "$dist_dir"
rm -f "$archive" "$archive.sha256"
# xz em todos os nucleos (com 1 so, comprimir o pacote leva minutos).
XZ_OPT="${XZ_OPT:--T0}" tar -C "$dist_dir" -cJf "$archive" "$package_name"
(
  cd "$dist_dir"
  sha256sum "$(basename "$archive")" > "$(basename "$archive").sha256"
)
rm -rf "$staging_dir"

printf 'Pacote criado: %s\n' "$archive"
printf 'Checksum: %s.sha256\n' "$archive"
