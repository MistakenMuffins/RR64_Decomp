#pragma once

// Game memory: the game's 8 MB of RAM, at the original N64 addresses.
//
// Translated code keeps the original memory layout, so globals, tables and
// heaps stay where the game put them. `Var` and `Array` name a value at a
// fixed address and read/write it like an ordinary variable:
//
//     inline constexpr Var<s32, 0x800A1810> g_state{};
//     g_state = 5;  if (g_state == 1) ...
//
// Layout (same as N64Recomp's rdram): each aligned 32-bit word is stored in
// host byte order, so 16-bit and 8-bit values sit at XOR-adjusted offsets.
// Structs made only of 4-byte fields can be read in place.

#include <cstddef>
#include <type_traits>

#include "rr64/types.hpp"

namespace rr64::mem {

inline constexpr u32 RAM_BASE = 0x80000000u;
inline constexpr u32 RAM_SIZE = 0x800000u; // 8 MB (Expansion Pak)

// Set by the platform layer before any game code runs.
extern u8* ram;

template <typename T>
T& at(u32 addr) {
    if constexpr (sizeof(T) == 1) {
        return *reinterpret_cast<T*>(ram + ((addr ^ 3u) - RAM_BASE));
    } else if constexpr (sizeof(T) == 2) {
        return *reinterpret_cast<T*>(ram + ((addr ^ 2u) - RAM_BASE));
    } else {
        static_assert(sizeof(T) % 4 == 0 && alignof(T) == 4,
                      "wider values must be built from 4-byte fields");
        return *reinterpret_cast<T*>(ram + (addr - RAM_BASE));
    }
}

} // namespace rr64::mem

namespace rr64 {

// A global of type T at a fixed game address.
template <typename T, u32 Addr>
struct Var {
    static constexpr u32 address = Addr;

    T& ref() const { return mem::at<T>(Addr); }
    operator T() const { return ref(); }

    const Var& operator=(T v) const { ref() = v; return *this; }
    const Var& operator+=(T v) const { ref() += v; return *this; }
    const Var& operator-=(T v) const { ref() -= v; return *this; }
    T operator++() const { return ++ref(); }
    T operator--() const { return --ref(); }
    T operator++(int) const { return ref()++; }
    T operator--(int) const { return ref()--; }
};

// N values of type T starting at a fixed game address.
template <typename T, u32 Addr, u32 N>
struct Array {
    static constexpr u32 address = Addr;
    static constexpr u32 size = N;

    T& operator[](u32 i) const { return mem::at<T>(Addr + i * static_cast<u32>(sizeof(T))); }
};

} // namespace rr64
