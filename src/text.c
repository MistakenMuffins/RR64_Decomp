// The text queue (0x80079400 - 0x80079948): text drawn at the end of the frame (text.h).
#include "common.h"
#include "state.h"
#include "text.h"

typedef struct QueuedText {
    char str[64];
    f32 x;                  // in pixels
    f32 y;
    u8 color[4];
    u8 box_color[4];
    f32 scale;
    s16 font;
    s8 box;
    s8 shadow;
} QueuedText; // 0x58

typedef char QueuedText_size_check[(sizeof(QueuedText) == 0x58) ? 1 : -1];

extern s32 g_text_count;
extern u32 g_text_highlight_color;
extern QueuedText g_text_queue[64];
extern f32 g_ui_scale_x;
extern f32 g_ui_scale_y;

char *RR_strCopyN(char *dst, char *src, s32 n);
void RR_textSetColor(s16 r, s16 g, s16 b, s16 a);
void RR_textSetBoxColor(s16 r, s16 g, s16 b, s16 a);
void RR_textDrawString(char *str, s16 font, f32 x, f32 y, f32 scale, u16 box, u16 shadow);

// Empties the queue and works out this frame's highlight colour, a pulsing yellow.
void RR_textQueueReset(void) {
    f32 r = 255.0f;
    f32 g = 255.0f;
    f32 b = 0.0f;
    f32 a = 255.0f;
    f32 k;

    g_text_count = 0;
    k = __sinf(g_clock * 3.0f) * 0.2f + 0.8f;
    g_text_highlight_color = 0;
    g_text_highlight_color |= (u32)(r * k) << 16;
    g_text_highlight_color |= (u32)(g * k) << 8;
    g_text_highlight_color |= (u32)(b * k);
    g_text_highlight_color |= (u32)a << 24;
}

void RR_textDrawEx(char *str, f32 x, f32 y, u8 r, u8 g, u8 b, u8 a, u8 r2, u8 g2, u8 b2, u8 a2,
                   s16 font, u16 box, u16 shadow, f32 scale) {
    QueuedText *q;

    if (g_text_count < 64) {
        q = &g_text_queue[g_text_count];
        RR_strCopyN(q->str, str, 63);
        q->x = x;
        q->y = y;
        q->color[0] = r;
        q->color[1] = g;
        q->color[2] = b;
        q->color[3] = a;
        q->box_color[0] = r2;
        q->box_color[1] = g2;
        q->box_color[2] = b2;
        q->box_color[3] = a2;
        q->font = font;
        q->scale = scale;
        q->box = box;
        q->shadow = shadow;
        g_text_count++;
    }
}

void RR_textDraw(char *str, f32 x, f32 y, u8 *rgba, s16 font, f32 scale) {
    RR_textDrawEx(str, x * g_ui_scale_x, y * g_ui_scale_y, rgba[0], rgba[1], rgba[2], rgba[3], 0, 0, 0, 0,
                  font, 0, 1, scale);
}

// Draws what is queued and empties the queue.
void RR_textQueueDraw(void) {
    s32 i;
    QueuedText *q;

    for (i = 0; i < g_text_count; i++) {
        q = &g_text_queue[i];
        RR_textSetColor(q->color[0], q->color[1], q->color[2], q->color[3]);
        RR_textSetBoxColor(q->box_color[0], q->box_color[1], q->box_color[2], q->box_color[3]);
        RR_textDrawString(q->str, q->font, q->x, q->y, q->scale, q->box, q->shadow);
    }
    RR_textQueueReset();
}
