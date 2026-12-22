#!/usr/bin/env python3
"""Build what games.kovalang.org serves into build/site/: this game in its own folder, and `/` leading to it."""
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main():
    subprocess.run([sys.executable, ROOT / 'platform/build.py', 'web', '--release'], check=True)
    site = ROOT / 'build/site'
    shutil.rmtree(site, ignore_errors=True)
    game = site / 'kovageddon'
    game.mkdir(parents=True)
    for name in ('index.html', 'index.js', 'index.wasm'):
        shutil.copy(ROOT / 'build/web' / name, game)
    for name in ('card.jpg', 'icon.png'):
        shutil.copy(ROOT / 'web' / name, game)
    (site / '_redirects').write_text('/ /kovageddon/ 302\n')
    print(site)


if __name__ == '__main__':
    main()
