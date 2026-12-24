// Going into the bike shop (0x80073930 - 0x80073A6C): GAME_STATE_GANG_SHOP and
// GAME_STATE_BIKE_SHOP.
#include "common.h"
#include "menu/menu.h"
#include "menu/player.h"
#include "menu/shop_enter.h"
#include "physics/bike.h"
#include "physics/rider.h"
#include "race/race_end.h"
#include "race/race_frame.h"

s32 g_shop_cursor = 0;
s32 g_shop_bike_shown = 0;      // UNUSED: only written
s32 g_shop_bike_counts[LEVEL_COUNT] = {
    4, 4, 4, 4, 4, 1, 2, 1,     // LEVEL_1 to LEVEL_COP_MODE
    4, 4, 4, 4, 4, 1, 2,        // the arenas
};

// The bikes for sale: price, bike.
static BikeForSale s_shop_level_1[4] = {
    {1550, BIKE_KIND_DUMOTO_500},
    {1700, BIKE_KIND_FIRECRACKER_400},
    {1500, BIKE_KIND_RATTLER_600},
    {1600, BIKE_KIND_RAZORBACK_650},
};
static BikeForSale s_shop_level_2[4] = {
    {3100, BIKE_KIND_FIRECRACKER_650},
    {3600, BIKE_KIND_DUMOTO_600},
    {3000, BIKE_KIND_RATTLER_800},
    {3500, BIKE_KIND_RAZORBACK_750},
};
static BikeForSale s_shop_level_3[4] = {
    {6250, BIKE_KIND_FIRECRACKER_700},
    {7350, BIKE_KIND_DUMOTO_750},
    {6150, BIKE_KIND_RATTLER_950},
    {7250, BIKE_KIND_RAZORBACK_900},
};
static BikeForSale s_shop_level_4[4] = {
    {12700, BIKE_KIND_FIRECRACKER_900},
    {13700, BIKE_KIND_DUMOTO_959},
    {12200, BIKE_KIND_RATTLER_1100},
    {13700, BIKE_KIND_RAZORBACK_1200},
};
static BikeForSale s_shop_level_5[4] = {
    {23000, BIKE_KIND_FIRECRACKER_1300},
    {25000, BIKE_KIND_DUMOTO_1100},
    {22000, BIKE_KIND_RATTLER_1500},
    {24000, BIKE_KIND_RAZORBACK_1600},
};
static BikeForSale s_shop_arena_1[4] = {
    {0, BIKE_KIND_DUMOTO_500},
    {0, BIKE_KIND_FIRECRACKER_400},
    {0, BIKE_KIND_RATTLER_600},
    {0, BIKE_KIND_RAZORBACK_650},
};
static BikeForSale s_shop_arena_2[4] = {
    {0, BIKE_KIND_FIRECRACKER_650},
    {0, BIKE_KIND_DUMOTO_600},
    {0, BIKE_KIND_RATTLER_800},
    {0, BIKE_KIND_RAZORBACK_750},
};
static BikeForSale s_shop_arena_3[4] = {
    {0, BIKE_KIND_FIRECRACKER_700},
    {0, BIKE_KIND_DUMOTO_750},
    {0, BIKE_KIND_RATTLER_950},
    {0, BIKE_KIND_RAZORBACK_900},
};
static BikeForSale s_shop_arena_4[4] = {
    {0, BIKE_KIND_FIRECRACKER_900},
    {0, BIKE_KIND_DUMOTO_959},
    {0, BIKE_KIND_RATTLER_1100},
    {0, BIKE_KIND_RAZORBACK_1200},
};
static BikeForSale s_shop_arena_5[4] = {
    {0, BIKE_KIND_FIRECRACKER_1300},
    {0, BIKE_KIND_DUMOTO_1100},
    {0, BIKE_KIND_RATTLER_1500},
    {0, BIKE_KIND_RAZORBACK_1600},
};
static BikeForSale s_shop_scooter[1] = {
    {0, BIKE_KIND_SCOOTSTER_125},
};
static BikeForSale s_shop_insanity[2] = {
    {60000, BIKE_KIND_EXECUTIONER},
    {60000, BIKE_KIND_HAMMERHEAD},
};
static BikeForSale s_shop_cop_mode[1] = {
    {0, BIKE_KIND_POLICE_LAST},
};

BikeForSale *g_shop_bikes[LEVEL_COUNT] = {
    // LEVEL_1 to LEVEL_COP_MODE
    s_shop_level_1, s_shop_level_2, s_shop_level_3, s_shop_level_4, s_shop_level_5,
    s_shop_scooter, s_shop_insanity, s_shop_cop_mode,
    // the arenas
    s_shop_arena_1, s_shop_arena_2, s_shop_arena_3, s_shop_arena_4, s_shop_arena_5,
    s_shop_scooter, s_shop_insanity,
};
BikeForSale g_shop_bike;

// Does nothing; the state table needs a function here for GAME_STATE_GANG_SHOP.
void RR_gangShopPost(void) {
}

// Does nothing; the state table needs a function here for GAME_STATE_BIKE_SHOP.
void RR_bikeShopPost(void) {
}

// Enters GAME_STATE_BIKE_SHOP: puts the cursor on the first bike of the next level's list and shows it with the
// player's own skin. On LEVEL_5 "the next level" is the scooter's, but RR_bikeShopRender sets the right bike
// before it is seen.
void RR_bikeShopEnter(void) {
    s32 on;         // the 1 in a variable of its own is on purpose: it is what matches

    RR_screenReset();
    on = 1;
    g_shop_cursor = 0;
    g_shop_bike_shown = 0;
    g_menu_up = on;
    g_shop_bike = *g_shop_bikes[g_player_info.level + 1];
    g_skin_picked[0] = on;
    g_racer_skins[0] = g_picked_skins[0] = g_player_info.skin;
    g_racer_bikes[0] = g_picked_bikes[0] = g_shop_bike.bike;
}

// Enters GAME_STATE_GANG_SHOP, a new player's first shop: the cursor on the first bike of the player's own level.
// The skin is left as it is.
void RR_gangShopEnter(void) {
    RR_screenReset();
    g_shop_cursor = 0;
    g_shop_bike_shown = 0;
    g_menu_up = 1;
    g_shop_bike = *g_shop_bikes[g_player_info.level];
    g_racer_bikes[0] = g_picked_bikes[0] = g_shop_bike.bike;
}
