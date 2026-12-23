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
#include "gfx.h"
#include "menu.h"
#include "model.h"
#include "race.h"
#include "racer.h"
#include "sound.h"
#include "sprite.h"
#include "state.h"
#include "text.h"

// A line of the scrolling credits (D_8009E2C8; text NULL ends the table).
typedef struct {
    char *text;             // left column
    char *text2;            // right column
    u16 font;
    u8 big;                 // left column at full size
    s8 gap;                 // extra space below, in 1/127 of a line
} CreditLine;

// One bike model's size in the line-up.
typedef struct {
    f32 radius;
    f32 unk_4;
    f32 height;
    u8 pad[0x80];
} BikeInfo;

// A filled box waiting in the box queue (RR_boxQueue).
typedef struct {
    f32 x, y, w, h;
    f32 rgba[4];
} BoxCmd;

extern s8 g_stick_x[4];
extern s8 g_stick_y[4];
extern u16 g_menu_buttons[4];
extern f32 g_pulse_color_f[4];
extern u8 g_pulse_color[4];
extern s32 g_menu_input[4];
extern f32 g_stick_repeat_time[4];
extern f32 g_menu_repeat_time[4];
extern s32 g_screen_width;
extern s32 g_screen_height;
extern u16 g_controller_buttons[4];
extern u16 g_intro_skip;
extern SpriteBank *g_ui_sprites;
extern f32 g_legal_bg_color[4];
extern char *g_legal_text[];
extern u8 g_intro_text_color[4];
extern u16 g_low_memory;
extern s32 g_title_frames;
extern u8 g_welcome_colors[24][3];
extern u8 g_welcome_color[4];
extern f32 g_welcome_speed[24][2];
extern f32 g_welcome_angle[24][2];
extern f32 g_welcome_radius;
extern f32 g_welcome_spin;
extern f32 g_welcome_alpha;
extern f32 D_8009E13C[4];
extern f32 D_8009E14C[4];
extern u8 D_800A7758[][8];
extern Vec2f g_welcome_pos[24];
extern u16 D_8009E224;
extern u16 D_8009EB36;
extern u16 D_8009EB28;
extern f32 D_8009EB2C;
extern f32 D_8009EB30;
extern f32 D_800A4EF8;
extern f32 D_800A4EFC;
extern u8 D_8009E208[4];
extern Racer D_800D8570[];
extern u32 D_800A6574;     // racers
extern s32 D_800A6680;     // race, index in the level's list
extern s32 D_800A6684;
extern u32 D_8009CC54;     // resolution: 0 normal, 1 wide, 2 letterbox, 3 high
extern s32 D_8009CD6C;
extern s32 D_800D5C68;     // music volume "Elsewhere", 0 - 10
extern s32 D_800D5C6C;     // music volume "In Game", 0 - 10
extern s32 D_8009E128;     // options cursor
extern s32 D_8009E2C4;     // options page: 0 menu, 1 settings, 2 credits, 4 controls
extern CreditLine D_8009E2C8[];
extern s32 D_8009E94C;     // code reward page
extern f32 D_8009E950;     // credits scroll position
extern MenuLine D_8009E954[];
extern char *D_8009EA50[]; // what each control does
extern u8 *D_8009EA88[];   // and its buttons
extern BikeInfo D_8009F6B4[];
extern f32 D_8009EB24;
extern char *D_8009DEB0[];
extern u8 D_8009E1F8[4];
extern f32 D_8009E18C[4];
extern s8 D_8009DE30[][3];
extern f32 D_8009E1AC[4]; // panel colour
extern f32 D_8009E210;     // slide of the lower menu lines, 1 to 0
extern f32 g_menu_slide_x;  // how far; RR_multiSetupRender only matches with this name (docs/compiler.md)
extern u32 D_8009EABC;     // opponents' skill, 0 - 4
extern s32 D_8009EAC0;     // opponents, 0 - 2
extern s32 D_8009EAC4;     // traffic, 0 - 3
extern s32 D_8009EAC8;     // cops, 0 - 3
extern s32 D_8009EACC;     // pedestrians, 0 - 3
extern s32 D_8009EAE4;
extern u16 D_8009EAE8[4];    // the skin was picked by hand
extern MenuLine D_8009EB4C[];
extern Vec3f D_8009EC90;
extern f32 D_8009EC9C;
extern s32 D_8009ECA0;     // page: 0 the options, 1 the bike
extern s32 D_8009ECA4;     // something changed: 1 stop at the ends of the lists, 2 wrap around
extern f32 D_8009ECA8;     // slide of the setup lines, 0 to 1
extern f32 D_8009ECAC;
extern f32 D_8009ECB0;
extern f32 D_8009ECB4;
extern LevelChoice D_8009ECB8[8];
extern s32 D_8009ED18;     // index in D_8009ECB8
extern s32 D_8009F400[];
extern s32 D_8009F5D8[];
extern s32 D_8009F660[];
extern u32 D_8009F670[];   // skin per player
extern u8 D_8009DE90[];    // default skin per bike
extern u16 D_800A5334[15]; // levels and race lists unlocked
extern s32 D_800A64D8;     // track
extern s32 D_800A64DC;
extern char *D_800A64E8;   // its name
extern TrackInfo *D_800A6524;
extern u32 D_800A6570;     // cops
extern f32 D_800A65F8;
extern f32 D_800A6688;     // length of the track
extern s32 D_800A6690;     // level
extern s32 D_800A66B0;     // bike shown, index in the level's list
extern s32 D_800A66B8[];   // bikes per level
extern Unk800D8510 *D_800A6854[]; // the lists
extern s32 D_800A7378[];   // tracks of the races of levels 5, 6 and 7
extern s32 D_800A739C[];
extern s32 D_800A73BC[];
extern RaceSetup *D_800A740C[]; // races of each level
extern s32 D_800A7420[];   // and how many
extern f32 D_800A74B0;
extern f32 D_800A74B4;
extern f32 D_800A74B8;
extern CheatFlags D_800A77C8;
extern u32 D_800BC9C0;     // Rider and Bike count
extern Rider *D_800D1300;
extern Bike *D_800D13C8;
extern u8 D_8009E1F4[4];
extern char *D_8009E2AC;   // "NO CONTROLLER PAK DETECTED"
extern char *D_8009E2B0;   // "GAME CANNOT BE SAVED"
extern char *D_8009E2B8;   // "Corrupted Controller Pak Found"
extern char *D_8009E2BC;   // "New Controller PAK Inserted"
extern u32 D_8009ED1C;     // Controller Pak repair: 0 none, 1 failed or done, above that frames left of trying
extern s32 D_8009ED20;     // the pak error on screen
extern s32 D_8009ED24;     // frames until its message shows
extern u16 D_800B0AA0;
extern u16 D_800C0448;     // the pak is full
extern s32 g_pak_error;
extern s32 D_800A68A0[]; // repair cost per level
extern s32 D_800A68B4[]; // fine per level
extern s32 D_8009F05C;   // which cop picture (1 or 2), 0 = pick one
extern Vec2f D_8009E108; // cop picture position
extern Vec2f D_8009E110; // panel position
extern Vec2f D_8009E118; // panel size
extern Vec2f D_8009E120; // text position
extern u8 D_8009E1EC[4];
extern s32 D_8009F070;          // shop page: 0 = the bikes, 1 = the gang's words
extern Vec3f D_8009F060;
extern f32 D_8009F06C;
extern s32 D_800A6620[][2];
extern s32 D_800A73F8[];        // races per level
extern s32 D_800A17F4;
extern s32 D_8009F24C;          // pause menu page
extern u16 D_8009F248;          // the page adjusts the camera with the C buttons
extern MenuLine D_8009F074[];
extern MenuLine D_8009F104[];
extern MenuLine D_8009F194[];
extern s32 D_800A74A4;          // the player who paused
extern u16 D_800A74A0;
extern u16 D_800A7490;
extern s32 D_8009CC4C;
extern s32 D_8009CCB4;
extern s32 D_8009CC58;          // brightness
extern s32 D_800A4F24;
extern s32 D_800B1A20;
extern s32 D_8009DB2C;
extern u8 g_cont_pattern;    // osContInit's bit pattern (bit n: controller n+1 present)
extern BoxCmd *g_box_queue_top;
extern BoxCmd g_box_queue[];
extern f32 D_8009E15C[4];
extern f32 D_8009E16C[4];
extern f32 D_8009E17C[4];
extern u8 D_8009E200[4];
extern f32 D_8009E214;
extern f32 D_8009E21C;
extern f32 D_8009E220;
extern f32 D_8009E1BC[4];
extern u8 D_8009EF9C[][10]; // name entry: the letter grid, "" ends it; ' ' is DONE, '@' a space
extern Vec2f D_8009F034;    // its position
extern Vec2f D_8009F03C;    // and cell size
extern Vec2f D_8009F044;    // position of the name
extern Vec2f D_8009F04C;    // cursor, in pixels from the grid's corner
extern Vec2f D_8009F054;    // its speed
extern s32 D_800A668C;      // letter being entered
extern u8 D_8009E1F0[4];
extern u8 D_8009E204[4];
extern s32 D_8009EF68;      // level menu page: 0 menu, 1 save, 2 "Overwrite?", 3 "Quit Game?"
extern s32 D_8009EF6C;      // slot to overwrite
extern f32 D_8009EF70;      // when the message in D_8009EF74 goes away
extern char D_8009EF74[40];
extern RaceSetup *D_800A73E4[]; // races of each level
extern s32 D_8009EAD0;      // opponents' skill, 0 - 4
extern s32 D_8009EAD4;      // computer opponents
extern s32 D_8009EAD8;      // traffic
extern s32 D_8009EADC;      // cops (never shown)
extern s32 D_8009EAE0;      // pedestrians, 0 - 3
extern s32 D_8009EB34;
extern s32 D_8009EB38[];
extern MenuLine D_8009ED28[]; // lines of the vs. setup, page 0
extern MenuLine D_8009ED94[]; // and page 1
extern char *D_8009EED8[];  // what the kinds of game are about, NULL ends each
extern char *D_8009EEE4[];
extern char *D_8009EEF0[];
extern char *D_8009EF04[];
extern char *D_8009EF18[];
extern s32 D_8009EF28;      // page: 0 kind of game, 1 the race, 2 the bikes
extern s32 D_8009EF2C[4];   // players: 0 not in, 1 picking a bike, 2 ready
extern s32 D_8009EF3C[];    // bike shown, index in the level's list
extern s32 D_8009EF5C;      // players
extern s8 D_8009EF60[6];    // which lines of page 1 from the third on can be changed
extern u32 D_800A6578;      // players
extern s32 D_800A73D0[];
extern char *D_800A745C[];  // names of the kinds of game
extern u16 D_800A7520[4];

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
void func_8007DB5C(void *src, void *dst);
void RR_buttonGlyphsDraw(u8 *str, f32 x, f32 y);
void RR_buttonHintsDraw(char *a, char *b, char *c);
void func_80047BC0(void);
void func_80047C94(void);
void RR_envColorWhite(void);
void RR_viewSetLayout(s32 layout);
void func_80015CFC(s32 i, s32 border, u16 clear);
void func_80016374(s32 i);
void RR_viewSetFov(f32 fov);
void RR_viewSetFar(f32 far);
void RR_viewSetAspect(f32 aspect);
void RR_viewCameraSet(Vec3f *eye, Vec3f *at, Vec3f *up, s32 i);
void RR_viewBasisFromCamera(s32 i);
void RR_viewBuildMatrices(void);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void func_8000F9E8(Node *m, s32 b);
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void func_80047A9C(void);
void RR_trackMapBuild(void);
f32 RR_angleDiff(f32 a, f32 b);
void RR_trackMapDraw(Vec3f *v, Vec4f *q);
s32 RR_wrapI(s32 x, s32 lo, s32 hi);
s32 RR_strCopy(char *dst, char *src);
void func_8005F420(s32 id, u16 below); // sets unlock flag id (D_800A5334); below: and all under it
void func_8007D970(void);
void func_80024B9C(void);
void func_8000FF64(Node *m, s32 b);
char *RR_strCopyN(char *dst, char *src, s32 n);
s32 RR_clampI(s32 x, s32 lo, s32 hi);
void func_8002FF54(void);
void func_8002FFC0(void);
s32 func_80046F68(Rider *o, s32 arg1, u32 kind);
void func_800470F0(Bike *o, s32 arg1, s32 skin, u32 kind);
s32 func_80047D68(void);
void func_80048034(void);
f32 func_800696E0(TrackInfo *t);
void RR_instListFree(Inst *list);
s32 RR_pakScan(void);
s32 RR_saveSlotInfo(s32 slot, char *name, s32 *a, s32 *b);
s32 RR_saveRead(s32 slot, PlayerInfo *data);
void RR_pakReinit(void);
void RR_playerInfoReset(PlayerInfo *p);
void func_800561D0(void);
void func_8000B8BC(void);
s32 RR_randI(s32 n);
void func_80058D0C(void);
void func_80058D2C(void);
void RR_cameraResetZoom(s32 player);
u32 strlen(const char *s);
void func_8001F9F4(void);
s32 RR_saveWrite(s32 slot, PlayerInfo *data);

// The bikes' names, used only from .data (still asm).
const char D_800011D0[] = "Police";
const char D_800011D8[] = "Hammerhead";
const char D_800011E4[] = "Executioner";
const char D_800011F0[] = "DMG 750";
const char D_800011F8[] = "Scootster 125";
const char D_80001208[] = "Razorback 1600";
const char D_80001218[] = "Rattler 1500";
const char D_80001228[] = "Razorback 1200";
const char D_80001238[] = "Rattler 1100";
const char D_80001248[] = "Razorback 900";
const char D_80001258[] = "Rattler 950";
const char D_80001264[] = "Razorback 750";
const char D_80001274[] = "Rattler 800";
const char D_80001280[] = "Razorback 650";
const char D_80001290[] = "Rattler 600";
const char D_8000129C[] = "Unused";
const char D_800012A4[] = "DuMoto 1100";
const char D_800012B0[] = "Firecracker 1300";
const char D_800012C4[] = "DuMoto 959";
const char D_800012D0[] = "Firecracker 900";
const char D_800012E0[] = "DuMoto 750";
const char D_800012EC[] = "Firecracker 700";
const char D_800012FC[] = "DuMoto 600";
const char D_80001308[] = "Firecracker 650";
const char D_80001318[] = "Firecracker 400";
const char D_80001328[] = "DuMoto 500";

void RR_colorCopy(u8 *dst, u8 *src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
}

// Blends colours a and b (f32 rgba) by a cosine of the clock, into g_pulse_color_f and
// g_pulse_color (u8 rgba).
void RR_colorPulse(f32 *a, f32 *b) {
    f32 t = __cosf(g_clock * 10.0f) * 0.5f + 0.5f;
    f32 u = 1.0f - t;

    g_pulse_color_f[0] = a[0] * t + b[0] * u;
    g_pulse_color[0] = g_pulse_color_f[0] * 255.0f;
    g_pulse_color_f[1] = a[1] * t + b[1] * u;
    g_pulse_color[1] = g_pulse_color_f[1] * 255.0f;
    g_pulse_color_f[2] = a[2] * t + b[2] * u;
    g_pulse_color[2] = g_pulse_color_f[2] * 255.0f;
    g_pulse_color_f[3] = a[3] * t + b[3] * u;
    g_pulse_color[3] = g_pulse_color_f[3] * 255.0f;
}

// Sets the d-pad bits for a pushed stick, at most every 0.05 s.
void RR_menuStickToDpad(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (g_stick_repeat_time[i] < g_clock || g_clock + 10000.0f < g_stick_repeat_time[i]) {
            if (g_stick_x[i] > 60) {
                g_menu_buttons[i] |= 0x100;
                g_stick_repeat_time[i] = g_clock + 0.05f;
            }
            if (g_stick_x[i] < -60) {
                g_menu_buttons[i] |= 0x200;
                g_stick_repeat_time[i] = g_clock + 0.05f;
            }
            if (g_stick_y[i] > 40) {
                g_menu_buttons[i] |= 0x800;
                g_stick_repeat_time[i] = g_clock + 0.05f;
            }
            if (g_stick_y[i] < -40) {
                g_menu_buttons[i] |= 0x400;
                g_stick_repeat_time[i] = g_clock + 0.05f;
            }
        }
    }
}

// Menu events: 1 Start, 4 A, 2 B, 0x40 right, 0x20 left, 8 up, 0x10 down; C-up, C-down,
// R and Z add 0x200, 0x400, 0x80 and 0x100. None in a state's first 20 frames.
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
        if (g_menu_repeat_time[i] < now || now + 10000.0f < g_menu_repeat_time[i]) {
            if (g_menu_buttons[i] & 0x1000) {
                g_menu_input[i] = 1;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 0x8000) {
                g_menu_input[i] = 4;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 0x4000) {
                g_menu_input[i] = 2;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 0x100) {
                g_menu_input[i] = 0x40;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 0x200) {
                g_menu_input[i] = 0x20;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 0x800) {
                g_menu_input[i] = 8;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 0x400) {
                g_menu_input[i] = 0x10;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 1) {
                g_menu_input[i] = 0x40;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 2) {
                g_menu_input[i] = 0x20;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 8) {
                g_menu_input[i] |= 0x200;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 4) {
                g_menu_input[i] |= 0x400;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 0x10) {
                g_menu_input[i] |= 0x80;
                g_menu_repeat_time[i] = now + 0.3f;
            } else if (g_menu_buttons[i] & 0x2000) {
                g_menu_input[i] |= 0x100;
                g_menu_repeat_time[i] = now + 0.3f;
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
        if (g_menu_repeat_time[i] < now || now + 10000.0f < g_menu_repeat_time[i]) {
            if (g_menu_buttons[i] & 0x1000) {
                g_menu_input[i] = 1;
                g_menu_repeat_time[i] = now + 0.3f;
            }
        }
    }
}

// The legal text and the Controller Pak messages, used only from .data (still asm).
const char D_80001378[] = "Licensed by Nintendo";
const char D_80001390[] = "Nintendo of America Inc.";
const char D_800013AC[] = "and registered trademarks of";
const char D_800013CC[] = "and the 3-D \"N\" logo are trademarks";
const char D_800013F0[] = "Nintendo, The Official Seal, Nintendo 64";
const char D_8000141C[] = "TM THQ Inc. All rights reserved.";
const char D_80001440[] = "Pacific Coast Power & Light Co. Logo";
const char D_80001468[] = "are trademarks of THQ Inc.";
const char D_80001484[] = "by Electronic Arts. THQ and the THQ logo";
const char D_800014B0[] = "by THQ Inc. under exclusive license";
const char D_800014D4[] = "Road Rash 64 is published and distributed";
const char D_80001500[] = "and/or other countries.";
const char D_80001518[] = "of Electronic Arts in the U.S.";
const char D_80001538[] = "trademark or registered trademark";
const char D_8000155C[] = "All rights reserved. Road Rash is a";
const char D_80001580[] = "Road Rash (c) 1998, 1999 Electronic Arts.";
const char D_800015AC[] = "NO CONTROLLER PAK DETECTED";
const char D_800015C8[] = "GAME CANNOT BE SAVED";
const char D_800015E0[] = "Controller PAK File Invalid";
const char D_800015FC[] = "Corrupted Controller Pak Found";
const char D_8000161C[] = "New Controller PAK Inserted";

// State 1: three logos, the legal text, the Expansion Pak note, then the title page.
void RR_introRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    s32 i;
    f32 y;

    if (g_frame_count < 20) {
        if (g_controller_buttons[0] & 0x1000) {
            RR_pakStateReset();
            g_intro_skip = 1;
        }
    } else if (g_frame_count < 200) {
        RR_spriteDraw(g_ui_sprites, 10, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    } else if (g_frame_count < 300) {
        RR_spriteDraw(g_ui_sprites, 11, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    } else if (g_frame_count < 400) {
        RR_spriteDraw(g_ui_sprites, 12, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    } else if (g_frame_count < 500) {
        RR_rectFill(0.0f, 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
        for (i = 0, y = 30.0f; g_legal_text[i] != NULL; i++, y += 12.0f) {
            RR_textDraw(g_legal_text[i], 40.0f, y, g_intro_text_color, 3, 0.6f);
        }
    } else if (g_frame_count < 600) {
        if (g_low_memory) {
            RR_textDraw("Expansion Pak Supported", 40.0f, 100.0f, g_intro_text_color, 3, 0.6f);
            RR_textDraw("Expansion Pak Not Detected", 40.0f, 120.0f, g_intro_text_color, 3, 0.6f);
        } else {
            RR_textDraw("Expansion Pak Enhanced", 40.0f, 100.0f, g_intro_text_color, 3, 0.6f);
        }
    } else {
        RR_spriteDraw(g_ui_sprites, 9, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
        if (g_title_frames > 300) {
            RR_stateAdvance();
        }
        g_title_frames++;
    }
}

// The menu background (sprite 0x23) and logo (0x24).
void RR_menuBackdropDraw(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x24, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// "Welcome to Level n": 24 coloured copies of the text circle around it and fade with
// distance; A or Start goes on to state 0x2F.
void RR_levelWelcomeRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    s32 i;
    s32 j;
    f32 alpha;
    u8 tmp[16];
    char buf[40];

    RR_colorPulse(D_8009E13C, D_8009E14C);
    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x24, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    if (g_state_frames < 3) {
        for (i = 0; i < 24; i++) {
            g_welcome_speed[i][0] = RR_randF(6.0f) - 3.0f;
            g_welcome_speed[i][1] = RR_randF(6.0f) - 3.0f;
            g_welcome_angle[i][0] = RR_randF(6.0f) - 3.0f;
            g_welcome_angle[i][1] = RR_randF(6.0f) - 3.0f;
        }
    }
    sprintf(buf, "Welcome to Level %d", D_800D6A40.level + 1);
    func_8007DB5C(D_800A7758[D_800D6A40.level], tmp);
    RR_buttonGlyphsDraw(tmp, 40.0f, 196.0f);
    for (i = 0; i < 24; i++) {
        j = i % 24;
        g_welcome_angle[i][0] += g_welcome_speed[i][0] * g_welcome_spin;
        g_welcome_angle[i][1] += g_welcome_speed[i][1] * g_welcome_spin;
        g_welcome_pos[i].x = g_welcome_radius * __cosf(g_welcome_angle[i][0]);
        g_welcome_pos[i].y = g_welcome_radius * __sinf(g_welcome_angle[i][1]);
        alpha = RR_clampF(g_welcome_alpha * 255.0f * (g_welcome_radius - RR_vec2Length(&g_welcome_pos[i])) / g_welcome_radius,
                          0.0f, 255.0f);
        RR_textDrawEx(buf, g_welcome_pos[i].x + 80.0f, g_welcome_pos[i].y + 118.0f, g_welcome_colors[j][0],
                      g_welcome_colors[j][1], g_welcome_colors[j][2], alpha,
                      0, 0, 0, 0, 3, 0, 0, 1.0f);
    }
    RR_textDrawEx(buf, 80.0f, 118.0f, g_welcome_color[0], g_welcome_color[1], g_welcome_color[2], 255, 0, 0, 0, 0, 3,
                  0, 0, 1.0f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    if (g_menu_buttons[0] & 0x9000) {
        RR_stateRequest(0x2F);
    }
}

// Menu background (sprite 0x23) only.
void func_800224CC(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// State screen backdrop: sprite 0x12, header sprite 0x13 at (229, 35).
void func_80022584(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, 0x12, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x13, sx * 229.0f, sy * 35.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// State screen backdrop: sprite 0x19 only.
void func_800226C8(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, 0x19, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// Same as RR_menuBackdropDraw (0x23 + logo 0x24), used as a state's render function.
void func_80022780(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x24, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// State screen backdrop: sprite 0x12, header sprite 0x17 at (229, 35).
void func_800228C4(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, 0x12, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x17, sx * 229.0f, sy * 35.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// Menu background 0x23 with header sprite 0x28 at (227.5, 37).
void func_80022A08(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x28, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// Menu background 0x23 with header sprite 0x29 at (227.5, 37).
void func_80022B4C(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x29, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// The credits, used only from .data (still asm); " " is also an empty button hint.
const char D_800017F4[] = "LTIG";
const char D_800017FC[] = "(C) 1998 Warner-Tamerlane Publishing Corp. (BMI)";
const char D_80001830[] = "The Club";
const char D_8000183C[] = "(P) 1995 Atlantic Recording Corporation for the";
const char D_8000186C[] = "Acuff-Rose Music, Inc. (BMI)";
const char D_8000188C[] = "(C) 1995 Warner-Tamerlane Publishing Corp. (BMI)/";
const char D_800018C0[] = "Mean Machine";
const char D_800018D0[] = "Sugar Ray";
const char D_800018DC[] = "(P) 1997 Mesa/Bluemoon Recordings, Inc./";
const char D_80001908[] = "(C) 1998 Kelptone Publishing (ASCAP),";
const char D_80001930[] = "Sponge Cookie";
const char D_80001940[] = "Miki's Lush Beehive";
const char D_80001954[] = "The Mermen";
const char D_80001960[] = "Distributed by Atlantic Recording Corporation.";
const char D_80001990[] = "(P) 1998 Pioneer Music Group.  Manufactured and";
const char D_800019C0[] = "(C) 1998 Whigville Music Publishing (ASCAP),";
const char D_800019F0[] = "Another";
const char D_800019F8[] = "FULL ON THE MOUTH";
const char D_80001A0C[] = "World outside of the United States";
const char D_80001A30[] = "United States and WEA International, Inc. for the";
const char D_80001A64[] = "(P) 1998 Atlantic Recording Corporation for the";
const char D_80001A94[] = "All Rights Reserved.";
const char D_80001AAC[] = "(C) 1998 Sunday Matinee Music (ASCAP),";
const char D_80001AD4[] = "Not Your Fault";
const char D_80001AE4[] = "Livin' Life";
const char D_80001AF0[] = "CIV";
const char D_80001AF4[] = "      Road Rash 64 Music";
const char D_80001B10[] = "Scandisk";
const char D_80001B1C[] = "Software Creations";
const char D_80001B30[] = "Intersolv, Inc.";
const char D_80001B40[] = "Premia Corp.";
const char D_80001B50[] = "SN Systems";
const char D_80001B5C[] = "      Special Thanks To";
const char D_80001B74[] = "Rob's Cycle Shop, San Jose, CA";
const char D_80001B94[] = "Old Man Murray";
const char D_80001BA4[] = "Jawbox, Helmet, Kyuss, DJ Hak";
const char D_80001BC4[] = "Nick Cave, Leonard Cohen,";
const char D_80001BE0[] = "292 hours of Hole and counting . . .";
const char D_80001C08[] = "Garbage, Night Ranger, Seal,";
const char D_80001C28[] = "Genesis, RUSH, Berlin,";
const char D_80001C40[] = "Raoul Vaneigem, Bob Black";
const char D_80001C5C[] = "Dennis Lehane, Octavia Butler, ";
const char D_80001C7C[] = "Richard Dawkins, Daniel Dennett,";
const char D_80001CA0[] = "The Calculus (5th Ed.)";
const char D_80001CB8[] = "supported us through the long year.";
const char D_80001CDC[] = "and all our friends and families who";
const char D_80001D04[] = "Bob, Seanbaby, Tim, Steve,";
const char D_80001D20[] = "Elicia, NAM, Karen, Robyn, Renee,";
const char D_80001D44[] = "Felicia Walker, Paisley,";
const char D_80001D60[] = "all who had faith,";
const char D_80001D74[] = "Chris, Deb, Ryk, Chris, Dave, Dave,";
const char D_80001D98[] = "Charlotte, Katie, Prairie,";
const char D_80001DB4[] = "Dave Anderson, James Cook,";
const char D_80001DD0[] = "Nicole Shears, Casey,";
const char D_80001DE8[] = "Jessica Barnett, ";
const char D_80001DFC[] = "       The Team Thanks";
const char D_80001E14[] = "Raelea Apolito";
const char D_80001E24[] = "Scott Travis";
const char D_80001E34[] = "Ed Ramiro";
const char D_80001E40[] = "Leland Mah";
const char D_80001E4C[] = "Robert Baumsteiger";
const char D_80001E60[] = "Jon Osborn";
const char D_80001E6C[] = "David Hoffman";
const char D_80001E7C[] = "Carolina Beroza";
const char D_80001E8C[] = "Steve Ryno";
const char D_80001E98[] = "Brian Farrell";
const char D_80001EA8[] = "           Thanks To";
const char D_80001EC0[] = "Greg Donovan";
const char D_80001ED0[] = "Asst. Product Manager";
const char D_80001EE8[] = "Mike Murray";
const char D_80001EF4[] = "Product Manager";
const char D_80001F04[] = "Scott Mainster";
const char D_80001F14[] = "Jason Predmore";
const char D_80001F24[] = "Jason De Heras";
const char D_80001F34[] = "Eric Feldman";
const char D_80001F44[] = "Victor Biron";
const char D_80001F54[] = "David Arranaga";
const char D_80001F64[] = "Tom Anderson";
const char D_80001F74[] = "Jason Lewis";
const char D_80001F80[] = "Jason Pislaan";
const char D_80001F90[] = "Ryan Kull";
const char D_80001F9C[] = "James Ritchie";
const char D_80001FAC[] = "Lee Hernandez";
const char D_80001FBC[] = "Bobby Silver";
const char D_80001FCC[] = "Josh Austin";
const char D_80001FD8[] = "Carlos Ramirez";
const char D_80001FE8[] = "Sean Vahle";
const char D_80001FF4[] = "Greg Manley";
const char D_80002000[] = "Mike Sparks";
const char D_8000200C[] = "            QA Testers";
const char D_80002024[] = "Erik van Rooy";
const char D_80002034[] = "Lead Tester";
const char D_80002040[] = "Donn W. Nauert";
const char D_80002050[] = "Director of QA";
const char D_80002060[] = "Andrew Brown";
const char D_80002070[] = "Associate Producer";
const char D_80002084[] = "Gabriel Jones";
const char D_80002094[] = "Producer";
const char D_800020A0[] = "Scott Krager";
const char D_800020B0[] = "Mike Rubinelli";
const char D_800020C0[] = "VP Product Development";
const char D_800020D8[] = "           THQ, Inc.";
const char D_800020F0[] = "Jenifer Bacon";
const char D_80002100[] = "Art Director";
const char D_80002110[] = "Dennis Harper";
const char D_80002120[] = "VP of Development";
const char D_80002134[] = "President and CEO";
const char D_80002148[] = "Pacific Coast Power and Light";
const char D_80002168[] = "Jeff Homan";
const char D_80002174[] = "Chris Thornton";
const char D_80002184[] = "Testing";
const char D_8000218C[] = "Sarah Smith";
const char D_80002198[] = "Net and Office Admin";
const char D_800021B0[] = "Don Traeger";
const char D_800021BC[] = "Executive Producer";
const char D_800021D0[] = "Ken Weller";
const char D_800021DC[] = "Nina Rolle";
const char D_800021E8[] = "Carla Kihlstedt";
const char D_800021F8[] = "Nils Frykdahl";
const char D_80002208[] = "Voices";
const char D_80002210[] = "Kyle Council";
const char D_80002220[] = "Animations";
const char D_8000222C[] = "Paul Hellier";
const char D_8000223C[] = "Threading and Sprites";
const char D_80002254[] = "Eu-Ming Lee";
const char D_80002260[] = "VRML2PSX";
const char D_8000226C[] = "and Music Editing";
const char D_80002280[] = "Additional Sound FX";
const char D_80002294[] = "          Assisted by";
const char D_800022AC[] = "Steve Kirk";
const char D_800022B8[] = "Audio";
const char D_800022C0[] = "Richard McGovern";
const char D_800022D4[] = "Game Designer";
const char D_800022E4[] = "Brian Walker";
const char D_800022F4[] = "Chris Adams";
const char D_80002300[] = "Ben Ridgway";
const char D_8000230C[] = "Artists";
const char D_80002314[] = "John Grigsby";
const char D_80002324[] = "Leif Terry";
const char D_80002330[] = "Programmers";
const char D_8000233C[] = "Dane Shears";
const char D_80002348[] = "Lead Artist";
const char D_80002354[] = "Lead Programmer";
const char D_80002364[] = "Cory Ondrejka";
const char D_80002374[] = "Project Lead";
const char D_80002384[] = " ";
const char D_80002388[] = "    The Road Rash 64 Team";

// The reward for finishing a level: "Congratulations!" circling over the turning bikes, then a
// cheat code to try (which one depends on D_800D6A40.first_gang), then the scrolling credits.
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

    switch (D_8009E94C) {
    case 0:
        RR_spriteDraw(g_ui_sprites, 0x28, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
        RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
        func_80024B9C();
        if (g_state_frames < 3) {
            for (i = 0; i < 24; i++) {
                g_welcome_speed[i][0] = RR_randF(6.0f) - 3.0f;
                g_welcome_speed[i][1] = RR_randF(6.0f) - 3.0f;
                g_welcome_angle[i][0] = RR_randF(6.0f) - 3.0f;
                g_welcome_angle[i][1] = RR_randF(6.0f) - 3.0f;
            }
        }
        alpha = RR_clampF(1.0f - (D_800A1818 - 5.0f) * 0.18f, 0.0f, 1.0f);
        if (alpha > 0.0f) {
            sprintf(buf, "Congratulations!");
            for (i = 0; i < 24; i++) {
                j = i % 24;
                g_welcome_angle[i][0] += g_welcome_speed[i][0] * g_welcome_spin;
                g_welcome_angle[i][1] += g_welcome_speed[i][1] * g_welcome_spin;
                g_welcome_pos[i].x = g_welcome_radius * __cosf(g_welcome_angle[i][0]);
                g_welcome_pos[i].y = g_welcome_radius * __sinf(g_welcome_angle[i][1]);
                c = RR_clampF(g_welcome_alpha * 255.0f * (g_welcome_radius - RR_vec2Length(&g_welcome_pos[i])) / g_welcome_radius,
                              0.0f, 255.0f);
                RR_textDrawEx(buf, g_welcome_pos[i].x + 95.0f, g_welcome_pos[i].y + 118.0f, g_welcome_colors[j][0],
                              g_welcome_colors[j][1], g_welcome_colors[j][2], (u8)c * alpha,
                              0, 0, 0, 0, 3, 0, 0, 1.0f);
            }
            RR_textDrawEx(buf, 95.0f, 118.0f, g_welcome_color[0], g_welcome_color[1], g_welcome_color[2],
                          alpha * 255.0f, 0, 0, 0, 0, 3, 0, 0, 1.0f);
        }
        RR_buttonHintsDraw(0, 0, " CONTINUE");
        if (g_menu_input[0] & 5) {
            D_8009E94C = 1;
        }
        break;
    case 1:
        RR_spriteDraw(g_ui_sprites, 0x28, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
        RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
        RR_colorCopy(col, D_8009E208);
        RR_textDraw("Try this code:", 40.0f, 60.0f, col, 3, 1.0f);
        y = 90.0f;
        if (D_800D6A40.first_gang == 1 || D_800D6A40.first_gang == 2) {
            func_8007DB5C(D_800A7758[6], tmp);
            RR_strCopy(msg, "Unlock insanely fast bikes.");
            func_8005F420(4, 1);
            func_8005F420(6, 0);
        } else if (D_800D6A40.first_gang == 3 || D_800D6A40.first_gang == 4) {
            func_8007DB5C(D_800A7758[5], tmp);
            RR_strCopy(msg, "Unlock scooters.");
            func_8005F420(4, 1);
            func_8005F420(5, 0);
        } else {
            func_8007DB5C(D_800A7758[7], tmp);
            RR_strCopy(msg, "Be the cop.");
            func_8005F420(4, 1);
            func_8005F420(7, 0);
        }
        x = 40.0f;
        RR_buttonGlyphsDraw(tmp, x, y);
        y += 30.0f;
        RR_textDraw(msg, x, y, col, 3, 1.0f);
        RR_buttonHintsDraw(0, 0, " CONTINUE");
        if (g_menu_input[0] & 5) {
            D_8009E94C = 2;
        }
        break;
    case 2:
        RR_rectFill(0.0f, 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
        y = D_8009E950;
        for (i = 0; D_8009E2C8[i].text != NULL && y <= 240.0f; i++) {
            if (y > -16.0f) {
                if (y < 29.0f) {
                    a = (y - -16.0f) * 255.0f / 45.0f;
                } else if (y > 195.0f) {
                    a = (240.0f - y) * 255.0f / 45.0f;
                } else {
                    a = 255;
                }
                if (D_8009E2C8[i].big) {
                    scale = 1.0f;
                    h = 0.0f;
                } else {
                    scale = 0.8f;
                    h = 2.0f;
                }
                RR_textDrawEx(D_8009E2C8[i].text, 30.0f, y + h, D_8009E208[0], D_8009E208[1],
                              D_8009E208[2], a, 0, 0, 0, 0, D_8009E2C8[i].font, 0, 0, scale);
                RR_textDrawEx(D_8009E2C8[i].text2, 155.0f, y, D_8009E208[0], D_8009E208[1],
                              D_8009E208[2], a, 0, 0, 0, 0, D_8009E2C8[i].font, 0, 0, 1.0f);
            }
            h = D_8009E2C8[i].font == 3 ? 24.0f : 18.0f;
            h += h * D_8009E2C8[i].gap / 127.0f;
            y += h;
        }
        s = g_stick_y[D_800D8570[0].unk0];
        if (s > 5.0f) {
            v = s - 5.0f;
        } else if (s < -5.0f) {
            v = s + 5.0f;
        } else {
            v = 0.0f;
        }
        v = RR_clampF(v, -50.0f, 50.0f);
        if (y > -16.0f) {
            D_8009E950 -= 0.3f;
        }
        if (D_8009E950 < 195.0f) {
            D_8009E950 += v / 10.0f;
        }
        if (y <= 74.0f) {
            RR_buttonHintsDraw(0, 0, " CONTINUE");
        }
        if (((g_menu_input[0] & 4) && y <= -16.0f) || (g_menu_input[0] & 1)) {
            D_8009E94C = 0;
            D_8009E950 = 240.0f;
            RR_stateRequest(1);
        }
        break;
    }
}

// The options pages' text and the buttons for it, used only from .data (still asm).
const char D_800024D0[] = "Control Setup";
const char D_800024E0[] = "Show Team Credits";
const char D_800024F4[] = "  Elsewhere:";
const char D_80002504[] = "  In Game:";
const char D_80002510[] = "Music Volume";
const char D_80002520[] = "Game Resolution:";
const char D_80002534[] = "      Wheel Jam";
const char D_80002544[] = "Weapon Select";
const char D_80002554[] = "Kick";
const char D_8000255C[] = "Backhand";
const char D_80002568[] = "Punch";
const char D_80002570[] = "while fist selected)";
const char D_80002588[] = "Steal Weapon (Tap";
const char D_8000259C[] = "Taunt";
const char D_800025A4[] = "Wheelie";
const char D_800025AC[] = "      Brake";
const char D_800025B8[] = "Accelerate";
const char D_800025C4[] = "  Steer with Control Stick";
const char D_800025E0[] = "v&>";
const char D_800025E4[] = "^";
const char D_800025E8[] = "<";
const char D_800025EC[] = "v";
const char D_800025F0[] = ">";
const char D_800025F4[] = "L";
const char D_800025F8[] = "A";
const char D_800025FC[] = "R|B";
const char D_80002600[] = "Z";

// The options: the menu itself (page 0), music volume and resolution (1), the credits (2) and the
// list of controls (4).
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

    D_8009E224 = 1;
    D_800A6574 = 11;
    RR_colorPulse(D_8009E13C, D_8009E14C);
    switch (D_8009E2C4) {
    case 0:
        RR_spriteDraw(g_ui_sprites, 0xD, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        if (D_8009E128 == 0) {
            RR_spriteDraw(g_ui_sprites, 0x11, sx * 156.0f, sy * 99.5f, 0.0f, 0, 0, sx, sy,
                          g_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        }
        if (D_8009E128 == 1) {
            RR_spriteDraw(g_ui_sprites, 0xF, sx * 178.0f, sy * 124.5f, 0.0f, 0, 0, sx, sy,
                          g_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        }
        if (D_8009E128 == 2) {
            RR_spriteDraw(g_ui_sprites, 0xE, sx * 162.0f, sy * 148.5f, 0.0f, 0, 0, sx, sy,
                          g_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        }
        if (D_8009E128 == 3) {
            RR_spriteDraw(g_ui_sprites, 0x10, sx * 157.0f, sy * 172.0f, 0.0f, 0, 0, sx, sy,
                          g_pulse_color_f[0], 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        }
        if (g_menu_input[0] & 4) {
            if (D_8009E128 == 0) {
                RR_stateRequest(0x21);
            } else if (D_8009E128 == 1) {
                RR_stateRequest(0x23);
            } else if (D_8009E128 == 2) {
                D_800A6680 = 0;
                D_800A6684 = -1;
                RR_stateRequest(0x22);
            } else if (D_8009E128 == 3) {
                D_8009E2C4 = 1;
                D_8009E128 = 0;
            } else if (D_8009E128 == 5) {
                RR_stateRequest(0x24);
            }
            D_8009E128 = 0;
        } else if (g_menu_input[0] & 2) {
            RR_stateRequest(g_state_links[32].alt);
            D_8009E128 = 0;
        } else if (g_menu_input[0] & 1) {
            if (D_8009E128 == 0) {
                RR_stateRequest(0x21);
            } else if (D_8009E128 == 1) {
                RR_stateRequest(0x23);
            } else if (D_8009E128 == 2) {
                D_800A6680 = 0;
                D_800A6684 = -1;
                RR_stateRequest(0x22);
            } else if (D_8009E128 == 3) {
                D_8009E2C4 = 1;
                D_8009E128 = 0;
            }
            D_8009E128 = 0;
        }
        if (g_menu_input[0] & 8) {
            D_8009E128--;
        } else if (g_menu_input[0] & 0x10) {
            D_8009E128++;
        }
        if (D_8009E128 < 0) {
            D_8009E128 = 3;
        } else if (D_8009E128 > 3) {
            D_8009E128 = 0;
        }
        break;
    case 1:
        RR_spriteDraw(g_ui_sprites, 0x18, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        if (g_menu_input[0] & 8) {
            D_8009E128--;
            if (D_8009E128 == 1) {
                D_8009E128 = 0;
            }
        } else if (g_menu_input[0] & 0x10) {
            D_8009E128++;
            if (D_8009E128 == 1) {
                D_8009E128 = 2;
            }
        }
        D_8009E128 = RR_wrapI(D_8009E128, 0, 5);
        if (g_menu_input[0] & 0x20) {
            switch (D_8009E128) {
            case 0:
                if (g_low_memory == 0 && D_8009CD6C == 0) {
                    D_8009CC54--;
                }
                break;
            case 2:
                D_800D5C6C--;
                break;
            case 3:
                D_800D5C68--;
                break;
            }
            D_8009CC54 = RR_wrapI(D_8009CC54, 0, 3);
            D_800D5C6C = RR_wrapI(D_800D5C6C, 0, 10);
            D_800D5C68 = RR_wrapI(D_800D5C68, 0, 10);
        } else if (g_menu_input[0] & 0x40) {
            switch (D_8009E128) {
            case 0:
                if (g_low_memory == 0 && D_8009CD6C == 0) {
                    D_8009CC54++;
                }
                break;
            case 2:
                D_800D5C6C++;
                break;
            case 3:
                D_800D5C68++;
                break;
            }
            D_8009CC54 = RR_wrapI(D_8009CC54, 0, 3);
            D_800D5C6C = RR_wrapI(D_800D5C6C, 0, 10);
            D_800D5C68 = RR_wrapI(D_800D5C68, 0, 10);
        }
        for (i = 0; D_8009E954[i].text != NULL; i++) {
            MenuLine *o = &D_8009E954[i];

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
                switch (D_8009CC54) {
                case 0:
                default:
                    sprintf(buf, "Normal");
                    break;
                case 1:
                    sprintf(buf, "Wide");
                    break;
                case 2:
                    sprintf(buf, "Letterbox");
                    break;
                case 3:
                    sprintf(buf, "High Res");
                    break;
                }
                break;
            case 2:
                sprintf(buf, "%d", D_800D5C6C);
                break;
            case 3:
                sprintf(buf, "%d", D_800D5C68);
                break;
            }
            RR_colorCopy(col, i != D_8009E128 ? o->color : o->cursor_color);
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
        if (g_menu_input[0] & 3) {
            D_8009E2C4 = 0;
            D_8009E128 = 0;
        } else if (g_menu_input[0] & 4) {
            if (D_8009E128 == 4) {
                D_8009E2C4 = 2;
                D_8009E128 = 0;
            } else if (D_8009E128 == 5) {
                D_8009E2C4 = 4;
                D_8009E128 = 0;
            }
        }
        break;
    case 2:
        RR_rectFill(0.0f, 0.0f, sx * 320.0f, sy * 240.0f, g_legal_bg_color);
        pos = D_8009E950;
        for (i = 0; D_8009E2C8[i].text != NULL && pos <= 240.0f; i++) {
            if (pos > -16.0f) {
                if (pos < 29.0f) {
                    a = (pos - -16.0f) * 255.0f / 45.0f;
                } else if (pos > 195.0f) {
                    a = (240.0f - pos) * 255.0f / 45.0f;
                } else {
                    a = 255;
                }
                if (D_8009E2C8[i].big) {
                    scale = 1.0f;
                    h = 0.0f;
                } else {
                    scale = 0.8f;
                    h = 2.0f;
                }
                RR_textDrawEx(D_8009E2C8[i].text, 30.0f, pos + h, D_8009E208[0], D_8009E208[1],
                              D_8009E208[2], a, 0, 0, 0, 0, D_8009E2C8[i].font, 0, 0, scale);
                RR_textDrawEx(D_8009E2C8[i].text2, 155.0f, pos, D_8009E208[0], D_8009E208[1],
                              D_8009E208[2], a, 0, 0, 0, 0, D_8009E2C8[i].font, 0, 0, 1.0f);
            }
            h = D_8009E2C8[i].font == 3 ? 24.0f : 18.0f;
            h += h * D_8009E2C8[i].gap / 127.0f;
            pos += h;
        }
        // y is reused for the stick from here (the ROM keeps both in one register).
        s = g_stick_y[D_800D8570[0].unk0];
        if (s > 5.0f) {
            y = s - 5.0f;
        } else if (s < -5.0f) {
            y = s + 5.0f;
        } else {
            y = 0.0f;
        }
        y = RR_clampF(y, -50.0f, 50.0f);
        if (pos > -16.0f) {
            D_8009E950 -= 0.3f;
        }
        if (D_8009E950 < 195.0f) {
            D_8009E950 += y / 10.0f;
        }
        if (pos <= 74.0f) {
            RR_buttonHintsDraw(0, 0, " CONTINUE");
        }
        if (g_menu_input[0] & 6) {
            D_8009E2C4 = 1;
            D_8009E128 = 0;
            D_8009E950 = 240.0f;
        } else if (g_menu_input[0] & 1) {
            D_8009E2C4 = 0;
            D_8009E128 = 0;
            D_8009E950 = 240.0f;
        }
        break;
    case 4:
        RR_spriteDraw(g_ui_sprites, 0x18, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        RR_strCopy(buf, "Controls");
        glyphs = D_8009EA88;
        RR_textDraw(buf, 40.0f, 58.0f, g_pulse_color, 3, 0.95f);
        x = 40.0f;
        y = 80.0f;
        for (i = 0, name = D_8009EA50; *name != NULL; name++, i++) {
            RR_buttonGlyphsDraw(glyphs[i], x, y);
            RR_textDraw(*name, x + 20.0f, y + 2.0f, D_8009E208, 2, 1.0f);
            y += 18.0f;
            if (i == 6) {
                y -= 3.0f;
            } else if (i == 7) {
                x = 160.0f;
                y = 98.0f;
            }
        }
        RR_buttonHintsDraw(0, 0, " DONE");
        if (g_menu_input[0] & 6) {
            D_8009E2C4 = 1;
            D_8009E128 = 0;
        } else if (g_menu_input[0] & 1) {
            D_8009E2C4 = 0;
            D_8009E128 = 0;
        }
        break;
    }
    func_8007D970();
}

// The bike preview: with D_8009E224 == 0 the bike's picture (sprite D_8009EB36) on two
// shadow bars; otherwise the 3D model on the menu background, turning towards
// D_800A4EF8. Loads the model first if D_800A1460 is still empty.
void RR_bikePreviewDraw(void) {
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

    if (D_8009E224 == 0) {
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
        RR_spriteDraw(g_ui_sprites, D_8009EB36, x, y, 0.0f, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        return;
    }
    a = D_800A1460;
    if (a == NULL) {
        func_80047A9C();
        a = D_800A1460;
        if (a == NULL) {
            return;
        }
    }
    if (D_8009E224 == 0) {
        RR_spriteDraw(g_ui_sprites, 0x23, sx * 220.0f, sy * 130.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        return;
    }
    if (D_8009EB28) {
        RR_trackMapBuild();
        a = D_800A1460;
        D_8009EB28 = 0;
    }
    up.x = 0.0f;
    up.y = 0.0f;
    at.x = 0.0f;
    at.y = 0.0f;
    at.z = 0.0f;
    eye.y = 0.0f;
    up.z = 1.0f;
    eye.z = D_8009EB30;
    RR_envColorWhite();
    RR_viewSetLayout(0);
    pos[0].x = 0.0f;
    eye.x = D_8009EB2C;
    pos[0].y = 50.0f;
    pos[0].z = -100.0f;
    func_80015CFC(0, 0, 0);
    func_80016374(0);
    RR_viewSetFov(40.0f);
    RR_viewSetFar(300.0f);
    RR_viewSetAspect(1.333f);
    RR_viewCameraSet(&eye, &at, &up, 0);
    RR_viewBasisFromCamera(0);
    RR_viewBuildMatrices();
    rot.x = 0.0f;
    rot.y = 0.0f;
    rot.z = D_800A4EFC + RR_angleDiff(D_800A4EF8, D_800A4EFC) * 0.05f;
    xf = a->model->xform;
    D_800A4EFC = rot.z;
    RR_eulerToQuat(&rot, &xf->rot);
    RR_vec3Zero(&pos[0]);
    RR_vec3Copy(&pos[0], &a->model->xform->pos);
    func_8000F9E8(a->model, 0);
    RR_trackMapDraw(&pos[0], &a->model->xform->rot);
}

// The four models of the D_800A1460 list, loaded first if it is still empty: the first in the
// middle, the other three on a circle around it, all turning with D_800A1818.
void func_80024B9C(void) {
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

    if (D_800A1460 == NULL) {
        func_80047BC0();
        func_80047C94();
        func_80047C94();
        func_80047C94();
    }
    a = D_800A1460;
    if (a != NULL) {
        b = a->next;
        zero = 0.0f;
        ang = D_800A1818 * 0.9f;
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
        RR_viewSetLayout(0);
        eye.x = 5.0f;
        func_80015CFC(0, 0, 0);
        func_80016374(0);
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
        func_8000F9E8(a->model, 0);
        func_8000F9E8(b->model, 0);
        func_8000F9E8(c->model, 0);
        func_8000F9E8(d->model, 0);
    }
}

// Split-screen line-up of n bikes, each with a second model beside it (n = -1: one 2:1 view).
// The bikes come from D_800A1450 and their partners from D_800A1454; each pair turns with
// g_frame_count, the partner circling the bike at the bike's own radius and height.
void func_80024EB8(s32 n, Vec3f *unused, f32 dist) {
    Vec3f offs[4];
    Vec3f rot;
    Vec3f at;
    Vec3f eye;
    Vec3f up;
    f32 aspect = 1.333f;
    Inst *a;
    Inst *b;
    s32 i;
    Xform *xa;
    Xform *xb;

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
            RR_viewSetLayout(1);
            aspect = 2.6666f;
            eye.x = 5.0f;
            offs[0].x = 0.0f;
            offs[0].y = 0.0f;
            offs[0].z = -100.0f;
            n = 1;
            break;
        case 1:
            RR_viewSetLayout(0);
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
            RR_viewSetLayout(1);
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
            RR_viewSetLayout(2);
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
    a = D_800A1450;
    b = D_800A1454;
    for (i = 0; i < n; i++) {
        func_80015CFC(i, 0, 0);
        func_80016374(i);
        RR_viewSetFov(40.0f);
        RR_viewSetFar(8.0f);
        RR_viewSetAspect(aspect);
        RR_viewCameraSet(&eye, &at, &up, i);
        RR_viewBasisFromCamera(i);
        RR_viewBuildMatrices();
        rot.x = 0.0f;
        rot.y = 0.0f;
        rot.z = g_frame_count * 0.01;
        RR_eulerToQuat(&rot, &a->model->xform->rot);
        RR_eulerToQuat(&rot, &b->model->xform->rot);
        RR_vec3Copy(&offs[i], &a->model->xform->pos);
        xb = b->model->xform;
        xa = a->model->xform;
        xb->pos.x = xa->pos.x + __cosf(rot.z) * D_8009F6B4[a->unk40].radius * 100.0f;
        xb = b->model->xform;
        xa = a->model->xform;
        xb->pos.y = xa->pos.y + __sinf(rot.z) * D_8009F6B4[a->unk40].radius * 100.0f;
        if (b->owner.bike->kind == 0) {
            b->model->xform->pos.z = a->model->xform->pos.z + D_8009F6B4[a->unk40].height * 100.0f + D_8009EB24 - 6.0f;
        } else {
            b->model->xform->pos.z = a->model->xform->pos.z + D_8009F6B4[a->unk40].height * 100.0f + D_8009EB24 + 3.0f;
        }
        func_8000F9E8(a->model, 0);
        func_8000FF64(b->model, 0);
        a = a->next;
        b = b->next;
    }
}

// The race setup's labels, used only from .data (still asm).
const char D_80002830[] = "Options";
const char D_80002838[] = "Race:";
const char D_80002840[] = "Level:";
const char D_80002848[] = "Cop Mode";
const char D_80002854[] = "Insanity";
const char D_80002860[] = "Scooter";
const char D_80002868[] = "5";
const char D_8000286C[] = "4";
const char D_80002870[] = "3";
const char D_80002874[] = "2";
const char D_80002878[] = "1";

// Name, then Acceleration / Handling / Durability bars of bike D_800D8510.bike at (x, y).
void RR_bikeStatsDraw(f32 x, f32 y) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 w;

    RR_textDraw(D_8009DEB0[D_800D8510.bike], x - 5.0f, y - 24.0f, D_8009E1F8, 3, 0.9f);

    RR_textDraw("Acceleration", x, y, D_8009E208, 2, 1.0f);
    w = D_8009DE30[D_800D8510.bike][0] * 0.7f * sx;
    RR_boxQueue(x * sx, (y + 16.0f) * sy, w * sx, 6.0f * sy, D_8009E18C);
    RR_boxQueue((x + 2.0f) * sx, (y + 18.0f) * sy, w * sx, 6.0f * sy, g_legal_bg_color);

    RR_textDraw("Handling", x, y + 26.0f, D_8009E208, 2, 1.0f);
    w = D_8009DE30[D_800D8510.bike][1] * 0.7f * sx;
    RR_boxQueue(x * sx, (y + 42.0f) * sy, w * sx, 6.0f * sy, D_8009E18C);
    RR_boxQueue((x + 2.0f) * sx, (y + 44.0f) * sy, w * sx, 6.0f * sy, g_legal_bg_color);

    RR_textDraw("Durability", x, y + 52.0f, D_8009E208, 2, 1.0f);
    w = D_8009DE30[D_800D8510.bike][2] * 0.7f * sx;
    RR_boxQueue(x * sx, (y + 68.0f) * sy, w * sx, 6.0f * sy, D_8009E18C);
    RR_boxQueue((x + 2.0f) * sx, (y + 70.0f) * sy, w * sx, 6.0f * sy, g_legal_bg_color);
}

// State 33: the race's setup (level, race, opponents, cops, traffic, pedestrians) beside a
// preview of the bike, then the bike and skin to race with; " RACE" starts it (state 0x11).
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

    func_8007D970();
    RR_spriteDraw(g_ui_sprites, 0x12, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
    RR_spriteDraw(g_ui_sprites, 0x13, sx * 229.0f, sy * 35.0f, D_8009ECB4, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x410, 0);
    RR_colorPulse(D_8009E13C, D_8009E14C);
    if (D_800A77C8.all_levels) {
        for (i = 0; i < 15; i++) {
            D_800A5334[i] = 1;
        }
        D_800A77C8.unk10 = 1;
    } else if (D_800A77C8.unk10) {
        func_8005F420(7, 0);
        func_8005F420(4, 1);
    } else if (D_800A77C8.unkE) {
        func_8005F420(6, 0);
        func_8005F420(4, 1);
    } else if (D_800A77C8.unkC) {
        func_8005F420(5, 1);
    } else if (D_800A77C8.unkA) {
        func_8005F420(4, 1);
    } else if (D_800A77C8.unk8) {
        func_8005F420(3, 1);
    } else if (D_800A77C8.unk6) {
        func_8005F420(2, 1);
    } else if (D_800A77C8.unk4) {
        func_8005F420(1, 1);
    }
    switch (D_8009ECA0) {
    case 0:
        switch (D_8009E128) {
        case 0:
            if (g_menu_input[0] & 0x40) {
                D_8009ED18++;
                dir = 1;
                D_8009ECA4 = 1;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ED18--;
                dir = -1;
                D_8009ECA4 = 1;
            }
            break;
        case 1:
            if (g_menu_input[0] & 0x40) {
                D_8009ECA4 = 2;
                D_800A6680++;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ECA4 = 2;
                D_800A6680--;
            }
            break;
        case 2:
            break;
        case 3:
            if (g_menu_input[0] & 0x40) {
                D_8009ECA4 = 1;
                D_8009EABC++;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ECA4 = 1;
                D_8009EABC--;
            }
            break;
        case 4:
            if (g_menu_input[0] & 0x40) {
                D_8009EAC0++;
                D_8009ECA4 = 1;
            } else if (g_menu_input[0] & 0x20) {
                D_8009EAC0--;
                D_8009ECA4 = 1;
            }
            if (D_8009EAC0 == 2 && D_8009EAC8 == 3) {
                D_8009EAC8 = 2;
            }
            break;
        case 5:
            if (g_menu_input[0] & 0x40) {
                D_8009ECA4 = 1;
                D_8009EAC8++;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ECA4 = 1;
                D_8009EAC8--;
            }
            if (D_8009EAC0 == 2 && D_8009EAC8 == 3) {
                D_8009EAC0 = 1;
            }
            break;
        case 6:
            if (g_menu_input[0] & 0x40) {
                D_8009EAC4++;
                D_8009ECA4 = 1;
            } else if (g_menu_input[0] & 0x20) {
                D_8009EAC4--;
                D_8009ECA4 = 1;
            }
            if (D_8009EAC4 == 3 && D_8009EACC == 3) {
                D_8009EACC = 2;
            }
            break;
        case 7:
            if (g_menu_input[0] & 0x40) {
                D_8009EACC++;
                D_8009ECA4 = 1;
            } else if (g_menu_input[0] & 0x20) {
                D_8009EACC--;
                D_8009ECA4 = 1;
            }
            if (D_8009EACC == 3 && D_8009EAC4 == 3) {
                D_8009EAC4 = 2;
            }
            break;
        }
        if (D_8009ECA4 != 0) {
            if (D_8009ECA4 == 1) {
                D_8009ED18 = RR_clampI(D_8009ED18, 0, 7);
                while (D_800A5334[D_8009ECB8[D_8009ED18].level] == 0) {
                    D_8009ED18 += dir;
                    D_8009ED18 = RR_wrapI(D_8009ED18, 0, 7);
                }
                D_800A6690 = D_8009ECB8[D_8009ED18].level;
                D_8009EAE4 = D_8009ECB8[D_8009ED18].unk4;
                D_800A6680 = RR_clampI(D_800A6680, 0, D_800A7420[D_800A6690] - 1);
                D_8009EABC = RR_clampI(D_8009EABC, 0, 4);
                if (D_8009ECB8[D_8009ED18].level == 6) {
                    D_8009EAC0 = RR_clampI(D_8009EAC0, 0, 1);
                } else if (D_8009ECB8[D_8009ED18].level == 5) {
                    D_8009EAC0 = RR_clampI(D_8009EAC0, 0, 1);
                } else {
                    D_8009EAC0 = RR_clampI(D_8009EAC0, 0, 2);
                }
                D_8009EAC8 = RR_clampI(D_8009EAC8, 0, 3);
                D_8009EAC4 = RR_clampI(D_8009EAC4, 0, 3);
                D_8009EACC = RR_clampI(D_8009EACC, 0, 3);
            } else {
                D_8009ED18 = RR_wrapI(D_8009ED18, 0, 7);
                while (D_800A5334[D_8009ECB8[D_8009ED18].level] == 0) {
                    D_8009ED18 += dir;
                    D_8009ED18 = RR_wrapI(D_8009ED18, 0, 7);
                }
                D_800A6690 = D_8009ECB8[D_8009ED18].level;
                D_8009EAE4 = D_8009ECB8[D_8009ED18].unk4;
                D_800A6680 = RR_wrapI(D_800A6680, 0, D_800A7420[D_800A6690] - 1);
                D_8009EABC = RR_wrapI(D_8009EABC, 0, 4);
                if (D_8009ECB8[D_8009ED18].level == 6) {
                    D_8009EAC0 = RR_clampI(D_8009EAC0, 0, 1);
                } else if (D_8009ECB8[D_8009ED18].level == 5) {
                    D_8009EAC0 = RR_clampI(D_8009EAC0, 0, 1);
                } else {
                    D_8009EAC0 = RR_clampI(D_8009EAC0, 0, 2);
                }
                D_8009EAC8 = RR_wrapI(D_8009EAC8, 0, 3);
                D_8009EAC4 = RR_wrapI(D_8009EAC4, 0, 3);
                D_8009EACC = RR_clampI(D_8009EACC, 0, 3);
            }
            switch (D_8009EABC) {
            case 0:
                D_800A65F8 = 0.0f;
                break;
            case 1:
                D_800A65F8 = 0.25f;
                break;
            case 3:
                D_800A65F8 = 0.75f;
                break;
            case 4:
                D_800A65F8 = 1.0f;
                break;
            case 2:
            default:
                D_800A65F8 = 0.5f;
                break;
            }
            switch (D_8009EAC0) {
            case 0:
                D_800A6574 = 5;
                break;
            case 1:
                D_800A6574 = 8;
                break;
            case 2:
                if (g_low_memory) {
                    D_800A6574 = 10;
                } else {
                    D_800A6574 = 11;
                }
                break;
            case 3:
                if (D_800BC9C0 > 12) {
                    D_800A6574 = 12;
                } else {
                    D_8009EAC0 = 2;
                    D_800A6574 = 2;
                }
                break;
            }
            switch (D_8009EAC8) {
            case 0:
                D_800A6570 = 0;
                D_800A74B0 = 0.0f;
                break;
            case 1:
                D_800A6570 = 1;
                D_800A74B0 = 0.2f;
                break;
            case 2:
                D_800A6570 = 2;
                D_800A74B0 = 0.25f;
                break;
            case 3:
                D_800A6570 = 3;
                D_800A74B0 = 1.0f;
                break;
            }
            if (D_800A6574 + D_800A6570 > D_800BC9C0) {
                D_800A6570 = D_800BC9C0 - D_800A6574;
            }
            switch (D_8009EACC) {
            case 0:
                D_800A74B4 = 0.0f;
                break;
            case 1:
                D_800A74B4 = 1.0f;
                break;
            case 2:
                D_800A74B4 = !g_low_memory ? 2.5f : 1.5f;
                break;
            case 3:
                if (g_low_memory) {
                    D_800A74B4 = 2.25f;
                } else {
                    D_800A74B4 = 3.0f;
                }
                break;
            }
            switch (D_8009EAC4) {
            case 0:
                D_800A74B8 = 0.0f;
                break;
            case 1:
                D_800A74B8 = 1.5f;
                break;
            case 2:
                D_800A74B8 = !g_low_memory ? 5.0f : 2.5f;
                break;
            case 3:
                if (g_low_memory) {
                    D_800A74B8 = 4.0f;
                } else {
                    D_800A74B8 = 9.0f;
                }
                break;
            }
            if (D_800A6690 >= 5) {
                if (D_800A6690 == 5) {
                    D_800D8520.type = 6;
                    D_800D8520.unk0 = D_800A6690;
                    D_800D8520.mode = 1;
                    D_800D8520.track = D_800A7378[D_800A6680];
                } else if (D_800A6690 == 6) {
                    D_800D8520.type = 7;
                    D_800D8520.unk0 = D_800A6690;
                    D_800D8520.mode = 1;
                    D_800D8520.track = D_800A739C[D_800A6680];
                } else if (D_800A6690 == 7) {
                    D_800D8520.type = 5;
                    D_800D8520.unk0 = D_800A6690;
                    D_800D8520.mode = 8;
                    D_800D8520.track = D_800A73BC[D_800A6680];
                }
            } else {
                D_800D8520 = D_800A740C[D_800A6690][D_800A6680];
            }
            D_800A64D8 = D_800A64DC = D_800D8520.track;
            D_800A6688 = func_800696E0(&D_800A6524[D_800A64D8]);
            RR_strCopyN(D_800A64E8, D_800A6524[D_800A64D8].name, 0x18);
            D_8009EB28 = 1;
            D_8009ECA4 = 0;
            D_800A6684 = D_800A6680;
            D_800D8520.unk40 = D_800A74B8;
            D_800D8520.unk44 = D_800A74B4;
            D_800D8520.unk3C = D_800A74B0;
        }
        if (g_menu_input[0] & 8) {
            D_8009E128--;
        } else if (g_menu_input[0] & 0x10) {
            D_8009E128++;
        }
        D_8009E128 = RR_wrapI(D_8009E128, 0, 7);
        func_8002FF54();
        if (D_8009E128 >= 2) {
            D_8009ECA8 -= D_8009ECA8 * D_8009ECAC;
            if (D_8009ECA8 < 0.001f) {
                D_8009ECA8 = 0.0f;
            }
        } else {
            D_8009ECA8 += D_8009ECAC;
            if (D_8009ECA8 > 1.0f) {
                D_8009ECA8 = 1.0f;
            }
        }
        x = y = top = 0.0f;
        for (i = 0; D_8009E128 < 2 ? i < 3 : D_8009EB4C[i].text != NULL; i++) {
            p = &D_8009EB4C[i];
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
                lx = x + D_8009ECB0 * D_8009ECA8;
            } else {
                lx = x + g_menu_slide_x * D_8009E210;
            }
            buf[0] = 0;
            switch (i) {
            case 0:
                sprintf(buf, "%s", D_8009ECB8[D_8009ED18].name);
                break;
            case 1:
                sprintf(buf, "%d", D_800A6680 + 1);
                break;
            case 2:
                break;
            case 3:
                switch (D_8009EABC) {
                case 0:
                    RR_strCopy(buf, "Easiest Opponents");
                    break;
                case 1:
                    RR_strCopy(buf, "Easy Opponents");
                    break;
                case 2:
                    RR_strCopy(buf, "Average Opponents");
                    break;
                case 3:
                    RR_strCopy(buf, "Tougher Opponents");
                    break;
                case 4:
                    RR_strCopy(buf, "Toughest Opponents");
                    break;
                }
                break;
            case 4:
                switch (D_8009EAC0) {
                case 0:
                    RR_strCopy(buf, "A Few Opponents");
                    break;
                case 1:
                    RR_strCopy(buf, "Some Opponents");
                    break;
                case 2:
                    RR_strCopy(buf, "Lots of Opponents");
                    break;
                }
                break;
            case 5:
                switch (D_8009EAC8) {
                case 0:
                    RR_strCopy(buf, "No Cops");
                    break;
                case 1:
                    RR_strCopy(buf, "A Few Cops");
                    break;
                case 2:
                    RR_strCopy(buf, "Some Cops");
                    break;
                case 3:
                    RR_strCopy(buf, "Too Many Cops");
                    break;
                }
                break;
            case 6:
                switch (D_8009EAC4) {
                case 0:
                    RR_strCopy(buf, "No Traffic");
                    break;
                case 1:
                    RR_strCopy(buf, "Light Traffic");
                    break;
                case 2:
                    RR_strCopy(buf, "Normal Traffic");
                    break;
                case 3:
                    RR_strCopy(buf, "Heavy Traffic");
                    break;
                }
                break;
            case 7:
                switch (D_8009EACC) {
                case 0:
                    RR_strCopy(buf, "No Pedestrians");
                    break;
                case 1:
                    RR_strCopy(buf, "A Few Pedestrians");
                    break;
                case 2:
                    RR_strCopy(buf, "Some Pedestrians");
                    break;
                case 3:
                    RR_strCopy(buf, "Lots of Pedestrians");
                    break;
                }
                break;
            }
            if (i != D_8009E128) {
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
        if (D_8009E128 < 2) {
            y = 178.0f;
            RR_textDraw(D_800A64E8, 44.0f, y, D_8009E208, 2, 1.0f);
            top = y - 3.0f;
            y += 16.0f;
            sprintf(buf, "Race length: %.2f km", D_800A6688 * 0.001f);
            RR_textDraw(buf, 44.0f, y, D_8009E208, 2, 1.0f);
            y += 16.0f;
            RR_boxQueue(sx * 40.0f, sy * top, 148.0f, sy * (y - top + 3.0f), D_8009E1AC);
        }
        RR_bikePreviewDraw();
        RR_buttonHintsDraw(0, " BACK", " DONE");
        if (g_menu_input[0] & 2) {
            func_80047D68();
            RR_stateRequest(g_state_links[33].alt);
            D_8009E128 = 0;
            D_8009ECA4 = 1;
            D_8009ECA8 = 1.0f;
            D_8009E210 = 1.0f;
        } else if (g_menu_input[0] & 5) {
            func_80047D68();
            D_8009ECA0 = 1;
            D_8009E128 = 0;
            D_8009EAE8[0] = 0;
            D_8009ECA4 = 1;
            D_8009ECA8 = 1.0f;
            D_8009E210 = 1.0f;
        }
        break;
    case 1:
        RR_spriteDraw(g_ui_sprites, 0x16, sx * 195.0f, sy * 143.0f, D_8009ECB4, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x410, 0);
        if (g_menu_input[0] & 0x40) {
            D_8009ECA4 = 1;
            D_800A66B0++;
        } else if (g_menu_input[0] & 0x20) {
            D_8009ECA4 = 1;
            D_800A66B0--;
        }
        if (g_menu_input[0] & 8) {
            D_8009EAE8[0] = 1;
            D_8009ECA4 = 2;
            D_8009F670[0]++;
        } else if (g_menu_input[0] & 0x10) {
            D_8009EAE8[0] = 1;
            D_8009ECA4 = 2;
            D_8009F670[0]--;
        }
        if (D_8009ECA4 != 0) {
            if (D_8009ECA4 == 1) {
                D_800A66B0 = RR_clampI(D_800A66B0, 0, D_800A66B8[D_800A6690] - 1);
                if (D_800A77C8.unk10) {
                    D_8009F670[0] = RR_clampI(D_8009F670[0], 0, 0x2C);
                } else {
                    D_8009F670[0] = RR_clampI(D_8009F670[0], 0, 0x27);
                }
            } else {
                D_800A66B0 = RR_wrapI(D_800A66B0, 0, D_800A66B8[D_800A6690] - 1);
                if (D_800A77C8.unk10) {
                    D_8009F670[0] = RR_wrapI(D_8009F670[0], 0, 0x2C);
                } else {
                    D_8009F670[0] = RR_wrapI(D_8009F670[0], 0, 0x27);
                }
            }
            D_800D8510 = D_800A6854[D_800A6690][D_800A66B0];
            D_8009F660[0] = D_800D8510.bike;
            D_8009F5D8[0] = D_800D8510.bike;
            if (D_8009EAE8[0] == 0) {
                D_8009F670[0] = D_8009DE90[D_800D8510.bike];
            }
        }
        D_800D13C8->unk5BC = NULL;
        D_8009F400[0] = D_8009F670[0];
        if (func_80047D68()) {
            if (D_800A1450 != NULL) {
                RR_instListFree(D_800A1450);
                D_800A1450 = NULL;
            }
            if (D_800A1454 != NULL) {
                RR_instListFree(D_800A1454);
                D_800A1454 = NULL;
            }
            func_800470F0(D_800D13C8, 0, D_8009F670[0], D_800D8510.bike);
            if (func_80046F68(D_800D1300, 0, D_800D8510.bike)) {
                func_80024EB8(1, &D_8009EC90, D_8009EC9C);
            }
        }
        RR_bikeStatsDraw(40.0f, 56.0f);
        RR_buttonHintsDraw(0, " BACK", " RACE");
        if (g_menu_input[0] & 2) {
            D_8009ECA0 = 0;
            D_8009E128 = 0;
            D_8009ECA4 = 1;
            func_8002FFC0();
        } else if (g_menu_input[0] & 5) {
            func_80048034();
            D_8009ECA0 = 0;
            RR_stateRequest(0x11);
            D_8009E128 = 0;
            D_8009ECA4 = 1;
            func_8002FFC0();
        }
        break;
    }
}

// State 34: "New Game" and "Load Game" with the six save slots, or what is wrong with the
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

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x24, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_colorPulse(D_8009E13C, D_8009E14C);
    if (D_8009E128 == 0) {
        RR_colorCopy(color, g_pulse_color);
    } else {
        RR_colorCopy(color, D_8009E208);
    }
    RR_textDraw("New Game", 40.0f, y, color, 3, 1.0f);
    y += 24.0f;
    err = RR_pakScan();
    if (err == 0) {
        s32 full = 1;

        if (D_8009ED1C != 0) {
            y += 8.0f;
            RR_textDraw("Repair Successful!", 43.0f, y, D_8009E1F8, 2, 1.0f);
            y += 16.0f;
            RR_textDraw("A-Button to Continue", 43.0f, y, D_8009E1F8, 3, 1.0f);
        } else {
            D_8009ED1C = 0;
            RR_colorCopy(color, D_8009E208);
            RR_textDraw("Load Game", 40.0f, y, color, 3, 1.0f);
            y += 24.0f;
            for (i = 0; i < 6; i++) {
                u32 state = RR_saveSlotInfo(i, buf, &level, &money);

                switch (state) {
                case 0:
                    break;
                case 1:
                    sprintf(buf, "--- Empty ---");
                    full = 0;
                    break;
                case 2:
                    full = 0;
                    break;
                }
                if (i == D_8009E128 - 1) {
                    RR_colorCopy(color, g_pulse_color);
                } else {
                    RR_colorCopy(color, D_8009E208);
                }
                if (state != 0) {
                    RR_textDraw(buf, 48.0f, y, color, 2, 1.0f);
                }
                if (state == 2) {
                    sprintf(buf, "Level %d", level + 1);
                    func_8005F420(level, 1);
                    RR_textDraw(buf, 150.0f, y, color, 2, 1.0f);
                    sprintf(buf, "$%d", money);
                    RR_textDraw(buf, 220.0f, y, color, 2, 1.0f);
                    y += 16.0f;
                }
                if (state == 1) {
                    y += 16.0f;
                }
            }
            if (full) {
                sprintf(buf, "CONTROLLER PAK FULL");
                RR_textDraw(buf, 48.0f, y, D_8009E1F8, 2, 1.0f);
                y += 16.0f;
                sprintf(buf, (char *)D_800015C8);
                RR_textDraw(buf, 48.0f, y, D_8009E1F8, 2, 1.0f);
                y += 16.0f;
                if (D_800C0448) {
                    sprintf(buf, "1 PAGE NEEDED TO SAVE");
                } else {
                    sprintf(buf, "1 NOTE NEEDED TO SAVE");
                }
                RR_textDraw(buf, 48.0f, y, D_8009E1F8, 2, 1.0f);
            }
            RR_buttonHintsDraw(0, " BACK", " DONE");
        }
    } else {
        if (D_8009ED24) {
            D_8009ED24--;
        }
        if (g_pak_error != D_8009ED20) {
            D_8009ED24 = 30;
            D_8009ED20 = g_pak_error;
        }
        RR_colorCopy(color, D_8009E1F4);
        RR_textDraw("Load Game", 40.0f, y, color, 3, 1.0f);
        y += 32.0f;
        RR_colorCopy(color, D_8009E1F8);
        top = y;
        if (D_8009ED24 == 0) {
            switch (err) {
            case -1:
            case 1:
                RR_textDraw(D_8009E2AC, 43.0f, y, color, 2, 1.0f);
                y += 16.0f;
                RR_textDraw(D_8009E2B0, 43.0f, y, color, 2, 1.0f);
                y += 16.0f;
                RR_textDraw("To Save Insert Controller Pak Now", 43.0f, y, color, 2, 1.0f);
                y += 16.0f;
                D_8009ED1C = 0;
                break;
            case 2:
                RR_textDraw(D_8009E2BC, 43.0f, y, color, 2, 1.0f);
                y += 16.0f;
                RR_textDraw("A-Button to Continue", 43.0f, y, color, 2, 1.0f);
                y += 16.0f;
                D_8009ED1C = 0;
                break;
            case 5:
            case 10:
            default:
                RR_textDraw(D_8009E2B8, 43.0f, y, color, 2, 1.0f);
                y += 16.0f;
                if (D_8009ED1C == 0) {
                    RR_textDraw("A-Button Repairs", 43.0f, y, color, 2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("(Saved Data May Be Lost!)", 43.0f, y, color, 2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("B-Button to Continue", 43.0f, y, color, 2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("without saving", 43.0f, y, color, 2, 1.0f);
                    y += 16.0f;
                } else if (D_8009ED1C < 2) {
                    RR_textDraw("Repair Failed!", 43.0f, y, color, 2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("B-Button to Continue", 43.0f, y, color, 2, 1.0f);
                    y += 16.0f;
                    RR_textDraw("without saving", 43.0f, y, color, 2, 1.0f);
                    y += 16.0f;
                } else {
                    RR_textDraw("Attempting Repair", 43.0f, y, color, 2, 1.0f);
                    y += 16.0f;
                }
                break;
            }
            RR_boxQueue(40.0f, top - 3.0f, 233.0f, y - top + 3.0f, D_8009E1AC);
            if (err != 10 && err != 5) {
                RR_buttonHintsDraw(0, " BACK", " FWD");
            }
        }
    }
    if (D_8009ED1C > 1) {
        D_8009ED1C--;
    }
    if (g_menu_input[0] & 5) {
        if (err == 1) {
            D_8009ED1C = 0;
            RR_playerInfoReset(&D_800D6A40);
            RR_strCopy(D_800D6A40.name, "Player 1");
            D_800D6A40.money = 2000;
            D_800D6A40.gang = 8;
            RR_stateRequest(0x2C);
        } else if (err == 10 || err == 5) {
            if (D_8009ED1C == 0) {
                D_8009ED1C = 15;
                func_800561D0();
                RR_pakReinit();
            }
        } else if (err == 0) {
            if (D_8009ED1C != 0) {
                D_8009ED1C = 0;
            } else if (D_8009E128 == 0) {
                RR_playerInfoReset(&D_800D6A40);
                RR_strCopy(D_800D6A40.name, "Player 1");
                D_800D6A40.money = 2000;
                D_800D6A40.gang = 8;
                RR_stateRequest(0x2C);
            } else if (D_8009E128 > 0 && D_800B0AA0) {
                RR_saveRead(D_8009E128 - 1, &D_800D6A40);
                RR_stateRequest(0x2F);
            }
        } else {
            func_8000B8BC();
        }
        D_8009E128 = 0;
    } else if (g_menu_input[0] & 2) {
        if (err == 10 || err == 5) {
            D_8009ED1C = 0;
            RR_playerInfoReset(&D_800D6A40);
            RR_strCopy(D_800D6A40.name, "Player 1");
            D_800D6A40.money = 2000;
            D_800D6A40.gang = 8;
            RR_stateRequest(0x2C);
        } else {
            RR_stateRequest(g_state_links[34].alt);
            D_8009E128 = 0;
        }
    }
    if (g_menu_input[0] & 8) {
        D_8009E128--;
        D_8009E128 = RR_wrapI(D_8009E128, 0, 6);
        if (D_8009E128 > 0) {
            while (1) {
                if (RR_saveSlotInfo(D_8009E128 - 1, buf, &level, &money) == 2) {
                    return;
                }
                D_8009E128--;
                D_8009E128 = RR_wrapI(D_8009E128, 0, 6);
                if (D_8009E128 <= 0) {
                    return;
                }
            }
        }
    } else if (g_menu_input[0] & 0x10) {
        D_8009E128++;
        D_8009E128 = RR_wrapI(D_8009E128, 0, 6);
        if (D_8009E128 > 0) {
            while (1) {
                if (RR_saveSlotInfo(D_8009E128 - 1, buf, &level, &money) == 2) {
                    return;
                }
                D_8009E128++;
                D_8009E128 = RR_wrapI(D_8009E128, 0, 6);
                if (D_8009E128 <= 0) {
                    return;
                }
            }
        }
    }
}

// The multiplayer setup's labels and what its kinds of game are about, used only from .data (still asm).
const char D_80002D7C[] = "Players:";
const char D_80002D88[] = "Game Type:";
const char D_80002D94[] = "by any means necessary.";
const char D_80002DAC[] = "Just like thrash mode. Finish first,";
const char D_80002DD4[] = "for more dangerous racing.";
const char D_80002DF0[] = "Special arena tracks,";
const char D_80002E08[] = "anyone else makes them 'IT'.";
const char D_80002E28[] = "If you are 'IT', crashing";
const char D_80002E44[] = "Crash 'IT' for a point.";
const char D_80002E5C[] = "First player to three points wins.";
const char D_80002E80[] = "points.";
const char D_80002E88[] = "Knock off other players to gain";
const char D_80002EA8[] = "Complete a lap for a point.";
const char D_80002EC4[] = "First player to seven points wins.";
const char D_80002EE8[] = "the highest point total wins.";
const char D_80002F08[] = "When the first player finishes,";
const char D_80002F28[] = "Run over pedestrians for points.";

// Vs. mode setup: the type of game and the number of players (page 0), the race's options (1), and
// each player's bike and skin (2).
void RR_multiSetupRender(void) {
    s32 dir = -1;
    s32 ok = 1;
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 x = 0.0f;
    f32 y = 0.0f;
    u8 color[4];
    u8 buf[24];
    Vec3f pos;
    s32 i;
    s32 j;
    f32 lx;
    f32 vx;
    f32 vy;
    f32 top;
    char **help;
    MenuLine *p;

    if (D_800A77C8.all_levels) {
        for (i = 0; i < 15; i++) {
            D_800A5334[i] = 1;
        }
        D_800A77C8.unk10 = 1;
    } else if (D_800A77C8.unk10) {
        func_8005F420(7, 0);
        func_8005F420(4, 1);
    } else if (D_800A77C8.unkE) {
        func_8005F420(6, 0);
        func_8005F420(4, 1);
    } else if (D_800A77C8.unkC) {
        func_8005F420(5, 1);
    } else if (D_800A77C8.unkA) {
        func_8005F420(4, 1);
    } else if (D_800A77C8.unk8) {
        func_8005F420(3, 1);
    } else if (D_800A77C8.unk6) {
        func_8005F420(2, 1);
    } else if (D_800A77C8.unk4) {
        func_8005F420(1, 1);
    }
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 0.0f;
    RR_colorPulse(D_8009E13C, D_8009E14C);
    switch (D_8009EF28) {
    case 0:
        RR_spriteDraw(g_ui_sprites, 0x19, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
        switch (D_8009E128) {
        case 0:
            if (g_menu_input[0] & 0x40) {
                D_8009EAE4++;
                D_8009ECA4 = 1;
            } else if (g_menu_input[0] & 0x20) {
                D_8009EAE4--;
                D_8009ECA4 = 1;
            }
            break;
        case 1:
            if (g_menu_input[0] & 0x40) {
                D_8009ECA4 = 1;
                D_8009EF5C++;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ECA4 = 1;
                D_8009EF5C--;
            }
            break;
        }
        if (!(g_cont_pattern & 2)) {
            D_8009EF5C = RR_clampI(D_8009EF5C, 1, 1);
        }
        if (!(g_cont_pattern & 4)) {
            D_8009EF5C = RR_clampI(D_8009EF5C, 1, 2);
        }
        if (!(g_cont_pattern & 8)) {
            D_8009EF5C = RR_clampI(D_8009EF5C, 1, 3);
        }
        if (D_8009ECA4 != 0) {
            if (D_8009ECA4 == 1) {
                D_8009EAE4 = RR_clampI(D_8009EAE4, 1, 7);
                if (D_8009EAE4 != 5) {
                    D_8009EF5C = RR_clampI(D_8009EF5C, 1, 4);
                } else {
                    D_8009EF5C = RR_clampI(D_8009EF5C, 1, 2);
                }
            } else {
                D_8009EAE4 = RR_wrapI(D_8009EAE4, 1, 7);
                if (D_8009EAE4 != 5) {
                    D_8009EF5C = RR_clampI(D_8009EF5C, 1, 4);
                } else {
                    D_8009EF5C = RR_clampI(D_8009EF5C, 1, 2);
                }
            }
            if (!(g_cont_pattern & 2)) {
                D_8009EF5C = RR_clampI(D_8009EF5C, 1, 1);
            }
            if (!(g_cont_pattern & 4)) {
                D_8009EF5C = RR_clampI(D_8009EF5C, 1, 2);
            }
            if (!(g_cont_pattern & 8)) {
                D_8009EF5C = RR_clampI(D_8009EF5C, 1, 3);
            }
            for (i = 0; i < 6; i++) {
                D_8009EF60[i] = 1;
            }
            switch (D_8009EAE4) {
            case 1:
                D_8009E224 = 1;
                D_8009EAD0 = 2;
                D_8009EAD4 = 1;
                D_8009EADC = 0;
                D_8009EF60[3] = 0;
                D_8009EAD8 = 1;
                D_8009EAE0 = 0;
                D_8009EF60[5] = 0;
                break;
            case 2:
                D_8009E224 = 0;
                D_8009EAD0 = 2;
                D_8009EAD4 = 1;
                D_8009EADC = 0;
                D_8009EF60[3] = 0;
                D_8009EAD8 = 0;
                D_8009EF60[4] = 0;
                D_8009EAE0 = 0;
                D_8009EF60[5] = 0;
                break;
            case 3:
                D_8009E224 = 0;
                D_8009EAD0 = 2;
                D_8009EAD4 = 1;
                D_8009EADC = 0;
                D_8009EF60[3] = 0;
                D_8009EAD8 = 0;
                D_8009EF60[4] = 0;
                D_8009EAE0 = 0;
                D_8009EF60[5] = 0;
                break;
            case 4:
                D_8009E224 = 0;
                D_8009EAD0 = 2;
                D_8009EAD4 = 1;
                D_8009EADC = 0;
                D_8009EF60[3] = 0;
                D_8009EAD8 = 0;
                D_8009EF60[4] = 0;
                D_8009EAE0 = 0;
                D_8009EF60[5] = 0;
                break;
            case 7:
                D_8009E224 = 0;
                D_8009EAD0 = 2;
                if (D_8009EF5C == 1) {
                    D_8009EAD4 = 1;
                    D_8009EF60[2] = 0;
                } else {
                    D_8009EAD4 = 0;
                }
                D_8009EADC = 0;
                D_8009EF60[3] = 0;
                D_8009EAD8 = 0;
                D_8009EF60[4] = 0;
                D_8009EAE0 = 0;
                D_8009EF60[5] = 0;
                break;
            case 5:
                D_8009E224 = 1;
                D_8009EAD0 = 2;
                D_8009EAD4 = 1;
                D_8009EADC = 0;
                D_8009EF60[3] = 0;
                D_8009EAD8 = 0;
                D_8009EF60[4] = 0;
                D_8009EAE0 = 3;
                D_8009EF60[5] = 0;
                break;
            case 6:
                D_8009E224 = 0;
                D_8009EAD0 = 2;
                if (D_8009EF5C == 1) {
                    D_8009EAD4 = 1;
                    D_8009EF60[2] = 0;
                } else {
                    D_8009EAD4 = 0;
                }
                D_8009EADC = 0;
                D_8009EF60[3] = 0;
                D_8009EAD8 = 0;
                D_8009EF60[4] = 0;
                D_8009EAE0 = 0;
                D_8009EF60[5] = 0;
                break;
            }
            D_8009ECA4 = 0;
        }
        if (g_menu_input[0] & 8) {
            D_8009E128--;
        } else if (g_menu_input[0] & 0x10) {
            D_8009E128++;
        }
        D_8009E128 = RR_wrapI(D_8009E128, 0, 1);
        func_8002FF54();
        for (i = 0; D_8009ED28[i].text != NULL; i++) {
            p = &D_8009ED28[i];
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
            lx = x + g_menu_slide_x * D_8009E210;
            buf[0] = 0;
            switch (i) {
            case 0:
                sprintf(buf, D_800A745C[D_8009EAE4]);
                break;
            case 1:
                sprintf(buf, "%d", D_8009EF5C);
                break;
            }
            if (i != D_8009E128) {
                RR_colorCopy(color, p->color);
            } else {
                RR_colorCopy(color, p->cursor_color);
            }
            if (p->text[0]) {
                RR_textDraw(p->text, lx, y, color, p->font, p->scale);
            }
            if (buf[0]) {
                vx = p->value_x > 0.0f ? p->value_x + g_menu_slide_x * D_8009E210 : lx - p->value_x;
                vy = p->value_y > 0.0f ? p->value_y : y - p->value_y;
                RR_textDraw(buf, vx, vy, color, p->font, p->scale);
            }
        }
        switch (D_8009EAE4) {
        case 2:
        case 3:
        case 4:
            help = D_8009EEE4;
            break;
        case 7:
            help = D_8009EEF0;
            break;
        case 5:
            help = D_8009EF18;
            break;
        case 6:
            help = D_8009EF04;
            break;
        case 1:
        default:
            help = D_8009EED8;
            break;
        }
        x = 44.0f;
        y = 126.0f;
        top = y;
        for (i = 0; help[i] != NULL; i++) {
            RR_textDrawEx(help[i], x * sx, top * sy, D_8009E208[0], D_8009E208[1], D_8009E208[2],
                          D_8009E208[3], 0, 0, 0, 0, 2, 0, 1, 1.0f);
            top += 14.0f;
        }
        RR_boxQueue(x - 4.0f, y - 4.0f, 241.0f, top - y + 9.0f, D_8009E1AC);
        RR_buttonHintsDraw(0, " BACK", " DONE");
        if (g_menu_input[0] & 2) {
            RR_stateRequest(g_state_links[35].alt);
            D_8009E128 = 1;
            D_8009ECA4 = 1;
            func_8002FFC0();
        } else if (g_menu_input[0] & 5) {
            D_8009EF28 = 1;
            D_8009E128 = 0;
            D_8009ECA4 = 1;
            func_8002FFC0();
        }
        break;
    case 1:
        RR_spriteDraw(g_ui_sprites, 0x19, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
        switch (D_8009E128) {
        case 0:
            if (g_menu_input[0] & 0x40) {
                D_800A6690++;
                dir = 1;
                D_8009ECA4 = 1;
            } else if (g_menu_input[0] & 0x20) {
                D_800A6690--;
                dir = -1;
                D_8009ECA4 = 1;
            }
            break;
        case 1:
            if (g_menu_input[0] & 0x40) {
                D_8009ECA4 = 2;
                D_800A6680++;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ECA4 = 2;
                D_800A6680--;
            }
            break;
        case 2:
            break;
        case 3:
            if (g_menu_input[0] & 0x40) {
                D_8009ECA4 = 1;
                D_8009EAD0++;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ECA4 = 1;
                D_8009EAD0--;
            }
            break;
        case 4:
            if (g_menu_input[0] & 0x40) {
                D_8009ECA4 = 1;
                D_8009EAD4++;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ECA4 = 1;
                D_8009EAD4--;
            }
            break;
        case 5:
            if (g_menu_input[0] & 0x40) {
                D_8009ECA4 = 1;
                D_8009EADC++;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ECA4 = 1;
                D_8009EADC--;
            }
            break;
        case 6:
            if (g_menu_input[0] & 0x40) {
                D_8009ECA4 = 1;
                D_8009EAD8++;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ECA4 = 1;
                D_8009EAD8--;
            }
            break;
        case 7:
            if (g_menu_input[0] & 0x40) {
                D_8009ECA4 = 1;
                D_8009EAE0++;
            } else if (g_menu_input[0] & 0x20) {
                D_8009ECA4 = 1;
                D_8009EAE0--;
            }
            break;
        }
        if (D_8009ECA4 != 0) {
            if (D_8009ECA4 == 1) {
                if (D_8009EAE4 == 1 || D_8009EAE4 == 5) {
                    D_800A6690 = RR_clampI(D_800A6690, 0, 6);
                    while (D_800A5334[D_800A6690] == 0) {
                        D_800A6690 += dir;
                        D_800A6690 = RR_wrapI(D_800A6690, 0, 6);
                    }
                } else {
                    D_800A6690 = RR_clampI(D_800A6690, 8, 14);
                    while (D_800A5334[D_800A6690] == 0) {
                        D_800A6690 += dir;
                        D_800A6690 = RR_wrapI(D_800A6690, 8, 14);
                    }
                }
                D_800A6680 = RR_clampI(D_800A6680, 0, D_800A7420[D_800A6690] - 1);
                D_8009EAD0 = RR_clampI(D_8009EAD0, 0, 4);
                D_8009EAD4 = RR_clampI(D_8009EAD4, 0, 1);
                D_8009EADC = RR_clampI(D_8009EADC, 0, 3);
                D_8009EAD8 = RR_clampI(D_8009EAD8, 0, 1);
                D_8009EAE0 = RR_clampI(D_8009EAE0, 0, 3);
            } else {
                if (D_8009EAE4 == 1 || D_8009EAE4 == 5) {
                    D_800A6690 = RR_wrapI(D_800A6690, 0, 6);
                } else {
                    D_800A6690 = RR_wrapI(D_800A6690, 8, 14);
                }
                D_800A6680 = RR_wrapI(D_800A6680, 0, D_800A7420[D_800A6690] - 1);
                D_8009EAD0 = RR_wrapI(D_8009EAD0, 0, 4);
                D_8009EAD4 = RR_wrapI(D_8009EAD4, 0, 1);
                D_8009EADC = RR_wrapI(D_8009EADC, 0, 3);
                D_8009EAD8 = RR_wrapI(D_8009EAD8, 0, 1);
                D_8009EAE0 = RR_clampI(D_8009EAE0, 0, 3);
            }
            if (D_8009E224 == 0) {
                D_8009EB34 = D_8009EB38[D_800A6680];
            }
            switch (D_8009EAD0) {
            case 0:
                D_800A65F8 = 0.0f;
                break;
            case 1:
                D_800A65F8 = 0.25f;
                break;
            case 3:
                D_800A65F8 = 0.75f;
                break;
            case 4:
                D_800A65F8 = 1.0f;
                break;
            case 2:
            default:
                D_800A65F8 = 0.5f;
                break;
            }
            D_800A6578 = D_8009EF5C;
            switch (D_8009EAD4) {
            case 0:
                D_800A6574 = D_8009EF5C;
                break;
            case 1:
                switch (D_8009EF5C) {
                case 0:
                case 1:
                    D_800A6574 = 9;
                    break;
                case 2:
                    D_800A6574 = 6;
                    break;
                case 3:
                case 4:
                default:
                    D_800A6574 = 4;
                    break;
                }
                if (D_800A6574 < D_800A6578) {
                    D_800A6574 = D_800A6578;
                }
                break;
            }
            D_800A6570 = 0;
            D_800A74B0 = 0.0f;
            switch (D_8009EAE0) {
            case 0:
                D_800A74B4 = 0.0f;
                break;
            case 1:
                D_800A74B4 = 1.0f;
                break;
            case 2:
                if (D_800BC9C0 >= 14) {
                    D_800A74B4 = 3.0f;
                } else {
                    D_800A74B4 = 1.5f;
                }
                break;
            case 3:
                if (D_800BC9C0 >= 14) {
                    D_800A74B4 = 6.0f;
                } else {
                    D_800A74B4 = 2.0f;
                }
                break;
            }
            switch (D_8009EAD8) {
            case 0:
                D_800A74B8 = 0.0f;
                break;
            case 1:
                if (D_800A6578 == 2) {
                    D_800A74B8 = 2.0f;
                } else {
                    D_800A74B8 = 1.0f;
                }
                break;
            }
            if (D_800A6690 >= 5) {
                if (D_800A6690 == 5) {
                    D_800D8520.type = 6;
                    D_800D8520.unk0 = D_800A6690;
                    D_800D8520.mode = 1;
                    D_800D8520.track = D_800A7378[D_800A6680];
                } else if (D_800A6690 == 6) {
                    D_800D8520.type = 7;
                    D_800D8520.unk0 = D_800A6690;
                    D_800D8520.mode = 1;
                    D_800D8520.track = D_800A739C[D_800A6680];
                } else if (D_800A6690 == 7) {
                    D_800D8520.type = 5;
                    D_800D8520.unk0 = D_800A6690;
                    D_800D8520.mode = 8;
                    D_800D8520.track = D_800A73BC[D_800A6680];
                } else if (D_800A6690 >= 8) {
                    D_800D8520.type = 1;
                    D_800D8520.track = D_800A73D0[D_800A6680];
                }
            } else {
                D_800D8520 = D_800A740C[D_800A6690][D_800A6680];
            }
            D_800A64D8 = D_800A64DC = D_800D8520.track;
            D_800A6688 = func_800696E0(&D_800A6524[D_800A64D8]);
            RR_strCopyN(D_800A64E8, D_800A6524[D_800A64D8].name, 0x18);
            D_8009EB28 = 1;
            D_8009ECA4 = 0;
            D_800A6684 = D_800A6680;
            D_800D8520.unk40 = D_800A74B8;
            D_800D8520.unk44 = D_800A74B4;
            D_800D8520.unk3C = D_800A74B0;
        }
        if (g_menu_input[0] & 8) {
            D_8009E128--;
            D_8009E128 = RR_wrapI(D_8009E128, 0, 7);
            while (D_8009E128 >= 2 && !D_8009EF60[D_8009E128 - 2]) {
                D_8009E128--;
            }
        } else if (g_menu_input[0] & 0x10) {
            D_8009E128++;
            D_8009E128 = RR_wrapI(D_8009E128, 0, 7);
            while (D_8009E128 >= 2 && D_8009E128 < 8 && !D_8009EF60[D_8009E128 - 2]) {
                D_8009E128++;
                D_8009E128 = RR_wrapI(D_8009E128, 0, 7);
            }
        }
        D_8009E128 = RR_wrapI(D_8009E128, 0, 7);
        func_8002FF54();
        for (i = 0; D_8009ED94[i].text != NULL; i++) {
            if (i == 2 && !D_8009EF60[0]) {
                break;
            }
            if (i >= 3 && D_8009E128 < 2) {
                break;
            }
            if (i >= 2 && !D_8009EF60[i - 2]) {
                continue;
            }
            p = &D_8009ED94[i];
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
            lx = x + g_menu_slide_x * D_8009E210;
            buf[0] = 0;
            switch (i) {
            case 0:
                if (D_800A6690 < 8) {
                    sprintf(buf, "%s", D_8009ECB8[D_800A6690].name);
                } else {
                    sprintf(buf, "%s", D_8009ECB8[D_800A6690 - 8].name);
                }
                break;
            case 1:
                sprintf(buf, "%ld", D_800A6680 + 1);
                break;
            case 2:
                break;
            case 3:
                switch (D_8009EAD0) {
                case 0:
                    RR_strCopy(buf, "Easiest Opponents");
                    break;
                case 1:
                    RR_strCopy(buf, "Easy Opponents");
                    break;
                case 2:
                    RR_strCopy(buf, "Average Opponents");
                    break;
                case 3:
                    RR_strCopy(buf, "Tougher Opponents");
                    break;
                case 4:
                    RR_strCopy(buf, "Toughest Opponents");
                    break;
                }
                break;
            case 4:
                switch (D_8009EAD4) {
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
                switch (D_8009EAD8) {
                case 0:
                    RR_strCopy(buf, "No Traffic");
                    break;
                case 1:
                    RR_strCopy(buf, "Traffic");
                    break;
                }
                break;
            case 7:
                switch (D_8009EAE0) {
                case 0:
                    RR_strCopy(buf, "No Pedestrians");
                    break;
                case 1:
                    RR_strCopy(buf, "A Few Pedestrians");
                    break;
                case 2:
                    RR_strCopy(buf, "Some Pedestrians");
                    break;
                case 3:
                    RR_strCopy(buf, "Lots of Pedestrians");
                    break;
                }
                break;
            }
            if (i != D_8009E128) {
                RR_colorCopy(color, p->color);
            } else {
                RR_colorCopy(color, p->cursor_color);
            }
            if (p->text[0]) {
                RR_textDraw(p->text, lx, y, color, p->font, p->scale);
            }
            if (buf[0]) {
                vx = p->value_x > 0.0f ? p->value_x + g_menu_slide_x * D_8009E210 : lx - p->value_x;
                vy = p->value_y > 0.0f ? p->value_y : y - p->value_y;
                RR_textDraw(buf, vx, vy, color, p->font, p->scale);
            }
        }
        RR_bikePreviewDraw();
        RR_buttonHintsDraw(0, " BACK", " DONE");
        if (g_menu_input[0] & 2) {
            func_80047D68();
            D_8009EF28 = 0;
            D_8009E128 = 0;
            D_8009ECA4 = 1;
            func_8002FFC0();
        } else if (g_menu_input[0] & 5) {
            func_80047D68();
            D_8009EF28 = 2;
            D_8009E128 = 0;
            D_8009ECA4 = 1;
            func_8002FFC0();
            for (j = 0; j < 4; j++) {
                if (j < D_8009EF5C) {
                    D_8009EF2C[j] = 1;
                    D_800A7520[j] = 1;
                } else {
                    D_8009EF2C[j] = 0;
                    D_800A7520[j] = 0;
                }
                D_8009EAE8[j] = 0;
            }
        }
        break;
    case 2:
        switch (D_8009EF5C) {
        case 4:
            RR_textDraw("Player 4", 172.0f, 126.0f, D_8009E208, 3, 0.8f);
        case 3:
            RR_textDraw("Player 3", 39.0f, 126.0f, D_8009E208, 3, 0.8f);
            RR_textDraw("Player 2", 172.0f, 24.0f, D_8009E208, 3, 0.8f);
            RR_textDraw("Player 1", 39.0f, 24.0f, D_8009E208, 3, 0.8f);
            break;
        case 2:
            RR_textDraw("Player 2", 39.0f, 126.0f, D_8009E208, 3, 0.8f);
        case 1:
            RR_textDraw("Player 1", 39.0f, 24.0f, D_8009E208, 3, 0.8f);
            break;
        }
        if (D_8009EF5C < 3) {
            RR_spriteDraw(g_ui_sprites, 0x1A, sx * 160.0f, sy * 120.0f, 1.0f, 0, 0, sx, sy, 1.0f,
                          1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
        } else {
            RR_spriteDraw(g_ui_sprites, 0x1B, sx * 160.0f, sy * 120.0f, 1.0f, 0, 0, sx, sy, 1.0f,
                          1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
        }
        for (i = 0; i < D_8009EF5C; i++) {
            if (D_8009EF2C[i] == 1) {
                if (g_menu_input[i] & 0x40) {
                    D_8009ECA4 = 1;
                    D_8009EF3C[i]++;
                } else if (g_menu_input[i] & 0x20) {
                    D_8009ECA4 = 1;
                    D_8009EF3C[i]--;
                }
                if (g_menu_input[i] & 8) {
                    D_8009EAE8[i] = 1;
                    D_8009ECA4 = 2;
                    D_8009F670[i]++;
                } else if (g_menu_input[i] & 0x10) {
                    D_8009EAE8[i] = 1;
                    D_8009ECA4 = 2;
                    D_8009F670[i]--;
                }
            }
            if (D_8009ECA4 != 0) {
                if (D_8009ECA4 == 1) {
                    D_8009EF3C[i] = RR_clampI(D_8009EF3C[i], 0, D_800A66B8[D_800A6690] - 1);
                    if (D_800A77C8.unk10) {
                        D_8009F670[i] = RR_clampI(D_8009F670[i], 0, 0x2C);
                    } else {
                        D_8009F670[i] = RR_clampI(D_8009F670[i], 0, 0x27);
                    }
                } else {
                    D_8009EF3C[i] = RR_wrapI(D_8009EF3C[i], 0, D_800A66B8[D_800A6690] - 1);
                    if (D_800A77C8.unk10) {
                        D_8009F670[i] = RR_wrapI(D_8009F670[i], 0, 0x2C);
                    } else {
                        D_8009F670[i] = RR_wrapI(D_8009F670[i], 0, 0x27);
                    }
                }
                D_8009F5D8[i] = D_8009F660[i] = D_800A6854[D_800A6690][D_8009EF3C[i]].bike;
                if (D_8009EAE8[i] == 0) {
                    D_8009F670[i] = D_8009DE90[D_8009F5D8[i]];
                }
                D_8009F400[i] = D_8009F670[i];
            }
        }
        for (i = 0; i < D_8009EF5C; i++) {
            if (D_8009EF5C < 3) {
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
            if (D_8009EF2C[i] == 1) {
                RR_textDraw("Select Bike", x, y, D_8009E208, 2, 1.0f);
            } else {
                RR_textDraw("Get Ready", x, y, D_8009E208, 2, 1.0f);
            }
        }
        for (i = 0; i < D_8009EF5C; i++) {
            D_800D13C8[i].unk5BC = NULL;
        }
        if (func_80047D68()) {
            if (D_800A1450 != NULL) {
                RR_instListFree(D_800A1450);
                D_800A1450 = NULL;
            }
            if (D_800A1454 != NULL) {
                RR_instListFree(D_800A1454);
                D_800A1454 = NULL;
            }
            for (i = 0; i < D_8009EF5C; i++) {
                func_800470F0(&D_800D13C8[i], i, D_8009F670[i], D_8009F5D8[i]);
                ok &= func_80046F68(&D_800D1300[i], 3, D_8009F5D8[i]);
            }
            if (ok) {
                s32 n = D_8009EF5C;

                if (n < 2) {
                    n = -1;
                }
                func_80024EB8(n, &pos, 0.0f);
            }
        }
        for (i = 0; i < D_8009EF5C; i++) {
            if (g_menu_input[i] & 2) {
                if (D_8009EF2C[i] == 2) {
                    D_8009EF2C[i] = 1;
                } else if (i == 0) {
                    D_8009EF28 = 1;
                    D_8009E128 = 0;
                    D_8009ECA4 = 1;
                }
            } else if ((g_menu_input[i] & 1) || (g_menu_input[i] & 4)) {
                if (D_8009EF2C[i] == 0) {
                    D_8009EF2C[i] = 1;
                } else if (D_8009EF2C[i] == 1) {
                    D_8009EF2C[i] = 2;
                    D_800A7520[i] = 1;
                }
            }
        }
        for (i = 0; i < D_8009EF5C; i++) {
            if (D_8009EF2C[i] != 2) {
                break;
            }
        }
        if (i == D_8009EF5C) {
            D_8009E128 = 0;
            D_8009EF28 = 0;
            D_8009ECA4 = 1;
            RR_stateRequest(0x1B);
        }
        break;
    }
}

// The menu between races: Race n (left and right pick it), Go Race!, Bike Shop, Save Game and Quit
// Game, with the level, money, gang and the race's prize (page 0); the Controller Pak's six slots (1);
// "Overwrite?" (2) and "Quit Game?" (3).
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
    u32 state;
    s32 full = 1;
    s32 count;
    s32 all;
    u32 place;
    f32 x;
    f32 y;

    RR_spriteDraw(g_ui_sprites, 0x24, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
    RR_colorPulse(D_8009E13C, D_8009E14C);
    switch (D_8009EF68) {
    case 0:
        D_800A6690 = D_800D6A40.level;
        if (D_800A6680 >= D_800A73F8[D_800D6A40.level]) {
            D_800A6680 = 0;
        }
        if (D_800A6680 < 0) {
            D_800A6680 = D_800A73F8[D_800D6A40.level] - 1;
        }
        if (D_800A6680 != D_800A6684) {
            D_800D8520 = D_800A73E4[D_800D6A40.level][D_800A6680];
            D_800A64D8 = D_800A64DC = D_800D8520.track;
            race.unk0 = &D_800A6524[D_800A73E4[D_800D6A40.level][D_800A6680].track];
            D_800A6688 = func_800696E0(race.unk0);
            RR_strCopyN(D_800A64E8, D_800A6524[D_800A64D8].name, 0x18);
            D_8009EB28 = 1;
            D_800A6684 = D_800A6680;
        }
        D_8009EAE4 = D_800D8520.mode;
        RR_colorCopy(col, D_8009E208);
        sprintf(buf, "Level %d", D_800A6690 + 1);
        RR_textDraw(buf, 230.0f, 64.0f, col, 2, 1.0f);
        sprintf(buf, "You Have:");
        RR_textDraw(buf, 230.0f, 76.0f, col, 2, 0.82f);
        sprintf(buf, "$%d", D_800D6A40.money);
        if (D_800D6A40.money < 100) {
            x = 11.0f;
        } else if (D_800D6A40.money < 1000) {
            x = 7.0f;
        } else if (D_800D6A40.money < 10000) {
            x = 3.0f;
        } else {
            x = 0.0f;
        }
        x += 230.0f;
        RR_textDraw(buf, x, 86.0f, D_8009E1EC, 3, 0.82f);
        if (D_800D6A40.gang == 1) {
            RR_textDraw("Member:", 236.0f, 103.0f, col, 2, 0.82f);
            RR_textDraw("Thrashers", 230.0f, 115.0f, col, 2, 0.8f);
        } else if (D_800D6A40.gang == 3) {
            RR_textDraw("Member:", 236.0f, 103.0f, col, 2, 0.82f);
            RR_textDraw("Rumblers", 230.0f, 114.0f, col, 2, 0.9f);
        } else {
            RR_textDraw("You ride:", 230.0f, 103.0f, col, 2, 0.82f);
            RR_textDraw("Solo", 239.0f, 113.0f, col, 2, 1.0f);
        }
        RR_boxQueue(sx * 227.0f, sy * 61.0f, sx * 57.0f, sy * 68.0f, D_8009E1AC);
        y = 46.0f;
        if (D_8009E128 == 0) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, D_8009E208);
        }
        sprintf(buf, "Race: %d", D_800A6680 + 1);
        RR_textDraw(buf, 40.0f, y, col, 3, 1.0f);
        if (D_8009E128 == 1) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, D_8009E208);
        }
        y += 24.0f;
        RR_textDraw("Go Race!", 40.0f, y, col, 3, 1.0f);
        all = 1;
        for (i = 0; i < D_800A73F8[D_800D6A40.level]; i++) {
            if (!((15 << (i * 4)) & D_800D6A40.wins[D_800D6A40.level])) {
                all = 0;
            }
        }
        if (D_8009E128 == 2) {
            RR_colorCopy(col, g_pulse_color);
        } else if (all) {
            if (g_clock - (s32)g_clock > 0.5f) {
                RR_colorCopy(col, D_8009E208);
            } else {
                RR_colorCopy(col, D_8009E1F0);
            }
        } else {
            RR_colorCopy(col, D_8009E208);
        }
        y += 24.0f;
        RR_textDraw("Bike Shop", 40.0f, y, col, 2, 1.0f);
        if (D_8009E128 == 3) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, D_8009E208);
        }
        y += 16.0f;
        RR_textDraw("Save Game", 40.0f, y, col, 2, 1.0f);
        if (D_8009E128 == 4) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, D_8009E208);
        }
        y += 16.0f;
        RR_textDraw("Quit Game", 40.0f, y, col, 2, 1.0f);
        y = 146.0f;
        place = ((u32)D_800D6A40.wins[D_800D6A40.level] >> (D_800A6680 * 4)) & 15;
        if (place) {
            x = 143.0f;
            RR_textDraw("Qualified", 44.0f, y, D_8009E1F8, 2, 1.0f);
            y = 162.0f;
        } else {
            y = 162.0f;
            x = 159.0f;
        }
        RR_textDraw(D_800A64E8, 44.0f, y, D_8009E208, 2, 1.0f);
        y += 16.0f;
        sprintf(buf, "First prize: $%ld", D_800D8520.unkC[0] / (place + 1));
        RR_textDraw(buf, 44.0f, y, D_8009E208, 2, 1.0f);
        y += 16.0f;
        sprintf(buf, "Race length: %.2f km", D_800A6688 * 0.001f);
        RR_textDraw(buf, 44.0f, y, D_8009E208, 2, 1.0f);
        y += 16.0f;
        RR_boxQueue(sx * 40.0f, x * sy, 148.0f, (y + 3.0f - x) * sy, D_8009E1AC);
        RR_bikePreviewDraw();
        RR_buttonHintsDraw(0, " EXIT", " DONE");
        if (g_menu_input[0] & 2) {
            func_80047D68();
            D_8009EF68 = 3;
            D_8009E128 = 1;
        } else if (g_menu_input[0] & 5) {
            func_80047D68();
            switch (D_8009E128) {
            case 0:
            case 1:
                RR_stateRequest(g_state_links[47].next);
                D_8009E128 = 0;
                break;
            case 2:
                RR_stateRequest(0x2E);
                D_8009E128 = 0;
                break;
            case 3:
                RR_pakStateReset();
                D_8009EF68 = 1;
                D_8009E128 = 0;
                break;
            case 4:
                D_8009EF68 = 3;
                D_8009E128 = 1;
                break;
            }
        }
        if (D_8009E128 == 0) {
            if (g_menu_input[0] & 0x40) {
                D_800A6680++;
            } else if (g_menu_input[0] & 0x20) {
                D_800A6680--;
            }
        }
        if (g_menu_input[0] & 8) {
            D_8009E128 = RR_wrapI(D_8009E128 - 1, 0, 4);
        } else if (g_menu_input[0] & 0x10) {
            D_8009E128 = RR_wrapI(D_8009E128 + 1, 0, 4);
        }
        break;
    case 1:
        count = 0;
        RR_textDraw("Save Game:", 40.0f, 50.0f, D_8009E208, 3, 1.0f);
        y = 74.0f;
        err = RR_pakScan();
        if (err == 0) {
            for (i = 0; i < 6; i++) {
                state = RR_saveSlotInfo(i, buf, &level, &money);
                switch (state) {
                case 1:
                    sprintf(buf, "--- Empty ---");
                    full = 0;
                    break;
                case 0:
                    break;
                case 2:
                    full = 0;
                    break;
                }
                if (i == D_8009E128) {
                    RR_colorCopy(col, g_pulse_color);
                } else {
                    RR_colorCopy(col, D_8009E208);
                }
                if (state != 0) {
                    count++;
                    RR_textDraw(buf, 48.0f, y, col, 2, 1.0f);
                }
                if (state == 2) {
                    sprintf(buf, "Level %d", level + 1);
                    func_8005F420(level, 1);
                    RR_textDraw(buf, 150.0f, y, col, 2, 1.0f);
                    sprintf(buf, "$%d", money);
                    RR_textDraw(buf, 220.0f, y, col, 2, 1.0f);
                    y += 16.0f;
                }
                if (state == 1) {
                    y += 16.0f;
                }
            }
            if (full) {
                sprintf(buf, "CONTROLLER PAK FULL");
                RR_textDraw(buf, 48.0f, y, D_8009E1F8, 2, 1.0f);
                y += 16.0f;
                sprintf(buf, (char *)D_800015C8);
                RR_textDraw(buf, 48.0f, y, D_8009E1F8, 2, 1.0f);
                y += 16.0f;
                if (D_800C0448) {
                    sprintf(buf, "1 PAGE NEEDED TO SAVE");
                } else {
                    sprintf(buf, "1 NOTE NEEDED TO SAVE");
                }
                RR_textDraw(buf, 48.0f, y, D_8009E1F8, 2, 1.0f);
            }
        } else {
            if (D_8009ED24 != 0) {
                D_8009ED24--;
            }
            if (g_pak_error != D_8009ED20) {
                D_8009ED24 = 30;
                D_8009ED20 = g_pak_error;
            }
            if (D_8009ED24 == 0) {
                switch (err) {
                case -1:
                case 1:
                    sprintf(D_8009EF74, "%s", D_8009E2AC);
                    D_8009EF70 = g_clock + 2.5f;
                    break;
                case 2:
                    sprintf(D_8009EF74, "%s", D_8009E2BC);
                    D_8009EF70 = g_clock + 2.5f;
                    break;
                case 3:
                case 4:
                case 5:
                case 6:
                case 7:
                case 8:
                case 9:
                case 10:
                default:
                    sprintf(D_8009EF74, "%s", D_8009E2B8);
                    D_8009EF70 = g_clock + 2.5f;
                    break;
                }
                y += 8.0f;
                if (D_8009EF70 > g_clock && D_8009EF70 - g_clock > 0.5f) {
                    RR_textDrawEx(D_8009EF74, sx * 56.0f, y * sy, D_8009E1F8[0], D_8009E1F8[1],
                                  D_8009E1F8[2], D_8009E1F8[3], D_8009E204[0], D_8009E204[1],
                                  D_8009E204[2], D_8009E204[3], 2, 1, 1, 1.0f);
                    y += 30.0f;
                    if (err != 2) {
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy,
                                      D_8009E1F8[0], D_8009E1F8[1], D_8009E1F8[2], D_8009E1F8[3],
                                      D_8009E204[0], D_8009E204[1], D_8009E204[2], D_8009E204[3], 2,
                                      1, 1, 1.0f);
                    } else {
                        RR_textDrawEx("A-Button Continues", sx * 56.0f, y * sy, D_8009E1F8[0],
                                      D_8009E1F8[1], D_8009E1F8[2], D_8009E1F8[3], D_8009E204[0],
                                      D_8009E204[1], D_8009E204[2], D_8009E204[3], 2, 1, 1, 1.0f);
                        y += 30.0f;
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy,
                                      D_8009E1F8[0], D_8009E1F8[1], D_8009E1F8[2], D_8009E1F8[3],
                                      D_8009E204[0], D_8009E204[1], D_8009E204[2], D_8009E204[3], 2,
                                      1, 1, 1.0f);
                    }
                }
            }
        }
        if (g_menu_input[0] & 2) {
            D_8009EF70 = 0.0f;
            D_8009EF68 = 0;
            D_8009E128 = 0;
            return;
        }
        if (g_menu_input[0] & 5) {
            if (err == 0) {
                state = RR_saveSlotInfo(D_8009E128, buf, &level, &money);
                switch (state) {
                case 1:
                    RR_saveWrite(D_8009E128, &D_800D6A40);
                    sprintf(D_8009EF74, "Game Saved!");
                    D_8009EF70 = g_clock + 2.0f;
                    break;
                case 0:
                    break;
                case 2:
                    func_8000B8BC();
                    D_8009EF6C = D_8009E128;
                    D_8009EF68 = 2;
                    D_8009E128 = 1;
                    return;
                }
            } else {
                func_8000B8BC();
            }
        }
        if (g_menu_input[0] & 8) {
            D_8009E128 = RR_wrapI(D_8009E128 - 1, 0, count - 1);
        } else if (g_menu_input[0] & 0x10) {
            D_8009E128 = RR_wrapI(D_8009E128 + 1, 0, count - 1);
        }
        if (err == 0 && !full) {
            RR_buttonHintsDraw(0, " BACK", " SAVE");
        } else if (full) {
            RR_buttonHintsDraw(0, " BACK", " CHECK");
        }
        break;
    case 2:
        y = 50.0f;
        err = RR_pakScan();
        if (err == 0) {
            RR_textDraw("Overwrite?", 40.0f, y, D_8009E208, 3, 1.0f);
            y = 74.0f;
            for (i = 0; i < 6; i++) {
                state = RR_saveSlotInfo(i, buf, &level, &money);
                if (state == 1) {
                    sprintf(buf, "--- Empty ---");
                }
                if (D_8009EF6C == i) {
                    RR_colorCopy(col, g_pulse_color);
                } else {
                    RR_colorCopy(col, D_8009E208);
                }
                if (state != 0) {
                    RR_textDraw(buf, 48.0f, y, col, 2, 1.0f);
                }
                if (state == 2) {
                    sprintf(buf, "Level %d", level + 1);
                    func_8005F420(level, 1);
                    RR_textDraw(buf, 150.0f, y, col, 2, 1.0f);
                    sprintf(buf, "$%d", money);
                    RR_textDraw(buf, 220.0f, y, col, 2, 1.0f);
                    y += 16.0f;
                }
                if (state == 1) {
                    y += 16.0f;
                }
            }
            if (D_8009E128 == 0) {
                RR_colorCopy(col, g_pulse_color);
            } else {
                RR_colorCopy(col, D_8009E208);
            }
            RR_textDraw("Yes", 40.0f, y, col, 3, 1.0f);
            y += 24.0f;
            if (D_8009E128 == 1) {
                RR_colorCopy(col, g_pulse_color);
            } else {
                RR_colorCopy(col, D_8009E208);
            }
            RR_textDraw("No", 40.0f, y, col, 3, 1.0f);
        } else {
            y = 74.0f;
            if (D_8009ED24 != 0) {
                D_8009ED24--;
            }
            if (g_pak_error != D_8009ED20) {
                D_8009ED24 = 20;
                D_8009ED20 = g_pak_error;
            }
            if (D_8009ED24 == 0) {
                switch (err) {
                case -1:
                case 1:
                    sprintf(D_8009EF74, "%s", D_8009E2AC);
                    D_8009EF70 = g_clock + 2.5f;
                    break;
                case 2:
                    sprintf(D_8009EF74, "%s", D_8009E2BC);
                    D_8009EF70 = g_clock + 2.5f;
                    break;
                case 3:
                case 4:
                case 5:
                case 6:
                case 7:
                case 8:
                case 9:
                case 10:
                default:
                    sprintf(D_8009EF74, "%s", D_8009E2B8);
                    D_8009EF70 = g_clock + 2.5f;
                    break;
                }
                y += 8.0f;
                if (D_8009EF70 > g_clock && D_8009EF70 - g_clock > 0.5f) {
                    RR_textDrawEx(D_8009EF74, sx * 56.0f, y * sy, D_8009E1F8[0], D_8009E1F8[1],
                                  D_8009E1F8[2], D_8009E1F8[3], D_8009E204[0], D_8009E204[1],
                                  D_8009E204[2], D_8009E204[3], 2, 1, 1, 1.0f);
                    y += 30.0f;
                    if (err != 2) {
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy,
                                      D_8009E1F8[0], D_8009E1F8[1], D_8009E1F8[2], D_8009E1F8[3],
                                      D_8009E204[0], D_8009E204[1], D_8009E204[2], D_8009E204[3], 2,
                                      1, 1, 1.0f);
                    } else {
                        RR_textDrawEx("A-Button Continues", sx * 56.0f, y * sy, D_8009E1F8[0],
                                      D_8009E1F8[1], D_8009E1F8[2], D_8009E1F8[3], D_8009E204[0],
                                      D_8009E204[1], D_8009E204[2], D_8009E204[3], 2, 1, 1, 1.0f);
                        y += 30.0f;
                        RR_textDrawEx("B-Button Continues Without Saving", sx * 56.0f, y * sy,
                                      D_8009E1F8[0], D_8009E1F8[1], D_8009E1F8[2], D_8009E1F8[3],
                                      D_8009E204[0], D_8009E204[1], D_8009E204[2], D_8009E204[3], 2,
                                      1, 1, 1.0f);
                    }
                }
            }
        }
        if (g_menu_input[0] & 2) {
            D_8009EF68 = 1;
            D_8009E128 = 0;
            return;
        }
        if (g_menu_input[0] & 5) {
            if (err == 0) {
                switch (D_8009E128) {
                case 0:
                    RR_saveWrite(D_8009EF6C, &D_800D6A40);
                    sprintf(D_8009EF74, "Game Saved!");
                    D_8009EF70 = g_clock + 2.0f;
                    D_8009EF68 = 1;
                    D_8009E128 = 0;
                    return;
                case 1:
                    sprintf(D_8009EF74, "Save Cancelled");
                    D_8009EF70 = g_clock + 2.0f;
                    D_8009EF68 = 1;
                    D_8009E128 = 0;
                    return;
                }
            } else {
                func_8000B8BC();
            }
        }
        if (g_menu_input[0] & 8) {
            D_8009E128 = RR_wrapI(D_8009E128 - 1, 0, 1);
        } else if (g_menu_input[0] & 0x10) {
            D_8009E128 = RR_wrapI(D_8009E128 + 1, 0, 1);
        }
        if (err == 0) {
            RR_buttonHintsDraw(0, " BACK", " SAVE");
        }
        break;
    case 3:
        RR_textDraw("Quit Game?", 120.0f, 80.0f, D_8009E208, 3, 1.0f);
        y = 104.0f;
        if (D_8009E128 == 0) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, D_8009E208);
        }
        RR_textDraw("Yes", 120.0f, y, col, 3, 1.0f);
        y += 24.0f;
        if (D_8009E128 == 1) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, D_8009E208);
        }
        RR_textDraw("No", 120.0f, y, col, 3, 1.0f);
        if (g_menu_input[0] & 2) {
            D_8009EF68 = 0;
            D_8009E128 = 0;
            return;
        }
        if (g_menu_input[0] & 5) {
            switch (D_8009E128) {
            case 0:
                D_8009EF68 = 0;
                D_8009E128 = 0;
                RR_stateRequest(0x20);
                return;
            case 1:
                D_8009EF68 = 0;
                D_8009E128 = 0;
                return;
            }
        }
        if (g_menu_input[0] & 8) {
            D_8009E128 = RR_wrapI(D_8009E128 - 1, 0, 1);
        } else if (g_menu_input[0] & 0x10) {
            D_8009E128 = RR_wrapI(D_8009E128 + 1, 0, 1);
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
    u8 c;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x24, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_colorPulse(D_8009E13C, D_8009E14C);
    RR_textDraw("Enter Name:", 40.0f, 46.0f, D_8009E208, 2, 1.0f);
    i = 0;
    max_col = 0;
    for (row = 0; D_8009EF9C[row][0]; row++) {
        if (row > max_row) {
            max_row = row;
        }
        for (i = 0; D_8009EF9C[row][i]; i++) {
            buf[0] = D_8009EF9C[row][i];
            buf[1] = 0;
            if (i > max_col) {
                max_col = i;
            }
            x = D_8009F034.x + i * D_8009F03C.x;
            y = D_8009F034.y + row * D_8009F03C.y;
            if (i == (s32)(D_8009F04C.x / D_8009F03C.x) && row == (s32)(D_8009F04C.y / D_8009F03C.y)) {
                if (buf[0] == ' ') {
                    x = D_8009F034.x + max_col * 0.4f * D_8009F03C.x;
                    y = D_8009F034.y + max_row * D_8009F03C.y;
                    RR_colorCopy(col, g_pulse_color);
                    RR_textDraw("[", x - 2.0f, y, D_8009E1F8, 3, 1.0f);
                    RR_textDraw("]", x + 34.0f, y, D_8009E1F8, 3, 1.0f);
                    RR_boxQueue(x, y + 2.0f, 41.0f, 17.0f, D_8009E1BC);
                } else {
                    RR_colorCopy(col, g_pulse_color);
                    RR_textDraw("[", x - 10.0f, y + 1.0f, D_8009E1F8, 3, 1.0f);
                    RR_textDraw("]", x + 8.0f, y + 1.0f, D_8009E1F8, 3, 1.0f);
                    RR_boxQueue(x - 6.0f, y + 3.0f, 20.0f, 17.0f, D_8009E1BC);
                }
            } else {
                RR_colorCopy(col, D_8009E208);
            }
            RR_textDraw(buf, x, y, col, 3, 1.0f);
        }
    }
    sprintf(buf, "DONE");
    x = D_8009F034.x + i * 0.4f * D_8009F03C.x;
    y = D_8009F034.y + 1.0f + max_row * D_8009F03C.y;
    i = D_8009F04C.x / D_8009F03C.x;
    row = D_8009F04C.y / D_8009F03C.y;
    c = D_8009EF9C[row][i];
    if (c == ' ') {
        RR_colorCopy(col, g_pulse_color);
    } else {
        RR_colorCopy(col, D_8009E208);
    }
    RR_textDraw(buf, x, y, col, 3, 0.82f);
    if (g_stick_x[0] >= 0) {
        D_8009F04C.x += D_8009F054.x * RR_clampF(g_stick_x[0] - 10.0f, 0.0f, 60.0f);
    } else {
        D_8009F04C.x += D_8009F054.x * RR_clampF(g_stick_x[0] + 10.0f, -60.0f, 0.0f);
    }
    if (g_stick_y[0] >= 0) {
        D_8009F04C.y -= D_8009F054.x * RR_clampF(g_stick_y[0] - 10.0f, 0.0f, 60.0f);
    } else {
        D_8009F04C.y -= D_8009F054.y * RR_clampF(g_stick_y[0] + 10.0f, -60.0f, 0.0f);
    }
    D_8009F04C.x = RR_clampF(D_8009F04C.x, 0.0f, (max_col + 1) * D_8009F03C.x - 1.0f);
    D_8009F04C.y = RR_clampF(D_8009F04C.y, 0.0f, (max_row + 1) * D_8009F03C.y - 1.0f);
    for (i = 0; D_800D6A40.name[i]; i++) {
        buf[0] = D_800D6A40.name[i];
        buf[1] = 0;
        if (i > max_col) {
            max_col = i;
        }
        x = D_8009F044.x + i * 12.0f;
        y = D_8009F044.y;
        if (i == D_800A668C) {
            RR_colorCopy(col, g_pulse_color);
        } else {
            RR_colorCopy(col, D_8009E208);
        }
        RR_textDraw(buf, x, y, col, 3, 1.0f);
    }
    if ((g_menu_buttons[0] & 0x8000) && D_800A1818 > 0.5f) {
        i = D_8009F04C.x / D_8009F03C.x;
        row = D_8009F04C.y / D_8009F03C.y;
        c = D_8009EF9C[row][i];
        if (c == ' ') {
            for (i = D_800A668C; i < 12; i++) {
                if (D_800D6A40.name[i] == '_') {
                    D_800D6A40.name[i] = 0;
                }
            }
            RR_stateRequest(g_state_links[g_state].next);
        } else {
            if (c == '@') {
                c = ' ';
            }
            D_800D6A40.name[D_800A668C] = c;
            D_800A668C = RR_clampI(D_800A668C + 1, 0, 10);
        }
    } else if ((g_menu_buttons[0] & 0x4000) && D_800A1818 > 0.5f) {
        if (D_800D6A40.name[D_800A668C] == '_') {
            D_800D6A40.name[D_800A668C] = '_';
            D_800A668C = RR_clampI(D_800A668C - 1, 0, 10);
        }
        D_800D6A40.name[D_800A668C] = '_';
    } else if (g_menu_input[0] & 1) {
        for (i = D_800A668C; i < 12; i++) {
            if (D_800D6A40.name[i] == '_') {
                D_800D6A40.name[i] = 0;
            }
        }
        RR_stateRequest(g_state_links[g_state].next);
    }
    RR_buttonHintsDraw(0, " DELETE", " SELECT");
}

// Busted: one of two cop pictures, the fine for this level and what's left; A or Start goes
// on, or to state 0x36 when the money ran out.
void RR_bustedFineRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char line1[40];
    char line2[40];
    char line3[40];

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x2A, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_boxQueue(D_8009E110.x, D_8009E110.y, D_8009E118.x, D_8009E118.y, D_8009E1AC);
    if (D_8009F05C == 0) {
        s32 roll = RR_randI(100);
        s32 pic = 2;
        if (roll < 50) {
            pic = 1;
        }
        D_8009F05C = pic;
    }
    if (D_8009F05C == 1) {
        RR_spriteDraw(g_ui_sprites, 0x20, D_8009E108.x * sx, D_8009E108.y * sy, 0.0f, 0, 0, sx,
                      sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    } else if (D_8009F05C == 2) {
        RR_spriteDraw(g_ui_sprites, 0x21, D_8009E108.x * sx, D_8009E108.y * sy, 0.0f, 0, 0, sx,
                      sy, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    }
    sprintf(line1, "You're busted!");
    sprintf(line2, "Fine: $%ld", D_800A68B4[D_800D6A40.level]);
    if (D_800D6A40.money >= 0) {
        sprintf(line3, "You have $%ld left", D_800D6A40.money);
    } else {
        sprintf(line3, "Too bad you can't pay it!");
    }
    RR_textDraw(line1, D_8009E120.x, D_8009E120.y, D_8009E208, 2, 1.0f);
    RR_textDraw(line2, D_8009E120.x, D_8009E120.y + 21.0f, D_8009E1EC, 3, 1.0f);
    RR_textDraw(line3, D_8009E120.x, D_8009E120.y + 48.0f, D_8009E208, 2, 1.0f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    if (g_menu_input[0] & 5) {
        if (D_800D6A40.money >= 0) {
            RR_stateAdvance();
        } else {
            RR_stateRequest(0x36);
        }
    }
}

// Wrecked: the mechanic (sprite 0x22) and the repair bill for this level; A or Start goes
// on, or to state 0x36 when the money ran out.
void RR_repairBillRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char line1[40];
    char line2[40];
    char line3[40];

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x2B, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_boxQueue(D_8009E110.x, D_8009E110.y, D_8009E118.x, D_8009E118.y, D_8009E1AC);
    RR_spriteDraw(g_ui_sprites, 0x22, D_8009E108.x * sx, D_8009E108.y * sy, 0.0f, 0, 0, sx, sy,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    sprintf(line1, "I can fix anything!");
    sprintf(line2, "Parts and Labor: $%ld", D_800A68A0[D_800D6A40.level]);
    if (D_800D6A40.money >= 0) {
        sprintf(line3, "You have $%ld left", D_800D6A40.money);
    } else {
        sprintf(line3, "Too bad you can't pay!");
    }
    RR_textDraw(line1, D_8009E120.x, D_8009E120.y, D_8009E208, 2, 1.0f);
    RR_textDraw(line2, D_8009E120.x, D_8009E120.y + 21.0f, D_8009E1EC, 3, 0.9f);
    RR_textDraw(line3, D_8009E120.x, D_8009E120.y + 48.0f, D_8009E208, 2, 1.0f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    if (g_menu_input[0] & 5) {
        if (D_800D6A40.money >= 0) {
            RR_stateAdvance();
        } else {
            RR_stateRequest(0x36);
        }
    }
}

// "Busted" card over the menu frame (sprites 0x12/0x13); A or Start goes on.
void RR_bustedCardRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    if (g_menu_input[0] & 5) {
        RR_stateAdvance();
    }
    RR_textDraw("Busted", 108.0f, 106.0f, D_8009E1F8, 3, 1.5f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    RR_spriteDraw(g_ui_sprites, 0x12, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x13, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// "Wrecked" card, the same as RR_bustedCardRender.
void RR_wreckedCardRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    if (g_menu_input[0] & 5) {
        RR_stateAdvance();
    }
    RR_textDraw("Wrecked", 104.0f, 106.0f, D_8009E1F8, 3, 1.5f);
    RR_buttonHintsDraw(0, 0, " CONTINUE");
    RR_spriteDraw(g_ui_sprites, 0x12, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x13, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
}

// "Game Over" on the menu backdrop (0x23/0x24) with " BUMMER" below; A or Start goes on.
void RR_gameOverRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_spriteDraw(g_ui_sprites, 0x24, sx * 227.5f, sy * 37.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
    RR_textDraw("Game Over", 100.0f, 106.0f, D_8009E1F8, 3, 1.5f);
    RR_buttonHintsDraw(0, 0, " BUMMER");
    if (g_menu_input[0] & 5) {
        RR_stateAdvance();
    }
}

// Bikes 0-11: the ones the Thrashers offer to sponsor (see RR_bikeShopRender).
s32 RR_bikeIsThrasher(u32 bike) {
    return bike < 12;
}

// Bikes 12-23: the Rumblers' range.
s32 RR_bikeIsRumbler(u32 bike) {
    return bike - 12 < 12;
}

// The bike shop: turn through the level's bikes and outfits, buy one with A or Start, B leaves.
// Then the gang of the new bike's range asks the player to join, rejoin or switch, for dues.
// The two labels it picks for the choice are never shown: it always draws "Join" / "Go Solo".
void RR_bikeShopRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char cost[16];
    char money[24];
    u8 color1[4];
    u8 color2[4];
    char line1[40];
    char line2[40];
    char line3[40];
    char line4[40];
    char yes[16];
    char no[16];
    s32 unlocked = 1;
    s32 level;
    s32 i;
    s32 pic;
    s32 gang;
    s32 dues;
    s32 type;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
    RR_spriteDraw(g_ui_sprites, 0x26, sx * 227.5f, sy * 37.0f, D_8009ECB4, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x410, 0);
    if (D_8009F070 == 0) {
        RR_spriteDraw(g_ui_sprites, 0x25, sx * 195.0f, sy * 143.0f, D_8009ECB4, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x410, 0);
        level = D_800D6A40.level + 1;
        if (level == 5) {
            level = 6;
        }
        if (D_800A66B0 < 0) {
            D_800A66B0 = D_800A66B8[level] - 1;
        } else if (D_800A66B0 >= D_800A66B8[level]) {
            D_800A66B0 = 0;
        }
        D_800D8510 = D_800A6854[level][D_800A66B0];
        D_8009F400[0] = D_8009F670[0];
        D_8009F660[0] = D_800D8510.bike;
        D_8009F5D8[0] = D_800D8510.bike;
        if (D_8009EAE8[0] == 0) {
            D_8009F670[0] = D_8009DE90[D_800D8510.bike];
        }
        D_800D13C8->unk5BC = NULL;
        if (D_800A1450 != NULL) {
            RR_instListFree(D_800A1450);
            D_800A1450 = NULL;
        }
        if (D_800A1454 != NULL) {
            RR_instListFree(D_800A1454);
            D_800A1454 = NULL;
        }
        func_800470F0(D_800D13C8, 0, D_8009F670[0], D_800D8510.bike);
        if (func_80046F68(D_800D1300, 0, D_800D8510.bike)) {
            func_80024EB8(1, &D_8009F060, D_8009F06C);
        }
        sprintf(cost, "$%ld", D_800D8510.price);
        sprintf(money, "$%ld", D_800D6A40.money);
        RR_textDrawEx("Cost", sx * 185.0f, sy * 70.0f, D_8009E208[0], D_8009E208[1], D_8009E208[2],
                      D_8009E208[3], 0, 0, 0, 255, 2, 1, 1, 1.0f);
        RR_textDraw(cost, 210.0f, 82.0f, D_8009E1EC, 3, 1.0f);
        RR_textDrawEx("You have", sx * 45.0f, sy * 156.0f, D_8009E208[0], D_8009E208[1],
                      D_8009E208[2], D_8009E208[3], 0, 0, 0, 255, 2, 1, 1, 1.0f);
        RR_textDraw(money, 50.0f, 176.0f, D_8009E1EC, 3, 1.0f);
        RR_bikeStatsDraw(40.0f, 56.0f);
        for (i = 0; i < D_800A66B8[level]; i++) {
            if (D_800D6A40.money >= D_800A6854[level][i].price) {
                break;
            }
        }
        if (i == D_800A66B8[level]) {
            RR_textDraw("You need more money!", 128.0f, 114.0f, D_8009E1F8, 2, 1.0f);
            RR_textDraw("Go back and win", 128.0f, 128.0f, D_8009E1F8, 2, 1.0f);
            RR_textDraw("more races to", 128.0f, 142.0f, D_8009E1F8, 2, 1.0f);
            RR_textDraw("upgrade your bike.", 128.0f, 156.0f, D_8009E1F8, 2, 1.0f);
            RR_boxQueue(126.0f, 112.0f, 141.0f, 60.0f, D_8009E1AC);
        }
        RR_buttonHintsDraw(NULL, " EXIT", " BUY");
        if (g_menu_input[0] & 2) {
            RR_stateRequest(0x2F);
            D_8009E128 = 0;
            D_8009EAE8[0] = 0;
        } else if (g_menu_input[0] & 5) {
            if (D_800D6A40.money >= D_800D8510.price) {
                D_800D6A40.money -= D_800D8510.price;
                D_800D6A40.bike = D_800D8510.bike;
                D_800D6A40.skin = D_8009F670[0];
                if (D_800D6A40.gang == 8 || D_800D6A40.gang == 5 || D_800D6A40.gang == 6) {
                    if (D_800D6A40.bike < 12) {
                        D_800D6A40.gang = 5;
                    } else if (D_800D6A40.bike - 12 < 12) {
                        D_800D6A40.gang = 6;
                    }
                }
                D_8009F070 = 1;
            }
            D_8009E128 = 0;
        } else if (g_menu_input[0] & 0x40) {
            D_800A66B0++;
        } else if (g_menu_input[0] & 0x20) {
            D_800A66B0--;
        }
        if (g_menu_input[0] & 8) {
            D_8009EAE8[0] = 1;
            if (D_800A77C8.unk10) {
                D_8009F670[0] = RR_wrapI(D_8009F670[0] + 1, 0, 0x2C);
            } else {
                D_8009F670[0] = RR_wrapI(D_8009F670[0] + 1, 0, 0x27);
            }
        } else if (g_menu_input[0] & 0x10) {
            D_8009EAE8[0] = 1;
            if (D_800A77C8.unk10) {
                D_8009F670[0] = RR_wrapI(D_8009F670[0] - 1, 0, 0x2C);
            } else {
                D_8009F670[0] = RR_wrapI(D_8009F670[0] - 1, 0, 0x27);
            }
        }
        if (D_8009F670[0] > D_800A17F4 - 1) {
            D_8009F670[0] = 0;
        }
        D_8009E128 = 0;
    } else {
        dues = 0;
        gang = 0;
        pic = 0;
        switch (D_800D6A40.gang) {
        case 5:
        case 6:
        case 8:
            dues = 100;
            if (RR_bikeIsThrasher(D_800D6A40.bike)) {
                pic = 0x1C;
                gang = 1;
                sprintf(line1, "\"We've got your back");
                sprintf(line2, "if you join up.\"");
                sprintf(line3, "Join the Thrashers?");
            } else {
                pic = 0x1D;
                gang = 3;
                sprintf(line1, "\"You're either with us,");
                sprintf(line2, "or you're against us.");
                sprintf(line3, "Join the Rumblers?");
            }
            sprintf(line4, "Dues: $%d (You have $%d)", dues, D_800D6A40.money);
            sprintf(yes, "Join");
            sprintf(no, "Go Solo");
            break;
        case 1:
        case 2:
            if (RR_bikeIsThrasher(D_800D6A40.bike)) {
                pic = 0x1C;
                gang = 1;
                dues = 80;
                sprintf(line1, "\"Stay with us: The crew's");
                sprintf(line2, "got to stick together!\"");
                sprintf(line3, "Rejoin the Thrashers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, D_800D6A40.money);
                sprintf(yes, "Rejoin");
                sprintf(no, "Go Solo");
            } else {
                pic = 0x1D;
                gang = 3;
                dues = 120;
                sprintf(line1, "\"Who needs those punks when");
                sprintf(line2, "you can ride with us?\"");
                sprintf(line3, "Join the Rumblers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, D_800D6A40.money);
                sprintf(yes, "Switch");
                sprintf(no, "Go Solo");
            }
            break;
        case 3:
        case 4:
            if (RR_bikeIsRumbler(D_800D6A40.bike)) {
                pic = 0x1D;
                gang = 3;
                dues = 80;
                sprintf(line1, "\"You're welcome to keep");
                sprintf(line2, "riding with us.\"");
                sprintf(line3, "Rejoin the Rumblers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, D_800D6A40.money);
                sprintf(yes, "Rejoin");
                sprintf(no, "Go Solo");
            } else {
                pic = 0x1C;
                gang = 1;
                dues = 120;
                sprintf(line1, "\"Better ditch those fools");
                sprintf(line2, "and come over to our crew.\"");
                sprintf(line3, "Join the Thrashers?");
                sprintf(line4, "Dues: $%d (You have $%d)", dues, D_800D6A40.money);
                sprintf(yes, "Switch");
                sprintf(no, "Go Solo");
            }
            break;
        }
        RR_boxQueue(D_8009E110.x, D_8009E110.y, D_8009E118.x, D_8009E118.y, D_8009E1AC);
        RR_spriteDraw(g_ui_sprites, pic, D_8009E108.x * sx, D_8009E108.y * sy, 0.0f, 0, 0, sx, sy,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        RR_textDraw(line1, D_8009E120.x, D_8009E120.y, D_8009E208, 2, 0.9f);
        RR_textDraw(line2, D_8009E120.x, D_8009E120.y + 16.0f, D_8009E208, 2, 0.9f);
        RR_textDraw(line3, D_8009E120.x, D_8009E120.y + 32.0f, D_8009E208, 2, 1.0f);
        RR_textDraw(line4, D_8009E120.x, D_8009E120.y + 49.0f, D_8009E208, 2, 0.85f);
        if (g_menu_input[0] & 0x18) {
            D_8009E128 ^= 1;
        }
        if (D_8009E128 == 0) {
            if (D_800D6A40.money >= dues) {
                RR_colorCopy(color1, g_pulse_color);
                RR_colorCopy(color2, D_8009E208);
            } else {
                RR_colorCopy(color1, D_8009E1F4);
                RR_colorCopy(color2, D_8009E208);
                D_8009E128 = 1;
            }
        } else {
            RR_colorCopy(color1, D_8009E208);
            RR_colorCopy(color2, g_pulse_color);
        }
        RR_colorPulse(D_8009E13C, D_8009E14C);
        RR_textDraw("Join", 100.0f, 154.0f, color1, 3, 1.0f);
        RR_textDraw("Go Solo", 100.0f, 178.0f, color2, 3, 1.0f);
        RR_buttonHintsDraw(NULL, NULL, " CHOOSE");
        if (g_menu_input[0] & 2) {
        } else if (g_menu_input[0] & 5) {
            if (D_8009E128 == 0) {
                D_800D6A40.gang = gang;
                D_800D6A40.money -= dues;
                if (D_800D6A40.first_gang == 0) {
                    D_800D6A40.first_gang = gang;
                }
            } else {
                D_800D6A40.gang = RR_bikeIsThrasher(D_800D6A40.bike) ? 5 : 6;
            }
            D_8009F070 = 0;
            D_8009E128 = 0;
            for (i = 0; i < D_800A73F8[D_800D6A40.level]; i++) {
                if (!((0xF << (i * 4)) & D_800D6A40.wins[D_800D6A40.level])) {
                    unlocked = 0;
                }
            }
            if (unlocked) {
                D_800D6A40.level++;
                func_8005F420(D_800D6A40.level, 1);
                D_800A6680 = 0;
                if (D_800D6A40.bike < 12) {
                    type = D_800A6620[D_800D6A40.level][0];
                } else {
                    type = D_800A6620[D_800D6A40.level][1];
                }
                if (D_800D6A40.unk54[type] < 4) {
                    D_800D6A40.unk54[type]++;
                }
                D_800D6A40.unk24 = type;
                RR_stateRequest(0x37);
            } else {
                RR_stateRequest(0x2F);
            }
        }
    }
}

// State 45, the gang bike shop: the same first page as RR_bikeShopRender; then the gang turns the
// player down ("Win some races and maybe we'll let you join ...!"), and A or Start goes on.
void RR_gangShopRender(void) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    char cost[16];
    char money[24];
    char line1[40];
    char line2[40];
    char line3[40];
    char line4[40];
    s32 pic;
    s32 type;

    RR_spriteDraw(g_ui_sprites, 0x23, sx * 160.0f, sy * 120.0f, 0.0f, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0xC10, 0);
    RR_spriteDraw(g_ui_sprites, 0x26, sx * 227.5f, sy * 37.0f, D_8009ECB4, 0, 0, sx, sy, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x410, 0);
    if (D_8009F070 == 0) {
        RR_spriteDraw(g_ui_sprites, 0x25, sx * 195.0f, sy * 143.0f, D_8009ECB4, 0, 0, sx, sy, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x410, 0);
        if (D_800A66B0 < 0) {
            D_800A66B0 = D_800A66B8[D_800D6A40.level] - 1;
        } else if (D_800A66B0 >= D_800A66B8[D_800D6A40.level]) {
            D_800A66B0 = 0;
        }
        D_800D8510 = D_800A6854[D_800D6A40.level][D_800A66B0];
        D_8009F400[0] = D_8009F670[0];
        D_8009F660[0] = D_800D8510.bike;
        D_8009F5D8[0] = D_800D8510.bike;
        if (D_8009EAE8[0] == 0) {
            D_8009F670[0] = D_8009DE90[D_800D8510.bike];
        }
        D_800D13C8->unk5BC = NULL;
        if (D_800A1450 != NULL) {
            RR_instListFree(D_800A1450);
            D_800A1450 = NULL;
        }
        if (D_800A1454 != NULL) {
            RR_instListFree(D_800A1454);
            D_800A1454 = NULL;
        }
        func_800470F0(D_800D13C8, 0, D_8009F670[0], D_800D8510.bike);
        if (func_80046F68(D_800D1300, 0, D_800D8510.bike)) {
            func_80024EB8(1, &D_8009F060, D_8009F06C);
        }
        sprintf(cost, "$%ld", D_800D8510.price);
        sprintf(money, "$%ld", D_800D6A40.money);
        RR_textDrawEx("Cost", sx * 185.0f, sy * 70.0f, D_8009E208[0], D_8009E208[1], D_8009E208[2],
                      D_8009E208[3], 0, 0, 0, 255, 2, 1, 1, 1.0f);
        RR_textDraw(cost, 210.0f, 82.0f, D_8009E1EC, 3, 1.0f);
        RR_textDrawEx("You have", sx * 45.0f, sy * 156.0f, D_8009E208[0], D_8009E208[1],
                      D_8009E208[2], D_8009E208[3], 0, 0, 0, 255, 2, 1, 1, 1.0f);
        RR_textDraw(money, 50.0f, 176.0f, D_8009E1EC, 3, 1.0f);
        RR_bikeStatsDraw(40.0f, 56.0f);
        RR_buttonHintsDraw(NULL, " EXIT", " BUY");
        if (g_menu_input[0] & 2) {
            RR_stateRequest(g_state_links[g_state].alt);
            D_8009E128 = 0;
            D_8009EAE8[0] = 0;
        } else if (g_menu_input[0] & 5) {
            if (D_800D6A40.money >= D_800D8510.price) {
                D_800D6A40.money -= D_800D8510.price;
                D_800D6A40.bike = D_800D8510.bike;
                D_800D6A40.skin = D_8009F670[0];
                if (RR_bikeIsThrasher(D_800D6A40.bike)) {
                    D_800D6A40.gang = 5;
                } else if (RR_bikeIsRumbler(D_800D6A40.bike)) {
                    D_800D6A40.gang = 6;
                }
                D_8009F070 = 1;
            }
            D_8009E128 = 0;
        } else if (g_menu_input[0] & 0x40) {
            D_800A66B0++;
        } else if (g_menu_input[0] & 0x20) {
            D_800A66B0--;
        }
        if (g_menu_input[0] & 8) {
            D_8009EAE8[0] = 1;
            D_8009F670[0]++;
            if (D_800A77C8.unk10) {
                D_8009F670[0] = RR_wrapI(D_8009F670[0], 0, 0x2C);
            } else {
                D_8009F670[0] = RR_wrapI(D_8009F670[0], 0, 0x27);
            }
        } else if (g_menu_input[0] & 0x10) {
            D_8009EAE8[0] = 1;
            D_8009F670[0]--;
            if (D_800A77C8.unk10) {
                D_8009F670[0] = RR_wrapI(D_8009F670[0], 0, 0x2C);
            } else {
                D_8009F670[0] = RR_wrapI(D_8009F670[0], 0, 0x27);
            }
        }
        D_8009E128 = 0;
    } else {
        pic = 0;
        switch (D_800D6A40.gang) {
        case 5:
        case 6:
        case 8:
            if (RR_bikeIsThrasher(D_800D6A40.bike)) {
                pic = 0x1C;
                sprintf(line1, "Win some races and");
                sprintf(line2, "maybe we'll let you");
                sprintf(line3, "join the Thrashers!");
                sprintf(line4, (char *)D_80002384);
            } else {
                pic = 0x1D;
                sprintf(line1, "Win some races and");
                sprintf(line2, "maybe we'll let you");
                sprintf(line3, "join the Rumblers!");
                sprintf(line4, (char *)D_80002384);
            }
            break;
        }
        RR_boxQueue(D_8009E110.x, D_8009E110.y, D_8009E118.x, D_8009E118.y, D_8009E1AC);
        RR_spriteDraw(g_ui_sprites, pic, D_8009E108.x * sx, D_8009E108.y * sy, 0.0f, 0, 0, sx, sy,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x400, 0);
        RR_textDraw(line1, D_8009E120.x, D_8009E120.y, D_8009E208, 2, 1.0f);
        RR_textDraw(line2, D_8009E120.x, D_8009E120.y + 16.0f, D_8009E208, 2, 1.0f);
        RR_textDraw(line3, D_8009E120.x, D_8009E120.y + 32.0f, D_8009E208, 2, 1.0f);
        RR_textDraw(line4, D_8009E120.x, D_8009E120.y + 48.0f, D_8009E208, 2, 1.0f);
        RR_buttonHintsDraw(NULL, NULL, " CONTINUE");
        if (g_menu_input[0] & 2) {
        } else if (g_menu_input[0] & 5) {
            D_8009F070 = 0;
            D_8009E128 = 0;
            RR_stateAdvance();
            if (D_800D6A40.bike < 12) {
                type = D_800A6620[D_800D6A40.level][0];
            } else {
                type = D_800A6620[D_800D6A40.level][1];
            }
            if (D_800D6A40.unk54[type] < 4) {
                D_800D6A40.unk54[type]++;
            }
            D_800D6A40.unk24 = type;
        }
    }
}

// The pause menu's labels, used only from .data (its line tables, still asm).
const char D_80003988[] = "Quit";
const char D_80003990[] = "Resume";
const char D_80003998[] = "Quit Race?";
const char D_800039A4[] = "Adjust Camera";
const char D_800039B4[] = "Brightness:";
const char D_800039C0[] = "Music Volume:";

// The pause menu (D_8009F24C is the page): 0 = the main one, 1 = "Quit Race?", 2 = the options
// (music volume, resolution, brightness), 3 = adjusting the camera with the C buttons (Z resets it).
void RR_screenAdjustRender(void) {
    f32 x;
    f32 y;
    s32 i;
    f32 vx, vy;
    u8 rgba[4];
    u8 buf[24];

    func_80058D0C();
    RR_colorPulse(D_8009E13C, D_8009E14C);
    x = y = 0.0f;
    switch (D_8009F24C) {
    case 0:
        D_8009F248 = 0;
        if (g_menu_input[D_800A74A4] & 8) {
            D_8009E128--;
        } else if (g_menu_input[D_800A74A4] & 0x10) {
            D_8009E128++;
        }
        D_8009E128 = RR_wrapI(D_8009E128, 0, 2);
        for (i = 0; (D_8009F074 + i)->text != NULL; i++) {
            if ((D_8009F074 + i)->x > 0.0f) {
                x = (D_8009F074 + i)->x;
            } else {
                x -= (D_8009F074 + i)->x;
            }
            if ((D_8009F074 + i)->y > 0.0f) {
                y = (D_8009F074 + i)->y;
            } else {
                y -= (D_8009F074 + i)->y;
            }
            RR_colorCopy(rgba, i != D_8009E128 ? (D_8009F074 + i)->color : (D_8009F074 + i)->cursor_color);
            if ((D_8009F074 + i)->text[0]) {
                RR_textDraw((D_8009F074 + i)->text, x, y, rgba, (D_8009F074 + i)->font, (D_8009F074 + i)->scale);
            }
        }
        if ((g_menu_input[D_800A74A4] & 2) || (g_menu_input[D_800A74A4] & 1)) {
            D_800A74A0 = 1;
            D_8009E128 = 0;
            func_80058D2C();
        } else if (g_menu_input[D_800A74A4] & 4) {
            if (D_8009E128 == 0) {
                D_800A74A0 = 1;
                D_8009E128 = 0;
                func_80058D2C();
            } else if (D_8009E128 == 1) {
                if (g_state == 0x17 || g_state == 0x18) {
                    D_8009F24C = 1;
                    D_8009E128 = 2;
                } else {
                    D_8009F24C = 0;
                    D_8009E128 = 0;
                    D_8009CCB4 = 5;
                    D_8009CC4C = 5;
                    D_800A7490 = 1;
                    func_80058D2C();
                }
            } else if (D_8009E128 == 2) {
                D_8009F24C = 2;
                D_8009E128 = 0;
            }
        }
        break;
    case 1:
        D_8009F248 = 0;
        if (g_menu_input[D_800A74A4] & 8) {
            D_8009E128--;
        } else if (g_menu_input[D_800A74A4] & 0x10) {
            D_8009E128++;
        }
        D_8009E128 = RR_wrapI(D_8009E128, 1, 2);
        for (i = 0; (D_8009F104 + i)->text != NULL; i++) {
            if ((D_8009F104 + i)->x > 0.0f) {
                x = (D_8009F104 + i)->x;
            } else {
                x -= (D_8009F104 + i)->x;
            }
            if ((D_8009F104 + i)->y > 0.0f) {
                y = (D_8009F104 + i)->y;
            } else {
                y -= (D_8009F104 + i)->y;
            }
            RR_colorCopy(rgba, i != D_8009E128 ? (D_8009F104 + i)->color : (D_8009F104 + i)->cursor_color);
            if ((D_8009F104 + i)->text[0]) {
                RR_textDraw((D_8009F104 + i)->text, x, y, rgba, (D_8009F104 + i)->font, (D_8009F104 + i)->scale);
            }
        }
        if (g_menu_input[D_800A74A4] & 2) {
            D_8009F24C = 0;
            D_8009E128 = 0;
        } else if (g_menu_input[D_800A74A4] & 1) {
            D_800A74A0 = 1;
            D_8009F24C = 0;
            D_8009E128 = 0;
            func_80058D2C();
        } else if (g_menu_input[D_800A74A4] & 4) {
            if (D_8009E128 == 1) {
                D_8009F24C = 0;
                D_8009E128 = 0;
                D_8009CCB4 = 5;
                D_8009CC4C = 5;
                D_800A7490 = 1;
                func_80058D2C();
            } else {
                D_8009F24C = 0;
                D_8009E128 = 0;
            }
        }
        break;
    case 2:
        if (g_menu_input[D_800A74A4] & 8) {
            D_8009E128--;
        } else if (g_menu_input[D_800A74A4] & 0x10) {
            D_8009E128++;
        }
        D_8009E128 = RR_wrapI(D_8009E128, 0, 3);
        if (g_menu_input[D_800A74A4] & 0x20) {
            switch (D_8009E128) {
            case 0:
                D_800D5C6C--;
                break;
            case 1:
                if (!g_low_memory && D_800A4F24 == 0 && D_8009CD6C == 0) {
                    D_8009CC54--;
                }
                break;
            case 2:
                D_8009CC58 -= 2;
                break;
            }
            D_800D5C6C = RR_wrapI(D_800D5C6C, 0, 10);
            D_8009CC54 = RR_wrapI(D_8009CC54, 0, 3);
            D_8009CC58 = RR_wrapI(D_8009CC58, 1, 21);
        } else if (g_menu_input[D_800A74A4] & 0x40) {
            switch (D_8009E128) {
            case 0:
                D_800D5C6C++;
                break;
            case 1:
                if (!g_low_memory && D_800A4F24 == 0 && D_8009CD6C == 0) {
                    D_8009CC54++;
                }
                break;
            case 2:
                D_8009CC58 += 2;
                break;
            }
            D_800D5C6C = RR_wrapI(D_800D5C6C, 0, 10);
            D_8009CC54 = RR_wrapI(D_8009CC54, 0, 3);
            D_8009CC58 = RR_wrapI(D_8009CC58, 1, 21);
        }
        D_8009F248 = D_8009E128 == 3;
        for (i = 0; D_8009F194[i].text != NULL; i++) {
            MenuLine *o = &D_8009F194[i];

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
                sprintf(buf, "%d", D_800D5C6C);
                break;
            case 1:
                switch (D_8009CC54) {
                case 0:
                default:
                    sprintf(buf, "Normal Res");
                    break;
                case 1:
                    sprintf(buf, "Wide Res");
                    break;
                case 2:
                    sprintf(buf, "Letterbox Res");
                    break;
                case 3:
                    sprintf(buf, "High Res");
                    break;
                }
                break;
            case 2:
                sprintf(buf, "%d", D_8009CC58);
                break;
            }
            RR_colorCopy(rgba, i != D_8009E128 ? o->color : o->cursor_color);
            if ((D_8009F194 + i)->text[0]) {
                RR_textDraw((D_8009F194 + i)->text, x, y, rgba, (D_8009F194 + i)->font, (D_8009F194 + i)->scale);
            }
            if (buf[0]) {
                vx = o->value_x > 0.0f ? o->value_x : x - o->value_x;
                vy = o->value_y > 0.0f ? o->value_y : y - o->value_y;
                RR_textDraw(buf, vx, vy, rgba, o->font, o->scale);
            }
        }
        if (g_menu_input[D_800A74A4] & 2) {
            D_8009F248 = 0;
            D_8009F24C = 0;
            D_8009E128 = 0;
        } else if (g_menu_input[D_800A74A4] & 1) {
            D_800A74A0 = 1;
            D_8009F248 = 0;
            D_8009F24C = 0;
            D_8009E128 = 0;
            func_80058D2C();
        } else if (g_menu_input[D_800A74A4] & 4) {
            if (D_8009E128 == 3) {
                D_8009F24C = 3;
                D_8009E128 = 0;
            }
        }
        break;
    case 3:
        RR_textDraw("Adjust: C-Buttons Back: A-Button", 100.0f, 150.0f, g_pulse_color, 2, 0.82f);
        RR_textDraw("Restore Default: Z-Button", 120.0f, 190.0f, g_pulse_color, 2, 0.82f);
        D_8009F248 = 1;
        if ((g_menu_input[D_800A74A4] & 2) || (g_menu_input[D_800A74A4] & 4)) {
            D_8009F24C = 2;
            D_8009E128 = 0;
            D_8009F248 = 0;
        } else if (g_menu_input[D_800A74A4] & 1) {
            D_800A74A0 = 1;
            D_8009F248 = 0;
            D_8009F24C = 0;
            D_8009E128 = 0;
        }
        if (g_menu_input[D_800A74A4] & 0x100) {
            RR_cameraResetZoom(D_800A74A4);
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
    RR_textDraw("No Controller", 60.0f, 80.0f, D_8009E1F8, 3, 1.0f);
    RR_textDraw("Please Power Off and Attach Controller", 60.0f, 120.0f, D_8009E1F8, 3, 0.65f);
}

// Reads the menu input, then draws the screen of the current state (the menu backdrop for
// states without one). State 1 is the boot intro, or "No Controller".
void RR_frontendRender(void) {
    RR_menuInputUpdate();
    switch (g_state) {
    case 1:
        if (!(g_cont_pattern & 1)) {
            RR_noControllerRender();
            func_8000B8BC();
        } else {
            RR_musicPlay();
            if (g_intro_skip == 0) {
                RR_introRender();
                return;
            }
            RR_musicStop();
            func_8001F9F4();
        }
        g_frame_count = 21;
        break;
    case 8:
    case 17:
        func_80022584();
        break;
    case 27:
        func_800226C8();
        break;
    case 22:
        func_80022780();
        break;
    case 21:
    case 26:
    case 31:
        func_800228C4();
        break;
    case 32:
        RR_optionsMenuRender();
        break;
    case 33:
        RR_raceSetupRender();
        break;
    case 34:
        RR_gameSelectRender();
        break;
    case 35:
        RR_multiSetupRender();
        break;
    case 44:
        RR_nameEntryRender();
        break;
    case 45:
        RR_gangShopRender();
        break;
    case 46:
        RR_bikeShopRender();
        break;
    case 47:
        RR_levelMenuRender();
        break;
    case 48:
        RR_repairBillRender();
        break;
    case 49:
        RR_wreckedCardRender();
        break;
    case 50:
        RR_bustedFineRender();
        break;
    case 51:
        RR_bustedCardRender();
        break;
    case 52:
        func_80022B4C();
        break;
    case 53:
        func_80022A08();
        break;
    case 54:
        RR_gameOverRender();
        break;
    case 55:
        RR_levelWelcomeRender();
        break;
    case 56:
        RR_codeRewardRender();
        break;
    default:
        RR_menuBackdropDraw();
        break;
    }
}

// The button hints along the bottom of the menu screens: up to three "<glyph> <text>" pairs
// ("+", "B" and "A" glyphs in their own colours), centred as a group. NULL skips a pair.
void RR_buttonHintsDraw(char *a, char *b, char *c) {
    f32 sx = g_screen_width / 320.0f;
    f32 sy = g_screen_height / 240.0f;
    f32 wa, wb, wc, x;

    if (a) {
        wa = (strlen(a) + 2) * 5.0f + 6.0f;
    } else {
        wa = 0.0f;
    }
    if (b) {
        wb = (strlen(b) + 2) * 5.0f + 6.0f;
    } else {
        wb = 0.0f;
    }
    if (c) {
        wc = (strlen(c) + 2) * 5.0f + 6.0f;
    } else {
        wc = 0.0f;
    }
    x = (88.0f - wa - wb - wc) * 0.5f;
    x += 211.0f;
    if (a) {
        RR_textDrawEx("+", x * sx, sy * 206.0f, D_8009E15C[0] * 255.0f, D_8009E15C[1] * 255.0f,
                      D_8009E15C[2] * 255.0f, D_8009E15C[3] * 255.0f, 0, 0, 0, 0, 2, 0, 1, 1.0f);
        RR_textDraw(a, x + 6.0f, 207.0f, D_8009E200, 2, 0.82f);
    }
    x += wa;
    if (b) {
        RR_textDrawEx("B", x * sx, sy * 206.0f, D_8009E16C[0] * 255.0f, D_8009E16C[1] * 255.0f,
                      D_8009E16C[2] * 255.0f, D_8009E16C[3] * 255.0f, 0, 0, 0, 0, 2, 0, 1, 1.0f);
        RR_textDraw(b, x + 6.0f, 207.0f, D_8009E200, 2, 0.82f);
    }
    x += wb;
    if (c) {
        RR_textDrawEx((char *)D_800025F8, x * sx, sy * 206.0f, D_8009E17C[0] * 255.0f,
                      D_8009E17C[1] * 255.0f, D_8009E17C[2] * 255.0f, D_8009E17C[3] * 255.0f, 0, 0,
                      0, 0, 2, 0, 1, 1.0f);
        RR_textDraw(c, x + 6.0f, 207.0f, D_8009E200, 2, 0.82f);
    }
}

// Queues a filled box; RR_boxQueueFlush draws the queue.
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba) {
    BoxCmd *b = g_box_queue_top;

    b->x = x;
    b->y = y;
    b->w = w;
    b->h = h;
    b->rgba[0] = rgba[0];
    b->rgba[1] = rgba[1];
    b->rgba[2] = rgba[2];
    b->rgba[3] = rgba[3];
    g_box_queue_top = b + 1;
}

// Draws the queued boxes, last queued first, and empties the queue.
void RR_boxQueueFlush(void) {
    for (g_box_queue_top--; g_box_queue_top >= g_box_queue; g_box_queue_top--) {
        RR_rectFill(g_box_queue_top->x, g_box_queue_top->y, g_box_queue_top->w,
                    g_box_queue_top->h, g_box_queue_top->rgba);
    }
    g_box_queue_top = g_box_queue;
}

// Draws a filled rectangle: sets the 2D render state and the primitive colour, then an
// untextured, scissored texture rectangle (clamped to 0 on the left and top).
void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba) {
    D_800B1A20 = 0;
    D_8009DB2C = 0;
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

// Moves D_8009E210 towards 0 by a clamped fraction of itself; snaps to 0 below 0.001.
void func_8002FF54(void) {
    D_8009E210 -= RR_clampF(D_8009E210 * D_8009E214, D_8009E21C, D_8009E220);
    if (D_8009E210 < 0.001f) {
        D_8009E210 = 0.0f;
    }
}

void func_8002FFC0(void) {
    D_8009E210 = 1.0f;
}

// Draws a string of button codes as glyph sprites, 18 apart: A B Z L R S (Start), ^ < > v
// (D-pad), u l d r (C buttons); '&' and '|' draw the words "and" / "or". Stops at any other
// character.
void RR_buttonGlyphsDraw(u8 *str, f32 x, f32 y) {
    s32 i;
    s32 id;

    x += 8.0f;
    y += 8.0f;
    for (i = 0; str[i] != 0; i++) {
        switch (str[i]) {
        case 'A':
            id = 0xCA;
            break;
        case 'B':
            id = 0xCB;
            break;
        case 'Z':
            id = 0xCE;
            break;
        case 'L':
            id = 0xCC;
            break;
        case 'R':
            id = 0xCD;
            break;
        case 'S':
            id = 0xCF;
            break;
        case '^':
            id = 0xD1;
            break;
        case '<':
            id = 0xD2;
            break;
        case '>':
            id = 0xD3;
            break;
        case 'v':
            id = 0xD0;
            break;
        case 'u':
            id = 0xD5;
            break;
        case 'l':
            id = 0xD6;
            break;
        case 'd':
            id = 0xD7;
            break;
        case 'r':
            id = 0xD4;
            break;
        case '&':
            RR_textDraw("and", x - 8.0f, y - 6.0f, D_8009E208, 2, 0.82f);
            x += 2.0f;
            id = 0;
            break;
        case '|':
            RR_textDraw("or", x - 8.0f, y - 6.0f, D_8009E208, 2, 0.82f);
            x -= 2.0f;
            id = 0;
            break;
        default:
            return;
        }
        if (id) {
            RR_spriteDraw(g_ui_sprites, id, x, y, 0.0f, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                          1.0f, 1.0f, 1.0f, 0x400, 0);
        }
        x += 18.0f;
    }
}
