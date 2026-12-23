// Code reward, options and bike screens (0x80022C90 - 0x800256C0), the third piece of the original
// front-end file: the "Try this code" screen, the options with the credits, then the bike preview
// (picture or turning 3D model), the model line-ups and the stats panel. Split off from frontend_b.c
// because the credits' text, used only from .data (still asm), sits between the two pieces' rodata.
// The original file goes on past 0x800256C0 (asm).
#include "common.h"
#include "bike.h"
#include "model.h"
#include "race.h"
#include "racer.h"
#include "sprite.h"
#include "state.h"

// A line of the scrolling credits (D_8009E2C8; text NULL ends the table).
typedef struct {
    char *text;             // left column
    char *text2;            // right column
    u16 font;
    u8 big;                 // left column at full size
    s8 gap;                 // extra space below, in 1/127 of a line
} CreditLine;

// A line of the options settings page (D_8009E954; text NULL ends the table). Positions
// that aren't above 0 are distances from the line before, or from the text.
typedef struct {
    char *text;
    f32 x;
    f32 y;
    f32 value_x;
    f32 value_y;
    u8 *color;
    u8 *cursor_color;       // while the cursor is on it
    f32 scale;
    u16 font;
} OptionLine;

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
void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void func_8000F9E8(Node *m, s32 b);
extern s32 g_screen_width;
extern s32 g_screen_height;
extern SpriteBank *g_ui_sprites;
extern u16 D_8009E224;
extern u16 D_8009EB36;
extern u16 D_8009EB28;
extern f32 D_8009EB2C;
extern f32 D_8009EB30;
extern f32 D_800A4EF8;
extern f32 D_800A4EFC;
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void func_80047A9C(void);
void RR_trackMapBuild(void);
void RR_vec3Zero(Vec3f *v);
f32 RR_angleDiff(f32 a, f32 b);
void RR_trackMapDraw(Vec3f *v, Vec4f *q);

extern u8 D_8009E208[4];
extern f32 g_legal_bg_color[4];
extern s8 g_stick_y[4];
extern s32 g_menu_input[4];
extern f32 g_pulse_color_f[4];
extern u8 g_pulse_color[4];
extern u16 g_low_memory;
extern u8 D_800A7758[][8];
extern u8 g_welcome_colors[24][3];
extern u8 g_welcome_color[4];
extern f32 g_welcome_speed[24][2];
extern f32 g_welcome_angle[24][2];
extern f32 g_welcome_radius;
extern f32 g_welcome_spin;
extern f32 g_welcome_alpha;
extern Vec2f g_welcome_pos[24];
extern f32 D_8009E13C[4];
extern f32 D_8009E14C[4];
extern Racer D_800D8570[];
extern s32 D_800A6574;
extern s32 D_800A6680;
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
extern OptionLine D_8009E954[];
extern char *D_8009EA50[]; // what each control does
extern u8 *D_8009EA88[];   // and its buttons
extern char D_800016FC[];  // " CONTINUE" (frontend_b.c)

void RR_textDraw(char *str, f32 x, f32 y, u8 *rgba, s16 mode, f32 scale);
void RR_textDrawEx(char *str, f32 x, f32 y, u8 r, u8 g, u8 b, u8 a, u8 r2, u8 g2, u8 b2, u8 a2,
                   s16 mode, u16 unk_56, u16 unk_57, f32 scale);
void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_colorCopy(u8 *dst, u8 *src);
void RR_colorPulse(f32 *a, f32 *b);
void RR_buttonGlyphsDraw(u8 *str, f32 x, f32 y);
void RR_buttonHintsDraw(char *a, char *b, char *c);
void RR_stateRequest(s32 state);
f32 RR_randF(f32 max);
f32 RR_clampF(f32 x, f32 min, f32 max);
f32 RR_vec2Length(Vec2f *v);
s32 RR_wrapI(s32 x, s32 lo, s32 hi);
s32 RR_strCopy(char *dst, char *src);
s32 sprintf(char *buf, const char *fmt, ...);
void func_8007DB5C(void *src, void *dst);
void func_8005F420(s32 id, u16 below); // sets unlock flag id (D_800A5334); below: and all under it
void func_8007D970(void);
void func_80024B9C(void);

// The credits' first line, used only from .data (still asm). Defined here so this file's rodata
// starts 8-aligned; the rest of the credits' text comes before it (asm).
const char D_80002388[] = "    The Road Rash 64 Team";

// The reward for finishing a level: "Congratulations!" circling over the turning bikes, then a
// cheat code to try (which one depends on D_800D6A40.unk20), then the scrolling credits.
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
        RR_buttonHintsDraw(0, 0, D_800016FC);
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
        if (D_800D6A40.unk20 == 1 || D_800D6A40.unk20 == 2) {
            func_8007DB5C(D_800A7758[6], tmp);
            RR_strCopy(msg, "Unlock insanely fast bikes.");
            func_8005F420(4, 1);
            func_8005F420(6, 0);
        } else if (D_800D6A40.unk20 == 3 || D_800D6A40.unk20 == 4) {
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
        RR_buttonHintsDraw(0, 0, D_800016FC);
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
            RR_buttonHintsDraw(0, 0, D_800016FC);
        }
        if (((g_menu_input[0] & 4) && y <= -16.0f) || (g_menu_input[0] & 1)) {
            D_8009E94C = 0;
            D_8009E950 = 240.0f;
            RR_stateRequest(1);
        }
        break;
    }
}

// Strings the ROM has between the two screens' constants: the options pages' text and the buttons
// for it, used only from .data (still asm; D_800025F8 also from frontend_e.c).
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
            OptionLine *o = &D_8009E954[i];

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
            RR_buttonHintsDraw(0, 0, D_800016FC);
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

// One bike model's size in the line-up.
typedef struct {
    f32 radius;
    f32 unk_4;
    f32 height;
    u8 pad[0x80];
} BikeInfo;

extern BikeInfo D_8009F6B4[];
extern f32 D_8009EB24;
void func_8000FF64(Node *m, s32 b);

// Split-screen line-up of n bikes, each with a second model beside it (n = -1: one 2:1 view).
// The bikes come from D_800A1450 and their partners from D_800A1454; each pair turns with
// g_frame_count, the partner circling the bike at the bike's own radius and height.
void func_80024EB8(s32 n, s32 unused, f32 dist) {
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

extern char *D_8009DEB0[];
extern u8 D_8009E1F8[4];
extern f32 D_8009E18C[4];
extern s8 D_8009DE30[][3];

// Strings the ROM has between func_80024EB8's constants and RR_bikeStatsDraw's: menu text used only from .data
// (still asm). Defined here so this file's rodata stays in one piece.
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
