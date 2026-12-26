#!/usr/bin/env python3
"""Build what games.kovalang.org serves into build/site/: this game in its own folder, and `/` leading to it."""
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def main():
    site = ROOT / 'build/site'
    shutil.rmtree(site, ignore_errors=True)
    game = site / 'kovageddon'
    shutil.copytree(ROOT / 'build/browser/game', game)
    # Files under web/ are fetched into the game before it starts. Only link previews need this.
    shutil.copy(ROOT / "card.jpg", game)
    (site / '_redirects').write_text('/ /kovageddon/ 302\n')
    print(site)


if __name__ == '__main__':
    main()
