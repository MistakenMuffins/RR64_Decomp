#include "rr64/game/intro.hpp"
#include "rr64/port/port.hpp"

#include <algorithm>

#include "rr64/game/buttons.hpp"
#include "rr64/game/fade.hpp"
#include "rr64/game/pending.hpp"
#include "rr64/game/state_machine.hpp"

namespace rr64 {

namespace {

// Pages of the intro, by global frame number (30 fps).
constexpr u32 INTRO_SKIP_WINDOW_END = 20;     // Start skips the intro before this frame
constexpr u32 INTRO_LOGO_1_END = 200;         // sprite 0xA
constexpr u32 INTRO_LOGO_2_END = 300;         // sprite 0xB
constexpr u32 INTRO_LOGO_3_END = 400;         // sprite 0xC
constexpr u32 INTRO_LEGAL_END = 500;         // legal text
constexpr u32 INTRO_PAK_NOTICE_END = 600;     // Expansion Pak notice, then the title
constexpr s32 INTRO_TITLE_FRAMES = 300;      // title page time before the attract demo


constexpr u16 SPRITE_LOGO_1 = 0xA;
constexpr u16 SPRITE_LOGO_2 = 0xB;
constexpr u16 SPRITE_LOGO_3 = 0xC;
constexpr u16 SPRITE_TITLE = 9;
constexpr u16 INTRO_LOGO_FLAGS = 0x400;
constexpr u16 INTRO_TITLE_FLAGS = 0xC10;

// OpenRoad64 addition: how dark a page should be on `frame`, so it fades in
// from black over its first frames and out to black over its last ones.
// `end` 0 = the page has no end (no fade out).
f32 pageFade(u32 frame, u32 start, u32 end) {
    const u32 fade_frames = static_cast<u32>(fade::FADE_FRAMES);
    const f32 steps = static_cast<f32>(fade_frames);
    f32 amount = 0.0f;

    const u32 frames_in = frame - start;
    if (frames_in < fade_frames) {
        amount = 1.0f - static_cast<f32>(frames_in) / steps;
    }
    if (end != 0) {
        const u32 frames_left = end - frame;  // >= 1
        if (frames_left <= fade_frames) {
            amount = std::max(amount, 1.0f - static_cast<f32>(frames_left - 1) / steps);
        }
    }
    return amount;
}

// Full-screen sprite centred on the 320x240 layout.
void draw_fullscreen(u16 id, u16 flags, f32 sx, f32 sy) {
    SpriteArgs args;
    args.sx = sx;
    args.sy = sy;
    args.flags = flags;
    sprite_draw(g_ui_sprites, id, sx * 160.0f, sy * 120.0f, args);
}

constexpr s16 INTRO_TEXT_MODE = 3;
constexpr f32 INTRO_TEXT_SCALE = 0.6f;

} // namespace

// orig: 0x800488C4 state_advance
void state_advance() {
    state_request(g_state_links[g_state].next);
}

// orig: 0x80021B0C intro_render
void intro_render() {
    // Layout is designed for 320x240 and scaled to the real framebuffer.
    const f32 sx = static_cast<f32>(g_screen_width) / 320.0f;
    const f32 sy = static_cast<f32>(g_screen_height) / 240.0f;
    port::introPageSkip();  // OpenRoad64: A / Start / left click moves through the pages
    const u32 frame = g_frame_count;

    if (frame < INTRO_SKIP_WINDOW_END) {
        if (g_controller_buttons[0] & CONTROLLER_BUTTON_START) {
            func_8001F9BC();
            g_intro_skip = 1;
        }
        return;
    }

    if (frame < INTRO_LOGO_1_END) {
        screenFade(pageFade(frame, INTRO_SKIP_WINDOW_END, INTRO_LOGO_1_END));
        draw_fullscreen(SPRITE_LOGO_1, INTRO_LOGO_FLAGS, sx, sy);
        return;
    }
    if (frame < INTRO_LOGO_2_END) {
        screenFade(pageFade(frame, INTRO_LOGO_1_END, INTRO_LOGO_2_END));
        draw_fullscreen(SPRITE_LOGO_2, INTRO_LOGO_FLAGS, sx, sy);
        return;
    }
    if (frame < INTRO_LOGO_3_END) {
        screenFade(pageFade(frame, INTRO_LOGO_2_END, INTRO_LOGO_3_END));
        draw_fullscreen(SPRITE_LOGO_3, INTRO_LOGO_FLAGS, sx, sy);
        return;
    }

    if (frame < INTRO_LEGAL_END) {
        screenFade(pageFade(frame, INTRO_LOGO_3_END, INTRO_LEGAL_END));
        rect_fill(0.0f, 0.0f, sx * 320.0f, sy * 240.0f, INTRO_LEGAL_BG_COLOR);
        f32 y = 30.0f;
        for (u32 i = 0; g_legal_text[i] != 0; ++i) {
            text_draw(g_legal_text[i], 40.0f, y, INTRO_TEXT_COLOR, INTRO_TEXT_MODE, INTRO_TEXT_SCALE);
            y += 12.0f;
        }
        return;
    }

    if (frame < INTRO_PAK_NOTICE_END) {
        screenFade(pageFade(frame, INTRO_LEGAL_END, INTRO_PAK_NOTICE_END));
        if (g_low_memory) {
            text_draw(STR_PAK_SUPPORTED, 40.0f, 100.0f, INTRO_TEXT_COLOR, INTRO_TEXT_MODE, INTRO_TEXT_SCALE);
            text_draw(STR_PAK_NOT_DETECTED, 40.0f, 120.0f, INTRO_TEXT_COLOR, INTRO_TEXT_MODE, INTRO_TEXT_SCALE);
        } else {
            text_draw(STR_PAK_ENHANCED, 40.0f, 100.0f, INTRO_TEXT_COLOR, INTRO_TEXT_MODE, INTRO_TEXT_SCALE);
        }
        return;
    }

    screenFade(pageFade(frame, INTRO_PAK_NOTICE_END, 0));
    draw_fullscreen(SPRITE_TITLE, INTRO_TITLE_FLAGS, sx, sy);
    if (g_title_frames > INTRO_TITLE_FRAMES) {
        state_advance();
    }
    g_title_frames += 1;
}

} // namespace rr64
