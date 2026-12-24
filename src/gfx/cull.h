#ifndef CULL_H
#define CULL_H

// What is in sight of the current view (cull.c).
#include "common.h"
#include "gfx/view.h"

void RR_cullSetup(s32 basis);               // first: VIEW_BASIS_ number
s32 RR_cullBoxVisible(CullBox *box);       // in that basis
s32 RR_cullPointVisible(Vec3f *pos);         // a position on the track
void RR_cullInsts(void);

#endif
