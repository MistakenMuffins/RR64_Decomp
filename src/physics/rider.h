#ifndef RIDER_H
#define RIDER_H

// A rider: on his bike, thrown off it, and on the ground (rider.c).
#include "common.h"
#include "physics/bike.h"

extern s32 g_racer_skins[];     // per racer, as picked in the menus

void RR_riderInit(Rider *r, s32 racer, s32 character);
void RR_riderReset(Rider *r);
void RR_bikeRiderGetOn(Bike *k, Rider *r);
void RR_riderUpdate(Rider *r);  // moves a rider by one step
void RR_riderGravityDrag(Rider *r);
void RR_riderImpulsesToBike(Rider *r, Bike *k);
s32 RR_riderAddWeapon(Rider *r, s32 n);
s32 RR_riderEvent(Rider *r, s32 event);

#endif
