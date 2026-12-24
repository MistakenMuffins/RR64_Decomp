// The game frame (0x8004E830 - 0x8004EAC8): RR_gameFrame runs one 30 fps frame. It times the
// CPU work between laps of RR_profileLap (game logic, the wait for the graphics task, the
// render hooks), ticks the state machine, hands the frame to the graphics thread through
// g_render_go_queue / g_render_done_queue, runs the current state's render, update and post hooks, and keeps
// a running frames-per-second figure in g_average_fps.
#include "common.h"
#include "pad.h"
#include "sched.h"
#include "sound.h"
#include "state.h"
#include "video.h"

extern u16 g_variable_frame_rate;
extern s32 g_controller_mask;
extern f32 g_loop_ticks;
extern f32 g_sync_ticks;
extern f32 g_hooks_ticks;
extern f32 g_frame_time;
extern f32 g_frame_vblanks;
extern OSMesgQueue g_render_go_queue;
extern OSMesgQueue g_render_done_queue;

u32 RR_profileLap(void);
void RR_gameStateTick(void);

void RR_gameFrame(void) {
    f32 t;

    g_loop_ticks = RR_profileLap() * 0.0002133f;
    t = g_loop_ticks + g_sync_ticks + g_hooks_ticks;
    g_frame_time = t;
    if (g_variable_frame_rate != 0) {
        if (0.0f < t) {
            RR_frameDtSmooth(t * 0.0001f);
        }
    } else {
        g_frame_dt = 1.0f / 30.0f;
        g_frame_rate = 30.0f;
        g_frame_dt_sq = 0.0011111112f; // (1/30)^2 rounded in float, one ulp above 1/900
        g_frame_vblanks = 2.0f;
    }
    RR_gameStateTick();
    osSendMesg(&g_render_go_queue, NULL, 1);
    osRecvMesg(&g_render_done_queue, NULL, 1);
    g_sync_ticks = RR_profileLap() * 0.0002133f;
    RR_padUpdate(g_controller_mask);
    g_state_table[g_state].tick();
    g_state_table[g_state].update();
    g_state_table[g_state].post();
    g_sound_events = RR_soundEventsUpdate(g_clock, g_sound_events);
    RR_musicUpdate();
    g_hooks_ticks = RR_profileLap() * 0.0002133f;
    RR_gfxBufferSwap();
    g_state_frames++;
    g_frame_count++;
    g_state_run_time += g_frame_dt;
    g_average_fps = g_state_frames / g_state_run_time;
}
