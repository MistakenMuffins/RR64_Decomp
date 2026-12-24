// Riders close to each other and how the field is kept together (0x80079D10 - 0x8007A3D8): less drag near
// another rider, the push that keeps two apart and the help for whoever is behind.
#include "common.h"
#include "ai/draft.h"
#include "ai/racer.h"
#include "ai/route.h"
#include "core/util.h"
#include "core/vec.h"
#include "physics/body.h"
#include "race/race_frame.h"
#include "race/race_load.h"

// By speed class (LEVEL_1 - LEVEL_COP_MODE): the gap for the full effect, and Bike.gravity_scale at normal speed.
static f32 s_rubber_band_gap[8] = {40.0f, 70.0f, 80.0f, 110.0f, 170.0f, 30.0f, 250.0f, 80.0f};
static f32 s_class_grip[8] = {0.96f, 1.04f, 1.11f, 1.22f, 1.33f, 1.0f, 1.44f, 1.33f};

// Slipstream: two riders within 25 of each other, dir from b to a, dist between them; for every such pair from
// RR_collideBikeBike.
// One that rides away from the other, within 45 degrees of the line between them (so the one in front), gets up to 10
// % less drag, the more the closer they are. Only from 15 m/s on and with neither tumbling. Sets Bike.drag_factor.
void RR_racersDraft(Racer *a, Racer *b, Vec3f *dir, f32 dist) {
    Bike *bike_a = a->bike;
    Bike *bike_b = b->bike;
    f32 closeness;

    if (bike_a->tumbling || bike_b->tumbling) {
        return;
    }
    if (bike_a->body.speed < 15.0f || bike_b->body.speed < 15.0f) {
        return;
    }
    closeness = 1.0f - dist / 25.0f;
    if (RR_vec3Dot(&bike_a->body.vel, dir) / bike_a->body.speed > 0.707f) {
        bike_a->drag_factor = 1.0f - closeness * 0.1f;
    }
    if (-RR_vec3Dot(&bike_b->body.vel, dir) / bike_b->body.speed > 0.707f) {
        bike_b->drag_factor = 1.0f - closeness * 0.1f;
    }
}

// Keeps riders within 50 from bunching up: the one further back in the race is pushed away from the other.
// The push is 480 / dist along dir (from b to a), dist taken as at least 4; it goes into the bike's forces. Only from
// 15 m/s on and with neither tumbling.
void RR_racersRepel(Racer *a, Racer *b, Vec3f *dir, f32 dist) {
    Bike *bike_a = a->bike;
    Bike *bike_b = b->bike;
    Vec3f push;

    if (bike_a->tumbling || bike_b->tumbling) {
        return;
    }
    if (bike_a->body.speed < 15.0f || bike_b->body.speed < 15.0f) {
        return;
    }
    if (dist < 4.0f) {
        dist = 4.0f;
    }
    RR_vec3Scale(dir, &push, 480.0f / dist);
    if (a->info->order > b->info->order) {
        RR_vec3Add(&bike_a->body.force, &push, &bike_a->body.force);
    } else {
        RR_vec3Sub(&bike_b->body.force, &push, &bike_b->body.force);
    }
}

// The same as RR_racersRepel between two players, from 75 on and stronger (800 / dist): the one further back is pushed
// away along the line between them.
void RR_playersRepel(Racer *a, Racer *b, Vec3f *dir, f32 dist) {
    Bike *bike_a = a->bike;
    Bike *bike_b = b->bike;
    Vec3f push;

    if (bike_a->tumbling || bike_b->tumbling) {
        return;
    }
    if (bike_a->body.speed < 15.0f || bike_b->body.speed < 15.0f) {
        return;
    }
    if (dist < 4.0f) {
        dist = 4.0f;
    }
    RR_vec3Scale(dir, &push, 800.0f / dist);
    if (a->info->order > b->info->order) {
        RR_vec3Add(&bike_a->body.force, &push, &bike_a->body.force);
    } else {
        RR_vec3Sub(&bike_b->body.force, &push, &bike_b->body.force);
    }
}

// Rubber band: keeps the field together by making a racer's bike faster the further it is behind; each step for every
// racer in the race.
// The gap (> 0: behind) goes to the players' middle place, to the front one if this racer has left the path, or to the
// leader in a race without a finish, there the shorter way round. scale = 1 + up to 0.012 * 8 / racers left per place
// behind + up to 0.15 either way as the gap nears s_rubber_band_gap (scaled by a computer rider's pace style); limited
// to 0.75 - 1.25 and lowered by the ground's rolling friction.
// Sets speed_scale (how fast the wheels roll) and gravity_scale (weight and so grip, with scale squared). See ORIGINAL
// BUG below.
void RR_racerRubberBand(Racer *racer) {
    Bike *bike = racer->bike;
    TrackPos *order = g_race_order;
    f32 scale;
    f32 gap;
    s32 front = g_race.front;
    f32 mean_order = g_race.mean_player;

    // ORIGINAL BUG: the player's speed can't be below 13/16 and above 7/8 of the top speed, so this never happens:
    // riders ahead of the only player always get the full rubber band. Probably the two bounds were meant the other
    // way round (above 13/16, below 7/8), to leave them alone while he rides at a normal speed.
    if (g_player_count == 1 && racer->info->order <= (s32)mean_order
        && g_racers[0].bike->body.speed < g_class_top_speed[g_speed_class] * 0.8125f
        && g_racers[0].bike->body.speed > g_class_top_speed[g_speed_class] * 0.875f) {
        scale = 1.0f - g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_ROLL];
        bike->speed_scale = scale;
        bike->gravity_scale = s_class_grip[g_speed_class] * scale * scale;
        return;
    }
    // how far it is behind; in a race without a finish the shorter way round
    if (g_race.has_finish) {
        if (racer->path->off_since >= 0.0f) {
            if (racer->info->order != front) {
                gap = order[front].dist - (order[racer->info->order].dist + (bike->odometer - racer->path->off_ridden));
            } else {
                gap = 0.0f;
            }
        } else {
            gap = order[(s32)mean_order].dist - order[racer->info->order].dist;
        }
    } else {
        gap = order[g_race.leader].dist - order[racer->info->order].dist;
        if (gap < g_race.path_length * -0.23f) {
            gap += g_race.path_length;
        }
        if (gap > g_race.path_length * 0.77f) {
            gap -= g_race.path_length;
        }
    }
    // the help for it (or the brake, if gap is negative): by its order in the race, and by the gap
    scale = 1.0f;
    if (g_race.has_finish) {
        if (g_race.racers_left > 0) {
            scale += 8.0f / g_race.racers_left * 0.012f * (racer->info->order - mean_order);
        }
    } else {
        gap *= 2.0f;
    }
    if (gap > 0.0f) {
        if (racer->is_cpu) {
            scale += RR_clampF(gap / (s_rubber_band_gap[g_speed_class] * racer->pace_style->rubber_band_scale),
                               0.0f, 1.0f) * 0.15f;
        } else {
            scale += RR_clampF(gap / s_rubber_band_gap[g_speed_class], 0.0f, 1.0f) * 0.15f;
        }
    } else {
        if (racer->is_cpu) {
            scale += RR_clampF(gap / (s_rubber_band_gap[g_speed_class] * racer->pace_style->rubber_band_scale),
                               -1.0f, 0.0f) * 0.15f;
        } else {
            scale += RR_clampF(gap / s_rubber_band_gap[g_speed_class], -1.0f, 0.0f) * 0.15f;
        }
    }
    scale = RR_clampF(scale, 0.75f, 1.25f)
        * (1.0f - g_surface_props[bike->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_ROLL]);
    bike->speed_scale = scale;
    bike->gravity_scale = s_class_grip[g_speed_class] * scale * scale;
}
