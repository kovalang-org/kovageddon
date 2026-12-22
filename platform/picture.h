// The picture of a result, for sharing: the blast's best moment, remembered while the chain runs and drawn again, with words, once it is over.
#ifndef SWARM_PICTURE_H
#define SWARM_PICTURE_H
#include "render.h"
#define PICTURE_W 1200          // the shape of X's and Facebook's cards
#define PICTURE_H 630
// Once a frame, before the frame's own render_set_view(). hud is SWARM_HUD_*. Returns the finished picture's rows once for each result, top to bottom; free with free().
unsigned char *picture_step(const float *hud, double zen_total, const float *inst, int count, const View *v, float dt);
extern int picture_keeps;       // how often this blast's best was beaten
#endif
