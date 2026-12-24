#ifndef SCENERY_H
#define SCENERY_H

// The roadside objects that never move, by track cell and sub-square (loaded by world.c).
#include "common.h"

// A roadside object that never moves (SceneryList).
typedef struct SceneryItem {
    Vec4f rot;
    Vec3f pos;              // 0x10
    f32 radius;             // 0x1C
    f32 height;             // 0x20
    u8 pad24[4];
    u16 kind;               // 0x28, index into g_road_object_defs
    u16 unused_tag;         // UNUSED: many values, only copied to the Obstacle, where nothing reads it
    u8 pad2C[4];
} SceneryItem; // 0x30

// The scenery of one 8 x 8 sub-square. Each offset counts back from itself to a SceneryItem.
typedef struct SceneryList {
    u16 count;
    u16 draw_count;         // the ones that are drawn
    u8 pad4[4];
    u16 items[1];
} SceneryList;

typedef struct SceneryBlock {
    s32 count;
    u8 pad4[4];
    u16 lists[8 * 8];       // offset from here to the SceneryList, 0 = none
    SceneryItem items[1];   // 0x88
} SceneryBlock;

// The scenery of a track cell, loaded when it is needed.
typedef struct SceneryCell {
    SceneryBlock *data;
    u32 rom;
    s32 state;              // LOAD_STATE_...
    s32 size;
} SceneryCell;

#endif
