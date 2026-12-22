#include "world.h"
#include "swarm_api.h"

World world;
// Palette 0. The others keep the brightness of each of these and change its hue.
static const World BLUE = {
    { .0009f, .0017f, .0052f }, { .05f, .10f, .20f }, { .0045f, .014f, .034f }, { .10f, .62f, 1 }, { .0060f, .0105f, .0260f },
    { .020f, .055f, .125f }, { .02f, .10f, .20f }, { .16f, .03f, .14f }, { .35f, .60f, 1 }, { .0008f, .0013f, .0036f }, { .35f, .92f, 1 },
};
// Hue of the dark parts, of the rim, of every other column's windows, of the words. The largest channel is 1.
static const float HUE[SWARM_PALETTES][4][3] = {
    { { 0 } },                                                                                  // violet to magenta: blue, above
    { { .62f, .14f, 1 }, { .80f, .22f, 1 }, { 1, .30f, .55f }, { .84f, .62f, 1 } },             // lime to teal: violet
    { { .04f, .72f, 1 }, { .06f, .85f, 1 }, { .10f, 1, .55f }, { .45f, .95f, 1 } },             // orange to red: deep sea
    { { 1, .36f, .10f }, { 1, .50f, .10f }, { 1, .12f, .20f }, { 1, .76f, .40f } },             // blue to indigo: embers
    { { .26f, .20f, 1 }, { .38f, .30f, 1 }, { .85f, .15f, 1 }, { .72f, .72f, 1 } },             // yellow to amber: indigo
    { { .05f, 1, .52f }, { .12f, 1, .58f }, { .10f, .55f, 1 }, { .50f, 1, .78f } },             // pink to crimson: emerald
};

static void tint(float *out, const float *from, const float *hue) {
    float top = from[0] > from[1] ? from[0] : from[1]; if (from[2] > top) top = from[2];
    for (int i = 0; i < 3; i++) out[i] = top*hue[i];
}
static World make(int p) {
    if (p <= 0 || p >= SWARM_PALETTES) return BLUE;
    World w; const float (*h)[3] = HUE[p];
    tint(w.floor, BLUE.floor, h[0]); tint(w.sheen, BLUE.sheen, h[0]); tint(w.grid, BLUE.grid, h[0]); tint(w.face, BLUE.face, h[0]); tint(w.edge, BLUE.edge, h[0]);
    tint(w.window_a, BLUE.window_a, h[0]); tint(w.sky, BLUE.sky, h[0]); tint(w.dust, BLUE.dust, h[1]); tint(w.rim, BLUE.rim, h[1]); tint(w.window_b, BLUE.window_b, h[2]); tint(w.accent, BLUE.accent, h[3]);
    return w;
}
void world_step(int palette, float dt) {
    static World from; static int to = -1; static float t = 1;
    if (palette != to) { t = to < 0 ? 1 : 0; from = world; to = palette; }
    t = dt <= 0 || t + dt*2 > 1 ? 1 : t + dt*2;
    World w = make(to); float k = t*t*(3 - 2*t); const float *a = (const float *)&from, *b = (const float *)&w; float *o = (float *)&world;
    for (unsigned i = 0; i < sizeof world/sizeof(float); i++) o[i] = t >= 1 ? b[i] : a[i] + (b[i] - a[i])*k;
}
