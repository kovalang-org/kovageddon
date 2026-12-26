void game_arg(const char *arg);
int game_run(void);
#include "platform/hud.h"
#include "platform/picture.h"

static inline FxOut effects_now(void) { return fx; }
static inline void effects_show(FxOut value) { fx = value; }
#include <math.h>
