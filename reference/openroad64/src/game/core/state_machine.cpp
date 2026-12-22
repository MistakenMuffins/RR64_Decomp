// Top-level game state machine. See docs/main-loop.md.

#include "rr64/call.hpp"
#include "rr64/game/fade.hpp"
#include "rr64/game/pending.hpp"
#include "rr64/game/state_machine.hpp"
#include "rr64/port/port.hpp"

namespace rr64 {

namespace {

constexpr f32 SECONDS_PER_DAY = 86400.0f;
constexpr f32 IDLE_TIMEOUT = 45.0f; // seconds without input before returning to the title
constexpr u32 TRANSITION_FRAMES = 11;
constexpr s32 UNBLANK_DELAY_FRAMES = 6;

bool is_race_state(s32 state) {
    return state == GAME_STATE_RACE_A || state == GAME_STATE_RACE_B || state == GAME_STATE_RACE_C;
}

bool is_pre_race_world_state(s32 state) {
    return state == GAME_STATE_RACE_A_PRE_1 || state == GAME_STATE_RACE_A_PRE_2 ||
           state == GAME_STATE_RACE_B_PRE_1 || state == GAME_STATE_RACE_B_PRE_2 ||
           state == GAME_STATE_RACE_C_PRE_1 || state == GAME_STATE_RACE_C_PRE_2;
}

bool is_title_or_demo_state(s32 state) {
    return state == GAME_STATE_TITLE ||
           (state >= GAME_STATE_ATTRACT_1 && state <= GAME_STATE_ATTRACT_RACE);
}

} // namespace

// orig: 0x80048544 state_request
void state_request(s32 state) {
    g_state_next = state;
    unk_8009CC50 = 0;
}

// orig: 0x80048484 game_state_change
void game_state_change(s32 from, s32 to) {
    call(g_state_table[from].exit);

    g_state_time = 0.0f;
    g_state_time2 = 0.0f;
    g_state_frames = 0;
    g_state = to;
    g_state_real_time = 0.0f;
    g_state_avg_fps = 20.0f;

    call(g_state_loaders[to]);
    call(g_state_table[g_state].enter);
}

// orig: 0x80048564 game_state_tick
// Runs once per frame before rendering: advances the clocks, handles the idle
// timeout and applies a pending state change.
void game_state_tick() {
    fade::tick();  // OpenRoad64 addition

    if (!g_state_time_paused) {
        g_state_time += g_frame_dt;
        g_state_time2 += g_frame_dt;
    }

    g_clock += g_frame_dt;
    if (g_clock > SECONDS_PER_DAY) {
        g_clock = 0.0f;
        g_last_input_time = 0.0f;
    }

    if (g_controller_buttons[0] != 0 || g_controller_buttons[1] != 0 ||
        g_controller_buttons[2] != 0 || g_controller_buttons[3] != 0) {
        g_last_input_time = g_clock;
    }

    // Periodic call: every 90 frames during a race, every 120 frames
    // elsewhere, and never in the pre-race world states.
    if (is_race_state(g_state)) {
        if (g_frame_count % 90 == 20) {
            func_8000B2D0();
        }
    } else if (!is_pre_race_world_state(g_state)) {
        if (g_frame_count % 120 == 20) {
            func_8000B2D0();
        }
    }

    if (g_attract_enabled && g_last_input_time + IDLE_TIMEOUT < g_clock &&
        !is_title_or_demo_state(g_state)) {
        g_state_next = GAME_STATE_TITLE;
        g_last_input_time = g_clock;
    }

    if (g_unblank_countdown != 0 && --g_unblank_countdown == 0) {
        if (g_keep_black == 0) {
            port::video_set_black(false);
            fade::start_fade_in();  // OpenRoad64 addition
        }
    }

    // OpenRoad64 addition: a change that goes through the transition state
    // waits here while the old screen fades out. Only from a state that runs
    // every frame: boot's state 0 has no functions and is never drawn.
    const StateDef& from = g_state_table[g_state];
    const bool old_state_runs = from.tick != 0 && from.render != 0 && from.update != 0 &&
                                from.post != 0;
    const bool via_transition = g_state_next != g_state && g_state != GAME_STATE_TRANSITION &&
                                old_state_runs &&
                                (g_fade_before_state[g_state_next] ||
                                 g_fade_before_state_no_reset[g_state_next]);
    if (via_transition && fade::hold_for_fade_out()) {
        return;
    }

    if (g_state_next != g_state) {
        func_8001F9BC();
        if (g_state != GAME_STATE_TRANSITION) {
            if (g_fade_before_state[g_state_next]) {
                unk_8009CC4C = 3;
                g_state_after_transition = g_state_next;
                g_state_next = GAME_STATE_TRANSITION;
            } else if (g_fade_before_state_no_reset[g_state_next]) {
                unk_8009CC4C = 3;
                g_state_after_transition = g_state_next;
                g_state_next = GAME_STATE_TRANSITION;
                g_transition_skip_reset = 1;
            }
        }
        game_state_change(g_state, g_state_next);
        g_state_restart_request = 0;
    }

    // Only reached with the flag still set when no change happened above.
    if (g_state_restart_request) {
        s32 target = g_state_links[g_state].restart;
        g_state_next = target;
        if (g_state != GAME_STATE_TRANSITION && g_fade_before_state[target]) {
            g_state_after_transition = target;
            g_state_next = GAME_STATE_TRANSITION;
        }
        game_state_change(g_state, g_state_next);
        g_state_restart_request = 0;
    }
}

// orig: 0x80048400 state_transition_post
// GAME_STATE_TRANSITION: keep the screen black for 11 frames, then move on.
void state_transition_post() {
    port::video_set_black(true);
    func_8001EF8C();
    if (g_state_frames >= TRANSITION_FRAMES) {
        state_request(g_state_after_transition);
        if (g_transition_skip_reset == 0) {
            func_80048034();
            func_8007AB74(1);
            func_80048978();
        }
        g_transition_skip_reset = 0;
        g_unblank_countdown = UNBLANK_DELAY_FRAMES;
    }
}

} // namespace rr64
