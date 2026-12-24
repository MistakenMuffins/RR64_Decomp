// The render thread and the video mode (0x8000A060 - 0x8000B2CC). Each frame the game thread wakes
// RR_renderThread, which begins the display list (RR_frameBegin: waits for the previous task, sets
// the screen up and clears it), calls the state's render hook, and hands the list to the scheduler
// (RR_frameEnd).
#include "common.h"
#include "body.h"
#include "gfx.h"
#include "heap.h"
#include "menu.h"
#include "model.h"
#include "sched.h"
#include "state.h"
#include "video.h"

#define GPACK_RGBA5551(r, g, b, a) ((((r) << 8) & 0xF800) | (((g) << 3) & 0x7C0) | (((b) >> 2) & 0x3E) | ((a) & 1))

extern u8 rspbootTextEnd[];         // the end of rspboot (same address as gspF3DEX2_NoN_fifoTextStart)
extern u8 gspF3DEX2_NoN_fifoDataStart[];             // the graphics microcode's data

extern s32 g_vi_mode_index;              // the mode we start from: 0 NTSC, 28 MPAL
extern s32 g_gfx_buffer;
extern f32 g_frame_vblanks;
extern OSTask g_gfx_tasks[2];        // graphics task per frame buffer
extern OSTask *g_gfx_task;
extern u16 g_screen_full_height;              // 1: the rows fill the TV's height, 0: letterboxed
extern s32 g_letterbox_rows_wanted;              // rows skipped at the top of the screen
extern s32 g_letterbox_rows;              // the same, as now shown
extern s32 g_frames_to_skip;              // frames whose display list isn't sent
extern s32 g_screen_mode;              // screen size used by one-view races
extern void (*g_screen_setters[4])(void);
extern f32 g_fog_start;
extern f32 g_fog_end;
// The colour the screen is cleared to, also the fog colour. (Their names matter: the compiler hands
// out stack slots for their addresses in the order of a hash of the names.)
extern s32 g_fog_col_red;
extern s32 g_fog_col_green;
extern s32 g_fog_col_blue;
extern u16 g_gfx_waits_to_skip;              // frames before the first wait for the graphics task
extern s32 g_frames_begun;
extern s32 D_8009CCB0;
extern s32 g_screen_change_delay;              // frames until a new screen size is set
extern Gfx g_frame_start_list[];            // render state every frame starts with
extern s32 g_frame_not_sent;              // 1: the last frame wasn't sent
extern s32 g_resize_clear_frames;              // frames left of clearing the frame buffers for the new size
extern s32 g_black_frames;              // frames left to stay black
extern s32 g_gfx_count_max;              // longest display list so far
extern f32 g_frame_dt_smooth;
extern u16 g_geom_zbuffer;              // geometry mode bits
extern u16 g_geom_shade;
extern u16 g_geom_smooth;
extern u16 g_geom_cull_front;
extern u16 g_geom_cull_back;
extern u16 g_geom_fog;
extern u16 g_geom_lighting;
extern s32 g_view_basis_loaded;
extern s32 g_split_screen;
extern u16 g_race_half_steps;
extern OSMesgQueue g_gfx_done_queue;      // graphics task done
extern void *g_gfx_lists[2];
extern OSMesg g_gfx_done_buf[2];
extern Sched g_sched;
extern OSViMode *g_vi_mode;
extern OSThread g_render_thread;
extern u64 g_render_stack[0x400];
extern OSMesgQueue g_render_go_queue;      // game thread to render thread: go
extern f32 g_ui_scale_x;
extern f32 g_ui_scale_y;
extern OSMesg g_render_go_buf[1];
extern s32 g_screen_width_wanted;
extern s32 g_screen_height_wanted;
extern OSMesgQueue g_render_done_queue;      // render thread to game thread: done
extern s32 g_screen_width;
extern s32 g_screen_height;
extern u32 g_mtx_count;
extern SchedTask g_gfx_sched_tasks[2];
extern OSMesg g_render_done_buf[1];
extern OSViMode g_vi_mode_copy;
extern s32 D_800B08A0;
extern s32 D_800B08A4;
extern s32 g_view_current;
extern u32 g_gfx_list_size;
extern u32 g_screen_width_max;
extern u32 g_screen_height_max;
extern void *g_rsp_output_end;
extern void *g_rsp_stack;
extern u8 *g_rsp_output;
extern void *g_z_buffer;
extern void *g_frame_buffers[2];

void _bcopy(void *src, void *dst, s32 n);
void osViSetSpecialFeatures(u32 func);
void osViBlack(s32 active);
void osCreateThread(OSThread *t, s32 id, void (*entry)(void *), void *arg, void *sp, s32 pri);
void osStartThread(OSThread *t);
OSMesgQueue *RR_schedGetGfxQ(Sched *sc);
void RR_envColorBlack(void);
void RR_primColorClear(void);
void RR_frameBegin(void);
void RR_frameEnd(void);
u32 RR_geometryModeStart(void);

void RR_videoInit(void) {
    s32 i;

    if (osTvType == 0) {
        for (;;) {
        }
    }
    if (osTvType == 1) {
        g_vi_mode_index = 0;
    } else {
        g_vi_mode_index = 28;
    }
    _bcopy(&osViModeTable[g_vi_mode_index], &g_vi_mode_copy, sizeof(OSViMode));
    for (i = 0; i < 2; i++) {
        OSTask *task = &g_gfx_tasks[i];

        task->dram_stack = g_rsp_stack;
        task->output_buff = g_rsp_output;
        task->output_buff_size = g_rsp_output_end;
    }
    g_vi_mode = &g_vi_mode_copy;
    g_screen_width_wanted = g_screen_width = 320;
    g_screen_height_wanted = g_screen_height = 240;
    g_ui_scale_x = 1.0f;
    g_ui_scale_y = 1.0f;
    g_vi_mode->com.width = 320;
    g_vi_mode->com.x_scale = g_screen_width / 640.0 * 1024.0;
    g_vi_mode->fld[0].origin = g_screen_width * 2;
    g_vi_mode->fld[0].y_scale = g_screen_height / 240.0 * 1024.0;
    g_vi_mode->fld[1].origin = g_screen_width * 2;
    g_vi_mode->fld[1].y_scale = g_screen_height / 240.0 * 1024.0;
    osViSetMode(g_vi_mode);
    osViSetSpecialFeatures(0x42);
    osCreateMesgQueue(&g_gfx_done_queue, g_gfx_done_buf, 2);
}

void RR_screenSet320x240(void) {
    if (g_screen_width_max >= 320.0f) {
        g_screen_width_wanted = 320;
        g_screen_height_wanted = 240;
    } else {
        g_screen_width_wanted = g_screen_width_max;
        g_screen_height_wanted = g_screen_height_max;
    }
    g_screen_full_height = 1;
    g_letterbox_rows_wanted = 0;
    g_race_half_steps = 0;
}

void RR_screenSet512x150(void) {
    if (g_screen_width_max >= 512) {
        g_screen_width_wanted = 512;
        g_screen_height_wanted = 150;
        g_screen_full_height = 0;
        g_letterbox_rows_wanted = 45;
        g_race_half_steps = 0;
    }
}

void RR_screenSet640x120(void) {
    if (g_screen_width_max >= 640) {
        g_screen_width_wanted = 640;
        g_screen_height_wanted = 120;
        g_screen_full_height = 0;
        g_letterbox_rows_wanted = 60;
        g_race_half_steps = 0;
    }
}

void RR_screenSet512x240(void) {
    if (g_screen_width_max >= 512) {
        g_screen_width_wanted = 512;
        g_screen_height_wanted = 240;
        g_screen_full_height = 1;
        g_letterbox_rows_wanted = 0;
        g_race_half_steps = 0;
    }
}

void RR_renderThread(void *arg) {
    for (;;) {
        osRecvMesg(&g_render_go_queue, NULL, 1);
        RR_frameBegin();
        g_state_table[g_state].render();
        if (g_cheats[CHEAT_13] != 0) {
            RR_heapBarDraw(0);
            RR_heapBarDraw(1);
            RR_heapBarDraw(2);
            RR_heapBarDraw(3);
            RR_heapBarDraw(4);
            RR_heapBarDraw(5);
            RR_heapBarDraw(6);
        }
        RR_frameEnd();
        osSendMesg(&g_render_done_queue, NULL, 0);
    }
}

void RR_renderThreadStart(void) {
    osCreateMesgQueue(&g_render_go_queue, g_render_go_buf, 1);
    osCreateMesgQueue(&g_render_done_queue, g_render_done_buf, 1);
    osCreateThread(&g_render_thread, 0x13, RR_renderThread, NULL, &g_render_stack[0x400], 20);
    osStartThread(&g_render_thread);
}

// Begins a frame.
void RR_frameBegin(void) {
    Gfx *gfx;

    g_frames_begun++;
    if (g_state == 1 || g_state == 57 || g_state == 32) {
        g_fog_col_red = g_fog_col_green = g_fog_col_blue = 0;
    } else {
        g_fog_col_red = 123;
        g_fog_col_green = 140;
        g_fog_col_blue = 206;
    }
    if (g_gfx_waits_to_skip != 0) {
        g_gfx_waits_to_skip--;
    } else if (g_frame_not_sent == 0) {
        osRecvMesg(&g_gfx_done_queue, NULL, 1);
    } else {
        g_frame_not_sent = 0;
        if (g_frames_to_skip != 0) {
            g_frames_to_skip--;
        }
    }
    g_mtx_count = 0;
    g_frame_gfx = g_gfx_lists[g_gfx_buffer];
    g_gfx_task = &g_gfx_tasks[g_gfx_buffer];
    g_frame_gfx->vp[g_view_current].vp.vscale[0] = g_screen_width << 1;
    g_frame_gfx->vp[g_view_current].vp.vscale[1] = g_screen_height << 1;
    g_frame_gfx->vp[g_view_current].vp.vscale[2] = 0x1FF;
    g_frame_gfx->vp[g_view_current].vp.vscale[3] = 0;
    g_frame_gfx->vp[g_view_current].vp.vtrans[0] = g_screen_width << 1;
    g_frame_gfx->vp[g_view_current].vp.vtrans[1] = g_screen_height << 1;
    g_frame_gfx->vp[g_view_current].vp.vtrans[2] = 0x1FF;
    g_frame_gfx->vp[g_view_current].vp.vtrans[3] = 0;
    g_gfx_head = g_frame_gfx->gfx;
    gCmd(g_gfx_head++, 0xDE000000, (u32)g_frame_start_list);
    // The hooks and colour setters below still write through g_gfx_head while gfx moves on.
    gfx = g_gfx_head;
    gCmd(gfx++, 0xFE000000, (u32)g_z_buffer + 0x80000000);
    switch (g_state) {
        case 9:
        case 10:
        case 13:
        case 14:
        case 18:
        case 19:
        case 23:
        case 24:
        case 28:
        case 29:
            if (g_split_screen == 0) {
                g_screen_setters[g_screen_mode]();
            } else {
                g_screen_setters[0]();
            }
            break;
        default:
            g_screen_setters[0]();
            break;
    }
    gCmd(gfx++, 0xDB060000, 0);
    gCmd(gfx++, 0xDB060008, (u32)g_frame_buffers[g_gfx_buffer] + 0x80000000);
    gCmd(gfx++, 0xDB06000C, (u32)g_z_buffer + 0x80000000);
    gSPViewport(gfx++, &g_frame_gfx->vp[g_view_current]);
    if (g_screen_width_wanted != g_screen_width || g_screen_height_wanted != g_screen_height || g_letterbox_rows != g_letterbox_rows_wanted) {
        if (g_screen_change_delay == 0 && g_resize_clear_frames == 0) {
            osViBlack(1);
            g_screen_change_delay = 8;
            g_resize_clear_frames = 4;
        }
        g_frames_to_skip = 1;
        g_black_frames = 15;
    }
    if (g_black_frames != 0) {
        if (--g_black_frames == 0) {
            osViBlack(0);
        }
    }
    if (g_screen_change_delay == 0 && g_resize_clear_frames != 0) {
        g_resize_clear_frames--;
        gDPSetScissor(gfx++, 0, 0, g_screen_width_max, g_screen_height_max);
        gCmd(gfx++, 0xE3000A01, 0x300000);
        gDPSetColorImage(gfx++, g_screen_width_max, g_frame_buffers[g_gfx_buffer]);
        gCmd(gfx++, 0xF7000000, 0x00010001);
        gDPFillRectangle(gfx++, 0, 0, g_screen_width_max - 1, g_screen_height_max - 1);
        gCmd(gfx++, 0xE3000A01, 0);
        g_letterbox_rows = g_letterbox_rows_wanted;
        g_screen_width = g_screen_width_wanted;
        g_screen_height = g_screen_height_wanted;
        g_ui_scale_x = g_screen_width / 320.0f;
        g_ui_scale_y = g_screen_height / 240.0f;
        g_vi_mode->com.width = g_screen_width;
        g_vi_mode->com.x_scale = g_screen_width / 640.0 * 1024.0;
        if (g_screen_full_height) {
            g_vi_mode->fld[0].origin = g_screen_width * 2;
            g_vi_mode->fld[0].y_scale = g_screen_height / 240.0 * 1024.0;
            g_vi_mode->fld[1].origin = g_screen_width * 2;
            g_vi_mode->fld[1].y_scale = g_screen_height / 240.0 * 1024.0;
        } else {
            g_vi_mode->fld[0].origin = g_screen_width * 2;
            g_vi_mode->fld[1].origin = g_screen_width * 2;
        }
        osViSetMode(g_vi_mode);
        osViBlack(1);
        osViSetSpecialFeatures(0x42);
    }
    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
    gCmd(gfx++, 0xE3000A01, 0x300000);
    gDPSetColorImage(gfx++, g_screen_width, (u16 *)g_z_buffer + g_letterbox_rows * g_screen_width);
    gCmd(gfx++, 0xFE000000, (u32)((u16 *)g_z_buffer + g_letterbox_rows * g_screen_width) + 0x80000000);
    gCmd(gfx++, 0xF7000000, 0xFFFCFFFC);
    gDPFillRectangle(gfx++, 0, 0, g_screen_width - 1, g_screen_height - 1);
    gDPSetColorImage(gfx++, g_screen_width, (u16 *)g_frame_buffers[g_gfx_buffer] + g_letterbox_rows * g_screen_width);
    gCmd(gfx++, 0xF7000000,
         (GPACK_RGBA5551(g_fog_col_red, g_fog_col_green, g_fog_col_blue, 1) << 16) |
             GPACK_RGBA5551(g_fog_col_red, g_fog_col_green, g_fog_col_blue, 1));
    gDPFillRectangle(gfx++, 0, 0, g_screen_width - 1, g_screen_height - 1);
    gCmd(gfx++, 0xE3000A01, 0x100000);
    g_combine_mode = 0;
    g_texture_loaded = NULL;
    D_8009CCB0--;
    g_view_basis_loaded = -1;
    gCmd(gfx++, 0xD9FFFFFF, RR_geometryModeStart());
    osViSetSpecialFeatures(0x50);
    gCmd(gfx++, 0xE3001801, 0);
    RR_envColorBlack();
    RR_primColorClear();
    gCmd(gfx++, 0xDB080000,
         SHIFTL((u32)(128000.0f / (g_fog_end - g_fog_start)), 16, 16) |
             SHIFTL((u32)((500.0f - g_fog_start) * 256.0f / (g_fog_end - g_fog_start)), 0, 16));
    gDPSetColor(gfx++, 0xF8, g_fog_col_red, g_fog_col_green, g_fog_col_blue, 255);
    g_gfx_head = gfx;
    D_800B08A0 = g_screen_width - 10;
    D_800B08A4 = g_screen_height - 10;
}

// Ends the frame's display list and sends it to the scheduler, unless it is too long.
void RR_frameEnd(void) {
    Gfx *gfx = g_gfx_head;
    s32 n;

    gCmd(gfx++, 0xE9000000, 0);
    gCmd(gfx++, 0xDF000000, 0);
    n = (s32)gfx - (s32)g_frame_gfx->gfx;
    n >>= 2;
    g_gfx_head = gfx;
    g_gfx_task->ucode_boot = rspbootTextStart;
    g_gfx_task->ucode_boot_size = rspbootTextEnd - rspbootTextStart;
    g_gfx_task->ucode = gspF3DEX2_NoN_fifoTextStart;
    g_gfx_task->ucode_data = gspF3DEX2_NoN_fifoDataStart;
    g_gfx_task->data_ptr = g_frame_gfx->gfx;
    if (n > g_gfx_count_max) {
        g_gfx_count_max = n;
    }
    if (g_gfx_list_size >= n && g_frames_to_skip == 0) {
        g_gfx_task->data_size = n * sizeof(Gfx);
        g_gfx_sched_tasks[g_gfx_buffer].unk0 = 0;
        g_gfx_sched_tasks[g_gfx_buffer].task = g_gfx_task;
        g_gfx_sched_tasks[g_gfx_buffer].flags = 0x19;
        g_gfx_sched_tasks[g_gfx_buffer].fb = g_frame_buffers[g_gfx_buffer];
        g_gfx_sched_tasks[g_gfx_buffer].msgQ = &g_gfx_done_queue;
        g_gfx_sched_tasks[g_gfx_buffer].msg = (OSMesg)g_gfx_buffer;
        osWritebackDCacheAll();
        osSendMesg(RR_schedGetGfxQ(&g_sched), &g_gfx_sched_tasks[g_gfx_buffer], 1);
    } else {
        osWritebackDCacheAll();
        g_frame_not_sent = 1;
    }
    if (g_screen_change_delay != 0) {
        osWritebackDCacheAll();
        g_screen_change_delay--;
    }
}

// Swaps the display-list buffers.
void RR_gfxBufferSwap(void) {
    g_gfx_buffer ^= 1;
}

// Variable frame rate: smooths the frame time t (seconds) into g_frame_dt and what follows from it.
void RR_frameDtSmooth(f32 t) {
    g_frame_dt_smooth = (g_frame_dt_smooth * 3.0f + t) * 0.25f;
    g_frame_dt = g_frame_dt_smooth;
    if (g_frame_dt > 0.0625f) {
        g_frame_dt = 0.0625f;
    }
    g_frame_dt_sq = g_frame_dt * g_frame_dt;
    g_frame_rate = 1.0f / g_frame_dt;
    g_frame_vblanks = g_frame_dt * 60.0f;
}

// The geometry mode every frame starts with.
u32 RR_geometryModeStart(void) {
    return g_geom_zbuffer + (g_geom_shade << 2) + (g_geom_smooth << 21) + (g_geom_cull_front << 9) + (g_geom_cull_back << 10) +
           (g_geom_lighting << 17) + (g_geom_fog << 16);
}
