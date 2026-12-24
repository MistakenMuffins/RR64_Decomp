// Going into the bike shop (0x80073930 - 0x80073A6C): GAME_STATE_GANG_SHOP and
// GAME_STATE_BIKE_SHOP.
#include "common.h"
#include "race.h"
#include "event.h"
#include "state.h"

extern s32 g_shop_cursor;          // bike shown, index in the level's list
extern BikeForSale *g_shop_bikes[];   // the bikes for sale, per level
extern u16 g_skin_picked[4];       // the skin was picked by hand
extern s32 g_racer_skins[];
extern u32 g_picked_skins[];        // skin per player
extern s32 g_picked_bikes[];
extern s32 g_racer_bikes[];


void RR_gangShopPost(void) {
}

void RR_bikeShopPost(void) {
}

// The next level's bikes, with the player's own skin.
void RR_bikeShopEnter(void) {
    s32 on;

    RR_screenReset();
    on = 1;
    g_shop_cursor = 0;
    D_800A66B4 = 0;
    g_menu_up = on;
    g_shop_bike = *g_shop_bikes[g_player_info.level + 1];
    g_skin_picked[0] = on;
    g_racer_skins[0] = g_picked_skins[0] = g_player_info.skin;
    g_racer_bikes[0] = g_picked_bikes[0] = g_shop_bike.bike;
}

void RR_gangShopEnter(void) {
    RR_screenReset();
    g_shop_cursor = 0;
    D_800A66B4 = 0;
    g_menu_up = 1;
    g_shop_bike = *g_shop_bikes[g_player_info.level];
    g_racer_bikes[0] = g_picked_bikes[0] = g_shop_bike.bike;
}
