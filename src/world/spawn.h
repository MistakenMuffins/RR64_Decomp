#ifndef SPAWN_H
#define SPAWN_H

// Making the instances that show the bikes, riders, props, vehicles and signs (spawn.c).
#include "common.h"
#include "core/load.h"
#include "world/link.h"
#include "world/road.h"

// The instances in use, by what they show.
extern Inst *g_bike_insts;
extern Inst *g_rider_insts;
extern Inst *g_prop_insts;
extern Inst *g_traffic_insts;
extern Inst *g_object_insts;    // everything else

// The skins the racers wear.
extern SkinRef g_skins[];   // by Racer.skin
extern s32 g_skin_count;

// Models that are shown with others.
extern ModelObj *g_decal_model_file;    // g_decal_models are in it
extern ModelObj *g_decal_models[];
extern ModelObj *g_weapon_models[];
extern Node *g_speedometer_dial;
extern Node *g_speedometer_needle;

// Where things are placed on the track (g_spawn_list).
extern SpawnPoint *g_spawn_points;
extern s32 g_spawn_point_count;

void RR_mathInit(void);
void RR_modelsInit(void);
void RR_instsFreeAll(void);

// In the race. racer: its number.
void RR_instAddBike(Bike *bike, s32 racer, u32 kind);
void RR_instAddRider(Rider *rider, s32 racer, s32 wanted_skin, u32 kind);
void RR_instAddProp(Prop *prop, s32 unused);
void RR_instAddTraffic(Traffic *car, s32 kind);
void RR_instAddSign(Link *link, s32 kind);
void RR_instAddPickup(Link *link, SpawnPoint *point);

// In the menus.
s32 RR_instAddMenuBike(Bike *bike, s32 unused, u32 kind);
void RR_instAddMenuRider(Rider *rider, s32 racer, s32 skin, u32 kind);
void RR_instAddMenuMap(void);
s32 RR_menuMapFree(void);       // 1 once the map is out of memory, 0 while it still waits
void RR_instAddTrophy(void);
void RR_instAddMoney(void);

#endif
