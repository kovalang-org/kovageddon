#!/usr/bin/env python3
"""Build a Kova C library for this machine: OUT_DIR/lib<name>.a, .so and <name>.h."""
import kova_tools as kova


def main():
    package, out, release = kova.arguments(__doc__)
    out.mkdir(parents=True, exist_ok=True)
    kova.run([kova.NATIVE_COMPILER, 'build', *(['--release'] if release else []), f'--out-dir={out}', package],
             env=kova.environment())


if __name__ == '__main__':
    main()
