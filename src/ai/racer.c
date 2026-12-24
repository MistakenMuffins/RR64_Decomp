// Racer controls and prediction helpers (0x8004EAD0 - 0x8004F640): RR_racerRunControls runs a
// racer's two control hooks (change the controls, then apply them); the rest are small helpers
// on per-racer tables indexed by Racer.id: a smoothed speed along the bike's heading
// (s_smooth_speed), a smoothed 2D acceleration (s_smooth_accel), predicted positions after t seconds,
// and track-distance differences between two racers. RR_cpuDrive is the computer riders' driving.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "racer.h"
#include "path.h"

extern f32 g_clock;
extern u32 g_state_frames;
extern s16 s_stuck_checks[];
extern f32 s_smooth_speed[];
extern Vec2f s_smooth_accel[];
extern f32 s_speed_smooth_time;
extern f32 s_accel_smooth_time;

void RR_bikeSoundsUpdate(Bike *k);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
f32 RR_vec2Length(Vec2f *v);
f32 RR_clampF(f32 x, f32 min, f32 max);
void RR_racerSmoothAccel(Vec2f *out, Racer *r);
f32 RR_racerForwardSpeed(Racer *r);
void RR_vec3ToVec2(Vec3f *src, Vec2f *dst);
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t);
f32 RR_randF(f32 max);
void RR_bikeCrash(Bike *k);
void RR_racerControlsRelease(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void RR_racerPredictPos(Racer *r, Vec2f *out, f32 t);
s32 RR_cpuIsStuck(Racer *r);
void RR_racerSmoothSpeedUpdate(Racer *r);
void RR_racerSmoothAccelUpdate(Racer *r);
s32 RR_pathCross(Racer *r, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void RR_racerLeavePath(Racer *r);
s32 RR_racerTrackUpdate(Racer *r);
void RR_cpuPickOffset(Racer *r);
f32 RR_cpuRandOffset(Racer *r);
void RR_cpuAttack(Racer *r, u16 *held);
void RR_cpuSetThrottle(Racer *r, s32 seg, f32 t, u16 *held, f32 *throttle);
s32 RR_racerFindNode(Racer *r);
void RR_racerCrashCount(Racer *r);
f32 atanf(f32 x);

void RR_racerRunControls(Racer *r) {
    Vec3f v;
    u16 a;
    u16 b;
    f32 c;
    f32 d;

    a = b = 0;
    c = d = 0.0f;
    RR_bikeSoundsUpdate(r->bike);
    RR_vec3Zero(&v);
    if (r->filter_controls != NULL) {
        r->filter_controls(r, &a, &b, &c, &d, &v);
    }
    r->apply_controls(r, a, b, c, d, &v);
}

// Drives a computer rider: follows the track path, leans towards the wanted offset
// (CpuState.wanted_offset) and works out the buttons and throttle.
void RR_cpuDrive(Racer *r) {
    Vec3f steer;
    Vec2f p;
    Vec2f out;
    Vec2f out2;
    u16 held = 0;
    u16 pressed = 0;
    s32 idx;
    f32 dist;
    f32 t;
    s32 idx2;
    f32 dist2;
    f32 t2;
    f32 throttle;
    f32 brake;
    Bike *bk = r->bike;
    Rider *rd = r->rider;
    DriveStyle *drive = r->drive_style;
    PathPos *path = r->path;
    CpuState *cpu = r->cpu;
    PathSeg *s;
    s32 seg;
    f32 old = path->offset;
    f32 radius;
    f32 force;
    f32 x;
    f32 k;
    f32 a;
    f32 b;
    f32 lean;

    RR_bikeSoundsUpdate(bk);
    RR_racerSmoothSpeedUpdate(r);
    RR_racerSmoothAccelUpdate(r);
    if (g_clock > cpu->cruise_time) {
        cpu->cruise_offset = RR_cpuRandOffset(r);
        cpu->cruise_time = g_clock + 15.0f + RR_randF(10.0f);
    }
    if ((g_state_frames & 0x3F) == r->id * 2 && r->bike->tumbling == 0 && RR_cpuIsStuck(r)) {
        RR_racerCrashCount(r);
        RR_bikeCrash(bk);
    }
    if (0.0f <= path->off_since) {
        if (g_state_frames % 28 != r->id * 2) {
            return;
        }
        seg = RR_racerFindNode(r);
        if (seg != -1) {
            idx = seg;
            RR_vec3ToVec2(&bk->level_side, &path->normal);
            if (!RR_pathCross(r, (Vec2f *)&rd->body.pos, &idx, &path->offset, &path->t, &out, &path->normal)) {
                return;
            }
            if (!RR_racerTrackUpdate(r)) {
                return;
            }
            path->seg = idx;
            path->off_since = -1.0f;
        }
    } else {
        idx = path->seg;
        if (!RR_pathCross(r, (Vec2f *)&rd->body.pos, &idx, &dist, &t, &out, &path->normal) || !RR_racerTrackUpdate(r)) {
            RR_racerLeavePath(r);
            return;
        }
        path->seg = idx;
        path->offset = dist;
        path->t = t;
    }
    r->status->side_speed = (path->offset - old) * g_frame_rate;
    RR_racerPredictPos(r, &p, 0.24f);
    idx2 = path->seg;
    if (!RR_pathCross(r, &p, &idx2, &dist2, &t2, &out2, &path->normal_ahead)) {
        RR_racerLeavePath(r);
        return;
    }
    RR_cpuPickOffset(r);
    s = &g_path_segs[idx2];
    radius = -RR_bezier2Radius(&s->a, &s->b, &s->c, t2);
    a = path->offset;
    b = drive->max_error;
    x = RR_clampF(a - cpu->wanted_offset, -b, b);
    if (radius != 0.0f) {
        force = bk->body.params.mass * bk->body.speed * bk->body.speed / radius;
    } else {
        force = 0.0f;
    }
    force *= 1.2f;
    k = cpu->steer_stiffness;
    lean = atanf((force - (-k * -x - 2.0f * sqrtf(k * bk->body.params.mass) * (bk->body.vel.x * path->normal.x + bk->body.vel.y * path->normal.y)))
        / (bk->body.params.mass * (bk->gravity_scale * 0.95f + 0.05f) * g_physics.gravity));
    a = bk->safe_angle;
    b = bk->safe_center;
    lean = RR_clampF(lean, -a + b, a + b);
    if ((bk->wheel[WHEEL_REAR].state == WHEEL_STATE_SLIDING
            || drive->rear_slip_limit * bk->wheel[WHEEL_REAR].max_sin_slip_angle < bk->sin_slip_angle)
        && (bk->wheel[WHEEL_FRONT].state == WHEEL_STATE_SLIDING
            || drive->front_slip_limit * bk->wheel[WHEEL_FRONT].max_sin_slip_angle < bk->sin_slip_angle)) {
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
    RR_cpuSetThrottle(r, path->seg, path->t, &held, &throttle);
    RR_cpuAttack(r, &held);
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
    brake = 0.0f;
    if (r->filter_controls != NULL) {
        r->filter_controls(r, &pressed, &held, &throttle, &brake, &steer);
    }
    if (r->rider->daze_timer != 0.0f) {
        RR_racerControlsRelease(r, &pressed, &held, &throttle, &brake, &steer);
    }
    r->apply_controls(r, pressed, held, throttle, brake, &steer);
}

// Where the bike will be after t seconds (x and y), with the smoothed acceleration.
void RR_racerPredictPos(Racer *r, Vec2f *out, f32 t) {
    Bike *bk = r->bike;
    Vec2f acc;

    RR_racerSmoothAccel(&acc, r);
    out->x = bk->body.pos.x + t * bk->body.vel.x + t * acc.x * 0.5f;
    out->y = bk->body.pos.y + t * bk->body.vel.y + t * acc.y * 0.5f;
}

void RR_racerPredictPoint(Racer *r, Vec3f *in, f32 t, Vec3f *out) {
    Bike *bk = r->bike;
    Vec2f acc;

    RR_racerSmoothAccel(&acc, r);
    out->x = in->x + t * bk->body.vel.x + t * acc.x * 0.5f;
    out->y = in->y + t * bk->body.vel.y + t * acc.y * 0.5f;
    out->z = in->z + t * bk->body.vel.z + t * bk->body.accel.z;
}

// Speed along the bike's heading.
f32 RR_racerForwardSpeed(Racer *r) {
    Bike *bk = r->bike;

    return RR_vec3Dot(&bk->forward_axis, &bk->body.vel);
}

// How far a is ahead of b along the track.
f32 RR_racerGap(Racer *a, Racer *b) {
    return g_race_order[a->info->order].dist - g_race_order[b->info->order].dist;
}

f32 RR_racerSideGap(Racer *a, Racer *b) {
    return b->status->offset - a->status->offset;
}

// How much of b goes along a.
f32 RR_vec2Along(Vec2f *a, Vec2f *b) {
    return (a->x * b->x + a->y * b->y) / RR_vec2Length(a);
}

// 1 after three checks in a row off the road and its shoulders with the smoothed speed below 11.18.
s32 RR_cpuIsStuck(Racer *r) {
    f32 y = r->status->offset;

    if (r->cpu->left_shoulder < y && y < r->cpu->right_shoulder) {
        return 0;
    }
    if (s_smooth_speed[r->id] < 11.17575f) {
        s_stuck_checks[r->id]++;
    } else {
        s_stuck_checks[r->id] = 0;
    }
    if (s_stuck_checks[r->id] >= 3) {
        s_stuck_checks[r->id] = 0;
        return 1;
    }
    return 0;
}

f32 RR_racerSmoothSpeed(Racer *r) {
    return s_smooth_speed[r->id];
}

void RR_racerSmoothSpeedReset(Racer *r) {
    s_smooth_speed[r->id] = 0.0f;
}

// Smooths the speed over s_speed_smooth_time seconds.
void RR_racerSmoothSpeedUpdate(Racer *r) {
    f32 n = RR_clampF(s_speed_smooth_time * g_frame_rate, 1.0f, 10000.0f);
    f32 s = RR_racerForwardSpeed(r);

    s_smooth_speed[r->id] = (n - 1.0f) * s_smooth_speed[r->id] / n + s / n;
}

void RR_racerSmoothAccel(Vec2f *out, Racer *r) {
    RR_vec2Copy(&s_smooth_accel[r->id], out);
}

void RR_racerSmoothAccelReset(Racer *r) {
    s_smooth_accel[r->id].x = 0.0f;
    s_smooth_accel[r->id].y = 0.0f;
}

// Smooths the acceleration over s_accel_smooth_time seconds.
void RR_racerSmoothAccelUpdate(Racer *r) {
    f32 n = RR_clampF(s_accel_smooth_time * g_frame_rate, 1.0f, 10000.0f);
    f32 m = n - 1.0f;

    s_smooth_accel[r->id].x = m * s_smooth_accel[r->id].x / n + r->bike->body.accel.x / n;
    s_smooth_accel[r->id].y = m * s_smooth_accel[r->id].y / n + r->bike->body.accel.y / n;
}
