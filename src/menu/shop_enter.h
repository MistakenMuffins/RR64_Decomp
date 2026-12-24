#ifndef SHOP_ENTER_H
#define SHOP_ENTER_H

// The bike shop (shop_enter.c).
#include "common.h"
#include "race/race.h"

extern BikeForSale *g_shop_bikes[];     // the bikes for sale, per level
extern s32 g_shop_cursor;               // bike shown, index in the level's list
extern BikeForSale g_shop_bike;         // that bike
extern s32 D_800A66B4;

#endif
