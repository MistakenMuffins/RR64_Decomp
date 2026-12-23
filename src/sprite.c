// Sprites (0x8001CE80 - 0x8001F6F4): sprite banks loaded from ROM, either whole or streamed
// in per sprite on first use, a per-frame queue of sprites to draw (RR_spriteDraw), and the
// code that turns the queue into display lists.
#include "common.h"
#include "include_asm.h"

typedef struct SpriteEntry {
    u32 offset;     // pixels, from the bank's data
    u32 unk4;
    u16 width;
    u16 unkA;
    u16 height;
    u16 fmt;        // 4: 4-bit pixels
    u16 flags;      // 1: no palette
    u16 palette;    // index into the palette table
    u16 slot;       // streamed banks: index into slots
    u16 unk16;
} SpriteEntry; // 0x18

typedef struct SpriteSlot {
    void *pixels;
    void *palette;
    u16 flags;      // 1: loaded, 2: loading
    u16 age;        // frames since last drawn
} SpriteSlot; // 0xC

typedef struct SpriteBank {
    s32 entries;    // offset of the SpriteEntry table, from the bank
    s32 unk4;
    s32 palettes;   // offset of the palette offset table, from the bank
    u8 *data;       // whole banks: pixels and palettes
    u32 rom;        // ROM address of the pixels and palettes
    s32 streamed;
    SpriteSlot *slots;
    u32 slot_count;
} SpriteBank;

typedef struct SpriteLoad {
    SpriteBank *bank;
    u16 slot;
    struct SpriteLoad *next;
} SpriteLoad; // 0xC

typedef struct SpriteArgs {
    f32 x, y, z;
    f32 unkC, unk10;
    f32 unk14[7];
    s32 unk30, unk34, unk38;
    u16 unk3C;
    u16 unk3E;
} SpriteArgs;

typedef struct SpriteQueued {
    SpriteBank *bank;
    s32 unk4, unk8, unkC;
    u16 id;
    u16 unk12;
    f32 x, y, z;
    f32 unk20, unk24;
    f32 unk28[7];
    s16 unk44, unk46;
    u16 unk48;
} SpriteQueued; // 0x4C

typedef struct Viewport {
    s16 vscale[4];
    s16 vtrans[4];
} Viewport;

typedef struct ViewportList {
    u8 pad[0x100];
    Viewport vp[1];
} ViewportList;

typedef struct Mtx {
    s32 m[16];
} Mtx;

extern void *RR_heapAlloc(s32 heap, s32 size);
extern void func_8000CC70(void *dst, s32 size, u32 rom, u16 *done, s32 arg4, s32 arg5);
extern void func_8000CD34(void *dst, s32 heap, s32 size, u32 rom);
extern void guMtxL2F(f32 mf[4][4], Mtx *m);
extern void guMtxCatF(f32 a[4][4], f32 b[4][4], f32 out[4][4]);
void RR_spriteRender(SpriteBank *bank, void *pixels, void *palette, SpriteEntry *e, s32 arg4);
void RR_spriteStreamIn(SpriteBank *bank, u16 id, u16 flags);

extern ViewportList *D_8009CB90;
extern s32 g_view_current;
extern s32 D_8009DBD4;          // matrix buffer
extern s32 g_gfx_buffer;
extern Mtx D_800B6568[][3][2];  // perspective
extern Mtx D_800B6DE8[][3][2];  // look-at
extern f32 D_800BC9D8[][4][4];  // view * projection per view
extern u16 g_sprite_counts[2];
extern SpriteQueued g_sprite_queue[2][96];
extern f32 g_sprite_viewport[4];
extern SpriteLoad *g_sprite_loads;   // pending streamed loads

// The current view's viewport (scale x/y, translation x/y) in pixels.
void RR_spriteLoadViewport(void) {
    ViewportList *l = (ViewportList *)((Viewport *)D_8009CB90 + g_view_current);

    g_sprite_viewport[0] = l->vp[0].vscale[0] * 0.25f;
    g_sprite_viewport[1] = l->vp[0].vscale[1] * 0.25f;
    g_sprite_viewport[2] = l->vp[0].vtrans[0] * 0.25f;
    g_sprite_viewport[3] = l->vp[0].vtrans[1] * 0.25f;
}

// D_800BC9D8[view] = look-at * perspective of the view's camera i.
void RR_spriteViewMatrix(s32 view, s32 i) {
    f32 a[4][4];
    f32 b[4][4];

    guMtxL2F(a, &D_800B6DE8[view][i][D_8009DBD4]);
    guMtxL2F(b, &D_800B6568[view][i][D_8009DBD4]);
    guMtxCatF(a, b, D_800BC9D8[view]);
}

INCLUDE_ASM("asm/nonmatchings/sprite", RR_spriteRender);

// Draws sprite id now; a streamed sprite only once it's loaded.
void RR_spriteDrawNow(SpriteBank *bank, u16 id, s32 arg2) {
    SpriteEntry *e;
    void *pixels;
    void *palette;

    e = (SpriteEntry *)((u8 *)bank + bank->entries);
    e += id;

    if (bank->streamed) {
        if (!(bank->slots[e->slot].flags & 1)) {
            return;
        }
        pixels = bank->slots[e->slot].pixels;
        palette = bank->slots[e->slot].palette;
        bank->slots[e->slot].age = 0;
    } else {
        palette = (u8 *)bank + bank->palettes;
        pixels = bank->data + e->offset;
        palette = bank->data + ((u32 *)palette)[e->palette];
    }
    RR_spriteRender(bank, pixels, palette, e, arg2);
}

// Streamed banks: starts loading sprite id's pixels (and palette) unless it's loaded or loading.
void RR_spriteStreamIn(SpriteBank *bank, u16 id, u16 flags) {
    SpriteEntry *e;
    u32 size;
    s32 pal_size;
    s32 n;
    SpriteLoad *load;

    if (bank->streamed) {
        e = (SpriteEntry *)((u8 *)bank + bank->entries);
        e += id;
        bank->slots[e->slot].age = 0;
        if (bank->slots[e->slot].flags & 3) {
            return;
        }
        bank->slots[e->slot].flags = 2;
        size = e->height * e->width;
        pal_size = 0x200;
        if (e->fmt == 4) {
            size >>= 1;
            pal_size = 0x20;
        }
        bank->slots[e->slot].pixels = RR_heapAlloc(0, size);
        if (!(e->flags & 1)) {
            bank->slots[e->slot].palette = RR_heapAlloc(0, pal_size);
        } else {
            bank->slots[e->slot].palette = NULL;
        }
        n = 1;
        if (flags & 0x400) {
            n = 4;
        }
        if (!(e->flags & 1)) {
            u32 *pals = (u32 *)((u8 *)bank + bank->palettes);

            func_8000CC70(bank->slots[e->slot].palette, pal_size, bank->rom + pals[e->palette], NULL, 0, n);
        }
        func_8000CC70(bank->slots[e->slot].pixels, size, bank->rom + e->offset,
                      &bank->slots[e->slot].flags, 1, n);
        load = RR_heapAlloc(0, sizeof(SpriteLoad));
        if (g_sprite_loads != NULL) {
            load->next = g_sprite_loads;
        } else {
            load->next = NULL;
        }
        load->bank = bank;
        load->slot = e->slot;
        g_sprite_loads = load;
    }
}

// Queues sprite id for this frame.
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                 f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                 f32 arg15, u16 arg16, u16 arg17) {
    SpriteQueued *q;

    if (g_sprite_counts[g_gfx_buffer] < 96) {
        q = &g_sprite_queue[g_gfx_buffer][g_sprite_counts[g_gfx_buffer]++];
        q->bank = bank;
        q->id = id;
        q->unk12 = arg16;
        q->x = x;
        q->y = y;
        q->z = z;
        q->unk44 = arg5;
        q->unk46 = arg6;
        q->unk28[0] = arg9;
        q->unk28[1] = arg10;
        q->unk28[2] = arg11;
        q->unk28[3] = arg12;
        q->unk28[4] = arg13;
        q->unk28[5] = arg14;
        q->unk28[6] = arg15;
        q->unk20 = arg7;
        q->unk24 = arg8;
        q->unk48 = arg17;
        if (bank->streamed) {
            RR_spriteStreamIn(bank, id, arg16);
        }
    }
}

// RR_spriteDraw with the arguments in a SpriteArgs.
void RR_spriteDrawArgs(SpriteBank *bank, u16 id, SpriteArgs *a) {
    SpriteQueued *q;

    if (g_sprite_counts[g_gfx_buffer] < 96) {
        q = &g_sprite_queue[g_gfx_buffer][g_sprite_counts[g_gfx_buffer]++];
        q->bank = bank;
        q->id = id;
        q->unk12 = a->unk3C;
        q->x = a->x;
        q->y = a->y;
        q->z = a->z;
        q->unk44 = 0;
        q->unk46 = 0;
        q->unk28[0] = a->unk14[0];
        q->unk28[1] = a->unk14[1];
        q->unk28[2] = a->unk14[2];
        q->unk28[3] = a->unk14[3];
        q->unk28[4] = a->unk14[4];
        q->unk28[5] = a->unk14[5];
        q->unk28[6] = a->unk14[6];
        q->unk8 = a->unk34;
        q->unk4 = a->unk30;
        q->unkC = a->unk38;
        q->unk20 = a->unkC;
        q->unk24 = a->unk10;
        q->unk48 = a->unk3E;
        if (bank->streamed) {
            RR_spriteStreamIn(bank, id, a->unk3C);
        }
    }
}

// Forgets the pending sprite loads.
void RR_spriteLoadsReset(void) {
    g_sprite_loads = NULL;
}

// Loads a sprite bank's header from ROM [start, end); its pixels and palettes [data, data_end)
// too, unless streamed, then they load per sprite on first use.
SpriteBank *RR_spriteBankLoad(u32 start, u32 end, u32 data, u32 data_end, u16 streamed) {
    SpriteBank *bank;
    SpriteBank *b;
    u16 i;

    func_8000CD34(&bank, 0, end - start, start);
    if (streamed) {
        b = bank;
        b->rom = data;
        b->streamed = 1;
        bank->slots = RR_heapAlloc(0, b->slot_count * sizeof(SpriteSlot));
        for (i = 0; i < bank->slot_count; i++) {
            bank->slots[i].flags = 0;
        }
    } else {
        func_8000CD34(&bank->data, 0, data_end - data, data);
        bank->rom = data;
        bank->streamed = 0;
        bank->slots = NULL;
    }
    g_sprite_counts[0] = 0;
    g_sprite_counts[1] = 0;
    return bank;
}

// ROM address of sprite id's pixels.
u32 RR_spritePixelsRom(SpriteBank *bank, u16 id) {
    SpriteEntry *e = (SpriteEntry *)((u8 *)bank + bank->entries) + id;

    return bank->rom + e->offset;
}

// ROM address of sprite id's palette.
u32 RR_spritePaletteRom(SpriteBank *bank, u16 id) {
    SpriteEntry *e = (SpriteEntry *)((u8 *)bank + bank->entries) + id;
    u32 *pals = (u32 *)((u8 *)bank + bank->palettes);

    return bank->rom + pals[e->palette];
}

// Sprite id's entry.
SpriteEntry *RR_spriteEntry(SpriteBank *bank, u16 id) {
    SpriteEntry *e = (SpriteEntry *)((u8 *)bank + bank->entries);

    e += id;
    return e;
}

INCLUDE_ASM("asm/nonmatchings/sprite", RR_spriteRenderQueue);
