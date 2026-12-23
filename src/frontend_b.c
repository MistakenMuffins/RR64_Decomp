// Intro and menu screens (0x80021B0C - 0x80022C90), the second half of frontend.c: the boot
// intro, the menu backdrop, the "Welcome to Level" screen and the per-state backdrops. The
// original file goes on past 0x80022C90 (bigger menu screens, still asm).
#include "common.h"

typedef struct SpriteBank SpriteBank;

extern s32 g_screen_width;
extern s32 g_screen_height;
extern u32 g_frame_count;
extern u16 g_controller_buttons[4];
extern u16 g_intro_skip;
extern SpriteBank *g_ui_sprites;
extern f32 g_legal_bg_color[4];
extern char *g_legal_text[];
extern u8 g_intro_text_color[4];
extern u16 g_low_memory;
extern s32 g_title_frames;

void RR_pakStateReset(void);
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void RR_rectFill(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_textDraw(char *str, f32 x, f32 y, u8 *rgba, s32 mode, f32 scale);
void RR_stateAdvance(void);
void RR_stateRequest(s32 state);
void RR_colorPulse(f32 *a, f32 *b);
f32 RR_randF(f32 max);
f32 RR_clampF(f32 x, f32 min, f32 max);
f32 RR_vec2Length(Vec2f *v);
s32 sprintf(char *buf, const char *fmt, ...);
void func_8007DB5C(void *src, void *dst);
void RR_buttonGlyphsDraw(u8 *str, f32 x, f32 y);
void RR_buttonHintsDraw(char *a, char *b, char *c);
void RR_textDrawEx(char *str, f32 x, f32 y, u8 r, u8 g, u8 b, u8 a, u8 r2, u8 g2, u8 b2, u8 a2,
                   s32 mode, s32 unk_56, s32 unk_57, f32 scale);

typedef struct {
    u8 pad[0x3C];
    s32 level;
} Unk800D6A40;

extern u32 g_state_frames;
extern u16 g_menu_buttons[4];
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
extern Unk800D6A40 D_800D6A40;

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
