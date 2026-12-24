#ifndef RACE_SETUP_H
#define RACE_SETUP_H

// Setting the race up, and the state hooks from the race to its statistics (race_setup.c).
#include "common.h"

#define CONTROLLERS_ALL 0xF         // g_controller_mask: all four are read

extern s32 g_countdown;             // to the start: 0, 1, 2, then 3; -1: not begun
extern f32 g_last_finish_time;      // when a racer last finished, computer riders too
extern f32 g_opponent_skill;
extern s32 g_level_weapon[][2];     // weapon a player starts with, by speed class and Rider.kind
extern f32 g_stat_text_scale;

void RR_raceTakeRacers(void);   // takes the racers from the pools and sets them up
void RR_raceGridSetup(void);    // puts them on the grid, starts the countdown
void RR_trafficSort(void);      // sorts the vehicles by distance
void RR_statLinesReset(void);
void RR_statsSoloDraw(f32 *x, f32 *y, s32 *line);
void RR_statsAwardsDraw(f32 *x, f32 *y, s32 *line);

// Called through g_state_table (core/state.c).
void RR_raceSetupSingle(void);
void RR_raceSetupMulti(void);
void RR_raceKeepWeapons(void);
void RR_raceStart(void);
void RR_attractFinishEnter(void);
void RR_raceFinish(void);
void RR_raceTick(void);
void RR_racePost(void);
void RR_raceIntroPost(void);
void RR_raceResultsPost(void);
void RR_statsPost(void);
void RR_wreckedCardEnter(void);
void RR_bustedCardEnter(void);
void RR_wreckedCardPost(void);
void RR_bustedCardPost(void);
void RR_attractLoadEnter(void);
void RR_attractFinishExit(void);
void RR_attractRacePost(void);
void RR_titlePost(void);
void RR_attractRaceEnter(void);

#endif
