// The front end (0x80021500 - 0x800301FC): every menu and screen outside the race.
// - A pulsing colour and the menu input: RR_menuInputUpdate turns each controller's buttons
//   (g_menu_buttons, with the stick folded into the d-pad bits by RR_menuStickToDpad) into menu
//   events in g_menu_input, repeating every 0.3 s while held.
// - The boot intro, the menu backdrop, the "Welcome to Level" screen and the per-state backdrops.
// - The screens: code reward, options, race setup, game select, multiplayer setup, the menu between
//   races, name entry, end of race, the bike shops and the pause menu.
// - RR_frontendRender, which draws the screen of the current state.
// - The button hints at the bottom of the menus, the box queue, RR_rectFill and the button-glyph
//   string drawer.
// The strings defined by name are the ones used from .data, which is still asm.
#include "common.h"
#include "bike.h"
#include "cheat.h"
#include "gfx.h"
#include "menu.h"
#include "model.h"
#include "pad.h"
#include "race.h"
#include "racer.h"
#include "sound.h"
#include "sprite.h"
#include "state.h"
#include "text.h"

// A line of the scrolling credits (s_credits; text NULL ends the table).
typedef struct {
    char *text;             // left column
    char *text2;            // right column
    u16 font;
    u8 big;                 // left column at full size
    s8 gap;                 // extra space below, in 1/127 of a line
} CreditLine;

// A filled box waiting in the box queue (RR_boxQueue).
typedef struct {
    f32 x, y, w, h;
    f32 rgba[4];
} BoxCmd;

extern f32 s_pulse_color_f[4];
extern u8 g_pulse_color[4];
extern s32 g_menu_input[4];
extern f32 s_stick_repeat_time[4];
extern f32 s_menu_repeat_time[4];
extern s32 g_screen_width;
extern s32 g_screen_height;
extern u16 g_intro_skip;
extern SpriteBank *g_ui_sprites;
extern f32 g_legal_bg_color[4];
extern char *s_legal_text[];
extern u8 s_intro_text_color[4];
extern u16 g_low_memory;
extern s32 g_title_frames;
extern u8 s_welcome_colors[24][3];
extern u8 s_welcome_color[4];
extern f32 s_welcome_speed[24][2];
extern f32 s_welcome_angle[24][2];
extern f32 s_welcome_radius;
extern f32 s_welcome_spin;
extern f32 s_welcome_alpha;
extern f32 g_pulse_yellow[4];
extern f32 g_pulse_grey[4];
extern Vec2f s_welcome_pos[24];
extern u16 s_preview_track_map;
extern u16 s_track_map_stale;
extern f32 s_track_map_eye_x;
extern f32 s_track_map_eye_z;
extern f32 g_track_map_angle_goal;
extern f32 s_track_map_angle;
extern u8 g_menu_text_color[4];
extern Racer g_racers[];
extern u32 g_noncop_count;     // racers without the cops
extern s32 g_race_index;     // race, index in the level's list
extern s32 g_race_shown;
extern u32 g_resolution;     // RESOLUTION_...
extern s32 g_resize_clear_frames;
extern s32 g_music_volume_menu;     // music volume "Elsewhere", 0 - 10
extern s32 g_music_volume_race;     // music volume "In Game", 0 - 10
extern s32 g_menu_cursor;
extern s32 s_options_page;
extern CreditLine s_credits[];
extern s32 s_reward_page;
extern f32 s_credits_y;
extern MenuLine s_options_lines[];
extern char *s_control_names[]; // what each control does
extern u8 *s_control_buttons[];   // and its buttons
extern f32 s_preview_rider_z;
extern char *s_bike_names[];
extern u8 g_highlight_color[4];
extern f32 s_bike_stat_color[4];
extern s8 s_bike_stats[][3];
extern f32 g_panel_color[4];
extern f32 s_menu_slide;     // slide of the lower menu lines, 1 to 0
extern f32 s_menu_slide_x_max;  // how far; RR_multiSetupRender only matches with this name (docs/compiler.md)
extern u32 s_setup_skill;     // opponents' skill
extern s32 s_setup_opponents;
extern s32 s_setup_traffic;     // SETUP_AMOUNT_..., as the next two
extern s32 s_setup_cops;
extern s32 s_setup_peds;     // pedestrians
extern s32 g_game_mode;
extern u16 g_skin_picked[4];    // the skin was picked by hand
extern MenuLine s_setup_lines[];
extern Vec3f s_setup_preview_pos;
extern f32 s_setup_preview_dist;
extern s32 s_setup_page;
extern s32 s_setup_changed;     // SETUP_CHANGED_...
extern f32 s_setup_slide;     // slide of the setup lines, 0 to 1
extern f32 s_setup_slide_rate;
extern f32 s_setup_slide_x;
extern f32 s_backdrop_z;
extern LevelChoice s_level_choices[8];
extern s32 s_level_choice;     // index in s_level_choices
extern s32 g_racer_skins[];
extern s32 g_racer_bikes[];
extern s32 g_picked_bikes[];
extern u32 g_picked_skins[];   // skin per player
extern u8 s_default_skins[];    // default skin per bike
extern u16 g_levels_unlocked[15]; // levels and race lists unlocked
extern s32 g_track_index;
extern s32 g_race_track;
extern char *s_track_name;
extern u32 g_cop_count;
extern f32 g_opponent_skill;
extern f32 s_track_length;
extern s32 g_shop_cursor;     // bike shown, index in the level's list
extern s32 s_shop_bike_counts[];   // per level
extern BikeForSale *g_shop_bikes[]; // the bikes for sale, per level
extern s32 s_scooter_tracks[];   // tracks of the races of LEVEL_SCOOTER, LEVEL_INSANITY and LEVEL_COP_MODE
extern s32 s_insanity_tracks[];
extern s32 s_cop_mode_tracks[];
extern RaceSetup *s_level_races[]; // per level
extern s32 g_level_race_counts[];   // per level
extern f32 s_cops_per_km;
extern f32 s_peds_per_km;
extern f32 s_traffic_per_km;
extern u32 g_bike_pool_size;     // Bike and Rider count
extern Bike *g_bikes;
extern Rider *g_riders;
extern u8 s_disabled_color[4];
extern char *s_pak_none_text;   // "NO CONTROLLER PAK DETECTED"
extern char *s_pak_cannot_save_text;   // "GAME CANNOT BE SAVED"
extern char *s_pak_corrupted_text;   // "Corrupted Controller Pak Found"
extern char *s_pak_new_text;   // "New Controller PAK Inserted"
extern u32 s_pak_repair;     // Controller Pak repair: 0 none, 1 failed or done, above that frames left of trying
extern s32 s_pak_error_shown;     // the pak error on screen
extern s32 s_pak_error_delay;     // frames until its message shows
extern u16 g_pak_pages_full;     // no free pages on the pak
extern s32 g_repair_costs[];
extern s32 g_busted_fines[]; // fine per level
extern s32 g_cop_picture;   // COP_PICTURE_NONE: pick one
extern Vec2f s_talk_picture_pos; // the picture of whoever speaks: cop, mechanic, gang
extern Vec2f s_talk_panel_pos;
extern Vec2f s_talk_panel_size;
extern Vec2f s_talk_text_pos;
extern u8 g_money_color[4];
extern s32 s_shop_page;
extern Vec3f s_shop_preview_pos;
extern f32 s_shop_preview_dist;
extern s32 g_level_weapon[][2];
extern s32 g_career_race_counts[];        // per level
extern s32 g_skin_count;
extern s32 s_pause_page;
extern u16 g_pause_camera_adjust;          // the page adjusts the camera with the C buttons
extern MenuLine s_pause_lines[];
extern MenuLine s_pause_quit_lines[];
extern MenuLine s_pause_options_lines[];
extern s32 g_pause_player;
extern u16 g_pause_resume;
extern u16 g_pause_quit;
extern s32 g_frames_to_skip;
extern s32 g_screen_change_delay;
extern s32 g_brightness;
extern s32 g_split_screen;
extern BoxCmd *s_box_queue_top;
extern BoxCmd s_box_queue[];
extern f32 s_hint_plus_color[4];
extern f32 s_hint_b_color[4];
extern f32 s_hint_a_color[4];
extern u8 s_hint_text_color[4];
extern f32 s_menu_slide_rate;
extern f32 s_menu_slide_min_step;
extern f32 s_menu_slide_max_step;
extern f32 s_name_cursor_color[4];
extern u8 s_name_grid[][10]; // name entry: the letter grid, "" ends it; ' ' is DONE, '@' a space
extern Vec2f s_name_grid_pos;
extern Vec2f s_name_cell_size;
extern Vec2f s_name_text_pos;
extern Vec2f s_name_cursor;    // cursor, in pixels from the grid's corner
extern Vec2f s_name_cursor_speed;
extern s32 g_name_index;      // letter being entered
extern u8 s_alert_color[4];
extern u8 s_message_box_color[4];
extern s32 s_level_menu_page;
extern s32 s_overwrite_slot;
extern f32 s_save_message_until;      // when the message in s_save_message goes away
extern char s_save_message[40];
extern RaceSetup *s_career_races[]; // races of each level
extern s32 s_multi_skill;      // opponents' skill, SETUP_SKILL_...
extern s32 s_multi_opponents;      // 0 none, 1 some
extern s32 s_multi_traffic;        // the same
extern s32 s_multi_cops;      // cops (never shown)
extern s32 s_multi_peds;      // pedestrians, SETUP_AMOUNT_...
extern s32 s_preview_sprite;
extern s32 s_arena_sprites[];
extern MenuLine s_multi_game_lines[]; // lines of the vs. setup, MULTI_PAGE_GAME
extern MenuLine s_multi_race_lines[]; // and MULTI_PAGE_RACE
extern char *s_help_thrash[];  // what the kinds of game are about, NULL ends each
extern char *s_help_laps[];
extern char *s_help_tag[];
extern char *s_help_deathmatch[];
extern char *s_help_ped_hunt[];
extern s32 g_multi_page;
extern s32 s_multi_player_state[4];
extern s32 s_multi_bike_cursor[];    // bike shown, index in the level's list
extern s32 g_multi_players;
extern s8 s_multi_line_enabled[6];    // which lines of MULTI_PAGE_RACE from the third on can be changed
extern s32 s_arena_tracks[];
extern char *s_mode_names[];  // names of the kinds of game
extern u16 g_pad_playing[4];

void RR_pakStateReset(void);
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_stateAdvance(void);
void RR_stateRequest(s32 state);
f32 RR_randF(f32 max);
f32 RR_clampF(f32 x, f32 min, f32 max);
f32 RR_vec2Length(Vec2f *v);
s32 sprintf(char *buf, const char *fmt, ...);
void RR_buttonGlyphsDraw(u8 *str, f32 x, f32 y);
void RR_buttonHintsDraw(char *plus_hint, char *b_hint, char *a_hint);
void RR_instAddTrophy(void);
void RR_instAddMoney(void);
void RR_envColorWhite(void);
void RR_viewSetLayout(s32 layout);
void RR_viewSelect(s32 i, s32 border, u16 clear);
void RR_viewUseCamera(s32 i);
void RR_viewSetFov(f32 fov);
void RR_viewSetFar(f32 far);
void RR_viewSetAspect(f32 aspect);
void RR_viewCameraSet(Vec3f *eye, Vec3f *at, Vec3f *up, s32 i);
void RR_viewBasisFromCamera(s32 i);
void RR_viewBuildMatrices(void);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_instAddMenuMap(void);
void RR_trackMapBuild(void);
f32 RR_angleDiff(f32 a, f32 b);
void RR_trackMapDraw(Vec3f *v, Vec4f *q);
s32 RR_wrapI(s32 x, s32 lo, s32 hi);
s32 RR_strCopy(char *dst, char *src);
void RR_levelUnlock(s32 id, u16 below); // sets unlock flag id (g_levels_unlocked); below: and all under it
void RR_rewardSceneDraw(void);
char *RR_strCopyN(char *dst, char *src, s32 n);
s32 RR_clampI(s32 x, s32 lo, s32 hi);
void RR_menuSlideUpdate(void);
void RR_menuSlideStart(void);
s32 RR_instAddMenuBike(Bike *o, s32 arg1, u32 kind);
void RR_instAddMenuRider(Rider *o, s32 arg1, s32 skin, u32 kind);
s32 RR_menuMapFree(void);
void RR_instsFreeAll(void);
f32 RR_routeLength(Route *t);
void RR_instListFree(Inst *list);
s32 RR_pakScan(void);
s32 RR_saveSlotInfo(s32 slot, char *name, s32 *a, s32 *b);
s32 RR_saveRead(s32 slot, PlayerInfo *data);
void RR_pakReinit(void);
void RR_playerInfoReset(PlayerInfo *p);
s32 RR_randI(s32 n);
void RR_musicMute(void);
void RR_musicFadeIn(void);
void RR_cameraResetZoom(s32 player);
u32 strlen(const char *s);
void RR_pakMenuRender(void);
s32 RR_saveWrite(s32 slot, PlayerInfo *data);

// The bikes' names, used only from .data (still asm).
const char s_str_bike_police[] = "Police";
const char s_str_bike_hammerhead[] = "Hammerhead";
const char s_str_bike_executioner[] = "Executioner";
const char s_str_bike_dmg_750[] = "DMG 750";
const char s_str_bike_scootster_125[] = "Scootster 125";
const char s_str_bike_razorback_1600[] = "Razorback 1600";
const char s_str_bike_rattler_1500[] = "Rattler 1500";
const char s_str_bike_razorback_1200[] = "Razorback 1200";
const char s_str_bike_rattler_1100[] = "Rattler 1100";
const char s_str_bike_razorback_900[] = "Razorback 900";
const char s_str_bike_rattler_950[] = "Rattler 950";
const char s_str_bike_razorback_750[] = "Razorback 750";
const char s_str_bike_rattler_800[] = "Rattler 800";
const char s_str_bike_razorback_650[] = "Razorback 650";
const char s_str_bike_rattler_600[] = "Rattler 600";
const char s_str_bike_unused[] = "Unused";
const char s_str_bike_dumoto_1100[] = "DuMoto 1100";
const char s_str_bike_firecracker_1300[] = "Firecracker 1300";
const char s_str_bike_dumoto_959[] = "DuMoto 959";
const char s_str_bike_firecracker_900[] = "Firecracker 900";
const char s_str_bike_dumoto_750[] = "DuMoto 750";
const char s_str_bike_firecracker_700[] = "Firecracker 700";
const char s_str_bike_dumoto_600[] = "DuMoto 600";
const char s_str_bike_firecracker_650[] = "Firecracker 650";
const char s_str_bike_firecracker_400[] = "Firecracker 400";
const char s_str_bike_dumoto_500[] = "DuMoto 500";

void RR_colorCopy(u8 *dst, u8 *src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
}

// Blends colours a and b (f32 rgba) by a cosine of the clock, into s_pulse_color_f and
// g_pulse_color (u8 rgba).
void RR_colorPulse(f32 *a, f32 *b) {
    f32 t = __cosf(g_clock * 10.0f) * 0.5f + 0.5f;
    f32 u = 1.0f - t;

    s_pulse_color_f[0] = a[0] * t + b[0] * u;
    g_pulse_color[0] = s_pulse_color_f[0] * 255.0f;
    s_pulse_color_f[1] = a[1] * t + b[1] * u;
    g_pulse_color[1] = s_pulse_color_f[1] * 255.0f;
    s_pulse_color_f[2] = a[2] * t + b[2] * u;
    g_pulse_color[2] = s_pulse_color_f[2] * 255.0f;
    s_pulse_color_f[3] = a[3] * t + b[3] * u;
    g_pulse_color[3] = s_pulse_color_f[3] * 255.0f;
}

// Sets the d-pad bits for a pushed stick, at most every 0.05 s.
void RR_menuStickToDpad(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (s_stick_repeat_time[i] < g_clock || g_clock + 10000.0f < s_stick_repeat_time[i]) {
            if (g_stick_x[i] > 60) {
                g_menu_buttons[i] |= CONTROLLER_BUTTON_D_RIGHT;
                s_stick_repeat_time[i] = g_clock + 0.05f;
            }
            if (g_stick_x[i] < -60) {
                g_menu_buttons[i] |= CONTROLLER_BUTTON_D_LEFT;
                s_stick_repeat_time[i] = g_clock + 0.05f;
            }
            if (g_stick_y[i] > 40) {
                g_menu_buttons[i] |= CONTROLLER_BUTTON_D_UP;
                s_stick_repeat_time[i] = g_clock + 0.05f;
            }
            if (g_stick_y[i] < -40) {
                g_menu_buttons[i] |= CONTROLLER_BUTTON_D_DOWN;
                s_stick_repeat_time[i] = g_clock + 0.05f;
            }
        }
    }
}

// Turns the buttons into menu events, at most one every 0.3 s; C-left and C-right count as left and right.
// None in a state's first 20 frames.
void RR_menuInputUpdate(void) {
    s32 i;
    f32 now;

    if (g_state_frames < 20) {
        for (i = 0; i < 4; i++) {
            g_menu_input[i] = 0;
        }
        return;
    }
    RR_menuStickToDpad();
    now = g_clock;
    for (i = 0; i < 4; i++) {
        g_menu_input[i] = 0;
        if (s_menu_repeat_time[i] < now || now + 10000.0f < s_menu_repeat_time[i]) {
            if (g_menu_buttons[i] & CONTROLLER_BUTTON_START) {
                g_menu_input[i] = MENU_INPUT_START;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_A) {
                g_menu_input[i] = MENU_INPUT_A;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_B) {
                g_menu_input[i] = MENU_INPUT_B;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_D_RIGHT) {
                g_menu_input[i] = MENU_INPUT_RIGHT;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_D_LEFT) {
                g_menu_input[i] = MENU_INPUT_LEFT;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_D_UP) {
                g_menu_input[i] = MENU_INPUT_UP;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_D_DOWN) {
                g_menu_input[i] = MENU_INPUT_DOWN;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_C_RIGHT) {
                g_menu_input[i] = MENU_INPUT_RIGHT;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_C_LEFT) {
                g_menu_input[i] = MENU_INPUT_LEFT;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_C_UP) {
                g_menu_input[i] |= MENU_INPUT_C_UP;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_C_DOWN) {
                g_menu_input[i] |= MENU_INPUT_C_DOWN;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_R) {
                g_menu_input[i] |= MENU_INPUT_R;
                s_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & CONTROLLER_BUTTON_Z) {
                g_menu_input[i] |= MENU_INPUT_Z;
                s_menu_repeat_time[i] = now + 0.3f;
            }
        }
    }
}

// RR_menuInputUpdate for Start only.
void RR_menuInputStartOnly(void) {
    s32 i;
    f32 now;

    if (g_state_frames < 20) {
        for (i = 0; i < 4; i++) {
            g_menu_input[i] = 0;
        }
        return;
    }
    now = g_clock;
    for (i = 0; i < 4; i++) {
        g_menu_input[i] = 0;
        if (s_menu_repeat_time[i] < now || now + 10000.0f < s_menu_repeat_time[i]) {
            if (g_menu_buttons[i] & CONTROLLER_BUTTON_START) {
                g_menu_input[i] = MENU_INPUT_START;
                s_menu_repeat_time[i] = now + 0.3f;
            }
        }
    }
}

// The legal text and the Controller Pak messages, used only from .data (still asm).
const char s_str_legal_licensed_by[] = "Licensed by Nintendo";
const char s_str_legal_nintendo_inc[] = "Nintendo of America Inc.";
const char s_str_legal_and_trademarks_of[] = "and registered trademarks of";
const char s_str_legal_n_logo[] = "and the 3-D \"N\" logo are trademarks";
const char s_str_legal_nintendo_seal[] = "Nintendo, The Official Seal, Nintendo 64";
const char s_str_legal_thq_rights[] = "TM THQ Inc. All rights reserved.";
const char s_str_legal_pcpl_logo[] = "Pacific Coast Power & Light Co. Logo";
const char s_str_legal_thq_trademarks[] = "are trademarks of THQ Inc.";
const char s_str_legal_by_ea[] = "by Electronic Arts. THQ and the THQ logo";
const char s_str_legal_thq_license[] = "by THQ Inc. under exclusive license";
const char s_str_legal_published[] = "Road Rash 64 is published and distributed";
const char s_str_legal_other_countries[] = "and/or other countries.";
const char s_str_legal_of_ea[] = "of Electronic Arts in the U.S.";
const char s_str_legal_trademark[] = "trademark or registered trademark";
const char s_str_legal_rights_reserved[] = "All rights reserved. Road Rash is a";
const char s_str_legal_copyright[] = "Road Rash (c) 1998, 1999 Electronic Arts.";
const char s_str_pak_not_detected[] = "NO CONTROLLER PAK DETECTED";
const char s_str_pak_cannot_save[] = "GAME CANNOT BE SAVED";
const char s_str_pak_file_invalid[] = "Controller PAK File Invalid";
const char s_str_pak_corrupted[] = "Corrupted Controller Pak Found";
const char s_str_pak_new_pak[] = "New Controller PAK Inserted";

// GAME_STATE_TITLE: three logos, the legal text, the Expansion Pak note, then the title page.
void RR_introRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    s32 i;
    f32 y;

    if (g_frame_count < 20) {
        if (g_controller_buttons[0] & CONTROLLER_BUTTON_START) {
            RR_pakStateReset();
            g_intro_skip = 1;
        }
    } else if (g_frame_count < 200) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_LOGO_NINTENDO, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    } else if (g_frame_count < 300) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_LOGO_THQ, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    } else if (g_frame_count < 400) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_LOGO_PCPL, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    } else if (g_frame_count < 500) {
        RR_rectFill(0.0f, 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
        for (i = 0, y = 30.0f; s_legal_text[i] != NULL; i++, y += 12.0f) {
            RR_textDraw(s_legal_text[i], 40.0f, y, s_intro_text_color, FONT_LARGE, 0.6f);
        }
    } else if (g_frame_count < 600) {
        if (g_low_memory) {
            RR_textDraw("Expansion Pak Supported", 40.0f, 100.0f, s_intro_text_color, FONT_LARGE, 0.6f);
            RR_textDraw("Expansion Pak Not Detected", 40.0f, 120.0f, s_intro_text_color, FONT_LARGE, 0.6f);
        } else {
            RR_textDraw("Expansion Pak Enhanced", 40.0f, 100.0f, s_intro_text_color, FONT_LARGE, 0.6f);
        }
    } else {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_TITLE, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        if (g_title_frames > 300) {
            RR_stateAdvance();
        }
        g_title_frames++;
    }
}

// The menu background and logo.
void RR_menuBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// "Welcome to Level n": 24 coloured copies of the text circle around it and fade with
// distance; A or Start goes on to the race selection.
void RR_levelWelcomeRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    s32 i;
    s32 j;
    f32 alpha;
    u8 tmp[16];
    char buf[40];

    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    if (g_state_frames < 3) {
        for (i = 0; i < 24; i++) {
            s_welcome_speed[i][0] = RR_randF(6.0f) - 3.0f;
            s_welcome_speed[i][1] = RR_randF(6.0f) - 3.0f;
            s_welcome_angle[i][0] = RR_randF(6.0f) - 3.0f;
            s_welcome_angle[i][1] = RR_randF(6.0f) - 3.0f;
        }
    }
    sprintf(buf, "Welcome to Level %d", g_player_info.level + 1);
    RR_cheatCodeToText(g_cheat_codes[g_player_info.level + 1], tmp);
    RR_buttonGlyphsDraw(tmp, 40.0f, 196.0f);
    for (i = 0; i < 24; i++) {
        j = i % 24;
        s_welcome_angle[i][0] += s_welcome_speed[i][0] * s_welcome_spin;
        s_welcome_angle[i][1] += s_welcome_speed[i][1] * s_welcome_spin;
        s_welcome_pos[i].x = s_welcome_radius * __cosf(s_welcome_angle[i][0]);
        s_welcome_pos[i].y = s_welcome_radius * __sinf(s_welcome_angle[i][1]);
        alpha = RR_clampF(s_welcome_alpha * 255.0f * (s_welcome_radius - RR_vec2Length(&s_welcome_pos[i])) / s_welcome_radius,
                          0.0f, 255.0f);
        RR_textDrawEx(buf, s_welcome_pos[i].x + 80.0f, s_welcome_pos[i].y + 118.0f, s_welcome_colors[j][0],
                      s_welcome_colors[j][1], s_welcome_colors[j][2], alpha,
                      0, 0, 0, 0, FONT_LARGE, 0, 0, 1.0f);
    }
    RR_textDrawEx(buf, 80.0f, 118.0f, s_welcome_color[0], s_welcome_color[1], s_welcome_color[2], 255, 0, 0, 0, 0,
                  FONT_LARGE, 0, 0, 1.0f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    if (g_menu_buttons[0] & MENU_BUTTONS_CONTINUE) {
        RR_stateRequest(GAME_STATE_RACE_SELECT);
    }
}

// Menu background only.
void RR_menuBackgroundDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// State screen backdrop with the "Thrash" heading.
void RR_raceLoadBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_HEADING, sx * 229.0f, sy * 35.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// State screen backdrop of the races with several players.
void RR_multiLoadBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_MULTI_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// The same as RR_menuBackdropDraw.
void RR_levelRaceBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// State screen backdrop with the rap sheet heading.
void RR_statsBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_RAP_SHEET_HEADING, sx * 229.0f, sy * 35.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// Menu background with the winner heading.
void RR_qualifiedBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_WINNER_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// Menu background with the loser heading.
void RR_raceEndBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_LOSER_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// The credits, used only from .data (still asm); " " is also an empty button hint.
const char s_str_credits_ltig[] = "LTIG";
const char s_str_credits_ltig_publisher[] = "(C) 1998 Warner-Tamerlane Publishing Corp. (BMI)";
const char s_str_credits_the_club[] = "The Club";
const char s_str_credits_the_club_recording[] = "(P) 1995 Atlantic Recording Corporation for the";
const char s_str_credits_acuff_rose[] = "Acuff-Rose Music, Inc. (BMI)";
const char s_str_credits_mean_machine_publisher[] = "(C) 1995 Warner-Tamerlane Publishing Corp. (BMI)/";
const char s_str_credits_mean_machine[] = "Mean Machine";
const char s_str_credits_sugar_ray[] = "Sugar Ray";
const char s_str_credits_mesa_recording[] = "(P) 1997 Mesa/Bluemoon Recordings, Inc./";
const char s_str_credits_kelptone[] = "(C) 1998 Kelptone Publishing (ASCAP),";
const char s_str_credits_sponge_cookie[] = "Sponge Cookie";
const char s_str_credits_mikis_lush_beehive[] = "Miki's Lush Beehive";
const char s_str_credits_the_mermen[] = "The Mermen";
const char s_str_credits_atlantic_distributed[] = "Distributed by Atlantic Recording Corporation.";
const char s_str_credits_pioneer_recording[] = "(P) 1998 Pioneer Music Group.  Manufactured and";
const char s_str_credits_whigville[] = "(C) 1998 Whigville Music Publishing (ASCAP),";
const char s_str_credits_another[] = "Another";
const char s_str_credits_full_on_the_mouth[] = "FULL ON THE MOUTH";
const char s_str_credits_world_outside_us[] = "World outside of the United States";
const char s_str_credits_us_and_wea[] = "United States and WEA International, Inc. for the";
const char s_str_credits_atlantic_recording[] = "(P) 1998 Atlantic Recording Corporation for the";
const char s_str_credits_all_rights_reserved[] = "All Rights Reserved.";
const char s_str_credits_sunday_matinee[] = "(C) 1998 Sunday Matinee Music (ASCAP),";
const char s_str_credits_not_your_fault[] = "Not Your Fault";
const char s_str_credits_livin_life[] = "Livin' Life";
const char s_str_credits_civ[] = "CIV";
const char s_str_credits_music_heading[] = "      Road Rash 64 Music";
const char s_str_credits_scandisk[] = "Scandisk";
const char s_str_credits_software_creations[] = "Software Creations";
const char s_str_credits_intersolv_inc[] = "Intersolv, Inc.";
const char s_str_credits_premia_corp[] = "Premia Corp.";
const char s_str_credits_sn_systems[] = "SN Systems";
const char s_str_credits_special_thanks_heading[] = "      Special Thanks To";
const char s_str_credits_robs_cycle_shop[] = "Rob's Cycle Shop, San Jose, CA";
const char s_str_credits_old_man_murray[] = "Old Man Murray";
const char s_str_credits_jawbox_line[] = "Jawbox, Helmet, Kyuss, DJ Hak";
const char s_str_credits_nick_cave_line[] = "Nick Cave, Leonard Cohen,";
const char s_str_credits_292_hours[] = "292 hours of Hole and counting . . .";
const char s_str_credits_garbage_line[] = "Garbage, Night Ranger, Seal,";
const char s_str_credits_genesis_line[] = "Genesis, RUSH, Berlin,";
const char s_str_credits_vaneigem_line[] = "Raoul Vaneigem, Bob Black";
const char s_str_credits_lehane_line[] = "Dennis Lehane, Octavia Butler, ";
const char s_str_credits_dawkins_line[] = "Richard Dawkins, Daniel Dennett,";
const char s_str_credits_the_calculus[] = "The Calculus (5th Ed.)";
const char s_str_credits_supported_us[] = "supported us through the long year.";
const char s_str_credits_friends_and_families[] = "and all our friends and families who";
const char s_str_credits_bob_line[] = "Bob, Seanbaby, Tim, Steve,";
const char s_str_credits_elicia_line[] = "Elicia, NAM, Karen, Robyn, Renee,";
const char s_str_credits_felicia_line[] = "Felicia Walker, Paisley,";
const char s_str_credits_all_who_had_faith[] = "all who had faith,";
const char s_str_credits_chris_line[] = "Chris, Deb, Ryk, Chris, Dave, Dave,";
const char s_str_credits_charlotte_line[] = "Charlotte, Katie, Prairie,";
const char s_str_credits_dave_anderson_line[] = "Dave Anderson, James Cook,";
const char s_str_credits_nicole_shears_line[] = "Nicole Shears, Casey,";
const char s_str_credits_jessica_barnett[] = "Jessica Barnett, ";
const char s_str_credits_team_thanks_heading[] = "       The Team Thanks";
const char s_str_credits_raelea_apolito[] = "Raelea Apolito";
const char s_str_credits_scott_travis[] = "Scott Travis";
const char s_str_credits_ed_ramiro[] = "Ed Ramiro";
const char s_str_credits_leland_mah[] = "Leland Mah";
const char s_str_credits_robert_baumsteiger[] = "Robert Baumsteiger";
const char s_str_credits_jon_osborn[] = "Jon Osborn";
const char s_str_credits_david_hoffman[] = "David Hoffman";
const char s_str_credits_carolina_beroza[] = "Carolina Beroza";
const char s_str_credits_steve_ryno[] = "Steve Ryno";
const char s_str_credits_brian_farrell[] = "Brian Farrell";
const char s_str_credits_thanks_heading[] = "           Thanks To";
const char s_str_credits_greg_donovan[] = "Greg Donovan";
const char s_str_credits_asst_product_manager[] = "Asst. Product Manager";
const char s_str_credits_mike_murray[] = "Mike Murray";
const char s_str_credits_product_manager[] = "Product Manager";
const char s_str_credits_scott_mainster[] = "Scott Mainster";
const char s_str_credits_jason_predmore[] = "Jason Predmore";
const char s_str_credits_jason_de_heras[] = "Jason De Heras";
const char s_str_credits_eric_feldman[] = "Eric Feldman";
const char s_str_credits_victor_biron[] = "Victor Biron";
const char s_str_credits_david_arranaga[] = "David Arranaga";
const char s_str_credits_tom_anderson[] = "Tom Anderson";
const char s_str_credits_jason_lewis[] = "Jason Lewis";
const char s_str_credits_jason_pislaan[] = "Jason Pislaan";
const char s_str_credits_ryan_kull[] = "Ryan Kull";
const char s_str_credits_james_ritchie[] = "James Ritchie";
const char s_str_credits_lee_hernandez[] = "Lee Hernandez";
const char s_str_credits_bobby_silver[] = "Bobby Silver";
const char s_str_credits_josh_austin[] = "Josh Austin";
const char s_str_credits_carlos_ramirez[] = "Carlos Ramirez";
const char s_str_credits_sean_vahle[] = "Sean Vahle";
const char s_str_credits_greg_manley[] = "Greg Manley";
const char s_str_credits_mike_sparks[] = "Mike Sparks";
const char s_str_credits_qa_testers_heading[] = "            QA Testers";
const char s_str_credits_erik_van_rooy[] = "Erik van Rooy";
const char s_str_credits_lead_tester[] = "Lead Tester";
const char s_str_credits_donn_w_nauert[] = "Donn W. Nauert";
const char s_str_credits_director_of_qa[] = "Director of QA";
const char s_str_credits_andrew_brown[] = "Andrew Brown";
const char s_str_credits_associate_producer[] = "Associate Producer";
const char s_str_credits_gabriel_jones[] = "Gabriel Jones";
const char s_str_credits_producer[] = "Producer";
const char s_str_credits_scott_krager[] = "Scott Krager";
const char s_str_credits_mike_rubinelli[] = "Mike Rubinelli";
const char s_str_credits_vp_product_development[] = "VP Product Development";
const char s_str_credits_thq_heading[] = "           THQ, Inc.";
const char s_str_credits_jenifer_bacon[] = "Jenifer Bacon";
const char s_str_credits_art_director[] = "Art Director";
const char s_str_credits_dennis_harper[] = "Dennis Harper";
const char s_str_credits_vp_of_development[] = "VP of Development";
const char s_str_credits_president_and_ceo[] = "President and CEO";
const char s_str_credits_pcpl[] = "Pacific Coast Power and Light";
const char s_str_credits_jeff_homan[] = "Jeff Homan";
const char s_str_credits_chris_thornton[] = "Chris Thornton";
const char s_str_credits_testing[] = "Testing";
const char s_str_credits_sarah_smith[] = "Sarah Smith";
const char s_str_credits_net_and_office_admin[] = "Net and Office Admin";
const char s_str_credits_don_traeger[] = "Don Traeger";
const char s_str_credits_executive_producer[] = "Executive Producer";
const char s_str_credits_ken_weller[] = "Ken Weller";
const char s_str_credits_nina_rolle[] = "Nina Rolle";
const char s_str_credits_carla_kihlstedt[] = "Carla Kihlstedt";
const char s_str_credits_nils_frykdahl[] = "Nils Frykdahl";
const char s_str_credits_voices[] = "Voices";
const char s_str_credits_kyle_council[] = "Kyle Council";
const char s_str_credits_animations[] = "Animations";
const char s_str_credits_paul_hellier[] = "Paul Hellier";
const char s_str_credits_threading_and_sprites[] = "Threading and Sprites";
const char s_str_credits_eu_ming_lee[] = "Eu-Ming Lee";
const char s_str_credits_vrml2psx[] = "VRML2PSX";
const char s_str_credits_and_music_editing[] = "and Music Editing";
const char s_str_credits_additional_sound_fx[] = "Additional Sound FX";
const char s_str_credits_assisted_by_heading[] = "          Assisted by";
const char s_str_credits_steve_kirk[] = "Steve Kirk";
const char s_str_credits_audio[] = "Audio";
const char s_str_credits_richard_mcgovern[] = "Richard McGovern";
const char s_str_credits_game_designer[] = "Game Designer";
const char s_str_credits_brian_walker[] = "Brian Walker";
const char s_str_credits_chris_adams[] = "Chris Adams";
const char s_str_credits_ben_ridgway[] = "Ben Ridgway";
const char s_str_credits_artists[] = "Artists";
const char s_str_credits_john_grigsby[] = "John Grigsby";
const char s_str_credits_leif_terry[] = "Leif Terry";
const char s_str_credits_programmers[] = "Programmers";
const char s_str_credits_dane_shears[] = "Dane Shears";
const char s_str_credits_lead_artist[] = "Lead Artist";
const char s_str_credits_lead_programmer[] = "Lead Programmer";
const char s_str_credits_cory_ondrejka[] = "Cory Ondrejka";
const char s_str_credits_project_lead[] = "Project Lead";
const char s_str_blank[] = " ";
const char s_str_credits_team_heading[] = "    The Road Rash 64 Team";

// The reward for finishing a level: "Congratulations!" circling over the turning bikes, then a
// cheat code to try (which one depends on g_player_info.first_gang), then the scrolling credits.
void RR_codeRewardRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    s32 i;
    s32 j;
    u8 col[4];
    char buf[40];
    u8 tmp[16];
    char msg[40];
    f32 alpha, c;
    f32 x, y, h, s, v, scale;
    u8 a;

    switch (s_reward_page) {
    case REWARD_PAGE_WORDS:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_WINNER_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        RR_rewardSceneDraw();
        if (g_state_frames < 3) {
            for (i = 0; i < 24; i++) {
                s_welcome_speed[i][0] = RR_randF(6.0f) - 3.0f;
                s_welcome_speed[i][1] = RR_randF(6.0f) - 3.0f;
                s_welcome_angle[i][0] = RR_randF(6.0f) - 3.0f;
                s_welcome_angle[i][1] = RR_randF(6.0f) - 3.0f;
            }
        }
        alpha = RR_clampF(1.0f - (g_state_time - 5.0f) * 0.18f, 0.0f, 1.0f);
        if (alpha > 0.0f) {
            sprintf(buf, "Congratulations!");
            for (i = 0; i < 24; i++) {
                j = i % 24;
                s_welcome_angle[i][0] += s_welcome_speed[i][0] * s_welcome_spin;
                s_welcome_angle[i][1] += s_welcome_speed[i][1] * s_welcome_spin;
                s_welcome_pos[i].x = s_welcome_radius * __cosf(s_welcome_angle[i][0]);
                s_welcome_pos[i].y = s_welcome_radius * __sinf(s_welcome_angle[i][1]);
                c = RR_clampF(s_welcome_alpha * 255.0f * (s_welcome_radius - RR_vec2Length(&s_welcome_pos[i])) / s_welcome_radius,
                              0.0f, 255.0f);
                RR_textDrawEx(buf, s_welcome_pos[i].x + 95.0f, s_welcome_pos[i].y + 118.0f, s_welcome_colors[j][0],
                              s_welcome_colors[j][1], s_welcome_colors[j][2], (u8)c * alpha,
                              0, 0, 0, 0, FONT_LARGE, 0, 0, 1.0f);
            }
            RR_textDrawEx(buf, 95.0f, 118.0f, s_welcome_color[0], s_welcome_color[1], s_welcome_color[2],
                          alpha * 255.0f, 0, 0, 0, 0, FONT_LARGE, 0, 0, 1.0f);
        }
        RR_buttonHintsDraw(0, 0, " CONTINUE");
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            s_reward_page = REWARD_PAGE_CODE;
        }
        break;
    case REWARD_PAGE_CODE:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_WINNER_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        RR_colorCopy(col, g_menu_text_color);
        RR_textDraw("Try this code:", 40.0f, 60.0f, col, FONT_LARGE, 1.0f);
        y = 90.0f;
        if (g_player_info.first_gang == GANG_THRASHERS || g_player_info.first_gang == GANG_THRASHERS_2) {
            RR_cheatCodeToText(g_cheat_codes[CHEAT_INSANITY], tmp);
            RR_strCopy(msg, "Unlock insanely fast bikes.");
            RR_levelUnlock(LEVEL_5, 1);
            RR_levelUnlock(LEVEL_INSANITY, 0);
        } else if (g_player_info.first_gang == GANG_RUMBLERS || g_player_info.first_gang == GANG_RUMBLERS_2) {
            RR_cheatCodeToText(g_cheat_codes[CHEAT_SCOOTER], tmp);
            RR_strCopy(msg, "Unlock scooters.");
            RR_levelUnlock(LEVEL_5, 1);
            RR_levelUnlock(LEVEL_SCOOTER, 0);
        } else {
            RR_cheatCodeToText(g_cheat_codes[CHEAT_COP_MODE], tmp);
            RR_strCopy(msg, "Be the cop.");
            RR_levelUnlock(LEVEL_5, 1);
            RR_levelUnlock(LEVEL_COP_MODE, 0);
        }
        x = 40.0f;
        RR_buttonGlyphsDraw(tmp, x, y);
        y += 30.0f;
        RR_textDraw(msg, x, y, col, FONT_LARGE, 1.0f);
        RR_buttonHintsDraw(0, 0, " CONTINUE");
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            s_reward_page = REWARD_PAGE_CREDITS;
        }
        break;
    case REWARD_PAGE_CREDITS:
        RR_rectFill(0.0f, 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
        y = s_credits_y;
        for (i = 0; s_credits[i].text != NULL && y <= 240.0f; i++) {
            if (y > -16.0f) {
                if (y < 29.0f) {
                    a = (y - -16.0f) * 255.0f / 45.0f;
                } else if (y > 195.0f) {
                    a = (240.0f - y) * 255.0f / 45.0f;
                } else {
                    a = 255;
                }
                if (s_credits[i].big) {
                    scale = 1.0f;
                    h = 0.0f;
                } else {
                    scale = 0.8f;
                    h = 2.0f;
                }
                RR_textDrawEx(s_credits[i].text, 30.0f, y + h, g_menu_text_color[0], g_menu_text_color[1],
                              g_menu_text_color[2], a, 0, 0, 0, 0, s_credits[i].font, 0, 0, scale);
                RR_textDrawEx(s_credits[i].text2, 155.0f, y, g_menu_text_color[0], g_menu_text_color[1],
                              g_menu_text_color[2], a, 0, 0, 0, 0, s_credits[i].font, 0, 0, 1.0f);
            }
            h = s_credits[i].font == FONT_LARGE ? 24.0f : 18.0f;
            h += h * s_credits[i].gap / 127.0f;
            y += h;
        }
        s = g_stick_y[g_racers[0].id];
        if (s > 5.0f) {
            v = s - 5.0f;
        } else if (s < -5.0f) {
            v = s + 5.0f;
        } else {
            v = 0.0f;
        }
        v = RR_clampF(v, -50.0f, 50.0f);
        if (y > -16.0f) {
            s_credits_y -= 0.3f;
        }
        if (s_credits_y < 195.0f) {
            s_credits_y += v / 10.0f;
        }
        if (y <= 74.0f) {
            RR_buttonHintsDraw(0, 0, " CONTINUE");
        }
        if (((g_menu_input[0] & MENU_INPUT_A) && y <= -16.0f) || (g_menu_input[0] & MENU_INPUT_START)) {
            s_reward_page = REWARD_PAGE_WORDS;
            s_credits_y = 240.0f;
            RR_stateRequest(GAME_STATE_TITLE);
        }
        break;
    }
}

// The options pages' text and the buttons for it, used only from .data (still asm).
const char s_str_options_control_setup[] = "Control Setup";
const char s_str_options_show_team_credits[] = "Show Team Credits";
const char s_str_options_elsewhere[] = "  Elsewhere:";
const char s_str_options_in_game[] = "  In Game:";
const char s_str_options_music_volume[] = "Music Volume";
const char s_str_options_game_resolution[] = "Game Resolution:";
const char s_str_controls_wheel_jam[] = "      Wheel Jam";
const char s_str_controls_weapon_select[] = "Weapon Select";
const char s_str_controls_kick[] = "Kick";
const char s_str_controls_backhand[] = "Backhand";
const char s_str_controls_punch[] = "Punch";
const char s_str_controls_steal_weapon_2[] = "while fist selected)";
const char s_str_controls_steal_weapon[] = "Steal Weapon (Tap";
const char s_str_controls_taunt[] = "Taunt";
const char s_str_controls_wheelie[] = "Wheelie";
const char s_str_controls_brake[] = "      Brake";
const char s_str_controls_accelerate[] = "Accelerate";
const char s_str_controls_steer[] = "  Steer with Control Stick";
const char s_str_controls_glyphs_wheel_jam[] = "v&>";
const char s_str_controls_glyph_c_up[] = "^";
const char s_str_controls_glyph_c_left[] = "<";
const char s_str_controls_glyph_c_down[] = "v";
const char s_str_controls_glyph_c_right[] = ">";
const char s_str_controls_glyph_l[] = "L";
const char s_str_a[] = "A";
const char s_str_controls_glyphs_brake[] = "R|B";
const char s_str_controls_glyph_z[] = "Z";

// The options: the main menu itself, music volume and resolution, the credits and the list of controls.
void RR_optionsMenuRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 x = 0.0f;
    f32 y = 0.0f;
    s32 i;
    char **name;
    u8 **glyphs;
    u8 col[4];
    u8 buf[40];
    f32 pos, h, s, scale, vx, vy;
    u8 a;

    s_preview_track_map = 1;
    g_noncop_count = 11;
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    switch (s_options_page) {
    case OPTIONS_PAGE_MAIN:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_MAIN_MENU, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        if (g_menu_cursor == 0) {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MENU_THRASH, sx * 156.0f, sy * 99.5f, 0.0f, 0, 0, sx, sy,
                          s_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        }
        if (g_menu_cursor == 1) {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MENU_MULTIPLAYER, sx * 178.0f, sy * 124.5f, 0.0f, 0, 0, sx, sy,
                          s_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        }
        if (g_menu_cursor == 2) {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MENU_BIG_GAME, sx * 162.0f, sy * 148.5f, 0.0f, 0, 0, sx, sy,
                          s_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        }
        if (g_menu_cursor == 3) {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MENU_OPTIONS, sx * 157.0f, sy * 172.0f, 0.0f, 0, 0, sx, sy,
                          s_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        }
        if (g_menu_input[0] & MENU_INPUT_A) {
            if (g_menu_cursor == 0) {
                RR_stateRequest(GAME_STATE_RACE_SETUP);
            } else if (g_menu_cursor == 1) {
                RR_stateRequest(GAME_STATE_MULTI_SETUP);
            } else if (g_menu_cursor == 2) {
                g_race_index = 0;
                g_race_shown = -1;
                RR_stateRequest(GAME_STATE_GAME_SELECT);
            } else if (g_menu_cursor == 3) {
                s_options_page = OPTIONS_PAGE_SETTINGS;
                g_menu_cursor = 0;
            } else if (g_menu_cursor == 5) {
                RR_stateRequest(0x24);
            }
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_B) {
            RR_stateRequest(g_state_links[GAME_STATE_MAIN_MENU].alt);
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_START) {
            if (g_menu_cursor == 0) {
                RR_stateRequest(GAME_STATE_RACE_SETUP);
            } else if (g_menu_cursor == 1) {
                RR_stateRequest(GAME_STATE_MULTI_SETUP);
            } else if (g_menu_cursor == 2) {
                g_race_index = 0;
                g_race_shown = -1;
                RR_stateRequest(GAME_STATE_GAME_SELECT);
            } else if (g_menu_cursor == 3) {
                s_options_page = OPTIONS_PAGE_SETTINGS;
                g_menu_cursor = 0;
            }
            g_menu_cursor = 0;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        if (g_menu_cursor < 0) {
            g_menu_cursor = 3;
        } else if (g_menu_cursor > 3) {
            g_menu_cursor = 0;
        }
        break;
    case OPTIONS_PAGE_SETTINGS:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_OPTIONS_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor--;
            if (g_menu_cursor == 1) {
                g_menu_cursor = 0;
            }
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
            if (g_menu_cursor == 1) {
                g_menu_cursor = 2;
            }
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 5);
        if (g_menu_input[0] & MENU_INPUT_LEFT) {
            switch (g_menu_cursor) {
            case 0:
                if (g_low_memory == 0 && g_resize_clear_frames == 0) {
                    g_resolution--;
                }
                break;
            case 2:
                g_music_volume_race--;
                break;
            case 3:
                g_music_volume_menu--;
                break;
            }
            g_resolution = RR_wrapI(g_resolution, RESOLUTION_NORMAL, RESOLUTION_HIGH);
            g_music_volume_race = RR_wrapI(g_music_volume_race, 0, 10);
            g_music_volume_menu = RR_wrapI(g_music_volume_menu, 0, 10);
        } else if (g_menu_input[0] & MENU_INPUT_RIGHT) {
            switch (g_menu_cursor) {
            case 0:
                if (g_low_memory == 0 && g_resize_clear_frames == 0) {
                    g_resolution++;
                }
                break;
            case 2:
                g_music_volume_race++;
                break;
            case 3:
                g_music_volume_menu++;
                break;
            }
            g_resolution = RR_wrapI(g_resolution, RESOLUTION_NORMAL, RESOLUTION_HIGH);
            g_music_volume_race = RR_wrapI(g_music_volume_race, 0, 10);
            g_music_volume_menu = RR_wrapI(g_music_volume_menu, 0, 10);
        }
        for (i = 0; s_options_lines[i].text != NULL; i++) {
            MenuLine *o = &s_options_lines[i];

            if (o->x > 0.0f) {
                x = o->x;
            } else {
                x -= o->x;
            }
            if (o->y > 0.0f) {
                y = o->y;
            } else {
                y -= o->y;
            }
            buf[0] = 0;
            switch (i) {
            case 0:
                switch (g_resolution) {
                case RESOLUTION_NORMAL:
                default:
                    sprintf(buf, "Normal");
                    break;
                case RESOLUTION_WIDE:
                    sprintf(buf, "Wide");
                    break;
                case RESOLUTION_LETTERBOX:
                    sprintf(buf, "Letterbox");
                    break;
                case RESOLUTION_HIGH:
                    sprintf(buf, "High Res");
                    break;
                }
                break;
            case 2:
                sprintf(buf, "%d", g_music_volume_race);
                break;
            case 3:
                sprintf(buf, "%d", g_music_volume_menu);
                break;
            }
            RR_colorCopy(col, i != g_menu_cursor ? o->color : o->cursor_color);
            if (o->text[0]) {
                RR_textDraw(o->text, x, y, col, o->font, o->scale);
            }
            if (buf[0]) {
                vx = o->value_x > 0.0f ? o->value_x : x - o->value_x;
                vy = o->value_y > 0.0f ? o->value_y : y - o->value_y;
                RR_textDraw(buf, vx, vy, col, o->font, o->scale);
            }
        }
        RR_buttonHintsDraw(0, " BACK", 0);
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_B)) {
            s_options_page = OPTIONS_PAGE_MAIN;
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_A) {
            if (g_menu_cursor == 4) {
                s_options_page = OPTIONS_PAGE_CREDITS;
                g_menu_cursor = 0;
            } else if (g_menu_cursor == 5) {
                s_options_page = OPTIONS_PAGE_CONTROLS;
                g_menu_cursor = 0;
            }
        }
        break;
    case OPTIONS_PAGE_CREDITS:
        RR_rectFill(0.0f, 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
        pos = s_credits_y;
        for (i = 0; s_credits[i].text != NULL && pos <= 240.0f; i++) {
            if (pos > -16.0f) {
                if (pos < 29.0f) {
                    a = (pos - -16.0f) * 255.0f / 45.0f;
                } else if (pos > 195.0f) {
                    a = (240.0f - pos) * 255.0f / 45.0f;
                } else {
                    a = 255;
                }
                if (s_credits[i].big) {
                    scale = 1.0f;
                    h = 0.0f;
                } else {
                    scale = 0.8f;
                    h = 2.0f;
                }
                RR_textDrawEx(s_credits[i].text, 30.0f, pos + h, g_menu_text_color[0], g_menu_text_color[1],
                              g_menu_text_color[2], a, 0, 0, 0, 0, s_credits[i].font, 0, 0, scale);
                RR_textDrawEx(s_credits[i].text2, 155.0f, pos, g_menu_text_color[0], g_menu_text_color[1],
                              g_menu_text_color[2], a, 0, 0, 0, 0, s_credits[i].font, 0, 0, 1.0f);
            }
            h = s_credits[i].font == FONT_LARGE ? 24.0f : 18.0f;
            h += h * s_credits[i].gap / 127.0f;
            pos += h;
        }
        // y is reused for the stick from here (the ROM keeps both in one register).
        s = g_stick_y[g_racers[0].id];
        if (s > 5.0f) {
            y = s - 5.0f;
        } else if (s < -5.0f) {
            y = s + 5.0f;
        } else {
            y = 0.0f;
        }
        y = RR_clampF(y, -50.0f, 50.0f);
        if (pos > -16.0f) {
            s_credits_y -= 0.3f;
        }
        if (s_credits_y < 195.0f) {
            s_credits_y += y / 10.0f;
        }
        if (pos <= 74.0f) {
            RR_buttonHintsDraw(0, 0, " CONTINUE");
        }
        if (g_menu_input[0] & (MENU_INPUT_B | MENU_INPUT_A)) {
            s_options_page = OPTIONS_PAGE_SETTINGS;
            g_menu_cursor = 0;
            s_credits_y = 240.0f;
        } else if (g_menu_input[0] & MENU_INPUT_START) {
            s_options_page = OPTIONS_PAGE_MAIN;
            g_menu_cursor = 0;
            s_credits_y = 240.0f;
        }
        break;
    case OPTIONS_PAGE_CONTROLS:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_OPTIONS_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        RR_strCopy(buf, "Controls");
        glyphs = s_control_buttons;
        RR_textDraw(buf, 40.0f, 58.0f, g_pulse_color, FONT_LARGE, 0.95f);
        x = 40.0f;
        y = 80.0f;
        for (i = 0, name = s_control_names; *name != NULL; name++, i++) {
            RR_buttonGlyphsDraw(glyphs[i], x, y);
            RR_textDraw(*name, x + 20.0f, y + 2.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
            y += 18.0f;
            if (i == 6) {
                y -= 3.0f;
            } else if (i == 7) {
                x = 160.0f;
                y = 98.0f;
            }
        }
        RR_buttonHintsDraw(0, 0, " DONE");
        if (g_menu_input[0] & (MENU_INPUT_B | MENU_INPUT_A)) {
            s_options_page = OPTIONS_PAGE_SETTINGS;
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_START) {
            s_options_page = OPTIONS_PAGE_MAIN;
            g_menu_cursor = 0;
        }
        break;
    }
    RR_cheatInput();
}

// The track preview: with s_preview_track_map == 0 the arena's picture (sprite s_preview_sprite) on two
// shadow bars; otherwise the 3D track map on the menu background, turning towards
// g_track_map_angle_goal. Loads the model first if g_object_insts is still empty.
void RR_trackPreviewDraw(void) {
    f32 sx = 320.0f / g_screen_width;
    f32 sy = 240.0f / g_screen_height;
    f32 w;
    f32 h;
    f32 x;
    f32 y;
    f32 bw;
    f32 bh;
    Inst *a;
    Xform *xf;
    Vec3f pos[4]; // only pos[0] is used; the ROM's frame has room for four
    Vec3f rot;
    Vec3f at;
    Vec3f eye;
    Vec3f up;
    f32 rgba[4];

    if (s_preview_track_map == 0) {
        w = sx * 120.0f;
        h = sy * 86.0f;
        x = sx * 190.0f;
        y = sy * 125.0f;
        bh = sy * 5.0f;
        bw = sx * 5.0f;
        rgba[0] = 0.0f;
        rgba[1] = 0.0f;
        rgba[2] = 0.0f;
        rgba[3] = 0.5f;
        RR_boxQueue(x + w * 0.5, y - h * 0.5 + bh, bw, h, rgba);
        RR_boxQueue(x - w * 0.5 + bw, y + h * 0.5, w - bw, bh, rgba);
        RR_spriteDraw(g_ui_sprites, s_preview_sprite, x, y, 0.0f, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        return;
    }
    a = g_object_insts;
    if (a == NULL) {
        RR_instAddMenuMap();
        a = g_object_insts;
        if (a == NULL) {
            return;
        }
    }
    if (s_preview_track_map == 0) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 220.0f, sy * 130.0f, 0.0f, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        return;
    }
    if (s_track_map_stale) {
        RR_trackMapBuild();
        a = g_object_insts;
        s_track_map_stale = 0;
    }
    up.x = 0.0f;
    up.y = 0.0f;
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = 0.0f;
    eye.y = 0.0f;
    up.z = 1.0f;
    eye.z = s_track_map_eye_z;
    RR_envColorWhite();
    RR_viewSetLayout(SPLIT_SCREEN_1_VIEW);
    pos[0].x = 0.0f;
    eye.x = s_track_map_eye_x;
    pos[0].y = 50.0f;
    pos[0].z = -100.0f;
    RR_viewSelect(0, 0, 0);
    RR_viewUseCamera(0);
    RR_viewSetFov(40.0f);
    RR_viewSetFar(300.0f);
    RR_viewSetAspect(1.333f);
    RR_viewCameraSet(&eye, &at, &up, 0);
    RR_viewBasisFromCamera(0);
    RR_viewBuildMatrices();
    rot.x = 0.0f;
    rot.y = 0.0f;
    rot.z = s_track_map_angle + RR_angleDiff(g_track_map_angle_goal, s_track_map_angle) * 0.05f;
    xf = a->model->xform;
    s_track_map_angle = rot.z;
    RR_eulerToQuat(&rot, &xf->rot);
    RR_vec3Zero(&pos[0]);
    RR_vec3Copy(&pos[0], &a->model->xform->pos);
    RR_modelDraw(a->model, 0);
    RR_trackMapDraw(&pos[0], &a->model->xform->rot);
}

// The four models of the g_object_insts list, loaded first if it is still empty: the first in the
// middle, the other three on a circle around it, all turning with g_state_time.
void RR_rewardSceneDraw(void) {
    Inst *a;
    Inst *b;
    Inst *c;
    Inst *d;
    Vec3f pos;
    Vec3f euler;
    Vec3f at;
    Vec3f eye;
    Vec3f up;
    f32 ang;
    f32 zero;
    f32 r0;
    f32 a1;
    f32 a2;

    if (g_object_insts == NULL) {
        RR_instAddTrophy();
        RR_instAddMoney();
        RR_instAddMoney();
        RR_instAddMoney();
    }
    a = g_object_insts;
    if (a != NULL) {
        b = a->next;
        zero = 0.0f;
        ang = g_state_time * 0.9f;
        c = b->next;
        d = c->next;
        pos.z = zero;
        pos.y = zero;
        pos.x = zero;
        up.x = zero;
        up.y = zero;
        up.z = 1.0f;
        at.x = zero;
        at.y = zero;
        at.z = zero;
        eye.y = zero;
        eye.z = 2.0f;
        RR_envColorWhite();
        RR_viewSetLayout(SPLIT_SCREEN_1_VIEW);
        eye.x = 5.0f;
        RR_viewSelect(0, 0, 0);
        RR_viewUseCamera(0);
        RR_viewSetFov(40.0f);
        RR_viewSetFar(300.0f);
        RR_viewSetAspect(1.333f);
        RR_viewCameraSet(&eye, &at, &up, 0);
        RR_viewBasisFromCamera(0);
        RR_viewBuildMatrices();
        euler.x = zero;
        euler.y = zero;
        euler.z = -ang;
        RR_eulerToQuat(&euler, &a->model->xform->rot);
        euler.z = ang + 1.5707964f;
        RR_eulerToQuat(&euler, &b->model->xform->rot);
        euler.z = ang + 1.5707964f + 2.0941856f;
        RR_eulerToQuat(&euler, &c->model->xform->rot);
        euler.z = ang + 1.5707964f + 4.18878f;
        RR_eulerToQuat(&euler, &d->model->xform->rot);
        pos.x = zero;
        pos.y = zero;
        pos.z = -70.0f;
        RR_vec3Copy(&pos, &a->model->xform->pos);
        r0 = 90.0f;
        pos.x = __cosf(ang) * r0;
        pos.y = __sinf(ang) * r0;
        pos.z = -80.0f;
        RR_vec3Copy(&pos, &b->model->xform->pos);
        a1 = ang + 2.0941856f;
        pos.x = __cosf(a1) * r0;
        pos.y = __sinf(a1) * r0;
        pos.z = -80.0f;
        RR_vec3Copy(&pos, &c->model->xform->pos);
        a2 = ang + 4.18878f;
        pos.x = __cosf(a2) * r0;
        pos.y = __sinf(a2) * r0;
        pos.z = -80.0f;
        RR_vec3Copy(&pos, &d->model->xform->pos);
        RR_modelDraw(a->model, 0);
        RR_modelDraw(b->model, 0);
        RR_modelDraw(c->model, 0);
        RR_modelDraw(d->model, 0);
    }
}

// Split-screen line-up of n bikes, each with its rider (n = -1: one 2:1 view).
// The bikes come from g_bike_insts and the riders from g_rider_insts; each pair turns with
// g_frame_count, the rider kept in place by the bike's seat.
void RR_bikeLineupDraw(s32 n, Vec3f *unused, f32 dist) {
    Vec3f offs[4];
    Vec3f rot;
    Vec3f at;
    Vec3f eye;
    Vec3f up;
    f32 aspect = 1.333f;
    Inst *bike;
    Inst *rider;
    s32 i;
    Xform *bike_xform;
    Xform *rider_xform;

    up.x = 0.0f;
    up.y = 0.0f;
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = 0.0f;
    eye.y = 0.0f;
    eye.z = 0.0f;
    up.z = 1.0f;
    RR_envColorWhite();
    switch (n) {
        case -1:
            RR_viewSetLayout(SPLIT_SCREEN_2_VIEWS);
            aspect = 2.6666f;
            eye.x = 5.0f;
            offs[0].x = 0.0f;
            offs[0].y = 0.0f;
            offs[0].z = -100.0f;
            n = 1;
            break;
        case 1:
            RR_viewSetLayout(SPLIT_SCREEN_1_VIEW);
            eye.x = 5.0f;
            offs[0].x = 0.0f;
            offs[0].y = 50.0f;
            offs[0].z = -100.0f;
            // Dead: dist isn't read again, and the test leaves no code. Inferred from the ROM keeping
            // dist in $f20 and loading 1.333f late; the exact condition and body are guesses.
            if (dist == 0.0f) {
                dist = 100.0f;
            }
            aspect = 1.333f;
            break;
        case 2:
            RR_viewSetLayout(SPLIT_SCREEN_2_VIEWS);
            aspect = 2.6666f;
            eye.x = 4.0f;
            offs[0].x = 0.0f;
            offs[0].y = 0.0f;
            offs[0].z = -80.0f;
            offs[1].x = 0.0f;
            offs[1].y = 0.0f;
            offs[1].z = -40.0f;
            break;
        case 3:
        case 4:
            RR_viewSetLayout(SPLIT_SCREEN_4_VIEWS);
            aspect = 1.3333f;
            eye.x = 5.0f;
            offs[0].x = 0.0f;
            offs[0].y = 20.0f;
            offs[0].z = -120.0f;
            offs[1].x = 0.0f;
            offs[1].y = -20.0f;
            offs[1].z = -120.0f;
            offs[2].x = 0.0f;
            offs[2].y = 20.0f;
            offs[2].z = -60.0f;
            offs[3].x = 0.0f;
            offs[3].y = -20.0f;
            offs[3].z = -60.0f;
            break;
    }
    bike = g_bike_insts;
    rider = g_rider_insts;
    for (i = 0; i < n; i++) {
        RR_viewSelect(i, 0, 0);
        RR_viewUseCamera(i);
        RR_viewSetFov(40.0f);
        RR_viewSetFar(8.0f);
        RR_viewSetAspect(aspect);
        RR_viewCameraSet(&eye, &at, &up, i);
        RR_viewBasisFromCamera(i);
        RR_viewBuildMatrices();
        rot.x = 0.0f;
        rot.y = 0.0f;
        rot.z = g_frame_count * 0.01;
        RR_eulerToQuat(&rot, &bike->model->xform->rot);
        RR_eulerToQuat(&rot, &rider->model->xform->rot);
        RR_vec3Copy(&offs[i], &bike->model->xform->pos);
        rider_xform = rider->model->xform;
        bike_xform = bike->model->xform;
        rider_xform->pos.x = bike_xform->pos.x + __cosf(rot.z) * s_bike_param_table[bike->index].rider_x * 100.0f;
        rider_xform = rider->model->xform;
        bike_xform = bike->model->xform;
        rider_xform->pos.y = bike_xform->pos.y + __sinf(rot.z) * s_bike_param_table[bike->index].rider_x * 100.0f;
        if (rider->owner.rider->kind == RIDER_KIND_SPORT) {
            rider->model->xform->pos.z = bike->model->xform->pos.z + s_bike_param_table[bike->index].rider_height * 100.0f + s_preview_rider_z - 6.0f;
        } else {
            rider->model->xform->pos.z = bike->model->xform->pos.z + s_bike_param_table[bike->index].rider_height * 100.0f + s_preview_rider_z + 3.0f;
        }
        RR_modelDraw(bike->model, 0);
        RR_modelDrawSkin(rider->model, 0);
        bike = bike->next;
        rider = rider->next;
    }
}

// The race setup's labels, used only from .data (still asm).
const char s_str_setup_options[] = "Options";
const char s_str_setup_race[] = "Race:";
const char s_str_setup_level[] = "Level:";
const char s_str_setup_cop_mode[] = "Cop Mode";
const char s_str_setup_insanity[] = "Insanity";
const char s_str_setup_scooter[] = "Scooter";
const char s_str_setup_level_5[] = "5";
const char s_str_setup_level_4[] = "4";
const char s_str_setup_level_3[] = "3";
const char s_str_setup_level_2[] = "2";
const char s_str_setup_level_1[] = "1";

// Name, then Acceleration / Handling / Durability bars of bike g_shop_bike.bike at (x, y).
void RR_bikeStatsDraw(f32 x, f32 y) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 w;

    RR_textDraw(s_bike_names[g_shop_bike.bike], x - 5.0f, y - 24.0f, g_highlight_color, FONT_LARGE, 0.9f);

    RR_textDraw("Acceleration", x, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
    w = s_bike_stats[g_shop_bike.bike][0] * 0.7f * sx;
    RR_boxQueue(x * sx, (y + 16.0f) * sy, w * sx, 6.0f * sy, s_bike_stat_color);
    RR_boxQueue((x + 2.0f) * sx, (y + 18.0f) * sy, w * sx, 6.0f * sy, g_legal_bg_color);

    RR_textDraw("Handling", x, y + 26.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    w = s_bike_stats[g_shop_bike.bike][1] * 0.7f * sx;
    RR_boxQueue(x * sx, (y + 42.0f) * sy, w * sx, 6.0f * sy, s_bike_stat_color);
    RR_boxQueue((x + 2.0f) * sx, (y + 44.0f) * sy, w * sx, 6.0f * sy, g_legal_bg_color);

    RR_textDraw("Durability", x, y + 52.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    w = s_bike_stats[g_shop_bike.bike][2] * 0.7f * sx;
    RR_boxQueue(x * sx, (y + 68.0f) * sy, w * sx, 6.0f * sy, s_bike_stat_color);
    RR_boxQueue((x + 2.0f) * sx, (y + 70.0f) * sy, w * sx, 6.0f * sy, g_legal_bg_color);
}

// GAME_STATE_RACE_SETUP: the race's setup (level, race, opponents, cops, traffic, pedestrians) beside a
// preview of the bike, then the bike and skin to race with; " RACE" starts it.
void RR_raceSetupRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    u8 color[4];
    u8 buf[32];
    s32 dir = 1;
    s32 i;
    f32 x;
    f32 y;
    f32 lx;
    f32 top;
    f32 vx;
    f32 vy;
    MenuLine *p;

    RR_cheatInput();
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_HEADING, sx * 229.0f, sy * 35.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    if (g_cheats[CHEAT_ALL_LEVELS]) {
        for (i = 0; i < 15; i++) {
            g_levels_unlocked[i] = 1;
        }
        g_cheats[CHEAT_COP_MODE] = 1;
    } else if (g_cheats[CHEAT_COP_MODE]) {
        RR_levelUnlock(LEVEL_COP_MODE, 0);
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_INSANITY]) {
        RR_levelUnlock(LEVEL_INSANITY, 0);
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_SCOOTER]) {
        RR_levelUnlock(LEVEL_SCOOTER, 1);
    } else if (g_cheats[CHEAT_LEVEL_5]) {
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_LEVEL_4]) {
        RR_levelUnlock(LEVEL_4, 1);
    } else if (g_cheats[CHEAT_LEVEL_3]) {
        RR_levelUnlock(LEVEL_3, 1);
    } else if (g_cheats[CHEAT_LEVEL_2]) {
        RR_levelUnlock(LEVEL_2, 1);
    }
    switch (s_setup_page) {
    case SETUP_PAGE_OPTIONS:
        switch (g_menu_cursor) {
        case 0:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_level_choice++;
                dir = 1;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_level_choice--;
                dir = -1;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            break;
        case 1:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_WRAP;
                g_race_index++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_WRAP;
                g_race_index--;
            }
            break;
        case 2:
            break;
        case 3:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_setup_skill++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_setup_skill--;
            }
            break;
        case 4:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_opponents++;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_opponents--;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            if (s_setup_opponents == SETUP_OPPONENTS_LOTS && s_setup_cops == SETUP_AMOUNT_LOTS) {
                s_setup_cops = SETUP_AMOUNT_SOME;
            }
            break;
        case 5:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_setup_cops++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_setup_cops--;
            }
            if (s_setup_opponents == SETUP_OPPONENTS_LOTS && s_setup_cops == SETUP_AMOUNT_LOTS) {
                s_setup_opponents = SETUP_OPPONENTS_SOME;
            }
            break;
        case 6:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_traffic++;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_traffic--;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            if (s_setup_traffic == SETUP_AMOUNT_LOTS && s_setup_peds == SETUP_AMOUNT_LOTS) {
                s_setup_peds = SETUP_AMOUNT_SOME;
            }
            break;
        case 7:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_peds++;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_peds--;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            if (s_setup_peds == SETUP_AMOUNT_LOTS && s_setup_traffic == SETUP_AMOUNT_LOTS) {
                s_setup_traffic = SETUP_AMOUNT_SOME;
            }
            break;
        }
        if (s_setup_changed != SETUP_CHANGED_NO) {
            if (s_setup_changed == SETUP_CHANGED_CLAMP) {
                s_level_choice = RR_clampI(s_level_choice, 0, 7);
                while (g_levels_unlocked[s_level_choices[s_level_choice].level] == 0) {
                    s_level_choice += dir;
                    s_level_choice = RR_wrapI(s_level_choice, 0, 7);
                }
                g_cur_level = s_level_choices[s_level_choice].level;
                g_game_mode = s_level_choices[s_level_choice].mode;
                g_race_index = RR_clampI(g_race_index, 0, g_level_race_counts[g_cur_level] - 1);
                s_setup_skill = RR_clampI(s_setup_skill, SETUP_SKILL_EASIEST, SETUP_SKILL_TOUGHEST);
                if (s_level_choices[s_level_choice].level == LEVEL_INSANITY) {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_SOME);
                } else if (s_level_choices[s_level_choice].level == LEVEL_SCOOTER) {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_SOME);
                } else {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_LOTS);
                }
                s_setup_cops = RR_clampI(s_setup_cops, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_setup_traffic = RR_clampI(s_setup_traffic, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_setup_peds = RR_clampI(s_setup_peds, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
            } else {
                s_level_choice = RR_wrapI(s_level_choice, 0, 7);
                while (g_levels_unlocked[s_level_choices[s_level_choice].level] == 0) {
                    s_level_choice += dir;
                    s_level_choice = RR_wrapI(s_level_choice, 0, 7);
                }
                g_cur_level = s_level_choices[s_level_choice].level;
                g_game_mode = s_level_choices[s_level_choice].mode;
                g_race_index = RR_wrapI(g_race_index, 0, g_level_race_counts[g_cur_level] - 1);
                s_setup_skill = RR_wrapI(s_setup_skill, SETUP_SKILL_EASIEST, SETUP_SKILL_TOUGHEST);
                if (s_level_choices[s_level_choice].level == LEVEL_INSANITY) {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_SOME);
                } else if (s_level_choices[s_level_choice].level == LEVEL_SCOOTER) {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_SOME);
                } else {
                    s_setup_opponents = RR_clampI(s_setup_opponents, SETUP_OPPONENTS_FEW, SETUP_OPPONENTS_LOTS);
                }
                s_setup_cops = RR_wrapI(s_setup_cops, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_setup_traffic = RR_wrapI(s_setup_traffic, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_setup_peds = RR_clampI(s_setup_peds, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
            }
            switch (s_setup_skill) {
            case SETUP_SKILL_EASIEST:
                g_opponent_skill = 0.0f;
                break;
            case SETUP_SKILL_EASY:
                g_opponent_skill = 0.25f;
                break;
            case SETUP_SKILL_TOUGHER:
                g_opponent_skill = 0.75f;
                break;
            case SETUP_SKILL_TOUGHEST:
                g_opponent_skill = 1.0f;
                break;
            case SETUP_SKILL_AVERAGE:
            default:
                g_opponent_skill = 0.5f;
                break;
            }
            switch (s_setup_opponents) {
            case SETUP_OPPONENTS_FEW:
                g_noncop_count = 5;
                break;
            case SETUP_OPPONENTS_SOME:
                g_noncop_count = 8;
                break;
            case SETUP_OPPONENTS_LOTS:
                if (g_low_memory) {
                    g_noncop_count = 10;
                } else {
                    g_noncop_count = 11;
                }
                break;
            case 3:
                if (g_bike_pool_size > 12) {
                    g_noncop_count = 12;
                } else {
                    s_setup_opponents = SETUP_OPPONENTS_LOTS;
                    g_noncop_count = 2;
                }
                break;
            }
            switch (s_setup_cops) {
            case SETUP_AMOUNT_NONE:
                g_cop_count = 0;
                s_cops_per_km = 0.0f;
                break;
            case SETUP_AMOUNT_FEW:
                g_cop_count = 1;
                s_cops_per_km = 0.2f;
                break;
            case SETUP_AMOUNT_SOME:
                g_cop_count = 2;
                s_cops_per_km = 0.25f;
                break;
            case SETUP_AMOUNT_LOTS:
                g_cop_count = 3;
                s_cops_per_km = 1.0f;
                break;
            }
            if (g_noncop_count + g_cop_count > g_bike_pool_size) {
                g_cop_count = g_bike_pool_size - g_noncop_count;
            }
            switch (s_setup_peds) {
            case SETUP_AMOUNT_NONE:
                s_peds_per_km = 0.0f;
                break;
            case SETUP_AMOUNT_FEW:
                s_peds_per_km = 1.0f;
                break;
            case SETUP_AMOUNT_SOME:
                s_peds_per_km = !g_low_memory ? 2.5f : 1.5f;
                break;
            case SETUP_AMOUNT_LOTS:
                if (g_low_memory) {
                    s_peds_per_km = 2.25f;
                } else {
                    s_peds_per_km = 3.0f;
                }
                break;
            }
            switch (s_setup_traffic) {
            case SETUP_AMOUNT_NONE:
                s_traffic_per_km = 0.0f;
                break;
            case SETUP_AMOUNT_FEW:
                s_traffic_per_km = 1.5f;
                break;
            case SETUP_AMOUNT_SOME:
                s_traffic_per_km = !g_low_memory ? 5.0f : 2.5f;
                break;
            case SETUP_AMOUNT_LOTS:
                if (g_low_memory) {
                    s_traffic_per_km = 4.0f;
                } else {
                    s_traffic_per_km = 9.0f;
                }
                break;
            }
            if (g_cur_level >= LEVEL_SCOOTER) {
                if (g_cur_level == LEVEL_SCOOTER) {
                    g_race_setup.type = PROFILE_TYPE_SCOOTER;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_THRASH;
                    g_race_setup.track = s_scooter_tracks[g_race_index];
                } else if (g_cur_level == LEVEL_INSANITY) {
                    g_race_setup.type = PROFILE_TYPE_INSANITY;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_THRASH;
                    g_race_setup.track = s_insanity_tracks[g_race_index];
                } else if (g_cur_level == LEVEL_COP_MODE) {
                    g_race_setup.type = PROFILE_TYPE_LEVEL_5;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_COP;
                    g_race_setup.track = s_cop_mode_tracks[g_race_index];
                }
            } else {
                g_race_setup = s_level_races[g_cur_level][g_race_index];
            }
            g_track_index = g_race_track = g_race_setup.track;
            s_track_length = RR_routeLength(&g_routes[g_track_index]);
            RR_strCopyN(s_track_name, g_routes[g_track_index].name, 0x18);
            s_track_map_stale = 1;
            s_setup_changed = SETUP_CHANGED_NO;
            g_race_shown = g_race_index;
            g_race_setup.traffic_per_km = s_traffic_per_km;
            g_race_setup.peds_per_km = s_peds_per_km;
            g_race_setup.cops_per_km = s_cops_per_km;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 7);
        RR_menuSlideUpdate();
        if (g_menu_cursor >= 2) {
            s_setup_slide -= s_setup_slide * s_setup_slide_rate;
            if (s_setup_slide < 0.001f) {
                s_setup_slide = 0.0f;
            }
        } else {
            s_setup_slide += s_setup_slide_rate;
            if (s_setup_slide > 1.0f) {
                s_setup_slide = 1.0f;
            }
        }
        x = y = top = 0.0f;
        for (i = 0; g_menu_cursor < 2 ? i < 3 : s_setup_lines[i].text != NULL; i++) {
            p = &s_setup_lines[i];
            if (p->x > 0.0f) {
                x = p->x;
            } else {
                x -= p->x;
            }
            if (p->y > 0.0f) {
                y = p->y;
            } else {
                y -= p->y;
            }
            if (i >= 3) {
                lx = x + s_setup_slide_x * s_setup_slide;
            } else {
                lx = x + s_menu_slide_x_max * s_menu_slide;
            }
            buf[0] = 0;
            switch (i) {
            case 0:
                sprintf(buf, "%s", s_level_choices[s_level_choice].name);
                break;
            case 1:
                sprintf(buf, "%d", g_race_index + 1);
                break;
            case 2:
                break;
            case 3:
                switch (s_setup_skill) {
                case SETUP_SKILL_EASIEST:
                    RR_strCopy(buf, "Easiest Opponents");
                    break;
                case SETUP_SKILL_EASY:
                    RR_strCopy(buf, "Easy Opponents");
                    break;
                case SETUP_SKILL_AVERAGE:
                    RR_strCopy(buf, "Average Opponents");
                    break;
                case SETUP_SKILL_TOUGHER:
                    RR_strCopy(buf, "Tougher Opponents");
                    break;
                case SETUP_SKILL_TOUGHEST:
                    RR_strCopy(buf, "Toughest Opponents");
                    break;
                }
                break;
            case 4:
                switch (s_setup_opponents) {
                case SETUP_OPPONENTS_FEW:
                    RR_strCopy(buf, "A Few Opponents");
                    break;
                case SETUP_OPPONENTS_SOME:
                    RR_strCopy(buf, "Some Opponents");
                    break;
                case SETUP_OPPONENTS_LOTS:
                    RR_strCopy(buf, "Lots of Opponents");
                    break;
                }
                break;
            case 5:
                switch (s_setup_cops) {
                case SETUP_AMOUNT_NONE:
                    RR_strCopy(buf, "No Cops");
                    break;
                case SETUP_AMOUNT_FEW:
                    RR_strCopy(buf, "A Few Cops");
                    break;
                case SETUP_AMOUNT_SOME:
                    RR_strCopy(buf, "Some Cops");
                    break;
                case SETUP_AMOUNT_LOTS:
                    RR_strCopy(buf, "Too Many Cops");
                    break;
                }
                break;
            case 6:
                switch (s_setup_traffic) {
                case SETUP_AMOUNT_NONE:
                    RR_strCopy(buf, "No Traffic");
                    break;
                case SETUP_AMOUNT_FEW:
                    RR_strCopy(buf, "Light Traffic");
                    break;
                case SETUP_AMOUNT_SOME:
                    RR_strCopy(buf, "Normal Traffic");
                    break;
                case SETUP_AMOUNT_LOTS:
                    RR_strCopy(buf, "Heavy Traffic");
                    break;
                }
                break;
            case 7:
                switch (s_setup_peds) {
                case SETUP_AMOUNT_NONE:
                    RR_strCopy(buf, "No Pedestrians");
                    break;
                case SETUP_AMOUNT_FEW:
                    RR_strCopy(buf, "A Few Pedestrians");
                    break;
                case SETUP_AMOUNT_SOME:
                    RR_strCopy(buf, "Some Pedestrians");
                    break;
                case SETUP_AMOUNT_LOTS:
                    RR_strCopy(buf, "Lots of Pedestrians");
                    break;
                }
                break;
            }
            if (i != g_menu_cursor) {
                RR_colorCopy(color, p->color);
            } else {
                RR_colorCopy(color, p->cursor_color);
            }
            if (p->text[0]) {
                RR_textDraw(p->text, lx, y, color, p->font, p->scale);
            }
            if (buf[0]) {
                vx = p->value_x > 0.0f ? p->value_x : lx - p->value_x;
                vy = p->value_y > 0.0f ? p->value_y : y - p->value_y;
                RR_textDraw(buf, vx, vy, color, p->font, p->scale);
            }
        }
        if (g_menu_cursor < 2) {
            y = 178.0f;
            RR_textDraw(s_track_name, 44.0f, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
            top = y - 3.0f;
            y += 16.0f;
            sprintf(buf, "Race length: %.2f km", s_track_length * 0.001f);
            RR_textDraw(buf, 44.0f, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
            y += 16.0f;
            RR_boxQueue(sx * 40.0f, sy * top, 148.0f, sy * (y - top + 3.0f), g_panel_color);
        }
        RR_trackPreviewDraw();
        RR_buttonHintsDraw(0, " BACK", " DONE");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_menuMapFree();
            RR_stateRequest(g_state_links[GAME_STATE_RACE_SETUP].alt);
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            s_setup_slide = 1.0f;
            s_menu_slide = 1.0f;
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            RR_menuMapFree();
            s_setup_page = SETUP_PAGE_BIKE;
            g_menu_cursor = 0;
            g_skin_picked[0] = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            s_setup_slide = 1.0f;
            s_menu_slide = 1.0f;
        }
        break;
    case SETUP_PAGE_BIKE:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_PANEL, sx * 195.0f, sy * 143.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        if (g_menu_input[0] & MENU_INPUT_RIGHT) {
            s_setup_changed = SETUP_CHANGED_CLAMP;
            g_shop_cursor++;
        } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
            s_setup_changed = SETUP_CHANGED_CLAMP;
            g_shop_cursor--;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_skin_picked[0] = 1;
            s_setup_changed = SETUP_CHANGED_WRAP;
            g_picked_skins[0]++;
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_skin_picked[0] = 1;
            s_setup_changed = SETUP_CHANGED_WRAP;
            g_picked_skins[0]--;
        }
        if (s_setup_changed != SETUP_CHANGED_NO) {
            if (s_setup_changed == SETUP_CHANGED_CLAMP) {
                g_shop_cursor = RR_clampI(g_shop_cursor, 0, s_shop_bike_counts[g_cur_level] - 1);
                if (g_cheats[CHEAT_COP_MODE]) {
                    g_picked_skins[0] = RR_clampI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
                } else {
                    g_picked_skins[0] = RR_clampI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
                }
            } else {
                g_shop_cursor = RR_wrapI(g_shop_cursor, 0, s_shop_bike_counts[g_cur_level] - 1);
                if (g_cheats[CHEAT_COP_MODE]) {
                    g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
                } else {
                    g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
                }
            }
            g_shop_bike = g_shop_bikes[g_cur_level][g_shop_cursor];
            g_picked_bikes[0] = g_shop_bike.bike;
            g_racer_bikes[0] = g_shop_bike.bike;
            if (g_skin_picked[0] == 0) {
                g_picked_skins[0] = s_default_skins[g_shop_bike.bike];
            }
        }
        g_riders->weapon_node = NULL;
        g_racer_skins[0] = g_picked_skins[0];
        if (RR_menuMapFree()) {
            if (g_bike_insts != NULL) {
                RR_instListFree(g_bike_insts);
                g_bike_insts = NULL;
            }
            if (g_rider_insts != NULL) {
                RR_instListFree(g_rider_insts);
                g_rider_insts = NULL;
            }
            RR_instAddMenuRider(g_riders, 0, g_picked_skins[0], g_shop_bike.bike);
            if (RR_instAddMenuBike(g_bikes, 0, g_shop_bike.bike)) {
                RR_bikeLineupDraw(1, &s_setup_preview_pos, s_setup_preview_dist);
            }
        }
        RR_bikeStatsDraw(40.0f, 56.0f);
        RR_buttonHintsDraw(0, " BACK", " RACE");
        if (g_menu_input[0] & MENU_INPUT_B) {
            s_setup_page = SETUP_PAGE_OPTIONS;
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            RR_instsFreeAll();
            s_setup_page = SETUP_PAGE_OPTIONS;
            RR_stateRequest(GAME_STATE_SINGLE_LOAD);
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
        }
        break;
    }
}

// GAME_STATE_GAME_SELECT: "New Game" and "Load Game" with the six save slots, or what is wrong with the
// Controller Pak (missing, changed, or corrupted: A repairs it).
void RR_gameSelectRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 y = 54.0f;
    s32 err;
    s32 i;
    f32 top;
    u8 color[4];
    char buf[40];
    s32 level;
    s32 money;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    if (g_menu_cursor == 0) {
        RR_colorCopy(color, g_pulse_color);
    } else {
        RR_colorCopy(color, g_menu_text_color);
    }
    RR_textDraw("New Game", 40.0f, y, color, FONT_LARGE, 1.0f);
    y += 24.0f;
    err = RR_pakScan();
    if (err == PAK_OK) {
        s32 full = 1;

        if (s_pak_repair != 0) {
            y += 8.0f;
            RR_textDraw("Repair Successful!", 43.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
            y += 16.0f;
            RR_textDraw("A-Button to Continue", 43.0f, y, g_highlight_color, FONT_LARGE, 1.0f);
        } else {
            s_pak_repair = 0;
            RR_colorCopy(color, g_menu_text_color);
            RR_textDraw("Load Game", 40.0f, y, color, FONT_LARGE, 1.0f);
            y += 24.0f;
            for (i = 0; i < 6; i++) {
                u32 state = RR_saveSlotInfo(i, buf, &level, &money);

                switch (state) {
                case SAVE_SLOT_NO_ROOM:
                    break;
                case SAVE_SLOT_FREE:
                    sprintf(buf, "--- Empty ---");
                    full = 0;
                    break;
                case SAVE_SLOT_USED:
                    full = 0;
                    break;
                }
                if (i == g_menu_cursor - 1) {
                    RR_colorCopy(color, g_pulse_color);
                } else {
                    RR_colorCopy(color, g_menu_text_color);
                }
                if (state != SAVE_SLOT_NO_ROOM) {
                    RR_textDraw(buf, 48.0f, y, color, FONT_SMALL_2, 1.0f);
                }
                if (state == SAVE_SLOT_USED) {
                    sprintf(buf, "Level %d", level + 1);
                    RR_levelUnlock(level, 1);
                    RR_textDraw(buf, 150.0f, y, color, FONT_SMALL_2, 1.0f);
                    sprintf(buf, "$%d", money);
                    RR_textDraw(buf, 220.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                }
                if (state == SAVE_SLOT_FREE) {
                    y += 16.0f;
                }
            }
            if (full) {
                sprintf(buf, "CONTROLLER PAK FULL");
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                sprintf(buf, (char *)s_str_pak_cannot_save);
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                if (g_pak_pages_full) {
                    sprintf(buf, "1 PAGE NEEDED TO SAVE");
                } else {
                    sprintf(buf, "1 NOTE NEEDED TO SAVE");
                }
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
            }
            RR_buttonHintsDraw(0, " BACK", " DONE");
        }
    } else {
        if (s_pak_error_delay) {
            s_pak_error_delay--;
        }
        if (g_pak_error[0] != s_pak_error_shown) {
            s_pak_error_delay = 30;
            s_pak_error_shown = g_pak_error[0];
        }
        RR_colorCopy(color, s_disabled_color);
        RR_textDraw("Load Game", 40.0f, y, color, FONT_LARGE, 1.0f);
        y += 32.0f;
        RR_colorCopy(color, g_highlight_color);
        top = y;
        if (s_pak_error_delay == 0) {
            switch (err) {
            case -1:
            case PAK_ERROR_NO_PAK:
                RR_textDraw(s_pak_none_text, 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                RR_textDraw(s_pak_cannot_save_text, 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                RR_textDraw("To Save Insert Controller Pak Now", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                s_pak_repair = 0;
                break;
            case PAK_ERROR_NEW_PAK:
                RR_textDraw(s_pak_new_text, 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                RR_textDraw("A-Button to Continue", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                s_pak_repair = 0;
                break;
            case PAK_ERROR_INVALID:
            case PAK_ERROR_ID_BROKEN:
            default:
                RR_textDraw(s_pak_corrupted_text, 43.0f, y, color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                if (s_pak_repair == 0) {
                    RR_textDraw("A-Button Repairs", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("(Saved Data May Be Lost!)", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("B-Button to Continue", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("without saving", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                } else if (s_pak_repair < 2) {
                    RR_textDraw("Repair Failed!", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("B-Button to Continue", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("without saving", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                } else {
                    RR_textDraw("Attempting Repair", 43.0f, y, color, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                }
                break;
            }
            RR_boxQueue(40.0f, top - 3.0f, 233.0f, y - top + 3.0f, g_panel_color);
            if (err != PAK_ERROR_ID_BROKEN && err != PAK_ERROR_INVALID) {
                RR_buttonHintsDraw(0, " BACK", " FWD");
            }
        }
    }
    if (s_pak_repair > 1) {
        s_pak_repair--;
    }
    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        if (err == PAK_ERROR_NO_PAK) {
            s_pak_repair = 0;
            RR_playerInfoReset(&g_player_info);
            RR_strCopy(g_player_info.name, "Player 1");
            g_player_info.money = 2000;
            g_player_info.gang = GANG_NONE;
            RR_stateRequest(GAME_STATE_NAME_ENTRY);
        } else if (err == PAK_ERROR_ID_BROKEN || err == PAK_ERROR_INVALID) {
            if (s_pak_repair == 0) {
                s_pak_repair = 15;
                RR_sfxNotice();
                RR_pakReinit();
            }
        } else if (err == PAK_OK) {
            if (s_pak_repair != 0) {
                s_pak_repair = 0;
            } else if (g_menu_cursor == 0) {
                RR_playerInfoReset(&g_player_info);
                RR_strCopy(g_player_info.name, "Player 1");
                g_player_info.money = 2000;
                g_player_info.gang = GANG_NONE;
                RR_stateRequest(GAME_STATE_NAME_ENTRY);
            } else if (g_menu_cursor > 0 && g_has_controller_pak[0]) {
                RR_saveRead(g_menu_cursor - 1, &g_player_info);
                RR_stateRequest(GAME_STATE_RACE_SELECT);
            }
        } else {
            RR_pakDetect();
        }
        g_menu_cursor = 0;
    } else if (g_menu_input[0] & MENU_INPUT_B) {
        if (err == PAK_ERROR_ID_BROKEN || err == PAK_ERROR_INVALID) {
            s_pak_repair = 0;
            RR_playerInfoReset(&g_player_info);
            RR_strCopy(g_player_info.name, "Player 1");
            g_player_info.money = 2000;
            g_player_info.gang = GANG_NONE;
            RR_stateRequest(GAME_STATE_NAME_ENTRY);
        } else {
            RR_stateRequest(g_state_links[GAME_STATE_GAME_SELECT].alt);
            g_menu_cursor = 0;
        }
    }
    if (g_menu_input[0] & MENU_INPUT_UP) {
        g_menu_cursor--;
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 6);
        if (g_menu_cursor > 0) {
            while (1) {
                if (RR_saveSlotInfo(g_menu_cursor - 1, buf, &level, &money) == SAVE_SLOT_USED) {
                    return;
                }
                g_menu_cursor--;
                g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 6);
                if (g_menu_cursor <= 0) {
                    return;
                }
            }
        }
    } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
        g_menu_cursor++;
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 6);
        if (g_menu_cursor > 0) {
            while (1) {
                if (RR_saveSlotInfo(g_menu_cursor - 1, buf, &level, &money) == SAVE_SLOT_USED) {
                    return;
                }
                g_menu_cursor++;
                g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 6);
                if (g_menu_cursor <= 0) {
                    return;
                }
            }
        }
    }
}

// The multiplayer setup's labels and what its kinds of game are about, used only from .data (still asm).
const char s_str_multi_players[] = "Players:";
const char s_str_multi_game_type[] = "Game Type:";
const char s_str_multi_about_thrash_2[] = "by any means necessary.";
const char s_str_multi_about_thrash_1[] = "Just like thrash mode. Finish first,";
const char s_str_multi_about_laps_2[] = "for more dangerous racing.";
const char s_str_multi_about_laps_1[] = "Special arena tracks,";
const char s_str_multi_about_tag_4[] = "anyone else makes them 'IT'.";
const char s_str_multi_about_tag_3[] = "If you are 'IT', crashing";
const char s_str_multi_about_tag_2[] = "Crash 'IT' for a point.";
const char s_str_multi_about_tag_1[] = "First player to three points wins.";
const char s_str_multi_about_deathmatch_4[] = "points.";
const char s_str_multi_about_deathmatch_3[] = "Knock off other players to gain";
const char s_str_multi_about_deathmatch_2[] = "Complete a lap for a point.";
const char s_str_multi_about_deathmatch_1[] = "First player to seven points wins.";
const char s_str_multi_about_ped_hunt_3[] = "the highest point total wins.";
const char s_str_multi_about_ped_hunt_2[] = "When the first player finishes,";
const char s_str_multi_about_ped_hunt_1[] = "Run over pedestrians for points.";

// Vs. mode setup: the type of game and the number of players, the race's options, and each player's
// bike and skin.
void RR_multiSetupRender(void) {
    s32 dir = -1;
    s32 all_loaded = 1;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 x = 0.0f;
    f32 y = 0.0f;
    u8 color[4];
    u8 buf[24];
    Vec3f pos;
    s32 i;
    s32 j;
    f32 line_x;
    f32 value_x;
    f32 value_y;
    f32 top;
    char **help;
    MenuLine *line;

    if (g_cheats[CHEAT_ALL_LEVELS]) {
        for (i = 0; i < 15; i++) {
            g_levels_unlocked[i] = 1;
        }
        g_cheats[CHEAT_COP_MODE] = 1;
    } else if (g_cheats[CHEAT_COP_MODE]) {
        RR_levelUnlock(LEVEL_COP_MODE, 0);
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_INSANITY]) {
        RR_levelUnlock(LEVEL_INSANITY, 0);
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_SCOOTER]) {
        RR_levelUnlock(LEVEL_SCOOTER, 1);
    } else if (g_cheats[CHEAT_LEVEL_5]) {
        RR_levelUnlock(LEVEL_5, 1);
    } else if (g_cheats[CHEAT_LEVEL_4]) {
        RR_levelUnlock(LEVEL_4, 1);
    } else if (g_cheats[CHEAT_LEVEL_3]) {
        RR_levelUnlock(LEVEL_3, 1);
    } else if (g_cheats[CHEAT_LEVEL_2]) {
        RR_levelUnlock(LEVEL_2, 1);
    }
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 0.0f;
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    switch (g_multi_page) {
    case MULTI_PAGE_GAME:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_MULTI_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        switch (g_menu_cursor) {
        case 0:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                g_game_mode++;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                g_game_mode--;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            break;
        case 1:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                g_multi_players++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                g_multi_players--;
            }
            break;
        }
        if (!(g_cont_pattern & 2)) {
            g_multi_players = RR_clampI(g_multi_players, 1, 1);
        }
        if (!(g_cont_pattern & 4)) {
            g_multi_players = RR_clampI(g_multi_players, 1, 2);
        }
        if (!(g_cont_pattern & 8)) {
            g_multi_players = RR_clampI(g_multi_players, 1, 3);
        }
        if (s_setup_changed != SETUP_CHANGED_NO) {
            if (s_setup_changed == SETUP_CHANGED_CLAMP) {
                g_game_mode = RR_clampI(g_game_mode, GAME_MODE_THRASH, GAME_MODE_TAG);
                if (g_game_mode != GAME_MODE_PED_HUNT) {
                    g_multi_players = RR_clampI(g_multi_players, 1, MAX_PLAYERS);
                } else {
                    g_multi_players = RR_clampI(g_multi_players, 1, 2);
                }
            } else {
                g_game_mode = RR_wrapI(g_game_mode, GAME_MODE_THRASH, GAME_MODE_TAG);
                if (g_game_mode != GAME_MODE_PED_HUNT) {
                    g_multi_players = RR_clampI(g_multi_players, 1, MAX_PLAYERS);
                } else {
                    g_multi_players = RR_clampI(g_multi_players, 1, 2);
                }
            }
            if (!(g_cont_pattern & 2)) {
                g_multi_players = RR_clampI(g_multi_players, 1, 1);
            }
            if (!(g_cont_pattern & 4)) {
                g_multi_players = RR_clampI(g_multi_players, 1, 2);
            }
            if (!(g_cont_pattern & 8)) {
                g_multi_players = RR_clampI(g_multi_players, 1, 3);
            }
            for (i = 0; i < 6; i++) {
                s_multi_line_enabled[i] = 1;
            }
            switch (g_game_mode) {
            case GAME_MODE_THRASH:
                s_preview_track_map = 1;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                s_multi_opponents = 1;
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 1;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_1_LAP:
                s_preview_track_map = 0;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                s_multi_opponents = 1;
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_3_LAPS:
                s_preview_track_map = 0;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                s_multi_opponents = 1;
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_7_LAPS:
                s_preview_track_map = 0;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                s_multi_opponents = 1;
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_TAG:
                s_preview_track_map = 0;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                if (g_multi_players == 1) {
                    s_multi_opponents = 1;
                    s_multi_line_enabled[2] = 0;
                } else {
                    s_multi_opponents = 0;
                }
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_PED_HUNT:
                s_preview_track_map = 1;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                s_multi_opponents = 1;
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_LOTS;
                s_multi_line_enabled[5] = 0;
                break;
            case GAME_MODE_DEATHMATCH:
                s_preview_track_map = 0;
                s_multi_skill = SETUP_SKILL_AVERAGE;
                if (g_multi_players == 1) {
                    s_multi_opponents = 1;
                    s_multi_line_enabled[2] = 0;
                } else {
                    s_multi_opponents = 0;
                }
                s_multi_cops = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[3] = 0;
                s_multi_traffic = 0;
                s_multi_line_enabled[4] = 0;
                s_multi_peds = SETUP_AMOUNT_NONE;
                s_multi_line_enabled[5] = 0;
                break;
            }
            s_setup_changed = SETUP_CHANGED_NO;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 1);
        RR_menuSlideUpdate();
        for (i = 0; s_multi_game_lines[i].text != NULL; i++) {
            line = &s_multi_game_lines[i];
            if (line->x > 0.0f) {
                x = line->x;
            } else {
                x -= line->x;
            }
            if (line->y > 0.0f) {
                y = line->y;
            } else {
                y -= line->y;
            }
            line_x = x + s_menu_slide_x_max * s_menu_slide;
            buf[0] = 0;
            switch (i) {
            case 0:
                sprintf(buf, s_mode_names[g_game_mode]);
                break;
            case 1:
                sprintf(buf, "%d", g_multi_players);
                break;
            }
            if (i != g_menu_cursor) {
                RR_colorCopy(color, line->color);
            } else {
                RR_colorCopy(color, line->cursor_color);
            }
            if (line->text[0]) {
                RR_textDraw(line->text, line_x, y, color, line->font, line->scale);
            }
            if (buf[0]) {
                value_x = line->value_x > 0.0f ? line->value_x + s_menu_slide_x_max * s_menu_slide : line_x - line->value_x;
                value_y = line->value_y > 0.0f ? line->value_y : y - line->value_y;
                RR_textDraw(buf, value_x, value_y, color, line->font, line->scale);
            }
        }
        switch (g_game_mode) {
        case GAME_MODE_1_LAP:
        case GAME_MODE_3_LAPS:
        case GAME_MODE_7_LAPS:
            help = s_help_laps;
            break;
        case GAME_MODE_TAG:
            help = s_help_tag;
            break;
        case GAME_MODE_PED_HUNT:
            help = s_help_ped_hunt;
            break;
        case GAME_MODE_DEATHMATCH:
            help = s_help_deathmatch;
            break;
        case GAME_MODE_THRASH:
        default:
            help = s_help_thrash;
            break;
        }
        x = 44.0f;
        y = 126.0f;
        top = y;
        for (i = 0; help[i] != NULL; i++) {
            RR_textDrawEx(help[i], x * sx, top * sy, g_menu_text_color[0], g_menu_text_color[1], g_menu_text_color[2],
                          g_menu_text_color[3], 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
            top += 14.0f;
        }
        RR_boxQueue(x - 4.0f, y - 4.0f, 241.0f, top - y + 9.0f, g_panel_color);
        RR_buttonHintsDraw(0, " BACK", " DONE");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_stateRequest(g_state_links[GAME_STATE_MULTI_SETUP].alt);
            g_menu_cursor = 1;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            g_multi_page = MULTI_PAGE_RACE;
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
        }
        break;
    case MULTI_PAGE_RACE:
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_MULTI_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        switch (g_menu_cursor) {
        case 0:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                g_cur_level++;
                dir = 1;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                g_cur_level--;
                dir = -1;
                s_setup_changed = SETUP_CHANGED_CLAMP;
            }
            break;
        case 1:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_WRAP;
                g_race_index++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_WRAP;
                g_race_index--;
            }
            break;
        case 2:
            break;
        case 3:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_skill++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_skill--;
            }
            break;
        case 4:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_opponents++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_opponents--;
            }
            break;
        case 5:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_cops++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_cops--;
            }
            break;
        case 6:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_traffic++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_traffic--;
            }
            break;
        case 7:
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_peds++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                s_setup_changed = SETUP_CHANGED_CLAMP;
                s_multi_peds--;
            }
            break;
        }
        if (s_setup_changed != SETUP_CHANGED_NO) {
            if (s_setup_changed == SETUP_CHANGED_CLAMP) {
                if (g_game_mode == GAME_MODE_THRASH || g_game_mode == GAME_MODE_PED_HUNT) {
                    g_cur_level = RR_clampI(g_cur_level, LEVEL_1, LEVEL_INSANITY);
                    while (g_levels_unlocked[g_cur_level] == 0) {
                        g_cur_level += dir;
                        g_cur_level = RR_wrapI(g_cur_level, LEVEL_1, LEVEL_INSANITY);
                    }
                } else {
                    g_cur_level = RR_clampI(g_cur_level, LEVEL_ARENA_1, LEVEL_ARENA_LAST);
                    while (g_levels_unlocked[g_cur_level] == 0) {
                        g_cur_level += dir;
                        g_cur_level = RR_wrapI(g_cur_level, LEVEL_ARENA_1, LEVEL_ARENA_LAST);
                    }
                }
                g_race_index = RR_clampI(g_race_index, 0, g_level_race_counts[g_cur_level] - 1);
                s_multi_skill = RR_clampI(s_multi_skill, SETUP_SKILL_EASIEST, SETUP_SKILL_TOUGHEST);
                s_multi_opponents = RR_clampI(s_multi_opponents, 0, 1);
                s_multi_cops = RR_clampI(s_multi_cops, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_multi_traffic = RR_clampI(s_multi_traffic, 0, 1);
                s_multi_peds = RR_clampI(s_multi_peds, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
            } else {
                if (g_game_mode == GAME_MODE_THRASH || g_game_mode == GAME_MODE_PED_HUNT) {
                    g_cur_level = RR_wrapI(g_cur_level, LEVEL_1, LEVEL_INSANITY);
                } else {
                    g_cur_level = RR_wrapI(g_cur_level, LEVEL_ARENA_1, LEVEL_ARENA_LAST);
                }
                g_race_index = RR_wrapI(g_race_index, 0, g_level_race_counts[g_cur_level] - 1);
                s_multi_skill = RR_wrapI(s_multi_skill, SETUP_SKILL_EASIEST, SETUP_SKILL_TOUGHEST);
                s_multi_opponents = RR_wrapI(s_multi_opponents, 0, 1);
                s_multi_cops = RR_wrapI(s_multi_cops, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
                s_multi_traffic = RR_wrapI(s_multi_traffic, 0, 1);
                s_multi_peds = RR_clampI(s_multi_peds, SETUP_AMOUNT_NONE, SETUP_AMOUNT_LOTS);
            }
            if (s_preview_track_map == 0) {
                s_preview_sprite = s_arena_sprites[g_race_index];
            }
            switch (s_multi_skill) {
            case SETUP_SKILL_EASIEST:
                g_opponent_skill = 0.0f;
                break;
            case SETUP_SKILL_EASY:
                g_opponent_skill = 0.25f;
                break;
            case SETUP_SKILL_TOUGHER:
                g_opponent_skill = 0.75f;
                break;
            case SETUP_SKILL_TOUGHEST:
                g_opponent_skill = 1.0f;
                break;
            case SETUP_SKILL_AVERAGE:
            default:
                g_opponent_skill = 0.5f;
                break;
            }
            g_player_count = g_multi_players;
            switch (s_multi_opponents) {
            case 0:
                g_noncop_count = g_multi_players;
                break;
            case 1:
                switch (g_multi_players) {
                case 0:
                case 1:
                    g_noncop_count = 9;
                    break;
                case 2:
                    g_noncop_count = 6;
                    break;
                case 3:
                case 4:
                default:
                    g_noncop_count = 4;
                    break;
                }
                if (g_noncop_count < g_player_count) {
                    g_noncop_count = g_player_count;
                }
                break;
            }
            g_cop_count = 0;
            s_cops_per_km = 0.0f;
            switch (s_multi_peds) {
            case SETUP_AMOUNT_NONE:
                s_peds_per_km = 0.0f;
                break;
            case SETUP_AMOUNT_FEW:
                s_peds_per_km = 1.0f;
                break;
            case SETUP_AMOUNT_SOME:
                if (g_bike_pool_size >= 14) {
                    s_peds_per_km = 3.0f;
                } else {
                    s_peds_per_km = 1.5f;
                }
                break;
            case SETUP_AMOUNT_LOTS:
                if (g_bike_pool_size >= 14) {
                    s_peds_per_km = 6.0f;
                } else {
                    s_peds_per_km = 2.0f;
                }
                break;
            }
            switch (s_multi_traffic) {
            case 0:
                s_traffic_per_km = 0.0f;
                break;
            case 1:
                if (g_player_count == 2) {
                    s_traffic_per_km = 2.0f;
                } else {
                    s_traffic_per_km = 1.0f;
                }
                break;
            }
            if (g_cur_level >= LEVEL_SCOOTER) {
                if (g_cur_level == LEVEL_SCOOTER) {
                    g_race_setup.type = PROFILE_TYPE_SCOOTER;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_THRASH;
                    g_race_setup.track = s_scooter_tracks[g_race_index];
                } else if (g_cur_level == LEVEL_INSANITY) {
                    g_race_setup.type = PROFILE_TYPE_INSANITY;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_THRASH;
                    g_race_setup.track = s_insanity_tracks[g_race_index];
                } else if (g_cur_level == LEVEL_COP_MODE) {
                    g_race_setup.type = PROFILE_TYPE_LEVEL_5;
                    g_race_setup.level = g_cur_level;
                    g_race_setup.mode = GAME_MODE_COP;
                    g_race_setup.track = s_cop_mode_tracks[g_race_index];
                } else if (g_cur_level >= LEVEL_ARENA_1) {
                    g_race_setup.type = PROFILE_TYPE_LEVEL_1;
                    g_race_setup.track = s_arena_tracks[g_race_index];
                }
            } else {
                g_race_setup = s_level_races[g_cur_level][g_race_index];
            }
            g_track_index = g_race_track = g_race_setup.track;
            s_track_length = RR_routeLength(&g_routes[g_track_index]);
            RR_strCopyN(s_track_name, g_routes[g_track_index].name, 0x18);
            s_track_map_stale = 1;
            s_setup_changed = SETUP_CHANGED_NO;
            g_race_shown = g_race_index;
            g_race_setup.traffic_per_km = s_traffic_per_km;
            g_race_setup.peds_per_km = s_peds_per_km;
            g_race_setup.cops_per_km = s_cops_per_km;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor--;
            g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 7);
            while (g_menu_cursor >= 2 && !s_multi_line_enabled[g_menu_cursor - 2]) {
                g_menu_cursor--;
            }
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
            g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 7);
            while (g_menu_cursor >= 2 && g_menu_cursor < 8 && !s_multi_line_enabled[g_menu_cursor - 2]) {
                g_menu_cursor++;
                g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 7);
            }
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 7);
        RR_menuSlideUpdate();
        for (i = 0; s_multi_race_lines[i].text != NULL; i++) {
            if (i == 2 && !s_multi_line_enabled[0]) {
                break;
            }
            if (i >= 3 && g_menu_cursor < 2) {
                break;
            }
            if (i >= 2 && !s_multi_line_enabled[i - 2]) {
                continue;
            }
            line = &s_multi_race_lines[i];
            if (line->x > 0.0f) {
                x = line->x;
            } else {
                x -= line->x;
            }
            if (line->y > 0.0f) {
                y = line->y;
            } else {
                y -= line->y;
            }
            line_x = x + s_menu_slide_x_max * s_menu_slide;
            buf[0] = 0;
            switch (i) {
            case 0:
                if (g_cur_level < LEVEL_ARENA_1) {
                    sprintf(buf, "%s", s_level_choices[g_cur_level].name);
                } else {
                    sprintf(buf, "%s", s_level_choices[g_cur_level - LEVEL_ARENA_1].name);
                }
                break;
            case 1:
                sprintf(buf, "%ld", g_race_index + 1);
                break;
            case 2:
                break;
            case 3:
                switch (s_multi_skill) {
                case SETUP_SKILL_EASIEST:
                    RR_strCopy(buf, "Easiest Opponents");
                    break;
                case SETUP_SKILL_EASY:
                    RR_strCopy(buf, "Easy Opponents");
                    break;
                case SETUP_SKILL_AVERAGE:
                    RR_strCopy(buf, "Average Opponents");
                    break;
                case SETUP_SKILL_TOUGHER:
                    RR_strCopy(buf, "Tougher Opponents");
                    break;
                case SETUP_SKILL_TOUGHEST:
                    RR_strCopy(buf, "Toughest Opponents");
                    break;
                }
                break;
            case 4:
                switch (s_multi_opponents) {
                case 0:
                    RR_strCopy(buf, "No CPU Opponents");
                    break;
                case 1:
                    RR_strCopy(buf, "CPU Opponents");
                    break;
                }
                break;
            case 5:
                break;
            case 6:
                switch (s_multi_traffic) {
                case 0:
                    RR_strCopy(buf, "No Traffic");
                    break;
                case 1:
                    RR_strCopy(buf, "Traffic");
                    break;
                }
                break;
            case 7:
                switch (s_multi_peds) {
                case SETUP_AMOUNT_NONE:
                    RR_strCopy(buf, "No Pedestrians");
                    break;
                case SETUP_AMOUNT_FEW:
                    RR_strCopy(buf, "A Few Pedestrians");
                    break;
                case SETUP_AMOUNT_SOME:
                    RR_strCopy(buf, "Some Pedestrians");
                    break;
                case SETUP_AMOUNT_LOTS:
                    RR_strCopy(buf, "Lots of Pedestrians");
                    break;
                }
                break;
            }
            if (i != g_menu_cursor) {
                RR_colorCopy(color, line->color);
            } else {
                RR_colorCopy(color, line->cursor_color);
            }
            if (line->text[0]) {
                RR_textDraw(line->text, line_x, y, color, line->font, line->scale);
            }
            if (buf[0]) {
                value_x = line->value_x > 0.0f ? line->value_x + s_menu_slide_x_max * s_menu_slide : line_x - line->value_x;
                value_y = line->value_y > 0.0f ? line->value_y : y - line->value_y;
                RR_textDraw(buf, value_x, value_y, color, line->font, line->scale);
            }
        }
        RR_trackPreviewDraw();
        RR_buttonHintsDraw(0, " BACK", " DONE");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_menuMapFree();
            g_multi_page = MULTI_PAGE_GAME;
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            RR_menuMapFree();
            g_multi_page = MULTI_PAGE_BIKES;
            g_menu_cursor = 0;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_menuSlideStart();
            for (j = 0; j < 4; j++) {
                if (j < g_multi_players) {
                    s_multi_player_state[j] = MULTI_PLAYER_PICKING;
                    g_pad_playing[j] = 1;
                } else {
                    s_multi_player_state[j] = MULTI_PLAYER_OUT;
                    g_pad_playing[j] = 0;
                }
                g_skin_picked[j] = 0;
            }
        }
        break;
    case MULTI_PAGE_BIKES:
        switch (g_multi_players) {
        case 4:
            RR_textDraw("Player 4", 172.0f, 126.0f, g_menu_text_color, FONT_LARGE, 0.8f);
        case 3:
            RR_textDraw("Player 3", 39.0f, 126.0f, g_menu_text_color, FONT_LARGE, 0.8f);
            RR_textDraw("Player 2", 172.0f, 24.0f, g_menu_text_color, FONT_LARGE, 0.8f);
            RR_textDraw("Player 1", 39.0f, 24.0f, g_menu_text_color, FONT_LARGE, 0.8f);
            break;
        case 2:
            RR_textDraw("Player 2", 39.0f, 126.0f, g_menu_text_color, FONT_LARGE, 0.8f);
        case 1:
            RR_textDraw("Player 1", 39.0f, 24.0f, g_menu_text_color, FONT_LARGE, 0.8f);
            break;
        }
        if (g_multi_players < 3) {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MULTI_2_BACKDROP, sx * 160.0f, sy * 120.0f, 1.0f, 0, 0, sx, sy, 1.0f,
                          1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        } else {
            RR_spriteDraw(g_ui_sprites, UI_SPRITE_MULTI_4_BACKDROP, sx * 160.0f, sy * 120.0f, 1.0f, 0, 0, sx, sy, 1.0f,
                          1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        }
        for (i = 0; i < g_multi_players; i++) {
            if (s_multi_player_state[i] == MULTI_PLAYER_PICKING) {
                if (g_menu_input[i] & MENU_INPUT_RIGHT) {
                    s_setup_changed = SETUP_CHANGED_CLAMP;
                    s_multi_bike_cursor[i]++;
                } else if (g_menu_input[i] & MENU_INPUT_LEFT) {
                    s_setup_changed = SETUP_CHANGED_CLAMP;
                    s_multi_bike_cursor[i]--;
                }
                if (g_menu_input[i] & MENU_INPUT_UP) {
                    g_skin_picked[i] = 1;
                    s_setup_changed = SETUP_CHANGED_WRAP;
                    g_picked_skins[i]++;
                } else if (g_menu_input[i] & MENU_INPUT_DOWN) {
                    g_skin_picked[i] = 1;
                    s_setup_changed = SETUP_CHANGED_WRAP;
                    g_picked_skins[i]--;
                }
            }
            if (s_setup_changed != SETUP_CHANGED_NO) {
                if (s_setup_changed == SETUP_CHANGED_CLAMP) {
                    s_multi_bike_cursor[i] = RR_clampI(s_multi_bike_cursor[i], 0, s_shop_bike_counts[g_cur_level] - 1);
                    if (g_cheats[CHEAT_COP_MODE]) {
                        g_picked_skins[i] = RR_clampI(g_picked_skins[i], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
                    } else {
                        g_picked_skins[i] = RR_clampI(g_picked_skins[i], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
                    }
                } else {
                    s_multi_bike_cursor[i] = RR_wrapI(s_multi_bike_cursor[i], 0, s_shop_bike_counts[g_cur_level] - 1);
                    if (g_cheats[CHEAT_COP_MODE]) {
                        g_picked_skins[i] = RR_wrapI(g_picked_skins[i], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
                    } else {
                        g_picked_skins[i] = RR_wrapI(g_picked_skins[i], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
                    }
                }
                g_racer_bikes[i] = g_picked_bikes[i] = g_shop_bikes[g_cur_level][s_multi_bike_cursor[i]].bike;
                if (g_skin_picked[i] == 0) {
                    g_picked_skins[i] = s_default_skins[g_racer_bikes[i]];
                }
                g_racer_skins[i] = g_picked_skins[i];
            }
        }
        for (i = 0; i < g_multi_players; i++) {
            if (g_multi_players < 3) {
                if (i == 0) {
                    x = 120.0f;
                    y = 103.0f;
                } else {
                    x = 120.0f;
                    y = 201.0f;
                }
            } else {
                switch (i) {
                case 0:
                    x = 59.0f;
                    y = 105.0f;
                    break;
                case 1:
                    x = 194.0f;
                    y = 105.0f;
                    break;
                case 2:
                    x = 59.0f;
                    y = 204.0f;
                    break;
                case 3:
                    x = 194.0f;
                    y = 204.0f;
                    break;
                }
            }
            if (s_multi_player_state[i] == MULTI_PLAYER_PICKING) {
                RR_textDraw("Select Bike", x, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
            } else {
                RR_textDraw("Get Ready", x, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
            }
        }
        for (i = 0; i < g_multi_players; i++) {
            g_riders[i].weapon_node = NULL;
        }
        if (RR_menuMapFree()) {
            if (g_bike_insts != NULL) {
                RR_instListFree(g_bike_insts);
                g_bike_insts = NULL;
            }
            if (g_rider_insts != NULL) {
                RR_instListFree(g_rider_insts);
                g_rider_insts = NULL;
            }
            for (i = 0; i < g_multi_players; i++) {
                RR_instAddMenuRider(&g_riders[i], i, g_picked_skins[i], g_racer_bikes[i]);
                all_loaded &= RR_instAddMenuBike(&g_bikes[i], 3, g_racer_bikes[i]);
            }
            if (all_loaded) {
                s32 views = g_multi_players;

                if (views < 2) {
                    views = -1;
                }
                RR_bikeLineupDraw(views, &pos, 0.0f);
            }
        }
        for (i = 0; i < g_multi_players; i++) {
            if (g_menu_input[i] & MENU_INPUT_B) {
                if (s_multi_player_state[i] == MULTI_PLAYER_READY) {
                    s_multi_player_state[i] = MULTI_PLAYER_PICKING;
                } else if (i == 0) {
                    g_multi_page = MULTI_PAGE_RACE;
                    g_menu_cursor = 0;
                    s_setup_changed = SETUP_CHANGED_CLAMP;
                }
            } else if ((g_menu_input[i] & MENU_INPUT_START) || (g_menu_input[i] & MENU_INPUT_A)) {
                if (s_multi_player_state[i] == MULTI_PLAYER_OUT) {
                    s_multi_player_state[i] = MULTI_PLAYER_PICKING;
                } else if (s_multi_player_state[i] == MULTI_PLAYER_PICKING) {
                    s_multi_player_state[i] = MULTI_PLAYER_READY;
                    g_pad_playing[i] = 1;
                }
            }
        }
        for (i = 0; i < g_multi_players; i++) {
            if (s_multi_player_state[i] != MULTI_PLAYER_READY) {
                break;
            }
        }
        if (i == g_multi_players) {
            g_menu_cursor = 0;
            g_multi_page = MULTI_PAGE_GAME;
            s_setup_changed = SETUP_CHANGED_CLAMP;
            RR_stateRequest(GAME_STATE_MULTI_LOAD);
        }
        break;
    }
}

// The menu between races: Race n (left and right pick it), Go Race!, Bike Shop, Save Game and Quit
// Game, with the level, money, gang and the race's prize; the Controller Pak's six slots; "Overwrite?" and
// "Quit Game?".
void RR_levelMenuRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    RaceState race;
    char buf[40];
    u8 col[4];
    s32 level;
    s32 money;
    s32 i;
    s32 err;
    u32 slot_state;
    s32 pak_full = 1;
    s32 slots_shown;
    s32 all_qualified;
    u32 times_qualified;
    f32 x;
    f32 y;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    switch (s_level_menu_page) {
    case LEVEL_MENU_PAGE_MAIN:
        g_cur_level = g_player_info.level;
        if (g_race_index >= g_career_race_counts[g_player_info.level]) {
            g_race_index = 0;
        }
        if (g_race_index < 0) {
            g_race_index = g_career_race_counts[g_player_info.level] - 1;
        }
        if (g_race_index != g_race_shown) {
            g_race_setup = s_career_races[g_player_info.level][g_race_index];
            g_track_index = g_race_track = g_race_setup.track;
            race.route = &g_routes[s_career_races[g_player_info.level][g_race_index].track];
            s_track_length = RR_routeLength(race.route);
            RR_strCopyN(s_track_name, g_routes[g_track_index].name, 0x18);
            s_track_map_stale = 1;
            g_race_shown = g_race_index;
        }
        g_game_mode = g_race_setup.mode;
        RR_colorCopy(col, g_menu_text_color);
        sprintf(buf, "Level %d", g_cur_level + 1);
        RR_textDraw(buf, 230.0f, 64.0f, col, FONT_SMALL_2, 1.0f);
        sprintf(buf, "You Have:");
        RR_textDraw(buf, 230.0f, 76.0f, col, FONT_SMALL_2, 0.82f);
        sprintf(buf, "$%d", g_player_info.money);
        if (g_player_info.money < 100) {
            x = 11.0f;
        } else if (g_player_info.money < 1000) {
            x = 7.0f;
        } else if (g_player_info.money < 10000) {
            x = 3.0f;
        } else {
            x = 0.0f;
        }
        x += 230.0f;
        RR_textDraw(buf, x, 86.0f, g_money_color, FONT_LARGE, 0.82f);
        if (g_player_info.gang == GANG_THRASHERS) {
            RR_textDraw("Member:", 236.0f, 103.0f, col, FONT_SMALL_2, 0.82f);
            RR_textDraw("Thrashers", 230.0f, 115.0f, col, FONT_SMALL_2, 0.8f);
        } else if (g_player_info.gang == GANG_RUMBLERS) {
            RR_textDraw("Member:", 236.0f, 103.0f, col, FONT_SMALL_2, 0.82f);
            RR_textDraw("Rumblers", 230.0f, 114.0f, col, FONT_SMALL_2, 0.9f);
        } else {
            RR_textDraw("You ride:", 230.0f, 103.0f, col, FONT_SMALL_2, 0.82f);
            RR_textDraw("Solo", 239.0f, 113.0f, col, FONT_SMALL_2, 1.0f);
        }
        RR_boxQueue(sx * 227.0f, sy * 61.0f, sx * 57.0f, sy * 68.0f, g_panel_color);
        y = 46.0f;
        if (g_menu_cursor == 0) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        sprintf(buf, "Race: %d", g_race_index + 1);
        RR_textDraw(buf, 40.0f, y, col, FONT_LARGE, 1.0f);
        if (g_menu_cursor == 1) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        y += 24.0f;
        RR_textDraw("Go Race!", 40.0f, y, col, FONT_LARGE, 1.0f);
        all_qualified = 1;
        for (i = 0; i < g_career_race_counts[g_player_info.level]; i++) {
            if (!((15 << (i * 4)) & g_player_info.wins[g_player_info.level])) {
                all_qualified = 0;
            }
        }
        if (g_menu_cursor == 2) {
            RR_colorCopy(col, g_pulse_color);
        } else if (all_qualified) {
            if (g_clock - (s32)g_clock > 0.5f) {
                RR_colorCopy(col, g_menu_text_color);
            } else {
                RR_colorCopy(col, s_alert_color);
            }
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        y += 24.0f;
        RR_textDraw("Bike Shop", 40.0f, y, col, FONT_SMALL_2, 1.0f);
        if (g_menu_cursor == 3) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        y += 16.0f;
        RR_textDraw("Save Game", 40.0f, y, col, FONT_SMALL_2, 1.0f);
        if (g_menu_cursor == 4) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        y += 16.0f;
        RR_textDraw("Quit Game", 40.0f, y, col, FONT_SMALL_2, 1.0f);
        y = 146.0f;
        times_qualified = ((u32)g_player_info.wins[g_player_info.level] >> (g_race_index * 4)) & 15;
        if (times_qualified) {
            x = 143.0f;
            RR_textDraw("Qualified", 44.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
            y = 162.0f;
        } else {
            y = 162.0f;
            x = 159.0f;
        }
        RR_textDraw(s_track_name, 44.0f, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
        y += 16.0f;
        sprintf(buf, "First prize: $%ld", g_race_setup.prize[0] / (times_qualified + 1));
        RR_textDraw(buf, 44.0f, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
        y += 16.0f;
        sprintf(buf, "Race length: %.2f km", s_track_length * 0.001f);
        RR_textDraw(buf, 44.0f, y, g_menu_text_color, FONT_SMALL_2, 1.0f);
        y += 16.0f;
        RR_boxQueue(sx * 40.0f, x * sy, 148.0f, (y + 3.0f - x) * sy, g_panel_color);
        RR_trackPreviewDraw();
        RR_buttonHintsDraw(0, " EXIT", " DONE");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_menuMapFree();
            s_level_menu_page = LEVEL_MENU_PAGE_QUIT;
            g_menu_cursor = 1;
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            RR_menuMapFree();
            switch (g_menu_cursor) {
            case 0:
            case 1:
                RR_stateRequest(g_state_links[GAME_STATE_RACE_SELECT].next);
                g_menu_cursor = 0;
                break;
            case 2:
                RR_stateRequest(GAME_STATE_BIKE_SHOP);
                g_menu_cursor = 0;
                break;
            case 3:
                RR_pakStateReset();
                s_level_menu_page = LEVEL_MENU_PAGE_SAVE;
                g_menu_cursor = 0;
                break;
            case 4:
                s_level_menu_page = LEVEL_MENU_PAGE_QUIT;
                g_menu_cursor = 1;
                break;
            }
        }
        if (g_menu_cursor == 0) {
            if (g_menu_input[0] & MENU_INPUT_RIGHT) {
                g_race_index++;
            } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
                g_race_index--;
            }
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor = RR_wrapI(g_menu_cursor - 1, 0, 4);
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor = RR_wrapI(g_menu_cursor + 1, 0, 4);
        }
        break;
    case LEVEL_MENU_PAGE_SAVE:
        slots_shown = 0;
        RR_textDraw("Save Game:", 40.0f, 50.0f, g_menu_text_color, FONT_LARGE, 1.0f);
        y = 74.0f;
        err = RR_pakScan();
        if (err == PAK_OK) {
            for (i = 0; i < 6; i++) {
                slot_state = RR_saveSlotInfo(i, buf, &level, &money);
                switch (slot_state) {
                case SAVE_SLOT_FREE:
                    sprintf(buf, "--- Empty ---");
                    pak_full = 0;
                    break;
                case SAVE_SLOT_NO_ROOM:
                    break;
                case SAVE_SLOT_USED:
                    pak_full = 0;
                    break;
                }
                if (i == g_menu_cursor) {
                    RR_colorCopy(col, g_pulse_color);
                } else {
                    RR_colorCopy(col, g_menu_text_color);
                }
                if (slot_state != SAVE_SLOT_NO_ROOM) {
                    slots_shown++;
                    RR_textDraw(buf, 48.0f, y, col, FONT_SMALL_2, 1.0f);
                }
                if (slot_state == SAVE_SLOT_USED) {
                    sprintf(buf, "Level %d", level + 1);
                    RR_levelUnlock(level, 1);
                    RR_textDraw(buf, 150.0f, y, col, FONT_SMALL_2, 1.0f);
                    sprintf(buf, "$%d", money);
                    RR_textDraw(buf, 220.0f, y, col, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                }
                if (slot_state == SAVE_SLOT_FREE) {
                    y += 16.0f;
                }
            }
            if (pak_full) {
                sprintf(buf, "CONTROLLER PAK FULL");
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                sprintf(buf, (char *)s_str_pak_cannot_save);
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
                y += 16.0f;
                if (g_pak_pages_full) {
                    sprintf(buf, "1 PAGE NEEDED TO SAVE");
                } else {
                    sprintf(buf, "1 NOTE NEEDED TO SAVE");
                }
                RR_textDraw(buf, 48.0f, y, g_highlight_color, FONT_SMALL_2, 1.0f);
            }
        } else {
            if (s_pak_error_delay != 0) {
                s_pak_error_delay--;
            }
            if (g_pak_error[0] != s_pak_error_shown) {
                s_pak_error_delay = 30;
                s_pak_error_shown = g_pak_error[0];
            }
            if (s_pak_error_delay == 0) {
                switch (err) {
                case -1:
                case PAK_ERROR_NO_PAK:
                    sprintf(s_save_message, "%s", s_pak_none_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                case PAK_ERROR_NEW_PAK:
                    sprintf(s_save_message, "%s", s_pak_new_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                case 3:
                case 4:
                case PAK_ERROR_INVALID:
                case 6:
                case PAK_ERROR_FULL:
                case 8:
                case 9:
                case PAK_ERROR_ID_BROKEN:
                default:
                    sprintf(s_save_message, "%s", s_pak_corrupted_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                }
                y += 8.0f;
                if (s_save_message_until > g_clock && s_save_message_until - g_clock > 0.5f) {
                    RR_textDrawEx(s_save_message, sx * 56.0f, y * sy, g_highlight_color[0], g_highlight_color[1],
                                  g_highlight_color[2], g_highlight_color[3], s_message_box_color[0],
                                  s_message_box_color[1], s_message_box_color[2], s_message_box_color[3], FONT_SMALL_2,
                                  1, 1, 1.0f);
                    y += 30.0f;
                    if (err != PAK_ERROR_NEW_PAK) {
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                    } else {
                        RR_textDrawEx("A-Button Continues", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                        y += 30.0f;
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                    }
                }
            }
        }
        if (g_menu_input[0] & MENU_INPUT_B) {
            s_save_message_until = 0.0f;
            s_level_menu_page = LEVEL_MENU_PAGE_MAIN;
            g_menu_cursor = 0;
            return;
        }
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            if (err == PAK_OK) {
                slot_state = RR_saveSlotInfo(g_menu_cursor, buf, &level, &money);
                switch (slot_state) {
                case SAVE_SLOT_FREE:
                    RR_saveWrite(g_menu_cursor, &g_player_info);
                    sprintf(s_save_message, "Game Saved!");
                    s_save_message_until = g_clock + 2.0f;
                    break;
                case SAVE_SLOT_NO_ROOM:
                    break;
                case SAVE_SLOT_USED:
                    RR_pakDetect();
                    s_overwrite_slot = g_menu_cursor;
                    s_level_menu_page = LEVEL_MENU_PAGE_OVERWRITE;
                    g_menu_cursor = 1;
                    return;
                }
            } else {
                RR_pakDetect();
            }
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor = RR_wrapI(g_menu_cursor - 1, 0, slots_shown - 1);
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor = RR_wrapI(g_menu_cursor + 1, 0, slots_shown - 1);
        }
        if (err == PAK_OK && !pak_full) {
            RR_buttonHintsDraw(0, " BACK", " SAVE");
        } else if (pak_full) {
            RR_buttonHintsDraw(0, " BACK", " CHECK");
        }
        break;
    case LEVEL_MENU_PAGE_OVERWRITE:
        y = 50.0f;
        err = RR_pakScan();
        if (err == PAK_OK) {
            RR_textDraw("Overwrite?", 40.0f, y, g_menu_text_color, FONT_LARGE, 1.0f);
            y = 74.0f;
            for (i = 0; i < 6; i++) {
                slot_state = RR_saveSlotInfo(i, buf, &level, &money);
                if (slot_state == SAVE_SLOT_FREE) {
                    sprintf(buf, "--- Empty ---");
                }
                if (s_overwrite_slot == i) {
                    RR_colorCopy(col, g_pulse_color);
                } else {
                    RR_colorCopy(col, g_menu_text_color);
                }
                if (slot_state != SAVE_SLOT_NO_ROOM) {
                    RR_textDraw(buf, 48.0f, y, col, FONT_SMALL_2, 1.0f);
                }
                if (slot_state == SAVE_SLOT_USED) {
                    sprintf(buf, "Level %d", level + 1);
                    RR_levelUnlock(level, 1);
                    RR_textDraw(buf, 150.0f, y, col, FONT_SMALL_2, 1.0f);
                    sprintf(buf, "$%d", money);
                    RR_textDraw(buf, 220.0f, y, col, FONT_SMALL_2, 1.0f);
                    y += 16.0f;
                }
                if (slot_state == SAVE_SLOT_FREE) {
                    y += 16.0f;
                }
            }
            if (g_menu_cursor == 0) {
                RR_colorCopy(col, g_pulse_color);
            } else {
                RR_colorCopy(col, g_menu_text_color);
            }
            RR_textDraw("Yes", 40.0f, y, col, FONT_LARGE, 1.0f);
            y += 24.0f;
            if (g_menu_cursor == 1) {
                RR_colorCopy(col, g_pulse_color);
            } else {
                RR_colorCopy(col, g_menu_text_color);
            }
            RR_textDraw("No", 40.0f, y, col, FONT_LARGE, 1.0f);
        } else {
            y = 74.0f;
            if (s_pak_error_delay != 0) {
                s_pak_error_delay--;
            }
            if (g_pak_error[0] != s_pak_error_shown) {
                s_pak_error_delay = 20;
                s_pak_error_shown = g_pak_error[0];
            }
            if (s_pak_error_delay == 0) {
                switch (err) {
                case -1:
                case PAK_ERROR_NO_PAK:
                    sprintf(s_save_message, "%s", s_pak_none_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                case PAK_ERROR_NEW_PAK:
                    sprintf(s_save_message, "%s", s_pak_new_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                case 3:
                case 4:
                case PAK_ERROR_INVALID:
                case 6:
                case PAK_ERROR_FULL:
                case 8:
                case 9:
                case PAK_ERROR_ID_BROKEN:
                default:
                    sprintf(s_save_message, "%s", s_pak_corrupted_text);
                    s_save_message_until = g_clock + 2.5f;
                    break;
                }
                y += 8.0f;
                if (s_save_message_until > g_clock && s_save_message_until - g_clock > 0.5f) {
                    RR_textDrawEx(s_save_message, sx * 56.0f, y * sy, g_highlight_color[0], g_highlight_color[1],
                                  g_highlight_color[2], g_highlight_color[3], s_message_box_color[0],
                                  s_message_box_color[1], s_message_box_color[2], s_message_box_color[3], FONT_SMALL_2,
                                  1, 1, 1.0f);
                    y += 30.0f;
                    if (err != PAK_ERROR_NEW_PAK) {
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                    } else {
                        RR_textDrawEx("A-Button Continues", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                        y += 30.0f;
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy, g_highlight_color[0],
                                      g_highlight_color[1], g_highlight_color[2], g_highlight_color[3],
                                      s_message_box_color[0], s_message_box_color[1], s_message_box_color[2],
                                      s_message_box_color[3], FONT_SMALL_2, 1, 1, 1.0f);
                    }
                }
            }
        }
        if (g_menu_input[0] & MENU_INPUT_B) {
            s_level_menu_page = LEVEL_MENU_PAGE_SAVE;
            g_menu_cursor = 0;
            return;
        }
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            if (err == PAK_OK) {
                switch (g_menu_cursor) {
                case 0:
                    RR_saveWrite(s_overwrite_slot, &g_player_info);
                    sprintf(s_save_message, "Game Saved!");
                    s_save_message_until = g_clock + 2.0f;
                    s_level_menu_page = LEVEL_MENU_PAGE_SAVE;
                    g_menu_cursor = 0;
                    return;
                case 1:
                    sprintf(s_save_message, "Save Cancelled");
                    s_save_message_until = g_clock + 2.0f;
                    s_level_menu_page = LEVEL_MENU_PAGE_SAVE;
                    g_menu_cursor = 0;
                    return;
                }
            } else {
                RR_pakDetect();
            }
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor = RR_wrapI(g_menu_cursor - 1, 0, 1);
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor = RR_wrapI(g_menu_cursor + 1, 0, 1);
        }
        if (err == PAK_OK) {
            RR_buttonHintsDraw(0, " BACK", " SAVE");
        }
        break;
    case LEVEL_MENU_PAGE_QUIT:
        RR_textDraw("Quit Game?", 120.0f, 80.0f, g_menu_text_color, FONT_LARGE, 1.0f);
        y = 104.0f;
        if (g_menu_cursor == 0) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        RR_textDraw("Yes", 120.0f, y, col, FONT_LARGE, 1.0f);
        y += 24.0f;
        if (g_menu_cursor == 1) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        RR_textDraw("No", 120.0f, y, col, FONT_LARGE, 1.0f);
        if (g_menu_input[0] & MENU_INPUT_B) {
            s_level_menu_page = LEVEL_MENU_PAGE_MAIN;
            g_menu_cursor = 0;
            return;
        }
        if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            switch (g_menu_cursor) {
            case 0:
                s_level_menu_page = LEVEL_MENU_PAGE_MAIN;
                g_menu_cursor = 0;
                RR_stateRequest(GAME_STATE_MAIN_MENU);
                return;
            case 1:
                s_level_menu_page = LEVEL_MENU_PAGE_MAIN;
                g_menu_cursor = 0;
                return;
            }
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_menu_cursor = RR_wrapI(g_menu_cursor - 1, 0, 1);
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_menu_cursor = RR_wrapI(g_menu_cursor + 1, 0, 1);
        }
        RR_buttonHintsDraw(0, " BACK", " DONE");
        break;
    }
}

// Name entry: the stick moves a cursor over a grid of letters; A puts one in the name (or ends it on
// "DONE"), B deletes, Start ends it too.
void RR_nameEntryRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    u8 col[4];
    u8 buf[16];
    s32 max_row = 0;
    s32 max_col;
    s32 row;
    s32 i;
    f32 x;
    f32 y;
    u8 letter;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    RR_textDraw("Enter Name:", 40.0f, 46.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    i = 0;
    max_col = 0;
    for (row = 0; s_name_grid[row][0]; row++) {
        if (row > max_row) {
            max_row = row;
        }
        for (i = 0; s_name_grid[row][i]; i++) {
            buf[0] = s_name_grid[row][i];
            buf[1] = 0;
            if (i > max_col) {
                max_col = i;
            }
            x = s_name_grid_pos.x + i * s_name_cell_size.x;
            y = s_name_grid_pos.y + row * s_name_cell_size.y;
            if (i == (s32)(s_name_cursor.x / s_name_cell_size.x) && row == (s32)(s_name_cursor.y / s_name_cell_size.y)) {
                if (buf[0] == ' ') {
                    x = s_name_grid_pos.x + max_col * 0.4f * s_name_cell_size.x;
                    y = s_name_grid_pos.y + max_row * s_name_cell_size.y;
                    RR_colorCopy(col, g_pulse_color);
                    RR_textDraw("[", x - 2.0f, y, g_highlight_color, FONT_LARGE, 1.0f);
                    RR_textDraw("]", x + 34.0f, y, g_highlight_color, FONT_LARGE, 1.0f);
                    RR_boxQueue(x, y + 2.0f, 41.0f, 17.0f, s_name_cursor_color);
                } else {
                    RR_colorCopy(col, g_pulse_color);
                    RR_textDraw("[", x - 10.0f, y + 1.0f, g_highlight_color, FONT_LARGE, 1.0f);
                    RR_textDraw("]", x + 8.0f, y + 1.0f, g_highlight_color, FONT_LARGE, 1.0f);
                    RR_boxQueue(x - 6.0f, y + 3.0f, 20.0f, 17.0f, s_name_cursor_color);
                }
            } else {
                RR_colorCopy(col, g_menu_text_color);
            }
            RR_textDraw(buf, x, y, col, FONT_LARGE, 1.0f);
        }
    }
    sprintf(buf, "DONE");
    x = s_name_grid_pos.x + i * 0.4f * s_name_cell_size.x;
    y = s_name_grid_pos.y + 1.0f + max_row * s_name_cell_size.y;
    i = s_name_cursor.x / s_name_cell_size.x;
    row = s_name_cursor.y / s_name_cell_size.y;
    letter = s_name_grid[row][i];
    if (letter == ' ') {
        RR_colorCopy(col, g_pulse_color);
    } else {
        RR_colorCopy(col, g_menu_text_color);
    }
    RR_textDraw(buf, x, y, col, FONT_LARGE, 0.82f);
    if (g_stick_x[0] >= 0) {
        s_name_cursor.x += s_name_cursor_speed.x * RR_clampF(g_stick_x[0] - 10.0f, 0.0f, 60.0f);
    } else {
        s_name_cursor.x += s_name_cursor_speed.x * RR_clampF(g_stick_x[0] + 10.0f, -60.0f, 0.0f);
    }
    if (g_stick_y[0] >= 0) {
        s_name_cursor.y -= s_name_cursor_speed.x * RR_clampF(g_stick_y[0] - 10.0f, 0.0f, 60.0f);
    } else {
        s_name_cursor.y -= s_name_cursor_speed.y * RR_clampF(g_stick_y[0] + 10.0f, -60.0f, 0.0f);
    }
    s_name_cursor.x = RR_clampF(s_name_cursor.x, 0.0f, (max_col + 1) * s_name_cell_size.x - 1.0f);
    s_name_cursor.y = RR_clampF(s_name_cursor.y, 0.0f, (max_row + 1) * s_name_cell_size.y - 1.0f);
    for (i = 0; g_player_info.name[i]; i++) {
        buf[0] = g_player_info.name[i];
        buf[1] = 0;
        if (i > max_col) {
            max_col = i;
        }
        x = s_name_text_pos.x + i * 12.0f;
        y = s_name_text_pos.y;
        if (i == g_name_index) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, g_menu_text_color);
        }
        RR_textDraw(buf, x, y, col, FONT_LARGE, 1.0f);
    }
    if ((g_menu_buttons[0] & CONTROLLER_BUTTON_A) && g_state_time > 0.5f) {
        i = s_name_cursor.x / s_name_cell_size.x;
        row = s_name_cursor.y / s_name_cell_size.y;
        letter = s_name_grid[row][i];
        if (letter == ' ') {
            for (i = g_name_index; i < 12; i++) {
                if (g_player_info.name[i] == '_') {
                    g_player_info.name[i] = 0;
                }
            }
            RR_stateRequest(g_state_links[g_state].next);
        } else {
            if (letter == '@') {
                letter = ' ';
            }
            g_player_info.name[g_name_index] = letter;
            g_name_index = RR_clampI(g_name_index + 1, 0, 10);
        }
    } else if ((g_menu_buttons[0] & CONTROLLER_BUTTON_B) && g_state_time > 0.5f) {
        if (g_player_info.name[g_name_index] == '_') {
            g_player_info.name[g_name_index] = '_';
            g_name_index = RR_clampI(g_name_index - 1, 0, 10);
        }
        g_player_info.name[g_name_index] = '_';
    } else if (g_menu_input[0] & MENU_INPUT_START) {
        for (i = g_name_index; i < 12; i++) {
            if (g_player_info.name[i] == '_') {
                g_player_info.name[i] = 0;
            }
        }
        RR_stateRequest(g_state_links[g_state].next);
    }
    RR_buttonHintsDraw(0, " DELETE", " SELECT");
}

// Busted: one of two cop pictures, the fine for this level and what's left; A or Start goes
// on, or to the game over when the money ran out.
void RR_bustedFineRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char line1[40];
    char line2[40];
    char line3[40];

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BUSTED_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_boxQueue(s_talk_panel_pos.x, s_talk_panel_pos.y, s_talk_panel_size.x, s_talk_panel_size.y, g_panel_color);
    if (g_cop_picture == COP_PICTURE_NONE) {
        s32 roll = RR_randI(100);
        s32 pic = COP_PICTURE_FEMALE;
        if (roll < 50) {
            pic = COP_PICTURE_MALE;
        }
        g_cop_picture = pic;
    }
    if (g_cop_picture == COP_PICTURE_MALE) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_COP_MALE, s_talk_picture_pos.x * sx, s_talk_picture_pos.y * sy, 0.0f, 0,
                      0, sx, sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    } else if (g_cop_picture == COP_PICTURE_FEMALE) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_COP_FEMALE, s_talk_picture_pos.x * sx, s_talk_picture_pos.y * sy, 0.0f,
                      0, 0, sx, sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    }
    sprintf(line1, "You're busted!");
    sprintf(line2, "Fine: $%ld", g_busted_fines[g_player_info.level]);
    if (g_player_info.money >= 0) {
        sprintf(line3, "You have $%ld left", g_player_info.money);
    } else {
        sprintf(line3, "Too bad you can't pay it!");
    }
    RR_textDraw(line1, s_talk_text_pos.x, s_talk_text_pos.y, g_menu_text_color, FONT_SMALL_2, 1.0f);
    RR_textDraw(line2, s_talk_text_pos.x, s_talk_text_pos.y + 21.0f, g_money_color, FONT_LARGE, 1.0f);
    RR_textDraw(line3, s_talk_text_pos.x, s_talk_text_pos.y + 48.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        if (g_player_info.money >= 0) {
            RR_stateAdvance();
        } else {
            RR_stateRequest(GAME_STATE_GAME_OVER);
        }
    }
}

// Wrecked: the mechanic and the repair bill for this level; A or Start goes
// on, or to the game over when the money ran out.
void RR_repairBillRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char line1[40];
    char line2[40];
    char line3[40];

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_WRECKED_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_boxQueue(s_talk_panel_pos.x, s_talk_panel_pos.y, s_talk_panel_size.x, s_talk_panel_size.y, g_panel_color);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_MECHANIC, s_talk_picture_pos.x * sx, s_talk_picture_pos.y * sy, 0.0f, 0, 0,
                  sx, sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    sprintf(line1, "I can fix anything!");
    sprintf(line2, "Parts and Labor: $%ld", g_repair_costs[g_player_info.level]);
    if (g_player_info.money >= 0) {
        sprintf(line3, "You have $%ld left", g_player_info.money);
    } else {
        sprintf(line3, "Too bad you can't pay!");
    }
    RR_textDraw(line1, s_talk_text_pos.x, s_talk_text_pos.y, g_menu_text_color, FONT_SMALL_2, 1.0f);
    RR_textDraw(line2, s_talk_text_pos.x, s_talk_text_pos.y + 21.0f, g_money_color, FONT_LARGE, 0.9f);
    RR_textDraw(line3, s_talk_text_pos.x, s_talk_text_pos.y + 48.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        if (g_player_info.money >= 0) {
            RR_stateAdvance();
        } else {
            RR_stateRequest(GAME_STATE_GAME_OVER);
        }
    }
}

// "Busted" card over the menu frame; A or Start goes on.
void RR_bustedCardRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        RR_stateAdvance();
    }
    RR_textDraw("Busted", 108.0f, 106.0f, g_highlight_color, FONT_LARGE, 1.5f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// "Wrecked" card, the same as RR_bustedCardRender.
void RR_wreckedCardRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        RR_stateAdvance();
    }
    RR_textDraw("Wrecked", 104.0f, 106.0f, g_highlight_color, FONT_LARGE, 1.5f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_THRASH_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
}

// "Game Over" on the menu backdrop with " BUMMER" below; A or Start goes on.
void RR_gameOverRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_HEADING, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
    RR_textDraw("Game Over", 100.0f, 106.0f, g_highlight_color, FONT_LARGE, 1.5f);
    RR_buttonHintsDraw(0, 0, " BUMMER");
    if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
        RR_stateAdvance();
    }
}

// The bikes the Thrashers offer to sponsor (see RR_bikeShopRender).
s32 RR_bikeIsThrasher(u32 bike) {
    return bike < BIKE_KIND_SPORT_END;
}

// The Rumblers' range.
s32 RR_bikeIsRumbler(u32 bike) {
    return bike - BIKE_KIND_CRUISER_FIRST < BIKE_KIND_CRUISER_END - BIKE_KIND_CRUISER_FIRST;
}

// The bike shop: turn through the level's bikes and outfits, buy one with A or Start, B leaves.
// Then the gang of the new bike's range asks the player to join, rejoin or switch, for dues.
// The two labels it picks for the choice are never shown: it always draws "Join" / "Go Solo".
void RR_bikeShopRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char cost[16];
    char money[24];
    u8 join_color[4];
    u8 solo_color[4];
    char line1[40];
    char line2[40];
    char line3[40];
    char line4[40];
    char yes[16];
    char no[16];
    s32 all_qualified = 1;
    s32 level;
    s32 i;
    s32 sprite;
    s32 gang;
    s32 dues;
    s32 weapon;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIKE_SHOP_HEADING, sx * 227.5f, sy * 37.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    if (s_shop_page == SHOP_PAGE_BIKES) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_SHOP_PANEL, sx * 195.0f, sy * 143.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        level = g_player_info.level + 1;
        if (level == LEVEL_SCOOTER) {
            level = LEVEL_INSANITY;
        }
        if (g_shop_cursor < 0) {
            g_shop_cursor = s_shop_bike_counts[level] - 1;
        } else if (g_shop_cursor >= s_shop_bike_counts[level]) {
            g_shop_cursor = 0;
        }
        g_shop_bike = g_shop_bikes[level][g_shop_cursor];
        g_racer_skins[0] = g_picked_skins[0];
        g_picked_bikes[0] = g_shop_bike.bike;
        g_racer_bikes[0] = g_shop_bike.bike;
        if (g_skin_picked[0] == 0) {
            g_picked_skins[0] = s_default_skins[g_shop_bike.bike];
        }
        g_riders->weapon_node = NULL;
        if (g_bike_insts != NULL) {
            RR_instListFree(g_bike_insts);
            g_bike_insts = NULL;
        }
        if (g_rider_insts != NULL) {
            RR_instListFree(g_rider_insts);
            g_rider_insts = NULL;
        }
        RR_instAddMenuRider(g_riders, 0, g_picked_skins[0], g_shop_bike.bike);
        if (RR_instAddMenuBike(g_bikes, 0, g_shop_bike.bike)) {
            RR_bikeLineupDraw(1, &s_shop_preview_pos, s_shop_preview_dist);
        }
        sprintf(cost, "$%ld", g_shop_bike.price);
        sprintf(money, "$%ld", g_player_info.money);
        RR_textDrawEx("Cost", sx * 185.0f, sy * 70.0f, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 255, FONT_SMALL_2, 1, 1, 1.0f);
        RR_textDraw(cost, 210.0f, 82.0f, g_money_color, FONT_LARGE, 1.0f);
        RR_textDrawEx("You have", sx * 45.0f, sy * 156.0f, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 255, FONT_SMALL_2, 1, 1, 1.0f);
        RR_textDraw(money, 50.0f, 176.0f, g_money_color, FONT_LARGE, 1.0f);
        RR_bikeStatsDraw(40.0f, 56.0f);
        for (i = 0; i < s_shop_bike_counts[level]; i++) {
            if (g_player_info.money >= g_shop_bikes[level][i].price) {
                break;
            }
        }
        if (i == s_shop_bike_counts[level]) {
            RR_textDraw("You need more money!", 128.0f, 114.0f, g_highlight_color, FONT_SMALL_2, 1.0f);
            RR_textDraw("Go back and win", 128.0f, 128.0f, g_highlight_color, FONT_SMALL_2, 1.0f);
            RR_textDraw("more races to", 128.0f, 142.0f, g_highlight_color, FONT_SMALL_2, 1.0f);
            RR_textDraw("upgrade your bike.", 128.0f, 156.0f, g_highlight_color, FONT_SMALL_2, 1.0f);
            RR_boxQueue(126.0f, 112.0f, 141.0f, 60.0f, g_panel_color);
        }
        RR_buttonHintsDraw(NULL, " EXIT", " BUY");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_stateRequest(GAME_STATE_RACE_SELECT);
            g_menu_cursor = 0;
            g_skin_picked[0] = 0;
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            if (g_player_info.money >= g_shop_bike.price) {
                g_player_info.money -= g_shop_bike.price;
                g_player_info.bike = g_shop_bike.bike;
                g_player_info.skin = g_picked_skins[0];
                if (g_player_info.gang == GANG_NONE || g_player_info.gang == GANG_SOLO_THRASHER_BIKE ||
                    g_player_info.gang == GANG_SOLO_RUMBLER_BIKE) {
                    if (g_player_info.bike < BIKE_KIND_SPORT_END) {
                        g_player_info.gang = GANG_SOLO_THRASHER_BIKE;
                    } else if (g_player_info.bike - BIKE_KIND_CRUISER_FIRST < BIKE_KIND_CRUISER_END - BIKE_KIND_CRUISER_FIRST) {
                        g_player_info.gang = GANG_SOLO_RUMBLER_BIKE;
                    }
                }
                s_shop_page = SHOP_PAGE_GANG;
            }
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_RIGHT) {
            g_shop_cursor++;
        } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
            g_shop_cursor--;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_skin_picked[0] = 1;
            if (g_cheats[CHEAT_COP_MODE]) {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0] + 1, SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
            } else {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0] + 1, SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
            }
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_skin_picked[0] = 1;
            if (g_cheats[CHEAT_COP_MODE]) {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0] - 1, SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
            } else {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0] - 1, SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
            }
        }
        if (g_picked_skins[0] > g_skin_count - 1) {
            g_picked_skins[0] = SKIN_SPORT_MALE_FIRST;
        }
        g_menu_cursor = 0;
    } else {
        dues = 0;
        gang = 0;
        sprite = 0;
        switch (g_player_info.gang) {
        case GANG_SOLO_THRASHER_BIKE:
        case GANG_SOLO_RUMBLER_BIKE:
        case GANG_NONE:
            dues = 100;
            if (RR_bikeIsThrasher(g_player_info.bike)) {
                sprite = UI_SPRITE_THRASHER;
                gang = GANG_THRASHERS;
                sprintf(line1, "\"We've got your back");
                sprintf(line2, "if you join up.\"");
                sprintf(line3, "Join the Thrashers?");
            } else {
                sprite = UI_SPRITE_RUMBLER;
                gang = GANG_RUMBLERS;
                sprintf(line1, "\"You're either with us,");
                sprintf(line2, "or you're against us.");
                sprintf(line3, "Join the Rumblers?");
            }
            sprintf(line4, "Dues: $%d (You have $%d)", dues, g_player_info.money);
            sprintf(yes, "Join");
            sprintf(no, "Go Solo");
            break;
        case GANG_THRASHERS:
        case GANG_THRASHERS_2:
            if (RR_bikeIsThrasher(g_player_info.bike)) {
                sprite = UI_SPRITE_THRASHER;
                gang = GANG_THRASHERS;
                dues = 80;
                sprintf(line1, "\"Stay with us: The crew's");
                sprintf(line2, "got to stick together!\"");
                sprintf(line3, "Rejoin the Thrashers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, g_player_info.money);
                sprintf(yes, "Rejoin");
                sprintf(no, "Go Solo");
            } else {
                sprite = UI_SPRITE_RUMBLER;
                gang = GANG_RUMBLERS;
                dues = 120;
                sprintf(line1, "\"Who needs those punks when");
                sprintf(line2, "you can ride with us?\"");
                sprintf(line3, "Join the Rumblers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, g_player_info.money);
                sprintf(yes, "Switch");
                sprintf(no, "Go Solo");
            }
            break;
        case GANG_RUMBLERS:
        case GANG_RUMBLERS_2:
            if (RR_bikeIsRumbler(g_player_info.bike)) {
                sprite = UI_SPRITE_RUMBLER;
                gang = GANG_RUMBLERS;
                dues = 80;
                sprintf(line1, "\"You're welcome to keep");
                sprintf(line2, "riding with us.\"");
                sprintf(line3, "Rejoin the Rumblers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, g_player_info.money);
                sprintf(yes, "Rejoin");
                sprintf(no, "Go Solo");
            } else {
                sprite = UI_SPRITE_THRASHER;
                gang = GANG_THRASHERS;
                dues = 120;
                sprintf(line1, "\"Better ditch those fools");
                sprintf(line2, "and come over to our crew.\"");
                sprintf(line3, "Join the Thrashers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, g_player_info.money);
                sprintf(yes, "Switch");
                sprintf(no, "Go Solo");
            }
            break;
        }
        RR_boxQueue(s_talk_panel_pos.x, s_talk_panel_pos.y, s_talk_panel_size.x, s_talk_panel_size.y, g_panel_color);
        RR_spriteDraw(g_ui_sprites, sprite, s_talk_picture_pos.x * sx, s_talk_picture_pos.y * sy, 0.0f, 0, 0, sx, sy,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        RR_textDraw(line1, s_talk_text_pos.x, s_talk_text_pos.y, g_menu_text_color, FONT_SMALL_2, 0.9f);
        RR_textDraw(line2, s_talk_text_pos.x, s_talk_text_pos.y + 16.0f, g_menu_text_color, FONT_SMALL_2, 0.9f);
        RR_textDraw(line3, s_talk_text_pos.x, s_talk_text_pos.y + 32.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
        RR_textDraw(line4, s_talk_text_pos.x, s_talk_text_pos.y + 49.0f, g_menu_text_color, FONT_SMALL_2, 0.85f);
        if (g_menu_input[0] & (MENU_INPUT_UP | MENU_INPUT_DOWN)) {
            g_menu_cursor ^= 1;
        }
        if (g_menu_cursor == 0) {
            if (g_player_info.money >= dues) {
                RR_colorCopy(join_color, g_pulse_color);
                RR_colorCopy(solo_color, g_menu_text_color);
            } else {
                RR_colorCopy(join_color, s_disabled_color);
                RR_colorCopy(solo_color, g_menu_text_color);
                g_menu_cursor = 1;
            }
        } else {
            RR_colorCopy(join_color, g_menu_text_color);
            RR_colorCopy(solo_color, g_pulse_color);
        }
        RR_colorPulse(g_pulse_yellow, g_pulse_grey);
        RR_textDraw("Join", 100.0f, 154.0f, join_color, FONT_LARGE, 1.0f);
        RR_textDraw("Go Solo", 100.0f, 178.0f, solo_color, FONT_LARGE, 1.0f);
        RR_buttonHintsDraw(NULL, NULL, " CHOOSE");
        if (g_menu_input[0] & MENU_INPUT_B) {
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            if (g_menu_cursor == 0) {
                g_player_info.gang = gang;
                g_player_info.money -= dues;
                if (g_player_info.first_gang == 0) {
                    g_player_info.first_gang = gang;
                }
            } else {
                g_player_info.gang = RR_bikeIsThrasher(g_player_info.bike) ? GANG_SOLO_THRASHER_BIKE
                                                                           : GANG_SOLO_RUMBLER_BIKE;
            }
            s_shop_page = SHOP_PAGE_BIKES;
            g_menu_cursor = 0;
            for (i = 0; i < g_career_race_counts[g_player_info.level]; i++) {
                if (!((0xF << (i * 4)) & g_player_info.wins[g_player_info.level])) {
                    all_qualified = 0;
                }
            }
            if (all_qualified) {
                g_player_info.level++;
                RR_levelUnlock(g_player_info.level, 1);
                g_race_index = 0;
                if (g_player_info.bike < BIKE_KIND_SPORT_END) {
                    weapon = g_level_weapon[g_player_info.level][0];
                } else {
                    weapon = g_level_weapon[g_player_info.level][1];
                }
                if (g_player_info.weapon_count[weapon] < WEAPON_MAX_CARRIED) {
                    g_player_info.weapon_count[weapon]++;
                }
                g_player_info.weapon = weapon;
                RR_stateRequest(GAME_STATE_LEVEL_WELCOME);
            } else {
                RR_stateRequest(GAME_STATE_RACE_SELECT);
            }
        }
    }
}

// GAME_STATE_GANG_SHOP, the gang bike shop: the same first page as RR_bikeShopRender; then the gang
// turns the player down ("Win some races and maybe we'll let you join ...!"), and A or Start goes on.
void RR_gangShopRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char cost[16];
    char money[24];
    char line1[40];
    char line2[40];
    char line3[40];
    char line4[40];
    s32 sprite;
    s32 weapon;

    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIG_GAME_BACKDROP, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_FARTHEST | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_BIKE_SHOP_HEADING, sx * 227.5f, sy * 37.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    if (s_shop_page == SHOP_PAGE_BIKES) {
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_SHOP_PANEL, sx * 195.0f, sy * 143.0f, s_backdrop_z, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      SPRITE_FLAG_LOAD_PRIORITY | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
        if (g_shop_cursor < 0) {
            g_shop_cursor = s_shop_bike_counts[g_player_info.level] - 1;
        } else if (g_shop_cursor >= s_shop_bike_counts[g_player_info.level]) {
            g_shop_cursor = 0;
        }
        g_shop_bike = g_shop_bikes[g_player_info.level][g_shop_cursor];
        g_racer_skins[0] = g_picked_skins[0];
        g_picked_bikes[0] = g_shop_bike.bike;
        g_racer_bikes[0] = g_shop_bike.bike;
        if (g_skin_picked[0] == 0) {
            g_picked_skins[0] = s_default_skins[g_shop_bike.bike];
        }
        g_riders->weapon_node = NULL;
        if (g_bike_insts != NULL) {
            RR_instListFree(g_bike_insts);
            g_bike_insts = NULL;
        }
        if (g_rider_insts != NULL) {
            RR_instListFree(g_rider_insts);
            g_rider_insts = NULL;
        }
        RR_instAddMenuRider(g_riders, 0, g_picked_skins[0], g_shop_bike.bike);
        if (RR_instAddMenuBike(g_bikes, 0, g_shop_bike.bike)) {
            RR_bikeLineupDraw(1, &s_shop_preview_pos, s_shop_preview_dist);
        }
        sprintf(cost, "$%ld", g_shop_bike.price);
        sprintf(money, "$%ld", g_player_info.money);
        RR_textDrawEx("Cost", sx * 185.0f, sy * 70.0f, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 255, FONT_SMALL_2, 1, 1, 1.0f);
        RR_textDraw(cost, 210.0f, 82.0f, g_money_color, FONT_LARGE, 1.0f);
        RR_textDrawEx("You have", sx * 45.0f, sy * 156.0f, g_menu_text_color[0], g_menu_text_color[1],
                      g_menu_text_color[2], g_menu_text_color[3], 0, 0, 0, 255, FONT_SMALL_2, 1, 1, 1.0f);
        RR_textDraw(money, 50.0f, 176.0f, g_money_color, FONT_LARGE, 1.0f);
        RR_bikeStatsDraw(40.0f, 56.0f);
        RR_buttonHintsDraw(NULL, " EXIT", " BUY");
        if (g_menu_input[0] & MENU_INPUT_B) {
            RR_stateRequest(g_state_links[g_state].alt);
            g_menu_cursor = 0;
            g_skin_picked[0] = 0;
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            if (g_player_info.money >= g_shop_bike.price) {
                g_player_info.money -= g_shop_bike.price;
                g_player_info.bike = g_shop_bike.bike;
                g_player_info.skin = g_picked_skins[0];
                if (RR_bikeIsThrasher(g_player_info.bike)) {
                    g_player_info.gang = GANG_SOLO_THRASHER_BIKE;
                } else if (RR_bikeIsRumbler(g_player_info.bike)) {
                    g_player_info.gang = GANG_SOLO_RUMBLER_BIKE;
                }
                s_shop_page = SHOP_PAGE_GANG;
            }
            g_menu_cursor = 0;
        } else if (g_menu_input[0] & MENU_INPUT_RIGHT) {
            g_shop_cursor++;
        } else if (g_menu_input[0] & MENU_INPUT_LEFT) {
            g_shop_cursor--;
        }
        if (g_menu_input[0] & MENU_INPUT_UP) {
            g_skin_picked[0] = 1;
            g_picked_skins[0]++;
            if (g_cheats[CHEAT_COP_MODE]) {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
            } else {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
            }
        } else if (g_menu_input[0] & MENU_INPUT_DOWN) {
            g_skin_picked[0] = 1;
            g_picked_skins[0]--;
            if (g_cheats[CHEAT_COP_MODE]) {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_LAST);
            } else {
                g_picked_skins[0] = RR_wrapI(g_picked_skins[0], SKIN_SPORT_MALE_FIRST, SKIN_COP_FIRST - 1);
            }
        }
        g_menu_cursor = 0;
    } else {
        sprite = 0;
        switch (g_player_info.gang) {
        case GANG_SOLO_THRASHER_BIKE:
        case GANG_SOLO_RUMBLER_BIKE:
        case GANG_NONE:
            if (RR_bikeIsThrasher(g_player_info.bike)) {
                sprite = UI_SPRITE_THRASHER;
                sprintf(line1, "Win some races and");
                sprintf(line2, "maybe we'll let you");
                sprintf(line3, "join the Thrashers!");
                sprintf(line4, (char *)s_str_blank);
            } else {
                sprite = UI_SPRITE_RUMBLER;
                sprintf(line1, "Win some races and");
                sprintf(line2, "maybe we'll let you");
                sprintf(line3, "join the Rumblers!");
                sprintf(line4, (char *)s_str_blank);
            }
            break;
        }
        RR_boxQueue(s_talk_panel_pos.x, s_talk_panel_pos.y, s_talk_panel_size.x, s_talk_panel_size.y, g_panel_color);
        RR_spriteDraw(g_ui_sprites, sprite, s_talk_picture_pos.x * sx, s_talk_picture_pos.y * sy, 0.0f, 0, 0, sx, sy,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        RR_textDraw(line1, s_talk_text_pos.x, s_talk_text_pos.y, g_menu_text_color, FONT_SMALL_2, 1.0f);
        RR_textDraw(line2, s_talk_text_pos.x, s_talk_text_pos.y + 16.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
        RR_textDraw(line3, s_talk_text_pos.x, s_talk_text_pos.y + 32.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
        RR_textDraw(line4, s_talk_text_pos.x, s_talk_text_pos.y + 48.0f, g_menu_text_color, FONT_SMALL_2, 1.0f);
        RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
        if (g_menu_input[0] & MENU_INPUT_B) {
        } else if (g_menu_input[0] & (MENU_INPUT_START | MENU_INPUT_A)) {
            s_shop_page = SHOP_PAGE_BIKES;
            g_menu_cursor = 0;
            RR_stateAdvance();
            if (g_player_info.bike < BIKE_KIND_SPORT_END) {
                weapon = g_level_weapon[g_player_info.level][0];
            } else {
                weapon = g_level_weapon[g_player_info.level][1];
            }
            if (g_player_info.weapon_count[weapon] < WEAPON_MAX_CARRIED) {
                g_player_info.weapon_count[weapon]++;
            }
            g_player_info.weapon = weapon;
        }
    }
}

// The pause menu's labels, used only from .data (its line tables, still asm).
const char s_str_quit[] = "Quit";
const char s_str_resume[] = "Resume";
const char s_str_quit_race[] = "Quit Race?";
const char s_str_adjust_camera[] = "Adjust Camera";
const char s_str_brightness[] = "Brightness:";
const char s_str_music_volume[] = "Music Volume:";

// The pause menu, by s_pause_page: the main one, "Quit Race?", the options (music volume, resolution,
// brightness), and adjusting the camera with the C buttons (Z resets it).
void RR_pauseMenuRender(void) {
    f32 x;
    f32 y;
    s32 i;
    f32 value_x, value_y;
    u8 rgba[4];
    u8 buf[24];

    RR_musicMute();
    RR_colorPulse(g_pulse_yellow, g_pulse_grey);
    x = y = 0.0f;
    switch (s_pause_page) {
    case PAUSE_PAGE_MAIN:
        g_pause_camera_adjust = 0;
        if (g_menu_input[g_pause_player] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 2);
        for (i = 0; (s_pause_lines + i)->text != NULL; i++) {
            if ((s_pause_lines + i)->x > 0.0f) {
                x = (s_pause_lines + i)->x;
            } else {
                x -= (s_pause_lines + i)->x;
            }
            if ((s_pause_lines + i)->y > 0.0f) {
                y = (s_pause_lines + i)->y;
            } else {
                y -= (s_pause_lines + i)->y;
            }
            RR_colorCopy(rgba, i != g_menu_cursor ? (s_pause_lines + i)->color : (s_pause_lines + i)->cursor_color);
            if ((s_pause_lines + i)->text[0]) {
                RR_textDraw((s_pause_lines + i)->text, x, y, rgba, (s_pause_lines + i)->font, (s_pause_lines + i)->scale);
            }
        }
        if ((g_menu_input[g_pause_player] & MENU_INPUT_B) || (g_menu_input[g_pause_player] & MENU_INPUT_START)) {
            g_pause_resume = 1;
            g_menu_cursor = 0;
            RR_musicFadeIn();
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_A) {
            if (g_menu_cursor == 0) {
                g_pause_resume = 1;
                g_menu_cursor = 0;
                RR_musicFadeIn();
            } else if (g_menu_cursor == 1) {
                if (g_state == GAME_STATE_LEVEL_RACE || g_state == GAME_STATE_LEVEL_COUNTDOWN) {
                    s_pause_page = PAUSE_PAGE_QUIT;
                    g_menu_cursor = 2;
                } else {
                    s_pause_page = PAUSE_PAGE_MAIN;
                    g_menu_cursor = 0;
                    g_screen_change_delay = 5;
                    g_frames_to_skip = 5;
                    g_pause_quit = 1;
                    RR_musicFadeIn();
                }
            } else if (g_menu_cursor == 2) {
                s_pause_page = PAUSE_PAGE_OPTIONS;
                g_menu_cursor = 0;
            }
        }
        break;
    case PAUSE_PAGE_QUIT:
        g_pause_camera_adjust = 0;
        if (g_menu_input[g_pause_player] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 1, 2);
        for (i = 0; (s_pause_quit_lines + i)->text != NULL; i++) {
            if ((s_pause_quit_lines + i)->x > 0.0f) {
                x = (s_pause_quit_lines + i)->x;
            } else {
                x -= (s_pause_quit_lines + i)->x;
            }
            if ((s_pause_quit_lines + i)->y > 0.0f) {
                y = (s_pause_quit_lines + i)->y;
            } else {
                y -= (s_pause_quit_lines + i)->y;
            }
            RR_colorCopy(rgba, i != g_menu_cursor ? (s_pause_quit_lines + i)->color : (s_pause_quit_lines + i)->cursor_color);
            if ((s_pause_quit_lines + i)->text[0]) {
                RR_textDraw((s_pause_quit_lines + i)->text, x, y, rgba, (s_pause_quit_lines + i)->font, (s_pause_quit_lines + i)->scale);
            }
        }
        if (g_menu_input[g_pause_player] & MENU_INPUT_B) {
            s_pause_page = PAUSE_PAGE_MAIN;
            g_menu_cursor = 0;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_START) {
            g_pause_resume = 1;
            s_pause_page = PAUSE_PAGE_MAIN;
            g_menu_cursor = 0;
            RR_musicFadeIn();
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_A) {
            if (g_menu_cursor == 1) {
                s_pause_page = PAUSE_PAGE_MAIN;
                g_menu_cursor = 0;
                g_screen_change_delay = 5;
                g_frames_to_skip = 5;
                g_pause_quit = 1;
                RR_musicFadeIn();
            } else {
                s_pause_page = PAUSE_PAGE_MAIN;
                g_menu_cursor = 0;
            }
        }
        break;
    case PAUSE_PAGE_OPTIONS:
        if (g_menu_input[g_pause_player] & MENU_INPUT_UP) {
            g_menu_cursor--;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_DOWN) {
            g_menu_cursor++;
        }
        g_menu_cursor = RR_wrapI(g_menu_cursor, 0, 3);
        if (g_menu_input[g_pause_player] & MENU_INPUT_LEFT) {
            switch (g_menu_cursor) {
            case 0:
                g_music_volume_race--;
                break;
            case 1:
                if (!g_low_memory && g_split_screen == SPLIT_SCREEN_1_VIEW && g_resize_clear_frames == 0) {
                    g_resolution--;
                }
                break;
            case 2:
                g_brightness -= 2;
                break;
            }
            g_music_volume_race = RR_wrapI(g_music_volume_race, 0, 10);
            g_resolution = RR_wrapI(g_resolution, RESOLUTION_NORMAL, RESOLUTION_HIGH);
            g_brightness = RR_wrapI(g_brightness, 1, 21);
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_RIGHT) {
            switch (g_menu_cursor) {
            case 0:
                g_music_volume_race++;
                break;
            case 1:
                if (!g_low_memory && g_split_screen == SPLIT_SCREEN_1_VIEW && g_resize_clear_frames == 0) {
                    g_resolution++;
                }
                break;
            case 2:
                g_brightness += 2;
                break;
            }
            g_music_volume_race = RR_wrapI(g_music_volume_race, 0, 10);
            g_resolution = RR_wrapI(g_resolution, RESOLUTION_NORMAL, RESOLUTION_HIGH);
            g_brightness = RR_wrapI(g_brightness, 1, 21);
        }
        g_pause_camera_adjust = g_menu_cursor == 3;
        for (i = 0; s_pause_options_lines[i].text != NULL; i++) {
            MenuLine *line = &s_pause_options_lines[i];

            if (line->x > 0.0f) {
                x = line->x;
            } else {
                x -= line->x;
            }
            if (line->y > 0.0f) {
                y = line->y;
            } else {
                y -= line->y;
            }
            buf[0] = 0;
            switch (i) {
            case 0:
                sprintf(buf, "%d", g_music_volume_race);
                break;
            case 1:
                switch (g_resolution) {
                case RESOLUTION_NORMAL:
                default:
                    sprintf(buf, "Normal Res");
                    break;
                case RESOLUTION_WIDE:
                    sprintf(buf, "Wide Res");
                    break;
                case RESOLUTION_LETTERBOX:
                    sprintf(buf, "Letterbox Res");
                    break;
                case RESOLUTION_HIGH:
                    sprintf(buf, "High Res");
                    break;
                }
                break;
            case 2:
                sprintf(buf, "%d", g_brightness);
                break;
            }
            RR_colorCopy(rgba, i != g_menu_cursor ? line->color : line->cursor_color);
            if ((s_pause_options_lines + i)->text[0]) {
                RR_textDraw((s_pause_options_lines + i)->text, x, y, rgba, (s_pause_options_lines + i)->font, (s_pause_options_lines + i)->scale);
            }
            if (buf[0]) {
                value_x = line->value_x > 0.0f ? line->value_x : x - line->value_x;
                value_y = line->value_y > 0.0f ? line->value_y : y - line->value_y;
                RR_textDraw(buf, value_x, value_y, rgba, line->font, line->scale);
            }
        }
        if (g_menu_input[g_pause_player] & MENU_INPUT_B) {
            g_pause_camera_adjust = 0;
            s_pause_page = PAUSE_PAGE_MAIN;
            g_menu_cursor = 0;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_START) {
            g_pause_resume = 1;
            g_pause_camera_adjust = 0;
            s_pause_page = PAUSE_PAGE_MAIN;
            g_menu_cursor = 0;
            RR_musicFadeIn();
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_A) {
            if (g_menu_cursor == 3) {
                s_pause_page = PAUSE_PAGE_CAMERA;
                g_menu_cursor = 0;
            }
        }
        break;
    case PAUSE_PAGE_CAMERA:
        RR_textDraw("Adjust: C-Buttons Back: A-Button", 100.0f, 150.0f, g_pulse_color, FONT_SMALL_2, 0.82f);
        RR_textDraw("Restore Default: Z-Button", 120.0f, 190.0f, g_pulse_color, FONT_SMALL_2, 0.82f);
        g_pause_camera_adjust = 1;
        if ((g_menu_input[g_pause_player] & MENU_INPUT_B) || (g_menu_input[g_pause_player] & MENU_INPUT_A)) {
            s_pause_page = PAUSE_PAGE_OPTIONS;
            g_menu_cursor = 0;
            g_pause_camera_adjust = 0;
        } else if (g_menu_input[g_pause_player] & MENU_INPUT_START) {
            g_pause_resume = 1;
            g_pause_camera_adjust = 0;
            s_pause_page = PAUSE_PAGE_MAIN;
            g_menu_cursor = 0;
        }
        if (g_menu_input[g_pause_player] & MENU_INPUT_Z) {
            RR_cameraResetZoom(g_pause_player);
        }
        break;
    }
}

// Black screen: "No Controller", "Please Power Off and Attach Controller".
void RR_noControllerRender(void) {
    f32 rgba[4];

    rgba[0] = rgba[1] = rgba[2] = 0.0f;
    rgba[3] = 1.0f;
    RR_boxQueue(0.0f, 0.0f, g_screen_width / 320.0f * 320.0f, g_screen_height / 240.0f * 240.0f,
                  rgba);
    RR_textDraw("No Controller", 60.0f, 80.0f, g_highlight_color, FONT_LARGE, 1.0f);
    RR_textDraw("Please Power Off and Attach Controller", 60.0f, 120.0f, g_highlight_color, FONT_LARGE, 0.65f);
}

// Reads the menu input, then draws the screen of the current state (the menu backdrop for
// states without one). GAME_STATE_TITLE is the boot intro, or "No Controller".
void RR_frontendRender(void) {
    RR_menuInputUpdate();
    switch (g_state) {
    case GAME_STATE_TITLE:
        if (!(g_cont_pattern & 1)) {
            RR_noControllerRender();
            RR_pakDetect();
        } else {
            RR_musicPlay();
            if (g_intro_skip == 0) {
                RR_introRender();
                return;
            }
            RR_musicStop();
            RR_pakMenuRender();
        }
        g_frame_count = 21;
        break;
    case GAME_STATE_ATTRACT_LOAD:
    case GAME_STATE_SINGLE_LOAD:
        RR_raceLoadBackdropDraw();
        break;
    case GAME_STATE_MULTI_LOAD:
        RR_multiLoadBackdropDraw();
        break;
    case GAME_STATE_LEVEL_LOAD:
        RR_levelRaceBackdropDraw();
        break;
    case GAME_STATE_SINGLE_STATS:
    case GAME_STATE_LEVEL_STATS:
    case GAME_STATE_MULTI_STATS:
        RR_statsBackdropDraw();
        break;
    case GAME_STATE_MAIN_MENU:
        RR_optionsMenuRender();
        break;
    case GAME_STATE_RACE_SETUP:
        RR_raceSetupRender();
        break;
    case GAME_STATE_GAME_SELECT:
        RR_gameSelectRender();
        break;
    case GAME_STATE_MULTI_SETUP:
        RR_multiSetupRender();
        break;
    case GAME_STATE_NAME_ENTRY:
        RR_nameEntryRender();
        break;
    case GAME_STATE_GANG_SHOP:
        RR_gangShopRender();
        break;
    case GAME_STATE_BIKE_SHOP:
        RR_bikeShopRender();
        break;
    case GAME_STATE_RACE_SELECT:
        RR_levelMenuRender();
        break;
    case GAME_STATE_WRECKED_BILL:
        RR_repairBillRender();
        break;
    case GAME_STATE_WRECKED_CARD:
        RR_wreckedCardRender();
        break;
    case GAME_STATE_BUSTED_FINE:
        RR_bustedFineRender();
        break;
    case GAME_STATE_BUSTED_CARD:
        RR_bustedCardRender();
        break;
    case GAME_STATE_NOT_QUALIFIED:
        RR_raceEndBackdropDraw();
        break;
    case GAME_STATE_QUALIFIED:
        RR_qualifiedBackdropDraw();
        break;
    case GAME_STATE_GAME_OVER:
        RR_gameOverRender();
        break;
    case GAME_STATE_LEVEL_WELCOME:
        RR_levelWelcomeRender();
        break;
    case GAME_STATE_CODE_REWARD:
        RR_codeRewardRender();
        break;
    default:
        RR_menuBackdropDraw();
        break;
    }
}

// The button hints along the bottom of the menu screens: up to three "<glyph> <text>" pairs
// ("+", "B" and "A" glyphs in their own colours), centred as a group. NULL skips a pair.
void RR_buttonHintsDraw(char *plus_hint, char *b_hint, char *a_hint) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 plus_width, b_width, a_width, x;

    if (plus_hint) {
        plus_width = (strlen(plus_hint) + 2) * 5.0f + 6.0f;
    } else {
        plus_width = 0.0f;
    }
    if (b_hint) {
        b_width = (strlen(b_hint) + 2) * 5.0f + 6.0f;
    } else {
        b_width = 0.0f;
    }
    if (a_hint) {
        a_width = (strlen(a_hint) + 2) * 5.0f + 6.0f;
    } else {
        a_width = 0.0f;
    }
    x = (88.0f - plus_width - b_width - a_width) * 0.5f;
    x += 211.0f;
    if (plus_hint) {
        RR_textDrawEx("+", x * sx, sy * 206.0f, s_hint_plus_color[0] * 255.0f, s_hint_plus_color[1] * 255.0f,
                      s_hint_plus_color[2] * 255.0f, s_hint_plus_color[3] * 255.0f, 0, 0, 0, 0, FONT_SMALL_2, 0, 1,
                      1.0f);
        RR_textDraw(plus_hint, x + 6.0f, 207.0f, s_hint_text_color, FONT_SMALL_2, 0.82f);
    }
    x += plus_width;
    if (b_hint) {
        RR_textDrawEx("B", x * sx, sy * 206.0f, s_hint_b_color[0] * 255.0f, s_hint_b_color[1] * 255.0f,
                      s_hint_b_color[2] * 255.0f, s_hint_b_color[3] * 255.0f, 0, 0, 0, 0, FONT_SMALL_2, 0, 1, 1.0f);
        RR_textDraw(b_hint, x + 6.0f, 207.0f, s_hint_text_color, FONT_SMALL_2, 0.82f);
    }
    x += b_width;
    if (a_hint) {
        RR_textDrawEx((char *)s_str_a, x * sx, sy * 206.0f, s_hint_a_color[0] * 255.0f,
                      s_hint_a_color[1] * 255.0f, s_hint_a_color[2] * 255.0f, s_hint_a_color[3] * 255.0f, 0, 0,
                      0, 0, FONT_SMALL_2, 0, 1, 1.0f);
        RR_textDraw(a_hint, x + 6.0f, 207.0f, s_hint_text_color, FONT_SMALL_2, 0.82f);
    }
}

// Queues a filled box; RR_boxQueueFlush draws the queue.
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba) {
    BoxCmd *b = s_box_queue_top;

    b->x = x;
    b->y = y;
    b->w = w;
    b->h = h;
    b->rgba[0] = rgba[0];
    b->rgba[1] = rgba[1];
    b->rgba[2] = rgba[2];
    b->rgba[3] = rgba[3];
    s_box_queue_top = b + 1;
}

// Draws the queued boxes, last queued first, and empties the queue.
void RR_boxQueueFlush(void) {
    for (s_box_queue_top--; s_box_queue_top >= s_box_queue; s_box_queue_top--) {
        RR_rectFill(s_box_queue_top->x, s_box_queue_top->y, s_box_queue_top->w,
                    s_box_queue_top->h, s_box_queue_top->rgba);
    }
    s_box_queue_top = s_box_queue;
}

// Draws a filled rectangle: sets the 2D render state and the primitive colour, then an
// untextured, scissored texture rectangle (clamped to 0 on the left and top).
void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba) {
    g_combine_mode = 0;
    g_texture_loaded = NULL;
    gCmd(g_gfx_head++, 0xE7000000, 0);
    gCmd(g_gfx_head++, 0xE3000A01, 0);
    gCmd(g_gfx_head++, 0xE3000C00, 0);
    gCmd(g_gfx_head++, 0xE3001001, 0);
    gCmd(g_gfx_head++, 0xE3000F00, 0);
    gCmd(g_gfx_head++, 0xE2001E01, 1);
    gCmd(g_gfx_head++, 0xE3001201, 0x2000);
    gCmd(g_gfx_head++, 0xE200001C, 0x504240);
    gCmd(g_gfx_head++, 0xE7000000, 0);
    gCmd(g_gfx_head++, 0xFA000000,
         SHIFTL(rgba[0] * 255.0f, 24, 8) | SHIFTL(rgba[1] * 255.0f, 16, 8) |
             SHIFTL(rgba[2] * 255.0f, 8, 8) | SHIFTL(rgba[3] * 255.0f, 0, 8));
    gCmd(g_gfx_head++, 0xFCFFFFFF, 0xFFFDF6FB);
    gCmd(g_gfx_head++, 0xD7000000, 0x80008000);
    gCmd(g_gfx_head++,
         0xE4000000 | SHIFTL(MAX((s16)((x + w) * 4.0f), 0), 12, 12) |
             SHIFTL(MAX((s16)((y + h) * 4.0f), 0), 0, 12),
         SHIFTL(MAX((s16)(x * 4.0f), 0), 12, 12) | SHIFTL(MAX((s16)(y * 4.0f), 0), 0, 12));
    gCmd(g_gfx_head++, 0xE1000000, 0);
    gCmd(g_gfx_head++, 0xF1000000, 0);
}

// Moves s_menu_slide towards 0 by a clamped fraction of itself; snaps to 0 below 0.001.
void RR_menuSlideUpdate(void) {
    s_menu_slide -= RR_clampF(s_menu_slide * s_menu_slide_rate, s_menu_slide_min_step, s_menu_slide_max_step);
    if (s_menu_slide < 0.001f) {
        s_menu_slide = 0.0f;
    }
}

void RR_menuSlideStart(void) {
    s_menu_slide = 1.0f;
}

// Draws a string of button codes as glyph sprites, 18 apart: A B Z L R S (Start), ^ < > v (C buttons),
// u l d r (D-pad; d shows right and r down, nothing uses them); '&' and '|' draw the words "and" / "or".
// Stops at any other character.
void RR_buttonGlyphsDraw(u8 *str, f32 x, f32 y) {
    s32 i;
    s32 sprite;

    x += 8.0f;
    y += 8.0f;
    for (i = 0; str[i] != 0; i++) {
        switch (str[i]) {
        case 'A':
            sprite = UI_SPRITE_BUTTON_A;
            break;
        case 'B':
            sprite = UI_SPRITE_BUTTON_B;
            break;
        case 'Z':
            sprite = UI_SPRITE_BUTTON_Z;
            break;
        case 'L':
            sprite = UI_SPRITE_BUTTON_L;
            break;
        case 'R':
            sprite = UI_SPRITE_BUTTON_R;
            break;
        case 'S':
            sprite = UI_SPRITE_BUTTON_START;
            break;
        case '^':
            sprite = UI_SPRITE_BUTTON_C_UP;
            break;
        case '<':
            sprite = UI_SPRITE_BUTTON_C_LEFT;
            break;
        case '>':
            sprite = UI_SPRITE_BUTTON_C_RIGHT;
            break;
        case 'v':
            sprite = UI_SPRITE_BUTTON_C_DOWN;
            break;
        case 'u':
            sprite = UI_SPRITE_BUTTON_D_UP;
            break;
        case 'l':
            sprite = UI_SPRITE_BUTTON_D_LEFT;
            break;
        case 'd':
            sprite = UI_SPRITE_BUTTON_D_RIGHT;
            break;
        case 'r':
            sprite = UI_SPRITE_BUTTON_D_DOWN;
            break;
        case '&':
            RR_textDraw("and", x - 8.0f, y - 6.0f, g_menu_text_color, FONT_SMALL_2, 0.82f);
            x += 2.0f;
            sprite = 0;
            break;
        case '|':
            RR_textDraw("or", x - 8.0f, y - 6.0f, g_menu_text_color, FONT_SMALL_2, 0.82f);
            x -= 2.0f;
            sprite = 0;
            break;
        default:
            return;
        }
        if (sprite) {
            RR_spriteDraw(g_ui_sprites, sprite, x, y, 0.0f, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          1.0f, 1.0f, 1.0f, SPRITE_FLAG_LOAD_PRIORITY, SCREEN_PART_ALL);
        }
        x += 18.0f;
    }
}
