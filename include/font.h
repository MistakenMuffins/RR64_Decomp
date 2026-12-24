#ifndef FONT_H
#define FONT_H

// Font images (font.c); load.c loads them at start-up.
#include "common.h"
#include "model.h"

// A font image as loaded: a bundle with one texture.
typedef struct FontImage {
    u8 pad0[0x40];
    Texture tex;            // 0x40, texels at 0x80
} FontImage;

extern FontImage *g_font_image_medium;
extern FontImage *g_font_image_small;
extern FontImage *g_font_image_large;
extern FontImage *g_font_image_large_2;       // the large font's second and third image
extern FontImage *g_font_image_large_3;

void RR_fontLoadSmall(void);

#endif
