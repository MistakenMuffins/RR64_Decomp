// Attempts for util.c's asm functions. They don't match with our KMC build of egcs 1.1.2.
//
// Why: KMC added its own modified_between_p(PATTERN(temp), ...) checks to jump_optimize (jump.c), which
// stop "if (c) { x = a; goto l; } x = b;" from becoming a conditional set. Plain egcs doesn't have them:
// clampI, clampF, wrapI and wrapF are exact with tools/vendor/oldgcc-2.91.66. minI, maxI, minF and maxF
// aren't yet. "Older egcs" in other notes here means a patched copy of our cc1 (those checks and the
// loop.c rule removed). See "Which egcs?" in docs/compiler.md.
#include "common.h"

f32 RR_clampF(f32 x, f32 lo, f32 hi) {
    if (x < lo) {
        return lo;
    }
    if (hi < x) {
        return hi;
    }
    return x;
}

s32 RR_clampI(s32 x, s32 lo, s32 hi) {
    if (x < lo) {
        return lo;
    }
    if (hi < x) {
        return hi;
    }
    return x;
}

f32 RR_wrapF(f32 x, f32 lo, f32 hi) {
    if (x < lo) {
        return hi;
    }
    if (hi < x) {
        return lo;
    }
    return x;
}

s32 RR_wrapI(s32 x, s32 lo, s32 hi) {
    if (x < lo) {
        return hi;
    }
    if (hi < x) {
        return lo;
    }
    return x;
}

s32 RR_minI(s32 a, s32 b) { if (a <= b) return a; return b; }

s32 RR_maxI(s32 a, s32 b) { return b <= a ? a : b; }

f32 RR_minF(f32 a, f32 b) { if (a <= b) return a; return b; }

f32 RR_maxF(f32 a, f32 b) { if (b <= a) return a; return b; }
