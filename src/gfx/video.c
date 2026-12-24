// The render thread and the video mode (0x8000A060 - 0x8000B2CC). Each frame the game thread wakes
// RR_renderThread, which begins the display list (RR_frameBegin: waits for the previous task, sets
// the screen up and clears it), calls the state's render hook, and hands the list to the scheduler
// (RR_frameEnd).
#include "common.h"
#include "ultra.h"
#include "core/game_thread.h"
#include "core/main.h"
#include "core/mem_layout.h"
#include "core/profile.h"
#include "core/sched.h"
#include "core/state.h"
#include "gfx/color.h"
#include "gfx/model.h"
#include "gfx/video.h"
#include "gfx/view.h"
#include "menu/cheat.h"
#include "race/race_frame.h"
#include "world/link.h"

#define GPACK_RGBA5551(r, g, b, a) ((((r) << 8) & 0xF800) | (((g) << 3) & 0x7C0) | (((b) >> 2) & 0x3E) | ((a) & 1))

void RR_screenSet320x240(void);
void RR_screenSet512x150(void);
void RR_screenSet640x120(void);
void RR_screenSet512x240(void);

// libultra's names. Index in osViModeTable: 320 wide, for NTSC and for Brazil's MPAL.
#define OS_VI_NTSC_LPN1 0
#define OS_VI_MPAL_LPN1 28

// osViSetSpecialFeatures.
#define OS_VI_GAMMA_OFF 0x2
#define OS_VI_DIVOT_ON 0x10                 // mends single wrong pixels at smooth edges
#define OS_VI_DITHER_FILTER_ON 0x40


static s32 s_vi_mode_index = OS_VI_NTSC_LPN1;   // the mode we start from
s32 g_gfx_buffer = 0;
f32 g_frame_dt = 1.0f / 30.0f;
f32 g_frame_dt_sq = 0.0011111111f;      // (1/30)^2
f32 g_frame_vblanks = 2.0f;
f32 g_frame_rate = 30.0f;

// The graphics task per frame buffer. What is NULL here is set by RR_videoInit and RR_frameEnd.
static OSTask s_gfx_tasks[2] = {
    {
        M_GFXTASK, 0,                   // type; flags
        NULL, 0,                        // boot code and its size
        NULL, 0x1000,                   // microcode
        NULL, 0x800,                    // its data
        NULL, 0x400,                    // matrix stack
        NULL, NULL,                     // output buffer and its end
        NULL, 0,                        // display list
        g_rsp_yield_data, sizeof(g_rsp_yield_data),
    },
    {
        M_GFXTASK, 0,
        NULL, 0,
        NULL, 0x1000,
        NULL, 0x800,
        NULL, 0x400,
        NULL, NULL,
        NULL, 0,
        g_rsp_yield_data, sizeof(g_rsp_yield_data),
    },
};
static OSTask *s_gfx_task = s_gfx_tasks;
u16 g_screen_full_height = 1;
static s32 s_letterbox_rows_wanted = 0; // rows skipped at the top of the screen
static s32 s_letterbox_rows = 0;        // the same, as now shown
static s32 s_unused_8009CC48 = 0;
s32 g_frames_to_skip = 0;
s32 g_screen_mode = RESOLUTION_NORMAL;
u32 g_resolution = RESOLUTION_NORMAL;
s32 g_brightness = 5;

// By RESOLUTION_ number.
static void (*s_screen_setters[4])(void) = {
    RR_screenSet320x240,
    RR_screenSet512x150,
    RR_screenSet640x120,
    RR_screenSet512x240,
};
static s32 s_unused_8009CC6C = 40;
static f32 s_unused_8009CC70 = 0.5f;
static s32 s_unused_8009CC74[6] = {20, 200, 50, 60, 200, 40};
static f32 s_fog_start = 996.0f;
static f32 s_fog_end = 1000.0f;
static s16 s_unused_8009CC94[4] = {1, 0, 1, 0};

// The colour the screen is cleared to, also the fog colour. (Their names matter: the compiler hands
// out stack slots for their addresses in the order of a hash of the names.)
static s32 s_frame_fog_red = 123;
static s32 s_frame_fog_green = 140;
static s32 s_frame_fog_blue = 206;
static u16 s_gfx_waits_to_skip = 2;     // frames before the first wait for the graphics task
static s32 s_frames_begun = 0;
static s32 s_frame_countdown = 10;      // one less each frame, never read
s32 g_screen_change_delay = 0;

// Render state every frame starts with.
static Gfx s_frame_start_list[] = {
    gsDPPipeSync(),
    gsDPSetCycleType(G_CYC_1CYCLE),
    gsDPPipelineMode(G_PM_NPRIMITIVE),
    gsDPSetTextureLOD(G_TL_TILE),
    gsDPSetTextureLUT(G_TT_NONE),
    gsDPSetTextureDetail(G_TD_CLAMP),
    gsDPSetTexturePersp(G_TP_PERSP),
    gsDPSetTextureFilter(G_TF_BILERP),
    gsDPSetTextureConvert(G_TC_FILT),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsDPSetCombineKey(G_CK_NONE),
    gsDPSetAlphaCompare(G_AC_NONE),
    gsDPSetRenderMode(G_RM_OPA_SURF, G_RM_OPA_SURF2),
    gsDPSetDepthSource(G_ZS_PIXEL),
    gsDPSetColorDither(G_CD_DISABLE),
    gsSPClearGeometryMode(G_SHADE | G_SHADING_SMOOTH | G_CULL_BOTH | G_FOG | G_LIGHTING | G_TEXTURE_GEN |
                          G_TEXTURE_GEN_LINEAR | G_LOD),
    gsSPTexture(0, 0, G_OFF),
    gsSPClipRatio(2),
    gsSPEndDisplayList(),
};
static s32 s_frame_not_sent = 0;        // 1: the last frame wasn't sent
s32 g_resize_clear_frames = 0;
s32 g_black_frames = 0;
static s32 s_gfx_count_max = 0;         // longest display list so far, in words of 4 bytes
static f32 s_frame_dt_smooth = 1.0f / 30.0f;

// The geometry mode a frame starts with, 1: on (and g_geom_lighting).
static u16 s_geom_zbuffer = 1;
static u16 s_geom_shade = 1;
static u16 s_geom_smooth = 1;
static u16 s_geom_cull_front = 1;
static u16 s_geom_cull_back = 0;
static u16 s_unused_8009CD86 = 1;
static u16 s_geom_fog = 1;

OSMesgQueue g_pi_dma_queue;
static OSMesgQueue s_gfx_done_queue;    // graphics task done
Gfx *g_gfx_head;
void *g_gfx_lists[2];
OSMesg g_pi_dma_msgs[1];
static s32 s_unused_800AC668[4];
static OSMesg s_gfx_done_buf[2];
static s32 s_unused_800AC680[70];
Sched g_sched;
static OSViMode *s_vi_mode;
static OSThread s_render_thread;
static u64 s_render_stack[0x400];
OSMesgQueue g_render_go_queue;
f32 g_ui_scale_x;
f32 g_ui_scale_y;
static OSMesg s_render_go_buf[1];
static s32 s_screen_width_wanted;
static s32 s_screen_height_wanted;
static s32 s_unused_800B07E8[2];
OSMesgQueue g_render_done_queue;
s32 g_screen_width;
s32 g_screen_height;
u32 g_mtx_count;
static SchedTask s_gfx_sched_tasks[2];
static OSMesg s_render_done_buf[1];
static OSViMode s_vi_mode_copy;
static s32 s_screen_right;              // the last pixel but 10, never read
static s32 s_screen_bottom;

void RR_frameBegin(void);
void RR_frameEnd(void);
u32 RR_geometryModeStart(void);

// Start-up: the video mode for the TV and the graphics tasks. The game does not run on a PAL console.
void RR_videoInit(void) {
    s32 i;

    if (osTvType == OS_TV_PAL) {
        for (;;) {
        }
    }
    if (osTvType == OS_TV_NTSC) {
        s_vi_mode_index = OS_VI_NTSC_LPN1;
    } else {
        s_vi_mode_index = OS_VI_MPAL_LPN1;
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
    osViSetSpecialFeatures(OS_VI_GAMMA_OFF | OS_VI_DITHER_FILTER_ON);
    osCreateMesgQueue(&s_gfx_done_queue, s_gfx_done_buf, 2);
}

// The screen sizes, by RESOLUTION_ number. They only say what is wanted; RR_frameBegin makes the change. The larger
// ones do nothing without the memory for them.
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

// The render thread: a frame each time the game thread says go.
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
            RR_heapBarDraw(6);      // there is no such heap: draws nothing
        }
        RR_frameEnd();
        osSendMesg(&g_render_done_queue, NULL, OS_MESG_NOBLOCK);
    }
}

// Starts the render thread and makes the queues between it and the game thread.
void RR_renderThreadStart(void) {
    osCreateMesgQueue(&g_render_go_queue, s_render_go_buf, 1);
    osCreateMesgQueue(&g_render_done_queue, s_render_done_buf, 1);
    osCreateThread(&s_render_thread, 0x13, RR_renderThread, NULL, &s_render_stack[0x400], 20);
    osStartThread(&s_render_thread);
}

// Begins a frame: waits until the RSP is done with the last one, then starts the display list and clears the screen.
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
    // Wait for the last graphics task, if there was one.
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
    // Start the display list: the viewport of the whole screen (in quarter pixels), then the usual render state.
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
    gSPDisplayList(g_gfx_head++, s_frame_start_list);
    // The hooks and colour setters below still write through g_gfx_head while gfx moves on.
    gfx = g_gfx_head;
    gDPSetDepthImage(gfx++, g_z_buffer);
    // Only races with one view use the resolution from the options.
    switch (g_state) {
        case GAME_STATE_ATTRACT_RACE:
        case GAME_STATE_ATTRACT_COUNTDOWN:
        case 13:    // unused states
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
    gSPSegment(gfx++, 0, 0);
    gSPSegment(gfx++, SEGMENT_FRAME_BUFFER, (u32)g_frame_buffers[g_gfx_buffer] + 0x80000000);
    gSPSegment(gfx++, SEGMENT_Z_BUFFER, (u32)g_z_buffer + 0x80000000);
    gSPViewport(gfx++, &g_frame_gfx->vp[g_view_current]);
    // A new screen size: black for a while, and the frame buffers cleared before it is set.
    if (s_screen_width_wanted != g_screen_width || s_screen_height_wanted != g_screen_height ||
        s_letterbox_rows != s_letterbox_rows_wanted) {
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
        gDPSetCycleType(gfx++, G_CYC_FILL);
        gDPSetColorImage(gfx++, g_screen_width_max, g_frame_buffers[g_gfx_buffer]);
        gDPSetFillColor(gfx++, FILL_BLACK);
        gDPFillRectangle(gfx++, 0, 0, g_screen_width_max - 1, g_screen_height_max - 1);
        gDPSetCycleType(gfx++, G_CYC_1CYCLE);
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
        osViSetSpecialFeatures(OS_VI_GAMMA_OFF | OS_VI_DITHER_FILTER_ON);
    }
    // Clear the depth buffer and the picture.
    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
    gDPSetCycleType(gfx++, G_CYC_FILL);
    gDPSetColorImage(gfx++, g_screen_width, (u16 *)g_z_buffer + s_letterbox_rows * g_screen_width);
    gDPSetDepthImage(gfx++, (u16 *)g_z_buffer + s_letterbox_rows * g_screen_width);
    gDPSetFillColor(gfx++, FILL_DEPTH_FAR);
    gDPFillRectangle(gfx++, 0, 0, g_screen_width - 1, g_screen_height - 1);
    gDPSetColorImage(gfx++, g_screen_width, (u16 *)g_frame_buffers[g_gfx_buffer] + s_letterbox_rows * g_screen_width);
    gDPSetFillColor(gfx++, GPACK_RGBA5551(s_frame_fog_red, s_frame_fog_green, s_frame_fog_blue, 1));
    gDPFillRectangle(gfx++, 0, 0, g_screen_width - 1, g_screen_height - 1);
    // The state the models are drawn with, and the fog.
    gDPSetCycleType(gfx++, G_CYC_2CYCLE);
    g_combine_mode = COMBINE_MODE_NONE;
    g_texture_loaded = NULL;
    s_frame_countdown--;
    g_view_basis_loaded = -1;
    gSPSetGeometryMode(gfx++, RR_geometryModeStart());
    osViSetSpecialFeatures(OS_VI_DIVOT_ON | OS_VI_DITHER_FILTER_ON);
    gDPSetColorDither(gfx++, G_CD_MAGICSQ);
    RR_envColorBlack();
    RR_primColorClear();
    gSPFogPosition(gfx++, s_fog_start, s_fog_end);
    gDPSetFogColor(gfx++, s_frame_fog_red, s_frame_fog_green, s_frame_fog_blue, 255);
    g_gfx_head = gfx;
    s_screen_right = g_screen_width - 10;
    s_screen_bottom = g_screen_height - 10;
}

// Ends the frame's display list and sends it to the scheduler, unless it is too long.
// ROM quirk: the length is in words, two to a command, but is used as a number of commands: a list counts as too long
// when it is half as long as there is room for, and data_size is twice what it should be.
void RR_frameEnd(void) {
    Gfx *gfx = g_gfx_head;
    s32 words;

    gDPFullSync(gfx++);
    gSPEndDisplayList(gfx++);
    words = (s32)gfx - (s32)g_frame_gfx->gfx;
    words >>= 2;
    g_gfx_head = gfx;
    s_gfx_task->ucode_boot = rspbootTextStart;
    s_gfx_task->ucode_boot_size = rspbootTextEnd - rspbootTextStart;
    s_gfx_task->ucode = gspF3DEX2_NoN_fifoTextStart;
    s_gfx_task->ucode_data = gspF3DEX2_NoN_fifoDataStart;
    s_gfx_task->data_ptr = g_frame_gfx->gfx;
    if (words > s_gfx_count_max) {
        s_gfx_count_max = words;
    }
    if (g_gfx_list_size >= words && g_frames_to_skip == 0) {
        s_gfx_task->data_size = words * sizeof(Gfx);
        s_gfx_sched_tasks[g_gfx_buffer].unused = 0;
        s_gfx_sched_tasks[g_gfx_buffer].task = s_gfx_task;
        s_gfx_sched_tasks[g_gfx_buffer].flags =
            SCHED_TASK_MSG_AFTER_RSP | SCHED_TASK_WAIT_RDP | SCHED_TASK_SWAP;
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
void RR_frameDtSmooth(f32 frame_time) {
    s_frame_dt_smooth = (s_frame_dt_smooth * 3.0f + frame_time) * 0.25f;
    g_frame_dt = s_frame_dt_smooth;
    if (g_frame_dt > 0.0625f) {
        g_frame_dt = 0.0625f;
    }
    g_frame_dt_sq = g_frame_dt * g_frame_dt;
    g_frame_rate = 1.0f / g_frame_dt;
    g_frame_vblanks = g_frame_dt * 60.0f;
}

// The geometry mode every frame starts with: the shifts put each switch in the place of its G_ bit (gfx.h).
u32 RR_geometryModeStart(void) {
    return s_geom_zbuffer + (s_geom_shade << 2) + (s_geom_smooth << 21) + (s_geom_cull_front << 9) +
           (s_geom_cull_back << 10) + (g_geom_lighting << 17) + (s_geom_fog << 16);
}
