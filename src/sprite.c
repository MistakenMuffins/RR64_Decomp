// Sprites (0x8001CE80 - 0x8001F6F4): sprite banks loaded from ROM, either whole or streamed
// in per sprite on first use, a per-frame queue of sprites to draw (RR_spriteDraw), and the
// code that turns the queue into display lists.
#include "common.h"
#include "gfx.h"
#include "sprite.h"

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

// Draws one sprite as texture rectangles, in tiles of 64x64 (4-bit) or 64x32 pixels if it's too
// big for texture memory (flag 2). Render state is only set when it changes.
// a->unk3C: 4 add the second colour, 0x10 use the depth, 0x20 x/y is the corner (not the centre),
// 0x40 mirror in x, 0x80 mirror in y. a->unk3E: which part of a split screen to clip to.
void RR_spriteRender(SpriteBank *bank, void *pixels, void *palette, SpriteEntry *e, SpriteArgs *a) {
    Gfx *gfx = g_gfx_head;
    u32 *tiles = NULL;
    u8 *tex = pixels;
    s16 y1;
    s16 dsdx, dtdy;
    s16 x, y;
    u16 tile;
    u16 tile_h;
    u16 rows, cols;
    u16 w, h, draw_w;
    u16 s, t;
    s16 x0, x1;
    s16 ds, dt;
    f32 fw, fh;

    gDPPipeSync(gfx++);
    if (D_8009DCB2 == 0) {
        gCmd(gfx++, 0xF9000000, 0xFFFFFF00);
        gCmd(gfx++, 0xE3000A01, 0);
        gCmd(gfx++, 0xE3001001, 0);
        gCmd(gfx++, 0xE3000F00, 0);
        gCmd(gfx++, 0xE3000C00, 0);
        gCmd(gfx++, 0xE2001E01, 1);
        gCmd(gfx++, 0xE3001201, 0x2000);
        D_8009DCB2 = 1;
    }

    if (a->unk3C & 0x10) {
        if (D_8009DCBC != 1) {
            gCmd(gfx++, 0xD9FFFFFF, 1);
            D_8009DCBC = 1;
        }
        if (a->unk14[0] == 1.0f) {
            if (e->flags & 5) {
                if (D_8009DCB4 != 1) {
                    gCmd(gfx++, 0xE200001C, 0x553078);
                    D_8009DCB4 = 1;
                }
            } else {
                if (D_8009DCB4 != 2) {
                    gCmd(gfx++, 0xE200001C, 0x552230);
                    D_8009DCB4 = 2;
                }
            }
        } else {
            if (D_8009DCB4 != 3) {
                gCmd(gfx++, 0xE200001C, 0x5049D8);
                D_8009DCB4 = 3;
            }
        }
        gCmd(gfx++, 0xE2001D00, 4);
        gCmd(gfx++, 0xEE000000, SHIFTL((s32)a->z, 16, 16));
    } else {
        if (a->unk14[0] == 1.0f) {
            if (D_8009DCB4 != 4) {
                gCmd(gfx++, 0xE200001C, 0x553048);
                D_8009DCB4 = 4;
            }
        } else {
            if (D_8009DCB4 != 5) {
                gCmd(gfx++, 0xE200001C, 0x5041C8);
                D_8009DCB4 = 5;
            }
        }
        if (D_8009DCBC != 0) {
            gCmd(gfx++, 0xD9FFFFFE, 0);
            D_8009DCBC = 0;
        }
    }

    if (a->unk14[0] == 1.0f) {
        if (!(e->flags & 1)) {
            if (D_8009DCB8 != 1) {
                gCmd(gfx++, 0xFCFFFFFF, 0xFFFCF279);
                D_8009DCB8 = 1;
            }
        } else {
            if (a->unk3C & 4) {
                if (D_8009DCB8 != 2) {
                    gCmd(gfx++, 0xFC30FE61, 0x55FEF379);
                    D_8009DCB8 = 2;
                }
                gDPSetEnvColor(gfx++, a->unk14[4] * 255.0f, a->unk14[5] * 255.0f, a->unk14[6] * 255.0f, 255);
            } else {
                if (D_8009DCB8 != 3) {
                    gCmd(gfx++, 0xFC11FE23, 0xFFFFF3F9);
                    D_8009DCB8 = 3;
                }
            }
            gDPSetPrimColor(gfx++, a->unk14[1] * 255.0f, a->unk14[2] * 255.0f, a->unk14[3] * 255.0f, 255);
        }
    } else {
        if (e->flags & 1) {
            if (a->unk3C & 4) {
                gDPSetEnvColor(gfx++, a->unk14[4] * 255.0f, a->unk14[5] * 255.0f, a->unk14[6] * 255.0f, 255);
                if (D_8009DCB8 != 4) {
                    gCmd(gfx++, 0xFC30B261, 0x5566FF7F);
                    D_8009DCB8 = 4;
                }
            } else {
                if (D_8009DCB8 != 5) {
                    gCmd(gfx++, 0xFC119623, 0xFF2FFFFF);
                    D_8009DCB8 = 5;
                }
            }
            gDPSetPrimColor(gfx++, a->unk14[1] * 255.0f, a->unk14[2] * 255.0f, a->unk14[3] * 255.0f,
                            a->unk14[0] * 255.0f);
        } else {
            if (D_8009DCB8 != 6) {
                gCmd(gfx++, 0xFCFF97FF, 0xFF2CFE7F);
                D_8009DCB8 = 6;
            }
            gDPSetPrimColor(gfx++, 255, 255, 255, a->unk14[0] * 255.0f);
        }
    }

    if (e->flags & 2) {
        tiles = (u32 *)((u8 *)bank + e->unk4);
        if (e->fmt == 4) {
            tile_h = 64;
            fh = (s16)(a->unk10 * 64.0f * 4.0f);
        } else {
            tile_h = 32;
            fh = a->unk10 * 32.0f * 4.0f;
        }
    } else {
        tile_h = e->width;
        fh = a->unk10 * tile_h * 4.0f;
    }

    if (!(e->flags & 1)) {
        if (e->fmt == 4) {
            gCmd(gfx++, 0xE3001001, 0x8000);
            gDPLoadTLUT(gfx++, 16, palette);
        } else {
            gCmd(gfx++, 0xE3001001, 0x8000);
            gDPLoadTLUT(gfx++, 256, palette);
        }
    } else {
        gCmd(gfx++, 0xE3001001, 0);
    }

    x = a->x * 4.0f;
    y = a->y * 4.0f;
    if (!(a->unk3C & 0x20)) {
        x -= (s32)((e->unkA & ~1) * 2 * a->unkC);
        y -= (s32)((e->width & ~1) * 2 * a->unk10);
    }
    tile = 0;
    dsdx = 1024.0f / a->unkC;
    dtdy = 1024.0f / a->unk10;
    rows = e->width;
    if (a->unk3C & 0x80) {
        y += (s32)(rows * a->unk10 * 4.0f);
    }

    while (rows != 0) {
        h = tile_h;
        if (rows < h) {
            h = rows;
            fh = a->unk10 * rows * 4.0f;
        }
        cols = e->height;
        if (a->unk3C & 0x80) {
            y -= (s32)fh;
        }
        y1 = y + fh;
        x0 = x;
        if (a->unk3C & 0x40) {
            x0 += (s32)(e->unkA * a->unkC * 4.0f);
        }
        fw = a->unkC * 64.0f * 4.0f;
        while (cols != 0) {
            if (e->flags & 2) {
                w = 64;
                draw_w = 64;
                if (w >= cols) {
                    w = cols;
                    draw_w = e->unkA & 0x3F;
                    if (draw_w == 0) {
                        draw_w = cols;
                    }
                    fw = a->unkC * draw_w * 4.0f;
                }
            } else {
                w = e->height;
                draw_w = e->unkA;
                fw = a->unkC * draw_w * 4.0f;
            }
            if (a->unk3C & 0x40) {
                x0 -= (s32)fw;
            }
            x1 = x0 + fw;
            if (e->flags & 2) {
                tex = (u8 *)pixels + tiles[tile++];
            }

            if (e->fmt == 4) {
                if (!(e->flags & 1)) {
                    gDPLoadTextureBlock(gfx++, tex, 2, (u16)(w >> 1), h);
                    gDPSetTile(gfx++, 2, 0, w >> 4, 0, 0, 2, 7);
                    gDPSetTileSize(gfx++, w << 2, h << 2);
                } else {
                    gDPLoadTextureBlock(gfx++, tex, 4, (u16)(w >> 1), h);
                    gDPSetTile(gfx++, 4, 0, w >> 4, 0, 0, 2, 7);
                    gDPSetTileSize(gfx++, w << 2, h << 2);
                }
            } else {
                if (!(e->flags & 1)) {
                    gDPLoadTextureBlock(gfx++, tex, 2, w, h);
                } else {
                    gDPLoadTextureBlock(gfx++, tex, 4, w, h);
                }
            }

            s = 0;
            t = (h - 1) << 5;
            ds = dsdx;
            dt = -dtdy;
            if (a->unk3C & 0x40) {
                ds = -ds;
                s = (draw_w - 1) << 5;
            }
            if (a->unk3C & 0x80) {
                dt = -dt;
                t = 0;
            }

            if (D_8009DCB0 != a->unk3E) {
                D_8009DCB0 = a->unk3E;
                switch (D_8009DCB0) {
                case 0:
                    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
                    break;
                case 1:
                    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height >> 1);
                    break;
                case 2:
                    gDPSetScissor(gfx++, 0, g_screen_height >> 1, g_screen_width, g_screen_height);
                    break;
                case 3:
                    gDPSetScissor(gfx++, 0, 0, g_screen_width >> 1, g_screen_height >> 1);
                    break;
                case 4:
                    gDPSetScissor(gfx++, g_screen_width >> 1, 0, g_screen_width, g_screen_height >> 1);
                    break;
                case 5:
                    gDPSetScissor(gfx++, 0, g_screen_height >> 1, g_screen_width >> 1, g_screen_height);
                    break;
                case 6:
                    gDPSetScissor(gfx++, g_screen_width >> 1, g_screen_height >> 1, g_screen_width,
                                  g_screen_height);
                    break;
                }
            }
            gSPScisTextureRectangle(gfx++, x0, y, x1, y1, s, t, ds, dt);
            cols -= w;
            if (!(a->unk3C & 0x40)) {
                x0 += (s32)fw;
            }
        }
        rows -= h;
        if (!(a->unk3C & 0x80)) {
            y += (s32)fh;
        }
    }
    g_gfx_head = gfx;
}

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
