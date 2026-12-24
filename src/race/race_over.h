#ifndef RACE_OVER_H
#define RACE_OVER_H

// Whether the race is over (race_over.c).
#include "common.h"

extern u16 g_pause_quit;    // set in the pause menu: quit the race

s32 RR_raceIsOver(void);

// Called through g_state_table (core/state.c).
void RR_menuExit(void);
void RR_mainMenuPost(void);

#endif
