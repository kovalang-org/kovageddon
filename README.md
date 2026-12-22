# Kovageddon

**Play now on your browser: <https://games.kovalang.org/kovageddon/>**

[![Kovageddon](web/card.jpg)](https://games.kovalang.org/kovageddon/)

- **Challenge mode**: get through 8 stages, what's your highscore?
- **Zen mode**: endless blasting through procedurally generated swarms.

## Built With Kova

**Kova does not target WASM yet.** The web build uses a hack on the experimental branch [`wip/wasm-hack`](https://github.com/kovalang-org/kova/tree/wip/wasm-hack): Kova prints LLVM text, and Emscripten turns it into WebAssembly.

The whole simulation is written in [Kova](https://github.com/kovalang-org/kova): the rules, enemies, chain reactions, stages and bot, about 2,700 lines in [`src/`](src). The window, drawing, input and sound are C on [raylib](https://www.raylib.com), with GLSL shaders, in [`platform/`](platform). The C will be ported to Kova once Kova is able to target WASM natively.

## Build For Desktop

You'll need Linux (x86-64), Python 3, Git and a C compiler, the X11 and OpenGL development packages (on Debian and Ubuntu, `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev`), and [Kova](https://github.com/kovalang-org/kova) v0.1.0:

```sh
curl -fsSL https://raw.githubusercontent.com/kovalang-org/kova/main/install.sh | KOVA_VERSION=0.1.0 sh
```

Then, from the repository root:

```sh
tools/setup.sh  # fetches raylib
platform/build.py native --release
build/native/swarm
```

The build script has settings for macOS too, but nobody has tried them yet.

`kova test` runs the game's tests.

## Build For Web

On Linux (x86-64) only, with Clang installed as well. This also fetches Emscripten and builds Kova from the experimental branch, at the commit in `kova-commit`:

```sh
tools/setup.sh web
platform/build.py web --release
python3 -m http.server -d build/web  # then open http://localhost:8000
```

## License

Licensed under Apache-2.0 WITH LLVM-exception ([LICENSE](LICENSE)). raylib keeps its own licence (zlib).
