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

// Two riders within 25 of each other, n from b to a: one that rides straight away from the other gets less drag.
void RR_racersDraft(Racer *a, Racer *b, Vec3f *n, f32 d) {
    Bike *ka = a->bike;
    Bike *kb = b->bike;
    f32 k;

    if (ka->tumbling || kb->tumbling) {
        return;
    }
    if (ka->body.speed < 15.0f || kb->body.speed < 15.0f) {
        return;
    }
    k = 1.0f - d / 25.0f;
    if (RR_vec3Dot(&ka->body.vel, n) / ka->body.speed > 0.707f) {
        ka->drag_factor = 1.0f - k * 0.1f;
    }
    if (-RR_vec3Dot(&kb->body.vel, n) / kb->body.speed > 0.707f) {
        kb->drag_factor = 1.0f - k * 0.1f;
    }
}

// The one further back is pushed away from the other, stronger the closer they are.
void RR_racersRepel(Racer *a, Racer *b, Vec3f *n, f32 d) {
    Bike *ka = a->bike;
    Bike *kb = b->bike;
    Vec3f v;

    if (ka->tumbling || kb->tumbling) {
        return;
    }
    if (ka->body.speed < 15.0f || kb->body.speed < 15.0f) {
        return;
    }
    if (d < 4.0f) {
        d = 4.0f;
    }
    RR_vec3Scale(n, &v, 480.0f / d);
    if (a->info->order > b->info->order) {
        RR_vec3Add(&ka->body.force, &v, &ka->body.force);
    } else {
        RR_vec3Sub(&kb->body.force, &v, &kb->body.force);
    }
}

// The same between two players, and stronger.
void RR_playersRepel(Racer *a, Racer *b, Vec3f *n, f32 d) {
    Bike *ka = a->bike;
    Bike *kb = b->bike;
    Vec3f v;

    if (ka->tumbling || kb->tumbling) {
        return;
    }
    if (ka->body.speed < 15.0f || kb->body.speed < 15.0f) {
        return;
    }
    if (d < 4.0f) {
        d = 4.0f;
    }
    RR_vec3Scale(n, &v, 800.0f / d);
    if (a->info->order > b->info->order) {
        RR_vec3Add(&ka->body.force, &v, &ka->body.force);
    } else {
        RR_vec3Sub(&kb->body.force, &v, &kb->body.force);
    }
}

// Rubber band: sets how fast a racer's bike can go, by how far behind or ahead it is.
void RR_racerRubberBand(Racer *r) {
    Bike *bk = r->bike;
    TrackPos *pos = g_race_order;
    f32 f;
    f32 gap;
    s32 ref = g_race.front;
    f32 mean = g_race.mean_player;

    if (g_player_count == 1 && r->info->order <= (s32)mean
        && g_racers[0].bike->body.speed < g_class_top_speed[g_speed_class] * 0.8125f
        && g_racers[0].bike->body.speed > g_class_top_speed[g_speed_class] * 0.875f) {
        f = 1.0f - g_surface_props[bk->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_ROLL];
        bk->speed_scale = f;
        bk->gravity_scale = s_class_grip[g_speed_class] * f * f;
        return;
    }
    if (g_race.has_finish) {
        if (r->path->off_since >= 0.0f) {
            if (r->info->order != ref) {
                gap = pos[ref].dist - (pos[r->info->order].dist + (bk->odometer - r->path->off_ridden));
            } else {
                gap = 0.0f;
            }
        } else {
            gap = pos[(s32)mean].dist - pos[r->info->order].dist;
        }
    } else {
        gap = pos[g_race.leader].dist - pos[r->info->order].dist;
        if (gap < g_race.path_length * -0.23f) {
            gap += g_race.path_length;
        }
        if (gap > g_race.path_length * 0.77f) {
            gap -= g_race.path_length;
        }
    }
    f = 1.0f;
    if (g_race.has_finish) {
        if (g_race.racers_left > 0) {
            f += 8.0f / g_race.racers_left * 0.012f * (r->info->order - mean);
        }
    } else {
        gap *= 2.0f;
    }
    if (gap > 0.0f) {
        if (r->is_cpu) {
            f += RR_clampF(gap / (s_rubber_band_gap[g_speed_class] * r->pace_style->rubber_band_scale), 0.0f, 1.0f) * 0.15f;
        } else {
            f += RR_clampF(gap / s_rubber_band_gap[g_speed_class], 0.0f, 1.0f) * 0.15f;
        }
    } else {
        if (r->is_cpu) {
            f += RR_clampF(gap / (s_rubber_band_gap[g_speed_class] * r->pace_style->rubber_band_scale), -1.0f, 0.0f) * 0.15f;
        } else {
            f += RR_clampF(gap / s_rubber_band_gap[g_speed_class], -1.0f, 0.0f) * 0.15f;
        }
    }
    f = RR_clampF(f, 0.75f, 1.25f)
        * (1.0f - g_surface_props[bk->obj[BIKE_POINT_REAR_WHEEL].surface].friction[FRICTION_ROLL]);
    bk->speed_scale = f;
    bk->gravity_scale = s_class_grip[g_speed_class] * f * f;
}
