// Table-based atan2, integer power and a guarded sqrtf (0x8001B280 - 0x8001B5F8).
#include "common.h"

extern f32 atan_table[0x401];   // atan(i / 1024), i = 0..1024
f32 func_8009C830(f32);          // atan, probably (calls func_8009C860(x, 1.0f))

f64 RR_powInt(f64 x, s32 n) {
    f64 r = 1.0;
    s32 i;

    for (i = 0; i < n; i++) {
        r *= x;
    }
    return r;
}

void RR_atanTableInit(void) {
    s16 i;

    for (i = 0; i < 0x400; i++) {
        atan_table[i] = func_8009C830(i * (1.0f / 1024.0f));
    }
    atan_table[0x400] = PI / 4;
}

f32 RR_atanTableLookup(f32 t) {
    return atan_table[(s16)(t * 1024.0f)];
}

// Makes *x and *y positive and returns the quadrant they were in (1..4).
s32 RR_atanFoldQuadrant(f32 *x, f32 *y) {
    if (*x >= 0.0f) {
        if (*y >= 0.0f) {
            return 1;
        }
        *y = -*y;
        return 4;
    }
    *x = -*x;
    if (*y >= 0.0f) {
        return 2;
    }
    *y = -*y;
    return 3;
}

// atan2(y, x) in 0..2pi from the table.
f32 RR_atan2Fast(f32 y, f32 x) {
    s32 flag = 1;
    s32 q;
    f32 t;

    q = RR_atanFoldQuadrant(&x, &y);

    if (y == 0.0f && x == 0.0f) {
        return 0.0f;
    }
    if (x == y) {
        return (q - 1) * (PI / 2) + PI / 4;
    }
    if (y < x) {
        t = y / x;
    } else {
        t = x / y;
        flag = 0;
    }
    if (flag == 1) {
        switch (q) {
            case 1:
                return RR_atanTableLookup(t);
            case 2:
                return PI - RR_atanTableLookup(t);
            case 3:
                return RR_atanTableLookup(t) + PI;
            default:
                return 2 * PI - RR_atanTableLookup(t);
        }
    } else {
        switch (q) {
            case 1:
                return PI / 2 - RR_atanTableLookup(t);
            case 2:
                return RR_atanTableLookup(t) + PI / 2;
            case 3:
                return 3 * PI / 2 - RR_atanTableLookup(t);
            default:
                return RR_atanTableLookup(t) + 3 * PI / 2;
        }
    }
}

f32 RR_sqrtfSafe(f32 x) {
    if (x < 0.0f) {
        return 0.0f;
    }
    return sqrtf(x);
}
