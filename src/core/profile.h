#ifndef PROFILE_H
#define PROFILE_H

// CPU time, debug bars and the speedometer (profile.c).
#include "common.h"

u32 RR_profileLap(void);    // CPU ticks since the last call
void RR_heapBarDraw(s32 heap);
void RR_speedometerDraw(f32 x, f32 y, f32 scale, f32 rpm, s32 speed, s32 gear);

#endif
