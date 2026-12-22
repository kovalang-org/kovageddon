"""Paths and small helpers shared by kova_native.py and kova_wasm.py."""
import argparse
import os
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
# The Kova checkout with the wasm32 printer and `tools/wasm/runtime.c`, and its built compiler.
KOVA_ROOT = Path(os.environ.get('KOVA_WASM_ROOT', '/var/tmp/kova-wasm'))
COMPILER = Path(os.environ.get('KOVA_WASM_COMPILER', '/var/tmp/kova-wasm-build/bin/kova'))
# The unmodified install that built it: the native compiler, and the runtime pins of both.
INSTALL = Path(os.environ.get('KOVA_WASM_INSTALL', '/var/tmp/kova-wasm-install'))
NATIVE_COMPILER = INSTALL / 'rebuild/bin/kova'
EMSDK = Path(os.environ.get('EMSDK', REPO / '.deps/emsdk'))
LLVM = EMSDK / 'upstream/bin'
EMCC = EMSDK / 'upstream/emscripten/emcc'


def arguments(about):
    p = argparse.ArgumentParser(description=about)
    p.add_argument('package', type=Path, help='the directory with kova.toml')
    p.add_argument('-o', dest='out', type=Path, required=True, metavar='OUT_DIR')
    p.add_argument('--release', action='store_true')
    a = p.parse_args()
    if not (a.package / 'kova.toml').is_file():
        sys.exit(f'{a.package} has no kova.toml')
    return a.package.resolve(), a.out.resolve(), a.release


def environment(**extra):
    """The caller's environment with the install's own runtime pins, and no stray Kova ones."""
    env = {k: v for k, v in os.environ.items() if not k.startswith(('KOVA_SELFHOST_', 'KOVA_INTERNAL_'))}
    for line in (INSTALL / 'env.sh').read_text().splitlines():
        name, equals, value = line.removeprefix('export ').partition('=')
        if equals and name.startswith('KOVA_SELFHOST_'):
            env[name] = value
    return env | extra


def run(command, **options):
    done = subprocess.run([str(c) for c in command], **options)
    if done.returncode != 0:
        sys.exit(f'failed ({done.returncode}): {" ".join(str(c) for c in command)}')
    return done
