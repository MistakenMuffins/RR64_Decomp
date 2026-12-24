// Table-based atan2, integer power and a guarded sqrtf (0x8001B280 - 0x8001B5F8).
#include "common.h"
#include "ultra.h"
#include "core/atan.h"

extern f32 atan_table[0x401];   // atan(i / 1024), i = 0..1024

// x to the power of n; 1 for n <= 0.
f64 RR_powInt(f64 x, s32 n) {
    f64 result = 1.0;
    s32 i;

    for (i = 0; i < n; i++) {
        result *= x;
    }
    return result;
}

// Fills the table, at start-up.
void RR_atanTableInit(void) {
    s16 i;

    for (i = 0; i < 0x400; i++) {
        atan_table[i] = atanf(i * (1.0f / 1024.0f));
    }
    atan_table[0x400] = PI / 4;
}

// atan(slope), for a slope of 0 - 1.
f32 RR_atanTableLookup(f32 slope) {
    return atan_table[(s16)(slope * 1024.0f)];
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
    s32 x_larger = 1;
    s32 quadrant;
    f32 slope;

    quadrant = RR_atanFoldQuadrant(&x, &y);

    if (y == 0.0f && x == 0.0f) {
        return 0.0f;
    }
    if (x == y) {
        return (quadrant - 1) * (PI / 2) + PI / 4;
    }
    if (y < x) {
        slope = y / x;
    } else {
        slope = x / y;
        x_larger = 0;
    }
    if (x_larger == 1) {
        switch (quadrant) {
            case 1:
                return RR_atanTableLookup(slope);
            case 2:
                return PI - RR_atanTableLookup(slope);
            case 3:
                return RR_atanTableLookup(slope) + PI;
            default:
                return 2 * PI - RR_atanTableLookup(slope);
        }
    } else {
        switch (quadrant) {
            case 1:
                return PI / 2 - RR_atanTableLookup(slope);
            case 2:
                return RR_atanTableLookup(slope) + PI / 2;
            case 3:
                return 3 * PI / 2 - RR_atanTableLookup(slope);
            default:
                return RR_atanTableLookup(slope) + 3 * PI / 2;
        }
    }
}

// Square root; 0 for what is less than 0.
f32 RR_sqrtfSafe(f32 x) {
    if (x < 0.0f) {
        return 0.0f;
    }
    return sqrtf(x);
}
