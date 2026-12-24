// The player's progress (0x8005F420 - 0x8005F570).
#include "common.h"
#include "menu/player.h"

char *g_consolation_prizes[CONSOLATION_PRIZE_COUNT] = {
    "Road map",
    "Pine-scented air freshener",
    "Fruitcake",
    "Refrigerator magnet",
    "Keychain",
    "Souvenir mug",
    "Breath mint",
    "Mayonnaise",
    "Paperweight",
    "Gift certificate",
    "Can of soda (warm)",
    "Lump of coal",
    "Bar of hotel soap",
    "Travel toothbrush",
    "Chicken pot pie (frozen)",
    "Pet rock",
    "Hip flask (empty)",
    "Moist towelette",
    "Stick of gum (sugarless)",
    "Drink coaster",
    "Assortment of fine cheeses",
};
u16 g_levels_unlocked[LEVEL_COUNT] = {
    1, 0, 0, 0, 0, 0, 0, 0,     // LEVEL_1 to LEVEL_COP_MODE
    1, 0, 0, 0, 0, 0, 0,        // the arenas
};
PlayerInfo g_player_info;

// Unlocks a level for the other game modes (g_levels_unlocked), with `all` every level below it too, and the
// arena that goes with each. The last level (LEVEL_COP_MODE) has no arena.
void RR_levelUnlock(s32 level, u16 all) {
    s32 i = level;
    s32 first = level;

    if (all) {
        first = 0;
    }
    do {
        g_levels_unlocked[i] = 1;
        if (i + LEVEL_ARENA_1 < LEVEL_COUNT) {
            g_levels_unlocked[i + LEVEL_ARENA_1] = 1;
        }
        i--;
    } while (i >= first);
}

// Sets the player's progress up for a new game: no name, no money, first bike and skin, bare hands, LEVEL_1, and
// all counts, wins and prizes at 0. ORIGINAL BUG: race_time is left out, so a new game goes on adding to the time of
// the game before. That number is only stored in the save; no screen shows it. race_time = 0 was meant.
void RR_playerInfoReset(PlayerInfo *info) {
    s32 i;
    s32 j;

    info->name[0] = 0;
    info->bike = BIKE_KIND_SPORT_FIRST;
    info->skin = SKIN_SPORT_MALE_FIRST;
    info->gang = 0;
    info->first_gang = 0;
    info->weapon = WEAPON_HANDS;
    info->money = 0;
    info->level = LEVEL_1;
    info->races_finished = 0;
    info->times_wrecked = 0;
    info->times_busted = 0;
    for (i = 0; i < 5; i++) {       // the events are cleared five times over
        info->wins[i] = 0;
        for (j = 0; j < RACER_EVENT_COUNT; j++) {
            info->events[j] = 0;
        }
    }
    for (i = 0; i < CONSOLATION_PRIZE_COUNT; i++) {
        info->consolation_prizes[i] = 0;
    }
    for (i = 0; i < WEAPON_COUNT; i++) {
        info->weapon_count[i] = 0;
    }
}

// Copies a player's whole progress from src to dst.
// UNUSED: nothing calls it.
void RR_playerInfoCopy(PlayerInfo *src, PlayerInfo *dst) {
    *dst = *src;
}
