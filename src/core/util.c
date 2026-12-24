// Small maths, string and random-number helpers (0x8001A1D0 - 0x8001A604).
#include "common.h"
#include "core/util.h"

static u32 s_rand_seed = 1;

s32 RR_signInt(s32 x) {
    s32 r = 1;

    if (x < 0) {
        r = -1;
    }
    return r;
}

s32 RR_signI(f32 x) {
    s32 r = 1;

    if (x < 0.0f) {
        r = -1;
    }
    return r;
}

f32 RR_signF(f32 x) {
    f32 r = 1.0f;

    if (x < 0.0f) {
        r = -1.0f;
    }
    return r;
}

f32 RR_fmodF(f32 a, f32 b) {
    return a - (s32)(a / b) * b;
}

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

// Quick length of (a, b): the larger plus 3/8 of the smaller.
f32 RR_approxHypot(f32 a, f32 b) {
    if (a < 0.0f) {
        a = -a;
    }
    if (b < 0.0f) {
        b = -b;
    }
    if (b < a) {
        return a + b * 3.0f * 0.125f;
    }
    return b + a * 3.0f * 0.125f;
}

// How far x is outside [lo, hi]; 0 inside.
f32 RR_outsideRange(f32 x, f32 lo, f32 hi) {
    if (lo <= x) {
        if (x <= hi) {
            return 0.0f;
        }
        return x - hi;
    }
    return lo - x;
}

void RR_swapF(f32 *a, f32 *b) {
    f32 t = *b;
    f32 u = *a;

    *a = t;
    *b = u;
}

s32 RR_minI(s32 a, s32 b) {
    if (a <= b) {
        return a;
    }
    return b;
}

s32 RR_maxI(s32 a, s32 b) {
    return b <= a ? a : b;
}

f32 RR_minF(f32 a, f32 b) {
    if (a <= b) {
        return a;
    }
    return b;
}

f32 RR_maxF(f32 a, f32 b) {
    if (b <= a) {
        return a;
    }
    return b;
}

// Copies src to dst; returns the length.
s32 RR_strCopy(char *dst, char *src) {
    s32 n = 0;

    while ((*dst++ = *src++) != 0) {
        n++;
    }
    return n;
}

char *RR_strCopyN(char *dst, char *src, s32 n) {
    char *d = dst;

    while (*src != 0) {
        if (n-- == 0) {
            break;
        }
        *d++ = *src++;
    }
    *d = 0;
    return dst;
}

void RR_strCat(char *dst, char *src) {
    s32 i = 0;
    s32 j = 0;

    while (dst[j] != 0) {
        j++;
    }
loop:
    if ((dst[j++] = src[i++]) != 0) {
        goto loop;
    }
}

void RR_randSeed(u32 seed) {
    s_rand_seed = seed;
}

u32 RR_randNext(void) {
    s_rand_seed = s_rand_seed * 1664525 + 1013904223;
    return s_rand_seed;
}

// Random float in [0, max).
f32 RR_randF(f32 max) {
    u32 r = RR_randNext();

    if (r == 0xFFFFFFFF) {
        r = 0xFFFFFFFE;
    }
    return r * 2.3283064e-10f * max;
}

f32 RR_rand01(void) {
    return RR_randNext() * 2.3283064e-10f;
}

s32 RR_randI(s32 n) {
    return RR_randF(n);
}
