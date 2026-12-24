// Small maths, string and random-number helpers (0x8001A1D0 - 0x8001A604).
#include "common.h"
#include "core/util.h"

#define ONE_OVER_2_32 2.3283064e-10f

static u32 s_rand_seed = 1;

// The signs of x: 1 (also for 0) or -1.
s32 RR_signInt(s32 x) {
    s32 sign = 1;

    if (x < 0) {
        sign = -1;
    }
    return sign;
}

s32 RR_signI(f32 x) {
    s32 sign = 1;

    if (x < 0.0f) {
        sign = -1;
    }
    return sign;
}

f32 RR_signF(f32 x) {
    f32 sign = 1.0f;

    if (x < 0.0f) {
        sign = -1.0f;
    }
    return sign;
}

// The rest of a / b, with the sign of a.
f32 RR_fmodF(f32 a, f32 b) {
    return a - (s32)(a / b) * b;
}

// x, kept in lo .. hi. The Wrap ones start again at the other end instead.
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
    s32 length = 0;

    while ((*dst++ = *src++) != 0) {
        length++;
    }
    return length;
}

// Copies at most max_length characters and ends dst with a 0; returns dst. dst needs room for one more.
char *RR_strCopyN(char *dst, char *src, s32 max_length) {
    char *out = dst;

    while (*src != 0) {
        if (max_length-- == 0) {
            break;
        }
        *out++ = *src++;
    }
    *out = 0;
    return dst;
}

// Adds src to the end of dst.
void RR_strCat(char *dst, char *src) {
    s32 from = 0;
    s32 to = 0;

    while (dst[to] != 0) {
        to++;
    }
loop:
    if ((dst[to++] = src[from++]) != 0) {
        goto loop;
    }
}

void RR_randSeed(u32 seed) {
    s_rand_seed = seed;
}

// The next random number, 32 bits.
u32 RR_randNext(void) {
    s_rand_seed = s_rand_seed * 1664525 + 1013904223;
    return s_rand_seed;
}

// Random float from 0 to max. The test is there to keep it below max, but in a float 0xFFFFFFFE is rounded up as well.
f32 RR_randF(f32 max) {
    u32 r = RR_randNext();

    if (r == 0xFFFFFFFF) {
        r = 0xFFFFFFFE;
    }
    return r * ONE_OVER_2_32 * max;
}

// Random float, 0 - 1.
f32 RR_rand01(void) {
    return RR_randNext() * ONE_OVER_2_32;
}

// Random whole number, 0 to n - 1.
s32 RR_randI(s32 n) {
    return RR_randF(n);
}
