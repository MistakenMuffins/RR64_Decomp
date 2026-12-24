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
