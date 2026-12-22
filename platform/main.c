// The window, the loop, input, saved best score and the test hooks. C owns the loop and calls the game.
#include "raylib.h"
#include "gl.h"
#include "swarm_api.h"
#include "render.h"
#include "hud.h"
#include "audio.h"
#include "fx.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#else
#include <sys/stat.h>
#endif

#define MAX_INST 40000
#define MAX_EV 8192
#define HOLD 0.075f             // the breath between letting go and the burst

static struct {
    swarm_game *game; uint64_t seed; int daily; bool is_daily;
    float inst[MAX_INST*SWARM_INSTANCE_FLOATS], draw[(MAX_INST + 8000)*INST], ev[MAX_EV*SWARM_EVENT_FLOATS], held[MAX_EV*SWARM_EVENT_FLOATS], hud[SWARM_HUD_FLOATS];
    int inst_n, draw_n, held_n; HudSeg segs[HUD_MAX_SEGS]; int seg_n;
    float time, hold, drain, flash, flash_gap; int phase; float phase_t;
    bool paused, muted, fire_lock, dash_lock, audio_ok; float start_t; int device;
    bool mouse, mouse_any; float mouse_x, mouse_y, ship_x, ship_y, key_x, key_y;   // steering: the pointer until a key is pressed, and back
    float intro, wide, wide_from, tick; bool no_intro; int foes; float rank[MAX_INST]; bool growing[MAX_INST];   // intro: seconds left; wide: 1 when all of the arena is in view
    int quality, best_stage; float best_pct; bool new_best, fixed_quality;
    double cpu_ms, frame_ms, game_ms; int frames;
    // test hooks
    const char *shot, *frames_dir, *wav; float at[32]; int at_n, at_i; int stage; bool auto_play, title, offline, sized; int w, h, bench, press_n; float press[16];
    FILE *wavf; float peak; double pcm_done; long pcm_n; float wavbuf[8192];
    float web[16];              // written by the page's pointer handlers
} A;

#ifdef __EMSCRIPTEN__
static double now_ms(void) { return emscripten_get_now(); }
#else
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec*1e3 + (double)t.tv_nsec/1e6; }
#endif
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }

// ---- saved best
#ifdef __EMSCRIPTEN__
static void best_load(void) { double v = EM_ASM_DOUBLE({ try { return parseFloat(localStorage.getItem('swarm.best')) || 0; } catch (e) { return 0; } }); A.best_stage = (int)(v/1000); A.best_pct = (float)(v - A.best_stage*1000.0); }
static void best_save(void) { EM_ASM({ try { localStorage.setItem('swarm.best', $0); } catch (e) {} }, A.best_stage*1000.0 + A.best_pct); }
#else
static const char *best_path(void) {
    static char p[1024]; const char *x = getenv("XDG_DATA_HOME"), *h = getenv("HOME");
    if (x && *x) snprintf(p, sizeof p, "%s/swarm-best", x); else snprintf(p, sizeof p, "%s/.local/share/swarm-best", h ? h : ".");
    return p;
}
static void best_load(void) { FILE *f = fopen(best_path(), "r"); if (!f) return; if (fscanf(f, "%d %f", &A.best_stage, &A.best_pct) != 2) A.best_stage = 0; fclose(f); }
static void best_save(void) { FILE *f = fopen(best_path(), "w"); if (!f) return; fprintf(f, "%d %.3f\n", A.best_stage, (double)A.best_pct); fclose(f); }
#endif

// ---- input
typedef struct { float mx, my, ax, ay; uint32_t btn; bool any, press; } Input;   // press: something went down in this frame
// Eight key directions become curves: the heading swings round to the keys instead of jumping there. From a standstill, and
// for a turn straight back, it goes at once, so keys never feel late.
static void steer_keys(float x, float y, float dt) {
    float want = sqrtf(x*x + y*y), have = sqrtf(A.key_x*A.key_x + A.key_y*A.key_y);
    if (want < .1f) { A.key_x = A.key_y = 0; return; }
    float to = atan2f(y, x), from = have < .1f ? to : atan2f(A.key_y, A.key_x), turn = remainderf(to - from, 2*PI);
    if (fabsf(turn) < 2.6f) to = from + clampf(turn, -5.5f*dt, 5.5f*dt);
    A.key_x = cosf(to); A.key_y = sinf(to);
}
// The ship flies to the pointer: any angle, slower when close, still on top of it. The distance that means full speed is
// the same on the screen at every zoom.
static void steer_mouse(float ax, float ay, float *x, float *y) {
    float dx = ax - A.ship_x, dy = ay - A.ship_y, d = sqrtf(dx*dx + dy*dy), z = clampf(A.hud[SWARM_HUD_CAM_ZOOM], .25f, 1.2f);
    float k = clampf((d*z - .7f)/5.5f, 0, 1); *x = d > .01f ? dx/d*k : 0; *y = d > .01f ? dy/d*k : 0;
}

static Input read_input(float px, float py, float dt) {
    Input in = {0}; int phase = (int)A.hud[SWARM_HUD_PHASE]; bool menu = phase != SWARM_PHASE_HERD && phase != SWARM_PHASE_CHAIN;
    bool fire = false, go = false, dash = false; float sx = 0, sy = 0;
    if (A.web[8] > 0) { A.device = A.web[8] > 1 ? DEVICE_COMPUTER : DEVICE_TOUCH; A.web[8] = 0; }
    if (!A.offline) {
        sx = (float)(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - (float)(IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT));
        sy = (float)(IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) - (float)(IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN));
        if (sx != 0 || sy != 0) A.mouse = false;
        steer_keys(sx, sy, dt); sx = A.key_x; sy = A.key_y;
        fire = IsKeyDown(KEY_SPACE); dash = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        go = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R);
        for (int k; (k = GetKeyPressed()) != 0; ) if (k != KEY_M && k != KEY_P && k != KEY_ESCAPE && k != KEY_F11) { in.press = true; A.device = DEVICE_COMPUTER; }
        if (IsKeyPressed(KEY_M)) { A.muted = !A.muted; audio_mute(A.muted); }
        if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE)) A.paused = !A.paused && !menu;
        bool pads = false;
        for (int p = 0; p < 4; p++) if (IsGamepadAvailable(p)) {
            pads = true; for (int b = GAMEPAD_BUTTON_LEFT_FACE_UP; b <= GAMEPAD_BUTTON_RIGHT_THUMB; b++) if (IsGamepadButtonPressed(p, b)) { in.press = true; A.device = DEVICE_PAD; }
            float x = GetGamepadAxisMovement(p, GAMEPAD_AXIS_LEFT_X), y = -GetGamepadAxisMovement(p, GAMEPAD_AXIS_LEFT_Y), l = sqrtf(x*x + y*y);
            if (l > .18f) { A.device = DEVICE_PAD; float k = clampf((l - .18f)/.77f, 0, 1)/l; sx += x*k; sy += y*k; }
            sx += (float)IsGamepadButtonDown(p, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) - (float)IsGamepadButtonDown(p, GAMEPAD_BUTTON_LEFT_FACE_LEFT);
            sy += (float)IsGamepadButtonDown(p, GAMEPAD_BUTTON_LEFT_FACE_UP) - (float)IsGamepadButtonDown(p, GAMEPAD_BUTTON_LEFT_FACE_DOWN);
            fire |= IsGamepadButtonDown(p, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || IsGamepadButtonDown(p, GAMEPAD_BUTTON_RIGHT_TRIGGER_1) || GetGamepadAxisMovement(p, GAMEPAD_AXIS_RIGHT_TRIGGER) > .3f;
            dash |= IsGamepadButtonDown(p, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) || IsGamepadButtonDown(p, GAMEPAD_BUTTON_RIGHT_FACE_LEFT) || IsGamepadButtonDown(p, GAMEPAD_BUTTON_LEFT_TRIGGER_1);
            go |= IsGamepadButtonPressed(p, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || IsGamepadButtonPressed(p, GAMEPAD_BUTTON_MIDDLE_RIGHT);
        }
        if (!pads && A.device == DEVICE_PAD) A.device = DEVICE_COMPUTER;
        float ptr_x, ptr_y;
#ifdef __EMSCRIPTEN__
        // web: 0,1 pointer  2 mouse buttons  3 presses since last frame  4,5 stick  6 touch fire  7 touch dash  8 the pointer just used: 1 touch, 2 mouse  9..12 stick pixels  13 stick on  14 a mouse has moved
        float *w = A.web; ptr_x = w[0]; ptr_y = w[1]; int mb = (int)w[2];
        fire |= (mb & 1) || w[6] > 0; dash |= (mb & 2) || w[7] > 0; go |= w[3] > 0; in.press |= w[3] > 0; sx += w[4]; sy += w[5]; w[3] = 0; w[7] = 0; bool has_mouse = w[14] > 0;
#else
        ptr_x = (float)GetMouseX()*px; ptr_y = (float)GetMouseY()*py; const bool has_mouse = true;
        fire |= IsMouseButtonDown(MOUSE_BUTTON_LEFT); dash |= IsMouseButtonDown(MOUSE_BUTTON_RIGHT); go |= IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) { in.press = true; A.device = DEVICE_COMPUTER; }
#endif
        (void)px; (void)py;
        render_unproject(ptr_x, ptr_y, &in.ax, &in.ay);
        if (has_mouse) {
            if (A.mouse_any && fabsf(ptr_x - A.mouse_x) + fabsf(ptr_y - A.mouse_y) > 2) { A.mouse = true; if (A.device == DEVICE_PAD) A.device = DEVICE_COMPUTER; A.key_x = A.key_y = 0; }
            A.mouse_any = true; A.mouse_x = ptr_x; A.mouse_y = ptr_y;
        }
        if (sx != 0 || sy != 0) A.mouse = false;                      // keys, a stick or a thumb take over
        else if (A.mouse && !menu) steer_mouse(in.ax, in.ay, &sx, &sy);
    }
    if (go || fire || dash || sx != 0 || sy != 0) in.any = true;
    // A press that starts a round must not also begin the charge, and a held charge must not skip a result.
    if (menu && go && A.phase_t > (phase == SWARM_PHASE_TITLE ? .15f : .45f)) { A.start_t = .12f; A.fire_lock = true; }
    // Nor may one that skips the intro charge or dash: what is down when play begins counts from the next press.
    if (A.intro > 0) A.fire_lock = A.dash_lock = true;
    if (!fire) A.fire_lock = false;
    if (!dash) A.dash_lock = false;
    if (A.fire_lock || menu) fire = false;
    if (A.dash_lock) dash = false;
    float l = sqrtf(sx*sx + sy*sy); if (l > 1) { sx /= l; sy /= l; }
    in.mx = sx; in.my = sy; in.btn = (fire ? SWARM_BTN_FIRE : 0) | (dash && !menu ? SWARM_BTN_DASH : 0) | (A.start_t > 0 ? SWARM_BTN_START : 0) | (A.auto_play ? SWARM_BTN_AUTO : 0);
    return in;
}

// ---- events to sound and effects
static void hear(const float *ev, int n, float cam_x) {
    int kills = 0; float kx = 0, pan;
    for (int i = 0; i < n; i++) {
        const float *e = ev + i*4; float s = e[3]; pan = clampf((e[1] - cam_x)/45, -.8f, .8f);
        switch ((int)e[0]) {
            case SWARM_EV_KILL: kills++; kx += pan; break;
            case SWARM_EV_DETONATE: audio_play(SND_BOOM, .95f, 1.12f - .2f*s, 0, 0); break;
            case SWARM_EV_HURT: audio_play(SND_HURT, .6f, 1, pan, 0); break;
            case SWARM_EV_DASH: audio_play(SND_DASH, .5f, 1, pan, 0); break;
            case SWARM_EV_PICKUP: audio_play(SND_PICKUP, .5f, 1, pan, 0); break;
            case SWARM_EV_CHAIN: audio_play(SND_MILESTONE, .35f, powf(2, floorf(s*12)/12), 0, 0); audio_play(SND_BOOM, .30f + .25f*s, 1.5f, pan, 0); break;
            case SWARM_EV_RESULT: { bool ok = (int)A.hud[SWARM_HUD_PHASE] != SWARM_PHASE_FAILED; audio_play(ok ? SND_CLEAR : SND_FAIL, .7f, 1, 0, .1f); break; }
            case SWARM_EV_START: if (A.intro <= 0) audio_play(SND_START, .5f, 1, 0, 0); break;
            default: break;
        }
    }
    if (kills) audio_kills(kills, A.hud[SWARM_HUD_PERCENT], kx/(float)kills);
}

static void bench_fill(float *o, int n, float t) {   // a synthetic swarm: 88 % solids in a swirling pack, the rest sparks and rings
    for (int i = 0; i < n; i++) {
        float *p = o + i*10, q = (float)i*2.399963f, u = sqrtf((float)i/(float)n), r = u*fminf(74, 6 + .62f*sqrtf((float)n)), a = q + t*(.25f + .2f*(1 - u)), m = (float)(i%100);
        float v[10] = { r*cosf(a), r*sinf(a), 0, a + 1.9f, .6f, m < 76 ? 1 : m < 86 ? 2 : m < 88 ? 3 : 4, 1, .12f, .6f, .5f };
        if (m >= 86 && m < 88) v[4] = 1.3f; if (m >= 76 && m < 86) { v[6] = .7f; v[7] = .25f; v[8] = 1; }
        if (m >= 88) { v[2] = 1; v[4] = .2f; v[6] = 1; v[7] = .6f; v[8] = .2f; v[9] = 1; }
        memcpy(p, v, 40);
    }
    float me[10] = { 0,0,0,t,.85f,0,.45f,.95f,1,.5f }; memcpy(o, me, 40);
}

#ifndef __EMSCRIPTEN__
static void write_wav_header(void) {
    unsigned d = (unsigned)A.pcm_n*4, r = 44100, b = r*4, z = 36 + d, s = 16; unsigned short pcm = 1, ch = 2, al = 4, bit = 16;
    fseek(A.wavf, 0, SEEK_SET); fwrite("RIFF", 1, 4, A.wavf); fwrite(&z, 4, 1, A.wavf); fwrite("WAVEfmt ", 1, 8, A.wavf); fwrite(&s, 4, 1, A.wavf);
    fwrite(&pcm, 2, 1, A.wavf); fwrite(&ch, 2, 1, A.wavf); fwrite(&r, 4, 1, A.wavf); fwrite(&b, 4, 1, A.wavf); fwrite(&al, 2, 1, A.wavf); fwrite(&bit, 2, 1, A.wavf); fwrite("data", 1, 4, A.wavf); fwrite(&d, 4, 1, A.wavf);
}
static void save_png(const char *path, int w, int h) { Image im = { render_read_rgba(), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 }; ExportImage(im, path); free(im.data); }
#endif

// ---- the stage intro. The game has taken the first step of the stage and is held there; only the picture moves.
static bool is_foe(const float *p) { int k = (int)p[5]; return k == SWARM_KIND_CHASER || k == SWARM_KIND_DARTER || k == SWARM_KIND_BRUTE || k == SWARM_KIND_SHIELDED; }
static int cmp_rank(const void *a, const void *b) { float x = A.rank[*(const int *)a], y = A.rank[*(const int *)b]; return x < y ? -1 : x > y; }
static void intro_begin(void) {
    enum { BINS = 72 }; static int order[MAX_INST]; int bin[BINS] = {0}, m = 0, best = -1, from = 0;
    A.intro = INTRO; A.wide = 1; A.start_t = 0; A.tick = 0; A.foes = 0;
    // The swarm lights up in one sweep round the arena, from the far side of its widest gap, so a ring shows its opening.
    #define TURN(p) (atan2f((p)[1], (p)[0])/(2*PI) + .5f)
    for (int i = 0; i < A.inst_n; i++) if (is_foe(A.inst + i*10)) { order[m++] = i; bin[(int)(TURN(A.inst + i*10)*BINS)%BINS]++; }
    for (int i = 0; i < BINS; i++) { int k = 0; while (k < BINS && bin[(i + k)%BINS]*BINS*8 < m) k++; if (k > best) { best = k; from = (i + k)%BINS; } }
    for (int i = 0; i < m; i++) { float a = TURN(A.inst + order[i]*10) - (float)from/BINS; A.rank[order[i]] = a - floorf(a); }
    qsort(order, (size_t)m, sizeof *order, cmp_rank);
    for (int i = 0; i < m; i++) A.rank[order[i]] = (float)i/(float)m;
    // Fresh enemies grow in over the game's first 20 steps; after an intro that has shown them, they are there.
    for (int i = 0; i < A.inst_n; i++) A.growing[i] = is_foe(A.inst + i*10) && A.inst[i*10 + 4] < .3f;
    audio_play(SND_TITLE, .85f, 1, 0, 0); fx.punch = fmaxf(fx.punch, .3f);
}
static void intro_end(void) { A.intro = 0; A.phase_t = 0; audio_play(SND_DROP, .8f, 1, 0, 0); fx.punch = fmaxf(fx.punch, .5f); }
static void intro_show(void) {
    float steps = roundf(A.hud[SWARM_HUD_TIME]*60), grow = steps >= 1 && steps < 20 ? 20/steps : 1, t = INTRO - A.intro;
    float run = clampf((t - INTRO_COUNT)/(INTRO_COUNTED - INTRO_COUNT), 0, 1), at = A.intro > 0 ? run*run*(3 - 2*run) : 1; int seen = 0, all = 0;
    for (int i = 0; i < A.inst_n; i++) {
        float *p = A.inst + i*10; if (!is_foe(p)) continue;
        if (A.growing[i]) { p[2] *= grow; p[4] *= grow; }
        all++; if (A.intro <= 0) continue;
        if (at < 1 && A.rank[i] >= at) { p[4] = 0; p[9] = 0; continue; }
        seen++; float age = (at - A.rank[i]) + fmaxf(0, t - INTRO_COUNTED)*2, k = expf(-age*9); p[4] *= 1 + .9f*k; p[9] += 1.5f*k + .45f*clampf(A.intro/.5f, 0, 1);
    }
    if (A.intro > 0) A.foes = all && seen < all ? (int)((double)A.hud[SWARM_HUD_ENEMIES]*seen/all) : (int)A.hud[SWARM_HUD_ENEMIES];
}

// Advances the game and everything shown by dt seconds.
static void update(float dt, float px, float py) {
    const float *h = A.hud; bool was_audio = A.audio_ok;
    if (A.offline && A.auto_play) {      // the bot goes on by itself after each result, for clips
        int p = (int)h[SWARM_HUD_PHASE]; bool res = p == SWARM_PHASE_CLEARED || p == SWARM_PHASE_FAILED;
        if ((p == SWARM_PHASE_TITLE && !A.title) || (res && A.phase_t > 3)) A.start_t = .05f;
    }
    Input in = read_input(px, py, dt);
    if (in.any && !A.offline && !was_audio) { A.audio_ok = true; audio_open(); }
    A.start_t = fmaxf(0, A.start_t - dt);
    if (A.paused) return;
    A.time += dt;
    float slow = A.hud[SWARM_HUD_TIME_SCALE], gdt = 0; int n = 0; float *ev = A.ev;
    if (A.intro > 0) { A.intro -= dt; if (A.intro <= 0 || (in.press && INTRO - A.intro > .2f)) intro_end(); }   // .2: a double click is one click
    A.wide = A.intro > 0 ? 1 : A.wide*expf(-dt*11);                  // skipped: a quick way in rather than a jump
    if (A.intro > 0) {
        gdt = dt; A.inst_n = (int)(swarm_instances(A.game, A.inst, MAX_INST*SWARM_INSTANCE_FLOATS)/SWARM_INSTANCE_FLOATS);
    } else if (A.hold > 0) {
        A.hold -= dt; A.drain = 1;
        if (A.hold <= 0) { ev = A.held; n = A.held_n; A.held_n = 0; }
    } else {
        gdt = dt*clampf(slow, .05f, 1);
        const bool starts = (in.btn & SWARM_BTN_START) || A.phase < 0;   // exactly one step: a slow frame must not eat into the new stage, and the intro needs enemies that have begun to grow
        double t0 = now_ms(); swarm_frame(A.game, starts ? 1/60.0f : dt, in.mx, in.my, in.ax, in.ay, in.btn); A.game_ms += (now_ms() - t0 - A.game_ms)*.05;
        A.inst_n = (int)(swarm_instances(A.game, A.inst, MAX_INST*SWARM_INSTANCE_FLOATS)/SWARM_INSTANCE_FLOATS);
        swarm_hud(A.game, A.hud, SWARM_HUD_FLOATS);
        for (int i = 0; i < A.inst_n; i++) if (A.inst[i*10 + 5] == SWARM_KIND_PLAYER) { A.ship_x = A.inst[i*10]; A.ship_y = A.inst[i*10 + 1]; break; }
        n = (int)(swarm_events(A.game, A.ev, MAX_EV*SWARM_EVENT_FLOATS)/SWARM_EVENT_FLOATS);
        for (int i = 0; i < n; i++) if ((int)A.ev[i*4] == SWARM_EV_DETONATE && A.hud[SWARM_HUD_PHASE] != SWARM_PHASE_HERD) {
            memcpy(A.held, A.ev, (size_t)n*16); A.held_n = n; n = 0; A.hold = HOLD; A.drain = 1; audio_hush(HOLD + .01f); break;
        }
        // the game sends WAVE for a stage that is new, and not for a retry
        if (!A.no_intro && !A.bench) for (int i = 0; i < n; i++) if ((int)A.ev[i*4] == SWARM_EV_WAVE) { intro_begin(); break; }
        if (A.hud[SWARM_HUD_PHASE] != SWARM_PHASE_HERD) memset(A.growing, 0, sizeof A.growing);
    }
    if (A.hud[SWARM_HUD_PHASE] == SWARM_PHASE_HERD) intro_show();
    if (A.intro > 0 && A.foes > 0 && A.foes < (int)A.hud[SWARM_HUD_ENEMIES] && A.time >= A.tick) { float k = (float)A.foes/A.hud[SWARM_HUD_ENEMIES]; audio_play(SND_TICK, .30f + .25f*k, 1 + .8f*k, .5f*k - .25f, 0); A.tick = A.time + .042f; }
    if (A.bench) { A.inst_n = A.bench; bench_fill(A.inst, A.bench, A.time); }
    float arena = h[SWARM_HUD_ARENA_R] > 1 ? h[SWARM_HUD_ARENA_R] : 80;
    if (n) { fx_events(ev, n, A.inst, A.inst_n, arena); hear(ev, n, h[SWARM_HUD_CAM_X]); }
    fx_step(gdt, dt);
    if (A.hold <= 0) A.drain *= expf(-dt*7);
    A.draw_n = fx_gather(A.inst, A.inst_n, gdt, A.draw, MAX_INST + 8000);

    int phase = (int)h[SWARM_HUD_PHASE]; A.phase_t += dt;
    if (phase != A.phase) {
        A.phase_t = 0; A.phase = phase; A.new_best = false;
        if (phase == SWARM_PHASE_HERD) render_reset_trails();
        if ((phase == SWARM_PHASE_CLEARED || phase == SWARM_PHASE_FINISHED) && !A.auto_play) {
            int st = (int)h[SWARM_HUD_WAVE]; float pc = h[SWARM_HUD_PERCENT];
            if (st > A.best_stage || (st == A.best_stage && pc > A.best_pct)) { A.new_best = true; A.best_stage = st; A.best_pct = pc; if (!A.offline) best_save(); }
        }
    }
    // Soft flashes only, never more than three rises a second.
    float want = h[SWARM_HUD_FLASH]*.8f + fx.burst*.35f; A.flash_gap = fmaxf(0, A.flash_gap - dt);
    if (want > A.flash + .05f && A.flash_gap <= 0) { A.flash = want; A.flash_gap = .34f; } else A.flash = fminf(A.flash*expf(-dt*7), fmaxf(want, A.flash*expf(-dt*7)));
    float tension = clampf(fmaxf(h[SWARM_HUD_DANGER]*.8f, 1 - h[SWARM_HUD_TIME_LEFT]/40), 0, 1);
    audio_state(phase == SWARM_PHASE_TITLE ? 0 : A.intro > 0 ? 2 : phase == SWARM_PHASE_HERD ? 1 : phase == SWARM_PHASE_CHAIN ? 2 : 3, phase == SWARM_PHASE_HERD ? tension : 0, h[SWARM_HUD_CHARGE], clampf(1 - slow, 0, 1));
}

static void draw(int w, int h, float dt, bool to_image) {
    const float *hd = A.hud; int phase = (int)hd[SWARM_HUD_PHASE]; bool res = phase == SWARM_PHASE_FAILED || phase == SWARM_PHASE_CLEARED || phase == SWARM_PHASE_FINISHED;
    View v = {0}; float zoom = hd[SWARM_HUD_CAM_ZOOM]; if (A.bench) zoom = .42f;
    static float dim = 1; float to = phase == SWARM_PHASE_TITLE ? .62f : res ? .50f : A.paused ? .4f : 1; dim += (to - dim)*(1 - expf(-dt*4));
    v.cam_x = A.bench ? 0 : hd[SWARM_HUD_CAM_X]; v.cam_y = A.bench ? 0 : hd[SWARM_HUD_CAM_Y]; v.zoom = zoom*(1 + .085f*fx.punch - (A.hold > 0 ? .02f : 0)); v.arena = hd[SWARM_HUD_ARENA_R] > 1 ? hd[SWARM_HUD_ARENA_R] : 80;
    // the intro looks at the whole arena, drifting in, then goes to where the game wants the camera
    if (A.wide > .001f) {
        float t = INTRO - A.intro, k = clampf((t - INTRO_PUSH)/(INTRO - INTRO_PUSH), 0, 1), in = A.intro > 0 ? 1 - k*k*k*(k*(6*k - 15) + 10) : A.wide_from*A.wide; if (A.intro > 0) A.wide_from = in;
        float a = (float)w/(float)h; bool upright = (float)h > (float)w*1.1f; float hu = (float)h/fminf((float)h/100, (float)w/82), size = upright ? fmaxf(fmaxf(2.15f, 2.22f/a), 2.03f*hu/(hu - INTRO_TOP - INTRO_BELOW - 23)) : fmaxf(2.28f, 3.8f/a), all = v.arena*size, far = fmaxf(44, 36/a)/all*(1 + .03f*fminf(t, INTRO));
        v.zoom *= powf(far/zoom, in); v.cam_x = v.cam_x*(1 - in) - (upright ? 0 : .175f*all*a)*in; v.cam_y = v.cam_y*(1 - in) - .05f*v.arena*in;   // wide: the words have the left side
        // a short screen, as under the bars of a phone's browser: up, clear of the words below
        if (upright) v.cam_y -= fmaxf(0, .515f + 1.015f/size - (fminf(hu*.5f + 42, hu - INTRO_BELOW) - 2)/hu)*all*in;
    }
    // the number owns the top of the picture during the chain, so the action moves down
    static float lift; lift += ((phase == SWARM_PHASE_CHAIN ? 1 : res ? .5f : 0) - lift)*(1 - expf(-dt*3)); v.cam_y += lift*44/v.zoom*.085f;
    v.shake = A.hold > 0 ? 0 : clampf(hd[SWARM_HUD_SHAKE] + .5f*fx.punch, 0, 1); v.time = A.time; v.dt = A.hold > 0 || A.paused ? 0 : dt*clampf(hd[SWARM_HUD_TIME_SCALE], .05f, 1);
    v.flash = A.flash; v.ca = .004f*A.flash + .006f*fx.punch + .02f*fx.hurt; v.dim = dim; v.hurt = fx.hurt*.22f; v.drain = A.drain*.92f; v.danger = phase == SWARM_PHASE_HERD ? hd[SWARM_HUD_DANGER] : 0;
    for (int i = 0; i < A.inst_n; i++) if (A.inst[i*10 + 5] == 0) { v.player_x = A.inst[i*10]; v.player_y = A.inst[i*10 + 1]; v.player_on = true; break; }
    render_resize(w, h, A.quality); render_set_view(&v);
    HudIn hi = { .w = w, .h = h, .time = A.time, .dt = dt, .hud = hd, .daily = A.daily, .is_daily = A.is_daily, .seed = (int)A.seed, .device = A.device, .in_intro = A.intro > 0, .intro = INTRO - A.intro, .intro_foes = A.foes, .muted = A.muted, .paused = A.paused, .best_stage = A.best_stage, .best_pct = A.best_pct, .new_best = A.new_best };
    memcpy(hi.stick, A.web + 9, 16); hi.stick_on = A.web[13] > 0;
    A.seg_n = A.bench ? 0 : hud_build(A.segs, &hi);
    if (!A.bench && hud_target_passed()) { audio_play(SND_TARGET, .75f, 1, 0, 0); fx.punch = fmaxf(fx.punch, .45f); }
    render_frame(A.draw, A.draw_n, A.segs, A.seg_n, to_image);
}

// Once a second: when frames run long, drop one level of effects. If two drops bring nothing, the limit is not the
// drawing (a 50 Hz screen, a slow game step): go back to where it helped and stop trying.
static void adapt(double ms) {
    static double sum, before; static int n, settle = 60, useless; static bool stop;
    if (A.fixed_quality || stop || ms > 250) return;
    if (settle > 0) { settle--; return; }
    sum += ms; if (++n < 60) return;
    double avg = sum/n; sum = 0; n = 0;
    if (before > 0) { if (avg > before*.94) useless++; else useless = 0; }
    before = 0;
    if (useless >= 2) { A.quality -= 2; stop = true; }
    else if (avg > 18.5 && A.quality < QUALITIES - 1) { before = avg; A.quality++; settle = 20; }
    fx_detail = 1 - .15f*(float)A.quality;
}

static void args(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
        #define ARG(s) (!strcmp(a, s))
        if (ARG("--shot")) { A.shot = v; i++; A.offline = true; } else if (ARG("--frames")) { A.frames_dir = v; i++; A.offline = true; } else if (ARG("--wav")) { A.wav = v; i++; A.offline = true; }
        else if (ARG("--at")) { i++; for (const char *p = v; *p && A.at_n < 32;) { A.at[A.at_n++] = strtof(p, (char **)&p); if (*p == ',') p++; else break; } }
        else if (ARG("--seed")) { A.seed = strtoull(v, NULL, 10); A.is_daily = false; i++; } else if (ARG("--auto")) A.auto_play = true; else if (ARG("--stage")) { A.stage = atoi(v); i++; } else if (ARG("--title")) A.title = true;
        else if (ARG("--size")) { if (sscanf(v, "%dx%d", &A.w, &A.h) == 2) A.sized = true; i++; } else if (ARG("--quality")) { A.quality = atoi(v); A.fixed_quality = true; i++; }
        else if (ARG("--bench")) { A.bench = atoi(v); if (A.bench > MAX_INST) A.bench = MAX_INST; i++; } else if (ARG("--touch")) A.device = DEVICE_TOUCH; else if (ARG("--pad")) A.device = DEVICE_PAD; else if (ARG("--no-intro")) A.no_intro = true;
        else { printf("swarm [--seed N] [--size WxH] [--quality 0..%d] [--stage N] [--auto] [--title] [--touch|--pad] [--no-intro]\n      [--shot FILE --at S[,S...]] [--frames DIR --at SECONDS] [--wav FILE] [--bench N]\n", QUALITIES - 1); if (ARG("--help")) exit(0); }
    }
}

#ifndef __EMSCRIPTEN__
static int cmpd(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
static void run_bench(void) {
    enum { M = 300 }; static double cpu[M], gpu[M], sim[M]; GLuint q; glGenQueries(1, &q);
    for (int i = -60; i < M; i++) {
        double t0 = now_ms(); update(1/60.0f, 1, 1); double t1 = now_ms();
        glBeginQuery(GL_TIME_ELAPSED, q); draw(A.w, A.h, 1/60.0f, true); glEndQuery(GL_TIME_ELAPSED); double t2 = now_ms();
        GLuint64 ns = 0; glGetQueryObjectui64v(q, GL_QUERY_RESULT, &ns);
        if (i >= 0) { sim[i] = t1 - t0; cpu[i] = t2 - t1; gpu[i] = (double)ns/1e6; }
    }
    qsort(sim, M, 8, cmpd); qsort(cpu, M, 8, cmpd); qsort(gpu, M, 8, cmpd);
    printf("bench %d instances (%d drawn), quality %d: update %.2f ms, draw calls %.2f ms (p95 %.2f), GPU %.2f ms (p95 %.2f) on %s\n", A.bench, A.draw_n, A.quality, sim[M/2], cpu[M/2], cpu[M*95/100], gpu[M/2], gpu[M*95/100], render_describe());
}
static void run_offline(void) {
    float end = A.at_n ? A.at[A.at_n - 1] : 10; int total = (int)lroundf(end*60);
    if (A.frames_dir) mkdir(A.frames_dir, 0755);
    if (A.wav) { A.wavf = fopen(A.wav, "wb"); if (A.wavf) write_wav_header(); }
    for (int i = 1; i <= total; i++) {
        update(1/60.0f, 1, 1); draw(A.w, A.h, 1/60.0f, true);
        if (A.wavf) { short pcm[735*2]; audio_render(A.wavbuf, 735); for (int k = 0; k < 1470; k++) { A.peak = fmaxf(A.peak, fabsf(A.wavbuf[k])); pcm[k] = (short)(A.wavbuf[k]*32767); } fwrite(pcm, 4, 735, A.wavf); A.pcm_n += 735; }
        if (A.frames_dir) { char p[1024]; snprintf(p, sizeof p, "%s/%05d.png", A.frames_dir, i); save_png(p, A.w, A.h); }
        while (A.shot && A.at_i < A.at_n && i >= (int)lroundf(A.at[A.at_i]*60)) {
            char p[1024]; const char *dot = strrchr(A.shot, '.');
            if (A.at_n == 1 || !dot) snprintf(p, sizeof p, "%s", A.shot); else snprintf(p, sizeof p, "%.*s-%05.2f%s", (int)(dot - A.shot), A.shot, A.at[A.at_i], dot);
            save_png(p, A.w, A.h); printf("%s  t=%.2f phase %d stage %d enemies %.0f percent %.1f drawn %d hash %016llx\n", p, A.at[A.at_i], (int)A.hud[0], (int)A.hud[9], A.hud[10], A.hud[21], A.draw_n, (unsigned long long)swarm_hash(A.game)); A.at_i++;
        }
    }
    if (A.wavf) { write_wav_header(); fclose(A.wavf); printf("%s: %.1f s, peak %.3f\n", A.wav, (double)A.pcm_n/44100, A.peak); }
    printf("game %.2f ms a frame (recent average); %s\n", A.game_ms, render_describe());
}
static void loop(void) {
    double last = now_ms();
    while (!WindowShouldClose()) {
        double t = now_ms(), ms = t - last; last = t; int w = GetRenderWidth(), h = GetRenderHeight();
        if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
        update(fminf((float)ms/1000, .1f), (float)w/(float)GetScreenWidth(), (float)h/(float)GetScreenHeight());
        if (w > 0 && h > 0) draw(w, h, fminf((float)ms/1000, .1f), false);
        SwapScreenBuffer(); PollInputEvents(); adapt(ms);
    }
}
#else
EM_JS(void, web_setup, (float *p), {
    // Pointer events for mouse and touch: left half steers, right half charges, a second finger there or the button dashes.
    const c = Module.canvas, F = p >> 2, fingers = new Map(); let W = 1, H = 1; const h = () => HEAPF32;
    const pos = e => { const r = c.getBoundingClientRect(); return [(e.clientX - r.left)*c.width/r.width, (e.clientY - r.top)*c.height/r.height]; };
    const refresh = () => {
        const a = h(); let stick = null, fire = 0;
        for (const f of fingers.values()) { if (f.role === 's') stick = f; if (f.role === 'f') fire = 1; }
        a[F+6] = fire; a[F+13] = stick ? 1 : 0;
        if (stick) { const R = 8*Math.min(c.height/100, c.width/82); let dx = stick.x - stick.ox, dy = stick.y - stick.oy; const l = Math.hypot(dx, dy) || 1, k = Math.min(1, l/R); if (l > R*1.6) { stick.ox += dx*(1 - R*1.6/l); stick.oy += dy*(1 - R*1.6/l); }
            const m = k < 0.15 ? 0 : k; a[F+4] = dx/l*m; a[F+5] = -dy/l*m; a[F+9] = stick.ox; a[F+10] = stick.oy; a[F+11] = stick.ox + dx/l*k*R; a[F+12] = stick.oy + dy/l*k*R; }
        else { a[F+4] = 0; a[F+5] = 0; }
    };
    if (matchMedia('(pointer: coarse)').matches && matchMedia('(hover: none)').matches) h()[F+8] = 1;   // a phone, before any touch
    c.addEventListener('pointerdown', e => { e.preventDefault(); c.focus(); try { c.setPointerCapture(e.pointerId); } catch (x) {} const [x, y] = pos(e), a = h(); a[F+3] = 1;
        if (e.pointerType === 'mouse') { a[F] = x; a[F+1] = y; a[F+2] = e.buttons; a[F+14] = 1; a[F+8] = 2; return; }
        a[F+8] = 1; const U = Math.min(c.height/100, c.width/82), tall = c.height > c.width*1.1, bx = c.width - U*10, by = c.height - U*(tall ? 34 : 28); let role = x < c.width/2 ? 's' : 'f';
        for (const f of fingers.values()) if (f.role === role) role = 'd';
        if (Math.hypot(x - bx, y - by) < U*8) role = 'd';
        if (role === 'd') a[F+7] = 1; fingers.set(e.pointerId, { role, x, y, ox: x, oy: y }); refresh(); });
    c.addEventListener('pointermove', e => { const [x, y] = pos(e), a = h(); if (e.pointerType === 'mouse') { a[F] = x; a[F+1] = y; a[F+2] = e.buttons; a[F+14] = 1; a[F+8] = 2; return; } const f = fingers.get(e.pointerId); if (f) { f.x = x; f.y = y; refresh(); } });
    const up = e => { if (e.pointerType === 'mouse') { h()[F+2] = e.buttons; return; } fingers.delete(e.pointerId); refresh(); };
    c.addEventListener('pointerup', up); c.addEventListener('pointercancel', up); c.addEventListener('contextmenu', e => e.preventDefault());
    window.addEventListener('blur', () => { h()[F+2] = 0; fingers.clear(); refresh(); });
});
EM_JS(void, web_size, (int *w, int *h, int fw, int fh), {
    const d = Math.min(window.devicePixelRatio || 1, 2), c = Module.canvas; let W = fw || Math.round(c.clientWidth*d), H = fh || Math.round(c.clientHeight*d);
    const k = Math.min(1, Math.sqrt(4.2e6/(W*H))); W = Math.max(16, Math.round(W*k)); H = Math.max(16, Math.round(H*k));   // at most about 1440p
    if (c.width !== W || c.height !== H) { c.width = W; c.height = H; } HEAP32[w >> 2] = W; HEAP32[h >> 2] = H;
});
EM_JS(void, web_stats, (double fps, double ms, double cpu, double game, int n, const char *hash, const char *desc, double time, int phase, int stage, double pct, int ready, int quality, double sx, double sy, double intro, double left, double charge, double dash, int device), {
    window.swarmStats = { fps, frameMs: ms, cpuMs: cpu, gameMs: game, instances: n, hash: UTF8ToString(hash), renderer: UTF8ToString(desc), time, phase, stage, percent: pct, ready: !!ready, quality, ship: [sx, sy], intro, timeLeft: left, charge, dash, device: ['computer', 'touch', 'gamepad'][device] };
});
EM_JS(void, web_phase, (int phase, int stage, double pct, int daily), { if (window.swarmPhase) window.swarmPhase(phase, stage, pct, daily); });
EM_JS(void, web_capture, (void), { if (window.swarmCapture) window.swarmCapture(Module.canvas); });
static void web_frame(void) {
    static double last, start, done; static bool frozen, captured; static int shown = -1; double t = emscripten_get_now(); int w, h;
    if (last == 0) { last = start = t; EM_ASM({ if (window.swarmReady) window.swarmReady(); }); }
    double ms = t - last; last = t; web_size(&w, &h, A.sized ? A.w : 0, A.sized ? A.h : 0);
    if (frozen) return;                                              // a test asked for one exact moment
    bool stepped = A.at_n > 0; int steps = stepped ? 4 : 1;
    for (int i = 0; i < steps && !frozen; i++) {
        float dt = stepped || A.bench ? 1/60.0f : fminf((float)ms/1000, .1f); A.offline = stepped;
        update(dt, 1, 1); draw(w, h, dt, false); if (stepped && A.time >= A.at[0] - .001f) frozen = true;
    }
    if (A.bench) { unsigned char px[4]; glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px); }   // waits for the GPU
    double cpu = emscripten_get_now() - t; A.cpu_ms += (cpu - A.cpu_ms)*.05; A.frame_ms += (ms - A.frame_ms)*.05; A.frames++; done = t - start; (void)done;
    int phase = (int)A.hud[SWARM_HUD_PHASE]; bool res = phase == SWARM_PHASE_FAILED || phase == SWARM_PHASE_CLEARED || phase == SWARM_PHASE_FINISHED;
    if (phase != shown) { shown = phase; captured = false; web_phase(phase, (int)A.hud[SWARM_HUD_WAVE], A.hud[SWARM_HUD_PERCENT], A.is_daily ? A.daily : 0); }
    if (res && !captured && A.phase_t > .6f) { captured = true; web_capture(); }
    if (A.frames%5 == 0 || frozen) { char hs[20]; snprintf(hs, sizeof hs, "%016llx", (unsigned long long)swarm_hash(A.game)); web_stats(1000/fmax(A.frame_ms, .01), A.frame_ms, A.cpu_ms, A.game_ms, A.draw_n, hs, render_describe(), A.time, phase, (int)A.hud[SWARM_HUD_WAVE], A.hud[SWARM_HUD_PERCENT], frozen, A.quality, A.ship_x, A.ship_y, A.intro, A.hud[SWARM_HUD_TIME_LEFT], A.hud[SWARM_HUD_CHARGE], A.hud[SWARM_HUD_DASH], A.device); }
    if (!stepped) { adapt(ms); PollInputEvents(); }
}
#endif

int main(int argc, char **argv) {
    // Everybody gets the same swarm on the same UTC day. Number 1 is 22 December 2026.
    long day = (long)(time(NULL)/86400); A.daily = (int)(day - 20809); if (A.daily < 1) A.daily = 1; A.is_daily = true; A.seed = (uint64_t)A.daily;
    A.w = 1280; A.h = 720; A.phase = -1; args(argc, argv);
#ifndef __EMSCRIPTEN__
    if (A.bench) A.offline = true;
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(A.offline ? FLAG_WINDOW_HIDDEN : FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);
#else
    SetTraceLogLevel(LOG_WARNING);
#endif
    InitWindow(A.offline ? 64 : A.w, A.offline ? 64 : A.h, "Swarm"); SetExitKey(KEY_NULL);
    if (!IsWindowReady() || !render_init()) { fprintf(stderr, "swarm: no usable OpenGL 3.3 / WebGL2 context\n"); return 1; }
    audio_init(); fx_reset((uint32_t)A.seed + 1); if (!A.offline && !A.at_n) best_load();
    A.game = swarm_new(A.seed); if (!A.game) return 1;
    if (A.stage) swarm_start_stage(A.game, (uint32_t)A.stage);
    swarm_hud(A.game, A.hud, SWARM_HUD_FLOATS);
#ifdef __EMSCRIPTEN__
    web_setup(A.web); emscripten_set_main_loop(web_frame, 0, 1);
#else
    if (A.bench) run_bench(); else if (A.offline) run_offline(); else loop();
    swarm_free(A.game); CloseWindow();
#endif
    return 0;
}
