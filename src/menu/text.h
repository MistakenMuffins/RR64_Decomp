#ifndef TEXT_H
#define TEXT_H

// Text put on the screen at the end of the frame (at most 64 strings of up to 63 characters).
#include "common.h"

// x and y in 320x240 units; with a shadow, no box.
void RR_textDraw(char *str, f32 x, f32 y, u8 *rgba, s16 font, f32 scale);

// x and y in pixels; r - a colour the letters, box_r - box_a the box behind them (if box is 1).
void RR_textDrawEx(char *str, f32 x, f32 y, u8 r, u8 g, u8 b, u8 a, u8 box_r, u8 box_g, u8 box_b, u8 box_a,
                   s16 font, u16 box, u16 shadow, f32 scale);

// The queue that both put the text in.
void RR_textQueueReset(void);
void RR_textQueueDraw(void);

#endif
