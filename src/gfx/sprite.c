// Sprites (0x8001CE80 - 0x8001F6F4): sprite banks loaded from ROM, either whole or streamed
// in per sprite on first use, a per-frame queue of sprites to draw (RR_spriteDraw), and the
// code that turns the queue into display lists.
#include "common.h"
#include "ultra.h"
#include "core/heap.h"
#include "core/load.h"
#include "core/main.h"
#include "gfx/sprite.h"
#include "gfx/video.h"
#include "gfx/view.h"

typedef struct SpriteLoad {
    SpriteBank *bank;
    u16 slot;
    struct SpriteLoad *next;
} SpriteLoad; // 0xC

typedef struct SpriteArgs {
    f32 x, y, z;
    f32 scale_x, scale_y;
    f32 colors[7];          // 0 alpha, 1-3 colour, 4-6 second colour; 0 - 1 each
    void *palette;          // these three only with SPRITE_FLAG_OWN_PIXELS
    void *pixels;
    SpriteEntry *entry;
    u16 flags;              // SPRITE_FLAG_...
    u16 screen_part;        // to clip to (SCREEN_PART_...)
} SpriteArgs;

typedef struct SpriteQueued {
    SpriteBank *bank;
    void *palette;
    void *pixels;
    SpriteEntry *entry;
    u16 id;
    u16 flags;
    f32 x, y, z;
    f32 scale_x, scale_y;
    f32 colors[7];          // as in SpriteArgs
    s16 offset_x, offset_y;    // in pixels, added after the projection
    u16 screen_part;
} SpriteQueued; // 0x4C

// RR_spriteRender's current render state.
static u16 s_sprite_screen_part = 0;    // the scissor now set (SCREEN_PART_...)
static u16 s_sprite_state_set = 0;      // 1: the state common to all sprites is set
static s32 s_sprite_render_mode = 0;    // 1 - 5, 0: none
static s32 s_sprite_combine_mode = 0;   // 1 - 6, 0: none
static s16 s_sprite_zbuffer = -1;       // 1: on, 0: off, -1: not known

static f32 s_sprite_depth_scale = 1.0f; // depth scale of 3D sprites
static f32 s_sprite_shrink_rate = 0.98f;    // how fast SPRITE_FLAG_SHRINK sprites shrink with depth

// The sprites of a frame, by frame buffer.
static u16 s_sprite_counts[2];
static SpriteQueued s_sprite_queue[2][96];

static f32 s_sprite_view_mtxs[4][4][4]; // view * projection per view
static u16 s_sprite_mtx_ready[4];       // which of s_sprite_view_mtxs are set up this frame
static f32 s_unused_800C03E0[4][4];     // the size of one more matrix
static f32 s_sprite_viewport[4];        // scale x/y, translation x/y in pixels
static SpriteLoad *s_sprite_loads;      // pending streamed loads

// The current view's viewport (scale x/y, translation x/y) in pixels.
void RR_spriteLoadViewport(void) {
    s_sprite_viewport[0] = g_frame_gfx->vp[g_view_current].vp.vscale[0] * 0.25f;
    s_sprite_viewport[1] = g_frame_gfx->vp[g_view_current].vp.vscale[1] * 0.25f;
    s_sprite_viewport[2] = g_frame_gfx->vp[g_view_current].vp.vtrans[0] * 0.25f;
    s_sprite_viewport[3] = g_frame_gfx->vp[g_view_current].vp.vtrans[1] * 0.25f;
}

// s_sprite_view_mtxs[view] = look-at * perspective of the view's camera i.
void RR_spriteViewMatrix(s32 view, s32 i) {
    f32 a[4][4];
    f32 b[4][4];

    guMtxL2F(a, &g_view_look_mtxs[view][i][g_view_mtx_buffer]);
    guMtxL2F(b, &g_view_proj_mtxs[view][i][g_view_mtx_buffer]);
    guMtxCatF(a, b, s_sprite_view_mtxs[view]);
}

// Draws one sprite as texture rectangles, in tiles of 64x64 (4-bit) or 64x32 pixels if it's too
// big for texture memory. Render state is only set when it changes.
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
    if (s_sprite_state_set == 0) {
        gDPSetBlendColor(gfx++, 255, 255, 255, 0);
        gDPSetCycleType(gfx++, G_CYC_1CYCLE);
        gDPSetTextureLUT(gfx++, G_TT_NONE);
        gDPSetTextureLOD(gfx++, G_TL_TILE);
        gDPSetTexturePersp(gfx++, G_TP_NONE);
        gDPSetAlphaCompare(gfx++, G_AC_THRESHOLD);
        gDPSetTextureFilter(gfx++, G_TF_BILERP);
        s_sprite_state_set = 1;
    }

    if (a->flags & SPRITE_FLAG_DEPTH) {
        if (s_sprite_zbuffer != 1) {
            gSPSetGeometryMode(gfx++, G_ZBUFFER);
            s_sprite_zbuffer = 1;
        }
        if (a->colors[0] == 1.0f) {
            if (e->flags & (SPRITE_ENTRY_FLAG_NO_PALETTE | SPRITE_ENTRY_FLAG_CUTOUT)) {
                if (s_sprite_render_mode != 1) {
                    gDPSetRenderMode(gfx++, G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2);
                    s_sprite_render_mode = 1;
                }
            } else {
                if (s_sprite_render_mode != 2) {
                    gDPSetRenderMode(gfx++, G_RM_ZB_OPA_SURF, G_RM_ZB_OPA_SURF2);
                    s_sprite_render_mode = 2;
                }
            }
        } else {
            if (s_sprite_render_mode != 3) {
                gDPSetRenderMode(gfx++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
                s_sprite_render_mode = 3;
            }
        }
        gDPSetDepthSource(gfx++, G_ZS_PRIM);
        gDPSetPrimDepth(gfx++, (s32)a->z, 0);
    } else {
        if (a->colors[0] == 1.0f) {
            if (s_sprite_render_mode != 4) {
                gDPSetRenderMode(gfx++, G_RM_AA_TEX_EDGE, G_RM_AA_TEX_EDGE2);
                s_sprite_render_mode = 4;
            }
        } else {
            if (s_sprite_render_mode != 5) {
                gDPSetRenderMode(gfx++, G_RM_AA_XLU_SURF, G_RM_AA_XLU_SURF2);
                s_sprite_render_mode = 5;
            }
        }
        if (s_sprite_zbuffer != 0) {
            gSPClearGeometryMode(gfx++, G_ZBUFFER);
            s_sprite_zbuffer = 0;
        }
    }

    if (a->colors[0] == 1.0f) {
        if (!(e->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
            if (s_sprite_combine_mode != 1) {
                gDPSetCombineMode(gfx++, G_CC_DECALRGBA, G_CC_DECALRGBA);
                s_sprite_combine_mode = 1;
            }
        } else {
            if (a->flags & SPRITE_FLAG_SECOND_COLOR) {
                if (s_sprite_combine_mode != 2) {
                    gDPSetCombineMode(gfx++, G_CC_BLENDPEDECALA, G_CC_BLENDPEDECALA);
                    s_sprite_combine_mode = 2;
                }
                gDPSetEnvColor(gfx++, a->colors[4] * 255.0f, a->colors[5] * 255.0f, a->colors[6] * 255.0f, 255);
            } else {
                if (s_sprite_combine_mode != 3) {
                    gDPSetCombineMode(gfx++, G_CC_MODULATEIDECALA_PRIM, G_CC_MODULATEIDECALA_PRIM);
                    s_sprite_combine_mode = 3;
                }
            }
            gDPSetPrimColor(gfx++, a->colors[1] * 255.0f, a->colors[2] * 255.0f, a->colors[3] * 255.0f, 255);
        }
    } else {
        if (e->flags & SPRITE_ENTRY_FLAG_NO_PALETTE) {
            if (a->flags & SPRITE_FLAG_SECOND_COLOR) {
                gDPSetEnvColor(gfx++, a->colors[4] * 255.0f, a->colors[5] * 255.0f, a->colors[6] * 255.0f, 255);
                if (s_sprite_combine_mode != 4) {
                    gDPSetCombineMode(gfx++, CC_BLEND_FADE, CC_BLEND_FADE);
                    s_sprite_combine_mode = 4;
                }
            } else {
                if (s_sprite_combine_mode != 5) {
                    gDPSetCombineMode(gfx++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
                    s_sprite_combine_mode = 5;
                }
            }
            gDPSetPrimColor(gfx++, a->colors[1] * 255.0f, a->colors[2] * 255.0f, a->colors[3] * 255.0f,
                            a->colors[0] * 255.0f);
        } else {
            if (s_sprite_combine_mode != 6) {
                gDPSetCombineMode(gfx++, CC_DECAL_FADE, CC_DECAL_FADE);
                s_sprite_combine_mode = 6;
            }
            gDPSetPrimColor(gfx++, 255, 255, 255, a->colors[0] * 255.0f);
        }
    }

    if (e->flags & SPRITE_ENTRY_FLAG_TILED) {
        tiles = (u32 *)((u8 *)bank + e->tiles);
        if (e->fmt == 4) {
            tile_h = 64;
            fh = (s16)(a->scale_y * 64.0f * 4.0f);
        } else {
            tile_h = 32;
            fh = a->scale_y * 32.0f * 4.0f;
        }
    } else {
        tile_h = e->height;
        fh = a->scale_y * tile_h * 4.0f;
    }

    if (!(e->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
        if (e->fmt == 4) {
            gDPSetTextureLUT(gfx++, G_TT_RGBA16);
            gDPLoadTLUT(gfx++, 16, palette);
        } else {
            gDPSetTextureLUT(gfx++, G_TT_RGBA16);
            gDPLoadTLUT(gfx++, 256, palette);
        }
    } else {
        gDPSetTextureLUT(gfx++, G_TT_NONE);
    }

    x = a->x * 4.0f;
    y = a->y * 4.0f;
    if (!(a->flags & SPRITE_FLAG_CORNER)) {
        x -= (s32)((e->width & ~1) * 2 * a->scale_x);
        y -= (s32)((e->height & ~1) * 2 * a->scale_y);
    }
    tile = 0;
    dsdx = 1024.0f / a->scale_x;
    dtdy = 1024.0f / a->scale_y;
    rows = e->height;
    if (a->flags & SPRITE_FLAG_MIRROR_Y) {
        y += (s32)(rows * a->scale_y * 4.0f);
    }

    while (rows != 0) {
        h = tile_h;
        if (rows < h) {
            h = rows;
            fh = a->scale_y * rows * 4.0f;
        }
        cols = e->row_width;
        if (a->flags & SPRITE_FLAG_MIRROR_Y) {
            y -= (s32)fh;
        }
        y1 = y + fh;
        x0 = x;
        if (a->flags & SPRITE_FLAG_MIRROR_X) {
            x0 += (s32)(e->width * a->scale_x * 4.0f);
        }
        fw = a->scale_x * 64.0f * 4.0f;
        while (cols != 0) {
            if (e->flags & SPRITE_ENTRY_FLAG_TILED) {
                w = 64;
                draw_w = 64;
                if (w >= cols) {
                    w = cols;
                    draw_w = e->width & 0x3F;
                    if (draw_w == 0) {
                        draw_w = cols;
                    }
                    fw = a->scale_x * draw_w * 4.0f;
                }
            } else {
                w = e->row_width;
                draw_w = e->width;
                fw = a->scale_x * draw_w * 4.0f;
            }
            if (a->flags & SPRITE_FLAG_MIRROR_X) {
                x0 -= (s32)fw;
            }
            x1 = x0 + fw;
            if (e->flags & SPRITE_ENTRY_FLAG_TILED) {
                tex = (u8 *)pixels + tiles[tile++];
            }

            if (e->fmt == 4) {
                if (!(e->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
                    gDPLoadTextureBlock(gfx++, tex, 2, (u16)(w >> 1), h);
                    gDPSetTile(gfx++, 2, 0, w >> 4, 0, 0, 2, 7);
                    gDPSetTileSize(gfx++, w << 2, h << 2);
                } else {
                    gDPLoadTextureBlock(gfx++, tex, 4, (u16)(w >> 1), h);
                    gDPSetTile(gfx++, 4, 0, w >> 4, 0, 0, 2, 7);
                    gDPSetTileSize(gfx++, w << 2, h << 2);
                }
            } else {
                if (!(e->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
                    gDPLoadTextureBlock(gfx++, tex, 2, w, h);
                } else {
                    gDPLoadTextureBlock(gfx++, tex, 4, w, h);
                }
            }

            s = 0;
            t = (h - 1) << 5;
            ds = dsdx;
            dt = -dtdy;
            if (a->flags & SPRITE_FLAG_MIRROR_X) {
                ds = -ds;
                s = (draw_w - 1) << 5;
            }
            if (a->flags & SPRITE_FLAG_MIRROR_Y) {
                dt = -dt;
                t = 0;
            }

            if (s_sprite_screen_part != a->screen_part) {
                s_sprite_screen_part = a->screen_part;
                switch (s_sprite_screen_part) {
                case SCREEN_PART_ALL:
                    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
                    break;
                case SCREEN_PART_TOP:
                    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height >> 1);
                    break;
                case SCREEN_PART_BOTTOM:
                    gDPSetScissor(gfx++, 0, g_screen_height >> 1, g_screen_width, g_screen_height);
                    break;
                case SCREEN_PART_TOP_LEFT:
                    gDPSetScissor(gfx++, 0, 0, g_screen_width >> 1, g_screen_height >> 1);
                    break;
                case SCREEN_PART_TOP_RIGHT:
                    gDPSetScissor(gfx++, g_screen_width >> 1, 0, g_screen_width, g_screen_height >> 1);
                    break;
                case SCREEN_PART_BOTTOM_LEFT:
                    gDPSetScissor(gfx++, 0, g_screen_height >> 1, g_screen_width >> 1, g_screen_height);
                    break;
                case SCREEN_PART_BOTTOM_RIGHT:
                    gDPSetScissor(gfx++, g_screen_width >> 1, g_screen_height >> 1, g_screen_width,
                                  g_screen_height);
                    break;
                }
            }
            gSPScisTextureRectangle(gfx++, x0, y, x1, y1, s, t, ds, dt);
            cols -= w;
            if (!(a->flags & SPRITE_FLAG_MIRROR_X)) {
                x0 += (s32)fw;
            }
        }
        rows -= h;
        if (!(a->flags & SPRITE_FLAG_MIRROR_Y)) {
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
        if (!(bank->slots[e->slot].flags & SPRITE_SLOT_FLAG_LOADED)) {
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
        if (bank->slots[e->slot].flags & (SPRITE_SLOT_FLAG_LOADED | SPRITE_SLOT_FLAG_LOADING)) {
            return;
        }
        bank->slots[e->slot].flags = SPRITE_SLOT_FLAG_LOADING;
        size = e->row_width * e->height;
        pal_size = 0x200;
        if (e->fmt == 4) {
            size >>= 1;
            pal_size = 0x20;
        }
        bank->slots[e->slot].pixels = RR_heapAlloc(HEAP_GENERAL, size);
        if (!(e->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
            bank->slots[e->slot].palette = RR_heapAlloc(HEAP_GENERAL, pal_size);
        } else {
            bank->slots[e->slot].palette = NULL;
        }
        n = 1;
        if (flags & SPRITE_FLAG_LOAD_PRIORITY) {
            n = 4;
        }
        if (!(e->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
            u32 *pals = (u32 *)((u8 *)bank + bank->palettes);

            RR_loadRomNotify(bank->slots[e->slot].palette, pal_size, bank->rom + pals[e->palette], NULL, 0, n);
        }
        RR_loadRomNotify(bank->slots[e->slot].pixels, size, bank->rom + e->offset,
                      &bank->slots[e->slot].flags, SPRITE_SLOT_FLAG_LOADED, n);
        load = RR_heapAlloc(HEAP_GENERAL, sizeof(SpriteLoad));
        if (s_sprite_loads != NULL) {
            load->next = s_sprite_loads;
        } else {
            load->next = NULL;
        }
        load->bank = bank;
        load->slot = e->slot;
        s_sprite_loads = load;
    }
}

// Queues sprite id for this frame.
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 offset_x, s16 offset_y, f32 scale_x,
                 f32 scale_y, f32 alpha, f32 red, f32 green, f32 blue, f32 red2, f32 green2,
                 f32 blue2, u16 flags, u16 screen_part) {
    SpriteQueued *q;

    if (s_sprite_counts[g_gfx_buffer] < 96) {
        q = &s_sprite_queue[g_gfx_buffer][s_sprite_counts[g_gfx_buffer]++];
        q->bank = bank;
        q->id = id;
        q->flags = flags;
        q->x = x;
        q->y = y;
        q->z = z;
        q->offset_x = offset_x;
        q->offset_y = offset_y;
        q->colors[0] = alpha;
        q->colors[1] = red;
        q->colors[2] = green;
        q->colors[3] = blue;
        q->colors[4] = red2;
        q->colors[5] = green2;
        q->colors[6] = blue2;
        q->scale_x = scale_x;
        q->scale_y = scale_y;
        q->screen_part = screen_part;
        if (bank->streamed) {
            RR_spriteStreamIn(bank, id, flags);
        }
    }
}

// RR_spriteDraw with the arguments in a SpriteArgs.
void RR_spriteDrawArgs(SpriteBank *bank, u16 id, SpriteArgs *a) {
    SpriteQueued *q;

    if (s_sprite_counts[g_gfx_buffer] < 96) {
        q = &s_sprite_queue[g_gfx_buffer][s_sprite_counts[g_gfx_buffer]++];
        q->bank = bank;
        q->id = id;
        q->flags = a->flags;
        q->x = a->x;
        q->y = a->y;
        q->z = a->z;
        q->offset_x = 0;
        q->offset_y = 0;
        q->colors[0] = a->colors[0];
        q->colors[1] = a->colors[1];
        q->colors[2] = a->colors[2];
        q->colors[3] = a->colors[3];
        q->colors[4] = a->colors[4];
        q->colors[5] = a->colors[5];
        q->colors[6] = a->colors[6];
        q->pixels = a->pixels;
        q->palette = a->palette;
        q->entry = a->entry;
        q->scale_x = a->scale_x;
        q->scale_y = a->scale_y;
        q->screen_part = a->screen_part;
        if (bank->streamed) {
            RR_spriteStreamIn(bank, id, a->flags);
        }
    }
}

// Forgets the pending sprite loads.
void RR_spriteLoadsReset(void) {
    s_sprite_loads = NULL;
}

// Loads a sprite bank's header from ROM [start, end); its pixels and palettes [data, data_end)
// too, unless streamed, then they load per sprite on first use.
SpriteBank *RR_spriteBankLoad(u32 start, u32 end, u32 data, u32 data_end, u16 streamed) {
    SpriteBank *bank;
    SpriteBank *b;
    u16 i;

    RR_loadAlloc(&bank, HEAP_GENERAL, end - start, start);
    if (streamed) {
        b = bank;
        b->rom = data;
        b->streamed = 1;
        bank->slots = RR_heapAlloc(HEAP_GENERAL, b->slot_count * sizeof(SpriteSlot));
        for (i = 0; i < bank->slot_count; i++) {
            bank->slots[i].flags = 0;
        }
    } else {
        RR_loadAlloc(&bank->data, HEAP_GENERAL, data_end - data, data);
        bank->rom = data;
        bank->streamed = 0;
        bank->slots = NULL;
    }
    s_sprite_counts[0] = 0;
    s_sprite_counts[1] = 0;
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
// haven't been drawn for 3 frames. SPRITE_FLAG_WORLD_POS ones have a world position, projected here
// with the view matrix that screen_part picks; the others are already in screen coordinates.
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

    s_sprite_state_set = 0;
    s_sprite_render_mode = 0;
    s_sprite_combine_mode = 0;
    s_sprite_zbuffer = -1;
    s_sprite_screen_part = SCREEN_PART_ALL;
    gDPSetScissor(g_gfx_head++, 0, 0, g_screen_width, g_screen_height);
    RR_spriteLoadViewport();
    s_sprite_mtx_ready[0] = s_sprite_mtx_ready[1] = s_sprite_mtx_ready[2] = s_sprite_mtx_ready[3] = 0;

    for (i = 0; i < s_sprite_counts[g_gfx_buffer]; i++) {
        q = &s_sprite_queue[g_gfx_buffer][i];
        if (q->screen_part < SCREEN_PART_BOTTOM || q->screen_part == SCREEN_PART_TOP_LEFT) {
            view = 0;
            if (!s_sprite_mtx_ready[0]) {
                RR_spriteViewMatrix(0, VIEW_BASIS_FAR);
                s_sprite_mtx_ready[0] = 1;
            }
        } else if (q->screen_part == SCREEN_PART_BOTTOM || q->screen_part == SCREEN_PART_TOP_RIGHT) {
            view = 1;
            if (!s_sprite_mtx_ready[1]) {
                RR_spriteViewMatrix(1, VIEW_BASIS_FAR);
                s_sprite_mtx_ready[1] = 1;
            }
        } else if (q->screen_part == SCREEN_PART_BOTTOM_LEFT) {
            view = 2;
            if (!s_sprite_mtx_ready[2]) {
                RR_spriteViewMatrix(2, VIEW_BASIS_FAR);
                s_sprite_mtx_ready[2] = 1;
            }
        } else {
            view = 3;
            if (!s_sprite_mtx_ready[3]) {
                RR_spriteViewMatrix(3, VIEW_BASIS_FAR);
                s_sprite_mtx_ready[3] = 1;
            }
        }

        if (q->flags & SPRITE_FLAG_WORLD_POS) {
            f32 w, sx, sy, sz;

            x = q->x;
            y = q->y;
            z = q->z;
            w = s_sprite_view_mtxs[view][0][3] * x + s_sprite_view_mtxs[view][1][3] * y + s_sprite_view_mtxs[view][2][3] * z +
                s_sprite_view_mtxs[view][3][3];
            if (w <= 0.0f) {
                continue;
            }
            w = 1.0f / w;
            sz = (s_sprite_view_mtxs[view][0][2] * x + s_sprite_view_mtxs[view][1][2] * y + s_sprite_view_mtxs[view][2][2] * z +
                  s_sprite_view_mtxs[view][3][2]) * w;
            if (sz <= 0.0f) {
                continue;
            }
            if (sz > 1.0f) {
                continue;
            }
            sx = (s_sprite_view_mtxs[view][0][0] * x + s_sprite_view_mtxs[view][1][0] * y + s_sprite_view_mtxs[view][2][0] * z +
                  s_sprite_view_mtxs[view][3][0]) * w;
            sy = (s_sprite_view_mtxs[view][0][1] * x + s_sprite_view_mtxs[view][1][1] * y + s_sprite_view_mtxs[view][2][1] * z +
                  s_sprite_view_mtxs[view][3][1]) * w;
            switch (q->screen_part) {
            case SCREEN_PART_TOP_LEFT:
                x = sx * s_sprite_viewport[0] + s_sprite_viewport[2] - (g_screen_width >> 1);
                y = g_screen_height - (sy * s_sprite_viewport[1] + s_sprite_viewport[3]);
                break;
            case SCREEN_PART_ALL:
            case SCREEN_PART_TOP:
            case SCREEN_PART_TOP_RIGHT:
                x = sx * s_sprite_viewport[0] + s_sprite_viewport[2];
                y = g_screen_height - (sy * s_sprite_viewport[1] + s_sprite_viewport[3]);
                break;
            case SCREEN_PART_BOTTOM_LEFT:
                x = sx * s_sprite_viewport[0] + s_sprite_viewport[2] - (g_screen_width >> 1);
                y = g_screen_height - (sy * s_sprite_viewport[1] + s_sprite_viewport[3]) +
                    (g_screen_height >> 1);
                break;
            case SCREEN_PART_BOTTOM:
                x = sx * s_sprite_viewport[0] + s_sprite_viewport[2];
                y = g_screen_height - (sy * s_sprite_viewport[1] + s_sprite_viewport[3]) +
                    (g_screen_height >> 1);
                break;
            case SCREEN_PART_BOTTOM_RIGHT:
                x = sx * s_sprite_viewport[0] + s_sprite_viewport[2];
                y = g_screen_height - (sy * s_sprite_viewport[1] + s_sprite_viewport[3]) +
                    (g_screen_height >> 1);
                break;
            }
            if (x < -20.0f || x > g_screen_width + 20.0f || y < -20.0f || y > g_screen_height + 20.0f) {
                continue;
            }
            z = sz * 32767.0f * s_sprite_depth_scale;
            if (q->flags & SPRITE_FLAG_SHRINK) {
                f32 s = 1.0f - sz * s_sprite_shrink_rate;

                if (s < 0.001f) {
                    continue;
                }
                q->scale_x *= s;
                q->scale_y *= s;
            }
        } else {
            x = q->x;
            y = q->y;
            if (q->flags & SPRITE_FLAG_FARTHEST) {
                z = 32767.0f;
            } else {
                z = q->z / RR_viewGetFarScaled(VIEW_BASIS_TRACK) * 32767.0f;
            }
        }

        a.x = x + q->offset_x;
        a.y = y + q->offset_y;
        a.z = z;
        a.scale_x = q->scale_x;
        a.scale_y = q->scale_y;
        a.colors[0] = q->colors[0];
        a.colors[1] = q->colors[1];
        a.colors[2] = q->colors[2];
        a.colors[3] = q->colors[3];
        a.colors[4] = q->colors[4];
        a.colors[5] = q->colors[5];
        a.colors[6] = q->colors[6];
        a.flags = q->flags;
        a.screen_part = q->screen_part;
        if (a.flags & SPRITE_FLAG_OWN_PIXELS) {
            RR_spriteRender(q->bank, q->pixels, q->palette, q->entry, &a);
        } else {
            RR_spriteDrawNow(q->bank, q->id, &a);
        }
    }
    s_sprite_counts[g_gfx_buffer] = 0;

    prev = NULL;
    for (load = s_sprite_loads; load != NULL; load = next) {
        slot = &load->bank->slots[load->slot];
        next = load->next;
        slot->age++;
        if (slot->age >= 3 && (slot->flags & SPRITE_SLOT_FLAG_LOADED)) {
            slot->flags = 0;
            RR_heapFree(HEAP_GENERAL, slot->pixels);
            slot->pixels = NULL;
            if (slot->palette != NULL) {
                RR_heapFree(HEAP_GENERAL, slot->palette);
                slot->palette = NULL;
            }
            if (prev != NULL) {
                prev->next = load->next;
            } else {
                s_sprite_loads = load->next;
            }
            RR_heapFree(HEAP_GENERAL, load);
        } else {
            prev = load;
        }
    }
}
