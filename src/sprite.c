// Sprites (0x8001CE80 - 0x8001F6F4): sprite banks loaded from ROM, either whole or streamed
// in per sprite on first use, a per-frame queue of sprites to draw (RR_spriteDraw), and the
// code that turns the queue into display lists.
#include "common.h"
#include "gfx.h"
#include "sprite.h"
#include "include_asm.h"

typedef struct SpriteLoad {
    SpriteBank *bank;
    u16 slot;
    struct SpriteLoad *next;
} SpriteLoad; // 0xC

typedef struct SpriteArgs {
    f32 x, y, z;
    f32 unkC, unk10;
    f32 unk14[7];
    void *palette;          // these three only with flag 0x100
    void *pixels;
    SpriteEntry *entry;
    u16 unk3C;
    u16 unk3E;
} SpriteArgs;

typedef struct SpriteQueued {
    SpriteBank *bank;
    void *palette;
    void *pixels;
    SpriteEntry *entry;
    u16 id;
    u16 unk12;
    f32 x, y, z;
    f32 unk20, unk24;
    f32 unk28[7];
    s16 unk44, unk46;
    u16 unk48;
} SpriteQueued; // 0x4C

extern void *RR_heapAlloc(s32 heap, u32 size);
extern void func_8000CC70(void *dst, s32 size, u32 rom, u16 *done, s32 arg4, s32 arg5);
extern void func_8000CD34(void *dst, s32 heap, s32 size, u32 rom);
extern void RR_heapFree(s32 heap, void *ptr);
extern f32 RR_viewGetFarScaled(s32 i);
extern void guMtxL2F(f32 mf[4][4], Mtx *m);
extern void guMtxCatF(f32 a[4][4], f32 b[4][4], f32 out[4][4]);
void RR_spriteRender(SpriteBank *bank, void *pixels, void *palette, SpriteEntry *e, SpriteArgs *a);
void RR_spriteStreamIn(SpriteBank *bank, u16 id, u16 flags);

extern s32 g_view_current;
extern s32 D_8009DBD4;          // matrix buffer
extern s32 g_gfx_buffer;
extern f32 D_800BC9D8[][4][4];  // view * projection per view
extern u16 g_sprite_counts[2];
extern SpriteQueued g_sprite_queue[2][96];
extern f32 g_sprite_viewport[4];
extern SpriteLoad *g_sprite_loads;   // pending streamed loads
extern s32 g_screen_width;
extern s32 g_screen_height;
extern u16 D_8009DCB0;          // RR_spriteRender's current render state
extern u16 D_8009DCB2;
extern s32 D_8009DCB4;
extern s32 D_8009DCB8;
extern s16 D_8009DCBC;
extern f32 D_8009DCC0;          // depth scale of 3D sprites
extern f32 D_8009DCC4;          // how fast sprites with flag 0x1000 shrink with depth
extern u16 D_800C03D8[4];       // which of D_800BC9D8 are set up this frame

// The current view's viewport (scale x/y, translation x/y) in pixels.
void RR_spriteLoadViewport(void) {
    g_sprite_viewport[0] = D_8009CB90->vp[g_view_current].vp.vscale[0] * 0.25f;
    g_sprite_viewport[1] = D_8009CB90->vp[g_view_current].vp.vscale[1] * 0.25f;
    g_sprite_viewport[2] = D_8009CB90->vp[g_view_current].vp.vtrans[0] * 0.25f;
    g_sprite_viewport[3] = D_8009CB90->vp[g_view_current].vp.vtrans[1] * 0.25f;
}

// D_800BC9D8[view] = look-at * perspective of the view's camera i.
void RR_spriteViewMatrix(s32 view, s32 i) {
    f32 a[4][4];
    f32 b[4][4];

    guMtxL2F(a, &D_800B6DE8[view][i][D_8009DBD4]);
    guMtxL2F(b, &D_800B6568[view][i][D_8009DBD4]);
    guMtxCatF(a, b, D_800BC9D8[view]);
}

// RR_spriteRender's constants and jump table (it's still asm).
const f32 D_80000F64 = 1.0f;
const f32 D_80000F68 = 1.0f;
const f32 D_80000F6C = 1.0f;
const f32 D_80000F70 = 255.0f;
const f32 D_80000F74 = 2147483648.0f;
const f32 D_80000F78 = 255.0f;
const f32 D_80000F7C = 2147483648.0f;
const f32 D_80000F80 = 255.0f;
const f32 D_80000F84 = 2147483648.0f;
const f32 D_80000F88 = 255.0f;
const f32 D_80000F8C = 2147483648.0f;
const f32 D_80000F90 = 255.0f;
const f32 D_80000F94 = 2147483648.0f;
const f32 D_80000F98 = 255.0f;
const f32 D_80000F9C = 2147483648.0f;
const f32 D_80000FA0 = 255.0f;
const f32 D_80000FA4 = 2147483648.0f;
const f32 D_80000FA8 = 255.0f;
const f32 D_80000FAC = 2147483648.0f;
const f32 D_80000FB0 = 255.0f;
const f32 D_80000FB4 = 2147483648.0f;
const f32 D_80000FB8 = 255.0f;
const f32 D_80000FBC = 2147483648.0f;
const f32 D_80000FC0 = 255.0f;
const f32 D_80000FC4 = 2147483648.0f;
const f32 D_80000FC8 = 255.0f;
const f32 D_80000FCC = 2147483648.0f;
const f32 D_80000FD0 = 255.0f;
const f32 D_80000FD4 = 2147483648.0f;
const f32 D_80000FD8 = 255.0f;
const f32 D_80000FDC = 2147483648.0f;
const f32 D_80000FE0 = 64.0f;
const f32 D_80000FE4 = 4.0f;
const f32 D_80000FE8 = 32.0f;
const f32 D_80000FEC = 4.0f;
const f32 D_80000FF0 = 4.0f;
const f32 D_80000FF4 = 4.0f;
const f32 D_80000FF8 = 1024.0f;
const f32 D_80000FFC = 4.0f;
const f32 D_80001000 = 4.0f;
const f32 D_80001004 = 64.0f;
const f32 D_80001008 = 4.0f;
const f32 D_8000100C = 4.0f;
const f32 D_80001010 = 4.0f;
const u32 D_80001014 = 0;  // padding: the jump table is 8-aligned
extern char L8001E3F8[] asm("$L8001E3F8");
extern char L8001E450[] asm("$L8001E450");
extern char L8001E484[] asm("$L8001E484");
extern char L8001E4EC[] asm("$L8001E4EC");
extern char L8001E528[] asm("$L8001E528");
extern char L8001E5B0[] asm("$L8001E5B0");
extern char L8001E634[] asm("$L8001E634");
void *const jtbl_80001018[] = { L8001E3F8, L8001E450, L8001E484, L8001E4EC, L8001E528, L8001E5B0, L8001E634 };
const f32 D_80001034 = 4.0f;
const f32 D_80001038 = 4.0f;
const f32 D_8000103C = 4.0f;
const f32 D_80001040 = 4.0f;
const f32 D_80001044 = 4.0f;
const f32 D_80001048 = 4.0f;
const f32 D_8000104C = 4.0f;
INCLUDE_ASM("asm/nonmatchings/sprite", RR_spriteRender);

// Draws sprite id now; a streamed sprite only once it's loaded.
void RR_spriteDrawNow(SpriteBank *bank, u16 id, SpriteArgs *a) {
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
    RR_spriteRender(bank, pixels, palette, e, a);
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
        q->pixels = a->pixels;
        q->palette = a->palette;
        q->entry = a->entry;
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

// Draws the frame's queued sprites and empties the queue, then frees streamed sprites that
// haven't been drawn for 3 frames. Sprites with flag 8 have a world position, projected here
// with the view matrix that unk48 picks; the others are already in screen coordinates.
void RR_spriteRenderQueue(void) {
    u16 i;
    s32 view;
    SpriteQueued *q;
    SpriteArgs a;
    SpriteLoad *load;
    SpriteLoad *prev;
    SpriteLoad *next;
    SpriteSlot *slot;
    f32 x, y, z;

    D_8009DCB2 = 0;
    D_8009DCB4 = 0;
    D_8009DCB8 = 0;
    D_8009DCBC = -1;
    D_8009DCB0 = 0;
    gCmd(g_gfx_head++, 0xED000000,
         SHIFTL((s32)(g_screen_width * 4.0f), 12, 12) | SHIFTL((s32)(g_screen_height * 4.0f), 0, 12));
    RR_spriteLoadViewport();
    D_800C03D8[0] = D_800C03D8[1] = D_800C03D8[2] = D_800C03D8[3] = 0;

    for (i = 0; i < g_sprite_counts[g_gfx_buffer]; i++) {
        q = &g_sprite_queue[g_gfx_buffer][i];
        if (q->unk48 < 2 || q->unk48 == 3) {
            view = 0;
            if (!D_800C03D8[0]) {
                RR_spriteViewMatrix(0, 2);
                D_800C03D8[0] = 1;
            }
        } else if (q->unk48 == 2 || q->unk48 == 4) {
            view = 1;
            if (!D_800C03D8[1]) {
                RR_spriteViewMatrix(1, 2);
                D_800C03D8[1] = 1;
            }
        } else if (q->unk48 == 5) {
            view = 2;
            if (!D_800C03D8[2]) {
                RR_spriteViewMatrix(2, 2);
                D_800C03D8[2] = 1;
            }
        } else {
            view = 3;
            if (!D_800C03D8[3]) {
                RR_spriteViewMatrix(3, 2);
                D_800C03D8[3] = 1;
            }
        }

        if (q->unk12 & 8) {
            f32 w, sx, sy, sz;

            x = q->x;
            y = q->y;
            z = q->z;
            w = D_800BC9D8[view][0][3] * x + D_800BC9D8[view][1][3] * y + D_800BC9D8[view][2][3] * z +
                D_800BC9D8[view][3][3];
            if (w <= 0.0f) {
                continue;
            }
            w = 1.0f / w;
            sz = (D_800BC9D8[view][0][2] * x + D_800BC9D8[view][1][2] * y + D_800BC9D8[view][2][2] * z +
                  D_800BC9D8[view][3][2]) * w;
            if (sz <= 0.0f) {
                continue;
            }
            if (sz > 1.0f) {
                continue;
            }
            sx = (D_800BC9D8[view][0][0] * x + D_800BC9D8[view][1][0] * y + D_800BC9D8[view][2][0] * z +
                  D_800BC9D8[view][3][0]) * w;
            sy = (D_800BC9D8[view][0][1] * x + D_800BC9D8[view][1][1] * y + D_800BC9D8[view][2][1] * z +
                  D_800BC9D8[view][3][1]) * w;
            switch (q->unk48) {
            case 3:
                x = sx * g_sprite_viewport[0] + g_sprite_viewport[2] - (g_screen_width >> 1);
                y = g_screen_height - (sy * g_sprite_viewport[1] + g_sprite_viewport[3]);
                break;
            case 0:
            case 1:
            case 4:
                x = sx * g_sprite_viewport[0] + g_sprite_viewport[2];
                y = g_screen_height - (sy * g_sprite_viewport[1] + g_sprite_viewport[3]);
                break;
            case 5:
                x = sx * g_sprite_viewport[0] + g_sprite_viewport[2] - (g_screen_width >> 1);
                y = g_screen_height - (sy * g_sprite_viewport[1] + g_sprite_viewport[3]) +
                    (g_screen_height >> 1);
                break;
            case 2:
                x = sx * g_sprite_viewport[0] + g_sprite_viewport[2];
                y = g_screen_height - (sy * g_sprite_viewport[1] + g_sprite_viewport[3]) +
                    (g_screen_height >> 1);
                break;
            case 6:
                x = sx * g_sprite_viewport[0] + g_sprite_viewport[2];
                y = g_screen_height - (sy * g_sprite_viewport[1] + g_sprite_viewport[3]) +
                    (g_screen_height >> 1);
                break;
            }
            if (x < -20.0f || x > g_screen_width + 20.0f || y < -20.0f || y > g_screen_height + 20.0f) {
                continue;
            }
            z = sz * 32767.0f * D_8009DCC0;
            if (q->unk12 & 0x1000) {
                f32 s = 1.0f - sz * D_8009DCC4;

                if (s < 0.001f) {
                    continue;
                }
                q->unk20 *= s;
                q->unk24 *= s;
            }
        } else {
            x = q->x;
            y = q->y;
            if (q->unk12 & 0x800) {
                z = 32767.0f;
            } else {
                z = q->z / RR_viewGetFarScaled(0) * 32767.0f;
            }
        }

        a.x = x + q->unk44;
        a.y = y + q->unk46;
        a.z = z;
        a.unkC = q->unk20;
        a.unk10 = q->unk24;
        a.unk14[0] = q->unk28[0];
        a.unk14[1] = q->unk28[1];
        a.unk14[2] = q->unk28[2];
        a.unk14[3] = q->unk28[3];
        a.unk14[4] = q->unk28[4];
        a.unk14[5] = q->unk28[5];
        a.unk14[6] = q->unk28[6];
        a.unk3C = q->unk12;
        a.unk3E = q->unk48;
        if (a.unk3C & 0x100) {
            RR_spriteRender(q->bank, q->pixels, q->palette, q->entry, &a);
        } else {
            RR_spriteDrawNow(q->bank, q->id, &a);
        }
    }
    g_sprite_counts[g_gfx_buffer] = 0;

    prev = NULL;
    for (load = g_sprite_loads; load != NULL; load = next) {
        slot = &load->bank->slots[load->slot];
        next = load->next;
        slot->age++;
        if (slot->age >= 3 && (slot->flags & 1)) {
            slot->flags = 0;
            RR_heapFree(0, slot->pixels);
            slot->pixels = NULL;
            if (slot->palette != NULL) {
                RR_heapFree(0, slot->palette);
                slot->palette = NULL;
            }
            if (prev != NULL) {
                prev->next = load->next;
            } else {
                g_sprite_loads = load->next;
            }
            RR_heapFree(0, load);
        } else {
            prev = load;
        }
    }
}
