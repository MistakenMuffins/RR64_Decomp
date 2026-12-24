// Body collisions (0x800489C0 - 0x8004E828, one original file). A body is up to three spheres (BodyParams.spheres).
// Each is swept from where it is (Body.prev) to where it will be after this step (Body.cur) against another body, a
// post, a wall, a box or a triangle. A touch gives a Hit, and the Hit an impulse that keeps the two apart.
#include "common.h"
#include "ultra.h"
#include "core/bezier2.h"
#include "core/vec.h"
#include "physics/bike.h"
#include "physics/body.h"
#include "physics/collide.h"
#include "physics/rider.h"
#include "race/race_event.h"
#include "world/particle.h"

// What the sweeps return when there is no touch, instead of its time from 0 (now) to 1 (the end of the step).
// Everything below 0 or from 1 on is a miss; the ROM has a different number for each reason.
#define SWEEP_MISS -99.0f
#define SWEEP_MISS_HEIGHT -77.0f            // passes above or below
#define SWEEP_MISS_TRIANGLE -37.0f          // touches the triangle's plane, but not the triangle
#define SWEEP_INSIDE_BOX -137.314163f       // not a miss: the centre is already in the box (RR_sphereBoxSweepTime)

// The radii of a body's spheres.
static inline f32 *bodyRadii(Body *body) {
    return body->params.spheres.r;
}

static f32 s_hit_min_impulse = 0.55f;           // times the mass: the weakest push of a touch
static f32 s_hit_depth_impulse = 4.0f;          // times the mass and the overlap: added to the push
// A hop: a bike that is in the air or on its rear wheel is thrown over what it hits (RR_bikeCanHopOver).
static f32 s_hop_up = 11.43f;                   // how steep: the z that the level normal gets
static f32 s_hop_speed_factor = 0.125f;         // of the speed against the thing hit
static f32 s_hop_min_speed = 2.0f;
static f32 s_hop_reach = 1.6f;                  // how far the top may be above the bike's middle
static f32 s_hop_vehicle_speed_factor = 0.125f;
static f32 s_hop_vehicle_min_speed = 2.0f;
static f32 s_hop_vehicle_reach = 1.6f;
static f32 s_hop_vehicle_max_height = 2.05f;    // a lower vehicle can always be hopped over
static f32 s_hop_max_facing = -0.5f;            // the bike must ride at the wall: forward_axis dot normal

void RR_bodySpheresUpdate(Body *body);

// out = a without its part along b (b has length 1).
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out) {
    Vec3f along_b;

    RR_vec3Scale(b, &along_b, RR_vec3Dot(a, b));
    RR_vec3Sub(a, &along_b, out);
}

// 1: the bike is in the air, on its rear wheel or hopping already, so it goes over what it hits.
s32 RR_bikeCanHopOver(Bike *bike) {
    if (0.0f < bike->wheelie_timer || bike->state == BIKE_STATE_WHEELIE || bike->state == BIKE_STATE_AIRBORNE ||
        bike->hop_step != 0) {
        return 1;
    }
    return 0;
}

// When two moving spheres first touch, 0 - 1. SWEEP_MISS: their paths never meet.
f32 RR_sphereSweepTime(Vec3f *from_a, Vec3f *to_a, f32 radius_a, Vec3f *from_b, Vec3f *to_b, f32 radius_b) {
    f32 t0, t1;
    f32 motion_x, motion_y, motion_z, offset_x, offset_y, offset_z;
    s32 root_count;
    s32 roots;

    offset_x = from_a->x - from_b->x;
    motion_x = (to_a->x + from_b->x) - (from_a->x + to_b->x);
    offset_y = from_a->y - from_b->y;
    motion_y = (to_a->y + from_b->y) - (from_a->y + to_b->y);
    offset_z = from_a->z - from_b->z;
    motion_z = (to_a->z + from_b->z) - (from_a->z + to_b->z);
    roots = RR_solveQuadratic(motion_x * motion_x + motion_y * motion_y + motion_z * motion_z,
        (offset_x * motion_x + offset_y * motion_y + offset_z * motion_z) * 2.0f,
        offset_x * offset_x + offset_y * offset_y + offset_z * offset_z - (radius_a + radius_b) * (radius_a + radius_b),
        &t0, &t1);
    root_count = roots;
    if (roots == 0) {
        return SWEEP_MISS;
    }
    if (root_count == 2 && t1 < t0) {
        t0 = t1;
    }
    return t0;
}

// The same for two circles, seen from above.
f32 RR_circleSweepTime(Vec2f *from_a, Vec2f *to_a, f32 radius_a, Vec2f *from_b, Vec2f *to_b, f32 radius_b) {
    f32 t0, t1;
    f32 motion_x, motion_y, offset_x, offset_y;
    s32 root_count;
    s32 roots;

    offset_x = from_a->x - from_b->x;
    motion_x = (to_a->x + from_b->x) - (from_a->x + to_b->x);
    offset_y = from_a->y - from_b->y;
    motion_y = (to_a->y + from_b->y) - (from_a->y + to_b->y);
    roots =
        RR_solveQuadratic(motion_x * motion_x + motion_y * motion_y, (offset_x * motion_x + offset_y * motion_y) * 2.0f,
            offset_x * offset_x + offset_y * offset_y + -(radius_a + radius_b) * (radius_a + radius_b), &t0, &t1);
    root_count = roots;
    if (roots == 0) {
        return SWEEP_MISS;
    }
    if (root_count == 2 && t1 < t0) {
        t0 = t1;
    }
    return t0;
}

// Pushes two bodies apart at a hit (the normal points from b to a): takes away 0.9 of the speed they meet with, plus
// more the deeper they overlap. Returns the size of the impulse.
f32 RR_bodyPairImpulse(Body *a, Body *b, Hit *hit) {
    Vec3f arm_a, arm_b, arm_a_x_normal, arm_b_x_normal, impulse_vec;
    f32 inertia_a, inertia_b, arm_a_sq, arm_b_sq, impulse, min_impulse;
    f32 stop_factor = 0.9f;

    arm_a.x = a->pos.x + hit->t * (a->pos_next.x - a->pos.x);
    arm_a.y = a->pos.y + hit->t * (a->pos_next.y - a->pos.y);
    arm_a.z = a->pos.z + hit->t * (a->pos_next.z - a->pos.z);
    arm_b.x = b->pos.x + hit->t * (b->pos_next.x - b->pos.x);
    arm_b.y = b->pos.y + hit->t * (b->pos_next.y - b->pos.y);
    arm_b.z = b->pos.z + hit->t * (b->pos_next.z - b->pos.z);
    RR_vec3Sub(&hit->pos, &arm_a, &arm_a);
    RR_vec3Cross(&arm_a, &hit->normal, &arm_a_x_normal);
    inertia_a = RR_bodyInertiaAbout(a, &arm_a_x_normal, 1);
    RR_vec3Sub(&hit->pos, &arm_b, &arm_b);
    RR_vec3Cross(&arm_b, &hit->normal, &arm_b_x_normal);
    inertia_b = RR_bodyInertiaAbout(b, &arm_b_x_normal, 1);
    impulse = RR_vec3Dot(&b->vel_next, &hit->normal) + RR_vec3Dot(&b->ang_vel_next, &arm_b_x_normal)
        - RR_vec3Dot(&a->vel_next, &hit->normal) - RR_vec3Dot(&a->ang_vel_next, &arm_a_x_normal);
    arm_a_sq = RR_vec3Dot(&arm_a_x_normal, &arm_a_x_normal);
    arm_b_sq = RR_vec3Dot(&arm_b_x_normal, &arm_b_x_normal);
    impulse *= stop_factor;
    impulse /= (1.0f / a->params.mass + 1.0f / b->params.mass + arm_a_sq / inertia_a + arm_b_sq / inertia_b);
    min_impulse = s_hit_min_impulse * 0.5f * (a->params.mass + b->params.mass);
    if (impulse < min_impulse) {
        impulse = min_impulse;
    }
    impulse += s_hit_depth_impulse * 0.5f * (a->params.mass + b->params.mass) * hit->depth;
    RR_vec3Scale(&hit->normal, &impulse_vec, impulse);
    RR_vec3AddMaxLength(&a->impulse, &impulse_vec, &a->impulse);
    RR_vec3Scale(&hit->normal, &impulse_vec, -impulse);
    RR_vec3AddMaxLength(&b->impulse, &impulse_vec, &b->impulse);
    RR_vec3Scale(&arm_a_x_normal, &arm_a_x_normal, impulse);
    RR_vec3AddMaxLength(&a->ang_impulse, &arm_a_x_normal, &a->ang_impulse);
    RR_vec3Scale(&arm_b_x_normal, &arm_b_x_normal, -impulse);
    RR_vec3AddMaxLength(&b->ang_impulse, &arm_b_x_normal, &b->ang_impulse);
    return impulse;
}

// Pushes a body away from something that cannot move. stop_factor 1 takes away the speed against it, 2 would throw the
// body back as fast. Returns the size of the impulse.
f32 RR_bodyImpulse(Body *body, Hit *hit, f32 stop_factor) {
    Vec3f arm, arm_x_normal, impulse_vec;
    f32 inertia, impulse, arm_sq, min_impulse;

    RR_vec3Lerp(&body->pos, &body->pos_next, &arm, hit->t);
    RR_vec3Sub(&hit->pos, &arm, &arm);
    RR_vec3Cross(&arm, &hit->normal, &arm_x_normal);
    inertia = RR_bodyInertiaAbout(body, &arm_x_normal, 1);
    impulse =
        (-RR_vec3Dot(&body->vel_next, &hit->normal) - RR_vec3Dot(&body->ang_vel_next, &arm_x_normal)) * stop_factor;
    arm_sq = RR_vec3Dot(&arm_x_normal, &arm_x_normal);
    impulse = impulse / (1.0f / body->params.mass + arm_sq / inertia);
    min_impulse = s_hit_min_impulse * body->params.mass;
    if (impulse < min_impulse) {
        impulse = min_impulse;
    }
    impulse += s_hit_depth_impulse * body->params.mass * hit->depth;
    RR_vec3Scale(&hit->normal, &impulse_vec, impulse);
    RR_vec3AddMaxLength(&body->impulse, &impulse_vec, &body->impulse);
    RR_vec3Scale(&arm_x_normal, &arm_x_normal, impulse);
    RR_vec3AddMaxLength(&body->ang_impulse, &arm_x_normal, &body->ang_impulse);
    return impulse;
}

// Whether two bodies, dist apart, could touch in this step. The three after it do the same for a bike: dir is the
// direction to the other, as a bike reaches further along its length than to the side.
s32 RR_bodyNearBody(Body *a, Body *b, f32 dist) {
    Vec3f relative_step;

    RR_vec3Sub(&a->step, &b->step, &relative_step);
    if (a->params.max_radius + b->params.max_radius + RR_vec3Length(&relative_step) < dist) {
        return 0;
    }
    return 1;
}

s32 RR_bikeNearBike(Body *a, Body *b, Vec3f *dir, f32 dist) {
    Vec3f relative_step;
    f32 step_len, reach_a, reach_b;

    RR_vec3Sub(&a->step, &b->step, &relative_step);
    step_len = RR_vec3Length(&relative_step);
    reach_a =
        a->params.radius * 1.1f + fabsf(RR_vec3Dot(&a->axis_x, dir)) * (a->params.max_radius - a->params.radius * 0.9f);
    reach_b =
        b->params.radius * 1.1f + fabsf(RR_vec3Dot(&b->axis_x, dir)) * (b->params.max_radius - b->params.radius * 0.9f);
    if (reach_a + reach_b + step_len < dist) {
        return 0;
    }
    return 1;
}

s32 RR_bikeNearRider(Body *bike_body, Body *rider_body, Vec3f *dir, f32 dist) {
    Vec3f relative_step;
    f32 step_len;

    RR_vec3Sub(&bike_body->step, &rider_body->step, &relative_step);
    step_len = RR_vec3Length(&relative_step);
    if (bike_body->params.radius * 1.1f + fabsf(RR_vec3Dot(&bike_body->axis_x, dir)) *
        (bike_body->params.max_radius - bike_body->params.radius * 0.9f) +
        rider_body->params.max_radius + step_len < dist) {
        return 0;
    }
    return 1;
}

// Level distances only.
s32 RR_bikeNearProp(Body *bike_body, Prop *prop, Vec3f *dir, f32 dist) {
    Body *prop_body = &prop->body;
    Vec3f relative_step;
    f32 step_len;

    RR_vec3Sub(&bike_body->step, &prop_body->step, &relative_step);
    relative_step.z = 0.0f;
    step_len = RR_vec3Length(&relative_step);
    if (bike_body->params.radius + fabsf(RR_vec3Dot(&bike_body->axis_x, dir)) *
        (bike_body->params.max_radius - bike_body->params.radius) +
        prop_body->params.radius + step_len < dist) {
        return 0;
    }
    return 1;
}

// Finds the first touch of two bodies in this step and describes it in hit, without pushing them. Returns whether they
// touch.
s32 RR_bodyFindHit(Body *a, Body *b, Hit *hit) {
    s32 *count_a = &a->params.spheres.count;
    s32 *count_b = &b->params.spheres.count;
    SphereSet *prev_a = &a->prev;
    SphereSet *prev_b = &b->prev;
    SphereSet *cur_a = &a->cur;
    SphereSet *cur_b = &b->cur;
    Vec3f center_a, center_b;
    f32 first_t = 1.0f;
    s32 found = 0;
    s32 i, j;
    f32 t;

    if (a->spheres_ready == 0) {
        RR_bodySpheresUpdate(a);
    }
    if (b->spheres_ready == 0) {
        RR_bodySpheresUpdate(b);
    }
    hit->depth = 0.0f;
    for (i = 0; i < *count_a; i++) {
        for (j = 0; j < *count_b; j++) {
            if (RR_vec3DistanceSq(&prev_a->p[i], &prev_b->p[j]) <
                (bodyRadii(a)[i] + bodyRadii(b)[j]) * (bodyRadii(a)[i] + bodyRadii(b)[j])) {
                t = 0.0f;
            } else {
                t = RR_sphereSweepTime(
                    &prev_a->p[i], &cur_a->p[i], bodyRadii(a)[i], &prev_b->p[j], &cur_b->p[j], bodyRadii(b)[j]);
            }
            if (0.0f <= t && t < first_t) {
                found = 1;
                first_t = t;
                hit->i = i;
                hit->j = j;
                hit->t = t;
                RR_vec3Lerp(&prev_a->p[i], &cur_a->p[i], &center_a, t);
                RR_vec3Lerp(&prev_b->p[j], &cur_b->p[j], &center_b, t);
                RR_vec3Lerp(&center_a, &center_b, &hit->pos, bodyRadii(a)[i] / (bodyRadii(a)[i] + bodyRadii(b)[j]));
                RR_vec3Sub(&center_a, &center_b, &hit->normal);
                RR_vec3Normalize(&hit->normal);
            }
        }
    }
    return found;
}

// Pushes two bodies apart, once for each pair of spheres that touch.
f32 RR_bodyHitBody(Body *a, Body *b) {
    s32 *count_a = &a->params.spheres.count;
    s32 *count_b = &b->params.spheres.count;
    SphereSet *prev_a = &a->prev;
    SphereSet *prev_b = &b->prev;
    SphereSet *cur_a = &a->cur;
    SphereSet *cur_b = &b->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f center_a, center_b;
    f32 max_impulse = 0.0f;
    s32 i, j;
    f32 t, dist, impulse;

    if (a->spheres_ready == 0) {
        RR_bodySpheresUpdate(a);
    }
    if (b->spheres_ready == 0) {
        RR_bodySpheresUpdate(b);
    }
    for (i = 0; i < *count_a; i++) {
        for (j = 0; j < *count_b; j++) {
            // Squared here, the root is only taken if they overlap.
            dist = RR_vec3DistanceSq(&prev_a->p[i], &prev_b->p[j]);
            if (dist < (bodyRadii(a)[i] + bodyRadii(b)[j]) * (bodyRadii(a)[i] + bodyRadii(b)[j])) {
                t = 0.0f;
            } else {
                t = RR_sphereSweepTime(
                    &prev_a->p[i], &cur_a->p[i], bodyRadii(a)[i], &prev_b->p[j], &cur_b->p[j], bodyRadii(b)[j]);
            }
            if (0.0f <= t && t < 1.0f) {
                hit->i = i;
                hit->j = j;
                hit->t = t;
                RR_vec3Lerp(&prev_a->p[i], &cur_a->p[i], &center_a, t);
                RR_vec3Lerp(&prev_b->p[j], &cur_b->p[j], &center_b, t);
                RR_vec3Lerp(&center_a, &center_b, &hit->pos, bodyRadii(a)[i] / (bodyRadii(a)[i] + bodyRadii(b)[j]));
                RR_vec3Sub(&center_a, &center_b, &hit->normal);
                RR_vec3Normalize(&hit->normal);
                if (hit->t == 0.0f) {
                    dist = sqrtf(dist);
                    hit->depth = bodyRadii(a)[i] + bodyRadii(b)[j] - dist;
                } else {
                    hit->depth = 0.0f;
                }
                impulse = RR_bodyPairImpulse(a, b, hit);
                if (max_impulse < impulse) {
                    max_impulse = impulse;
                }
            }
        }
    }
    return max_impulse;
}

// A body's spheres against a prop that stands: an upright cylinder.
f32 RR_bodyHitProp(Body *body, Prop *prop) {
    Body *prop_body = &prop->body;
    s32 *count = &body->params.spheres.count;
    SphereSet *prev = &body->prev;
    SphereSet *cur = &body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f center, foot_at_t, foot, foot_next;
    Vec2f prop_xy, own_xy;
    f32 max_impulse = 0.0f;
    s32 i;
    f32 height, radius, dist, t, impulse;

    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    }
    RR_vec3Copy(&prop_body->pos, &foot);
    foot.z -= prop->height * 0.5f;
    RR_vec3Copy(&prop_body->pos_next, &foot_next);
    foot_next.z -= prop->height * 0.5f;
    RR_vec3ToVec2(&prop_body->pos, &prop_xy);
    RR_vec3ToVec2(&body->pos, &own_xy);
    radius = prop_body->params.radius;
    height = prop->height;
    for (i = 0; i < *count; i++) {
        RR_vec3ToVec2(&body->prev.p[i], &own_xy);
        dist = RR_vec2Distance(&own_xy, &prop_xy);
        if (body->prev.p[i].z >= foot.z && body->prev.p[i].z <= foot.z + height && dist < bodyRadii(body)[i] + radius) {
            hit->depth = bodyRadii(body)[i] + radius - dist;
            t = 0.0f;
            RR_vec3Copy(&body->prev.p[i], &center);
            RR_vec3Copy(&foot, &foot_at_t);
        } else {
            t = RR_circleSweepTime((Vec2f *)&body->prev.p[i], (Vec2f *)&body->cur.p[i], bodyRadii(body)[i],
                (Vec2f *)&foot, (Vec2f *)&foot_next, radius);
            center.z = body->prev.p[i].z + t * (cur->p[i].z - body->prev.p[i].z);
            foot_at_t.z = foot.z + t * (foot_next.z - foot.z);
            if (foot_at_t.z <= center.z && center.z <= foot_at_t.z + height) {
                center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
                center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
                foot_at_t.x = foot.x + t * (foot_next.x - foot.x);
                foot_at_t.y = foot.y + t * (foot_next.y - foot.y);
            } else {
                t = SWEEP_MISS_HEIGHT;
            }
            hit->depth = 0.0f;
        }
        if (0.0f <= t && t < 1.0f) {
            hit->t = t;
            hit->i = i;
            hit->normal.x = center.x - foot_at_t.x;
            hit->normal.y = center.y - foot_at_t.y;
            hit->normal.z = 0.0f;
            RR_vec3Normalize(&hit->normal);
            hit->pos.x = foot_at_t.x + hit->normal.x * radius;
            hit->pos.y = foot_at_t.y + hit->normal.y * radius;
            hit->pos.z = center.z;
            impulse = RR_bodyPairImpulse(body, prop_body, hit);
            if (max_impulse < impulse) {
                max_impulse = impulse;
            }
        }
    }
    return max_impulse;
}

// The same for a bike, which may hop over the prop.
f32 RR_bikeHitProp(Bike *bike, Prop *prop) {
    Body *body = &bike->body;
    Body *prop_body = &prop->body;
    s32 *count = &body->params.spheres.count;
    SphereSet *prev = &body->prev;
    SphereSet *cur = &body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f center, foot_at_t, foot, foot_next, impulse_vec, hop_dir;
    Vec2f prop_xy, own_xy;
    f32 max_impulse = 0.0f;
    s32 i;
    f32 height, radius, dist, t, impulse;

    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    }
    RR_vec3Copy(&prop_body->pos, &foot);
    foot.z -= prop->height * 0.5f;
    RR_vec3Copy(&prop_body->pos_next, &foot_next);
    foot_next.z -= prop->height * 0.5f;
    RR_vec3ToVec2(&prop_body->pos, &prop_xy);
    RR_vec3ToVec2(&body->pos, &own_xy);
    radius = prop_body->params.radius;
    height = prop->height;
    for (i = 0; i < *count; i++) {
        if (bike->hop_step != 0) {
            continue;
        }
        RR_vec3ToVec2(&body->prev.p[i], &own_xy);
        dist = RR_vec2Distance(&own_xy, &prop_xy);
        if (body->prev.p[i].z >= foot.z && body->prev.p[i].z <= foot.z + height && dist < bodyRadii(body)[i] + radius) {
            hit->depth = bodyRadii(body)[i] + radius - dist;
            t = 0.0f;
            RR_vec3Copy(&body->prev.p[i], &center);
            RR_vec3Copy(&foot, &foot_at_t);
        } else {
            t = RR_circleSweepTime((Vec2f *)&body->prev.p[i], (Vec2f *)&body->cur.p[i], bodyRadii(body)[i],
                (Vec2f *)&foot, (Vec2f *)&foot_next, radius);
            center.z = body->prev.p[i].z + t * (cur->p[i].z - body->prev.p[i].z);
            foot_at_t.z = foot.z + t * (foot_next.z - foot.z);
            if (foot_at_t.z <= center.z && center.z <= foot_at_t.z + height) {
                center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
                center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
                foot_at_t.x = foot.x + t * (foot_next.x - foot.x);
                foot_at_t.y = foot.y + t * (foot_next.y - foot.y);
            } else {
                t = SWEEP_MISS_HEIGHT;
            }
            hit->depth = 0.0f;
        }
        if (0.0f <= t && t < 1.0f) {
            hit->t = t;
            hit->i = i;
            hit->normal.x = center.x - foot_at_t.x;
            hit->normal.y = center.y - foot_at_t.y;
            hit->normal.z = 0.0f;
            RR_vec3Normalize(&hit->normal);
            hit->pos.x = foot_at_t.x + hit->normal.x * radius;
            hit->pos.y = foot_at_t.y + hit->normal.y * radius;
            hit->pos.z = center.z;
            if (RR_bikeCanHopOver(bike)) {
                impulse = RR_vec3Dot(&prop_body->vel_next, &hit->normal) - RR_vec3Dot(&body->vel_next, &hit->normal);
                impulse /= 1.0f / body->params.mass + 1.0f / prop_body->params.mass;
                impulse += 2.0f;
                impulse *= 2.0f * s_hop_speed_factor;
                RR_vec3Copy(&hit->normal, &hop_dir);
                hop_dir.z = s_hop_up;
                RR_vec3Normalize(&hop_dir);
                RR_vec3Scale(&hop_dir, &impulse_vec, impulse);
                RR_vec3AddMaxLength(&body->impulse, &impulse_vec, &body->impulse);
                RR_vec3Scale(&hit->normal, &impulse_vec, -impulse);
                RR_vec3AddMaxLength(&prop_body->impulse, &impulse_vec, &prop_body->impulse);
                bike->hop_step = 1;
                bike->on_top[BIKE_POINT_REAR_WHEEL] = 1;
                if (prop->state == PROP_STATE_STANDING || prop->state == PROP_STATE_WALKING) {
                    bike->rear_wheel_top = prop->body.pos.z + prop->height * 0.5f;
                } else {
                    bike->rear_wheel_top = prop->body.pos.z + prop->body.params.spheres.r[0];
                }
            } else {
                impulse = RR_bodyPairImpulse(body, prop_body, hit);
            }
            if (max_impulse < impulse) {
                max_impulse = impulse;
            }
        }
    }
    return max_impulse;
}

// When a moving circle first touches one that stands still, 0 - 1, or SWEEP_MISS.
f32 RR_circlePointSweepTime(Vec2f *from, Vec2f *to, f32 radius, Vec2f *center, f32 center_radius) {
    f32 t0, t1;
    f32 motion_x, motion_y, offset_x, offset_y;
    s32 root_count;
    s32 roots;

    motion_x = to->x - from->x;
    motion_y = to->y - from->y;
    offset_x = from->x - center->x;
    offset_y = from->y - center->y;
    roots =
        RR_solveQuadratic(motion_x * motion_x + motion_y * motion_y, (offset_x * motion_x + offset_y * motion_y) * 2.0f,
            offset_x * offset_x + offset_y * offset_y - (radius + center_radius) * (radius + center_radius), &t0, &t1);
    root_count = roots;
    if (roots == 0) {
        return SWEEP_MISS;
    }
    if (root_count == 2 && t1 < t0) {
        t0 = t1;
    }
    return t0;
}

// A body's spheres against an upright cylinder whose foot is at pos. hardness: 1 for a solid one, less for a young
// tree.
f32 RR_bodyHitPost(Body *body, Vec3f *pos, f32 radius, f32 height, f32 hardness) {
    s32 *count = &body->params.spheres.count;
    SphereSet *prev = &body->prev;
    SphereSet *cur = &body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec2f post_xy, own_xy, step_xy;
    Vec3f center;
    f32 max_impulse;
    s32 i;
    f32 dist, t, impulse;

    RR_vec3ToVec2(&body->pos, &own_xy);
    RR_vec3ToVec2(pos, &post_xy);
    RR_vec3ToVec2(&body->step, &step_xy);
    dist = RR_vec2Distance(&own_xy, &post_xy);
    max_impulse = 0.0f;
    if (radius + body->params.max_radius + RR_vec2Length(&step_xy) < dist) {
        return max_impulse;
    }
    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    }
    for (i = 0; i < *count; i++) {
        RR_vec3ToVec2(&body->prev.p[i], &own_xy);
        dist = RR_vec2Distance(&own_xy, &post_xy);
        if (body->prev.p[i].z >= pos->z && body->prev.p[i].z <= pos->z + height && dist < bodyRadii(body)[i] + radius) {
            hit->depth = bodyRadii(body)[i] + radius - dist;
            t = 0.0f;
            RR_vec3Copy(&body->prev.p[i], &center);
        } else {
            t = RR_circlePointSweepTime(
                (Vec2f *)&body->prev.p[i], (Vec2f *)&body->cur.p[i], bodyRadii(body)[i], (Vec2f *)pos, radius);
            center.z = body->prev.p[i].z + t * (cur->p[i].z - body->prev.p[i].z);
            if (pos->z <= center.z && center.z <= pos->z + height) {
                center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
                center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            } else {
                t = SWEEP_MISS_HEIGHT;
            }
            hit->depth = 0.0f;
        }
        if (0.0f <= t && t < 1.0f) {
            hit->t = t;
            hit->i = i;
            hit->normal.x = center.x - pos->x;
            hit->normal.y = center.y - pos->y;
            hit->normal.z = 0.0f;
            RR_vec3Normalize(&hit->normal);
            hit->pos.x = pos->x + hit->normal.x * radius;
            hit->pos.y = pos->y + hit->normal.y * radius;
            hit->pos.z = center.z;
            impulse = RR_bodyImpulse(body, hit, hardness + 0.02f);
            if (max_impulse < impulse) {
                max_impulse = impulse;
            }
        }
    }
    return max_impulse;
}

// The same for a bike, which may hop over the post if it is low enough.
f32 RR_bikeHitPost(Bike *bike, Vec3f *pos, f32 radius, f32 height, f32 hardness) {
    Body *body = &bike->body;
    Body *same_body = body;     // the ROM keeps the pointer twice
    s32 *count = &body->params.spheres.count;
    SphereSet *prev = &same_body->prev;
    SphereSet *cur = &same_body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f impulse_vec;
    Vec2f post_xy, own_xy, step_xy;
    Vec3f center;
    f32 max_impulse;
    f32 zero;
    s32 i;
    f32 dist, t, impulse;

    RR_vec3ToVec2(&body->pos, &own_xy);
    RR_vec3ToVec2(pos, &post_xy);
    RR_vec3ToVec2(&body->step, &step_xy);
    dist = RR_vec2Distance(&own_xy, &post_xy);
    max_impulse = 0.0f;
    if (radius + body->params.max_radius + RR_vec2Length(&step_xy) < dist) {
        return max_impulse;
    }
    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(same_body);
    }
    // This loop and zero are on purpose: with a plain for loop the code differs from the ROM.
    i = 0;
    if (i < *count) {
        zero = max_impulse;
        do {
            RR_vec3ToVec2(&same_body->prev.p[i], &own_xy);
            dist = RR_vec2Distance(&own_xy, &post_xy);
            if (same_body->prev.p[i].z >= pos->z && same_body->prev.p[i].z <= pos->z + height &&
                dist < bodyRadii(same_body)[i] + radius) {
                hit->depth = bodyRadii(same_body)[i] + radius - dist;
                t = 0.0f;
                RR_vec3Copy(&same_body->prev.p[i], &center);
            } else {
                t = RR_circlePointSweepTime((Vec2f *)&same_body->prev.p[i], (Vec2f *)&same_body->cur.p[i],
                    bodyRadii(same_body)[i], (Vec2f *)pos, radius);
                center.z = same_body->prev.p[i].z + t * (cur->p[i].z - same_body->prev.p[i].z);
                if (pos->z <= center.z && center.z <= pos->z + height) {
                    center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
                    center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
                } else {
                    t = SWEEP_MISS_HEIGHT;
                }
                hit->depth = 0.0f;
            }
            if (zero <= t && t < 1.0f) {
                hit->t = t;
                hit->i = i;
                hit->normal.x = center.x - pos->x;
                hit->normal.y = center.y - pos->y;
                hit->normal.z = zero;
                RR_vec3Normalize(&hit->normal);
                hit->pos.x = pos->x + hit->normal.x * radius;
                hit->pos.y = pos->y + hit->normal.y * radius;
                hit->pos.z = center.z;
                if (pos->z + height < body->pos.z + s_hop_reach && RR_bikeCanHopOver(bike)) {
                    if (bike->hop_step != 0) {
                        continue;
                    }
                    impulse = -RR_vec3Dot(&bike->body.vel, &hit->normal);
                    if (impulse < zero) {
                        impulse = zero;
                    }
                    impulse = s_hop_min_speed + s_hop_speed_factor * impulse;
                    impulse *= body->params.mass;
                    impulse *= (hardness + 1.0f) * 0.5f;
                    hit->normal.z = s_hop_up;
                    RR_vec3Normalize(&hit->normal);
                    RR_vec3Scale(&hit->normal, &impulse_vec, impulse);
                    RR_vec3AddMaxLength(&body->impulse, &impulse_vec, &body->impulse);
                    bike->hop_step = 1;
                } else {
                    if (i == BIKE_SPHERE_BODY && RR_instNearView(bike->inst)) {
                        RR_scrapeSparksAdd(&hit->pos, &body->vel, &hit->normal, bike->racer->is_cpu);
                    }
                    impulse = RR_bodyImpulse(body, hit, hardness + 0.02f);
                }
                if (max_impulse < impulse) {
                    max_impulse = impulse;
                }
            }
        } while (++i < *count);
    }
    return max_impulse;
}

// Whether a rider touches the pickup at pos in this step and can take it (RR_riderTakePickup). It reaches 4 lower
// than pos.
s32 RR_riderTouchPickup(Rider *rider, Vec3f *pos, f32 radius, f32 height, s32 pickup) {
    Vec2f pickup_xy, own_xy, step_xy;
    Vec3f center;
    f32 dist, t;
    s32 i;
    Body *body = &rider->body;
    s32 *count = &rider->body.params.spheres.count;
    SphereSet *cur = &body->cur;

    RR_vec3ToVec2(&rider->body.pos, &own_xy);
    RR_vec3ToVec2(pos, &pickup_xy);
    RR_vec3ToVec2(&rider->body.step, &step_xy);
    dist = RR_vec2Distance(&own_xy, &pickup_xy);
    if (radius + body->params.max_radius + RR_vec2Length(&step_xy) < dist) {
        return 0;
    }
    pos->z -= 4.0f;
    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    }
    for (i = 0; i < *count; i++) {
        RR_vec3ToVec2(&body->prev.p[i], &own_xy);
        dist = RR_vec2Distance(&own_xy, &pickup_xy);
        if (pos->z <= body->prev.p[i].z && body->prev.p[i].z <= pos->z + height && dist < bodyRadii(body)[i] + radius) {
            t = 0.0f;
        } else {
            t = RR_circlePointSweepTime(
                (Vec2f *)&body->prev.p[i], (Vec2f *)&body->cur.p[i], bodyRadii(body)[i], (Vec2f *)pos, radius);
            center.z = body->prev.p[i].z + t * (cur->p[i].z - body->prev.p[i].z);
            if (!(pos->z <= center.z && center.z <= pos->z + height)) {
                t = SWEEP_MISS_HEIGHT;
            }
        }
        if (0.0f <= t && t < 1.0f) {
            pos->z += 4.0f;
            return RR_riderTakePickup(rider, pickup);
        }
    }
    pos->z += 4.0f;
    return 0;
}

// When a sphere first touches the upright plane through v0 and v1, 0 - 1, or SWEEP_MISS; the ends and the height are
// left to the caller. depth: how far it is in already (then the time is 0).
f32 RR_sphereWallSweepTime(Vec3f *from, Vec3f *to, f32 radius, Vec3f *v0, Vec3f *v1, f32 *depth) {
    Vec3f normal, edge, up, from_v0, motion;
    f32 side, dist, normal_motion, t;

    side = 1.0f;
    up.x = up.y = 0.0f;
    up.z = 1.0f;
    RR_vec3Sub(to, from, &motion);
    RR_vec3Sub(v1, v0, &edge);
    RR_vec3Cross(&up, &edge, &normal);
    RR_vec3Normalize(&normal);
    RR_vec3Sub(from, v0, &from_v0);
    dist = RR_vec3Dot(&from_v0, &normal);
    if (dist < 0.0f) {
        side = -1.0f;
    }
    if (radius < dist * side) {
        normal_motion = RR_vec3Dot(&motion, &normal);
        if (normal_motion * side < 0.0f) {
            t = (radius * side - dist) / normal_motion;
        } else {
            t = SWEEP_MISS;
        }
        *depth = 0.0f;
    } else {
        *depth = radius - dist * side;
        t = 0.0f;
    }
    return t;
}

// The same for a triangle, whose edges count too.
f32 RR_sphereTriSweepTime(Vec3f *from, Vec3f *to, f32 radius, Vec3f *v0, Vec3f *v1, Vec3f *v2, f32 *depth) {
    Vec3f normal, edge01, edge02, edge12, from_corner, motion, center, edge_x_offset;
    f32 side, dist, normal_motion, t, outside_dist, edge_dist;
    s32 inside;

    RR_vec3Sub(to, from, &motion);
    side = 1.0f;
    RR_vec3Sub(v1, v0, &edge01);
    RR_vec3Sub(v2, v0, &edge02);
    RR_vec3Cross(&edge01, &edge02, &normal);
    RR_vec3Normalize(&normal);
    RR_vec3Sub(from, v0, &from_corner);
    dist = RR_vec3Dot(&from_corner, &normal);
    if (dist < 0.0f) {
        side = -1.0f;
    }
    if (radius < dist * side) {
        normal_motion = RR_vec3Dot(&motion, &normal);
        if (normal_motion * side < 0.0f) {
            *depth = 0.0f;
            t = (radius * side - dist) / normal_motion;
        } else {
            *depth = 0.0f;
            t = SWEEP_MISS;
        }
    } else {
        *depth = radius - dist * side;
        t = 0.0f;
    }
    if (1.0f < t) {
        return t;
    }
    outside_dist = 0.0f;
    if (t < outside_dist) {
        return t;
    }
    RR_vec3Lerp(from, to, &center, t);
    inside = 1;
    RR_vec3Sub(&center, v0, &from_corner);
    RR_vec3Cross(&edge01, &from_corner, &edge_x_offset);
    if (RR_vec3Dot(&edge_x_offset, &normal) < 0.0f) {
        inside = 0;
        edge_dist = RR_vec3SegmentDistance(v0, v1, &center);
        if (outside_dist < edge_dist) {
            outside_dist = edge_dist;
        }
    }
    RR_vec3Cross(&from_corner, &edge02, &edge_x_offset);
    if (RR_vec3Dot(&edge_x_offset, &normal) < 0.0f) {
        inside = 0;
        edge_dist = RR_vec3SegmentDistance(v0, v2, &center);
        if (outside_dist < edge_dist) {
            outside_dist = edge_dist;
        }
    }
    RR_vec3Sub(v2, v1, &edge12);
    RR_vec3Sub(&center, v1, &from_corner);
    RR_vec3Cross(&edge12, &from_corner, &edge_x_offset);
    if (RR_vec3Dot(&edge_x_offset, &normal) < 0.0f) {
        inside = 0;
        edge_dist = RR_vec3SegmentDistance(v1, v2, &center);
        if (outside_dist < edge_dist) {
            outside_dist = edge_dist;
        }
    }
    if (inside || outside_dist < radius) {
        return t;
    }
    return SWEEP_MISS_TRIANGLE;
}

// A body's spheres against an upright wall: bottom edge v0 - v1 (it may slope), height high. Applies an impulse for
// each sphere that touches it and returns the largest one.
f32 RR_bodyHitWall(Body *body, Vec3f *v0, Vec3f *v1, f32 height) {
    BodySpheres *spheres = &body->params.spheres;
    s32 *count = &spheres->count;
    SphereSet *prev = &body->prev;
    SphereSet *cur = &body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f hit_center, center, up, dir, normal, body_from_v0, center_from_v0;
    f32 depth;
    f32 max_impulse = 0.0f;
    f32 body_side;
    s32 i;
    f32 t, impulse, dist, center_side, slope, inv_length, along, margin, bottom_z;

    body_side = center_side = 1.0f;
    up.x = up.y = 0.0f;
    up.z = 1.0f;
    RR_vec3Sub(v1, v0, &dir);
    RR_vec3Cross(&up, &dir, &normal);
    RR_vec3Normalize(&normal);
    RR_vec3Sub(&body->pos, v0, &body_from_v0);
    t = RR_vec3Dot(&body_from_v0, &normal);      // for now t is the distance from the wall
    if (t < 0.0f) {
        body_side = -1.0f;
    }
    if (body->params.max_radius < t * body_side &&
        body->params.max_radius < (t + RR_vec3Dot(&body->step, &normal)) * body_side) {
        return max_impulse;
    }
    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    }
    // From here dir is level and has length 1; slope is how much the wall rises from v0 to v1.
    slope = dir.z;
    dir.z = 0.0f;
    inv_length = 1.0f / RR_vec3Normalize(&dir);
    for (i = 0; i < *count; i++) {
        t = RR_sphereWallSweepTime(&prev->p[i], &cur->p[i], spheres->r[i], v0, v1, &depth);
        if (0.0f <= t && t < 1.0f) {
            center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            center.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            RR_vec3Sub(&center, v0, &center_from_v0);
            // along: 0 at v0, 1 at v1.
            along = RR_vec3Dot(&center_from_v0, &dir) * inv_length;
            margin = spheres->r[i] * inv_length;
            if (0.0f - margin <= along && along <= margin + 1.0f) {
                bottom_z = v0->z + slope * along;
                if (bottom_z - spheres->r[i] <= center.z && center.z <= bottom_z + height + spheres->r[i]) {
                    hit->t = t;
                    RR_vec3Copy(&center, &hit_center);
                    hit->i = i;
                    if (hit->t == 0.0f) {
                        hit->depth = depth;
                    } else {
                        hit->depth = 0.0f;
                    }
                    RR_vec3Sub(&hit_center, v0, &center_from_v0);
                    dist = RR_vec3Dot(&center_from_v0, &normal);
                    center_side = 1.0f;
                    if (dist < 0.0f) {
                        center_side = -1.0f;
                    }
                    // The normal towards the side the body was on, and the point of the surface next to the centre.
                    if (0.0f < body_side) {
                        RR_vec3Copy(&normal, &hit->normal);
                    } else {
                        hit->normal.x = -normal.x;
                        hit->normal.y = -normal.y;
                        hit->normal.z = 0.0f;
                    }
                    if (body_side != center_side) {
                        dist = 0.0f;
                    }
                    hit->pos.x = hit_center.x - hit->normal.x * dist * center_side;
                    hit->pos.y = hit_center.y - hit->normal.y * dist * center_side;
                    hit->pos.z = hit_center.z;
                    impulse = RR_bodyImpulse(body, hit, 1.02f);
                    if (max_impulse < impulse) {
                        max_impulse = impulse;
                    }
                }
            }
        }
    }
    return max_impulse;
}

// The bike's version of RR_bodyHitWall, over five spheres (BIKE_SPHERE_). The wheels see the wall 0.25 lower. A bike in
// the air or on its rear wheel (RR_bikeCanHopOver) that comes over the top is thrown up and over once (hop_step),
// noting the top's height (on_top, front_wheel_top - rear_top).
f32 RR_bikeHitWall(Bike *bike, Vec3f *v0, Vec3f *v1, f32 height) {
    Body *body = &bike->body;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f prev[BIKE_SPHERE_COUNT];
    Vec3f cur[BIKE_SPHERE_COUNT];
    f32 radii[BIKE_SPHERE_COUNT];
    Vec3f impulse_vec, hit_center, center, up, dir, normal, body_from_v0, center_from_v0, old_impulse;
    f32 depth;
    f32 body_side;
    f32 max_impulse = 0.0f;
    s32 i;
    f32 slope, inv_length, full_height;
    f32 t, impulse, dist, center_side, along, margin, tail_x;

    body_side = center_side = 1.0f;
    up.x = up.y = 0.0f;
    up.z = 1.0f;
    RR_vec3Sub(v1, v0, &dir);
    RR_vec3Cross(&up, &dir, &normal);
    RR_vec3Normalize(&normal);
    RR_vec3Sub(&bike->body.pos, v0, &body_from_v0);
    t = RR_vec3Dot(&body_from_v0, &normal);      // for now t is the distance from the wall
    if (t < 0.0f) {
        body_side = -1.0f;
    }
    if (body->params.max_radius < t * body_side &&
        body->params.max_radius < (t + RR_vec3Dot(&bike->body.step, &normal)) * body_side) {
        return max_impulse;
    }
    // Where the five spheres are now and after this step.
    RR_vec3Copy(&body->pos, &prev[BIKE_SPHERE_BODY]);
    RR_vec3Copy(&body->pos_next, &cur[BIKE_SPHERE_BODY]);
    radii[BIKE_SPHERE_BODY] = body->params.radius;
    RR_vec3Copy(&bike->wheel[WHEEL_FRONT].pos, &prev[BIKE_SPHERE_FRONT_WHEEL]);
    RR_vec3Copy(&bike->wheel[WHEEL_FRONT].pos_next, &cur[BIKE_SPHERE_FRONT_WHEEL]);
    radii[BIKE_SPHERE_FRONT_WHEEL] = bike->wheel[WHEEL_FRONT].hit_radius;
    RR_vec3Copy(&bike->wheel[WHEEL_REAR].pos, &prev[BIKE_SPHERE_REAR_WHEEL]);
    RR_vec3Copy(&bike->wheel[WHEEL_REAR].pos_next, &cur[BIKE_SPHERE_REAR_WHEEL]);
    radii[BIKE_SPHERE_REAR_WHEEL] = bike->wheel[WHEEL_REAR].hit_radius;
    prev[BIKE_SPHERE_NOSE].x =
        bike->params.wheelbase * 0.5f * body->axis_x.x + bike->params.nose_height * body->axis_z.x;
    prev[BIKE_SPHERE_NOSE].y =
        bike->params.wheelbase * 0.5f * body->axis_x.y + bike->params.nose_height * body->axis_z.y;
    prev[BIKE_SPHERE_NOSE].z =
        bike->params.wheelbase * 0.5f * body->axis_x.z + bike->params.nose_height * body->axis_z.z;
    RR_vec3Add(&prev[BIKE_SPHERE_NOSE], &body->pos, &prev[BIKE_SPHERE_NOSE]);
    RR_vec3Copy(&bike->front_pos, &cur[BIKE_SPHERE_NOSE]);
    radii[BIKE_SPHERE_NOSE] = bike->params.nose_radius;
    tail_x = bike->params.wheelbase * -0.5f;
    prev[BIKE_SPHERE_TAIL].x = tail_x * body->axis_x.x + bike->params.tail_height * body->axis_z.x;
    prev[BIKE_SPHERE_TAIL].y = tail_x * body->axis_x.y + bike->params.tail_height * body->axis_z.y;
    prev[BIKE_SPHERE_TAIL].z = tail_x * body->axis_x.z + bike->params.tail_height * body->axis_z.z;
    RR_vec3Add(&prev[BIKE_SPHERE_TAIL], &body->pos, &prev[BIKE_SPHERE_TAIL]);
    RR_vec3Copy(&bike->rear_pos, &cur[BIKE_SPHERE_TAIL]);
    radii[BIKE_SPHERE_TAIL] = bike->params.tail_radius;
    // From here dir is level and has length 1; slope is how much the wall rises from v0 to v1.
    slope = dir.z;
    dir.z = 0.0f;
    inv_length = 1.0f / RR_vec3Normalize(&dir);
    full_height = height;
    for (i = 0; i < BIKE_SPHERE_COUNT; i++) {
        if (i == BIKE_SPHERE_FRONT_WHEEL || i == BIKE_SPHERE_REAR_WHEEL) {
            height = full_height - 0.25f;
        } else {
            height = full_height;
        }
        t = RR_sphereWallSweepTime(&prev[i], &cur[i], radii[i], v0, v1, &depth);
        if (0.0f <= t && t < 1.0f) {
            center.x = prev[i].x + t * (cur[i].x - prev[i].x);
            center.y = prev[i].y + t * (cur[i].y - prev[i].y);
            center.z = prev[i].z + t * (cur[i].z - prev[i].z);
            RR_vec3Sub(&center, v0, &center_from_v0);
            // along: 0 at v0, 1 at v1.
            along = RR_vec3Dot(&center_from_v0, &dir) * inv_length;
            margin = radii[i] * inv_length;
            if (0.0f - margin <= along && along <= margin + 1.0f) {
                if (v0->z + slope * along - radii[i] <= center.z &&
                    center.z <= v0->z + slope * along + height + radii[i]) {
                    hit->t = t;
                    RR_vec3Copy(&center, &hit_center);
                    hit->i = i;
                    if (hit->t == 0.0f) {
                        hit->depth = depth;
                    } else {
                        hit->depth = 0.0f;
                    }
                    RR_vec3Sub(&hit_center, v0, &center_from_v0);
                    dist = RR_vec3Dot(&center_from_v0, &normal);
                    center_side = 1.0f;
                    if (dist < 0.0f) {
                        center_side = -1.0f;
                    }
                    // The normal towards the side the body was on, and the point of the surface next to the centre.
                    if (0.0f < body_side) {
                        RR_vec3Copy(&normal, &hit->normal);
                    } else {
                        hit->normal.x = -normal.x;
                        hit->normal.y = -normal.y;
                        hit->normal.z = 0.0f;
                    }
                    if (body_side != center_side) {
                        dist = 0.0f;
                    }
                    hit->pos.x = hit_center.x - hit->normal.x * dist * center_side;
                    hit->pos.y = hit_center.y - hit->normal.y * dist * center_side;
                    hit->pos.z = hit_center.z;
                    // Over the top, or off the wall.
                    if (v0->z + slope * along + height < body->pos.z + s_hop_reach &&
                        (RR_vec3Dot(&bike->forward_axis, &hit->normal) <= s_hop_max_facing ||
                            v0->z + slope * along + height < body->pos.z) &&
                        RR_bikeCanHopOver(bike)) {
                        if (bike->hop_step != 0) {
                            continue;
                        }
                        impulse = -RR_vec3Dot(&bike->body.vel, &hit->normal);
                        if (impulse < 0.0f) {
                            impulse = 0.0f;
                        }
                        impulse = s_hop_min_speed + s_hop_speed_factor * impulse;
                        impulse *= body->params.mass;
                        bike->on_top[BIKE_POINT_FRONT_WHEEL] = 1;
                        bike->front_wheel_top = v0->z + slope * along + height;
                        bike->on_top[BIKE_POINT_FRONT_END] = 1;
                        bike->front_top = v0->z + slope * along + height;
                        bike->on_top[BIKE_POINT_BODY] = 1;
                        bike->body_top = v0->z + slope * along + height;
                        bike->on_top[BIKE_POINT_REAR_WHEEL] = 1;
                        bike->rear_wheel_top = v0->z + slope * along + height;
                        bike->on_top[BIKE_POINT_REAR_END] = 1;
                        bike->rear_top = v0->z + slope * along + height;
                        hit->normal.z = s_hop_up;
                        RR_vec3Normalize(&hit->normal);
                        RR_vec3Scale(&hit->normal, &impulse_vec, impulse);
                        RR_vec3AddMaxLength(&body->impulse, &impulse_vec, &body->impulse);
                        bike->hop_step = 1;
                    } else if (i == BIKE_SPHERE_BODY) {
                        if (RR_instNearView(bike->inst)) {
                            RR_scrapeSparksAdd(&hit->pos, &body->vel, &hit->normal, bike->racer->is_cpu);
                        }
                        RR_vec3Copy(&body->impulse, &old_impulse);
                        impulse = RR_bodyImpulse(body, hit, 1.02f);
                        RR_vec3Sub(&body->impulse, &old_impulse, &impulse_vec);
                        RR_vec3Add(&bike->hit_impulse, &impulse_vec, &bike->hit_impulse);
                    } else {
                        impulse = RR_bodyImpulse(body, hit, 1.02f);
                    }
                    if (max_impulse < impulse) {
                        max_impulse = impulse;
                    }
                }
            }
        }
    }
    return max_impulse;
}

// A body's spheres against one track triangle (v1 is the corner both edges start from). Applies an
// impulse for each sphere that touches it and returns the largest one.
f32 RR_bodyHitTri(Body *body, Vec3f *v0, Vec3f *v1, Vec3f *v2) {
    BodySpheres *spheres = &body->params.spheres;
    s32 *count = &spheres->count;
    SphereSet *prev = &body->prev;
    SphereSet *cur = &body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f edge12, edge10, hit_center, center, normal, body_from_v1, center_from_v1;
    f32 depth;
    f32 max_impulse;
    f32 body_side;
    s32 i;
    f32 t, impulse, dist, center_side;

    RR_vec3Sub(v0, v1, &edge10);
    RR_vec3Sub(v2, v1, &edge12);
    RR_vec3Cross(&edge12, &edge10, &normal);
    RR_vec3Normalize(&normal);
    RR_vec3Sub(&body->pos, v1, &body_from_v1);
    dist = RR_vec3Dot(&body_from_v1, &normal);
    max_impulse = 0.0f;
    body_side = 1.0f;
    if (dist < 0.0f) {
        body_side = -1.0f;
    }
    if (body->params.max_radius < dist * body_side &&
        body->params.max_radius < (dist + RR_vec3Dot(&body->step, &normal)) * body_side) {
        return max_impulse;
    }
    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    }
    for (i = 0; i < *count; i++) {
        t = RR_sphereTriSweepTime(&prev->p[i], &cur->p[i], spheres->r[i], v0, v1, v2, &depth);
        if (0.0f <= t && t < 1.0f) {
            center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            center.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            hit->t = t;
            RR_vec3Copy(&center, &hit_center);
            hit->i = i;
            if (hit->t == 0.0f) {
                hit->depth = depth;
            } else {
                hit->depth = 0.0f;
            }
            RR_vec3Sub(&hit_center, v1, &center_from_v1);
            dist = RR_vec3Dot(&center_from_v1, &normal);
            center_side = 1.0f;
            if (dist < 0.0f) {
                center_side = -1.0f;
            }
            // The normal towards the side the body was on, and the point of the surface next to the centre.
            if (0.0f < body_side) {
                RR_vec3Copy(&normal, &hit->normal);
            } else {
                RR_vec3Scale(&normal, &hit->normal, -1.0f);
            }
            if (body_side != center_side) {
                dist = 0.0f;
            }
            hit->pos.x = hit_center.x - hit->normal.x * dist * center_side;
            hit->pos.y = hit_center.y - hit->normal.y * dist * center_side;
            hit->pos.z = hit_center.z - hit->normal.z * dist * center_side;
            impulse = RR_bodyImpulse(body, hit, 1.02f);
            if (max_impulse < impulse) {
                max_impulse = impulse;
            }
        }
    }
    return max_impulse;
}

// Sweeps a sphere against an upright box: front face v0 - v1, thickness behind it, height ignored. Returns the time of
// the first touch and the touched side's normal. Already touching: 0, with the overlap in *depth, or SWEEP_INSIDE_BOX
// if the centre is inside the box. Never touching: SWEEP_MISS.
f32 RR_sphereBoxSweepTime(
    Vec3f *from, Vec3f *to, f32 radius, Vec3f *v0, Vec3f *v1, f32 thickness, Vec3f *normal, f32 *depth) {
    Vec3f dir, up, from_v1;
    f32 length, face_dist0, face_dist1, end_dist0, end_dist1, face_t, end_t;

    up.x = up.y = 0.0f;
    up.z = 1.0f;
    RR_vec3Sub(v0, v1, &dir);
    length = RR_vec3Normalize(&dir);
    RR_vec3Cross(&up, &dir, normal);
    // Before and after the step. face_dist: in front of the face (the back is at -thickness); end_dist: past the v1 end
    // (the v0 end is at -length). face_t and end_t: when the sphere reaches that face or end.
    RR_vec3Sub(from, v1, &from_v1);
    face_dist0 = RR_vec3Dot(&from_v1, normal);
    end_dist0 = -RR_vec3Dot(&from_v1, &dir);
    RR_vec3Sub(to, v1, &from_v1);
    face_dist1 = RR_vec3Dot(&from_v1, normal);
    end_dist1 = -RR_vec3Dot(&from_v1, &dir);
    *depth = 0.0f;
    if (radius < face_dist0) {
        // Starts in front of the box.
        if (radius < face_dist1) {
            return SWEEP_MISS;
        }
        face_t = (radius - face_dist0) / (face_dist1 - face_dist0);
        if (radius < end_dist0) {
            if (radius < end_dist1) {
                return SWEEP_MISS;
            }
            end_t = (radius - end_dist0) / (end_dist1 - end_dist0);
            if (end_t < face_t) {
                return face_t;
            }
            RR_vec3Cross(&up, normal, normal);
            return end_t;
        } else if (end_dist0 < -(length + radius)) {
            if (end_dist1 < -(length + radius)) {
                return SWEEP_MISS;
            }
            end_t = (-(length + radius) - end_dist0) / (end_dist1 - end_dist0);
            if (end_t < face_t) {
                return face_t;
            }
            RR_vec3Cross(normal, &up, normal);
            return end_t;
        } else if (radius < end_dist1) {
            end_t = (radius - end_dist0) / (end_dist1 - end_dist0);
            if (face_t < end_t) {
                return face_t;
            }
            return SWEEP_MISS;
        } else if (end_dist1 < -(length + radius)) {
            end_t = (-(length + radius) - end_dist0) / (end_dist1 - end_dist0);
            if (face_t < end_t) {
                return face_t;
            }
            return SWEEP_MISS;
        }
        return face_t;
    } else if (face_dist0 < -(radius + thickness)) {
        // Starts behind it.
        if (face_dist1 < -(radius + thickness)) {
            return SWEEP_MISS;
        }
        face_t = (-(radius + thickness) - face_dist0) / (face_dist1 - face_dist0);
        if (radius < end_dist0) {
            if (radius < end_dist1) {
                return SWEEP_MISS;
            }
            end_t = (radius - end_dist0) / (end_dist1 - end_dist0);
            if (end_t < face_t) {
                RR_vec3Scale(normal, normal, -1.0f);
                return face_t;
            }
            RR_vec3Cross(&up, normal, normal);
            return end_t;
        } else if (end_dist0 < -(length + radius)) {
            if (end_dist1 < -(length + radius)) {
                return SWEEP_MISS;
            }
            end_t = (-(length + radius) - end_dist0) / (end_dist1 - end_dist0);
            if (end_t < face_t) {
                RR_vec3Scale(normal, normal, -1.0f);
                return face_t;
            }
            RR_vec3Cross(normal, &up, normal);
            return end_t;
        } else if (radius < end_dist1) {
            end_t = (radius - end_dist0) / (end_dist1 - end_dist0);
            if (face_t < end_t) {
                RR_vec3Scale(normal, normal, -1.0f);
                return face_t;
            }
            return SWEEP_MISS;
        } else if (end_dist1 < -(length + radius)) {
            end_t = (-(length + radius) - end_dist0) / (end_dist1 - end_dist0);
            if (face_t < end_t) {
                RR_vec3Scale(normal, normal, -1.0f);
                return face_t;
            }
            return SWEEP_MISS;
        }
        RR_vec3Scale(normal, normal, -1.0f);
        return face_t;
    }
    // Starts beside it, in line with its thickness: face_t is when the sphere leaves that band.
    if (radius < face_dist1) {
        face_t = (radius - face_dist0) / (face_dist1 - face_dist0);
    } else if (face_dist1 < -(radius + thickness)) {
        face_t = (-(radius + thickness) - face_dist0) / (face_dist1 - face_dist0);
    } else {
        face_t = 99.0f;
    }
    if (radius < end_dist0) {
        if (radius < end_dist1) {
            return SWEEP_MISS;
        }
        end_t = (radius - end_dist0) / (end_dist1 - end_dist0);
        if (end_t < face_t) {
            RR_vec3Cross(&up, normal, normal);
            return end_t;
        }
        return SWEEP_MISS;
    } else if (end_dist0 < -(length + radius)) {
        if (end_dist1 < -(length + radius)) {
            return SWEEP_MISS;
        }
        end_t = (-(length + radius) - end_dist0) / (end_dist1 - end_dist0);
        if (end_t < face_t) {
            RR_vec3Cross(normal, &up, normal);
            return end_t;
        }
        return SWEEP_MISS;
    }
    // Already touching: push out through the nearest side.
    if (0.0f < end_dist0) {
        if (face_dist0 < -thickness && -(face_dist0 + thickness) < end_dist0) {
            *depth = face_dist0 + radius + thickness;
            RR_vec3Scale(normal, normal, -1.0f);
        } else if (0.0f < face_dist0 && face_dist0 < end_dist0) {
            *depth = radius - face_dist0;
        } else {
            *depth = radius - end_dist0;
            RR_vec3Cross(&up, normal, normal);
        }
    } else if (end_dist0 < -length) {
        if (face_dist0 < -thickness && -(face_dist0 + thickness) < -(end_dist0 + length)) {
            *depth = face_dist0 + radius + thickness;
            RR_vec3Scale(normal, normal, -1.0f);
        } else if (0.0f < face_dist0 && face_dist0 < -(end_dist0 + length)) {
            *depth = radius - face_dist0;
        } else {
            *depth = end_dist0 + radius + length;
            RR_vec3Cross(normal, &up, normal);
        }
    } else if (face_dist0 < -thickness) {
        *depth = face_dist0 + radius + thickness;
        RR_vec3Scale(normal, normal, -1.0f);
    } else if (0.0f < face_dist0) {
        *depth = radius - face_dist0;
    } else {
        RR_vec3Zero(normal);
        *depth = 0.0f;
        return SWEEP_INSIDE_BOX;
    }
    return 0.0f;
}

// A body's spheres against an upright box: face v0 - v1, height, thickness. Applies an impulse for each sphere that
// touches it and returns the largest one.
f32 RR_bodyHitBox(Body *body, Vec3f *v0, Vec3f *v1, f32 height, f32 thickness) {
    BodySpheres *spheres = &body->params.spheres;
    s32 *count = &spheres->count;
    SphereSet *prev = &body->prev;
    SphereSet *cur = &body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f hit_center, center, sphere_normal, normal;
    f32 depth;
    f32 max_impulse = 0.0f;
    s32 i;
    f32 t, impulse;

    t = RR_sphereBoxSweepTime(&body->pos, &body->pos_next, body->params.max_radius, v0, v1, thickness, &normal, &depth);
    if (t < 0.0f || 1.0f < t) {
        return max_impulse;
    }
    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    }
    for (i = 0; i < *count; i++) {
        t = RR_sphereBoxSweepTime(
            &body->prev.p[i], &body->cur.p[i], spheres->r[i], v0, v1, thickness, &sphere_normal, &depth);
        if (0.0f <= t && t < 1.0f) {
            center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            center.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            if (v0->z - spheres->r[i] <= center.z && center.z <= v0->z + height + spheres->r[i]) {
                hit->t = t;
                RR_vec3Copy(&center, &hit_center);
                hit->i = i;
                RR_vec3Copy(&sphere_normal, &hit->normal);
                RR_vec3Copy(&sphere_normal, &normal);
                hit->pos.x = hit_center.x - sphere_normal.x * spheres->r[i];
                hit->pos.y = hit_center.y - sphere_normal.y * spheres->r[i];
                hit->pos.z = hit_center.z;
                if (t == 0.0f) {
                    hit->depth = depth;
                } else {
                    hit->depth = 0.0f;
                }
                RR_vec3Copy(&normal, &hit->normal);
                impulse = RR_bodyImpulse(body, hit, 1.02f);
                if (max_impulse < impulse) {
                    max_impulse = impulse;
                }
            }
        }
    }
    return max_impulse;
}

// The bike's version of RR_bodyHitBox. The wheels see the box 0.15 lower. A bike in the air or on its rear wheel
// (RR_bikeCanHopOver) that comes over the top is thrown up and back once (hop_step) instead of just bouncing off.
f32 RR_bikeHitWallBox(Bike *bike, Vec3f *v0, Vec3f *v1, f32 height, f32 thickness) {
    Body *body = &bike->body;
    s32 *count = &body->params.spheres.count;
    SphereSet *prev = &body->prev;
    SphereSet *cur = &body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f hit_center, center, sphere_normal, normal, impulse_vec, old_impulse;
    f32 depth;
    f32 max_impulse = 0.0f;
    s32 i;
    f32 t, impulse, full_height;

    t = RR_sphereBoxSweepTime(&body->pos, &body->pos_next, body->params.max_radius, v0, v1, thickness, &normal, &depth);
    if (t < 0.0f || 1.0f < t) {
        return max_impulse;
    }
    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    }
    full_height = height;
    for (i = 0; i < *count; i++) {
        if (i == BIKE_SPHERE_FRONT_WHEEL || i == BIKE_SPHERE_REAR_WHEEL) {
            height = full_height - 0.15f;
        } else {
            height = full_height;
        }
        t = RR_sphereBoxSweepTime(
            &body->prev.p[i], &body->cur.p[i], bodyRadii(body)[i], v0, v1, thickness, &sphere_normal, &depth);
        if (0.0f <= t && t < 1.0f) {
            center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            center.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            if (v0->z - bodyRadii(body)[i] <= center.z && center.z <= v0->z + height + bodyRadii(body)[i]) {
                hit->t = t;
                RR_vec3Copy(&center, &hit_center);
                hit->i = i;
                RR_vec3Copy(&sphere_normal, &hit->normal);
                RR_vec3Copy(&sphere_normal, &normal);
                hit->pos.x = hit_center.x - sphere_normal.x * bodyRadii(body)[i];
                hit->pos.y = hit_center.y - sphere_normal.y * bodyRadii(body)[i];
                hit->pos.z = hit_center.z;
                if (t == 0.0f) {
                    hit->depth = depth;
                } else {
                    hit->depth = 0.0f;
                }
                RR_vec3Copy(&normal, &hit->normal);
                // Over the top, or off the side.
                if ((RR_vec3Dot(&normal, &bike->forward_axis) <= s_hop_max_facing || v0->z + height < body->pos.z ||
                        bike->hop_step != 0) &&
                    v0->z + height < body->pos.z + s_hop_reach && RR_bikeCanHopOver(bike)) {
                    if (bike->hop_step != 0) {
                        continue;
                    }
                    impulse = -RR_vec3Dot(&bike->body.vel, &hit->normal);
                    if (impulse < 0.0f) {
                        impulse = 0.0f;
                    }
                    impulse = s_hop_min_speed + s_hop_speed_factor * impulse;
                    impulse *= body->params.mass;
                    normal.z = s_hop_up;
                    RR_vec3Normalize(&normal);
                    RR_vec3Scale(&normal, &impulse_vec, impulse);
                    impulse_vec.z -= body->params.mass * body->vel.z;
                    if (impulse_vec.z < 0.0f) {
                        impulse = 0.0f;
                    } else {
                        impulse = RR_vec3Length(&impulse_vec);
                    }
                    RR_vec3Scale(&normal, &impulse_vec, impulse);
                    RR_vec3AddMaxLength(&body->impulse, &impulse_vec, &body->impulse);
                    bike->hop_step = 1;
                } else if (i == BIKE_SPHERE_BODY) {
                    if (RR_instNearView(bike->inst)) {
                        RR_scrapeSparksAdd(&hit->pos, &body->vel, &hit->normal, bike->racer->is_cpu);
                    }
                    RR_vec3Copy(&body->impulse, &old_impulse);
                    impulse = RR_bodyImpulse(body, hit, 1.02f);
                    RR_vec3Sub(&body->impulse, &old_impulse, &impulse_vec);
                    RR_vec3Add(&bike->hit_impulse, &impulse_vec, &bike->hit_impulse);
                } else {
                    impulse = RR_bodyImpulse(body, hit, 1.02f);
                }
                if (max_impulse < impulse) {
                    max_impulse = impulse;
                }
            }
        }
    }
    return max_impulse;
}

// RR_bikeHitWallBox with one height for all spheres. A sphere already inside the box counts as a touch at t = 0 here,
// and the top's height is noted for it (on_top, front_wheel_top - rear_top).
f32 RR_bikeHitBox(Bike *bike, Vec3f *v0, Vec3f *v1, f32 height, f32 thickness) {
    Body *body = &bike->body;
    BodySpheres *spheres = &body->params.spheres;
    s32 *count = &spheres->count;
    SphereSet *prev = &body->prev;
    SphereSet *cur = &body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f hit_center, center, sphere_normal, normal, impulse_vec, old_impulse;
    f32 depth;
    f32 max_impulse = 0.0f;
    s32 i;
    f32 t, impulse;

    t = RR_sphereBoxSweepTime(&body->pos, &body->pos_next, body->params.max_radius, v0, v1, thickness, &normal, &depth);
    if ((t < 0.0f || 1.0f < t) && t != SWEEP_INSIDE_BOX) {
        return max_impulse;
    }
    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    }
    for (i = 0; i < *count; i++) {
        t = RR_sphereBoxSweepTime(&prev->p[i], &cur->p[i], spheres->r[i], v0, v1, thickness, &sphere_normal, &depth);
        if (t == SWEEP_INSIDE_BOX) {
            t = 0.0f;
            if (i == BIKE_SPHERE_BODY) {
                bike->on_top[BIKE_POINT_BODY] = 1;
                bike->body_top = v0->z + height;
            } else if (i == BIKE_SPHERE_FRONT_WHEEL) {
                bike->on_top[BIKE_POINT_FRONT_WHEEL] = 1;
                bike->on_top[BIKE_POINT_FRONT_END] = 1;
                bike->front_wheel_top = v0->z + height;
                bike->front_top = v0->z + height;
            } else if (i == BIKE_SPHERE_REAR_WHEEL) {
                bike->on_top[BIKE_POINT_REAR_WHEEL] = 1;
                bike->on_top[BIKE_POINT_REAR_END] = 1;
                bike->rear_wheel_top = v0->z + height;
                bike->rear_top = v0->z + height;
            }
        }
        if (0.0f <= t && t < 1.0f) {
            center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            center.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            if (v0->z - spheres->r[i] <= center.z && center.z <= v0->z + height + spheres->r[i]) {
                hit->t = t;
                RR_vec3Copy(&center, &hit_center);
                hit->i = i;
                RR_vec3Copy(&sphere_normal, &hit->normal);
                RR_vec3Copy(&sphere_normal, &normal);
                hit->pos.x = hit_center.x - sphere_normal.x * spheres->r[i];
                hit->pos.y = hit_center.y - sphere_normal.y * spheres->r[i];
                hit->pos.z = hit_center.z;
                if (t == 0.0f) {
                    hit->depth = depth;
                } else {
                    hit->depth = 0.0f;
                }
                RR_vec3Copy(&normal, &hit->normal);
                // Over the top, or off the side.
                if ((RR_vec3Dot(&normal, &bike->forward_axis) <= s_hop_max_facing || v0->z + height < body->pos.z ||
                        bike->hop_step != 0) &&
                    v0->z + height < body->pos.z + s_hop_reach && RR_bikeCanHopOver(bike)) {
                    if (bike->hop_step != 0) {
                        continue;
                    }
                    impulse = -RR_vec3Dot(&bike->body.vel, &hit->normal);
                    if (impulse < 0.0f) {
                        impulse = 0.0f;
                    }
                    impulse = s_hop_min_speed + s_hop_speed_factor * impulse;
                    impulse *= body->params.mass;
                    normal.z = s_hop_up;
                    RR_vec3Normalize(&normal);
                    RR_vec3Scale(&normal, &impulse_vec, impulse);
                    impulse_vec.z -= body->params.mass * body->vel.z;
                    if (impulse_vec.z < 0.0f) {
                        impulse = 0.0f;
                    } else {
                        impulse = RR_vec3Length(&impulse_vec);
                    }
                    RR_vec3Scale(&normal, &impulse_vec, impulse);
                    RR_vec3AddMaxLength(&body->impulse, &impulse_vec, &body->impulse);
                    bike->hop_step = 1;
                } else if (i == BIKE_SPHERE_BODY) {
                    if (RR_instNearView(bike->inst)) {
                        RR_scrapeSparksAdd(&hit->pos, &body->vel, &hit->normal, bike->racer->is_cpu);
                    }
                    RR_vec3Copy(&body->impulse, &old_impulse);
                    impulse = RR_bodyImpulse(body, hit, 1.02f);
                    RR_vec3Sub(&body->impulse, &old_impulse, &impulse_vec);
                    RR_vec3Add(&bike->hit_impulse, &impulse_vec, &bike->hit_impulse);
                } else {
                    impulse = RR_bodyImpulse(body, hit, 1.02f);
                }
                if (max_impulse < impulse) {
                    max_impulse = impulse;
                }
            }
        }
    }
    return max_impulse;
}

// RR_bodyHitBox against a box on a moving vehicle: the body is put into the vehicle's frame of reference (step and
// velocity taken off) for the test and put back afterwards. Unlike there, the impulse is along the normal of the whole
// body's sweep, not of the sphere's own.
f32 RR_bodyHitVehicle(Body *body, Traffic *traffic, Vec3f *v0, Vec3f *v1, f32 height, f32 thickness) {
    BodySpheres *spheres = &body->params.spheres;
    s32 *count = &spheres->count;
    SphereSet *prev = &body->prev;
    SphereSet *cur = &body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f hit_center, center, sphere_normal, normal;
    f32 depth;
    f32 max_impulse = 0.0f;
    s32 i;
    f32 t, impulse;

    // Into the vehicle's frame of reference.
    RR_vec3Sub(&body->step, &traffic->body.step, &body->step);
    RR_vec3Sub(&body->pos_next, &traffic->body.step, &body->pos_next);
    RR_vec3Sub(&body->vel, &traffic->body.vel, &body->vel);
    RR_vec3Sub(&body->vel_next, &traffic->body.vel, &body->vel_next);
    t = RR_sphereBoxSweepTime(&body->pos, &body->pos_next, body->params.max_radius, v0, v1, thickness, &normal, &depth);
    if (t < 0.0f || 1.0f < t) {
        RR_vec3Add(&body->step, &traffic->body.step, &body->step);
        RR_vec3Add(&body->pos_next, &traffic->body.step, &body->pos_next);
        RR_vec3Add(&body->vel, &traffic->body.vel, &body->vel);
        RR_vec3Add(&body->vel_next, &traffic->body.vel, &body->vel_next);
        return max_impulse;
    }
    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    } else {
        for (i = 0; i < body->params.spheres.count; i++) {
            RR_vec3Sub(&body->cur.p[i], &traffic->body.step, &body->cur.p[i]);
        }
    }
    for (i = 0; i < *count; i++) {
        t = RR_sphereBoxSweepTime(&prev->p[i], &cur->p[i], spheres->r[i], v0, v1, thickness, &sphere_normal, &depth);
        if (0.0f <= t && t < 1.0f) {
            center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            center.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            if (v0->z - spheres->r[i] <= center.z && center.z <= v0->z + height + spheres->r[i]) {
                hit->t = t;
                RR_vec3Copy(&center, &hit_center);
                hit->i = i;
                RR_vec3Copy(&sphere_normal, &hit->normal);
                hit->pos.x = hit_center.x - sphere_normal.x * spheres->r[i];
                hit->pos.y = hit_center.y - sphere_normal.y * spheres->r[i];
                hit->pos.z = hit_center.z;
                if (t == 0.0f) {
                    hit->depth = depth;
                } else {
                    hit->depth = 0.0f;
                }
                RR_vec3Copy(&normal, &hit->normal);
                impulse = RR_bodyImpulse(body, hit, 1.02f);
                if (max_impulse < impulse) {
                    max_impulse = impulse;
                }
            }
        }
    }
    // And back.
    RR_vec3Add(&body->step, &traffic->body.step, &body->step);
    RR_vec3Add(&body->pos_next, &traffic->body.step, &body->pos_next);
    RR_vec3Add(&body->vel, &traffic->body.vel, &body->vel);
    RR_vec3Add(&body->vel_next, &traffic->body.vel, &body->vel_next);
    for (i = 0; i < body->params.spheres.count; i++) {
        RR_vec3Add(&body->cur.p[i], &traffic->body.step, &body->cur.p[i]);
    }
    return max_impulse;
}

// The bike's version of RR_bodyHitVehicle (and RR_bikeHitBox against a moving vehicle). Spheres
// already inside the box note the vehicle (vehicle_under). A bike that comes over the vehicle
// (in the air, on its rear wheel or already inside) is thrown along the normal, and
// RACER_EVENT_RODE_OVER_VEHICLE is counted.
f32 RR_bikeHitVehicle(Bike *bike, Traffic *traffic, Vec3f *v0, Vec3f *v1, f32 height, f32 thickness) {
    Body *body = &bike->body;
    BodySpheres *spheres = &body->params.spheres;
    s32 *count = &spheres->count;
    SphereSet *prev = &body->prev;
    SphereSet *cur = &body->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f hit_center, center, sphere_normal, normal, impulse_vec, added_impulse, old_impulse;
    f32 depth;
    f32 max_impulse = 0.0f;
    s32 i, inside;
    f32 t, impulse;

    // Into the vehicle's frame of reference.
    RR_vec3Sub(&body->step, &traffic->body.step, &body->step);
    RR_vec3Sub(&body->pos_next, &traffic->body.step, &body->pos_next);
    RR_vec3Sub(&body->vel, &traffic->body.vel, &body->vel);
    RR_vec3Sub(&body->vel_next, &traffic->body.vel, &body->vel_next);
    t = RR_sphereBoxSweepTime(&body->pos, &body->pos_next, body->params.max_radius, v0, v1, thickness, &normal, &depth);
    if ((t < 0.0f || 1.0f < t) && t != SWEEP_INSIDE_BOX) {
        RR_vec3Add(&body->step, &traffic->body.step, &body->step);
        RR_vec3Add(&body->pos_next, &traffic->body.step, &body->pos_next);
        RR_vec3Add(&body->vel, &traffic->body.vel, &body->vel);
        RR_vec3Add(&body->vel_next, &traffic->body.vel, &body->vel_next);
        return max_impulse;
    }
    if (body->spheres_ready == 0) {
        RR_bodySpheresUpdate(body);
    } else {
        for (i = 0; i < body->params.spheres.count; i++) {
            RR_vec3Sub(&body->cur.p[i], &traffic->body.step, &body->cur.p[i]);
        }
    }
    for (i = 0; i < *count; i++) {
        t = RR_sphereBoxSweepTime(&prev->p[i], &cur->p[i], spheres->r[i], v0, v1, thickness, &sphere_normal, &depth);
        inside = 0;
        if (t == SWEEP_INSIDE_BOX) {
            t = 0.0f;
            inside = 1;
            if (i == BIKE_SPHERE_BODY) {
                bike->vehicle_under[BIKE_POINT_BODY] = traffic;
            } else if (i == BIKE_SPHERE_FRONT_WHEEL) {
                bike->vehicle_under[BIKE_POINT_FRONT_WHEEL] = traffic;
                bike->vehicle_under[BIKE_POINT_FRONT_END] = traffic;
            } else if (i == BIKE_SPHERE_REAR_WHEEL) {
                bike->vehicle_under[BIKE_POINT_REAR_WHEEL] = traffic;
                bike->vehicle_under[BIKE_POINT_REAR_END] = traffic;
            }
        }
        if (0.0f <= t && t < 1.0f) {
            center.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            center.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            center.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            if (v0->z - spheres->r[i] <= center.z && center.z <= v0->z + height + spheres->r[i]) {
                hit->t = t;
                RR_vec3Copy(&center, &hit_center);
                hit->i = i;
                RR_vec3Copy(&sphere_normal, &hit->normal);
                RR_vec3Copy(&sphere_normal, &normal);
                hit->pos.x = hit_center.x - sphere_normal.x * spheres->r[i];
                hit->pos.y = hit_center.y - sphere_normal.y * spheres->r[i];
                hit->pos.z = hit_center.z;
                if (t == 0.0f) {
                    hit->depth = depth;
                } else {
                    hit->depth = 0.0f;
                }
                RR_vec3Copy(&normal, &hit->normal);
                // Over the top, or off the side.
                if ((RR_vec3Dot(&normal, &bike->body.axis_x) <= 0.0f || bike->hop_step != 0) &&
                    (traffic->height < s_hop_vehicle_max_height ||
                        traffic->body.pos.z + traffic->height < body->pos.z + s_hop_vehicle_reach) &&
                    (RR_bikeCanHopOver(bike) || inside)) {
                    if (bike->hop_step != 0) {
                        continue;
                    }
                    impulse = -RR_vec3Dot(&bike->body.vel, &hit->normal);
                    if (impulse < 0.0f) {
                        impulse = 0.0f;
                    }
                    impulse = s_hop_vehicle_min_speed + s_hop_vehicle_speed_factor * impulse;
                    impulse *= body->params.mass;
                    normal.z = s_hop_up;
                    RR_vec3Normalize(&normal);
                    RR_vec3Scale(&normal, &impulse_vec, impulse);       // twice in the ROM too
                    RR_vec3Scale(&normal, &impulse_vec, impulse);
                    RR_vec3AddMaxLength(&body->impulse, &impulse_vec, &body->impulse);
                    bike->hop_step = 1;
                    RR_racerEventAdd(
                        &bike->racer->events, RACER_EVENT_RODE_OVER_VEHICLE, bike->racer->name, traffic->kind);
                } else if (i == BIKE_SPHERE_BODY) {
                    if (RR_instNearView(bike->inst)) {
                        RR_scrapeSparksAdd(&hit->pos, &body->vel, &hit->normal, bike->racer->is_cpu);
                    }
                    RR_vec3Copy(&body->impulse, &old_impulse);
                    impulse = RR_bodyImpulse(body, hit, 1.02f);
                    RR_vec3Sub(&body->impulse, &old_impulse, &added_impulse);
                    RR_vec3Add(&bike->hit_impulse, &added_impulse, &bike->hit_impulse);
                } else {
                    impulse = RR_bodyImpulse(body, hit, 1.02f);
                }
                if (max_impulse < impulse) {
                    max_impulse = impulse;
                }
            }
        }
    }
    // And back.
    RR_vec3Add(&body->step, &traffic->body.step, &body->step);
    RR_vec3Add(&body->pos_next, &traffic->body.step, &body->pos_next);
    RR_vec3Add(&body->vel, &traffic->body.vel, &body->vel);
    RR_vec3Add(&body->vel_next, &traffic->body.vel, &body->vel_next);
    for (i = 0; i < body->params.spheres.count; i++) {
        RR_vec3Add(&body->cur.p[i], &traffic->body.step, &body->cur.p[i]);
    }
    return max_impulse;
}

// The bike against a body that may lie under it: a fallen rider, bike or prop. It hops over a lower one.
f32 RR_bikeHitBody(Bike *bike, Body *other) {
    Body *bike_body = &bike->body;
    s32 *count_a = &bike_body->params.spheres.count;
    s32 *count_b = &other->params.spheres.count;
    SphereSet *prev_a = &bike_body->prev;
    SphereSet *prev_b = &other->prev;
    SphereSet *cur_a = &bike_body->cur;
    SphereSet *cur_b = &other->cur;
    Hit hit_data;
    Hit *hit = &hit_data;
    Vec3f center_a, center_b, impulse_vec;
    f32 max_impulse = 0.0f;
    s32 i, j;
    f32 t, dist, impulse;

    if (bike_body->spheres_ready == 0) {
        RR_bodySpheresUpdate(bike_body);
    }
    if (other->spheres_ready == 0) {
        RR_bodySpheresUpdate(other);
    }
    for (i = 0; i < *count_a; i++) {
        for (j = 0; j < *count_b; j++) {
            if (bike->hop_step != 0) {
                continue;
            }
            // Squared here, the root is only taken if they overlap.
            dist = RR_vec3DistanceSq(&prev_a->p[i], &prev_b->p[j]);
            if (dist < (bike_body->params.spheres.r[i] + other->params.spheres.r[j]) *
                    (bike_body->params.spheres.r[i] + other->params.spheres.r[j])) {
                t = 0.0f;
            } else {
                t = RR_sphereSweepTime(&prev_a->p[i], &cur_a->p[i], bodyRadii(bike_body)[i], &prev_b->p[j],
                    &cur_b->p[j], bodyRadii(other)[j]);
            }
            if (0.0f <= t && t < 1.0f) {
                hit->i = i;
                hit->j = j;
                hit->t = t;
                RR_vec3Lerp(&prev_a->p[i], &cur_a->p[i], &center_a, t);
                RR_vec3Lerp(&prev_b->p[j], &cur_b->p[j], &center_b, t);
                RR_vec3Lerp(&center_a, &center_b, &hit->pos,
                    bike_body->params.spheres.r[i] / (bike_body->params.spheres.r[i] + other->params.spheres.r[j]));
                RR_vec3Sub(&center_a, &center_b, &hit->normal);
                RR_vec3Normalize(&hit->normal);
                if (hit->t == 0.0f) {
                    dist = sqrtf(dist);
                    hit->depth = bodyRadii(bike_body)[i] + bodyRadii(other)[j] - dist;
                } else {
                    hit->depth = 0.0f;
                }
                if (bike_body->pos.z > other->pos.z && RR_bikeCanHopOver(bike)) {
                    impulse =
                        RR_vec3Dot(&other->vel_next, &hit->normal) - RR_vec3Dot(&bike_body->vel_next, &hit->normal);
                    if (impulse < 0.0f) {
                        impulse = 0.0f;
                    }
                    impulse += 0.125f;
                    impulse *= 2.0f * s_hop_speed_factor;
                    impulse *= bike_body->params.mass;
                    hit->normal.z = s_hop_up;
                    RR_vec3Normalize(&hit->normal);
                    RR_vec3Scale(&hit->normal, &impulse_vec, impulse);
                    RR_vec3AddMaxLength(&bike_body->impulse, &impulse_vec, &bike_body->impulse);
                    RR_vec3Scale(&hit->normal, &impulse_vec, -impulse);
                    RR_vec3AddMaxLength(&other->impulse, &impulse_vec, &other->impulse);
                    bike->hop_step = 1;
                } else {
                    impulse = RR_bodyPairImpulse(bike_body, other, hit);
                }
                if (max_impulse < impulse) {
                    max_impulse = impulse;
                }
            }
        }
    }
    return max_impulse;
}

// Works out where a body's spheres are now (prev) and after this step (cur).
void RR_bodySpheresUpdate(Body *body) {
    s32 i;
    s32 *count = &body->params.spheres.count;

    for (i = 0; i < *count; i++) {
        RR_vec3Transform(&body->params.spheres.p[i], &body->axis_x, &body->axis_y, &body->axis_z, &body->prev.p[i]);
        RR_vec3Transform(
            &body->params.spheres.p[i], &body->axis_x_next, &body->axis_y_next, &body->axis_z_next, &body->cur.p[i]);
        RR_vec3Add(&body->pos, &body->prev.p[i], &body->prev.p[i]);
        RR_vec3Add(&body->pos_next, &body->cur.p[i], &body->cur.p[i]);
    }
    body->spheres_ready = 1;
}
