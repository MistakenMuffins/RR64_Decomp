// The text queue (0x80079400 - 0x80079948): text drawn at the end of the frame (text.h).
#include "common.h"
#include "ultra.h"
#include "core/state.h"
#include "core/util.h"
#include "gfx/video.h"
#include "menu/font.h"
#include "menu/text.h"

#define TEXT_LENGTH 64              // with the 0 at its end
#define TEXT_QUEUE_SIZE 64

// A string waiting in the queue.
typedef struct QueuedText {
    char str[TEXT_LENGTH];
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

static s32 s_text_count = 0;
// UNUSED: only written (RR_textQueueReset); alpha, red, green, blue from the top byte down.
static u32 s_text_highlight_color = 0;
static QueuedText s_text_queue[TEXT_QUEUE_SIZE];

// Empties the text queue. It also works out this frame's highlight colour, a yellow that pulses between 60% and
// 100% with g_clock, but nothing reads that.
void RR_textQueueReset(void) {
    f32 r = 255.0f;
    f32 g = 255.0f;
    f32 b = 0.0f;
    f32 a = 255.0f;
    f32 pulse;

    s_text_count = 0;
    pulse = __sinf(g_clock * 3.0f) * 0.2f + 0.8f;
    s_text_highlight_color = 0;
    s_text_highlight_color |= (u32)(r * pulse) << 16;
    s_text_highlight_color |= (u32)(g * pulse) << 8;
    s_text_highlight_color |= (u32)(b * pulse);
    s_text_highlight_color |= (u32)a << 24;
}

// Queues a string to be drawn at the end of the frame, with all its settings: place in pixels, colour of the
// letters and of the box, font, box and shadow on or off, scale. The string is copied, at most 63 characters.
// When 64 strings are queued already the text is left out.
void RR_textDrawEx(char *str, f32 x, f32 y, u8 r, u8 g, u8 b, u8 a, u8 box_r, u8 box_g, u8 box_b, u8 box_a,
                   s16 font, u16 box, u16 shadow, f32 scale) {
    QueuedText *entry;

    if (s_text_count < TEXT_QUEUE_SIZE) {
        entry = &s_text_queue[s_text_count];
        RR_strCopyN(entry->str, str, TEXT_LENGTH - 1);
        entry->x = x;
        entry->y = y;
        entry->color[0] = r;
        entry->color[1] = g;
        entry->color[2] = b;
        entry->color[3] = a;
        entry->box_color[0] = box_r;
        entry->box_color[1] = box_g;
        entry->box_color[2] = box_b;
        entry->box_color[3] = box_a;
        entry->font = font;
        entry->scale = scale;
        entry->box = box;
        entry->shadow = shadow;
        s_text_count++;
    }
}

// Queues a string the way the menus use it: no box, but a shadow. x and y are for a 320x240 screen and are scaled
// to the real one; scale itself is not.
void RR_textDraw(char *str, f32 x, f32 y, u8 *rgba, s16 font, f32 scale) {
    RR_textDrawEx(str, x * g_ui_scale_x, y * g_ui_scale_y, rgba[0], rgba[1], rgba[2], rgba[3], 0, 0, 0, 0,
                  font, 0, 1, scale);
}

// Draws all queued strings in the order they came and empties the queue. Needs RR_fontLoadSmall before it.
void RR_textQueueDraw(void) {
    s32 i;
    QueuedText *entry;

    for (i = 0; i < s_text_count; i++) {
        entry = &s_text_queue[i];
        RR_textSetColor(entry->color[0], entry->color[1], entry->color[2], entry->color[3]);
        RR_textSetBoxColor(entry->box_color[0], entry->box_color[1], entry->box_color[2], entry->box_color[3]);
        RR_textDrawString(entry->str, entry->font, entry->x, entry->y, entry->scale, entry->box, entry->shadow);
    }
    RR_textQueueReset();
}
