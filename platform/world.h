// The arena's colours, one set for each of the game's palettes (SWARM_HUD_PALETTE): they set the swarm off, not match it.
#ifndef SWARM_WORLD_H
#define SWARM_WORLD_H
typedef struct { float floor[3], sheen[3], grid[3], rim[3], face[3], edge[3], window_a[3], window_b[3], dust[3], sky[3], accent[3]; } World;
extern World world;                     // as shown now
void world_step(int palette, float dt); // blends to a palette in half a second; the first call and dt <= 0 go there at once
#endif
