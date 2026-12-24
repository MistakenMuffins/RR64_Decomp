// How busy the road is to be, and one leftover function.
#include "common.h"
#include "race/density.h"

f32 g_cops_per_km = 0.5f;
f32 g_peds_per_km = 1.5f;
f32 g_traffic_per_km = 3.0f;

// A leftover: always returns 1 and does nothing else.
// UNUSED: nothing calls it.
s32 RR_densityTrue(void) {
    return 1;
}
