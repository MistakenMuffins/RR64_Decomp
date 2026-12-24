// Bike physics (0x80037AC0 - 0x800415D4, one original file): the tables of all bikes, then a bike's engine, wheels,
// turning and contacts with the ground (RR_bikeUpdate makes one step of it), its setup, and the controls of the racers.
// The forces on a bike are in contact.c.
//
// The names ending in _next are the bike as it will be after this step. Each step works out the forces for that.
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

#define IDLE_RPM 1000.0f
#define RPM_TO_RAD 0.10471976f      // turns per minute to radians per second
#define RAD_TO_RPM 9.549296f
#define RAD_TO_DEG 57.29578f
#define DEG_TO_RAD 0.017453292f
#define MAX_ROLL 1.4660766f         // 84 degrees
#define REST_SPEED 0.375f           // slower than this and REST_ANG_SPEED the bike is stopped dead
#define REST_ANG_SPEED 0.75f
#define MAX_WATER_DEPTH 1.3f        // how far Bike.water_depth lets it sink
#define OBJ_TO_POS 0.25f            // Obj.x, y and z are in quarters
#define POS_TO_OBJ 4.0f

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
static u16 s_no_air_reset = 0; // 1: no put back after a long time in the air. Nothing sets it.
static f32 s_unused_8009F5C8 = 5.0f; // UNUSED: never read
static Vec3f s_vec3_up = {0.0f, 0.0f, 1.0f}; // straight up

s32 g_racer_bikes[BIKE_KIND_COUNT] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
};
static s32 s_unused_8009F658[2] = {0, 0}; // UNUSED: never read
s32 g_picked_bikes[MAX_PLAYERS] = {0, 0, 0, 0};
u32 g_picked_skins[MAX_PLAYERS] = {0, 0, 0, 0};

// The 32 bikes, by BIKE_KIND_. RR_bikeReset multiplies the torques and the wheelie and stoppie springs by 1.8. Lengths
// are in metres, angles in radians (0.663 is 38 degrees, 0.349 is 20). BikeParams in bike.h explains the members.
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        4000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        2500.0f, 0.6632251f, 1500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        6000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        6000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        5000.0f, 0.6632251f, 3500.0f, 0.34906584f,                 // wheelie_spring, _angle, stoppie_spring, _angle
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
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 1: Firecracker 400
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 2: Firecracker 650
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 3: DuMoto 600
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 4: Firecracker 700
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 5: DuMoto 750
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 6: Firecracker 900
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.66f, 0.0f, -0.14f}, {-0.66f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 7: DuMoto 959
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.64f, 0.0f, -0.14f}, {-0.64f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 8: Firecracker 1300
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 9: DuMoto 1100
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.66f, 0.0f, -0.14f}, {-0.66f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 10: Unused
        175.0f, 0.28f, 1.0f, {31.0f, 70.0f, 55.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 11: Unused
        186.0f, 0.28f, 1.0f, {34.0f, 75.0f, 60.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.65f, 0.0f, -0.14f}, {-0.65f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 12: Rattler 600
        227.0f, 0.28f, 1.1f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.68f, 0.0f, -0.14f}, {-0.68f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 13: Razorback 650
        237.0f, 0.28f, 1.1f, {40.0f, 94.0f, 92.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.68f, 0.0f, -0.14f}, {-0.68f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 14: Rattler 800
        227.0f, 0.28f, 1.2f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.73f, 0.0f, -0.14f}, {-0.73f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 15: Razorback 750
        237.0f, 0.28f, 1.1f, {40.0f, 94.0f, 92.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.68f, 0.0f, -0.14f}, {-0.68f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 16: Rattler 950
        227.0f, 0.28f, 1.2f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.78f, 0.0f, -0.14f}, {-0.78f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 17: Razorback 900
        237.0f, 0.28f, 1.1f, {40.0f, 94.0f, 92.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 18: Rattler 1100
        227.0f, 0.28f, 1.25f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.85f, 0.0f, -0.14f}, {-0.85f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 19: Razorback 1200
        237.0f, 0.28f, 1.2f, {40.0f, 94.0f, 92.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.77f, 0.0f, -0.14f}, {-0.77f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 20: Rattler 1500
        227.0f, 0.28f, 1.3f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.88f, 0.0f, -0.14f}, {-0.88f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 21: Razorback 1600
        237.0f, 0.28f, 1.15f, {40.0f, 94.0f, 92.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.75f, 0.0f, -0.14f}, {-0.75f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 22: Unused
        227.0f, 0.28f, 1.1f, {38.0f, 92.0f, 74.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.68f, 0.0f, -0.14f}, {-0.68f, 0.0f, -0.16f}}, {0.3f, 0.32f, 0.22f}},
    },
    { // 23: Scootster 125
        100.0f, 0.24f, 0.9f, {22.0f, 48.0f, 34.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.6f, 0.0f, -0.14f}, {-0.6f, 0.0f, -0.16f}}, {0.25f, 0.27f, 0.22f}},
    },
    { // 24: DMG 750
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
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
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.6f, 0.0f, -0.14f}, {-0.6f, 0.0f, -0.16f}}, {0.25f, 0.27f, 0.22f}},
    },
    { // 28: Police
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 29: Police
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 30: Police
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
    { // 31: Police
        206.0f, 0.28f, 1.0f, {36.0f, 79.0f, 63.0f}, {1.0f, 1.0f, 1.0f}, FRICTION_KIND_MACHINE, 1.0f,
        {3, {{0.0f, 0.0f, 0.0f}, {0.67f, 0.0f, -0.14f}, {-0.67f, 0.0f, -0.16f}}, {0.28f, 0.29f, 0.21f}},
    },
};
static BodyParams *s_body_params = s_body_param_table;

static f32 s_rpm_smoothing = 0.35f;
static f32 s_rpm_max_step = 2000.0f;
static f32 s_shift_rpm_kick = 1000.0f;

// The torque with which the brake holds the front wheel.
// Grows evenly while the button is held (brake_timer, which it also limits to max_braking_time), up to
// max_braking_torque. Without the button a jammed wheel is held, 12 times as hard; any other gets 0.
f32 RR_bikeBrakeTorque(Bike *bike) {
    f32 torque = 0.0f;
    f32 held_time = bike->brake_timer;

    if (torque < held_time) {
        f32 max_time = bike->params.max_braking_time;
        if (max_time < held_time) {
            bike->brake_timer = max_time;
            held_time = max_time;
        }
        return bike->params.max_braking_torque * held_time / max_time;
    }
    if (bike->wheel[WHEEL_FRONT].jammed) {
        torque = bike->params.max_braking_torque * 12.0f;
    }
    return torque;
}

// The torque the engine gives now, before the gears.
// Full throttle: a line from idle_torque at 1000 rpm up to max_torque at peak_rpm, then one to redline_torque at
// max_rpm. The part of it that comes out is desired_rpm (the throttle) / max_rpm; when the engine turns faster than
// desired_rpm it is negative and slows the bike. 15% more in a wheelie, and in proportion to gravity_scale (the rubber
// band). 0 when the engine is off.
f32 RR_bikeEngineTorque(Bike *bike) {
    f32 fract;
    f32 rpm;
    f32 desired_rpm;
    f32 torque;

    fract = 1.0f;
    if (bike->engine_off != 0) {
        return 0.0f;
    }
    rpm = bike->rpm < IDLE_RPM ? IDLE_RPM : bike->rpm;
    if (rpm <= bike->params.peak_rpm) {
        torque = bike->params.idle_torque +
            (rpm - IDLE_RPM) * (bike->params.max_torque - bike->params.idle_torque) /
                (bike->params.peak_rpm - IDLE_RPM);
    } else {
        torque = bike->params.max_torque +
            (rpm - bike->params.peak_rpm) * (bike->params.redline_torque - bike->params.max_torque) /
                (bike->params.max_rpm - bike->params.peak_rpm);
    }
    desired_rpm = bike->desired_rpm;
    if (bike->rpm <= desired_rpm) {
        fract = 1.0f;
        if (!(bike->params.max_rpm < desired_rpm)) {
            fract = desired_rpm / bike->params.max_rpm;
        }
    } else if (desired_rpm < bike->rpm) {
        fract = bike->rpm * -0.28f / bike->params.max_rpm;
    }
    if (0.0f < bike->wheelie_timer) {
        fract *= 1.15f;
    }
    fract *= bike->gravity_scale;
    return torque * fract;
}

// Works out a wheel's sideways axis on the ground it stands on: normal_axis x forward_axis, made 1 long.
void RR_bikeWheelUpdateSideAxis(Bike *bike, BikeWheel *wheel) {
    RR_vec3Cross(&wheel->normal_axis, &bike->forward_axis, &wheel->side_axis);
    RR_vec3Normalize(&wheel->side_axis);
}

// Works out where everything on the bike is, from its body, once it has moved.
// The bike's axes on the ground (forward_axis, normal_axis, side_axis, level_side) come from its yaw, terrain_pitch
// and the sideways tilt of the ground under the wheels (bank_angle). Then the place, arm and speed of both wheels and
// both ends, for now and for the next step (_next); in a wheelie the point where the rear wheel touches the ground
// moves back by rear_dx. Last, how far the bike slides sideways: the angle between its way over the ground and
// forward_axis (sin_slip_angle, cos_slip_angle), 0 below speed 2.
void RR_bikeUpdateAxes(Bike *bike) {
    Body *body = &bike->body;
    // UNUSED: cos_roll, sin_roll, cos_body_pitch and sin_body_pitch are worked out, never read
    f32 cos_pitch, sin_pitch, cos_roll, sin_roll, cos_body_pitch, sin_body_pitch;
    f32 cos_yaw, sin_yaw;
    f32 front_wheel_x, front_wheel_z, nose_x, nose_z, tail_x, tail_z, draw_rear_x, draw_rear_z, rear_wheel_x,
        rear_wheel_z, side_speed;
    f32 forward_speed;
    f32 roll_rate;
    f32 ground_speed;
    f32 up_z;
    Vec3f up;
    Vec3f contact_vel;

    // The axes on the ground.
    cos_pitch = __cosf(bike->terrain_pitch);
    sin_pitch = __sinf(bike->terrain_pitch);
    cos_roll = __cosf(body->euler_next.x);
    sin_roll = __sinf(body->euler_next.x);
    cos_body_pitch = __cosf(body->euler_next.y);
    sin_body_pitch = __sinf(body->euler_next.y);
    cos_yaw = __cosf(body->euler_next.z);
    sin_yaw = __sinf(body->euler_next.z);
    bike->forward_axis.x = cos_yaw * cos_pitch;
    bike->forward_axis.y = sin_yaw * cos_pitch;
    bike->forward_axis.z = -sin_pitch;
    bike->level_side.x = -(sin_yaw * cos_pitch);
    bike->level_side.y = cos_yaw * cos_pitch;
    bike->level_side.z = 0.0f;
    RR_vec3Normalize(&bike->level_side);
    // How far the ground tilts sideways.
    RR_vec3Add(&bike->wheel[WHEEL_FRONT].normal_axis, &bike->wheel[WHEEL_REAR].normal_axis, &up);
    RR_vec3Normalize(&up);
    up_z = up.z;
    bike->bank_angle = -RR_angleWrap(RR_atan2Fast(RR_vec3Dot(&up, &bike->level_side), up_z));
    bike->cos_bank_angle = __cosf(bike->bank_angle);
    bike->sin_bank_angle = __sinf(bike->bank_angle);
    bike->normal_axis.x = cos_yaw * sin_pitch * bike->cos_bank_angle + bike->sin_bank_angle * sin_yaw;
    bike->normal_axis.y = sin_yaw * sin_pitch * bike->cos_bank_angle - bike->sin_bank_angle * cos_yaw;
    bike->normal_axis.z = cos_pitch * bike->cos_bank_angle;
    RR_vec3Cross(&bike->normal_axis, &bike->forward_axis, &bike->side_axis);
    RR_vec3Copy(&bike->normal_axis, &bike->wheel[WHEEL_FRONT].normal_axis);
    RR_vec3Copy(&bike->normal_axis, &bike->wheel[WHEEL_REAR].normal_axis);
    RR_bikeWheelUpdateSideAxis(bike, &bike->wheel[WHEEL_FRONT]);
    RR_bikeWheelUpdateSideAxis(bike, &bike->wheel[WHEEL_REAR]);

    // The front wheel: front_wheel_x ahead of the body's pos and front_wheel_z below it.
    front_wheel_x = bike->params.wheelbase * 0.5f;
    front_wheel_z = bike->params.cg_height;
    bike->wheel[WHEEL_FRONT].arm.x = front_wheel_x * body->axis_x.x - front_wheel_z * body->axis_z.x;
    bike->wheel[WHEEL_FRONT].arm.y = front_wheel_x * body->axis_x.y - front_wheel_z * body->axis_z.y;
    bike->wheel[WHEEL_FRONT].arm.z = front_wheel_x * body->axis_x.z - front_wheel_z * body->axis_z.z;
    bike->wheel[WHEEL_FRONT].arm_next.x = front_wheel_x * body->axis_x_next.x - front_wheel_z * body->axis_z_next.x;
    bike->wheel[WHEEL_FRONT].arm_next.y = front_wheel_x * body->axis_x_next.y - front_wheel_z * body->axis_z_next.y;
    bike->wheel[WHEEL_FRONT].arm_next.z = front_wheel_x * body->axis_x_next.z - front_wheel_z * body->axis_z_next.z;
    RR_vec3Add(&body->pos, &bike->wheel[WHEEL_FRONT].arm, &bike->wheel[WHEEL_FRONT].pos);
    RR_vec3Add(&body->pos_next, &bike->wheel[WHEEL_FRONT].arm_next, &bike->wheel[WHEEL_FRONT].pos_next);

    // The front end, above it.
    nose_x = bike->params.wheelbase * 0.5f;
    nose_z = bike->params.nose_height;
    bike->front_arm.x = nose_x * body->axis_x_next.x + nose_z * body->axis_z_next.x;
    bike->front_arm.y = nose_x * body->axis_x_next.y + nose_z * body->axis_z_next.y;
    bike->front_arm.z = nose_x * body->axis_x_next.z + nose_z * body->axis_z_next.z;
    RR_vec3Add(&body->pos_next, &bike->front_arm, &bike->front_pos);

    // The rear end.
    tail_x = bike->params.wheelbase * -0.5f;
    tail_z = bike->params.tail_height;
    bike->rear_arm.x = tail_x * body->axis_x_next.x + tail_z * body->axis_z_next.x;
    bike->rear_arm.y = tail_x * body->axis_x_next.y + tail_z * body->axis_z_next.y;
    bike->rear_arm.z = tail_x * body->axis_x_next.z + tail_z * body->axis_z_next.z;
    RR_vec3Add(&body->pos_next, &bike->rear_arm, &bike->rear_pos);

    // The front wheel's speed.
    RR_vec3Cross(&body->ang_vel, &bike->wheel[WHEEL_FRONT].arm, &bike->wheel[WHEEL_FRONT].vel);
    RR_vec3Add(&bike->wheel[WHEEL_FRONT].vel, &body->vel, &bike->wheel[WHEEL_FRONT].vel);
    RR_vec3Cross(&body->ang_vel_next, &bike->wheel[WHEEL_FRONT].arm_next, &bike->wheel[WHEEL_FRONT].vel_next);
    RR_vec3Add(&bike->wheel[WHEEL_FRONT].vel_next, &body->vel_next, &bike->wheel[WHEEL_FRONT].vel_next);
    bike->wheel[WHEEL_FRONT].speed_next = RR_vec3Length(&bike->wheel[WHEEL_FRONT].vel_next);

    // The rear wheel, first where it is drawn. In a wheelie the point that touches the ground is further back.
    draw_rear_x = bike->params.wheelbase * -0.5f;
    draw_rear_z = bike->params.cg_height;
    bike->wheel[WHEEL_REAR].arm.x = draw_rear_x * body->axis_x.x - draw_rear_z * body->axis_z.x;
    bike->wheel[WHEEL_REAR].arm.y = draw_rear_x * body->axis_x.y - draw_rear_z * body->axis_z.y;
    bike->wheel[WHEEL_REAR].arm.z = draw_rear_x * body->axis_x.z - draw_rear_z * body->axis_z.z;
    RR_vec3Add(&body->pos, &bike->wheel[WHEEL_REAR].arm, &bike->draw_rear_pos);
    bike->draw_rear_pos.z -= bike->wheel[WHEEL_REAR].hit_radius;
    if (bike->state == BIKE_STATE_WHEELIE) {
        bike->rear_dx = bike->params.cg_height * __sinf(RR_angleDiff(bike->terrain_pitch, body->euler.y));
        bike->rear_dz = bike->params.cg_height * __cosf(RR_angleDiff(bike->terrain_pitch, body->euler.y));
    } else {
        bike->rear_dx = 0.0f;
        bike->rear_dz = bike->params.cg_height;
    }

    rear_wheel_x = bike->params.wheelbase * -0.5f - bike->rear_dx;
    rear_wheel_z = bike->rear_dz;
    bike->wheel[WHEEL_REAR].arm.x = rear_wheel_x * body->axis_x.x - rear_wheel_z * body->axis_z.x;
    bike->wheel[WHEEL_REAR].arm.y = rear_wheel_x * body->axis_x.y - rear_wheel_z * body->axis_z.y;
    bike->wheel[WHEEL_REAR].arm.z = rear_wheel_x * body->axis_x.z - rear_wheel_z * body->axis_z.z;
    bike->wheel[WHEEL_REAR].arm_next.x = rear_wheel_x * body->axis_x_next.x - rear_wheel_z * body->axis_z_next.x;
    bike->wheel[WHEEL_REAR].arm_next.y = rear_wheel_x * body->axis_x_next.y - rear_wheel_z * body->axis_z_next.y;
    bike->wheel[WHEEL_REAR].arm_next.z = rear_wheel_x * body->axis_x_next.z - rear_wheel_z * body->axis_z_next.z;
    RR_vec3Add(&body->pos, &bike->wheel[WHEEL_REAR].arm, &bike->wheel[WHEEL_REAR].pos);
    RR_vec3Add(&body->pos_next, &bike->wheel[WHEEL_REAR].arm_next, &bike->wheel[WHEEL_REAR].pos_next);
    RR_vec3Cross(&body->ang_vel, &bike->wheel[WHEEL_REAR].arm, &bike->wheel[WHEEL_REAR].vel);
    RR_vec3Add(&bike->wheel[WHEEL_REAR].vel, &body->vel, &bike->wheel[WHEEL_REAR].vel);
    RR_vec3Cross(&body->ang_vel_next, &bike->wheel[WHEEL_REAR].arm_next, &bike->wheel[WHEEL_REAR].vel_next);
    RR_vec3Add(&bike->wheel[WHEEL_REAR].vel_next, &body->vel_next, &bike->wheel[WHEEL_REAR].vel_next);
    bike->wheel[WHEEL_REAR].speed_next = RR_vec3Length(&bike->wheel[WHEEL_REAR].vel_next);

    if (2.0f < body->speed_next) {
        // The direction in which the bike moves over the ground, against the one it points in. forward_speed holds the
        // speed that rolling adds first, as in the ROM.
        roll_rate = RR_vec3Dot(&bike->body.ang_vel_next, &body->axis_x);
        RR_vec3Copy(&body->vel_next, &contact_vel);
        forward_speed = roll_rate * bike->params.cg_height;
        contact_vel.x += forward_speed * body->axis_y.x;
        contact_vel.y += forward_speed * body->axis_y.y;
        forward_speed *= body->axis_y.z;
        contact_vel.z += forward_speed;
        side_speed = RR_vec3Dot(&contact_vel, &bike->side_axis);
        forward_speed = RR_vec3Dot(&contact_vel, &bike->forward_axis);
        ground_speed = sqrtf(forward_speed * forward_speed + side_speed * side_speed);
        if (ground_speed != 0.0f) {
            bike->sin_slip_angle = side_speed / ground_speed;
            bike->cos_slip_angle = forward_speed / ground_speed;
        } else {
            bike->sin_slip_angle = 0.0f;
            bike->cos_slip_angle = 1.0f;
        }
    } else {
        bike->sin_slip_angle = 0.0f;
        bike->cos_slip_angle = 1.0f;
    }
}

// Two pulls on *pos in one step: one to lo, by at most lo_step, and one to hi, by at most hi_step (for a wheel's spin:
// the engine and the ground).
// Swaps the two if hi < lo. Outside of lo - hi both pull the same way, each doing half of the distance if it can. What
// is left of them then pulls against each other: only the difference counts, and it stops at lo or hi.
void RR_moveIntoRange(f32 *pos, f32 lo, f32 lo_step, f32 hi, f32 hi_step) {
    f32 half_diff;
    f32 left;

    if (hi < lo) {
        RR_swapF(&lo, &hi);
        RR_swapF(&lo_step, &hi_step);
    }
    if (*pos < lo) {
        half_diff = (lo - *pos) * 0.5f;
        if (half_diff <= lo_step) {
            if (half_diff <= hi_step) {
                *pos = lo;
                lo_step -= half_diff;
                hi_step -= half_diff;
            } else {
                *pos += hi_step;
                if (lo - *pos < lo_step) {
                    *pos = lo;
                } else {
                    *pos += lo_step;
                }
                return;
            }
        } else if (half_diff <= hi_step) {
            *pos += lo_step;
            lo_step = 0.0f;
            if (lo - *pos < hi_step) {
                hi_step -= lo - *pos;
                *pos = lo;
            } else {
                *pos += hi_step;
                return;
            }
        } else {
            *pos += lo_step;
            *pos += hi_step;
            return;
        }
    }
    if (hi <= *pos) {
        half_diff = (*pos - hi) * 0.5f;
        if (half_diff <= lo_step) {
            if (half_diff <= hi_step) {
                lo_step -= half_diff;
                hi_step -= half_diff;
                *pos = hi;
            } else {
                *pos -= hi_step;
                left = *pos - hi;
                hi_step = 0.0f;
                if (left < lo_step) {
                    lo_step -= left;
                    *pos = hi;
                } else {
                    *pos -= lo_step;
                    return;
                }
            }
        } else if (half_diff <= hi_step) {
            *pos -= lo_step;
            if (*pos - hi < hi_step) {
                *pos = hi;
            } else {
                *pos -= hi_step;
            }
            return;
        } else {
            *pos -= lo_step;
            *pos -= hi_step;
            return;
        }
    }
    if (lo_step <= hi_step) {
        hi_step -= lo_step;
        if (hi - *pos <= hi_step) {
            *pos = hi;
        } else {
            *pos += hi_step;
        }
    } else {
        lo_step -= hi_step;
        if (*pos - lo <= lo_step) {
            *pos = lo;
        } else {
            *pos -= lo_step;
        }
    }
}

// Turns the bike by one step, from its torque and ang_impulse: when it slides, flies, stands, lies or was hit hard.
// Adds them to the angular momentum, divides by the inertia about each of the body's axes for ang_vel, turns the
// quaternion by it, and gets the axes and euler angles from that. Above 12 radians per second it loses a tenth of the
// spin each step. A bike slow enough in both speed and spin is stopped dead (BODY_FLAG_AT_REST). It is
// RR_bodyIntegrateAngular for a bike, without the "moving again" test; in some states it never rests.
void RR_bikeIntegrateAngular(Bike *bike) {
    Body *body = &bike->body;
    Vec3f prev_ang_vel;
    Vec4f spin;
    Vec4f dq;
    Vec3f local_mom;
    Vec3f local_vel;
    Vec3f delta_mom;
    f32 ang_speed;
    f32 half_dt;

    if (body->flags & BODY_FLAG_AT_REST) {
        RR_vec3Copy(&body->ang_impulse, &delta_mom);
    } else {
        delta_mom.x = g_frame_dt * (body->torque.x + body->ang_impulse.x * g_frame_rate);
        delta_mom.y = g_frame_dt * (body->torque.y + body->ang_impulse.y * g_frame_rate);
        delta_mom.z = g_frame_dt * (body->torque.z + body->ang_impulse.z * g_frame_rate);
    }
    RR_vec3Add(&body->ang_mom, &delta_mom, &body->ang_mom);
    // UNUSED: prev_ang_vel is never read
    RR_vec3Copy(&body->ang_vel, &prev_ang_vel);
    local_mom.x = RR_vec3Dot(&body->ang_mom, &body->axis_x);
    local_mom.y = RR_vec3Dot(&body->ang_mom, &body->axis_y);
    local_mom.z = RR_vec3Dot(&body->ang_mom, &body->axis_z);
    local_vel.x = local_mom.x * body->params.inv_inertia.x;
    local_vel.y = local_mom.y * body->params.inv_inertia.y;
    local_vel.z = local_mom.z * body->params.inv_inertia.z;
    body->ang_vel.x = local_vel.x * body->axis_x.x + local_vel.y * body->axis_y.x + local_vel.z * body->axis_z.x;
    body->ang_vel.y = local_vel.x * body->axis_x.y + local_vel.y * body->axis_y.y + local_vel.z * body->axis_z.y;
    body->ang_vel.z = local_vel.x * body->axis_x.z + local_vel.y * body->axis_y.z + local_vel.z * body->axis_z.z;
    ang_speed = RR_vec3Length(&body->ang_vel);
    if (ang_speed > 12.0f) {
        RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.9f);
        RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.9f);
    }
    if (bike->state != BIKE_STATE_REAR_SLIDE && bike->state != BIKE_STATE_BURNOUT &&
        bike->state != BIKE_STATE_STOPPIE && bike->state != BIKE_STATE_WHEELIE && body->speed < REST_SPEED &&
        ang_speed < REST_ANG_SPEED && !(body->flags & BODY_FLAG_NO_REST)) {
        RR_vec3Zero(&body->vel);
        body->speed = 0.0f;
        RR_vec3Zero(&body->ang_vel);
        RR_vec3Zero(&body->ang_mom);
        body->flags |= BODY_FLAG_AT_REST;
    }
    half_dt = g_frame_dt * 0.5f;
    spin.x = half_dt * body->ang_vel.x;
    spin.y = half_dt * body->ang_vel.y;
    spin.z = half_dt * body->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &body->quat, &dq);
    RR_quatAdd(&dq, &body->quat, &body->quat);
    RR_quatNormalize(&body->quat, &body->quat);
    RR_quatToAxes(&body->quat, &body->axis_x, &body->axis_y, &body->axis_z);
    RR_axesToEuler(&body->axis_x, &body->axis_y, &body->axis_z, &body->euler);
}

// Turns a bike that rides slowly (speed 2 or less) by one step.
// As RR_bikeIntegrateAngular, but the turn about the up axis comes from the wheels' sideways force instead of the
// torque: its yaw rate is replaced by the one that keeps the bike on its curve (acceleration / speed), at most that of
// a turn with a radius of 8. The angular momentum is worked out again from that. Below speed 1 it doesn't turn, and a
// bike that rolls backwards starts to slide.
void RR_bikeIntegrateAngularSlow(Bike *bike) {
    Body *body = &bike->body;
    Vec4f spin;
    Vec4f dq;
    Vec3f local_vel;
    Vec3f local_mom;
    Vec3f up;
    f32 dt;
    f32 centripetal_accel;
    f32 forward_vel;
    f32 max_accel;
    f32 yaw_rate;
    f32 ang_speed;
    f32 half_dt;

    dt = g_frame_dt;
    body->ang_mom.x += dt * body->torque.x + body->ang_impulse.x;
    body->ang_mom.y += dt * body->torque.y + body->ang_impulse.y;
    body->ang_mom.z += dt * body->torque.z + body->ang_impulse.z;
    local_mom.x = RR_vec3Dot(&body->ang_mom, &body->axis_x);
    local_mom.y = RR_vec3Dot(&body->ang_mom, &body->axis_y);
    local_mom.z = RR_vec3Dot(&body->ang_mom, &body->axis_z);
    local_vel.x = local_mom.x * body->params.inv_inertia.x;
    local_vel.y = local_mom.y * body->params.inv_inertia.y;
    local_vel.z = local_mom.z * body->params.inv_inertia.z;
    body->ang_vel.x = local_vel.x * body->axis_x.x + local_vel.y * body->axis_y.x + local_vel.z * body->axis_z.x;
    body->ang_vel.y = local_vel.x * body->axis_x.y + local_vel.y * body->axis_y.y + local_vel.z * body->axis_z.y;
    body->ang_vel.z = local_vel.x * body->axis_x.z + local_vel.y * body->axis_y.z + local_vel.z * body->axis_z.z;
    // The yaw rate.
    RR_vec3Cross(&bike->forward_axis, &bike->level_side, &up);
    yaw_rate = RR_vec3Dot(&body->ang_vel, &up);
    body->ang_vel.x -= yaw_rate * up.x;
    body->ang_vel.y -= yaw_rate * up.y;
    body->ang_vel.z -= yaw_rate * up.z;
    centripetal_accel = RR_vec3Dot(&bike->wheel_force, &bike->level_side) / bike->body.params.mass;
    forward_vel = RR_vec3Dot(&body->vel, &bike->forward_axis);
    // Speed squared / radius.
    max_accel = forward_vel * forward_vel * 0.125f;
    if (0.0f < centripetal_accel) {
        if (max_accel < centripetal_accel) {
            centripetal_accel = max_accel;
        }
    } else {
        max_accel = -max_accel;
        if (centripetal_accel < max_accel) {
            centripetal_accel = max_accel;
        }
    }
    if (1.0f < forward_vel) {
        yaw_rate = centripetal_accel / forward_vel;
    } else {
        yaw_rate = 0.0f;
        if (forward_vel < -REST_SPEED) {
            bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_SLIDING;
        }
    }
    body->ang_vel.x += yaw_rate * up.x;
    body->ang_vel.y += yaw_rate * up.y;
    body->ang_vel.z += yaw_rate * up.z;
    local_vel.x = RR_vec3Dot(&body->ang_vel, &body->axis_x);
    local_vel.y = RR_vec3Dot(&body->ang_vel, &body->axis_y);
    local_vel.z = RR_vec3Dot(&body->ang_vel, &body->axis_z);
    local_mom.x = local_vel.x * body->params.inertia.x;
    local_mom.y = local_vel.y * body->params.inertia.y;
    local_mom.z = local_vel.z * body->params.inertia.z;
    body->ang_mom.x = local_mom.x * body->axis_x.x + local_mom.y * body->axis_y.x + local_mom.z * body->axis_z.x;
    body->ang_mom.y = local_mom.x * body->axis_x.y + local_mom.y * body->axis_y.y + local_mom.z * body->axis_z.y;
    body->ang_mom.z = local_mom.x * body->axis_x.z + local_mom.y * body->axis_y.z + local_mom.z * body->axis_z.z;
    ang_speed = RR_vec3Length(&body->ang_vel);
    if (body->speed < REST_SPEED && ang_speed < REST_ANG_SPEED && !(body->flags & BODY_FLAG_NO_REST)) {
        RR_vec3Zero(&body->vel);
        RR_vec3Zero(&body->ang_vel);
        RR_vec3Zero(&body->ang_mom);
        body->flags |= BODY_FLAG_AT_REST;
    }
    half_dt = g_frame_dt * 0.5f;
    spin.x = half_dt * body->ang_vel.x;
    spin.y = half_dt * body->ang_vel.y;
    spin.z = half_dt * body->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &body->quat, &dq);
    RR_quatAdd(&dq, &body->quat, &body->quat);
    RR_quatNormalize(&body->quat, &body->quat);
    RR_quatToAxes(&body->quat, &body->axis_x, &body->axis_y, &body->axis_z);
    RR_axesToEuler(&body->axis_x, &body->axis_y, &body->axis_z, &body->euler);
}

// Turns a bike by one step when its tires are at their limit (sliding_fract over 0).
// Like RR_bikeIntegrateAngularSlow, but in the other order: first the yaw rate is set to that of its curve
// (acceleration / speed, at most a turn with a radius of 8), then the torque and ang_impulse are added. So they can
// turn the bike off its curve.
void RR_bikeIntegrateAngularSkid(Bike *bike) {
    Body *body = &bike->body;
    Vec4f spin;
    Vec4f dq;
    Vec3f local_vel;
    Vec3f local_mom;
    Vec3f up;
    f32 centripetal_accel;
    f32 forward_vel;
    f32 max_accel;
    f32 yaw_rate;
    f32 ang_speed;
    f32 half_dt;
    f32 dt;

    // The yaw rate.
    RR_vec3Cross(&bike->forward_axis, &bike->level_side, &up);
    yaw_rate = RR_vec3Dot(&body->ang_vel, &up);
    body->ang_vel.x -= yaw_rate * up.x;
    body->ang_vel.y -= yaw_rate * up.y;
    body->ang_vel.z -= yaw_rate * up.z;
    centripetal_accel = RR_vec3Dot(&bike->wheel_force, &bike->level_side) / bike->body.params.mass;
    forward_vel = RR_vec3Dot(&body->vel, &bike->forward_axis);
    // Speed squared / radius.
    max_accel = forward_vel * forward_vel * 0.125f;
    if (0.0f < centripetal_accel) {
        if (max_accel < centripetal_accel) {
            centripetal_accel = max_accel;
        }
    } else {
        max_accel = -max_accel;
        if (centripetal_accel < max_accel) {
            centripetal_accel = max_accel;
        }
    }
    if (1.0f < forward_vel) {
        yaw_rate = centripetal_accel / forward_vel;
    } else {
        yaw_rate = 0.0f;
        if (forward_vel < -REST_SPEED) {
            bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_SLIDING;
        }
    }
    body->ang_vel.x += yaw_rate * up.x;
    body->ang_vel.y += yaw_rate * up.y;
    body->ang_vel.z += yaw_rate * up.z;
    local_vel.x = RR_vec3Dot(&body->ang_vel, &body->axis_x);
    local_vel.y = RR_vec3Dot(&body->ang_vel, &body->axis_y);
    local_vel.z = RR_vec3Dot(&body->ang_vel, &body->axis_z);
    local_mom.x = local_vel.x * body->params.inertia.x;
    local_mom.y = local_vel.y * body->params.inertia.y;
    local_mom.z = local_vel.z * body->params.inertia.z;
    dt = g_frame_dt;
    body->ang_mom.x = local_mom.x * body->axis_x.x + local_mom.y * body->axis_y.x + local_mom.z * body->axis_z.x;
    body->ang_mom.y = local_mom.x * body->axis_x.y + local_mom.y * body->axis_y.y + local_mom.z * body->axis_z.y;
    body->ang_mom.z = local_mom.x * body->axis_x.z + local_mom.y * body->axis_y.z + local_mom.z * body->axis_z.z;
    body->ang_mom.x += dt * body->torque.x + body->ang_impulse.x;
    body->ang_mom.y += dt * body->torque.y + body->ang_impulse.y;
    body->ang_mom.z += dt * body->torque.z + body->ang_impulse.z;
    local_mom.x = RR_vec3Dot(&body->ang_mom, &body->axis_x);
    local_mom.y = RR_vec3Dot(&body->ang_mom, &body->axis_y);
    local_mom.z = RR_vec3Dot(&body->ang_mom, &body->axis_z);
    local_vel.x = local_mom.x * body->params.inv_inertia.x;
    local_vel.y = local_mom.y * body->params.inv_inertia.y;
    local_vel.z = local_mom.z * body->params.inv_inertia.z;
    body->ang_vel.x = local_vel.x * body->axis_x.x + local_vel.y * body->axis_y.x + local_vel.z * body->axis_z.x;
    body->ang_vel.y = local_vel.x * body->axis_x.y + local_vel.y * body->axis_y.y + local_vel.z * body->axis_z.y;
    body->ang_vel.z = local_vel.x * body->axis_x.z + local_vel.y * body->axis_y.z + local_vel.z * body->axis_z.z;
    ang_speed = RR_vec3Length(&body->ang_vel);
    if (body->speed < REST_SPEED && ang_speed < REST_ANG_SPEED && !(body->flags & BODY_FLAG_NO_REST)) {
        RR_vec3Zero(&body->vel);
        body->speed = 0.0f;
        RR_vec3Zero(&body->ang_vel);
        RR_vec3Zero(&body->ang_mom);
        body->flags |= BODY_FLAG_AT_REST;
    }
    half_dt = g_frame_dt * 0.5f;
    spin.x = half_dt * body->ang_vel.x;
    spin.y = half_dt * body->ang_vel.y;
    spin.z = half_dt * body->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &body->quat, &dq);
    RR_quatAdd(&dq, &body->quat, &body->quat);
    RR_quatNormalize(&body->quat, &body->quat);
    RR_quatToAxes(&body->quat, &body->axis_x, &body->axis_y, &body->axis_z);
    RR_axesToEuler(&body->axis_x, &body->axis_y, &body->axis_z, &body->euler);
}

// Turns a bike that rides faster than 2 with full grip, or on its rear wheel, by one step.
// The same as RR_bikeIntegrateAngularSlow: torque and ang_impulse, then the yaw rate is replaced by the one of its
// curve (acceleration / speed, at most a turn with a radius of 8). It has one more limit that does nothing, see
// ORIGINAL BUG below.
void RR_bikeIntegrateAngularGrip(Bike *bike) {
    Body *body = &bike->body;
    Vec3f prev_ang_vel;
    Vec4f spin;
    Vec4f dq;
    Vec3f local_vel;
    Vec3f local_mom;
    Vec3f up;
    f32 dt;
    f32 yaw_rate;
    f32 centripetal_accel;
    f32 forward_vel;
    f32 max_accel;
    f32 ang_speed;
    f32 half_dt;

    dt = g_frame_dt;
    body->ang_mom.x += dt * body->torque.x + body->ang_impulse.x;
    body->ang_mom.y += dt * body->torque.y + body->ang_impulse.y;
    body->ang_mom.z += dt * body->torque.z + body->ang_impulse.z;
    // UNUSED: prev_ang_vel is never read
    RR_vec3Copy(&body->ang_vel, &prev_ang_vel);
    local_mom.x = RR_vec3Dot(&body->ang_mom, &body->axis_x);
    local_mom.y = RR_vec3Dot(&body->ang_mom, &body->axis_y);
    local_mom.z = RR_vec3Dot(&body->ang_mom, &body->axis_z);
    local_vel.x = local_mom.x * body->params.inv_inertia.x;
    local_vel.y = local_mom.y * body->params.inv_inertia.y;
    local_vel.z = local_mom.z * body->params.inv_inertia.z;
    body->ang_vel.x = local_vel.x * body->axis_x.x + local_vel.y * body->axis_y.x + local_vel.z * body->axis_z.x;
    body->ang_vel.y = local_vel.x * body->axis_x.y + local_vel.y * body->axis_y.y + local_vel.z * body->axis_z.y;
    body->ang_vel.z = local_vel.x * body->axis_x.z + local_vel.y * body->axis_y.z + local_vel.z * body->axis_z.z;
    // The yaw rate.
    RR_vec3Cross(&bike->forward_axis, &bike->level_side, &up);
    yaw_rate = RR_vec3Dot(&body->ang_vel, &up);
    body->ang_vel.x -= yaw_rate * up.x;
    body->ang_vel.y -= yaw_rate * up.y;
    body->ang_vel.z -= yaw_rate * up.z;
    centripetal_accel = RR_vec3Dot(&bike->wheel_force, &bike->level_side) / bike->body.params.mass;
    forward_vel = RR_vec3Dot(&body->vel, &bike->forward_axis);
    // Speed squared / radius.
    max_accel = forward_vel * forward_vel * 0.125f;
    if (0.0f < centripetal_accel) {
        if (max_accel < centripetal_accel) {
            centripetal_accel = max_accel;
        }
    } else {
        max_accel = -max_accel;
        if (centripetal_accel < max_accel) {
            centripetal_accel = max_accel;
        }
    }
    if (1.0f < forward_vel) {
        yaw_rate = centripetal_accel / forward_vel;
    } else {
        yaw_rate = 0.0f;
        if (forward_vel < -REST_SPEED) {
            bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_SLIDING;
        }
    }
    // ORIGINAL BUG: the clamped value is thrown away, so this does nothing. Lucky: with 0 as the lower limit the bike
    // could only turn one way. Probably meant was to limit yaw_rate to 10 turns a second, either way.
    RR_clampF(yaw_rate, 0.0f, 62.831856f);
    body->ang_vel.x += yaw_rate * up.x;
    body->ang_vel.y += yaw_rate * up.y;
    body->ang_vel.z += yaw_rate * up.z;
    local_vel.x = RR_vec3Dot(&body->ang_vel, &body->axis_x);
    local_vel.y = RR_vec3Dot(&body->ang_vel, &body->axis_y);
    local_vel.z = RR_vec3Dot(&body->ang_vel, &body->axis_z);
    local_mom.x = local_vel.x * body->params.inertia.x;
    local_mom.y = local_vel.y * body->params.inertia.y;
    local_mom.z = local_vel.z * body->params.inertia.z;
    body->ang_mom.x = local_mom.x * body->axis_x.x + local_mom.y * body->axis_y.x + local_mom.z * body->axis_z.x;
    body->ang_mom.y = local_mom.x * body->axis_x.y + local_mom.y * body->axis_y.y + local_mom.z * body->axis_z.y;
    body->ang_mom.z = local_mom.x * body->axis_x.z + local_mom.y * body->axis_y.z + local_mom.z * body->axis_z.z;
    ang_speed = RR_vec3Length(&body->ang_vel);
    if (body->speed < REST_SPEED && ang_speed < REST_ANG_SPEED && !(body->flags & BODY_FLAG_NO_REST)) {
        RR_vec3Zero(&body->vel);
        body->speed = 0.0f;
        RR_vec3Zero(&body->ang_vel);
        RR_vec3Zero(&body->ang_mom);
        body->flags |= BODY_FLAG_AT_REST;
    }
    half_dt = g_frame_dt * 0.5f;
    spin.x = half_dt * body->ang_vel.x;
    spin.y = half_dt * body->ang_vel.y;
    spin.z = half_dt * body->ang_vel.z;
    spin.w = 0.0f;
    RR_quatMul(&spin, &body->quat, &dq);
    RR_quatAdd(&dq, &body->quat, &body->quat);
    RR_quatNormalize(&body->quat, &body->quat);
    RR_quatToAxes(&body->quat, &body->axis_x, &body->axis_y, &body->axis_z);
    RR_axesToEuler(&body->axis_x, &body->axis_y, &body->axis_z, &body->euler);
}

// Adds a wheel's force to the body's force and to wheel_force (the sum that the yaw rate is worked out from).
// Turns it from the wheel's axes into the world's: force.x along forward_axis, force.y along side_axis, force.z along
// normal_axis.
void RR_bikeWheelAddForce(Bike *bike, BikeWheel *wheel) {
    Body *body = &bike->body;

    bike->wheel_force.x += bike->forward_axis.x * wheel->force.x + wheel->side_axis.x * wheel->force.y +
        wheel->normal_axis.x * wheel->force.z;
    bike->wheel_force.y += bike->forward_axis.y * wheel->force.x + wheel->side_axis.y * wheel->force.y +
        wheel->normal_axis.y * wheel->force.z;
    bike->wheel_force.z += bike->forward_axis.z * wheel->force.x + wheel->side_axis.z * wheel->force.y +
        wheel->normal_axis.z * wheel->force.z;
    body->force.x += bike->forward_axis.x * wheel->force.x + wheel->side_axis.x * wheel->force.y +
        wheel->normal_axis.x * wheel->force.z;
    body->force.y += bike->forward_axis.y * wheel->force.x + wheel->side_axis.y * wheel->force.y +
        wheel->normal_axis.y * wheel->force.z;
    body->force.z += bike->forward_axis.z * wheel->force.x + wheel->side_axis.z * wheel->force.y +
        wheel->normal_axis.z * wheel->force.z;
}

// Adds the torque of a wheel's force to the body: arm_next x force, for each of the force's three parts.
void RR_bikeWheelAddTorque(Bike *bike, BikeWheel *wheel) {
    Body *body = &bike->body;
    Vec3f arm_x_axis;

    RR_vec3Cross(&wheel->arm_next, &wheel->normal_axis, &arm_x_axis);
    body->torque.x += wheel->force.z * arm_x_axis.x;
    body->torque.y += wheel->force.z * arm_x_axis.y;
    body->torque.z += wheel->force.z * arm_x_axis.z;
    RR_vec3Cross(&wheel->arm_next, &wheel->side_axis, &arm_x_axis);
    body->torque.x += wheel->force.y * arm_x_axis.x;
    body->torque.y += wheel->force.y * arm_x_axis.y;
    body->torque.z += wheel->force.y * arm_x_axis.z;
    RR_vec3Cross(&wheel->arm_next, &bike->forward_axis, &arm_x_axis);
    body->torque.x += wheel->force.x * arm_x_axis.x;
    body->torque.y += wheel->force.x * arm_x_axis.y;
    body->torque.z += wheel->force.x * arm_x_axis.z;
}

// How fast a wheel in the air turns.
// The brake pulls the front one to 0, the engine the rear one to the speed that goes with desired_rpm in this gear, by
// at most torque * dt / moment in a step. On a crashed bike the rear wheel just keeps turning.
void RR_bikeWheelSpinAir(Bike *bike, BikeWheel *wheel) {
    f32 desired_omega;
    f32 wheel_torque;
    f32 engine_torque;
    f32 ratio;

    if (wheel->is_front == 1) {
        wheel_torque = RR_bikeBrakeTorque(bike);
        desired_omega = 0.0f;
    } else {
        engine_torque = RR_bikeEngineTorque(bike);
        ratio = bike->params.reduction * bike->params.gear_ratio[bike->gear];
        desired_omega = bike->desired_rpm * RPM_TO_RAD / ratio;
        wheel_torque = ratio * fabsf(engine_torque);
        if (bike->tumbling) {
            wheel_torque = desired_omega = 0.0f;
        }
    }
    RR_moveIntoRange(&wheel->omega, desired_omega, wheel_torque * g_frame_dt / wheel->moment, 0.0f, 0.0f);
    wheel->torque = 0.0f;
}

// A wheel that rolls turns as fast as the ground passes by: omega = forward speed / (radius * speed_scale).
void RR_bikeWheelSpinRolling(Bike *bike, BikeWheel *wheel) {
    wheel->omega = RR_vec3Dot(&bike->body.vel_next, &bike->forward_axis) / (wheel->radius * bike->speed_scale);
    wheel->torque = 0.0f;
}

// A wheel that stands: the same formula as RR_bikeWheelSpinRolling, which gives 0 when the bike stands.
void RR_bikeWheelSpinStopped(Bike *bike, BikeWheel *wheel) {
    wheel->omega = RR_vec3Dot(&bike->body.vel_next, &bike->forward_axis) / (wheel->radius * bike->speed_scale);
    wheel->torque = 0.0f;
}

// How fast a wheel that slides turns.
// Two torques pull at omega, through RR_moveIntoRange: the brake (to 0) or the engine (to the speed that goes with
// desired_rpm), and the ground's friction, force.x * radius * 1.1 (to the speed of a wheel that rolls).
void RR_bikeWheelSpinSliding(Bike *bike, BikeWheel *wheel) {
    f32 desired_omega;
    f32 wheel_torque;
    f32 engine_torque;
    f32 ratio;
    f32 ground_omega;

    wheel->torque = -wheel->force.x * wheel->radius * 1.1f;
    ground_omega = RR_vec3Dot(&bike->body.vel_next, &bike->forward_axis) / (wheel->radius * bike->speed_scale);
    if (wheel->is_front == 1) {
        wheel_torque = RR_bikeBrakeTorque(bike);
        desired_omega = 0.0f;
    } else {
        engine_torque = RR_bikeEngineTorque(bike);
        ratio = bike->params.reduction * bike->params.gear_ratio[bike->gear];
        desired_omega = bike->desired_rpm * RPM_TO_RAD / ratio;
        wheel_torque = ratio * fabsf(engine_torque);
        if (bike->tumbling) {
            wheel_torque = desired_omega = 0.0f;
        }
    }
    RR_moveIntoRange(&wheel->omega, desired_omega, wheel_torque * g_frame_dt / wheel->moment, ground_omega,
                     fabsf(wheel->torque) * g_frame_dt / wheel->moment);
    wheel->torque = 0.0f;
}

// Works out how fast a wheel turns (omega) after this step's forces, with the function for its state. Never backwards.
void RR_bikeWheelSpinUpdate(Bike *bike, BikeWheel *wheel) {
    switch (wheel->state) {
        case WHEEL_STATE_STOPPED:
            RR_bikeWheelSpinStopped(bike, wheel);
            break;
        case WHEEL_STATE_ROLLING:
            RR_bikeWheelSpinRolling(bike, wheel);
            break;
        case WHEEL_STATE_AIR:
            RR_bikeWheelSpinAir(bike, wheel);
            break;
        case WHEEL_STATE_SLIDING:
            RR_bikeWheelSpinSliding(bike, wheel);
            break;
    }
    if (wheel->omega < 0.0f) {
        wheel->omega = 0.0f;
    }
}

// A wheel's next state (new_state) becomes its state, once per step and when the bike crashes.
// First new_state may still change: a rolling wheel slower than 1 stops with the brake on (unless the bike was hit), a
// standing one that turns rolls, a slow sliding one stops or rolls. A jam ends here once the wheel stands and
// jam_timer is over 3. sliding_fract is 1 for a sliding wheel and 0 for one that stands or is in the air.
void RR_bikeWheelUpdateState(Bike *bike, BikeWheel *wheel) {
    f32 speed_per_omega;

    if (wheel->jammed) {
        // ORIGINAL BUG (likely): RR_bikeWheelUpdateGrip adds the step's time to jam_timer too, so it runs twice as
        // fast: a jammed wheel is free after 3.5 seconds, not 7, or after 1.5, not 3, once it stands. Probably only
        // one of the two was meant.
        wheel->jam_timer += g_frame_dt;
    }
    // UNUSED: the result is thrown away
    RR_vec3Dot(&bike->body.vel_next, &bike->forward_axis);
    speed_per_omega = wheel->radius * bike->speed_scale;
    switch (wheel->new_state) {
        case WHEEL_STATE_ROLLING:
            if (wheel->omega * speed_per_omega < 1.0f && 0.0f < bike->brake_timer) {
                if (RR_vec3Length(&bike->body.impulse) == 0.0f) {
                    wheel->omega = 0.0f;
                    wheel->new_state = WHEEL_STATE_STOPPED;
                }
            }
            break;
        case WHEEL_STATE_STOPPED:
            if (wheel->jammed && 3.0f < wheel->jam_timer) {
                wheel->jammed = 0;
                wheel->jam_timer = 0.0f;
            }
            if (REST_SPEED < wheel->omega * (wheel->radius * bike->speed_scale)) {
                wheel->new_state = WHEEL_STATE_ROLLING;
            }
            break;
        case WHEEL_STATE_SLIDING:
            if (wheel->speed_next < 3.0f && wheel->omega * speed_per_omega < 1.5f) {
                if (0.0f < bike->brake_timer) {
                    wheel->new_state = WHEEL_STATE_STOPPED;
                    wheel->omega = 0.0f;
                } else {
                    wheel->new_state = WHEEL_STATE_ROLLING;
                }
            }
            break;
    }
    wheel->state = wheel->new_state;
    if (wheel->new_state == WHEEL_STATE_SLIDING) {
        wheel->sliding_fract = 1.0f;
    } else if (wheel->new_state != WHEEL_STATE_ROLLING) {
        wheel->sliding_fract = 0.0f;
    }
}

// Makes a wheel slide, fully (sliding_fract 1), from the next step on.
void RR_bikeWheelStartSlide(BikeWheel *wheel) {
    wheel->new_state = WHEEL_STATE_SLIDING;
    wheel->sliding_fract = 1.0f;
}

// Works out the engine speed and the bike's state (BIKE_STATE_) after it has moved, and when it crashes.
// The wheels' states first (RR_bikeWheelUpdateState). The engine turns with the rear wheel through the gears; one that
// is off slows down, or takes a second to start (start_timer). avg_rpm follows the rpm smoothly. The pair of wheel
// states (stopped, rolling, sliding, in the air) gives the bike's state; a crashed bike on its side keeps the one from
// RR_bikeGroundContacts. Two stopped wheels stop the bike, and a riding one that is slower than 1 is pushed by 1.
void RR_bikeUpdateState(Bike *bike) {
    Body *body = &bike->body;
    Vec3f push;
    f32 start_time;

    RR_bikeWheelUpdateState(bike, &bike->wheel[WHEEL_FRONT]);
    RR_bikeWheelUpdateState(bike, &bike->wheel[WHEEL_REAR]);
    if (!(2.0f < bike->wheel[WHEEL_REAR].omega * bike->wheel[WHEEL_REAR].radius) && bike->engine_off != 0) {
        if (0.0f < bike->rpm) {
            bike->rpm = bike->rpm + (bike->desired_rpm - bike->rpm) * 0.1f;
        } else {
            bike->rpm = 0.0f;
        }
    } else {
        bike->rpm = bike->params.reduction * bike->params.gear_ratio[bike->gear] * bike->wheel[WHEEL_REAR].omega *
            RAD_TO_RPM;
    }
    if (bike->rpm < 0.0f) {
        bike->rpm = 0.0f;
    }
    // A dead engine takes a second to start. Computer riders wait a random time first, players until they use the
    // throttle or a second has gone by.
    if (bike->rpm == 0.0f && bike->engine_off != 0) {
        if (bike->start_timer == 0.0f) {
            if (bike->racer->is_cpu) {
                start_time = ((bike->racer->id + 3) * 17 + RR_randI(3)) % 20 * 0.05f;
                if (g_state_time > start_time) {
                    bike->start_timer = g_frame_dt;
                }
            } else {
                if (g_state_time >= 1.0f || bike->desired_rpm > IDLE_RPM) {
                    bike->start_timer = g_frame_dt;
                }
            }
        } else {
            bike->start_timer += g_frame_dt;
            if (1.0f <= bike->start_timer) {
                bike->start_timer = 0.0f;
                bike->rpm = IDLE_RPM;
            }
        }
    }
    if (bike->state == BIKE_STATE_AIRBORNE) {
        bike->speed_factor = 1.0f;
    } else {
        bike->speed_factor = 1.0f - g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_ROLL];
        bike->speed_factor *= __sinf(bike->terrain_pitch) * 0.2f + 1.0f;
    }
    // The engine speed that is shown and heard.
    bike->avg_rpm += s_rpm_smoothing *
        RR_clampF(bike->speed_factor * bike->rpm - bike->avg_rpm, -s_rpm_max_step, s_rpm_max_step);
    // Down: the wheels don't grip.
    if (bike->tumbling) {
        if (bike->wheel[WHEEL_FRONT].state != WHEEL_STATE_AIR) {
            bike->wheel[WHEEL_FRONT].state = WHEEL_STATE_SLIDING;
        }
        if (bike->wheel[WHEEL_REAR].state != WHEEL_STATE_AIR) {
            bike->wheel[WHEEL_REAR].state = WHEEL_STATE_SLIDING;
        }
        if (bike->on_side) {
            bike->state = bike->new_state;
            return;
        }
    }
    // The bike's state.
    switch (bike->wheel[WHEEL_FRONT].state) {
        case WHEEL_STATE_STOPPED:
            switch (bike->wheel[WHEEL_REAR].state) {
                case WHEEL_STATE_STOPPED:
                    bike->new_state = BIKE_STATE_STOPPED;
                    RR_vec3Zero(&bike->body.vel);
                    RR_vec3Zero(&bike->body.vel_next);
                    RR_vec3Zero(&bike->wheel[WHEEL_FRONT].vel);
                    RR_vec3Zero(&bike->wheel[WHEEL_REAR].vel);
                    RR_vec3Zero(&bike->wheel[WHEEL_FRONT].vel_next);
                    RR_vec3Zero(&bike->wheel[WHEEL_REAR].vel_next);
                    bike->body.speed = 0.0f;
                    bike->body.speed_next = 0.0f;
                    bike->wheel[WHEEL_FRONT].speed_next = 0.0f;
                    bike->wheel[WHEEL_REAR].speed_next = 0.0f;
                    break;
                case WHEEL_STATE_ROLLING:
                    bike->new_state = BIKE_STATE_RIDING;
                    break;
                case WHEEL_STATE_SLIDING:
                    bike->new_state = BIKE_STATE_BURNOUT;
                    break;
                case WHEEL_STATE_AIR:
                    bike->new_state = BIKE_STATE_STOPPIE;
                    break;
            }
            break;
        case WHEEL_STATE_ROLLING:
            switch (bike->wheel[WHEEL_REAR].state) {
                case WHEEL_STATE_STOPPED:
                    bike->new_state = BIKE_STATE_RIDING;
                    break;
                case WHEEL_STATE_ROLLING:
                    bike->new_state = BIKE_STATE_RIDING;
                    break;
                case WHEEL_STATE_SLIDING:
                    bike->new_state = BIKE_STATE_REAR_SLIDE;
                    break;
                case WHEEL_STATE_AIR:
                    bike->new_state = BIKE_STATE_STOPPIE;
                    break;
            }
            break;
        case WHEEL_STATE_SLIDING:
            switch (bike->wheel[WHEEL_REAR].state) {
                case WHEEL_STATE_STOPPED:
                    bike->new_state = BIKE_STATE_FRONT_SLIDE;
                    break;
                case WHEEL_STATE_ROLLING:
                    bike->new_state = BIKE_STATE_FRONT_SLIDE;
                    break;
                case WHEEL_STATE_SLIDING:
                    bike->new_state = BIKE_STATE_SLIDING;
                    break;
                case WHEEL_STATE_AIR:
                    bike->new_state = BIKE_STATE_STOPPIE_SLIDE;
                    break;
            }
            break;
        case WHEEL_STATE_AIR:
            switch (bike->wheel[WHEEL_REAR].state) {
                case WHEEL_STATE_STOPPED:
                    bike->new_state = BIKE_STATE_WHEELIE;
                    break;
                case WHEEL_STATE_ROLLING:
                    bike->new_state = BIKE_STATE_WHEELIE;
                    break;
                case WHEEL_STATE_SLIDING:
                    bike->new_state = BIKE_STATE_WHEELIE_SLIDE;
                    break;
                case WHEEL_STATE_AIR:
                    bike->new_state = BIKE_STATE_AIRBORNE;
                    break;
            }
            break;
    }
    bike->state = bike->new_state;
    if (bike->state == BIKE_STATE_AIRBORNE) {
        bike->body.flags |= BODY_FLAG_NO_REST;
    } else {
        bike->body.flags &= ~BODY_FLAG_NO_REST;
    }
    // Never slower than about 1 while riding.
    if (bike->state == BIKE_STATE_RIDING) {
        if (RR_vec3Dot(&bike->forward_axis, &body->vel) < 1.0f) {
            RR_vec3Scale(&bike->forward_axis, &push, 1.0f);
            RR_vec3Add(&body->vel, &push, &body->vel);
            RR_vec3Add(&body->vel_next, &push, &body->vel_next);
        }
    }
}

// Turns the body's pitch halfway to the ground's: the mean of euler.y and terrain_pitch.
void RR_bikePitchToGround(Bike *bike) {
    Body *body = &bike->body;

    body->euler.y = bike->terrain_pitch * 0.5f + body->euler.y * 0.5f;
}

// Turns the body's pitch halfway to the ground's, and the bike a fifth of the way to where it is going (the direction
// of vel).
void RR_bikeAlignToTravel(Bike *bike) {
    Body *body = &bike->body;

    body->euler.y = bike->terrain_pitch * 0.5f + body->euler.y * 0.5f;
    body->euler.z = RR_angleWrap(
        body->euler.z + RR_angleDiff(RR_angleWrap(RR_atan2Fast(body->vel.y, body->vel.x)), body->euler.z) * 0.2f);
}

// Lifts the front of a bike in a wheelie and turns it to where it is going.
// Pitches halfway to wheelie_angle above half the ground's pitch. After 1.25 seconds (wheelie_timer) the angle it aims
// for goes up further, by up to 0.05 radians a step, so a wheelie held too long tips over. Yaw: a fifth of the way to
// the direction of vel.
void RR_bikeWheelieAlign(Bike *bike) {
    Body *body = &bike->body;
    f32 terrain_pitch = bike->terrain_pitch;
    f32 blend = 0.5f;
    f32 ramp = 1.0f;
    f32 desired_pitch = terrain_pitch * blend - bike->params.wheelie_angle;

    if (1.25f < bike->wheelie_timer) {
        if (!(2.25f < bike->wheelie_timer)) {
            ramp = bike->wheelie_timer - 1.25f;
        }
        desired_pitch = RR_minF(body->euler.y - ramp * 0.05f, desired_pitch);
    }
    body->euler.y = blend * desired_pitch + (1.0f - blend) * body->euler.y;
    body->euler.z = RR_angleWrap(
        body->euler.z + RR_angleDiff(RR_angleWrap(RR_atan2Fast(body->vel.y, body->vel.x)), body->euler.z) * 0.2f);
}

// Turns the bike a part of the way to where it is going (the direction of vel): strength / 4 of the angle.
void RR_bikeYawToVelocity(Bike *bike, f32 strength) {
    Body *body = &bike->body;

    body->euler.z = RR_angleWrap(body->euler.z +
                                 strength * 0.25f *
                                     RR_angleDiff(RR_angleWrap(RR_atan2Fast(body->vel.y, body->vel.x)), body->euler.z));
}

// Moves the bike out of the ground by the depths of its wheels, or of its body if that is deepest, along normal_axis.
// Up to GROUND_DEPTH_MAX half of a depth is taken back, beyond that all but 0.075. When a wheel is moved, the body
// goes to the middle above both. The rest is for the wheels' new places: the suspension's travel, a wheelie's angle
// (RR_bikeWheelieAlign), and with both wheels down the pitch and yaw of the line between them. A riding bike with good
// grip also turns to where it is going, and its roll is limited.
void RR_bikeLiftOutOfGround(Bike *bike, f32 front_depth, f32 rear_depth, f32 body_depth) {
    Body *body = &bike->body;
    Vec3f dv_front;
    Vec3f dv_rear;
    Vec3f dv_center;
    f32 wheel_dist;

    if (front_depth < body_depth && rear_depth < body_depth) {
        if (body_depth <= GROUND_DEPTH_MAX) {
            body_depth *= 0.5f;
        } else {
            body_depth = body_depth + 0.075f - GROUND_DEPTH_MAX;
        }
        RR_vec3Scale(&bike->normal_axis, &dv_center, body_depth / bike->normal_axis.z);
        RR_vec3Add(&bike->wheel[WHEEL_FRONT].pos, &dv_center, &bike->wheel[WHEEL_FRONT].pos);
        RR_vec3Add(&bike->wheel[WHEEL_REAR].pos, &dv_center, &bike->wheel[WHEEL_REAR].pos);
        RR_vec3Add(&bike->draw_rear_pos, &dv_center, &bike->draw_rear_pos);
        RR_vec3Add(&body->pos, &dv_center, &body->pos);
        return;
    }
    if (front_depth <= GROUND_DEPTH_MAX) {
        front_depth *= 0.5f;
    } else {
        front_depth = front_depth + 0.075f - GROUND_DEPTH_MAX;
    }
    if (rear_depth <= GROUND_DEPTH_MAX) {
        rear_depth *= 0.5f;
    } else {
        rear_depth = rear_depth + 0.075f - GROUND_DEPTH_MAX;
    }
    if (0.0f <= rear_depth && 0.0f <= front_depth) {
        if (front_depth < rear_depth) {
            front_depth += (rear_depth - front_depth) * 0.5f;
        } else if (rear_depth < front_depth) {
            rear_depth += (front_depth - rear_depth) * 0.5f;
        }
    }
    RR_vec3Scale(&bike->normal_axis, &dv_front, front_depth / bike->normal_axis.z);
    RR_vec3Scale(&bike->normal_axis, &dv_rear, rear_depth / bike->normal_axis.z);
    RR_vec3Scale(&body->axis_z, &dv_center, bike->params.cg_height);
    RR_vec3Add(&bike->wheel[WHEEL_FRONT].pos, &dv_front, &bike->wheel[WHEEL_FRONT].pos);
    RR_vec3Add(&bike->wheel[WHEEL_REAR].pos, &dv_rear, &bike->wheel[WHEEL_REAR].pos);
    RR_vec3Add(&bike->draw_rear_pos, &dv_rear, &bike->draw_rear_pos);
    body->pos.x = (bike->wheel[WHEEL_FRONT].pos.x + bike->draw_rear_pos.x) * 0.5f;
    body->pos.y = (bike->wheel[WHEEL_FRONT].pos.y + bike->draw_rear_pos.y) * 0.5f;
    body->pos.z = (bike->wheel[WHEEL_FRONT].pos.z + bike->draw_rear_pos.z) * 0.5f;
    RR_vec3Add(&body->pos, &dv_center, &body->pos);
    if (body->axis_z.z != 0.0f) {
        bike->front_sus_travel = front_depth / body->axis_z.z;
        bike->rear_sus_travel = rear_depth / body->axis_z.z;
    } else {
        bike->front_sus_travel = GROUND_DEPTH_MAX;
        bike->rear_sus_travel = GROUND_DEPTH_MAX;
    }
    if (0.0f < bike->wheelie_timer ||
        (bike->state == BIKE_STATE_WHEELIE && bike->body.euler.y < -bike->params.wheelie_angle)) {
        RR_bikeWheelieAlign(bike);
        return;
    }
    if (bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_AIR || bike->wheel[WHEEL_REAR].state == WHEEL_STATE_AIR) {
        return;
    }
    body->euler.z = RR_angleWrap(RR_atan2Fast(bike->wheel[WHEEL_FRONT].pos.y - bike->wheel[WHEEL_REAR].pos.y,
                                              bike->wheel[WHEEL_FRONT].pos.x - bike->wheel[WHEEL_REAR].pos.x));
    wheel_dist = sqrtf((bike->wheel[WHEEL_FRONT].pos.x - bike->wheel[WHEEL_REAR].pos.x) *
                           (bike->wheel[WHEEL_FRONT].pos.x - bike->wheel[WHEEL_REAR].pos.x) +
                       (bike->wheel[WHEEL_FRONT].pos.y - bike->wheel[WHEEL_REAR].pos.y) *
                           (bike->wheel[WHEEL_FRONT].pos.y - bike->wheel[WHEEL_REAR].pos.y));
    body->euler.y = -RR_angleWrap(
        RR_atan2Fast(bike->wheel[WHEEL_FRONT].pos.z - bike->wheel[WHEEL_REAR].pos.z, wheel_dist));
    if (bike->state == BIKE_STATE_RIDING) {
        if (!bike->hit_hard && bike->wheel[WHEEL_REAR].slide_timer < bike->params.max_slide_time &&
            bike->wheel[WHEEL_FRONT].slide_timer < bike->params.max_slide_time &&
            bike->wheel[WHEEL_REAR].sliding_fract == 0.0f && bike->wheel[WHEEL_FRONT].sliding_fract == 0.0f) {
            RR_bikeYawToVelocity(bike, 1.0f);
        }
        if (bike->state == BIKE_STATE_RIDING) {
            body->euler.x = RR_clampF(body->euler.x, -MAX_ROLL, MAX_ROLL);
        }
    }
}

// Keeps the roll of a riding bike within MAX_ROLL (84 degrees) in the predicted step.
// If euler_next.x is beyond it, sets it to the limit and works out quat_next and the _next axes again.
void RR_bikeClampRoll(Bike *bike) {
    Body *body = &bike->body;

    if (MAX_ROLL < body->euler_next.x) {
        body->euler_next.x = MAX_ROLL;
    } else if (body->euler_next.x < -MAX_ROLL) {
        body->euler_next.x = -MAX_ROLL;
    } else {
        return;
    }
    RR_eulerToQuat(&body->euler_next, &body->quat_next);
    RR_quatToAxes(&body->quat_next, &body->axis_x_next, &body->axis_y_next, &body->axis_z_next);
}

// Makes an impulse smaller if the spin it causes would have more energy than the body's motion has now.
// Spin energy: (impulse * arm)^2 / (2 * inertia), against mass * speed^2 / 2; the impulse is scaled by the square root
// of their ratio. arm_x_dir is the arm crossed with the impulse's direction. use_next: see RR_bodyInertiaAbout.
void RR_bodyLimitImpulse(Body *body, Vec3f *impulse, Vec3f *arm_x_dir, u16 use_next) {
    f32 impulse_len = RR_vec3Length(impulse);
    f32 arm_len = RR_vec3Length(arm_x_dir);
    f32 energy = body->params.mass * 0.5f * body->speed * body->speed;
    f32 spin_energy = impulse_len * 0.5f * arm_len * impulse_len * arm_len /
        RR_bodyInertiaAbout(body, arm_x_dir, use_next);

    if (energy < spin_energy) {
        RR_vec3Scale(impulse, impulse, sqrtf(energy / spin_energy));
    }
}

// The bike's contacts with the ground, once per step after it has moved: hits, landings, crashes, sparks and dust.
// 1. Finds the ground under the two wheels, the body and the two ends of the frame, or the top of the vehicle, wall or
// prop there, and how deep each is in it (depth, in metres). Gets terrain_pitch from the wheels' ground.
// 2. Off the edge of the world or back from there: only moves the bike to the ground's height, and returns.
// 3. The body and the ends, if deeper than GROUND_DEPTH_MAX, get an impulse that throws them back, friction and sparks
// or debris.
// 4. The deepest point decides: all above the ground: airborne. A wheel: each wheel rolls, slides or is in the air.
// The body or an end: the bike lies on it (on_side), which is a crash if it hasn't crashed yet. Only when it is the
// body and a wheel still rolls, or is on a vehicle, wall or prop, the bike is straightened up instead.
// 5. The wheels hit the ground like the other points; a hard landing in water is a crash. Then RR_bikeLiftOutOfGround,
// and what the wheels throw up.
void RR_bikeGroundContacts(Bike *bike) {
    Body *body = &bike->body;
    SurfaceInfo *surfaces = g_surface_props;
    f32 depth[BIKE_POINT_COUNT]; // how far each obj is into the ground
    Vec3f spray;
    Vec3f impulse;
    Vec3f ang_impulse;
    Vec3f arm_x_vel;
    Vec3f spin_vel;
    Vec3f front_pos; // the frame's front end
    Vec3f rear_pos;  // and its rear end
    Vec3f front_arm;
    Vec3f rear_arm;
    Vec3f arm;
    Vec3f normal;
    Vec3f vel;
    Vec3f pos;
    f32 hit = 0.0f;
    f32 max_hit = -1.0f;
    u16 was_off_world = bike->off_world;
    f32 front_ground_z;
    f32 rear_ground_z;
    f32 front_wheel_x;
    f32 front_wheel_z;
    f32 rear_wheel_x;
    f32 rear_wheel_z;
    f32 draw_rear_x;
    f32 draw_rear_z;
    f32 nose_x;
    f32 nose_z;
    f32 tail_x;
    f32 tail_z;
    f32 wheel_dist;
    f32 spike_prob;
    f32 max_depth;
    s32 deepest;
    s32 i;

    for (i = 0; i < BIKE_POINT_COUNT; i++) {
        bike->prev_surface[i] = bike->obj[i].surface;
    }
    bike->on_side = 0;
    // Where the wheels and the ends are now.
    RR_vec3Copy(&bike->wheel[WHEEL_FRONT].pos, &bike->wheel[WHEEL_FRONT].prev_pos);
    RR_vec3Copy(&bike->wheel[WHEEL_REAR].pos, &bike->wheel[WHEEL_REAR].prev_pos);
    RR_vec3Copy(&body->pos, &bike->wheel[WHEEL_FRONT].pos);
    front_wheel_x = bike->params.wheelbase * 0.5f;
    front_wheel_z = bike->params.cg_height;
    bike->wheel[WHEEL_FRONT].pos.x += front_wheel_x * body->axis_x.x - front_wheel_z * body->axis_z.x;
    bike->wheel[WHEEL_FRONT].pos.y += front_wheel_x * body->axis_x.y - front_wheel_z * body->axis_z.y;
    bike->wheel[WHEEL_FRONT].pos.z += front_wheel_x * body->axis_x.z - front_wheel_z * body->axis_z.z;
    RR_vec3Copy(&body->pos, &bike->wheel[WHEEL_REAR].pos);
    rear_wheel_x = bike->params.wheelbase * -0.5f - bike->rear_dx;
    rear_wheel_z = bike->rear_dz;
    bike->wheel[WHEEL_REAR].pos.x += rear_wheel_x * body->axis_x.x - rear_wheel_z * body->axis_z.x;
    bike->wheel[WHEEL_REAR].pos.y += rear_wheel_x * body->axis_x.y - rear_wheel_z * body->axis_z.y;
    bike->wheel[WHEEL_REAR].pos.z += rear_wheel_x * body->axis_x.z - rear_wheel_z * body->axis_z.z;
    RR_vec3Copy(&body->pos, &bike->draw_rear_pos);
    draw_rear_x = bike->params.wheelbase * -0.5f;
    draw_rear_z = bike->params.cg_height;
    bike->draw_rear_pos.x += draw_rear_x * body->axis_x.x - draw_rear_z * body->axis_z.x;
    bike->draw_rear_pos.y += draw_rear_x * body->axis_x.y - draw_rear_z * body->axis_z.y;
    bike->draw_rear_pos.z += draw_rear_x * body->axis_x.z - draw_rear_z * body->axis_z.z;
    nose_x = bike->params.wheelbase * 0.5f;
    nose_z = bike->params.nose_height;
    front_arm.x = nose_x * body->axis_x.x + nose_z * body->axis_z.x;
    front_arm.y = nose_x * body->axis_x.y + nose_z * body->axis_z.y;
    front_arm.z = nose_x * body->axis_x.z + nose_z * body->axis_z.z;
    tail_x = bike->params.wheelbase * -0.5f;
    tail_z = bike->params.tail_height;
    rear_arm.x = tail_x * body->axis_x.x + tail_z * body->axis_z.x;
    rear_arm.y = tail_x * body->axis_x.y + tail_z * body->axis_z.y;
    rear_arm.z = tail_x * body->axis_x.z + tail_z * body->axis_z.z;

    // The front wheel.
    bike->obj[BIKE_POINT_FRONT_WHEEL].x = bike->wheel[WHEEL_FRONT].pos.x * POS_TO_OBJ;
    bike->obj[BIKE_POINT_FRONT_WHEEL].y = bike->wheel[WHEEL_FRONT].pos.y * POS_TO_OBJ;
    bike->obj[BIKE_POINT_FRONT_WHEEL].z = (body->pos.z + body->params.max_radius) * POS_TO_OBJ;
    if (!bike->off_world && RR_objUpdateGround(&bike->obj[BIKE_POINT_FRONT_WHEEL])) {
        front_ground_z = bike->obj[BIKE_POINT_FRONT_WHEEL].z * OBJ_TO_POS;
        front_ground_z -= RR_clampF(bike->water_depth, 0.0f, MAX_WATER_DEPTH);
        RR_vec3Copy(&bike->obj[BIKE_POINT_FRONT_WHEEL].normal, &bike->wheel[WHEEL_FRONT].normal_axis);
        depth[BIKE_POINT_FRONT_WHEEL] = front_ground_z -
            (bike->wheel[WHEEL_FRONT].pos.z - bike->wheel[WHEEL_FRONT].hit_radius);
        RR_objCopy(&bike->obj[BIKE_POINT_FRONT_WHEEL], &bike->obj[BIKE_POINT_FRONT_END]);
        RR_objCopy(&bike->obj[BIKE_POINT_FRONT_WHEEL], &bike->obj[BIKE_POINT_BODY]);
    } else {
        bike->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        depth[BIKE_POINT_FRONT_WHEEL] = 0.0f;
        front_ground_z = bike->wheel[WHEEL_FRONT].pos.z - bike->wheel[WHEEL_FRONT].hit_radius;
        RR_objReset(&bike->obj[BIKE_POINT_FRONT_END]);
        RR_objReset(&bike->obj[BIKE_POINT_BODY]);
    }
    if (bike->vehicle_under[BIKE_POINT_FRONT_WHEEL] != NULL) {
        front_ground_z = bike->vehicle_under[BIKE_POINT_FRONT_WHEEL]->body.pos.z +
            bike->vehicle_under[BIKE_POINT_FRONT_WHEEL]->height;
        bike->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        depth[BIKE_POINT_FRONT_WHEEL] = front_ground_z -
            (bike->wheel[WHEEL_FRONT].pos.z - bike->wheel[WHEEL_FRONT].hit_radius);
    } else if (bike->on_top[BIKE_POINT_FRONT_WHEEL]) {
        front_ground_z = bike->front_wheel_top;
        bike->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        depth[BIKE_POINT_FRONT_WHEEL] = front_ground_z -
            (bike->wheel[WHEEL_FRONT].pos.z - bike->wheel[WHEEL_FRONT].hit_radius);
    }

    // The front end.
    bike->obj[BIKE_POINT_FRONT_END].normal.x = 0.0f;
    bike->obj[BIKE_POINT_FRONT_END].normal.y = 0.0f;
    bike->obj[BIKE_POINT_FRONT_END].normal.z = 1.0f;
    RR_vec3Add(&body->pos, &front_arm, &front_pos);
    if (RR_vec3Dot(&bike->wheel[WHEEL_FRONT].normal_axis, &front_arm) < bike->front_reach * 0.25f) {
        bike->obj[BIKE_POINT_FRONT_END].x = front_pos.x * POS_TO_OBJ;
        bike->obj[BIKE_POINT_FRONT_END].y = front_pos.y * POS_TO_OBJ;
        bike->obj[BIKE_POINT_FRONT_END].z = (body->pos.z + body->params.max_radius) * POS_TO_OBJ;
        if (!bike->off_world && RR_objUpdateGround(&bike->obj[BIKE_POINT_FRONT_END])) {
            depth[BIKE_POINT_FRONT_END] = bike->obj[BIKE_POINT_FRONT_END].z * OBJ_TO_POS -
                (front_pos.z - bike->params.nose_radius);
            depth[BIKE_POINT_FRONT_END] -= RR_clampF(bike->water_depth, 0.0f, MAX_WATER_DEPTH);
            RR_objCopy(&bike->obj[BIKE_POINT_FRONT_END], &bike->obj[BIKE_POINT_BODY]);
        } else {
            depth[BIKE_POINT_FRONT_END] = 0.0f;
            RR_objReset(&bike->obj[BIKE_POINT_BODY]);
        }
        if (bike->vehicle_under[BIKE_POINT_FRONT_END] != NULL) {
            // ORIGINAL BUG: without the vehicle's height, which every other point (and RR_bikeFindGround) adds. The
            // front end of a bike that lies on a vehicle counts as far above it, so it doesn't bounce off it or rest
            // on it here. Meant was body.pos.z + height.
            depth[BIKE_POINT_FRONT_END] = bike->vehicle_under[BIKE_POINT_FRONT_END]->body.pos.z;
            depth[BIKE_POINT_FRONT_END] -= front_pos.z - bike->params.nose_radius;
        } else if (bike->on_top[BIKE_POINT_FRONT_END]) {
            depth[BIKE_POINT_FRONT_END] = bike->front_top;
            depth[BIKE_POINT_FRONT_END] -= front_pos.z - bike->params.nose_radius;
        }
    } else {
        depth[BIKE_POINT_FRONT_END] = GROUND_DEPTH_NONE;
        RR_objInit(&bike->obj[BIKE_POINT_FRONT_END]);
    }

    // The body.
    bike->obj[BIKE_POINT_BODY].x = body->pos.x * POS_TO_OBJ;
    bike->obj[BIKE_POINT_BODY].y = body->pos.y * POS_TO_OBJ;
    bike->obj[BIKE_POINT_BODY].z = (body->pos.z + body->params.max_radius) * POS_TO_OBJ;
    if (RR_objUpdateGround(&bike->obj[BIKE_POINT_BODY])) {
        depth[BIKE_POINT_BODY] = bike->obj[BIKE_POINT_BODY].z * OBJ_TO_POS - (body->pos.z - body->params.radius);
        depth[BIKE_POINT_BODY] -= RR_clampF(bike->water_depth, 0.0f, MAX_WATER_DEPTH);
        if (bike->off_world) {
            front_ground_z = bike->obj[BIKE_POINT_BODY].z * OBJ_TO_POS;
            depth[BIKE_POINT_FRONT_WHEEL] = front_ground_z -
                (bike->wheel[WHEEL_FRONT].pos.z - bike->wheel[WHEEL_FRONT].hit_radius);
        }
        bike->off_world = 0;
        RR_objCopy(&bike->obj[BIKE_POINT_BODY], &bike->obj[BIKE_POINT_REAR_END]);
        RR_objCopy(&bike->obj[BIKE_POINT_BODY], &bike->obj[BIKE_POINT_REAR_WHEEL]);
    } else {
        bike->off_world = 1;
        front_ground_z = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        depth[BIKE_POINT_FRONT_WHEEL] = 0.0f - (bike->wheel[WHEEL_FRONT].pos.z - bike->wheel[WHEEL_FRONT].hit_radius);
        depth[BIKE_POINT_FRONT_END] = 0.0f - (front_pos.z - bike->params.nose_radius);
        depth[BIKE_POINT_BODY] = 0.0f - (body->pos.z - body->params.radius);
        RR_objReset(&bike->obj[BIKE_POINT_REAR_END]);
        RR_objReset(&bike->obj[BIKE_POINT_REAR_WHEEL]);
    }
    if (bike->vehicle_under[BIKE_POINT_BODY] != NULL) {
        depth[BIKE_POINT_BODY] = bike->vehicle_under[BIKE_POINT_BODY]->body.pos.z +
            bike->vehicle_under[BIKE_POINT_BODY]->height;
        depth[BIKE_POINT_BODY] -= body->pos.z - body->params.radius;
    } else if (bike->on_top[BIKE_POINT_BODY]) {
        depth[BIKE_POINT_BODY] = bike->body_top;
        depth[BIKE_POINT_BODY] -= body->pos.z - body->params.radius;
    }

    // The rear end.
    bike->obj[BIKE_POINT_REAR_END].normal.x = 0.0f;
    bike->obj[BIKE_POINT_REAR_END].normal.y = 0.0f;
    bike->obj[BIKE_POINT_REAR_END].normal.z = 1.0f;
    RR_vec3Add(&body->pos, &rear_arm, &rear_pos);
    if (RR_vec3Dot(&bike->normal_axis, &rear_arm) < bike->rear_reach * 0.25f) {
        bike->obj[BIKE_POINT_REAR_END].x = rear_pos.x * POS_TO_OBJ;
        bike->obj[BIKE_POINT_REAR_END].y = rear_pos.y * POS_TO_OBJ;
        bike->obj[BIKE_POINT_REAR_END].z = (body->pos.z + body->params.max_radius) * POS_TO_OBJ;
        if (bike->off_world) {
            depth[BIKE_POINT_REAR_END] = 0.0f - (rear_pos.z - bike->params.tail_radius);
        } else if (RR_objUpdateGround(&bike->obj[BIKE_POINT_REAR_END])) {
            depth[BIKE_POINT_REAR_END] = bike->obj[BIKE_POINT_REAR_END].z * OBJ_TO_POS -
                (rear_pos.z - bike->params.tail_radius);
            depth[BIKE_POINT_REAR_END] -= RR_clampF(bike->water_depth, 0.0f, MAX_WATER_DEPTH);
        } else {
            depth[BIKE_POINT_REAR_END] = 0.0f;
        }
        RR_objCopy(&bike->obj[BIKE_POINT_REAR_END], &bike->obj[BIKE_POINT_REAR_WHEEL]);
        if (bike->vehicle_under[BIKE_POINT_REAR_END] != NULL) {
            depth[BIKE_POINT_REAR_END] = bike->vehicle_under[BIKE_POINT_REAR_END]->body.pos.z +
                bike->vehicle_under[BIKE_POINT_REAR_END]->height;
            depth[BIKE_POINT_REAR_END] -= rear_pos.z - bike->params.tail_radius;
        } else if (bike->on_top[BIKE_POINT_REAR_END]) {
            depth[BIKE_POINT_REAR_END] = bike->rear_top;
            depth[BIKE_POINT_REAR_END] -= rear_pos.z - bike->params.tail_radius;
        }
    } else {
        depth[BIKE_POINT_REAR_END] = GROUND_DEPTH_NONE;
        RR_objInit(&bike->obj[BIKE_POINT_REAR_END]);
    }

    // The rear wheel.
    bike->obj[BIKE_POINT_REAR_WHEEL].x = bike->wheel[WHEEL_REAR].pos.x * POS_TO_OBJ;
    bike->obj[BIKE_POINT_REAR_WHEEL].y = bike->wheel[WHEEL_REAR].pos.y * POS_TO_OBJ;
    bike->obj[BIKE_POINT_REAR_WHEEL].z = (body->pos.z + body->params.max_radius) * POS_TO_OBJ;
    if (bike->off_world) {
        rear_ground_z = 0.0f;
        depth[BIKE_POINT_REAR_WHEEL] = 0.0f - (bike->wheel[WHEEL_REAR].pos.z - bike->wheel[WHEEL_REAR].hit_radius);
        bike->rear_ground_z = rear_ground_z;
        bike->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        bike->obj[BIKE_POINT_REAR_WHEEL].normal.x = 0.0f;
        bike->obj[BIKE_POINT_REAR_WHEEL].normal.y = 0.0f;
        bike->obj[BIKE_POINT_REAR_WHEEL].normal.z = 1.0f;
    } else if (RR_objUpdateGround(&bike->obj[BIKE_POINT_REAR_WHEEL])) {
        rear_ground_z = bike->obj[BIKE_POINT_REAR_WHEEL].z * OBJ_TO_POS;
        rear_ground_z -= RR_clampF(bike->water_depth, 0.0f, MAX_WATER_DEPTH);
        bike->rear_ground_z = rear_ground_z;
        RR_vec3Copy(&bike->obj[BIKE_POINT_REAR_WHEEL].normal, &bike->wheel[WHEEL_REAR].normal_axis);
        depth[BIKE_POINT_REAR_WHEEL] = rear_ground_z -
            (bike->wheel[WHEEL_REAR].pos.z - bike->wheel[WHEEL_REAR].hit_radius);
    } else {
        rear_ground_z = bike->wheel[WHEEL_REAR].pos.z - bike->wheel[WHEEL_REAR].hit_radius;
        bike->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        depth[BIKE_POINT_REAR_WHEEL] = 0.0f;
        bike->rear_ground_z = rear_ground_z;
    }
    if (bike->vehicle_under[BIKE_POINT_REAR_WHEEL] != NULL) {
        rear_ground_z = bike->vehicle_under[BIKE_POINT_REAR_WHEEL]->body.pos.z +
            bike->vehicle_under[BIKE_POINT_REAR_WHEEL]->height;
        bike->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        depth[BIKE_POINT_REAR_WHEEL] = rear_ground_z -
            (bike->wheel[WHEEL_REAR].pos.z - bike->wheel[WHEEL_REAR].hit_radius);
    } else if (bike->on_top[BIKE_POINT_REAR_WHEEL]) {
        rear_ground_z = bike->rear_wheel_top;
        bike->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        depth[BIKE_POINT_REAR_WHEEL] = rear_ground_z -
            (bike->wheel[WHEEL_REAR].pos.z - bike->wheel[WHEEL_REAR].hit_radius);
    }

    for (i = 0; i < BIKE_POINT_COUNT; i++) {
        if (10.0f < depth[i] && depth[BIKE_POINT_BODY] < 8.0f) {
            depth[i] = 0.0f;
        }
        if (bike->hop_step && depth[i] < 0.0f) {
            depth[i] = 0.0f;
        }
    }
    // The ground's pitch.
    wheel_dist = sqrtf((bike->wheel[WHEEL_FRONT].pos.x - bike->wheel[WHEEL_REAR].pos.x) *
                           (bike->wheel[WHEEL_FRONT].pos.x - bike->wheel[WHEEL_REAR].pos.x) +
                       (bike->wheel[WHEEL_FRONT].pos.y - bike->wheel[WHEEL_REAR].pos.y) *
                           (bike->wheel[WHEEL_FRONT].pos.y - bike->wheel[WHEEL_REAR].pos.y));
    bike->terrain_pitch = -RR_angleWrap(RR_atan2Fast(front_ground_z - rear_ground_z, wheel_dist));

    // Just went off the ground's edge, or came back: move there and stop.
    if (bike->off_world != was_off_world) {
        depth[BIKE_POINT_BODY] = (depth[BIKE_POINT_FRONT_WHEEL] + depth[BIKE_POINT_REAR_WHEEL]) * 0.5f;
        body->pos.z += depth[BIKE_POINT_BODY];
        bike->wheel[WHEEL_FRONT].pos.z += depth[BIKE_POINT_BODY];
        bike->wheel[WHEEL_REAR].pos.z += depth[BIKE_POINT_BODY];
        if (bike->wheel[WHEEL_FRONT].state != WHEEL_STATE_AIR && bike->wheel[WHEEL_REAR].state != WHEEL_STATE_AIR) {
            if (bike->state == BIKE_STATE_RIDING && bike->wheel[WHEEL_FRONT].sliding_fract == 0.0f &&
                bike->wheel[WHEEL_REAR].sliding_fract == 0.0f) {
                RR_bikeAlignToTravel(bike);
            } else {
                RR_bikePitchToGround(bike);
            }
        } else if (0.0f < bike->wheelie_timer ||
                   (bike->state == BIKE_STATE_WHEELIE && bike->body.euler.y < -bike->params.wheelie_angle)) {
            RR_bikeWheelieAlign(bike);
        }
        RR_eulerToQuat(&body->euler, &body->quat);
        RR_quatToAxes(&body->quat, &body->axis_x, &body->axis_y, &body->axis_z);
        return;
    }

    // The body hits the ground.
    if (0.05f < depth[BIKE_POINT_BODY]) {
        RR_vec3Copy(&bike->obj[BIKE_POINT_BODY].normal, &normal);
        arm.x = bike->obj[BIKE_POINT_BODY].x * OBJ_TO_POS - body->pos.x;
        arm.y = bike->obj[BIKE_POINT_BODY].y * OBJ_TO_POS - body->pos.y;
        arm.z = bike->obj[BIKE_POINT_BODY].z * OBJ_TO_POS - body->pos.z;
        hit = RR_bodyContactImpulse(body, &normal, &arm, surfaces[bike->obj[BIKE_POINT_BODY].surface].bounce * 1.05f,
                                    0);
        if (hit < 0.0f) {
            hit = 0.0f;
        }
        max_hit = (hit < max_hit) ? max_hit : hit;
    }
    if (GROUND_DEPTH_MAX < depth[BIKE_POINT_BODY]) {
        RR_vec3Scale(&normal, &impulse, hit);
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&arm, &impulse, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, 0.4f);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
        RR_vec3Copy(&body->vel, &vel);
        RR_vec3Cross(&body->ang_vel, &arm, &spin_vel);
        RR_vec3Add(&vel, &spin_vel, &vel);
        RR_vec3Reject(&vel, &normal, &vel);
        RR_vec3Normalize(&vel);
        spike_prob = 0.8f;
        // ORIGINAL BUG (likely): this friction isn't multiplied by hit, the impulse of the contact, as friction is by
        // the load everywhere else. It stays below 20 kg m/s even with the spike, next to nothing for a bike of 100 kg
        // and more: a hit hardly slows it down. Probably meant was friction * hit. The same for the other four points
        // below.
        RR_vec3Scale(&vel, &impulse,
                     -g_physics.slide_friction[body->params.friction_kind] *
                         surfaces[bike->obj[BIKE_POINT_BODY].surface].friction[FRICTION_SLIDE]);
        if (bike->obj[BIKE_POINT_BODY].surface != bike->prev_surface[BIKE_POINT_BODY] && RR_rand01() < spike_prob) {
            RR_vec3Cross(&arm, &vel, &arm_x_vel);
            if (body->speed < 10.0f) {
                spike_prob = body->speed * 0.1f * spike_prob;
            }
            RR_vec3Scale(&impulse, &impulse, spike_prob * 10.0f);
            RR_bodyLimitImpulse(body, &impulse, &arm_x_vel, 0);
        }
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&arm, &impulse, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, 0.4f);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
        if (RR_instNearView(bike->inst)) {
            RR_vec3Copy(&body->pos, &pos);
            pos.z -= body->params.radius;
            if (1.0f <= surfaces[bike->obj[BIKE_POINT_BODY].surface].bounce) {
                RR_hitSparksAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_BODY].normal, bike->racer->is_cpu);
            } else {
                RR_hitDebrisAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_BODY].normal,
                                bike->obj[BIKE_POINT_BODY].surface, bike->racer->is_cpu);
            }
        }
    }
    // The front end hits the ground.
    if (0.05f < depth[BIKE_POINT_FRONT_END]) {
        RR_vec3Copy(&bike->obj[BIKE_POINT_FRONT_END].normal, &normal);
        arm.x = bike->obj[BIKE_POINT_FRONT_END].x * OBJ_TO_POS - body->pos.x;
        arm.y = bike->obj[BIKE_POINT_FRONT_END].y * OBJ_TO_POS - body->pos.y;
        arm.z = bike->obj[BIKE_POINT_FRONT_END].z * OBJ_TO_POS - body->pos.z;
        hit = RR_bodyContactImpulse(body, &normal, &arm,
                                    surfaces[bike->obj[BIKE_POINT_FRONT_END].surface].bounce * 1.05f, 0);
        max_hit = (hit < max_hit) ? max_hit : hit;
    }
    if (GROUND_DEPTH_MAX < depth[BIKE_POINT_FRONT_END]) {
        RR_vec3Scale(&normal, &impulse, hit);
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&arm, &impulse, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, 0.4f);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
        RR_vec3Copy(&body->vel, &vel);
        RR_vec3Cross(&body->ang_vel, &arm, &spin_vel);
        RR_vec3Add(&vel, &spin_vel, &vel);
        RR_vec3Reject(&vel, &normal, &vel);
        RR_vec3Normalize(&vel);
        spike_prob = 0.8f;
        RR_vec3Scale(&vel, &impulse,
                     -g_physics.slide_friction[body->params.friction_kind] *
                         surfaces[bike->obj[BIKE_POINT_FRONT_END].surface].friction[FRICTION_SLIDE]);
        if (bike->obj[BIKE_POINT_FRONT_END].surface != bike->prev_surface[BIKE_POINT_FRONT_END] &&
            RR_rand01() < spike_prob) {
            RR_vec3Cross(&arm, &vel, &arm_x_vel);
            if (body->speed < 10.0f) {
                spike_prob = body->speed * 0.1f * spike_prob;
            }
            RR_vec3Scale(&impulse, &impulse, spike_prob * 10.0f);
            RR_bodyLimitImpulse(body, &impulse, &arm_x_vel, 0);
        }
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&arm, &impulse, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, 0.4f);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
        if (RR_instNearView(bike->inst)) {
            RR_vec3Add(&arm, &body->pos, &pos);
            if (1.0f <= surfaces[bike->obj[BIKE_POINT_FRONT_END].surface].bounce) {
                RR_hitSparksAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_FRONT_END].normal, bike->racer->is_cpu);
            } else {
                RR_hitDebrisAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_FRONT_END].normal,
                                bike->obj[BIKE_POINT_FRONT_END].surface, bike->racer->is_cpu);
            }
        }
    }
    // The rear end hits the ground.
    if (0.05f < depth[BIKE_POINT_REAR_END]) {
        RR_vec3Copy(&bike->obj[BIKE_POINT_REAR_END].normal, &normal);
        arm.x = bike->obj[BIKE_POINT_REAR_END].x * OBJ_TO_POS - body->pos.x;
        arm.y = bike->obj[BIKE_POINT_REAR_END].y * OBJ_TO_POS - body->pos.y;
        arm.z = bike->obj[BIKE_POINT_REAR_END].z * OBJ_TO_POS - body->pos.z;
        hit = RR_bodyContactImpulse(body, &normal, &arm,
                                    surfaces[bike->obj[BIKE_POINT_REAR_END].surface].bounce * 1.05f, 0);
        max_hit = (hit < max_hit) ? max_hit : hit;
    }
    if (GROUND_DEPTH_MAX < depth[BIKE_POINT_REAR_END]) {
        RR_vec3Scale(&normal, &impulse, hit);
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&arm, &impulse, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, 0.4f);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
        RR_vec3Copy(&body->vel, &vel);
        RR_vec3Cross(&body->ang_vel, &arm, &spin_vel);
        RR_vec3Add(&vel, &spin_vel, &vel);
        RR_vec3Reject(&vel, &normal, &vel);
        RR_vec3Normalize(&vel);
        spike_prob = 0.8f;
        RR_vec3Scale(&vel, &impulse,
                     -g_physics.slide_friction[body->params.friction_kind] *
                         surfaces[bike->obj[BIKE_POINT_REAR_END].surface].friction[FRICTION_SLIDE]);
        if (bike->obj[BIKE_POINT_REAR_END].surface != bike->prev_surface[BIKE_POINT_REAR_END] &&
            RR_rand01() < spike_prob) {
            RR_vec3Cross(&arm, &vel, &arm_x_vel);
            if (body->speed < 10.0f) {
                spike_prob = body->speed * 0.1f * spike_prob;
            }
            RR_vec3Scale(&impulse, &impulse, spike_prob * 10.0f);
            RR_bodyLimitImpulse(body, &impulse, &arm_x_vel, 0);
        }
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&arm, &impulse, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, 0.4f);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
        if (RR_instNearView(bike->inst)) {
            RR_vec3Add(&arm, &body->pos, &pos);
            if (1.0f <= surfaces[bike->obj[BIKE_POINT_REAR_END].surface].bounce) {
                RR_hitSparksAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_REAR_END].normal, bike->racer->is_cpu);
            } else {
                RR_hitDebrisAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_REAR_END].normal,
                                bike->obj[BIKE_POINT_REAR_END].surface, bike->racer->is_cpu);
            }
        }
    }

    // Which part is deepest?
    deepest = BIKE_POINT_FRONT_WHEEL;
    max_depth = depth[BIKE_POINT_FRONT_WHEEL];
    for (i = 1; i < BIKE_POINT_COUNT; i++) {
        if (max_depth < depth[i]) {
            deepest = i;
            max_depth = depth[i];
        }
    }
    if (25.0f < max_hit) {
        RR_sfxBikeHitGround(bike, max_hit);
    }
    if (deepest != BIKE_POINT_FRONT_WHEEL && deepest != BIKE_POINT_REAR_WHEEL) {
        if (max_depth < GROUND_DEPTH_AIR) {
            // Everything is above the ground.
            bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_AIR;
            bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_AIR;
            bike->front_sus_travel = GROUND_DEPTH_AIR;
            bike->rear_sus_travel = GROUND_DEPTH_AIR;
            bike->new_state = BIKE_STATE_AIRBORNE;
            return;
        }
        // The body is deepest, but the bike stands on a wheel: straightens it up.
        if (deepest == BIKE_POINT_BODY &&
            (bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_ROLLING ||
             bike->wheel[WHEEL_REAR].state == WHEEL_STATE_ROLLING ||
             bike->vehicle_under[BIKE_POINT_FRONT_WHEEL] != NULL ||
             bike->vehicle_under[BIKE_POINT_REAR_WHEEL] != NULL || bike->on_top[BIKE_POINT_FRONT_WHEEL] ||
             bike->on_top[BIKE_POINT_REAR_WHEEL])) {
            body->ang_impulse.x -= body->axis_x.x * body->params.inertia.x * body->euler.x;
            body->ang_impulse.y -= body->axis_x.y * body->params.inertia.x * body->euler.x;
            body->ang_impulse.z -= body->axis_x.z * body->params.inertia.x * body->euler.x;
            RR_vec3Copy(&body->pos, &pos);
            pos.z -= body->params.radius;
            if (RR_instNearView(bike->inst) && (g_frame_count + bike->racer->id) % (g_split_screen + 1) == 0) {
                if (1.0f <= surfaces[bike->obj[BIKE_POINT_BODY].surface].bounce) {
                    RR_scrapeSparksAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_BODY].normal, bike->racer->is_cpu);
                } else {
                    RR_slideDebrisAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_BODY].normal,
                                      bike->obj[BIKE_POINT_BODY].surface, bike->racer->is_cpu);
                }
            }
            RR_sfxScrape(bike);
        } else {
            // It lies on its body or on one end: a crash, if it hasn't crashed yet.
            bike->on_side = 1;
            bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_AIR;
            bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_AIR;
            // Inferred: max_depth isn't read again, so egcs drops this, but it separates the two uses of 4 below
            // (BIKE_POINT_REAR_END and WHEEL_STATE_AIR).
            if (bike->tumbling) {
                max_depth = 0.0f;
            }
            if (!bike->tumbling) {
                RR_racerCrashCount(bike->racer);
                RR_bikeCrash(bike);
            }
            if (deepest == BIKE_POINT_BODY) {
                if (bike->tumbling == 1) {
                    bike->new_state = BIKE_STATE_DOWN_BODY;
                }
                RR_vec3Copy(&bike->obj[BIKE_POINT_BODY].normal, &normal);
                RR_vec3Scale(&normal, &arm, -bike->body.params.radius);
                if (RR_instNearView(bike->inst) && (g_frame_count + bike->racer->id) % (g_split_screen + 1) == 0) {
                    // ORIGINAL BUG: works out pos, then passes arm, the offset from the body. The sparks and the
                    // debris of a bike that slides on its body fly up near the world's origin, not at the bike. Meant
                    // was pos, as for the two ends.
                    RR_vec3Add(&body->pos, &arm, &pos);
                    if (1.0f <= surfaces[bike->obj[BIKE_POINT_BODY].surface].bounce) {
                        RR_scrapeSparksAdd(&arm, &body->vel, &normal, bike->racer->is_cpu);
                    } else {
                        RR_slideDebrisAdd(&arm, &body->vel, &normal, bike->obj[BIKE_POINT_BODY].surface,
                                          bike->racer->is_cpu);
                    }
                }
            } else if (deepest == BIKE_POINT_REAR_END) {
                if (bike->tumbling == 1) {
                    bike->new_state = BIKE_STATE_DOWN_REAR;
                }
                depth[BIKE_POINT_BODY] = depth[BIKE_POINT_REAR_END];
                RR_vec3Copy(&bike->obj[BIKE_POINT_REAR_END].normal, &normal);
                RR_vec3Copy(&rear_arm, &arm); // UNUSED: arm is set again before it is read
                if (RR_instNearView(bike->inst) && (g_frame_count + bike->racer->id) % (g_split_screen + 1) == 0) {
                    RR_vec3Add(&rear_arm, &body->pos, &pos);
                    if (1.0f <= surfaces[bike->obj[BIKE_POINT_REAR_END].surface].bounce) {
                        RR_scrapeSparksAdd(&pos, &body->vel, &normal, bike->racer->is_cpu);
                    } else {
                        RR_slideDebrisAdd(&pos, &body->vel, &normal, bike->obj[BIKE_POINT_REAR_END].surface,
                                          bike->racer->is_cpu);
                    }
                }
            } else if (deepest == BIKE_POINT_FRONT_END) {
                if (bike->tumbling == 1) {
                    bike->new_state = BIKE_STATE_DOWN_FRONT;
                }
                depth[BIKE_POINT_BODY] = depth[BIKE_POINT_FRONT_END];
                RR_vec3Copy(&bike->obj[BIKE_POINT_FRONT_END].normal, &normal);
                RR_vec3Copy(&front_arm, &arm); // UNUSED: the same
                if (RR_instNearView(bike->inst) && (g_frame_count + bike->racer->id) % (g_split_screen + 1) == 0) {
                    RR_vec3Add(&front_arm, &body->pos, &pos);
                    if (1.0f <= surfaces[bike->obj[BIKE_POINT_FRONT_END].surface].bounce) {
                        RR_scrapeSparksAdd(&pos, &body->vel, &normal, bike->racer->is_cpu);
                    } else {
                        RR_slideDebrisAdd(&pos, &body->vel, &normal, bike->obj[BIKE_POINT_FRONT_END].surface,
                                          bike->racer->is_cpu);
                    }
                }
            }
        }
    } else {
        // A wheel is deepest: which of the two are on the ground?
        if (depth[BIKE_POINT_FRONT_WHEEL] < GROUND_DEPTH_AIR) {
            bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_AIR;
            depth[BIKE_POINT_FRONT_WHEEL] = 0.0f;
        } else if (0.0f < depth[BIKE_POINT_FRONT_WHEEL] || deepest == BIKE_POINT_FRONT_WHEEL) {
            if (bike->wheel[WHEEL_FRONT].new_state == WHEEL_STATE_AIR) {
                if (bike->wheel[WHEEL_FRONT].max_sin_slip_angle < fabsf(bike->sin_slip_angle) ||
                    bike->wheel[WHEEL_FRONT].jammed) {
                    RR_bikeWheelStartSlide(&bike->wheel[WHEEL_FRONT]);
                } else {
                    bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_ROLLING;
                }
                if (bike->obj[BIKE_POINT_FRONT_WHEEL].surface == SURFACE_WATER) {
                    RR_vec3Copy(&bike->wheel[WHEEL_FRONT].pos, &pos);
                    RR_hitDebrisAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_FRONT_WHEEL].normal,
                                    bike->obj[BIKE_POINT_FRONT_WHEEL].surface, bike->racer->is_cpu);
                }
            }
        } else if (0.0f < bike->wheelie_timer) {
            bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_AIR;
            depth[BIKE_POINT_FRONT_WHEEL] = 0.0f;
        }
        if (depth[BIKE_POINT_REAR_WHEEL] < GROUND_DEPTH_AIR) {
            bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_AIR;
            depth[BIKE_POINT_REAR_WHEEL] = 0.0f;
        } else if (0.0f < depth[BIKE_POINT_REAR_WHEEL] || deepest == BIKE_POINT_REAR_WHEEL) {
            if (bike->wheel[WHEEL_REAR].new_state == WHEEL_STATE_AIR) {
                if (bike->wheel[WHEEL_REAR].max_sin_slip_angle < fabsf(bike->sin_slip_angle) ||
                    bike->wheel[WHEEL_REAR].jammed) {
                    RR_bikeWheelStartSlide(&bike->wheel[WHEEL_REAR]);
                } else {
                    bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_ROLLING;
                }
                if (bike->obj[BIKE_POINT_REAR_WHEEL].surface == SURFACE_WATER) {
                    RR_vec3Copy(&bike->wheel[WHEEL_REAR].pos, &pos);
                    RR_hitDebrisAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_REAR_WHEEL].normal,
                                    bike->obj[BIKE_POINT_REAR_WHEEL].surface, bike->racer->is_cpu);
                }
            }
        }
    }

    // The front wheel hits the ground.
    if (GROUND_DEPTH_MAX < depth[BIKE_POINT_FRONT_WHEEL]) {
        RR_vec3Copy(&bike->wheel[WHEEL_FRONT].arm, &arm);
        RR_vec3Copy(&bike->wheel[WHEEL_FRONT].normal_axis, &normal);
        hit = RR_bodyContactImpulse(body, &normal, &arm,
                                    surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].bounce * 0.85f, 0);
        if (bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_AIR) {
            max_hit = RR_maxF(max_hit, hit);
        }
        RR_vec3Scale(&normal, &impulse, hit);
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&arm, &impulse, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, 0.3f);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
        RR_vec3Copy(&body->vel, &vel);
        RR_vec3Cross(&body->ang_vel, &arm, &spin_vel);
        RR_vec3Add(&vel, &spin_vel, &vel);
        spike_prob = fabsf(RR_vec3Dot(&bike->side_axis, &vel));
        if (0.0f < spike_prob) {
            spike_prob /= RR_vec3Length(&vel);
        }
        RR_vec3Reject(&vel, &normal, &vel);
        RR_vec3Reject(&vel, &bike->forward_axis, &vel);
        RR_vec3Normalize(&vel);
        RR_vec3Scale(&vel, &impulse,
                     -bike->wheel[WHEEL_FRONT].slide_friction *
                         surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE]);
        if (bike->obj[BIKE_POINT_FRONT_WHEEL].surface != bike->prev_surface[BIKE_POINT_FRONT_WHEEL] &&
            RR_rand01() < spike_prob) {
            RR_vec3Cross(&arm, &vel, &arm_x_vel);
            if (body->speed < 10.0f) {
                spike_prob *= body->speed * 0.1f;
            }
            RR_vec3Scale(&impulse, &impulse, spike_prob * 10.0f);
            RR_bodyLimitImpulse(body, &impulse, &arm_x_vel, 0);
        }
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&arm, &impulse, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, 0.3f);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
        if (RR_instNearView(bike->inst)) {
            RR_vec3Add(&body->pos, &arm, &pos);
            if (1.0f <= surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].bounce &&
                bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_AIR) {
                RR_tireSmokeAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_FRONT_WHEEL].normal, bike->racer->is_cpu);
            }
        }
        if (body->params.mass * 10.0f < hit && bike->obj[BIKE_POINT_FRONT_WHEEL].surface == SURFACE_WATER &&
            !bike->tumbling) {
            RR_racerCrashCount(bike->racer);
            RR_bikeCrash(bike);
            bike->water_depth = 1.25f;
        }
    }
    // The rear wheel hits the ground.
    if (GROUND_DEPTH_MAX < depth[BIKE_POINT_REAR_WHEEL]) {
        RR_vec3Copy(&bike->wheel[WHEEL_REAR].arm, &arm);
        RR_vec3Copy(&bike->wheel[WHEEL_REAR].normal_axis, &normal);
        hit = RR_bodyContactImpulse(body, &normal, &arm,
                                    surfaces[bike->obj[BIKE_POINT_REAR_WHEEL].surface].bounce * 0.85f, 0);
        if (bike->wheel[WHEEL_REAR].state == WHEEL_STATE_AIR) {
            max_hit = RR_maxF(max_hit, hit);
        }
        RR_vec3Scale(&normal, &impulse, hit);
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&arm, &impulse, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, 0.3f);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
        RR_vec3Copy(&body->vel, &vel);
        RR_vec3Cross(&body->ang_vel, &arm, &spin_vel);
        RR_vec3Add(&vel, &spin_vel, &vel);
        spike_prob = fabsf(RR_vec3Dot(&bike->side_axis, &vel));
        if (0.0f < spike_prob) {
            spike_prob /= RR_vec3Length(&vel);
        }
        RR_vec3Reject(&vel, &normal, &vel);
        RR_vec3Reject(&vel, &bike->forward_axis, &vel);
        RR_vec3Normalize(&vel);
        RR_vec3Scale(&vel, &impulse,
                     -bike->wheel[WHEEL_REAR].slide_friction *
                         surfaces[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE]);
        if (bike->obj[BIKE_POINT_REAR_WHEEL].surface != bike->prev_surface[BIKE_POINT_REAR_WHEEL] &&
            RR_rand01() < spike_prob) {
            RR_vec3Cross(&arm, &vel, &arm_x_vel);
            if (body->speed < 10.0f) {
                spike_prob *= body->speed * 0.1f;
            }
            RR_vec3Scale(&impulse, &impulse, spike_prob * 10.0f);
            RR_bodyLimitImpulse(body, &impulse, &arm_x_vel, 0);
        }
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&arm, &impulse, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, 0.3f);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
        if (RR_instNearView(bike->inst)) {
            RR_vec3Add(&body->pos, &arm, &pos);
            if (1.0f <= surfaces[bike->obj[BIKE_POINT_REAR_WHEEL].surface].bounce &&
                bike->wheel[WHEEL_REAR].state == WHEEL_STATE_AIR) {
                RR_tireSmokeAdd(&pos, &body->vel, &bike->obj[BIKE_POINT_REAR_WHEEL].normal, bike->racer->is_cpu);
            }
        }
        if (body->params.mass * 10.0f < hit && bike->obj[BIKE_POINT_REAR_WHEEL].surface == SURFACE_WATER &&
            !bike->tumbling) {
            RR_racerCrashCount(bike->racer);
            RR_bikeCrash(bike);
            bike->water_depth = 1.25f;
        }
    }
    if (150.0f < max_hit) {
        RR_sfxWheelsLand(bike, max_hit);
    }
    RR_bikeLiftOutOfGround(bike, depth[BIKE_POINT_FRONT_WHEEL], depth[BIKE_POINT_REAR_WHEEL], depth[BIKE_POINT_BODY]);
    RR_eulerToQuat(&body->euler, &body->quat);
    RR_quatToAxes(&body->quat, &body->axis_x, &body->axis_y, &body->axis_z);
    // What the wheels throw up. With a split screen the racers take turns, frame by frame.
    if (RR_instNearView(bike->inst) && (g_frame_count + bike->racer->id) % (g_split_screen + 1) == 0) {
        if (bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_SLIDING) {
            if (RR_randI(100) < 7) {
                RR_vec3Scale(&bike->forward_axis, &spray,
                             bike->wheel[WHEEL_FRONT].omega * -0.5f * bike->wheel[WHEEL_FRONT].radius);
                RR_vec3Add(&body->vel, &spray, &spray);
                RR_wheelSprayAdd(&bike->wheel[WHEEL_FRONT].pos, &spray, &bike->wheel[WHEEL_FRONT].normal_axis,
                                 bike->obj[BIKE_POINT_FRONT_WHEEL].surface, bike->racer->is_cpu);
            }
        } else if (bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_ROLLING &&
                   bike->obj[BIKE_POINT_FRONT_WHEEL].surface != SURFACE_ROAD && RR_randI(100) < 4) {
            RR_wheelSprayAdd(&bike->wheel[WHEEL_FRONT].pos, &body->vel, &bike->wheel[WHEEL_FRONT].normal_axis,
                             bike->obj[BIKE_POINT_FRONT_WHEEL].surface, bike->racer->is_cpu);
        }
        if (bike->wheel[WHEEL_REAR].state == WHEEL_STATE_SLIDING) {
            if (RR_randI(100) < 7) {
                RR_vec3Scale(&bike->forward_axis, &spray,
                             bike->wheel[WHEEL_REAR].omega * -0.5f * bike->wheel[WHEEL_REAR].radius);
                RR_vec3Add(&body->vel, &spray, &spray);
                RR_wheelSprayAdd(&bike->wheel[WHEEL_REAR].pos, &spray, &bike->wheel[WHEEL_REAR].normal_axis,
                                 bike->obj[BIKE_POINT_REAR_WHEEL].surface, bike->racer->is_cpu);
            }
        } else if (bike->wheel[WHEEL_REAR].state == WHEEL_STATE_ROLLING &&
                   bike->obj[BIKE_POINT_REAR_WHEEL].surface != SURFACE_ROAD && RR_randI(100) < 4) {
            RR_wheelSprayAdd(&bike->wheel[WHEEL_REAR].pos, &body->vel, &bike->wheel[WHEEL_REAR].normal_axis,
                             bike->obj[BIKE_POINT_REAR_WHEEL].surface, bike->racer->is_cpu);
        }
    }
}

// The ground can't pull a wheel down: a wheel on the ground whose normal force is negative gets no force at all.
// UNUSED: nothing calls it
void RR_bikeWheelNoPull(BikeWheel *wheel) {
    if (wheel->state != WHEEL_STATE_AIR && wheel->force.z < 0.0f) {
        wheel->force.x = wheel->force.y = wheel->force.z = 0.0f;
    }
}

// Checks a wheel's force against its grip, when riding or in a wheelie.
// *force gets the force's length along the ground, *limit the most the tire holds: grip_friction * force.z, at least
// the bike's mass. Over the limit the tire slides in part: sliding_fract grows from 0 to 0.9 (front) or 0.99 (rear) at
// 1.5 times the limit, and slide_timer runs up, to at most max_slide_time; otherwise it runs down. Returns the
// friction to use, between the gripping and the sliding one by sliding_fract. The force itself isn't changed.
f32 RR_bikeWheelGrip(Bike *bike, BikeWheel *wheel, f32 *force, f32 *limit) {
    SurfaceInfo *surfaces = g_surface_props;
    f32 slide_friction;
    f32 grip_friction;
    f32 max_grip;
    f32 total_force;
    f32 excess;
    f32 side_force;
    f32 forward_force;
    f32 slide_limit;
    f32 friction;
    s32 starts_slide; // UNUSED: set below, never read

    slide_friction = wheel->is_front
        ? wheel->slide_friction * surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE]
        : wheel->slide_friction * surfaces[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE];
    grip_friction = wheel->is_front
        ? wheel->grip_friction * surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP]
        : wheel->grip_friction * surfaces[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_GRIP];
    max_grip = grip_friction * wheel->force.z;
    if (max_grip < bike->body.params.mass) {
        max_grip = bike->body.params.mass;
    }
    *limit = max_grip;
    total_force = sqrtf(wheel->force.y * wheel->force.y + wheel->force.x * wheel->force.x);
    *force = total_force;
    if (max_grip < total_force) {
        side_force = fabsf(wheel->force.y);
        forward_force = fabsf(wheel->force.x);
        slide_limit = max_grip * 1.55f;
        // The same test as in RR_bikeWheelRollForces, never true either (see ORIGINAL BUG there), and its result isn't
        // read.
        if (wheel->slide_timer > bike->params.max_slide_time &&
            (slide_limit < side_force || slide_limit < forward_force ||
             slide_limit * 1.5f - side_force < forward_force)) {
            starts_slide = 1;
        }
        excess = (total_force - max_grip) / (max_grip * 0.55f);
        wheel->sliding_fract = excess;
        if (wheel->is_front) {
            if (0.9f < excess) {
                wheel->sliding_fract = 0.9f;
            }
        } else {
            wheel->sliding_fract = excess + 0.01f;
            if (0.99f < wheel->sliding_fract) {
                wheel->sliding_fract = 0.99f;
            }
        }
        wheel->slide_timer += wheel->sliding_fract * g_frame_dt;
        if (bike->params.max_slide_time < wheel->slide_timer) {
            wheel->slide_timer = bike->params.max_slide_time;
        }
        friction = wheel->sliding_fract * slide_friction + (1.0f - wheel->sliding_fract) * grip_friction;
    } else {
        wheel->slide_timer -= g_frame_dt;
        if (wheel->slide_timer < 0.0f) {
            wheel->slide_timer = 0.0f;
        }
        wheel->sliding_fract = 0.0f;
        friction = grip_friction;
    }
    return friction;
}

// What the ground does to a wheel that is rolling or standing (not WHEEL_STATE_SLIDING), besides carrying the bike.
// With the front wheel straight and above speed 1: drag against sideways motion and rolling resistance go to the
// body's force; a wheel that slips too far sideways (max_sin_slip_angle, 45 degrees and a bit) starts to slide. Then
// the grip limit, except when riding or in a wheelie, where RR_bikeWheelGrip checked it: over the limit the tire
// slides in part (sliding_fract, slide_timer), and the wheel's force is cut to what the tire still holds.
void RR_bikeWheelRollForces(Bike *bike, BikeWheel *wheel) {
    SurfaceInfo *surfaces = g_surface_props;
    Body *body = &bike->body;
    Vec3f vel_dir;
    Vec3f side_extra;
    f32 roll_friction;
    f32 slide_friction;
    f32 total_force;
    f32 max_grip;
    f32 grip_friction;
    f32 side_force;
    f32 forward_force;
    f32 slide_limit;
    f32 excess;
    f32 max_fract;
    f32 force_left;
    f32 scale;
    f32 max_scale;

    roll_friction = wheel->is_front ? surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_ROLL]
                                    : surfaces[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_ROLL];
    slide_friction = wheel->is_front
        ? wheel->slide_friction * surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_SLIDE]
        : wheel->slide_friction * surfaces[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_SLIDE];
    grip_friction = wheel->is_front
        ? wheel->grip_friction * surfaces[bike->obj[BIKE_POINT_FRONT_WHEEL].surface].friction[FRICTION_GRIP]
        : wheel->grip_friction * surfaces[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_GRIP];
    RR_vec3Copy(&body->vel_next, &vel_dir);
    RR_vec3Normalize(&vel_dir);
    if (1.0f < body->speed && fabsf(bike->turn_angle) < DEG_TO_RAD) {
        if (wheel->max_sin_slip_angle < fabsf(bike->sin_slip_angle)) {
            RR_bikeWheelStartSlide(wheel);
            body->force.x -= wheel->slide_side_drag * bike->sin_slip_angle * bike->side_axis.x;
            body->force.y -= wheel->slide_side_drag * bike->sin_slip_angle * bike->side_axis.y;
            body->force.z -= wheel->slide_side_drag * bike->sin_slip_angle * bike->side_axis.z;
        } else {
            if (0.0f < wheel->sliding_fract) {
                body->force.x -= vel_dir.x * 0.05f * wheel->sliding_fract * wheel->force.z * slide_friction;
                body->force.y -= vel_dir.y * 0.05f * wheel->sliding_fract * wheel->force.z * slide_friction;
                body->force.z -= vel_dir.z * 0.05f * wheel->sliding_fract * wheel->force.z * slide_friction;
            } else {
                body->force.x -= wheel->grip_side_drag * bike->sin_slip_angle * bike->side_axis.x;
                body->force.y -= wheel->grip_side_drag * bike->sin_slip_angle * bike->side_axis.y;
                body->force.z -= wheel->grip_side_drag * bike->sin_slip_angle * bike->side_axis.z;
            }
            body->force.x -= roll_friction * vel_dir.x * wheel->force.z;
            body->force.y -= roll_friction * vel_dir.y * wheel->force.z;
            body->force.z -= roll_friction * vel_dir.z * wheel->force.z;
        }
    }
    if (bike->state == BIKE_STATE_RIDING || bike->state == BIKE_STATE_WHEELIE) {
        return;
    }
    max_grip = grip_friction * wheel->force.z;
    if (max_grip < body->params.mass) {
        max_grip = body->params.mass;
    }
    total_force = sqrtf(wheel->force.y * wheel->force.y + wheel->force.x * wheel->force.x);
    if (max_grip < total_force) {
        side_force = fabsf(wheel->force.y);
        forward_force = fabsf(wheel->force.x);
        slide_limit = max_grip * 1.55f;
        // ORIGINAL BUG: never true, slide_timer is limited to max_slide_time wherever it grows. A tire that is
        // overloaded for long never starts to slide fully this way, only by its slip angle. Probably meant was >=.
        if (wheel->slide_timer > bike->params.max_slide_time &&
            (slide_limit < side_force || slide_limit < forward_force ||
             slide_limit * 1.5f - side_force < forward_force)) {
            RR_bikeWheelStartSlide(wheel);
        } else if (0.0f < max_grip) {
            max_fract = max_grip * 0.55f;
            excess = (total_force - max_grip) / max_fract;
            wheel->sliding_fract = excess;
            max_fract = 0.99f;
            if (wheel->is_front) {
                max_fract = 0.9f;
            }
            if (max_fract < excess) {
                wheel->sliding_fract = max_fract;
            }
            wheel->slide_timer += wheel->sliding_fract * g_frame_dt;
            if (bike->params.max_slide_time < wheel->slide_timer) {
                wheel->slide_timer = bike->params.max_slide_time;
            }
        }
        force_left = slide_friction * wheel->force.z;
        force_left += (1.0f - wheel->sliding_fract) * (max_grip - force_left);
        scale = force_left / total_force;
        max_scale = max_grip / total_force;
        if (scale < max_scale) {
            // ORIGINAL BUG (likely): the difference of two ratios is added as a force, less than 1 N: no effect to
            // speak of. Probably meant to be times the wheel's sideways force, so that the yaw rate (from wheel_force)
            // stays that of the full grip.
            RR_vec3Scale(&bike->side_axis, &side_extra, RR_signI(wheel->force.y) * (max_scale - scale));
            RR_vec3Add(&bike->wheel_force, &side_extra, &bike->wheel_force);
        }
        wheel->force.y *= scale;
        wheel->force.x *= scale;
        // ORIGINAL BUG (likely): the normal force is cut as well, so the ground carries less of the bike while a tire
        // is over its limit. Probably only the two forces along the ground were meant.
        wheel->force.z *= scale;
        return;
    }
    wheel->slide_timer -= g_frame_dt;
    if (wheel->slide_timer < 0.0f) {
        wheel->slide_timer = 0.0f;
    }
    wheel->sliding_fract = 0.0f;
}

// Decides if a sliding wheel grips again.
// It must turn nearly as fast as the ground passes (within 1 m/s), and the lean must be in the safe range. Then, above
// speed 1, it rolls again if the bike slips sideways little enough, turns about as fast as the lean asks for, and the
// wheel isn't jammed. Slower, it stops if the brake is on, and a jam ends once jam_timer is over 3. Otherwise it goes
// on sliding. Nothing happens while the bike moves backwards.
void RR_bikeWheelSlideEnd(Bike *bike, BikeWheel *wheel) {
    Body *body = &bike->body;
    f32 forward_vel;
    f32 speed_per_omega;
    f32 ground_omega;
    f32 lean;
    f32 turn_rate;

    forward_vel = RR_vec3Dot(&bike->body.vel, &bike->forward_axis);
    speed_per_omega = wheel->radius * bike->speed_scale;
    ground_omega = forward_vel / speed_per_omega;
    if (forward_vel <= -REST_SPEED) {
        return;
    }
    if (fabsf(wheel->omega - ground_omega) * speed_per_omega < 1.0f) {
        lean = body->euler.x;
        // ORIGINAL BUG (likely): the range is around safe_center, but this compares the lean's size with its upper
        // end. On ground that tilts sideways the limit is too wide for one side and too narrow for the other. Probably
        // meant was fabsf(lean - safe_center) < safe_angle.
        if (fabsf(lean) < bike->safe_center + bike->safe_angle) {
            if (1.0f < fabsf(ground_omega) * speed_per_omega) {
                // The yaw rate that goes with this lean.
                turn_rate = -tanf(lean) * g_physics.gravity * bike->gravity_scale / forward_vel;
                if (fabsf(bike->sin_slip_angle) < wheel->max_sin_slip_angle &&
                    fabsf(body->ang_vel.z - turn_rate) < bike->params.wheelbase * 0.7f && wheel->jammed == 0) {
                    wheel->new_state = WHEEL_STATE_ROLLING;
                    wheel->omega = ground_omega;
                    wheel->sliding_fract = 0.0f;
                    return;
                }
            } else if (wheel->speed_next < 2.0f && body->speed_next < 1.0f) {
                if (wheel->jammed && 3.0f < wheel->jam_timer) {
                    wheel->jammed = 0;
                    wheel->jam_timer = 0.0f;
                }
                if (0.0f < bike->brake_timer) {
                    wheel->new_state = WHEEL_STATE_STOPPED;
                    wheel->omega = 0.0f;
                    wheel->sliding_fract = 0.0f;
                }
                return;
            }
        }
    }
    wheel->sliding_fract = 1.0f;
}

// The engine's force at the rear wheel's rim: engine torque * reduction * gear ratio / radius. Negative: it brakes.
f32 RR_bikeDriveForce(Bike *bike) {
    return bike->params.reduction * bike->params.gear_ratio[bike->gear] * RR_bikeEngineTorque(bike) /
        bike->wheel[WHEEL_REAR].radius;
}

// Sets the body's force and torque and both wheels' forces to 0, for the next step's sums.
void RR_bikeClearForces(Bike *bike) {
    RR_bodyClearForces(&bike->body);
    RR_vec3Zero(&bike->wheel[WHEEL_FRONT].force);
    RR_vec3Zero(&bike->wheel[WHEEL_REAR].force);
}

// A body's moment of inertia about an axis, roughly.
// The three moments of inertia, each times the size of the axis' part along that body axis, added up (exact only along
// one of them). Without an axis (length 0) it is inertia.z. use_next: with the axes of the next step.
f32 RR_bodyInertiaAbout(Body *body, Vec3f *axis, u16 use_next) {
    Vec3f dir;

    RR_vec3Copy(axis, &dir);
    if (RR_vec3Normalize(&dir) < 0.0001f) {
        return body->params.inertia.z;
    }
    if (use_next != 0) {
        return body->params.inertia.x * fabsf(RR_vec3Dot(&body->axis_x_next, &dir)) +
            body->params.inertia.y * fabsf(RR_vec3Dot(&body->axis_y_next, &dir)) +
            body->params.inertia.z * fabsf(RR_vec3Dot(&body->axis_z_next, &dir));
    } else {
        return body->params.inertia.x * fabsf(RR_vec3Dot(&body->axis_x, &dir)) +
            body->params.inertia.y * fabsf(RR_vec3Dot(&body->axis_y, &dir)) +
            body->params.inertia.z * fabsf(RR_vec3Dot(&body->axis_z, &dir));
    }
}

// The impulse along normal, at arm from the body's middle, that stops the point there. Never negative.
// The point's speed into the ground (that of the body and of its spin) / (1 / mass + arm_x_normal^2 / inertia), times
// bounce: 1 just stops it, more throws it back. use_next: with the speeds and axes of the next step.
f32 RR_bodyContactImpulse(Body *body, Vec3f *normal, Vec3f *arm, f32 bounce, u16 use_next) {
    Vec3f arm_x_normal;
    Vec3f *ang_vel;
    f32 inertia;
    f32 impulse;
    f32 normal_speed;

    RR_vec3Cross(arm, normal, &arm_x_normal);
    inertia = RR_bodyInertiaAbout(body, &arm_x_normal, use_next);
    if (use_next) {
        normal_speed = RR_vec3Dot(&body->vel_next, normal);
        ang_vel = &body->ang_vel_next;
    } else {
        normal_speed = RR_vec3Dot(&body->vel, normal);
        ang_vel = &body->ang_vel;
    }
    impulse = -normal_speed;
    impulse -= RR_vec3Dot(ang_vel, &arm_x_normal);
    impulse *= bounce;
    impulse /= 1.0f / body->params.mass + RR_vec3Dot(&arm_x_normal, &arm_x_normal) / inertia;
    if (impulse < 0.0f) {
        impulse = 0.0f;
    }
    return impulse;
}

// Finds the ground under the bike's predicted place, for the forces of the next step.
// For the wheels, the body and the two ends: looks up the ground triangle (obj[]) from the point before it, and how
// far each point is into it (depth[], < 0: above it). An end that points up is skipped (GROUND_DEPTH_NONE). A
// vehicle's top (vehicle_under) or the top of a wall or prop (on_top, front_wheel_top - rear_top) replaces the ground;
// water_depth lowers it. Without any ground the height 0 is used. Sets the wheels' normal_axis and the bike's too.
// More than 10 deep counts as an error: depth 0, and the search starts anew.
void RR_bikeFindGround(Bike *bike) {
    Body *body = &bike->body;
    u16 reset = 0;
    u16 found = bike->off_world == 0;
    f32 wheel_ground_z;
    f32 body_ground_z;
    s32 i;

    if (bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_AIR || bike->wheel[WHEEL_REAR].state == WHEEL_STATE_AIR) {
        reset = 1;
    }

    // The front wheel.
    bike->obj[BIKE_POINT_FRONT_WHEEL].x = bike->wheel[WHEEL_FRONT].pos_next.x * POS_TO_OBJ;
    bike->obj[BIKE_POINT_FRONT_WHEEL].y = bike->wheel[WHEEL_FRONT].pos_next.y * POS_TO_OBJ;
    bike->obj[BIKE_POINT_FRONT_WHEEL].z = (body->pos_next.z + body->params.max_radius) * POS_TO_OBJ;
    if (found && RR_objUpdateGroundReset(&bike->obj[BIKE_POINT_FRONT_WHEEL], reset)) {
        wheel_ground_z = bike->obj[BIKE_POINT_FRONT_WHEEL].z * OBJ_TO_POS;
        wheel_ground_z -= RR_clampF(bike->water_depth, 0.0f, MAX_WATER_DEPTH);
        bike->depth[BIKE_POINT_FRONT_WHEEL] = wheel_ground_z -
            (bike->wheel[WHEEL_FRONT].pos_next.z - bike->wheel[WHEEL_FRONT].hit_radius);
        RR_vec3Copy(&bike->obj[BIKE_POINT_FRONT_WHEEL].normal, &bike->wheel[WHEEL_FRONT].normal_axis);
        RR_objCopy(&bike->obj[BIKE_POINT_FRONT_WHEEL], &bike->obj[BIKE_POINT_FRONT_END]);
        RR_objCopy(&bike->obj[BIKE_POINT_FRONT_WHEEL], &bike->obj[BIKE_POINT_BODY]);
    } else {
        found = 0;
        wheel_ground_z = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        bike->depth[BIKE_POINT_FRONT_WHEEL] = wheel_ground_z -
            (bike->wheel[WHEEL_FRONT].pos_next.z - bike->wheel[WHEEL_FRONT].hit_radius);
        RR_objReset(&bike->obj[BIKE_POINT_FRONT_END]);
        RR_objReset(&bike->obj[BIKE_POINT_BODY]);
    }
    if (bike->vehicle_under[BIKE_POINT_FRONT_WHEEL] != NULL) {
        wheel_ground_z = bike->vehicle_under[BIKE_POINT_FRONT_WHEEL]->body.pos_next.z +
            bike->vehicle_under[BIKE_POINT_FRONT_WHEEL]->height;
        bike->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        bike->depth[BIKE_POINT_FRONT_WHEEL] = wheel_ground_z -
            (bike->wheel[WHEEL_FRONT].pos_next.z - bike->wheel[WHEEL_FRONT].hit_radius);
    } else if (bike->on_top[BIKE_POINT_FRONT_WHEEL]) {
        wheel_ground_z = bike->front_wheel_top;
        bike->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        bike->depth[BIKE_POINT_FRONT_WHEEL] = wheel_ground_z -
            (bike->wheel[WHEEL_FRONT].pos_next.z - bike->wheel[WHEEL_FRONT].hit_radius);
    }

    // The front end, unless it points up.
    if (RR_vec3Dot(&bike->wheel[WHEEL_FRONT].normal_axis, &bike->front_arm) < bike->front_reach * 0.25f) {
        bike->obj[BIKE_POINT_FRONT_END].x = bike->front_pos.x * POS_TO_OBJ;
        bike->obj[BIKE_POINT_FRONT_END].y = bike->front_pos.y * POS_TO_OBJ;
        bike->obj[BIKE_POINT_FRONT_END].z = (body->pos_next.z + body->params.max_radius) * POS_TO_OBJ;
        if (found && RR_objUpdateGroundReset(&bike->obj[BIKE_POINT_FRONT_END], reset)) {
            bike->depth[BIKE_POINT_FRONT_END] = bike->obj[BIKE_POINT_FRONT_END].z * OBJ_TO_POS -
                (bike->front_pos.z - bike->params.nose_radius);
            bike->depth[BIKE_POINT_FRONT_END] -= RR_clampF(bike->water_depth, 0.0f, MAX_WATER_DEPTH);
            RR_objCopy(&bike->obj[BIKE_POINT_FRONT_END], &bike->obj[BIKE_POINT_BODY]);
        } else {
            found = 0;
            bike->depth[BIKE_POINT_FRONT_END] = 0.0f - (bike->front_pos.z - bike->params.nose_radius);
            RR_vec3Copy(&s_vec3_up, &bike->obj[BIKE_POINT_FRONT_END].normal);
        }
    } else {
        bike->depth[BIKE_POINT_FRONT_END] = GROUND_DEPTH_NONE;
        RR_vec3Copy(&s_vec3_up, &bike->obj[BIKE_POINT_FRONT_END].normal);
        RR_objInit(&bike->obj[BIKE_POINT_FRONT_END]);
    }
    if (bike->vehicle_under[BIKE_POINT_FRONT_END] != NULL) {
        bike->depth[BIKE_POINT_FRONT_END] = bike->vehicle_under[BIKE_POINT_FRONT_END]->body.pos_next.z +
            bike->vehicle_under[BIKE_POINT_FRONT_END]->height;
        bike->depth[BIKE_POINT_FRONT_END] -= bike->front_pos.z - bike->params.nose_radius;
    } else if (bike->on_top[BIKE_POINT_FRONT_END]) {
        bike->depth[BIKE_POINT_FRONT_END] = bike->front_top;
        bike->depth[BIKE_POINT_FRONT_END] -= bike->front_pos.z - bike->params.nose_radius;
    }

    // The body.
    bike->obj[BIKE_POINT_BODY].x = body->pos_next.x * POS_TO_OBJ;
    bike->obj[BIKE_POINT_BODY].y = body->pos_next.y * POS_TO_OBJ;
    bike->obj[BIKE_POINT_BODY].z = (body->pos_next.z + body->params.max_radius) * POS_TO_OBJ;
    if (found && RR_objUpdateGroundReset(&bike->obj[BIKE_POINT_BODY], reset)) {
        body_ground_z = bike->obj[BIKE_POINT_BODY].z * OBJ_TO_POS;
        body_ground_z -= RR_clampF(bike->water_depth, 0.0f, MAX_WATER_DEPTH);
        bike->depth[BIKE_POINT_BODY] = body_ground_z - (body->pos_next.z - body->params.radius);
        RR_vec3Copy(&bike->obj[BIKE_POINT_BODY].normal, &bike->normal_axis);
        RR_objCopy(&bike->obj[BIKE_POINT_BODY], &bike->obj[BIKE_POINT_REAR_END]);
        RR_objCopy(&bike->obj[BIKE_POINT_BODY], &bike->obj[BIKE_POINT_REAR_WHEEL]);
    } else {
        found = 0;
        body_ground_z = 0.0f;
        bike->depth[BIKE_POINT_BODY] = body_ground_z - (body->pos_next.z - body->params.radius);
        bike->normal_axis.x = 0.0f;
        bike->normal_axis.y = 0.0f;
        bike->normal_axis.z = 1.0f;
        wheel_ground_z = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        bike->depth[BIKE_POINT_FRONT_WHEEL] = wheel_ground_z -
            (bike->wheel[WHEEL_FRONT].pos_next.z - bike->wheel[WHEEL_FRONT].hit_radius);
        RR_objReset(&bike->obj[BIKE_POINT_REAR_END]);
        RR_objReset(&bike->obj[BIKE_POINT_REAR_WHEEL]);
    }
    if (bike->vehicle_under[BIKE_POINT_BODY] != NULL) {
        body_ground_z = bike->vehicle_under[BIKE_POINT_BODY]->body.pos_next.z +
            bike->vehicle_under[BIKE_POINT_BODY]->height;
        bike->normal_axis.x = 0.0f;
        bike->normal_axis.y = 0.0f;
        bike->normal_axis.z = 1.0f;
        bike->depth[BIKE_POINT_BODY] = body_ground_z - (body->pos_next.z - body->params.radius);
    } else if (bike->on_top[BIKE_POINT_BODY]) {
        body_ground_z = bike->body_top;
        bike->normal_axis.x = 0.0f;
        bike->normal_axis.y = 0.0f;
        bike->normal_axis.z = 1.0f;
        bike->depth[BIKE_POINT_BODY] = body_ground_z - (body->pos_next.z - body->params.radius);
    }

    // The rear end.
    bike->obj[BIKE_POINT_REAR_END].x = bike->rear_pos.x * POS_TO_OBJ;
    bike->obj[BIKE_POINT_REAR_END].y = bike->rear_pos.y * POS_TO_OBJ;
    bike->obj[BIKE_POINT_REAR_END].z = (body->pos_next.z + body->params.max_radius) * POS_TO_OBJ;
    // ORIGINAL BUG: the front end's test again, not the rear one's. When the front end points up and the rear one
    // down, the rear end isn't looked for (GROUND_DEPTH_NONE), so the ground doesn't push it out. Meant was rear_arm
    // and rear_reach, as in RR_bikeGroundContacts.
    if (RR_vec3Dot(&bike->wheel[WHEEL_FRONT].normal_axis, &bike->front_arm) < bike->front_reach * 0.25f) {
        if (found && RR_objUpdateGroundReset(&bike->obj[BIKE_POINT_REAR_END], reset)) {
            bike->depth[BIKE_POINT_REAR_END] = bike->obj[BIKE_POINT_REAR_END].z * OBJ_TO_POS -
                (bike->rear_pos.z - bike->params.tail_radius);
            bike->depth[BIKE_POINT_REAR_END] -= RR_clampF(bike->water_depth, 0.0f, MAX_WATER_DEPTH);
            RR_objCopy(&bike->obj[BIKE_POINT_REAR_END], &bike->obj[BIKE_POINT_REAR_WHEEL]);
        } else {
            found = 0;
            bike->depth[BIKE_POINT_REAR_END] = 0.0f - (bike->rear_pos.z - bike->params.tail_radius);
            RR_vec3Copy(&s_vec3_up, &bike->obj[BIKE_POINT_REAR_END].normal);
        }
    } else {
        bike->depth[BIKE_POINT_REAR_END] = GROUND_DEPTH_NONE;
        RR_vec3Copy(&s_vec3_up, &bike->obj[BIKE_POINT_REAR_END].normal);
        RR_objInit(&bike->obj[BIKE_POINT_REAR_END]);
    }
    if (bike->vehicle_under[BIKE_POINT_REAR_END] != NULL) {
        bike->depth[BIKE_POINT_REAR_END] = bike->vehicle_under[BIKE_POINT_REAR_END]->body.pos_next.z +
            bike->vehicle_under[BIKE_POINT_REAR_END]->height;
        bike->depth[BIKE_POINT_REAR_END] -= bike->rear_pos.z - bike->params.tail_radius;
    } else if (bike->on_top[BIKE_POINT_REAR_END]) {
        bike->depth[BIKE_POINT_REAR_END] = bike->rear_top;
        bike->depth[BIKE_POINT_REAR_END] -= bike->rear_pos.z - bike->params.tail_radius;
    }

    // The rear wheel.
    bike->obj[BIKE_POINT_REAR_WHEEL].x = bike->wheel[WHEEL_REAR].pos_next.x * POS_TO_OBJ;
    bike->obj[BIKE_POINT_REAR_WHEEL].y = bike->wheel[WHEEL_REAR].pos_next.y * POS_TO_OBJ;
    bike->obj[BIKE_POINT_REAR_WHEEL].z = (body->pos_next.z + body->params.max_radius) * POS_TO_OBJ;
    if (found && RR_objUpdateGroundReset(&bike->obj[BIKE_POINT_REAR_WHEEL], reset)) {
        wheel_ground_z = bike->obj[BIKE_POINT_REAR_WHEEL].z * OBJ_TO_POS;
        wheel_ground_z -= RR_clampF(bike->water_depth, 0.0f, MAX_WATER_DEPTH);
        bike->depth[BIKE_POINT_REAR_WHEEL] = wheel_ground_z -
            (bike->wheel[WHEEL_REAR].pos_next.z - bike->wheel[WHEEL_REAR].hit_radius);
        RR_vec3Copy(&bike->obj[BIKE_POINT_REAR_WHEEL].normal, &bike->wheel[WHEEL_REAR].normal_axis);
    } else {
        wheel_ground_z = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_FRONT].normal_axis.z = 1.0f;
        bike->depth[BIKE_POINT_REAR_WHEEL] = wheel_ground_z -
            (bike->wheel[WHEEL_REAR].pos_next.z - bike->wheel[WHEEL_REAR].hit_radius);
        bike->depth[BIKE_POINT_FRONT_WHEEL] = wheel_ground_z -
            (bike->wheel[WHEEL_FRONT].pos_next.z - bike->wheel[WHEEL_FRONT].hit_radius);
    }
    if (bike->vehicle_under[BIKE_POINT_REAR_WHEEL] != NULL) {
        wheel_ground_z = bike->vehicle_under[BIKE_POINT_REAR_WHEEL]->body.pos_next.z +
            bike->vehicle_under[BIKE_POINT_REAR_WHEEL]->height;
        bike->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        bike->depth[BIKE_POINT_REAR_WHEEL] = wheel_ground_z -
            (bike->wheel[WHEEL_REAR].pos_next.z - bike->wheel[WHEEL_REAR].hit_radius);
    } else if (bike->on_top[BIKE_POINT_REAR_WHEEL]) {
        wheel_ground_z = bike->rear_wheel_top;
        bike->wheel[WHEEL_REAR].normal_axis.x = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.y = 0.0f;
        bike->wheel[WHEEL_REAR].normal_axis.z = 1.0f;
        bike->depth[BIKE_POINT_REAR_WHEEL] = wheel_ground_z -
            (bike->wheel[WHEEL_REAR].pos_next.z - bike->wheel[WHEEL_REAR].hit_radius);
    }

    for (i = 0; i < BIKE_POINT_COUNT; i++) {
        if (10.0f < bike->depth[i]) {
            bike->depth[i] = 0.0f;
            bike->obj[i].same_cell = 0;
            bike->obj[i].tri[0] = NULL;
            bike->obj[i].prev_tri[0] = NULL;
        }
        if (bike->hop_step && bike->depth[i] < 0.0f) {
            bike->depth[i] = 0.0f;
        }
    }
}

// Sets up a wheel: rolling, not turning, with the size of a front or rear one. All bikes have the same wheels.
// The tires get better with the level (g_speed_class): friction, and how far they may slip sideways before they slide.
void RR_bikeWheelReset(BikeWheel *wheel, u16 is_front) {
    wheel->state = WHEEL_STATE_ROLLING;
    wheel->new_state = WHEEL_STATE_ROLLING;
    wheel->is_front = is_front;
    if (is_front) {
        wheel->radius = 0.28f;
        wheel->hit_radius = 0.1f;
        wheel->moment = 0.784f;
    } else {
        wheel->radius = 0.31f;
        wheel->hit_radius = 0.1f;
        wheel->moment = 1.1532f;
    }
    wheel->omega = 0.0f;
    wheel->theta = 0.0f;
    wheel->torque = 0.0f;
    RR_vec3Zero(&wheel->pos);
    RR_vec3Zero(&wheel->pos_next);
    RR_vec3Zero(&wheel->arm);
    RR_vec3Zero(&wheel->arm_next);
    RR_vec3Zero(&wheel->vel);
    RR_vec3Zero(&wheel->vel_next);
    wheel->speed_next = 0.0f;
    RR_vec3Zero(&wheel->force);
    wheel->normal_axis.x = 0.0f;
    wheel->normal_axis.y = 0.0f;
    wheel->normal_axis.z = 1.0f;
    wheel->max_sin_slip_angle = __sinf((s_extra_slip_angle[g_speed_class] + 45.0f) * DEG_TO_RAD);
    wheel->tire_kind = s_tire_kind[g_speed_class];
    wheel->slide_friction = g_physics.slide_friction[wheel->tire_kind];
    wheel->grip_friction = g_physics.grip_friction[wheel->tire_kind];
    wheel->sliding_fract = 0.0f;
    wheel->slide_timer = 0.0f;
    wheel->slide_side_drag = 1200.0f;
    wheel->grip_side_drag = 2400.0f;
    wheel->jam_timer = 0.0f;
    wheel->jammed = 0;
}

// Loads the mass, inertia, spheres and so on of a bike's body from its table.
// The inertia is made 40% bigger (26% about the up axis), and inv_inertia is worked out from it. kind: BIKE_KIND_.
void RR_bodyLoadParams(Body *body, s32 kind) {
    body->params = s_body_params[kind];
    body->params.inertia.x *= 1.4f;
    body->params.inertia.y *= 1.4f;
    body->params.inertia.z *= 1.26f;
    body->params.inv_inertia.x = 1.0f / body->params.inertia.x;
    body->params.inv_inertia.y = 1.0f / body->params.inertia.y;
    body->params.inv_inertia.z = 1.0f / body->params.inertia.z;
}

// Loads the body of a bike of this kind (BIKE_KIND_) and stops it: no spin, forces, impulses or flags, all angles 0.
// Its place and speed stay; RR_bikePlace sets them.
void RR_bodyReset(Body *body, s32 kind) {
    RR_bodyLoadParams(body, kind);
    RR_vec3Zero(&body->accel);
    RR_vec3Zero(&body->ang_vel_next);
    RR_vec3Zero(&body->euler);
    RR_vec3Zero(&body->euler_next);
    RR_vec3Zero(&body->ang_vel);
    RR_vec3Zero(&body->ang_mom);
    RR_bodyClearForces(body);
    RR_bodyClearImpulses(body);
    body->spheres_ready = 0;
    body->flags = 0;
}

// Makes a bike as good as new for the start or when it is put back on the road. RR_bikePlace must follow.
// Loads its kind's parameters (torques, brake, wheelie and stoppie springs times 1.8), then resets the axes, the body,
// the wheels, the engine, all timers and states. Kept: health (full again only in ped hunt, deathmatch and tag),
// weapons, odometer.
void RR_bikeReset(Bike *bike) {
    // ORIGINAL BUG: this undoes the s_slide_time_scale that RR_bikeInit puts into max_slide_time. Once a bike was put
    // back on the road, its tires can slide twice as long before they lose their hold on its yaw
    // (RR_bikeLiftOutOfGround). Probably the scale was meant to be applied here.
    bike->params = s_bike_params[bike->kind];
    bike->params.max_torque *= 1.8f;
    bike->params.idle_torque *= 1.8f;
    bike->params.redline_torque *= 1.8f;
    bike->params.max_braking_torque *= 1.8f;
    bike->params.wheelie_spring *= 1.8f;
    bike->params.stoppie_spring *= 1.8f;
    bike->speed_scale = 1.0f;
    bike->gravity_scale = 1.0f;
    bike->forward_axis.x = 1.0f;
    bike->forward_axis.y = 0.0f;
    bike->forward_axis.z = 0.0f;
    bike->normal_axis.x = 0.0f;
    bike->normal_axis.y = 0.0f;
    bike->normal_axis.z = 1.0f;
    bike->side_axis.x = 0.0f;
    bike->side_axis.y = 1.0f;
    bike->side_axis.z = 0.0f;
    bike->level_side.x = 0.0f;
    bike->level_side.y = 1.0f;
    bike->level_side.z = 0.0f;
    RR_vec3Zero(&bike->wheel_force);
    RR_vec3Zero(&bike->hit_impulse);
    bike->state = BIKE_STATE_RIDING;
    bike->new_state = BIKE_STATE_RIDING;
    RR_bodyReset(&bike->body, bike->kind);
    switch (g_race_setup.mode) {
        case GAME_MODE_PED_HUNT:
        case GAME_MODE_DEATHMATCH:
        case GAME_MODE_TAG:
            bike->health = bike->max_health;
            break;
    }
    RR_bikeWheelReset(&bike->wheel[WHEEL_FRONT], 1);
    RR_bikeWheelReset(&bike->wheel[WHEEL_REAR], 0);
    bike->grip = bike->wheel[WHEEL_FRONT].grip_friction < bike->wheel[WHEEL_REAR].grip_friction
        ? bike->wheel[WHEEL_FRONT].grip_friction
        : bike->wheel[WHEEL_REAR].grip_friction;
    bike->gear = 1;
    bike->rpm = 0.0f;
    bike->desired_rpm = 0.0f;
    bike->desired_roll = bike->avg_rpm = 0.0f;
    bike->anim_lean = 0.0f;
    bike->safe_angle = 0.0f;
    bike->safe_center = 0.0f;
    bike->terrain_pitch = 0.0f;
    bike->sin_slip_angle = 0.0f;
    bike->cos_slip_angle = 1.0f;
    bike->bank_angle = 0.0f;
    bike->sin_bank_angle = 0.0f;
    bike->cos_bank_angle = 1.0f;
    bike->extend_crash = 0;
    bike->wheelie_timer = 0.0f;
    bike->crash_timer = 0.0f;
    bike->crash_anim_timer = 0.0f;
    bike->airborne_timer = 0.0f;
    bike->ground_timer = 0.0f;
    bike->slide_timer = 0.0f;
    bike->slide_anim = 0;
    bike->lean_spring_fract = 1.0f;
    RR_vec3Zero(&bike->spin_angles);
    bike->brake_timer = 0.0f;
    bike->max_turn_angle = 0.0f;
    bike->turn_angle = 0.0f;
    bike->drag_factor = 1.0f;
    RR_vec3Zero(&bike->front_arm);
    RR_vec3Zero(&bike->rear_arm);
    RR_vec3Zero(&bike->front_pos);
    RR_vec3Zero(&bike->rear_pos);
    RR_vec3Zero(&bike->draw_rear_pos);
    bike->rear_ground_z = 0.0f;
    bike->rear_dx = 0.0f;
    bike->rear_dz = bike->params.cg_height;
    bike->front_reach = sqrtf(bike->params.wheelbase * 0.25f * bike->params.wheelbase +
                              bike->params.nose_height * bike->params.nose_height);
    bike->rear_reach = sqrtf(bike->params.wheelbase * 0.25f * bike->params.wheelbase +
                             bike->params.tail_height * bike->params.tail_height);
    bike->front_sus_travel = 0.0f;
    bike->rear_sus_travel = 0.0f;
    bike->vehicle_under[BIKE_POINT_FRONT_WHEEL] = NULL;
    bike->vehicle_under[BIKE_POINT_REAR_WHEEL] = NULL;
    bike->vehicle_under[BIKE_POINT_BODY] = NULL;
    bike->vehicle_under[BIKE_POINT_FRONT_END] = NULL;
    bike->vehicle_under[BIKE_POINT_REAR_END] = NULL;
    bike->on_top[BIKE_POINT_FRONT_WHEEL] = 0;
    bike->on_top[BIKE_POINT_REAR_WHEEL] = 0;
    bike->on_top[BIKE_POINT_BODY] = 0;
    bike->on_top[BIKE_POINT_FRONT_END] = 0;
    bike->on_top[BIKE_POINT_REAR_END] = 0;
    bike->depth[BIKE_POINT_FRONT_WHEEL] = 0.0f;
    bike->depth[BIKE_POINT_REAR_WHEEL] = 0.0f;
    bike->depth[BIKE_POINT_BODY] = 0.0f;
    bike->depth[BIKE_POINT_FRONT_END] = 0.0f;
    bike->depth[BIKE_POINT_REAR_END] = 0.0f;
    bike->prev_surface[BIKE_POINT_FRONT_WHEEL] = 0.0f;
    bike->prev_surface[BIKE_POINT_REAR_WHEEL] = 0.0f;
    bike->prev_surface[BIKE_POINT_BODY] = 0.0f;
    bike->prev_surface[BIKE_POINT_FRONT_END] = 0.0f;
    bike->prev_surface[BIKE_POINT_REAR_END] = 0.0f;
    RR_objInit(&bike->obj[BIKE_POINT_FRONT_WHEEL]);
    RR_objInit(&bike->obj[BIKE_POINT_REAR_WHEEL]);
    RR_objInit(&bike->obj[BIKE_POINT_BODY]);
    RR_objInit(&bike->obj[BIKE_POINT_FRONT_END]);
    RR_objInit(&bike->obj[BIKE_POINT_REAR_END]);
    RR_vec3Zero(&bike->draw_pos);
    bike->speedometer = 0.0f;
    bike->speed_factor = 1.0f;
    bike->tumbling = 0;
    bike->rider_on = 0;
    bike->off_world = 0;
    bike->on_side = 0;
    bike->rider = NULL;
    bike->stick_pitch = 0.0f;
    bike->hop_step = 0;
    bike->hit_hard = 0;
    bike->engine_off = 0;
    bike->water_depth = 0.0f;
    bike->start_timer = 0.0f;
    RR_hitInfoClear(&bike->blame);
}

// Sets up a bike for a racer before a race.
// RR_bikeReset, then what lasts for the whole race: max_health and health by the level (1 for a cop's bike when the
// player is the cop), automatic gears, no weapons, the collision links. Its kind also counts as bits: bit 0 adds 20 to
// max_health, bits 0-1 pick air_gravity_scale (how hard it falls).
void RR_bikeInit(Bike *bike, s32 racer_id, s32 kind) {
    s32 i;

    bike->kind = kind;
    bike->racer = &g_racers[racer_id];
    RR_bikeReset(bike);
    bike->auto_shift = 1;
    bike->max_health = s_bike_max_health[g_speed_class];
    if (kind & 1) {
        bike->max_health = bike->max_health + 20.0f;
    }
    bike->params.max_slide_time *= s_slide_time_scale[g_speed_class];
    if (g_race_setup.mode == GAME_MODE_COP && bike->racer->info->is_cop) {
        bike->health = bike->max_health = 1.0f;
    } else {
        bike->health = bike->max_health;
    }
    bike->odometer = 0;
    bike->link[0].type = COLLIDE_TYPE_BIKE;
    bike->link[0].owner = bike;
    bike->link[0].next = 0;
    bike->link[1].type = COLLIDE_TYPE_BIKE;
    bike->link[1].owner = bike;
    bike->link[1].next = 0;
    for (i = 0; i < WEAPON_COUNT; i++) {
        bike->weapon_count[i] = 0;
    }
    i = kind & 3;
    if (i == 0) {
        bike->air_gravity_scale = 0.9f;
    } else if (i == 3) {
        bike->air_gravity_scale = 1.1f;
    } else {
        bike->air_gravity_scale = 1.0f;
    }
}

// The bike goes down: sets tumbling, works out its state again, and makes the rider come off (launch_me) if he is on.
void RR_bikeCrash(Bike *bike) {
    bike->tumbling = 1;
    RR_bikeUpdateState(bike);
    if (bike->rider_on) {
        bike->rider->launch_me = 1;
    }
}

// The quarter of the circle an angle (-PI .. PI) is in, 0 - 3 (4 for PI itself): (angle + PI) / (PI / 2) without the
// fraction.
// UNUSED: nothing calls it
s16 RR_angleQuadrant(f32 angle) {
    return (angle + 3.1415927f) / 1.5707964f;
}

// Works out how far the bike may lean, for the controls.
// The friction (grip) and the ground's tilt give the steepest lean to each side; safe_center is the middle of this
// range and safe_angle half its width. The half width is also limited to what a turn with a radius of 8 needs at this
// speed, and kept between 26 and 85.5 degrees. What is left of 30 degrees may be used to turn the front wheel
// (max_turn_angle).
void RR_bikeUpdateLeanLimits(Bike *bike) {
    Body *body = &bike->body;
    f32 max_angle;
    f32 min_angle;
    f32 turn_lean;

    if (bike->body.speed < 1.0f) {
        bike->safe_angle = 0;
        bike->safe_center = bike->bank_angle;
    } else {
        max_angle = (bike->grip * bike->cos_bank_angle + bike->sin_bank_angle) /
            (bike->cos_bank_angle - bike->grip * bike->sin_bank_angle);
        if (bike->cos_bank_angle * max_angle - bike->sin_bank_angle < 0.0f) {
            // ORIGINAL BUG (likely): max_angle and min_angle are still tangents here, MAX_ROLL is an angle, so atanf
            // makes 56 degrees of it, not 84. Only on ground that tilts so much sideways that the grip has no limit.
            // Probably meant was the tangent of MAX_ROLL.
            max_angle = RR_signI(bike->sin_bank_angle) * MAX_ROLL;
        }
        min_angle = bike->sin_bank_angle - bike->grip * bike->cos_bank_angle;
        min_angle /= bike->cos_bank_angle + bike->grip * bike->sin_bank_angle;
        if (bike->cos_bank_angle * min_angle - bike->sin_bank_angle > 0.0f) {
            min_angle = RR_signI(bike->sin_bank_angle) * MAX_ROLL;
        }
        if (max_angle < min_angle) {
            RR_swapF(&max_angle, &min_angle);
        }
        max_angle = atanf(max_angle);
        min_angle = atanf(min_angle);
        max_angle = RR_clampF(max_angle, 0.0f, MAX_ROLL);
        min_angle = RR_clampF(min_angle, -MAX_ROLL, 0.0f);
        bike->safe_center = RR_angleWrap(min_angle + max_angle) * 0.5f;
        bike->safe_angle = RR_angleDiff(max_angle, min_angle) * 0.5f;
    }
    turn_lean = RR_angleWrap(RR_atan2Fast(body->speed * body->speed * 0.125f, g_physics.gravity * bike->gravity_scale));
    bike->safe_angle = RR_minF(bike->safe_angle, turn_lean);
    bike->safe_angle += 0.034906585f; // 2 degrees
    bike->safe_angle = RR_maxF(bike->safe_angle, 0.4537856f); // 26 degrees
    bike->safe_angle = RR_minF(bike->safe_angle, 1.4922565f); // 85.5 degrees
    bike->max_turn_angle = 0.5235988f - bike->safe_angle; // 30 degrees
    if (bike->max_turn_angle < 0.0f) {
        bike->max_turn_angle = 0.0f;
    }
}

// Takes back half of the sideways push that hits gave a riding bike in this step, so that it isn't knocked over so
// easily.
// The counter impulse acts at the wheels, cg_height below the middle; its size allows for the turning this causes. It
// goes to impulse and ang_impulse.
void RR_bikeDampSideImpulse(Bike *bike) {
    Body *body = &bike->body;
    Vec3f impulse;
    Vec3f ang_impulse;
    f32 side_impulse;
    f32 axis_z_side;
    f32 correction;
    f32 divisor;

    if (bike->state == BIKE_STATE_RIDING) {
        side_impulse = RR_vec3Dot(&body->impulse, &bike->side_axis);
        axis_z_side = RR_vec3Dot(&body->axis_z, &bike->side_axis);
        divisor = axis_z_side * axis_z_side;
        divisor = 1.0f - divisor;
        divisor = bike->body.params.mass * bike->params.cg_height * bike->params.cg_height * divisor *
                body->params.inv_inertia.x +
            1.0f;
        correction = -side_impulse * 0.5f / divisor;
        RR_vec3Scale(&bike->side_axis, &impulse, correction);
        RR_vec3AddMaxLength(&body->impulse, &impulse, &body->impulse);
        RR_vec3Cross(&impulse, &body->axis_z, &ang_impulse);
        RR_vec3Scale(&ang_impulse, &ang_impulse, bike->params.cg_height);
        RR_vec3AddMaxLength(&body->ang_impulse, &ang_impulse, &body->ang_impulse);
    }
    RR_vec3Zero(&bike->hit_impulse);
}

// Moves the bike one physics step, after RR_bikeForces and the controls.
// The impulses and forces move the body, and the angular step for the bike's state turns it
// (RR_bikeIntegrateAngular...). RR_bikeGroundContacts puts it on the ground, then come the new state and damping. The
// step after this one is predicted (_next), with the axes, lean limits and ground for its forces. Then the timers.
// spin_angles adds up the turn about each axis while slide_timer runs; when that ends with a wheel gripping, a big
// turn counts as a stunt (its size in degrees). Last, speedometer and odometer.
void RR_bikeUpdate(Bike *bike) {
    Body *body = &bike->body;

    RR_bikeDampSideImpulse(bike);
    if (bike->state == BIKE_STATE_STOPPED) {
        if (RR_vec3Length(&bike->body.impulse) < bike->body.params.mass * 0.75f) {
            RR_vec3Zero(&bike->body.impulse);
        }
        // ORIGINAL BUG (likely): no fabsf. A push that spins a standing bike one way has to be strong enough, one the
        // other way is always thrown away, however strong. Probably meant was the size of the spin.
        if (RR_vec3Dot(&bike->normal_axis, &bike->body.ang_impulse) < body->params.inertia.z * 1.5f) {
            RR_vec3Reject(&bike->body.ang_impulse, &bike->normal_axis, &bike->body.ang_impulse);
        }
    }
    if (!RR_bodyIntegrateLinear(body) && !bike->tumbling) {
        RR_racerCrashCount(bike->racer);
        RR_bikeCrash(bike);
    }
    bike->spin_angles.z += g_frame_dt * RR_vec3Dot(&body->ang_vel, &body->axis_z);
    bike->spin_angles.y += g_frame_dt * RR_vec3Dot(&body->ang_vel, &body->axis_y);
    bike->spin_angles.x += g_frame_dt * RR_vec3Dot(&body->ang_vel, &body->axis_x);
    if (bike->state == BIKE_STATE_STOPPED) {
        if (body->speed < REST_SPEED) {
            body->flags |= BODY_FLAG_AT_REST;
        }
        if (fabsf(body->euler.x) > 0.08726646f) { // 5 degrees
            body->flags &= ~BODY_FLAG_AT_REST;
        }
    }
    // Turn it.
    switch (bike->state) {
        case BIKE_STATE_RIDING:
            if (bike->hit_hard) {
                RR_bikeIntegrateAngular(bike);
            } else if (bike->wheel[WHEEL_FRONT].sliding_fract == 0.0f &&
                       bike->wheel[WHEEL_REAR].sliding_fract == 0.0f) {
                if (body->speed > 2.0f) {
                    RR_bikeIntegrateAngularGrip(bike);
                } else {
                    RR_bikeIntegrateAngularSlow(bike);
                }
            } else {
                RR_bikeIntegrateAngularSkid(bike);
            }
            break;
        case BIKE_STATE_WHEELIE:
            RR_bikeIntegrateAngularGrip(bike);
            break;
        case BIKE_STATE_REAR_SLIDE:
        case BIKE_STATE_FRONT_SLIDE:
        case BIKE_STATE_SLIDING:
        case BIKE_STATE_BURNOUT:
            RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.98f);
            RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.98f);
            RR_bikeIntegrateAngular(bike);
            break;
        case BIKE_STATE_STOPPED:
            RR_vec3Reject(&body->ang_mom, &bike->normal_axis, &body->ang_mom);
            RR_vec3Reject(&body->ang_vel, &bike->normal_axis, &body->ang_vel);
            RR_bikeIntegrateAngular(bike);
            break;
        case 7: // no such state
        case BIKE_STATE_AIRBORNE:
        default:
            RR_bikeIntegrateAngular(bike);
            break;
    }
    // Put it on the ground.
    RR_bodyClearImpulses(body);
    RR_bikeGroundContacts(bike);
    RR_vec3Copy(&bike->body.pos, &bike->draw_pos);
    RR_bikeUpdateState(bike);
    // Damping.
    if (body->flags & BODY_FLAG_AT_REST) {
        RR_vec3Scale(&body->vel, &body->vel, 0.98f);
        RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.98f);
        RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.98f);
    }
    if (bike->tumbling) {
        if (bike->state != BIKE_STATE_AIRBORNE) {
            if (body->speed < 2.0f) {
                RR_vec3Scale(&body->vel, &body->vel, 0.98f);
                RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.98f);
                RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.98f);
            } else {
                RR_vec3Scale(&body->vel, &body->vel, 0.999f);
                RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.999f);
                RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.999f);
            }
        } else {
            RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.999f);
            RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.999f);
        }
    } else if (bike->brake_timer > 0.0f) {
        RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.98f);
        RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.98f);
    }
    if (!bike->tumbling && bike->state != BIKE_STATE_STOPPED) {
        body->flags &= ~BODY_FLAG_AT_REST;
    }
    if (bike->tumbling && bike->state != BIKE_STATE_DOWN_BODY) {
        body->flags &= ~BODY_FLAG_AT_REST;
    }
    // Where it will be after the next step, for the forces.
    if (!RR_bodyPredictLinear(body) && !bike->tumbling) {
        RR_racerCrashCount(bike->racer);
        RR_bikeCrash(bike);
    }
    RR_bodyPredictAngular(body);
    if (bike->state == BIKE_STATE_RIDING) {
        RR_bikeClampRoll(bike);
    }
    RR_bodyStepDelta(body);
    RR_bikeUpdateAxes(bike);
    RR_bikeUpdateLeanLimits(bike);
    RR_bikeClearForces(bike);
    RR_bikeFindGround(bike);
    // Leans more than 87 degrees, not in the air, a wheelie or a stoppie: it falls.
    if (fabsf(body->euler_next.x) > 1.5184364f &&
        (bike->state < BIKE_STATE_AIRBORNE || bike->state > BIKE_STATE_STOPPIE) && !bike->tumbling) {
        RR_racerCrashCount(bike->racer);
        RR_bikeCrash(bike);
    }
    // Timers.
    if (bike->tumbling) {
        bike->crash_timer += g_frame_dt;
        bike->crash_anim_timer += g_frame_dt;
    }
    if (bike->state == BIKE_STATE_AIRBORNE) {
        bike->airborne_timer += g_frame_dt;
        bike->ground_timer = 0.0f;
        bike->lean_spring_fract -= g_frame_dt * 1.25f;
        if (bike->lean_spring_fract < 0.1f) {
            bike->lean_spring_fract = 0.1f;
        }
    } else {
        bike->ground_timer += g_frame_dt;
        bike->airborne_timer = 0.0f;
        bike->lean_spring_fract += g_frame_dt * 1.5f;
        if (bike->lean_spring_fract > 1.0f) {
            bike->lean_spring_fract = 1.0f;
        }
    }
    // A slide or jump that began with the bike across its way ends when a wheel grips. More than 225 degrees (207
    // for a roll) count as a stunt.
    if (bike->slide_timer > 0.0f) {
        if (bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_ROLLING ||
            bike->wheel[WHEEL_REAR].state == WHEEL_STATE_ROLLING ||
            bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_STOPPED ||
            bike->wheel[WHEEL_REAR].state == WHEEL_STATE_STOPPED || bike->tumbling) {
            bike->slide_timer = 0.0f;
            if (!bike->tumbling) {
                if (bike->spin_angles.z > 3.926991f || bike->spin_angles.z < -3.926991f) {
                    RR_racerEventAdd(&bike->racer->events, RACER_EVENT_ROTATION, bike->racer->name,
                                     fabsf(bike->spin_angles.z) * RAD_TO_DEG);
                } else if (bike->spin_angles.y > 3.926991f || bike->spin_angles.y < -3.926991f) {
                    RR_racerEventAdd(&bike->racer->events, RACER_EVENT_ENDO, bike->racer->name,
                                     fabsf(bike->spin_angles.y) * RAD_TO_DEG);
                } else if (bike->spin_angles.x > 3.6128316f || bike->spin_angles.x < -3.6128316f) {
                    RR_racerEventAdd(&bike->racer->events, RACER_EVENT_BARREL_ROLL, bike->racer->name,
                                     fabsf(bike->spin_angles.x) * RAD_TO_DEG);
                } else {
                    RR_racerEventAdd(&bike->racer->events, RACER_EVENT_SLIDE_SAVED, bike->racer->name, 0);
                }
            }
        } else {
            bike->slide_timer += g_frame_dt;
        }
    } else if (!bike->tumbling && bike->cos_slip_angle <= 0.5566f && bike->body.speed > 4.0f) {
        bike->slide_timer = g_frame_dt;
        bike->slide_anim = g_state_frames & 1;
        RR_racerEventAdd(&bike->racer->events, RACER_EVENT_SLIDE_START, bike->racer->name, 0);
    }
    if (bike->ground_timer > 0.0f && bike->slide_timer == 0.0f) {
        RR_vec3Zero(&bike->spin_angles);
    }
    // The speed shown is that of a wheel that rolls.
    if (bike->wheel[WHEEL_FRONT].state != WHEEL_STATE_STOPPED &&
        bike->wheel[WHEEL_FRONT].state != WHEEL_STATE_ROLLING &&
        (bike->wheel[WHEEL_REAR].state == WHEEL_STATE_STOPPED ||
         bike->wheel[WHEEL_REAR].state == WHEEL_STATE_ROLLING)) {
        bike->speedometer = bike->wheel[WHEEL_REAR].omega * bike->wheel[WHEEL_REAR].radius;
    } else {
        bike->speedometer = bike->wheel[WHEEL_FRONT].omega * bike->wheel[WHEEL_FRONT].radius;
    }
    bike->odometer += g_frame_dt * bike->speedometer * bike->speed_scale;
    bike->speedometer *= bike->speed_factor;
    if (bike->speedometer < 0.0f) {
        bike->speedometer = 0.0f;
    }
}

// Brings back a player who has fallen too far behind, in races with several players (not on a circuit).
// More than 500 behind the leader, the racer is put back on the road 200 behind him, which costs 19 of the bike's
// health (at least 1 is left).
void RR_racerCatchUp(Racer *racer) {
    f32 lead;
    RacerInfo *info;

    if (g_race.is_circuit == 0) {
        lead = g_race_order[g_race.leader].dist;
        info = racer->info;
        if (500.0f < lead - g_race_order[info->order].dist &&
            RR_racerPutBack(racer, lead - 200.0f - info->node_dist, 20.0f, 1)) {
            racer->bike->health -= 19.0f;
            if (racer->bike->health <= 0.0f) {
                racer->bike->health = 1.0f;
            }
        }
    }
}

// Checks, once per step, whether a racer has to be put back on the road or is out of the race.
// First the water: water_depth grows by 0.4 a second while the bike stands or lies in it (SURFACE_WATER), otherwise it
// is 0; over 1 it crashes the bike. Put back: 5 seconds after a crash (later while the taunt button is held), after 10
// seconds in the air, off the world, 4 seconds off the path, or deep in water. Then a busted player's race is over; a
// bike with health below 0 is wrecked and out of the race, which ends when no player is left; everyone else is put
// back.
void RR_racerCheckRespawn(Racer *racer) {
    Bike *bike = racer->bike;
    s32 put_back = 0;
    f32 off_path_time = 0.0f;

    if (racer->path->off_since > 0.0f && (racer->is_cpu || (g_player_count >= 2 && !g_race.is_circuit))) {
        off_path_time = g_race.time - racer->path->off_since;
    }
    if (bike->wheel[WHEEL_FRONT].state != WHEEL_STATE_AIR &&
        bike->obj[BIKE_POINT_FRONT_WHEEL].surface == SURFACE_WATER &&
        bike->wheel[WHEEL_REAR].state == WHEEL_STATE_AIR) {
        bike->water_depth += g_frame_dt * 0.4f;
    } else if (bike->wheel[WHEEL_REAR].state != WHEEL_STATE_AIR &&
               bike->obj[BIKE_POINT_REAR_WHEEL].surface == SURFACE_WATER &&
               bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_AIR) {
        bike->water_depth += g_frame_dt * 0.4f;
    } else if (bike->wheel[WHEEL_REAR].state != WHEEL_STATE_AIR &&
               bike->obj[BIKE_POINT_REAR_WHEEL].surface == SURFACE_WATER &&
               bike->wheel[WHEEL_FRONT].state != WHEEL_STATE_AIR &&
               bike->obj[BIKE_POINT_FRONT_WHEEL].surface == SURFACE_WATER) {
        bike->water_depth += g_frame_dt * 0.4f;
    } else if (bike->tumbling && bike->state != BIKE_STATE_AIRBORNE &&
               bike->obj[BIKE_POINT_BODY].surface == SURFACE_WATER) {
        bike->water_depth += g_frame_dt * 0.4f;
    } else {
        bike->water_depth = 0.0f;
    }
    if (bike->water_depth > 1.0f && !bike->tumbling) {
        RR_racerCrashCount(racer);
        RR_bikeCrash(bike);
    }
    if (bike->crash_timer > 5.0f && !bike->extend_crash) {
        put_back = 1;
    } else if (bike->airborne_timer > 10.0f && !s_no_air_reset) {
        put_back = 1;
        // ORIGINAL BUG: the same test again, so it is never true here. No effect: the one above did it.
        // Probably another timer was meant.
    } else if (bike->airborne_timer > 10.0f && !s_no_air_reset) {
        put_back = 1;
    } else if (!bike->racer->is_cpu && (bike->off_world || bike->rider->off_world)) {
        put_back = 1;
    } else if (off_path_time > 4.0f) {
        put_back = 1;
    } else if (bike->water_depth > 0.75f) {
        put_back = 1;
    }
    if (put_back) {
        // Busted: the race is over for this player.
        if (racer->id == 0 && racer->info->busted) {
            if (racer->view >= 0) {
                g_camera_mode[racer->view] = CAMERA_MODE_ORBIT_FAST;
            }
            if (g_state == GAME_STATE_SINGLE_RACE) {
                RR_stateRequest(GAME_STATE_BUSTED_CARD);
            } else if (g_state == GAME_STATE_LEVEL_RACE) {
                RR_stateRequest(GAME_STATE_BUSTED_FINE);
            }
        } else if (bike->health < 0.0f) {
            // The bike is wrecked.
            if (racer->info->racing) {
                if (!racer->is_cpu) {
                    g_race.players_left--;
                }
                g_race.racers_left--;
                g_race.wrecked++;
                racer->info->racing = 0;
                racer->info->wrecked = 1;
                racer->race_time += (u32)(g_race.time * 100.0f);
                if (racer->view >= 0) {
                    g_camera_mode[racer->view] = CAMERA_MODE_ORBIT_FAST;
                }
                if (!racer->is_cpu && g_race.players_left == 0) {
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
        } else if (racer->info->racing) {
            RR_racerPutBack(racer, RR_racerPutBackDist(racer), 0.0f, 0);
        }
    }
}

// Automatic gears, once per step; not in the air or with a sliding rear wheel.
// Up when the engine would have as much torque in the next gear (from the two lines of RR_bikeEngineTorque) or is at
// max_rpm, down when it would not turn faster than peak_rpm in the lower one. A standing bike only shifts down. rpm
// changes with the gear's ratio, and avg_rpm gets a kick that can be heard.
void RR_bikeAutoShift(Bike *bike) {
    f32 rpm;
    f32 falling_slope;
    f32 rising_slope;
    f32 equal_torque_rpm;

    if (bike->state == BIKE_STATE_AIRBORNE || bike->wheel[WHEEL_REAR].state == WHEEL_STATE_SLIDING) {
        return;
    }
    if (bike->state == BIKE_STATE_STOPPED) {
        if (bike->params.min_gear < bike->gear) {
            rpm = bike->rpm * bike->params.gear_ratio[bike->gear - 1] / bike->params.gear_ratio[bike->gear];
            if (rpm <= bike->params.peak_rpm) {
                bike->rpm = rpm;
                bike->gear--;
            }
        }
        return;
    }
    if (bike->gear < bike->params.max_gear) {
        rising_slope = (bike->params.max_torque - bike->params.idle_torque) / (bike->params.peak_rpm - IDLE_RPM);
        falling_slope = (bike->params.redline_torque - bike->params.max_torque) /
            (bike->params.max_rpm - bike->params.peak_rpm);
        rpm = bike->rpm * bike->params.gear_ratio[bike->gear + 1] / bike->params.gear_ratio[bike->gear];
        equal_torque_rpm = (bike->params.max_torque - bike->params.idle_torque - falling_slope * bike->params.peak_rpm +
                            rising_slope * IDLE_RPM + falling_slope * bike->rpm) /
            rising_slope;
        if (equal_torque_rpm <= rpm || bike->params.max_rpm <= bike->rpm) {
            bike->rpm = rpm;
            bike->gear++;
            bike->avg_rpm += s_shift_rpm_kick;
        }
    }
    if (bike->params.min_gear < bike->gear) {
        rpm = bike->rpm * bike->params.gear_ratio[bike->gear - 1] / bike->params.gear_ratio[bike->gear];
        if (rpm <= bike->params.peak_rpm) {
            bike->avg_rpm += s_shift_rpm_kick;
            bike->rpm = rpm;
            bike->gear--;
        }
    }
}

// Controls (Racer.filter_controls) of a racer that does nothing: only the brake (R) is held; stick and throttle are 0.
// For the player's cop at the end of the race.
// UNUSED: racer (never read).
void RR_racerNoControls(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    *changed = 0;
    *held = CONTROLLER_BUTTON_R;
    *throttle = 0.0f;
    *turn = 0.0f;
    RR_vec3Zero(steer);
}

// The controls are let go, while a rider is dazed for example: no buttons and no steering, and his blow ends.
// UNUSED: throttle (never read). It stays as it is.
void RR_racerControlsRelease(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    Rider *rider = racer->rider;

    rider->attacking = 0;
    rider->can_attack = 1;
    rider->blow_live = 0;
    rider->attack_time = 0.0f;
    *changed = 0;
    *held = 0;
    *turn = 0.0f;
    RR_vec3Zero(steer);
}

// Controls (Racer.filter_controls) before the start: only weapons and blows work.
// Keeps the next-weapon and C buttons, holds the brake (R) and drops the steering.
// UNUSED: racer and throttle (never read). The engine can be revved.
void RR_racerControlsAtStart(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    *changed &= g_buttons_next_weapon | CONTROLLER_BUTTONS_C;
    *held = (*held & (g_buttons_next_weapon | CONTROLLER_BUTTONS_C)) | CONTROLLER_BUTTON_R;
    *turn = 0.0f;
    RR_vec3Zero(steer);
}

// Controls (Racer.filter_controls) after the finish, or a shortcut that ends the race: the bike rolls to a stop.
// Keeps the next-weapon, C and taunt buttons, holds the brake (R), sets the throttle to idle and limits the lean to 5
// degrees.
// UNUSED: racer (never read).
void RR_racerControlsRollOut(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    *changed &= g_buttons_next_weapon | (CONTROLLER_BUTTONS_C | RACE_BUTTON_TAUNT);
    *held = (*held & (g_buttons_next_weapon | (CONTROLLER_BUTTONS_C | RACE_BUTTON_TAUNT))) | CONTROLLER_BUTTON_R;
    *throttle = IDLE_RPM;
    *turn = 0.0f;
    steer->x = RR_clampF(steer->x, -0.08726646f, 0.08726646f);
    steer->y = 0.0f;
    steer->z = 0.0f;
}

// Controls (Racer.filter_controls) of a cop who waits by the road with his engine off.
// Only the C buttons work and the brake (R) is held. When the first racer has passed him (by distance along the track)
// it turns the engine on and takes itself out.
// UNUSED: throttle (never read).
void RR_racerControlsWaitForLeader(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    if (g_race_order[0].dist > g_race_order[racer->info->order].dist) {
        racer->filter_controls = 0;
        racer->bike->engine_off = 0;
    }
    *changed &= CONTROLLER_BUTTONS_C;
    *held = (*held & CONTROLLER_BUTTONS_C) | CONTROLLER_BUTTON_R;
    *turn = 0.0f;
    RR_vec3Zero(steer);
}

// Reads a player's controller: *changed and *held get the buttons, *throttle an engine speed, *turn and *steer angles.
// The stick has a dead zone of 5 and counts up to 50 beyond it. steer->x is the lean, within the bike's safe range
// (less than half of it when not simply riding); *turn turns the front wheel, up to max_turn_angle; steer->y and z are
// pitch and yaw in the air, up to 38 degrees. On a crashed bike only the buttons are read.
void RR_racerPlayerControls(Racer *racer, u16 *changed, u16 *held, f32 *throttle, f32 *turn, Vec3f *steer) {
    Bike *bike = racer->bike;
    f32 x;
    f32 y;
    f32 stick;

    *changed = g_controller_changed[racer->port];
    *held = g_controller_buttons[racer->port];
    if (bike->tumbling) {
        *throttle = 0.0f;
        *turn = 0.0f;
        RR_vec3Zero(steer);
        return;
    }
    stick = g_stick_x[racer->port];
    if (5.0f < stick) {
        x = stick - 5.0f;
    } else {
        x = 0.0f;
        if (stick < -5.0f) {
            x = stick + 5.0f;
        }
    }
    stick = g_stick_y[racer->port];
    if (5.0f < stick) {
        y = stick - 5.0f;
    } else {
        y = 0.0f;
        if (stick < -5.0f) {
            y = stick + 5.0f;
        }
    }
    x = RR_clampF(x, -50.0f, 50.0f);
    y = RR_clampF(y, -50.0f, 50.0f);
    bike->stick_pitch = (y + 50.0f) * 0.01f;
    if (*held & RACE_BUTTON_THROTTLE) {
        *throttle = bike->params.max_rpm;
    } else {
        *throttle = 0.0f;
    }
    if (x == 0.0f) {
        steer->x = bike->safe_center * 0.15f;
    } else if (bike->state != BIKE_STATE_RIDING) {
        steer->x = bike->safe_center + x * 0.02f * 0.45f * bike->safe_angle;
    } else {
        steer->x = bike->safe_center + x * 0.02f * bike->safe_angle;
    }
    *turn = x * 0.02f * bike->max_turn_angle;
    // Up to 38 degrees, for turning in the air.
    steer->y = y * 0.02f * 0.6632251f;
    steer->z = -x * 0.02f * 0.6632251f;
}

// Applies a racer's controls to its bike (Racer.apply_controls), between RR_bikeForces and RR_bikeUpdate.
// throttle moves desired_rpm, the gears shift, and the held buttons run brake_timer, wheelie_timer (a wheelie starts
// above speed 6) and extend_crash. Critically damped springs then turn the body, through its torque: in the air to
// steer's pitch and yaw and to roll 0, otherwise to the lean steer->x; how strong that spring is depends on the state,
// the level and whether the rider is dazed. Last the rider's blows (RR_riderAttackControls), or on a crashed bike the
// next-weapon button (g_buttons_next_weapon), which picks the next weapon he has.
void RR_bikeApplyControls(Racer *racer, u16 changed, u16 held, f32 throttle, f32 turn, Vec3f *steer) {
    Bike *bike = racer->bike;
    Body *body = &bike->body;
    Vec3f force;
    Vec3f torque;
    f32 spring;
    f32 damping;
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

    bike->desired_rpm = bike->desired_rpm * 0.75f + throttle * 0.25f;
    if (bike->params.max_rpm < bike->desired_rpm) {
        bike->desired_rpm = bike->params.max_rpm;
    }
    if (bike->auto_shift) {
        RR_bikeAutoShift(bike);
    }
    if (bike->params.max_rpm * 1.25f < bike->rpm) {
        bike->rpm = bike->params.max_rpm * 1.25f;
    }
    if (held & g_buttons_brake) {
        bike->brake_timer += g_frame_dt;
    } else {
        bike->brake_timer = 0.0f;
    }
    if (held & RACE_BUTTON_TAUNT) {
        bike->extend_crash = 1;
    } else {
        bike->extend_crash = 0;
    }
    bike->turn_angle += (turn - bike->turn_angle) * 0.15f;
    bike->desired_roll = steer->x;
    if (bike->wheelie_timer > 0.0f) {
        bike->wheelie_timer += g_frame_dt;
        if (bike->wheelie_timer > 0.15f && !(held & RACE_BUTTON_WHEELIE)) {
            bike->wheelie_timer = 0.0f;
        }
    } else if ((held & RACE_BUTTON_WHEELIE) && body->speed > 6.0f && bike->state == BIKE_STATE_RIDING) {
        bike->wheelie_timer = g_frame_dt;
        RR_racerEventAdd(&bike->racer->events, RACER_EVENT_WHEELIE, bike->racer->name, 0);
        bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_AIR;
        bike->new_state = BIKE_STATE_WHEELIE;
    }
    if ((bike->state != BIKE_STATE_RIDING && bike->state != BIKE_STATE_WHEELIE) || body->speed < 6.0f) {
        bike->wheelie_timer = 0.0f;
    }
    // In the air.
    if (bike->state == BIKE_STATE_AIRBORNE && !bike->tumbling) {
        spring = bike->params.air_pitch_spring;
        damping = 2.0f * sqrtf(spring * body->params.inertia.y);
        pitch_vel = RR_vec3Dot(&body->ang_vel, &body->axis_y);
        diff_pitch = body->euler.y - steer->y;
        pitch_torque = -spring * diff_pitch - damping * pitch_vel;
        body->torque.x += pitch_torque * body->axis_y.x;
        body->torque.y += pitch_torque * body->axis_y.y;
        body->torque.z += pitch_torque * body->axis_y.z;
        spring = bike->params.air_yaw_spring;
        damping = 2.0f * sqrtf(spring * body->params.inertia.z);
        yaw_vel = body->ang_vel.z;
        diff_yaw = RR_angleDiff(body->euler.z, RR_angleWrap(RR_atan2Fast(body->vel.y, body->vel.x)) + steer->z);
        yaw_torque = -spring * diff_yaw - damping * yaw_vel;
        body->torque.z += yaw_torque;
        spring = bike->params.air_roll_spring;
        damping = 2.0f * sqrtf(spring * body->params.inertia.x);
        roll_vel = RR_vec3Dot(&body->ang_vel, &body->axis_x);
        bike->desired_roll = 0.0f;
        diff_roll = body->euler.x - bike->desired_roll;
        roll_torque = -spring * diff_roll - damping * roll_vel;
        body->torque.x += roll_torque * body->axis_x.x;
        body->torque.y += roll_torque * body->axis_x.y;
        body->torque.z += roll_torque * body->axis_x.z;
    }
    if (!bike->tumbling) {
        // Lean: how strong the spring is depends on the state and the level, and it is weak while the rider is blinded
        // or stunned.
        switch (bike->state) {
            case BIKE_STATE_STOPPED:
            case BIKE_STATE_RIDING:
                spring = 3600.0f;
                break;
            case BIKE_STATE_REAR_SLIDE:
            case BIKE_STATE_FRONT_SLIDE:
            case BIKE_STATE_BURNOUT:
            case BIKE_STATE_WHEELIE:
            case BIKE_STATE_STOPPIE:
                spring = 1800.0f;
                break;
            case BIKE_STATE_SLIDING:
                spring = 900.0f;
                break;
            case 7: // no such state
            case BIKE_STATE_AIRBORNE:
            case BIKE_STATE_WHEELIE_SLIDE:
            case BIKE_STATE_STOPPIE_SLIDE:
            case BIKE_STATE_DOWN_BODY:
            case BIKE_STATE_DOWN_FRONT:
            case BIKE_STATE_DOWN_REAR:
            default:
                spring = 0.0f;
                break;
        }
        if (!bike->tumbling && body->speed <= 2.0f) {
            spring += 500.0f;
        }
        spring *= 1.2005999f;
        spring *= s_lean_spring_air[g_speed_class] +
            (1.0f - s_lean_spring_air[g_speed_class]) * bike->lean_spring_fract;
        spring *= s_lean_spring_scale[g_speed_class];
        if (bike->rider->blind_time > 0.0f || bike->rider->stun_time > 0.0f) {
            spring *= 0.25f;
        }
        damping = 2.0f * sqrtf(spring * body->params.inertia.x);
        roll_vel = RR_vec3Dot(&body->ang_vel, &body->axis_x);
        diff_roll = body->euler.x - bike->desired_roll;
        roll_torque = -spring * diff_roll - damping * roll_vel;
        // The wheels stay where they are: the body goes to the side as it leans.
        RR_vec3Scale(&body->axis_x, &torque, roll_torque);
        RR_vec3Add(&body->torque, &torque, &body->torque);
        inertia = body->params.inertia.x;
        RR_vec3Scale(&torque, &torque, bike->params.cg_height * (body->params.mass / inertia));
        RR_vec3Cross(&torque, &body->axis_z, &force);
        RR_vec3Scale(&bike->side_axis, &force, RR_vec3Dot(&force, &bike->side_axis));
        RR_vec3Add(&body->force, &force, &body->force);
    }
    if (!bike->tumbling) {
        RR_riderAttackControls(racer, held, changed, steer->x);
    } else if (held & changed & g_buttons_next_weapon) {
        bike->rider->weapon_selected++;
        while (bike->weapon_count[bike->rider->weapon_selected] == 0) {
            bike->rider->weapon_selected++;
            if (bike->rider->weapon_selected >= (u32)WEAPON_COUNT) {
                bike->rider->weapon_selected = WEAPON_HANDS;
                break;
            }
        }
        RR_sfxWeaponSelect(bike->rider->weapon_selected);
    }
}

// Works out what a wheel's tire holds in this step, after the contact forces.
// A sliding wheel may grip again (RR_bikeWheelSlideEnd), a rolling or standing one gets RR_bikeWheelRollForces; in the
// air slide_timer runs down. Ends a jam when jam_timer is over 7, which is after 3.5 seconds (see ORIGINAL BUG in
// RR_bikeWheelUpdateState).
void RR_bikeWheelUpdateGrip(Bike *bike, BikeWheel *wheel) {
    if (wheel->jammed) {
        wheel->jam_timer += g_frame_dt;
        if (7.0f < wheel->jam_timer) {
            wheel->jammed = 0;
            wheel->jam_timer = 0.0f;
        }
    }
    if (wheel->new_state != WHEEL_STATE_AIR) {
        if (wheel->state == WHEEL_STATE_SLIDING) {
            RR_bikeWheelSlideEnd(bike, wheel);
        } else if (wheel->state == WHEEL_STATE_STOPPED || wheel->state == WHEEL_STATE_ROLLING) {
            RR_bikeWheelRollForces(bike, wheel);
        }
    }
    if (wheel->state == WHEEL_STATE_AIR) {
        wheel->slide_timer -= g_frame_dt;
        if (wheel->slide_timer < 0.0f) {
            wheel->slide_timer = 0.0f;
        }
    }
}

// Puts a bike on the ground at pos, facing yaw (radians), moving at the given speed.
// Finds the ground under both wheels (height 0 if there is none) and gets the body's height and pitch from it. Then
// sets the speed of body and wheels, rolling or stopped, copies all that to the _next values, and shifts up until the
// engine isn't over max_rpm. Used after RR_bikeReset or RR_bikeInit.
void RR_bikePlace(Bike *bike, Vec2f *pos, f32 yaw, f32 speed) {
    Body *body = &bike->body;
    f32 cos_yaw;
    f32 sin_yaw;
    f32 front_ground_z;
    f32 rear_ground_z;
    Obj obj;
    Vec3f euler;
    Vec4f quat;

    // Where the wheels are, seen from above.
    body->euler.x = 0.0f;
    body->euler.y = 0.0f;
    body->euler.z = yaw;
    cos_yaw = __cosf(yaw);
    sin_yaw = __sinf(yaw);
    body->pos.x = pos->x;
    body->pos.y = pos->y;
    bike->wheel[WHEEL_FRONT].arm.x = bike->params.wheelbase * 0.5f;
    bike->wheel[WHEEL_FRONT].arm.y = 0.0f;
    bike->wheel[WHEEL_FRONT].arm.z = -bike->params.cg_height;
    bike->wheel[WHEEL_REAR].arm.x = -bike->params.wheelbase * 0.5f;
    bike->wheel[WHEEL_REAR].arm.y = 0.0f;
    bike->wheel[WHEEL_REAR].arm.z = -bike->params.cg_height;
    bike->wheel[WHEEL_REAR].pos.x = body->pos.x + bike->wheel[WHEEL_REAR].arm.x * cos_yaw -
        bike->wheel[WHEEL_REAR].arm.y * sin_yaw;
    bike->wheel[WHEEL_REAR].pos.y = body->pos.y + bike->wheel[WHEEL_REAR].arm.y * cos_yaw +
        bike->wheel[WHEEL_REAR].arm.x * sin_yaw;
    bike->wheel[WHEEL_FRONT].pos.x = body->pos.x + bike->wheel[WHEEL_FRONT].arm.x * cos_yaw -
        bike->wheel[WHEEL_FRONT].arm.y * sin_yaw;
    bike->wheel[WHEEL_FRONT].pos.y = body->pos.y + bike->wheel[WHEEL_FRONT].arm.y * cos_yaw +
        bike->wheel[WHEEL_FRONT].arm.x * sin_yaw;

    // The ground below them.
    RR_objInit(&obj);
    obj.x = bike->wheel[WHEEL_REAR].pos.x * POS_TO_OBJ;
    obj.y = bike->wheel[WHEEL_REAR].pos.y * POS_TO_OBJ;
    obj.z = -1000.0f;
    if (RR_objUpdateGround(&obj)) {
        rear_ground_z = obj.z * OBJ_TO_POS;
        bike->rear_ground_z = rear_ground_z;
    } else {
        rear_ground_z = 0.0f;
        bike->off_world = 1;
        bike->rear_ground_z = rear_ground_z;
        bike->wheel[WHEEL_REAR].pos.z = bike->wheel[WHEEL_REAR].hit_radius;
    }
    obj.x = bike->wheel[WHEEL_FRONT].pos.x * POS_TO_OBJ;
    obj.y = bike->wheel[WHEEL_FRONT].pos.y * POS_TO_OBJ;
    obj.z = -1000.0f;
    if (bike->off_world == 0 && RR_objUpdateGround(&obj)) {
        front_ground_z = obj.z * OBJ_TO_POS;
    } else {
        rear_ground_z = front_ground_z = 0.0f;
        bike->off_world = 1;
        bike->wheel[WHEEL_FRONT].pos.z = bike->wheel[WHEEL_FRONT].hit_radius;
        bike->rear_ground_z = front_ground_z;
        bike->wheel[WHEEL_REAR].pos.z = bike->wheel[WHEEL_REAR].hit_radius;
    }
    bike->wheel[WHEEL_REAR].pos_next.z = bike->wheel[WHEEL_REAR].pos.z = rear_ground_z +
        bike->wheel[WHEEL_REAR].hit_radius;
    bike->wheel[WHEEL_FRONT].pos_next.z = bike->wheel[WHEEL_FRONT].pos.z = front_ground_z +
        bike->wheel[WHEEL_FRONT].hit_radius;
    body->pos.z = (front_ground_z + rear_ground_z) * 0.5f;
    body->pos.z += bike->params.cg_height;

    // The pitch that puts both wheels on it.
    body->euler.x = 0.0f;
    body->euler.y = bike->terrain_pitch = -RR_angleWrap(
        RR_atan2Fast(front_ground_z - rear_ground_z, bike->params.wheelbase));
    body->euler.z = yaw;
    euler.x = 0.0f;
    euler.y = bike->terrain_pitch;
    euler.z = yaw;
    RR_eulerToQuat(&euler, &quat);
    RR_vec4Copy(&quat, &body->quat);
    RR_quatNormalize(&body->quat, &body->quat);
    RR_quatToAxes(&body->quat, &body->axis_x, &body->axis_y, &body->axis_z);
    RR_axesToEuler(&body->axis_x, &body->axis_y, &body->axis_z, &body->euler);
    RR_vec4Copy(&body->quat, &body->quat_next);

    // Its speed, and the wheels turning with it.
    body->speed = speed;
    body->vel.x = speed * body->axis_x.x;
    body->vel.y = speed * body->axis_x.y;
    body->vel.z = speed * body->axis_x.z;
    RR_vec3Copy(&body->vel, &bike->wheel[WHEEL_FRONT].vel);
    RR_vec3Copy(&body->vel, &bike->wheel[WHEEL_REAR].vel);
    // ORIGINAL BUG: vel_next is only set further down, so the wheels get an old value here. No effect:
    // RR_bikeUpdateAxes works out the wheels' vel_next again below. Meant was vel.
    RR_vec3Copy(&body->vel_next, &bike->wheel[WHEEL_FRONT].vel_next);
    RR_vec3Copy(&body->vel_next, &bike->wheel[WHEEL_REAR].vel_next);
    bike->wheel[WHEEL_FRONT].speed_next = speed;
    bike->wheel[WHEEL_REAR].speed_next = speed;
    bike->speed_scale = 1.0f;
    bike->gravity_scale = 1.0f;
    bike->wheel[WHEEL_FRONT].omega = speed / bike->wheel[WHEEL_FRONT].radius;
    bike->wheel[WHEEL_REAR].omega = speed / bike->wheel[WHEEL_REAR].radius;
    if (0.0f < speed) {
        bike->wheel[WHEEL_FRONT].state = WHEEL_STATE_ROLLING;
        bike->wheel[WHEEL_REAR].state = WHEEL_STATE_ROLLING;
        bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_ROLLING;
        bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_ROLLING;
        bike->state = BIKE_STATE_RIDING;
        bike->new_state = BIKE_STATE_RIDING;
        body->flags = 0;
    } else {
        bike->wheel[WHEEL_FRONT].state = WHEEL_STATE_STOPPED;
        bike->wheel[WHEEL_REAR].state = WHEEL_STATE_STOPPED;
        bike->wheel[WHEEL_FRONT].new_state = WHEEL_STATE_STOPPED;
        bike->wheel[WHEEL_REAR].new_state = WHEEL_STATE_STOPPED;
        bike->state = BIKE_STATE_STOPPED;
        bike->new_state = BIKE_STATE_STOPPED;
        body->flags = BODY_FLAG_AT_REST;
    }
    // The next step starts from the same.
    RR_vec3Zero(&body->ang_vel);
    RR_vec3Zero(&body->ang_mom);
    RR_vec3Zero(&body->ang_vel_next);
    RR_vec3Copy(&body->vel, &body->vel_next);
    body->speed_next = body->speed;
    RR_vec3Copy(&body->pos, &body->pos_next);
    RR_vec3Copy(&body->euler, &body->euler_next);
    RR_vec3Copy(&body->axis_x, &body->axis_x_next);
    RR_vec3Copy(&body->axis_y, &body->axis_y_next);
    RR_vec3Copy(&body->axis_z, &body->axis_z_next);
    RR_vec3Zero(&bike->wheel_force);
    RR_bikeUpdateAxes(bike);
    RR_bodyClearForces(body);
    RR_bodyClearImpulses(body);

    // The gear for this speed.
    bike->rpm = bike->params.reduction * bike->params.gear_ratio[bike->gear] * bike->wheel[WHEEL_REAR].omega *
        RAD_TO_RPM;
    while (bike->gear < bike->params.max_gear && bike->params.max_rpm < bike->rpm) {
        bike->gear++;
        bike->rpm = bike->params.reduction * bike->params.gear_ratio[bike->gear] * bike->wheel[WHEEL_REAR].omega *
            RAD_TO_RPM;
    }
    bike->avg_rpm = bike->rpm;
    RR_vec3Copy(&bike->body.pos, &bike->draw_pos);
}
