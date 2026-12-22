#pragma once

// Top-level game state machine and main loop. See docs/main-loop.md.
// Variables live at their original addresses in game memory (rr64/mem.hpp).

#include "rr64/mem.hpp"
#include "rr64/types.hpp"

namespace rr64 {

// ---- States -----------------------------------------------------------
// g_state values. Numbered names (GAME_STATE_17...) are states we haven't
// identified yet: rename them as we learn what they are. "empty" states have
// no functions and are never entered.
enum GameState : s32 {
    GAME_STATE_BOOT = 0,            // boot passes straight through to the title
    GAME_STATE_TITLE = 1,           // logos, legal text, title screen (intro_render); idle timeout returns here
    GAME_STATE_2 = 2,               // empty
    GAME_STATE_3 = 3,               // empty
    GAME_STATE_4 = 4,               // empty
    GAME_STATE_5 = 5,               // empty
    GAME_STATE_6 = 6,               // empty
    GAME_STATE_7 = 7,               // empty
    GAME_STATE_ATTRACT_1 = 8,       // attract demo sequence 8-11
    GAME_STATE_ATTRACT_2 = 9,
    GAME_STATE_ATTRACT_3 = 10,
    GAME_STATE_ATTRACT_RACE = 11,   // the attract demo race
    GAME_STATE_12 = 12,             // empty
    GAME_STATE_13 = 13,             // empty
    GAME_STATE_14 = 14,             // empty
    GAME_STATE_15 = 15,             // empty
    GAME_STATE_16 = 16,             // empty
    GAME_STATE_17 = 17,
    GAME_STATE_RACE_A_PRE_1 = 18,   // race sequence A 17-21: before the race
    GAME_STATE_RACE_A_PRE_2 = 19,
    GAME_STATE_RACE_A = 20,         // race
    GAME_STATE_21 = 21,
    GAME_STATE_22 = 22,
    GAME_STATE_RACE_B_PRE_1 = 23,   // race sequence B 22-26: before the race
    GAME_STATE_RACE_B_PRE_2 = 24,
    GAME_STATE_RACE_B = 25,         // race
    GAME_STATE_26 = 26,
    GAME_STATE_27 = 27,
    GAME_STATE_RACE_C_PRE_1 = 28,   // race sequence C 27-31: before the race
    GAME_STATE_RACE_C_PRE_2 = 29,
    GAME_STATE_RACE_C = 30,         // race
    GAME_STATE_31 = 31,
    GAME_STATE_32 = 32,
    GAME_STATE_33 = 33,
    GAME_STATE_34 = 34,
    GAME_STATE_35 = 35,
    GAME_STATE_36 = 36,             // empty
    GAME_STATE_37 = 37,             // empty
    GAME_STATE_38 = 38,             // empty
    GAME_STATE_39 = 39,             // empty
    GAME_STATE_40 = 40,             // empty
    GAME_STATE_41 = 41,             // empty
    GAME_STATE_42 = 42,             // empty
    GAME_STATE_43 = 43,             // empty
    GAME_STATE_44 = 44,
    GAME_STATE_45 = 45,
    GAME_STATE_46 = 46,
    GAME_STATE_47 = 47,
    GAME_STATE_48 = 48,
    GAME_STATE_49 = 49,
    GAME_STATE_50 = 50,
    GAME_STATE_51 = 51,
    GAME_STATE_52 = 52,
    GAME_STATE_53 = 53,
    GAME_STATE_54 = 54,
    GAME_STATE_55 = 55,
    GAME_STATE_56 = 56,
    GAME_STATE_TRANSITION = 57,     // black screen between states (state_transition_post)
    GAME_STATE_COUNT = 58,
};

// One entry of g_state_table: game addresses of the state's hooks, run with
// call(). Unused states have 0 in every slot except exit.
struct StateDef {
    u32 enter;  // 0x00 after the state's loader
    u32 exit;   // 0x04
    u32 tick;   // 0x08 main thread, after render
    u32 render; // 0x0C render thread
    u32 update; // 0x10 game logic
    u32 post;   // 0x14 usually decides the next state
};
static_assert(sizeof(StateDef) == 0x18);

// One entry of g_state_links: where each state leads.
struct StateLinks {
    s32 restart; // 0x00 target of a restart request: the first state of the sequence
    s32 next;    // 0x04 state that follows when this one finishes (state_advance)
    s32 unk_08;
};
static_assert(sizeof(StateLinks) == 0xC);

inline constexpr Array<StateDef, 0x800A1BDC, GAME_STATE_COUNT> g_state_table{};
inline constexpr Array<u32, 0x800A4FF0, GAME_STATE_COUNT> g_state_loaders{};  // game addresses
inline constexpr Array<StateLinks, 0x800A1924, GAME_STATE_COUNT> g_state_links{};
// Entering a state with a nonzero entry goes through the fade state first.
inline constexpr Array<u16, 0x800A183C, GAME_STATE_COUNT> g_fade_before_state{};
// Same, for the pre-race states; also sets g_transition_skip_reset.
inline constexpr Array<u16, 0x800A18B0, GAME_STATE_COUNT> g_fade_before_state_no_reset{};

// ---- State machine variables -------------------------------------------
inline constexpr Var<s32, 0x800A1810> g_state{};                  // current state
inline constexpr Var<s32, 0x800A1814> g_state_next{};             // requested; applied by game_state_tick
inline constexpr Var<s32, 0x800A214C> g_state_after_transition{}; // where state 57 goes next
inline constexpr Var<u32, 0x800A182C> g_state_frames{};           // frames since entering the state
inline constexpr Var<f32, 0x800A1818> g_state_time{};             // seconds in state, stops while paused
inline constexpr Var<f32, 0x800A181C> g_state_time2{};            // same as g_state_time; users differ
inline constexpr Var<f32, 0x800A1824> g_state_real_time{};        // seconds in state, never paused
inline constexpr Var<f32, 0x800A1828> g_state_avg_fps{};          // g_state_frames / g_state_real_time
inline constexpr Var<u16, 0x800A2192> g_state_time_paused{};
inline constexpr Var<u16, 0x800A183A> g_state_restart_request{};  // go to g_state_links[g_state].restart
inline constexpr Var<u16, 0x800A1838> g_attract_enabled{};        // idle timeout active (probable)
inline constexpr Var<u16, 0x800A2154> g_transition_skip_reset{};  // state 57 skips its reset calls
inline constexpr Var<s32, 0x800A2150> g_unblank_countdown{};      // frames until video is shown again

inline constexpr Var<u32, 0x800A1830> g_frame_count{};
inline constexpr Var<f32, 0x800A1820> g_clock{};                  // seconds, wraps at 86400
inline constexpr Var<f32, 0x800A1834> g_last_input_time{};        // g_clock at the last controller input

// ---- Frame timing and other shared globals ------------------------------
inline constexpr Var<f32, 0x8009CBA8> g_frame_dt{};               // seconds per frame
inline constexpr Var<f32, 0x8009CBAC> g_frame_dt_sq{};            // g_frame_dt squared (probable)
inline constexpr Var<f32, 0x8009CBB0> unk_8009CBB0{};             // 2.0 at fixed 30 fps
inline constexpr Var<f32, 0x8009CBB4> g_frame_rate{};             // frames per second
inline constexpr Var<u16, 0x800A2190> g_timestep_mode{};          // 0: fixed 30 fps, else variable (probable)
inline constexpr Var<s32, 0x800A2194> unk_800A2194{};             // argument to func_8000BF8C, 0xF
inline constexpr Var<s32, 0x800A4834> unk_800A4834{};             // fed back through func_800589B4
inline constexpr Var<s32, 0x8009CC4C> unk_8009CC4C{};             // set to 3 when a transition starts
inline constexpr Var<s32, 0x8009CC50> unk_8009CC50{};             // cleared by state_request
inline constexpr Var<s32, 0x8009CD70> g_keep_black{};             // suppresses the unblank after a transition
inline constexpr Array<u16, 0x8009CD90, 4> g_controller_buttons{};
inline constexpr Var<u16, 0x800A77E2> g_profiler_enabled{};       // D_800A77C8 + 0x1A (probable)

// Frame profile, in 0.1 ms units.
inline constexpr Var<f32, 0x800A2198> g_prof_outside{}; // end of last frame's logic to now
inline constexpr Var<f32, 0x800A219C> g_prof_render{};  // render step
inline constexpr Var<f32, 0x800A21A0> g_prof_logic{};   // state logic
inline constexpr Var<f32, 0x800A21A4> g_prof_total{};   // sum of the three

// profile_lap() state.
inline constexpr Var<u16, 0x8009DB60> g_lap_started{};
inline constexpr Var<u32, 0x8009DB64> g_lap_now{};
inline constexpr Var<u32, 0x8009DB68> g_lap_prev{};

// ---- Functions --------------------------------------------------------
void game_frame();
void game_state_tick();
void game_state_change(s32 from, s32 to);
void state_request(s32 state);
void state_transition_post();
void render_thread();
void render_frame();
u32 profile_lap();

} // namespace rr64
