#ifndef PACE_H
#define PACE_H

// How fast a computer rider goes (pace.c).
#include "common.h"
#include "physics/bike.h"

void RR_cpuSetThrottle(Racer *racer, s32 seg, f32 t, u16 *held, f32 *throttle);

#endif
