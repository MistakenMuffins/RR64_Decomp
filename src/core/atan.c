// Table-based atan2, integer power and a guarded sqrtf (0x8001B280 - 0x8001B5F8).
#include "common.h"
#include "ultra.h"
#include "core/atan.h"

extern f32 atan_table[0x401];   // atan(i / 1024), i = 0..1024

// x to the power of n, by multiplying n times; 1 for n <= 0.
// UNUSED: nothing calls it
f64 RR_powInt(f64 x, s32 n) {
    f64 result = 1.0;
    s32 i;

    for (i = 0; i < n; i++) {
        result *= x;
    }
    return result;
}

// Fills atan_table once at start-up, so that angles need no slow atanf later: entry i is atan(i / 1024), in radians.
// The last one, atan(1), is set by hand.
void RR_atanTableInit(void) {
    s16 i;

    for (i = 0; i < 0x400; i++) {
        atan_table[i] = atanf(i * (1.0f / 1024.0f));
    }
    atan_table[0x400] = PI / 4;
}

// atan(slope) in radians, for a slope of 0 - 1: the table's entry just below it, without blending.
f32 RR_atanTableLookup(f32 slope) {
    return atan_table[(s16)(slope * 1024.0f)];
}

// Makes *x and *y positive, so that the table does for every direction, and returns the quadrant they were in:
// 1 (+x, +y), 2 (-x, +y), 3 (-x, -y), 4 (+x, -y).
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

// The angle of the direction (x, y), 0 to 2 PI, counted from +x towards +y; 0 for (0, 0). A quick atan2 from the table.
// Folds the direction into the first quadrant, looks up the smaller side divided by the larger one (so the slope is at
// most 1), and puts the angle back together from the quadrant and from which side was the larger. Off by up to 1/1000.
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

// Square root, but 0 for x below 0: for differences that rounding can push just under 0.
f32 RR_sqrtfSafe(f32 x) {
    if (x < 0.0f) {
        return 0.0f;
    }
    return sqrtf(x);
}
