// A stand-in for the Kova game, for working on the platform alone (build.py --fake). Never shipped.
#include "swarm_api.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define N 12000
#define CELL 1.6f
#define G 104
#define R 80.0f
typedef struct { float x, y, vx, vy, s; int kind, fuse, hop, dead; } E;
typedef struct { float x, y, z, vx, vy, vz, life, span, r, g, b, s; } P;
typedef struct { float x, y, r, sp, life, span, str; int hop; } Ring;
struct Game { int zen, kills, most; uint64_t seed; uint32_t rng; E e[N]; int n, total, dead; P p[5000]; int np; Ring ring[128]; int nr; float ev[4096][4]; int nev;
    float px, py, pvx, pvy, face, charge, left, percent, acc, shake, flash, slow, cam_x, cam_y, zoom, t, after, dash, hp; int phase, stage, fired, linger; uint32_t prev; int head[G][G], next[N]; };
static float rnd(struct Game *g) { g->rng ^= g->rng << 13; g->rng ^= g->rng >> 17; g->rng ^= g->rng << 5; return (float)(g->rng >> 8)/16777216.0f; }
static const float WAVE[8][3] = {{1,.85f,.35f},{1,.5f,.12f},{1,.2f,.35f},{1,.12f,.75f},{.65f,.2f,1},{.25f,.4f,1},{.1f,.85f,1},{.35f,1,.75f}};
static void emit(struct Game *g, int k, float x, float y, float s) { if (g->nev < 4096) { float *e = g->ev[g->nev++]; e[0] = (float)k; e[1] = x; e[2] = y; e[3] = s; } }
static void stage(struct Game *g, int s, int phase) {
    g->stage = s; g->phase = phase; g->rng = (uint32_t)(g->seed*7919 + (uint64_t)s*104729 + 1) | 1; g->fired = 0; g->charge = 0; g->left = 40; g->percent = 0; g->dead = 0; g->after = 0; g->hp = 4; g->dash = 1; g->linger = 0;
    g->n = g->total = s >= 8 ? 10000 : 900 + 700*(s - 1); g->px = g->py = g->pvx = g->pvy = 0; g->np = g->nr = 0; g->slow = 1;
    for (int i = 0; i < g->n; i++) { E *e = &g->e[i]; memset(e, 0, sizeof *e); float c = floorf(rnd(g)*7), a = c*.8976f + (rnd(g) - .5f)*.7f, d = 26 + 46*sqrtf(rnd(g)); e->x = d*cosf(a); e->y = d*sinf(a); float q = rnd(g); e->kind = q < .86f ? 1 : q < .97f ? 2 : 3; e->s = e->kind == 1 ? .62f : e->kind == 2 ? .52f : 1.35f; }
}
swarm_game *swarm_new(uint64_t seed) { struct Game *g = calloc(1, sizeof *g); g->seed = seed; stage(g, 3, 0); g->stage = 1; g->zoom = .7f; return (swarm_game *)g; }
void swarm_free(swarm_game *g) { free(g); }
static void burst(struct Game *g, float x, float y, int n, float sp, float s, const float *c) { for (int i = 0; i < n && g->np < 5000; i++) { float a = rnd(g)*6.2832f, v = sp*(.3f + .7f*rnd(g)); g->p[g->np++] = (P){ x, y, .5f, v*cosf(a), v*sinf(a), v*.5f*rnd(g), 0, .3f + .4f*rnd(g), c[0], c[1], c[2], s }; } }
static void ring(struct Game *g, float x, float y, float sp, float span, float str, int hop) { if (g->nr < 128) g->ring[g->nr++] = (Ring){ x, y, .5f, sp, 0, span, str, hop }; }
static void step(struct Game *g, float mx, float my, uint32_t b) {
    const float dt = 1/60.0f; g->t += dt;
    int bot = g->phase == 0 || (b & SWARM_BTN_AUTO); int start = (b & SWARM_BTN_START) && !(g->prev & SWARM_BTN_START); int fire = (b & SWARM_BTN_FIRE) != 0;
    if (start && g->phase != 1 && g->phase != 3) { int s = g->phase == 0 ? 1 : g->phase == 4 ? g->stage + 1 : g->phase == 5 ? 1 : g->stage; stage(g, s, 1); emit(g, SWARM_EV_START, 0, 0, 1); }
    if (g->zen && g->phase == 4 && g->after > 4) { stage(g, g->stage + 1, 1); emit(g, SWARM_EV_START, 0, 0, 1); emit(g, SWARM_EV_WAVE, 0, 0, 1); }
    int live = !g->fired;
    if (bot) { float a = g->t*.55f, tx = 26*cosf(a), ty = 20*sinf(a*1.3f); mx = (tx - g->px)*.2f; my = (ty - g->py)*.2f; fire = live && 40 - g->left > 10.5f && 40 - g->left < 11.8f; }
    float l = sqrtf(mx*mx + my*my); if (l > 1) { mx /= l; my /= l; }
    g->dash = fminf(1, g->dash + dt/1.3f); if (live && (b & SWARM_BTN_DASH) && g->dash >= 1) { g->dash = 0; g->px += mx*7; g->py += my*7; emit(g, SWARM_EV_DASH, g->px, g->py, 1); }
    float sp = fire ? 8 : 15; g->pvx += (mx*sp - g->pvx)*.18f; g->pvy += (my*sp - g->pvy)*.18f;
    if (live) { g->px += g->pvx*dt; g->py += g->pvy*dt; } float pr = sqrtf(g->px*g->px + g->py*g->py); if (pr > R - 2) { g->px *= (R - 2)/pr; g->py *= (R - 2)/pr; }
    if (l > .05f) g->face = atan2f(g->pvy, g->pvx);
    int boom = 0;
    if (live && (g->phase == 0 || g->phase == 1)) { g->left -= dt; if (fire) g->charge = fminf(1, g->charge + dt/1.25f); else if (g->charge > 0) boom = 1; if (g->left <= 0) boom = 1; }
    if (boom) { float reach = 3 + 8*g->charge; g->fired = 1; if (g->phase) g->phase = 3; g->linger = 40; for (int i = 0; i < g->n; i++) { E *e = &g->e[i]; float dx = e->x - g->px, dy = e->y - g->py, d = sqrtf(dx*dx + dy*dy); if (d < reach) { e->fuse = 1 + (int)(d*1.5f); e->hop = 0; } }
        ring(g, g->px, g->py, reach*4.2f, .5f, 1 + g->charge, 0); burst(g, g->px, g->py, 60, 28, .24f, WAVE[0]); g->flash = .5f; g->shake = .5f; emit(g, SWARM_EV_DETONATE, g->px, g->py, g->charge); g->charge = 0; }
    for (int y = 0; y < G; y++) for (int x = 0; x < G; x++) g->head[y][x] = -1;
    #define CI(v) ((int)((v)/CELL + G/2) < 0 ? 0 : (int)((v)/CELL + G/2) >= G ? G - 1 : (int)((v)/CELL + G/2))
    for (int i = 0; i < g->n; i++) { int cx = CI(g->e[i].x), cy = CI(g->e[i].y); g->next[i] = g->head[cy][cx]; g->head[cy][cx] = i; }
    int kills = 0;
    for (int i = 0; i < g->n; i++) { E *e = &g->e[i]; int cx = CI(e->x), cy = CI(e->y);
        if (e->fuse > 0 && --e->fuse == 0) { e->dead = 1; kills++; g->dead++; float reach = e->kind == 3 ? 6 : 2.5f; const float *c = WAVE[(e->hop/3)%8]; burst(g, e->x, e->y, e->kind == 3 ? 40 : 6, 14, .2f, c); if (e->kind == 3 || rnd(g) < .1f) ring(g, e->x, e->y, e->kind == 3 ? 26 : 9, .4f, .7f, e->hop); emit(g, SWARM_EV_KILL, e->x, e->y, e->kind == 3 ? 1 : .3f);
            int q = (int)(reach/CELL) + 1; for (int y = cy - q; y <= cy + q; y++) for (int x = cx - q; x <= cx + q; x++) if (x >= 0 && y >= 0 && x < G && y < G) for (int j = g->head[y][x]; j >= 0; j = g->next[j]) { E *o = &g->e[j]; float dx = o->x - e->x, dy = o->y - e->y, d = sqrtf(dx*dx + dy*dy); if (!o->fuse && !o->dead && d < reach) { o->fuse = 3 + (int)(d*1.8f); o->hop = e->hop + 1; } } continue; }
        if (e->fuse) continue;
        float dx = g->px - e->x, dy = g->py - e->y, d = sqrtf(dx*dx + dy*dy) + .01f, v = e->kind == 1 ? 10 : e->kind == 2 ? 14 : 7, ax = dx/d*v, ay = dy/d*v; if (d < 7 && live) { ax = -dy/d*v - dx/d*4; ay = dx/d*v - dy/d*4; } if (!live) { ax *= .2f; ay *= .2f; }
        for (int y = cy - 1; y <= cy + 1; y++) for (int x = cx - 1; x <= cx + 1; x++) if (x >= 0 && y >= 0 && x < G && y < G) for (int j = g->head[y][x], k = 0; j >= 0 && k < 10; j = g->next[j], k++) if (j != i) { float ox = e->x - g->e[j].x, oy = e->y - g->e[j].y, q = ox*ox + oy*oy + .01f; if (q < 2.1f) { float w = (2.1f - q)*9; ax += ox*w; ay += oy*w; } }
        e->vx += (ax - e->vx)*.06f; e->vy += (ay - e->vy)*.06f; e->x += e->vx*dt; e->y += e->vy*dt; float er = sqrtf(e->x*e->x + e->y*e->y); if (er > R - 1) { e->x *= (R - 1)/er; e->y *= (R - 1)/er; } }
    int m = 0; for (int i = 0; i < g->n; i++) if (!g->e[i].dead) g->e[m++] = g->e[i];
    g->n = m;
    if (g->fired) { g->percent = 100.0f*(float)g->dead/(float)g->total; if (kills) g->linger = 40; else if (g->linger > 0) g->linger--; g->after += dt;
        if (!g->linger && g->phase == 3) { g->phase = g->zen || g->percent >= 60 ? 4 : 2; if (g->zen) { g->after = 0; g->kills += g->dead; if (g->dead > g->most) g->most = g->dead; } emit(g, SWARM_EV_RESULT, 0, 0, g->percent/100); } if (g->phase == 0 && !g->linger && g->after > 5) stage(g, 3, 0); }
    if (kills > 25) g->shake = fmaxf(g->shake, .45f);
    g->shake *= .94f; g->flash *= .88f; g->slow = g->fired && g->after < .35f ? .35f : g->slow + (1 - g->slow)*.05f;
    for (int i = 0; i < g->np;) { P *p = &g->p[i]; p->life += dt; if (p->life > p->span) { *p = g->p[--g->np]; continue; } p->vx *= .95f; p->vy *= .95f; p->vz -= .3f; p->x += p->vx*dt; p->y += p->vy*dt; p->z = fmaxf(0, p->z + p->vz*dt); i++; }
    for (int i = 0; i < g->nr;) { Ring *r = &g->ring[i]; r->life += dt; r->r += r->sp*dt; if (r->life > r->span) { *r = g->ring[--g->nr]; continue; } i++; }
    float z = g->fired ? .62f : .85f; g->zoom += (z - g->zoom)*.04f; g->cam_x += (g->px*.9f - g->cam_x)*.08f; g->cam_y += (g->py*.9f - g->cam_y)*.08f; g->prev = b;
}
void swarm_frame(swarm_game *gg, float dt, float mx, float my, float ax, float ay, uint32_t b) { struct Game *g = (struct Game *)gg; (void)ax; (void)ay; g->acc += fminf(dt, .1f)*g->slow; while (g->acc >= 1/60.0f - 1e-5f) { g->acc -= 1/60.0f; step(g, mx, my, b); } }
uint64_t swarm_instances(swarm_game *gg, float *o, uint64_t len) { struct Game *g = (struct Game *)gg; uint64_t n = 0;
    #define ADD(...) do { if (n + 10 <= len) { float v[10] = { __VA_ARGS__ }; memcpy(o + n, v, 40); n += 10; } } while (0)
    if (!g->fired) ADD(g->px, g->py, 0, g->face, .85f, 0, .45f, .95f, 1, .4f + g->charge);
    if (g->charge > 0) ADD(g->px, g->py, 0, 0, 3 + 8*g->charge, 7, .4f, .9f, 1, g->charge);
    for (int i = 0; i < g->nr; i++) { Ring *r = &g->ring[i]; const float *c = WAVE[(r->hop/3)%8]; ADD(r->x, r->y, 0, 0, r->r, 5, c[0], c[1], c[2], r->str*(1 - r->life/r->span)); }
    for (int i = 0; i < g->n; i++) { E *e = &g->e[i]; float c[3] = { e->kind == 1 ? 1 : e->kind == 2 ? .7f : 1, e->kind == 1 ? .12f : e->kind == 2 ? .25f : .3f, e->kind == 1 ? .6f : e->kind == 2 ? 1 : .2f }, gl = .45f; if (e->fuse) { memcpy(c, WAVE[(e->hop/3)%8], 12); gl = 2; } ADD(e->x, e->y, 0, atan2f(e->vy, e->vx), e->s, (float)e->kind, c[0], c[1], c[2], gl); }
    for (int i = 0; i < g->np; i++) { P *p = &g->p[i]; ADD(p->x, p->y, p->z, atan2f(p->vy, p->vx), p->s, 4, p->r, p->g, p->b, 1.5f*(1 - p->life/p->span)); } return n; }
uint64_t swarm_hud(swarm_game *gg, float *o, uint64_t len) { struct Game *g = (struct Game *)gg; float h[32] = { (float)g->phase, (float)g->dead*10, 0, (float)g->dead, 0, 1, g->charge, g->hp, 4, (float)g->stage, (float)g->n, g->t, g->dash, g->cam_x, g->cam_y, g->zoom, g->shake, g->slow, g->flash, R, fminf(1, (40 - g->left)/40), g->percent, g->zen ? 0 : 60, g->left, (float)g->zen, (float)(g->kills + (g->phase == 3 ? g->dead : 0)), (float)(g->phase == 3 && g->dead > g->most ? g->dead : g->most), (float)(g->zen ? g->stage%6 : 0), (float)(g->zen ? g->stage%4 : 0), 0, g->zen && g->phase == 4 ? fmaxf(0, 4 - g->after) : 0, (float)g->total }; uint64_t n = len < 32 ? len : 32; memcpy(o, h, n*4); return n; }
uint64_t swarm_events(swarm_game *gg, float *o, uint64_t len) { struct Game *g = (struct Game *)gg; uint64_t n = (uint64_t)g->nev*4; if (n > len) n = len; memcpy(o, g->ev, n*4); g->nev = 0; return n; }
void swarm_start_stage(swarm_game *gg, uint32_t s) { struct Game *g = (struct Game *)gg; stage(g, (int)s, 1); emit(g, SWARM_EV_START, 0, 0, 1); }
void swarm_start_zen(swarm_game *gg, uint64_t seed, uint32_t round) { struct Game *g = (struct Game *)gg; g->seed = seed; g->zen = 1; g->kills = g->most = 0; stage(g, (int)round, 1); emit(g, SWARM_EV_WAVE, 0, 0, 1); }
void swarm_title(swarm_game *gg) { struct Game *g = (struct Game *)gg; g->zen = 0; stage(g, 3, 0); }
uint64_t swarm_hash(swarm_game *gg) { struct Game *g = (struct Game *)gg; uint64_t h = 1469598103934665603u; const unsigned char *p = (void *)g->e; for (size_t i = 0; i < sizeof(E)*(size_t)g->n; i++) h = (h ^ p[i])*1099511628211u; return h; }
