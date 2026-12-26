# Kovageddon

**Play now on your browser: <https://games.kovalang.org/kovageddon/>**

[![Kovageddon](card.jpg)](https://games.kovalang.org/kovageddon/)

- **Challenge mode**: get through 8 stages, what's your highscore?
- **Zen mode**: endless blasting through procedurally generated swarms.

## Follow a frame

Start in [`src/update.kova`](src/update.kova). Both the desktop loop (`play.kova`) and the browser (`page.kova`) call `App.update`, then `App.draw_frame`. In the browser, `page.h` registers a frame callback with Emscripten. The page can pause and save synchronously even when animation frames stop.

- `controls.kova` turns keys, gamepads and pointers into `Controls`. `Game.frame` in `swarm.kova` advances the simulation in fixed steps.
- `view.kova` exposes the simulation as `Metrics` and `Sprite`s. Sound and blast effects consume the same batch of `Event`s. `blast.kova` packs sprites and particles for the GPU.
- `draw.kova` sets the camera and updates the score counter. `hud.kova` selects what to draw; see `hud_menu`, `hud_intro`, `hud_score` and `hud_picture` for individual screens and the share image.
- `Renderer.frame` in `passes.kova` shows the order of the GL passes, from the light and trail maps to the final composite.

## Build

The simulation, renderer, controls and [audio mixer](AUDIO.md) are written in [Kova](https://github.com/kovalang-org/kova). Desktop and browser share the code in [`src/`](src), including the [GLSL shaders](src/shaders). [raylib](https://www.raylib.com) provides the window, input and audio stream. [`js.js`](js.js) connects the page to the browser, including touch input, local scores, fullscreen and sharing.

Use Kova [2a2158f44](https://github.com/kovalang-org/kova/commit/2a2158f44aa2419624ba690793f98e314647cbb8) or a compatible build. The commands below run from this repository on Linux, with `kova` on the PATH. Use a separate raylib checkout **outside** the game directory for each target: the two builds use different compiler flags but the same object filenames.

### Desktop

Install Make, a C compiler and the X11 and OpenGL development packages (on Debian or Ubuntu: `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev`). Build a shared raylib once, or use a system installation with the same API:

```sh
git clone https://github.com/raysan5/raylib ../raylib-desktop
git -C ../raylib-desktop checkout 9ed7871c5f51a6837124bb8f0acddccd8206e274
export RAYLIB="$(realpath ../raylib-desktop/src)"
make -C "$RAYLIB" -j2 RAYLIB_LIBTYPE=SHARED
```

In a shell with that `RAYLIB` path:

```sh
export CPATH="$RAYLIB" LIBRARY_PATH="$RAYLIB" LD_LIBRARY_PATH="$RAYLIB"
kova build --release --out-dir=build/native cmd/desktop
kova test
build/native/desktop
```

For a reproducible shot, run `build/native/desktop --seed 42 --stage 1 --auto --size 360x240 --at 12 --shot blast.png`. A window system with OpenGL 3.3 is needed even for screenshots.

### Browser

In a fresh shell, activate [Emscripten](https://emscripten.org/docs/getting_started/downloads.html) (tested with 7.0.5) and build raylib for WebGL 2 once:

```sh
git clone https://github.com/raysan5/raylib ../raylib-web
git -C ../raylib-web checkout 9ed7871c5f51a6837124bb8f0acddccd8206e274
export RAYLIB="$(realpath ../raylib-web/src)"
make -C "$RAYLIB" -j2 PLATFORM=PLATFORM_WEB GRAPHICS=GRAPHICS_API_OPENGL_ES3
ln -s libraylib.web.a "$RAYLIB/libraylib.a"
```

Build and serve the page:

```sh
export EMCC_CFLAGS="-I$RAYLIB -L$RAYLIB -sUSE_GLFW=3 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sINITIAL_MEMORY=64MB -sENVIRONMENT=web -Wno-unused-command-line-argument"
kova build --release --target=browser-wasm --out-dir=build/browser cmd/game
python3 -m http.server -d build/browser/game
```

Open <http://localhost:8000/>. The game needs WebGL 2, [WebAssembly SIMD](https://emscripten.org/docs/porting/simd.html) and JavaScript modules with top-level `await`. It does **not** need WebAssembly JSPI.

SIMD support starts in Chrome 91, Firefox 89 on x86 and Safari/iOS 16.4. The oldest builds tested successfully were Chromium 91 on Linux, Firefox 96 on Apple silicon and Playwright WebKit 16.4 on macOS. The graphics driver must support WebGL 2 too.

For the same replay, open <http://localhost:8000/?seed=42&stage=1&auto&size=360x240&at=12>. Run `python3 tools/site.py` after building to stage the entire game and its social preview in `build/site/`.

## License

Licensed under Apache-2.0 WITH LLVM-exception ([LICENSE](LICENSE)). raylib keeps its own licence (zlib).
