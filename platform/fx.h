// Presentation-only effects: they read events and instances and never feed back into the game.
#ifndef SWARM_FX_H
#define SWARM_FX_H
#include <stdint.h>
#define INST 12                 // floats per drawn instance: the game's ten, then lean and speed
#define KIND_SHARD 9
#define KIND_FIRE 10            // x y z seed scale kind r g b age strength
#define KINDS 11
#define FX_HITS 24
#define FX_SHOCKS 4
typedef struct {
    float hit[FX_HITS*4]; int hits;         // new dents in the floor: x y radius strength
    float shock[FX_SHOCKS*4]; int shocks;   // refracting fronts: x y radius strength
    float punch, hurt, drain, burst;        // envelopes, 0..1
    int kills;                              // in the last frame
} FxOut;
void fx_reset(uint32_t seed);
void fx_style(int style);       // SWARM_HUD_STYLE: what the next blasts are made of
void fx_events(const float *ev, int n, const float *inst, int count, float arena);
void fx_step(float dt, float real_dt);
// Copies the game's instances and appends shards and fire. Returns the number written.
int fx_gather(const float *inst, int count, float dt, float *out, int max);
extern FxOut fx;
extern float fx_detail;         // 0..1, scales how many particles are thrown
#endif
