#include "fx.h"
#include "swarm_api.h"
#include <math.h>
#include <stdbool.h>
#include <string.h>

#define MAX_SHARD 3000
#define MAX_FIRE 900
#define MAX_EMBER 3500
#define CG 64

typedef struct { float x, y, z, vx, vy, vz, a, va, tilt, vt, size, life, span, r, g, b, fall; } Bit;
typedef struct { float x, y, z, seed, size, age, span, delay, r, g, b, str, rise; } Fire;
typedef struct { float x, y, r, speed, life, span, str, c[3]; } Shock;
// What a blast is made of, as shares of the first style. rise: how fast fire climbs; fall: gravity on embers; shard_speed: also how long
// they fly; front: shock fronts are drawn as rings, and dense deaths send out more of them.
typedef struct { float fire, fire_span, shard, shard_speed, ember, ember_span, rise, fall, dent, shock; bool front; } Style;
static const Style STYLE[SWARM_STYLES] = {
    { 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, false },
    { .40f, .8f, 3.2f, 1.45f, .7f, 1, 0, 1, 1, 1, false },               // shards
    { .85f, 1.9f, .25f, .8f, 1.5f, 2.2f, 7, -.28f, .8f, .8f, false }, // embers
    { .45f, .8f, .15f, 1, .4f, .8f, 0, 1, 2.2f, 1.7f, true },            // shockwaves
};
static const Style *st = STYLE; static float front_gap;

FxOut fx; float fx_detail = 1;
static Bit shard[MAX_SHARD], ember[MAX_EMBER]; static int nshard, nember;
static Fire fire[MAX_FIRE]; static int nfire;
static Shock shock[FX_SHOCKS]; static int nshock;
static float tint[CG][CG][4];
static uint32_t rs = 1;
#define MAXI 40000
static struct { float x, y, a, lean, speed; int kind; } prev[MAXI]; static int nprev;

static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (float)(rs >> 8)/16777216.0f; }
static float rr(float a, float b) { return a + (b - a)*rnd(); }

void fx_style(int style) { st = STYLE + (style > 0 && style < SWARM_STYLES ? style : 0); }
void fx_reset(uint32_t seed) { rs = seed*2654435761u | 1; nshard = nember = nfire = nshock = nprev = 0; memset(&fx, 0, sizeof fx); }

// The game's events carry no colour, but its sparks and rings do, and they appear where things die.
static void tint_build(const float *in, int n, float arena) {
    memset(tint, 0, sizeof tint);
    for (int i = 0; i < n; i++) {
        const float *p = in + i*SWARM_INSTANCE_FLOATS; int k = (int)p[5]; float w;
        if (k == SWARM_KIND_SPARK) w = p[9]; else if (k == SWARM_KIND_RING) w = p[4] < 6 ? 4*p[9] : 0; else if ((k >= 1 && k <= 3) || k == SWARM_KIND_SHIELDED) w = .01f + (p[9] > 1.2f ? p[9] : 0); else continue;
        int x = (int)((p[0]/arena*.5f + .5f)*CG), y = (int)((p[1]/arena*.5f + .5f)*CG);
        if (x < 0 || y < 0 || x >= CG || y >= CG) continue;
        float *t = tint[y][x]; t[0] += p[6]*w; t[1] += p[7]*w; t[2] += p[8]*w; t[3] += w;
    }
}
static void tint_at(float x, float y, float arena, float *c) {
    int i = (int)((x/arena*.5f + .5f)*CG), j = (int)((y/arena*.5f + .5f)*CG);
    c[0] = 1; c[1] = .45f; c[2] = .15f;
    if (i < 0 || j < 0 || i >= CG || j >= CG || tint[j][i][3] <= 0) return;
    for (int k = 0; k < 3; k++) c[k] = tint[j][i][k]/tint[j][i][3];
}
static void add_fire(float x, float y, float z, float size, float span, float delay, const float *c, float str) {
    if (nfire >= MAX_FIRE) return;
    float rise = st->rise*(.6f + .05f*(float)(nfire%16));
    fire[nfire++] = (Fire){ x, y, z, rnd(), size, 0, span*st->fire_span, delay, c[0], c[1], c[2], str, rise };
}
static void add_bits(Bit *b, int *n, int max, int want, float x, float y, float speed, float size, float span, float fall, const float *c) {
    for (int i = 0; i < want && *n < max; i++) {
        float a = rr(0, 6.2832f), s = speed*rr(.35f, 1), up = speed*rr(.35f, .95f);
        b[(*n)++] = (Bit){ x + rr(-.3f, .3f), y + rr(-.3f, .3f), rr(.4f, 1), s*cosf(a), s*sinf(a), up, a, rr(-14, 14), rr(0, 6), rr(-14, 14), size*rr(.6f, 1.4f), 0, span*rr(.6f, 1.2f), c[0], c[1], c[2], fall };
    }
}
static void add_hit(float x, float y, float r, float s) {
    s *= st->dent;
    for (int i = 0; i < fx.hits; i++) {
        float *h = fx.hit + i*4, dx = h[0] - x, dy = h[1] - y;
        if (dx*dx + dy*dy < 20) { h[3] = fminf(h[3] + s*.35f, .22f*st->dent); return; }
    }
    if (fx.hits < FX_HITS) { float *h = fx.hit + 4*fx.hits++; h[0] = x; h[1] = y; h[2] = r; h[3] = s; }
}
static void add_shock(float x, float y, float speed, float span, float str, const float *c) {
    int j = nshock < FX_SHOCKS ? nshock++ : 0;
    shock[j] = (Shock){ x, y, 1, speed, 0, span, str*st->shock, { c[0], c[1], c[2] } };
}

void fx_events(const float *ev, int n, const float *inst, int count, float arena) {
    int kills = 0;
    for (int i = 0; i < n; i++) if ((int)ev[i*4] == SWARM_EV_KILL) kills++;
    fx.kills = kills;
    if (kills) tint_build(inst, count, arena);
    // A frame with 500 deaths gets fewer, larger blasts rather than 500 small ones.
    float room = 1 - (float)nfire/MAX_FIRE, share = kills > 14 ? 14.0f/(float)kills : 1; share *= .35f + .65f*fx_detail;
    float grow = 1 + .35f*fminf((float)kills/60.0f, 1.6f);
    for (int i = 0; i < n; i++) {
        const float *e = ev + i*4; int k = (int)e[0]; float x = e[1], y = e[2], s = e[3], c[3];
        if (k == SWARM_EV_KILL) {
            tint_at(x, y, arena, c);
            if (rnd() < share*1.4f*st->fire && room > .05f) {
                float sz = (1.55f + 1.6f*s*s)*rr(.8f, 1.25f)*grow;
                add_fire(x, y, 0, sz, rr(.34f, .55f), 0, c, 1);
                if (rnd() < .75f*room) add_fire(x + rr(-1, 1)*sz*.6f, y + rr(-1, 1)*sz*.6f, .3f, sz*rr(.35f, .6f), rr(.28f, .45f), rr(.03f, .09f), c, .9f);
                if (rnd() < .5f*room) add_fire(x + rr(-1, 1)*sz*.7f, y + rr(-1, 1)*sz*.7f, .5f, sz*rr(.25f, .45f), rr(.25f, .4f), rr(.06f, .15f), c, .8f);
            }
            float q = share*(1 - .6f*(float)nshard/MAX_SHARD)*4.5f*st->shard; add_bits(shard, &nshard, MAX_SHARD, (int)(q + rnd()), x, y, (11 + 8*s)*st->shard_speed, .19f + .12f*s, st->shard_speed, 34, c);
            q = share*4*st->ember; add_bits(ember, &nember, MAX_EMBER, (int)(q + rnd()), x, y, 13 + 8*s, .13f, .9f*st->ember_span, 13*st->fall, c);
            if (rnd() < share*1.2f) add_hit(x, y, 2.6f, .045f + .07f*s);
            if (st->front && front_gap <= 0 && nshock < FX_SHOCKS) { add_shock(x, y, 30 + 10*s, .6f, .22f + .2f*s, c); front_gap = .16f; }
        } else if (k == SWARM_EV_DETONATE) {
            const float cy[3] = { .45f, .9f, 1 }, am[3] = { 1, .62f, .22f }, wh[3] = { 1, .9f, .7f }; float q = .35f + .65f*s;
            add_fire(x, y, .5f, 6.5f*q + 1.5f, .75f, 0, am, 1.15f); add_fire(x, y, .8f, 3.6f*q + 1, .5f, 0, wh, 1.2f);
            for (int j = 0; j < 9; j++) { float a = (float)j*.698f + rr(-.3f, .3f), d = 5.2f*q*rr(.6f, 1.1f); add_fire(x + d*cosf(a), y + d*sinf(a), .3f, rr(1.6f, 3)*q + .4f, rr(.4f, .7f), rr(.02f, .14f), j%3 ? am : cy, 1); }
            add_bits(ember, &nember, MAX_EMBER, (int)(130*fx_detail*q) + 20, x, y, 34*q, .2f, 1.4f, 13, am); add_bits(ember, &nember, MAX_EMBER, (int)(50*fx_detail), x, y, 24*q, .16f, 1.1f, 13, cy);
            fx.hurt = 0; add_hit(x, y, 5.5f, .55f*q); add_shock(x, y, 46, .95f, .55f + .6f*s, wh); fx.punch = fx.burst = .5f + .5f*s;
        } else if (k == SWARM_EV_CHAIN) { tint_at(x, y, arena, c); add_shock(x, y, 38, .7f, .25f + .5f*s, c); fx.punch = fmaxf(fx.punch, .2f + .3f*s); }
        else if (k == SWARM_EV_HURT) { fx.hurt = 1; add_hit(x, y, 3, .2f); }
        else if (k == SWARM_EV_DASH) add_hit(x, y, 2, .12f);
        else if (k == SWARM_EV_PICKUP) { const float g[3] = { .5f, 1, .7f }; add_bits(ember, &nember, MAX_EMBER, 24, x, y, 12, .13f, .7f, 13, g); add_hit(x, y, 2.5f, .1f); }
    }
}

static void step_bits(Bit *b, int *n, float dt, float drag) {
    float k = expf(-drag*dt);
    for (int i = 0; i < *n;) {
        Bit *p = b + i; p->life += dt;
        if (p->life >= p->span) { *p = b[--*n]; continue; }
        p->vx *= k; p->vy *= k; p->vz -= p->fall*dt;
        p->x += p->vx*dt; p->y += p->vy*dt; p->z += p->vz*dt; p->a += p->va*dt; p->tilt += p->vt*dt;
        if (p->z < .08f && p->vz < 0) { p->z = .08f; p->vz *= -.42f; p->vx *= .6f; p->vy *= .6f; p->va *= .5f; p->vt *= .5f; }
        i++;
    }
}

void fx_step(float dt, float real) {
    step_bits(shard, &nshard, dt, .9f); step_bits(ember, &nember, dt, 2.4f); front_gap -= dt;
    for (int i = 0; i < nfire;) {
        Fire *f = fire + i;
        if (f->delay > 0) { f->delay -= dt; i++; continue; }
        f->age += dt/f->span; f->z += f->rise*dt;
        if (f->age >= 1) { *f = fire[--nfire]; continue; }
        i++;
    }
    fx.shocks = 0;
    for (int i = 0; i < nshock;) {
        Shock *s = shock + i; s->life += dt; float t = s->life/s->span;
        if (t >= 1) { *s = shock[--nshock]; continue; }
        s->r = 1 + s->speed*s->span*(1 - (1 - t)*(1 - t))*.62f;
        float *o = fx.shock + 4*fx.shocks++; o[0] = s->x; o[1] = s->y; o[2] = s->r; o[3] = s->str*(1 - t)*(1 - t);
        i++;
    }
    fx.punch *= expf(-real*6); fx.burst *= expf(-real*4.5f); fx.hurt *= expf(-real*3.2f);
}

int fx_gather(const float *in, int n, float dt, float *out, int max) {
    int m = 0; float k = 1 - expf(-dt*9);
    for (int i = 0; i < n && m < max; i++) {
        const float *p = in + i*SWARM_INSTANCE_FLOATS; float *o = out + INST*m++;
        memcpy(o, p, 40); o[10] = o[11] = 0;
        if (i >= MAXI) continue;
        // Rows mostly keep their place from frame to frame, which is enough to see who turns and how fast.
        int kind = (int)p[5]; float dx = p[0] - prev[i].x, dy = p[1] - prev[i].y, d2 = dx*dx + dy*dy;
        if (i < nprev && prev[i].kind == kind && d2 < 2.5f && (kind <= 3 || kind == SWARM_KIND_SHIELDED)) {
            if (dt > 1e-4f) {
                float da = remainderf(p[3] - prev[i].a, 6.28318f), lean = fmaxf(-.9f, fminf(.9f, da/dt*.16f));
                prev[i].lean += (lean - prev[i].lean)*k; prev[i].speed += (fminf(sqrtf(d2)/dt, 60) - prev[i].speed)*k;
            }
        } else { prev[i].lean = 0; prev[i].speed = 0; prev[i].kind = kind; }
        prev[i].x = p[0]; prev[i].y = p[1]; prev[i].a = p[3];
        o[10] = prev[i].lean; o[11] = prev[i].speed;
    }
    nprev = n < MAXI ? n : MAXI;
    for (int i = 0; i < nshard && m < max; i++) {
        Bit *b = shard + i; float t = b->life/b->span, *o = out + INST*m++, s = b->size*(t > .7f ? (1 - t)/.3f : 1);
        float v[INST] = { b->x, b->y, b->z, b->a, s, KIND_SHARD, b->r, b->g, b->b, 1.9f*(1 - t)*(1 - t), b->tilt, 0 }; memcpy(o, v, sizeof v);
    }
    for (int i = 0; i < nember && m < max; i++) {
        Bit *b = ember + i; float t = b->life/b->span, *o = out + INST*m++, heat = 1 - t;
        float v[INST] = { b->x, b->y, b->z, atan2f(b->vy, b->vx), b->size, SWARM_KIND_SPARK, b->r, b->g, b->b, 1.7f*heat, 0, 0 }; memcpy(o, v, sizeof v);
    }
    for (int i = 0; i < nfire && m < max; i++) {
        Fire *f = fire + i; if (f->delay > 0) continue;
        float v[INST] = { f->x, f->y, f->z, f->seed, f->size, KIND_FIRE, f->r, f->g, f->b, f->age, f->str, 0 }; memcpy(out + INST*m++, v, sizeof v);
    }
    for (int i = 0; st->front && i < nshock && m < max; i++) {
        Shock *s = shock + i; float t = s->life/s->span;
        float v[INST] = { s->x, s->y, 0, 0, s->r, SWARM_KIND_RING, s->c[0], s->c[1], s->c[2], fminf(s->str*1.6f, 1.5f)*(1 - t), 0, 0 }; memcpy(out + INST*m++, v, sizeof v);
    }
    return m;
}
