#ifndef COMMON_H
#define COMMON_H

typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;
typedef signed long long s64;
typedef unsigned long long u64;
typedef float f32;
typedef double f64;

#define NULL ((void *)0)

#include "constants.h"

typedef struct Vec2f {
    f32 x, y;
} Vec2f;

typedef struct Vec3f {
    f32 x, y, z;
} Vec3f;

typedef struct Vec4f {
    f32 x, y, z, w;
} Vec4f;

typedef struct Vec4c {
    s8 x, y, z, w;
} Vec4c;

typedef struct Vec3s {
    s16 x, y, z;
} Vec3s;

// N64 vertex (same layout as libultra's Vtx_t).
typedef struct Vtx {
    s16 ob[3];
    u16 flag;               // UNUSED: never read
    s16 tc[2];              // texture coordinates; only the RSP reads them
    u8 cn[4];
} Vtx;

#define PI 3.14159265f
#define FLT_MAX 3.4028235e38f   // the largest f32

#define ARRAY_COUNT(array) ((s32)(sizeof(array) / sizeof((array)[0])))

#define fabsf(x) ((f32)__builtin_fabs(x))  // gives abs.s

#endif
