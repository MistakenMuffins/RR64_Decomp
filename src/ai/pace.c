// How fast a computer rider goes (0x80055660 - 0x80056000). RR_cpuSetThrottle looks along the path for
// bends that are too tight for the speed, then sets the throttle, or the brake button when the
// speed has to come down.
#include "common.h"
#include "ultra.h"
#include "ai/pace.h"
#include "ai/path.h"
#include "ai/racer.h"
#include "ai/route.h"
#include "core/bezier2.h"
#include "core/util.h"
#include "core/vec.h"
#include "physics/body.h"
#include "race/race_frame.h"

#define NO_SPEED_LIMIT 447.03f              // 1000 mph

static f32 s_pack_gap_factor = 0.45f;

f32 RR_cpuAheadThrottle(Racer *racer);
f32 RR_cpuPackSpeed(Racer *racer);
f32 RR_cpuAheadSpeed(Racer *racer);

// Sets a computer rider's throttle and brake button (R, in held); seg and t are its place on the path.
void RR_cpuSetThrottle(Racer *racer, s32 seg, f32 t, u16 *held, f32 *throttle) {
    Vec2f from;
    f32 min_tan;            // tangents of the furthest it can lean each way: the road's bank and the grip's angle
    f32 max_tan;
    Bike *bike = racer->bike;
    PathPos *path = racer->path;
    DriveStyle *drive = racer->drive_style;
    CpuState *cpu = racer->cpu;
    f32 look_dist;          // how far to look for bends: the way it takes to brake down to 15.6 (35 mph)
    f32 gravity_scale = bike->gravity_scale * 0.95f + 0.05f;
    f32 dist;
    f32 speed_to_lose;      // for the first bend it has to brake for now
    f32 radius;
    f32 excess_accel;
    f32 needed_accel;       // sideways, to get round the bend at this speed
    f32 gravity;
    f32 grip;
    f32 safe_lean;
    f32 ahead_throttle;
    f32 pack_speed;
    f32 max_accel;          // sideways, by grip and bank
    f32 brake_time;
    f32 bend_t;             // t of the segment's turning point
    f32 new_throttle;       // for the next frame
    f32 ahead_speed;
    PathSeg *segment;
    s32 i;

    if (path->off_since >= 0.0f) {
        *throttle = bike->params.max_rpm;
        return;
    }
    // new_throttle's first zero is unused; it's inferred from an extra register copy in the ROM.
    speed_to_lose = dist = new_throttle = 0.0f;
    if (!path->at_end) {
        grip = bike->wheel[WHEEL_REAR].grip_friction >= bike->wheel[WHEEL_FRONT].grip_friction
            ? bike->wheel[WHEEL_FRONT].grip_friction : bike->wheel[WHEEL_REAR].grip_friction;
        brake_time = (bike->body.speed - 15.64605f) / (gravity_scale * g_physics.gravity * grip * drive->brake_grip);
        look_dist = brake_time * (bike->body.speed + 15.64605f) * 0.5f;
        from.x = bike->body.pos.x;
        from.y = bike->body.pos.y;
        // the bend it is in (-1: here, 0: at its sharpest point) and the next five segments
        for (i = -1; i < 6; i++) {
            if (g_race.route != NULL && seg + i == g_path_seg_count - 1) {
                if (i <= 0) {
                    path->at_end = 1;
                }
                break;
            }
            if (i > 0) {
                segment = &g_path_segs[seg + i];
            } else {
                segment = &g_path_segs[seg];
            }
            if (i < 0) {
                radius = fabsf(RR_bezier2Radius(SEG_CURVE(segment), t));
            } else {
                bend_t = segment->bend_t;
                if (i == 0 && bend_t < t) {
                    continue;
                }
                radius = fabsf(segment->radius);
                dist += RR_vec2Distance(&segment->mid, &from);
                RR_vec2Copy(&segment->mid, &from);
            }
            if (look_dist < dist) {
                break;
            }
            if (cpu->easy_radius < radius || radius <= 0.01f) {
                continue;
            }
            gravity = gravity_scale * g_physics.gravity * segment->slope_cos;
            needed_accel = bike->body.speed * bike->body.speed / radius;
            max_tan = (bike->grip * bike->cos_bank_angle + bike->sin_bank_angle)
                / (bike->cos_bank_angle - bike->grip * bike->sin_bank_angle);
            if (bike->cos_bank_angle * max_tan - bike->sin_bank_angle < 0.0f) {
                max_tan = RR_signI(bike->sin_bank_angle) * 1.4835298f;  // 85 degrees, though it is a tangent
            }
            min_tan = bike->sin_bank_angle - bike->grip * bike->cos_bank_angle;
            min_tan /= bike->cos_bank_angle + bike->grip * bike->sin_bank_angle;
            if (bike->cos_bank_angle * min_tan - bike->sin_bank_angle > 0.0f) {
                min_tan = RR_signI(bike->sin_bank_angle) * 1.4835298f;
            }
            if (max_tan < min_tan) {
                RR_swapF(&min_tan, &max_tan);
            }
            if (segment->radius > 0.0f) {
                max_accel = min_tan;
            } else {
                max_accel = max_tan;
            }
            max_accel *= gravity;
            max_accel = fabsf(max_accel);
            excess_accel = needed_accel - max_accel;
            if (excess_accel > 0.0f) {
                speed_to_lose = sqrtf(radius * excess_accel);
                brake_time = speed_to_lose / (gravity * bike->wheel[WHEEL_FRONT].grip_friction * drive->brake_grip);
                if (dist < brake_time * (2.0f * bike->body.speed - speed_to_lose) * 0.5f) {
                    break;
                }
                speed_to_lose = 0.0f;
            }
        }
    }

    // full throttle, unless it is too fast for its place in the race or for a bend, slides or leans too far
    ahead_throttle = RR_cpuAheadThrottle(racer);
    ahead_speed = RR_cpuAheadSpeed(racer);
    pack_speed = RR_cpuPackSpeed(racer);
    safe_lean = RR_clampF(bike->safe_angle, 0.3926991f, 2.8274333f);
    if (bike->body.speed <= ahead_speed && bike->body.speed <= pack_speed && speed_to_lose <= 0.0f
        && drive->rear_slip_limit * bike->wheel[WHEEL_REAR].max_sin_slip_angle > bike->sin_slip_angle
        && cpu->slip_time <= 0.0f
        && cpu->wanted_lean <= bike->safe_center + safe_lean && bike->safe_center - safe_lean <= cpu->wanted_lean) {
        new_throttle = bike->params.max_rpm * (racer->pace_style->throttle * 0.25f + 0.75f) * ahead_throttle;
        *throttle = new_throttle;
    } else {
        new_throttle = RR_clampF(bike->rpm - 5000.0f, 1000.0f, bike->params.max_rpm);
        *throttle = new_throttle;
    }
    if (bike->body.speed * 0.03f < speed_to_lose && bike->wheel[WHEEL_FRONT].state != WHEEL_STATE_SLIDING
        && drive->front_slip_limit * bike->wheel[WHEEL_FRONT].max_sin_slip_angle > bike->sin_slip_angle) {
        *held |= CONTROLLER_BUTTON_R;
    }
}

// Throttle factor by how far the racer is ahead of the lead player: 1 up to PaceStyle.ahead_throttle_gap, then towards
// PaceStyle.ahead_throttle.
f32 RR_cpuAheadThrottle(Racer *racer) {
    PaceStyle *pace = racer->pace_style;
    Racer *lead_player = racer->cpu->lead_player;
    f32 gap;
    f32 blend;

    if (g_race.route != NULL && lead_player != NULL && !lead_player->bike->tumbling && !(racer->path->off_since >= 0.0f)
        && racer->bike->gear == racer->bike->params.max_gear) {
        if (lead_player->path->off_since >= 0.0f) {
            gap = RR_racerGap(racer, lead_player) - (lead_player->bike->odometer - lead_player->path->off_ridden);
        } else {
            gap = RR_racerGap(racer, lead_player);
        }
        gap -= pace->ahead_throttle_gap;
        if (!(gap <= 0.0f)) {
            blend = RR_clampF(gap, 0.0f, pace->ahead_throttle_range) / pace->ahead_throttle_range;
            return blend * pace->ahead_throttle + (1.0f - blend);
        }
    }
    return 1.0f;
}

// Top speed that keeps the racer's place in the pack behind the leader, or NO_SPEED_LIMIT.
f32 RR_cpuPackSpeed(Racer *racer) {
    PaceStyle *pace = racer->pace_style;
    f32 place = pace->pack_places[racer->id - g_player_count];
    Racer *lead_player = racer->cpu->lead_player;
    f32 own_dist;
    f32 first_dist;
    f32 lead_player_dist;
    f32 gap;

    if (!(pace->pack_length_min < 0.0f) && place != 0.0f && racer->info->order != 0) {
        own_dist = g_race_order[racer->info->order].dist + racer->bike->body.speed * 0.5f;
        if (lead_player != NULL) {
            lead_player_dist = g_race_order[lead_player->info->order].dist + lead_player->bike->body.speed * 0.5f;
            first_dist = g_race_order[0].dist + g_race_order[0].racer->bike->body.speed * 0.5f;
            gap = first_dist - lead_player_dist;
            if (gap > pace->pack_length_min * s_pack_gap_factor) {
                if (first_dist - RR_clampF(gap, pace->pack_length_min, pace->pack_length_max) * place < own_dist) {
                    return racer->cpu->top_speed * 0.76f;
                }
            }
        }
    }
    return NO_SPEED_LIMIT;
}

// Top speed when the racer is ahead of the lead player, or NO_SPEED_LIMIT.
f32 RR_cpuAheadSpeed(Racer *racer) {
    PaceStyle *pace = racer->pace_style;
    Racer *lead_player = racer->cpu->lead_player;
    f32 gap;
    f32 blend;
    f32 factor;

    if (g_race.route != NULL && lead_player != NULL && !lead_player->bike->tumbling
        && !(racer->path->off_since >= 0.0f)) {
        gap = RR_racerGap(racer, lead_player);
        if (lead_player->path->off_since >= 0.0f) {
            gap -= lead_player->bike->odometer - lead_player->path->off_ridden;
        }
        gap -= pace->ahead_speed_gap;
        if (!(gap <= 0.0f)) {
            blend = RR_clampF(gap, 0.0f, pace->ahead_speed_range) / pace->ahead_speed_range;
            factor = blend * pace->ahead_speed + (1.0f - blend);
            return RR_clampF(RR_racerForwardSpeed(lead_player) * factor, racer->cpu->top_speed * 0.7f,
                             NO_SPEED_LIMIT);
        }
    }
    return NO_SPEED_LIMIT;
}
