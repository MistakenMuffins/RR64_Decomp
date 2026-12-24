#ifndef RACE_END_H
#define RACE_END_H

// After a race (race_end.c).
#include "common.h"

extern s32 g_race_index;    // race, index in the level's list
extern s32 g_race_shown;
extern s32 g_cur_level;     // LEVEL_ number
extern s32 g_name_index;    // letter being entered
extern f32 g_track_length;  // of the race shown in the menu
extern s32 g_grid_columns;  // racers side by side on the grid

void RR_screenReset(void);  // clears the events and the text queue, stops the sound effects

// Called through g_state_table (core/state.c).
void RR_gameSelectEnter(void);
void RR_gameSelectPost(void);
void RR_nameEntryEnter(void);
void RR_nameEntryPost(void);
void RR_raceSelectPost(void);
void RR_wreckedEnter(void);
void RR_wreckedPost(void);
void RR_bustedEnter(void);
void RR_bustedPost(void);
void RR_raceEndEnter(void);
void RR_raceEndRender(void);
void RR_qualifiedEnter(void);
void RR_qualifiedExit(void);
void RR_qualifiedRender(void);
void RR_gameOverPost(void);
void RR_levelWelcomePost(void);
void RR_codeRewardPost(void);
void RR_levelStatsPost(void);
void RR_raceSelectEnter(void);
void RR_levelRaceEnter(void);

#endif
