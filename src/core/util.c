// Small maths, string and random-number helpers (0x8001A1D0 - 0x8001A604).
#include "common.h"
#include "core/util.h"

#define ONE_OVER_2_32 2.3283064e-10f

static u32 s_rand_seed = 1;

// The sign of a whole number: -1 below 0, else 1 (also for 0).
// UNUSED: nothing calls it
s32 RR_signInt(s32 x) {
    s32 sign = 1;

    if (x < 0) {
        sign = -1;
    }
    return sign;
}

// The sign of a float as a whole number: -1 below 0, else 1 (also for 0).
s32 RR_signI(f32 x) {
    s32 sign = 1;

    if (x < 0.0f) {
        sign = -1;
    }
    return sign;
}

// The same sign as a float: -1 or 1.
// UNUSED: nothing calls it
f32 RR_signF(f32 x) {
    f32 sign = 1.0f;

    if (x < 0.0f) {
        sign = -1.0f;
    }
    return sign;
}

// The rest of a / b, with the sign of a: a minus b times the whole part of the quotient.
// UNUSED: nothing calls it
f32 RR_fmodF(f32 a, f32 b) {
    return a - (s32)(a / b) * b;
}

// x, kept in lo .. hi: the nearer end if it is outside.
f32 RR_clampF(f32 x, f32 lo, f32 hi) {
    if (x < lo) {
        return lo;
    }
    if (hi < x) {
        return hi;
    }
    return x;
}

// RR_clampF for whole numbers.
s32 RR_clampI(s32 x, s32 lo, s32 hi) {
    if (x < lo) {
        return lo;
    }
    if (hi < x) {
        return hi;
    }
    return x;
}

// x, or the other end if it is outside lo .. hi: lo above hi, hi below lo. How far outside doesn't matter.
// UNUSED: nothing calls it
f32 RR_wrapF(f32 x, f32 lo, f32 hi) {
    if (x < lo) {
        return hi;
    }
    if (hi < x) {
        return lo;
    }
    return x;
}

// RR_wrapF for whole numbers: for lists that start again at the other end.
s32 RR_wrapI(s32 x, s32 lo, s32 hi) {
    if (x < lo) {
        return hi;
    }
    if (hi < x) {
        return lo;
    }
    return x;
}

// Quick length of (a, b), without a root: the larger side plus 3/8 of the smaller. At most 7 % too long and 3 % too
// short.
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

// How far x is outside lo .. hi, always positive; 0 inside.
f32 RR_outsideRange(f32 x, f32 lo, f32 hi) {
    if (lo <= x) {
        if (x <= hi) {
            return 0.0f;
        }
        return x - hi;
    }
    return lo - x;
}

// Swaps *a and *b.
void RR_swapF(f32 *a, f32 *b) {
    f32 t = *b;
    f32 u = *a;

    *a = t;
    *b = u;
}

// The smaller of two whole numbers.
s32 RR_minI(s32 a, s32 b) {
    if (a <= b) {
        return a;
    }
    return b;
}

// The larger of two whole numbers.
// UNUSED: nothing calls it
s32 RR_maxI(s32 a, s32 b) {
    return b <= a ? a : b;
}

// The smaller of two floats.
f32 RR_minF(f32 a, f32 b) {
    if (a <= b) {
        return a;
    }
    return b;
}

// The larger of two floats.
f32 RR_maxF(f32 a, f32 b) {
    if (b <= a) {
        return a;
    }
    return b;
}

// Copies the string src to dst, with the 0 at the end; returns the length without it. dst has to be large enough.
s32 RR_strCopy(char *dst, char *src) {
    s32 length = 0;

    while ((*dst++ = *src++) != 0) {
        length++;
    }
    return length;
}

// Copies at most max_length characters of src and ends dst with a 0; returns dst. dst needs room for one more than
// max_length.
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

// Adds the string src to the end of dst: looks for dst's 0 and copies from there on.
// UNUSED: nothing calls it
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

// Starts the random numbers from seed: the same seed gives the same numbers.
void RR_randSeed(u32 seed) {
    s_rand_seed = seed;
}

// The next random number, 32 bits: a linear congruential generator, the last number times a constant plus another.
u32 RR_randNext(void) {
    s_rand_seed = s_rand_seed * 1664525 + 1013904223;
    return s_rand_seed;
}

// Random float from 0 to max: a random number divided by 2^32, times max. See ORIGINAL BUG below.
f32 RR_randF(f32 max) {
    u32 r = RR_randNext();

    // ORIGINAL BUG: this is there to keep the result below max, but a float has only 24 bits: everything from
    // 0xFFFFFF80 on is rounded up to 2^32, and the result is max. So one call of RR_randI(n) in 33 million returns n,
    // and whoever picks from a list with it reads one past the end. Probably meant to be sure of 0 to n - 1.
    if (r == 0xFFFFFFFF) {
        r = 0xFFFFFFFE;
    }
    return r * ONE_OVER_2_32 * max;
}

// Random float from 0 to 1: a random number divided by 2^32. Can be 1 itself, once in 33 million.
f32 RR_rand01(void) {
    return RR_randNext() * ONE_OVER_2_32;
}

// Random whole number from 0 to n - 1: RR_randF(n) with the fraction cut off. Very seldom n itself, see the ORIGINAL
// BUG in RR_randF.
s32 RR_randI(s32 n) {
    return RR_randF(n);
}
