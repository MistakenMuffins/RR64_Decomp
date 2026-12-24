#ifndef RACE_LOAD_H
#define RACE_LOAD_H

// Loading a race, and the tables of the races (race_load.c).
#include "common.h"
#include "race/race.h"

extern Racer g_racers[];
extern RaceSetup g_race_setup;      // the race about to start
extern s32 g_career_race_counts[];  // per level
extern s32 g_level_race_counts[];   // per level
extern s32 g_repair_costs[];        // per level
extern s32 g_busted_fines[];        // per level

void RR_raceLoadEnter(void);

#endif
