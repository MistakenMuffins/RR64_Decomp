// Fonts and text (0x8000D730 - 0x8000E63C). A string is turned into glyph numbers in place, then
// drawn as texture rectangles: a box behind it, a shadow, the letters. A tab moves on to a column
// as many digits wide as the string had before it.
#include "common.h"
#include "core/load.h"
#include "gfx/video.h"
#include "menu/font.h"

typedef struct FontGlyph {
    u16 used;               // 0: nothing to draw, only move on
    s16 col;                // cell in the sheet
    s16 row;
    s16 x;                  // UNUSED: never read, 0 in all; an offset to the right (inferred from y)
    s16 y;                  // offset down
    s8 width;
    s8 sheet;               // large font: which image
} FontGlyph; // 0xC

#define GLYPH_FIRST_CHAR 0x1F   // the character of glyph 0
#define GLYPH_TAB 'c'           // what a tab becomes

// The glyphs of each font, from character 0x1F on; the drawing turns small letters into capitals first.
// This one ends after the digits.
static FontGlyph s_font_glyphs_medium[] = {
    // used, col, row, x, y, width, sheet
    {0, 0, 0, 0, 0, 0, 0},      // none
    {0, 0, 0, 0, 0, 8, 0},      // space
    {0, 0, 0, 0, 0, 0, 0},      // !
    {0, 0, 0, 0, 0, 0, 0},      // "
    {0, 0, 0, 0, 0, 0, 0},      // #
    {0, 0, 0, 0, 0, 0, 0},      // $
    {0, 0, 0, 0, 0, 0, 0},      // %
    {0, 0, 0, 0, 0, 0, 0},      // &
    {0, 0, 0, 0, 0, 0, 0},      // '
    {0, 0, 0, 0, 0, 0, 0},      // (
    {0, 0, 0, 0, 0, 0, 0},      // )
    {0, 0, 0, 0, 0, 0, 0},      // *
    {1, 0, 0, 0, 0, 12, 0},     // +
    {0, 0, 0, 0, 0, 0, 0},      // ,
    {1, 1, 0, 0, 0, 12, 0},     // -
    {1, 2, 0, 0, 0, 8, 0},      // .
    {0, 0, 0, 0, 0, 0, 0},      // /
    {1, 3, 0, 0, 0, 15, 0},     // 0
    {1, 4, 0, 0, 0, 15, 0},     // 1
    {1, 5, 0, 0, 0, 15, 0},     // 2
    {1, 6, 0, 0, 0, 15, 0},     // 3
    {1, 7, 0, 0, 0, 15, 0},     // 4
    {1, 0, 1, 0, 0, 15, 0},     // 5
    {1, 1, 1, 0, 0, 15, 0},     // 6
    {1, 2, 1, 0, 0, 15, 0},     // 7
    {1, 3, 1, 0, 0, 15, 0},     // 8
    {1, 4, 1, 0, 0, 15, 0},     // 9
};

static FontGlyph s_font_glyphs_small[] = {
    // used, col, row, x, y, width, sheet
    {0, 0, 0, 0, 0, 0, 0},      // none
    {0, 0, 0, 0, 0, 6, 0},      // space
    {1, 0, 0, 0, 1, 4, 0},      // !
    {0, 0, 0, 0, 0, 0, 0},      // "
    {0, 0, 0, 0, 0, 0, 0},      // #
    {1, 1, 0, 0, 0, 7, 0},      // $
    {0, 0, 0, 0, 0, 0, 0},      // %
    {0, 7, 4, 0, 0, 8, 0},      // &
    {1, 7, 4, 0, 0, 3, 0},      // '
    {1, 8, 4, 0, 0, 6, 0},      // (
    {1, 9, 4, 0, 0, 6, 0},      // )
    {0, 0, 0, 0, 0, 0, 0},      // *
    {1, 2, 0, 0, 0, 9, 0},      // +
    {1, 4, 0, 0, 0, 3, 0},      // ,
    {1, 5, 0, 0, 0, 6, 0},      // -
    {1, 6, 0, 0, 0, 3, 0},      // .
    {0, 0, 0, 0, 0, 0, 0},      // /
    {1, 8, 0, 0, 0, 7, 0},      // 0
    {1, 9, 0, 0, 0, 6, 0},      // 1
    {1, 0, 1, 0, 0, 7, 0},      // 2
    {1, 1, 1, 0, 0, 7, 0},      // 3
    {1, 2, 1, 0, 0, 7, 0},      // 4
    {1, 3, 1, 0, 0, 7, 0},      // 5
    {1, 4, 1, 0, 0, 7, 0},      // 6
    {1, 5, 1, 0, 0, 7, 0},      // 7
    {1, 6, 1, 0, 0, 7, 0},      // 8
    {1, 7, 1, 0, 0, 7, 0},      // 9
    {1, 8, 1, 0, 0, 4, 0},      // :
    {0, 0, 0, 0, 0, 0, 0},      // ;
    {0, 0, 0, 0, 0, 0, 0},      // <
    {1, 9, 1, 0, 0, 7, 0},      // =
    {0, 0, 0, 0, 0, 0, 0},      // >
    {1, 0, 2, 0, 0, 7, 0},      // ?
    {0, 0, 0, 0, 0, 0, 0},      // @
    {1, 1, 2, 0, 0, 7, 0},      // A
    {1, 2, 2, 0, 0, 7, 0},      // B
    {1, 3, 2, 0, 0, 7, 0},      // C
    {1, 4, 2, 0, 0, 7, 0},      // D
    {1, 5, 2, 0, 0, 7, 0},      // E
    {1, 6, 2, 0, 0, 7, 0},      // F
    {1, 7, 2, 0, 0, 7, 0},      // G
    {1, 8, 2, 0, 0, 7, 0},      // H
    {1, 9, 2, 0, 0, 5, 0},      // I
    {1, 0, 3, 0, 0, 5, 0},      // J
    {1, 1, 3, 0, 0, 7, 0},      // K
    {1, 2, 3, 0, 0, 7, 0},      // L
    {1, 3, 3, 0, 0, 8, 0},      // M
    {1, 4, 3, 0, 0, 7, 0},      // N
    {1, 5, 3, 0, 0, 7, 0},      // O
    {1, 6, 3, 0, 0, 7, 0},      // P
    {1, 7, 3, 0, 0, 7, 0},      // Q
    {1, 8, 3, 0, 0, 7, 0},      // R
    {1, 9, 3, 0, 0, 7, 0},      // S
    {1, 0, 4, 0, 0, 7, 0},      // T
    {1, 1, 4, 0, 0, 7, 0},      // U
    {1, 2, 4, 0, 0, 7, 0},      // V
    {1, 3, 4, 0, 0, 8, 0},      // W
    {1, 4, 4, 0, 0, 7, 0},      // X
    {1, 5, 4, 0, 0, 7, 0},      // Y
    {1, 6, 4, 0, 0, 7, 0},      // Z
    {1, 2, 0, 0, 0, 6, 0},      // [
    {0, 0, 0, 0, 0, 0, 0},      // backslash
    {1, 3, 0, 0, 0, 6, 0},      // ]
};

// Three images (sheet). The small letters are in none of them.
static FontGlyph s_font_glyphs_large[] = {
    // used, col, row, x, y, width, sheet
    {0, 0, 0, 0, 0, 0, 0},      // none
    {0, 0, 0, 0, 0, 6, 0},      // space
    {1, 0, 0, 0, 0, 8, 0},      // !
    {1, 1, 1, 0, 0, 9, 2},      // "
    {1, 3, 1, 0, 0, 8, 2},      // #
    {1, 1, 0, 0, 0, 10, 0},     // $
    {1, 1, 2, 0, 0, 8, 2},      // %
    {1, 7, 2, 0, 0, 9, 1},      // &
    {1, 4, 1, 0, 0, 8, 2},      // '
    {1, 0, 0, 0, 0, 8, 2},      // (
    {1, 1, 0, 0, 0, 8, 2},      // )
    {1, 5, 1, 0, 0, 8, 2},      // *
    {1, 0, 1, 0, 0, 8, 2},      // +
    {1, 4, 0, 0, 0, 5, 0},      // ,
    {1, 5, 0, 0, 0, 12, 0},     // -
    {1, 6, 0, 0, 0, 5, 0},      // .
    {1, 6, 1, 0, 0, 8, 2},      // /
    {1, 0, 1, 0, 0, 9, 0},      // 0
    {1, 1, 1, 0, 0, 8, 0},      // 1
    {1, 2, 1, 0, 0, 12, 0},     // 2
    {1, 3, 1, 0, 0, 9, 0},      // 3
    {1, 4, 1, 0, 0, 9, 0},      // 4
    {1, 5, 1, 0, 0, 10, 0},     // 5
    {1, 6, 1, 0, 0, 11, 0},     // 6
    {1, 7, 1, 0, 0, 10, 0},     // 7
    {1, 0, 2, 0, 0, 9, 0},      // 8
    {1, 1, 2, 0, 0, 10, 0},     // 9
    {1, 2, 2, 0, 0, 5, 0},      // :
    {1, 2, 2, 0, 0, 5, 2},      // ;
    {1, 3, 2, 0, 0, 8, 2},      // <
    {1, 3, 2, 0, 0, 9, 0},      // =
    {1, 4, 2, 0, 0, 8, 2},      // >
    {1, 4, 2, 0, 0, 10, 0},     // ?
    {1, 0, 2, 0, 0, 15, 2},     // @
    {1, 5, 2, 0, 0, 9, 0},      // A
    {1, 6, 2, 0, 0, 9, 0},      // B
    {1, 7, 2, 0, 0, 9, 0},      // C
    {1, 0, 0, 0, 0, 9, 1},      // D
    {1, 1, 0, 0, 0, 9, 1},      // E
    {1, 2, 0, 0, 0, 9, 1},      // F
    {1, 3, 0, 0, 0, 9, 1},      // G
    {1, 4, 0, 0, 0, 9, 1},      // H
    {1, 5, 0, 0, 0, 5, 1},      // I
    {1, 6, 0, 0, 0, 7, 1},      // J
    {1, 7, 0, 0, 0, 9, 1},      // K
    {1, 0, 1, 0, 0, 9, 1},      // L
    {1, 1, 1, 0, 0, 10, 1},     // M
    {1, 2, 1, 0, 0, 9, 1},      // N
    {1, 3, 1, 0, 0, 9, 1},      // O
    {1, 4, 1, 0, 0, 9, 1},      // P
    {1, 5, 1, 0, 0, 9, 1},      // Q
    {1, 6, 1, 0, 0, 9, 1},      // R
    {1, 7, 1, 0, 0, 9, 1},      // S
    {1, 0, 2, 0, 0, 8, 1},      // T
    {1, 1, 2, 0, 0, 8, 1},      // U
    {1, 2, 2, 0, 0, 10, 1},     // V
    {1, 3, 2, 0, 0, 10, 1},     // W
    {1, 4, 2, 0, 0, 9, 1},      // X
    {1, 5, 2, 0, 0, 7, 1},      // Y
    {1, 6, 2, 0, 0, 9, 1},      // Z
    {1, 2, 0, 0, 0, 9, 0},      // [
    {1, 6, 0, 0, 0, 9, 2},      // backslash
    {1, 3, 0, 0, 0, 9, 0},      // ]
    {1, 7, 1, 0, 0, 9, 2},      // ^
    {1, 7, 0, 0, 0, 15, 0},     // _
    {1, 4, 1, 0, 0, 6, 2},      // `
    {0, 1, 2, 0, 4, 8, 0},      // a
    {0, 2, 2, 0, 4, 8, 0},      // b
    {0, 3, 2, 0, 4, 9, 0},      // c
    {0, 4, 2, 0, 4, 9, 0},      // d
    {0, 5, 2, 0, 4, 8, 0},      // e
    {0, 6, 2, 0, 4, 7, 0},      // f
    {0, 7, 2, 0, 4, 7, 0},      // g
    {0, 8, 2, 0, 4, 8, 0},      // h
    {0, 9, 2, 0, 4, 5, 0},      // i
    {0, 0, 3, 0, 4, 7, 0},      // j
    {0, 1, 3, 0, 4, 8, 0},      // k
    {0, 2, 3, 0, 4, 7, 0},      // l
    {0, 3, 3, 0, 4, 11, 0},     // m
    {0, 4, 3, 0, 4, 8, 0},      // n
    {0, 5, 3, 0, 4, 7, 0},      // o
    {0, 6, 3, 0, 4, 8, 0},      // p
    {0, 7, 3, 0, 4, 7, 0},      // q
    {0, 8, 3, 0, 4, 8, 0},      // r
    {0, 9, 3, 0, 4, 7, 0},      // s
    {0, 0, 4, 0, 4, 7, 0},      // t
    {0, 1, 4, 0, 4, 8, 0},      // u
    {0, 2, 4, 0, 4, 8, 0},      // v
    {0, 3, 4, 0, 4, 11, 0},     // w
    {0, 4, 4, 0, 4, 8, 0},      // x
    {0, 5, 4, 0, 4, 8, 0},      // y
    {0, 6, 4, 0, 4, 8, 0},      // z
    {1, 5, 2, 0, 0, 12, 2},     // {
    {1, 7, 2, 0, 0, 12, 2},     // |
    {1, 6, 2, 0, 0, 12, 2},     // }
    {1, 7, 2, 0, 0, 12, 2},     // ~
    {0, 0, 0, 0, 0, 0, 0},      // 0x7F
};

static s32 s_font_loaded = FONT_SMALL;  // font in texture memory (FONT_...), -1 none

// Render state for text.
static Gfx s_text_setup_dl[] = {
    gsDPPipeSync(),
    gsSPTexture(0x8000, 0x8000, G_ON),
    gsDPSetCycleType(G_CYC_1CYCLE),
    gsDPSetTexturePersp(G_TP_NONE),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTextureLOD(G_TL_TILE),
    gsDPSetAlphaCompare(G_AC_THRESHOLD),
    gsDPSetTextureFilter(G_TF_BILERP),
    gsDPSetRenderMode(G_RM_XLU_SURF, G_RM_XLU_SURF2),
    gsDPSetDepthSource(G_ZS_PRIM),
    gsDPSetCombineMode(CC_TEXT, CC_TEXT),
    gsDPSetPrimColor(255, 255, 255, 255),
    gsDPSetBlendColor(255, 255, 255, 0),
    gsSPEndDisplayList(),
};

static s32 s_font_sheet = -1;           // the large font's image that is loaded
static s16 s_text_color = 255;          // red, then green, blue, alpha
static s16 s_text_color_g = 255;
static s16 s_text_color_b = 255;
static s16 s_text_color_a = 255;
static s16 s_text_box_color = 255;      // the same for the box
static s16 s_text_box_color_g = 255;
static s16 s_text_box_color_b = 255;
static s16 s_text_box_color_a = 255;
static f32 s_text_scale_tall_screen = 1.4f;
static f32 s_text_scale_short_screen = 1.2f;

// Starts a frame's text: queues the render state (one cycle, no perspective, colour from the primitive colour)
// and loads the small font's image into texture memory, whatever was there before.
void RR_fontLoadSmall(void) {
    Gfx *gfx;
    Texture *tex;
    u8 *pixels;

    s_font_loaded = FONT_SMALL;
    gSPDisplayList(g_gfx_head++, s_text_setup_dl);
    tex = &g_font_image_small->tex;
    pixels = g_font_image_small->tex.texels;
    gfx = g_gfx_head;
    gDPLoadTextureMask4(gfx++, pixels, G_IM_FMT_I, tex->width, tex->height, 7, 6);
    g_gfx_head = gfx;
}

// Gives a font's glyph table and cell size in pixels (small 12x12, medium 16x16, large 16x20) and makes sure its
// image is in texture memory. It is loaded only if another font was there; the large font has three images, and
// changing to another one (sheet) counts as another font. sheet does nothing for the other fonts.
void RR_fontSelect(s8 font, s8 sheet, FontGlyph **glyphs, s16 *cell_w, s16 *cell_h) {
    Texture *tex = &g_font_image_small->tex;
    u8 *pixels = g_font_image_small->tex.texels;

    if (font == FONT_SMALL) {
        *cell_w = 12;
        *cell_h = 12;
        *glyphs = s_font_glyphs_small;
    } else if (font == FONT_MEDIUM) {
        *cell_w = 16;
        *cell_h = 16;
        *glyphs = s_font_glyphs_medium;
        tex = &g_font_image_medium->tex;
        pixels = g_font_image_medium->tex.texels;
    } else if (font == FONT_SMALL_2) {
        *cell_w = 12;
        *cell_h = 12;
        *glyphs = s_font_glyphs_small;
    } else if (font == FONT_LARGE) {
        *cell_w = 16;
        *cell_h = 20;
        *glyphs = s_font_glyphs_large;
        switch (sheet) {
        case 0:
            tex = &g_font_image_large->tex;
            pixels = g_font_image_large->tex.texels;
            break;
        case 1:
            tex = &g_font_image_large_2->tex;
            pixels = g_font_image_large_2->tex.texels;
            break;
        case 2:
            tex = &g_font_image_large_3->tex;
            pixels = g_font_image_large_3->tex.texels;
            break;
        }
        if (sheet != s_font_sheet) {
            s_font_sheet = sheet;
            s_font_loaded = -1;
        }
    }
    if (font != s_font_loaded) {
        s_font_loaded = font;
        gDPLoadTextureMask4(g_gfx_head++, pixels, G_IM_FMT_I, tex->width, tex->height, 7, 6);
    }
}

// Sets the colour (0-255) of the letters RR_textDrawString draws next; a is the shadow's alpha too.
void RR_textSetColor(s16 r, s16 g, s16 b, s16 a) {
    s_text_color = r;
    s_text_color_g = g;
    s_text_color_b = b;
    s_text_color_a = a;
}

// Sets the colour (0-255) of the box RR_textDrawString draws behind the string.
void RR_textSetBoxColor(s16 r, s16 g, s16 b, s16 a) {
    s_text_box_color = r;
    s_text_box_color_g = g;
    s_text_box_color_b = b;
    s_text_box_color_a = a;
}

// Draws one character as a texture rectangle, in the primitive colour. x and y are the pen's place in pixels.
// The whole cell is drawn, moved left by what the glyph is narrower than it, so that its right edge is where
// the next letter starts. The font's image has to be loaded already.
void RR_fontDrawGlyph(s32 glyph, f32 x, f32 y, f32 scale, FontGlyph *glyphs, s16 cell_w, s16 cell_h) {
    u32 step = 1024.0f / scale;     // texels per pixel, 1024 is one
    u32 h = 256;
    u32 w = cell_w * 0.125f * h;    // the cell in 1/32 texels, as s and t
    s32 s, t;
    s32 x0, y0, x1, y1;

    h = h * (cell_h * 0.125f);
    x += (glyphs[glyph].width - cell_w) * scale;
    s = w * glyphs[glyph].col;
    t = h * glyphs[glyph].row;
    x0 = x * 4.0f;
    y0 = (y + glyphs[glyph].y * scale) * 4.0f;
    x1 = (x + cell_w * scale) * 4.0f;
    y1 = (y + (cell_h + glyphs[glyph].y) * scale) * 4.0f;
    gSPScisTextureRectangle(g_gfx_head++, x0, y0, x1, y1, s, t, step, step);
}

// Draws a string at (x, y) in pixels with the colours set before: a box behind it (if box), a black shadow one
// pixel down and to the right (if shadow), then the letters. str is changed: its characters become glyph
// numbers, small letters those of the capitals. A tab moves the pen to a column as wide as the digits and minus
// signs before the last tab, 10 pixels each. scale is made larger on a screen above 300 or below 200 lines.
void RR_textDrawString(u8 *str, s16 font, f32 x, f32 y, f32 scale, u16 box, u16 shadow) {
    FontGlyph *glyphs = s_font_glyphs_small;
    s16 cell_w = 12;
    s16 cell_h = 12;
    f32 width = 0.0f;
    u8 *c = str;
    s32 tab_digits = 0;
    s32 digits = 0;

    if (g_screen_height > 300) {
        scale *= s_text_scale_tall_screen;
    } else if (g_screen_height < 200) {
        scale *= s_text_scale_short_screen;
    }
    // Glyph numbers instead of characters. Counts the digits (and minus signs) before the last tab.
    for (;;) {
        if (*c >= 'a' && *c <= 'z') {
            *c -= 'a' - 'A';
        }
        if (*c >= '0' && *c <= '9') {
            digits++;
        }
        if (*c == '-') {
            digits++;
        }
        if (*c == 0) {
            break;
        }
        if (*c != '\t') {
            *c -= GLYPH_FIRST_CHAR;
        } else {
            *c = GLYPH_TAB;
            tab_digits = digits;
        }
        c++;
    }
    c = str;
    RR_fontSelect(font, 0, &glyphs, &cell_w, &cell_h);
    // The box behind the string.
    if (box) {
        s32 x0, y0, x1, y1;

        for (; *c != 0; c++) {
            if (*c != GLYPH_TAB) {
                width += glyphs[*c].width * scale;
            } else {
                f32 tab_width = tab_digits * 10.0f * scale;

                if (width < tab_width) {
                    width = tab_width;
                }
            }
        }
        y0 = (y - scale * 3.0f) * 4.0f;
        y1 = (y + (cell_h + 3.0f) * scale) * 4.0f;
        x0 = (x - scale * 2.0f) * 4.0f;
        x1 = (x + (width + scale * 2.0f)) * 4.0f;
        gDPPipeSync(g_gfx_head++);
        gDPSetPrimColor(g_gfx_head++, s_text_box_color, s_text_box_color_g, s_text_box_color_b, s_text_box_color_a);
        gDPSetCombineMode(g_gfx_head++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
        gSPTexture(g_gfx_head++, 0x8000, 0x8000, G_OFF);
        gSPScisTextureRectangle(g_gfx_head++, x0, y0, x1, y1, 0, 0, 0, 0);
        gDPPipeSync(g_gfx_head++);
        gSPTexture(g_gfx_head++, 0x8000, 0x8000, G_ON);
        gDPSetCombineMode(g_gfx_head++, CC_TEXT, CC_TEXT);
    }
    // The shadow: black, one pixel down and to the right. From here on width is where the next letter goes.
    if (shadow) {
        c = str;
        gDPSetPrimColor(g_gfx_head++, 0, 0, 0, s_text_color_a);
        for (width = x; *c != 0; c++) {
            if (*c != GLYPH_TAB) {
                if (font == FONT_SMALL_2) {
                    if (glyphs[*c].used) {
                        RR_fontDrawGlyph(*c, width + 1.0f, y + 1.0f, scale, glyphs, cell_w, cell_h);
                    }
                    width += glyphs[*c].width * scale;
                } else {
                    if (glyphs[*c].used) {
                        RR_fontSelect(font, glyphs[*c].sheet, &glyphs, &cell_w, &cell_h);
                        RR_fontDrawGlyph(*c, width + 1.0f, y + 1.0f, scale, glyphs, cell_w, cell_h);
                    }
                    width += glyphs[*c].width * scale;
                }
            } else {
                f32 tab_width = tab_digits * 10.0f * scale;

                if (width - x < tab_width) {
                    width = x + tab_width;
                }
            }
        }
    }
    // The letters.
    gDPPipeSync(g_gfx_head++);
    gDPSetPrimColor(g_gfx_head++, s_text_color, s_text_color_g, s_text_color_b, s_text_color_a);
    width = x;
    for (; *str != 0; str++) {
        if (*str != GLYPH_TAB) {
            if (font == FONT_SMALL_2) {
                if (glyphs[*str].used) {
                    RR_fontDrawGlyph(*str, width, y, scale, glyphs, cell_w, cell_h);
                }
                width += glyphs[*str].width * scale;
            } else {
                if (glyphs[*str].used) {
                    RR_fontSelect(font, glyphs[*str].sheet, &glyphs, &cell_w, &cell_h);
                    RR_fontDrawGlyph(*str, width, y, scale, glyphs, cell_w, cell_h);
                }
                width += glyphs[*str].width * scale;
            }
        } else {
            f32 tab_width = tab_digits * 10.0f * scale;

            if (width - x < tab_width) {
                width = x + tab_width;
            }
        }
    }
}
