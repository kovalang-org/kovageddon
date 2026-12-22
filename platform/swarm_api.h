// The one boundary between the game (Kova, `export fn`) and the platform (C, raylib).
// Rules: scalars, pointers and u64 lengths only. No struct crosses by value, no size_t,
// so the same Kova code works on 64-bit desktops and wasm32. C owns the main loop and calls in;
// the game never calls C.
#ifndef SWARM_API_H
#define SWARM_API_H
#include <stdint.h>

typedef struct Game swarm_game;

// Buttons, a bit set.
#define SWARM_BTN_FIRE    1u  // hold to charge, release to detonate
#define SWARM_BTN_DASH    2u
#define SWARM_BTN_START   4u  // start or restart
#define SWARM_BTN_AUTO    8u  // attract mode: the game plays itself (also used for tests and clips)

swarm_game *swarm_new(uint64_t seed);
void swarm_free(swarm_game *g);

// One display frame. dt in seconds (clamped inside). The game runs a fixed 60 Hz step within.
// move is a direction in the plane, length <= 1. aim is a world position.
void swarm_frame(swarm_game *g, float dt, float move_x, float move_y, float aim_x, float aim_y, uint32_t buttons);

// Each writes at most out_len values and returns how many it wrote.
// Instances: SWARM_INSTANCE_FLOATS floats each: x, y, z, angle, scale, kind, r, g, b, glow.
// World: x right, y up the screen, z towards the camera; the arena is centred on 0,0.
#define SWARM_INSTANCE_FLOATS 10
uint64_t swarm_instances(swarm_game *g, float *out, uint64_t out_len);
// Kinds (a whole number held in a float)
#define SWARM_KIND_PLAYER   0
#define SWARM_KIND_CHASER   1
#define SWARM_KIND_DARTER   2
#define SWARM_KIND_BRUTE    3
#define SWARM_KIND_SPARK    4   // particle, additive
#define SWARM_KIND_RING     5   // expanding shockwave: scale is its radius, glow its strength
#define SWARM_KIND_PICKUP   6
#define SWARM_KIND_CHARGE   7   // blast radius preview around the player
#define SWARM_KIND_SHIELDED 8   // an enemy only the player's blast or a brute's explosion can hurt

// HUD state, SWARM_HUD_FLOATS floats, indices below.
#define SWARM_HUD_FLOATS 32
#define SWARM_HUD_PHASE        0  // SWARM_PHASE_*
#define SWARM_PHASE_TITLE    0
#define SWARM_PHASE_HERD     1  // playing: one blast in hand
#define SWARM_PHASE_FAILED   2  // result shown, below the target: START retries the same stage
#define SWARM_PHASE_CHAIN    3  // the blast is spent, the chain is playing out
#define SWARM_PHASE_CLEARED  4  // result shown, target met: START goes on
#define SWARM_PHASE_FINISHED 5  // the last stage is cleared
#define SWARM_HUD_SCORE        1
#define SWARM_HUD_BEST         2
#define SWARM_HUD_CHAIN        3  // current chain count
#define SWARM_HUD_CHAIN_BEST   4
#define SWARM_HUD_MULT         5
#define SWARM_HUD_CHARGE       6  // 0..1
#define SWARM_HUD_HEALTH       7
#define SWARM_HUD_HEALTH_MAX   8
#define SWARM_HUD_WAVE         9  // the stage, from 1
#define SWARM_HUD_ENEMIES     10
#define SWARM_HUD_TIME        11
#define SWARM_HUD_DASH        12  // 0..1, 1 ready
#define SWARM_HUD_CAM_X       13
#define SWARM_HUD_CAM_Y       14
#define SWARM_HUD_CAM_ZOOM    15  // 1 is normal
#define SWARM_HUD_SHAKE       16  // 0..1
#define SWARM_HUD_TIME_SCALE  17  // slow motion now, 1 is normal
#define SWARM_HUD_FLASH       18  // 0..1 full screen flash
#define SWARM_HUD_ARENA_R     19  // arena radius, world units
#define SWARM_HUD_DANGER      20  // 0..1, how close the pack is
#define SWARM_HUD_PERCENT      21  // 0..100, share of this stage's swarm destroyed
#define SWARM_HUD_TARGET       22  // 0..100, share needed to clear the stage
#define SWARM_HUD_TIME_LEFT    23  // seconds until the core goes off by itself
#define SWARM_HUD_MODE         24  // SWARM_MODE_*
#define SWARM_MODE_STAGES 0
#define SWARM_MODE_ZEN    1
#define SWARM_HUD_ZEN_KILLS    25  // destroyed since Zen began, counting up while a chain runs
#define SWARM_HUD_ZEN_BEST     26  // the most one blast has destroyed since Zen began, likewise
#define SWARM_HUD_PALETTE      27  // 0..SWARM_PALETTES-1: the colours of this swarm; 0 in the stages
#define SWARM_PALETTES 6
#define SWARM_HUD_STYLE        28  // 0..SWARM_STYLES-1: how this swarm blows up; 0 in the stages
#define SWARM_STYLES 4
#define SWARM_HUD_AVERAGE      29  // 0..100: mean of the best share of every stage; 0 until all eight are cleared
#define SWARM_HUD_NEXT_IN      30  // Zen's result: seconds until the next swarm comes by itself
#define SWARM_HUD_SWARM        31  // how many enemies this swarm began with
uint64_t swarm_hud(swarm_game *g, float *out, uint64_t out_len);

// Events since the last call, SWARM_EVENT_FLOATS floats each: kind, x, y, strength 0..1.
#define SWARM_EVENT_FLOATS 4
#define SWARM_EV_KILL       1
#define SWARM_EV_DETONATE   2
#define SWARM_EV_HURT       3
#define SWARM_EV_DASH       4
#define SWARM_EV_PICKUP     5
#define SWARM_EV_CHAIN      6   // chain milestone, strength grows
#define SWARM_EV_GAME_OVER  7
#define SWARM_EV_WAVE       8
#define SWARM_EV_START      9
#define SWARM_EV_RESULT    10   // strength is the share destroyed; the chain has ended
uint64_t swarm_events(swarm_game *g, float *out, uint64_t out_len);

// The world's hash, for checking that desktop and web play out the same.
uint64_t swarm_hash(swarm_game *g);

// Goes straight to a stage, 1 to 8 (clamped), playing. For clips and tests.
void swarm_start_stage(swarm_game *g, uint32_t stage);

// Zen: one generated swarm after another, for ever. Nobody fails: the phases are HERD, CHAIN and CLEARED, the target is
// 0, and the next swarm (a WAVE event) comes by itself or with START. SWARM_HUD_WAVE counts the swarms from 1.
// The same seed gives the same swarms. round, from 1, is where to begin; the counts start at 0.
void swarm_start_zen(swarm_game *g, uint64_t seed, uint32_t round);
// Back to the title and its demonstration, from anywhere.
void swarm_title(swarm_game *g);
#endif
