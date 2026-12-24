// Display-list colour setters (0x8001F700 - 0x8001F960): the env and prim colours, with a
// copy of the last values set kept in globals. The env colour is the light on a model: its texture is multiplied by it.
// color: red, green, blue and, for the prim colour, alpha.
#include "common.h"
#include "gfx/color.h"
#include "gfx/video.h"

u16 g_geom_lighting = 0;                // 1: with G_LIGHTING, never set
static s16 s_unused_8009DCD2 = 0;

// The env and prim colours set last.
static s16 s_env_r = 255;
static s16 s_env_g = 255;
static s16 s_env_b = 255;
static s16 s_prim_r = 0;
static s16 s_prim_g = 0;
static s16 s_prim_b = 0;
static s16 s_prim_a = 0;

void RR_envColorSet(u8 *color) {
    Gfx *gfx;

    s_env_r = color[0];
    s_env_g = color[1];
    s_env_b = color[2];
    gfx = g_gfx_head++;
    gfx->w0 = G_SETENVCOLOR;
    gfx->w1 = SHIFTL(color[0], 24, 8) | SHIFTL(color[1], 16, 8) | SHIFTL(color[2], 8, 8) | SHIFTL(255, 0, 8);
}

void RR_envColorWhite(void) {
    Gfx *gfx;

    s_env_r = 255;
    s_env_g = 255;
    s_env_b = 255;
    gfx = g_gfx_head++;
    gfx->w0 = G_SETENVCOLOR;
    gfx->w1 = 0xFFFFFFFF;
}

void RR_envColorBlack(void) {
    Gfx *gfx;

    s_env_r = 0;
    s_env_g = 0;
    s_env_b = 0;
    gfx = g_gfx_head++;
    gfx->w0 = G_SETENVCOLOR;
    gfx->w1 = 0x000000FF;
}

void RR_primColorClear(void) {
    Gfx *gfx;

    s_prim_r = 0;
    s_prim_g = 0;
    s_prim_b = 0;
    s_prim_a = 0;
    gfx = g_gfx_head++;
    gfx->w0 = G_SETPRIMCOLOR;
    gfx->w1 = 0;
}

void RR_primColorWhite(void) {
    Gfx *gfx;

    s_prim_r = 255;
    s_prim_g = 255;
    s_prim_b = 255;
    s_prim_a = 255;
    gfx = g_gfx_head++;
    gfx->w0 = G_SETPRIMCOLOR;
    gfx->w1 = 0xFFFFFFFF;
}

void RR_primColorSet(u8 *color) {
    Gfx *gfx;

    s_prim_r = color[0];
    s_prim_g = color[1];
    s_prim_b = color[2];
    s_prim_a = color[3];
    gfx = g_gfx_head++;
    gfx->w0 = G_SETPRIMCOLOR;
    gfx->w1 = SHIFTL(color[0], 24, 8) | SHIFTL(color[1], 16, 8) | SHIFTL(color[2], 8, 8) | SHIFTL(color[3], 0, 8);
}

void RR_primColorGrey(s32 level) {
    Gfx *gfx;

    s_prim_r = level;
    s_prim_g = level;
    s_prim_b = level;
    s_prim_a = 255;
    gfx = g_gfx_head++;
    gfx->w0 = G_SETPRIMCOLOR;
    gfx->w1 = SHIFTL(level, 24, 8) | SHIFTL(level, 16, 8) | SHIFTL(level, 8, 8) | SHIFTL(255, 0, 8);
}
