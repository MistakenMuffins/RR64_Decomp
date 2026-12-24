#ifndef VIDEO_H
#define VIDEO_H

// The screen, the display list of each frame and the frame clock (video.c).
#include "common.h"
#include "gfx.h"
#include "core/sched.h"

extern Sched g_sched;

// The screen.
extern u32 g_resolution;            // RESOLUTION_ number
extern s32 g_screen_mode;           // RESOLUTION_ number of races with one view
extern s32 g_screen_width;
extern s32 g_screen_height;
extern u16 g_screen_full_height;    // 1: the rows fill the TV's height, 0: letterboxed
extern s32 g_brightness;
extern f32 g_ui_scale_x;
extern f32 g_ui_scale_y;
extern s32 g_screen_change_delay;   // frames until a new screen size is set
extern s32 g_resize_clear_frames;   // frames left of clearing the frame buffers for the new size
extern s32 g_black_frames;          // frames left to stay black

// The frame's display list.
extern void *g_gfx_lists[2];    // per frame buffer
extern s32 g_gfx_buffer;        // the one in use
extern Gfx *g_gfx_head;         // next free command
extern u32 g_mtx_count;         // matrices used this frame
extern s32 g_frames_to_skip;    // frames whose display list isn't sent

// How long a frame takes.
extern f32 g_frame_dt;      // seconds
extern f32 g_frame_dt_sq;   // g_frame_dt squared
extern f32 g_frame_rate;    // 1 / g_frame_dt
extern f32 g_frame_vblanks;

// Between the threads.
extern OSMesgQueue g_render_go_queue;       // game thread to render thread: go
extern OSMesgQueue g_render_done_queue;     // render thread to game thread: done
extern OSMesgQueue g_pi_dma_queue;          // PI DMA done
extern OSMesg g_pi_dma_msgs[1];

void RR_videoInit(void);
void RR_renderThreadStart(void);
void RR_gfxBufferSwap(void);
void RR_frameDtSmooth(f32 frame_time);

#endif
