#ifdef __EMSCRIPTEN__
#include <emscripten.h>

// Kova 2a2158f44 links its JSPI task scheduler even for a synchronous C
// program, via this wakeup import. We have no tasks or waits. Fail loudly
// if that changes rather than silently losing a wakeup. See AUDIO.md.
void kova_js_turn(void) { __builtin_trap(); }

// Kova's opaque-object ABI: create hands out one owner, drop takes it back.
extern void *create_page(void);
extern void close_page(void *);
extern void drop_page(void *);
static void finish_page(void *page) {
    emscripten_cancel_main_loop();
    close_page(page);
    drop_page(page);
}
#endif

static inline void page_run(void (*start)(void *), void (*frame)(void *),
                            void (*visibility)(void *, bool)) {
#ifdef __EMSCRIPTEN__
    void *page = create_page();
    start(page);
    // Keeps Emscripten (including raylib's gamepad listeners) alive after
    // main returns. No simulated infinite loop or borrowed stack locals.
    emscripten_set_main_loop_arg(frame, page, 0, 0);
    EM_ASM({
        Module['watchPage'](wasmTable.get($1).bind(null, $0),
                            wasmTable.get($2).bind(null, $0));
    }, page, visibility, finish_page);
#endif
}
