// How busy the road is to be, and one leftover function (0x800743C0).
#include "common.h"
#include "race/density.h"

f32 g_cops_per_km = 0.5f;
f32 g_peds_per_km = 1.5f;
f32 g_traffic_per_km = 3.0f;

s32 func_800743C0(void) {
    return 1;
}
