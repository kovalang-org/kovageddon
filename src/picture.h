// The picture of a result, for sharing: the blast's best moment, remembered while the chain runs and drawn again, with words, once it is over.
#ifndef SWARM_PICTURE_H
#define SWARM_PICTURE_H
#include "render.h"
#define PICTURE_W 1200          // the shape of X's and Facebook's cards
#define PICTURE_H 630
// Once per frame. The platform takes ownership of the finished RGBA buffer.
#include "world.h"
void swarm_picture(Presentation *p, const float *hud, size_t hud_len, double zen_total, const float *inst, size_t len, const void *v, float dt);
void picture_ready(const unsigned char *pixels, int keeps);
#endif
