#pragma once

#include "rr64/types.hpp"

// Big-endian reads from ROM / asset byte buffers, independent of host order.
namespace rr64 {

inline u16 read_be16(const u8* p) {
    return static_cast<u16>((p[0] << 8) | p[1]);
}

inline u32 read_be32(const u8* p) {
    return (static_cast<u32>(p[0]) << 24) | (static_cast<u32>(p[1]) << 16) |
           (static_cast<u32>(p[2]) << 8) | static_cast<u32>(p[3]);
}

inline s16 read_be16s(const u8* p) { return static_cast<s16>(read_be16(p)); }
inline s32 read_be32s(const u8* p) { return static_cast<s32>(read_be32(p)); }

} // namespace rr64
