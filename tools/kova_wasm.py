#!/usr/bin/env python3
"""Build a Kova C library for wasm32-unknown-emscripten: OUT_DIR/game.o, runtime included."""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import kova_tools as kova


def main():
    package, out, release = kova.arguments(__doc__)
    if (package / 'c.h').exists():
        sys.exit('error: a package that imports C (c.h) is not supported on wasm32')
    out.mkdir(parents=True, exist_ok=True)
    optimise = '-O3' if release else '-O1'
    target = ['--target=wasm32-unknown-emscripten', '-ffp-contract=off', optimise]
    work = Path(tempfile.mkdtemp(prefix='kova-wasm.', dir=out))
    try:
        # 1. Core as LLVM text, with 8-byte pointer slots and the exports' C names.
        text = work / 'core.ll'
        env = kova.environment(KOVA_INTERNAL_LLVM_TARGET='wasm32', KOVA_INTERNAL_LLVM_IR=str(text))
        kova.run([kova.COMPILER, '--internal-llvm', *(['--release'] if release else []),
                  f'--out-dir={work}', package], env=env)
        if not text.exists():
            sys.exit('error: no exports: the package needs an `export fn` and no `main`')
        # 2. Emscripten's own Clang, so that its linker reads the objects.
        core, runtime, whole = work / 'core.o', work / 'runtime.o', work / 'game.o'
        kova.run([kova.LLVM / 'clang', *target, '-Wno-override-module', '-x', 'ir', '-c', text, '-o', core])
        flags = os.environ.get('KOVA_WASM_RUNTIME_FLAGS', '').split()
        kova.run([kova.EMCC, *target[1:], *flags, '-c', kova.KOVA_ROOT / 'tools/wasm/runtime.c', '-o', runtime])
        # 3. One relocatable object. A signature that doesn't match its callee is an error here,
        # and so is a runtime entry this runtime lacks.
        kova.run([kova.LLVM / 'wasm-ld', '-r', '--fatal-warnings', core, runtime, '-o', whole])
        missing = subprocess.run([kova.LLVM / 'llvm-nm', '-u', whole], check=True, capture_output=True, text=True)
        hooks = sorted(w for w in missing.stdout.split() if w.startswith('kova_'))
        if hooks:
            sys.exit('error: the wasm runtime has no ' + ', '.join(hooks) +
                     '\n(std::Io, tasks, regex and C calls are not supported)')
        shutil.move(whole, out / 'game.o')
        if os.environ.get('KOVA_WASM_KEEP_IR'):
            shutil.move(text, out / 'game.ll')
    finally:
        shutil.rmtree(work)
    print(out / 'game.o')


if __name__ == '__main__':
    main()
