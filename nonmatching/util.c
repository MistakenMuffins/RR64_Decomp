// Attempts for util.c's asm functions. All are off only in register choice: the ROM puts
// the result straight into $v0 and fills branch delay slots from the target.
#include "common.h"

f32 clamp_f(f32 x, f32 lo, f32 hi) {
    return x < lo ? lo : (hi < x ? hi : x);
}

s32 clamp_i(s32 x, s32 lo, s32 hi) {
    return x < lo ? lo : (hi < x ? hi : x);
}

f32 wrap_f(f32 x, f32 lo, f32 hi) {
    return x < lo ? hi : (hi < x ? lo : x);
}

s32 wrap_i(s32 x, s32 lo, s32 hi) {
    return x < lo ? hi : (hi < x ? lo : x);
}

s32 min_i(s32 a, s32 b) {
    return b < a ? b : a;
}

s32 max_i(s32 a, s32 b) {
    return a < b ? b : a;
}

f32 min_f(f32 a, f32 b) {
    return a <= b ? a : b;
}

f32 max_f(f32 a, f32 b) {
    return b <= a ? a : b;
}

void str_cat(char *dst, char *src) {
    s32 i = 0;
    s32 j = 0;

    while (dst[j] != 0) {
        j++;
    }
    do {
    } while ((dst[j++] = src[i++]) != 0);
}
