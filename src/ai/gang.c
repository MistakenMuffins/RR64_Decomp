// Tables about the gangs and the kinds of race; no code (.data 0x800A21E0 - 0x800A24D0, between path.c's and
// fight.c's).
#include "common.h"
#include "ai/gang.h"
#include "ai/fight.h"
#include "physics/attack.h"

s32 g_attract_race_type = PROFILE_TYPE_LEVEL_1;

// The developers' names for PROFILE_TYPE_*.
// UNUSED: s_race_type_names (nothing reads it).
static char *s_race_type_names[9] = {
    "NULL", "BIG_GAME_0", "BIG_GAME_1", "BIG_GAME_2", "BIG_GAME_3", "BIG_GAME_4", "Vespa", "Rocket", "Cop",
};

// And for GANG_*.
// UNUSED: s_gang_names (nothing reads it).
static char *s_gang_names[9] = {"NUL", "SA", "SB", "CA", "CB", "LS", "LC", "CP", "OT"};

// By the player's gang: which gangs RaceSetup.count is for.
s32 g_gang_order[GANG_COUNT][8] = {
    {GANG_COUNT, GANG_COUNT, GANG_COUNT, GANG_COUNT,
     GANG_COUNT, GANG_COUNT, 0, 0},
    {GANG_THRASHERS, GANG_RUMBLERS, GANG_THRASHERS_2, GANG_RUMBLERS_2,
     GANG_SOLO_THRASHER_BIKE, GANG_SOLO_RUMBLER_BIKE, GANG_COPS, GANG_NONE},
    {GANG_THRASHERS_2, GANG_RUMBLERS_2, GANG_THRASHERS, GANG_RUMBLERS,
     GANG_SOLO_THRASHER_BIKE, GANG_SOLO_RUMBLER_BIKE, GANG_COPS, GANG_NONE},
    {GANG_RUMBLERS, GANG_THRASHERS, GANG_RUMBLERS_2, GANG_THRASHERS_2,
     GANG_SOLO_RUMBLER_BIKE, GANG_SOLO_THRASHER_BIKE, GANG_COPS, GANG_NONE},
    {GANG_RUMBLERS_2, GANG_THRASHERS_2, GANG_RUMBLERS, GANG_THRASHERS,
     GANG_SOLO_RUMBLER_BIKE, GANG_SOLO_THRASHER_BIKE, GANG_COPS, GANG_NONE},
    {GANG_THRASHERS, GANG_RUMBLERS, GANG_THRASHERS_2, GANG_RUMBLERS_2,
     GANG_SOLO_THRASHER_BIKE, GANG_SOLO_RUMBLER_BIKE, GANG_COPS, GANG_NONE},
    {GANG_RUMBLERS, GANG_THRASHERS, GANG_RUMBLERS_2, GANG_THRASHERS_2,
     GANG_SOLO_RUMBLER_BIKE, GANG_SOLO_THRASHER_BIKE, GANG_COPS, GANG_NONE},
    {GANG_THRASHERS, GANG_RUMBLERS, GANG_THRASHERS_2, GANG_RUMBLERS_2,
     GANG_SOLO_THRASHER_BIKE, GANG_SOLO_RUMBLER_BIKE, GANG_COPS, GANG_NONE},
    {GANG_THRASHERS, GANG_RUMBLERS, GANG_THRASHERS_2, GANG_RUMBLERS_2,
     GANG_SOLO_THRASHER_BIKE, GANG_SOLO_RUMBLER_BIKE, GANG_COPS, GANG_NONE},
};

// [own gang][other's gang]: index in FightStyle.gang_chance.
s32 g_gang_relation[GANG_COUNT][GANG_COUNT] = {
    {8, 8, 8, 8, 8, 8, 8, 8, 8},
    {8, 0, 2, 1, 3, 4, 5, 6, 7},
    {8, 2, 0, 3, 1, 4, 5, 6, 7},
    {8, 1, 3, 0, 2, 5, 4, 6, 7},
    {8, 3, 1, 2, 0, 5, 4, 6, 7},
    {8, 2, 2, 3, 3, 0, 1, 6, 7},
    {8, 3, 3, 2, 2, 1, 0, 6, 7},
    {8, 1, 1, 1, 1, 1, 1, 6, 7},
    {8, 1, 1, 1, 1, 1, 1, 6, 0},
};

AttackPick g_cpu_attacks[8] = {
    {ATTACK_MOVE_PUNCH_TAP, 0, RACE_BUTTON_PUNCH},
    {ATTACK_MOVE_PUNCH, 1, RACE_BUTTON_PUNCH},
    {ATTACK_MOVE_BACKHAND_TAP, 0, RACE_BUTTON_BACKHAND},
    {ATTACK_MOVE_BACKHAND, 1, RACE_BUTTON_BACKHAND},
    {ATTACK_MOVE_KICK_TAP, 0, RACE_BUTTON_KICK},
    {ATTACK_MOVE_KICK, 1, RACE_BUTTON_KICK},
    {ATTACK_MOVE_WHEEL_JAM, 1, RACE_BUTTON_PUNCH | RACE_BUTTON_BACKHAND},     // its buttons become g_buttons_special
    {ATTACK_MOVE_COUNT, 0, 0},
};
