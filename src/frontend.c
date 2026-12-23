// Front-end helpers (0x80021500 - 0x80021B0C): a pulsing colour and the menu input.
// RR_menuInputUpdate turns each controller's buttons (g_menu_buttons, with the stick folded
// into the d-pad bits by RR_menuStickToDpad) into menu events in g_menu_input, repeating
// every 0.3 s while held. The rest of this file (the intro and menu screens) is in
// frontend_b.c, split off so the rodata lines up: the legal text strings, used only from
// .data, sit between the two halves' constants.
#include "common.h"

extern f32 g_clock;
extern u32 g_state_frames;
extern s8 g_stick_x[4];
extern s8 g_stick_y[4];
extern u16 g_menu_buttons[4];
extern f32 g_pulse_color_f[4];
extern u8 g_pulse_color[4];
extern s32 g_menu_input[4];
extern f32 g_stick_repeat_time[4];
extern f32 g_menu_repeat_time[4];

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
