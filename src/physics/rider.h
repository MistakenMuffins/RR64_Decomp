#ifndef RIDER_H
#define RIDER_H

// A rider: on his bike, thrown off it, and on the ground (rider.c).
#include "common.h"
#include "physics/bike.h"

extern s32 g_racer_skins[];     // per racer, as picked in the menus

void RR_riderInit(Rider *rider, s32 racer, s32 character);
void RR_riderReset(Rider *rider);
void RR_bikeRiderGetOn(Bike *bike, Rider *rider);
void RR_riderUpdate(Rider *rider);  // moves a rider by one step
void RR_riderGravityDrag(Rider *rider);
void RR_riderImpulsesToBike(Rider *rider, Bike *bike);
s32 RR_riderAddWeapon(Rider *rider, s32 weapon);
s32 RR_riderTakePickup(Rider *rider, s32 pickup);

#endif
