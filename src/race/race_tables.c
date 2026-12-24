// Tables of the levels and their races; no code (.data 0x800A68A0 - 0x800A7484, between race_load.c's and race_over.c's).
#include "common.h"
#include "race/race_tables.h"

s32 g_repair_costs[5] = {300, 500, 1000, 1500, 3000};
s32 g_busted_fines[5] = {150, 250, 650, 950, 1300};

// Prize money by place.
#define PRIZES_LEVEL_1 {600, 500, 400, 250, 100, 50}
#define PRIZES_LEVEL_2 {850, 750, 600, 300, 200, 100}
#define PRIZES_LEVEL_3 {1700, 1500, 1200, 800, 600, 500}
#define PRIZES_LEVEL_4 {3100, 2600, 2000, 1000, 800, 600}
#define PRIZES_LEVEL_5 {5500, 4500, 3000, 1500, 1200, 1000}

// The levels' races: level, mode, track, -, prizes, -, computer riders, how many per gang (in the order of
// g_gang_order's row), then cops, traffic and pedestrians per km.
static RaceSetup s_races_level_1[6] = {
    {LEVEL_1, GAME_MODE_THRASH, 0, {0}, PRIZES_LEVEL_1, {0}, PROFILE_TYPE_LEVEL_1, {5, 5}, 0.0f, 0.2f, 0.2f},
    {LEVEL_1, GAME_MODE_THRASH, 1, {0}, PRIZES_LEVEL_1, {0}, PROFILE_TYPE_LEVEL_1, {3, 3, 2, 2, 0, 0, 1}, 0.25f, 0.25f, 0.25f},
    {LEVEL_1, GAME_MODE_THRASH, 2, {0}, PRIZES_LEVEL_1, {0}, PROFILE_TYPE_LEVEL_1, {3, 3, 2, 2, 0, 0, 1}, 0.0f, 0.5f, 0.5f},
    {LEVEL_1, GAME_MODE_THRASH, 3, {0}, PRIZES_LEVEL_1, {0}, PROFILE_TYPE_LEVEL_1, {3, 3, 2, 2, 0, 0, 1}, 0.25f, 1.0f, 1.0f},
    {LEVEL_1, GAME_MODE_THRASH, 4, {0}, PRIZES_LEVEL_1, {0}, PROFILE_TYPE_LEVEL_1, {4, 3, 3, 0, 0, 0, 1}, 0.25f, 2.0f, 0.5f},
    {LEVEL_1, GAME_MODE_THRASH, 5, {0}, PRIZES_LEVEL_1, {0}, PROFILE_TYPE_LEVEL_1, {4, 3, 0, 3, 0, 0, 1}, 0.25f, 2.0f, 1.0f},
};
static RaceSetup s_races_level_2[8] = {
    {LEVEL_2, GAME_MODE_THRASH, 6, {0}, PRIZES_LEVEL_2, {0}, PROFILE_TYPE_LEVEL_2, {6, 5}, 0.0f, 3.0f, 1.0f},
    {LEVEL_2, GAME_MODE_THRASH, 7, {0}, PRIZES_LEVEL_2, {0}, PROFILE_TYPE_LEVEL_2, {3, 4, 0, 4, 0, 0, 1}, 0.25f, 1.5f, 1.5f},
    {LEVEL_2, GAME_MODE_THRASH, 8, {0}, PRIZES_LEVEL_2, {0}, PROFILE_TYPE_LEVEL_2, {4, 4, 0, 3, 0, 0, 1}, 0.25f, 1.0f, 3.0f},
    {LEVEL_2, GAME_MODE_THRASH, 9, {0}, PRIZES_LEVEL_2, {0}, PROFILE_TYPE_LEVEL_2, {4, 4, 0, 3, 0, 0, 1}, 0.0f, 3.5f, 0.5f},
    {LEVEL_2, GAME_MODE_THRASH, 10, {0}, PRIZES_LEVEL_2, {0}, PROFILE_TYPE_LEVEL_2, {4, 4, 0, 3, 0, 0, 1}, 0.25f, 1.5f, 1.5f},
    {LEVEL_2, GAME_MODE_THRASH, 11, {0}, PRIZES_LEVEL_2, {0}, PROFILE_TYPE_LEVEL_2, {4, 4, 0, 3, 0, 0, 1}, 0.25f, 1.5f, 1.5f},
    {LEVEL_2, GAME_MODE_THRASH, 12, {0}, PRIZES_LEVEL_2, {0}, PROFILE_TYPE_LEVEL_2, {3, 4, 0, 4, 0, 0, 1}, 0.5f, 3.0f, 1.5f},
    {LEVEL_2, GAME_MODE_THRASH, 13, {0}, PRIZES_LEVEL_2, {0}, PROFILE_TYPE_LEVEL_2, {3, 4, 0, 4, 0, 0, 1}, 0.25f, 1.5f, 1.5f},
};
static RaceSetup s_races_level_3[8] = {
    {LEVEL_3, GAME_MODE_THRASH, 14, {0}, PRIZES_LEVEL_3, {0}, PROFILE_TYPE_LEVEL_3, {5, 5}, 0.0f, 1.0f, 1.0f},
    {LEVEL_3, GAME_MODE_THRASH, 15, {0}, PRIZES_LEVEL_3, {0}, PROFILE_TYPE_LEVEL_3, {4, 3, 0, 2, 0, 0, 1}, 0.25f, 3.0f, 3.0f},
    {LEVEL_3, GAME_MODE_THRASH, 16, {0}, PRIZES_LEVEL_3, {0}, PROFILE_TYPE_LEVEL_3, {4, 4, 0, 2, 0, 0, 1}, 0.25f, 3.0f, 1.0f},
    {LEVEL_3, GAME_MODE_THRASH, 17, {0}, PRIZES_LEVEL_3, {0}, PROFILE_TYPE_LEVEL_3, {4, 4, 0, 2, 0, 0, 2}, 0.5f, 2.0f, 1.0f},
    {LEVEL_3, GAME_MODE_THRASH, 18, {0}, PRIZES_LEVEL_3, {0}, PROFILE_TYPE_LEVEL_3, {4, 4, 0, 2, 0, 0, 1}, 0.2f, 5.0f, 0.5f},
    {LEVEL_3, GAME_MODE_THRASH, 19, {0}, PRIZES_LEVEL_3, {0}, PROFILE_TYPE_LEVEL_3, {4, 3, 0, 2, 0, 0, 2}, 0.2f, 4.0f, 2.0f},
    {LEVEL_3, GAME_MODE_THRASH, 20, {0}, PRIZES_LEVEL_3, {0}, PROFILE_TYPE_LEVEL_3, {3, 4, 0, 3, 0, 0, 1}, 0.1f, 4.0f, 2.0f},
    {LEVEL_3, GAME_MODE_THRASH, 21, {0}, PRIZES_LEVEL_3, {0}, PROFILE_TYPE_LEVEL_3, {3, 4, 0, 3, 0, 0, 2}, 0.3f, 5.0f, 1.0f},
};
static RaceSetup s_races_level_4[8] = {
    {LEVEL_4, GAME_MODE_THRASH, 22, {0}, PRIZES_LEVEL_4, {0}, PROFILE_TYPE_LEVEL_4, {5, 5}, 0.0f, 5.5f, 1.5f},
    {LEVEL_4, GAME_MODE_THRASH, 23, {0}, PRIZES_LEVEL_4, {0}, PROFILE_TYPE_LEVEL_4, {4, 3, 0, 3, 0, 0, 2}, 0.25f, 6.5f, 1.5f},
    {LEVEL_4, GAME_MODE_THRASH, 24, {0}, PRIZES_LEVEL_4, {0}, PROFILE_TYPE_LEVEL_4, {2, 2, 0, 2, 0, 0, 6}, 1.0f, 2.5f, 0.5f},
    {LEVEL_4, GAME_MODE_THRASH, 25, {0}, PRIZES_LEVEL_4, {0}, PROFILE_TYPE_LEVEL_4, {3, 3, 0, 3, 0, 0, 2}, 0.5f, 6.5f, 1.5f},
    {LEVEL_4, GAME_MODE_THRASH, 26, {0}, PRIZES_LEVEL_4, {0}, PROFILE_TYPE_LEVEL_4, {3, 3, 0, 3, 0, 0, 2}, 0.25f, 7.5f, 0.5f},
    {LEVEL_4, GAME_MODE_THRASH, 27, {0}, PRIZES_LEVEL_4, {0}, PROFILE_TYPE_LEVEL_4, {3, 3, 0, 3, 0, 0, 2}, 0.25f, 3.5f, 0.5f},
    {LEVEL_4, GAME_MODE_THRASH, 28, {0}, PRIZES_LEVEL_4, {0}, PROFILE_TYPE_LEVEL_4, {3, 3, 0, 3, 0, 0, 2}, 0.25f, 7.5f, 1.5f},
    {LEVEL_4, GAME_MODE_THRASH, 29, {0}, PRIZES_LEVEL_4, {0}, PROFILE_TYPE_LEVEL_4, {3, 3, 0, 3, 0, 0, 3}, 0.5f, 6.5f, 0.1f},
};
static RaceSetup s_races_level_5[8] = {
    {LEVEL_5, GAME_MODE_THRASH, 30, {0}, PRIZES_LEVEL_5, {0}, PROFILE_TYPE_LEVEL_5, {4, 3, 0, 3}, 0.0f, 7.0f, 2.0f},
    {LEVEL_5, GAME_MODE_THRASH, 31, {0}, PRIZES_LEVEL_5, {0}, PROFILE_TYPE_LEVEL_5, {3, 3, 0, 3, 0, 0, 3}, 0.5f, 2.0f, 3.0f},
    {LEVEL_5, GAME_MODE_THRASH, 32, {0}, PRIZES_LEVEL_5, {0}, PROFILE_TYPE_LEVEL_5, {4, 3, 0, 3, 0, 0, 1}, 0.5f, 8.0f, 2.0f},
    {LEVEL_5, GAME_MODE_THRASH, 33, {0}, PRIZES_LEVEL_5, {0}, PROFILE_TYPE_LEVEL_5, {4, 3, 0, 3, 0, 0, 2}, 0.5f, 5.0f, 1.0f},
    {LEVEL_5, GAME_MODE_THRASH, 34, {0}, PRIZES_LEVEL_5, {0}, PROFILE_TYPE_LEVEL_5, {3, 4, 0, 3}, 0.15f, 10.0f, 1.0f},
    {LEVEL_5, GAME_MODE_THRASH, 35, {0}, PRIZES_LEVEL_5, {0}, PROFILE_TYPE_LEVEL_5, {3, 4, 0, 3, 0, 0, 2}, 0.5f, 12.0f, 0.1f},
    {LEVEL_5, GAME_MODE_THRASH, 36, {0}, PRIZES_LEVEL_5, {0}, PROFILE_TYPE_LEVEL_5, {2, 5, 0, 0, 0, 0, 5}, 0.75f, 4.0f, 1.0f},
    {LEVEL_5, GAME_MODE_THRASH, 37, {0}, PRIZES_LEVEL_5, {0}, PROFILE_TYPE_LEVEL_5, {2, 9}, 0.2f, 15.0f, 0.1f},
};

// The track of each race on the other levels.
s32 g_scooter_tracks[9] = {49, 50, 51, 52, 53, 55, 56, 57, 46};
s32 g_insanity_tracks[8] = {43, 44, 45, 47, 48, 54, 37, 46};
s32 g_cop_mode_tracks[5] = {31, 23, 15, 7, 1};
s32 g_arena_tracks[5] = {38, 39, 40, 41, 42};

RaceSetup *g_career_races[5] = {
    s_races_level_1, s_races_level_2, s_races_level_3, s_races_level_4, s_races_level_5,
};
s32 g_career_race_counts[5] = {6, 8, 8, 8, 8};
RaceSetup *g_level_races[5] = {
    s_races_level_1, s_races_level_2, s_races_level_3, s_races_level_4, s_races_level_5,
};
s32 g_level_race_counts[15] = {
    6, 8, 8, 8, 8, 9, 8, 5,     // LEVEL_1 to LEVEL_COP_MODE
    5, 5, 5, 5, 5, 5, 5,        // the arenas
};

char *g_mode_names[9] = {
    "MT_NULL",
    "Thrash",
    "1 Lap",
    "3 Laps",
    "7 Laps",
    "Ped Hunt",
    "Deathmatch",
    "Tag",
    "Cop Mode",
};
static s32 s_unused_800A7480 = 1;

// Which file it is from is not proven; see docs/data.md for the files that would match.
Racer g_racers[14];
