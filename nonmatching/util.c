// Attempts for util.c's asm functions. All are off only in register choice: the ROM puts
// the result straight into $v0 and fills branch delay slots from the target.
#include "common.h"

f32 RR_clampF(f32 x, f32 lo, f32 hi) {
    return x < lo ? lo : (hi < x ? hi : x);
}

s32 RR_clampI(s32 x, s32 lo, s32 hi) {
    return x < lo ? lo : (hi < x ? hi : x);
}

f32 RR_wrapF(f32 x, f32 lo, f32 hi) {
    return x < lo ? hi : (hi < x ? lo : x);
}

s32 RR_wrapI(s32 x, s32 lo, s32 hi) {
    return x < lo ? hi : (hi < x ? lo : x);
}

s32 RR_minI(s32 a, s32 b) {
    return b < a ? b : a;
}

s32 RR_maxI(s32 a, s32 b) {
    return a < b ? b : a;
}

f32 RR_minF(f32 a, f32 b) {
    return a <= b ? a : b;
}

f32 RR_maxF(f32 a, f32 b) {
    return b <= a ? a : b;
}

void RR_strCat(char *dst, char *src) {
    s32 i = 0;
    s32 j = 0;

    while (dst[j] != 0) {
        j++;
    }
    do {
    } while ((dst[j++] = src[i++]) != 0);
}
