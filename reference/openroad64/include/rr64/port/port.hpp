#pragma once

// Platform layer: the only place game code reaches the host machine.
// Each function stands in for a libultra call or N64 hardware access; the
// original call is named next to it. Implementations: hybrid/ for the build
// inside RoadRash64Recompiled, src/port/ (later) for the native build.

#include "rr64/types.hpp"

namespace rr64::port {

// osGetCount(). Must tick at the N64 CPU count rate, 46.875 MHz (half the
// 93.75 MHz CPU clock), and wrap at 2^32: game code turns it into
// 0.1 ms units with a fixed 0.0002133 scale.
u32 cpu_count();

// osViBlack(). true blanks the video output; false shows frames again.
void video_set_black(bool black);

// One render step, finished before returning. The original sends a message to
// the render thread (queue 0x800B07B8) and waits for its reply (0x800B07F0);
// a single-threaded port can call render_frame() directly instead.
void render_step();

// The render thread's side of render_step(): wait for the game thread's
// request (osRecvMesg on 0x800B07B8), and report the frame as done
// (osSendMesg on 0x800B07F0, no blocking).
void render_wait();
void render_done();

// HUD layout for wide screens. Called around each queued text label
// (`label` = game address of its queue entry) and after the last one. The
// hybrid build passes these to RoadRash64Recompiled, which moves HUD labels
// to the screen edges; elsewhere they do nothing.
void hud_label_begin(u32 label);
void hud_label_end();
void hud_labels_clear();

// OpenRoad64 addition: in the intro, a fresh A or Start press (a left click is
// A) moves on to the next page, and on the title page opens the main menu.
// The hybrid build uses RoadRash64Recompiled's version of this.
void introPageSkip();

// OpenRoad64 additions: the mouse.
// mousePosition: where the pointer is over the game picture, 0..1 across its
// 4:3 area (it may be outside 0..1 beside the picture). false when the pointer
// isn't over the game window.
// Also false while a gamepad or the keyboard is the active input (the cursor
// is hidden then; moving or clicking the mouse makes it active again).
bool mousePosition(f32& x, f32& y);

} // namespace rr64::port
