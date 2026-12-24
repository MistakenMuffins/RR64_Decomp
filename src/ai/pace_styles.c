// How the computer riders keep to the lead player's pace, by the pace_id of their profile. Tables only
// (.data 0x800A42D0 - 0x800A4820).
#include "common.h"
#include "ai/racer.h"

// PaceStyle.pack_places.
static f32 s_pack_places_none[1] = {0.0f};      // UNUSED: style 19 has no pack (never read)
static f32 s_pack_places[15] = {
    0.0f, 0.0f, 0.0f, 0.3f, 0.3f, 0.6f, 0.6f, 0.6f,
    0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f, 0.8f,
};

PaceStyle g_pace_styles[27] = {
    // id, ahead_throttle: factor, range, gap, ahead_speed: factor, range, gap, rubber_band_scale, throttle,
    // pack_length: min, max, pack_places
    
    // the cops
    {11, 0.5f,  200.0f,   3.0f,     0.5f,  700.0f,   500.0f,   1.0f, 1.0f,  -1.0f, -1.0f,  s_pack_places},

    // level 1
    {12, 0.75f, 300.0f,   150.0f,   0.75f, 150.0f,   450.0f,   1.0f, 1.0f,  -1.0f, -1.0f,  s_pack_places},
    {13, 0.75f, 200.0f,   80.0f,    0.75f, 150.0f,   400.0f,   2.0f, 0.9f,  40.0f, 90.0f,  s_pack_places},
    {14, 0.75f, 150.0f,   50.0f,    0.75f, 100.0f,   350.0f,   3.0f, 0.8f,  40.0f, 90.0f,  s_pack_places},
    {15, 0.75f, 100.0f,   20.0f,    0.75f, 70.0f,    200.0f,   4.0f, 0.7f,  40.0f, 90.0f,  s_pack_places},
    {16, 0.75f, 100.0f,   3.0f,     0.75f, 50.0f,    100.0f,   5.0f, 0.6f,  40.0f, 90.0f,  s_pack_places},

    // level 2
    {19, 0.75f, 250.0f,   250.0f,   0.75f, 500.0f,   350.0f,   1.0f, 1.0f,  -1.0f, -1.0f,  s_pack_places_none},
    {20, 0.75f, 250.0f,   140.0f,   0.75f, 450.0f,   325.0f,   2.0f, 0.9f,  40.0f, 100.0f, s_pack_places},
    {21, 0.7f,  200.0f,   80.0f,    0.75f, 400.0f,   300.0f,   3.0f, 0.85f, 40.0f, 100.0f, s_pack_places},
    {22, 0.7f,  150.0f,   40.0f,    0.75f, 300.0f,   250.0f,   4.0f, 0.8f,  40.0f, 100.0f, s_pack_places},
    {23, 0.65f, 100.0f,   20.0f,    0.75f, 250.0f,   150.0f,   5.0f, 0.75f, 40.0f, 100.0f, s_pack_places},

    // level 3
    {26, 0.8f,  800.0f,   600.0f,   0.75f, 950.0f,   800.0f,   1.0f, 1.0f,  -1.0f, -1.0f,  s_pack_places},
    {27, 0.8f,  600.0f,   400.0f,   0.75f, 800.0f,   600.0f,   2.0f, 0.97f, 45.0f, 100.0f, s_pack_places},
    {28, 0.8f,  400.0f,   200.0f,   0.75f, 600.0f,   400.0f,   3.0f, 0.95f, 45.0f, 100.0f, s_pack_places},
    {29, 0.8f,  290.0f,   90.0f,    0.75f, 550.0f,   350.0f,   4.0f, 0.85f, 45.0f, 100.0f, s_pack_places},
    {30, 0.8f,  250.0f,   50.0f,    0.75f, 450.0f,   250.0f,   5.0f, 0.75f, 45.0f, 100.0f, s_pack_places},

    // level 4
    {33, 0.85f, 1500.0f,  1200.0f,  0.75f, 1800.0f,  1500.0f,  1.0f, 1.0f,  -1.0f, -1.0f,  s_pack_places},
    {34, 0.85f, 1100.0f,  900.0f,   0.75f, 1300.0f,  1100.0f,  1.0f, 1.0f,  25.0f, 130.0f, s_pack_places},
    {35, 0.85f, 800.0f,   600.0f,   0.75f, 1000.0f,  800.0f,   2.0f, 0.95f, 25.0f, 130.0f, s_pack_places},
    {36, 0.85f, 500.0f,   300.0f,   0.75f, 700.0f,   500.0f,   3.0f, 0.85f, 25.0f, 130.0f, s_pack_places},
    {37, 0.85f, 300.0f,   100.0f,   0.75f, 650.0f,   450.0f,   4.0f, 0.75f, 25.0f, 130.0f, s_pack_places},

    // level 5; the first also in the scooter and insanity races
    {40, 0.9f,  12200.0f, 11800.0f, 0.75f, 12500.0f, 12000.0f, 1.0f, 1.0f,  -1.0f, -1.0f,  s_pack_places},
    {41, 0.85f, 11600.0f, 11200.0f, 0.75f, 12000.0f, 11600.0f, 2.0f, 1.0f,  10.0f, 180.0f, s_pack_places},
    {42, 0.8f,  300.0f,   1800.0f,  0.75f, 2000.0f,  1000.0f,  2.0f, 1.0f,  10.0f, 180.0f, s_pack_places},
    {43, 0.8f,  1800.0f,  1600.0f,  0.75f, 1100.0f,  400.0f,   3.0f, 0.95f, 10.0f, 180.0f, s_pack_places},
    {44, 0.8f,  1600.0f,  1300.0f,  0.75f, 600.0f,   300.0f,   3.0f, 0.9f,  10.0f, 180.0f, s_pack_places},

    // UNUSED: style 47 (no profile has this id)
    {47, 0.5f,  600.0f,   200.0f,   0.5f,  1000.0f,  550.0f,   1.0f, 1.0f,  -1.0f, -1.0f,  s_pack_places},
};
