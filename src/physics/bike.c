// Bike physics (0x80037AC0 - 0x800415D4, one original file): engine torque, the bike's frame
// and wheel contacts, the angular steps, the wheel spin states, the drive train, the bike's
// pitch/lean, the wheels' grip states, rigid-body helpers, the bike's setup, gear
// changes and the racers' control handlers.
#include "common.h"
#include "ultra.h"
#include "ai/route.h"
#include "audio/sfx.h"
#include "core/atan.h"
#include "core/game_thread.h"
#include "core/pad.h"
#include "core/quat.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "gfx/video.h"
#include "physics/attack.h"
#include "physics/bike.h"
#include "physics/body.h"
#include "physics/collide.h"
#include "race/race_event.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "world/obj.h"
#include "world/particle.h"

// By g_speed_class, the race's level.
//                                    level 1       2       3       4       5 scooter  insan.     cop
static f32 s_bike_max_health[8] =   {  60.0f,  60.0f,  80.0f, 100.0f, 120.0f,  80.0f, 140.0f,  80.0f};
static f32 s_lean_spring_scale[8] = {  0.78f,  0.86f,  0.94f,  1.02f,   1.1f,   0.8f,  1.14f,   1.1f};
// the part of the lean spring left in the air
static f32 s_lean_spring_air[8] =   {   0.0f,  0.05f,   0.1f,  0.15f,   0.2f,   0.0f,  0.25f,   0.2f};
// times BikeParams.max_slide_time
static f32 s_slide_time_scale[8] =  {   0.5f,   0.5f,   0.5f,   0.5f,   0.5f,   0.5f,   0.5f,   0.5f};
// degrees over 45
static f32 s_extra_slip_angle[8] =  {   1.0f,   2.0f,   3.0f,   4.0f,   5.0f,   1.0f,   6.0f,   5.0f};
// index in g_physics.grip_friction
static s32 s_tire_kind[8] =         {      2,      3,      4,      5,      6,      2,      6,      6};

u16 g_damage_x2_all = 0;
u16 g_damage_x4_all = 0;
static u16 s_no_air_reset = 0;
static f32 s_unused_8009F5C8 = 5.0f;
static Vec3f s_vec3_up = {0.0f, 0.0f, 1.0f}; // straight up

s32 g_racer_bikes[BIKE_KIND_COUNT] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
};
static s32 s_unused_8009F658[2] = {0, 0};
s32 g_picked_bikes[4] = {0, 0, 0, 0};
u32 g_picked_skins[4] = {0, 0, 0, 0};

// The 32 bikes, by BIKE_KIND_. RR_bikeReset multiplies the torques and the wheelie and stoppie springs by 1.8.
// Lengths are in metres, angles in radians (0.663 is 38 degrees, 0.349 is 20). BikeParams in bike.h explains the members.
BikeParams g_bike_param_table[BIKE_KIND_COUNT] = {
    { // 0: DuMoto 500
        8250.0f, 6300.0f,                                          // max_rpm, peak_rpm
        57.0f, 40.0f, 53.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.3f,                                        // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.57f, 1.772f, 1.38f, 1.17f, 1.0f, 0.8f},          // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.1f,                                                      // max_slide_time
    },
    { // 1: Firecracker 400
        8250.0f, 6300.0f,                                          // max_rpm, peak_rpm
        61.0f, 40.0f, 54.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.3f,                                        // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.57f, 1.772f, 1.38f, 1.17f, 1.0f, 0.8f},          // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.1f,                                                      // max_slide_time
    },
    { // 2: Firecracker 650
        9150.0f, 7000.0f,                                          // max_rpm, peak_rpm
        62.0f, 46.0f, 55.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.3f,                                        // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.02f, 0.8f},      // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.05f,                                                     // max_slide_time
    },
    { // 3: DuMoto 600
        9150.0f, 7000.0f,                                          // max_rpm, peak_rpm
        66.0f, 46.0f, 56.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.3f,                                        // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.02f, 0.8f},      // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.05f,                                                     // max_slide_time
    },
    { // 4: Firecracker 700
        10000.0f, 8000.0f,                                         // max_rpm, peak_rpm
        69.0f, 51.0f, 63.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.3f,                                        // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 5: DuMoto 750
        10000.0f, 8000.0f,                                         // max_rpm, peak_rpm
        73.0f, 51.0f, 63.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.3f,                                        // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 6: Firecracker 900
        10800.0f, 8700.0f,                                         // max_rpm, peak_rpm
        75.0f, 55.0f, 68.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.32f,                                       // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 7: DuMoto 959
        10800.0f, 8700.0f,                                         // max_rpm, peak_rpm
        79.0f, 55.0f, 67.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.28f,                                       // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 8: Firecracker 1300
        11000.0f, 9000.0f,                                         // max_rpm, peak_rpm
        76.0f, 56.0f, 68.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.3f,                                        // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 6,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.047f, 0.966f},   // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 9: DuMoto 1100
        11000.0f, 9000.0f,                                         // max_rpm, peak_rpm
        81.0f, 56.0f, 69.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.32f,                                       // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 6,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.047f, 0.966f},   // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 10: Unused
        10000.0f, 8000.0f,                                         // max_rpm, peak_rpm
        69.0f, 51.0f, 61.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.3f,                                        // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 11: Unused
        10000.0f, 8000.0f,                                         // max_rpm, peak_rpm
        81.0f, 51.0f, 63.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.3f,                                        // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 12: Rattler 600
        8250.0f, 6300.0f,                                          // max_rpm, peak_rpm
        76.0f, 46.0f, 64.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.44f,                                       // nose_radius, tail_radius, wheelbase
        -0.13f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.57f, 1.772f, 1.38f, 1.17f, 1.0f, 0.8f},          // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.2f,                                                      // max_slide_time
    },
    { // 13: Razorback 650
        8250.0f, 6300.0f,                                          // max_rpm, peak_rpm
        82.0f, 50.0f, 70.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.44f,                                       // nose_radius, tail_radius, wheelbase
        -0.06f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.57f, 1.772f, 1.38f, 1.17f, 1.0f, 0.8f},          // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.3f,                                                      // max_slide_time
    },
    { // 14: Rattler 800
        9150.0f, 7000.0f,                                          // max_rpm, peak_rpm
        84.0f, 53.0f, 65.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.54f,                                       // nose_radius, tail_radius, wheelbase
        -0.06f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.02f, 0.8f},      // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.3f,                                                      // max_slide_time
    },
    { // 15: Razorback 750
        9150.0f, 7000.0f,                                          // max_rpm, peak_rpm
        91.0f, 57.0f, 71.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.44f,                                       // nose_radius, tail_radius, wheelbase
        -0.11f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.02f, 0.8f},      // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.2f,                                                      // max_slide_time
    },
    { // 16: Rattler 950
        10000.0f, 8000.0f,                                         // max_rpm, peak_rpm
        95.0f, 59.0f, 73.0f,                                       // max_torque, idle_torque, redline_torque
        1550.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.64f,                                       // nose_radius, tail_radius, wheelbase
        -0.18f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.3f,                                                      // max_slide_time
    },
    { // 17: Razorback 900
        10000.0f, 8000.0f,                                         // max_rpm, peak_rpm
        104.0f, 65.0f, 81.0f,                                      // max_torque, idle_torque, redline_torque
        1550.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.42f,                                       // nose_radius, tail_radius, wheelbase
        -0.09f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.2f,                                                      // max_slide_time
    },
    { // 18: Rattler 1100
        10800.0f, 8700.0f,                                         // max_rpm, peak_rpm
        101.0f, 63.0f, 78.0f,                                      // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.76f,                                       // nose_radius, tail_radius, wheelbase
        -0.23f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.2f,                                                      // max_slide_time
    },
    { // 19: Razorback 1200
        10800.0f, 8700.0f,                                         // max_rpm, peak_rpm
        110.0f, 69.0f, 85.0f,                                      // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.6f,                                        // nose_radius, tail_radius, wheelbase
        -0.13f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.3f,                                                      // max_slide_time
    },
    { // 20: Rattler 1500
        11000.0f, 9000.0f,                                         // max_rpm, peak_rpm
        103.0f, 64.0f, 80.0f,                                      // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.9f,                                        // nose_radius, tail_radius, wheelbase
        -0.25f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 6,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.047f, 0.966f},   // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.25f,                                                     // max_slide_time
    },
    { // 21: Razorback 1600
        11000.0f, 9000.0f,                                         // max_rpm, peak_rpm
        112.0f, 70.0f, 87.0f,                                      // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.66f,                                       // nose_radius, tail_radius, wheelbase
        -0.02f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 6,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.047f, 0.966f},   // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.25f,                                                     // max_slide_time
    },
    { // 22: Unused
        10000.0f, 8000.0f,                                         // max_rpm, peak_rpm
        93.0f, 59.0f, 72.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.4f,                                        // nose_radius, tail_radius, wheelbase
        -0.13f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.2f,                                                      // max_slide_time
    },
    { // 23: Scootster 125
        6070.0f, 4500.0f,                                          // max_rpm, peak_rpm
        49.0f, 29.0f, 39.0f,                                       // max_torque, idle_torque, redline_torque
        800.0f, 0.26f,                                             // max_braking_torque, max_braking_time
        0.32f, 0.39f, 0.32f,                                       // cg_height, nose_height, tail_height
        0.33f, 0.22f, 1.2f,                                        // nose_radius, tail_radius, wheelbase
        -0.06f, 0.0f, 0.55f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 3,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        2500.0f, 0.6632251f, 1500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.2f,                                                      // max_slide_time
    },
    { // 24: DMG 750
        10000.0f, 8000.0f,                                         // max_rpm, peak_rpm
        81.0f, 51.0f, 63.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.34f,                                       // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        6000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 25: Executioner
        16000.0f, 12000.0f,                                        // max_rpm, peak_rpm
        150.0f, 100.0f, 150.0f,                                    // max_torque, idle_torque, redline_torque
        2600.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 2.04f,                                       // nose_radius, tail_radius, wheelbase
        0.17f, 0.0f, 0.78f,                                        // rider_x, rider_y, rider_height
        4.6f, 1, 6,                                                // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        6000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 26: Hammerhead
        16000.0f, 12000.0f,                                        // max_rpm, peak_rpm
        150.0f, 100.0f, 150.0f,                                    // max_torque, idle_torque, redline_torque
        2600.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 2.04f,                                       // nose_radius, tail_radius, wheelbase
        0.17f, 0.0f, 0.78f,                                        // rider_x, rider_y, rider_height
        4.6f, 1, 6,                                                // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 27: Police
        8255.0f, 6400.0f,                                          // max_rpm, peak_rpm
        66.0f, 40.0f, 56.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.2f,                                        // nose_radius, tail_radius, wheelbase
        -0.06f, 0.0f, 0.55f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.57f, 1.772f, 1.38f, 1.17f, 1.0f, 0.8f},          // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 28: Police
        9150.0f, 7000.0f,                                          // max_rpm, peak_rpm
        73.0f, 46.0f, 57.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.34f,                                       // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.02f, 0.8f},      // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 29: Police
        10000.0f, 8000.0f,                                         // max_rpm, peak_rpm
        81.0f, 51.0f, 63.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.34f,                                       // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 30: Police
        10800.0f, 8700.0f,                                         // max_rpm, peak_rpm
        88.0f, 55.0f, 68.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.34f,                                       // nose_radius, tail_radius, wheelbase
        -0.13f, 0.0f, 0.45f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 5,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.037f, 0.8f},     // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
    { // 31: Police
        11000.0f, 9000.0f,                                         // max_rpm, peak_rpm
        90.0f, 56.0f, 70.0f,                                       // max_torque, idle_torque, redline_torque
        1500.0f, 0.26f,                                            // max_braking_torque, max_braking_time
        0.45f, 0.37f, 0.47f,                                       // cg_height, nose_height, tail_height
        0.29f, 0.21f, 1.34f,                                       // nose_radius, tail_radius, wheelbase
        -0.17f, 0.0f, 0.78f,                                       // rider_x, rider_y, rider_height
        4.71f, 1, 6,                                               // reduction, min_gear, max_gear
        {-2.6f, 2.571f, 1.778f, 1.381f, 1.174f, 1.047f, 0.966f},   // gear_ratio: reverse, 1st - 6th
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, wheelie_angle, stoppie_spring, stoppie_angle
        150.0f, 150.0f, 150.0f,                                    // air_roll_spring, air_pitch_spring, air_yaw_spring
        0.94247776f,                                               // unused_angle
        1.0f,                                                      // max_slide_time
    },
};
static BikeParams *s_bike_params = g_bike_param_table;

// The bikes' bodies, by BIKE_KIND_. RR_bodyLoadParams multiplies the inertia by 1.4, 1.4 and 1.26 and works out
// inv_inertia from it, so the ones here are not used. Each bike has two lines:
//  mass, radius, max_radius, {inertia}, {inv_inertia}, friction_kind, drag_scale,
//  {number of spheres, {the centres: middle, front, rear}, {their radii}}
static BodyParams s_body_param_table[BIKE_KIND_COUNT] = {
    { // 0: DuMoto 500
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 1: Firecracker 400
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 2: Firecracker 650
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 3: DuMoto 600
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 4: Firecracker 700
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 5: DuMoto 750
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 6: Firecracker 900
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.66f, 0.0f, -0.14f}, {-0.66f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 7: DuMoto 959
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.64f, 0.0f, -0.14f}, {-0.64f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 8: Firecracker 1300
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 9: DuMoto 1100
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.66f, 0.0f, -0.14f}, {-0.66f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 10: Unused
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 11: Unused
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 12: Rattler 600
        227.0f, 0.28f, 1.1f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.68f, 0.0f, -0.14f}, {-0.68f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 13: Razorback 650
        237.0f, 0.28f, 1.1f, {40.0f, 94.0f, 92.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.68f, 0.0f, -0.14f}, {-0.68f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 14: Rattler 800
        227.0f, 0.28f, 1.2f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.73f, 0.0f, -0.14f}, {-0.73f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 15: Razorback 750
        237.0f, 0.28f, 1.1f, {40.0f, 94.0f, 92.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.68f, 0.0f, -0.14f}, {-0.68f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 16: Rattler 950
        227.0f, 0.28f, 1.2f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.78f, 0.0f, -0.14f}, {-0.78f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 17: Razorback 900
        237.0f, 0.28f, 1.1f, {40.0f, 94.0f, 92.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 18: Rattler 1100
        227.0f, 0.28f, 1.25f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.85f, 0.0f, -0.14f}, {-0.85f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 19: Razorback 1200
        237.0f, 0.28f, 1.2f, {40.0f, 94.0f, 92.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.77f, 0.0f, -0.14f}, {-0.77f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 20: Rattler 1500
        227.0f, 0.28f, 1.3f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.88f, 0.0f, -0.14f}, {-0.88f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 21: Razorback 1600
        237.0f, 0.28f, 1.15f, {40.0f, 94.0f, 92.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.75f, 0.0f, -0.14f}, {-0.75f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 22: Unused
        227.0f, 0.28f, 1.1f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.68f, 0.0f, -0.14f}, {-0.68f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 23: Scootster 125
        100.0f, 0.24f, 0.9f, {22.0f, 48.0f, 34.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.6f, 0.0f, -0.14f}, {-0.6f, 0.0f, -0.16f}}, {0.25f, 0.27f, 0.22f}},
    },
    { // 24: DMG 750
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 25: Executioner
        306.0f, 0.32f, 1.5f, {60.0f, 175.0f, 135.0f}, {1.0f, 1.0f, 1.0f}, 7, 0.2f,
        {3, {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, -0.14f}, {-1.0f, 0.0f, -0.16f}}, {0.35f, 0.36f, 0.35f}},
    },
    { // 26: Hammerhead
        306.0f, 0.32f, 1.5f, {60.0f, 175.0f, 135.0f}, {1.0f, 1.0f, 1.0f}, 7, 0.2f,
        {3, {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, -0.14f}, {-1.0f, 0.0f, -0.16f}}, {0.35f, 0.36f, 0.35f}},
    },
    { // 27: Police
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.6f, 0.0f, -0.14f}, {-0.6f, 0.0f, -0.16f}}, {0.25f, 0.27f, 0.22f}},
    },
    { // 28: Police
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 29: Police
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 30: Police
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 31: Police
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, 7, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
};
static BodyParams *s_body_params = s_body_param_table;

static f32 s_rpm_smoothing = 0.35f;
static f32 s_rpm_max_step = 2000.0f;
static f32 s_shift_rpm_kick = 1000.0f;

f32 RR_bikeBrakeTorque(Bike *k) {
    f32 ret = 0.0f;
    f32 v = k->brake_timer;

    if (ret < v) {
        f32 max = k->params.max_braking_time;
        if (max < v) {
            k->brake_timer = max;
            v = max;
        }
        return k->params.max_braking_torque * v / max;
    }
    if (k->wheel[WHEEL_FRONT].jammed) {
        ret = k->params.max_braking_torque * 12.0f;
    }
    return ret;
}

// Engine torque.
f32 RR_bikeEngineTorque(Bike *k) {
    f32 s;
    f32 rpm;
    f32 v;
    f32 base;

    s = 1.0f;
    if (k->engine_off != 0) {
        return 0.0f;
    }
    rpm = k->rpm < 1000.0f ? 1000.0f : k->rpm;
    if (rpm <= k->params.peak_rpm) {
        base = k->params.idle_torque + (rpm - 1000.0f) * (k->params.max_torque - k->params.idle_torque) / (k->params.peak_rpm - 1000.0f);
    } else {
        base = k->params.max_torque + (rpm - k->params.peak_rpm) * (k->params.redline_torque - k->params.max_torque) / (k->params.max_rpm - k->params.peak_rpm);
    }
    v = k->desired_rpm;
    if (k->rpm <= v) {
        s = 1.0f;
        if (!(k->params.max_rpm < v)) {
            s = v / k->params.max_rpm;
        }
    } else if (v < k->rpm) {
        s = k->rpm * -0.28f / k->params.max_rpm;
    }
    if (0.0f < k->wheelie_timer) {
        s *= 1.15f;
    }
    s *= k->gravity_scale;
    return base * s;
}

void RR_bikeWheelUpdateSideAxis(Bike *k, BikeWheel *p) {
    RR_vec3Cross(&p->normal_axis, &k->forward_axis, &p->side_axis);
    RR_vec3Normalize(&p->side_axis);
}

// Rebuilds the bike's frame and wheel contacts from the body.
void RR_bikeUpdateAxes(Bike *bk) {
    Body *b = &bk->body;
    f32 cy, sy, cx, sx, cz, sz;
    f32 cb, sb;
    f32 x1, z1, x2, z2, x3, z3, x4, z4, x5, z5, x6;
    f32 k;
    f32 w;
    f32 len;
    f32 dz;
    Vec3f dir;
    Vec3f v;

    cy = __cosf(bk->terrain_pitch);
    sy = __sinf(bk->terrain_pitch);
    cx = __cosf(b->euler_next.x);
    sx = __sinf(b->euler_next.x);
    cz = __cosf(b->euler_next.y);
    sz = __sinf(b->euler_next.y);
    cb = __cosf(b->euler_next.z);
    sb = __sinf(b->euler_next.z);
    bk->forward_axis.x = cb * cy;
    bk->forward_axis.y = sb * cy;
    bk->forward_axis.z = -sy;
    bk->level_side.x = -(sb * cy);
    bk->level_side.y = cb * cy;
    bk->level_side.z = 0.0f;
    RR_vec3Normalize(&bk->level_side);
    RR_vec3Add(&bk->wheel[WHEEL_FRONT].normal_axis, &bk->wheel[WHEEL_REAR].normal_axis, &dir);
    RR_vec3Normalize(&dir);
    dz = dir.z;
    bk->bank_angle = -RR_angleWrap(RR_atan2Fast(RR_vec3Dot(&dir, &bk->level_side), dz));
    bk->cos_bank_angle = __cosf(bk->bank_angle);
    bk->sin_bank_angle = __sinf(bk->bank_angle);
    bk->normal_axis.x = cb * sy * bk->cos_bank_angle + bk->sin_bank_angle * sb;
    bk->normal_axis.y = sb * sy * bk->cos_bank_angle - bk->sin_bank_angle * cb;
    bk->normal_axis.z = cy * bk->cos_bank_angle;
    RR_vec3Cross(&bk->normal_axis, &bk->forward_axis, &bk->side_axis);
    RR_vec3Copy(&bk->normal_axis, &bk->wheel[WHEEL_FRONT].normal_axis);
    RR_vec3Copy(&bk->normal_axis, &bk->wheel[WHEEL_REAR].normal_axis);
    RR_bikeWheelUpdateSideAxis(bk, &bk->wheel[WHEEL_FRONT]);
    RR_bikeWheelUpdateSideAxis(bk, &bk->wheel[WHEEL_REAR]);

    x1 = bk->params.wheelbase * 0.5f;
    z1 = bk->params.cg_height;
    bk->wheel[WHEEL_FRONT].arm.x = x1 * b->axis_x.x - z1 * b->axis_z.x;
    bk->wheel[WHEEL_FRONT].arm.y = x1 * b->axis_x.y - z1 * b->axis_z.y;
    bk->wheel[WHEEL_FRONT].arm.z = x1 * b->axis_x.z - z1 * b->axis_z.z;
    bk->wheel[WHEEL_FRONT].arm_next.x = x1 * b->axis_x_next.x - z1 * b->axis_z_next.x;
    bk->wheel[WHEEL_FRONT].arm_next.y = x1 * b->axis_x_next.y - z1 * b->axis_z_next.y;
    bk->wheel[WHEEL_FRONT].arm_next.z = x1 * b->axis_x_next.z - z1 * b->axis_z_next.z;
    RR_vec3Add(&b->pos, &bk->wheel[WHEEL_FRONT].arm, &bk->wheel[WHEEL_FRONT].pos);
    RR_vec3Add(&b->pos_next, &bk->wheel[WHEEL_FRONT].arm_next, &bk->wheel[WHEEL_FRONT].pos_next);

    x2 = bk->params.wheelbase * 0.5f;
    z2 = bk->params.nose_height;
    bk->front_arm.x = x2 * b->axis_x_next.x + z2 * b->axis_z_next.x;
    bk->front_arm.y = x2 * b->axis_x_next.y + z2 * b->axis_z_next.y;
    bk->front_arm.z = x2 * b->axis_x_next.z + z2 * b->axis_z_next.z;
    RR_vec3Add(&b->pos_next, &bk->front_arm, &bk->front_pos);

    x3 = bk->params.wheelbase * -0.5f;
    z3 = bk->params.tail_height;
    bk->rear_arm.x = x3 * b->axis_x_next.x + z3 * b->axis_z_next.x;
    bk->rear_arm.y = x3 * b->axis_x_next.y + z3 * b->axis_z_next.y;
    bk->rear_arm.z = x3 * b->axis_x_next.z + z3 * b->axis_z_next.z;
    RR_vec3Add(&b->pos_next, &bk->rear_arm, &bk->rear_pos);

    RR_vec3Cross(&b->ang_vel, &bk->wheel[WHEEL_FRONT].arm, &bk->wheel[WHEEL_FRONT].vel);
    RR_vec3Add(&bk->wheel[WHEEL_FRONT].vel, &b->vel, &bk->wheel[WHEEL_FRONT].vel);
    RR_vec3Cross(&b->ang_vel_next, &bk->wheel[WHEEL_FRONT].arm_next, &bk->wheel[WHEEL_FRONT].vel_next);
    RR_vec3Add(&bk->wheel[WHEEL_FRONT].vel_next, &b->vel_next, &bk->wheel[WHEEL_FRONT].vel_next);
    bk->wheel[WHEEL_FRONT].speed_next = RR_vec3Length(&bk->wheel[WHEEL_FRONT].vel_next);

    x4 = bk->params.wheelbase * -0.5f;
    z4 = bk->params.cg_height;
    bk->wheel[WHEEL_REAR].arm.x = x4 * b->axis_x.x - z4 * b->axis_z.x;
    bk->wheel[WHEEL_REAR].arm.y = x4 * b->axis_x.y - z4 * b->axis_z.y;
    bk->wheel[WHEEL_REAR].arm.z = x4 * b->axis_x.z - z4 * b->axis_z.z;
    RR_vec3Add(&b->pos, &bk->wheel[WHEEL_REAR].arm, &bk->draw_rear_pos);
    bk->draw_rear_pos.z -= bk->wheel[WHEEL_REAR].hit_radius;
    if (bk->state == BIKE_STATE_WHEELIE) {
        bk->rear_dx = bk->params.cg_height * __sinf(RR_angleDiff(bk->terrain_pitch, b->euler.y));
        bk->rear_dz = bk->params.cg_height * __cosf(RR_angleDiff(bk->terrain_pitch, b->euler.y));
    } else {
        bk->rear_dx = 0.0f;
        bk->rear_dz = bk->params.cg_height;
    }

    x5 = bk->params.wheelbase * -0.5f - bk->rear_dx;
    z5 = bk->rear_dz;
    bk->wheel[WHEEL_REAR].arm.x = x5 * b->axis_x.x - z5 * b->axis_z.x;
    bk->wheel[WHEEL_REAR].arm.y = x5 * b->axis_x.y - z5 * b->axis_z.y;
    bk->wheel[WHEEL_REAR].arm.z = x5 * b->axis_x.z - z5 * b->axis_z.z;
    bk->wheel[WHEEL_REAR].arm_next.x = x5 * b->axis_x_next.x - z5 * b->axis_z_next.x;
    bk->wheel[WHEEL_REAR].arm_next.y = x5 * b->axis_x_next.y - z5 * b->axis_z_next.y;
    bk->wheel[WHEEL_REAR].arm_next.z = x5 * b->axis_x_next.z - z5 * b->axis_z_next.z;
    RR_vec3Add(&b->pos, &bk->wheel[WHEEL_REAR].arm, &bk->wheel[WHEEL_REAR].pos);
    RR_vec3Add(&b->pos_next, &bk->wheel[WHEEL_REAR].arm_next, &bk->wheel[WHEEL_REAR].pos_next);
    RR_vec3Cross(&b->ang_vel, &bk->wheel[WHEEL_REAR].arm, &bk->wheel[WHEEL_REAR].vel);
    RR_vec3Add(&bk->wheel[WHEEL_REAR].vel, &b->vel, &bk->wheel[WHEEL_REAR].vel);
    RR_vec3Cross(&b->ang_vel_next, &bk->wheel[WHEEL_REAR].arm_next, &bk->wheel[WHEEL_REAR].vel_next);
    RR_vec3Add(&bk->wheel[WHEEL_REAR].vel_next, &b->vel_next, &bk->wheel[WHEEL_REAR].vel_next);
    bk->wheel[WHEEL_REAR].speed_next = RR_vec3Length(&bk->wheel[WHEEL_REAR].vel_next);

    if (2.0f < b->speed_next) {
        w = RR_vec3Dot(&bk->body.ang_vel_next, &b->axis_x);
        RR_vec3Copy(&b->vel_next, &v);
        k = w * bk->params.cg_height;
        v.x += k * b->axis_y.x;
        v.y += k * b->axis_y.y;
        k *= b->axis_y.z;
        v.z += k;
        x6 = RR_vec3Dot(&v, &bk->side_axis);
        k = RR_vec3Dot(&v, &bk->forward_axis);
        len = sqrtf(k * k + x6 * x6);
        if (len != 0.0f) {
            bk->sin_slip_angle = x6 / len;
            bk->cos_slip_angle = k / len;
        } else {
            bk->sin_slip_angle = 0.0f;
            bk->cos_slip_angle = 1.0f;
        }
    } else {
        bk->sin_slip_angle = 0.0f;
        bk->cos_slip_angle = 1.0f;
    }
}

// Moves *p into [lo, hi] by at most the two step sizes.
void RR_moveIntoRange(f32 *p, f32 lo, f32 lo_step, f32 hi, f32 hi_step) {
    f32 t;
    f32 v;

    if (hi < lo) {
        RR_swapF(&lo, &hi);
        RR_swapF(&lo_step, &hi_step);
    }
    if (*p < lo) {
        t = (lo - *p) * 0.5f;
        if (t <= lo_step) {
            if (t <= hi_step) {
                *p = lo;
                lo_step -= t;
                hi_step -= t;
            } else {
                *p += hi_step;
                if (lo - *p < lo_step) {
                    *p = lo;
                } else {
                    *p += lo_step;
                }
                return;
            }
        } else if (t <= hi_step) {
            *p += lo_step;
            lo_step = 0.0f;
            if (lo - *p < hi_step) {
                hi_step -= lo - *p;
                *p = lo;
            } else {
                *p += hi_step;
                return;
            }
        } else {
            *p += lo_step;
            *p += hi_step;
            return;
        }
    }
    if (hi <= *p) {
        t = (*p - hi) * 0.5f;
        if (t <= lo_step) {
            if (t <= hi_step) {
                lo_step -= t;
                hi_step -= t;
                *p = hi;
            } else {
                *p -= hi_step;
                v = *p - hi;
                hi_step = 0.0f;
                if (v < lo_step) {
                    lo_step -= v;
                    *p = hi;
                } else {
                    *p -= lo_step;
                    return;
                }
            }
        } else if (t <= hi_step) {
            *p -= lo_step;
            if (*p - hi < hi_step) {
                *p = hi;
            } else {
                *p -= hi_step;
            }
            return;
        } else {
            *p -= lo_step;
            *p -= hi_step;
            return;
        }
    }
    if (lo_step <= hi_step) {
        hi_step -= lo_step;
        if (hi - *p <= hi_step) {
            *p = hi;
        } else {
            *p += hi_step;
        }
    } else {
        lo_step -= hi_step;
        if (*p - lo <= lo_step) {
            *p = lo;
        } else {
            *p -= lo_step;
        }
    }
}

// The bike's version of RR_bodyIntegrateAngular (no "moving again" test, and some states never rest).
void RR_bikeIntegrateAngular(Bike *k) {
    Body *b = &k->body;
    Vec3f prev_ang_vel;
    Vec4f spin;
    Vec4f dq;
    Vec3f local;
    Vec3f w;
    Vec3f dmom;
    f32 len;
    f32 h;

    if (b->flags & BODY_FLAG_AT_REST) {
        RR_vec3Copy(&b->ang_impulse, &dmom);
    } else {
        dmom.x = g_frame_dt * (b->torque.x + b->ang_impulse.x * g_frame_rate);
        dmom.y = g_frame_dt * (b->torque.y + b->ang_impulse.y * g_frame_rate);
        dmom.z = g_frame_dt * (b->torque.z + b->ang_impulse.z * g_frame_rate);
    }
    RR_vec3Add(&b->ang_mom, &dmom, &b->ang_mom);
    RR_vec3Copy(&b->ang_vel, &prev_ang_vel);
    local.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    local.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    local.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = local.x * b->params.inv_inertia.x;
    w.y = local.y * b->params.inv_inertia.y;
    w.z = local.z * b->params.inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (len > 12.0f) {
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.9f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.9f);
    }
    if (k->state != BIKE_STATE_REAR_SLIDE && k->state != BIKE_STATE_BURNOUT && k->state != BIKE_STATE_STOPPIE &&
        k->state != BIKE_STATE_WHEELIE && b->speed < 0.375f && len < 0.75f && !(b->flags & BODY_FLAG_NO_REST)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= BODY_FLAG_AT_REST;
    }
    h = g_frame_dt * 0.5f;
    spin.x = h * b->ang_vel.x;
    spin.y = h * b->ang_vel.y;
    spin.z = h * b->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &b->quat, &dq);
    RR_quatAdd(&dq, &b->quat, &b->quat);
    RR_quatNormalize(&b->quat, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    RR_axesToEuler(&b->axis_x, &b->axis_y, &b->axis_z, &b->euler);
}

void RR_bikeIntegrateAngularSlow(Bike *bk) {
    Body *b = &bk->body;
    Vec4f spin;
    Vec4f dq;
    Vec3f w;
    Vec3f m;
    Vec3f c;
    f32 dt;
    f32 k;
    f32 n;
    f32 lim;
    f32 s;
    f32 len;
    f32 h;

    dt = g_frame_dt;
    b->ang_mom.x += dt * b->torque.x + b->ang_impulse.x;
    b->ang_mom.y += dt * b->torque.y + b->ang_impulse.y;
    b->ang_mom.z += dt * b->torque.z + b->ang_impulse.z;
    m.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    m.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    m.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = m.x * b->params.inv_inertia.x;
    w.y = m.y * b->params.inv_inertia.y;
    w.z = m.z * b->params.inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    RR_vec3Cross(&bk->forward_axis, &bk->level_side, &c);
    s = RR_vec3Dot(&b->ang_vel, &c);
    b->ang_vel.x -= s * c.x;
    b->ang_vel.y -= s * c.y;
    b->ang_vel.z -= s * c.z;
    k = RR_vec3Dot(&bk->wheel_force, &bk->level_side) / bk->body.params.mass;
    n = RR_vec3Dot(&b->vel, &bk->forward_axis);
    lim = n * n * 0.125f;
    if (0.0f < k) {
        if (lim < k) {
            k = lim;
        }
    } else {
        lim = -lim;
        if (k < lim) {
            k = lim;
        }
    }
    if (1.0f < n) {
        s = k / n;
    } else {
        s = 0.0f;
        if (n < -0.375f) {
            bk->wheel[WHEEL_REAR].new_state = WHEEL_STATE_SLIDING;
        }
    }
    b->ang_vel.x += s * c.x;
    b->ang_vel.y += s * c.y;
    b->ang_vel.z += s * c.z;
    w.x = RR_vec3Dot(&b->ang_vel, &b->axis_x);
    w.y = RR_vec3Dot(&b->ang_vel, &b->axis_y);
    w.z = RR_vec3Dot(&b->ang_vel, &b->axis_z);
    m.x = w.x * b->params.inertia.x;
    m.y = w.y * b->params.inertia.y;
    m.z = w.z * b->params.inertia.z;
    b->ang_mom.x = m.x * b->axis_x.x + m.y * b->axis_y.x + m.z * b->axis_z.x;
    b->ang_mom.y = m.x * b->axis_x.y + m.y * b->axis_y.y + m.z * b->axis_z.y;
    b->ang_mom.z = m.x * b->axis_x.z + m.y * b->axis_y.z + m.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & BODY_FLAG_NO_REST)) {
        RR_vec3Zero(&b->vel);
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= BODY_FLAG_AT_REST;
    }
    h = g_frame_dt * 0.5f;
    spin.x = h * b->ang_vel.x;
    spin.y = h * b->ang_vel.y;
    spin.z = h * b->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &b->quat, &dq);
    RR_quatAdd(&dq, &b->quat, &b->quat);
    RR_quatNormalize(&b->quat, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    RR_axesToEuler(&b->axis_x, &b->axis_y, &b->axis_z, &b->euler);
}

void RR_bikeIntegrateAngularSkid(Bike *bk) {
    Body *b = &bk->body;
    Vec4f spin;
    Vec4f dq;
    Vec3f w;
    Vec3f m;
    Vec3f c;
    f32 k;
    f32 n;
    f32 lim;
    f32 s;
    f32 len;
    f32 h;
    f32 dt;

    RR_vec3Cross(&bk->forward_axis, &bk->level_side, &c);
    s = RR_vec3Dot(&b->ang_vel, &c);
    b->ang_vel.x -= s * c.x;
    b->ang_vel.y -= s * c.y;
    b->ang_vel.z -= s * c.z;
    k = RR_vec3Dot(&bk->wheel_force, &bk->level_side) / bk->body.params.mass;
    n = RR_vec3Dot(&b->vel, &bk->forward_axis);
    lim = n * n * 0.125f;
    if (0.0f < k) {
        if (lim < k) {
            k = lim;
        }
    } else {
        lim = -lim;
        if (k < lim) {
            k = lim;
        }
    }
    if (1.0f < n) {
        s = k / n;
    } else {
        s = 0.0f;
        if (n < -0.375f) {
            bk->wheel[WHEEL_REAR].new_state = WHEEL_STATE_SLIDING;
        }
    }
    b->ang_vel.x += s * c.x;
    b->ang_vel.y += s * c.y;
    b->ang_vel.z += s * c.z;
    w.x = RR_vec3Dot(&b->ang_vel, &b->axis_x);
    w.y = RR_vec3Dot(&b->ang_vel, &b->axis_y);
    w.z = RR_vec3Dot(&b->ang_vel, &b->axis_z);
    m.x = w.x * b->params.inertia.x;
    m.y = w.y * b->params.inertia.y;
    m.z = w.z * b->params.inertia.z;
    dt = g_frame_dt;
    b->ang_mom.x = m.x * b->axis_x.x + m.y * b->axis_y.x + m.z * b->axis_z.x;
    b->ang_mom.y = m.x * b->axis_x.y + m.y * b->axis_y.y + m.z * b->axis_z.y;
    b->ang_mom.z = m.x * b->axis_x.z + m.y * b->axis_y.z + m.z * b->axis_z.z;
    b->ang_mom.x += dt * b->torque.x + b->ang_impulse.x;
    b->ang_mom.y += dt * b->torque.y + b->ang_impulse.y;
    b->ang_mom.z += dt * b->torque.z + b->ang_impulse.z;
    m.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    m.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    m.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = m.x * b->params.inv_inertia.x;
    w.y = m.y * b->params.inv_inertia.y;
    w.z = m.z * b->params.inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & BODY_FLAG_NO_REST)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= BODY_FLAG_AT_REST;
    }
    h = g_frame_dt * 0.5f;
    spin.x = h * b->ang_vel.x;
    spin.y = h * b->ang_vel.y;
    spin.z = h * b->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &b->quat, &dq);
    RR_quatAdd(&dq, &b->quat, &b->quat);
    RR_quatNormalize(&b->quat, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    RR_axesToEuler(&b->axis_x, &b->axis_y, &b->axis_z, &b->euler);
}

void RR_bikeIntegrateAngularGrip(Bike *bk) {
    Body *b = &bk->body;
    Vec3f prev_ang_vel;
    Vec4f spin;
    Vec4f dq;
    Vec3f w;
    Vec3f m;
    Vec3f c;
    f32 dt;
    f32 k;
    f32 n;
    f32 lim;
    f32 len;
    f32 h;

    dt = g_frame_dt;
    b->ang_mom.x += dt * b->torque.x + b->ang_impulse.x;
    b->ang_mom.y += dt * b->torque.y + b->ang_impulse.y;
    b->ang_mom.z += dt * b->torque.z + b->ang_impulse.z;
    RR_vec3Copy(&b->ang_vel, &prev_ang_vel);
    m.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    m.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    m.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = m.x * b->params.inv_inertia.x;
    w.y = m.y * b->params.inv_inertia.y;
    w.z = m.z * b->params.inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    RR_vec3Cross(&bk->forward_axis, &bk->level_side, &c);
    k = RR_vec3Dot(&b->ang_vel, &c);
    b->ang_vel.x -= k * c.x;
    b->ang_vel.y -= k * c.y;
    b->ang_vel.z -= k * c.z;
    k = RR_vec3Dot(&bk->wheel_force, &bk->level_side) / bk->body.params.mass;
    n = RR_vec3Dot(&b->vel, &bk->forward_axis);
    lim = n * n * 0.125f;
    if (0.0f < k) {
        if (lim < k) {
            k = lim;
        }
    } else {
        lim = -lim;
        if (k < lim) {
            k = lim;
        }
    }
    if (1.0f < n) {
        k = k / n;
    } else {
        k = 0.0f;
        if (n < -0.375f) {
            bk->wheel[WHEEL_REAR].new_state = WHEEL_STATE_SLIDING;
        }
    }
    RR_clampF(k, 0.0f, 62.831856f);
    b->ang_vel.x += k * c.x;
    b->ang_vel.y += k * c.y;
    b->ang_vel.z += k * c.z;
    w.x = RR_vec3Dot(&b->ang_vel, &b->axis_x);
    w.y = RR_vec3Dot(&b->ang_vel, &b->axis_y);
    w.z = RR_vec3Dot(&b->ang_vel, &b->axis_z);
    m.x = w.x * b->params.inertia.x;
    m.y = w.y * b->params.inertia.y;
    m.z = w.z * b->params.inertia.z;
    b->ang_mom.x = m.x * b->axis_x.x + m.y * b->axis_y.x + m.z * b->axis_z.x;
    b->ang_mom.y = m.x * b->axis_x.y + m.y * b->axis_y.y + m.z * b->axis_z.y;
    b->ang_mom.z = m.x * b->axis_x.z + m.y * b->axis_y.z + m.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & BODY_FLAG_NO_REST)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= BODY_FLAG_AT_REST;
    }
    h = g_frame_dt * 0.5f;
    spin.x = h * b->ang_vel.x;
    spin.y = h * b->ang_vel.y;
    spin.z = h * b->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &b->quat, &dq);
    RR_quatAdd(&dq, &b->quat, &b->quat);
    RR_quatNormalize(&b->quat, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    RR_axesToEuler(&b->axis_x, &b->axis_y, &b->axis_z, &b->euler);
}

// Adds a wheel's force (force, in its own axes) to the bike's accumulators.
void RR_bikeWheelAddForce(Bike *k, BikeWheel *p) {
    Body *b = &k->body;

    k->wheel_force.x += k->forward_axis.x * p->force.x + p->side_axis.x * p->force.y + p->normal_axis.x * p->force.z;
    k->wheel_force.y += k->forward_axis.y * p->force.x + p->side_axis.y * p->force.y + p->normal_axis.y * p->force.z;
    k->wheel_force.z += k->forward_axis.z * p->force.x + p->side_axis.z * p->force.y + p->normal_axis.z * p->force.z;
    b->force.x += k->forward_axis.x * p->force.x + p->side_axis.x * p->force.y + p->normal_axis.x * p->force.z;
    b->force.y += k->forward_axis.y * p->force.x + p->side_axis.y * p->force.y + p->normal_axis.y * p->force.z;
    b->force.z += k->forward_axis.z * p->force.x + p->side_axis.z * p->force.y + p->normal_axis.z * p->force.z;
}

void RR_bikeWheelAddTorque(Bike *k, BikeWheel *p) {
    Body *b = &k->body;
    Vec3f t;

    RR_vec3Cross(&p->arm_next, &p->normal_axis, &t);
    b->torque.x += p->force.z * t.x;
    b->torque.y += p->force.z * t.y;
    b->torque.z += p->force.z * t.z;
    RR_vec3Cross(&p->arm_next, &p->side_axis, &t);
    b->torque.x += p->force.y * t.x;
    b->torque.y += p->force.y * t.y;
    b->torque.z += p->force.y * t.z;
    RR_vec3Cross(&p->arm_next, &k->forward_axis, &t);
    b->torque.x += p->force.x * t.x;
    b->torque.y += p->force.x * t.y;
    b->torque.z += p->force.x * t.z;
}

void RR_bikeWheelSpinAir(Bike *k, BikeWheel *p) {
    f32 target;
    f32 rate;
    f32 t;
    f32 ratio;

    if (p->is_front == 1) {
        rate = RR_bikeBrakeTorque(k);
        target = 0.0f;
    } else {
        t = RR_bikeEngineTorque(k);
        ratio = k->params.reduction * k->params.gear_ratio[k->gear];
        target = k->desired_rpm * 0.10471976f / ratio;
        rate = ratio * fabsf(t);
        if (k->tumbling) {
            rate = target = 0.0f;
        }
    }
    RR_moveIntoRange(&p->omega, target, rate * g_frame_dt / p->moment, 0.0f, 0.0f);
    p->torque = 0.0f;
}

void RR_bikeWheelSpinRolling(Bike *k, BikeWheel *p) {
    p->omega = RR_vec3Dot(&k->body.vel_next, &k->forward_axis) / (p->radius * k->speed_scale);
    p->torque = 0.0f;
}

void RR_bikeWheelSpinStopped(Bike *k, BikeWheel *p) {
    p->omega = RR_vec3Dot(&k->body.vel_next, &k->forward_axis) / (p->radius * k->speed_scale);
    p->torque = 0.0f;
}

void RR_bikeWheelSpinSliding(Bike *k, BikeWheel *p) {
    f32 target;
    f32 rate;
    f32 t;
    f32 ratio;
    f32 cur;

    p->torque = -p->force.x * p->radius * 1.1f;
    cur = RR_vec3Dot(&k->body.vel_next, &k->forward_axis) / (p->radius * k->speed_scale);
    if (p->is_front == 1) {
        rate = RR_bikeBrakeTorque(k);
        target = 0.0f;
    } else {
        t = RR_bikeEngineTorque(k);
        ratio = k->params.reduction * k->params.gear_ratio[k->gear];
        target = k->desired_rpm * 0.10471976f / ratio;
        rate = ratio * fabsf(t);
        if (k->tumbling) {
            rate = target = 0.0f;
        }
    }
    RR_moveIntoRange(&p->omega, target, rate * g_frame_dt / p->moment, cur, fabsf(p->torque) * g_frame_dt / p->moment);
    p->torque = 0.0f;
}

void RR_bikeWheelSpinUpdate(Bike *k, BikeWheel *p) {
    switch (p->state) {
        case WHEEL_STATE_STOPPED:
            RR_bikeWheelSpinStopped(k, p);
            break;
        case WHEEL_STATE_ROLLING:
            RR_bikeWheelSpinRolling(k, p);
            break;
        case WHEEL_STATE_AIR:
            RR_bikeWheelSpinAir(k, p);
            break;
        case WHEEL_STATE_SLIDING:
            RR_bikeWheelSpinSliding(k, p);
            break;
    }
    if (p->omega < 0.0f) {
        p->omega = 0.0f;
    }
}

void RR_bikeWheelUpdateState(Bike *k, BikeWheel *p) {
    f32 ratio;

    if (p->jammed) {
        p->jam_timer += g_frame_dt;
    }
    RR_vec3Dot(&k->body.vel_next, &k->forward_axis);
    ratio = p->radius * k->speed_scale;
    switch (p->new_state) {
        case WHEEL_STATE_ROLLING:
            if (p->omega * ratio < 1.0f && 0.0f < k->brake_timer) {
                if (RR_vec3Length(&k->body.impulse) == 0.0f) {
                    p->omega = 0.0f;
                    p->new_state = WHEEL_STATE_STOPPED;
                }
            }
            break;
        case WHEEL_STATE_STOPPED:
            if (p->jammed && 3.0f < p->jam_timer) {
                p->jammed = 0;
                p->jam_timer = 0.0f;
            }
            if (0.375f < p->omega * (p->radius * k->speed_scale)) {
                p->new_state = WHEEL_STATE_ROLLING;
            }
            break;
        case WHEEL_STATE_SLIDING:
            if (p->speed_next < 3.0f && p->omega * ratio < 1.5f) {
                if (0.0f < k->brake_timer) {
                    p->new_state = WHEEL_STATE_STOPPED;
                    p->omega = 0.0f;
                } else {
                    p->new_state = WHEEL_STATE_ROLLING;
                }
            }
            break;
    }
    p->state = p->new_state;
    if (p->new_state == WHEEL_STATE_SLIDING) {
        p->sliding_fract = 1.0f;
    } else if (p->new_state != WHEEL_STATE_ROLLING) {
        p->sliding_fract = 0.0f;
    }
}

void RR_bikeWheelStartSlide(BikeWheel *p) {
    p->new_state = WHEEL_STATE_SLIDING;
    p->sliding_fract = 1.0f;
}

// Engine speed, the stall/restart timer, the drive state from the two wheels.
void RR_bikeUpdateState(Bike *k) {
    Body *b = &k->body;
    Vec3f push;
    f32 a;

    RR_bikeWheelUpdateState(k, &k->wheel[WHEEL_FRONT]);
    RR_bikeWheelUpdateState(k, &k->wheel[WHEEL_REAR]);
    if (!(2.0f < k->wheel[WHEEL_REAR].omega * k->wheel[WHEEL_REAR].radius) && k->engine_off != 0) {
        if (0.0f < k->rpm) {
            k->rpm = k->rpm + (k->desired_rpm - k->rpm) * 0.1f;
        } else {
            k->rpm = 0.0f;
        }
    } else {
        k->rpm = k->params.reduction * k->params.gear_ratio[k->gear] * k->wheel[WHEEL_REAR].omega * 9.549296f;
    }
    if (k->rpm < 0.0f) {
        k->rpm = 0.0f;
    }
    if (k->rpm == 0.0f && k->engine_off != 0) {
        if (k->start_timer == 0.0f) {
            if (k->racer->is_cpu) {
                a = ((k->racer->id + 3) * 17 + RR_randI(3)) % 20 * 0.05f;
                if (g_state_time > a) {
                    k->start_timer = g_frame_dt;
                }
            } else {
                if (g_state_time >= 1.0f || k->desired_rpm > 1000.0f) {
                    k->start_timer = g_frame_dt;
                }
            }
        } else {
            k->start_timer += g_frame_dt;
            if (1.0f <= k->start_timer) {
                k->start_timer = 0.0f;
                k->rpm = 1000.0f;
            }
        }
    }
    if (k->state == BIKE_STATE_AIRBORNE) {
        k->speed_factor = 1.0f;
    } else {
        k->speed_factor = 1.0f - g_surface_props[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_ROLL];
        k->speed_factor *= __sinf(k->terrain_pitch) * 0.2f + 1.0f;
    }
    k->avg_rpm += s_rpm_smoothing * RR_clampF(k->speed_factor * k->rpm - k->avg_rpm, -s_rpm_max_step, s_rpm_max_step);
    if (k->tumbling) {
        if (k->wheel[WHEEL_FRONT].state != WHEEL_STATE_AIR) {
            k->wheel[WHEEL_FRONT].state = WHEEL_STATE_SLIDING;
        }
        if (k->wheel[WHEEL_REAR].state != WHEEL_STATE_AIR) {
            k->wheel[WHEEL_REAR].state = WHEEL_STATE_SLIDING;
        }
        if (k->on_side) {
            k->state = k->new_state;
            return;
        }
    }
    switch (k->wheel[WHEEL_FRONT].state) {
        case WHEEL_STATE_STOPPED:
            switch (k->wheel[WHEEL_REAR].state) {
                case WHEEL_STATE_STOPPED:
                    k->new_state = BIKE_STATE_STOPPED;
                    RR_vec3Zero(&k->body.vel);
                    RR_vec3Zero(&k->body.vel_next);
                    RR_vec3Zero(&k->wheel[WHEEL_FRONT].vel);
                    RR_vec3Zero(&k->wheel[WHEEL_REAR].vel);
                    RR_vec3Zero(&k->wheel[WHEEL_FRONT].vel_next);
                    RR_vec3Zero(&k->wheel[WHEEL_REAR].vel_next);
                    k->body.speed = 0.0f;
                    k->body.speed_next = 0.0f;
                    k->wheel[WHEEL_FRONT].speed_next = 0.0f;
                    k->wheel[WHEEL_REAR].speed_next = 0.0f;
                    break;
                case WHEEL_STATE_ROLLING:
                    k->new_state = BIKE_STATE_RIDING;
                    break;
                case WHEEL_STATE_SLIDING:
                    k->new_state = BIKE_STATE_BURNOUT;
                    break;
                case WHEEL_STATE_AIR:
                    k->new_state = BIKE_STATE_STOPPIE;
                    break;
            }
            break;
        case WHEEL_STATE_ROLLING:
            switch (k->wheel[WHEEL_REAR].state) {
                case WHEEL_STATE_STOPPED:
                    k->new_state = BIKE_STATE_RIDING;
                    break;
                case WHEEL_STATE_ROLLING:
                    k->new_state = BIKE_STATE_RIDING;
                    break;
                case WHEEL_STATE_SLIDING:
                    k->new_state = BIKE_STATE_REAR_SLIDE;
                    break;
                case WHEEL_STATE_AIR:
                    k->new_state = BIKE_STATE_STOPPIE;
                    break;
            }
            break;
        case WHEEL_STATE_SLIDING:
            switch (k->wheel[WHEEL_REAR].state) {
                case WHEEL_STATE_STOPPED:
                    k->new_state = BIKE_STATE_FRONT_SLIDE;
                    break;
                case WHEEL_STATE_ROLLING:
                    k->new_state = BIKE_STATE_FRONT_SLIDE;
                    break;
                case WHEEL_STATE_SLIDING:
                    k->new_state = BIKE_STATE_SLIDING;
                    break;
                case WHEEL_STATE_AIR:
                    k->new_state = BIKE_STATE_STOPPIE_SLIDE;
                    break;
            }
            break;
        case WHEEL_STATE_AIR:
            switch (k->wheel[WHEEL_REAR].state) {
                case WHEEL_STATE_STOPPED:
                    k->new_state = BIKE_STATE_WHEELIE;
                    break;
                case WHEEL_STATE_ROLLING:
                    k->new_state = BIKE_STATE_WHEELIE;
                    break;
                case WHEEL_STATE_SLIDING:
                    k->new_state = BIKE_STATE_WHEELIE_SLIDE;
                    break;
                case WHEEL_STATE_AIR:
                    k->new_state = BIKE_STATE_AIRBORNE;
                    break;
            }
            break;
    }
    k->state = k->new_state;
    if (k->state == BIKE_STATE_AIRBORNE) {
        k->body.flags |= BODY_FLAG_NO_REST;
    } else {
        k->body.flags &= ~BODY_FLAG_NO_REST;
    }
    if (k->state == BIKE_STATE_RIDING) {
        if (RR_vec3Dot(&k->forward_axis, &b->vel) < 1.0f) {
            RR_vec3Scale(&k->forward_axis, &push, 1.0f);
            RR_vec3Add(&b->vel, &push, &b->vel);
            RR_vec3Add(&b->vel_next, &push, &b->vel_next);
        }
    }
}

void RR_bikePitchToGround(Bike *k) {
    Body *b = &k->body;

    b->euler.y = k->terrain_pitch * 0.5f + b->euler.y * 0.5f;
}

void RR_bikeAlignToTravel(Bike *k) {
    Body *b = &k->body;

    b->euler.y = k->terrain_pitch * 0.5f + b->euler.y * 0.5f;
    b->euler.z = RR_angleWrap(b->euler.z + RR_angleDiff(RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)), b->euler.z) * 0.2f);
}

void RR_bikeWheelieAlign(Bike *bk) {
    Body *b = &bk->body;
    f32 h = bk->terrain_pitch;
    f32 k = 0.5f;
    f32 t = 1.0f;
    f32 y = h * k - bk->params.wheelie_angle;

    if (1.25f < bk->wheelie_timer) {
        if (!(2.25f < bk->wheelie_timer)) {
            t = bk->wheelie_timer - 1.25f;
        }
        y = RR_minF(b->euler.y - t * 0.05f, y);
    }
    b->euler.y = k * y + (1.0f - k) * b->euler.y;
    b->euler.z = RR_angleWrap(b->euler.z + RR_angleDiff(RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)), b->euler.z) * 0.2f);
}

void RR_bikeYawToVelocity(Bike *bk, f32 k) {
    Body *b = &bk->body;

    b->euler.z = RR_angleWrap(b->euler.z + k * 0.25f * RR_angleDiff(RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)), b->euler.z));
}

void RR_bikeLiftOutOfGround(Bike *k, f32 a, f32 b, f32 c) {
    Body *bd = &k->body;
    Vec3f va;
    Vec3f vb;
    Vec3f vc;
    f32 d;

    if (a < c && b < c) {
        if (c <= 0.15f) {
            c *= 0.5f;
        } else {
            c = c + 0.075f - 0.15f;
        }
        RR_vec3Scale(&k->normal_axis, &vc, c / k->normal_axis.z);
        RR_vec3Add(&k->wheel[WHEEL_FRONT].pos, &vc, &k->wheel[WHEEL_FRONT].pos);
        RR_vec3Add(&k->wheel[WHEEL_REAR].pos, &vc, &k->wheel[WHEEL_REAR].pos);
        RR_vec3Add(&k->draw_rear_pos, &vc, &k->draw_rear_pos);
        RR_vec3Add(&bd->pos, &vc, &bd->pos);
        return;
    }
    if (a <= 0.15f) {
        a *= 0.5f;
    } else {
        a = a + 0.075f - 0.15f;
    }
    if (b <= 0.15f) {
        b *= 0.5f;
    } else {
        b = b + 0.075f - 0.15f;
    }
    if (0.0f <= b && 0.0f <= a) {
        if (a < b) {
            a += (b - a) * 0.5f;
        } else if (b < a) {
            b += (a - b) * 0.5f;
        }
    }
    RR_vec3Scale(&k->normal_axis, &va, a / k->normal_axis.z);
    RR_vec3Scale(&k->normal_axis, &vb, b / k->normal_axis.z);
    RR_vec3Scale(&bd->axis_z, &vc, k->params.cg_height);
    RR_vec3Add(&k->wheel[WHEEL_FRONT].pos, &va, &k->wheel[WHEEL_FRONT].pos);
    RR_vec3Add(&k->wheel[WHEEL_REAR].pos, &vb, &k->wheel[WHEEL_REAR].pos);
    RR_vec3Add(&k->draw_rear_pos, &vb, &k->draw_rear_pos);
    bd->pos.x = (k->wheel[WHEEL_FRONT].pos.x + k->draw_rear_pos.x) * 0.5f;
    bd->pos.y = (k->wheel[WHEEL_FRONT].pos.y + k->draw_rear_pos.y) * 0.5f;
    bd->pos.z = (k->wheel[WHEEL_FRONT].pos.z + k->draw_rear_pos.z) * 0.5f;
    RR_vec3Add(&bd->pos, &vc, &bd->pos);
    if (bd->axis_z.z != 0.0f) {
        k->front_sus_travel = a / bd->axis_z.z;
        k->rear_sus_travel = b / bd->axis_z.z;
    } else {
        k->front_sus_travel = 0.15f;
        k->rear_sus_travel = 0.15f;
    }
    if (0.0f < k->wheelie_timer || (k->state == BIKE_STATE_WHEELIE && k->body.euler.y < -k->params.wheelie_angle)) {
        RR_bikeWheelieAlign(k);
        return;
    }
    if (k->wheel[WHEEL_FRONT].state == WHEEL_STATE_AIR || k->wheel[WHEEL_REAR].state == WHEEL_STATE_AIR) {
        return;
    }
    bd->euler.z = RR_angleWrap(RR_atan2Fast(k->wheel[WHEEL_FRONT].pos.y - k->wheel[WHEEL_REAR].pos.y,
                                            k->wheel[WHEEL_FRONT].pos.x - k->wheel[WHEEL_REAR].pos.x));
    d = sqrtf((k->wheel[WHEEL_FRONT].pos.x - k->wheel[WHEEL_REAR].pos.x) *
              (k->wheel[WHEEL_FRONT].pos.x - k->wheel[WHEEL_REAR].pos.x) +
              (k->wheel[WHEEL_FRONT].pos.y - k->wheel[WHEEL_REAR].pos.y) *
              (k->wheel[WHEEL_FRONT].pos.y - k->wheel[WHEEL_REAR].pos.y));
    bd->euler.y = -RR_angleWrap(RR_atan2Fast(k->wheel[WHEEL_FRONT].pos.z - k->wheel[WHEEL_REAR].pos.z, d));
    if (k->state == BIKE_STATE_RIDING) {
        if (!k->hit_hard && k->wheel[WHEEL_REAR].slide_timer < k->params.max_slide_time &&
            k->wheel[WHEEL_FRONT].slide_timer < k->params.max_slide_time &&
            k->wheel[WHEEL_REAR].sliding_fract == 0.0f && k->wheel[WHEEL_FRONT].sliding_fract == 0.0f) {
            RR_bikeYawToVelocity(k, 1.0f);
        }
        if (k->state == BIKE_STATE_RIDING) {
            bd->euler.x = RR_clampF(bd->euler.x, -1.4660766f, 1.4660766f);
        }
    }
}

void RR_bikeClampRoll(Bike *k) {
    Body *b = &k->body;

    if (1.4660766f < b->euler_next.x) {
        b->euler_next.x = 1.4660766f;
    } else if (b->euler_next.x < -1.4660766f) {
        b->euler_next.x = -1.4660766f;
    } else {
        return;
    }
    RR_eulerToQuat(&b->euler_next, &b->quat_next);
    RR_quatToAxes(&b->quat_next, &b->axis_x_next, &b->axis_y_next, &b->axis_z_next);
}

void RR_bodyLimitImpulse(Body *b, Vec3f *v, Vec3f *n, u16 kind) {
    f32 lv = RR_vec3Length(v);
    f32 ln = RR_vec3Length(n);
    f32 ke = b->params.mass * 0.5f * b->speed * b->speed;
    f32 e = lv * 0.5f * ln * lv * ln / RR_bodyInertiaAbout(b, n, kind);

    if (ke < e) {
        RR_vec3Scale(v, v, sqrtf(ke / e));
    }
}

// The bike's ground contacts: finds the ground (or the vehicle) under the two wheels, the body and
// the two ends of the frame, bounces whatever is too deep, picks the wheels' next states, then moves
// the bike out of the ground.
void RR_bikeGroundContacts(Bike *bk) {
    Body *b = &bk->body;
    SurfaceInfo *tbl = g_surface_props;
    f32 depth[5];           // how far each obj is into the ground
    Vec3f spray;
    Vec3f imp;
    Vec3f ang;
    Vec3f side;
    Vec3f spin;
    Vec3f front;            // the frame's front end
    Vec3f rear;             // and its rear end
    Vec3f front_arm;
    Vec3f rear_arm;
    Vec3f arm;
    Vec3f n;
    Vec3f vel;
    Vec3f pos;
    f32 hit = 0.0f;
    f32 max_hit = -1.0f;
    u16 was_off = bk->off_world;
    f32 h0;
    f32 h1;
    f32 a0;
    f32 c0;
    f32 a1;
    f32 c1;
    f32 a2;
    f32 c2;
    f32 a3;
    f32 c3;
    f32 a4;
    f32 c4;
    f32 d;
    f32 k;
    f32 max;
    s32 which;
    s32 i;

    for (i = 0; i < 5; i++) {
        bk->prev_surface[i] = bk->obj[i].surface;
    }
    bk->on_side = 0;
    RR_vec3Copy(&bk->wheel[WHEEL_FRONT].pos, &bk->wheel[WHEEL_FRONT].prev_pos);
    RR_vec3Copy(&bk->wheel[WHEEL_REAR].pos, &bk->wheel[WHEEL_REAR].prev_pos);
    RR_vec3Copy(&b->pos, &bk->wheel[WHEEL_FRONT].pos);
    a0 = bk->params.wheelbase * 0.5f;
    c0 = bk->params.cg_height;
    bk->wheel[WHEEL_FRONT].pos.x += a0 * b->axis_x.x - c0 * b->axis_z.x;
    bk->wheel[WHEEL_FRONT].pos.y += a0 * b->axis_x.y - c0 * b->axis_z.y;
    bk->wheel[WHEEL_FRONT].pos.z += a0 * b->axis_x.z - c0 * b->axis_z.z;
    RR_vec3Copy(&b->pos, &bk->wheel[WHEEL_REAR].pos);
    a1 = bk->params.wheelbase * -0.5f - bk->rear_dx;
    c1 = bk->rear_dz;
    bk->wheel[WHEEL_REAR].pos.x += a1 * b->axis_x.x - c1 * b->axis_z.x;
    bk->wheel[WHEEL_REAR].pos.y += a1 * b->axis_x.y - c1 * b->axis_z.y;
    bk->wheel[WHEEL_REAR].pos.z += a1 * b->axis_x.z - c1 * b->axis_z.z;
    RR_vec3Copy(&b->pos, &bk->draw_rear_pos);
    a2 = bk->params.wheelbase * -0.5f;
    c2 = bk->params.cg_height;
    bk->draw_rear_pos.x += a2 * b->axis_x.x - c2 * b->axis_z.x;
    bk->draw_rear_pos.y += a2 * b->axis_x.y - c2 * b->axis_z.y;
    bk->draw_rear_pos.z += a2 * b->axis_x.z - c2 * b->axis_z.z;
    a3 = bk->params.wheelbase * 0.5f;
    c3 = bk->params.nose_height;
    front_arm.x = a3 * b->axis_x.x + c3 * b->axis_z.x;
    front_arm.y = a3 * b->axis_x.y + c3 * b->axis_z.y;
    front_arm.z = a3 * b->axis_x.z + c3 * b->axis_z.z;
    a4 = bk->params.wheelbase * -0.5f;
    c4 = bk->params.tail_height;
    rear_arm.x = a4 * b->axis_x.x + c4 * b->axis_z.x;
    rear_arm.y = a4 * b->axis_x.y + c4 * b->axis_z.y;
    rear_arm.z = a4 * b->axis_x.z + c4 * b->axis_z.z;

    // The front wheel.
    bk->obj[BIKE_POINT_FRONT_WHEEL].x = bk->wheel[WHEEL_FRONT].pos.x * 4.0f;
    bk->obj[BIKE_POINT_FRONT_WHEEL].y = bk->wheel[WHEEL_FRONT].pos.y * 4.0f;
    bk->obj[BIKE_POINT_FRONT_WHEEL].z = (b->pos.z + b->params.max_radius) * 4.0f;
    if (!bk->off_world && RR_objUpdateGround(&bk->obj[BIKE_POINT_FRONT_WHEEL])) {
        h0 = bk->obj[BIKE_POINT_FRONT_WHEEL].z * 0.25f;
        h0 -= RR_clampF(bk->water_depth, 0.0f, 1.3f);
        RR_vec3Copy(&bk->obj[BIKE_POINT_FRONT_WHEEL].normal, &bk->wheel[WHEEL_FRONT].normal_axis);
        depth[BIKE_POINT_FRONT_WHEEL] = h0 - (bk->wheel[WHEEL_FRONT].pos.z - bk->wheel[WHEEL_FRONT].hit_radius);
        RR_objCopy(&bk->obj[BIKE_POINT_FRONT_WHEEL], &bk->obj[BIKE_POINT_FRONT_END]);
        RR_objCopy(&bk->obj[BIKE_POINT_FRONT_WHEEL], &bk->obj[BIKE_POINT_BODY]);
    } else {
        bk->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bk->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bk->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        depth[BIKE_POINT_FRONT_WHEEL] = 0.0f;
        h0 = bk->wheel[WHEEL_FRONT].pos.z - bk->wheel[WHEEL_FRONT].hit_radius;
        RR_objReset(&bk->obj[BIKE_POINT_FRONT_END]);
        RR_objReset(&bk->obj[BIKE_POINT_BODY]);
    }
    if (bk->vehicle_under[BIKE_POINT_FRONT_WHEEL] != NULL) {
        h0 = bk->vehicle_under[BIKE_POINT_FRONT_WHEEL]->body.pos.z + bk->vehicle_under[BIKE_POINT_FRONT_WHEEL]->height;
        bk->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bk->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bk->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        depth[BIKE_POINT_FRONT_WHEEL] = h0 - (bk->wheel[WHEEL_FRONT].pos.z - bk->wheel[WHEEL_FRONT].hit_radius);
    } else if (bk->on_top[BIKE_POINT_FRONT_WHEEL]) {
        h0 = bk->front_wheel_top;
        bk->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bk->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bk->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        depth[BIKE_POINT_FRONT_WHEEL] = h0 - (bk->wheel[WHEEL_FRONT].pos.z - bk->wheel[WHEEL_FRONT].hit_radius);
    }

    // The front end.
    bk->obj[BIKE_POINT_FRONT_END].normal.x = 0.0f;
    bk->obj[BIKE_POINT_FRONT_END].normal.y = 0.0f;
    bk->obj[BIKE_POINT_FRONT_END].normal.z = 1.0f;
    RR_vec3Add(&b->pos, &front_arm, &front);
    if (RR_vec3Dot(&bk->wheel[WHEEL_FRONT].normal_axis, &front_arm) < bk->front_reach * 0.25f) {
        bk->obj[BIKE_POINT_FRONT_END].x = front.x * 4.0f;
        bk->obj[BIKE_POINT_FRONT_END].y = front.y * 4.0f;
        bk->obj[BIKE_POINT_FRONT_END].z = (b->pos.z + b->params.max_radius) * 4.0f;
        if (!bk->off_world && RR_objUpdateGround(&bk->obj[BIKE_POINT_FRONT_END])) {
            depth[BIKE_POINT_FRONT_END] = bk->obj[BIKE_POINT_FRONT_END].z * 0.25f - (front.z - bk->params.nose_radius);
            depth[BIKE_POINT_FRONT_END] -= RR_clampF(bk->water_depth, 0.0f, 1.3f);
            RR_objCopy(&bk->obj[BIKE_POINT_FRONT_END], &bk->obj[BIKE_POINT_BODY]);
        } else {
            depth[BIKE_POINT_FRONT_END] = 0.0f;
            RR_objReset(&bk->obj[BIKE_POINT_BODY]);
        }
        if (bk->vehicle_under[BIKE_POINT_FRONT_END] != NULL) {
            depth[BIKE_POINT_FRONT_END] = bk->vehicle_under[BIKE_POINT_FRONT_END]->body.pos.z;
            depth[BIKE_POINT_FRONT_END] -= front.z - bk->params.nose_radius;
        } else if (bk->on_top[BIKE_POINT_FRONT_END]) {
            depth[BIKE_POINT_FRONT_END] = bk->front_top;
            depth[BIKE_POINT_FRONT_END] -= front.z - bk->params.nose_radius;
        }
    } else {
        depth[BIKE_POINT_FRONT_END] = -10.0f;
        RR_objInit(&bk->obj[BIKE_POINT_FRONT_END]);
    }

    // The body.
    bk->obj[BIKE_POINT_BODY].x = b->pos.x * 4.0f;
    bk->obj[BIKE_POINT_BODY].y = b->pos.y * 4.0f;
    bk->obj[BIKE_POINT_BODY].z = (b->pos.z + b->params.max_radius) * 4.0f;
    if (RR_objUpdateGround(&bk->obj[BIKE_POINT_BODY])) {
        depth[BIKE_POINT_BODY] = bk->obj[BIKE_POINT_BODY].z * 0.25f - (b->pos.z - b->params.radius);
        depth[BIKE_POINT_BODY] -= RR_clampF(bk->water_depth, 0.0f, 1.3f);
        if (bk->off_world) {
            h0 = bk->obj[BIKE_POINT_BODY].z * 0.25f;
            depth[BIKE_POINT_FRONT_WHEEL] = h0 - (bk->wheel[WHEEL_FRONT].pos.z - bk->wheel[WHEEL_FRONT].hit_radius);
        }
        bk->off_world = 0;
        RR_objCopy(&bk->obj[BIKE_POINT_BODY], &bk->obj[BIKE_POINT_REAR_END]);
        RR_objCopy(&bk->obj[BIKE_POINT_BODY], &bk->obj[BIKE_POINT_REAR_WHEEL]);
    } else {
        bk->off_world = 1;
        h0 = 0.0f;
        bk->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bk->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bk->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        depth[BIKE_POINT_FRONT_WHEEL] = 0.0f - (bk->wheel[WHEEL_FRONT].pos.z - bk->wheel[WHEEL_FRONT].hit_radius);
        depth[BIKE_POINT_FRONT_END] = 0.0f - (front.z - bk->params.nose_radius);
        depth[BIKE_POINT_BODY] = 0.0f - (b->pos.z - b->params.radius);
        RR_objReset(&bk->obj[BIKE_POINT_REAR_END]);
        RR_objReset(&bk->obj[BIKE_POINT_REAR_WHEEL]);
    }
    if (bk->vehicle_under[BIKE_POINT_BODY] != NULL) {
        depth[BIKE_POINT_BODY] = bk->vehicle_under[BIKE_POINT_BODY]->body.pos.z +
            bk->vehicle_under[BIKE_POINT_BODY]->height;
        depth[BIKE_POINT_BODY] -= b->pos.z - b->params.radius;
    } else if (bk->on_top[BIKE_POINT_BODY]) {
        depth[BIKE_POINT_BODY] = bk->body_top;
        depth[BIKE_POINT_BODY] -= b->pos.z - b->params.radius;
    }

    // The rear end.
    bk->obj[BIKE_POINT_REAR_END].normal.x = 0.0f;
    bk->obj[BIKE_POINT_REAR_END].normal.y = 0.0f;
    bk->obj[BIKE_POINT_REAR_END].normal.z = 1.0f;
    RR_vec3Add(&b->pos, &rear_arm, &rear);
    if (RR_vec3Dot(&bk->normal_axis, &rear_arm) < bk->rear_reach * 0.25f) {
        bk->obj[BIKE_POINT_REAR_END].x = rear.x * 4.0f;
        bk->obj[BIKE_POINT_REAR_END].y = rear.y * 4.0f;
        bk->obj[BIKE_POINT_REAR_END].z = (b->pos.z + b->params.max_radius) * 4.0f;
        if (bk->off_world) {
            depth[BIKE_POINT_REAR_END] = 0.0f - (rear.z - bk->params.tail_radius);
        } else if (RR_objUpdateGround(&bk->obj[BIKE_POINT_REAR_END])) {
            depth[BIKE_POINT_REAR_END] = bk->obj[BIKE_POINT_REAR_END].z * 0.25f - (rear.z - bk->params.tail_radius);
            depth[BIKE_POINT_REAR_END] -= RR_clampF(bk->water_depth, 0.0f, 1.3f);
        } else {
            depth[BIKE_POINT_REAR_END] = 0.0f;
        }
        RR_objCopy(&bk->obj[BIKE_POINT_REAR_END], &bk->obj[BIKE_POINT_REAR_WHEEL]);
        if (bk->vehicle_under[BIKE_POINT_REAR_END] != NULL) {
            depth[BIKE_POINT_REAR_END] = bk->vehicle_under[BIKE_POINT_REAR_END]->body.pos.z +
                bk->vehicle_under[BIKE_POINT_REAR_END]->height;
            depth[BIKE_POINT_REAR_END] -= rear.z - bk->params.tail_radius;
        } else if (bk->on_top[BIKE_POINT_REAR_END]) {
            depth[BIKE_POINT_REAR_END] = bk->rear_top;
            depth[BIKE_POINT_REAR_END] -= rear.z - bk->params.tail_radius;
        }
    } else {
        depth[BIKE_POINT_REAR_END] = -10.0f;
        RR_objInit(&bk->obj[BIKE_POINT_REAR_END]);
    }

    // The rear wheel.
    bk->obj[BIKE_POINT_REAR_WHEEL].x = bk->wheel[WHEEL_REAR].pos.x * 4.0f;
    bk->obj[BIKE_POINT_REAR_WHEEL].y = bk->wheel[WHEEL_REAR].pos.y * 4.0f;
    bk->obj[BIKE_POINT_REAR_WHEEL].z = (b->pos.z + b->params.max_radius) * 4.0f;
    if (bk->off_world) {
        h1 = 0.0f;
        depth[BIKE_POINT_REAR_WHEEL] = 0.0f - (bk->wheel[WHEEL_REAR].pos.z - bk->wheel[WHEEL_REAR].hit_radius);
        bk->rear_ground_z = h1;
        bk->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bk->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bk->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        bk->obj[BIKE_POINT_REAR_WHEEL].normal.x = 0.0f;
        bk->obj[BIKE_POINT_REAR_WHEEL].normal.y = 0.0f;
        bk->obj[BIKE_POINT_REAR_WHEEL].normal.z = 1.0f;
    } else if (RR_objUpdateGround(&bk->obj[BIKE_POINT_REAR_WHEEL])) {
        h1 = bk->obj[BIKE_POINT_REAR_WHEEL].z * 0.25f;
        h1 -= RR_clampF(bk->water_depth, 0.0f, 1.3f);
        bk->rear_ground_z = h1;
        RR_vec3Copy(&bk->obj[BIKE_POINT_REAR_WHEEL].normal, &bk->wheel[WHEEL_REAR].normal_axis);
        depth[BIKE_POINT_REAR_WHEEL] = h1 - (bk->wheel[WHEEL_REAR].pos.z - bk->wheel[WHEEL_REAR].hit_radius);
    } else {
        h1 = bk->wheel[WHEEL_REAR].pos.z - bk->wheel[WHEEL_REAR].hit_radius;
        bk->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bk->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bk->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        depth[BIKE_POINT_REAR_WHEEL] = 0.0f;
        bk->rear_ground_z = h1;
    }
    if (bk->vehicle_under[BIKE_POINT_REAR_WHEEL] != NULL) {
        h1 = bk->vehicle_under[BIKE_POINT_REAR_WHEEL]->body.pos.z + bk->vehicle_under[BIKE_POINT_REAR_WHEEL]->height;
        bk->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bk->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bk->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        depth[BIKE_POINT_REAR_WHEEL] = h1 - (bk->wheel[WHEEL_REAR].pos.z - bk->wheel[WHEEL_REAR].hit_radius);
    } else if (bk->on_top[BIKE_POINT_REAR_WHEEL]) {
        h1 = bk->rear_wheel_top;
        bk->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bk->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bk->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        depth[BIKE_POINT_REAR_WHEEL] = h1 - (bk->wheel[WHEEL_REAR].pos.z - bk->wheel[WHEEL_REAR].hit_radius);
    }

    for (i = 0; i < 5; i++) {
        if (10.0f < depth[i] && depth[BIKE_POINT_BODY] < 8.0f) {
            depth[i] = 0.0f;
        }
        if (bk->hop_step && depth[i] < 0.0f) {
            depth[i] = 0.0f;
        }
    }
    d = sqrtf((bk->wheel[WHEEL_FRONT].pos.x - bk->wheel[WHEEL_REAR].pos.x) *
              (bk->wheel[WHEEL_FRONT].pos.x - bk->wheel[WHEEL_REAR].pos.x) +
              (bk->wheel[WHEEL_FRONT].pos.y - bk->wheel[WHEEL_REAR].pos.y) *
              (bk->wheel[WHEEL_FRONT].pos.y - bk->wheel[WHEEL_REAR].pos.y));
    bk->terrain_pitch = -RR_angleWrap(RR_atan2Fast(h0 - h1, d));

    // Just went off the ground's edge, or came back: move there and stop.
    if (bk->off_world != was_off) {
        depth[BIKE_POINT_BODY] = (depth[BIKE_POINT_FRONT_WHEEL] + depth[BIKE_POINT_REAR_WHEEL]) * 0.5f;
        b->pos.z += depth[BIKE_POINT_BODY];
        bk->wheel[WHEEL_FRONT].pos.z += depth[BIKE_POINT_BODY];
        bk->wheel[WHEEL_REAR].pos.z += depth[BIKE_POINT_BODY];
        if (bk->wheel[WHEEL_FRONT].state != WHEEL_STATE_AIR && bk->wheel[WHEEL_REAR].state != WHEEL_STATE_AIR) {
            if (bk->state == BIKE_STATE_RIDING && bk->wheel[WHEEL_FRONT].sliding_fract == 0.0f &&
                bk->wheel[WHEEL_REAR].sliding_fract == 0.0f) {
                RR_bikeAlignToTravel(bk);
            } else {
                RR_bikePitchToGround(bk);
            }
        } else if (0.0f < bk->wheelie_timer ||
                   (bk->state == BIKE_STATE_WHEELIE && bk->body.euler.y < -bk->params.wheelie_angle)) {
            RR_bikeWheelieAlign(bk);
        }
        RR_eulerToQuat(&b->euler, &b->quat);
        RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
        return;
    }

    // The body hits the ground.
    if (0.05f < depth[BIKE_POINT_BODY]) {
        RR_vec3Copy(&bk->obj[BIKE_POINT_BODY].normal, &n);
        arm.x = bk->obj[BIKE_POINT_BODY].x * 0.25f - b->pos.x;
        arm.y = bk->obj[BIKE_POINT_BODY].y * 0.25f - b->pos.y;
        arm.z = bk->obj[BIKE_POINT_BODY].z * 0.25f - b->pos.z;
        hit = RR_bodyContactImpulse(b, &n, &arm, tbl[bk->obj[BIKE_POINT_BODY].surface].bounce * 1.05f, 0);
        if (hit < 0.0f) {
            hit = 0.0f;
        }
        max_hit = (hit < max_hit) ? max_hit : hit;
    }
    if (0.15f < depth[BIKE_POINT_BODY]) {
        RR_vec3Scale(&n, &imp, hit);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        RR_vec3Copy(&b->vel, &vel);
        RR_vec3Cross(&b->ang_vel, &arm, &spin);
        RR_vec3Add(&vel, &spin, &vel);
        RR_vec3Reject(&vel, &n, &vel);
        RR_vec3Normalize(&vel);
        k = 0.8f;
        RR_vec3Scale(&vel, &imp, -g_physics.slide_friction[b->params.friction_kind] *
                     tbl[bk->obj[BIKE_POINT_BODY].surface].friction[FRICTION_SLIDE]);
        if (bk->obj[BIKE_POINT_BODY].surface != bk->prev_surface[BIKE_POINT_BODY] && RR_rand01() < k) {
            RR_vec3Cross(&arm, &vel, &side);
            if (b->speed < 10.0f) {
                k = b->speed * 0.1f * k;
            }
            RR_vec3Scale(&imp, &imp, k * 10.0f);
            RR_bodyLimitImpulse(b, &imp, &side, 0);
        }
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        if (RR_instNearView(bk->inst)) {
            RR_vec3Copy(&b->pos, &pos);
            pos.z -= b->params.radius;
            if (1.0f <= tbl[bk->obj[BIKE_POINT_BODY].surface].bounce) {
                RR_hitSparksAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_BODY].normal, bk->racer->is_cpu);
            } else {
                RR_hitDebrisAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_BODY].normal, bk->obj[BIKE_POINT_BODY].surface,
                                bk->racer->is_cpu);
            }
        }
    }
    // The front end hits the ground.
    if (0.05f < depth[BIKE_POINT_FRONT_END]) {
        RR_vec3Copy(&bk->obj[BIKE_POINT_FRONT_END].normal, &n);
        arm.x = bk->obj[BIKE_POINT_FRONT_END].x * 0.25f - b->pos.x;
        arm.y = bk->obj[BIKE_POINT_FRONT_END].y * 0.25f - b->pos.y;
        arm.z = bk->obj[BIKE_POINT_FRONT_END].z * 0.25f - b->pos.z;
        hit = RR_bodyContactImpulse(b, &n, &arm, tbl[bk->obj[BIKE_POINT_FRONT_END].surface].bounce * 1.05f, 0);
        max_hit = (hit < max_hit) ? max_hit : hit;
    }
    if (0.15f < depth[BIKE_POINT_FRONT_END]) {
        RR_vec3Scale(&n, &imp, hit);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        RR_vec3Copy(&b->vel, &vel);
        RR_vec3Cross(&b->ang_vel, &arm, &spin);
        RR_vec3Add(&vel, &spin, &vel);
        RR_vec3Reject(&vel, &n, &vel);
        RR_vec3Normalize(&vel);
        k = 0.8f;
        RR_vec3Scale(&vel, &imp, -g_physics.slide_friction[b->params.friction_kind] *
                     tbl[bk->obj[BIKE_POINT_FRONT_END].surface].friction[FRICTION_SLIDE]);
        if (bk->obj[BIKE_POINT_FRONT_END].surface != bk->prev_surface[BIKE_POINT_FRONT_END] && RR_rand01() < k) {
            RR_vec3Cross(&arm, &vel, &side);
            if (b->speed < 10.0f) {
                k = b->speed * 0.1f * k;
            }
            RR_vec3Scale(&imp, &imp, k * 10.0f);
            RR_bodyLimitImpulse(b, &imp, &side, 0);
        }
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        if (RR_instNearView(bk->inst)) {
            RR_vec3Add(&arm, &b->pos, &pos);
            if (1.0f <= tbl[bk->obj[BIKE_POINT_FRONT_END].surface].bounce) {
                RR_hitSparksAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_FRONT_END].normal, bk->racer->is_cpu);
            } else {
                RR_hitDebrisAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_FRONT_END].normal,
                                bk->obj[BIKE_POINT_FRONT_END].surface, bk->racer->is_cpu);
            }
        }
    }
    // The rear end hits the ground.
    if (0.05f < depth[BIKE_POINT_REAR_END]) {
        RR_vec3Copy(&bk->obj[BIKE_POINT_REAR_END].normal, &n);
        arm.x = bk->obj[BIKE_POINT_REAR_END].x * 0.25f - b->pos.x;
        arm.y = bk->obj[BIKE_POINT_REAR_END].y * 0.25f - b->pos.y;
        arm.z = bk->obj[BIKE_POINT_REAR_END].z * 0.25f - b->pos.z;
        hit = RR_bodyContactImpulse(b, &n, &arm, tbl[bk->obj[BIKE_POINT_REAR_END].surface].bounce * 1.05f, 0);
        max_hit = (hit < max_hit) ? max_hit : hit;
    }
    if (0.15f < depth[BIKE_POINT_REAR_END]) {
        RR_vec3Scale(&n, &imp, hit);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        RR_vec3Copy(&b->vel, &vel);
        RR_vec3Cross(&b->ang_vel, &arm, &spin);
        RR_vec3Add(&vel, &spin, &vel);
        RR_vec3Reject(&vel, &n, &vel);
        RR_vec3Normalize(&vel);
        k = 0.8f;
        RR_vec3Scale(&vel, &imp, -g_physics.slide_friction[b->params.friction_kind] *
                     tbl[bk->obj[BIKE_POINT_REAR_END].surface].friction[FRICTION_SLIDE]);
        if (bk->obj[BIKE_POINT_REAR_END].surface != bk->prev_surface[BIKE_POINT_REAR_END] && RR_rand01() < k) {
            RR_vec3Cross(&arm, &vel, &side);
            if (b->speed < 10.0f) {
                k = b->speed * 0.1f * k;
            }
            RR_vec3Scale(&imp, &imp, k * 10.0f);
            RR_bodyLimitImpulse(b, &imp, &side, 0);
        }
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.4f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        if (RR_instNearView(bk->inst)) {
            RR_vec3Add(&arm, &b->pos, &pos);
            if (1.0f <= tbl[bk->obj[BIKE_POINT_REAR_END].surface].bounce) {
                RR_hitSparksAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_REAR_END].normal, bk->racer->is_cpu);
            } else {
                RR_hitDebrisAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_REAR_END].normal,
                                bk->obj[BIKE_POINT_REAR_END].surface, bk->racer->is_cpu);
            }
        }
    }

    // Which part is deepest?
    which = BIKE_POINT_FRONT_WHEEL;
    max = depth[BIKE_POINT_FRONT_WHEEL];
    for (i = 1; i < 5; i++) {
        if (max < depth[i]) {
            which = i;
            max = depth[i];
        }
    }
    if (25.0f < max_hit) {
        RR_sfxBikeHitGround(bk, max_hit);
    }
    if (which != BIKE_POINT_FRONT_WHEEL && which != BIKE_POINT_REAR_WHEEL) {
        if (max < -0.3f) {
            bk->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_AIR;
            bk->wheel[WHEEL_REAR].new_state = WHEEL_STATE_AIR;
            bk->front_sus_travel = -0.3f;
            bk->rear_sus_travel = -0.3f;
            bk->new_state = BIKE_STATE_AIRBORNE;
            return;
        }
        if (which == BIKE_POINT_BODY &&
            (bk->wheel[WHEEL_FRONT].state == WHEEL_STATE_ROLLING || bk->wheel[WHEEL_REAR].state == WHEEL_STATE_ROLLING ||
             bk->vehicle_under[BIKE_POINT_FRONT_WHEEL] != NULL || bk->vehicle_under[BIKE_POINT_REAR_WHEEL] != NULL ||
             bk->on_top[BIKE_POINT_FRONT_WHEEL] || bk->on_top[BIKE_POINT_REAR_WHEEL])) {
            b->ang_impulse.x -= b->axis_x.x * b->params.inertia.x * b->euler.x;
            b->ang_impulse.y -= b->axis_x.y * b->params.inertia.x * b->euler.x;
            b->ang_impulse.z -= b->axis_x.z * b->params.inertia.x * b->euler.x;
            RR_vec3Copy(&b->pos, &pos);
            pos.z -= b->params.radius;
            if (RR_instNearView(bk->inst) && (g_frame_count + bk->racer->id) % (g_split_screen + 1) == 0) {
                if (1.0f <= tbl[bk->obj[BIKE_POINT_BODY].surface].bounce) {
                    RR_scrapeSparksAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_BODY].normal, bk->racer->is_cpu);
                } else {
                    RR_slideDebrisAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_BODY].normal, bk->obj[BIKE_POINT_BODY].surface,
                                      bk->racer->is_cpu);
                }
            }
            RR_sfxScrape(bk);
        } else {
            bk->on_side = 1;
            bk->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_AIR;
            bk->wheel[WHEEL_REAR].new_state = WHEEL_STATE_AIR;
            // Inferred: max isn't read again, so egcs drops this, but it separates the two uses of 4 below
            // (BIKE_POINT_REAR_END and WHEEL_STATE_AIR).
            if (bk->tumbling) {
                max = 0.0f;
            }
            if (!bk->tumbling) {
                RR_racerCrashCount(bk->racer);
                RR_bikeCrash(bk);
            }
            if (which == BIKE_POINT_BODY) {
                if (bk->tumbling == 1) {
                    bk->new_state = BIKE_STATE_DOWN_BODY;
                }
                RR_vec3Copy(&bk->obj[BIKE_POINT_BODY].normal, &n);
                RR_vec3Scale(&n, &arm, -bk->body.params.radius);
                if (RR_instNearView(bk->inst) && (g_frame_count + bk->racer->id) % (g_split_screen + 1) == 0) {
                    // The offset, not the position: the original's mistake.
                    RR_vec3Add(&b->pos, &arm, &pos);
                    if (1.0f <= tbl[bk->obj[BIKE_POINT_BODY].surface].bounce) {
                        RR_scrapeSparksAdd(&arm, &b->vel, &n, bk->racer->is_cpu);
                    } else {
                        RR_slideDebrisAdd(&arm, &b->vel, &n, bk->obj[BIKE_POINT_BODY].surface, bk->racer->is_cpu);
                    }
                }
            } else if (which == BIKE_POINT_REAR_END) {
                if (bk->tumbling == 1) {
                    bk->new_state = BIKE_STATE_DOWN_REAR;
                }
                depth[BIKE_POINT_BODY] = depth[BIKE_POINT_REAR_END];
                RR_vec3Copy(&bk->obj[BIKE_POINT_REAR_END].normal, &n);
                RR_vec3Copy(&rear_arm, &arm);
                if (RR_instNearView(bk->inst) && (g_frame_count + bk->racer->id) % (g_split_screen + 1) == 0) {
                    RR_vec3Add(&rear_arm, &b->pos, &pos);
                    if (1.0f <= tbl[bk->obj[BIKE_POINT_REAR_END].surface].bounce) {
                        RR_scrapeSparksAdd(&pos, &b->vel, &n, bk->racer->is_cpu);
                    } else {
                        RR_slideDebrisAdd(&pos, &b->vel, &n, bk->obj[BIKE_POINT_REAR_END].surface, bk->racer->is_cpu);
                    }
                }
            } else if (which == BIKE_POINT_FRONT_END) {
                if (bk->tumbling == 1) {
                    bk->new_state = BIKE_STATE_DOWN_FRONT;
                }
                depth[BIKE_POINT_BODY] = depth[BIKE_POINT_FRONT_END];
                RR_vec3Copy(&bk->obj[BIKE_POINT_FRONT_END].normal, &n);
                RR_vec3Copy(&front_arm, &arm);
                if (RR_instNearView(bk->inst) && (g_frame_count + bk->racer->id) % (g_split_screen + 1) == 0) {
                    RR_vec3Add(&front_arm, &b->pos, &pos);
                    if (1.0f <= tbl[bk->obj[BIKE_POINT_FRONT_END].surface].bounce) {
                        RR_scrapeSparksAdd(&pos, &b->vel, &n, bk->racer->is_cpu);
                    } else {
                        RR_slideDebrisAdd(&pos, &b->vel, &n, bk->obj[BIKE_POINT_FRONT_END].surface, bk->racer->is_cpu);
                    }
                }
            }
        }
    } else {
        if (depth[BIKE_POINT_FRONT_WHEEL] < -0.3f) {
            bk->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_AIR;
            depth[BIKE_POINT_FRONT_WHEEL] = 0.0f;
        } else if (0.0f < depth[BIKE_POINT_FRONT_WHEEL] || which == BIKE_POINT_FRONT_WHEEL) {
            if (bk->wheel[WHEEL_FRONT].new_state == WHEEL_STATE_AIR) {
                if (bk->wheel[WHEEL_FRONT].max_sin_slip_angle < fabsf(bk->sin_slip_angle) ||
                    bk->wheel[WHEEL_FRONT].jammed) {
                    RR_bikeWheelStartSlide(&bk->wheel[WHEEL_FRONT]);
                } else {
                    bk->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_ROLLING;
                }
                if (bk->obj[BIKE_POINT_FRONT_WHEEL].surface == SURFACE_WATER) {
                    RR_vec3Copy(&bk->wheel[WHEEL_FRONT].pos, &pos);
                    RR_hitDebrisAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_FRONT_WHEEL].normal,
                                    bk->obj[BIKE_POINT_FRONT_WHEEL].surface, bk->racer->is_cpu);
                }
            }
        } else if (0.0f < bk->wheelie_timer) {
            bk->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_AIR;
            depth[BIKE_POINT_FRONT_WHEEL] = 0.0f;
        }
        if (depth[BIKE_POINT_REAR_WHEEL] < -0.3f) {
            bk->wheel[WHEEL_REAR].new_state = WHEEL_STATE_AIR;
            depth[BIKE_POINT_REAR_WHEEL] = 0.0f;
        } else if (0.0f < depth[BIKE_POINT_REAR_WHEEL] || which == BIKE_POINT_REAR_WHEEL) {
            if (bk->wheel[WHEEL_REAR].new_state == WHEEL_STATE_AIR) {
                if (bk->wheel[WHEEL_REAR].max_sin_slip_angle < fabsf(bk->sin_slip_angle) ||
                    bk->wheel[WHEEL_REAR].jammed) {
                    RR_bikeWheelStartSlide(&bk->wheel[WHEEL_REAR]);
                } else {
                    bk->wheel[WHEEL_REAR].new_state = WHEEL_STATE_ROLLING;
                }
                if (bk->obj[BIKE_POINT_REAR_WHEEL].surface == SURFACE_WATER) {
                    RR_vec3Copy(&bk->wheel[WHEEL_REAR].pos, &pos);
                    RR_hitDebrisAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_REAR_WHEEL].normal,
                                    bk->obj[BIKE_POINT_REAR_WHEEL].surface, bk->racer->is_cpu);
                }
            }
        }
    }

    if (0.15f < depth[BIKE_POINT_FRONT_WHEEL]) {
        RR_vec3Copy(&bk->wheel[WHEEL_FRONT].arm, &arm);
        RR_vec3Copy(&bk->wheel[WHEEL_FRONT].normal_axis, &n);
        hit = RR_bodyContactImpulse(b, &n, &arm, tbl[bk->obj[BIKE_POINT_FRONT_WHEEL].surface].bounce * 0.85f, 0);
        if (bk->wheel[WHEEL_FRONT].state == WHEEL_STATE_AIR) {
            max_hit = RR_maxF(max_hit, hit);
        }
        RR_vec3Scale(&n, &imp, hit);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.3f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        RR_vec3Copy(&b->vel, &vel);
        RR_vec3Cross(&b->ang_vel, &arm, &spin);
        RR_vec3Add(&vel, &spin, &vel);
        k = fabsf(RR_vec3Dot(&bk->side_axis, &vel));
        if (0.0f < k) {
            k /= RR_vec3Length(&vel);
        }
        RR_vec3Reject(&vel, &n, &vel);
        RR_vec3Reject(&vel, &bk->forward_axis, &vel);
        RR_vec3Normalize(&vel);
        RR_vec3Scale(&vel, &imp, -bk->wheel[WHEEL_FRONT].slide_friction *
                     tbl[bk->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE]);
        if (bk->obj[BIKE_POINT_FRONT_WHEEL].surface != bk->prev_surface[BIKE_POINT_FRONT_WHEEL] && RR_rand01() < k) {
            RR_vec3Cross(&arm, &vel, &side);
            if (b->speed < 10.0f) {
                k *= b->speed * 0.1f;
            }
            RR_vec3Scale(&imp, &imp, k * 10.0f);
            RR_bodyLimitImpulse(b, &imp, &side, 0);
        }
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.3f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        if (RR_instNearView(bk->inst)) {
            RR_vec3Add(&b->pos, &arm, &pos);
            if (1.0f <= tbl[bk->obj[BIKE_POINT_FRONT_WHEEL].surface].bounce &&
                bk->wheel[WHEEL_FRONT].state == WHEEL_STATE_AIR) {
                RR_tireSmokeAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_FRONT_WHEEL].normal, bk->racer->is_cpu);
            }
        }
        if (b->params.mass * 10.0f < hit && bk->obj[BIKE_POINT_FRONT_WHEEL].surface == SURFACE_WATER && !bk->tumbling) {
            RR_racerCrashCount(bk->racer);
            RR_bikeCrash(bk);
            bk->water_depth = 1.25f;
        }
    }
    if (0.15f < depth[BIKE_POINT_REAR_WHEEL]) {
        RR_vec3Copy(&bk->wheel[WHEEL_REAR].arm, &arm);
        RR_vec3Copy(&bk->wheel[WHEEL_REAR].normal_axis, &n);
        hit = RR_bodyContactImpulse(b, &n, &arm, tbl[bk->obj[BIKE_POINT_REAR_WHEEL].surface].bounce * 0.85f, 0);
        if (bk->wheel[WHEEL_REAR].state == WHEEL_STATE_AIR) {
            max_hit = RR_maxF(max_hit, hit);
        }
        RR_vec3Scale(&n, &imp, hit);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.3f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        RR_vec3Copy(&b->vel, &vel);
        RR_vec3Cross(&b->ang_vel, &arm, &spin);
        RR_vec3Add(&vel, &spin, &vel);
        k = fabsf(RR_vec3Dot(&bk->side_axis, &vel));
        if (0.0f < k) {
            k /= RR_vec3Length(&vel);
        }
        RR_vec3Reject(&vel, &n, &vel);
        RR_vec3Reject(&vel, &bk->forward_axis, &vel);
        RR_vec3Normalize(&vel);
        RR_vec3Scale(&vel, &imp, -bk->wheel[WHEEL_REAR].slide_friction *
                     tbl[bk->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE]);
        if (bk->obj[BIKE_POINT_REAR_WHEEL].surface != bk->prev_surface[BIKE_POINT_REAR_WHEEL] && RR_rand01() < k) {
            RR_vec3Cross(&arm, &vel, &side);
            if (b->speed < 10.0f) {
                k *= b->speed * 0.1f;
            }
            RR_vec3Scale(&imp, &imp, k * 10.0f);
            RR_bodyLimitImpulse(b, &imp, &side, 0);
        }
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&arm, &imp, &ang);
        RR_vec3Scale(&ang, &ang, 0.3f);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
        if (RR_instNearView(bk->inst)) {
            RR_vec3Add(&b->pos, &arm, &pos);
            if (1.0f <= tbl[bk->obj[BIKE_POINT_REAR_WHEEL].surface].bounce &&
                bk->wheel[WHEEL_REAR].state == WHEEL_STATE_AIR) {
                RR_tireSmokeAdd(&pos, &b->vel, &bk->obj[BIKE_POINT_REAR_WHEEL].normal, bk->racer->is_cpu);
            }
        }
        if (b->params.mass * 10.0f < hit && bk->obj[BIKE_POINT_REAR_WHEEL].surface == SURFACE_WATER && !bk->tumbling) {
            RR_racerCrashCount(bk->racer);
            RR_bikeCrash(bk);
            bk->water_depth = 1.25f;
        }
    }
    if (150.0f < max_hit) {
        RR_sfxWheelsLand(bk, max_hit);
    }
    RR_bikeLiftOutOfGround(bk, depth[BIKE_POINT_FRONT_WHEEL], depth[BIKE_POINT_REAR_WHEEL], depth[BIKE_POINT_BODY]);
    RR_eulerToQuat(&b->euler, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    if (RR_instNearView(bk->inst) && (g_frame_count + bk->racer->id) % (g_split_screen + 1) == 0) {
        if (bk->wheel[WHEEL_FRONT].state == WHEEL_STATE_SLIDING) {
            if (RR_randI(100) < 7) {
                RR_vec3Scale(&bk->forward_axis, &spray, bk->wheel[WHEEL_FRONT].omega * -0.5f *
                             bk->wheel[WHEEL_FRONT].radius);
                RR_vec3Add(&b->vel, &spray, &spray);
                RR_wheelSprayAdd(&bk->wheel[WHEEL_FRONT].pos, &spray, &bk->wheel[WHEEL_FRONT].normal_axis,
                                 bk->obj[BIKE_POINT_FRONT_WHEEL].surface, bk->racer->is_cpu);
            }
        } else if (bk->wheel[WHEEL_FRONT].state == WHEEL_STATE_ROLLING &&
                   bk->obj[BIKE_POINT_FRONT_WHEEL].surface != SURFACE_ROAD && RR_randI(100) < 4) {
            RR_wheelSprayAdd(&bk->wheel[WHEEL_FRONT].pos, &b->vel, &bk->wheel[WHEEL_FRONT].normal_axis,
                             bk->obj[BIKE_POINT_FRONT_WHEEL].surface, bk->racer->is_cpu);
        }
        if (bk->wheel[WHEEL_REAR].state == WHEEL_STATE_SLIDING) {
            if (RR_randI(100) < 7) {
                RR_vec3Scale(&bk->forward_axis, &spray, bk->wheel[WHEEL_REAR].omega * -0.5f *
                             bk->wheel[WHEEL_REAR].radius);
                RR_vec3Add(&b->vel, &spray, &spray);
                RR_wheelSprayAdd(&bk->wheel[WHEEL_REAR].pos, &spray, &bk->wheel[WHEEL_REAR].normal_axis,
                                 bk->obj[BIKE_POINT_REAR_WHEEL].surface, bk->racer->is_cpu);
            }
        } else if (bk->wheel[WHEEL_REAR].state == WHEEL_STATE_ROLLING &&
                   bk->obj[BIKE_POINT_REAR_WHEEL].surface != SURFACE_ROAD && RR_randI(100) < 4) {
            RR_wheelSprayAdd(&bk->wheel[WHEEL_REAR].pos, &b->vel, &bk->wheel[WHEEL_REAR].normal_axis,
                             bk->obj[BIKE_POINT_REAR_WHEEL].surface, bk->racer->is_cpu);
        }
    }
}

void RR_bikeWheelNoPull(BikeWheel *p) {
    if (p->state != WHEEL_STATE_AIR && p->force.z < 0.0f) {
        p->force.x = p->force.y = p->force.z = 0.0f;
    }
}

// The wheel's grip: how far the sideways force is over the limit (p->sliding_fract) and the
// friction to use. *force gets the force, *limit the limit.
f32 RR_bikeWheelGrip(Bike *k, BikeWheel *p, f32 *force, f32 *limit) {
    SurfaceInfo *tbl = g_surface_props;
    f32 slide;
    f32 grip;
    f32 max;
    f32 f;
    f32 t;
    f32 ax;
    f32 az;
    f32 hi;
    f32 mu;
    s32 slip;

    slide = p->is_front ? p->slide_friction * tbl[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE]
        : p->slide_friction * tbl[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE];
    grip = p->is_front ? p->grip_friction * tbl[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP]
        : p->grip_friction * tbl[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_GRIP];
    max = grip * p->force.z;
    if (max < k->body.params.mass) {
        max = k->body.params.mass;
    }
    *limit = max;
    f = sqrtf(p->force.y * p->force.y + p->force.x * p->force.x);
    *force = f;
    if (max < f) {
        ax = fabsf(p->force.y);
        az = fabsf(p->force.x);
        hi = max * 1.55f;
        // The same test as RR_bikeWheelRollForces, but its result is never used.
        if (p->slide_timer > k->params.max_slide_time && (hi < ax || hi < az || hi * 1.5f - ax < az)) {
            slip = 1;
        }
        t = (f - max) / (max * 0.55f);
        p->sliding_fract = t;
        if (p->is_front) {
            if (0.9f < t) {
                p->sliding_fract = 0.9f;
            }
        } else {
            p->sliding_fract = t + 0.01f;
            if (0.99f < p->sliding_fract) {
                p->sliding_fract = 0.99f;
            }
        }
        p->slide_timer += p->sliding_fract * g_frame_dt;
        if (k->params.max_slide_time < p->slide_timer) {
            p->slide_timer = k->params.max_slide_time;
        }
        mu = p->sliding_fract * slide + (1.0f - p->sliding_fract) * grip;
    } else {
        p->slide_timer -= g_frame_dt;
        if (p->slide_timer < 0.0f) {
            p->slide_timer = 0.0f;
        }
        p->sliding_fract = 0.0f;
        mu = grip;
    }
    return mu;
}

// A wheel that is rolling or standing (not WHEEL_STATE_SLIDING): rolling resistance, braking
// and the sideways grip limit.
void RR_bikeWheelRollForces(Bike *k, BikeWheel *p) {
    SurfaceInfo *tbl = g_surface_props;
    Body *b = &k->body;
    Vec3f d;
    Vec3f t;
    f32 roll;
    f32 slide;
    f32 f;
    f32 max;
    f32 grip;
    f32 ax;
    f32 az;
    f32 hi;
    f32 x;
    f32 lim;
    f32 s;
    f32 ks;
    f32 km;

    roll = p->is_front ? tbl[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_ROLL]
        : tbl[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_ROLL];
    slide = p->is_front ? p->slide_friction * tbl[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE]
        : p->slide_friction * tbl[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE];
    grip = p->is_front ? p->grip_friction * tbl[k->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP]
        : p->grip_friction * tbl[k->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_GRIP];
    RR_vec3Copy(&b->vel_next, &d);
    RR_vec3Normalize(&d);
    if (1.0f < b->speed && fabsf(k->turn_angle) < 0.017453292f) {
        if (p->max_sin_slip_angle < fabsf(k->sin_slip_angle)) {
            RR_bikeWheelStartSlide(p);
            b->force.x -= p->slide_side_drag * k->sin_slip_angle * k->side_axis.x;
            b->force.y -= p->slide_side_drag * k->sin_slip_angle * k->side_axis.y;
            b->force.z -= p->slide_side_drag * k->sin_slip_angle * k->side_axis.z;
        } else {
            if (0.0f < p->sliding_fract) {
                b->force.x -= d.x * 0.05f * p->sliding_fract * p->force.z * slide;
                b->force.y -= d.y * 0.05f * p->sliding_fract * p->force.z * slide;
                b->force.z -= d.z * 0.05f * p->sliding_fract * p->force.z * slide;
            } else {
                b->force.x -= p->grip_side_drag * k->sin_slip_angle * k->side_axis.x;
                b->force.y -= p->grip_side_drag * k->sin_slip_angle * k->side_axis.y;
                b->force.z -= p->grip_side_drag * k->sin_slip_angle * k->side_axis.z;
            }
            b->force.x -= roll * d.x * p->force.z;
            b->force.y -= roll * d.y * p->force.z;
            b->force.z -= roll * d.z * p->force.z;
        }
    }
    if (k->state == BIKE_STATE_RIDING || k->state == BIKE_STATE_WHEELIE) {
        return;
    }
    max = grip * p->force.z;
    if (max < b->params.mass) {
        max = b->params.mass;
    }
    f = sqrtf(p->force.y * p->force.y + p->force.x * p->force.x);
    if (max < f) {
        ax = fabsf(p->force.y);
        az = fabsf(p->force.x);
        hi = max * 1.55f;
        if (p->slide_timer > k->params.max_slide_time && (hi < ax || hi < az || hi * 1.5f - ax < az)) {
            RR_bikeWheelStartSlide(p);
        } else if (0.0f < max) {
            lim = max * 0.55f;
            x = (f - max) / lim;
            p->sliding_fract = x;
            lim = 0.99f;
            if (p->is_front) {
                lim = 0.9f;
            }
            if (lim < x) {
                p->sliding_fract = lim;
            }
            p->slide_timer += p->sliding_fract * g_frame_dt;
            if (k->params.max_slide_time < p->slide_timer) {
                p->slide_timer = k->params.max_slide_time;
            }
        }
        s = slide * p->force.z;
        s += (1.0f - p->sliding_fract) * (max - s);
        ks = s / f;
        km = max / f;
        if (ks < km) {
            RR_vec3Scale(&k->side_axis, &t, RR_signI(p->force.y) * (km - ks));
            RR_vec3Add(&k->wheel_force, &t, &k->wheel_force);
        }
        p->force.y *= ks;
        p->force.x *= ks;
        p->force.z *= ks;
        return;
    }
    p->slide_timer -= g_frame_dt;
    if (p->slide_timer < 0.0f) {
        p->slide_timer = 0.0f;
    }
    p->sliding_fract = 0.0f;
}

// A wheel that is sliding: back to rolling or stopped when it slows.
void RR_bikeWheelSlideEnd(Bike *bk, BikeWheel *p) {
    Body *b = &bk->body;
    f32 v;
    f32 k;
    f32 ratio;
    f32 lean;
    f32 t;

    v = RR_vec3Dot(&bk->body.vel, &bk->forward_axis);
    k = p->radius * bk->speed_scale;
    ratio = v / k;
    if (v <= -0.375f) {
        return;
    }
    if (fabsf(p->omega - ratio) * k < 1.0f) {
        lean = b->euler.x;
        if (fabsf(lean) < bk->safe_center + bk->safe_angle) {
            if (1.0f < fabsf(ratio) * k) {
                t = -tanf(lean) * g_physics.gravity * bk->gravity_scale / v;
                if (fabsf(bk->sin_slip_angle) < p->max_sin_slip_angle && fabsf(b->ang_vel.z - t) < bk->params.wheelbase * 0.7f &&
                    p->jammed == 0) {
                    p->new_state = WHEEL_STATE_ROLLING;
                    p->omega = ratio;
                    p->sliding_fract = 0.0f;
                    return;
                }
            } else if (p->speed_next < 2.0f && b->speed_next < 1.0f) {
                if (p->jammed && 3.0f < p->jam_timer) {
                    p->jammed = 0;
                    p->jam_timer = 0.0f;
                }
                if (0.0f < bk->brake_timer) {
                    p->new_state = WHEEL_STATE_STOPPED;
                    p->omega = 0.0f;
                    p->sliding_fract = 0.0f;
                }
                return;
            }
        }
    }
    p->sliding_fract = 1.0f;
}

f32 RR_bikeDriveForce(Bike *k) {
    return k->params.reduction * k->params.gear_ratio[k->gear] * RR_bikeEngineTorque(k) / k->wheel[WHEEL_REAR].radius;
}

void RR_bikeClearForces(Bike *k) {
    RR_bodyClearForces(&k->body);
    RR_vec3Zero(&k->wheel[WHEEL_FRONT].force);
    RR_vec3Zero(&k->wheel[WHEEL_REAR].force);
}

// The body's moment of inertia about axis n (kind != 0: the next step's axes).
f32 RR_bodyInertiaAbout(Body *b, Vec3f *n, u16 kind) {
    Vec3f d;

    RR_vec3Copy(n, &d);
    if (RR_vec3Normalize(&d) < 0.0001f) {
        return b->params.inertia.z;
    }
    if (kind != 0) {
        return b->params.inertia.x * fabsf(RR_vec3Dot(&b->axis_x_next, &d))
             + b->params.inertia.y * fabsf(RR_vec3Dot(&b->axis_y_next, &d))
             + b->params.inertia.z * fabsf(RR_vec3Dot(&b->axis_z_next, &d));
    } else {
        return b->params.inertia.x * fabsf(RR_vec3Dot(&b->axis_x, &d))
             + b->params.inertia.y * fabsf(RR_vec3Dot(&b->axis_y, &d))
             + b->params.inertia.z * fabsf(RR_vec3Dot(&b->axis_z, &d));
    }
}

// The impulse along n at offset r from the centre that stops the contact point (never negative).
f32 RR_bodyContactImpulse(Body *b, Vec3f *n, Vec3f *r, f32 k, u16 kind) {
    Vec3f c;
    Vec3f *w;
    f32 inertia;
    f32 j;
    f32 v;

    RR_vec3Cross(r, n, &c);
    inertia = RR_bodyInertiaAbout(b, &c, kind);
    if (kind) {
        v = RR_vec3Dot(&b->vel_next, n);
        w = &b->ang_vel_next;
    } else {
        v = RR_vec3Dot(&b->vel, n);
        w = &b->ang_vel;
    }
    j = -v;
    j -= RR_vec3Dot(w, &c);
    j *= k;
    j /= 1.0f / b->params.mass + RR_vec3Dot(&c, &c) / inertia;
    if (j < 0.0f) {
        j = 0.0f;
    }
    return j;
}

// Finds the ground under the bike's two wheels and three body spheres (obj[]) and how
// far each is into it (depth; < 0: above it). A vehicle's top (vehicle_under) or a wall's top
// (on_top, front_wheel_top - rear_top) replaces the ground. The grid works in quarter units. water_depth, up to 1.3,
// lowers the ground.
void RR_bikeFindGround(Bike *k) {
    Body *b = &k->body;
    u16 reset = 0;
    u16 ok = k->off_world == 0;
    f32 h0;
    f32 h1;
    s32 i;

    if (k->wheel[WHEEL_FRONT].state == WHEEL_STATE_AIR || k->wheel[WHEEL_REAR].state == WHEEL_STATE_AIR) {
        reset = 1;
    }

    k->obj[BIKE_POINT_FRONT_WHEEL].x = k->wheel[WHEEL_FRONT].pos_next.x * 4.0f;
    k->obj[BIKE_POINT_FRONT_WHEEL].y = k->wheel[WHEEL_FRONT].pos_next.y * 4.0f;
    k->obj[BIKE_POINT_FRONT_WHEEL].z = (b->pos_next.z + b->params.max_radius) * 4.0f;
    if (ok && RR_objUpdateGroundReset(&k->obj[BIKE_POINT_FRONT_WHEEL], reset)) {
        h0 = k->obj[BIKE_POINT_FRONT_WHEEL].z * 0.25f;
        h0 -= RR_clampF(k->water_depth, 0.0f, 1.3f);
        k->depth[BIKE_POINT_FRONT_WHEEL] = h0 - (k->wheel[WHEEL_FRONT].pos_next.z - k->wheel[WHEEL_FRONT].hit_radius);
        RR_vec3Copy(&k->obj[BIKE_POINT_FRONT_WHEEL].normal, &k->wheel[WHEEL_FRONT].normal_axis);
        RR_objCopy(&k->obj[BIKE_POINT_FRONT_WHEEL], &k->obj[BIKE_POINT_FRONT_END]);
        RR_objCopy(&k->obj[BIKE_POINT_FRONT_WHEEL], &k->obj[BIKE_POINT_BODY]);
    } else {
        ok = 0;
        h0 = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        k->depth[BIKE_POINT_FRONT_WHEEL] = h0 - (k->wheel[WHEEL_FRONT].pos_next.z - k->wheel[WHEEL_FRONT].hit_radius);
        RR_objReset(&k->obj[BIKE_POINT_FRONT_END]);
        RR_objReset(&k->obj[BIKE_POINT_BODY]);
    }
    if (k->vehicle_under[BIKE_POINT_FRONT_WHEEL] != NULL) {
        h0 = k->vehicle_under[BIKE_POINT_FRONT_WHEEL]->body.pos_next.z +
            k->vehicle_under[BIKE_POINT_FRONT_WHEEL]->height;
        k->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        k->depth[BIKE_POINT_FRONT_WHEEL] = h0 - (k->wheel[WHEEL_FRONT].pos_next.z - k->wheel[WHEEL_FRONT].hit_radius);
    } else if (k->on_top[BIKE_POINT_FRONT_WHEEL]) {
        h0 = k->front_wheel_top;
        k->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        k->depth[BIKE_POINT_FRONT_WHEEL] = h0 - (k->wheel[WHEEL_FRONT].pos_next.z - k->wheel[WHEEL_FRONT].hit_radius);
    }

    if (RR_vec3Dot(&k->wheel[WHEEL_FRONT].normal_axis, &k->front_arm) < k->front_reach * 0.25f) {
        k->obj[BIKE_POINT_FRONT_END].x = k->front_pos.x * 4.0f;
        k->obj[BIKE_POINT_FRONT_END].y = k->front_pos.y * 4.0f;
        k->obj[BIKE_POINT_FRONT_END].z = (b->pos_next.z + b->params.max_radius) * 4.0f;
        if (ok && RR_objUpdateGroundReset(&k->obj[BIKE_POINT_FRONT_END], reset)) {
            k->depth[BIKE_POINT_FRONT_END] = k->obj[BIKE_POINT_FRONT_END].z * 0.25f -
                (k->front_pos.z - k->params.nose_radius);
            k->depth[BIKE_POINT_FRONT_END] -= RR_clampF(k->water_depth, 0.0f, 1.3f);
            RR_objCopy(&k->obj[BIKE_POINT_FRONT_END], &k->obj[BIKE_POINT_BODY]);
        } else {
            ok = 0;
            k->depth[BIKE_POINT_FRONT_END] = 0.0f - (k->front_pos.z - k->params.nose_radius);
            RR_vec3Copy(&s_vec3_up, &k->obj[BIKE_POINT_FRONT_END].normal);
        }
    } else {
        k->depth[BIKE_POINT_FRONT_END] = -10.0f;
        RR_vec3Copy(&s_vec3_up, &k->obj[BIKE_POINT_FRONT_END].normal);
        RR_objInit(&k->obj[BIKE_POINT_FRONT_END]);
    }
    if (k->vehicle_under[BIKE_POINT_FRONT_END] != NULL) {
        k->depth[BIKE_POINT_FRONT_END] = k->vehicle_under[BIKE_POINT_FRONT_END]->body.pos_next.z +
            k->vehicle_under[BIKE_POINT_FRONT_END]->height;
        k->depth[BIKE_POINT_FRONT_END] -= k->front_pos.z - k->params.nose_radius;
    } else if (k->on_top[BIKE_POINT_FRONT_END]) {
        k->depth[BIKE_POINT_FRONT_END] = k->front_top;
        k->depth[BIKE_POINT_FRONT_END] -= k->front_pos.z - k->params.nose_radius;
    }

    k->obj[BIKE_POINT_BODY].x = b->pos_next.x * 4.0f;
    k->obj[BIKE_POINT_BODY].y = b->pos_next.y * 4.0f;
    k->obj[BIKE_POINT_BODY].z = (b->pos_next.z + b->params.max_radius) * 4.0f;
    if (ok && RR_objUpdateGroundReset(&k->obj[BIKE_POINT_BODY], reset)) {
        h1 = k->obj[BIKE_POINT_BODY].z * 0.25f;
        h1 -= RR_clampF(k->water_depth, 0.0f, 1.3f);
        k->depth[BIKE_POINT_BODY] = h1 - (b->pos_next.z - b->params.radius);
        RR_vec3Copy(&k->obj[BIKE_POINT_BODY].normal, &k->normal_axis);
        RR_objCopy(&k->obj[BIKE_POINT_BODY], &k->obj[BIKE_POINT_REAR_END]);
        RR_objCopy(&k->obj[BIKE_POINT_BODY], &k->obj[BIKE_POINT_REAR_WHEEL]);
    } else {
        ok = 0;
        h1 = 0.0f;
        k->depth[BIKE_POINT_BODY] = h1 - (b->pos_next.z - b->params.radius);
        k->normal_axis.x = 0.0f;
        k->normal_axis.y = 0.0f;
        k->normal_axis.z = 1.0f;
        h0 = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        k->depth[BIKE_POINT_FRONT_WHEEL] = h0 - (k->wheel[WHEEL_FRONT].pos_next.z - k->wheel[WHEEL_FRONT].hit_radius);
        RR_objReset(&k->obj[BIKE_POINT_REAR_END]);
        RR_objReset(&k->obj[BIKE_POINT_REAR_WHEEL]);
    }
    if (k->vehicle_under[BIKE_POINT_BODY] != NULL) {
        h1 = k->vehicle_under[BIKE_POINT_BODY]->body.pos_next.z + k->vehicle_under[BIKE_POINT_BODY]->height;
        k->normal_axis.x = 0.0f;
        k->normal_axis.y = 0.0f;
        k->normal_axis.z = 1.0f;
        k->depth[BIKE_POINT_BODY] = h1 - (b->pos_next.z - b->params.radius);
    } else if (k->on_top[BIKE_POINT_BODY]) {
        h1 = k->body_top;
        k->normal_axis.x = 0.0f;
        k->normal_axis.y = 0.0f;
        k->normal_axis.z = 1.0f;
        k->depth[BIKE_POINT_BODY] = h1 - (b->pos_next.z - b->params.radius);
    }

    k->obj[BIKE_POINT_REAR_END].x = k->rear_pos.x * 4.0f;
    k->obj[BIKE_POINT_REAR_END].y = k->rear_pos.y * 4.0f;
    k->obj[BIKE_POINT_REAR_END].z = (b->pos_next.z + b->params.max_radius) * 4.0f;
    if (RR_vec3Dot(&k->wheel[WHEEL_FRONT].normal_axis, &k->front_arm) < k->front_reach * 0.25f) {
        if (ok && RR_objUpdateGroundReset(&k->obj[BIKE_POINT_REAR_END], reset)) {
            k->depth[BIKE_POINT_REAR_END] = k->obj[BIKE_POINT_REAR_END].z * 0.25f -
                (k->rear_pos.z - k->params.tail_radius);
            k->depth[BIKE_POINT_REAR_END] -= RR_clampF(k->water_depth, 0.0f, 1.3f);
            RR_objCopy(&k->obj[BIKE_POINT_REAR_END], &k->obj[BIKE_POINT_REAR_WHEEL]);
        } else {
            ok = 0;
            k->depth[BIKE_POINT_REAR_END] = 0.0f - (k->rear_pos.z - k->params.tail_radius);
            RR_vec3Copy(&s_vec3_up, &k->obj[BIKE_POINT_REAR_END].normal);
        }
    } else {
        k->depth[BIKE_POINT_REAR_END] = -10.0f;
        RR_vec3Copy(&s_vec3_up, &k->obj[BIKE_POINT_REAR_END].normal);
        RR_objInit(&k->obj[BIKE_POINT_REAR_END]);
    }
    if (k->vehicle_under[BIKE_POINT_REAR_END] != NULL) {
        k->depth[BIKE_POINT_REAR_END] = k->vehicle_under[BIKE_POINT_REAR_END]->body.pos_next.z +
            k->vehicle_under[BIKE_POINT_REAR_END]->height;
        k->depth[BIKE_POINT_REAR_END] -= k->rear_pos.z - k->params.tail_radius;
    } else if (k->on_top[BIKE_POINT_REAR_END]) {
        k->depth[BIKE_POINT_REAR_END] = k->rear_top;
        k->depth[BIKE_POINT_REAR_END] -= k->rear_pos.z - k->params.tail_radius;
    }

    k->obj[BIKE_POINT_REAR_WHEEL].x = k->wheel[WHEEL_REAR].pos_next.x * 4.0f;
    k->obj[BIKE_POINT_REAR_WHEEL].y = k->wheel[WHEEL_REAR].pos_next.y * 4.0f;
    k->obj[BIKE_POINT_REAR_WHEEL].z = (b->pos_next.z + b->params.max_radius) * 4.0f;
    if (ok && RR_objUpdateGroundReset(&k->obj[BIKE_POINT_REAR_WHEEL], reset)) {
        h0 = k->obj[BIKE_POINT_REAR_WHEEL].z * 0.25f;
        h0 -= RR_clampF(k->water_depth, 0.0f, 1.3f);
        k->depth[BIKE_POINT_REAR_WHEEL] = h0 - (k->wheel[WHEEL_REAR].pos_next.z - k->wheel[WHEEL_REAR].hit_radius);
        RR_vec3Copy(&k->obj[BIKE_POINT_REAR_WHEEL].normal, &k->wheel[WHEEL_REAR].normal_axis);
    } else {
        h0 = 0.0f;
        k->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        k->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        k->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        k->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        k->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        k->depth[BIKE_POINT_REAR_WHEEL] = h0 - (k->wheel[WHEEL_REAR].pos_next.z - k->wheel[WHEEL_REAR].hit_radius);
        k->depth[BIKE_POINT_FRONT_WHEEL] = h0 - (k->wheel[WHEEL_FRONT].pos_next.z - k->wheel[WHEEL_FRONT].hit_radius);
    }
    if (k->vehicle_under[BIKE_POINT_REAR_WHEEL] != NULL) {
        h0 = k->vehicle_under[BIKE_POINT_REAR_WHEEL]->body.pos_next.z + k->vehicle_under[BIKE_POINT_REAR_WHEEL]->height;
        k->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        k->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        k->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        k->depth[BIKE_POINT_REAR_WHEEL] = h0 - (k->wheel[WHEEL_REAR].pos_next.z - k->wheel[WHEEL_REAR].hit_radius);
    } else if (k->on_top[BIKE_POINT_REAR_WHEEL]) {
        h0 = k->rear_wheel_top;
        k->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        k->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        k->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        k->depth[BIKE_POINT_REAR_WHEEL] = h0 - (k->wheel[WHEEL_REAR].pos_next.z - k->wheel[WHEEL_REAR].hit_radius);
    }

    for (i = 0; i < 5; i++) {
        if (10.0f < k->depth[i]) {
            k->depth[i] = 0.0f;
            k->obj[i].same_cell = 0;
            k->obj[i].tri[0] = NULL;
            k->obj[i].prev_tri[0] = NULL;
        }
        if (k->hop_step && k->depth[i] < 0.0f) {
            k->depth[i] = 0.0f;
        }
    }
}
// Resets wheel p (front != 0: the front wheel).
void RR_bikeWheelReset(BikeWheel *p, u16 front) {
    p->state = WHEEL_STATE_ROLLING;
    p->new_state = WHEEL_STATE_ROLLING;
    p->is_front = front;
    if (front) {
        p->radius = 0.28f;
        p->hit_radius = 0.1f;
        p->moment = 0.784f;
    } else {
        p->radius = 0.31f;
        p->hit_radius = 0.1f;
        p->moment = 1.1532f;
    }
    p->omega = 0.0f;
    p->theta = 0.0f;
    p->torque = 0.0f;
    RR_vec3Zero(&p->pos);
    RR_vec3Zero(&p->pos_next);
    RR_vec3Zero(&p->arm);
    RR_vec3Zero(&p->arm_next);
    RR_vec3Zero(&p->vel);
    RR_vec3Zero(&p->vel_next);
    p->speed_next = 0.0f;
    RR_vec3Zero(&p->force);
    p->normal_axis.x = 0.0f;
    p->normal_axis.y = 0.0f;
    p->normal_axis.z = 1.0f;
    p->max_sin_slip_angle = __sinf((s_extra_slip_angle[g_speed_class] + 45.0f) * 0.017453292f);
    p->tire_kind = s_tire_kind[g_speed_class];
    p->slide_friction = g_physics.slide_friction[p->tire_kind];
    p->grip_friction = g_physics.grip_friction[p->tire_kind];
    p->sliding_fract = 0.0f;
    p->slide_timer = 0.0f;
    p->slide_side_drag = 1200.0f;
    p->grip_side_drag = 2400.0f;
    p->jam_timer = 0.0f;
    p->jammed = 0;
}

void RR_bodyLoadParams(Body *b, s32 kind) {
    b->params = s_body_params[kind];
    b->params.inertia.x *= 1.4f;
    b->params.inertia.y *= 1.4f;
    b->params.inertia.z *= 1.26f;
    b->params.inv_inertia.x = 1.0f / b->params.inertia.x;
    b->params.inv_inertia.y = 1.0f / b->params.inertia.y;
    b->params.inv_inertia.z = 1.0f / b->params.inertia.z;
}

void RR_bodyReset(Body *b, s32 kind) {
    RR_bodyLoadParams(b, kind);
    RR_vec3Zero(&b->accel);
    RR_vec3Zero(&b->ang_vel_next);
    RR_vec3Zero(&b->euler);
    RR_vec3Zero(&b->euler_next);
    RR_vec3Zero(&b->ang_vel);
    RR_vec3Zero(&b->ang_mom);
    RR_bodyClearForces(b);
    RR_bodyClearImpulses(b);
    b->spheres_ready = 0;
    b->flags = 0;
}

// Resets bike k: its kind's parameters, the frame, the body, the wheels and the state.
void RR_bikeReset(Bike *k) {
    k->params = s_bike_params[k->kind];
    k->params.max_torque *= 1.8f;
    k->params.idle_torque *= 1.8f;
    k->params.redline_torque *= 1.8f;
    k->params.max_braking_torque *= 1.8f;
    k->params.wheelie_spring *= 1.8f;
    k->params.stoppie_spring *= 1.8f;
    k->speed_scale = 1.0f;
    k->gravity_scale = 1.0f;
    k->forward_axis.x = 1.0f;
    k->forward_axis.y = 0.0f;
    k->forward_axis.z = 0.0f;
    k->normal_axis.x = 0.0f;
    k->normal_axis.y = 0.0f;
    k->normal_axis.z = 1.0f;
    k->side_axis.x = 0.0f;
    k->side_axis.y = 1.0f;
    k->side_axis.z = 0.0f;
    k->level_side.x = 0.0f;
    k->level_side.y = 1.0f;
    k->level_side.z = 0.0f;
    RR_vec3Zero(&k->wheel_force);
    RR_vec3Zero(&k->hit_impulse);
    k->state = BIKE_STATE_RIDING;
    k->new_state = BIKE_STATE_RIDING;
    RR_bodyReset(&k->body, k->kind);
    switch (g_race_setup.mode) {
    case GAME_MODE_PED_HUNT:
    case GAME_MODE_DEATHMATCH:
    case GAME_MODE_TAG:
        k->health = k->max_health;
        break;
    }
    RR_bikeWheelReset(&k->wheel[WHEEL_FRONT], 1);
    RR_bikeWheelReset(&k->wheel[WHEEL_REAR], 0);
    k->grip = k->wheel[WHEEL_FRONT].grip_friction < k->wheel[WHEEL_REAR].grip_friction
        ? k->wheel[WHEEL_FRONT].grip_friction : k->wheel[WHEEL_REAR].grip_friction;
    k->gear = 1;
    k->rpm = 0.0f;
    k->desired_rpm = 0.0f;
    k->desired_roll = k->avg_rpm = 0.0f;
    k->anim_lean = 0.0f;
    k->safe_angle = 0.0f;
    k->safe_center = 0.0f;
    k->terrain_pitch = 0.0f;
    k->sin_slip_angle = 0.0f;
    k->cos_slip_angle = 1.0f;
    k->bank_angle = 0.0f;
    k->sin_bank_angle = 0.0f;
    k->cos_bank_angle = 1.0f;
    k->extend_crash = 0;
    k->wheelie_timer = 0.0f;
    k->crash_timer = 0.0f;
    k->crash_anim_timer = 0.0f;
    k->airborne_timer = 0.0f;
    k->ground_timer = 0.0f;
    k->slide_timer = 0.0f;
    k->slide_anim = 0;
    k->lean_spring_fract = 1.0f;
    RR_vec3Zero(&k->spin_angles);
    k->brake_timer = 0.0f;
    k->max_turn_angle = 0.0f;
    k->turn_angle = 0.0f;
    k->drag_factor = 1.0f;
    RR_vec3Zero(&k->front_arm);
    RR_vec3Zero(&k->rear_arm);
    RR_vec3Zero(&k->front_pos);
    RR_vec3Zero(&k->rear_pos);
    RR_vec3Zero(&k->draw_rear_pos);
    k->rear_ground_z = 0.0f;
    k->rear_dx = 0.0f;
    k->rear_dz = k->params.cg_height;
    k->front_reach = sqrtf(k->params.wheelbase * 0.25f * k->params.wheelbase + k->params.nose_height * k->params.nose_height);
    k->rear_reach = sqrtf(k->params.wheelbase * 0.25f * k->params.wheelbase + k->params.tail_height * k->params.tail_height);
    k->front_sus_travel = 0.0f;
    k->rear_sus_travel = 0.0f;
    k->vehicle_under[BIKE_POINT_FRONT_WHEEL] = NULL;
    k->vehicle_under[BIKE_POINT_REAR_WHEEL] = NULL;
    k->vehicle_under[BIKE_POINT_BODY] = NULL;
    k->vehicle_under[BIKE_POINT_FRONT_END] = NULL;
    k->vehicle_under[BIKE_POINT_REAR_END] = NULL;
    k->on_top[BIKE_POINT_FRONT_WHEEL] = 0;
    k->on_top[BIKE_POINT_REAR_WHEEL] = 0;
    k->on_top[BIKE_POINT_BODY] = 0;
    k->on_top[BIKE_POINT_FRONT_END] = 0;
    k->on_top[BIKE_POINT_REAR_END] = 0;
    k->depth[BIKE_POINT_FRONT_WHEEL] = 0.0f;
    k->depth[BIKE_POINT_REAR_WHEEL] = 0.0f;
    k->depth[BIKE_POINT_BODY] = 0.0f;
    k->depth[BIKE_POINT_FRONT_END] = 0.0f;
    k->depth[BIKE_POINT_REAR_END] = 0.0f;
    k->prev_surface[BIKE_POINT_FRONT_WHEEL] = 0.0f;
    k->prev_surface[BIKE_POINT_REAR_WHEEL] = 0.0f;
    k->prev_surface[BIKE_POINT_BODY] = 0.0f;
    k->prev_surface[BIKE_POINT_FRONT_END] = 0.0f;
    k->prev_surface[BIKE_POINT_REAR_END] = 0.0f;
    RR_objInit(&k->obj[BIKE_POINT_FRONT_WHEEL]);
    RR_objInit(&k->obj[BIKE_POINT_REAR_WHEEL]);
    RR_objInit(&k->obj[BIKE_POINT_BODY]);
    RR_objInit(&k->obj[BIKE_POINT_FRONT_END]);
    RR_objInit(&k->obj[BIKE_POINT_REAR_END]);
    RR_vec3Zero(&k->draw_pos);
    k->speedometer = 0.0f;
    k->speed_factor = 1.0f;
    k->tumbling = 0;
    k->rider_on = 0;
    k->off_world = 0;
    k->on_side = 0;
    k->rider = NULL;
    k->stick_pitch = 0.0f;
    k->hop_step = 0;
    k->hit_hard = 0;
    k->engine_off = 0;
    k->water_depth = 0.0f;
    k->start_timer = 0.0f;
    RR_hitInfoClear(&k->blame);
}

// Sets up bike k for racer slot idx (kind: bit 0 adds 20 to max_health, bits 0-1 pick air_gravity_scale).
void RR_bikeInit(Bike *k, s32 idx, s32 kind) {
    s32 i;

    k->kind = kind;
    k->racer = &g_racers[idx];
    RR_bikeReset(k);
    k->auto_shift = 1;
    k->max_health = s_bike_max_health[g_speed_class];
    if (kind & 1) {
        k->max_health = k->max_health + 20.0f;
    }
    k->params.max_slide_time *= s_slide_time_scale[g_speed_class];
    if (g_race_setup.mode == GAME_MODE_COP && k->racer->info->is_cop) {
        k->health = k->max_health = 1.0f;
    } else {
        k->health = k->max_health;
    }
    k->odometer = 0;
    k->link[0].type = COLLIDE_TYPE_BIKE;
    k->link[0].owner = k;
    k->link[0].next = 0;
    k->link[1].type = COLLIDE_TYPE_BIKE;
    k->link[1].owner = k;
    k->link[1].next = 0;
    for (i = 0; i < 15; i++) {
        k->weapon_count[i] = 0;
    }
    i = kind & 3;
    if (i == 0) {
        k->air_gravity_scale = 0.9f;
    } else if (i == 3) {
        k->air_gravity_scale = 1.1f;
    } else {
        k->air_gravity_scale = 1.0f;
    }
}

void RR_bikeCrash(Bike *k) {
    k->tumbling = 1;
    RR_bikeUpdateState(k);
    if (k->rider_on) {
        k->rider->launch_me = 1;
    }
}

s16 RR_angleQuadrant(f32 a) {
    return (a + 3.1415927f) / 1.5707964f;
}

// The bike's lean limits: the middle (safe_center) and half width (safe_angle) of the range the ground
// friction (grip) allows around the ground's tilt, then the half width by speed.
void RR_bikeUpdateLeanLimits(Bike *k) {
    Body *b = &k->body;
    f32 hi;
    f32 lo;
    f32 t;

    if (k->body.speed < 1.0f) {
        k->safe_angle = 0;
        k->safe_center = k->bank_angle;
    } else {
        hi = (k->grip * k->cos_bank_angle + k->sin_bank_angle) / (k->cos_bank_angle - k->grip * k->sin_bank_angle);
        if (k->cos_bank_angle * hi - k->sin_bank_angle < 0.0f) {
            hi = RR_signI(k->sin_bank_angle) * 1.4660766f;
        }
        lo = k->sin_bank_angle - k->grip * k->cos_bank_angle;
        lo /= k->cos_bank_angle + k->grip * k->sin_bank_angle;
        if (k->cos_bank_angle * lo - k->sin_bank_angle > 0.0f) {
            lo = RR_signI(k->sin_bank_angle) * 1.4660766f;
        }
        if (hi < lo) {
            RR_swapF(&hi, &lo);
        }
        hi = atanf(hi);
        lo = atanf(lo);
        hi = RR_clampF(hi, 0.0f, 1.4660766f);
        lo = RR_clampF(lo, -1.4660766f, 0.0f);
        k->safe_center = RR_angleWrap(lo + hi) * 0.5f;
        k->safe_angle = RR_angleDiff(hi, lo) * 0.5f;
    }
    t = RR_angleWrap(RR_atan2Fast(b->speed * b->speed * 0.125f, g_physics.gravity * k->gravity_scale));
    k->safe_angle = RR_minF(k->safe_angle, t);
    k->safe_angle += 0.034906585f;
    k->safe_angle = RR_maxF(k->safe_angle, 0.4537856f);
    k->safe_angle = RR_minF(k->safe_angle, 1.4922565f);
    k->max_turn_angle = 0.5235988f - k->safe_angle;
    if (k->max_turn_angle < 0.0f) {
        k->max_turn_angle = 0.0f;
    }
}

void RR_bikeDampSideImpulse(Bike *bk) {
    Body *b = &bk->body;
    Vec3f imp;
    Vec3f ang;
    f32 v;
    f32 c;
    f32 k;
    f32 t;

    if (bk->state == BIKE_STATE_RIDING) {
        v = RR_vec3Dot(&b->impulse, &bk->side_axis);
        c = RR_vec3Dot(&b->axis_z, &bk->side_axis);
        t = c * c;
        t = 1.0f - t;
        t = bk->body.params.mass * bk->params.cg_height * bk->params.cg_height * t * b->params.inv_inertia.x + 1.0f;
        k = -v * 0.5f / t;
        RR_vec3Scale(&bk->side_axis, &imp, k);
        RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
        RR_vec3Cross(&imp, &b->axis_z, &ang);
        RR_vec3Scale(&ang, &ang, bk->params.cg_height);
        RR_vec3AddMaxLength(&b->ang_impulse, &ang, &b->ang_impulse);
    }
    RR_vec3Zero(&bk->hit_impulse);
}

// Moves the bike one physics step: impulses into the body, the angular step for its state,
// RR_bikeGroundContacts, damping and the predicted step, then the timers. spin_angles adds up the
// turn about each axis while slide_timer runs; when that ends, a big turn counts as an event (degrees).
void RR_bikeUpdate(Bike *k) {
    Body *b = &k->body;

    RR_bikeDampSideImpulse(k);
    if (k->state == BIKE_STATE_STOPPED) {
        if (RR_vec3Length(&k->body.impulse) < k->body.params.mass * 0.75f) {
            RR_vec3Zero(&k->body.impulse);
        }
        if (RR_vec3Dot(&k->normal_axis, &k->body.ang_impulse) < b->params.inertia.z * 1.5f) {
            RR_vec3Reject(&k->body.ang_impulse, &k->normal_axis, &k->body.ang_impulse);
        }
    }
    if (!RR_bodyIntegrateLinear(b) && !k->tumbling) {
        RR_racerCrashCount(k->racer);
        RR_bikeCrash(k);
    }
    k->spin_angles.z += g_frame_dt * RR_vec3Dot(&b->ang_vel, &b->axis_z);
    k->spin_angles.y += g_frame_dt * RR_vec3Dot(&b->ang_vel, &b->axis_y);
    k->spin_angles.x += g_frame_dt * RR_vec3Dot(&b->ang_vel, &b->axis_x);
    if (k->state == BIKE_STATE_STOPPED) {
        if (b->speed < 0.375f) {
            b->flags |= BODY_FLAG_AT_REST;
        }
        if (fabsf(b->euler.x) > 0.08726646f) {
            b->flags &= ~BODY_FLAG_AT_REST;
        }
    }
    switch (k->state) {
    case BIKE_STATE_RIDING:
        if (k->hit_hard) {
            RR_bikeIntegrateAngular(k);
        } else if (k->wheel[WHEEL_FRONT].sliding_fract == 0.0f && k->wheel[WHEEL_REAR].sliding_fract == 0.0f) {
            if (b->speed > 2.0f) {
                RR_bikeIntegrateAngularGrip(k);
            } else {
                RR_bikeIntegrateAngularSlow(k);
            }
        } else {
            RR_bikeIntegrateAngularSkid(k);
        }
        break;
    case BIKE_STATE_WHEELIE:
        RR_bikeIntegrateAngularGrip(k);
        break;
    case BIKE_STATE_REAR_SLIDE:
    case BIKE_STATE_FRONT_SLIDE:
    case BIKE_STATE_SLIDING:
    case BIKE_STATE_BURNOUT:
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.98f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.98f);
        RR_bikeIntegrateAngular(k);
        break;
    case BIKE_STATE_STOPPED:
        RR_vec3Reject(&b->ang_mom, &k->normal_axis, &b->ang_mom);
        RR_vec3Reject(&b->ang_vel, &k->normal_axis, &b->ang_vel);
        RR_bikeIntegrateAngular(k);
        break;
    case 7:
    case BIKE_STATE_AIRBORNE:
    default:
        RR_bikeIntegrateAngular(k);
        break;
    }
    RR_bodyClearImpulses(b);
    RR_bikeGroundContacts(k);
    RR_vec3Copy(&k->body.pos, &k->draw_pos);
    RR_bikeUpdateState(k);
    if (b->flags & BODY_FLAG_AT_REST) {
        RR_vec3Scale(&b->vel, &b->vel, 0.98f);
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.98f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.98f);
    }
    if (k->tumbling) {
        if (k->state != BIKE_STATE_AIRBORNE) {
            if (b->speed < 2.0f) {
                RR_vec3Scale(&b->vel, &b->vel, 0.98f);
                RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.98f);
                RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.98f);
            } else {
                RR_vec3Scale(&b->vel, &b->vel, 0.999f);
                RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.999f);
                RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.999f);
            }
        } else {
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.999f);
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.999f);
        }
    } else if (k->brake_timer > 0.0f) {
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.98f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.98f);
    }
    if (!k->tumbling && k->state != BIKE_STATE_STOPPED) {
        b->flags &= ~BODY_FLAG_AT_REST;
    }
    if (k->tumbling && k->state != BIKE_STATE_DOWN_BODY) {
        b->flags &= ~BODY_FLAG_AT_REST;
    }
    if (!RR_bodyPredictLinear(b) && !k->tumbling) {
        RR_racerCrashCount(k->racer);
        RR_bikeCrash(k);
    }
    RR_bodyPredictAngular(b);
    if (k->state == BIKE_STATE_RIDING) {
        RR_bikeClampRoll(k);
    }
    RR_bodyStepDelta(b);
    RR_bikeUpdateAxes(k);
    RR_bikeUpdateLeanLimits(k);
    RR_bikeClearForces(k);
    RR_bikeFindGround(k);
    if (fabsf(b->euler_next.x) > 1.5184364f && (k->state < BIKE_STATE_AIRBORNE || k->state > BIKE_STATE_STOPPIE) &&
        !k->tumbling) {
        RR_racerCrashCount(k->racer);
        RR_bikeCrash(k);
    }
    if (k->tumbling) {
        k->crash_timer += g_frame_dt;
        k->crash_anim_timer += g_frame_dt;
    }
    if (k->state == BIKE_STATE_AIRBORNE) {
        k->airborne_timer += g_frame_dt;
        k->ground_timer = 0.0f;
        k->lean_spring_fract -= g_frame_dt * 1.25f;
        if (k->lean_spring_fract < 0.1f) {
            k->lean_spring_fract = 0.1f;
        }
    } else {
        k->ground_timer += g_frame_dt;
        k->airborne_timer = 0.0f;
        k->lean_spring_fract += g_frame_dt * 1.5f;
        if (k->lean_spring_fract > 1.0f) {
            k->lean_spring_fract = 1.0f;
        }
    }
    if (k->slide_timer > 0.0f) {
        if (k->wheel[WHEEL_FRONT].state == WHEEL_STATE_ROLLING || k->wheel[WHEEL_REAR].state == WHEEL_STATE_ROLLING ||
            k->wheel[WHEEL_FRONT].state == WHEEL_STATE_STOPPED || k->wheel[WHEEL_REAR].state == WHEEL_STATE_STOPPED ||
            k->tumbling) {
            k->slide_timer = 0.0f;
            if (!k->tumbling) {
                if (k->spin_angles.z > 3.926991f || k->spin_angles.z < -3.926991f) {
                    RR_racerEventAdd(&k->racer->events, RACER_EVENT_ROTATION, k->racer->name,
                                     fabsf(k->spin_angles.z) * 57.29578f);
                } else if (k->spin_angles.y > 3.926991f || k->spin_angles.y < -3.926991f) {
                    RR_racerEventAdd(&k->racer->events, RACER_EVENT_ENDO, k->racer->name,
                                     fabsf(k->spin_angles.y) * 57.29578f);
                } else if (k->spin_angles.x > 3.6128316f || k->spin_angles.x < -3.6128316f) {
                    RR_racerEventAdd(&k->racer->events, RACER_EVENT_BARREL_ROLL, k->racer->name,
                                     fabsf(k->spin_angles.x) * 57.29578f);
                } else {
                    RR_racerEventAdd(&k->racer->events, RACER_EVENT_SLIDE_SAVED, k->racer->name, 0);
                }
            }
        } else {
            k->slide_timer += g_frame_dt;
        }
    } else if (!k->tumbling && k->cos_slip_angle <= 0.5566f && k->body.speed > 4.0f) {
        k->slide_timer = g_frame_dt;
        k->slide_anim = g_state_frames & 1;
        RR_racerEventAdd(&k->racer->events, RACER_EVENT_SLIDE_START, k->racer->name, 0);
    }
    if (k->ground_timer > 0.0f && k->slide_timer == 0.0f) {
        RR_vec3Zero(&k->spin_angles);
    }
    if (k->wheel[WHEEL_FRONT].state != WHEEL_STATE_STOPPED && k->wheel[WHEEL_FRONT].state != WHEEL_STATE_ROLLING &&
        (k->wheel[WHEEL_REAR].state == WHEEL_STATE_STOPPED || k->wheel[WHEEL_REAR].state == WHEEL_STATE_ROLLING)) {
        k->speedometer = k->wheel[WHEEL_REAR].omega * k->wheel[WHEEL_REAR].radius;
    } else {
        k->speedometer = k->wheel[WHEEL_FRONT].omega * k->wheel[WHEEL_FRONT].radius;
    }
    k->odometer += g_frame_dt * k->speedometer * k->speed_scale;
    k->speedometer *= k->speed_factor;
    if (k->speedometer < 0.0f) {
        k->speedometer = 0.0f;
    }
}

// A racer far behind the leader: try to move it up, and take some of the bike's health.
void RR_racerCatchUp(Racer *p) {
    f32 lead;
    RacerInfo *info;

    if (g_race.is_circuit == 0) {
        lead = g_race_order[g_race.leader].dist;
        info = p->info;
        if (500.0f < lead - g_race_order[info->order].dist &&
            RR_racerPutBack(p, lead - 200.0f - info->node_dist, 20.0f, 1)) {
            p->bike->health -= 19.0f;
            if (p->bike->health <= 0.0f) {
                p->bike->health = 1.0f;
            }
        }
    }
}

// A racer's bike: time spent in water (SURFACE_WATER: both wheels on it, one wheel on it with the
// other in the air, or lying in it), and whether to put the racer back on the road or, with no
// health left, take it out of the race.
void RR_racerCheckRespawn(Racer *p) {
    Bike *k = p->bike;
    s32 done = 0;
    f32 t = 0.0f;

    if (p->path->off_since > 0.0f && (p->is_cpu || (g_player_count >= 2 && !g_race.is_circuit))) {
        t = g_race.time - p->path->off_since;
    }
    if (k->wheel[WHEEL_FRONT].state != WHEEL_STATE_AIR && k->obj[BIKE_POINT_FRONT_WHEEL].surface == SURFACE_WATER &&
        k->wheel[WHEEL_REAR].state == WHEEL_STATE_AIR) {
        k->water_depth += g_frame_dt * 0.4f;
    } else if (k->wheel[WHEEL_REAR].state != WHEEL_STATE_AIR &&
               k->obj[BIKE_POINT_REAR_WHEEL].surface == SURFACE_WATER &&
               k->wheel[WHEEL_FRONT].state == WHEEL_STATE_AIR) {
        k->water_depth += g_frame_dt * 0.4f;
    } else if (k->wheel[WHEEL_REAR].state != WHEEL_STATE_AIR &&
               k->obj[BIKE_POINT_REAR_WHEEL].surface == SURFACE_WATER &&
               k->wheel[WHEEL_FRONT].state != WHEEL_STATE_AIR &&
               k->obj[BIKE_POINT_FRONT_WHEEL].surface == SURFACE_WATER) {
        k->water_depth += g_frame_dt * 0.4f;
    } else if (k->tumbling && k->state != BIKE_STATE_AIRBORNE && k->obj[BIKE_POINT_BODY].surface == SURFACE_WATER) {
        k->water_depth += g_frame_dt * 0.4f;
    } else {
        k->water_depth = 0.0f;
    }
    if (k->water_depth > 1.0f && !k->tumbling) {
        RR_racerCrashCount(p);
        RR_bikeCrash(k);
    }
    if (k->crash_timer > 5.0f && !k->extend_crash) {
        done = 1;
    } else if (k->airborne_timer > 10.0f && !s_no_air_reset) {
        done = 1;
    } else if (k->airborne_timer > 10.0f && !s_no_air_reset) {
        done = 1;
    } else if (!k->racer->is_cpu && (k->off_world || k->rider->off_world)) {
        done = 1;
    } else if (t > 4.0f) {
        done = 1;
    } else if (k->water_depth > 0.75f) {
        done = 1;
    }
    if (done) {
        if (p->id == 0 && p->info->busted) {
            if (p->view >= 0) {
                g_camera_mode[p->view] = CAMERA_MODE_ORBIT_FAST;
            }
            if (g_state == GAME_STATE_SINGLE_RACE) {
                RR_stateRequest(GAME_STATE_BUSTED_CARD);
            } else if (g_state == GAME_STATE_LEVEL_RACE) {
                RR_stateRequest(GAME_STATE_BUSTED_FINE);
            }
        } else if (k->health < 0.0f) {
            if (p->info->racing) {
                if (!p->is_cpu) {
                    g_race.players_left--;
                }
                g_race.racers_left--;
                g_race.wrecked++;
                p->info->racing = 0;
                p->info->wrecked = 1;
                p->race_time += (u32)(g_race.time * 100.0f);
                if (p->view >= 0) {
                    g_camera_mode[p->view] = CAMERA_MODE_ORBIT_FAST;
                }
                if (!p->is_cpu && g_race.players_left == 0) {
                    if (g_state == GAME_STATE_LEVEL_RACE) {
                        RR_stateRequest(GAME_STATE_WRECKED_BILL);
                    } else if (g_state == GAME_STATE_SINGLE_RACE) {
                        RR_stateRequest(GAME_STATE_WRECKED_CARD);
                    } else if (g_race.finished > 0) {
                        RR_stateRequest(GAME_STATE_MULTI_FINISH);
                    } else {
                        RR_stateRequest(GAME_STATE_MULTI_STATS);
                    }
                }
            }
        } else if (p->info->racing) {
            RR_racerPutBack(p, RR_racerPutBackDist(p), 0.0f, 0);
        }
    }
}

// Automatic gear changes.
void RR_bikeAutoShift(Bike *k) {
    f32 rpm;
    f32 k1;
    f32 k2;
    f32 up;

    if (k->state == BIKE_STATE_AIRBORNE || k->wheel[WHEEL_REAR].state == WHEEL_STATE_SLIDING) {
        return;
    }
    if (k->state == BIKE_STATE_STOPPED) {
        if (k->params.min_gear < k->gear) {
            rpm = k->rpm * k->params.gear_ratio[k->gear - 1] / k->params.gear_ratio[k->gear];
            if (rpm <= k->params.peak_rpm) {
                k->rpm = rpm;
                k->gear--;
            }
        }
        return;
    }
    if (k->gear < k->params.max_gear) {
        k2 = (k->params.max_torque - k->params.idle_torque) / (k->params.peak_rpm - 1000.0f);
        k1 = (k->params.redline_torque - k->params.max_torque) / (k->params.max_rpm - k->params.peak_rpm);
        rpm = k->rpm * k->params.gear_ratio[k->gear + 1] / k->params.gear_ratio[k->gear];
        up = (k->params.max_torque - k->params.idle_torque - k1 * k->params.peak_rpm + k2 * 1000.0f + k1 * k->rpm) / k2;
        if (up <= rpm || k->params.max_rpm <= k->rpm) {
            k->rpm = rpm;
            k->gear++;
            k->avg_rpm += s_shift_rpm_kick;
        }
    }
    if (k->params.min_gear < k->gear) {
        rpm = k->rpm * k->params.gear_ratio[k->gear - 1] / k->params.gear_ratio[k->gear];
        if (rpm <= k->params.peak_rpm) {
            k->avg_rpm += s_shift_rpm_kick;
            k->rpm = rpm;
            k->gear--;
        }
    }
}

// Controls of a racer that does nothing.
void RR_racerNoControls(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    *pressed = 0;
    *held = CONTROLLER_BUTTON_R;
    *throttle = 0.0f;
    *turn = 0.0f;
    RR_vec3Zero(steer);
}

void RR_racerControlsRelease(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    Rider *r = p->rider;

    r->attacking = 0;
    r->can_attack = 1;
    r->blow_live = 0;
    r->attack_time = 0.0f;
    *pressed = 0;
    *held = 0;
    *turn = 0.0f;
    RR_vec3Zero(steer);
}

void RR_racerControlsAtStart(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    *pressed &= g_buttons_next_weapon | CONTROLLER_BUTTONS_C;
    *held = (*held & (g_buttons_next_weapon | CONTROLLER_BUTTONS_C)) | CONTROLLER_BUTTON_R;
    *turn = 0.0f;
    RR_vec3Zero(steer);
}

void RR_racerControlsRollOut(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    *pressed &= g_buttons_next_weapon | (CONTROLLER_BUTTONS_C | RACE_BUTTON_TAUNT);
    *held = (*held & (g_buttons_next_weapon | (CONTROLLER_BUTTONS_C | RACE_BUTTON_TAUNT))) | CONTROLLER_BUTTON_R;
    *throttle = 1000.0f;
    *turn = 0.0f;
    steer->x = RR_clampF(steer->x, -0.08726646f, 0.08726646f);
    steer->y = 0.0f;
    steer->z = 0.0f;
}

void RR_racerControlsWaitForPlayer(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    if (g_race_order[0].dist > g_race_order[p->info->order].dist) {
        p->filter_controls = 0;
        p->bike->engine_off = 0;
    }
    *pressed &= CONTROLLER_BUTTONS_C;
    *held = (*held & CONTROLLER_BUTTONS_C) | CONTROLLER_BUTTON_R;
    *turn = 0.0f;
    RR_vec3Zero(steer);
}

// A player's controls: buttons, the stick (with a dead zone of 5) and the steering targets.
void RR_racerPlayerControls(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    Bike *k = p->bike;
    f32 x;
    f32 y;
    f32 s;

    *pressed = g_controller_pressed[p->port];
    *held = g_controller_buttons[p->port];
    if (k->tumbling) {
        *throttle = 0.0f;
        *turn = 0.0f;
        RR_vec3Zero(steer);
        return;
    }
    s = g_stick_x[p->port];
    if (5.0f < s) {
        x = s - 5.0f;
    } else {
        x = 0.0f;
        if (s < -5.0f) {
            x = s + 5.0f;
        }
    }
    s = g_stick_y[p->port];
    if (5.0f < s) {
        y = s - 5.0f;
    } else {
        y = 0.0f;
        if (s < -5.0f) {
            y = s + 5.0f;
        }
    }
    x = RR_clampF(x, -50.0f, 50.0f);
    y = RR_clampF(y, -50.0f, 50.0f);
    k->stick_pitch = (y + 50.0f) * 0.01f;
    if (*held & RACE_BUTTON_THROTTLE) {
        *throttle = k->params.max_rpm;
    } else {
        *throttle = 0.0f;
    }
    if (x == 0.0f) {
        steer->x = k->safe_center * 0.15f;
    } else if (k->state != BIKE_STATE_RIDING) {
        steer->x = k->safe_center + x * 0.02f * 0.45f * k->safe_angle;
    } else {
        steer->x = k->safe_center + x * 0.02f * k->safe_angle;
    }
    *turn = x * 0.02f * k->max_turn_angle;
    steer->y = y * 0.02f * 0.6632251f;
    steer->z = -x * 0.02f * 0.6632251f;
}

// Applies a racer's controls to its bike: throttle and gears, held-button timers, the lean and pitch
// targets, then the torques that turn the body to them (in the air about all three axes).
// While down (tumbling) the next-weapon button (g_buttons_next_weapon) picks the next weapon the rider has.
void RR_bikeApplyControls(Racer *p, u16 pressed, u16 held, f32 throttle, f32 turn, Vec3f *steer) {
    Bike *bk = p->bike;
    Body *b = &bk->body;
    Vec3f force;
    Vec3f torque;
    f32 k;
    f32 c;
    f32 pitch_vel;
    f32 diff_pitch;
    f32 pitch_torque;
    f32 yaw_vel;
    f32 diff_yaw;
    f32 yaw_torque;
    f32 roll_vel;
    f32 diff_roll;
    f32 roll_torque;
    f32 inertia;

    bk->desired_rpm = bk->desired_rpm * 0.75f + throttle * 0.25f;
    if (bk->params.max_rpm < bk->desired_rpm) {
        bk->desired_rpm = bk->params.max_rpm;
    }
    if (bk->auto_shift) {
        RR_bikeAutoShift(bk);
    }
    if (bk->params.max_rpm * 1.25f < bk->rpm) {
        bk->rpm = bk->params.max_rpm * 1.25f;
    }
    if (held & g_buttons_brake) {
        bk->brake_timer += g_frame_dt;
    } else {
        bk->brake_timer = 0.0f;
    }
    if (held & RACE_BUTTON_TAUNT) {
        bk->extend_crash = 1;
    } else {
        bk->extend_crash = 0;
    }
    bk->turn_angle += (turn - bk->turn_angle) * 0.15f;
    bk->desired_roll = steer->x;
    if (bk->wheelie_timer > 0.0f) {
        bk->wheelie_timer += g_frame_dt;
        if (bk->wheelie_timer > 0.15f && !(held & RACE_BUTTON_WHEELIE)) {
            bk->wheelie_timer = 0.0f;
        }
    } else if ((held & RACE_BUTTON_WHEELIE) && b->speed > 6.0f && bk->state == BIKE_STATE_RIDING) {
        bk->wheelie_timer = g_frame_dt;
        RR_racerEventAdd(&bk->racer->events, RACER_EVENT_WHEELIE, bk->racer->name, 0);
        bk->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_AIR;
        bk->new_state = BIKE_STATE_WHEELIE;
    }
    if ((bk->state != BIKE_STATE_RIDING && bk->state != BIKE_STATE_WHEELIE) || b->speed < 6.0f) {
        bk->wheelie_timer = 0.0f;
    }
    if (bk->state == BIKE_STATE_AIRBORNE && !bk->tumbling) {
        k = bk->params.air_pitch_spring;
        c = 2.0f * sqrtf(k * b->params.inertia.y);
        pitch_vel = RR_vec3Dot(&b->ang_vel, &b->axis_y);
        diff_pitch = b->euler.y - steer->y;
        pitch_torque = -k * diff_pitch - c * pitch_vel;
        b->torque.x += pitch_torque * b->axis_y.x;
        b->torque.y += pitch_torque * b->axis_y.y;
        b->torque.z += pitch_torque * b->axis_y.z;
        k = bk->params.air_yaw_spring;
        c = 2.0f * sqrtf(k * b->params.inertia.z);
        yaw_vel = b->ang_vel.z;
        diff_yaw = RR_angleDiff(b->euler.z, RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)) + steer->z);
        yaw_torque = -k * diff_yaw - c * yaw_vel;
        b->torque.z += yaw_torque;
        k = bk->params.air_roll_spring;
        c = 2.0f * sqrtf(k * b->params.inertia.x);
        roll_vel = RR_vec3Dot(&b->ang_vel, &b->axis_x);
        bk->desired_roll = 0.0f;
        diff_roll = b->euler.x - bk->desired_roll;
        roll_torque = -k * diff_roll - c * roll_vel;
        b->torque.x += roll_torque * b->axis_x.x;
        b->torque.y += roll_torque * b->axis_x.y;
        b->torque.z += roll_torque * b->axis_x.z;
    }
    if (!bk->tumbling) {
        switch (bk->state) {
        case BIKE_STATE_STOPPED:
        case BIKE_STATE_RIDING:
            k = 3600.0f;
            break;
        case BIKE_STATE_REAR_SLIDE:
        case BIKE_STATE_FRONT_SLIDE:
        case BIKE_STATE_BURNOUT:
        case BIKE_STATE_WHEELIE:
        case BIKE_STATE_STOPPIE:
            k = 1800.0f;
            break;
        case BIKE_STATE_SLIDING:
            k = 900.0f;
            break;
        case 7:
        case BIKE_STATE_AIRBORNE:
        case BIKE_STATE_WHEELIE_SLIDE:
        case BIKE_STATE_STOPPIE_SLIDE:
        case BIKE_STATE_DOWN_BODY:
        case BIKE_STATE_DOWN_FRONT:
        case BIKE_STATE_DOWN_REAR:
        default:
            k = 0.0f;
            break;
        }
        if (!bk->tumbling && b->speed <= 2.0f) {
            k += 500.0f;
        }
        k *= 1.2005999f;
        k *= s_lean_spring_air[g_speed_class] + (1.0f - s_lean_spring_air[g_speed_class]) * bk->lean_spring_fract;
        k *= s_lean_spring_scale[g_speed_class];
        if (bk->rider->blind_time > 0.0f || bk->rider->stun_time > 0.0f) {
            k *= 0.25f;
        }
        c = 2.0f * sqrtf(k * b->params.inertia.x);
        roll_vel = RR_vec3Dot(&b->ang_vel, &b->axis_x);
        diff_roll = b->euler.x - bk->desired_roll;
        roll_torque = -k * diff_roll - c * roll_vel;
        RR_vec3Scale(&b->axis_x, &torque, roll_torque);
        RR_vec3Add(&b->torque, &torque, &b->torque);
        inertia = b->params.inertia.x;
        RR_vec3Scale(&torque, &torque, bk->params.cg_height * (b->params.mass / inertia));
        RR_vec3Cross(&torque, &b->axis_z, &force);
        RR_vec3Scale(&bk->side_axis, &force, RR_vec3Dot(&force, &bk->side_axis));
        RR_vec3Add(&b->force, &force, &b->force);
    }
    if (!bk->tumbling) {
        RR_riderAttackControls(p, held, pressed, steer->x);
    } else if (held & pressed & g_buttons_next_weapon) {
        bk->rider->weapon_selected++;
        while (bk->weapon_count[bk->rider->weapon_selected] == 0) {
            bk->rider->weapon_selected++;
            if (bk->rider->weapon_selected >= (u32)WEAPON_COUNT) {
                bk->rider->weapon_selected = WEAPON_HANDS;
                break;
            }
        }
        RR_sfxWeaponSelect(bk->rider->weapon_selected);
    }
}

void RR_bikeWheelUpdateGrip(Bike *k, BikeWheel *p) {
    if (p->jammed) {
        p->jam_timer += g_frame_dt;
        if (7.0f < p->jam_timer) {
            p->jammed = 0;
            p->jam_timer = 0.0f;
        }
    }
    if (p->new_state != WHEEL_STATE_AIR) {
        if (p->state == WHEEL_STATE_SLIDING) {
            RR_bikeWheelSlideEnd(k, p);
        } else if (p->state == WHEEL_STATE_STOPPED || p->state == WHEEL_STATE_ROLLING) {
            RR_bikeWheelRollForces(k, p);
        }
    }
    if (p->state == WHEEL_STATE_AIR) {
        p->slide_timer -= g_frame_dt;
        if (p->slide_timer < 0.0f) {
            p->slide_timer = 0.0f;
        }
    }
}

// Puts bike k on the ground at pos, facing yaw, moving at the given speed: finds the ground under
// both wheels, rebuilds the body's orientation from it, then the speeds, states and gear.
void RR_bikePlace(Bike *k, Vec2f *pos, f32 yaw, f32 speed) {
    Body *b = &k->body;
    f32 cos_yaw;
    f32 sin_yaw;
    f32 h0;
    f32 h1;
    Obj obj;
    Vec3f e;
    Vec4f q;

    b->euler.x = 0.0f;
    b->euler.y = 0.0f;
    b->euler.z = yaw;
    cos_yaw = __cosf(yaw);
    sin_yaw = __sinf(yaw);
    b->pos.x = pos->x;
    b->pos.y = pos->y;
    k->wheel[WHEEL_FRONT].arm.x = k->params.wheelbase * 0.5f;
    k->wheel[WHEEL_FRONT].arm.y = 0.0f;
    k->wheel[WHEEL_FRONT].arm.z = -k->params.cg_height;
    k->wheel[WHEEL_REAR].arm.x = -k->params.wheelbase * 0.5f;
    k->wheel[WHEEL_REAR].arm.y = 0.0f;
    k->wheel[WHEEL_REAR].arm.z = -k->params.cg_height;
    k->wheel[WHEEL_REAR].pos.x = b->pos.x + k->wheel[WHEEL_REAR].arm.x * cos_yaw - k->wheel[WHEEL_REAR].arm.y * sin_yaw;
    k->wheel[WHEEL_REAR].pos.y = b->pos.y + k->wheel[WHEEL_REAR].arm.y * cos_yaw + k->wheel[WHEEL_REAR].arm.x * sin_yaw;
    k->wheel[WHEEL_FRONT].pos.x = b->pos.x + k->wheel[WHEEL_FRONT].arm.x * cos_yaw -
        k->wheel[WHEEL_FRONT].arm.y * sin_yaw;
    k->wheel[WHEEL_FRONT].pos.y = b->pos.y + k->wheel[WHEEL_FRONT].arm.y * cos_yaw +
        k->wheel[WHEEL_FRONT].arm.x * sin_yaw;

    RR_objInit(&obj);
    obj.x = k->wheel[WHEEL_REAR].pos.x * 4.0f;
    obj.y = k->wheel[WHEEL_REAR].pos.y * 4.0f;
    obj.z = -1000.0f;
    if (RR_objUpdateGround(&obj)) {
        h1 = obj.z * 0.25f;
        k->rear_ground_z = h1;
    } else {
        h1 = 0.0f;
        k->off_world = 1;
        k->rear_ground_z = h1;
        k->wheel[WHEEL_REAR].pos.z = k->wheel[WHEEL_REAR].hit_radius;
    }
    obj.x = k->wheel[WHEEL_FRONT].pos.x * 4.0f;
    obj.y = k->wheel[WHEEL_FRONT].pos.y * 4.0f;
    obj.z = -1000.0f;
    if (k->off_world == 0 && RR_objUpdateGround(&obj)) {
        h0 = obj.z * 0.25f;
    } else {
        h1 = h0 = 0.0f;
        k->off_world = 1;
        k->wheel[WHEEL_FRONT].pos.z = k->wheel[WHEEL_FRONT].hit_radius;
        k->rear_ground_z = h0;
        k->wheel[WHEEL_REAR].pos.z = k->wheel[WHEEL_REAR].hit_radius;
    }
    k->wheel[WHEEL_REAR].pos_next.z = k->wheel[WHEEL_REAR].pos.z = h1 + k->wheel[WHEEL_REAR].hit_radius;
    k->wheel[WHEEL_FRONT].pos_next.z = k->wheel[WHEEL_FRONT].pos.z = h0 + k->wheel[WHEEL_FRONT].hit_radius;
    b->pos.z = (h0 + h1) * 0.5f;
    b->pos.z += k->params.cg_height;

    b->euler.x = 0.0f;
    b->euler.y = k->terrain_pitch = -RR_angleWrap(RR_atan2Fast(h0 - h1, k->params.wheelbase));
    b->euler.z = yaw;
    e.x = 0.0f;
    e.y = k->terrain_pitch;
    e.z = yaw;
    RR_eulerToQuat(&e, &q);
    RR_vec4Copy(&q, &b->quat);
    RR_quatNormalize(&b->quat, &b->quat);
    RR_quatToAxes(&b->quat, &b->axis_x, &b->axis_y, &b->axis_z);
    RR_axesToEuler(&b->axis_x, &b->axis_y, &b->axis_z, &b->euler);
    RR_vec4Copy(&b->quat, &b->quat_next);

    b->speed = speed;
    b->vel.x = speed * b->axis_x.x;
    b->vel.y = speed * b->axis_x.y;
    b->vel.z = speed * b->axis_x.z;
    RR_vec3Copy(&b->vel, &k->wheel[WHEEL_FRONT].vel);
    RR_vec3Copy(&b->vel, &k->wheel[WHEEL_REAR].vel);
    RR_vec3Copy(&b->vel_next, &k->wheel[WHEEL_FRONT].vel_next);
    RR_vec3Copy(&b->vel_next, &k->wheel[WHEEL_REAR].vel_next);
    k->wheel[WHEEL_FRONT].speed_next = speed;
    k->wheel[WHEEL_REAR].speed_next = speed;
    k->speed_scale = 1.0f;
    k->gravity_scale = 1.0f;
    k->wheel[WHEEL_FRONT].omega = speed / k->wheel[WHEEL_FRONT].radius;
    k->wheel[WHEEL_REAR].omega = speed / k->wheel[WHEEL_REAR].radius;
    if (0.0f < speed) {
        k->wheel[WHEEL_FRONT].state = WHEEL_STATE_ROLLING;
        k->wheel[WHEEL_REAR].state = WHEEL_STATE_ROLLING;
        k->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_ROLLING;
        k->wheel[WHEEL_REAR].new_state = WHEEL_STATE_ROLLING;
        k->state = BIKE_STATE_RIDING;
        k->new_state = BIKE_STATE_RIDING;
        b->flags = 0;
    } else {
        k->wheel[WHEEL_FRONT].state = WHEEL_STATE_STOPPED;
        k->wheel[WHEEL_REAR].state = WHEEL_STATE_STOPPED;
        k->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_STOPPED;
        k->wheel[WHEEL_REAR].new_state = WHEEL_STATE_STOPPED;
        k->state = BIKE_STATE_STOPPED;
        k->new_state = BIKE_STATE_STOPPED;
        b->flags = BODY_FLAG_AT_REST;
    }
    RR_vec3Zero(&b->ang_vel);
    RR_vec3Zero(&b->ang_mom);
    RR_vec3Zero(&b->ang_vel_next);
    RR_vec3Copy(&b->vel, &b->vel_next);
    b->speed_next = b->speed;
    RR_vec3Copy(&b->pos, &b->pos_next);
    RR_vec3Copy(&b->euler, &b->euler_next);
    RR_vec3Copy(&b->axis_x, &b->axis_x_next);
    RR_vec3Copy(&b->axis_y, &b->axis_y_next);
    RR_vec3Copy(&b->axis_z, &b->axis_z_next);
    RR_vec3Zero(&k->wheel_force);
    RR_bikeUpdateAxes(k);
    RR_bodyClearForces(b);
    RR_bodyClearImpulses(b);

    k->rpm = k->params.reduction * k->params.gear_ratio[k->gear] * k->wheel[WHEEL_REAR].omega * 9.549296f;
    while (k->gear < k->params.max_gear && k->params.max_rpm < k->rpm) {
        k->gear++;
        k->rpm = k->params.reduction * k->params.gear_ratio[k->gear] * k->wheel[WHEEL_REAR].omega * 9.549296f;
    }
    k->avg_rpm = k->rpm;
    RR_vec3Copy(&k->body.pos, &k->draw_pos);
}
