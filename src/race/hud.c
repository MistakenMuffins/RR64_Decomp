// The in-race HUD (0x80030200 - 0x8003430C): RR_hudReset and the one big RR_raceHudRender.
// Repeated pieces are macros: DRAW_x(i) draws x for view i at the current (x, y).
#include "common.h"
#include "bike.h"
#include "gfx.h"
#include "race.h"
#include "sprite.h"
#include "text.h"

extern f32 s_hud_smooth[4];
extern Racer g_racers[];
extern s32 g_view_racer[];        // racer shown in each view
extern s32 g_split_screen;          // view layout
extern u16 g_paused;
extern u16 g_item_sprites[];
extern s32 g_screen_width;
extern s32 g_screen_height;
extern u32 g_frame_count;
extern SpriteBank *g_ui_sprites;

f32 RR_clampF(f32 x, f32 min, f32 max);
void RR_envColorWhite(void);
s32 sprintf(char *buf, const char *fmt, ...);
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void RR_speedometerDraw(f32 x, f32 y, f32 scale, f32 rpm, s32 speed, s32 gear);
void RR_eventMessageDraw(EventMessage *p);
s32 RR_racerArrow(s32 racer, f32 *r, f32 *g, f32 *b);

void RR_hudReset(void) {
    s_hud_smooth[0] = s_hud_smooth[1] = s_hud_smooth[2] = s_hud_smooth[3] = 0.0f;
}

// gSPScisTextureRectangle with s = t = dsdx = dtdy = 0
#define gRect(pkt, xl, yl, xh, yh)                                                                    \
    {                                                                                                 \
        gCmd(pkt, 0xE4000000 | SHIFTL(MAX((s16)(xh), 0), 12, 12) | SHIFTL(MAX((s16)(yh), 0), 0, 12),   \
             SHIFTL(0, 24, 3) | SHIFTL(MAX((s16)(xl), 0), 12, 12) | SHIFTL(MAX((s16)(yl), 0), 0, 12)); \
        gCmd(pkt, 0xE1000000, 0);                                                                     \
        gCmd(pkt, 0xF1000000, 0);                                                                     \
    }

#define VIEW_BIT(i) (1 << (i))
#define VIEWED(i) racers[views[i]]

#define SMOOTH_SPEED(i) s_hud_smooth[i] = s_hud_smooth[i] * 0.9f + VIEWED(i).bike->speedometer * 0.1f

#define DRAW_SPEED(i, x, y, scale)                                                                   \
    if (flags[i]) {                                                                                  \
        SMOOTH_SPEED(i);                                                                             \
        sprintf(buf, "%.3ld", (s32)(s_hud_smooth[i] * 2.237f));                                      \
        RR_textDrawEx(buf, sx * x, sy * y, 0, 255, 50, 255, 0, 0, 0, 128, FONT_MEDIUM, 1, 0, scale); \
    }

#define DRAW_PLACE(i)                                                                          \
    sprintf(buf, "%ld/%ld", VIEWED(i).info->place + 1, g_racer_count - g_race.cops);           \
    RR_textDrawEx(buf, x, y, 200, 150, 40, 200, 0, 0, 0, 0, FONT_LARGE, 0, 1, 1.0f)

#define DRAW_YELLOW() RR_textDrawEx(buf, x, y, 255, 150, 40, 200, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f)
#define DRAW_SCORE(i)                                                                          \
    sprintf(buf, "%ld Pts", VIEWED(i).info->score);                                            \
    DRAW_YELLOW()
#define DRAW_LAP(i)                                                                            \
    sprintf(buf, "Lap %ld", VIEWED(i).info->lap + 1);                                          \
    DRAW_YELLOW()

#define DRAW_GAP(v)                                                                             \
    if (v >= 0.0f) {                                                                            \
        RR_textDrawEx(buf, x, y, 255, 255, 255, 255, 0, 128, 0, 96, FONT_SMALL_2, 1, 1, 0.85f); \
    } else {                                                                                    \
        RR_textDrawEx(buf, x, y, 255, 255, 255, 255, 128, 0, 0, 96, FONT_SMALL_2, 1, 1, 0.85f); \
    }

#define DRAW_RED() RR_textDrawEx(buf, x, y, 255, 255, 255, 255, 128, 0, 0, 96, FONT_SMALL, 1, 1, 1.0f)

// One condition bar of a racer: f is how full it is, from red (0) to green (1).
#define DRAW_BAR(k, a, b)                                                                      \
    RR_clampF(f, 0.0f, 1.0f);                                                                  \
    x0 = (x - sx * 16.0f) * 4.0f;                                                              \
    y0 = (y a) * 4.0f;                                                                         \
    x1 = (x - (16.0f - f * 36.0f) * sx) * 4.0f;                                                \
    y1 = (y b) * 4.0f;                                                                         \
    g = f * k;                                                                                 \
    r = k - g;                                                                                 \
    gDPSetPrimColor(gfx++, r, g, 0, 255);                                                      \
    gRect(gfx++, x0, y0, x1, y1)

// The rider's bar above y, the bike's below it.
#define DRAW_BARS(n, a1, a2, b1, b2)                                                           \
    f = racers[n].rider->health / racers[n].rider->max_health;                                 \
    DRAW_BAR(200.0f, - sy * a1, - sy * a2);                                                    \
    f = racers[n].bike->health / racers[n].bike->max_health;                                   \
    DRAW_BAR(255.0f, + sy * b1, + sy * b2)

#define BARS_BEGIN()                                                                           \
    gCmd(gfx++, 0xE7000000, 0);                                                                \
    gCmd(gfx++, 0xE3000A01, 0);                                                                \
    gCmd(gfx++, 0xFCFFFFFF, 0xFFFDF6FB);                                                       \
    gCmd(gfx++, 0xD7000000, 0x80008000);                                                       \
    gCmd(gfx++, 0xE200001C, 0x00552230);                                                       \
    gCmd(gfx++, 0xE2001D00, 4);                                                                \
    gCmd(gfx++, 0xEE000000, 0x01000000)

#define DRAW_WEAPON(w)                                                                         \
    RR_spriteDraw(g_ui_sprites, w + UI_SPRITE_WEAPON_BASE, x + sx * 32.0f, y, 0.0f, 0, 0,      \
                  sx, sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0x400)
#define DRAW_WEAPON_COUNT(i, w)                                                                         \
    if (VIEWED(i).rider->bike->weapon_count[w] >= 2) {                                                  \
        sprintf(buf, "%d", VIEWED(i).rider->bike->weapon_count[w]);                                     \
        RR_textDrawEx(buf, x + sx * 32.0f, y, 255, 255, 255, 255, 0, 0, 0, 0, FONT_MEDIUM, 0, 0, 0.5f); \
    }
#define DRAW_BAR_FRAME()                                                                                         \
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_HUD_BAR_FRAME, x, y, 0.0f, 0, 0, sx, sy, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, \
                  1.0f, 1.0f, 0, SCREEN_PART_ALL)
#define DRAW_ITEM(i)                                                                                      \
    if (VIEWED(i).rider->power_up && (VIEWED(i).rider->power_up_time > 5.0f || g_frame_count % 10 < 5)) { \
        RR_spriteDraw(g_ui_sprites, g_item_sprites[VIEWED(i).rider->power_up], x + sx * 32.0f, y,         \
                      0.0f, 0, 0, sx * 0.5f, sy * 0.5f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f,               \
                      0.0f, 0, SCREEN_PART_ALL);                                                          \
    }

#define DRAW_STATUS(i)                                                                         \
    if (VIEWED(i).info->busted || VIEWED(i).info->wrecked) {                                   \
        sprintf(buf, "Wrecked");                                                               \
        DRAW_RED();                                                                            \
        done |= VIEW_BIT(i);                                                                        \
    } else if (VIEWED(i).bike->water_depth > 0.15f) {                                          \
        sprintf(buf, "Glub glub");                                                             \
        DRAW_RED();                                                                            \
        done |= VIEW_BIT(i);                                                                        \
    } else if (g_race.is_circuit == 0 &&                                                       \
               pos[g_race.leader].dist - pos[VIEWED(i).info->order].dist >       \
                   400.0f && flags[i]) {                                                       \
        sprintf(buf, "Catch up!");                                                             \
        DRAW_RED();                                                                            \
        done |= VIEW_BIT(i);                                                                        \
    }

#define DRAW_POPUP(i, y, scale)                                                                                    \
    if (!(done & VIEW_BIT(i)) && flags[i]) {                                                                       \
        s32 id = RR_racerArrow(i, &r, &g, &b);                                                                     \
        if (id) {                                                                                                  \
            RR_spriteDraw(g_ui_sprites, id + UI_SPRITE_HUD_BAR_FRAME, sx * 160.0f, sy * y, 0.0f, 0, 0, sx * scale, \
                          sy * scale, r, g, b, 1.0f, 1.0f, 1.0f, 1.0f, 0, SCREEN_PART_ALL);                        \
            done |= VIEW_BIT(i);                                                                                   \
        }                                                                                                          \
    }

#define DRAW_FINISH(i, yy)                                                                       \
    {                                                                                            \
        f32 left = g_race.finish_dist - pos[VIEWED(i).info->order].dist;                         \
        if (!(done & VIEW_BIT(i)) && left < 750.0f && left > 0.0f && flags[i]) {                 \
            x = sx * 155.0f;                                                                     \
            y = sy * yy;                                                                         \
            sprintf(buf, "%.1f", left);                                                          \
            RR_textDrawEx(buf, x, y, 255, 128, 0, 255, 32, 32, 32, 128, FONT_SMALL, 1, 1, 1.0f); \
            done |= VIEW_BIT(i);                                                                 \
        }                                                                                        \
    }

// Draws the race HUD; parts picks what (HUD_PART_ bits).
void RR_raceHudRender(s32 parts) {
    char buf[32];
    u16 flags[4];
    f32 r;
    f32 g;
    f32 b;
    f32 sx;
    f32 sy;
    f32 x;
    f32 y;
    f32 f;
    f32 x0;
    f32 y0;
    f32 x1;
    f32 y1;
    Gfx *gfx;
    Racer *racers = g_racers;
    TrackPos *pos = g_race_order;
    s32 *views = g_view_racer;
    s32 done = 0;
    s32 i;

    if (g_paused) {
        return;
    }
    flags[0] = flags[1] = flags[2] = flags[3] = 1;
    for (i = 0; i < 4; i++) {
        if (VIEWED(i).info) {
            if (VIEWED(i).info->finished) {
                flags[i] = 0;
            } else if (VIEWED(i).info->wrecked) {
                flags[i] = 0;
            }
        }
    }
    sx = g_screen_width / 320.0f;
    sy = g_screen_height / 240.0f;
    RR_envColorWhite();
    gDPSetScissor(g_gfx_head++, 0, 0, g_screen_width, g_screen_height);
    if (parts & HUD_PART_SPEED) {
        gCmd(g_gfx_head++, 0xE7000000, 0);
        gCmd(g_gfx_head++, 0xE3000A01, 0x00100000);
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            SMOOTH_SPEED(0);
            if (flags[0]) {
                RR_speedometerDraw(sx * 260.0f, sy * 190.0f, 1.5f,
                              VIEWED(0).bike->avg_rpm / VIEWED(0).bike->params.max_rpm,
                              s_hud_smooth[0] * 2.237f, VIEWED(0).bike->gear);
            }
        } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
            DRAW_SPEED(0, 250.0f, 90.0f, 1.0f)
            DRAW_SPEED(1, 250.0f, 200.0f, 1.0f)
        } else {
            DRAW_SPEED(0, 120.0f, 100.0f, 0.7f)
            DRAW_SPEED(1, 260.0f, 100.0f, 0.7f)
            DRAW_SPEED(2, 120.0f, 210.0f, 0.7f)
            DRAW_SPEED(3, 260.0f, 210.0f, 0.7f)
        }
    }
    gfx = g_gfx_head;
    if (parts & HUD_PART_PLACE) {
        if (g_race.shows_place) {
            if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
                if (flags[0]) {
                    x = sx * 84.0f;
                    y = sy * 18.0f;
                } else {
                    x = sx * 25.0f;
                    y = sy * 18.0f;
                }
                DRAW_PLACE(0);
            } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
                if (flags[0]) {
                    x = sx * 84.0f;
                    y = sy * 14.0f;
                } else {
                    x = sx * 25.0f;
                    y = sy * 14.0f;
                }
                DRAW_PLACE(0);
                if (flags[1]) {
                    x = sx * 84.0f;
                    y = sy * 120.0f;
                } else {
                    x = sx * 25.0f;
                    y = sy * 120.0f;
                }
                DRAW_PLACE(1);
            } else {
                x = sx * 20.0f;
                y = sy * 18.0f;
                DRAW_PLACE(0);
                x = sx * 160.0f;
                y = sy * 18.0f;
                DRAW_PLACE(1);
                x = sx * 20.0f;
                y = sy * 120.0f;
                DRAW_PLACE(2);
                x = sx * 160.0f;
                y = sy * 120.0f;
                DRAW_PLACE(3);
            }
        }
        if (g_race.has_score && g_race.is_over == 0) {
            if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
                x = sx * 256.0f;
                y = sy * 26.0f;
                if (g_race_setup.mode == GAME_MODE_COP) {
                    x -= sx * 8.0f;
                    sprintf(buf, "%ld Perps", g_race.racers_left);
                    DRAW_YELLOW();
                } else {
                    DRAW_SCORE(0);
                }
            } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
                x = sx * 248.0f;
                y = sy * 24.0f;
                DRAW_SCORE(0);
                x = sx * 248.0f;
                y = sy * 130.0f;
                DRAW_SCORE(1);
            } else {
                x = sx * 118.0f;
                y = sy * 24.0f;
                DRAW_SCORE(0);
                x = sx * 258.0f;
                y = sy * 24.0f;
                DRAW_SCORE(1);
                x = sx * 118.0f;
                y = sy * 130.0f;
                DRAW_SCORE(2);
                x = sx * 258.0f;
                y = sy * 130.0f;
                DRAW_SCORE(3);
            }
        } else if (g_race.laps) {
            if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
                if (flags[0]) {
                    x = sx * 256.0f;
                    y = sy * 26.0f;
                    DRAW_LAP(0);
                }
            } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
                if (flags[0]) {
                    x = sx * 248.0f;
                    y = sy * 24.0f;
                    DRAW_LAP(0);
                }
                if (flags[1]) {
                    x = sx * 248.0f;
                    y = sy * 130.0f;
                    DRAW_LAP(1);
                }
            } else {
                if (flags[0]) {
                    x = sx * 118.0f;
                    y = sy * 24.0f;
                    DRAW_LAP(0);
                }
                if (flags[1]) {
                    x = sx * 248.0f;
                    y = sy * 24.0f;
                    DRAW_LAP(1);
                }
                if (flags[2]) {
                    x = sx * 118.0f;
                    y = sy * 130.0f;
                    DRAW_LAP(2);
                }
                if (flags[3]) {
                    x = sx * 248.0f;
                    y = sy * 130.0f;
                    DRAW_LAP(3);
                }
            }
        }
    }
    if ((parts & HUD_PART_GAP) && g_race.shows_place) {
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            if (VIEWED(0).info->nearest && flags[0]) {
                x = sx * 20.0f;
                y = sy * 210.0f;
                sprintf(buf, "%.1f\t%s", VIEWED(0).info->nearest_gap, racers[0].info->nearest->name);
                DRAW_GAP(racers[0].info->nearest_gap)
            }
        } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
            if (VIEWED(0).info->nearest && flags[0]) {
                x = sx * 20.0f;
                y = sy * 105.0f;
                sprintf(buf, "%.1f\t%s", VIEWED(0).info->nearest_gap, racers[0].info->nearest->name);
                DRAW_GAP(racers[0].info->nearest_gap)
            }
            if (VIEWED(1).info->nearest && flags[1]) {
                x = sx * 20.0f;
                y = sy * 210.0f;
                sprintf(buf, "%.1f\t%s", VIEWED(1).info->nearest_gap, VIEWED(1).info->nearest->name);
                DRAW_GAP(VIEWED(1).info->nearest_gap)
            }
        }
    }
    if (parts & HUD_PART_MESSAGES) {
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            if (flags[0]) {
                RR_eventMessageDraw(&racers[0].events.msg);
            }
        } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
            if (flags[0]) {
                RR_eventMessageDraw(&racers[0].events.msg);
            }
            if (flags[1]) {
                RR_eventMessageDraw(&racers[1].events.msg);
            }
        }
    }
    if (parts & HUD_PART_BARS) {
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            if (flags[0]) {
                BARS_BEGIN();
                x = sx * 40.0f;
                y = sy * 30.0f;
                DRAW_BARS(0, 6.0f, 3.0f, 3.0f, 6.0f);
                {
                    s32 weapon = VIEWED(0).rider->weapon_selected;
                    DRAW_WEAPON(weapon);
                }
                DRAW_WEAPON_COUNT(0, VIEWED(0).rider->weapon_selected)
                DRAW_BAR_FRAME();
                DRAW_ITEM(0)
                gCmd(gfx++, 0xE2001D00, 0);
            }
        } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
            BARS_BEGIN();
            if (flags[0]) {
                x = sx * 40.0f;
                y = sy * 25.0f;
                DRAW_BARS(0, 8.0f, 4.0f, 3.0f, 8.0f);
            }
            if (flags[1]) {
                x = sx * 40.0f;
                y = sy * 132.0f;
                DRAW_BARS(1, 8.0f, 4.0f, 3.0f, 8.0f);
            }
            if (flags[0]) {
                s32 weapon;

                x = sx * 40.0f;
                y = sy * 25.0f;
                weapon = VIEWED(0).rider->weapon_selected;
                DRAW_WEAPON_COUNT(0, weapon)
                DRAW_BAR_FRAME();
                DRAW_WEAPON(weapon);
                DRAW_ITEM(0)
            }
            if (flags[1]) {
                s32 weapon;

                x = sx * 40.0f;
                y = sy * 132.0f;
                weapon = VIEWED(1).rider->weapon_selected;
                DRAW_WEAPON_COUNT(1, weapon)
                DRAW_BAR_FRAME();
                DRAW_WEAPON(weapon);
                DRAW_ITEM(1)
            }
            gCmd(gfx++, 0xE2001D00, 0);
        }
    }
    if (g_player_count >= 2) {
        if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
            x = sx * 130.0f;
            y = sy * 23.0f;
            DRAW_STATUS(0)
            x = sx * 130.0f;
            y = sy * 132.0f;
            DRAW_STATUS(1)
        } else {
            x = sx * 55.0f;
            y = sy * 23.0f;
            DRAW_STATUS(0)
            x = sx * 195.0f;
            y = sy * 23.0f;
            DRAW_STATUS(1)
            x = sx * 55.0f;
            y = sy * 132.0f;
            DRAW_STATUS(2)
            x = sx * 195.0f;
            y = sy * 132.0f;
            DRAW_STATUS(3)
        }
    } else if (VIEWED(0).bike->water_depth > 0.15f) {
        x = sx * 130.0f;
        y = sy * 23.0f;
        sprintf(buf, "Glub glub");
        DRAW_RED();
        done |= 1;
    }
    if (parts & HUD_PART_POPUPS) {
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            DRAW_POPUP(0, 32.0f, 0.75f)
        } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
            DRAW_POPUP(0, 20.0f, 0.5f)
            DRAW_POPUP(1, 132.0f, 0.5f)
        }
    }
    if (parts & HUD_PART_DISTANCE) {
        if (g_race.has_score == 0) {
            if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
                DRAW_FINISH(0, 210.0f)
            } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
                DRAW_FINISH(0, 105.0f)
                DRAW_FINISH(1, 210.0f)
            }
        } else {
            for (i = 0; i < 1 << g_split_screen; i++) {
                if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
                    x = sx * 150.0f;
                    y = sy * 210.0f;
                } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
                    x = sx * 150.0f;
                    y = (i * 105.0f + 105.0f) * sy;
                } else {
                    x = ((i & 1) * 140.0f + 55.0f) * sx;
                    y = ((i >> 1) * 105.0f + 105.0f) * sy;
                }
                if (VIEWED(i).info->is_it) {
                    s32 bit = VIEW_BIT(i);
                    if (!(done & bit)) {
                        sprintf(buf, "You're it!");
                        DRAW_RED();
                        break;
                    }
                }
            }
        }
    }
    g_gfx_head = gfx;
}
