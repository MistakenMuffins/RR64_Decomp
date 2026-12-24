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

void RR_cpuPickRiders(RaceSetup *setup, f32 skill_min, f32 skill_max, f32 first_skill, s32 first_count);
void RR_racerPickProfile(Racer *racer, s32 type);
void RR_cpuInit(Racer *racer, Vec3f *start);
void RR_cpuReset(Racer *racer);
void RR_cpuWaitControls(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer);

// A racer's place on the path.
void RR_racerPathInit(Racer *racer, Vec3f *start);
void RR_racerPathReset(Racer *racer);
s32 RR_racerTrackUpdate(Racer *racer);  // keeps RacerStatus and RacerInfo up to date
void RR_racerFollowPath(Racer *racer);  // keeps PathPos up to date
void RR_racerSoundsOnly(Racer *racer);  // Racer.update of a player after the finish

#endif
