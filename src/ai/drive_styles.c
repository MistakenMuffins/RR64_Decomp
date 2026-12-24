// How the computer riders drive, by the drive_id of their profile. A table only (.data 0x800A3D80 - 0x800A42C8).
#include "common.h"
#include "ai/racer.h"

// Five for each level, the best rider's first; the cops ride by the first too.
DriveStyle g_drive_styles[26] = {
    // id, steer_stiffness, max_error, grip_bonus, slide_bonus, corner_grip, brake_grip, front_slip_limit,
    // rear_slip_limit, edge_margin, dodge_stiffness, gap_stiffness, ignored_traffic

    // level 1
    {10, 600.0f,  10.0f, 0.05f, 0.05f, 1.0f,  0.85f, 0.3f,  0.3f,  0.75f, 4.0f, 3.0f, 22},
    {11, 500.0f,  10.0f, 0.05f, 0.05f, 0.9f,  0.8f,  0.3f,  0.3f,  0.75f, 4.0f, 3.0f, 30},
    {12, 400.0f,  10.0f, 0.04f, 0.04f, 0.85f, 0.8f,  0.3f,  0.3f,  0.75f, 4.0f, 3.0f, 30},
    {13, 400.0f,  10.0f, 0.03f, 0.03f, 0.8f,  0.75f, 0.4f,  0.4f,  0.75f, 4.0f, 3.0f, 30},
    {14, 400.0f,  10.0f, 0.02f, 0.02f, 0.8f,  0.75f, 0.5f,  0.5f,  0.75f, 4.0f, 3.0f, 30},

    // level 2
    {17, 600.0f,  10.0f, 0.04f, 0.04f, 1.0f,  0.85f, 0.3f,  0.3f,  0.75f, 4.0f, 3.0f, 30},
    {18, 500.0f,  10.0f, 0.04f, 0.04f, 0.9f,  0.8f,  0.3f,  0.3f,  0.75f, 4.0f, 3.0f, 25},
    {19, 400.0f,  10.0f, 0.03f, 0.03f, 0.9f,  0.8f,  0.3f,  0.3f,  0.75f, 4.0f, 3.0f, 40},
    {20, 400.0f,  10.0f, 0.03f, 0.03f, 0.9f,  0.75f, 0.4f,  0.4f,  0.75f, 4.0f, 3.0f, 40},
    {21, 400.0f,  10.0f, 0.02f, 0.02f, 0.8f,  0.75f, 0.5f,  0.5f,  0.75f, 4.0f, 3.0f, 40},

    // level 3
    {24, 600.0f,  10.0f, 0.04f, 0.04f, 0.9f,  0.9f,  0.3f,  0.3f,  1.0f,  4.0f, 3.0f, 30},
    {25, 500.0f,  10.0f, 0.04f, 0.04f, 0.9f,  0.9f,  0.3f,  0.3f,  1.0f,  4.0f, 3.0f, 25},
    {26, 400.0f,  10.0f, 0.03f, 0.03f, 0.9f,  0.85f, 0.3f,  0.3f,  1.0f,  4.0f, 3.0f, 30},
    {27, 400.0f,  10.0f, 0.03f, 0.03f, 0.9f,  0.85f, 0.3f,  0.3f,  0.75f, 4.0f, 3.0f, 30},
    {28, 400.0f,  10.0f, 0.02f, 0.02f, 0.9f,  0.82f, 0.3f,  0.3f,  0.5f,  4.0f, 3.0f, 30},

    // level 4
    {31, 800.0f,  10.0f, 0.04f, 0.04f, 0.9f,  0.85f, 0.3f,  0.3f,  1.5f,  4.0f, 3.0f, 30},
    {32, 800.0f,  10.0f, 0.04f, 0.04f, 0.9f,  0.85f, 0.3f,  0.3f,  1.5f,  4.0f, 3.0f, 25},
    {33, 700.0f,  10.0f, 0.04f, 0.04f, 0.85f, 0.85f, 0.3f,  0.3f,  1.5f,  4.0f, 3.0f, 30},
    {34, 700.0f,  10.0f, 0.04f, 0.04f, 0.85f, 0.85f, 0.3f,  0.3f,  1.5f,  4.0f, 3.0f, 30},
    {35, 600.0f,  10.0f, 0.04f, 0.04f, 0.75f, 0.75f, 0.3f,  0.3f,  0.75f, 4.0f, 3.0f, 30},

    // level 5; the first also in the scooter and insanity races
    {38, 1600.0f, 5.0f,  0.06f, 0.06f, 0.9f,  0.9f,  0.3f,  0.3f,  1.8f,  4.0f, 3.0f, 30},
    {39, 1600.0f, 5.0f,  0.06f, 0.06f, 0.9f,  0.9f,  0.2f,  0.2f,  1.8f,  4.0f, 3.0f, 30},
    {40, 1200.0f, 5.0f,  0.06f, 0.06f, 0.9f,  0.9f,  0.3f,  0.3f,  1.8f,  4.0f, 3.0f, 30},
    {41, 1000.0f, 5.0f,  0.06f, 0.06f, 0.9f,  0.9f,  0.4f,  0.4f,  1.8f,  4.0f, 3.0f, 30},
    {42, 400.0f,  10.0f, 0.06f, 0.06f, 0.9f,  0.9f,  0.3f,  0.3f,  1.0f,  4.0f, 3.0f, 30},

    // UNUSED: style 45 (no profile has this id)
    {45, 400.0f,  10.0f, 0.25f, 0.25f, 0.6f,  0.6f,  0.75f, 0.75f, 0.75f, 4.0f, 3.0f, 30},
};
