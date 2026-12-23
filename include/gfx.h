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
} ViewportList;

extern Gfx *g_gfx_head;     // next free command
extern ViewportList *D_8009CB90;
extern Mtx D_800B6568[][3][2];  // projection matrices: view, basis, buffer
extern Mtx D_800B6DE8[][3][2];  // view matrices
extern Mtx *D_800B6550[2];      // matrix pool per frame buffer

#define MAX(a, b) ((a) > (b) ? (a) : (b))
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
#define gSPPerspNormalize(pkt, s) gCmd(pkt, 0xDB0E0000, s)
#define gSPMatrix(pkt, m, p) gCmd(pkt, 0xDA380000 | (p), (u32)(m) + 0x80000000)

#endif
