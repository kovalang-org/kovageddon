// The same driver for native and wasm32: prints what the probe library returns.
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct World World;
World *probe_new(uint64_t seed);
void probe_free(World *w);
uint64_t probe_lists(World *w, uint64_t n);
uint64_t probe_text(World *w, uint8_t *out, uint64_t out_len);
uint64_t probe_maps(World *w, uint64_t n);
int64_t probe_enums(const World *w, float *out, uint64_t out_len);
int64_t probe_calls(uint64_t n);
void probe_visit(const World *w, void (*f)(void *, uint64_t, float), void *ctx);
uint64_t probe_floats(const World *w, float *out, uint64_t out_len);
uint64_t probe_double(uint64_t steps);
uint64_t probe_bits(uint64_t a, int32_t b);
uint64_t probe_dispatch(uint32_t n);
uint64_t probe_panic(const World *w, uint32_t kind, uint64_t n);

static void visit(void *ctx, uint64_t id, float x) {
    ++*(int *)ctx;
    printf("visit %" PRIu64 " %a\n", id, x);
}

int main(int argc, char **argv) {
    World *w = probe_new(12345);
    if (argc > 1) {
        const uint32_t kind = (uint32_t)atoi(argv[1]);
        probe_lists(w, 10);
        printf("no panic: %" PRIu64 "\n", probe_panic(w, kind, 5000));
        return 0;
    }
    for (uint64_t n = 1; n <= 20000; n *= 7) printf("lists %" PRIx64 "\n", probe_lists(w, n));
    static uint8_t text[4096];
    const uint64_t len = probe_text(w, text, sizeof text);
    printf("text %" PRIu64 " %.*s\n", len, (int)len, text);
    printf("short %" PRIu64 " null %" PRIu64 "\n", probe_text(w, text, 5), probe_text(w, NULL, 0));
    for (uint64_t n = 10; n <= 10000; n *= 10) printf("maps %" PRIx64 "\n", probe_maps(w, n));
    float areas[4] = {-1, -1, -1, -1};
    printf("enums %" PRId64 "\n", probe_enums(w, areas, 3));
    for (int i = 0; i < 4; i++) printf("area %a\n", areas[i]);
    printf("calls %" PRId64 "\n", probe_calls(300));
    int visits = 0;
    probe_visit(w, visit, &visits);
    printf("visits %d\n", visits);
    static float out[8192];
    const uint64_t n = probe_floats(w, out, 8190);
    uint64_t h = 0;
    for (uint64_t i = 0; i < n; i++) {
        union { float f; uint32_t u; } bits = {out[i]};
        h = (h ^ bits.u) * UINT64_C(0x100000001b3);
        if (i < 12) printf("float %a\n", out[i]);
    }
    printf("floats %" PRIu64 " %" PRIx64 "\n", n, h);
    printf("double %" PRIx64 "\n", probe_double(20000));
    printf("bits %" PRIx64 " %" PRIx64 "\n", probe_bits(UINT64_C(0xfedcba9876543210), -77), probe_bits(3, 250));
    printf("dispatch %" PRIx64 "\n", probe_dispatch(200));
    probe_free(w);
    puts("done");
    return 0;
}
