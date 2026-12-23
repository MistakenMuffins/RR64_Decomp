// RR_rectFill (0x8002FBA0): best attempt, 106 of 237 instructions differ.
// The commands and the colour/rectangle maths are right. The ROM writes the display list with
// `g = g_gfx_head++` per command, but its compiler keeps g_gfx_head in a register across the
// stores through g (the known global-load limitation) and addresses every command from one
// base register. This version emulates that with a local p (reloaded before the combine and
// RDPHALF commands, where the ROM reloads it) and p + k addressing; the register choice still
// differs (ROM: base in $a0, %hi in $t8).
// (tools/reorder.py reaches 94 only by shuffling lines into wrong code.)

#include "common.h"

typedef struct {
    u32 w0;
    u32 w1;
} GfxCmd;

extern GfxCmd *g_gfx_head;
extern s32 D_800B1A20;
extern s32 D_8009DB2C;

#define SHIFTL(v, s, w) (((u32)(v) & ((1 << (w)) - 1)) << (s))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba) {
    GfxCmd *g;
    GfxCmd *p;

    D_800B1A20 = 0;
    D_8009DB2C = 0;
    p = g_gfx_head;
    g = p++;
    g_gfx_head = p;
    g->w0 = 0xE7000000;
    g->w1 = 0;
    g = p + 0;
    g_gfx_head = p + 1;
    g->w0 = 0xE3000A01;
    g->w1 = 0;
    g = p + 1;
    g_gfx_head = p + 2;
    g->w0 = 0xE3000C00;
    g->w1 = 0;
    g = p + 2;
    g_gfx_head = p + 3;
    g->w0 = 0xE3001001;
    g->w1 = 0;
    g = p + 3;
    g_gfx_head = p + 4;
    g->w0 = 0xE3000F00;
    g->w1 = 0;
    g = p + 4;
    g_gfx_head = p + 5;
    g->w0 = 0xE2001E01;
    g->w1 = 1;
    g = p + 5;
    g_gfx_head = p + 6;
    g->w0 = 0xE3001201;
    g->w1 = 0x2000;
    g = p + 6;
    g_gfx_head = p + 7;
    g->w0 = 0xE200001C;
    g->w1 = 0x504240;
    g = p + 7;
    g_gfx_head = p + 8;
    g->w0 = 0xE7000000;
    g->w1 = 0;
    g = p + 8;
    g_gfx_head = p + 9;
    g->w0 = 0xFA000000;
    g->w1 = SHIFTL((u32)(rgba[0] * 255.0f), 24, 8) | SHIFTL((u32)(rgba[1] * 255.0f), 16, 8) |
            SHIFTL((u32)(rgba[2] * 255.0f), 8, 8) | SHIFTL((u32)(rgba[3] * 255.0f), 0, 8);
    p = g_gfx_head;
    g = p++;
    g_gfx_head = p;
    g->w0 = 0xFCFFFFFF;
    g->w1 = 0xFFFDF6FB;
    g = p + 0;
    g_gfx_head = p + 1;
    g->w0 = 0xD7000000;
    g->w1 = 0x80008000;
    g = p + 1;
    g_gfx_head = p + 2;
    g->w0 = 0xE4000000 | SHIFTL(MAX((s16)((x + w) * 4.0f), 0), 12, 12) |
            SHIFTL(MAX((s16)((y + h) * 4.0f), 0), 0, 12);
    g->w1 = SHIFTL(MAX((s16)(x * 4.0f), 0), 12, 12) | SHIFTL(MAX((s16)(y * 4.0f), 0), 0, 12);
    p = g_gfx_head;
    g = p++;
    g_gfx_head = p;
    g->w0 = 0xE1000000;
    g->w1 = 0;
    g = p + 0;
    g_gfx_head = p + 1;
    g->w0 = 0xF1000000;
    g->w1 = 0;
}

