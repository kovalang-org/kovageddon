#ifdef __EMSCRIPTEN__
#include <emscripten.h>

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
