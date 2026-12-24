#ifndef FONT_H
#define FONT_H

// Font images (font.c); load.c loads them at start-up.
#include "common.h"
#include "gfx/model.h"

// A font image as loaded: a bundle with one texture.
typedef struct FontImage {
    u8 pad0[0x40];
    Texture tex;            // 0x40, texels at 0x80
} FontImage;

void RR_fontLoadSmall(void);    // before the first text of a frame
void RR_textSetColor(s16 r, s16 g, s16 b, s16 a);
void RR_textSetBoxColor(s16 r, s16 g, s16 b, s16 a);

// Changes str: its characters become glyph numbers.
void RR_textDrawString(u8 *str, s16 font, f32 x, f32 y, f32 scale, u16 box, u16 shadow);

#endif
