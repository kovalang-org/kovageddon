// While the chain runs nothing is drawn for the picture: its best moment is kept as a list of instances, which costs one memcpy.
// In the result's calm that list is drawn once more, sharp and with a camera of its own, so every screen gives the same picture.
// To look at one: swarm --stage 8 --auto --seed 122 --result out.png. What it costs: --perf.
#include "picture.h"
#include "hud.h"
#include "swarm_api.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROWS 48000
#define CALM .25f               // seconds into the result
enum { WATCH, OPEN, DRAWN, READ, DONE };
static struct { float rows[ROWS*INST]; int n, shocks; float shock[FX_SHOCKS*4]; View v; float score, x, y, r, t; int state, phase; } P;
int picture_keeps;

static bool foe(int k) { return (k >= SWARM_KIND_CHASER && k <= SWARM_KIND_BRUTE) || k == SWARM_KIND_SHIELDED; }
// How good this moment looks: much fire, with much of the swarm still around it.
static void watch(const float *in, int n, const View *v, bool any) {
    float w = 0, x = 0, y = 0, r = 0, near = 0; if (n > ROWS) n = ROWS;
    for (int i = 0; i < n; i++) { const float *p = in + i*INST; if ((int)p[5] == KIND_FIRE) { float k = p[4]*p[4]*p[10]*(1 - p[9]); w += k; x += k*p[0]; y += k*p[1]; } }
    if (w < 1 && !any) return;
    if (w < 1) { w = 1; x = v->cam_x; y = v->cam_y; } else { x /= w; y /= w; }
    for (int i = 0; i < n; i++) {
        const float *p = in + i*INST; float dx = p[0] - x, dy = p[1] - y, d = dx*dx + dy*dy; int kind = (int)p[5];
        if (kind == KIND_FIRE) r += p[4]*p[4]*p[10]*(1 - p[9])*d; else if (foe(kind) && d < 35*35) near++;
    }
    const float score = powf(w, .6f)*sqrtf((near + 60)*(fminf(sqrtf(r/w), 9) + 1)); if (!any && score < P.score*1.05f) return;
    P.score = score; P.x = x; P.y = y; P.r = sqrtf(r/w); P.n = n; P.v = *v; memcpy(P.rows, in, (size_t)n*INST*4);
    P.shocks = fx.shocks; memcpy(P.shock, fx.shock, sizeof P.shock); render_keep_waves(); picture_keeps++;
}
static void draw(const float *hud, double zen_total) {
    static HudSeg segs[HUD_MAX_SEGS]; int n = hud_picture(segs, PICTURE_W, PICTURE_H, hud, zen_total);
    View v = P.v; const float tall = fminf(fmaxf(P.r*5, 40), 80);
    v.zoom = 44/tall; v.cam_x = P.x - .19f*tall*PICTURE_W/PICTURE_H; v.cam_y = P.y + .03f*tall;
    v.shake = v.dt = v.hurt = v.drain = v.danger = 0; v.dim = 1; v.flash = .35f; v.ca = .002f;
    FxOut now = fx; fx.hits = 0; fx.shocks = P.shocks; memcpy(fx.shock, P.shock, sizeof P.shock);
    render_picture(&v, P.rows, P.n, segs, n); fx = now;
#ifndef __EMSCRIPTEN__
    if (render_timed) { double ms = 0; render_timing(); for (int i = 0; i < PASSES; i++) ms += render_ms[i]; printf("the picture for sharing: GPU %.2f ms, once; its moment was kept %d times\n", ms, picture_keeps); }
#endif
}
unsigned char *picture_step(const float *hud, double zen_total, const float *inst, int count, const View *v, float dt) {
    const int phase = (int)hud[SWARM_HUD_PHASE]; const bool res = phase == SWARM_PHASE_FAILED || phase == SWARM_PHASE_CLEARED || phase == SWARM_PHASE_FINISHED;
    if (phase != P.phase) {
        P.phase = phase; P.t = 0; if (P.state > WATCH && P.state < DONE) render_picture_close();      // the next round came first
        P.state = WATCH; if (!res) { P.score = 0; P.n = 0; if (phase == SWARM_PHASE_CHAIN) picture_keeps = 0; }
    }
    if (phase == SWARM_PHASE_CHAIN) watch(inst, count, v, false);
    if (!res || P.state == DONE) return NULL;
    P.t += dt;
    // One thing a frame, so that no frame is long.
    if (P.state == WATCH) { if (P.t < CALM) return NULL; if (!P.n) watch(inst, count, v, true); render_picture_open(PICTURE_W, PICTURE_H); P.state = OPEN; }
    else if (P.state == OPEN) { draw(hud, zen_total); P.state = DRAWN; }
    else if (P.state == DRAWN) { unsigned char *px = render_picture_read(); if (px) P.state = READ; return px; }
    else { render_picture_close(); P.state = DONE; }
    return NULL;
}
