#ifndef LANE_H
#define LANE_H

// Where on the road a computer rider wants to be (lane.c).
#include "common.h"
#include "physics/bike.h"

void RR_cpuPickOffset(Racer *racer);
f32 RR_cpuRandOffset(Racer *racer);     // anywhere between the road's edges

#endif
