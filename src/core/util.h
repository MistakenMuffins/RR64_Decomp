#ifndef UTIL_H
#define UTIL_H

// Small maths, string and random-number helpers (util.c).
#include "common.h"

s32 RR_signI(f32 x);
s32 RR_minI(s32 a, s32 b);
f32 RR_minF(f32 a, f32 b);
f32 RR_maxF(f32 a, f32 b);
f32 RR_clampF(f32 x, f32 lo, f32 hi);
s32 RR_clampI(s32 x, s32 lo, s32 hi);
s32 RR_wrapI(s32 x, s32 lo, s32 hi);
f32 RR_outsideRange(f32 x, f32 lo, f32 hi);     // how far x is outside lo .. hi
f32 RR_approxHypot(f32 a, f32 b);
void RR_swapF(f32 *a, f32 *b);
s32 RR_strCopy(char *dst, char *src);           // returns the length
char *RR_strCopyN(char *dst, char *src, s32 max_length);
void RR_randSeed(u32 seed);
f32 RR_randF(f32 max);                          // 0 .. max
f32 RR_rand01(void);
s32 RR_randI(s32 n);                            // 0 .. n - 1

#endif
