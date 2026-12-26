# Audio callback contract

There is one game and one stream. `App` owns the producer and the raylib handle,
**not** the mixer. The desktop keeps a `Mixer` local. In the browser the mixer
and `App` are separate fields in one `Page` owned through Kova's C ABI.
Both mixers stay at one address from registration through close. After `open`,
only `render_audio` uses the mixer. Recording never opens the device; it consumes the same commands
and renders 735 stereo frames per simulation step.

`src/audio.h` is all the audio C beyond the raylib and math imports:

* `audio_bind`, the two static pointers and `audio_pull` supply the missing
  userdata argument. Raylib's `void *` is the destination, not a context.
  In raylib 9ed7871c, `SetAudioStreamCallback` and `PlayAudioStream` publish
  under `AUDIO.System.lock`. `OnSendAudioDataToDevice` holds that lock through
  the callback. `UnloadAudioStream` → `UnloadAudioBuffer` → `UntrackAudioBuffer`
  must acquire it before unlinking. Thus unload waits for any current reader
  and excludes later ones **before** the mixer goes out of scope. Raylib takes
  the lock, never the mixer. Recheck this when upgrading raylib.
* `AudioEvent`, the slots, cursors and `audio_send`/`audio_take` keep shared
  storage and atomic publication together. Kova has no public acquire/release
  atomics for the cursors. A full ring drops the new command; a pull takes at
  most one ring's worth. `audio_set`/`audio_get` use a separate atomic word:
  a final mute on blur cannot be dropped or need a subsequent frame. No voice,
  sequence, synthesis or DSP code is in C.

## Browser (Kova 2a2158f44)

`create_page` returns an owned opaque pointer. Only then does `start_page`
bind the mixer and install the first-gesture handlers. Emscripten keeps the
runtime alive when `main` returns. The frame, ScriptProcessor and visibility
callbacks run synchronously on separate turns of the same thread. No callback
waits. The ring isn't needed for concurrency here, but lets both targets and
the WAV use the same producer and consumer.

Blur, a hidden document and `pagehide` mute, pause, save and publish stats
without waiting for another frame. A cached page keeps its stream and `Page`
for `pageshow`. On permanent `pagehide`, `finish_page` cancels the loop,
closes the stream and window in place, then returns ownership to `drop_page`.

### Why `page.h` defines `kova_js_turn`

Even a program with no `io`, no tasks and no waits pulls in the task scheduler
with C on this compiler. Reproduce with `targets = ["browser-wasm"]`:

```c
// c.h
static inline void receive(unsigned long long seed) {}
```

```kova
// src/main.kova
import c

#c(thread_bound)
fn main() {
    c::receive(0)
}
```

Build with `kova build --release --target=browser-wasm --out-dir=build/probe`.
`grep -aoE 'kova_js_turn|Suspending|promising' build/probe/app.c.js` finds all
three, also with `main(io: std::Io)` passing `random::seed(io)` instead.
The `kova_js_turn` import depends on `$kovaTasks` in the runtime's
`os/browser/emscripten.js`. Its initializer constructs `WebAssembly.Suspending`
**if available**. This alone doesn't prevent older browsers from running;
a real wait does.

For this synchronous game only, `page.h` satisfies that unused wakeup symbol
at link time with a trap. No JSPI code is linked, and adding a task that
needs a wakeup will fail rather than hang silently. Remove the definition
when the probe no longer links the scheduler, or before adding waits.

## Desktop (Kova a4573b10c)

**Linux x86-64.** `docs/c-abi.md` promises first entry on any host thread for
*library exports*, not for `c fn` pointers in an executable. This is a tested
implementation property, **not** a documented real-time API. `src/core/c_entries.kova`
emits `c_enter`/`c_leave`; in `lib/runtime/object.c` the library scope calls
are conditional on `KOVA_LIBRARY`. A new pthread has null thread-local
`kova_foreign_cpu`, so the executable's entry does not resume a CPU slot and
leave does not pause one. In the release binary this is a TLS load and branch,
including the first call. The ordinary render path calls only the queue helpers,
Kova mixer code, libm and a bounded copy. The sample bank, echo, voices and
scratch buffer already exist. `rand()` stays on the producer.

Kova could document and regression-test this restricted case: first and
subsequent calls from a foreign thread in an executable, concurrent with the
main task, with no allocation, scheduler entry, locking or waiting added by
the callback boundary. A small witness (`kova run --release` on Linux):

```c
// c.h
#include <pthread.h>
typedef int (*Callback)(int);
static Callback fn;
static int result;
static void *worker(void *unused) {
    result = fn(41);
    return NULL;
}
static inline int first(Callback f) {
    pthread_t t;
    fn = f;
    if (pthread_create(&t, NULL, worker, NULL)) return -1;
    if (pthread_join(t, NULL)) return -1;
    return result;
}
```

```kova
// src/main.kova
import c

c fn next(x: i32) i32 {
    return x + 1
}

#c(thread_bound)
fn main() {
    if c::first(next) != 42 {
        panic("callback")
    }
}
```

This checks first entry, not timing. Inspect `kova_native_c_enter` and
`kova_native_c_leave` with `objdump -d --disassemble=NAME` on the executable
when changing compilers. For concurrent access, build the live desktop game
with `kova build --sanitize=thread cmd/desktop` and run through playback and
window close; a unit test alone doesn't start the device thread.

One header-reader difference on this version: adding `#include <stdatomic.h>`
and `_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "audio");` to `c.h` on x86-64
passes host Clang but `kova check cmd/desktop` reports `1 == 2` (`c-header`).
The header reader also lacks `__GCC_ATOMIC_INT_LOCK_FREE`. `audio.h` uses
Clang/GCC atomic builtins and checks the native compiler's macro where defined;
the release x86-64 queue compiles to ordinary loads and stores, not libatomic.
