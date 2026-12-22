#pragma once

// Fixed-width types matching the original N64 code's sizes.
// The N64 is big-endian with 32-bit pointers; portable code must not assume
// either. Anything read straight from ROM/asset data goes through the
// helpers in rr64/endian.hpp, never through a pointer cast.

#include <cstdint>

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;
using s64 = std::int64_t;
using f32 = float;
using f64 = double;

static_assert(sizeof(f32) == 4 && sizeof(f64) == 8);
