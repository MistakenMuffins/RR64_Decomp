// Racer controls and prediction helpers (0x8004EAD0 - 0x8004F640): RR_racerRunControls runs a
// racer's two control hooks (change the controls, then apply them); the rest are small helpers
// on per-racer tables indexed by Racer.id: a smoothed speed along the bike's heading
// (s_smooth_speed), a smoothed 2D acceleration (s_smooth_accel), predicted positions after t seconds,
// and track-distance differences between two racers. RR_cpuDrive is the computer riders' driving.
#include "common.h"
#include "ultra.h"
#include "ai/cpu.h"
#include "ai/fight.h"
#include "ai/lane.h"
#include "ai/pace.h"
#include "ai/path.h"
#include "ai/racer.h"
#include "ai/route.h"
#include "ai/track_roads.h"
#include "audio/sound.h"
#include "core/bezier2.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/video.h"
#include "physics/bike.h"
#include "physics/body.h"
#include "race/race_event.h"

static f32 s_speed_smooth_time = 2.0f;      // seconds
static f32 s_accel_smooth_time = 0.3f;

// By Racer.id.
static s16 s_stuck_checks[MAX_RACERS];
static f32 s_smooth_speed[MAX_RACERS];
static Vec2f s_smooth_accel[MAX_RACERS];

void RR_racerSmoothAccel(Vec2f *out, Racer *racer);
void RR_racerPredictPos(Racer *racer, Vec2f *out, f32 t);
s32 RR_cpuIsStuck(Racer *racer);
void RR_racerSmoothAccelUpdate(Racer *racer);

// Racer.update of a computer rider after the finish: starts from controls that are all let go; one hook changes
// them, the other applies them.
void RR_racerRunControls(Racer *racer) {
    Vec3f steer;
    u16 changed;
    u16 held;
    f32 throttle;
    f32 turn;

    changed = held = 0;
    throttle = turn = 0.0f;
    RR_bikeSoundsUpdate(racer->bike);
    RR_vec3Zero(&steer);
    if (racer->filter_controls != NULL) {
        racer->filter_controls(racer, &changed, &held, &throttle, &turn, &steer);
    }
    racer->apply_controls(racer, changed, held, throttle, turn, &steer);
}

// Drives a computer rider: follows the track path, leans towards the wanted offset
// (CpuState.wanted_offset) and works out the buttons and throttle.
void RR_cpuDrive(Racer *racer) {
    Vec3f steer;
    Vec2f ahead;            // where the bike will be in 0.24 s, and its place on the path (the _ahead ones)
    Vec2f out;
    Vec2f out_ahead;
    u16 held = 0;
    u16 pressed = 0;
    s32 new_seg;
    f32 offset;
    f32 t;
    s32 seg_ahead;
    f32 offset_ahead;
    f32 t_ahead;
    f32 throttle;
    f32 turn;
    Bike *bike = racer->bike;
    Rider *rider = racer->rider;
    DriveStyle *drive = racer->drive_style;
    PathPos *path = racer->path;
    CpuState *cpu = racer->cpu;
    PathSeg *segment;
    s32 seg;
    f32 old_offset = path->offset;
    f32 radius;
    f32 corner_force;
    f32 error;
    f32 stiffness;
    f32 max_error;
    f32 safe_angle;
    f32 safe_center;
    f32 lean;

    RR_bikeSoundsUpdate(bike);
    RR_racerSmoothSpeedUpdate(racer);
    RR_racerSmoothAccelUpdate(racer);
    if (g_clock > cpu->cruise_time) {
        cpu->cruise_offset = RR_cpuRandOffset(racer);
        cpu->cruise_time = g_clock + 15.0f + RR_randF(10.0f);
    }
    // every 64 frames, each racer on a frame of its own
    if ((g_state_frames & 0x3F) == racer->id * 2 && racer->bike->tumbling == 0 && RR_cpuIsStuck(racer)) {
        RR_racerCrashCount(racer);
        RR_bikeCrash(bike);
    }

    // its place on the path; one that lost the path looks for it every 28 frames
    if (0.0f <= path->off_since) {
        if (g_state_frames % 28 != racer->id * 2) {
            return;
        }
        seg = RR_racerFindNode(racer);
        if (seg != -1) {
            new_seg = seg;
            RR_vec3ToVec2(&bike->level_side, &path->normal);
            if (!RR_pathCross(racer, (Vec2f *)&rider->body.pos, &new_seg, &path->offset, &path->t, &out,
                              &path->normal)) {
                return;
            }
            if (!RR_racerTrackUpdate(racer)) {
                return;
            }
            path->seg = new_seg;
            path->off_since = -1.0f;
        }
    } else {
        new_seg = path->seg;
        if (!RR_pathCross(racer, (Vec2f *)&rider->body.pos, &new_seg, &offset, &t, &out, &path->normal)
            || !RR_racerTrackUpdate(racer)) {
            RR_racerLeavePath(racer);
            return;
        }
        path->seg = new_seg;
        path->offset = offset;
        path->t = t;
    }
    racer->status->side_speed = (path->offset - old_offset) * g_frame_rate;
    RR_racerPredictPos(racer, &ahead, 0.24f);
    seg_ahead = path->seg;
    if (!RR_pathCross(racer, &ahead, &seg_ahead, &offset_ahead, &t_ahead, &out_ahead, &path->normal_ahead)) {
        RR_racerLeavePath(racer);
        return;
    }

    // how far to lean: for the bend ahead, and like a damped spring towards the wanted offset
    RR_cpuPickOffset(racer);
    segment = &g_path_segs[seg_ahead];
    radius = -RR_bezier2Radius(SEG_CURVE(segment), t_ahead);
    max_error = drive->max_error;
    error = RR_clampF(path->offset - cpu->wanted_offset, -max_error, max_error);
    if (radius != 0.0f) {
        corner_force = bike->body.params.mass * bike->body.speed * bike->body.speed / radius;
    } else {
        corner_force = 0.0f;
    }
    corner_force *= 1.2f;
    stiffness = cpu->steer_stiffness;
    lean = atanf((corner_force
                  - (-stiffness * -error
                     - 2.0f * sqrtf(stiffness * bike->body.params.mass)
                         * (bike->body.vel.x * path->normal.x + bike->body.vel.y * path->normal.y)))
        / (bike->body.params.mass * (bike->gravity_scale * 0.95f + 0.05f) * g_physics.gravity));
    safe_angle = bike->safe_angle;
    safe_center = bike->safe_center;
    lean = RR_clampF(lean, -safe_angle + safe_center, safe_angle + safe_center);
    if ((bike->wheel[WHEEL_REAR].state == WHEEL_STATE_SLIDING
            || drive->rear_slip_limit * bike->wheel[WHEEL_REAR].max_sin_slip_angle < bike->sin_slip_angle)
        && (bike->wheel[WHEEL_FRONT].state == WHEEL_STATE_SLIDING
            || drive->front_slip_limit * bike->wheel[WHEEL_FRONT].max_sin_slip_angle < bike->sin_slip_angle)) {
        // both wheels short of grip: less and less lean
        cpu->slip_time += g_frame_dt;
        if (lean < 0.0f) {
            lean = RR_clampF(lean + cpu->slip_time, -3.1415927f, 0.0f);
        } else {
            lean = RR_clampF(lean - cpu->slip_time, 0.0f, 3.1415927f);
        }
    } else {
        cpu->slip_time = 0.0f;
    }
    cpu->wanted_lean = lean;
    if (g_race_order[g_race.leader].racer != NULL) {
        cpu->lead_player = g_race_order[g_race.leader].racer;
    }

    // the buttons and the throttle
    RR_cpuSetThrottle(racer, path->seg, path->t, &held, &throttle);
    RR_cpuAttack(racer, &held);
    held ^= cpu->flip_buttons;
    cpu->flip_buttons = 0;
    pressed = held & (held ^ cpu->held_buttons);
    cpu->held_buttons = held;
    if (held & CONTROLLER_BUTTON_B) {
        pressed |= CONTROLLER_BUTTON_B;
    }
    steer.y = 0.0f;
    steer.z = 0.0f;
    steer.x = lean;
    turn = 0.0f;
    if (racer->filter_controls != NULL) {
        racer->filter_controls(racer, &pressed, &held, &throttle, &turn, &steer);
    }
    if (racer->rider->daze_timer != 0.0f) {
        RR_racerControlsRelease(racer, &pressed, &held, &throttle, &turn, &steer);
    }
    racer->apply_controls(racer, pressed, held, throttle, turn, &steer);
}

// Where the bike will be after t seconds (x and y), with the smoothed acceleration.
void RR_racerPredictPos(Racer *racer, Vec2f *out, f32 t) {
    Bike *bike = racer->bike;
    Vec2f accel;

    RR_racerSmoothAccel(&accel, racer);
    out->x = bike->body.pos.x + t * bike->body.vel.x + t * accel.x * 0.5f;
    out->y = bike->body.pos.y + t * bike->body.vel.y + t * accel.y * 0.5f;
}

// The same for a point that moves with the bike.
void RR_racerPredictPoint(Racer *racer, Vec3f *in, f32 t, Vec3f *out) {
    Bike *bike = racer->bike;
    Vec2f accel;

    RR_racerSmoothAccel(&accel, racer);
    out->x = in->x + t * bike->body.vel.x + t * accel.x * 0.5f;
    out->y = in->y + t * bike->body.vel.y + t * accel.y * 0.5f;
    out->z = in->z + t * bike->body.vel.z + t * bike->body.accel.z;
}

// Speed along the bike's heading.
f32 RR_racerForwardSpeed(Racer *racer) {
    Bike *bike = racer->bike;

    return RR_vec3Dot(&bike->forward_axis, &bike->body.vel);
}

// How far a is ahead of b along the track.
f32 RR_racerGap(Racer *a, Racer *b) {
    return g_race_order[a->info->order].dist - g_race_order[b->info->order].dist;
}

// How far b is to the right of a.
f32 RR_racerSideGap(Racer *a, Racer *b) {
    return b->status->offset - a->status->offset;
}

// How much of b goes along a.
f32 RR_vec2Along(Vec2f *a, Vec2f *b) {
    return (a->x * b->x + a->y * b->y) / RR_vec2Length(a);
}

// 1 after three checks in a row off the road and its shoulders with the smoothed speed below 11.18 (25 mph).
s32 RR_cpuIsStuck(Racer *racer) {
    f32 offset = racer->status->offset;

    if (racer->cpu->left_shoulder < offset && offset < racer->cpu->right_shoulder) {
        return 0;
    }
    if (s_smooth_speed[racer->id] < 11.17575f) {
        s_stuck_checks[racer->id]++;
    } else {
        s_stuck_checks[racer->id] = 0;
    }
    if (s_stuck_checks[racer->id] >= 3) {
        s_stuck_checks[racer->id] = 0;
        return 1;
    }
    return 0;
}

// Nothing calls it.
f32 RR_racerSmoothSpeed(Racer *racer) {
    return s_smooth_speed[racer->id];
}

void RR_racerSmoothSpeedReset(Racer *racer) {
    s_smooth_speed[racer->id] = 0.0f;
}

// Smooths the speed over s_speed_smooth_time seconds.
void RR_racerSmoothSpeedUpdate(Racer *racer) {
    f32 frames = RR_clampF(s_speed_smooth_time * g_frame_rate, 1.0f, 10000.0f);
    f32 speed = RR_racerForwardSpeed(racer);

    s_smooth_speed[racer->id] = (frames - 1.0f) * s_smooth_speed[racer->id] / frames + speed / frames;
}

void RR_racerSmoothAccel(Vec2f *out, Racer *racer) {
    RR_vec2Copy(&s_smooth_accel[racer->id], out);
}

void RR_racerSmoothAccelReset(Racer *racer) {
    s_smooth_accel[racer->id].x = 0.0f;
    s_smooth_accel[racer->id].y = 0.0f;
}

// Smooths the acceleration over s_accel_smooth_time seconds.
void RR_racerSmoothAccelUpdate(Racer *racer) {
    f32 frames = RR_clampF(s_accel_smooth_time * g_frame_rate, 1.0f, 10000.0f);
    f32 old_weight = frames - 1.0f;

    s_smooth_accel[racer->id].x = old_weight * s_smooth_accel[racer->id].x / frames
        + racer->bike->body.accel.x / frames;
    s_smooth_accel[racer->id].y = old_weight * s_smooth_accel[racer->id].y / frames
        + racer->bike->body.accel.y / frames;
}
