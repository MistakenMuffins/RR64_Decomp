#pragma once

// Calling original game code that hasn't been translated yet, by address:
//
//     call(0x8001F9BC);                              // void()
//     s32 v = call<s32>(0x800589B4, g_clock, v);     // s32(f32, s32)
//
// Arguments follow the N64's calling convention (MIPS O32): the first four
// go in registers (leading floats in f12/f14, everything else in a0-a3, floats
// as raw bits), the rest on the stack. Pointers are game addresses (u32).
// In the hybrid build this runs the recompiled function; in the native build
// every called address must have a C++ translation.

#include <bit>
#include <type_traits>

#include "rr64/types.hpp"

namespace rr64 {

struct GuestCall {
    static constexpr int MAX_STACK_ARGS = 16;

    u32 a[4] = {};       // a0-a3
    f32 f12 = 0.0f;
    f32 f14 = 0.0f;
    u32 stack[MAX_STACK_ARGS] = {}; // arguments 5 and up
    int stack_count = 0;
    u32 v0 = 0;          // integer return value
    f32 f0 = 0.0f;       // float return value
};

// Platform-specific: runs the function at `addr` with the given registers.
void call_raw(u32 addr, GuestCall& regs);

namespace detail {

template <typename T>
u32 to_word(T value) {
    static_assert(sizeof(T) <= 4, "64-bit arguments are not supported yet");
    if constexpr (std::is_same_v<T, f32>) {
        return std::bit_cast<u32>(value);
    } else {
        return static_cast<u32>(value);
    }
}

template <typename T>
void place_arg(GuestCall& c, int index, bool& all_float_so_far, T value) {
    constexpr bool is_float = std::is_same_v<T, f32>;
    if (!is_float) {
        all_float_so_far = false;
    }
    if (index >= 4) {
        c.stack[index - 4] = to_word(value);
        c.stack_count = index - 3;
        return;
    }
    if constexpr (is_float) {
        if (all_float_so_far && index < 2) {
            (index == 0 ? c.f12 : c.f14) = value;
            return;
        }
    }
    c.a[index] = to_word(value);
}

} // namespace detail

template <typename R = void, typename... A>
R call(u32 addr, A... args) {
    static_assert(sizeof...(A) <= 4 + GuestCall::MAX_STACK_ARGS, "too many arguments");
    GuestCall c;
    bool all_float = true;
    int index = 0;
    (detail::place_arg(c, index++, all_float, args), ...);
    call_raw(addr, c);
    if constexpr (std::is_void_v<R>) {
        return;
    } else if constexpr (std::is_same_v<R, f32>) {
        return c.f0;
    } else {
        return static_cast<R>(c.v0);
    }
}

} // namespace rr64
