#ifndef GFX_H
#define GFX_H

// Display-list commands (the shapes of libultra's gbi.h macros).
#include "common.h"

typedef struct Gfx {
    u32 w0, w1;
} Gfx;

typedef struct Mtx {
    s32 m[16];
} Mtx;

// An RSP viewport. The union is what the ROM shows (as in libultra): view.c and sprite.c
// add the array's offset last, which egcs only does for a member of an array element.
typedef struct Viewport {
    s16 vscale[4];
    s16 vtrans[4];
} Viewport;

typedef union Vp {
    Viewport vp;
    s64 force_align;
} Vp; // 0x10

typedef struct ViewportList {
    u8 pad0[0x100];
    Vp vp[4];               // one per view
    Gfx gfx[0];             // 0x140: the frame's display list
} ViewportList;

extern Gfx *g_gfx_head;     // next free command
extern ViewportList *g_frame_gfx;
extern Mtx g_view_proj_mtxs[][3][2];  // projection matrices: view, basis, buffer
extern Mtx g_view_look_mtxs[][3][2];  // view matrices
extern Mtx *g_mtx_pool[2];      // matrix pool per frame buffer

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define SHIFTL(v, s, w) (((u32)(v) & ((1 << (w)) - 1)) << (s))
#define gCmd(pkt, a, b)            \
    {                              \
        Gfx *_g = (Gfx *)(pkt);    \
        _g->w0 = (a);              \
        _g->w1 = (b);              \
    }
#define gDPSetScissor(pkt, ulx, uly, lrx, lry)                                               \
    gCmd(pkt, 0xED000000 | SHIFTL((s32)((ulx) * 4.0f), 12, 12) | SHIFTL((s32)((uly) * 4.0f), 0, 12), \
         SHIFTL((s32)((lrx) * 4.0f), 12, 12) | SHIFTL((s32)((lry) * 4.0f), 0, 12))
#define gDPSetColorImage(pkt, w, p) gCmd(pkt, 0xFF100000 | SHIFTL((w) - 1, 0, 12), (u32)(p) + 0x80000000)
#define gDPFillRectangle(pkt, ulx, uly, lrx, lry)                                  \
    gCmd(pkt, 0xF6000000 | SHIFTL(lrx, 14, 10) | SHIFTL(lry, 2, 10), SHIFTL(ulx, 14, 10) | SHIFTL(uly, 2, 10))
#define gSPViewport(pkt, v) gCmd(pkt, 0xDC080008, (u32)(v) + 0x80000000)
#define gDPSetColor(pkt, c, r, g, b, a)                                                          \
    gCmd(pkt, SHIFTL(c, 24, 8), SHIFTL(r, 24, 8) | SHIFTL(g, 16, 8) | SHIFTL(b, 8, 8) | SHIFTL(a, 0, 8))
#define gDPSetEnvColor(pkt, r, g, b, a) gDPSetColor(pkt, 0xFB, r, g, b, a)
#define gDPSetPrimColor(pkt, r, g, b, a) gDPSetColor(pkt, 0xFA, r, g, b, a)
#define gDPPipeSync(pkt) gCmd(pkt, 0xE7000000, 0)
#define gDPLoadSync(pkt) gCmd(pkt, 0xE6000000, 0)
#define gDPTileSync(pkt) gCmd(pkt, 0xE8000000, 0)
#define gDPSetTextureImage(pkt, fmt, siz, img)                                                   \
    gCmd(pkt, SHIFTL(0xFD, 24, 8) | SHIFTL(fmt, 21, 3) | SHIFTL(siz, 19, 2), (u32)(img))
#define gDPSetTile(pkt, fmt, siz, line, tmem, tile, cm, mask)                                    \
    gCmd(pkt,                                                                                    \
         SHIFTL(0xF5, 24, 8) | SHIFTL(fmt, 21, 3) | SHIFTL(siz, 19, 2) | SHIFTL(line, 9, 9) |    \
             SHIFTL(tmem, 0, 9),                                                                 \
         SHIFTL(tile, 24, 3) | SHIFTL(cm, 18, 2) | SHIFTL(mask, 14, 4) | SHIFTL(cm, 8, 2) |      \
             SHIFTL(mask, 4, 4))
#define gDPSetTileSize(pkt, lrs, lrt)                                                            \
    gCmd(pkt, SHIFTL(0xF2, 24, 8), SHIFTL(lrs, 12, 12) | SHIFTL(lrt, 0, 12))
#define TXL2WORDS(w) MAX(1, (w) * 1 / 8)
#define CALC_DXT(w) (((1 << 11) + TXL2WORDS(w) - 1) / TXL2WORDS(w))
#define gDPLoadBlock(pkt, lrs, dxt)                                                              \
    gCmd(pkt, SHIFTL(0xF3, 24, 8), SHIFTL(7, 24, 3) | SHIFTL(MIN(lrs, 2047), 12, 12) | SHIFTL(dxt, 0, 12))
#define gDPLoadTLUT(pkt, count, img)                                                             \
    {                                                                                            \
        gDPSetTextureImage(pkt, 0, 2, img);                                                      \
        gDPTileSync(pkt);                                                                        \
        gDPSetTile(pkt, 0, 0, 0, 0x100, 7, 0, 0);                                                \
        gDPLoadSync(pkt);                                                                        \
        gCmd(pkt, SHIFTL(0xF0, 24, 8), SHIFTL(7, 24, 3) | SHIFTL((count) - 1, 14, 10));          \
        gDPPipeSync(pkt);                                                                        \
    }
// 8-bit texels, clamped
#define gDPLoadTextureBlock(pkt, img, fmt, w, h)                                                 \
    {                                                                                            \
        gDPSetTextureImage(pkt, fmt, 2, img);                                                    \
        gDPSetTile(pkt, fmt, 2, 0, 0, 7, 2, 0);                                                  \
        gDPLoadSync(pkt);                                                                        \
        gDPLoadBlock(pkt, (((w) * (h) + 1) >> 1) - 1, CALC_DXT(w));                              \
        gDPPipeSync(pkt);                                                                        \
        gDPSetTile(pkt, fmt, 1, ((w) * 1 + 7) >> 3, 0, 0, 2, 0);                                 \
        gDPSetTileSize(pkt, ((w) - 1) << 2, ((h) - 1) << 2);                                     \
    }
// As gDPSetTile, with a mask per direction and wrapping.
#define gDPSetTileMask(pkt, fmt, siz, line, tmem, tile, maskt, masks)                            \
    gCmd(pkt,                                                                                    \
         SHIFTL(0xF5, 24, 8) | SHIFTL(fmt, 21, 3) | SHIFTL(siz, 19, 2) | SHIFTL(line, 9, 9) |    \
             SHIFTL(tmem, 0, 9),                                                                 \
         SHIFTL(tile, 24, 3) | SHIFTL(maskt, 14, 4) | SHIFTL(masks, 4, 4))
// A wrapping texture: w x h texels of siz, loaded as 16-bit words. lrs, words and line depend on siz.
#define gDPLoadTextureMask(pkt, img, fmt, siz, w, h, masks, maskt, lrs, words, line)             \
    {                                                                                            \
        gDPSetTextureImage(pkt, fmt, 2, img);                                                    \
        gDPSetTileMask(pkt, fmt, 2, 0, 0, 7, maskt, masks);                                      \
        gDPLoadSync(pkt);                                                                        \
        gDPLoadBlock(pkt, lrs, ((1 << 11) + MAX(1, words) - 1) / MAX(1, words));                 \
        gDPPipeSync(pkt);                                                                        \
        gDPSetTileMask(pkt, fmt, siz, line, 0, 0, maskt, masks);                                 \
        gDPSetTileSize(pkt, ((w) - 1) << 2, ((h) - 1) << 2);                                     \
    }
#define gDPLoadTextureMask16(pkt, img, fmt, w, h, masks, maskt)                                  \
    gDPLoadTextureMask(pkt, img, fmt, 2, w, h, masks, maskt, (w) * (h) - 1, (w) * 2 / 8, ((w) * 2 + 7) >> 3)
#define gDPLoadTextureMask8(pkt, img, fmt, w, h, masks, maskt)                                   \
    gDPLoadTextureMask(pkt, img, fmt, 1, w, h, masks, maskt, (((w) * (h) + 1) >> 1) - 1, (w) * 1 / 8, \
                       ((w) * 1 + 7) >> 3)
#define gDPLoadTextureMask4(pkt, img, fmt, w, h, masks, maskt)                                   \
    gDPLoadTextureMask(pkt, img, fmt, 0, w, h, masks, maskt, (((w) * (h) + 3) >> 2) - 1, (w) / 16, \
                       (((w) >> 1) + 7) >> 3)
#define gDPSetTextureLUT(pkt, type) gCmd(pkt, 0xE3001001, type)
#define gSPTexture(pkt, s, t, on) gCmd(pkt, 0xD7000000 | (on), SHIFTL(s, 16, 16) | SHIFTL(t, 0, 16))
#define SEG_ADDR(seg) ((seg) << 24)
#define gSPSegment(pkt, seg, base) gCmd(pkt, 0xDB060000 | SHIFTL((seg) * 4, 0, 16), (u32)(base))
#define gSPVertex(pkt, v, n, v0)                                                                 \
    gCmd(pkt, SHIFTL(0x01, 24, 8) | SHIFTL(n, 12, 8) | SHIFTL((v0) + (n), 1, 7), (u32)(v))
// Half a triangle command: the three vertex indices of a packed triangle, doubled.
#define TRI(cmd, t) ((cmd) | ((t) << 7 & 0x3E0000) | ((t) << 4 & 0x3E00) | ((t) << 1 & 0x3E))
#define gSPPopMatrix(pkt) gCmd(pkt, 0xD8380002, 0x40)
#define gSPDisplayList(pkt, dl) gCmd(pkt, 0xDE000000, (u32)(dl))
#define gSPEndDisplayList(pkt) gCmd(pkt, 0xDF000000, 0)
#define gSPScisTextureRectangle(pkt, xl, yl, xh, yh, s, t, dsdx, dtdy)                           \
    {                                                                                            \
        gCmd(pkt,                                                                                \
             SHIFTL(0xE4, 24, 8) | SHIFTL(MAX((s16)(xh), 0), 12, 12) |                           \
                 SHIFTL(MAX((s16)(yh), 0), 0, 12),                                               \
             SHIFTL(0, 24, 3) | SHIFTL(MAX((s16)(xl), 0), 12, 12) |                              \
                 SHIFTL(MAX((s16)(yl), 0), 0, 12));                                              \
        gCmd(pkt, SHIFTL(0xE1, 24, 8),                                                           \
             SHIFTL((s) - (((s16)(xl) < 0)                                                       \
                               ? (((s16)(dsdx) < 0) ? (MAX((((s16)(xl) * (s16)(dsdx)) >> 7), 0)) \
                                                    : (MIN((((s16)(xl) * (s16)(dsdx)) >> 7), 0))) \
                               : 0),                                                             \
                    16, 16) |                                                                    \
                 SHIFTL((t) - (((yl) < 0)                                                        \
                                   ? (((s16)(dtdy) < 0) ? (MAX((((s16)(yl) * (s16)(dtdy)) >> 7), 0)) \
                                                        : (MIN((((s16)(yl) * (s16)(dtdy)) >> 7), 0))) \
                                   : 0),                                                         \
                        0, 16));                                                                 \
        gCmd(pkt, SHIFTL(0xF1, 24, 8), SHIFTL(dsdx, 16, 16) | SHIFTL(dtdy, 0, 16));              \
    }
#define gSPPerspNormalize(pkt, s) gCmd(pkt, 0xDB0E0000, s)
#define gSPMatrix(pkt, m, p) gCmd(pkt, 0xDA380000 | (p), (u32)(m) + 0x80000000)

#endif
