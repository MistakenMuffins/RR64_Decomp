#pragma once

// Small helpers for writing N64 display-list commands (src/game/gfx only).

#include "rr64/game/draw.hpp"
#include "rr64/mem.hpp"
#include "rr64/types.hpp"

namespace rr64::gfx_util {

// Appends one 64-bit display-list command.
inline void gfx(u32 w0, u32 w1) {
    const u32 p = g_gfx_head;
    mem::at<u32>(p) = w0;
    mem::at<u32>(p + 4) = w1;
    g_gfx_head = p + 8;
}

// float -> u32 as the N64 build does it (values >= 2^31 handled separately).
inline u32 f32_to_u32(f32 f) {
    if (f >= 2147483648.0f) {
        return static_cast<u32>(static_cast<s32>(f - 2147483648.0f)) | 0x80000000u;
    }
    return static_cast<u32>(static_cast<s32>(f));
}

// 10.2 fixed-point screen coordinate for a texture rectangle; <= 0 becomes 0.
inline u32 coord12(s32 fixed) {
    const s16 v = static_cast<s16>(fixed);
    return v > 0 ? (static_cast<u32>(v) & 0xFFFu) : 0u;
}

// Screen coordinate (pixels) -> coord12.
inline u32 rect_coord(f32 v) {
    return coord12(static_cast<s32>(v * 4.0f));
}

} // namespace rr64::gfx_util
