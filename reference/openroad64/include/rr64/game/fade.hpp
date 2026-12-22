#pragma once

// OpenRoad64 addition (not in the original game): fade to black and back on
// state transitions. The original cuts straight to a blanked screen.
//
// Fade out: when a state change through the transition state (57) is
// requested, the old screen keeps running for FADE_FRAMES while a black
// overlay darkens; then the change happens as before. Fade in: when the
// screen is unblanked afterwards, the overlay lightens over FADE_FRAMES.

#include "rr64/types.hpp"

namespace rr64::fade {

inline constexpr bool FADE_ENABLED = true;  // false = original hard cut
inline constexpr s32 FADE_FRAMES = 10;  // 1/3 s at 30 fps

// game_state_tick, before applying a change through the transition state:
// returns true while the change has to wait for the fade out.
bool hold_for_fade_out();

// game_state_tick: once per frame, and when the screen is unblanked.
void tick();
void start_fade_in();


// render_frame, just before the frame is submitted: draws the overlay.
void draw_overlay();

} // namespace rr64::fade

namespace rr64 {

// Darkens this frame's picture toward black.
//   screenFade(0.0f)  normal picture
//   screenFade(0.5f)  half dark
//   screenFade(1.0f)  fully black
// Call it from drawing code once per frame you want darkened; the strongest
// value asked for in a frame wins. Used by the intro to fade its pages.
void screenFade(f32 amount);

} // namespace rr64
