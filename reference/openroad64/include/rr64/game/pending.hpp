#pragma once

// Original functions called by translated code but not translated yet.
// Each one runs the original code by address (rr64/call.hpp). When a function
// is translated, replace its line here with a declaration in its subsystem's
// header. Signatures are what the call sites show; unknown returns are void.

#include "rr64/call.hpp"
#include "rr64/types.hpp"

namespace rr64 {

inline void func_8000A550() { call(0x8000A550); }  // render_frame: begin frame (probable)
inline void func_8000B00C() { call(0x8000B00C); }  // render_frame: end/submit frame (probable)
inline void func_8000B1C8() { call(0x8000B1C8); }  // game_frame: end of frame
inline void func_8000B1DC(f32 frame_seconds, u16 mode) { call(0x8000B1DC, frame_seconds, mode); } // variable timestep (probable)
inline void func_8000B2D0() { call(0x8000B2D0); }  // game_state_tick: every 90/120 frames
inline void func_8000BF8C(s32 arg) { call(0x8000BF8C, arg); } // game_frame: before state logic
inline void func_80012180(s32 bar) { call(0x80012180, bar); } // render_frame: profiler (probable)
inline void func_8001EF8C() { call(0x8001EF8C); }  // state_transition_post
inline void func_8001F9BC() { call(0x8001F9BC); }  // game_state_tick: before any state change
inline void func_80048034() { call(0x80048034); }  // state_transition_post
inline void func_80048978() { call(0x80048978); }  // state_transition_post
inline s32 func_800589B4(f32 clock, s32 value) { return call<s32>(0x800589B4, clock, value); }
inline void func_80058DBC() { call(0x80058DBC); }  // game_frame: after state logic
inline void func_8007AB74(s32 arg) { call(0x8007AB74, arg); } // state_transition_post

} // namespace rr64
