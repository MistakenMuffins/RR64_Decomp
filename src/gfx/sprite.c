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

#define SPRITE_QUEUE_SIZE 96        // sprites a frame; the ones after that are not drawn
#define SPRITE_MAX_AGE 3      // frames without being drawn before a streamed sprite is freed

// Index in SpriteArgs.colors and SpriteQueued.colors, 0 - 1 each.
enum {
    ALPHA = 0,
    RED = 1,
    GREEN = 2,
    BLUE = 3,
    RED_2 = 4,                      // the second colour
    GREEN_2 = 5,
    BLUE_2 = 6,
    COLOR_COUNT = 7
};

// s_sprite_render_mode: the render mode set last. DEPTH: hidden by what is nearer. FADED: alpha is less than 1.
enum {
    SPRITE_RENDER_NONE = 0,
    SPRITE_RENDER_DEPTH_CUTOUT = 1,
    SPRITE_RENDER_DEPTH_OPAQUE = 2,
    SPRITE_RENDER_DEPTH_FADED = 3,
    SPRITE_RENDER_CUTOUT = 4,
    SPRITE_RENDER_FADED = 5
};

// s_sprite_combine_mode: the combiner set last. PALETTE: the picture's own colours.
enum {
    SPRITE_COMBINE_NONE = 0,
    SPRITE_COMBINE_PALETTE = 1,
    SPRITE_COMBINE_TWO_COLORS = 2,
    SPRITE_COMBINE_ONE_COLOR = 3,
    SPRITE_COMBINE_TWO_COLORS_FADED = 4,
    SPRITE_COMBINE_ONE_COLOR_FADED = 5,
    SPRITE_COMBINE_PALETTE_FADED = 6
};

// A streamed sprite that is in memory or on its way there.
typedef struct SpriteLoad {
    SpriteBank *bank;
    u16 slot;
    struct SpriteLoad *next;
} SpriteLoad; // 0xC

// What RR_spriteRender needs to know about a sprite.
typedef struct SpriteArgs {
    f32 x, y, z;
    f32 scale_x, scale_y;
    f32 colors[COLOR_COUNT];
    void *palette;          // these three only with SPRITE_FLAG_OWN_PIXELS
    void *pixels;
    SpriteEntry *entry;
    u16 flags;              // SPRITE_FLAG_...
    u16 screen_part;        // to clip to (SCREEN_PART_...)
} SpriteArgs;

// A sprite waiting to be drawn at the end of the frame.
typedef struct SpriteQueued {
    SpriteBank *bank;
    void *palette;
    void *pixels;
    SpriteEntry *entry;
    u16 id;
    u16 flags;
    f32 x, y, z;
    f32 scale_x, scale_y;
    f32 colors[COLOR_COUNT];
    s16 offset_x, offset_y; // in pixels, added after the projection
    u16 screen_part;
} SpriteQueued; // 0x4C

// RR_spriteRender's current render state.
static u16 s_sprite_screen_part = SCREEN_PART_ALL;    // the scissor now set (SCREEN_PART_...)
static u16 s_sprite_state_set = 0;      // 1: the state common to all sprites is set
static s32 s_sprite_render_mode = SPRITE_RENDER_NONE;      // SPRITE_RENDER_
static s32 s_sprite_combine_mode = SPRITE_COMBINE_NONE;    // SPRITE_COMBINE_
static s16 s_sprite_zbuffer = -1;       // 1: on, 0: off, -1: not known

static f32 s_sprite_depth_scale = 1.0f; // depth scale of 3D sprites
static f32 s_sprite_shrink_rate = 0.98f;    // how fast SPRITE_FLAG_SHRINK sprites shrink with depth

// The sprites of a frame, by frame buffer.
static u16 s_sprite_counts[2];
static SpriteQueued s_sprite_queue[2][SPRITE_QUEUE_SIZE];

static f32 s_sprite_view_mtxs[4][4][4]; // view * projection per view
static u16 s_sprite_mtx_ready[4];       // which of s_sprite_view_mtxs are set up this frame
static f32 s_unused_800C03E0[4][4];     // UNUSED: never read; the size of one more matrix
static f32 s_sprite_viewport[4];        // scale x/y, translation x/y in pixels
static SpriteLoad *s_sprite_loads;      // the streamed sprites, loading or loaded

// Notes the current view's viewport in pixels (scale x and y, then the middle x and y) for projecting sprites; the
// RSP's numbers are in quarter pixels.
void RR_spriteLoadViewport(void) {
    s_sprite_viewport[0] = g_frame_gfx->vp[g_view_current].vp.vscale[0] * 0.25f;
    s_sprite_viewport[1] = g_frame_gfx->vp[g_view_current].vp.vscale[1] * 0.25f;
    s_sprite_viewport[2] = g_frame_gfx->vp[g_view_current].vp.vtrans[0] * 0.25f;
    s_sprite_viewport[3] = g_frame_gfx->vp[g_view_current].vp.vtrans[1] * 0.25f;
}

// Works out the matrix that takes a place in the scene to a view's picture: s_sprite_view_mtxs[view] = look-at *
// perspective of that view, in the scale of basis, turned back from the RSP's fixed-point form to floats.
void RR_spriteViewMatrix(s32 view, s32 basis) {
    f32 look[4][4];
    f32 proj[4][4];

    guMtxL2F(look, &g_view_look_mtxs[view][basis][g_view_mtx_buffer]);
    guMtxL2F(proj, &g_view_proj_mtxs[view][basis][g_view_mtx_buffer]);
    guMtxCatF(look, proj, s_sprite_view_mtxs[view]);
}

// Draws one sprite as texture rectangles. bank is only needed for the tiles' offsets; pixels and palette are its
// picture, args where and how.
// Sets the render mode, combiner, colours and scissor, each only when it differs from what the last sprite left; then
// the palette. The picture is cut into tiles that fit into texture memory, 64 x 64 pixels (4-bit) or 64 x 32 (8-bit),
// or is one tile if it is small. Goes through them row by row, loading each and drawing it at its place in quarter
// pixels. Mirrored sprites start at the far side, go back and step through the texture the other way.
void RR_spriteRender(SpriteBank *bank, void *pixels, void *palette, SpriteEntry *entry, SpriteArgs *args) {
    Gfx *gfx = g_gfx_head;
    u32 *tiles = NULL;
    u8 *tex = pixels;
    s16 bottom;
    s16 dsdx, dtdy;
    s16 x, y;
    u16 tile;
    u16 tile_h;
    u16 rows_left, cols_left;
    u16 w, h, draw_w;
    u16 s, t;
    s16 left, right;
    s16 ds, dt;
    f32 tile_draw_w, tile_draw_h;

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

    // The render mode and the depth buffer.
    if (args->flags & SPRITE_FLAG_DEPTH) {
        if (s_sprite_zbuffer != 1) {
            gSPSetGeometryMode(gfx++, G_ZBUFFER);
            s_sprite_zbuffer = 1;
        }
        if (args->colors[ALPHA] == 1.0f) {
            if (entry->flags & (SPRITE_ENTRY_FLAG_NO_PALETTE | SPRITE_ENTRY_FLAG_CUTOUT)) {
                if (s_sprite_render_mode != SPRITE_RENDER_DEPTH_CUTOUT) {
                    gDPSetRenderMode(gfx++, G_RM_AA_ZB_TEX_EDGE, G_RM_AA_ZB_TEX_EDGE2);
                    s_sprite_render_mode = SPRITE_RENDER_DEPTH_CUTOUT;
                }
            } else {
                if (s_sprite_render_mode != SPRITE_RENDER_DEPTH_OPAQUE) {
                    gDPSetRenderMode(gfx++, G_RM_ZB_OPA_SURF, G_RM_ZB_OPA_SURF2);
                    s_sprite_render_mode = SPRITE_RENDER_DEPTH_OPAQUE;
                }
            }
        } else {
            if (s_sprite_render_mode != SPRITE_RENDER_DEPTH_FADED) {
                gDPSetRenderMode(gfx++, G_RM_AA_ZB_XLU_SURF, G_RM_AA_ZB_XLU_SURF2);
                s_sprite_render_mode = SPRITE_RENDER_DEPTH_FADED;
            }
        }
        gDPSetDepthSource(gfx++, G_ZS_PRIM);
        gDPSetPrimDepth(gfx++, (s32)args->z, 0);
    } else {
        if (args->colors[ALPHA] == 1.0f) {
            if (s_sprite_render_mode != SPRITE_RENDER_CUTOUT) {
                gDPSetRenderMode(gfx++, G_RM_AA_TEX_EDGE, G_RM_AA_TEX_EDGE2);
                s_sprite_render_mode = SPRITE_RENDER_CUTOUT;
            }
        } else {
            if (s_sprite_render_mode != SPRITE_RENDER_FADED) {
                gDPSetRenderMode(gfx++, G_RM_AA_XLU_SURF, G_RM_AA_XLU_SURF2);
                s_sprite_render_mode = SPRITE_RENDER_FADED;
            }
        }
        if (s_sprite_zbuffer != 0) {
            gSPClearGeometryMode(gfx++, G_ZBUFFER);
            s_sprite_zbuffer = 0;
        }
    }

    // The combiner and its colours.
    if (args->colors[ALPHA] == 1.0f) {
        if (!(entry->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
            if (s_sprite_combine_mode != SPRITE_COMBINE_PALETTE) {
                gDPSetCombineMode(gfx++, G_CC_DECALRGBA, G_CC_DECALRGBA);
                s_sprite_combine_mode = SPRITE_COMBINE_PALETTE;
            }
        } else {
            if (args->flags & SPRITE_FLAG_SECOND_COLOR) {
                if (s_sprite_combine_mode != SPRITE_COMBINE_TWO_COLORS) {
                    gDPSetCombineMode(gfx++, G_CC_BLENDPEDECALA, G_CC_BLENDPEDECALA);
                    s_sprite_combine_mode = SPRITE_COMBINE_TWO_COLORS;
                }
                gDPSetEnvColor(gfx++, args->colors[RED_2] * 255.0f, args->colors[GREEN_2] * 255.0f,
                               args->colors[BLUE_2] * 255.0f, 255);
            } else {
                if (s_sprite_combine_mode != SPRITE_COMBINE_ONE_COLOR) {
                    gDPSetCombineMode(gfx++, G_CC_MODULATEIDECALA_PRIM, G_CC_MODULATEIDECALA_PRIM);
                    s_sprite_combine_mode = SPRITE_COMBINE_ONE_COLOR;
                }
            }
            gDPSetPrimColor(gfx++, args->colors[RED] * 255.0f, args->colors[GREEN] * 255.0f,
                            args->colors[BLUE] * 255.0f, 255);
        }
    } else {
        if (entry->flags & SPRITE_ENTRY_FLAG_NO_PALETTE) {
            if (args->flags & SPRITE_FLAG_SECOND_COLOR) {
                gDPSetEnvColor(gfx++, args->colors[RED_2] * 255.0f, args->colors[GREEN_2] * 255.0f,
                               args->colors[BLUE_2] * 255.0f, 255);
                if (s_sprite_combine_mode != SPRITE_COMBINE_TWO_COLORS_FADED) {
                    gDPSetCombineMode(gfx++, CC_BLEND_FADE, CC_BLEND_FADE);
                    s_sprite_combine_mode = SPRITE_COMBINE_TWO_COLORS_FADED;
                }
            } else {
                if (s_sprite_combine_mode != SPRITE_COMBINE_ONE_COLOR_FADED) {
                    gDPSetCombineMode(gfx++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
                    s_sprite_combine_mode = SPRITE_COMBINE_ONE_COLOR_FADED;
                }
            }
            gDPSetPrimColor(gfx++, args->colors[RED] * 255.0f, args->colors[GREEN] * 255.0f,
                            args->colors[BLUE] * 255.0f, args->colors[ALPHA] * 255.0f);
        } else {
            if (s_sprite_combine_mode != SPRITE_COMBINE_PALETTE_FADED) {
                gDPSetCombineMode(gfx++, CC_DECAL_FADE, CC_DECAL_FADE);
                s_sprite_combine_mode = SPRITE_COMBINE_PALETTE_FADED;
            }
            gDPSetPrimColor(gfx++, 255, 255, 255, args->colors[ALPHA] * 255.0f);
        }
    }

    // The height of a tile, in the picture and as drawn (in quarter pixels, as everything drawn below).
    if (entry->flags & SPRITE_ENTRY_FLAG_TILED) {
        tiles = (u32 *)((u8 *)bank + entry->tiles);
        if (entry->fmt == SPRITE_FMT_4_BIT) {
            tile_h = 64;
            tile_draw_h = (s16)(args->scale_y * 64.0f * 4.0f);
        } else {
            tile_h = 32;
            tile_draw_h = args->scale_y * 32.0f * 4.0f;
        }
    } else {
        tile_h = entry->height;
        tile_draw_h = args->scale_y * tile_h * 4.0f;
    }

    // The palette.
    if (!(entry->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
        if (entry->fmt == SPRITE_FMT_4_BIT) {
            gDPSetTextureLUT(gfx++, G_TT_RGBA16);
            gDPLoadTLUT(gfx++, 16, palette);
        } else {
            gDPSetTextureLUT(gfx++, G_TT_RGBA16);
            gDPLoadTLUT(gfx++, 256, palette);
        }
    } else {
        gDPSetTextureLUT(gfx++, G_TT_NONE);
    }

    // The place on the screen, and the steps in the texture for a pixel.
    x = args->x * 4.0f;
    y = args->y * 4.0f;
    if (!(args->flags & SPRITE_FLAG_CORNER)) {
        x -= (s32)((entry->width & ~1) * 2 * args->scale_x);
        y -= (s32)((entry->height & ~1) * 2 * args->scale_y);
    }
    tile = 0;
    dsdx = 1024.0f / args->scale_x;
    dtdy = 1024.0f / args->scale_y;
    rows_left = entry->height;
    if (args->flags & SPRITE_FLAG_MIRROR_Y) {
        y += (s32)(rows_left * args->scale_y * 4.0f);
    }

    // Row by row, tile by tile. Mirrored ones start at the other side and go back.
    while (rows_left != 0) {
        h = tile_h;
        if (rows_left < h) {
            h = rows_left;
            tile_draw_h = args->scale_y * rows_left * 4.0f;
        }
        cols_left = entry->row_width;
        if (args->flags & SPRITE_FLAG_MIRROR_Y) {
            y -= (s32)tile_draw_h;
        }
        bottom = y + tile_draw_h;
        left = x;
        if (args->flags & SPRITE_FLAG_MIRROR_X) {
            left += (s32)(entry->width * args->scale_x * 4.0f);
        }
        tile_draw_w = args->scale_x * 64.0f * 4.0f;
        while (cols_left != 0) {
            if (entry->flags & SPRITE_ENTRY_FLAG_TILED) {
                w = 64;
                draw_w = 64;
                if (w >= cols_left) {
                    w = cols_left;
                    draw_w = entry->width & 0x3F;
                    if (draw_w == 0) {
                        draw_w = cols_left;
                    }
                    tile_draw_w = args->scale_x * draw_w * 4.0f;
                }
            } else {
                w = entry->row_width;
                draw_w = entry->width;
                tile_draw_w = args->scale_x * draw_w * 4.0f;
            }
            if (args->flags & SPRITE_FLAG_MIRROR_X) {
                left -= (s32)tile_draw_w;
            }
            right = left + tile_draw_w;
            if (entry->flags & SPRITE_ENTRY_FLAG_TILED) {
                tex = (u8 *)pixels + tiles[tile++];
            }

            if (entry->fmt == SPRITE_FMT_4_BIT) {
                if (!(entry->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
                    gDPLoadTextureBlock(gfx++, tex, G_IM_FMT_CI, (u16)(w >> 1), h);
                    gDPSetTile(gfx++, G_IM_FMT_CI, G_IM_SIZ_4b, w >> 4, 0, G_TX_RENDERTILE, G_TX_CLAMP, 7);
                    gDPSetTileSize(gfx++, w << 2, h << 2);
                } else {
                    gDPLoadTextureBlock(gfx++, tex, G_IM_FMT_I, (u16)(w >> 1), h);
                    gDPSetTile(gfx++, G_IM_FMT_I, G_IM_SIZ_4b, w >> 4, 0, G_TX_RENDERTILE, G_TX_CLAMP, 7);
                    gDPSetTileSize(gfx++, w << 2, h << 2);
                }
            } else {
                if (!(entry->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
                    gDPLoadTextureBlock(gfx++, tex, G_IM_FMT_CI, w, h);
                } else {
                    gDPLoadTextureBlock(gfx++, tex, G_IM_FMT_I, w, h);
                }
            }

            // Every tile is stored upside down: t starts at its last row and goes back.
            s = 0;
            t = (h - 1) << 5;
            ds = dsdx;
            dt = -dtdy;
            if (args->flags & SPRITE_FLAG_MIRROR_X) {
                ds = -ds;
                s = (draw_w - 1) << 5;
            }
            if (args->flags & SPRITE_FLAG_MIRROR_Y) {
                dt = -dt;
                t = 0;
            }

            if (s_sprite_screen_part != args->screen_part) {
                s_sprite_screen_part = args->screen_part;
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
            gSPScisTextureRectangle(gfx++, left, y, right, bottom, s, t, ds, dt);
            cols_left -= w;
            if (!(args->flags & SPRITE_FLAG_MIRROR_X)) {
                left += (s32)tile_draw_w;
            }
        }
        rows_left -= h;
        if (!(args->flags & SPRITE_FLAG_MIRROR_Y)) {
            y += (s32)tile_draw_h;
        }
    }
    g_gfx_head = gfx;
}

// Draws sprite id of a bank at once, for RR_spriteRenderQueue: looks up its pixels and palette and calls
// RR_spriteRender. In a streamed bank they are in the sprite's slot, whose age goes back to 0; one that isn't loaded
// yet is left out for this frame.
void RR_spriteDrawNow(SpriteBank *bank, u16 id, SpriteArgs *args) {
    SpriteEntry *entry;
    void *pixels;
    void *palette;

    entry = (SpriteEntry *)((u8 *)bank + bank->entries);
    entry += id;

    if (bank->streamed) {
        if (!(bank->slots[entry->slot].flags & SPRITE_SLOT_FLAG_LOADED)) {
            return;
        }
        pixels = bank->slots[entry->slot].pixels;
        palette = bank->slots[entry->slot].palette;
        bank->slots[entry->slot].age = 0;
    } else {
        palette = (u8 *)bank + bank->palettes;
        pixels = bank->data + entry->offset;
        palette = bank->data + ((u32 *)palette)[entry->palette];
    }
    RR_spriteRender(bank, pixels, palette, entry, args);
}

// Makes sure that a sprite of a streamed bank gets loaded; does nothing for whole banks. Sets its age to 0. If it is
// neither loaded nor on its way, allocates memory for the pixels and the palette (32 bytes for 4-bit ones, else 512),
// asks the loader for both and adds the sprite to s_sprite_loads. The loader sets SPRITE_SLOT_FLAG_LOADED when the
// pixels are there.
void RR_spriteStreamIn(SpriteBank *bank, u16 id, u16 flags) {
    SpriteEntry *entry;
    u32 size;
    s32 palette_size;
    s32 priority;
    SpriteLoad *load;

    if (bank->streamed) {
        entry = (SpriteEntry *)((u8 *)bank + bank->entries);
        entry += id;
        bank->slots[entry->slot].age = 0;
        if (bank->slots[entry->slot].flags & (SPRITE_SLOT_FLAG_LOADED | SPRITE_SLOT_FLAG_LOADING)) {
            return;
        }
        bank->slots[entry->slot].flags = SPRITE_SLOT_FLAG_LOADING;
        size = entry->row_width * entry->height;
        palette_size = 0x200;
        if (entry->fmt == SPRITE_FMT_4_BIT) {
            size >>= 1;
            palette_size = 0x20;
        }
        bank->slots[entry->slot].pixels = RR_heapAlloc(HEAP_GENERAL, size);
        if (!(entry->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
            bank->slots[entry->slot].palette = RR_heapAlloc(HEAP_GENERAL, palette_size);
        } else {
            bank->slots[entry->slot].palette = NULL;
        }
        priority = 1;
        if (flags & SPRITE_FLAG_LOAD_PRIORITY) {
            priority = 4;
        }
        if (!(entry->flags & SPRITE_ENTRY_FLAG_NO_PALETTE)) {
            u32 *palettes = (u32 *)((u8 *)bank + bank->palettes);

            RR_loadRomNotify(bank->slots[entry->slot].palette, palette_size, bank->rom + palettes[entry->palette],
                             NULL, 0, priority);
        }
        RR_loadRomNotify(bank->slots[entry->slot].pixels, size, bank->rom + entry->offset,
                         &bank->slots[entry->slot].flags, SPRITE_SLOT_FLAG_LOADED, priority);
        load = RR_heapAlloc(HEAP_GENERAL, sizeof(SpriteLoad));
        if (s_sprite_loads != NULL) {
            load->next = s_sprite_loads;
        } else {
            load->next = NULL;
        }
        load->bank = bank;
        load->slot = entry->slot;
        s_sprite_loads = load;
    }
}

// Queues sprite id for this frame; it is drawn at the end by RR_spriteRenderQueue, over the scene. Copies the arguments
// to the next free entry and starts loading the sprite if its bank is streamed. When the queue is full
// (SPRITE_QUEUE_SIZE) the sprite is dropped. The arguments: in sprite.h.
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 offset_x, s16 offset_y, f32 scale_x,
                   f32 scale_y, f32 alpha, f32 red, f32 green, f32 blue, f32 red2, f32 green2,
                   f32 blue2, u16 flags, u16 screen_part) {
    SpriteQueued *queued;

    if (s_sprite_counts[g_gfx_buffer] < SPRITE_QUEUE_SIZE) {
        queued = &s_sprite_queue[g_gfx_buffer][s_sprite_counts[g_gfx_buffer]++];
        queued->bank = bank;
        queued->id = id;
        queued->flags = flags;
        queued->x = x;
        queued->y = y;
        queued->z = z;
        queued->offset_x = offset_x;
        queued->offset_y = offset_y;
        queued->colors[ALPHA] = alpha;
        queued->colors[RED] = red;
        queued->colors[GREEN] = green;
        queued->colors[BLUE] = blue;
        queued->colors[RED_2] = red2;
        queued->colors[GREEN_2] = green2;
        queued->colors[BLUE_2] = blue2;
        queued->scale_x = scale_x;
        queued->scale_y = scale_y;
        queued->screen_part = screen_part;
        if (bank->streamed) {
            RR_spriteStreamIn(bank, id, flags);
        }
    }
}

// Queues a sprite for this frame, as RR_spriteDraw, with the arguments in a SpriteArgs. The only way to pass a picture
// that is not in a bank (SPRITE_FLAG_OWN_PIXELS).
// UNUSED: nothing calls it.
void RR_spriteDrawArgs(SpriteBank *bank, u16 id, SpriteArgs *args) {
    SpriteQueued *queued;

    if (s_sprite_counts[g_gfx_buffer] < SPRITE_QUEUE_SIZE) {
        queued = &s_sprite_queue[g_gfx_buffer][s_sprite_counts[g_gfx_buffer]++];
        queued->bank = bank;
        queued->id = id;
        queued->flags = args->flags;
        queued->x = args->x;
        queued->y = args->y;
        queued->z = args->z;
        queued->offset_x = 0;
        queued->offset_y = 0;
        queued->colors[ALPHA] = args->colors[ALPHA];
        queued->colors[RED] = args->colors[RED];
        queued->colors[GREEN] = args->colors[GREEN];
        queued->colors[BLUE] = args->colors[BLUE];
        queued->colors[RED_2] = args->colors[RED_2];
        queued->colors[GREEN_2] = args->colors[GREEN_2];
        queued->colors[BLUE_2] = args->colors[BLUE_2];
        queued->pixels = args->pixels;
        queued->palette = args->palette;
        queued->entry = args->entry;
        queued->scale_x = args->scale_x;
        queued->scale_y = args->scale_y;
        queued->screen_part = args->screen_part;
        if (bank->streamed) {
            RR_spriteStreamIn(bank, id, args->flags);
        }
    }
}

// Forgets the list of streamed sprites, without freeing anything: at the start of the game, when there are none.
void RR_spriteLoadsReset(void) {
    s_sprite_loads = NULL;
}

// Loads a sprite bank from the ROM and returns it: the header [start, end), and its pixels and palettes [data,
// data_end) too, unless streamed. Then they are loaded sprite by sprite on first use, and it gets an array of empty
// slots for them. Also empties the queues of both frame buffers.
SpriteBank *RR_spriteBankLoad(u32 start, u32 end, u32 data, u32 data_end, u16 streamed) {
    SpriteBank *bank;
    SpriteBank *new_bank;
    u16 i;

    RR_loadAlloc(&bank, HEAP_GENERAL, end - start, start);
    if (streamed) {
        new_bank = bank;
        new_bank->rom = data;
        new_bank->streamed = 1;
        bank->slots = RR_heapAlloc(HEAP_GENERAL, new_bank->slot_count * sizeof(SpriteSlot));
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

// Returns the ROM address of sprite id's pixels: the bank's data plus the offset in its entry.
// UNUSED: nothing calls it.
u32 RR_spritePixelsRom(SpriteBank *bank, u16 id) {
    SpriteEntry *entry = (SpriteEntry *)((u8 *)bank + bank->entries) + id;

    return bank->rom + entry->offset;
}

// Returns the ROM address of sprite id's palette: the bank's data plus the offset that the palette table has for it.
// UNUSED: nothing calls it.
u32 RR_spritePaletteRom(SpriteBank *bank, u16 id) {
    SpriteEntry *entry = (SpriteEntry *)((u8 *)bank + bank->entries) + id;
    u32 *palettes = (u32 *)((u8 *)bank + bank->palettes);

    return bank->rom + palettes[entry->palette];
}

// Returns sprite id's entry in the bank's table.
// UNUSED: nothing calls it.
SpriteEntry *RR_spriteEntry(SpriteBank *bank, u16 id) {
    SpriteEntry *entry = (SpriteEntry *)((u8 *)bank + bank->entries);

    entry += id;
    return entry;
}

// Draws the sprites queued for this frame and empties the queue. A SPRITE_FLAG_WORLD_POS one has a place in the scene:
// it is projected with the matrix of the view that screen_part belongs to, left out when it is behind the camera, too
// far or off the screen, and with SPRITE_FLAG_SHRINK made smaller with the distance. The others are in screen
// coordinates already. After that it frees the streamed sprites that haven't been drawn for SPRITE_MAX_AGE frames.
void RR_spriteRenderQueue(void) {
    u16 i;
    s32 view;
    SpriteQueued *queued;
    SpriteArgs args;
    SpriteLoad *load;
    SpriteLoad *prev;
    SpriteLoad *next;
    SpriteSlot *slot;
    f32 x, y, z;

    s_sprite_state_set = 0;
    s_sprite_render_mode = SPRITE_RENDER_NONE;
    s_sprite_combine_mode = SPRITE_COMBINE_NONE;
    s_sprite_zbuffer = -1;
    s_sprite_screen_part = SCREEN_PART_ALL;
    gDPSetScissor(g_gfx_head++, 0, 0, g_screen_width, g_screen_height);
    RR_spriteLoadViewport();
    s_sprite_mtx_ready[0] = s_sprite_mtx_ready[1] = s_sprite_mtx_ready[2] = s_sprite_mtx_ready[3] = 0;

    for (i = 0; i < s_sprite_counts[g_gfx_buffer]; i++) {
        // The view it is in, and that view's matrix.
        queued = &s_sprite_queue[g_gfx_buffer][i];
        if (queued->screen_part < SCREEN_PART_BOTTOM || queued->screen_part == SCREEN_PART_TOP_LEFT) {
            view = 0;
            if (!s_sprite_mtx_ready[0]) {
                RR_spriteViewMatrix(0, VIEW_BASIS_FAR);
                s_sprite_mtx_ready[0] = 1;
            }
        } else if (queued->screen_part == SCREEN_PART_BOTTOM || queued->screen_part == SCREEN_PART_TOP_RIGHT) {
            view = 1;
            if (!s_sprite_mtx_ready[1]) {
                RR_spriteViewMatrix(1, VIEW_BASIS_FAR);
                s_sprite_mtx_ready[1] = 1;
            }
        } else if (queued->screen_part == SCREEN_PART_BOTTOM_LEFT) {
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

        if (queued->flags & SPRITE_FLAG_WORLD_POS) {
            // Project it; leave out what is behind the camera, too far away or outside the screen.
            f32 w, sx, sy, sz;

            x = queued->x;
            y = queued->y;
            z = queued->z;
            w = s_sprite_view_mtxs[view][0][3] * x + s_sprite_view_mtxs[view][1][3] * y +
                s_sprite_view_mtxs[view][2][3] * z + s_sprite_view_mtxs[view][3][3];
            if (w <= 0.0f) {
                continue;
            }
            w = 1.0f / w;
            sz = (s_sprite_view_mtxs[view][0][2] * x + s_sprite_view_mtxs[view][1][2] * y +
                  s_sprite_view_mtxs[view][2][2] * z + s_sprite_view_mtxs[view][3][2]) * w;
            if (sz <= 0.0f) {
                continue;
            }
            if (sz > 1.0f) {
                continue;
            }
            sx = (s_sprite_view_mtxs[view][0][0] * x + s_sprite_view_mtxs[view][1][0] * y +
                  s_sprite_view_mtxs[view][2][0] * z + s_sprite_view_mtxs[view][3][0]) * w;
            sy = (s_sprite_view_mtxs[view][0][1] * x + s_sprite_view_mtxs[view][1][1] * y +
                  s_sprite_view_mtxs[view][2][1] * z + s_sprite_view_mtxs[view][3][1]) * w;
            switch (queued->screen_part) {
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
            if (queued->flags & SPRITE_FLAG_SHRINK) {
                f32 shrink = 1.0f - sz * s_sprite_shrink_rate;

                if (shrink < 0.001f) {
                    continue;
                }
                queued->scale_x *= shrink;
                queued->scale_y *= shrink;
            }
        } else {
            x = queued->x;
            y = queued->y;
            if (queued->flags & SPRITE_FLAG_FARTHEST) {
                z = 32767.0f;
            } else {
                z = queued->z / RR_viewGetFarScaled(VIEW_BASIS_TRACK) * 32767.0f;
            }
        }

        args.x = x + queued->offset_x;
        args.y = y + queued->offset_y;
        args.z = z;
        args.scale_x = queued->scale_x;
        args.scale_y = queued->scale_y;
        args.colors[ALPHA] = queued->colors[ALPHA];
        args.colors[RED] = queued->colors[RED];
        args.colors[GREEN] = queued->colors[GREEN];
        args.colors[BLUE] = queued->colors[BLUE];
        args.colors[RED_2] = queued->colors[RED_2];
        args.colors[GREEN_2] = queued->colors[GREEN_2];
        args.colors[BLUE_2] = queued->colors[BLUE_2];
        args.flags = queued->flags;
        args.screen_part = queued->screen_part;
        if (args.flags & SPRITE_FLAG_OWN_PIXELS) {
            RR_spriteRender(queued->bank, queued->pixels, queued->palette, queued->entry, &args);
        } else {
            RR_spriteDrawNow(queued->bank, queued->id, &args);
        }
    }
    s_sprite_counts[g_gfx_buffer] = 0;

    // Free the streamed sprites that nobody draws any more.
    prev = NULL;
    for (load = s_sprite_loads; load != NULL; load = next) {
        slot = &load->bank->slots[load->slot];
        next = load->next;
        slot->age++;
        if (slot->age >= SPRITE_MAX_AGE && (slot->flags & SPRITE_SLOT_FLAG_LOADED)) {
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
