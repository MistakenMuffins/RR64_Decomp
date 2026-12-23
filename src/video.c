// The render thread and the video mode (0x8000A060 - 0x8000B2CC). Each frame the game thread wakes
// RR_renderThread, which begins the display list (func_8000A550: waits for the previous task, sets
// the screen up and clears it), calls the state's render hook, and hands the list to the scheduler
// (func_8000B00C).
#include "common.h"
#include "body.h"
#include "gfx.h"
#include "sched.h"
#include "state.h"
#include "video.h"

#define GPACK_RGBA5551(r, g, b, a) ((((r) << 8) & 0xF800) | (((g) << 3) & 0x7C0) | (((b) >> 2) & 0x3E) | ((a) & 1))

extern u32 osTvType;
extern OSViMode D_800A8880[];       // libultra's table of video modes
extern u8 D_8007E8F0[];             // rspboot
extern u8 D_8007E8F0_end[];         // and its end (same address as the next)
extern u8 D_8007E9C0[];             // the graphics microcode
extern u8 D_800A7AB0[];             // and its data

extern s32 D_8009CBA0;              // the mode we start from: 0 NTSC, 28 MPAL
extern s32 g_gfx_buffer;
extern f32 D_8009CBB0;
extern OSTask D_8009CBB8[2];        // graphics task per frame buffer
extern OSTask *D_8009CC38;
extern u16 D_8009CC3C;              // 1: interlaced mode set-up also scales y
extern s32 D_8009CC40;              // rows skipped at the top of the screen (letterbox)
extern s32 D_8009CC44;              // the same, as now shown
extern s32 D_8009CC4C;              // frames to skip
extern s32 D_8009CC50;              // screen size used by one-view races
extern void (*D_8009CC5C[4])(void); // sets a screen size
extern f32 D_8009CC8C;              // fog starts
extern f32 D_8009CC90;              // fog ends
// The colour the screen is cleared to, also the fog colour. (Their names matter: the compiler hands
// out stack slots for their addresses in the order of a hash of the names.)
extern s32 g_fog_col_red;
extern s32 g_fog_col_green;
extern s32 g_fog_col_blue;
extern u16 D_8009CCA8;              // frames before the first wait for the graphics task
extern s32 D_8009CCAC;              // frames begun
extern s32 D_8009CCB0;
extern s32 D_8009CCB4;              // frames until a new screen size is set
extern Gfx D_8009CCB8[];            // render state every frame starts with
extern s32 D_8009CD68;              // 1: the last frame wasn't sent
extern s32 D_8009CD6C;              // frames left with the new size to set
extern s32 D_8009CD70;              // frames left to stay black
extern s32 D_8009CD74;              // longest display list so far
extern f32 D_8009CD78;              // smoothed frame time
extern u16 D_8009CD7C;              // geometry mode bits
extern u16 D_8009CD7E;
extern u16 D_8009CD80;
extern u16 D_8009CD82;
extern u16 D_8009CD84;
extern u16 D_8009CD88;
extern u16 D_8009DCD0;
extern s32 D_8009DB2C;
extern s32 D_8009DBEC;
extern s32 D_800A4F24;
extern u16 D_800A659A;
extern u16 D_800A77C8[];
extern OSMesgQueue D_800AC638;      // graphics task done
extern void *D_800AC658[2];
extern OSMesg D_800AC678[2];
extern Sched D_800AC798;
extern OSViMode *D_800AE600;
extern OSThread D_800AE608;         // render thread
extern u64 g_render_stack[0x400];
extern OSMesgQueue D_800B07B8;      // game thread to render thread: go
extern f32 g_ui_scale_x;
extern f32 g_ui_scale_y;
extern OSMesg D_800B07D8[1];
extern s32 D_800B07DC;              // screen size wanted
extern s32 D_800B07E0;
extern OSMesgQueue D_800B07F0;      // render thread to game thread: done
extern s32 g_screen_width;
extern s32 g_screen_height;
extern u32 D_800B0810;
extern SchedTask D_800B0818[2];
extern OSMesg D_800B0848[1];
extern OSViMode D_800B0850;
extern s32 D_800B08A0;
extern s32 D_800B08A4;
extern s32 D_800B1A20;
extern s32 g_view_current;
extern u32 D_800BC9A0;
extern u32 D_800BC9C4;
extern u32 D_800BC9CC;
extern void *D_800D6850;
extern void *D_800D6854;
extern u8 *D_800D6858;
extern void *D_800D6860;
extern void *D_800D6868[2];

void _bcopy(void *src, void *dst, s32 n);
void osViSetMode(OSViMode *mode);
void osViSetSpecialFeatures(u32 func);
void osViBlack(s32 active);
void osCreateThread(OSThread *t, s32 id, void (*entry)(void *), void *arg, void *sp, s32 pri);
void osStartThread(OSThread *t);
void osWritebackDCacheAll(void);
OSMesgQueue *RR_schedGetGfxQ(Sched *sc);
void RR_envColorBlack(void);
void RR_primColorClear(void);
void func_80012180(s32 row);
void func_8000A550(void);
void func_8000B00C(void);
u32 func_8000B260(void);

void func_8000A060(void) {
    s32 i;

    if (osTvType == 0) {
        for (;;) {
        }
    }
    if (osTvType == 1) {
        D_8009CBA0 = 0;
    } else {
        D_8009CBA0 = 28;
    }
    _bcopy(&D_800A8880[D_8009CBA0], &D_800B0850, sizeof(OSViMode));
    for (i = 0; i < 2; i++) {
        OSTask *task = &D_8009CBB8[i];

        task->dram_stack = D_800D6854;
        task->output_buff = D_800D6858;
        task->output_buff_size = D_800D6850;
    }
    D_800AE600 = &D_800B0850;
    D_800B07DC = g_screen_width = 320;
    D_800B07E0 = g_screen_height = 240;
    g_ui_scale_x = 1.0f;
    g_ui_scale_y = 1.0f;
    D_800AE600->com.width = 320;
    D_800AE600->com.x_scale = g_screen_width / 640.0 * 1024.0;
    D_800AE600->fld[0].origin = g_screen_width * 2;
    D_800AE600->fld[0].y_scale = g_screen_height / 240.0 * 1024.0;
    D_800AE600->fld[1].origin = g_screen_width * 2;
    D_800AE600->fld[1].y_scale = g_screen_height / 240.0 * 1024.0;
    osViSetMode(D_800AE600);
    osViSetSpecialFeatures(0x42);
    osCreateMesgQueue(&D_800AC638, D_800AC678, 2);
}

void func_8000A280(void) {
    if (D_800BC9C4 >= 320.0f) {
        D_800B07DC = 320;
        D_800B07E0 = 240;
    } else {
        D_800B07DC = D_800BC9C4;
        D_800B07E0 = D_800BC9CC;
    }
    D_8009CC3C = 1;
    D_8009CC40 = 0;
    D_800A659A = 0;
}

void func_8000A310(void) {
    if (D_800BC9C4 >= 512) {
        D_800B07DC = 512;
        D_800B07E0 = 150;
        D_8009CC3C = 0;
        D_8009CC40 = 45;
        D_800A659A = 0;
    }
}

void func_8000A35C(void) {
    if (D_800BC9C4 >= 640) {
        D_800B07DC = 640;
        D_800B07E0 = 120;
        D_8009CC3C = 0;
        D_8009CC40 = 60;
        D_800A659A = 0;
    }
}

void func_8000A3A8(void) {
    if (D_800BC9C4 >= 512) {
        D_800B07DC = 512;
        D_800B07E0 = 240;
        D_8009CC3C = 1;
        D_8009CC40 = 0;
        D_800A659A = 0;
    }
}

void RR_renderThread(void *arg) {
    for (;;) {
        osRecvMesg(&D_800B07B8, NULL, 1);
        func_8000A550();
        g_state_table[g_state].render();
        if (D_800A77C8[13] != 0) {
            func_80012180(0);
            func_80012180(1);
            func_80012180(2);
            func_80012180(3);
            func_80012180(4);
            func_80012180(5);
            func_80012180(6);
        }
        func_8000B00C();
        osSendMesg(&D_800B07F0, NULL, 0);
    }
}

void RR_renderThreadStart(void) {
    osCreateMesgQueue(&D_800B07B8, D_800B07D8, 1);
    osCreateMesgQueue(&D_800B07F0, D_800B0848, 1);
    osCreateThread(&D_800AE608, 0x13, RR_renderThread, NULL, &g_render_stack[0x400], 20);
    osStartThread(&D_800AE608);
}

// Begins a frame.
void func_8000A550(void) {
    Gfx *gfx;

    D_8009CCAC++;
    if (g_state == 1 || g_state == 57 || g_state == 32) {
        g_fog_col_red = g_fog_col_green = g_fog_col_blue = 0;
    } else {
        g_fog_col_red = 123;
        g_fog_col_green = 140;
        g_fog_col_blue = 206;
    }
    if (D_8009CCA8 != 0) {
        D_8009CCA8--;
    } else if (D_8009CD68 == 0) {
        osRecvMesg(&D_800AC638, NULL, 1);
    } else {
        D_8009CD68 = 0;
        if (D_8009CC4C != 0) {
            D_8009CC4C--;
        }
    }
    D_800B0810 = 0;
    D_8009CB90 = D_800AC658[g_gfx_buffer];
    D_8009CC38 = &D_8009CBB8[g_gfx_buffer];
    D_8009CB90->vp[g_view_current].vp.vscale[0] = g_screen_width << 1;
    D_8009CB90->vp[g_view_current].vp.vscale[1] = g_screen_height << 1;
    D_8009CB90->vp[g_view_current].vp.vscale[2] = 0x1FF;
    D_8009CB90->vp[g_view_current].vp.vscale[3] = 0;
    D_8009CB90->vp[g_view_current].vp.vtrans[0] = g_screen_width << 1;
    D_8009CB90->vp[g_view_current].vp.vtrans[1] = g_screen_height << 1;
    D_8009CB90->vp[g_view_current].vp.vtrans[2] = 0x1FF;
    D_8009CB90->vp[g_view_current].vp.vtrans[3] = 0;
    g_gfx_head = D_8009CB90->gfx;
    gCmd(g_gfx_head++, 0xDE000000, (u32)D_8009CCB8);
    // The hooks and colour setters below still write through g_gfx_head while gfx moves on.
    gfx = g_gfx_head;
    gCmd(gfx++, 0xFE000000, (u32)D_800D6860 + 0x80000000);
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
            if (D_800A4F24 == 0) {
                D_8009CC5C[D_8009CC50]();
            } else {
                D_8009CC5C[0]();
            }
            break;
        default:
            D_8009CC5C[0]();
            break;
    }
    gCmd(gfx++, 0xDB060000, 0);
    gCmd(gfx++, 0xDB060008, (u32)D_800D6868[g_gfx_buffer] + 0x80000000);
    gCmd(gfx++, 0xDB06000C, (u32)D_800D6860 + 0x80000000);
    gSPViewport(gfx++, &D_8009CB90->vp[g_view_current]);
    if (D_800B07DC != g_screen_width || D_800B07E0 != g_screen_height || D_8009CC44 != D_8009CC40) {
        if (D_8009CCB4 == 0 && D_8009CD6C == 0) {
            osViBlack(1);
            D_8009CCB4 = 8;
            D_8009CD6C = 4;
        }
        D_8009CC4C = 1;
        D_8009CD70 = 15;
    }
    if (D_8009CD70 != 0) {
        if (--D_8009CD70 == 0) {
            osViBlack(0);
        }
    }
    if (D_8009CCB4 == 0 && D_8009CD6C != 0) {
        D_8009CD6C--;
        gDPSetScissor(gfx++, 0, 0, D_800BC9C4, D_800BC9CC);
        gCmd(gfx++, 0xE3000A01, 0x300000);
        gDPSetColorImage(gfx++, D_800BC9C4, D_800D6868[g_gfx_buffer]);
        gCmd(gfx++, 0xF7000000, 0x00010001);
        gDPFillRectangle(gfx++, 0, 0, D_800BC9C4 - 1, D_800BC9CC - 1);
        gCmd(gfx++, 0xE3000A01, 0);
        D_8009CC44 = D_8009CC40;
        g_screen_width = D_800B07DC;
        g_screen_height = D_800B07E0;
        g_ui_scale_x = g_screen_width / 320.0f;
        g_ui_scale_y = g_screen_height / 240.0f;
        D_800AE600->com.width = g_screen_width;
        D_800AE600->com.x_scale = g_screen_width / 640.0 * 1024.0;
        if (D_8009CC3C) {
            D_800AE600->fld[0].origin = g_screen_width * 2;
            D_800AE600->fld[0].y_scale = g_screen_height / 240.0 * 1024.0;
            D_800AE600->fld[1].origin = g_screen_width * 2;
            D_800AE600->fld[1].y_scale = g_screen_height / 240.0 * 1024.0;
        } else {
            D_800AE600->fld[0].origin = g_screen_width * 2;
            D_800AE600->fld[1].origin = g_screen_width * 2;
        }
        osViSetMode(D_800AE600);
        osViBlack(1);
        osViSetSpecialFeatures(0x42);
    }
    gDPSetScissor(gfx++, 0, 0, g_screen_width, g_screen_height);
    gCmd(gfx++, 0xE3000A01, 0x300000);
    gDPSetColorImage(gfx++, g_screen_width, (u16 *)D_800D6860 + D_8009CC44 * g_screen_width);
    gCmd(gfx++, 0xFE000000, (u32)((u16 *)D_800D6860 + D_8009CC44 * g_screen_width) + 0x80000000);
    gCmd(gfx++, 0xF7000000, 0xFFFCFFFC);
    gDPFillRectangle(gfx++, 0, 0, g_screen_width - 1, g_screen_height - 1);
    gDPSetColorImage(gfx++, g_screen_width, (u16 *)D_800D6868[g_gfx_buffer] + D_8009CC44 * g_screen_width);
    gCmd(gfx++, 0xF7000000,
         (GPACK_RGBA5551(g_fog_col_red, g_fog_col_green, g_fog_col_blue, 1) << 16) |
             GPACK_RGBA5551(g_fog_col_red, g_fog_col_green, g_fog_col_blue, 1));
    gDPFillRectangle(gfx++, 0, 0, g_screen_width - 1, g_screen_height - 1);
    gCmd(gfx++, 0xE3000A01, 0x100000);
    D_800B1A20 = 0;
    D_8009DB2C = 0;
    D_8009CCB0--;
    D_8009DBEC = -1;
    gCmd(gfx++, 0xD9FFFFFF, func_8000B260());
    osViSetSpecialFeatures(0x50);
    gCmd(gfx++, 0xE3001801, 0);
    RR_envColorBlack();
    RR_primColorClear();
    gCmd(gfx++, 0xDB080000,
         SHIFTL((u32)(128000.0f / (D_8009CC90 - D_8009CC8C)), 16, 16) |
             SHIFTL((u32)((500.0f - D_8009CC8C) * 256.0f / (D_8009CC90 - D_8009CC8C)), 0, 16));
    gDPSetColor(gfx++, 0xF8, g_fog_col_red, g_fog_col_green, g_fog_col_blue, 255);
    g_gfx_head = gfx;
    D_800B08A0 = g_screen_width - 10;
    D_800B08A4 = g_screen_height - 10;
}

// Ends the frame's display list and sends it to the scheduler, unless it is too long.
void func_8000B00C(void) {
    Gfx *gfx = g_gfx_head;
    s32 n;

    gCmd(gfx++, 0xE9000000, 0);
    gCmd(gfx++, 0xDF000000, 0);
    n = (s32)gfx - (s32)D_8009CB90->gfx;
    n >>= 2;
    g_gfx_head = gfx;
    D_8009CC38->ucode_boot = D_8007E8F0;
    D_8009CC38->ucode_boot_size = D_8007E8F0_end - D_8007E8F0;
    D_8009CC38->ucode = D_8007E9C0;
    D_8009CC38->ucode_data = D_800A7AB0;
    D_8009CC38->data_ptr = D_8009CB90->gfx;
    if (n > D_8009CD74) {
        D_8009CD74 = n;
    }
    if (D_800BC9A0 >= n && D_8009CC4C == 0) {
        D_8009CC38->data_size = n * sizeof(Gfx);
        D_800B0818[g_gfx_buffer].unk0 = 0;
        D_800B0818[g_gfx_buffer].task = D_8009CC38;
        D_800B0818[g_gfx_buffer].flags = 0x19;
        D_800B0818[g_gfx_buffer].fb = D_800D6868[g_gfx_buffer];
        D_800B0818[g_gfx_buffer].msgQ = &D_800AC638;
        D_800B0818[g_gfx_buffer].msg = (OSMesg)g_gfx_buffer;
        osWritebackDCacheAll();
        osSendMesg(RR_schedGetGfxQ(&D_800AC798), &D_800B0818[g_gfx_buffer], 1);
    } else {
        osWritebackDCacheAll();
        D_8009CD68 = 1;
    }
    if (D_8009CCB4 != 0) {
        osWritebackDCacheAll();
        D_8009CCB4--;
    }
}

// Swaps the display-list buffers.
void func_8000B1C8(void) {
    g_gfx_buffer ^= 1;
}

// Variable frame rate: smooths the frame time t (seconds) into g_frame_dt and what follows from it.
void func_8000B1DC(f32 t) {
    D_8009CD78 = (D_8009CD78 * 3.0f + t) * 0.25f;
    g_frame_dt = D_8009CD78;
    if (g_frame_dt > 0.0625f) {
        g_frame_dt = 0.0625f;
    }
    g_frame_dt_sq = g_frame_dt * g_frame_dt;
    g_frame_rate = 1.0f / g_frame_dt;
    D_8009CBB0 = g_frame_dt * 60.0f;
}

// The geometry mode every frame starts with.
u32 func_8000B260(void) {
    return D_8009CD7C + (D_8009CD7E << 2) + (D_8009CD80 << 21) + (D_8009CD82 << 9) + (D_8009CD84 << 10) +
           (D_8009DCD0 << 17) + (D_8009CD88 << 16);
}
