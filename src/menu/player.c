// The player's progress (0x8005F420 - 0x8005F570).
#include "common.h"
#include "menu/player.h"

char *g_consolation_prizes[21] = {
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
u16 g_levels_unlocked[15] = {
    1, 0, 0, 0, 0, 0, 0, 0,     // LEVEL_1 to LEVEL_COP_MODE
    1, 0, 0, 0, 0, 0, 0,        // the arenas
};
PlayerInfo g_player_info;

// Unlocks entry n of g_levels_unlocked, or all up to n, and the arenas that go with them.
void RR_levelUnlock(s32 n, u16 all) {
    s32 i = n;
    s32 first = n;

    if (all) {
        first = 0;
    }
    do {
        g_levels_unlocked[i] = 1;
        if (i + LEVEL_ARENA_1 < 15) {
            g_levels_unlocked[i + LEVEL_ARENA_1] = 1;
        }
        i--;
    } while (i >= first);
}

void RR_playerInfoReset(PlayerInfo *p) {
    s32 i;
    s32 j;

    p->name[0] = 0;
    p->bike = BIKE_KIND_SPORT_FIRST;
    p->skin = SKIN_SPORT_MALE_FIRST;
    p->gang = 0;
    p->first_gang = 0;
    p->weapon = WEAPON_HANDS;
    p->money = 0;
    p->level = LEVEL_1;
    p->races_finished = 0;
    p->times_wrecked = 0;
    p->times_busted = 0;
    for (i = 0; i < 5; i++) {
        p->wins[i] = 0;
        for (j = 0; j < 45; j++) {
            p->events[j] = 0;
        }
    }
    for (i = 0; i < 21; i++) {
        p->consolation_prizes[i] = 0;
    }
    for (i = 0; i < 15; i++) {
        p->weapon_count[i] = 0;
    }
}

void RR_playerInfoCopy(PlayerInfo *src, PlayerInfo *dst) {
    *dst = *src;
}
