#!/usr/bin/env python3
"""Makes web/card.jpg, the picture that links to the page show: a real frame of the game plus the Kova badge.

    kova build --release --out-dir=build/native cmd/desktop && python3 tools/card.py [OUT.jpg] [-- OTHER GAME OPTIONS]

Needs Google Chrome or Chromium (the badge) and ImageMagick (scaling, JPEG). The game is deterministic, so the frame is always the same one.
"""
import os, pathlib, shutil, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCENE = "--stage 6 --seed 3 --at 29.7 --look 1.3,0.17,0.09,42".split()
W, H, TIMES, MOST = 1200, 630, 3, 390_000      # drawn at TIMES the size, then scaled down; at most MOST bytes

BADGE = """<body style="margin:0;overflow:hidden;background:#02040a"><img src="frame.png" style="width:1200px;height:630px;display:block">
<div style="position:fixed;right:0;bottom:0;width:620px;height:210px;background:radial-gradient(ellipse 100% 100% at 100% 100%,#02040ae6 30%,#02040a00)"></div>
<div style="position:fixed;right:44px;bottom:32px;display:flex;align-items:center;gap:12px;font:700 38px 'Noto Sans',system-ui,sans-serif;color:#fff;text-shadow:0 0 12px #000,0 0 4px #000">
<svg width="58" height="58" viewBox="8 6 50 52"><path fill="#fff" d="M14 11H24V20L14 30V11ZM14 34L24 44V53H14V34ZM38 11H52L33.5 29.5L26.5 22.5L38 11ZM26.5 41.5L33.5 34.5L52 53H38L26.5 41.5Z"/><path fill="#E8452C" d="M17 32L24 25L31 32L24 39L17 32Z"/></svg>Built with Kova</div></body>"""


def main():
    args = sys.argv[1:]
    scene = args[args.index("--") + 1:] if "--" in args else SCENE
    args = args[:args.index("--")] if "--" in args else args
    out = pathlib.Path(args[0]).resolve() if args else ROOT / "web/card.jpg"
    chrome = next((c for c in ("google-chrome", "chromium", "chromium-browser", "chrome") if shutil.which(c)), None)
    magick = shutil.which("magick") or shutil.which("convert")
    if not chrome or not magick:
        sys.exit("card.py needs Chrome or Chromium, and ImageMagick")
    # GPU_LOCK=FILE takes that lock for each program that draws, for a machine where others measure the GPU.
    lock = ["flock", os.environ["GPU_LOCK"]] if os.environ.get("GPU_LOCK") else []
    with tempfile.TemporaryDirectory() as tmp:
        t = pathlib.Path(tmp)
        subprocess.run([*lock, ROOT / "build/native/desktop", *scene, "--auto", "--no-intro", "--card", "--quality", "0",
                        "--size", f"{W * TIMES}x{H * TIMES}", "--shot", t / "frame.png"], check=True)
        (t / "card.html").write_text(BADGE)
        subprocess.run([*lock, chrome, "--headless=new", "--hide-scrollbars", "--allow-file-access-from-files", f"--user-data-dir={t}/chrome", f"--force-device-scale-factor={TIMES}",
                        f"--window-size={W},{H}", f"--screenshot={t}/card.png", (t / "card.html").as_uri()], check=True, stderr=subprocess.DEVNULL)
        for quality in range(94, 60, -2):
            subprocess.run([magick, t / "card.png", "-filter", "Lanczos", "-resize", f"{W}x{H}!", "-strip", "-sampling-factor", "4:4:4", "-quality", str(quality), t / "card.jpg"], check=True)
            if (t / "card.jpg").stat().st_size <= MOST:
                break
        shutil.copyfile(t / "card.jpg", out)
    print(f"{out}: {out.stat().st_size // 1000} KB, quality {quality}")


main()
