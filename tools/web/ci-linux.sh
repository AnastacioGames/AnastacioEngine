#!/usr/bin/env bash
# Build e teste do runtime Web num host Linux (job "web" de .github/workflows/linux-build.yml).
# Uso: ci-linux.sh toolchain | python | runtime | test <pasta-com-as-cenas .range>
# Tudo fica em $WEB_CI_DIR (padrao: .web-ci na raiz do repositorio). Versoes: docs/web-python-poc-plan.md.
set -euo pipefail

EMSDK_VERSION=6.0.9
CPYTHON_COMMIT=9eaf48a56547872b86de5cecbaa7edd3279159ed
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
W=${WEB_CI_DIR:-$ROOT/.web-ci}
# Nao usar o prefixo EMSDK_: o emsdk_env.sh apaga essas variaveis.
EMROOT=${WEB_CI_EMSDK:-$W/emsdk}
PYWASM=$W/python-wasm-web
mkdir -p "$W"

emsdk_env() {
	source "$EMROOT/emsdk_env.sh" >/dev/null 2>&1
}

case "${1:-}" in
toolchain)
	[ -d "$EMROOT" ] || git clone --depth 1 https://github.com/emscripten-core/emsdk "$EMROOT"
	"$EMROOT/emsdk" install $EMSDK_VERSION
	"$EMROOT/emsdk" activate $EMSDK_VERSION
	emsdk_env
	# Baixa as portas antes do configure: o patch do SDL2 (gamepad) precisa do fonte.
	embuilder build sdl2 zlib bzip2 sqlite3 freetype libjpeg libpng
	;;
python)
	[ -f "$PYWASM/lib/libpython3.11.a" ] && { echo "Python wasm32 ja pronto"; exit 0; }
	emsdk_env
	# wasm_build.py faz exec() do config e nao resolve $CFGDIR: copia com os caminhos por extenso.
	sed "s#\$CFGDIR#$EMROOT#g" "$EMROOT/.emscripten" > "$W/emscripten-config"
	export EM_CONFIG=$W/emscripten-config
	git init -q "$W/cpython"
	cd "$W/cpython"
	git fetch -q --depth 1 https://github.com/python/cpython $CPYTHON_COMMIT
	git checkout -q FETCH_HEAD
	python3 Tools/wasm/wasm_build.py emscripten-browser build
	B=builddir/emscripten-browser
	mkdir -p "$PYWASM/include/python3.11" "$PYWASM/lib"
	cp -r Include/. "$PYWASM/include/python3.11/"
	cp $B/pyconfig.h "$PYWASM/include/python3.11/"
	cp -r Lib "$PYWASM/lib/python3.11"
	cp $B/Modules/expat/libexpat.a $B/Modules/_decimal/libmpdec/libmpdec.a $B/usr/local/lib/python311.zip "$PYWASM/lib/"
	# Por ultimo: marca o Python como pronto.
	cp $B/libpython3.11.a "$PYWASM/lib/"
	;;
runtime)
	emsdk_env
	export PYTHON_WASM_ROOT_DIR=$PYWASM
	cd "$ROOT/source"
	cmake --preset web-runtime-release-linux ${CMAKE_EXTRA_ARGS:-}
	cmake --build "$ROOT/build-web-release" --target RangeRuntime -j"$(nproc)"
	;;
test)
	emsdk_env
	SCENES=$(cd "$2" && pwd)
	PKG=$W/pkg
	rm -rf "$PKG" "$W/logs"
	mkdir -p "$W/logs"
	for s in smoke capabilities audio render save; do
		python3 "$ROOT/tools/web/package-web.py" --game "$SCENES/web-$s.range" --name $s --version 0.1.0 \
			--runtime-dir "$ROOT/build-web-release/bin" --out-dir "$PKG" >"$W/logs/package-$s.log" 2>&1 ||
			{ cat "$W/logs/package-$s.log"; exit 1; }
	done
	python3 -m http.server 8791 --bind 127.0.0.1 --directory "$PKG" >"$W/logs/http.log" 2>&1 &
	HTTP=$!
	"${CHROME:-google-chrome}" --headless --no-sandbox --remote-debugging-port=9333 --enable-unsafe-swiftshader \
		--autoplay-policy=no-user-gesture-required --window-size=1000,800 --user-data-dir="$W/chrome" \
		about:blank >"$W/logs/chrome.log" 2>&1 &
	BROWSER=$!
	trap 'kill $HTTP $BROWSER 2>/dev/null || true' EXIT
	for _ in $(seq 60); do
		curl -s --noproxy '*' http://127.0.0.1:9333/json/version >/dev/null && break
		sleep 1
	done
	failed=0
	run() { # nome, comando...
		local name=$1
		shift
		echo "=== $name"
		if ! timeout 200 "$EMSDK_NODE" "$@" >"$W/logs/$name.log" 2>&1; then
			failed=1
			cat "$W/logs/$name.log"
		fi
		grep -E '^(OK|FALHA)' "$W/logs/$name.log" || true
	}
	U=http://127.0.0.1:8791
	for t in smoke:keys smoke:touch smoke:filters capabilities:sim audio:audio render:render; do
		run "${t#*:}" "$ROOT/tools/web/verify-capabilities.cjs" "$U/${t%:*}/" "${t#*:}" 9333
	done
	run save "$ROOT/tools/web/verify-save.cjs" "$U/save/" 9333 60
	exit $failed
	;;
*)
	sed -n '2,4p' "$0"
	exit 2
	;;
esac
