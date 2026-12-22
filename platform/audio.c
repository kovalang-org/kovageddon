// Every sound is computed here at start-up; a small mixer plays them. Voices are limited per kind and the bus
// has a limiter, so 500 deaths in one frame are a dense crackle and never a clipped one.
#include "audio.h"
#include "raylib.h"
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#define RATE 44100
#define TAU 6.2831853f
#define VOICES 48
#define QUEUE 256
typedef struct { float *d; int n; } Sample;
typedef struct { int snd; float gain, rate, pan, delay; } Cmd;
typedef struct { int snd; double pos; float rate, l, r; int wait; unsigned age; } Voice;
static Sample smp[SND_COUNT];
static const int LIMIT[SND_COUNT] = { [SND_POP]=16, [SND_BOOM]=2, [SND_DASH]=2, [SND_HURT]=2, [SND_PICKUP]=3, [SND_FAIL]=1, [SND_CLEAR]=1, [SND_MILESTONE]=2, [SND_START]=1, [SND_TARGET]=1, [SND_TITLE]=1, [SND_TICK]=3, [SND_DROP]=1, [SND_KICK]=2, [SND_HAT]=3, [SND_BASS]=3, [SND_ARP]=5, [SND_CLAP]=2 };
static Cmd queue[QUEUE]; static atomic_uint head, tail;
static Voice voice[VOICES]; static unsigned age;
static _Atomic int a_scene; static _Atomic float a_tension, a_charge, a_slow, a_hush; static _Atomic bool a_mute, a_no_music, a_no_sound;
static AudioStream stream; static bool opened;

static unsigned ns = 77; static float noise(void) { ns ^= ns << 13; ns ^= ns >> 17; ns ^= ns << 5; return (float)(ns >> 8)/8388608.0f - 1; }
static float *make(Snd s, float seconds) { smp[s].n = (int)(seconds*RATE); return smp[s].d = calloc((size_t)smp[s].n + 2, sizeof(float)); }
static float saw(float p) { return 2*(p - floorf(p)) - 1; }
static void norm(Snd s, float peak) { float m = 1e-6f; for (int i = 0; i < smp[s].n; i++) m = fmaxf(m, fabsf(smp[s].d[i])); int f = smp[s].n > 400 ? 400 : smp[s].n; for (int i = 0; i < smp[s].n; i++) smp[s].d[i] *= peak/m; for (int i = 0; i < f; i++) smp[s].d[smp[s].n - 1 - i] *= (float)i/(float)f; }

void audio_init(void) {
    float *d, p = 0, lp = 0, lp2 = 0;
    #define EACH(S, T) d = make(S, T); p = lp = lp2 = 0; for (int i = 0; i < smp[S].n; i++)
    #define t ((float)i/RATE)
    EACH(SND_POP, .13f) { p += (520 + 900*expf(-t*70))/RATE; lp += (noise() - lp)*.5f; d[i] = (sinf(TAU*p) + .3f*sinf(TAU*2*p))*expf(-t*34) + lp*expf(-t*150)*.9f; } norm(SND_POP, .8f);
    EACH(SND_BOOM, 2.4f) { p += (30 + 130*expf(-t*11))/RATE; float c = .02f + .5f*expf(-t*7); lp += (noise() - lp)*c; lp2 += (lp - lp2)*c; d[i] = tanhf(2.4f*sinf(TAU*p)*expf(-t*1.9f) + 3.4f*lp2*expf(-t*2.6f) + noise()*expf(-t*60)*.9f); } norm(SND_BOOM, .98f);
    EACH(SND_DASH, .26f) { float e = sinf(3.1416f*powf(t/.26f, .5f)), c = .08f + .35f*t/.26f; lp += (noise() - lp)*c; lp2 += (lp - lp2)*c*.5f; d[i] = (lp - lp2)*e; } norm(SND_DASH, .5f);
    EACH(SND_HURT, .4f) { p += (190 - 260*t)/RATE; d[i] = tanhf(3*saw(p) + 2*noise()*expf(-t*20))*expf(-t*9); } norm(SND_HURT, .6f);
    EACH(SND_PICKUP, .5f) { static const float f[4] = { 784, 988, 1175, 1568 }; int k = (int)(t/.055f); k = k > 3 ? 3 : k; float u = t - .055f*(float)k; p += f[k]/RATE; d[i] = (sinf(TAU*p) + .25f*sinf(TAU*3*p))*expf(-u*9); } norm(SND_PICKUP, .4f);
    EACH(SND_FAIL, 1.8f) { float k = 1 - .18f*t; d[i] = 0; static const float f[4] = { 110, 130.8f, 164.8f, 55 }; for (int j = 0; j < 4; j++) d[i] += saw(f[j]*k*t + (float)j*.3f); lp += (d[i] - lp)*(.02f + .12f*expf(-t*3)); d[i] = lp*expf(-t*1.7f); } norm(SND_FAIL, .55f);
    EACH(SND_CLEAR, 2.2f) { static const float f[6] = { 110, 220, 277.2f, 329.6f, 440, 659.3f }; float s = 0; for (int j = 0; j < 6; j++) if (t > .05f*(float)j) s += saw(f[j]*t) + saw(f[j]*1.004f*t); lp += (s - lp)*(.04f + .22f*expf(-t*2)); d[i] = lp*expf(-t*1.5f); } norm(SND_CLEAR, .55f);
    EACH(SND_MILESTONE, .5f) { float s = sinf(TAU*880*t) + sinf(TAU*1318.5f*t) + .5f*sinf(TAU*1760*t); d[i] = s*expf(-t*8)*(1 - expf(-t*300)); } norm(SND_MILESTONE, .35f);
    EACH(SND_START, .7f) { p += (110 + 900*t*t)/RATE; lp += (saw(p) + saw(p*1.5f) - lp)*(.05f + .4f*t); d[i] = lp*(t < .55f ? t/.55f : (0.7f - t)/.15f); } norm(SND_START, .45f);
    EACH(SND_TARGET, 1.4f) { static const float f[4] = { 440, 659.3f, 880, 1318.5f }; float s = 0; for (int j = 0; j < 4; j++) s += sinf(TAU*f[j]*t) + .4f*sinf(TAU*f[j]*2.003f*t); d[i] = s*expf(-t*3.2f)*(1 - expf(-t*500)) + noise()*expf(-t*18)*1.2f; } norm(SND_TARGET, .6f);
    // the title: a hit, and under it a chord that climbs until play begins
    EACH(SND_TITLE, 2.4f) { static const float f[4] = { 55, 110, 164.8f, 220 }; float s = 0, up = t/2.4f; for (int j = 0; j < 4; j++) s += saw(f[j]*t) + saw(f[j]*1.006f*t); p += (180 + 1500*up*up*up)/RATE; lp += (s + 1.5f*up*saw(p) - lp)*(.015f + .30f*expf(-t*5) + .22f*up*up);
        d[i] = tanhf(.35f*lp*(expf(-t*2.6f) + .55f*up*up) + 1.5f*sinf(TAU*(48*t + 3.2f*(1 - expf(-t*20))))*expf(-t*4.5f) + noise()*expf(-t*45)*.6f); } norm(SND_TITLE, .7f);
    EACH(SND_TICK, .045f) { p += (1250 + 900*expf(-t*200))/RATE; d[i] = (sinf(TAU*p) + .4f*sinf(TAU*2.01f*p))*expf(-t*95); } norm(SND_TICK, .4f);
    EACH(SND_DROP, 1.3f) { p += (36 + 190*expf(-t*7))/RATE; lp += (noise() - lp)*(.02f + .4f*expf(-t*9)); d[i] = tanhf(2.2f*sinf(TAU*p)*expf(-t*2.8f) + 1.8f*lp*expf(-t*6)); } norm(SND_DROP, .85f);
    EACH(SND_KICK, .32f) { p += (44 + 150*expf(-t*38))/RATE; d[i] = tanhf(1.8f*sinf(TAU*p))*expf(-t*11) + noise()*expf(-t*400)*.4f; } norm(SND_KICK, .8f);
    EACH(SND_HAT, .07f) { float x = noise(); lp += (x - lp)*.55f; d[i] = (x - lp)*expf(-t*70); } norm(SND_HAT, .3f);
    EACH(SND_CLAP, .22f) { float x = noise(); lp += (x - lp)*.35f; lp2 += (lp - lp2)*.08f; d[i] = (lp - lp2)*(expf(-t*24) + (t < .03f ? .7f*expf(-fmodf(t, .01f)*300) : 0)); } norm(SND_CLAP, .45f);
    EACH(SND_BASS, .22f) { float s = saw(55*t) + saw(55.4f*t) + .6f*sinf(TAU*55*t); lp += (s - lp)*(.03f + .22f*expf(-t*22)); lp2 += (lp - lp2)*.35f; d[i] = lp2*expf(-t*7); } norm(SND_BASS, .6f);
    EACH(SND_ARP, .30f) { float s = saw(440*t) + saw(442.5f*t); lp += (s - lp)*(.06f + .35f*expf(-t*20)); d[i] = lp*expf(-t*11); } norm(SND_ARP, .3f);
    #undef t
}

void audio_play(Snd s, float gain, float rate, float pan, float delay) {
    unsigned h = atomic_load_explicit(&head, memory_order_relaxed);
    if (h - atomic_load_explicit(&tail, memory_order_acquire) >= QUEUE) return;
    queue[h%QUEUE] = (Cmd){ (int)s, gain, rate, pan, delay }; atomic_store_explicit(&head, h + 1, memory_order_release);
}
void audio_kills(int count, float percent, float pan) {
    static const int PENTA[5] = { 0, 3, 5, 7, 10 };
    int k = count < 1 ? 0 : count < 3 ? 1 : count < 12 ? 2 : count < 60 ? 3 : 4;      // voices per frame, whatever the count
    for (int i = 0; i < k; i++) {
        int step = (int)(percent*.20f) + rand()%3; float semi = (float)(PENTA[step%5] + 12*(step/5)) - 14;
        audio_play(SND_POP, (.30f + .10f*log2f(1 + (float)count))/sqrtf((float)k), powf(2, semi/12), pan + ((float)(rand()%100) - 50)/90, (float)i/60/(float)k + (float)(rand()%5)*.001f);
    }
}
void audio_state(int scene, float tension, float charge, float slow) { a_scene = scene; a_tension = tension; a_charge = charge; a_slow = slow; }
void audio_hush(float s) { a_hush = s; }
void audio_mute(bool on) { a_mute = on; }
void audio_levels(bool music, bool sound) { a_no_music = !music; a_no_sound = !sound; }

static void start(const Cmd *c) {
    int same = 0, oldest = -1, freev = -1, any = 0;
    for (int i = 0; i < VOICES; i++) {
        if (voice[i].snd < 0) { freev = i; continue; }
        if (voice[i].age < voice[any].age || voice[any].snd < 0) any = i;
        if (voice[i].snd == c->snd) { same++; if (oldest < 0 || voice[i].age < voice[oldest].age) oldest = i; }
    }
    int v = same >= LIMIT[c->snd] ? oldest : freev >= 0 ? freev : any;
    float p = c->pan < -1 ? -1 : c->pan > 1 ? 1 : c->pan;
    voice[v] = (Voice){ c->snd, 0, c->rate, c->gain*sqrtf(.5f - .35f*p), c->gain*sqrtf(.5f + .35f*p), (int)(c->delay*RATE), ++age };
}

#define ECHO 15876   // 3/16 of a bar at 125 bpm
static float echo_l[ECHO], echo_r[ECHO]; static int echo_at;
void audio_render(float *out, unsigned frames) {
    static bool ready; static double beat; static int step; static float g_music, limit = 1, drone_p, drone_lp, rise_p, hush, duck, bright, lpl, lpr;
    if (!ready) { for (int i = 0; i < VOICES; i++) voice[i].snd = -1; ready = true; }
    unsigned tl = atomic_load_explicit(&tail, memory_order_relaxed), hd = atomic_load_explicit(&head, memory_order_acquire);
    for (; tl != hd; tl++) start(&queue[tl%QUEUE]);
    atomic_store_explicit(&tail, tl, memory_order_release);
    int scene = a_scene; float tension = a_tension, charge = a_charge, slow = a_slow; bool mute = a_mute, no_music = a_no_music, no_sound = a_no_sound; float hs = atomic_exchange(&a_hush, 0); if (hs > 0) hush = hs;
    static const int ROOT[4] = { 0, 0, -4, -2 }, BASS[16] = { 0,9,0,0, 9,0,0,3, 0,9,0,0, 9,0,7,5 }, ARP[8] = { 0, 7, 12, 15, 12, 19, 15, 24 };
    for (unsigned f = 0; f < frames; f++) {
        // sequencer: sixteenths, a little faster as the clock runs down
        beat += (118 + 14*(scene == 1 ? tension : 0))*(1 - .4f*slow)/60*4/RATE;
        if (beat >= 1) {
            beat -= 1; int s = step++, q = s%16, root = ROOT[(s/16)%4]; float sw = .02f; Cmd c;
            #define PLAY(S, G, SEMI, PAN) (c = (Cmd){ S, G, powf(2, (float)(SEMI)/12), PAN, 0 }, start(&c))
            if (scene != 2) {
                float e = scene == 1 ? .35f + .65f*tension : .25f; (void)sw;
                if (q%4 == 0 && scene == 1) { PLAY(SND_KICK, .55f + .3f*e, 0, 0); duck = 1; } else if (q%8 == 0) { PLAY(SND_KICK, .4f, 0, 0); duck = .6f; }
                if (BASS[q] != 9) PLAY(SND_BASS, .30f + .28f*e, root + BASS[q]%7*(scene == 1), 0);
                if (scene == 1 && (q%4 == 2 || (tension > .45f && q%2 == 1))) PLAY(SND_HAT, .22f + .3f*tension, 0, q%4 == 2 ? .2f : -.4f);
                if (scene == 1 && tension > .25f && q%8 == 4) PLAY(SND_CLAP, .3f + .3f*tension, 0, 0);
                if (scene == 1 ? tension > .5f || q%4 == 1 : q%2 == 0) PLAY(SND_ARP, scene == 1 ? .12f + .3f*tension : .13f, root + ARP[(s*3)%8] + (tension > .8f ? 12 : 0), sinf((float)s)*.6f);
            }
        }
        float l = 0, r = 0, ml = 0, mr = 0;
        for (int i = 0; i < VOICES; i++) {
            Voice *v = &voice[i]; if (v->snd < 0) continue;
            if (v->wait > 0) { v->wait--; continue; }
            int k = (int)v->pos; if (k >= smp[v->snd].n - 1) { v->snd = -1; continue; }
            float fr = (float)(v->pos - k), x = smp[v->snd].d[k]*(1 - fr) + smp[v->snd].d[k + 1]*fr; v->pos += v->rate;
            if (v->snd >= SND_KICK) { ml += x*v->l; mr += x*v->r; } else { l += x*v->l; r += x*v->r; }
        }
        // a drone that opens up with the tension, and a riser that follows the charge
        drone_p += 55.0f/RATE; if (drone_p >= 1000) drone_p -= 1000;
        float want = scene == 1 ? .10f + .24f*tension : scene == 2 ? .10f : .08f, dr = saw(drone_p) + saw(drone_p*1.5f + .3f) + saw(drone_p*1.006f);
        drone_lp += (dr*want - drone_lp)*(.006f + .05f*tension*tension);
        rise_p += (90 + 520*charge*charge)/RATE; if (rise_p > 1000) rise_p -= 1000; static float rg; rg += ((charge > .01f && scene == 1 ? .05f + .13f*charge : 0) - rg)*.002f;
        float rise = (saw(rise_p) + sinf(TAU*rise_p*2))*rg;
        duck *= .99985f;
        float mg = hush > 0 ? 0 : scene == 2 ? .0f : scene == 1 ? 1 : .75f; g_music += (mg - g_music)*(mg < g_music ? .01f : .0004f);
        bright += ((slow > .3f ? .06f : 1) - bright)*.0005f; ml *= g_music; mr *= g_music; lpl += (ml - lpl)*bright; lpr += (mr - lpr)*bright;
        float dg = (1 - .5f*duck)*(hush > 0 ? .0f : 1), hg = 1; if (hush > 0) { hush -= 1.0f/RATE; hg = .12f; }
        static float hgs = 1; hgs += (hg - hgs)*(hg < hgs ? .02f : .2f);
        static float gm = 1, gs = 1; gm += ((no_music ? 0 : 1) - gm)*.002f; gs += ((no_sound ? 0 : 1) - gs)*.002f;   // the player's two switches
        l = (l + rise)*hgs*gs + (lpl + drone_lp*dg*hgs)*gm; r = (r + rise)*hgs*gs + (lpr + drone_lp*dg*hgs)*gm;
        float el = echo_l[echo_at], er = echo_r[echo_at]; echo_l[echo_at] = l*.20f + er*.36f; echo_r[echo_at] = r*.20f + el*.36f; echo_at = (echo_at + 1)%ECHO;
        l += el*hgs; r += er*hgs;
        float pk = fmaxf(fabsf(l), fabsf(r))*limit; if (pk > .82f) limit *= .82f/pk; limit += (1 - limit)*.00004f;
        static float mg2 = 1; mg2 += ((mute ? 0 : 1) - mg2)*.003f;
        out[f*2] = tanhf(l*limit)*.95f*mg2; out[f*2 + 1] = tanhf(r*limit)*.95f*mg2;
    }
}
static void callback(void *buf, unsigned frames) { audio_render(buf, frames); }
void audio_open(void) {
    if (opened) return;
    opened = true; atomic_store_explicit(&tail, atomic_load(&head), memory_order_release);   // not what the demo piled up in silence
    InitAudioDevice(); if (!IsAudioDeviceReady()) return;
    SetAudioStreamBufferSizeDefault(1024); stream = LoadAudioStream(RATE, 32, 2); SetAudioStreamCallback(stream, callback); PlayAudioStream(stream);
}
