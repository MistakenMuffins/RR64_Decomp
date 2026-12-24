#ifndef CPU_H
#define CPU_H

// The computer riders: who takes part, and how they ride the path (cpu.c).
#include "common.h"
#include "ai/racer.h"
#include "race/race.h"
#include "world/road.h"

// Per racer (Racer.id).
extern PathPos g_racer_path_pos[];      // where it is on the path (Racer.path)
extern RacerStatus g_racer_status[];    // Racer.status
extern Obstacle *g_next_obstacle[];     // the first one not passed yet

void RR_cpuPickRiders(RaceSetup *s, f32 a, f32 b, f32 c, s32 n);
void RR_racerPickProfile(Racer *r, s32 type);
void RR_cpuInit(Racer *r, Vec3f *start);
void RR_cpuReset(Racer *r);
void RR_cpuWaitControls(Racer *r, u16 *a, u16 *b, f32 *c, f32 *d, Vec3f *v);

// A racer's place on the path.
void RR_racerPathInit(Racer *r, Vec3f *start);
void RR_racerPathReset(Racer *r);
s32 RR_racerTrackUpdate(Racer *r);  // keeps RacerStatus and RacerInfo up to date
void RR_racerFollowPath(Racer *r);  // keeps PathPos up to date
void RR_racerSoundsOnly(Racer *r);  // Racer.update of a racer that isn't driven

#endif
