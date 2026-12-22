#!/bin/sh
# Fetches what the builds need into .deps/, once.
#
#     tools/setup.sh        # desktop: raylib
#     tools/setup.sh web    # also Emscripten, and Kova built from its experimental wasm branch (Linux only)
set -eu
cd "$(dirname "$0")/.."
mkdir -p .deps
deps=$PWD/.deps

[ -d "$deps/raylib" ] || git -c advice.detachedHead=false clone -q --depth 1 -b 6.2 https://github.com/raysan5/raylib "$deps/raylib"
[ "${1:-}" = web ] || exit 0
[ -x /usr/bin/clang ] || { echo "Kova's own build needs /usr/bin/clang: install Clang first" >&2; exit 1; }

if [ ! -d "$deps/emsdk" ]; then
    git -c advice.detachedHead=false clone -q --depth 1 -b 7.0.5 https://github.com/emscripten-core/emsdk "$deps/emsdk"
    "$deps/emsdk/emsdk" install 7.0.5
    "$deps/emsdk/emsdk" activate 7.0.5
fi

commit=$(cat kova-commit)
[ -d "$deps/kova" ] || git clone -q -b wip/wasm-hack "${KOVA_REPO:-https://github.com/kovalang-org/kova}" "$deps/kova"
[ -f "$deps/kova-install/env.sh" ] && exit 0
rm -rf "$deps/kova-install"
cd "$deps/kova"
git checkout -q -B main "$commit" # the installer takes commits of `main` only
python3 -B - "$commit" --bootstrap-only --out "$deps/kova-install" <<'P'
import runpy, subprocess, sys
sys.path[:0] = ['tools/gate', 'tools']
import seed_build
# The public compiler that builds this one, and the one package it depends on. Kova's own default is a private build of the same source.
seed_build.PIN = pin = seed_build.PUBLIC[seed_build.linux_host()].manifest
try:
    seed = seed_build.location(pin)
except ValueError:
    subprocess.run([sys.executable, '-B', 'tools/gate/workflow.py', 'seed'], check=True)
else:
    subprocess.run([sys.executable, '-I', '-S', 'tools/bootstrap/seed.py', 'deps', seed, pin], check=True)
sys.argv[0] = 'tools/gate/verify_switch.py'
runpy.run_path(sys.argv[0], run_name='__main__')
P
