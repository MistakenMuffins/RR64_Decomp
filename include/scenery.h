#ifndef SCENERY_H
#define SCENERY_H

// The roadside objects that never move, by track cell and sub-square.
#include "common.h"

// A roadside object that never moves (SceneryList).
typedef struct SceneryItem {
    Vec4f rot;
    Vec3f pos;              // 0x10
    f32 radius;             // 0x1C
    f32 height;             // 0x20
    u8 pad24[4];
    u16 kind;               // 0x28, index into D_800DF210
    u16 unk2A;
} SceneryItem;

// The scenery of one 8 x 8 sub-square. Each offset counts back from itself to a SceneryItem.
typedef struct SceneryList {
    u16 count;
    u8 pad2[6];
    u16 items[1];
} SceneryList;

typedef struct SceneryBlock {
    u8 pad0[8];
    u16 lists[8 * 8];       // offset from here to the SceneryList, 0 = none
} SceneryBlock;

// The scenery of a track cell, loaded when it is needed.
typedef struct SceneryCell {
    SceneryBlock *data;
    void *rom;
    s32 state;
    s32 size;
} SceneryCell;

extern SceneryCell *D_800DDE98;     // the same cells as D_800DDEA4
extern s32 D_800A640C;      // things to pick up on the road (func_800479B4): how many are left

#endif
