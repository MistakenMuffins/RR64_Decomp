#ifndef STATE_ENTER_H
#define STATE_ENTER_H

// Entering the title, the statistics and the menus; the menus' tick, render and update (state_enter.c).
#include "common.h"

// Called through g_state_table (core/state.c).
void RR_titleEnter(void);
void RR_statsEnter(void);
void RR_mainMenuEnter(void);
void RR_raceSetupEnter(void);
void RR_introTick(void);
void RR_menuTick(void);
void RR_menuRender(void);
void RR_menuUpdate(void);

#endif
