// Display-list colour setters (0x8001F700 - 0x8001F960): the env and prim colours, with a
// copy of the last values set kept in globals.
#include "common.h"
#include "gfx/color.h"
#include "gfx/video.h"

u16 g_geom_lighting = 0;                // geometry mode bit
static s16 s_unused_8009DCD2 = 0;

// The env and prim colours set last.
static s16 s_env_r = 255;
static s16 s_env_g = 255;
static s16 s_env_b = 255;
static s16 s_prim_r = 0;
static s16 s_prim_g = 0;
static s16 s_prim_b = 0;
static s16 s_prim_a = 0;

void RR_envColorSet(u8 *c) {
    Gfx *g;

    s_env_r = c[0];
    s_env_g = c[1];
    s_env_b = c[2];
    g = g_gfx_head++;
    g->w0 = G_SETENVCOLOR;
    g->w1 = SHIFTL(c[0], 24, 8) | SHIFTL(c[1], 16, 8) | SHIFTL(c[2], 8, 8) | SHIFTL(255, 0, 8);
}

void RR_envColorWhite(void) {
    Gfx *g;

    s_env_r = 255;
    s_env_g = 255;
    s_env_b = 255;
    g = g_gfx_head++;
    g->w0 = G_SETENVCOLOR;
    g->w1 = 0xFFFFFFFF;
}

void RR_envColorBlack(void) {
    Gfx *g;

    s_env_r = 0;
    s_env_g = 0;
    s_env_b = 0;
    g = g_gfx_head++;
    g->w0 = G_SETENVCOLOR;
    g->w1 = 0x000000FF;
}

void RR_primColorClear(void) {
    Gfx *g;

    s_prim_r = 0;
    s_prim_g = 0;
    s_prim_b = 0;
    s_prim_a = 0;
    g = g_gfx_head++;
    g->w0 = G_SETPRIMCOLOR;
    g->w1 = 0;
}

void RR_primColorWhite(void) {
    Gfx *g;

    s_prim_r = 255;
    s_prim_g = 255;
    s_prim_b = 255;
    s_prim_a = 255;
    g = g_gfx_head++;
    g->w0 = G_SETPRIMCOLOR;
    g->w1 = 0xFFFFFFFF;
}

void RR_primColorSet(u8 *c) {
    Gfx *g;

    s_prim_r = c[0];
    s_prim_g = c[1];
    s_prim_b = c[2];
    s_prim_a = c[3];
    g = g_gfx_head++;
    g->w0 = G_SETPRIMCOLOR;
    g->w1 = SHIFTL(c[0], 24, 8) | SHIFTL(c[1], 16, 8) | SHIFTL(c[2], 8, 8) | SHIFTL(c[3], 0, 8);
}

void RR_primColorGrey(s32 v) {
    Gfx *g;

    s_prim_r = v;
    s_prim_g = v;
    s_prim_b = v;
    s_prim_a = 255;
    g = g_gfx_head++;
    g->w0 = G_SETPRIMCOLOR;
    g->w1 = SHIFTL(v, 24, 8) | SHIFTL(v, 16, 8) | SHIFTL(v, 8, 8) | SHIFTL(255, 0, 8);
}
