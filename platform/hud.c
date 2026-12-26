// All text is a stroke font drawn as capsules (the glyphs below are original to this project): sharp at any
// size, no font file, and the glow comes from the same distance field.
#include "hud.h"
#include "draw.h"
#include "swarm_api.h"
#include "world.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// Points are digit pairs on a grid 4 wide and 6 high, y down. A space joins, a comma lifts the pen.
static const char *GLYPH[128] = {
    ['0']="10 30 41 45 36 16 05 01 10", ['1']="02 20 26", ['2']="01 10 30 41 42 06 46", ['3']="01 10 30 41 42 33 44 45 36 16 05,13 33",
    ['4']="36 30 04 44", ['5']="40 00 03 33 44 45 36 16 05", ['6']="41 30 10 01 05 16 36 45 44 33 03", ['7']="00 40 41 16",
    ['8']="13 02 01 10 30 41 42 33 13 04 05 16 36 45 44 33", ['9']="05 16 36 45 41 30 10 01 02 13 43",
    ['A']="06 01 10 30 41 46,04 44", ['B']="00 30 41 42 33 03,33 44 45 36 06 00", ['C']="41 30 10 01 05 16 36 45", ['D']="00 30 41 45 36 06 00",
    ['E']="40 00 06 46,03 33", ['F']="40 00 06,03 33", ['G']="41 30 10 01 05 16 36 45 43 23", ['H']="00 06,40 46,03 43", ['I']="00 06",
    ['J']="40 45 36 16 05", ['K']="00 06,40 03 46", ['L']="00 06 46", ['M']="06 00 23 40 46", ['N']="06 00 46 40", ['O']="10 30 41 45 36 16 05 01 10",
    ['P']="06 00 30 41 42 33 03", ['Q']="10 30 41 45 36 16 05 01 10,34 46", ['R']="06 00 30 41 42 33 03,23 46", ['S']="41 30 10 01 02 13 33 44 45 36 16 05",
    ['T']="00 40,20 26", ['U']="00 05 16 36 45 40", ['V']="00 26 40", ['W']="00 16 23 36 40", ['X']="00 46,40 06", ['Y']="00 23 40,23 26", ['Z']="00 40 06 46",
    ['.']="06 06", [',']="16 07", [':']="02 02,05 05", ['-']="03 33", ['+']="03 43,21 25", ['/']="06 40", ['!']="00 04,06 06", ['\'']="00 01", ['#']="11 15,31 35,02 42,04 44",
    ['%']="06 40,01 10 21 12 01,25 34 45 36 25", ['?']="01 10 30 41 42 23 24,26 26",
};
static float adv(char c) {
    switch (c) { case ' ': return 3; case 'I': case '.': case ':': case '!': case '\'': return 0; case ',': return 1; case '1': return 2; case '-': return 3; default: return 4; }
}
static HudSeg *out; static int n;
static const Col RED = {1,.20f,.30f};

void seg(float x0, float y0, float x1, float y1, float half, float glow, float shadow, Col c, float a) {
    if (n >= HUD_MAX_SEGS || a <= .003f) return;
    out[n++] = (HudSeg){ x0, y0, x1, y1, half, glow, shadow, 0, c.r, c.g, c.b, a > 1 ? 1 : a };
}
#define GAP 1.75f
float text_width(const char *s, float size) { float w = 0; for (const char *p = s; *p; p++) w += adv(*p) + (p[1] ? GAP : 0); return w*size/6; }
void text(const char *s, float x, float y, float size, float ax, float weight, float glow, Col c, float a) {
    float u = size/6; x -= text_width(s, size)*ax; float half = fmaxf(size*weight*.5f, .65f);
    for (const char *p = s; *p; p++) {
        const char *g = GLYPH[(unsigned char)*p & 127]; float px = 0, py = 0; bool pen = false;
        for (; g && *g; ) {
            if (*g == ',') { pen = false; g++; continue; }
            if (*g == ' ') { g++; continue; }
            float qx = x + (float)(g[0] - '0')*u, qy = y + (float)(g[1] - '0')*u; g += 2;
            if (pen) seg(px, py, qx, qy, half, glow, .55f, c, a);
            px = qx; py = qy; pen = true;
        }
        x += (adv(*p) + GAP)*u;
    }
}
void arc(float cx, float cy, float r, float a0, float a1, float half, float glow, Col c, float a) {
    int k = 36; float px = cx + r*cosf(a0), py = cy + r*sinf(a0);
    for (int i = 1; i <= k; i++) { float t = a0 + (a1 - a0)*(float)i/(float)k, x = cx + r*cosf(t), y = cy + r*sinf(t); seg(px, py, x, y, half, glow, .2f, c, a); px = x; py = y; }
}

static struct { int phase; float since, shown, tick, burst; bool passed, now, introduced; float bx; double total, mark; } S = { -1 };
float hud_percent_shown(void) { return S.shown; }
bool hud_target_passed(void) { return S.now; }

static void percent_block(const HudIn *in, float cy, float size, float alpha, bool line, float target) {
    const float W = (float)in->w; char b[16]; snprintf(b, sizeof b, "%.1f", S.shown); if (S.shown >= 99.95f) strcpy(b, "100");
    float maxw = W*.88f; char full[20]; snprintf(full, sizeof full, "%s%%", b); float w = text_width("88.8%", size); if (w > maxw) size *= maxw/w;
    size *= 1 + .07f*S.tick + .10f*S.burst;
    Col c = S.passed ? mixc(AMBER, WHITE, .25f + .6f*S.burst) : mixc(WHITE, CYAN, .25f);
    // digits keep their place while they spin: lay out from the widest form
    float num = size, sign = size*.46f, total = text_width(b, num) + num*.22f + text_width("%", sign), x = W*.5f - total*.5f;
    text(b, x, cy - size*.5f, num, 0, .135f, size*.13f, c, alpha);
    text("%", x + text_width(b, num) + num*.22f, cy - size*.5f, sign, 0, .15f, size*.08f, c, alpha);
    if (!line) return;
    float L = fminf(W*.8f, size*5.4f), x0 = W*.5f - L*.5f, y = cy + size*.82f, th = fmaxf(size*.030f, 1.2f), p = S.shown/100;
    seg(x0, y, x0 + L, y, th*.5f, 0, .5f, DIM, .35f*alpha);
    if (p > .002f) { seg(x0, y, x0 + L*p, y, th*1.5f, size*.08f, .5f, c, alpha); seg(x0 + L*p, y, x0 + L*p, y, th*3, size*.14f, .3f, WHITE, alpha); }
    float tx = x0 + L*target/100, k = size*.15f; char t[24]; snprintf(t, sizeof t, "TARGET %.0f%%", target);
    if (!S.passed) { seg(tx, y - k, tx, y + k, th*1.1f, size*.05f, .5f, AMBER, alpha); text(t, tx, y + k*1.7f, fmaxf(size*.19f, 9), .5f, .14f, size*.03f, AMBER, alpha*.9f); }
    else if (S.burst > .01f) {                                       // the line has been crossed: it flies apart
        float t1 = 1 - S.burst;
        for (int i = 0; i < 18; i++) { float a = (float)i*.349f + .17f, r0 = size*(.10f + 1.0f*ease(t1)*(.6f + .4f*sinf((float)i*7))), r1 = r0 + size*.22f*S.burst; seg(tx + r0*cosf(a), y + r0*sinf(a), tx + r1*cosf(a), y + r1*sinf(a), th*1.2f*S.burst + .5f, size*.05f, 0, i%3 ? AMBER : WHITE, alpha*S.burst); }
        arc(tx, y, size*(.1f + 1.5f*ease(t1)), 0, 6.2832f, th*1.4f*S.burst + .4f, size*.05f, AMBER, alpha*S.burst*.8f);
    }
}

// 12430 becomes 12,430. Whole numbers up to 2^53 are exact.
static const char *grouped(char *b, double v) {
    char d[32]; int k = snprintf(d, sizeof d, "%.0f", v), m = 0;
    for (int i = 0; i < k; i++) { if (i && (k - i)%3 == 0) b[m++] = ','; b[m++] = d[i]; }
    b[m] = 0; return b;
}
// Counters: every digit has the same width, so a running number stands still.
static float number_width(const char *s, float size) { float w = 0; for (; *s; s++) w += (*s == '1' ? 4 : adv(*s)) + (s[1] ? GAP : 0); return w*size/6; }
static void number(const char *s, float x, float y, float size, float max_w, float weight, float glow, Col c, float a) {   // centred on x
    float w = number_width(s, size); if (w > max_w) { y += size*.5f*(1 - max_w/w); size *= max_w/w; w = max_w; }
    x -= w*.5f;
    for (; *s; s++) { char one[2] = { *s, 0 }; text(one, x + (*s == '1' ? size/6 : 0), y, size, 0, weight, glow, c, a); x += ((*s == '1' ? 4 : adv(*s)) + GAP)*size/6; }
}
static Col accent(void) { return (Col){ world.accent[0], world.accent[1], world.accent[2] }; }

// Zen's running count: percent_block's feel, with the best blast so far where the target would be.
static void count_block(const HudIn *in, float cy, float size, float alpha, bool result) {
    const float W = (float)in->w; char b[40] = "+"; grouped(b + result, floor((double)S.shown + .5));
    float full = number_width(result ? "+8,888" : "8,888", size); if (full > W*.80f) size *= W*.80f/full;
    float z = size*(1 + .07f*S.tick + .10f*S.burst); Col c = S.passed ? mixc(AMBER, WHITE, .25f + .6f*S.burst) : mixc(WHITE, accent(), .25f);
    number(b, W*.5f, cy - z*.5f, z, W*.88f, .135f, z*.13f, c, alpha);
    float y = cy + size*.80f, small = fmaxf(size*.19f, 9);
    if (!result && S.mark > 0 && !S.passed) { char t[48] = "BEST "; grouped(t + 5, S.mark); text(t, W*.5f, y, small, .5f, .14f, size*.03f, AMBER, alpha*.8f); }
    if (S.burst > .01f) {                                            // the best is beaten: the word flies apart
        float t = 1 - S.burst, th = fmaxf(size*.030f, 1.2f);
        for (int i = 0; i < 24; i++) { float v = (float)i*.2618f + .1f, r0 = size*(.5f + 1.5f*ease(t)*(.7f + .3f*sinf((float)i*7))), r1 = r0 + size*.25f*S.burst; seg(W*.5f + r0*1.8f*cosf(v), cy + r0*sinf(v), W*.5f + r1*1.8f*cosf(v), cy + r1*sinf(v), th*1.2f*S.burst + .5f, size*.05f, 0, i%3 ? AMBER : WHITE, alpha*S.burst); }
    }
}

static const char *NAME[9] = { "", "FIRST CONTACT", "THREE PACKS", "HEAVIES", "DARTERS", "TWO SWARMS", "SHIELDS", "THE RING", "TEN THOUSAND" };
// Lands with a hit: too big for a moment, its two colours still apart. split is how much of that stays.
static void slam(const char *s, float x, float y, float size, float ax, float max_w, float t, float split, Col c, float a) {
    if (t <= 0) return;
    float w = text_width(s, size); if (w > max_w) { y += size*.5f*(1 - max_w/w); size *= max_w/w; w = max_w; }
    float k = expf(-t*13), z = size*(1 + .5f*k), off = size*(.022f*split + .35f*k), side = a*clamp01(t*12)*.85f*fmaxf(split, k); y -= (z - size)*.5f; x += w*(.5f - ax);
    text(s, x - off, y, z, .5f, .15f, size*.14f, MAG, side); text(s, x + off, y, z, .5f, .15f, size*.14f, CYAN, side);
    text(s, x, y, z, .5f, split > 0 ? .10f : .14f, split > 0 ? 0 : size*.2f, c, a*clamp01(t*12));
}
// What you are up against: the stage, its name, its number, its price. Upright the words stand above and below the
// arena, on a wide screen beside it: nothing covers the swarm.
static void intro(const HudIn *in, int stage, float target, bool tall, float U) {
    const float W = (float)in->w, H = (float)in->h, t = in->intro, gone = clamp01((t - in->times->push)/.45f), a = 1 - smooth(gone), fly = 1 + .35f*gone*gone;
    const int foes = in->intro_foes, all = (int)in->hud[SWARM_HUD_ENEMIES]; const bool done = foes >= all;
    char num[16], b[32]; if (foes >= 1000) snprintf(num, sizeof num, "%d,%03d", foes/1000, foes%1000); else snprintf(num, sizeof num, "%d", foes);
    char full[16]; if (all >= 1000) snprintf(full, sizeof full, "%d,%03d", all/1000, all%1000); else snprintf(full, sizeof full, "%d", all);
    const char *name = stage >= 1 && stage <= 8 ? NAME[stage] : "";
    float ax = tall ? .5f : 0, x = tall ? W*.5f : W*.06f - W*.10f*gone*gone, max_w = W*(tall ? .86f : .345f)*fly, seen = clamp01((t - in->times->count)*10), beat = done ? expf(-(t - in->times->counted)*8) : 0;
    float big = (tall ? U*10 : U*13)*fly, digits = (tall ? U*11 : U*17)*fly, w = text_width(full, digits); if (w > max_w) digits *= max_w/w;
    float label = U*(tall ? 4.2f : 5)*fly, y1 = tall ? fmaxf(H*.5f - U*64, U*INTRO_TOP) - U*64*(fly - 1) : H*.5f - U*33*fly, y2 = tall ? fminf(H*.5f + U*42, H - U*INTRO_BELOW) + U*42*(fly - 1) : H*.5f + U*1*fly;
    snprintf(b, sizeof b, "STAGE %d", stage); slam(b, x, y1, label, ax, max_w, t, 0, AMBER, a);
    w = text_width(name, big); if (w > max_w) big *= max_w/w;
    slam(name, x, y1 + label*1.9f, big, ax, max_w, t - .10f, 1, WHITE, a);
    // the digits keep the place of the whole number while they run
    float z = digits*(1 + .10f*beat), x0 = x - text_width(full, digits)*ax + (text_width(full, digits) - text_width(num, z))*(tall ? .5f : 0);
    text(num, x0, y2 - (z - digits)*.5f, z, 0, .14f, digits*(.10f + .16f*beat), done ? mixc(WHITE, MAG, .5f*beat) : mixc(MAG, WHITE, .30f), a*seen);
    text("HOSTILES", x, y2 + digits + label*1.15f, label, ax, .14f, 0, done ? WHITE : mixc(MAG, WHITE, .3f), a*seen);
    snprintf(b, sizeof b, "TAKE %.0f%%", target); slam(b, x, y2 + digits + label*3.4f, label*1.35f, ax, max_w, t - in->times->counted - .06f, 0, AMBER, a);
}

// Zen's: the number of the swarm and its count, in the same place. It is over before anyone could read more.
static void intro_zen(const HudIn *in, int swarm, bool tall, float U) {
    const float W = (float)in->w, H = (float)in->h, t = in->intro, gone = clamp01((t - in->times->push)/.35f), a = 1 - smooth(gone), fly = 1 + .35f*gone*gone;
    const bool done = in->intro_foes >= (int)in->hud[SWARM_HUD_ENEMIES]; char b[40], all[40]; grouped(all, in->hud[SWARM_HUD_ENEMIES]);
    float size = (tall ? U*13 : U*15)*fly, w = number_width(all, size), max_w = W*(tall ? .86f : .345f)*fly; if (w > max_w) { size *= max_w/w; w = max_w; }
    float x = tall ? W*.5f : W*.06f + w*.5f - W*.10f*gone*gone, y = tall ? fmaxf(H*.5f - U*62, U*INTRO_TOP) : H*.5f - U*16*fly, label = U*(tall ? 3.4f : 4)*fly, beat = done ? expf(-(t - in->times->counted)*8) : 0;
    snprintf(b, sizeof b, "SWARM %d", swarm); text(b, tall ? x : x - w*.5f, y, label, tall ? .5f : 0, .14f, label*.2f, accent(), a*clamp01(t*12));
    grouped(b, in->intro_foes); number(b, x, y + label*2.0f - size*.05f*beat, size*(1 + .10f*beat), W, .14f, size*(.10f + .16f*beat), mixc(accent(), WHITE, done ? 1 - .4f*beat : .5f), a*clamp01((t - in->times->count)*14));
}

static float unit(int w, int h) { return fminf((float)h/100, (float)w/82); }
static bool stacked(int w, int h) { return (float)h > (float)w*1.1f || (float)w < unit(w, h)*130; }
int hud_choices(int w, int h, bool paused, HudBox o[5]) {
    const float W = (float)w, H = (float)h, U = unit(w, h); const bool one = stacked(w, h);
    if (one) for (int i = 0; i < 2; i++) o[i] = (HudBox){ W*.5f - U*36, H - U*(8.5f + 12.5f*(float)(2 - i) + 2*(float)(1 - i)), U*72, U*12.5f };   // one above the other, clear of the page's link
    else for (int i = 0; i < 2; i++) o[i] = (HudBox){ W*.5f + (i ? U*1.5f : -U*63.5f), H - U*21, U*62, U*13 };
    if (!paused) return 2;
    float up = o[0].y - H*(one ? .35f : .40f), wide = one ? U*72 : U*96, each = (wide - U*4)/3; o[0].y -= up; o[1].y -= up;
    for (int i = 0; i < 3; i++) o[2 + i] = (HudBox){ W*.5f - wide*.5f + (each + U*2)*(float)i, o[1].y + o[1].h + U*3, each, U*10 };
    return 5;
}
int hud_choice_step(int w, int h, bool paused, int at, int dx, int dy) {
    if (!paused) return dx > 0 || dy > 0;
    const bool one = stacked(w, h); const int d = dx ? dx : dy;
    if (at >= 2) return dx ? (at + dx < 2 ? 2 : at + dx > 4 ? 4 : at + dx) : dy > 0 ? at : one || at == 4 ? 1 : 0;
    if (dy > 0 && (at == 1 || !one)) return one ? 2 : at ? 4 : 2;
    return dy < 0 && !one ? at : d > 0;
}
HudBox hud_corner(int w, int h, float left, float top) { float U = unit(w, h); return (HudBox){ left + U*2.6f, top + U*2.6f, U*6, U*6 }; }
bool hud_corner_shown(int phase, bool zen, bool in_intro, bool paused) { return !paused && phase != SWARM_PHASE_TITLE && (zen || !in_intro); }

static void choice(const HudIn *in, HudBox b, const char *name, const char *sub, const char *score, const char *more, Col c, bool on, float pulse) {
    const float U = b.h/12.5f, x = b.x + U*3.6f, right = b.x + b.w - U*3.6f; const bool touch = in->device == DEVICE_TOUCH;
    float lit = on ? 1 : touch ? .55f : 0;                           // a finger has nothing to choose first: both are ready
    fill(b.x, b.y, b.w, b.h, U*2.4f, BLACK, .78f); if (lit > 0) fill(b.x + U*.4f, b.y + U*.4f, b.w - U*.8f, b.h - U*.8f, U*2.1f, c, .16f*lit);
    box(b.x, b.y, b.w, b.h, U*2.4f, U*(.13f + .13f*lit), mixc(DIM, c, .35f + .65f*lit), on ? .7f + .3f*pulse : .8f);
    text(name, x, b.y + U*2.85f, U*3.6f, 0, .15f, U*(.5f + .9f*lit), mixc(DIM, c, .45f + .55f*lit), 1);
    text(sub, x, b.y + U*8.1f, U*2.0f, 0, .13f, 0, WHITE, .72f + .23f*lit);
    float room = right - x - text_width(name, U*3.6f) - U*2.4f, s = U*2.0f, w = text_width(score, s); if (w > room) s *= room/w;
    text(score, right, b.y + U*2.7f, s, 1, .14f, 0, WHITE, .95f); text(more, right, b.y + U*5.5f, U*1.35f, 1, .13f, 0, DIM, .95f);
}
static void corner(const HudIn *in) {
    HudBox b = hud_corner(in->w, in->h, in->safe_left, in->safe_top); float cx = b.x + b.w*.5f, cy = b.y + b.h*.5f, k = b.w*.15f, line = fmaxf(b.w*.022f, .8f);
    arc(cx, cy, b.w*.44f, 0, 6.2832f, line, 0, DIM, .65f); for (int i = -1; i <= 1; i += 2) seg(cx + k*.62f*(float)i, cy - k, cx + k*.62f*(float)i, cy + k, line*1.9f, 0, .4f, WHITE, .85f);
}
static void toggle(HudBox b, const char *name, bool on, bool here, float U) {
    fill(b.x, b.y, b.w, b.h, U*2, BLACK, .78f); if (here) fill(b.x + U*.4f, b.y + U*.4f, b.w - U*.8f, b.h - U*.8f, U*1.7f, CYAN, .14f);
    box(b.x, b.y, b.w, b.h, U*2, U*(here ? .24f : .13f), here ? CYAN : DIM, here ? 1 : .7f); float cx = b.x + b.w*.5f;
    text(name, cx, b.y + U*2.2f, U*1.5f, .5f, .13f, 0, WHITE, .9f); text(on ? "ON" : "OFF", cx, b.y + U*5.3f, U*2.3f, .5f, .15f, on ? U*.7f : 0, on ? CYAN : DIM, on ? 1 : .8f);
}
static void pause_screen(const HudIn *in, int stage, bool zen, bool touch, float U) {
    HudBox at[5]; hud_choices(in->w, in->h, true, at); float cx = (float)in->w*.5f, y = at[0].y; char b[96], num[40];
    text("PAUSED", cx, y - U*18, U*7, .5f, .14f, U*1.6f, WHITE, 1);
    if (zen) snprintf(b, sizeof b, "SWARM %d.  %s KILLS", stage, grouped(num, in->zen_total)); else snprintf(b, sizeof b, "STAGE %d.  TARGET %.0f%%", stage, in->hud[SWARM_HUD_TARGET]);
    text(b, cx, y - U*7, U*2, .5f, .13f, 0, DIM, 1);
    choice(in, at[0], "RESUME", "GO ON WHERE YOU WERE.", "", "", CYAN, !touch && in->pick == 0, 1);
    choice(in, at[1], "QUIT", zen ? "TO THE TITLE. NOTHING IS LOST." : "TO THE TITLE.", "", "", AMBER, !touch && in->pick == 1, 1);
    static const char *const SWITCH[3] = { "MUSIC", "SOUND", "SCREEN SHAKE" }; for (int i = 0; i < 3; i++) toggle(at[2 + i], SWITCH[i], !(in->off & 1 << i), !touch && in->pick == 2 + i, U);
}

int hud_build(HudSeg *o, const HudIn *in) {
    out = o; n = 0;
    const float *h = in->hud; int phase = (int)h[SWARM_HUD_PHASE], stage = (int)h[SWARM_HUD_WAVE];
    const float W = (float)in->w, H = (float)in->h, U = unit(in->w, in->h), cx = W*.5f; char b[96], num[40]; const bool zen = h[SWARM_HUD_MODE] == SWARM_MODE_ZEN;
    bool tall = H > W*1.1f;
    if (*in->fps) text(in->fps, U*3, H - U*2.6f, U*1.3f, 0, .13f, 0, WHITE, .85f);
    if (phase != S.phase) { if (phase == SWARM_PHASE_CHAIN || phase == SWARM_PHASE_HERD) { S.shown = 0; S.passed = false; S.burst = 0; S.mark = in->zen_best; } if (phase == SWARM_PHASE_HERD) S.total = in->zen_total; S.phase = phase; S.since = 0; S.introduced = false; } else S.since += in->dt;
    float target = h[SWARM_HUD_TARGET], pct = h[SWARM_HUD_PERCENT];
    const float goal = zen ? h[SWARM_HUD_CHAIN] : pct, one = zen ? 100/fmaxf(h[SWARM_HUD_SWARM], 1) : 1;
    S.now = false;
    if (phase == SWARM_PHASE_CHAIN || phase >= SWARM_PHASE_CLEARED || phase == SWARM_PHASE_FAILED) {
        float was = S.shown; S.shown += (goal - S.shown)*(1 - expf(-in->dt*14)); if ((goal - S.shown)*one < .05f) S.shown = goal;
        S.tick = fmaxf(S.tick*expf(-in->dt*10), clamp01((S.shown - was)*one*.9f));
        if (!S.passed && (zen ? S.mark > 0 && S.shown > S.mark : target > 0 && S.shown >= target)) { S.passed = S.now = true; S.burst = 1; }
    }
    S.burst = fmaxf(0, S.burst - in->dt*1.25f);
    float in_a = ease(S.since*3.5f), pulse = .72f + .28f*sinf(in->time*4.2f);
    const bool touch = in->device == DEVICE_TOUCH, gamepad = in->device == DEVICE_PAD; const char *go = touch ? "TAP" : gamepad ? "PRESS A" : "SPACE OR CLICK";

    static const char *const LOGO = "KOVAGEDDON";
    if (in->card) {                                                  // the picture that links to the page show
        const float sz = W*.87f/text_width(LOGO, 1), y = H*.07f, off = sz*.028f;
        text(LOGO, cx - off, y, sz, .5f, .15f, sz*.17f, MAG, .85f); text(LOGO, cx + off, y, sz, .5f, .15f, sz*.17f, CYAN, .85f); text(LOGO, cx, y, sz, .5f, .085f, 0, WHITE, 1);
        text("ONE BLAST. KILL THEM ALL.", cx, y + sz*1.36f, U*5.2f, .5f, .15f, U*.7f, WHITE, 1); return n;
    }
    if (in->paused) { pause_screen(in, stage, zen, touch, U); if (in->muted) text("MUTED", U*4, H - U*5.5f, U*1.3f, 0, .13f, 0, DIM, .6f); return n; }
    if (phase == SWARM_PHASE_TITLE) {
        bool flat = !tall && H < 520;                                // a phone on its side: every line counts
        float sz = fminf(H*(flat ? .17f : .19f), W*(tall ? .90f : .72f)/text_width(LOGO, 1)), y = H*(tall ? .11f : .10f), g = sinf(in->time*1.3f)*.5f + .5f, off = sz*(.022f + .012f*g);
        text(LOGO, cx - off, y, sz*1.0f, .5f, .15f, sz*.17f, MAG, .85f); text(LOGO, cx + off, y, sz, .5f, .15f, sz*.17f, CYAN, .85f); text(LOGO, cx, y, sz, .5f, .085f, 0, WHITE, 1);
        text("ONE BLAST. KILL THEM ALL.", cx, y + sz*1.45f, U*2.5f, .5f, .13f, U*.7f, WHITE, .95f);
        HudBox at[5]; hud_choices(in->w, in->h, false, at); float top = y + sz*1.45f + U*6, room = at[0].y - U*(touch ? 5 : 3) - top;
        float gh = fminf(room, tall && touch ? W*.95f : H*.34f); n += swarm_guide(in->device, cx, top + (room - gh)*.5f, W*.94f, gh, tall, in->time, out + n, HUD_MAX_SEGS - n);
        char score[48] = ""; const char *more = "";
        if (in->best_average > 0) { snprintf(score, sizeof score, "AVERAGE: %.1f%%", in->best_average); more = "HIGHSCORE"; }
        else if (in->best_stage > 0) { snprintf(score, sizeof score, "STAGE %d: %.1f%%", in->best_stage, in->best_pct); more = "HIGHSCORE"; }
        choice(in, at[0], "CHALLENGE", "8 STAGES. HOW GOOD ARE YOU?", score, more, AMBER, !touch && in->choice == 0, pulse);
        score[0] = 0; more = ""; if (in->zen_total > 0) { grouped(score, in->zen_total); more = "TOTAL KILLS"; }
        choice(in, at[1], "ZEN", "ENDLESS BLASTING.", score, more, CYAN, !touch && in->choice == 1, pulse);
    } else if (in->in_intro) {
        S.since = 0; S.introduced = true; if (zen) intro_zen(in, stage, tall, U); else intro(in, stage, target, tall, U);
    } else if (phase == SWARM_PHASE_HERD) {
        if (!S.introduced && S.since < 1.3f) { snprintf(b, sizeof b, zen ? "SWARM %d" : "STAGE %d", stage); text(b, cx, H*.24f, U*4.2f, .5f, .14f, U*1.2f, WHITE, in_a*clamp01((1.3f - S.since)*1.6f)); }
        float m = U*4, a = in_a, left = fmaxf(h[SWARM_HUD_TIME_LEFT], 0), urgent = clamp01((10 - left)/10), sz = U*2.0f;
        float beat = left < 10 ? expf(-6*(ceilf(left) - left > 0 ? 1 - (left - floorf(left)) : 0)) : 0;
        snprintf(b, sizeof b, left < 10 ? "%.1f" : "%.0f", left < 10 ? left : ceilf(left));
        const float ml = in->safe_left + U*11, mt = m + in->safe_top; const Col late = zen ? AMBER : RED;   // right of the pause button; Zen has no red
        if (zen) {                                                   // the total has the middle, the clock steps aside
            number(grouped(num, S.total), cx, mt - m*.2f, U*5.4f, W - U*46, .135f, U*1.3f, mixc(WHITE, accent(), .25f), a); text("TOTAL KILLS", cx, mt + U*6.4f, U*1.4f, .5f, .13f, 0, DIM, a);
            text("TIME", W - m, mt, sz*.8f, 1, .13f, 0, DIM, a); text(b, W - m, mt + sz*1.35f, sz*1.7f*(1 + .2f*beat*urgent), 1, .14f, U*.6f, mixc(WHITE, late, urgent), a);
        } else {
            text(b, cx, mt - m*.2f, U*(5.4f + 1.2f*beat*urgent), .5f, .135f, U*1.3f, mixc(WHITE, late, urgent), a);
            text("TARGET", W - m, mt, sz*.8f, 1, .13f, 0, DIM, a); snprintf(b, sizeof b, "%.0f%%", target); text(b, W - m, mt + sz*1.35f, sz*1.7f, 1, .14f, U*.6f, AMBER, a);
        }
        text(zen ? "SWARM" : "STAGE", ml, mt, sz*.8f, 0, .13f, 0, DIM, a); snprintf(b, sizeof b, "%d", stage); text(b, ml, mt + sz*1.35f, sz*1.7f, 0, .14f, U*.6f, WHITE, a);
        float ch = clamp01(h[SWARM_HUD_CHARGE]), da = clamp01(h[SWARM_HUD_DASH]), y = H - m*1.1f, L = fminf(U*42, W*.62f), x0 = cx - L/2;
        if (tall) y -= U*8;                                          // clear of thumbs and browser bars
        seg(x0, y, x0 + L, y, U*.22f, 0, .4f, DIM, .30f*a);
        if (ch > .005f) { Col cc = mixc(CYAN, AMBER, ch); seg(x0, y, x0 + L*ch, y, U*.55f, U*(1 + 1.6f*ch), .3f, cc, a); if (ch > .99f) seg(x0, y, x0 + L, y, U*.55f, U*2.8f, .3f, WHITE, a*(.5f + .5f*sinf(in->time*26))*.6f); }
        int hm = (int)h[SWARM_HUD_HEALTH_MAX], hp = (int)ceilf(h[SWARM_HUD_HEALTH]); if (hm > 12) { hp = (int)ceilf(10.0f*(float)hp/(float)hm); hm = 10; }
        for (int i = 0; i < hm; i++) { float x = x0 + U*(.6f + 3.0f*(float)i); bool on = i < hp; seg(x, y - U*2.4f, x + U*1.7f, y - U*2.4f, U*.42f, on ? U*.8f : 0, .4f, on ? (hp == 1 ? late : CYAN) : DIM, on ? a*(hp == 1 ? pulse : 1) : .22f*a); }
        seg(x0 + L - U*9, y - U*2.4f, x0 + L, y - U*2.4f, U*.16f, 0, .3f, DIM, .3f*a); seg(x0 + L - U*9*da, y - U*2.4f, x0 + L, y - U*2.4f, U*.30f, da >= 1 ? U*.8f : 0, .3f, WHITE, (da >= 1 ? .9f : .45f)*a);
        if (in->kept) text(touch ? "STILL CHARGED. HOLD, THEN LET GO." : "STILL CHARGED.  HOLD AGAIN, THEN LET GO.", cx, y - U*9, U*1.8f, .5f, .13f, U*.4f, AMBER, .95f);
        else if (stage <= 1 && S.since < 7) { float f = clamp01(7 - S.since); text(touch ? "GATHER THEM. HOLD, THEN LET GO." : gamepad ? "GATHER THEM.  HOLD A, THEN LET GO." : "GATHER THEM.  HOLD CLICK, THEN LET GO.", cx, y - U*9, U*1.8f, .5f, .13f, U*.4f, WHITE, .9f*f*a); }
    } else if (phase == SWARM_PHASE_CHAIN) {
        if (zen) count_block(in, H*(tall ? .115f : .070f), fminf(H*.080f, W*.12f), clamp01(S.since*5), false);
        else percent_block(in, H*(tall ? .115f : .070f), fminf(H*.080f, W*.12f), clamp01(S.since*5), true, target);   // at the top edge: the picture belongs to the blast
    } else if (zen) {
        float grow = ease(S.since*2.2f), y0 = H*(tall ? .115f : .070f), s0 = fminf(H*.080f, W*.12f), y1 = H*(tall ? .29f : .27f), sz = fminf(H*.20f, W*.17f), y = y1 + sz*.72f + U*2.6f, a = in_a;   // below the comma's tail
        if (S.since > .4f) { S.total += (in->zen_total - S.total)*(1 - exp(-in->dt*5)); if (in->zen_total - S.total < .5) S.total = in->zen_total; }
        count_block(in, y0 + (y1 - y0)*grow, s0 + (sz - s0)*grow, 1, true);
        snprintf(b, sizeof b, "%.1f%% OF SWARM %d", pct, stage); text(b, cx, y, U*2.0f, .5f, .13f, 0, WHITE, a*.9f);
        if (in->new_best) text("NEW BEST BLAST", cx, y + U*4.6f, U*2.7f, .5f, .14f, U*1.1f, AMBER, a*(.6f + .4f*pulse));
        else { char t[56] = "BEST BLAST "; grouped(t + 11, in->zen_best); text(t, cx, y + U*4.8f, U*1.7f, .5f, .13f, 0, DIM, a*.9f); }
        number(grouped(num, floor(S.total + .5)), cx, y + U*11.5f, U*6, W*.8f, .135f, U*1.2f, mixc(WHITE, accent(), .45f), a); text("TOTAL KILLS", cx, y + U*19.4f, U*1.5f, .5f, .13f, 0, DIM, a);
        snprintf(b, sizeof b, "NEXT SWARM IN %.0f", fmaxf(ceilf(h[SWARM_HUD_NEXT_IN]), 1)); text(b, cx, H - U*(tall ? 26 : 17), U*2.1f, .5f, .14f, U*.8f, accent(), clamp01((S.since - .4f)*4)*.9f);
    } else {
        bool ok = phase != SWARM_PHASE_FAILED;
        float grow = ease(S.since*2.2f), y0 = H*(tall ? .115f : .070f), s0 = fminf(H*.080f, W*.12f);
        percent_block(in, y0 + (H*(tall ? .30f : .33f) - y0)*grow, s0 + (H*.24f - s0)*grow, 1, false, target);
        float sz = fminf(H*.24f, W*.17f), y = H*(tall ? .30f : .33f) + sz*.5f + U*4.5f, a = in_a;
        if (phase == SWARM_PHASE_FINISHED) text("THE SWARM IS GONE", cx, y, U*3.2f, .5f, .14f, U*1.2f, AMBER, a);
        else { snprintf(b, sizeof b, ok ? "STAGE %d CLEARED" : "STAGE %d", stage); text(b, cx, y, U*3.2f, .5f, .14f, U*1.1f, ok ? AMBER : WHITE, a); }
        if (!ok) snprintf(b, sizeof b, "%.1f%% SHORT OF %.0f%%", fmaxf(target - pct, .1f), target); else if (h[SWARM_HUD_AVERAGE] > 0) snprintf(b, sizeof b, "8/8,  %.1f%% AVERAGE", h[SWARM_HUD_AVERAGE]); else snprintf(b, sizeof b, "WITH ONE BLAST");
        text(b, cx, y + U*5.4f, U*1.9f, .5f, .13f, 0, ok ? WHITE : MAG, a*.95f);
        if (in->new_best && ok) text("NEW BEST", cx, y + U*9.4f, U*1.7f, .5f, .14f, U*.8f, CYAN, a*pulse);
        snprintf(b, sizeof b, "%s TO %s", go, phase == SWARM_PHASE_FINISHED ? "PLAY AGAIN" : ok ? "GO ON" : "RETRY");
        text(b, cx, H - U*(tall ? 26 : 17), U*2.7f, .5f, .14f, U*1.1f, CYAN, clamp01((S.since - .4f)*4)*pulse);
    }
    if (in->stick_on && phase == SWARM_PHASE_HERD && !in->in_intro) { arc(in->stick[0], in->stick[1], U*8, 0, 6.2832f, U*.12f, 0, DIM, .45f); seg(in->stick[2], in->stick[3], in->stick[2], in->stick[3], U*2.4f, U, 0, CYAN, .35f); }
    if (touch && phase == SWARM_PHASE_HERD && !in->in_intro) { float x = W - U*10, y = H - U*(tall ? 34 : 28), da = clamp01(h[SWARM_HUD_DASH]); arc(x, y, U*5.5f, -1.5708f, -1.5708f + 6.2832f*da, U*.2f, da >= 1 ? U*.8f : 0, WHITE, da >= 1 ? .7f : .35f); text("DASH", x, y - U*.8f, U*1.6f, .5f, .13f, 0, WHITE, .75f); }
    if (hud_corner_shown(phase, zen, in->in_intro, false)) corner(in);
    if (in->muted) text("MUTED", U*4, H - U*5.5f, U*1.3f, 0, .13f, 0, DIM, .6f);
    return n;
}

// Convex, filled in rows a pixel apart.
static void poly(const float *p, int k, float x, float y, float u, Col c) {
    float lo = 1e9f, hi = -1e9f; for (int i = 0; i < k; i++) { lo = fminf(lo, p[i*2 + 1]*u); hi = fmaxf(hi, p[i*2 + 1]*u); }
    for (float at = lo + .5f; at <= hi - .4f; at += 1) {
        float l = 1e9f, r = -1e9f;
        for (int i = 0; i < k; i++) { const float *a = p + i*2, *b = p + (i + 1)%k*2; float ay = a[1]*u, by = b[1]*u; if ((ay <= at) == (by <= at)) continue; float q = (a[0] + (b[0] - a[0])*(at - ay)/(by - ay))*u; l = fminf(l, q); r = fmaxf(r, q); }
        if (r - l > .8f) seg(x + l + .7f, y + at, x + r - .7f, y + at, .8f, 0, 0, c, 1);
    }
}
static void kova_icon(float x, float y, float size) {                // the paths of #made in web/shell.html
    static const float K[4][8] = { {14,11,24,11,24,20,14,30}, {14,34,24,44,24,53,14,53}, {38,11,52,11,33.5f,29.5f,26.5f,22.5f}, {26.5f,41.5f,33.5f,34.5f,52,53,38,53} }, D[8] = { 17,32,24,25,31,32,24,39 };
    const float u = size/42; for (int i = 0; i < 4; i++) poly(K[i], 4, x - 14*u, y - 11*u, u, WHITE);
    poly(D, 4, x - 14*u, y - 11*u, u, (Col){ .91f,.27f,.17f });
}
// The blast has the right side, the words the left: the score, whose it is, and where to beat it.
int hud_picture(HudSeg *o, int w, int h, const float *hd, double zen_total) {
    out = o; n = 0; const float W = (float)w, H = (float)h, U = H/100, m = U*8; const bool zen = hd[SWARM_HUD_MODE] == SWARM_MODE_ZEN, ok = hd[SWARM_HUD_PHASE] != SWARM_PHASE_FAILED;
    char b[64], c[64], num[40]; const float pct = hd[SWARM_HUD_PERCENT]; const char *unit = zen ? "KILLS" : "%";
    if (zen) grouped(b, hd[SWARM_HUD_CHAIN]); else if (pct >= 99.95f) strcpy(b, "100"); else snprintf(b, sizeof b, "%.1f", pct);
    if (zen) snprintf(c, sizeof c, "ZEN:  %s TOTAL KILLS", grouped(num, zen_total)); else if (hd[SWARM_HUD_AVERAGE] > 0) snprintf(c, sizeof c, "8/8  AVERAGE %.1f%%", hd[SWARM_HUD_AVERAGE]); else snprintf(c, sizeof c, "STAGE %d%s", (int)hd[SWARM_HUD_WAVE], ok ? " CLEARED" : "");
    const Col hot = zen ? mixc(WHITE, accent(), .25f) : ok ? mixc(AMBER, WHITE, .3f) : mixc(WHITE, CYAN, .25f), line = zen ? accent() : ok ? AMBER : WHITE;
    float size = U*30, ls = U*8.5f, ts = U*7; const float us = zen ? .34f : .46f, gap = zen ? .24f : .22f, off = ls*.028f, small = U*3.7f;
    float all = text_width(b, size) + size*gap + text_width(unit, size*us), room = W*.56f; if (all > room) { size *= room/all; all = room; }
    const float x = m + size*.07f, y = H*.52f - size*.5f, ly = m*.95f, ty = y + size + U*(zen ? 8 : 6.5f), by = H - m*.8f - small; if (text_width(c, ts) > room) ts *= room/text_width(c, ts);
    // dark behind them, softly
    seg(x + size*.2f, y + size*.5f, x + all - size*.4f, y + size*.5f, size*.3f, size*.42f, 1, BLACK, .9f); seg(m, ty + ts*.5f, m + text_width(c, ts), ty + ts*.5f, ts*.5f, U*7, 1, BLACK, .9f);
    seg(m, ly + ls*.5f, m + text_width("KOVAGEDDON", ls), ly + ls*.5f, ls*.5f, U*7, 1, BLACK, .9f); seg(0, H, W, H, U*9, U*7, 1, BLACK, 1);
    text("KOVAGEDDON", m - off, ly, ls, 0, .15f, ls*.17f, MAG, .85f); text("KOVAGEDDON", m + off, ly, ls, 0, .15f, ls*.17f, CYAN, .85f); text("KOVAGEDDON", m, ly, ls, 0, .085f, 0, WHITE, 1);
    text(b, x, y, size, 0, .14f, size*.12f, hot, 1); text(unit, x + text_width(b, size) + size*gap, zen ? y + size*(1 - us) : y, size*us, 0, .15f, size*.07f, hot, 1);
    text(c, m, ty, ts, 0, .14f, ts*.2f, line, 1);
    text("GAMES.KOVALANG.ORG/KOVAGEDDON", m, by, small, 0, .145f, 0, WHITE, 1); text("BUILT WITH KOVA", W - m, by, small, 1, .145f, 0, WHITE, 1);
    const float icon = small*1.7f; kova_icon(W - m - text_width("BUILT WITH KOVA", small) - icon*1.35f, by + small*.5f - icon*.5f, icon); return n;
}
#define TAU 6.2831853f
void box(float x, float y, float w, float h, float r, float half, Col c, float a) {
    seg(x + r, y, x + w - r, y, half, 0, .3f, c, a); seg(x + r, y + h, x + w - r, y + h, half, 0, .3f, c, a);
    seg(x, y + r, x, y + h - r, half, 0, .3f, c, a); seg(x + w, y + r, x + w, y + h - r, half, 0, .3f, c, a);
    arc(x + r, y + r, r, TAU*.5f, TAU*.75f, half, 0, c, a); arc(x + w - r, y + r, r, TAU*.75f, TAU, half, 0, c, a);
    arc(x + w - r, y + h - r, r, 0, TAU*.25f, half, 0, c, a); arc(x + r, y + h - r, r, TAU*.25f, TAU*.5f, half, 0, c, a);
}
void fill(float x, float y, float w, float h, float r, Col c, float a) {
    r = fminf(r, fminf(w, h)*.5f); int k = (int)ceilf(h/r); if (k < 2) k = 2;
    for (int i = 0; i < k; i++) { float v = y + r + (h - 2*r)*(float)i/(float)(k - 1); seg(x + r, v, x + w - r, v, r, 0, 0, c, a); }
}
