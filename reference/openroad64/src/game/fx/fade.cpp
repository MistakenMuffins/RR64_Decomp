// OpenRoad64 addition, not a translation: see rr64/game/fade.hpp.

#include "rr64/game/fade.hpp"

#include <algorithm>

#include "rr64/game/draw.hpp"
#include "rr64/game/intro.hpp"
#include "rr64/game/state_machine.hpp"

namespace rr64::fade {

namespace {

// Game and render thread take turns (render_step waits for the frame), so
// plain variables are enough.
s32 s_fade_out = 0;  // frames into the fade out, 0 = not fading out
s32 s_fade_in = 0;   // frames of fade in left, 0 = not fading in
f32 s_requested = 0.0f;  // screenFade() amount for the frame being drawn

} // namespace

bool hold_for_fade_out() {
    if (!FADE_ENABLED) {
        return false;
    }
    if (s_fade_out < FADE_FRAMES) {
        ++s_fade_out;
        return true;
    }
    s_fade_out = 0;  // done: let the change through
    return false;
}

void tick() {
    if (s_fade_in > 0) {
        --s_fade_in;
    }
}

void start_fade_in() {
    if (FADE_ENABLED) {
        s_fade_in = FADE_FRAMES;
    }
}

void draw_overlay() {
    f32 alpha = s_requested;
    s_requested = 0.0f;
    if (!FADE_ENABLED) {
        return;
    }
    if (g_state == GAME_STATE_TRANSITION || g_unblank_countdown != 0) {
        alpha = 1.0f;  // the screen is blanked anyway; covers the frame it switches
    } else if (s_fade_out > 0) {
        alpha = std::max(alpha, static_cast<f32>(s_fade_out) / FADE_FRAMES);
    } else if (s_fade_in > 0) {
        alpha = std::max(alpha, static_cast<f32>(s_fade_in) / FADE_FRAMES);
    }
    if (alpha <= 0.0f) {
        return;
    }
    const f32 black[4] = {0.0f, 0.0f, 0.0f, alpha};
    rect_fill(0.0f, 0.0f, static_cast<f32>(g_screen_width), static_cast<f32>(g_screen_height),
              black);
}

} // namespace rr64::fade

namespace rr64 {

void screenFade(f32 amount) {
    if (amount > fade::s_requested) {
        fade::s_requested = amount;
    }
}

} // namespace rr64
