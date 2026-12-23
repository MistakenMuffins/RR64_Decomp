// Small maths, string and random-number helpers (0x8001A1E4 - 0x8001A604).
// The INCLUDE_ASM ones differ only in register choice; attempts in nonmatching/util.c.
#include "common.h"
#include "include_asm.h"

extern u32 D_8009DC30;

s32 sign_i(f32 x) {
    s32 r = 1;

    if (x < 0.0f) {
        r = -1;
    }
    return r;
}

f32 sign_f(f32 x) {
    f32 r = 1.0f;

    if (x < 0.0f) {
        r = -1.0f;
    }
    return r;
}

f32 fmod_f(f32 a, f32 b) {
    return a - (s32)(a / b) * b;
}

INCLUDE_ASM("asm/nonmatchings/util", clamp_f);

INCLUDE_ASM("asm/nonmatchings/util", clamp_i);

INCLUDE_ASM("asm/nonmatchings/util", wrap_f);

INCLUDE_ASM("asm/nonmatchings/util", wrap_i);

// Quick length of (a, b): the larger plus 3/8 of the smaller.
f32 approx_hypot(f32 a, f32 b) {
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
f32 outside_range(f32 x, f32 lo, f32 hi) {
    if (lo <= x) {
        if (x <= hi) {
            return 0.0f;
        }
        return x - hi;
    }
    return lo - x;
}

void swap_f(f32 *a, f32 *b) {
    f32 t = *b;
    f32 u = *a;

    *a = t;
    *b = u;
}

INCLUDE_ASM("asm/nonmatchings/util", min_i);

INCLUDE_ASM("asm/nonmatchings/util", max_i);

INCLUDE_ASM("asm/nonmatchings/util", min_f);

INCLUDE_ASM("asm/nonmatchings/util", max_f);

// Copies src to dst; returns the length.
s32 str_copy(char *dst, char *src) {
    s32 n = 0;

    while ((*dst++ = *src++) != 0) {
        n++;
    }
    return n;
}

char *str_copy_n(char *dst, char *src, s32 n) {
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

INCLUDE_ASM("asm/nonmatchings/util", str_cat);

void rand_seed(u32 seed) {
    D_8009DC30 = seed;
}

u32 rand_next(void) {
    D_8009DC30 = D_8009DC30 * 1664525 + 1013904223;
    return D_8009DC30;
}

// Random float in [0, max).
f32 rand_f(f32 max) {
    u32 r = rand_next();

    if (r == 0xFFFFFFFF) {
        r = 0xFFFFFFFE;
    }
    return r * 2.3283064e-10f * max;
}

f32 rand_01(void) {
    return rand_next() * 2.3283064e-10f;
}

s32 rand_i(s32 n) {
    return rand_f(n);
}
