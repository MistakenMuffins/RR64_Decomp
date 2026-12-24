#ifndef SPRITE_H
#define SPRITE_H

// Sprite banks (see sprite.c).
#include "common.h"

typedef struct SpriteEntry {
    u32 offset;             // pixels, from the bank's data
    u32 tiles;              // flag 2: offset of the tiles' pixel offsets, from the bank
    u16 height;
    u16 width;              // as drawn
    u16 row_width;          // pixels stored per row: width, padded
    u16 fmt;                // 4: 4-bit pixels
    u16 flags;              // 1: no palette
    u16 palette;            // index into the palette table
    u16 slot;               // streamed banks: index into slots
    u16 unk16;
} SpriteEntry; // 0x18

typedef struct SpriteSlot {
    void *pixels;
    void *palette;
    u16 flags;              // 1: loaded, 2: loading
    u16 age;                // frames since last drawn
} SpriteSlot; // 0xC

typedef struct SpriteBank {
    s32 entries;            // offset of the SpriteEntry table, from the bank
    s32 unk4;
    s32 palettes;           // offset of the palette offset table, from the bank
    u8 *data;               // whole banks: pixels and palettes
    u32 rom;                // ROM address of the pixels and palettes
    s32 streamed;
    SpriteSlot *slots;
    u32 slot_count;
} SpriteBank;

#endif
