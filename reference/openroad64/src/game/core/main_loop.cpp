// Main loop: one 30 fps frame, and the per-frame render step.
// See docs/main-loop.md.

#include "rr64/call.hpp"
#include "rr64/game/fade.hpp"
#include "rr64/game/pending.hpp"
#include "rr64/game/state_machine.hpp"
#include "rr64/port/port.hpp"

namespace rr64 {

namespace {

// profile_lap() counts in CPU ticks (46.875 MHz). Multiplying by this gives
// units of 0.1 ms: 46875 ticks/ms * 0.0002133 = 10.
constexpr f32 TICKS_TO_TENTH_MS = 0.0002133f;
// 0.1 ms units to seconds.
constexpr f32 TENTH_MS_TO_SECONDS = 0.0001f;

} // namespace

// orig: 0x80012110 func_80012110
// Returns CPU ticks since the previous call. The first call returns the raw
// counter. Quirk kept from the original: when the counter has not advanced
// past the previous value (including a wraparound), the result is
// now - prev - 1 (mod 2^32), so an equal reading gives 0xFFFFFFFF.
u32 profile_lap() {
    if (g_lap_started == 0) {
        g_lap_started = 1;
        u32 now = port::cpu_count();
        g_lap_prev = now;
        return now;
    }

    u32 now = port::cpu_count();
    g_lap_now = now;
    u32 prev = g_lap_prev;
    u32 elapsed = now - prev;
    if (prev >= now) {
        elapsed = ~prev + now;
    }
    g_lap_prev = now;
    return elapsed;
}

// orig: 0x8000A3F4 render_thread
// Render thread: draws one frame each time game_frame asks for it.
void render_thread() {
    for (;;) {
        port::render_wait();
        render_frame();
        port::render_done();
    }
}

// One frame of render_thread.
void render_frame() {
    func_8000A550();
    call(g_state_table[g_state].render);
    if (g_profiler_enabled != 0) {
        func_80012180(0);
        func_80012180(1);
        func_80012180(2);
        func_80012180(3);
        func_80012180(4);
        func_80012180(5);
        func_80012180(6);
    }
    fade::draw_overlay();  // OpenRoad64 addition: on top of everything
    func_8000B00C();
}

// orig: 0x8004E830 game_frame
void game_frame() {
    g_prof_outside = static_cast<f32>(profile_lap()) * TICKS_TO_TENTH_MS;
    g_prof_total = g_prof_outside + g_prof_render + g_prof_logic;

    if (g_timestep_mode != 0) {
        if (g_prof_total > 0.0f) {
            func_8000B1DC(g_prof_total * TENTH_MS_TO_SECONDS, g_timestep_mode);
        }
    } else {
        g_frame_dt = 0.033333335f;     // 1/30
        g_frame_rate = 30.0f;
        g_frame_dt_sq = 0.0011111113f; // differs from the initial 0.0011111111f in the last bit
        unk_8009CBB0 = 2.0f;
    }

    game_state_tick();

    port::render_step();
    g_prof_render = static_cast<f32>(profile_lap()) * TICKS_TO_TENTH_MS;

    func_8000BF8C(unk_800A2194);
    // g_state is read again for each hook, as in the original.
    call(g_state_table[g_state].tick);
    call(g_state_table[g_state].update);
    call(g_state_table[g_state].post);
    unk_800A4834 = func_800589B4(g_clock, unk_800A4834);
    func_80058DBC();
    g_prof_logic = static_cast<f32>(profile_lap()) * TICKS_TO_TENTH_MS;

    func_8000B1C8();

    g_state_frames += 1;
    g_frame_count += 1;
    g_state_real_time += g_frame_dt;
    g_state_avg_fps = static_cast<f32>(g_state_frames) / g_state_real_time;
}

} // namespace rr64
