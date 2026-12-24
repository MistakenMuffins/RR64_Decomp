#ifndef RACE_END_H
#define RACE_END_H

// After a race (race_end.c).
#include "common.h"

extern s32 g_race_index;    // race, index in the level's list
extern s32 g_race_shown;
extern s32 g_cur_level;     // LEVEL_ number
extern s32 g_name_index;    // letter being entered

void RR_screenReset(void);  // clears the events and the text queue, stops the sound effects

#endif
