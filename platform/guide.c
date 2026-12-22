// How to play, without words: a small scene plays the whole move (steer, dash through, hold, let go) in one loop,
// and the device in the player's hands does what makes it happen. Everything follows from one clock.
#include "draw.h"
#include "hud.h"
#include <math.h>

#define TAU 6.2831853f
#define LOOP 3.2f
#define DASH_AT 1.15f
#define DASH_END 1.35f
#define HOLD_AT 1.50f
#define FREE_AT 2.40f
#define FOES 11

typedef struct { float x, y; } Vec;
static struct { float t, charge, held, dash, freed, dx, dy, a; } G;   // the moment shown: dx, dy is the push on the stick, y down

// How far along its path the ship is: fast in the dash, slow while charging. One loop is one round.
static float way(float t) {
    static const float AT[6] = { 0, DASH_AT, DASH_END, HOLD_AT, FREE_AT, LOOP }, RATE[5] = { 1, 3.4f, .8f, .30f, .9f };
    float d = 0, all = 0;
    for (int i = 0; i < 5; i++) { all += (AT[i + 1] - AT[i])*RATE[i]; float in = fminf(t, AT[i + 1]) - AT[i]; if (in > 0) d += in*RATE[i]; }
    if (t < 0) d = t; else if (t > LOOP) d = all + t - LOOP;
    return d/all;
}
// A figure of eight; the blast goes off as it crosses the middle.
static Vec path(float t) { float u = .5f + way(t) - way(FREE_AT); return (Vec){ sinf(TAU*u), .8f*sinf(TAU*2*u) }; }

static void set_clock(float time) {
    float t = fmodf(time, LOOP); G.t = t;
    Vec a = path(t - .02f), b = path(t + .02f); float x = b.x - a.x, y = (b.y - a.y)*.6f, l = sqrtf(x*x + y*y) + 1e-6f; G.dx = x/l; G.dy = y/l;
    G.held = t > HOLD_AT && t < FREE_AT ? 1 : 0; G.charge = G.held*clamp01((t - HOLD_AT)/(FREE_AT - HOLD_AT - .1f));
    G.dash = t > DASH_AT - .06f && t < DASH_END + .1f ? 1 : 0; G.freed = t > FREE_AT ? t - FREE_AT : -1;
    G.a = smooth(t/.2f)*smooth((LOOP - t)/.2f);
}

static Col heat(float q) { return q < .5f ? mixc(CYAN, WHITE, q*2) : mixc(WHITE, AMBER, q*2 - 1); }     // through white, or it would turn green
static void box(float x, float y, float w, float h, float r, float half, Col c, float a) {
    seg(x + r, y, x + w - r, y, half, 0, .3f, c, a); seg(x + r, y + h, x + w - r, y + h, half, 0, .3f, c, a);
    seg(x, y + r, x, y + h - r, half, 0, .3f, c, a); seg(x + w, y + r, x + w, y + h - r, half, 0, .3f, c, a);
    arc(x + r, y + r, r, TAU*.5f, TAU*.75f, half, 0, c, a); arc(x + w - r, y + r, r, TAU*.75f, TAU, half, 0, c, a);
    arc(x + w - r, y + h - r, r, 0, TAU*.25f, half, 0, c, a); arc(x + r, y + h - r, r, TAU*.25f, TAU*.5f, half, 0, c, a);
}
static void fill(float x, float y, float w, float h, float r, Col c, float a) {
    r = fminf(r, fminf(w, h)*.5f); int k = (int)ceilf(h/r); if (k < 2) k = 2;
    for (int i = 0; i < k; i++) { float v = y + r + (h - 2*r)*(float)i/(float)(k - 1); seg(x + r, v, x + w - r, v, r, 0, 0, c, a); }
}
static void word(const char *s, float x, float y, float size, float ax, Col on, float lit) {
    text(s, x, y - size*.5f, size, ax, .15f, size*.35f*lit, mixc(DIM, on, lit), .75f + .25f*lit);
}
// HOLD turns into LET GO at the moment it happens.
static void word_hold(float x, float y, float size, float ax) {
    bool free = G.freed >= 0; float pop = free ? expf(-G.freed*7) : 0;
    word(free ? "LET GO" : "HOLD", x, y, size*(1 + .18f*pop), ax, free ? AMBER : CYAN, free ? 1 : G.held);
}

static void scene(float cx, float cy, float w, float h, float line, bool cursor) {
    float t = G.t, ax = w*.38f, ay = h*.36f, reach = h*.34f, s = h*.075f; Vec p = path(t);
    float x = cx + p.x*ax, y = cy + p.y*ay, gather = smooth((t - DASH_END)/(FREE_AT - DASH_END - .1f));
    for (int i = 0; i < 9; i++) {                                    // the wake
        float t0 = t - .035f*(float)i, t1 = t0 - .035f; Vec a = path(t0), b = path(t1); if (t1 < 0) break;
        seg(cx + a.x*ax, cy + a.y*ay, cx + b.x*ax, cy + b.y*ay, line*(G.dash > 0 ? 1.5f : 1), G.dash*s*.5f, 0, CYAN, (.55f + .3f*G.dash)*(1 - (float)i/9)*G.a);
    }
    for (int i = 0; i < FOES; i++) {
        float q = (float)i, ang = q*2.39996f, rad = sqrtf((q + 1)/FOES), late = t - .24f - .035f*q; Vec b = path(late);
        float loose = h*(.17f - .08f*smooth(t/1.1f)), ex = cx + b.x*ax + cosf(ang)*loose*rad*1.5f, ey = cy + b.y*ay + sinf(ang)*loose*rad;
        float r = reach*(.36f + .50f*rad); ex += (x + cosf(ang)*r - ex)*gather; ey += (y + sinf(ang)*r - ey)*gather;
        float gone = G.freed - .03f - .20f*rad;
        if (gone < 0) {
            if (G.freed >= 0) { Vec f = path(FREE_AT); ex = cx + f.x*ax + cosf(ang)*r; ey = cy + f.y*ay + sinf(ang)*r; }
            float hx = x - ex, hy = y - ey, l = sqrtf(hx*hx + hy*hy) + 1e-4f, k = s*.62f; hx *= k/l; hy *= k/l;
            float tip[2] = { ex + hx*1.3f, ey + hy*1.3f }, lx = ex - hy*.75f, ly = ey + hx*.75f, rx = ex + hy*.75f, ry = ey - hx*.75f, bx = ex - hx*.8f, by = ey - hy*.8f;
            seg(tip[0], tip[1], lx, ly, line*.9f, s*.3f, .3f, MAG, G.a); seg(lx, ly, bx, by, line*.9f, s*.3f, .3f, MAG, G.a); seg(bx, by, rx, ry, line*.9f, s*.3f, .3f, MAG, G.a); seg(rx, ry, tip[0], tip[1], line*.9f, s*.3f, .3f, MAG, G.a);
        } else if (gone < .32f) {
            Vec f = path(FREE_AT); ex = cx + f.x*ax + cosf(ang)*r; ey = cy + f.y*ay + sinf(ang)*r; float e = ease(gone/.32f), k = 1 - gone/.32f;
            for (int j = 0; j < 6; j++) { float v = ang + (float)j*TAU/6, r0 = s*(.3f + 1.5f*e), r1 = r0 + s*.8f*k; seg(ex + cosf(v)*r0, ey + sinf(v)*r0, ex + cosf(v)*r1, ey + sinf(v)*r1, line, s*.4f, 0, j%2 ? AMBER : WHITE, k); }
        }
    }
    if (G.held > 0) { Col c = heat(G.charge); arc(x, y, reach*(.25f + .75f*G.charge), 0, TAU, line*(1 + .6f*G.charge), s*(.3f + .5f*G.charge), c, .55f + .45f*G.charge); }
    if (G.freed >= 0 && G.freed < .5f) {
        Vec f = path(FREE_AT); float e = ease(G.freed/.5f), k = 1 - G.freed/.5f;
        arc(cx + f.x*ax, cy + f.y*ay, reach*(.5f + .75f*e), 0, TAU, line*(.6f + 2.2f*k), s*k, AMBER, k); arc(cx + f.x*ax, cy + f.y*ay, reach*(.2f + .75f*e), 0, TAU, line, s*.5f*k, WHITE, k*.7f);
    }
    float fx = G.dx*s, fy = G.dy*s; const float S[4][2] = {{1.5f,0},{-1,.95f},{-.45f,0},{-1,-.95f}};
    for (int i = 0; i < 4; i++) { const float *a = S[i], *b = S[(i + 1)%4]; seg(x + a[0]*fx - a[1]*fy, y + a[0]*fy + a[1]*fx, x + b[0]*fx - b[1]*fy, y + b[0]*fy + b[1]*fx, line*1.25f, s*.5f, .5f, mixc(CYAN, WHITE, .5f), G.a); }
    if (cursor) {                                                    // the pointer flies ahead, the ship comes after it
        Vec c = path(t + .30f); float px = cx + c.x*ax, py = cy + c.y*ay, k = h*.0135f; static const float M[7][2] = {{0,0},{0,11},{2.7f,8.6f},{4.6f,12.6f},{6.4f,11.8f},{4.6f,7.9f},{8,7.6f}};
        for (int i = 0; i < 7; i++) seg(px + M[i][0]*k, py + M[i][1]*k, px + M[(i + 1)%7][0]*k, py + M[(i + 1)%7][1]*k, line, 0, .7f, WHITE, G.a);
    }
}

// A thumb seen through: the tip is where it touches.
static void thumb(float x, float y, float from_x, float from_y, float r, float press, float line) {
    float dx = from_x - x, dy = from_y - y, l = sqrtf(dx*dx + dy*dy) + 1e-4f; dx /= l; dy /= l; float a = atan2f(dy, dx), lift = (1 - press)*r*.35f; x += dx*lift; y += dy*lift;
    float bx = x + dx*r*.25f, by = y + dy*r*.25f, al = .55f + .40f*press; Col c = mixc(DIM, WHITE, .4f + .6f*press);
    arc(bx, by, r, a + TAU*.25f, a + TAU*.75f, line, 0, c, al);
    const int k = 14; for (int i = 0; i < k; i++) {                  // it fades towards the hand
        float t0 = (float)i/k, t1 = (float)(i + 1)/k, f = 1 - t0*t0, x0 = bx + (from_x - bx)*t0, y0 = by + (from_y - by)*t0, x1 = bx + (from_x - bx)*t1, y1 = by + (from_y - by)*t1;
        seg(x0, y0, x1, y1, r, 0, 0, mixc(BLACK, DIM, .30f + .25f*press), .55f*f);
        seg(x0 - dy*r, y0 + dx*r, x1 - dy*r, y1 + dx*r, line, 0, 0, c, al*f); seg(x0 + dy*r, y0 - dx*r, x1 + dy*r, y1 - dx*r, line, 0, 0, c, al*f);
    }
    arc(bx, by, r*.55f, a + TAU*.36f, a + TAU*.64f, line*.8f, 0, c, al*.6f);                                             // the nail
}

static void phone(float cx, float top, float w, float h, bool tall, float line, float size) {
    float ph = tall ? h : fminf(h, w*.30f), pw = tall ? fminf(h*.50f, w*.46f) : ph*2.05f, m = fminf(pw, ph), x = cx - pw*.5f, y = top + (h - ph)*.5f, r = m*.13f, tr = m*(tall ? .115f : .125f);
    fill(x, y, pw, ph, r, BLACK, .62f); box(x, y, pw, ph, r, line*1.3f, WHITE, .85f);
    if (tall) seg(cx - pw*.10f, y + m*.055f, cx + pw*.10f, y + m*.055f, line*1.3f, 0, 0, DIM, .8f); else seg(x + m*.055f, y + ph*.40f, x + m*.055f, y + ph*.60f, line*1.3f, 0, 0, DIM, .8f);
    if (tall) scene(cx, y + ph*.33f, pw*.92f, pw*.92f, line, false); else scene(cx, y + ph*.47f, pw*.46f, ph*.86f, line, false);
    float jx = x + (tall ? pw*.25f : ph*.32f), jy = y + ph*(tall ? .80f : .63f), jr = m*.145f, kx = jx + G.dx*jr*.8f, ky = jy + G.dy*jr*.8f;
    float hx = x + pw - (tall ? pw*.30f : ph*.42f), hy = y + ph*(tall ? .69f : .40f), bx = x + pw - (tall ? pw*.17f : ph*.22f), by = y + ph*(tall ? .87f : .76f), br = m*.095f;
    // left: the stick and its thumb
    arc(jx, jy, jr, 0, TAU, line, 0, DIM, .8f); seg(kx, ky, kx, ky, m*.055f, m*.04f, 0, CYAN, .9f); thumb(kx, ky, x - m*.12f, y + ph + m*.10f, tr, 1, line);
    // right: rests, taps the button, goes back, holds, lifts
    float to = smooth((G.t - DASH_AT + .30f)/.22f)*(1 - smooth((G.t - DASH_END)/.13f)), tx = hx + (bx - hx)*to, ty = hy + (by - hy)*to;
    arc(bx, by, br, 0, TAU, line*(1 + G.dash), G.dash*m*.05f, G.dash > 0 ? WHITE : DIM, .8f + .2f*G.dash); if (G.dash > 0) seg(bx, by, bx, by, br*.6f, m*.03f, 0, WHITE, .5f);
    if (G.held > 0) { Col c = heat(G.charge); arc(hx, hy, tr*(1.35f + .7f*G.charge), 0, TAU, line*(1 + G.charge), m*.05f*G.charge, c, .95f); }
    if (G.freed >= 0 && G.freed < .4f) { float k = 1 - G.freed/.4f; for (int i = 0; i < 10; i++) { float v = (float)i*TAU/10, r0 = tr*(2.1f + 1.0f*(1 - k)), r1 = r0 + tr*.7f*k; seg(hx + cosf(v)*r0, hy + sinf(v)*r0, hx + cosf(v)*r1, hy + sinf(v)*r1, line*1.2f, m*.03f, 0, AMBER, k); } }
    thumb(tx, ty, x + pw + m*.16f, y + ph + m*.10f, tr, fmaxf(G.held, G.dash), line);
    float gap = size*1.6f; word("STEER", x - gap, jy - (tall ? jr*.6f : 0), size, 1, CYAN, 1 - G.held*.6f); word_hold(x + pw + gap, hy, size, 0); word("DASH", x + pw + gap, by - (tall ? br : 0), size, 0, WHITE, G.dash);
}

static void key(const char *s, float x, float y, float w, float h, float line, bool on, Col c) {
    fill(x, y, w, h, h*.2f, on ? c : BLACK, on ? .35f : .5f); box(x, y, w, h, h*.2f, line*(on ? 1.5f : 1), on ? c : DIM, on ? 1 : .7f);
    text(s, x + w*.5f, y + h*.5f - h*.17f, h*.34f, .5f, .15f, 0, on ? WHITE : DIM, 1);
}
static void screen(float x, float y, float w, float h, float line, bool cursor) {
    fill(x, y, w, h, h*.09f, BLACK, .55f); box(x, y, w, h, h*.09f, line, DIM, .55f); scene(x + w*.5f, y + h*.5f, w*.94f, h*.94f, line*1.1f, cursor);
}
static void mouse(float cx, float top, float w, float h, float line, float size) {
    bool keys = w > h*4.2f; float mh = h*.74f, mw = mh*.62f, sw = h*1.72f, q = h*.20f, side = size*6.6f, total = side + mw + side + sw + (keys ? h*.24f + q*4.6f : 0);
    float x = cx - total*.5f + side, y = top + h*.04f, r = mw*.46f, split = y + mh*.40f, mid = x + mw*.5f; Vec c = path(G.t + .30f); float ox = c.x*mw*.07f, oy = c.y*mw*.05f;
    float mx = x + ox, my = y + oy; split += oy; mid += ox;
    fill(mx, my, mw, mh, r, BLACK, .62f);
    if (G.held > 0) { Col b = heat(G.charge); fill(mx + line*3, my + line*3, mw*.5f - line*6, mh*.40f - line*6, mw*.20f, b, .45f + .4f*G.charge); }
    if (G.dash > 0) fill(mid + line*3, my + line*3, mw*.5f - line*6, mh*.40f - line*6, mw*.20f, WHITE, .75f);
    box(mx, my, mw, mh, r, line*1.3f, WHITE, .85f); seg(mx, split, mx + mw, split, line, 0, 0, WHITE, .7f); seg(mid, my, mid, split, line, 0, 0, WHITE, .7f); seg(mid, my + mh*.14f, mid, my + mh*.25f, line*2.6f, 0, 0, DIM, 1);
    if (G.held > 0) arc(mx + mw*.25f, my + mh*.20f, mw*(.26f + .28f*G.charge), TAU*.40f, TAU*.80f, line*(1 + G.charge), h*.03f*G.charge, heat(G.charge), .9f);
    if (G.freed >= 0 && G.freed < .4f) { float k = 1 - G.freed/.4f; for (int i = 0; i < 6; i++) { float v = TAU*(.55f + .065f*(float)i), r0 = mw*(.52f + .22f*(1 - k)), r1 = r0 + mw*.16f*k; seg(mx + mw*.25f + cosf(v)*r0, my + mh*.2f + sinf(v)*r0, mx + mw*.25f + cosf(v)*r1, my + mh*.2f + sinf(v)*r1, line*1.2f, h*.02f, 0, AMBER, k); } }
    word_hold(x - mw*.42f, y + mh*.20f, size, 1); word("DASH", x + mw + size*1.6f, y + mh*.20f, size, 0, WHITE, G.dash); word("STEER", x + mw*.5f, y + mh + (h*.96f - mh)*.62f, size, .5f, CYAN, 1 - G.held*.6f);
    float sx = x + mw + side; screen(sx, top, sw, h, line, true);
    if (!keys) return;
    float kx = sx + sw + h*.24f, g = q*.14f, ky = top + h*.5f - (q*3 + g*2)*.5f; float lim = .38f;
    key("W", kx + q*1.8f, ky, q, q, line, G.dy < -lim, CYAN); key("A", kx + q*.8f - g, ky + q + g, q, q, line, G.dx < -lim, CYAN); key("S", kx + q*1.8f, ky + q + g, q, q, line, G.dy > lim, CYAN); key("D", kx + q*2.8f + g, ky + q + g, q, q, line, G.dx > lim, CYAN);
    key("SHIFT", kx, ky + (q + g)*2, q*1.7f, q, line, G.dash > 0, WHITE); key("SPACE", kx + q*1.7f + g, ky + (q + g)*2, q*2.76f, q, line, G.held > 0, heat(G.charge));
}

static void pad(float cx, float top, float w, float h, float line, float size) {
    (void)w; float ph = h*.72f, pw = ph*1.55f, sw = h*1.72f, side = size*7, total = side + pw + side + sw, x = cx - total*.5f + side + pw*.5f, y = top + h*.20f;
    // the right half of the outline, mirrored for the left; a smooth curve through these
    static const float P[9][2] = {{0,.06f},{.20f,.06f},{.36f,.02f},{.46f,.22f},{.50f,.66f},{.45f,.94f},{.35f,.90f},{.22f,.64f},{0,.62f}};
    fill(x - pw*.40f, y + ph*.06f, pw*.80f, ph*.54f, ph*.12f, BLACK, .6f);
    for (int m = -1; m <= 1; m += 2) for (int i = 0; i < 8; i++) {
        const float *a = P[i ? i - 1 : 0], *b = P[i], *c = P[i + 1], *d = P[i < 7 ? i + 2 : 8]; float lx = 0, ly = 0;
        for (int j = 0; j <= 6; j++) { float t = (float)j/6, v[2]; for (int k = 0; k < 2; k++) v[k] = .5f*(2*b[k] + (c[k] - a[k])*t + (2*a[k] - 5*b[k] + 4*c[k] - d[k])*t*t + (3*b[k] - a[k] - 3*c[k] + d[k])*t*t*t);
            float px = x + (float)m*v[0]*pw, py = y + v[1]*ph; if (j) seg(lx, ly, px, py, line*1.3f, 0, .3f, WHITE, .85f); lx = px; ly = py; }
    }
    float jr = ph*.125f, jx = x - pw*.27f, jy = y + ph*.28f, bx = x + pw*.27f, by = y + ph*.30f, br = ph*.052f, d = ph*.12f; Col hot = heat(G.charge);
    arc(jx, jy, jr, 0, TAU, line, 0, DIM, .9f); seg(jx + G.dx*jr*.6f, jy + G.dy*jr*.6f, jx + G.dx*jr*.6f, jy + G.dy*jr*.6f, jr*.58f, jr*.4f, 0, CYAN, .95f);
    for (int i = 0; i < 4; i++) { float ox = (i == 0) - (i == 2), oy = (i == 1) - (i == 3); bool on = i == 0 && G.dash > 0; if (on) seg(bx + d, by, bx + d, by, br, br, 0, WHITE, .9f); arc(bx + ox*d, by + oy*d, br, 0, TAU, line, 0, i == 0 ? WHITE : DIM, i == 0 ? .95f : .6f); }
    for (int m = -1; m <= 1; m += 2) { bool on = m > 0 && G.held > 0; float tx = x + (float)m*pw*.30f, ty = y - ph*.11f + (on ? ph*.035f : 0); seg(tx - pw*.055f, ty, tx + pw*.055f, ty, ph*.045f, on ? ph*.1f : 0, .3f, on ? hot : m > 0 ? WHITE : DIM, on ? 1 : .55f); if (on) arc(tx, ty, pw*(.10f + .08f*G.charge), TAU*.55f, TAU*.95f, line*(1 + G.charge), 0, hot, .9f); }
    word("STEER", x - pw*.5f - size*1.2f, jy, size, 1, CYAN, 1 - G.held*.6f); word_hold(x + pw*.42f + size*1.6f, y - ph*.10f, size, 0); word("DASH", x + pw*.5f + size*1.2f, by, size, 0, WHITE, G.dash);
    screen(cx + total*.5f - sw, top, sw, h, line, false);
}

void guide_draw(int device, float cx, float top, float w, float h, bool tall, float time) {
    set_clock(time); float line = fmaxf(fminf(w, h)*.0042f, .8f);
    if (device == DEVICE_TOUCH) { phone(cx, top, w, h, tall, tall ? line : line*1.6f, fmaxf(fminf(w, h*2)*.027f, 9)); return; }
    if (h > w*.30f) { top += (h - w*.30f)*.5f; h = w*.30f; }        // a tall window: as wide as it goes
    line = fmaxf(h*.0062f, .8f); float size = fmaxf(h*.066f, 7);
    if (device == DEVICE_PAD) pad(cx, top, w, h, line, size); else mouse(cx, top, w, h, line, size);
}
