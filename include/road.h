#ifndef ROAD_H
#define ROAD_H

// What stands or moves on the road besides the racers.
#include "common.h"
#include "body.h"
#include "obj.h"

// How a kind of roadside object or vehicle collides. Sizes in centimetres.
typedef struct DfSub {
    u8 pad0[6];
    s16 unk6;               // width
    s16 unk8;               // depth
    s16 unkA;               // height
    u16 unkC;               // set: a box, else an upright cylinder
    u16 unkE;               // 0xDEAD: not solid, sets off a bike event instead
} DfSub;

typedef struct DfEnt {
    u8 pad0[3];
    u8 unk3;
    u8 unk4;
    u8 pad5[3];
    DfSub sub;
} DfEnt;

// A vehicle on the road (0x360 bytes, from a pool: pool.c).
typedef struct Traffic {
    s32 unk0;
    s32 unk4;
    f32 unk8;
    f32 unkC;
    u8 pad10[0x14];
    f32 dist;               // along the track
    s32 unk28;
    f32 unk2C;
    f32 unk30;              // height
    f32 unk34;              // half width
    f32 unk38;              // half length
    s32 unk3C;
    u8 pad40[4];
    Body body;
    Obj obj;                // 0x238
    u8 pad2A4[0x334 - 0x2A4];
    u16 unk334;
    u8 pad336[2];
    CollideNode link;       // in the moving grid
    u8 pad344[0xC];
    s32 unk350;             // its engine sound playing (-1: none)
    s32 unk354;             // and which sound that is
    f32 unk358;             // squared distance to beat for the passing-by sound
    struct Traffic *next;
} Traffic;

// Something standing on the road, in a list sorted by distance (0x20 bytes, from a pool: pool.c).
typedef struct Obstacle {
    Vec3f pos;
    f32 radius;
    f32 height;
    u16 kind;               // index into D_800DF210
    u16 unk16;
    struct Obstacle *next;
    f32 dist;               // -1: free
} Obstacle;

// An upright thing with a body that racers can hit (0x348 bytes, from a pool: pool.c).
typedef struct Prop {
    s32 unk0;
    s32 unk4;
    u16 unk8;               // set: can be hit
    u8 padA[2];
    s32 unkC;
    s32 unk10;              // 2: knocked over
    u8 pad14[4];
    Body body;
    u8 pad20C[8];
    Obj obj;                // 0x214
    u8 pad280[0x304 - 0x280];
    s32 unk304;             // picks the animation of type 3 (1 or not)
    u8 pad308[8];
    f32 unk310;             // animation time
    u8 pad314[0xC];
    f32 unk320;             // > 0: still standing
    f32 unk324;             // height
    CollideNode link[2];    // in the moving grid, in the static grid
    struct Prop *next;
    s32 unk344;
} Prop;

typedef char Traffic_size_check[(sizeof(Traffic) == 0x360) ? 1 : -1];
typedef char Traffic_body_check[((u32)&((Traffic *)0)->body == 0x44) ? 1 : -1];
typedef char Traffic_unk334_check[((u32)&((Traffic *)0)->unk334 == 0x334) ? 1 : -1];
typedef char Traffic_link_check[((u32)&((Traffic *)0)->link == 0x338) ? 1 : -1];
typedef char Prop_link_check[((u32)&((Prop *)0)->link == 0x328) ? 1 : -1];
typedef char Traffic_unk350_check[((u32)&((Traffic *)0)->unk350 == 0x350) ? 1 : -1];
typedef char Obstacle_size_check[(sizeof(Obstacle) == 0x20) ? 1 : -1];
typedef char Prop_size_check[(sizeof(Prop) == 0x348) ? 1 : -1];

extern DfEnt *D_800DF210[];
extern s32 D_800A6528;      // vehicle count
extern Traffic *D_800D76E0[];
extern Obstacle *D_800A6400;      // all obstacles
extern Obstacle *D_800D5AA0[];    // per racer: the first one not passed yet

#endif
