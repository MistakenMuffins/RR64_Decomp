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
// The same without a texture. The corners are in quarter pixels.
#define gSPScisRect(pkt, xl, yl, xh, yh)                                                         \
    {                                                                                            \
        gCmd(pkt, 0xE4000000 | SHIFTL(MAX((s16)(xh), 0), 12, 12) | SHIFTL(MAX((s16)(yh), 0), 0, 12), \
             SHIFTL(0, 24, 3) | SHIFTL(MAX((s16)(xl), 0), 12, 12) | SHIFTL(MAX((s16)(yl), 0), 0, 12)); \
        gCmd(pkt, 0xE1000000, 0);                                                                \
        gCmd(pkt, 0xF1000000, 0);                                                                \
    }
#define gSPPerspNormalize(pkt, s) gCmd(pkt, 0xDB0E0000, s)

// ---- Render state, with the names of libultra's gbi.h. gDP and gSP macros write to a display list, gsDP and gsSP ones are
// entries of a static one.
#define gsCmd(a, b) {a, b}

#define gDPSetCycleType(pkt, mode) gCmd(pkt, 0xE3000A01, mode)
#define gDPSetTexturePersp(pkt, mode) gCmd(pkt, 0xE3000C00, mode)
#define gDPSetTextureDetail(pkt, mode) gCmd(pkt, 0xE3000D01, mode)
#define gDPSetTextureLOD(pkt, mode) gCmd(pkt, 0xE3000F00, mode)
#define gDPSetTextureLUT(pkt, mode) gCmd(pkt, 0xE3001001, mode)
#define gDPSetTextureFilter(pkt, mode) gCmd(pkt, 0xE3001201, mode)
#define gDPSetTextureConvert(pkt, mode) gCmd(pkt, 0xE3001402, mode)
#define gDPSetCombineKey(pkt, mode) gCmd(pkt, 0xE3001700, mode)
#define gDPSetColorDither(pkt, mode) gCmd(pkt, 0xE3001801, mode)
#define gDPSetAlphaCompare(pkt, mode) gCmd(pkt, 0xE2001E01, mode)
#define gDPSetDepthSource(pkt, mode) gCmd(pkt, 0xE2001D00, mode)
#define gsDPSetCycleType(mode) gsCmd(0xE3000A01, mode)
#define gsDPSetTexturePersp(mode) gsCmd(0xE3000C00, mode)
#define gsDPSetTextureDetail(mode) gsCmd(0xE3000D01, mode)
#define gsDPSetTextureLOD(mode) gsCmd(0xE3000F00, mode)
#define gsDPSetTextureLUT(mode) gsCmd(0xE3001001, mode)
#define gsDPSetTextureFilter(mode) gsCmd(0xE3001201, mode)
#define gsDPSetTextureConvert(mode) gsCmd(0xE3001402, mode)
#define gsDPSetCombineKey(mode) gsCmd(0xE3001700, mode)
#define gsDPSetColorDither(mode) gsCmd(0xE3001801, mode)
#define gsDPSetAlphaCompare(mode) gsCmd(0xE2001E01, mode)
#define gsDPSetDepthSource(mode) gsCmd(0xE2001D00, mode)
#define gsDPPipelineMode(mode) gsCmd(0xE3000800, mode)
#define gsDPPipeSync() gsCmd(0xE7000000, 0)
#define gsSPTexture(s, t, on) gsCmd(0xD7000000 | (on), SHIFTL(s, 16, 16) | SHIFTL(t, 0, 16))
#define gsSPClipRatio(n)                                                                         \
    gsCmd(0xDB040004, n), gsCmd(0xDB04000C, n), gsCmd(0xDB040014, 0x10000 - (n)), gsCmd(0xDB04001C, 0x10000 - (n))
#define gsSPEndDisplayList() gsCmd(0xDF000000, 0)

#define G_CYC_1CYCLE 0
#define G_CYC_2CYCLE 0x100000
#define G_CYC_FILL 0x300000
#define G_PM_NPRIMITIVE 0
#define G_TP_NONE 0
#define G_TP_PERSP 0x80000
#define G_TD_CLAMP 0
#define G_TL_TILE 0
#define G_TT_NONE 0
#define G_TT_RGBA16 0x8000
#define G_TF_BILERP 0x2000
#define G_TC_FILT 0xC00
#define G_CK_NONE 0
#define G_CD_MAGICSQ 0
#define G_CD_DISABLE 0xC0
#define G_AC_NONE 0
#define G_AC_THRESHOLD 1            // pixels with less alpha than the blend colour are left out
#define G_ZS_PIXEL 0
#define G_ZS_PRIM 4                 // the depth of gDPSetPrimDepth

// Render modes: how a pixel is blended with the picture. One for each of the two cycles.
#define gDPSetRenderMode(pkt, c1, c2) gCmd(pkt, 0xE200001C, (c1) | (c2))
#define gsDPSetRenderMode(c1, c2) gsCmd(0xE200001C, (c1) | (c2))
#define G_RM_OPA_SURF 0x0C084000            // AA: smooth edges, ZB: with the depth buffer, OPA: opaque,
#define G_RM_OPA_SURF2 0x03024000           // XLU: see-through, TEX_EDGE: opaque with holes
#define G_RM_ZB_OPA_SURF 0x00442230
#define G_RM_ZB_OPA_SURF2 0x00112230
#define G_RM_AA_ZB_OPA_SURF2 0x00112078
#define G_RM_AA_ZB_TEX_EDGE 0x00443078
#define G_RM_AA_ZB_TEX_EDGE2 0x00113078
#define G_RM_AA_TEX_EDGE 0x00443048
#define G_RM_AA_TEX_EDGE2 0x00113048
#define G_RM_XLU_SURF 0x00404240
#define G_RM_XLU_SURF2 0x00104240
#define G_RM_AA_XLU_SURF 0x004041C8
#define G_RM_AA_XLU_SURF2 0x001041C8
#define G_RM_ZB_XLU_SURF2 0x00104A50
#define G_RM_AA_ZB_XLU_SURF 0x004049D8
#define G_RM_AA_ZB_XLU_SURF2 0x001049D8
#define G_RM_FOG_SHADE_A 0xC8000000         // first cycle: mixes in the fog
#define RM_HIDDEN2 0x00107858               // the game's own, with CC_NOTHING

// The colour combiner: (a - b) * c + d for the colour, then for the alpha, in each of the two cycles.
#define G_CCMUX_COMBINED 0
#define G_CCMUX_TEXEL0 1
#define G_CCMUX_PRIMITIVE 3
#define G_CCMUX_SHADE 4
#define G_CCMUX_ENVIRONMENT 5
#define G_CCMUX_0 31
#define G_ACMUX_COMBINED 0
#define G_ACMUX_TEXEL0 1
#define G_ACMUX_PRIMITIVE 3
#define G_ACMUX_SHADE 4
#define G_ACMUX_ENVIRONMENT 5
#define G_ACMUX_0 7
#define COMBINE_W0(a0, c0, Aa0, Ac0, a1, c1)                                                      \
    (0xFC000000 | SHIFTL(G_CCMUX_##a0, 20, 4) | SHIFTL(G_CCMUX_##c0, 15, 5) | SHIFTL(G_ACMUX_##Aa0, 12, 3) | \
     SHIFTL(G_ACMUX_##Ac0, 9, 3) | SHIFTL(G_CCMUX_##a1, 5, 4) | SHIFTL(G_CCMUX_##c1, 0, 5))
#define COMBINE_W1(b0, d0, Ab0, Ad0, b1, Aa1, Ac1, d1, Ab1, Ad1)                                  \
    (SHIFTL(G_CCMUX_##b0, 28, 4) | SHIFTL(G_CCMUX_##d0, 15, 3) | SHIFTL(G_ACMUX_##Ab0, 12, 3) |   \
     SHIFTL(G_ACMUX_##Ad0, 9, 3) | SHIFTL(G_CCMUX_##b1, 24, 4) | SHIFTL(G_ACMUX_##Aa1, 21, 3) |   \
     SHIFTL(G_ACMUX_##Ac1, 18, 3) | SHIFTL(G_CCMUX_##d1, 6, 3) | SHIFTL(G_ACMUX_##Ab1, 3, 3) |    \
     SHIFTL(G_ACMUX_##Ad1, 0, 3))
#define gDPSetCombineLERP(pkt, a0, b0, c0, d0, Aa0, Ab0, Ac0, Ad0, a1, b1, c1, d1, Aa1, Ab1, Ac1, Ad1) \
    gCmd(pkt, COMBINE_W0(a0, c0, Aa0, Ac0, a1, c1), COMBINE_W1(b0, d0, Ab0, Ad0, b1, Aa1, Ac1, d1, Ab1, Ad1))
#define gsDPSetCombineLERP(a0, b0, c0, d0, Aa0, Ab0, Ac0, Ad0, a1, b1, c1, d1, Aa1, Ab1, Ac1, Ad1)     \
    gsCmd(COMBINE_W0(a0, c0, Aa0, Ac0, a1, c1), COMBINE_W1(b0, d0, Ab0, Ad0, b1, Aa1, Ac1, d1, Ab1, Ad1))
#define gDPSetCombineMode(pkt, c1, c2) gDPSetCombineLERP(pkt, c1, c2)
#define gsDPSetCombineMode(c1, c2) gsDPSetCombineLERP(c1, c2)
#define G_CC_PASS2 0, 0, 0, COMBINED, 0, 0, 0, COMBINED         // second cycle: leaves the first one's result
#define G_CC_SHADE 0, 0, 0, SHADE, 0, 0, 0, SHADE
#define G_CC_PRIMITIVE 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE
#define G_CC_DECALRGBA 0, 0, 0, TEXEL0, 0, 0, 0, TEXEL0
#define G_CC_MODULATEIA_PRIM TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0
#define G_CC_MODULATEIDECALA_PRIM TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0
#define G_CC_BLENDPEDECALA PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, 0, 0, 0, TEXEL0
// The game's own.
#define CC_BLEND_FADE PRIMITIVE, ENVIRONMENT, TEXEL0, ENVIRONMENT, PRIMITIVE, 0, TEXEL0, 0 // the last one with alpha
#define CC_DECAL_FADE 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0  // the texture, with the primitive colour's alpha
#define CC_TEXT 0, 0, 0, PRIMITIVE, PRIMITIVE, 0, TEXEL0, 0     // one colour, the texture is the shape
#define CC_NOTHING ENVIRONMENT, 0, 0, 0, ENVIRONMENT, 0, 0, 0
#define CC_SHADOW 0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0           // black
#define CC_TEXTURE_SHADE TEXEL0, 0, SHADE, PRIMITIVE, 0, 0, 0, TEXEL0
#define CC_TEXTURE_ENV TEXEL0, 0, ENVIRONMENT, PRIMITIVE, TEXEL0, 0, ENVIRONMENT, PRIMITIVE

// Colours and depth.
#define G_SETENVCOLOR 0xFB000000
#define G_SETPRIMCOLOR 0xFA000000
#define gDPSetBlendColor(pkt, r, g, b, a) gDPSetColor(pkt, 0xF9, r, g, b, a)
#define gDPSetFogColor(pkt, r, g, b, a) gDPSetColor(pkt, 0xF8, r, g, b, a)
#define gDPSetFillColor(pkt, c) gCmd(pkt, 0xF7000000, ((c) << 16) | (c))    // a 16-bit colour, for two pixels
#define FILL_BLACK 0x0001
#define FILL_GREY 0x8421
#define FILL_BLUE 0x0035
#define FILL_DARK_BLUE 0x001B
#define FILL_RED 0xF801
#define FILL_DEPTH_FAR 0xFFFC               // clears the depth buffer
#define gDPSetPrimDepth(pkt, z, dz) gCmd(pkt, 0xEE000000, SHIFTL(z, 16, 16) | SHIFTL(dz, 0, 16))
#define gDPSetDepthImage(pkt, p) gCmd(pkt, 0xFE000000, (u32)(p) + 0x80000000)
#define gDPFullSync(pkt) gCmd(pkt, 0xE9000000, 0)

// The geometry mode.
#define G_ZBUFFER 0x1
#define gSPSetGeometryMode(pkt, bits) gCmd(pkt, 0xD9FFFFFF, bits)
#define gSPClearGeometryMode(pkt, bits) gCmd(pkt, 0xD9000000 | (~(bits) & 0xFFFFFF), 0)
#define gsSPClearGeometryMode(bits) gsCmd(0xD9000000 | (~(bits) & 0xFFFFFF), 0)

// Fog from min to max, 0 - 1000 of the depth range.
#define gSPFogPosition(pkt, min, max)                                                            \
    gCmd(pkt, 0xDB080000, SHIFTL((u32)(128000.0f / ((max) - (min))), 16, 16) |                   \
                              SHIFTL((u32)((500.0f - (min)) * 256.0f / ((max) - (min))), 0, 16))

// Matrices. MUL: times the one before, LOAD: instead of it, PUSH: keeps the old one for gSPPopMatrix.
#define G_MTX_MODELVIEW 0
#define G_MTX_PROJECTION 4
#define G_MTX_MUL 0
#define G_MTX_LOAD 2
#define G_MTX_NOPUSH 0
#define G_MTX_PUSH 1
#define gSPMatrixSeg(pkt, addr, p) gCmd(pkt, 0xDA380000 | ((p) ^ G_MTX_PUSH), addr)    // addr: from SEG_ADDR
#define gSPMatrix(pkt, m, p) gSPMatrixSeg(pkt, (u32)(m) + 0x80000000, p)

#endif
