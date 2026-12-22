#!/usr/bin/env python3
"""Build a Kova C library for wasm32-unknown-emscripten: OUT_DIR/game.o, runtime included."""
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import kova_tools as kova

TARGET = ['--target=wasm32-unknown-emscripten', '-ffp-contract=off', '-fno-math-errno']


def support(flags):
    """The runtime and `std::math`'s C as an archive, built once for its sources and flags."""
    math = kova.KOVA_ROOT / 'lib/std/math'
    sources = [kova.KOVA_ROOT / 'tools/wasm/runtime.c', *sorted((math / 'musl').glob('*.c'))]
    inputs = [*sources, *sorted(math.rglob('*.h')), *sorted((kova.KOVA_ROOT / 'lib/runtime').rglob('*.h')),
              Path(__file__), kova.LLVM / 'clang']
    # Clang itself by its path and time: it is large, and an SDK update changes both.
    stamps = [f'{p} {p.stat().st_mtime_ns}'.encode() if p.name == 'clang' else p.read_bytes() for p in inputs]
    key = hashlib.sha256(repr((flags, [hashlib.sha256(s).digest() for s in stamps])).encode()).hexdigest()
    archive = kova.REPO / 'build/kova-wasm' / key[:16] / 'runtime.a'
    if archive.exists():
        return archive
    archive.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=archive.parent) as work:
        def compile_one(source):
            made = Path(work) / f'{source.stem}.o'
            kova.run([kova.EMCC, *TARGET[1:], '-O2', *flags, '-c', source, '-o', made])
            return made
        with ThreadPoolExecutor(4) as pool:
            objects = list(pool.map(compile_one, sources))
        whole = Path(work) / 'runtime.a'
        kova.run([kova.LLVM / 'llvm-ar', 'rcs', whole, *objects])
        whole.rename(archive)
    return archive


def main():
    package, out, release = kova.arguments(__doc__)
    if (package / 'c.h').exists():
        sys.exit('error: a package that imports C (c.h) is not supported on wasm32')
    out.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix='kova-wasm.', dir=out))
    try:
        # 1. Core as LLVM text, with 8-byte pointer slots and the exports' C names.
        text = work / 'core.ll'
        env = kova.branch_environment(KOVA_INTERNAL_LLVM_TARGET='wasm32', KOVA_INTERNAL_LLVM_IR=str(text))
        kova.run([kova.COMPILER, '--internal-llvm', *(['--release'] if release else []),
                  f'--out-dir={work}', package], env=env)
        if not text.exists():
            sys.exit('error: no exports: the package needs an `export fn` and no `main`')
        # 2. Emscripten's own Clang, so that its linker reads the objects.
        core, whole = work / 'core.o', work / 'game.o'
        kova.run([kova.LLVM / 'clang', *TARGET, '-O3' if release else '-O1', '-Wno-override-module',
                  '-Wno-unused-command-line-argument', '-x', 'ir', '-c', text, '-o', core])
        runtime = support(os.environ.get('KOVA_WASM_RUNTIME_FLAGS', '').split())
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
