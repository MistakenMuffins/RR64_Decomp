#ifndef SHOP_ENTER_H
#define SHOP_ENTER_H

// The bike shop (shop_enter.c).
#include "common.h"
#include "race/race.h"

extern BikeForSale *g_shop_bikes[LEVEL_COUNT];     // the bikes for sale, per level
extern s32 g_shop_bike_counts[LEVEL_COUNT];        // how many
extern s32 g_shop_cursor;               // bike shown, index in the level's list
extern BikeForSale g_shop_bike;         // that bike
extern s32 g_shop_bike_shown;           // 0 in the shops, -1 for the race setup; never read (inferred, like
                                        // g_race_shown)

// Called through g_state_table (core/state.c).
void RR_gangShopPost(void);     // empty, as the next
void RR_bikeShopPost(void);
void RR_bikeShopEnter(void);
void RR_gangShopEnter(void);

#endif
