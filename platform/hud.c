// All text is a stroke font drawn as capsules (the glyphs below are original to this project): sharp at any
// size, no font file, and the glow comes from the same distance field.
#include "hud.h"
#include "swarm_api.h"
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
typedef struct { float r, g, b; } Col;
static const Col CYAN = {.35f,.92f,1}, WHITE = {.93f,.97f,1}, DIM = {.50f,.62f,.78f}, AMBER = {1,.68f,.22f}, RED = {1,.20f,.30f}, MAG = {1,.18f,.62f};

static void seg(float x0, float y0, float x1, float y1, float half, float glow, float shadow, Col c, float a) {
    if (n >= HUD_MAX_SEGS || a <= .003f) return;
    out[n++] = (HudSeg){ x0, y0, x1, y1, half, glow, shadow, 0, c.r, c.g, c.b, a > 1 ? 1 : a };
}
#define GAP 1.75f
static float width(const char *s, float size) { float w = 0; for (const char *p = s; *p; p++) w += adv(*p) + (p[1] ? GAP : 0); return w*size/6; }
// size is the cap height; ax is 0 left, .5 centre, 1 right; weight is the stroke as a share of the height.
static void text(const char *s, float x, float y, float size, float ax, float weight, float glow, Col c, float a) {
    float u = size/6; x -= width(s, size)*ax; float half = fmaxf(size*weight*.5f, .65f);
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
static void arc(float cx, float cy, float r, float a0, float a1, float half, float glow, Col c, float a) {
    int k = 36; float px = cx + r*cosf(a0), py = cy + r*sinf(a0);
    for (int i = 1; i <= k; i++) { float t = a0 + (a1 - a0)*(float)i/(float)k, x = cx + r*cosf(t), y = cy + r*sinf(t); seg(px, py, x, y, half, glow, .2f, c, a); px = x; py = y; }
}
static float ease(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return 1 - (1 - t)*(1 - t)*(1 - t); }
static float clamp01(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
static Col mixc(Col a, Col b, float t) { return (Col){ a.r + (b.r - a.r)*t, a.g + (b.g - a.g)*t, a.b + (b.b - a.b)*t }; }

static struct { int phase; float since, shown, tick, burst; bool passed, now; float bx; } S = { -1 };
float hud_percent_shown(void) { return S.shown; }
bool hud_target_passed(void) { return S.now; }

static void percent_block(const HudIn *in, float cy, float size, float alpha, bool line, float target) {
    const float W = (float)in->w; char b[16]; snprintf(b, sizeof b, "%.1f", S.shown); if (S.shown >= 99.95f) strcpy(b, "100");
    float maxw = W*.88f; char full[20]; snprintf(full, sizeof full, "%s%%", b); float w = width("88.8%", size); if (w > maxw) size *= maxw/w;
    size *= 1 + .07f*S.tick + .10f*S.burst;
    Col c = S.passed ? mixc(AMBER, WHITE, .25f + .6f*S.burst) : mixc(WHITE, CYAN, .25f);
    // digits keep their place while they spin: lay out from the widest form
    float num = size, sign = size*.46f, total = width(b, num) + num*.22f + width("%", sign), x = W*.5f - total*.5f;
    text(b, x, cy - size*.5f, num, 0, .135f, size*.13f, c, alpha);
    text("%", x + width(b, num) + num*.22f, cy - size*.5f, sign, 0, .15f, size*.08f, c, alpha);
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

int hud_build(HudSeg *o, const HudIn *in) {
    out = o; n = 0;
    const float *h = in->hud; int phase = (int)h[SWARM_HUD_PHASE], stage = (int)h[SWARM_HUD_WAVE];
    const float W = (float)in->w, H = (float)in->h, U = fminf(H/100, W/82), cx = W*.5f; char b[96];
    bool tall = H > W*1.1f;
    if (phase != S.phase) { if (phase == SWARM_PHASE_CHAIN || phase == SWARM_PHASE_HERD) { S.shown = 0; S.passed = false; S.burst = 0; } S.phase = phase; S.since = 0; } else S.since += in->dt;
    float target = h[SWARM_HUD_TARGET], pct = h[SWARM_HUD_PERCENT];
    S.now = false;
    if (phase == SWARM_PHASE_CHAIN || phase >= SWARM_PHASE_CLEARED || phase == SWARM_PHASE_FAILED) {
        float was = S.shown; S.shown += (pct - S.shown)*(1 - expf(-in->dt*14)); if (pct - S.shown < .05f) S.shown = pct;
        S.tick = fmaxf(S.tick*expf(-in->dt*10), clamp01((S.shown - was)*.9f));
        if (!S.passed && target > 0 && S.shown >= target) { S.passed = S.now = true; S.burst = 1; }
    }
    S.burst = fmaxf(0, S.burst - in->dt*1.25f);
    float in_a = ease(S.since*3.5f), pulse = .72f + .28f*sinf(in->time*4.2f);
    const char *go = in->touch_seen ? "TAP" : "SPACE OR CLICK";

    if (phase == SWARM_PHASE_TITLE) {
        float sz = fminf(H*.19f, W*.115f), y = H*(tall ? .26f : .22f), g = sinf(in->time*1.3f)*.5f + .5f, off = sz*(.022f + .012f*g);
        text("SWARM", cx - off, y, sz*1.0f, .5f, .15f, sz*.17f, MAG, .85f); text("SWARM", cx + off, y, sz, .5f, .15f, sz*.17f, CYAN, .85f); text("SWARM", cx, y, sz, .5f, .085f, 0, WHITE, 1);
        text("ONE BLAST. TAKE THEM ALL.", cx, y + sz*1.45f, U*2.5f, .5f, .13f, U*.7f, WHITE, .95f);
        float yb = H - U*(tall ? 24 : 21);
        snprintf(b, sizeof b, "%s TO START", go); text(b, cx, yb, U*3.0f, .5f, .14f, U*1.2f, CYAN, pulse);
        if (in->touch_seen) { text("LEFT THUMB MOVES. RIGHT THUMB HOLDS", cx, yb + U*6.6f, U*1.75f, .5f, .13f, 0, DIM, .95f); text("TO CHARGE, LETS GO TO DETONATE", cx, yb + U*10, U*1.75f, .5f, .13f, 0, DIM, .95f); }
        else text(tall ? "MOUSE STEERS. HOLD TO CHARGE. RELEASE." : "STEER WITH THE MOUSE.  HOLD CLICK TO CHARGE.  RELEASE TO DETONATE.", cx, yb + U*6.8f, U*1.7f, .5f, .13f, 0, DIM, .95f);
        if (in->is_daily) snprintf(b, sizeof b, "DAILY SWARM #%d", in->daily); else snprintf(b, sizeof b, "SEED %d", in->seed);
        text(b, cx, y - U*7, U*2.1f, .5f, .14f, U*.8f, AMBER, .95f);
        if (in->best_stage > 0) { snprintf(b, sizeof b, "BEST  STAGE %d  %.1f%%", in->best_stage, in->best_pct); text(b, cx, y + sz*1.45f + U*5.2f, U*1.6f, .5f, .13f, 0, DIM, .9f); }
    } else if (phase == SWARM_PHASE_HERD) {
        float m = U*4, a = in_a, left = fmaxf(h[SWARM_HUD_TIME_LEFT], 0), urgent = clamp01((10 - left)/10), sz = U*2.0f;
        float beat = left < 10 ? expf(-6*(ceilf(left) - left > 0 ? 1 - (left - floorf(left)) : 0)) : 0;
        snprintf(b, sizeof b, left < 10 ? "%.1f" : "%.0f", left < 10 ? left : ceilf(left));
        text(b, cx, m*.8f, U*(5.4f + 1.2f*beat*urgent), .5f, .135f, U*1.3f, mixc(WHITE, RED, urgent), a);
        text("STAGE", m, m, sz*.8f, 0, .13f, 0, DIM, a); snprintf(b, sizeof b, "%d", stage); text(b, m, m + sz*1.35f, sz*1.7f, 0, .14f, U*.6f, WHITE, a);
        text("TARGET", W - m, m, sz*.8f, 1, .13f, 0, DIM, a); snprintf(b, sizeof b, "%.0f%%", target); text(b, W - m, m + sz*1.35f, sz*1.7f, 1, .14f, U*.6f, AMBER, a);
        float ch = clamp01(h[SWARM_HUD_CHARGE]), da = clamp01(h[SWARM_HUD_DASH]), y = H - m*1.1f, L = fminf(U*42, W*.62f), x0 = cx - L/2;
        if (tall) y -= U*8;                                          // clear of thumbs and browser bars
        seg(x0, y, x0 + L, y, U*.22f, 0, .4f, DIM, .30f*a);
        if (ch > .005f) { Col cc = mixc(CYAN, AMBER, ch); seg(x0, y, x0 + L*ch, y, U*.55f, U*(1 + 1.6f*ch), .3f, cc, a); if (ch > .99f) seg(x0, y, x0 + L, y, U*.55f, U*2.8f, .3f, WHITE, a*(.5f + .5f*sinf(in->time*26))*.6f); }
        int hm = (int)h[SWARM_HUD_HEALTH_MAX], hp = (int)ceilf(h[SWARM_HUD_HEALTH]); if (hm > 12) { hp = (int)ceilf(10.0f*(float)hp/(float)hm); hm = 10; }
        for (int i = 0; i < hm; i++) { float x = x0 + U*(.6f + 3.0f*(float)i); bool on = i < hp; seg(x, y - U*2.4f, x + U*1.7f, y - U*2.4f, U*.42f, on ? U*.8f : 0, .4f, on ? (hp == 1 ? RED : CYAN) : DIM, on ? a*(hp == 1 ? pulse : 1) : .22f*a); }
        seg(x0 + L - U*9, y - U*2.4f, x0 + L, y - U*2.4f, U*.16f, 0, .3f, DIM, .3f*a); seg(x0 + L - U*9*da, y - U*2.4f, x0 + L, y - U*2.4f, U*.30f, da >= 1 ? U*.8f : 0, .3f, WHITE, (da >= 1 ? .9f : .45f)*a);
        if (stage <= 1 && S.since < 7) { float f = clamp01(7 - S.since); text(in->touch_seen ? "GATHER THEM. HOLD, THEN LET GO." : "GATHER THEM.  HOLD CLICK, THEN LET GO.", cx, y - U*9, U*1.8f, .5f, .13f, U*.4f, WHITE, .9f*f*a); }
    } else if (phase == SWARM_PHASE_CHAIN) {
        percent_block(in, H*(tall ? .115f : .070f), fminf(H*.080f, W*.12f), clamp01(S.since*5), true, target);   // at the top edge: the picture belongs to the blast
    } else {
        bool ok = phase != SWARM_PHASE_FAILED;
        float grow = ease(S.since*2.2f), y0 = H*(tall ? .115f : .070f), s0 = fminf(H*.080f, W*.12f);
        percent_block(in, y0 + (H*(tall ? .30f : .33f) - y0)*grow, s0 + (H*.24f - s0)*grow, 1, false, target);
        float sz = fminf(H*.24f, W*.17f), y = H*(tall ? .30f : .33f) + sz*.5f + U*4.5f, a = in_a;
        if (phase == SWARM_PHASE_FINISHED) text("THE SWARM IS GONE", cx, y, U*3.2f, .5f, .14f, U*1.2f, AMBER, a);
        else { snprintf(b, sizeof b, ok ? "STAGE %d CLEARED" : "STAGE %d", stage); text(b, cx, y, U*3.2f, .5f, .14f, U*1.1f, ok ? AMBER : WHITE, a); }
        if (!ok) snprintf(b, sizeof b, "%.1f%% SHORT OF %.0f%%", fmaxf(target - pct, .1f), target); else snprintf(b, sizeof b, "WITH ONE BLAST");
        text(b, cx, y + U*5.4f, U*1.9f, .5f, .13f, 0, ok ? WHITE : MAG, a*.95f);
        if (in->new_best && ok) text("NEW BEST", cx, y + U*9.4f, U*1.7f, .5f, .14f, U*.8f, CYAN, a*pulse);
        snprintf(b, sizeof b, "%s TO %s", go, phase == SWARM_PHASE_FINISHED ? "PLAY AGAIN" : ok ? "GO ON" : "RETRY");
        text(b, cx, H - U*(tall ? 26 : 17), U*2.7f, .5f, .14f, U*1.1f, CYAN, clamp01((S.since - .4f)*4)*pulse);
    }
    if (in->stick_on && phase == SWARM_PHASE_HERD) { arc(in->stick[0], in->stick[1], U*8, 0, 6.2832f, U*.12f, 0, DIM, .45f); seg(in->stick[2], in->stick[3], in->stick[2], in->stick[3], U*2.4f, U, 0, CYAN, .35f); }
    if (in->touch && phase == SWARM_PHASE_HERD) { float x = W - U*10, y = H - U*(tall ? 34 : 28), da = clamp01(h[SWARM_HUD_DASH]); arc(x, y, U*5.5f, -1.5708f, -1.5708f + 6.2832f*da, U*.2f, da >= 1 ? U*.8f : 0, WHITE, da >= 1 ? .7f : .35f); text("DASH", x, y - U*.8f, U*1.6f, .5f, .13f, 0, WHITE, .75f); }
    if (in->muted) text("MUTED", U*4, H - U*5.5f, U*1.3f, 0, .13f, 0, DIM, .6f);
    if (in->paused) text("PAUSED", cx, H*.45f, U*6, .5f, .14f, U*2, WHITE, 1);
    return n;
}
