// The in-race HUD (0x80030200 - 0x8003430C): RR_hudReset and the one big RR_raceHudRender.
// Repeated pieces are macros: DRAW_x(i) draws x for view i at the current (x, y). Places are given on a 320 x 240
// screen and scaled by sx, sy.
#include "common.h"
#include "ultra.h"
#include "ai/route.h"
#include "core/game.h"
#include "core/game_thread.h"
#include "core/profile.h"
#include "core/state.h"
#include "core/util.h"
#include "gfx/color.h"
#include "gfx/sprite.h"
#include "gfx/video.h"
#include "menu/text.h"
#include "physics/body.h"
#include "race/hud.h"
#include "race/race_event.h"
#include "race/race_frame.h"
#include "race/race_load.h"

static f32 s_speed_shown[MAX_PLAYERS]; // the speed shown, by view

// Lets the speeds shown start from 0 again, in all four views.
void RR_hudReset(void) {
    s_speed_shown[0] = s_speed_shown[1] = s_speed_shown[2] = s_speed_shown[3] = 0.0f;
}

#define MPH_PER_MPS 2.237f          // Bike.speedometer is in m/s
#define DROWNING_DEPTH 0.15f        // Bike.water_depth from which "Glub glub" is shown
#define CATCH_UP_GAP 400.0f         // to the leading player, for "Catch up!"
#define FINISH_SHOWN_FROM 750.0f    // the distance left is shown from here on

#define VIEW_BIT(i) (1 << (i))
#define VIEWED(i) racers[views[i]]  // the racer view i shows

// The speed shown follows the real one: a tenth of the way each frame, so the digits don't flicker.
#define SMOOTH_SPEED(i) s_speed_shown[i] = s_speed_shown[i] * 0.9f + VIEWED(i).bike->speedometer * 0.1f

// The speed in mph as three digits, for the split screen (one view has the speedometer).
#define DRAW_SPEED(i, x, y, scale)                                                                   \
    if (in_race[i]) {                                                                                \
        SMOOTH_SPEED(i);                                                                             \
        sprintf(buf, "%.3ld", (s32)(s_speed_shown[i] * MPH_PER_MPS));                                \
        RR_textDrawEx(buf, sx * x, sy * y, 0, 255, 50, 255, 0, 0, 0, 128, FONT_MEDIUM, 1, 0, scale); \
    }

// The racer's place out of all who aren't cops, such as 3/12.
#define DRAW_PLACE(i)                                                                \
    sprintf(buf, "%ld/%ld", VIEWED(i).info->place + 1, g_racer_count - g_race.cops); \
    RR_textDrawEx(buf, x, y, 200, 150, 40, 200, 0, 0, 0, 0, FONT_LARGE, 0, 1, 1.0f)

// The text in buf, in yellow; the next ones are white on a coloured ground.
#define DRAW_YELLOW() RR_textDrawEx(buf, x, y, 255, 150, 40, 200, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f)
#define DRAW_SCORE(i)                               \
    sprintf(buf, "%ld Pts", VIEWED(i).info->score); \
    DRAW_YELLOW()
#define DRAW_LAP(i)                                   \
    sprintf(buf, "Lap %ld", VIEWED(i).info->lap + 1); \
    DRAW_YELLOW()

// The gap to the nearest racer: on green if he is ahead, on red if he is behind.
#define DRAW_GAP(v)                                                                             \
    if (v >= 0.0f) {                                                                            \
        RR_textDrawEx(buf, x, y, 255, 255, 255, 255, 0, 128, 0, 96, FONT_SMALL_2, 1, 1, 0.85f); \
    } else {                                                                                    \
        RR_textDrawEx(buf, x, y, 255, 255, 255, 255, 128, 0, 0, 96, FONT_SMALL_2, 1, 1, 0.85f); \
    }

#define DRAW_RED() RR_textDrawEx(buf, x, y, 255, 255, 255, 255, 128, 0, 0, 96, FONT_SMALL, 1, 1, 1.0f)

// One condition bar of a racer: fill is how full it is, from red (0) to green (1). top and bottom are added to y; the
// rectangle is in quarters of a pixel.
// ORIGINAL BUG: the result of RR_clampF is thrown away, so fill isn't kept in 0 to 1. With health below 0 (a wrecked
// bike) the bar's right edge comes out left of its left edge and the colours leave their range. Meant: fill =
// RR_clampF(...).
#define DRAW_BAR(brightness, top, bottom)          \
    RR_clampF(fill, 0.0f, 1.0f);                   \
    x0 = (x - sx * 16.0f) * 4.0f;                  \
    y0 = (y top) * 4.0f;                           \
    x1 = (x - (16.0f - fill * 36.0f) * sx) * 4.0f; \
    y1 = (y bottom) * 4.0f;                        \
    g = fill * brightness;                         \
    r = brightness - g;                            \
    gDPSetPrimColor(gfx++, r, g, 0, 255);          \
    gSPScisRect(gfx++, x0, y0, x1, y1)

// The rider's bar above y, the bike's below it. n is a racer, not a view (see ORIGINAL BUG in RR_raceHudRender).
#define DRAW_BARS(n, rider_top, rider_bottom, bike_top, bike_bottom) \
    fill = racers[n].rider->health / racers[n].rider->max_health;    \
    DRAW_BAR(200.0f, - sy * rider_top, - sy * rider_bottom);         \
    fill = racers[n].bike->health / racers[n].bike->max_health;      \
    DRAW_BAR(255.0f, + sy * bike_top, + sy * bike_bottom)

// Sets the display list up for the bars: rectangles in one plain colour, at a fixed depth near the front.
#define BARS_BEGIN()                                              \
    gDPPipeSync(gfx++);                                           \
    gDPSetCycleType(gfx++, G_CYC_1CYCLE);                         \
    gDPSetCombineMode(gfx++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);     \
    gSPTexture(gfx++, 0x8000, 0x8000, G_OFF);                     \
    gDPSetRenderMode(gfx++, G_RM_ZB_OPA_SURF, G_RM_ZB_OPA_SURF2); \
    gDPSetDepthSource(gfx++, G_ZS_PRIM);                          \
    gDPSetPrimDepth(gfx++, 0x100, 0)

// The picture of the weapon in hand.
// ORIGINAL BUG: the last argument is the part of the screen to clip to, but it gets a flag (0x400), and no part has
// that number. No effect: RR_spriteRender then keeps the clipping of the sprite before, here the whole screen, and the
// loader never reads the priority that the flag stands for. Meant: the flag one argument earlier, then SCREEN_PART_ALL.
#define DRAW_WEAPON(w)                                                                    \
    RR_spriteDraw(g_ui_sprites, w + UI_SPRITE_WEAPON_BASE, x + sx * 32.0f, y, 0.0f, 0, 0, \
                  sx, sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0, SPRITE_FLAG_LOAD_PRIORITY)
// How many of the weapon the racer has, if more than one.
#define DRAW_WEAPON_COUNT(i, w)                                                                         \
    if (VIEWED(i).rider->bike->weapon_count[w] >= 2) {                                                  \
        sprintf(buf, "%d", VIEWED(i).rider->bike->weapon_count[w]);                                     \
        RR_textDrawEx(buf, x + sx * 32.0f, y, 255, 255, 255, 255, 0, 0, 0, 0, FONT_MEDIUM, 0, 0, 0.5f); \
    }
// The frame around the two bars.
#define DRAW_BAR_FRAME()                                                                                         \
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_HUD_BAR_FRAME, x, y, 0.0f, 0, 0, sx, sy, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, \
                  1.0f, 1.0f, 0, SCREEN_PART_ALL)
// The power-up, blinking for its last 5 seconds.
#define DRAW_ITEM(i)                                                                                      \
    if (VIEWED(i).rider->power_up && (VIEWED(i).rider->power_up_time > 5.0f || g_frame_count % 10 < 5)) { \
        RR_spriteDraw(g_ui_sprites, g_item_sprites[VIEWED(i).rider->power_up], x + sx * 32.0f, y,         \
                      0.0f, 0, 0, sx * 0.5f, sy * 0.5f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f,               \
                      0.0f, 0, SCREEN_PART_ALL);                                                          \
    }

// What is wrong with the racer. Only one of the status, the arrow and the distance is shown per view: popup_shown.
#define DRAW_STATUS(i)                                                         \
    if (VIEWED(i).info->busted || VIEWED(i).info->wrecked) {                   \
        sprintf(buf, "Wrecked");                                               \
        DRAW_RED();                                                            \
        popup_shown |= VIEW_BIT(i);                                            \
    } else if (VIEWED(i).bike->water_depth > DROWNING_DEPTH) {                 \
        sprintf(buf, "Glub glub");                                             \
        DRAW_RED();                                                            \
        popup_shown |= VIEW_BIT(i);                                            \
    } else if (g_race.is_circuit == 0 &&                                       \
               order[g_race.leader].dist - order[VIEWED(i).info->order].dist > \
                   CATCH_UP_GAP && in_race[i]) {                               \
        sprintf(buf, "Catch up!");                                             \
        DRAW_RED();                                                            \
        popup_shown |= VIEW_BIT(i);                                            \
    }

// The arrow that shows the way.
#define DRAW_POPUP(i, y, scale)                                                                                      \
    if (!(popup_shown & VIEW_BIT(i)) && in_race[i]) {                                                                \
        s32 turn = RR_racerArrow(i, &r, &g, &b);                                                                     \
        if (turn) {                                                                                                  \
            RR_spriteDraw(g_ui_sprites, turn + UI_SPRITE_HUD_BAR_FRAME, sx * 160.0f, sy * y, 0.0f, 0, 0, sx * scale, \
                          sy * scale, r, g, b, 1.0f, 1.0f, 1.0f, 1.0f, 0, SCREEN_PART_ALL);                          \
            popup_shown |= VIEW_BIT(i);                                                                              \
        }                                                                                                            \
    }

// The distance to the finish.
#define DRAW_FINISH(i, screen_y)                                                                               \
    {                                                                                                          \
        f32 dist_left = g_race.finish_dist - order[VIEWED(i).info->order].dist;                                \
        if (!(popup_shown & VIEW_BIT(i)) && dist_left < FINISH_SHOWN_FROM && dist_left > 0.0f && in_race[i]) { \
            x = sx * 155.0f;                                                                                   \
            y = sy * screen_y;                                                                                 \
            sprintf(buf, "%.1f", dist_left);                                                                   \
            RR_textDrawEx(buf, x, y, 255, 128, 0, 255, 32, 32, 32, 128, FONT_SMALL, 1, 1, 1.0f);               \
            popup_shown |= VIEW_BIT(i);                                                                        \
        }                                                                                                      \
    }

// Draws all that lies over the race: speed, place, score or lap, the gap to the nearest racer, messages, the condition
// bars with weapon and power-up, warnings, the arrow that shows the way and the distance to the finish. parts picks
// what (HUD_PART_ bits); the warnings come always. Nothing is drawn while paused.
// First notes per view whether its racer is still in the race (in_race), as most parts are for those only. Then part
// by part: each has its places on the screen for one, two or four views and draws with the macros above. With four
// views only speed, place, score or lap, warnings and "You're it!" are shown. The bars are drawn straight into the
// display list, sprites and texts are queued.
void RR_raceHudRender(s32 parts) {
    char buf[32];
    u16 in_race[MAX_PLAYERS];   // per view: neither finished nor wrecked
    f32 r;
    f32 g;
    f32 b;
    f32 sx;
    f32 sy;
    f32 x;
    f32 y;
    f32 fill;
    f32 x0;
    f32 y0;
    f32 x1;
    f32 y1;
    Gfx *gfx;
    Racer *racers = g_racers;
    TrackPos *order = g_race_order;
    s32 *views = g_view_racer;
    s32 popup_shown = 0;        // a bit per view: something is shown in its middle
    s32 i;

    if (g_paused) {
        return;
    }
    in_race[0] = in_race[1] = in_race[2] = in_race[3] = 1;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (VIEWED(i).info) {
            if (VIEWED(i).info->finished) {
                in_race[i] = 0;
            } else if (VIEWED(i).info->wrecked) {
                in_race[i] = 0;
            }
        }
    }
    sx = g_screen_width / 320.0f;
    sy = g_screen_height / 240.0f;
    RR_envColorWhite();
    gDPSetScissor(g_gfx_head++, 0, 0, g_screen_width, g_screen_height);
    if (parts & HUD_PART_SPEED) {
        gDPPipeSync(g_gfx_head++);
        gDPSetCycleType(g_gfx_head++, G_CYC_2CYCLE);
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            SMOOTH_SPEED(0);
            if (in_race[0]) {
                RR_speedometerDraw(sx * 260.0f, sy * 190.0f, 1.5f,
                                   VIEWED(0).bike->avg_rpm / VIEWED(0).bike->params.max_rpm,
                                   s_speed_shown[0] * MPH_PER_MPS, VIEWED(0).bike->gear);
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
                if (in_race[0]) {
                    x = sx * 84.0f;
                    y = sy * 18.0f;
                } else {
                    x = sx * 25.0f;
                    y = sy * 18.0f;
                }
                DRAW_PLACE(0);
            } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
                if (in_race[0]) {
                    x = sx * 84.0f;
                    y = sy * 14.0f;
                } else {
                    x = sx * 25.0f;
                    y = sy * 14.0f;
                }
                DRAW_PLACE(0);
                if (in_race[1]) {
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
        // Below the place: the score, or the lap in a race with laps.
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
                if (in_race[0]) {
                    x = sx * 256.0f;
                    y = sy * 26.0f;
                    DRAW_LAP(0);
                }
            } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
                if (in_race[0]) {
                    x = sx * 248.0f;
                    y = sy * 24.0f;
                    DRAW_LAP(0);
                }
                if (in_race[1]) {
                    x = sx * 248.0f;
                    y = sy * 130.0f;
                    DRAW_LAP(1);
                }
            } else {
                if (in_race[0]) {
                    x = sx * 118.0f;
                    y = sy * 24.0f;
                    DRAW_LAP(0);
                }
                if (in_race[1]) {
                    x = sx * 248.0f;
                    y = sy * 24.0f;
                    DRAW_LAP(1);
                }
                if (in_race[2]) {
                    x = sx * 118.0f;
                    y = sy * 130.0f;
                    DRAW_LAP(2);
                }
                if (in_race[3]) {
                    x = sx * 248.0f;
                    y = sy * 130.0f;
                    DRAW_LAP(3);
                }
            }
        }
    }
    // ORIGINAL BUG: from here on some lines of the gaps, messages and bars take racer 0 or 1 where they mean the one
    // that the view shows. No effect: with one or two views, view 0 always shows racer 0 and view 1 racer 1. Meant:
    // VIEWED(0) and VIEWED(1), as in the lines beside them.
    if ((parts & HUD_PART_GAP) && g_race.shows_place) {
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            if (VIEWED(0).info->nearest && in_race[0]) {
                x = sx * 20.0f;
                y = sy * 210.0f;
                sprintf(buf, "%.1f\t%s", VIEWED(0).info->nearest_gap, racers[0].info->nearest->name);
                DRAW_GAP(racers[0].info->nearest_gap)
            }
        } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
            if (VIEWED(0).info->nearest && in_race[0]) {
                x = sx * 20.0f;
                y = sy * 105.0f;
                sprintf(buf, "%.1f\t%s", VIEWED(0).info->nearest_gap, racers[0].info->nearest->name);
                DRAW_GAP(racers[0].info->nearest_gap)
            }
            if (VIEWED(1).info->nearest && in_race[1]) {
                x = sx * 20.0f;
                y = sy * 210.0f;
                sprintf(buf, "%.1f\t%s", VIEWED(1).info->nearest_gap, VIEWED(1).info->nearest->name);
                DRAW_GAP(VIEWED(1).info->nearest_gap)
            }
        }
    }
    if (parts & HUD_PART_MESSAGES) {
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            if (in_race[0]) {
                RR_eventMessageDraw(&racers[0].events.msg);
            }
        } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
            if (in_race[0]) {
                RR_eventMessageDraw(&racers[0].events.msg);
            }
            if (in_race[1]) {
                RR_eventMessageDraw(&racers[1].events.msg);
            }
        }
    }
    if (parts & HUD_PART_BARS) {
        if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
            if (in_race[0]) {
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
                gDPSetDepthSource(gfx++, G_ZS_PIXEL);
            }
        } else if (g_split_screen == SPLIT_SCREEN_2_VIEWS) {
            BARS_BEGIN();
            if (in_race[0]) {
                x = sx * 40.0f;
                y = sy * 25.0f;
                DRAW_BARS(0, 8.0f, 4.0f, 3.0f, 8.0f);
            }
            if (in_race[1]) {
                x = sx * 40.0f;
                y = sy * 132.0f;
                DRAW_BARS(1, 8.0f, 4.0f, 3.0f, 8.0f);
            }
            if (in_race[0]) {
                s32 weapon;

                x = sx * 40.0f;
                y = sy * 25.0f;
                weapon = VIEWED(0).rider->weapon_selected;
                DRAW_WEAPON_COUNT(0, weapon)
                DRAW_BAR_FRAME();
                DRAW_WEAPON(weapon);
                DRAW_ITEM(0)
            }
            if (in_race[1]) {
                s32 weapon;

                x = sx * 40.0f;
                y = sy * 132.0f;
                weapon = VIEWED(1).rider->weapon_selected;
                DRAW_WEAPON_COUNT(1, weapon)
                DRAW_BAR_FRAME();
                DRAW_WEAPON(weapon);
                DRAW_ITEM(1)
            }
            gDPSetDepthSource(gfx++, G_ZS_PIXEL);
        }
    }
    // Status messages, whatever parts says.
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
    } else if (VIEWED(0).bike->water_depth > DROWNING_DEPTH) {
        x = sx * 130.0f;
        y = sy * 23.0f;
        sprintf(buf, "Glub glub");
        DRAW_RED();
        popup_shown |= VIEW_BIT(0);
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
            // In the modes with a score: who is "it" (tag mode).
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
                    if (!(popup_shown & bit)) {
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
