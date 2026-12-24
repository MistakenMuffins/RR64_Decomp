// The game frame (0x8004E830 - 0x8004EAC8): RR_gameFrame runs one frame. It times the
// CPU work between laps of RR_profileLap (game logic, the wait for the graphics task, the
// render hooks), ticks the state machine, hands the frame to the graphics thread through
// g_render_go_queue / g_render_done_queue, runs the current state's render, update and post hooks, and keeps
// a running frames-per-second figure in g_average_fps.
#include "common.h"
#include "ultra.h"
#include "audio/sound.h"
#include "core/game.h"
#include "core/pad.h"
#include "core/profile.h"
#include "core/state.h"
#include "gfx/video.h"

// From CPU ticks (46.875 MHz) to units of 0.1 ms.
#define TICKS_TO_TENTH_MS 0.0002133f

static u16 s_variable_frame_rate = 1;   // 0: always 1/30 s a frame
u16 g_paused = 0;
s32 g_controller_mask = 0xF;

// The last frame's time, in units of 0.1 ms: game logic, the wait for the graphics task, the state's hooks.
static f32 s_loop_ticks = 0.0f;
static f32 s_sync_ticks = 0.0f;
static f32 s_hooks_ticks = 0.0f;
f32 g_frame_time = 0.0f;                // their sum

// One frame of the game, called for ever by the game thread.
void RR_gameFrame(void) {
    f32 total_ticks;

    s_loop_ticks = RR_profileLap() * TICKS_TO_TENTH_MS;
    total_ticks = s_loop_ticks + s_sync_ticks + s_hooks_ticks;
    g_frame_time = total_ticks;
    if (s_variable_frame_rate != 0) {
        if (0.0f < total_ticks) {
            RR_frameDtSmooth(total_ticks * 0.0001f);
        }
    } else {
        g_frame_dt = 1.0f / 30.0f;
        g_frame_rate = 30.0f;
        g_frame_dt_sq = 0.0011111112f; // (1/30)^2 rounded in float, one ulp above 1/900
        g_frame_vblanks = 2.0f;
    }
    RR_gameStateTick();
    osSendMesg(&g_render_go_queue, NULL, OS_MESG_BLOCK);
    osRecvMesg(&g_render_done_queue, NULL, OS_MESG_BLOCK);
    s_sync_ticks = RR_profileLap() * TICKS_TO_TENTH_MS;
    RR_padUpdate(g_controller_mask);
    g_state_table[g_state].tick();
    g_state_table[g_state].update();
    g_state_table[g_state].post();
    g_sound_events = RR_soundEventsUpdate(g_clock, g_sound_events);
    RR_musicUpdate();
    s_hooks_ticks = RR_profileLap() * TICKS_TO_TENTH_MS;
    RR_gfxBufferSwap();
    g_state_frames++;
    g_frame_count++;
    g_state_run_time += g_frame_dt;
    g_average_fps = g_state_frames / g_state_run_time;
}
