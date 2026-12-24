#ifndef PAUSE_H
#define PAUSE_H

// Pausing the race (pause.c).
#include "common.h"

extern s32 g_pause_player;
extern u16 g_pause_resume;  // carry on
extern u16 g_pause_quit;    // quit the race

u16 RR_pauseUpdate(void);   // returns whether the race is paused

#endif
