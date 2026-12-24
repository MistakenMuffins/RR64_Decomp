#ifndef SPRITE_H
#define SPRITE_H

// Sprites and the banks they come from (sprite.c).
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
    u16 pad16;              // 0 in the ROM
} SpriteEntry; // 0x18

typedef struct SpriteSlot {
    void *pixels;
    void *palette;
    u16 flags;              // 1: loaded, 2: loading
    u16 age;                // frames since last drawn
} SpriteSlot; // 0xC

typedef struct SpriteBank {
    s32 entries;            // offset of the SpriteEntry table, from the bank
    s32 entries_end;        // offset of their end, never read
    s32 palettes;           // offset of the palette offset table, from the bank
    u8 *data;               // whole banks: pixels and palettes
    u32 rom;                // ROM address of the pixels and palettes
    s32 streamed;
    SpriteSlot *slots;
    u32 slot_count;
} SpriteBank;

// streamed: each sprite is loaded when it is first drawn.
SpriteBank *RR_spriteBankLoad(u32 start, u32 end, u32 data, u32 data_end, u16 streamed);
void RR_spriteLoadsReset(void);

// Queues a sprite for this frame.
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 offset_x, s16 offset_y, f32 scale_x,
                   f32 scale_y, f32 alpha, f32 red, f32 green, f32 blue, f32 red2, f32 green2, f32 blue2,
                   u16 flags, u16 screen_part);
void RR_spriteRenderQueue(void);

#endif
