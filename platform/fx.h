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
#include "world.h"
int swarm_effects(Presentation *p, const float *ev, size_t ev_len, const float *rows, size_t len, float arena, uint32_t style, float detail, float dt, float real, float *out, size_t cap);
extern FxOut fx;
extern float fx_detail;         // 0..1, scales how many particles are thrown
#endif
