#ifndef DRAFT_H
#define DRAFT_H

// Slipstreams, racers pushing each other apart, and the rubber band (draft.c).
#include "common.h"
#include "physics/bike.h"

void RR_racersDraft(Racer *a, Racer *b, Vec3f *n, f32 d);
void RR_racersRepel(Racer *a, Racer *b, Vec3f *n, f32 d);
void RR_playersRepel(Racer *a, Racer *b, Vec3f *n, f32 d);
void RR_racerRubberBand(Racer *r);

#endif
