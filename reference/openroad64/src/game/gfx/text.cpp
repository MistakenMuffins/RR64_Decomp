#include "rr64/game/text.hpp"

#include "gfx_util.hpp"
#include "rr64/call.hpp"
#include "rr64/game/draw.hpp"
#include "rr64/game/intro.hpp"
#include "rr64/game/state_machine.hpp"
#include "rr64/port/port.hpp"

namespace rr64 {

using namespace gfx_util;

namespace {

constexpr s32 TALL_SCREEN_MIN = 301;   // g_screen_height >= this: bigger text
constexpr s32 SHORT_SCREEN_MAX = 200;  // g_screen_height < this: slightly bigger text

FontGlyph read_glyph(u32 table, u8 c) {
    const u32 e = table + static_cast<u32>(c) * FONT_GLYPH_SIZE;
    return {mem::at<u16>(e + 0x0), mem::at<s16>(e + 0x2), mem::at<s16>(e + 0x4),
            mem::at<s16>(e + 0x8), mem::at<s8>(e + 0xA), mem::at<s8>(e + 0xB)};
}

// Packs a colour stored as four s16 (one byte each) into RGBA8888.
template <u32 Addr>
u32 rgba8(const Array<s16, Addr, 4>& c) {
    return (static_cast<u32>(static_cast<u8>(c[0])) << 24) |
           (static_cast<u32>(static_cast<u8>(c[1])) << 16) |
           (static_cast<u32>(static_cast<u8>(c[2])) << 8) | static_cast<u32>(static_cast<u8>(c[3]));
}

// Texture-coordinate correction when a glyph starts left of / above the screen.
s32 clip_offset(s32 coord, s16 step) {
    s32 v = (static_cast<s32>(static_cast<s16>(coord)) * step) >> 7;
    if (step < 0) {
        if (v < 0) {
            v = 0;
        }
    } else if (v > 0) {
        v = 0;
    }
    return v;
}

// orig: 0x8000D8C4 func_8000D8C4
// Picks a font's glyph table and cell size, and loads its image into texture
// memory unless it is already there.
void font_select(s8 font, s8 sheet, u32& table, s16& cell_w, s16& cell_h) {
    u32 image = g_font_image_small;
    switch (font) {
    case FONT_MEDIUM:
        cell_w = 16;
        cell_h = 16;
        table = FONT_GLYPHS_MEDIUM;
        image = g_font_image_medium;
        break;
    case FONT_SMALL:
    case FONT_SMALL_2:
        cell_w = 12;
        cell_h = 12;
        table = FONT_GLYPHS_SMALL;
        break;
    case FONT_LARGE:
        cell_w = 16;
        cell_h = 20;
        table = FONT_GLYPHS_LARGE;
        if (sheet >= 0 && sheet <= 2) {
            image = g_font_image_large[static_cast<u32>(sheet)];
        }
        if (sheet != g_font_sheet) {
            g_font_sheet = sheet;
            g_font_loaded = -1;
        }
        break;
    default:
        break;
    }
    if (font == g_font_loaded) {
        return;
    }
    g_font_loaded = font;

    // Image: a header at +0x40 (width at +0x2C, height at +0x30), pixels at +0x80.
    const u32 header = image + 0x40;
    const u32 pixels = image + 0x80;
    const u32 width = mem::at<u32>(header + 0x2C);
    const u32 height = mem::at<u32>(header + 0x30);

    gfx(0xFD900000, pixels);      // texture image: I, 16-bit loads
    gfx(0xF5900000, 0x07018070);  // load tile
    gfx(0xE6000000, 0x00000000);  // load sync

    const u32 words_per_row = width >> 4;
    const u32 dxt_base = words_per_row != 0 ? words_per_row + 0x7FF : 0x800;
    u32 last_texel = ((width * height + 3) >> 2) - 1;
    if (last_texel >= 0x800) {
        last_texel = 0x7FF;
    }
    const u32 dxt = words_per_row != 0 ? (dxt_base / words_per_row) & 0xFFF : dxt_base & 0xFFF;
    gfx(0xF3000000, 0x07000000 | ((last_texel & 0xFFF) << 12) | dxt);  // load block

    gfx(0xE7000000, 0x00000000);  // pipe sync
    gfx(0xF5800000 | (((((width >> 1) + 7) >> 3) & 0x1FF) << 9), 0x00018070);  // tile: I4
    gfx(0xF2000000, ((((width - 1) * 4) & 0xFFF) << 12) | (((height - 1) * 4) & 0xFFF));
}

// orig: 0x8000DBA4 func_8000DBA4
// Draws glyph `c` with its cell's top-left at (x, y).
void font_draw_glyph(u8 c, f32 x, f32 y, f32 scale, u32 table, s16 cell_w, s16 cell_h) {
    const u32 step = f32_to_u32(1024.0f / scale);  // texels per pixel, 6.10 fixed
    const u32 cell_s = f32_to_u32(static_cast<f32>(cell_w) * 0.125f * 256.0f);  // 10.5 fixed
    const u32 cell_t = f32_to_u32(256.0f * (static_cast<f32>(cell_h) * 0.125f));

    const FontGlyph g = read_glyph(table, c);
    const s32 s = static_cast<s32>(cell_s) * g.column;
    const s32 t = static_cast<s32>(cell_t) * g.row;
    const f32 gx = x + static_cast<f32>(g.advance - cell_w) * scale;

    const s32 ulx = static_cast<s32>(gx * 4.0f);
    const s32 uly = static_cast<s32>((y + static_cast<f32>(g.y_offset) * scale) * 4.0f);
    const s32 lrx = static_cast<s32>((gx + static_cast<f32>(cell_w) * scale) * 4.0f);
    const s32 lry =
        static_cast<s32>((y + static_cast<f32>(cell_h + g.y_offset) * scale) * 4.0f);

    gfx(0xE4000000 | (coord12(lrx) << 12) | coord12(lry), (coord12(ulx) << 12) | coord12(uly));

    const s16 step16 = static_cast<s16>(step);
    const s32 s_start = static_cast<s16>(ulx) < 0 ? s - clip_offset(ulx, step16) : s;
    const s32 t_start = uly < 0 ? t - clip_offset(uly, step16) : t;
    gfx(0xE1000000, (static_cast<u32>(s_start) << 16) | (static_cast<u32>(t_start) & 0xFFFF));
    gfx(0xF1000000, ((step & 0xFFFF) << 16) | (step & 0xFFFF));
}

// One pass over a prepared string: the shadow pass (offset 1) or the letters (0).
void draw_glyphs(u32 text, s16 font, f32 x, f32 y, f32 scale, s32 tab_column, f32 offset,
                 u32& table, s16& cell_w, s16& cell_h) {
    f32 cx = x;
    for (u32 p = text; mem::at<u8>(p) != 0; ++p) {
        const u8 c = mem::at<u8>(p);
        if (c == TEXT_TAB_MARK) {
            const f32 tab_x = static_cast<f32>(tab_column) * TEXT_TAB_WIDTH * scale;
            if (cx - x < tab_x) {
                cx = x + tab_x;
            }
            continue;
        }
        const FontGlyph g = read_glyph(table, c);
        if (g.present != 0) {
            if (font != FONT_SMALL_2) {
                font_select(static_cast<s8>(font), g.sheet, table, cell_w, cell_h);
            }
            font_draw_glyph(c, cx + offset, y + offset, scale, table, cell_w, cell_h);
        }
        cx += static_cast<f32>(read_glyph(table, c).advance) * scale;
    }
}

} // namespace

// orig: 0x8000DB5C func_8000DB5C
void text_set_color(s16 r, s16 g, s16 b, s16 a) {
    g_text_color[0] = r;
    g_text_color[1] = g;
    g_text_color[2] = b;
    g_text_color[3] = a;
}

// orig: 0x8000DB80 func_8000DB80
void text_set_box_color(s16 r, s16 g, s16 b, s16 a) {
    g_text_box_color[0] = r;
    g_text_box_color[1] = g;
    g_text_box_color[2] = b;
    g_text_box_color[3] = a;
}

// orig: 0x8000DEF4 func_8000DEF4
void text_draw_string(u32 text, s16 font, f32 x, f32 y, f32 scale, u16 box, u16 shadow) {
    u32 table = FONT_GLYPHS_SMALL;
    s16 cell_w = 12;
    s16 cell_h = 12;

    if (g_screen_height >= TALL_SCREEN_MIN) {
        scale *= g_text_scale_tall_screen;
    } else if (g_screen_height < SHORT_SCREEN_MAX) {
        scale *= g_text_scale_short_screen;
    }

    // Prepare the string in place: capitals, then glyph numbers (char - 0x1F).
    // A tab becomes TEXT_TAB_MARK; its column is the count of digits and '-'
    // before it.
    s32 digits = 0;
    s32 tab_column = 0;
    for (u32 p = text;; ++p) {
        u8 c = mem::at<u8>(p);
        if (static_cast<u32>(c) - 'a' < 26) {
            c = static_cast<u8>(c - 0x20);
            mem::at<u8>(p) = c;
        }
        if (static_cast<u8>(c - '0') < 10) {
            ++digits;
        }
        if (c == '-') {
            ++digits;
        }
        if (c == 0) {
            break;
        }
        if (c == '\t') {
            mem::at<u8>(p) = TEXT_TAB_MARK;
            tab_column = digits;
        } else {
            mem::at<u8>(p) = static_cast<u8>(c - 0x1F);
        }
    }

    font_select(static_cast<s8>(font), 0, table, cell_w, cell_h);

    if (box != 0) {
        f32 width = 0.0f;
        for (u32 p = text; mem::at<u8>(p) != 0; ++p) {
            const u8 c = mem::at<u8>(p);
            if (c == TEXT_TAB_MARK) {
                const f32 tab_x = static_cast<f32>(tab_column) * TEXT_TAB_WIDTH * scale;
                if (width < tab_x) {
                    width = tab_x;
                }
            } else {
                width += static_cast<f32>(read_glyph(table, c).advance) * scale;
            }
        }
        const f32 pad_x = scale + scale;
        const f32 pad_y = scale * 3.0f;
        gfx(0xE7000000, 0x00000000);
        gfx(0xFA000000, rgba8(g_text_box_color));  // prim colour: box
        gfx(0xFCFFFFFF, 0xFFFDF6FB);               // combine: primitive colour
        gfx(0xD7000000, 0x80008000);
        gfx(0xE4000000 | (rect_coord(x + (width + pad_x)) << 12) |
                rect_coord(y + (static_cast<f32>(cell_h) + 3.0f) * scale),
            (rect_coord(x - pad_x) << 12) | rect_coord(y - pad_y));
        gfx(0xE1000000, 0x00000000);
        gfx(0xF1000000, 0x00000000);
        gfx(0xE7000000, 0x00000000);
        gfx(0xD7000002, 0x80008000);  // texture on, tile 2
        gfx(0xFCFFB3FF, 0xFF65FEFF);  // combine: texture tinted by primitive colour
    }

    if (shadow != 0) {
        gfx(0xFA000000, static_cast<u8>(g_text_color[3]));  // black, the text's alpha
        draw_glyphs(text, font, x, y, scale, tab_column, 1.0f, table, cell_w, cell_h);
    }

    gfx(0xE7000000, 0x00000000);
    gfx(0xFA000000, rgba8(g_text_color));
    draw_glyphs(text, font, x, y, scale, tab_column, 0.0f, table, cell_w, cell_h);
}

namespace {

// textPanel's queue (an OpenRoad64 addition; host memory, same lifetime as the text queue).
struct Panel {
    f32 x, y, w, h;
    u8 rgba[4];
};
constexpr s32 PANEL_MAX = 32;
Panel s_panels[PANEL_MAX];
s32 s_panel_count = 0;

void draw_panels() {
    for (s32 i = 0; i < s_panel_count; ++i) {
        const Panel& p = s_panels[i];
        const u32 rgba = (u32{p.rgba[0]} << 24) | (u32{p.rgba[1]} << 16) | (u32{p.rgba[2]} << 8) | p.rgba[3];
        // Same commands as text_draw_string's box.
        gfx(0xE7000000, 0x00000000);
        gfx(0xFA000000, rgba);                     // prim colour: panel
        gfx(0xFCFFFFFF, 0xFFFDF6FB);               // combine: primitive colour
        gfx(0xD7000000, 0x80008000);
        gfx(0xE4000000 | (rect_coord(p.x + p.w) << 12) | rect_coord(p.y + p.h),
            (rect_coord(p.x) << 12) | rect_coord(p.y));
        gfx(0xE1000000, 0x00000000);
        gfx(0xF1000000, 0x00000000);
    }
    if (s_panel_count != 0) {
        gfx(0xE7000000, 0x00000000);
        gfx(0xD7000002, 0x80008000);  // texture on, tile 2
        gfx(0xFCFFB3FF, 0xFF65FEFF);  // combine: texture tinted by primitive colour
    }
}

}  // namespace

f32 textWidth(const char* text, s16 font, f32 scale) {
    if (g_screen_height >= TALL_SCREEN_MIN) {
        scale *= g_text_scale_tall_screen;
    } else if (g_screen_height < SHORT_SCREEN_MAX) {
        scale *= g_text_scale_short_screen;
    }
    const u32 table = font == FONT_MEDIUM ? FONT_GLYPHS_MEDIUM : (font == FONT_LARGE ? FONT_GLYPHS_LARGE : FONT_GLYPHS_SMALL);
    f32 width = 0.0f;
    for (const char* p = text; *p != 0; ++p) {
        u8 c = static_cast<u8>(*p);
        if (static_cast<u32>(c) - 'a' < 26) {
            c = static_cast<u8>(c - 0x20);
        }
        width += static_cast<f32>(read_glyph(table, static_cast<u8>(c - 0x1F)).advance) * scale;
    }
    return width;
}

void textPanel(f32 x, f32 y, f32 w, f32 h, u8 r, u8 g, u8 b, u8 a) {
    if (s_panel_count < PANEL_MAX) {
        s_panels[s_panel_count++] = Panel{x, y, w, h, {r, g, b, a}};
    }
}

// orig: 0x80079780 func_80079780
void text_queue_draw() {
    draw_panels();  // OpenRoad64: panels go under all text
    for (s32 i = 0; i < g_text_count; ++i) {
        const u32 e = TEXT_QUEUE_ADDR + static_cast<u32>(i) * TEXT_ENTRY_SIZE;
        port::hud_label_begin(e);
        text_set_color(mem::at<u8>(e + 0x48), mem::at<u8>(e + 0x49), mem::at<u8>(e + 0x4A),
                       mem::at<u8>(e + 0x4B));
        text_set_box_color(mem::at<u8>(e + 0x4C), mem::at<u8>(e + 0x4D), mem::at<u8>(e + 0x4E),
                           mem::at<u8>(e + 0x4F));
        text_draw_string(e, mem::at<s16>(e + 0x54), mem::at<f32>(e + 0x40),
                         mem::at<f32>(e + 0x44), mem::at<f32>(e + 0x50),
                         static_cast<u16>(mem::at<s8>(e + 0x56)),
                         static_cast<u16>(mem::at<s8>(e + 0x57)));
        port::hud_label_end();
    }
    port::hud_labels_clear();
    text_queue_reset();
}

// orig: 0x80079400 func_80079400
void text_queue_reset() {
    g_text_count = 0;
    s_panel_count = 0;  // OpenRoad64: textPanel's queue
    const f32 pulse = call<f32>(0x80088B30, g_clock * 3.0f) * 0.2f + 0.8f;  // __sinf
    u32 c = f32_to_u32(pulse * 255.0f) << 16;
    c |= f32_to_u32(255.0f * pulse) << 8;
    c |= f32_to_u32(0.0f * pulse);
    c |= f32_to_u32(255.0f) << 24;
    g_text_highlight_color = c;
}

} // namespace rr64
