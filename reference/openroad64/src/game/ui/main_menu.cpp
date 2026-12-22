#include "rr64/game/main_menu.hpp"

#include <cmath>

#include "rr64/game/draw.hpp"
#include "rr64/game/text.hpp"
#include "rr64/port/port.hpp"

namespace rr64 {

namespace {

// Rows, top to bottom. THRASH..OPTIONS are painted in the art; the last two
// are added by RoadRash64Recompiled.
constexpr const char* MAIN_MENU_ROWS[] = {
    "THRASH", "MULTIPLAYER", "BIG GAME", "OPTIONS", "ONLINE", "BIG GAME CO-OP",
};
constexpr s32 MAIN_MENU_ROW_COUNT = 6;

// Layout in 320x240 screen pixels: one box over all rows, centred on the
// screen, wide enough to cover the painted words (x 124..232, each 20 high,
// 24 apart starting at y 91). Rows are centred in it.
constexpr f32 MAIN_MENU_SCREEN_CENTER_X = 160.0f;
constexpr f32 MAIN_MENU_BOX_W = 150.0f;
constexpr f32 MAIN_MENU_BOX_X = MAIN_MENU_SCREEN_CENTER_X - MAIN_MENU_BOX_W * 0.5f;
constexpr f32 MAIN_MENU_BOX_Y = 88.0f;
constexpr f32 MAIN_MENU_ROW_H = 24.0f;
constexpr f32 MAIN_MENU_BOX_PAD = 2.0f;      // above the first row and below the last
constexpr f32 MAIN_MENU_TEXT_SCALE = 0.8f;   // of the large font (20 high)
constexpr f32 MAIN_MENU_FONT_HEIGHT = 20.0f;

constexpr bool MAIN_MENU_SHOW_BOX = false;  // the pack erases the painted words, so no box is needed
constexpr u8 MAIN_MENU_BOX_COLOR[4] = {28, 20, 12, 235};
constexpr u8 MAIN_MENU_TEXT_COLOR[4] = {235, 225, 200, 255};
constexpr u8 MAIN_MENU_TEXT_SELECTED[4] = {255, 214, 90, 255};

constexpr s16 FONT_LARGE_ID = 3;

constexpr f32 SCREEN_W = 320.0f;
constexpr f32 SCREEN_H = 240.0f;
constexpr f32 MAIN_MENU_HOVER_MARGIN = 6.0f;  // hover area beyond each word's ends

// Mouse hover: picks the row under the pointer, only when the pointer moves,
// so the controller and keyboard keep working as before.
void hover_select(f32 center_x, f32 sx) {
    static f32 last_x = -1.0f;
    static f32 last_y = -1.0f;
    f32 nx = 0.0f;
    f32 ny = 0.0f;
    if (!port::mousePosition(nx, ny) || (nx == last_x && ny == last_y)) {
        return;
    }
    last_x = nx;
    last_y = ny;
    const f32 mx = nx * SCREEN_W;
    const f32 my = ny * SCREEN_H;
    for (s32 row = 0; row < MAIN_MENU_ROW_COUNT; ++row) {
        const f32 top = MAIN_MENU_BOX_Y + MAIN_MENU_BOX_PAD + MAIN_MENU_ROW_H * static_cast<f32>(row);
        const f32 half_w = textWidth(MAIN_MENU_ROWS[row], FONT_LARGE_ID, MAIN_MENU_TEXT_SCALE) / sx * 0.5f +
                           MAIN_MENU_HOVER_MARGIN;
        if (my >= top && my < top + MAIN_MENU_ROW_H && mx >= center_x - half_w && mx <= center_x + half_w) {
            g_main_menu_row = row;
            return;
        }
    }
}

void write_string(u32 dest, const char* s) {
    for (u32 i = 0;; ++i) {
        mem::at<u8>(dest + i) = static_cast<u8>(s[i]);
        if (s[i] == 0) {
            break;
        }
    }
}

}  // namespace

void mainMenuLabels(u32 scratch) {
    const f32 sx = g_ui_scale_x;
    const f32 sy = g_ui_scale_y;
    f32 pulse = g_main_menu_pulse;
    pulse = std::isfinite(pulse) ? (pulse < 0.0f ? 0.0f : (pulse > 1.0f ? 1.0f : pulse)) : 1.0f;

    const f32 box_h = MAIN_MENU_ROW_H * MAIN_MENU_ROW_COUNT + MAIN_MENU_BOX_PAD * 2.0f;
    if (MAIN_MENU_SHOW_BOX) {
        textPanel(MAIN_MENU_BOX_X * sx, MAIN_MENU_BOX_Y * sy, MAIN_MENU_BOX_W * sx, box_h * sy,
              MAIN_MENU_BOX_COLOR[0], MAIN_MENU_BOX_COLOR[1], MAIN_MENU_BOX_COLOR[2], MAIN_MENU_BOX_COLOR[3]);
    }

    hover_select(MAIN_MENU_BOX_X + MAIN_MENU_BOX_W * 0.5f, sx);

    const f32 center_x = (MAIN_MENU_BOX_X + MAIN_MENU_BOX_W * 0.5f) * sx;
    const f32 text_y_offset = (MAIN_MENU_ROW_H - MAIN_MENU_FONT_HEIGHT * MAIN_MENU_TEXT_SCALE) * 0.5f;

    for (s32 row = 0; row < MAIN_MENU_ROW_COUNT; ++row) {
        const bool selected = g_main_menu_row == row;
        const f32 y = MAIN_MENU_BOX_Y + MAIN_MENU_BOX_PAD + MAIN_MENU_ROW_H * static_cast<f32>(row) + text_y_offset;

        TextStyle style;
        const u8* color = selected ? MAIN_MENU_TEXT_SELECTED : MAIN_MENU_TEXT_COLOR;
        const f32 k = selected ? 0.75f + 0.25f * pulse : 1.0f;  // the game's selection pulse
        for (s32 i = 0; i < 3; ++i) {
            style.color[i] = static_cast<u8>(static_cast<f32>(color[i]) * k);
        }
        style.color[3] = color[3];
        style.mode = FONT_LARGE_ID;
        style.unk_56 = 0;  // no text box
        style.unk_57 = 1;  // the game's drop shadow, so it reads on the bright art
        style.scale = MAIN_MENU_TEXT_SCALE;

        const char* text = MAIN_MENU_ROWS[row];
        write_string(scratch, text);
        const f32 x = center_x - textWidth(text, FONT_LARGE_ID, MAIN_MENU_TEXT_SCALE) * 0.5f;
        text_draw_ex(scratch, x, y * sy, style);
    }
}

}  // namespace rr64
