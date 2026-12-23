// Attempts for util.c's asm functions: all exact with an "older egcs", 4 to 9 instructions off with ours.
//
// Older egcs: the ROM's compiler seems to be older than our egcs 1.1.2 (1.1.1 would fit; not checked
// against a real copy). Changing two places in a copy of our cc1 leaves every matched function matching
// and makes these match (scored function by function, not with a full build):
// - jump.c, jump_optimize: 1.1.2 tests modified_between_p on the pattern of the jump before turning
//   "if (c) { x = a; goto l; } x = b;" into a conditional set. The test always fails, so it never does.
//   The older one has no such test. Exact: the eight here, func_80052668, func_800478A4, RR_saveRead and
//   func_80037B24. (cc1 file: the jne at 0x81171dc and the one at 0x8116d9e become nops.)
// - loop.c, scan_loop: 1.1.2 won't hoist a constant that is set in a conditional part of the loop; the
//   older one does for compiler temporaries. Exact: RR_nodeListBuild, RR_nodeListBuildB,
//   RR_viewBuildMatrices, func_800499E0 and func_8004A378; func_8004A6E8 goes from 139 off to 13,
//   RR_saveWrite from 90 to 35. (cc1: the test at 0x813524a.)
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
