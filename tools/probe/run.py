#!/usr/bin/env python3
"""Build the probe for this machine and for wasm32 (Node), dev and release, and compare."""
import resource
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import kova_tools as kova  # noqa: E402

PANICS = 8


def result(command):
    done = subprocess.run([str(c) for c in command], capture_output=True, text=True, timeout=120)
    panics = [line for line in done.stderr.splitlines() if line.startswith('panic: ')]
    return done.returncode != 0, done.stdout, panics


def main():
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))  # the panics are expected
    node = next(iter(sorted((kova.EMSDK / 'node').glob('*/bin/node'))), None) or shutil.which('node')
    work = Path(tempfile.mkdtemp(prefix='swarm.', dir='/var/tmp'))
    failures, seen = 0, {}
    try:
        for mode in ('dev', 'release'):
            flags = ['--release'] if mode == 'release' else []
            native, wasm = work / mode / 'native', work / mode / 'wasm'
            kova.run([HERE.parent / 'kova_native.py', HERE, '-o', native, *flags], stdout=subprocess.DEVNULL)
            kova.run([HERE.parent / 'kova_wasm.py', HERE, '-o', wasm, *flags], stdout=subprocess.DEVNULL)
            kova.run(['cc', '-O1', HERE / 'main.c', native / 'libprobe.a', '-lm', '-o', native / 'probe'])
            kova.run([kova.EMCC, '-O2', HERE / 'main.c', wasm / 'game.o', '-sALLOW_MEMORY_GROWTH', '-Wl,--fatal-warnings', '-o', wasm / 'probe.js'])
            for case in ['digest', *map(str, range(PANICS))]:
                args = [] if case == 'digest' else [case]
                a = result([native / 'probe', *args])
                b = result([node, wasm / 'probe.js', *args])
                good = a == b and a[0] == bool(args) and ('done' in a[1]) != bool(args) and len(a[2]) == len(args)
                good = good and seen.setdefault(case, a) == a
                failures += not good
                print(f'{"PASS" if good else "FAIL"} {mode} {case} {" ".join(a[2])}')
                if not good:
                    print(f'--- native\n{a}\n--- wasm\n{b}\n--- first\n{seen[case]}')
    finally:
        shutil.rmtree(work)
    print('FAIL' if failures else 'PASS')
    return bool(failures)


if __name__ == '__main__':
    sys.exit(main())
