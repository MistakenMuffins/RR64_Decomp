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
    u16 unkE;               // 0xDEAD: not solid, sets off a rider event instead
} DfSub;

// The second list of a DfEnt.
typedef struct DfPart {
    u8 unk0[0xE];
} DfPart;

// Varies in size: num_subs DfSubs, then num_parts DfParts.
typedef struct DfEnt {
    u8 num_subs;
    u8 num_parts;
    u8 unk2;
    u8 unk3;
    u8 unk4;
    u8 pad5[3];
    DfSub sub;              // the first
} DfEnt;

// The file they come from.
typedef struct DfFile {
    u32 size;
    s32 count;
    DfEnt first;
} DfFile;

// A vehicle on the road (0x360 bytes, from a pool: pool.c).
typedef struct Traffic {
    s32 unk0;               // kind (4: the police car)
    s32 unk4;
    f32 unk8;               // distance from the middle of the road
    f32 unkC;               // direction along the path (1: rides with the race, -1: comes the other way)
    f32 unk10;              // side it keeps to (1 or -1)
    s32 unk14;              // 14 - 20: path node, t from there, length of its curve, its distance (as RacerInfo unk0, unk8, unkC, unk20)
    f32 unk18;
    f32 unk1C;
    f32 unk20;
    f32 dist;               // along the track
    s32 unk28;              // index in D_800D76E0
    f32 unk2C;
    f32 unk30;              // height
    f32 unk34;              // half width
    f32 unk38;              // half length
    u32 unk3C;              // how it drives: 1 in its lane, 2 overtaking, 3 in the middle, 4 at the edge
    s32 unk40;              // the same for the next frame
    Body body;
    Obj obj[2];             // 0x238: ground under the front and the back
    Vec3f unk310;           // the ground's normal
    Vec3f unk31C;           // to the left, level
    f32 unk328;             // speed to reach
    f32 unk32C;             // acceleration
    f32 unk330;             // time the police car goes on chasing
    u16 unk334;             // driving
    u16 unk336;             // off the ground
    CollideNode link[2];    // in the moving grid; the second is set up but nothing found uses it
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
    s32 unkC;               // 1: standing, 2: knocked over, 3: walking, 4: in the air
    s32 unk10;              // the same for the next frame
    s32 unk14;              // the state it starts in
    Body body;
    f32 unk20C[2];          // how deep each end is in the ground (< 0: above it)
    Obj obj[2];             // 0x214: ground under each end
    Vec3f unk2EC;           // where it was put, and the road's direction there
    Vec3f unk2F8;
    s32 unk304;             // picks the animation of type 3 (1 or not)
    f32 unk308;             // time spent walking
    f32 unk30C;             // time spent standing
    f32 unk310;             // animation time
    f32 unk314;             // when to stop walking or standing
    u16 unk318;             // off the ground
    f32 unk31C;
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
typedef char Traffic_unk310_check[((u32)&((Traffic *)0)->unk310 == 0x310) ? 1 : -1];
typedef char Prop_unk2EC_check[((u32)&((Prop *)0)->unk2EC == 0x2EC) ? 1 : -1];
typedef char Prop_link_check[((u32)&((Prop *)0)->link == 0x328) ? 1 : -1];
typedef char Traffic_unk350_check[((u32)&((Traffic *)0)->unk350 == 0x350) ? 1 : -1];
typedef char Obstacle_size_check[(sizeof(Obstacle) == 0x20) ? 1 : -1];
typedef char Prop_size_check[(sizeof(Prop) == 0x348) ? 1 : -1];

extern DfFile *D_800DF6C0;
extern s32 D_800A7730;             // number of D_800DF210
extern DfEnt *D_800DF210[];
extern s32 D_800A6528;      // vehicle count
extern s32 D_800A652C;      // how many of them are police cars (kind 4)
extern Traffic *D_800D76E0[];
extern Obstacle *D_800A6400;      // all obstacles
extern Obstacle *D_800D5AA0[];    // per racer: the first one not passed yet

void func_800756B8(Prop *p);                    // moves a prop
void func_80075DE0(Prop *p, s32 id, s32 a2);    // sets up a new prop
void func_80076290(Traffic *t);                 // moves a vehicle
void func_80077498(Traffic *t, s32 id, s32 kind);              // sets up a new vehicle
void func_800775E8(Traffic *t, Vec2f *pos, Vec2f *dir);         // puts it on the road at pos, driving along dir

#endif
