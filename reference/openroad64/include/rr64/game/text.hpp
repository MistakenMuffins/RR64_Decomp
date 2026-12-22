#pragma once

// Drawing queued text (text_draw / text_draw_ex fill the queue, see draw.hpp).
//
// How the game's text works:
//  - Three bitmap fonts, each one 4-bit greyscale image (I4) that is tinted
//    when drawn. FONT_LARGE has three images ("sheets"), picked per character.
//  - Upper case only: lower-case letters are drawn as capitals.
//  - Each character has a 12-byte FontGlyph entry: where it is in the image,
//    a vertical offset and how far to move right after it.
//  - Optional box behind the text (colour 2) and drop shadow (1 px, black).
//  - A tab moves to column (digits and '-' before it) x 10, for aligned numbers.

#include "rr64/mem.hpp"
#include "rr64/types.hpp"

namespace rr64 {

// The `mode` of a queued string.
enum Font : s16 {
    FONT_SMALL = 0,    // 12x12
    FONT_MEDIUM = 1,   // 16x16
    FONT_SMALL_2 = 2,  // 12x12, same image as FONT_SMALL
    FONT_LARGE = 3,    // 16x20, three sheets
};

// ---- Data ------------------------------------------------------------------

inline constexpr Array<s16, 0x8009DAFC, 4> g_text_color{};      // RGBA of the letters
inline constexpr Array<s16, 0x8009DB04, 4> g_text_box_color{};  // RGBA of the box behind
inline constexpr Var<s32, 0x8009DA84> g_font_loaded{};          // font in texture memory, -1 none
inline constexpr Var<s32, 0x8009DAF8> g_font_sheet{};           // FONT_LARGE sheet loaded
inline constexpr Var<u32, 0x800B14E4> g_font_image_small{};     // font images (game addresses)
inline constexpr Var<u32, 0x800B14E0> g_font_image_medium{};
inline constexpr Array<u32, 0x800B14E8, 3> g_font_image_large{};
inline constexpr Var<f32, 0x8009DB0C> g_text_scale_tall_screen{};   // 1.4: screens over 300 px tall
inline constexpr Var<f32, 0x8009DB10> g_text_scale_short_screen{};  // 1.2: under 200 px tall
inline constexpr Var<u32, 0x800A76A4> g_text_highlight_color{};     // pulsing yellow, probably
                                                                    // for the selected menu item

// Glyph tables: FontGlyph[] indexed by character - 0x1F.
inline constexpr u32 FONT_GLYPHS_SMALL = 0x8009D304;
inline constexpr u32 FONT_GLYPHS_MEDIUM = 0x8009D1C0;
inline constexpr u32 FONT_GLYPHS_LARGE = 0x8009D5F8;
inline constexpr u32 FONT_GLYPH_SIZE = 12;

inline constexpr u8 TEXT_TAB_MARK = 0x63;  // what a tab becomes in a prepared string
inline constexpr f32 TEXT_TAB_WIDTH = 10.0f;

// One character of a font (12 bytes in game memory).
struct FontGlyph {
    u16 present;    // 0x00 0 = nothing to draw (space)
    s16 column;     // 0x02 position in the font image, in cells
    s16 row;        // 0x04
    s16 y_offset;   // 0x08 moves the glyph down
    s8 advance;     // 0x0A pixels to move right after this character
    s8 sheet;       // 0x0B FONT_LARGE: which image
};

// ---- Translated ----------------------------------------------------------------

void text_set_color(s16 r, s16 g, s16 b, s16 a);
void text_set_box_color(s16 r, s16 g, s16 b, s16 a);

// Draws everything queued this frame, then empties the queue.
void text_queue_draw();
// Empties the queue and updates g_text_highlight_color.
void text_queue_reset();

// Draws one string. `text` is changed in place (upper case, glyph numbers).
void text_draw_string(u32 text, s16 font, f32 x, f32 y, f32 scale, u16 box, u16 shadow);

// OpenRoad64 addition: a solid rectangle drawn this frame under all queued
// text (and over the 2D art), e.g. to cover words painted into menu art.
// Coordinates are the same as text_draw_ex's. Cleared with the text queue.
void textPanel(f32 x, f32 y, f32 w, f32 h, u8 r, u8 g, u8 b, u8 a);

// OpenRoad64 addition: how wide text_draw_ex would draw this text (same
// spacing and screen-size scaling as text_draw_string).
f32 textWidth(const char* text, s16 font, f32 scale);

} // namespace rr64
