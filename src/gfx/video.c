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

extern s32 s_vi_mode_index;              // the mode we start from: 0 NTSC, 28 MPAL
extern s32 g_gfx_buffer;
extern f32 g_frame_vblanks;
extern OSTask s_gfx_tasks[2];        // graphics task per frame buffer
extern OSTask *s_gfx_task;
extern u16 g_screen_full_height;              // 1: the rows fill the TV's height, 0: letterboxed
extern s32 s_letterbox_rows_wanted;              // rows skipped at the top of the screen
extern s32 s_letterbox_rows;              // the same, as now shown
extern s32 g_frames_to_skip;              // frames whose display list isn't sent
extern s32 g_screen_mode;              // screen size used by one-view races
extern void (*s_screen_setters[4])(void);
extern f32 s_fog_start;
extern f32 s_fog_end;
// The colour the screen is cleared to, also the fog colour. (Their names matter: the compiler hands
// out stack slots for their addresses in the order of a hash of the names.)
extern s32 s_frame_fog_red;
extern s32 s_frame_fog_green;
extern s32 s_frame_fog_blue;
extern u16 s_gfx_waits_to_skip;              // frames before the first wait for the graphics task
extern s32 s_frames_begun;
extern s32 D_8009CCB0;
extern s32 g_screen_change_delay;              // frames until a new screen size is set
extern Gfx s_frame_start_list[];            // render state every frame starts with
extern s32 s_frame_not_sent;              // 1: the last frame wasn't sent
extern s32 g_resize_clear_frames;              // frames left of clearing the frame buffers for the new size
extern s32 g_black_frames;              // frames left to stay black
extern s32 s_gfx_count_max;              // longest display list so far
extern f32 s_frame_dt_smooth;
extern u16 s_geom_zbuffer;              // geometry mode bits
extern u16 s_geom_shade;
extern u16 s_geom_smooth;
extern u16 s_geom_cull_front;
extern u16 s_geom_cull_back;
extern u16 s_geom_fog;
extern u16 s_geom_lighting;
extern s32 g_view_basis_loaded;
extern s32 g_split_screen;
extern u16 g_race_half_steps;
extern OSMesgQueue s_gfx_done_queue;      // graphics task done
extern void *g_gfx_lists[2];
extern OSMesg s_gfx_done_buf[2];
extern Sched g_sched;
extern OSViMode *s_vi_mode;
extern OSThread s_render_thread;
extern u64 s_render_stack[0x400];
extern OSMesgQueue g_render_go_queue;      // game thread to render thread: go
extern f32 g_ui_scale_x;
extern f32 g_ui_scale_y;
extern OSMesg s_render_go_buf[1];
extern s32 s_screen_width_wanted;
extern s32 s_screen_height_wanted;
extern OSMesgQueue g_render_done_queue;      // render thread to game thread: done
extern s32 g_screen_width;
extern s32 g_screen_height;
extern u32 g_mtx_count;
extern SchedTask s_gfx_sched_tasks[2];
extern OSMesg s_render_done_buf[1];
extern OSViMode s_vi_mode_copy;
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

    if (osTvType == OS_TV_PAL) {
        for (;;) {
        }
    }
    if (osTvType == OS_TV_NTSC) {
        s_vi_mode_index = 0;
    } else {
        s_vi_mode_index = 28;
    }
    _bcopy(&osViModeTable[s_vi_mode_index], &s_vi_mode_copy, sizeof(OSViMode));
    for (i = 0; i < 2; i++) {
        OSTask *task = &s_gfx_tasks[i];

        task->dram_stack = g_rsp_stack;
        task->output_buff = g_rsp_output;
        task->output_buff_size = g_rsp_output_end;
    }
    s_vi_mode = &s_vi_mode_copy;
    s_screen_width_wanted = g_screen_width = 320;
    s_screen_height_wanted = g_screen_height = 240;
    g_ui_scale_x = 1.0f;
    g_ui_scale_y = 1.0f;
    s_vi_mode->com.width = 320;
    s_vi_mode->com.x_scale = g_screen_width / 640.0 * 1024.0;
    s_vi_mode->fld[0].origin = g_screen_width * 2;
    s_vi_mode->fld[0].y_scale = g_screen_height / 240.0 * 1024.0;
    s_vi_mode->fld[1].origin = g_screen_width * 2;
    s_vi_mode->fld[1].y_scale = g_screen_height / 240.0 * 1024.0;
    osViSetMode(s_vi_mode);
    osViSetSpecialFeatures(0x42);
    osCreateMesgQueue(&s_gfx_done_queue, s_gfx_done_buf, 2);
}

void RR_screenSet320x240(void) {
    if (g_screen_width_max >= 320.0f) {
        s_screen_width_wanted = 320;
        s_screen_height_wanted = 240;
    } else {
        s_screen_width_wanted = g_screen_width_max;
        s_screen_height_wanted = g_screen_height_max;
    }
    g_screen_full_height = 1;
    s_letterbox_rows_wanted = 0;
    g_race_half_steps = 0;
}

void RR_screenSet512x150(void) {
    if (g_screen_width_max >= 512) {
        s_screen_width_wanted = 512;
        s_screen_height_wanted = 150;
        g_screen_full_height = 0;
        s_letterbox_rows_wanted = 45;
        g_race_half_steps = 0;
    }
}

void RR_screenSet640x120(void) {
    if (g_screen_width_max >= 640) {
        s_screen_width_wanted = 640;
        s_screen_height_wanted = 120;
        g_screen_full_height = 0;
        s_letterbox_rows_wanted = 60;
        g_race_half_steps = 0;
    }
}

void RR_screenSet512x240(void) {
    if (g_screen_width_max >= 512) {
        s_screen_width_wanted = 512;
        s_screen_height_wanted = 240;
        g_screen_full_height = 1;
        s_letterbox_rows_wanted = 0;
        g_race_half_steps = 0;
    }
}

void RR_renderThread(void *arg) {
    for (;;) {
        osRecvMesg(&g_render_go_queue, NULL, OS_MESG_BLOCK);
        RR_frameBegin();
        g_state_table[g_state].render();
        if (g_cheats[CHEAT_DEBUG_BARS] != 0) {
            RR_heapBarDraw(HEAP_GENERAL);
            RR_heapBarDraw(HEAP_CELLS);
            RR_heapBarDraw(HEAP_CELL_LISTS);
            RR_heapBarDraw(HEAP_TEXTURES);
            RR_heapBarDraw(HEAP_SCENERY);
            RR_heapBarDraw(HEAP_MODELS);
            RR_heapBarDraw(6);
        }
        RR_frameEnd();
        osSendMesg(&g_render_done_queue, NULL, OS_MESG_NOBLOCK);
    }
}

void RR_renderThreadStart(void) {
    osCreateMesgQueue(&g_render_go_queue, s_render_go_buf, 1);
    osCreateMesgQueue(&g_render_done_queue, s_render_done_buf, 1);
    osCreateThread(&s_render_thread, 0x13, RR_renderThread, NULL, &s_render_stack[0x400], 20);
    osStartThread(&s_render_thread);
}

// Begins a frame.
void RR_frameBegin(void) {
    Gfx *gfx;

    s_frames_begun++;
    if (g_state == GAME_STATE_TITLE || g_state == GAME_STATE_TRANSITION || g_state == GAME_STATE_MAIN_MENU) {
        s_frame_fog_red = s_frame_fog_green = s_frame_fog_blue = 0;
    } else {
        s_frame_fog_red = 123;
        s_frame_fog_green = 140;
        s_frame_fog_blue = 206;
    }
    if (s_gfx_waits_to_skip != 0) {
        s_gfx_waits_to_skip--;
    } else if (s_frame_not_sent == 0) {
        osRecvMesg(&s_gfx_done_queue, NULL, OS_MESG_BLOCK);
    } else {
        s_frame_not_sent = 0;
        if (g_frames_to_skip != 0) {
            g_frames_to_skip--;
        }
    }
    g_mtx_count = 0;
    g_frame_gfx = g_gfx_lists[g_gfx_buffer];
    s_gfx_task = &s_gfx_tasks[g_gfx_buffer];
    g_frame_gfx->vp[g_view_current].vp.vscale[0] = g_screen_width << 1;
    g_frame_gfx->vp[g_view_current].vp.vscale[1] = g_screen_height << 1;
    g_frame_gfx->vp[g_view_current].vp.vscale[2] = 0x1FF;
    g_frame_gfx->vp[g_view_current].vp.vscale[3] = 0;
    g_frame_gfx->vp[g_view_current].vp.vtrans[0] = g_screen_width << 1;
    g_frame_gfx->vp[g_view_current].vp.vtrans[1] = g_screen_height << 1;
    g_frame_gfx->vp[g_view_current].vp.vtrans[2] = 0x1FF;
    g_frame_gfx->vp[g_view_current].vp.vtrans[3] = 0;
    g_gfx_head = g_frame_gfx->gfx;
    gCmd(g_gfx_head++, 0xDE000000, (u32)s_frame_start_list);
    // The hooks and colour setters below still write through g_gfx_head while gfx moves on.
    gfx = g_gfx_head;
    gCmd(gfx++, 0xFE000000, (u32)g_z_buffer + 0x80000000);
    switch (g_state) {
        case GAME_STATE_ATTRACT_RACE:
        case GAME_STATE_ATTRACT_COUNTDOWN:
        case 13:
        case 14:
        case GAME_STATE_SINGLE_RACE:
        case GAME_STATE_SINGLE_COUNTDOWN:
        case GAME_STATE_LEVEL_RACE:
        case GAME_STATE_LEVEL_COUNTDOWN:
        case GAME_STATE_MULTI_RACE:
        case GAME_STATE_MULTI_COUNTDOWN:
            if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
                s_screen_setters[g_screen_mode]();
            } else {
                s_screen_setters[RESOLUTION_NORMAL]();
            }
            break;
        default:
            s_screen_setters[RESOLUTION_NORMAL]();
            break;
    }
    gCmd(gfx++, 0xDB060000, 0);
    gCmd(gfx++, 0xDB060008, (u32)g_frame_buffers[g_gfx_buffer] + 0x80000000);
    gCmd(gfx++, 0xDB06000C, (u32)g_z_buffer + 0x80000000);
    gSPViewport(gfx++, &g_frame_gfx->vp[g_view_current]);
    if (s_screen_width_wanted != g_screen_width || s_screen_height_wanted != g_screen_height || s_letterbox_rows != s_letterbox_rows_wanted) {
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
        s_letterbox_rows = s_letterbox_rows_wanted;
        g_screen_width = s_screen_width_wanted;
        g_screen_height = s_screen_height_wanted;
        g_ui_scale_x = g_screen_width / 320.0f;
        g_ui_scale_y = g_screen_height / 240.0f;
        s_vi_mode->com.width = g_screen_width;
        s_vi_mode->com.x_scale = g_screen_width / 640.0 * 1024.0;
        if (g_screen_full_height) {
            s_vi_mode->fld[0].origin = g_screen_width * 2;
            s_vi_mode->fld[0].y_scale = g_screen_height / 240.0 * 1024.0;
            s_vi_mode->fld[1].origin = g_screen_width * 2;
            s_vi_mode->fld[1].y_scale = g_screen_height / 240.0 * 1024.0;
        } else {
            s_vi_mode->fld[0].origin = g_screen_width * 2;
            s_vi_mode->fld[1].origin = g_screen_width * 2;
        }
        osViSetMode(s_vi_mode);
        osViBlack(1);
        osViSetSpecialFeatures(0x42);
    }
    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
    gCmd(gfx++, 0xE3000A01, 0x300000);
    gDPSetColorImage(gfx++, g_screen_width, (u16 *)g_z_buffer + s_letterbox_rows * g_screen_width);
    gCmd(gfx++, 0xFE000000, (u32)((u16 *)g_z_buffer + s_letterbox_rows * g_screen_width) + 0x80000000);
    gCmd(gfx++, 0xF7000000, 0xFFFCFFFC);
    gDPFillRectangle(gfx++, 0, 0, g_screen_width - 1, g_screen_height - 1);
    gDPSetColorImage(gfx++, g_screen_width, (u16 *)g_frame_buffers[g_gfx_buffer] + s_letterbox_rows * g_screen_width);
    gCmd(gfx++, 0xF7000000,
         (GPACK_RGBA5551(s_frame_fog_red, s_frame_fog_green, s_frame_fog_blue, 1) << 16) |
             GPACK_RGBA5551(s_frame_fog_red, s_frame_fog_green, s_frame_fog_blue, 1));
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
         SHIFTL((u32)(128000.0f / (s_fog_end - s_fog_start)), 16, 16) |
             SHIFTL((u32)((500.0f - s_fog_start) * 256.0f / (s_fog_end - s_fog_start)), 0, 16));
    gDPSetColor(gfx++, 0xF8, s_frame_fog_red, s_frame_fog_green, s_frame_fog_blue, 255);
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
    s_gfx_task->ucode_boot = rspbootTextStart;
    s_gfx_task->ucode_boot_size = rspbootTextEnd - rspbootTextStart;
    s_gfx_task->ucode = gspF3DEX2_NoN_fifoTextStart;
    s_gfx_task->ucode_data = gspF3DEX2_NoN_fifoDataStart;
    s_gfx_task->data_ptr = g_frame_gfx->gfx;
    if (n > s_gfx_count_max) {
        s_gfx_count_max = n;
    }
    if (g_gfx_list_size >= n && g_frames_to_skip == 0) {
        s_gfx_task->data_size = n * sizeof(Gfx);
        s_gfx_sched_tasks[g_gfx_buffer].unk0 = 0;
        s_gfx_sched_tasks[g_gfx_buffer].task = s_gfx_task;
        s_gfx_sched_tasks[g_gfx_buffer].flags = 0x19;
        s_gfx_sched_tasks[g_gfx_buffer].fb = g_frame_buffers[g_gfx_buffer];
        s_gfx_sched_tasks[g_gfx_buffer].msgQ = &s_gfx_done_queue;
        s_gfx_sched_tasks[g_gfx_buffer].msg = (OSMesg)g_gfx_buffer;
        osWritebackDCacheAll();
        osSendMesg(RR_schedGetGfxQ(&g_sched), &s_gfx_sched_tasks[g_gfx_buffer], OS_MESG_BLOCK);
    } else {
        osWritebackDCacheAll();
        s_frame_not_sent = 1;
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
    s_frame_dt_smooth = (s_frame_dt_smooth * 3.0f + t) * 0.25f;
    g_frame_dt = s_frame_dt_smooth;
    if (g_frame_dt > 0.0625f) {
        g_frame_dt = 0.0625f;
    }
    g_frame_dt_sq = g_frame_dt * g_frame_dt;
    g_frame_rate = 1.0f / g_frame_dt;
    g_frame_vblanks = g_frame_dt * 60.0f;
}

// The geometry mode every frame starts with.
u32 RR_geometryModeStart(void) {
    return s_geom_zbuffer + (s_geom_shade << 2) + (s_geom_smooth << 21) + (s_geom_cull_front << 9) + (s_geom_cull_back << 10) +
           (s_geom_lighting << 17) + (s_geom_fog << 16);
}
