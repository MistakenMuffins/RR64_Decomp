#ifndef RACE_TABLES_H
#define RACE_TABLES_H

// The racers, the levels and their races (race_tables.c).
#include "common.h"
#include "race/race.h"

extern Racer g_racers[];

// Per level, LEVEL_1 to LEVEL_5.
extern s32 g_repair_costs[];
extern s32 g_busted_fines[];
extern RaceSetup *g_career_races[];     // the races, for the big game
extern s32 g_career_race_counts[];
extern RaceSetup *g_level_races[];      // the same races, for the other menus

extern s32 g_level_race_counts[];       // per level, the arenas too

// The levels without a list of races: tracks, by g_race_index.
extern s32 g_scooter_tracks[];
extern s32 g_insanity_tracks[];
extern s32 g_cop_mode_tracks[];
extern s32 g_arena_tracks[];

extern char *g_mode_names[];            // by GAME_MODE_ number

#endif
