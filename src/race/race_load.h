#ifndef RACE_LOAD_H
#define RACE_LOAD_H

// Loading a race (race_load.c).
#include "common.h"
#include "race/race.h"
#include "race/race_tables.h"

extern RaceSetup g_race_setup;      // the race about to start

void RR_raceLoadEnter(void);

// Called through g_state_table (core/state.c).
void RR_raceLoadUpdate(void);
void RR_raceLoadRender(void);
void RR_raceLoadExit(void);

#endif
