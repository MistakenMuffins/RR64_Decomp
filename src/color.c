// Display-list colour setters (0x8001F700 - 0x8001F960): the env and prim colours, with a
// copy of the last values set kept in globals.
#include "common.h"

typedef struct {
    u32 w0;
    u32 w1;
} GfxCmd;

extern GfxCmd *g_gfx_head;
extern s16 g_env_r;
extern s16 g_env_g;
extern s16 g_env_b;
extern s16 g_prim_r;
extern s16 g_prim_g;
extern s16 g_prim_b;
extern s16 g_prim_a;

#define SHIFTL(v, s, w) (((u32)(v) & ((1 << (w)) - 1)) << (s))

void RR_envColorSet(u8 *c) {
    GfxCmd *g;

    g_env_r = c[0];
    g_env_g = c[1];
    g_env_b = c[2];
    g = g_gfx_head++;
    g->w0 = 0xFB000000;
    g->w1 = SHIFTL(c[0], 24, 8) | SHIFTL(c[1], 16, 8) | SHIFTL(c[2], 8, 8) | SHIFTL(255, 0, 8);
}

void RR_envColorWhite(void) {
    GfxCmd *g;

    g_env_r = 255;
    g_env_g = 255;
    g_env_b = 255;
    g = g_gfx_head++;
    g->w0 = 0xFB000000;
    g->w1 = 0xFFFFFFFF;
}

void RR_envColorBlack(void) {
    GfxCmd *g;

    g_env_r = 0;
    g_env_g = 0;
    g_env_b = 0;
    g = g_gfx_head++;
    g->w0 = 0xFB000000;
    g->w1 = 0x000000FF;
}

void RR_primColorClear(void) {
    GfxCmd *g;

    g_prim_r = 0;
    g_prim_g = 0;
    g_prim_b = 0;
    g_prim_a = 0;
    g = g_gfx_head++;
    g->w0 = 0xFA000000;
    g->w1 = 0;
}

void RR_primColorWhite(void) {
    GfxCmd *g;

    g_prim_r = 255;
    g_prim_g = 255;
    g_prim_b = 255;
    g_prim_a = 255;
    g = g_gfx_head++;
    g->w0 = 0xFA000000;
    g->w1 = 0xFFFFFFFF;
}

void RR_primColorSet(u8 *c) {
    GfxCmd *g;

    g_prim_r = c[0];
    g_prim_g = c[1];
    g_prim_b = c[2];
    g_prim_a = c[3];
    g = g_gfx_head++;
    g->w0 = 0xFA000000;
    g->w1 = SHIFTL(c[0], 24, 8) | SHIFTL(c[1], 16, 8) | SHIFTL(c[2], 8, 8) | SHIFTL(c[3], 0, 8);
}

void RR_primColorGrey(s32 v) {
    GfxCmd *g;

    g_prim_r = v;
    g_prim_g = v;
    g_prim_b = v;
    g_prim_a = 255;
    g = g_gfx_head++;
    g->w0 = 0xFA000000;
    g->w1 = SHIFTL(v, 24, 8) | SHIFTL(v, 16, 8) | SHIFTL(v, 8, 8) | SHIFTL(255, 0, 8);
}
