#ifndef CULL_H
#define CULL_H

// What is in sight of the current view (cull.c).
#include "common.h"
#include "gfx/view.h"

void RR_cullSetup(s32 i);
s32 RR_cullBoxVisible(CullBox *box);
s32 RR_cullPointVisible(Vec3f *pos);
void RR_cullInsts(void);

#endif
