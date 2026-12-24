// Fonts and text (0x8000D730 - 0x8000E63C). A string is turned into glyph numbers in place, then
// drawn as texture rectangles: a box behind it, a shadow, the letters. A tab moves on to a column
// as many digits wide as the string had before it.
#include "common.h"
#include "font.h"
#include "gfx.h"
#include "model.h"

typedef struct FontGlyph {
    u16 used;               // 0: nothing to draw, only move on
    s16 col;                // cell in the sheet
    s16 row;
    s16 unk6;
    s16 y;                  // offset down
    s8 width;
    s8 sheet;               // large font: which image
} FontGlyph; // 0xC

#define GLYPH_TAB 'c'       // what a tab becomes

extern s32 g_screen_height;
extern s32 s_font_loaded;           // font in texture memory (FONT_...), -1 none
extern s32 s_font_sheet;            // the large font's image that is loaded
extern FontGlyph s_font_glyphs_medium[];
extern FontGlyph s_font_glyphs_small[];
extern FontGlyph s_font_glyphs_large[];
extern Gfx s_text_setup_dl[];            // render state for text
extern s16 s_text_color;             // red, then green, blue, alpha
extern s16 s_text_color_g;
extern s16 s_text_color_b;
extern s16 s_text_color_a;
extern s16 s_text_box_color;         // the same for the box
extern s16 s_text_box_color_g;
extern s16 s_text_box_color_b;
extern s16 s_text_box_color_a;
extern f32 s_text_scale_tall_screen;
extern f32 s_text_scale_short_screen;

// Starts the text: render state and the small font.
void RR_fontLoadSmall(void) {
    Gfx *gfx;
    Texture *tex;
    u8 *pixels;

    s_font_loaded = FONT_SMALL;
    gSPDisplayList(g_gfx_head++, s_text_setup_dl);
    tex = &g_font_image_small->tex;
    pixels = g_font_image_small->tex.texels;
    gfx = g_gfx_head;
    gDPLoadTextureMask4(gfx++, pixels, 4, tex->width, tex->height, 7, 6);
    g_gfx_head = gfx;
}

// Returns the font's glyphs and cell size, loads its image if another one is in texture memory.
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
        gDPLoadTextureMask4(g_gfx_head++, pixels, 4, tex->width, tex->height, 7, 6);
    }
}

void RR_textSetColor(s16 r, s16 g, s16 b, s16 a) {
    s_text_color = r;
    s_text_color_g = g;
    s_text_color_b = b;
    s_text_color_a = a;
}

void RR_textSetBoxColor(s16 r, s16 g, s16 b, s16 a) {
    s_text_box_color = r;
    s_text_box_color_g = g;
    s_text_box_color_b = b;
    s_text_box_color_a = a;
}

// Draws one character as a texture rectangle, centred in its cell. x and y in pixels.
void RR_fontDrawGlyph(s32 id, f32 x, f32 y, f32 scale, FontGlyph *glyphs, s16 cell_w, s16 cell_h) {
    u32 step = 1024.0f / scale;
    u32 h = 256;
    u32 w = cell_w * 0.125f * h;
    s32 s, t;
    s32 x0, y0, x1, y1;

    h = h * (cell_h * 0.125f);
    x += (glyphs[id].width - cell_w) * scale;
    s = w * glyphs[id].col;
    t = h * glyphs[id].row;
    x0 = x * 4.0f;
    y0 = (y + glyphs[id].y * scale) * 4.0f;
    x1 = (x + cell_w * scale) * 4.0f;
    y1 = (y + (cell_h + glyphs[id].y) * scale) * 4.0f;
    gSPScisTextureRectangle(g_gfx_head++, x0, y0, x1, y1, s, t, step, step);
}

// Draws a string. It is changed: letters become glyph numbers.
void RR_textDrawString(u8 *str, s16 font, f32 x, f32 y, f32 scale, u16 box, u16 shadow) {
    FontGlyph *glyphs = s_font_glyphs_small;
    s16 cell_w = 12;
    s16 cell_h = 12;
    f32 width = 0.0f;
    u8 *p = str;
    s32 tab = 0;
    s32 n = 0;

    if (g_screen_height > 300) {
        scale *= s_text_scale_tall_screen;
    } else if (g_screen_height < 200) {
        scale *= s_text_scale_short_screen;
    }
    for (;;) {
        if (*p >= 'a' && *p <= 'z') {
            *p -= 0x20;
        }
        if (*p >= '0' && *p <= '9') {
            n++;
        }
        if (*p == '-') {
            n++;
        }
        if (*p == 0) {
            break;
        }
        if (*p != '\t') {
            *p -= 0x1F;
        } else {
            *p = GLYPH_TAB;
            tab = n;
        }
        p++;
    }
    p = str;
    RR_fontSelect(font, 0, &glyphs, &cell_w, &cell_h);
    // The box behind the string.
    if (box) {
        s32 x0, y0, x1, y1;

        for (; *p != 0; p++) {
            if (*p != GLYPH_TAB) {
                width += glyphs[*p].width * scale;
            } else {
                f32 w = tab * 10.0f * scale;

                if (width < w) {
                    width = w;
                }
            }
        }
        y0 = (y - scale * 3.0f) * 4.0f;
        y1 = (y + (cell_h + 3.0f) * scale) * 4.0f;
        x0 = (x - scale * 2.0f) * 4.0f;
        x1 = (x + (width + scale * 2.0f)) * 4.0f;
        gDPPipeSync(g_gfx_head++);
        gDPSetPrimColor(g_gfx_head++, s_text_box_color, s_text_box_color_g, s_text_box_color_b, s_text_box_color_a);
        gCmd(g_gfx_head++, 0xFCFFFFFF, 0xFFFDF6FB);
        gSPTexture(g_gfx_head++, 0x8000, 0x8000, 0);
        gSPScisTextureRectangle(g_gfx_head++, x0, y0, x1, y1, 0, 0, 0, 0);
        gDPPipeSync(g_gfx_head++);
        gSPTexture(g_gfx_head++, 0x8000, 0x8000, 2);
        gCmd(g_gfx_head++, 0xFCFFB3FF, 0xFF65FEFF);
    }
    // The shadow: black, one pixel down and to the right.
    if (shadow) {
        p = str;
        gDPSetPrimColor(g_gfx_head++, 0, 0, 0, s_text_color_a);
        for (width = x; *p != 0; p++) {
            if (*p != GLYPH_TAB) {
                if (font == FONT_SMALL_2) {
                    if (glyphs[*p].used) {
                        RR_fontDrawGlyph(*p, width + 1.0f, y + 1.0f, scale, glyphs, cell_w, cell_h);
                    }
                    width += glyphs[*p].width * scale;
                } else {
                    if (glyphs[*p].used) {
                        RR_fontSelect(font, glyphs[*p].sheet, &glyphs, &cell_w, &cell_h);
                        RR_fontDrawGlyph(*p, width + 1.0f, y + 1.0f, scale, glyphs, cell_w, cell_h);
                    }
                    width += glyphs[*p].width * scale;
                }
            } else {
                f32 w = tab * 10.0f * scale;

                if (width - x < w) {
                    width = x + w;
                }
            }
        }
    }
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
            f32 w = tab * 10.0f * scale;

            if (width - x < w) {
                width = x + w;
            }
        }
    }
}
