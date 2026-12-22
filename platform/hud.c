// All text is a stroke font drawn as capsules (the glyphs below are original to this project): sharp at any
// size, no font file, and the glow comes from the same distance field.
#include "hud.h"
#include "draw.h"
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

static struct { int phase; float since, shown, tick, burst; bool passed, now, introduced; float bx; } S = { -1 };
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
    const float W = (float)in->w, H = (float)in->h, t = in->intro, gone = clamp01((t - INTRO_PUSH)/.45f), a = 1 - smooth(gone), fly = 1 + .35f*gone*gone;
    const int foes = in->intro_foes, all = (int)in->hud[SWARM_HUD_ENEMIES]; const bool done = foes >= all;
    char num[16], b[32]; if (foes >= 1000) snprintf(num, sizeof num, "%d,%03d", foes/1000, foes%1000); else snprintf(num, sizeof num, "%d", foes);
    char full[16]; if (all >= 1000) snprintf(full, sizeof full, "%d,%03d", all/1000, all%1000); else snprintf(full, sizeof full, "%d", all);
    const char *name = stage >= 1 && stage <= 8 ? NAME[stage] : "";
    float ax = tall ? .5f : 0, x = tall ? W*.5f : W*.06f - W*.10f*gone*gone, max_w = W*(tall ? .86f : .345f)*fly, seen = clamp01((t - INTRO_COUNT)*10), beat = done ? expf(-(t - INTRO_COUNTED)*8) : 0;
    float big = (tall ? U*10 : U*13)*fly, digits = (tall ? U*11 : U*17)*fly, w = text_width(full, digits); if (w > max_w) digits *= max_w/w;
    float label = U*(tall ? 4.2f : 5)*fly, y1 = tall ? fmaxf(H*.5f - U*64, U*INTRO_TOP) - U*64*(fly - 1) : H*.5f - U*33*fly, y2 = tall ? fminf(H*.5f + U*42, H - U*INTRO_BELOW) + U*42*(fly - 1) : H*.5f + U*1*fly;
    snprintf(b, sizeof b, "STAGE %d", stage); slam(b, x, y1, label, ax, max_w, t, 0, AMBER, a);
    w = text_width(name, big); if (w > max_w) big *= max_w/w;
    slam(name, x, y1 + label*1.9f, big, ax, max_w, t - .10f, 1, WHITE, a);
    // the digits keep the place of the whole number while they run
    float z = digits*(1 + .10f*beat), x0 = x - text_width(full, digits)*ax + (text_width(full, digits) - text_width(num, z))*(tall ? .5f : 0);
    text(num, x0, y2 - (z - digits)*.5f, z, 0, .14f, digits*(.10f + .16f*beat), done ? mixc(WHITE, MAG, .5f*beat) : mixc(MAG, WHITE, .30f), a*seen);
    text("HOSTILES", x, y2 + digits + label*1.15f, label, ax, .14f, 0, done ? WHITE : mixc(MAG, WHITE, .3f), a*seen);
    snprintf(b, sizeof b, "TAKE %.0f%%", target); slam(b, x, y2 + digits + label*3.4f, label*1.35f, ax, max_w, t - INTRO_COUNTED - .06f, 0, AMBER, a);
}

int hud_build(HudSeg *o, const HudIn *in) {
    out = o; n = 0;
    const float *h = in->hud; int phase = (int)h[SWARM_HUD_PHASE], stage = (int)h[SWARM_HUD_WAVE];
    const float W = (float)in->w, H = (float)in->h, U = fminf(H/100, W/82), cx = W*.5f; char b[96];
    bool tall = H > W*1.1f;
    if (phase != S.phase) { if (phase == SWARM_PHASE_CHAIN || phase == SWARM_PHASE_HERD) { S.shown = 0; S.passed = false; S.burst = 0; } S.phase = phase; S.since = 0; S.introduced = false; } else S.since += in->dt;
    float target = h[SWARM_HUD_TARGET], pct = h[SWARM_HUD_PERCENT];
    S.now = false;
    if (phase == SWARM_PHASE_CHAIN || phase >= SWARM_PHASE_CLEARED || phase == SWARM_PHASE_FAILED) {
        float was = S.shown; S.shown += (pct - S.shown)*(1 - expf(-in->dt*14)); if (pct - S.shown < .05f) S.shown = pct;
        S.tick = fmaxf(S.tick*expf(-in->dt*10), clamp01((S.shown - was)*.9f));
        if (!S.passed && target > 0 && S.shown >= target) { S.passed = S.now = true; S.burst = 1; }
    }
    S.burst = fmaxf(0, S.burst - in->dt*1.25f);
    float in_a = ease(S.since*3.5f), pulse = .72f + .28f*sinf(in->time*4.2f);
    const bool touch = in->device == DEVICE_TOUCH, gamepad = in->device == DEVICE_PAD; const char *go = touch ? "TAP" : gamepad ? "PRESS A" : "SPACE OR CLICK";

    if (phase == SWARM_PHASE_TITLE) {
        bool flat = !tall && H < 520;                                // a phone on its side: every line counts
        float sz = fminf(H*(flat ? .17f : .19f), W*.115f), y = H*(tall ? .13f : flat ? .125f : .13f), g = sinf(in->time*1.3f)*.5f + .5f, off = sz*(.022f + .012f*g);
        text("SWARM", cx - off, y, sz*1.0f, .5f, .15f, sz*.17f, MAG, .85f); text("SWARM", cx + off, y, sz, .5f, .15f, sz*.17f, CYAN, .85f); text("SWARM", cx, y, sz, .5f, .085f, 0, WHITE, 1);
        text("ONE BLAST. TAKE THEM ALL.", cx, y + sz*1.45f, U*2.5f, .5f, .13f, U*.7f, WHITE, .95f);
        float yb = H - U*(tall ? 21 : 12.5f), top = y + sz*1.45f + U*(in->best_stage > 0 ? 10.5f : 7), room = yb - U*(tall ? 9 : 5.5f) - top;
        snprintf(b, sizeof b, "%s TO START", go); text(b, cx, yb, U*3.0f, .5f, .14f, U*1.2f, CYAN, pulse);
        float gh = fminf(room, tall && touch ? W*.95f : H*.34f); guide_draw(in->device, cx, top + (room - gh)*.5f, W*.94f, gh, tall, in->time);
        if (in->is_daily) snprintf(b, sizeof b, "DAILY SWARM #%d", in->daily); else snprintf(b, sizeof b, "SEED %d", in->seed);
        text(b, cx, y - U*(flat ? 6 : 7), U*2.1f, .5f, .14f, U*.8f, AMBER, .95f);
        if (in->best_stage > 0) { snprintf(b, sizeof b, "BEST  STAGE %d  %.1f%%", in->best_stage, in->best_pct); text(b, cx, y + sz*1.45f + U*5.2f, U*1.6f, .5f, .13f, 0, DIM, .9f); }
    } else if (in->in_intro) {
        S.since = 0; S.introduced = true; intro(in, stage, target, tall, U);
    } else if (phase == SWARM_PHASE_HERD) {
        if (!S.introduced && S.since < 1.3f) { snprintf(b, sizeof b, "STAGE %d", stage); text(b, cx, H*.24f, U*4.2f, .5f, .14f, U*1.2f, WHITE, in_a*clamp01((1.3f - S.since)*1.6f)); }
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
        if (stage <= 1 && S.since < 7) { float f = clamp01(7 - S.since); text(touch ? "GATHER THEM. HOLD, THEN LET GO." : gamepad ? "GATHER THEM.  HOLD A, THEN LET GO." : "GATHER THEM.  HOLD CLICK, THEN LET GO.", cx, y - U*9, U*1.8f, .5f, .13f, U*.4f, WHITE, .9f*f*a); }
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
    if (in->stick_on && phase == SWARM_PHASE_HERD && !in->in_intro) { arc(in->stick[0], in->stick[1], U*8, 0, 6.2832f, U*.12f, 0, DIM, .45f); seg(in->stick[2], in->stick[3], in->stick[2], in->stick[3], U*2.4f, U, 0, CYAN, .35f); }
    if (touch && phase == SWARM_PHASE_HERD && !in->in_intro) { float x = W - U*10, y = H - U*(tall ? 34 : 28), da = clamp01(h[SWARM_HUD_DASH]); arc(x, y, U*5.5f, -1.5708f, -1.5708f + 6.2832f*da, U*.2f, da >= 1 ? U*.8f : 0, WHITE, da >= 1 ? .7f : .35f); text("DASH", x, y - U*.8f, U*1.6f, .5f, .13f, 0, WHITE, .75f); }
    if (in->muted) text("MUTED", U*4, H - U*5.5f, U*1.3f, 0, .13f, 0, DIM, .6f);
    if (in->paused) text("PAUSED", cx, H*.45f, U*6, .5f, .14f, U*2, WHITE, 1);
    return n;
}
