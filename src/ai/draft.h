#ifndef DRAFT_H
#define DRAFT_H

// Slipstreams, racers pushing each other apart, and the rubber band (draft.c).
#include "common.h"
#include "physics/bike.h"

// a and b are dist from each other, dir points from b to a.
void RR_racersDraft(Racer *a, Racer *b, Vec3f *dir, f32 dist);
void RR_racersRepel(Racer *a, Racer *b, Vec3f *dir, f32 dist);
void RR_playersRepel(Racer *a, Racer *b, Vec3f *dir, f32 dist);

void RR_racerRubberBand(Racer *racer);

#endif
