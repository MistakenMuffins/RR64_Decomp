#pragma once

// String helpers of the game. Strings are game addresses (u32).

#include "rr64/types.hpp"

namespace rr64 {

// Copies at most n-1 characters of `src` to `dest` and always ends `dest`
// with a 0. Returns `dest`.
u32 str_copy_n(u32 dest, u32 src, s32 n);

} // namespace rr64
