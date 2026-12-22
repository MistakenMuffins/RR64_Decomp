#include "rr64/game/strings.hpp"

#include "rr64/mem.hpp"

namespace rr64 {

// orig: 0x8001A46C str_copy_n
u32 str_copy_n(u32 dest, u32 src, s32 n) {
    u32 out = dest;
    for (;;) {
        const u8 c = mem::at<u8>(src);
        if (c == 0) {
            break;
        }
        if (--n == 0) {
            break;
        }
        mem::at<u8>(out) = c;
        ++src;
        ++out;
    }
    mem::at<u8>(out) = 0;
    return dest;
}

} // namespace rr64
