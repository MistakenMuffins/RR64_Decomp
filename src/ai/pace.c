// How fast a computer rider goes (0x80055660 - 0x80056000). RR_cpuSetThrottle looks along the path for
// bends that are too tight for the speed, then sets the throttle, or the brake button when the
// speed has to come down.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "racer.h"
#include "path.h"

extern f32 s_pack_gap_factor;

s32 RR_signI(f32 x);
f32 RR_clampF(f32 x, f32 lo, f32 hi);
void RR_swapF(f32 *a, f32 *b);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t);
f32 RR_racerForwardSpeed(Racer *r);
f32 RR_racerGap(Racer *a, Racer *b);
f32 RR_cpuAheadThrottle(Racer *r);
f32 RR_cpuPackSpeed(Racer *r);
f32 RR_cpuAheadSpeed(Racer *r);

// Sets a computer rider's throttle and brake button (R, in held); seg and t are its place on the path.
void RR_cpuSetThrottle(Racer *r, s32 seg, f32 t, u16 *held, f32 *throttle) {
    Vec2f at;
    f32 lo;
    f32 hi;
    Bike *bk = r->bike;
    PathPos *path = r->path;
    DriveStyle *drive = r->drive_style;
    CpuState *cpu = r->cpu;
    f32 far;
    f32 grip = bk->gravity_scale * 0.95f + 0.05f;
    f32 dist;
    f32 slow;
    f32 radius;
    f32 acc;
    f32 want;
    f32 have;
    f32 load;
    f32 lean;
    f32 rate;
    f32 max;
    f32 sq;
    f32 x;
    f32 turn;               // t of the segment's turning point
    f32 rpm;                // throttle for the next frame
    f32 speed;
    PathSeg *s;
    s32 i;

    if (path->off_since >= 0.0f) {
        *throttle = bk->params.max_rpm;
        return;
    }
    // rpm's first zero is unused; it's inferred from an extra register copy in the ROM.
    slow = dist = rpm = 0.0f;
    if (!path->at_end) {
        load = bk->wheel[WHEEL_REAR].grip_friction >= bk->wheel[WHEEL_FRONT].grip_friction
            ? bk->wheel[WHEEL_FRONT].grip_friction : bk->wheel[WHEEL_REAR].grip_friction;
        x = (bk->body.speed - 15.64605f) / (grip * g_physics.gravity * load * drive->brake_grip);
        far = x * (bk->body.speed + 15.64605f) * 0.5f;
        at.x = bk->body.pos.x;
        at.y = bk->body.pos.y;
        for (i = -1; i < 6; i++) {
            if (g_race.route != NULL && seg + i == g_path_seg_count - 1) {
                if (i <= 0) {
                    path->at_end = 1;
                }
                break;
            }
            if (i > 0) {
                s = &g_path_segs[seg + i];
            } else {
                s = &g_path_segs[seg];
            }
            if (i < 0) {
                radius = fabsf(RR_bezier2Radius(&s->a, &s->b, &s->c, t));
            } else {
                turn = s->bend_t;
                if (i == 0 && turn < t) {
                    continue;
                }
                radius = fabsf(s->radius);
                dist += RR_vec2Distance(&s->mid, &at);
                RR_vec2Copy(&s->mid, &at);
            }
            if (far < dist) {
                break;
            }
            if (cpu->easy_radius < radius || radius <= 0.01f) {
                continue;
            }
            have = grip * g_physics.gravity * s->slope_cos;
            want = bk->body.speed * bk->body.speed / radius;
            hi = (bk->grip * bk->cos_bank_angle + bk->sin_bank_angle) / (bk->cos_bank_angle - bk->grip * bk->sin_bank_angle);
            if (bk->cos_bank_angle * hi - bk->sin_bank_angle < 0.0f) {
                hi = RR_signI(bk->sin_bank_angle) * 1.4835298f;
            }
            lo = bk->sin_bank_angle - bk->grip * bk->cos_bank_angle;
            lo /= bk->cos_bank_angle + bk->grip * bk->sin_bank_angle;
            if (bk->cos_bank_angle * lo - bk->sin_bank_angle > 0.0f) {
                lo = RR_signI(bk->sin_bank_angle) * 1.4835298f;
            }
            if (hi < lo) {
                RR_swapF(&lo, &hi);
            }
            if (s->radius > 0.0f) {
                sq = lo;
            } else {
                sq = hi;
            }
            sq *= have;
            sq = fabsf(sq);
            acc = want - sq;
            if (acc > 0.0f) {
                slow = sqrtf(radius * acc);
                x = slow / (have * bk->wheel[WHEEL_FRONT].grip_friction * drive->brake_grip);
                if (dist < x * (2.0f * bk->body.speed - slow) * 0.5f) {
                    break;
                }
                slow = 0.0f;
            }
        }
    }
    rate = RR_cpuAheadThrottle(r);
    speed = RR_cpuAheadSpeed(r);
    max = RR_cpuPackSpeed(r);
    lean = RR_clampF(bk->safe_angle, 0.3926991f, 2.8274333f);
    if (bk->body.speed <= speed && bk->body.speed <= max && slow <= 0.0f
        && drive->rear_slip_limit * bk->wheel[WHEEL_REAR].max_sin_slip_angle > bk->sin_slip_angle
        && cpu->slip_time <= 0.0f
        && cpu->wanted_lean <= bk->safe_center + lean && bk->safe_center - lean <= cpu->wanted_lean) {
        rpm = bk->params.max_rpm * (r->pace_style->throttle * 0.25f + 0.75f) * rate;
        *throttle = rpm;
    } else {
        rpm = RR_clampF(bk->rpm - 5000.0f, 1000.0f, bk->params.max_rpm);
        *throttle = rpm;
    }
    if (bk->body.speed * 0.03f < slow && bk->wheel[WHEEL_FRONT].state != WHEEL_STATE_SLIDING
        && drive->front_slip_limit * bk->wheel[WHEEL_FRONT].max_sin_slip_angle > bk->sin_slip_angle) {
        *held |= CONTROLLER_BUTTON_R;
    }
}

// Throttle factor by how far r is ahead of the lead player: 1 up to PaceStyle.ahead_throttle_gap, then towards
// PaceStyle.ahead_throttle.
f32 RR_cpuAheadThrottle(Racer *r) {
    PaceStyle *pace = r->pace_style;
    Racer *o = r->cpu->lead_player;
    f32 d;
    f32 k;

    if (g_race.route != NULL && o != NULL && !o->bike->tumbling && !(r->path->off_since >= 0.0f)
        && r->bike->gear == r->bike->params.max_gear) {
        if (o->path->off_since >= 0.0f) {
            d = RR_racerGap(r, o) - (o->bike->odometer - o->path->off_ridden);
        } else {
            d = RR_racerGap(r, o);
        }
        d -= pace->ahead_throttle_gap;
        if (!(d <= 0.0f)) {
            k = RR_clampF(d, 0.0f, pace->ahead_throttle_range) / pace->ahead_throttle_range;
            return k * pace->ahead_throttle + (1.0f - k);
        }
    }
    return 1.0f;
}

// Top speed that keeps r's place in the pack behind the leader (447.03: no limit).
f32 RR_cpuPackSpeed(Racer *r) {
    PaceStyle *pace = r->pace_style;
    f32 place = pace->pack_places[r->id - g_player_count];
    Racer *o = r->cpu->lead_player;
    f32 mine;
    f32 lead;
    f32 his;
    f32 gap;

    if (!(pace->pack_length_min < 0.0f) && place != 0.0f && r->info->order != 0) {
        mine = g_race_order[r->info->order].dist + r->bike->body.speed * 0.5f;
        if (o != NULL) {
            his = g_race_order[o->info->order].dist + o->bike->body.speed * 0.5f;
            lead = g_race_order[0].dist + g_race_order[0].racer->bike->body.speed * 0.5f;
            gap = lead - his;
            if (gap > pace->pack_length_min * s_pack_gap_factor) {
                if (lead - RR_clampF(gap, pace->pack_length_min, pace->pack_length_max) * place < mine) {
                    return r->cpu->top_speed * 0.76f;
                }
            }
        }
    }
    return 447.03f;
}

// Top speed when r is ahead of the lead player (447.03: no limit).
f32 RR_cpuAheadSpeed(Racer *r) {
    PaceStyle *pace = r->pace_style;
    Racer *o = r->cpu->lead_player;
    f32 d;
    f32 k;
    f32 f;

    if (g_race.route != NULL && o != NULL && !o->bike->tumbling && !(r->path->off_since >= 0.0f)) {
        d = RR_racerGap(r, o);
        if (o->path->off_since >= 0.0f) {
            d -= o->bike->odometer - o->path->off_ridden;
        }
        d -= pace->ahead_speed_gap;
        if (!(d <= 0.0f)) {
            k = RR_clampF(d, 0.0f, pace->ahead_speed_range) / pace->ahead_speed_range;
            f = k * pace->ahead_speed + (1.0f - k);
            return RR_clampF(RR_racerForwardSpeed(o) * f, r->cpu->top_speed * 0.7f, 447.03f);
        }
    }
    return 447.03f;
}
