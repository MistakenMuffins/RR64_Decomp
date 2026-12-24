// Rigid body integration (0x80034310 - 0x80034F5C): clearing the force and torque accumulators,
// the linear and angular steps (and their "predict" versions, which write the *_next fields
// without touching the current state) and a vector helper.
#include "common.h"
#include "core/quat.h"
#include "core/vec.h"
#include "gfx/video.h"
#include "physics/body.h"

PhysTune g_physics = {
    20.0f, 14.0f,   // gravity, air_gravity
    3.25f, 0.225f,  // drag, drag_sq
    // grip_friction and slide_friction, by FRICTION_KIND_. 2 - 6 are tires, better ones at higher levels (s_tire_kind
    // in bike.c).
    {0.8f, 1.0f, 1.05f, 1.1f, 1.2f, 1.275f, 1.35f, 0.65f},
    {0.5f, 0.6f, 0.7f, 0.76f, 0.82f, 0.88f, 0.94f, 0.5f},
};

// friction {gripping, sliding, rolling drag}, height, bounce
SurfaceInfo g_surface_props[15] = {
    {{ 1.0f,  1.0f,  0.0f},   0.0f,  1.0f}, // no triangle
    {{ 1.0f,  1.0f,  0.0f},   0.0f,  1.0f}, // SURFACE_BUILDING
    {{ 1.0f,  1.0f,  0.0f},   0.0f,  1.0f}, // SURFACE_FENCE_BRICK
    {{ 1.0f,  1.0f,  0.0f},   0.0f,  1.0f}, // SURFACE_FENCE_METAL
    {{ 1.0f,  1.0f,  0.0f},   0.0f,  1.0f}, // SURFACE_FENCE_WOOD
    {{ 1.0f,  1.0f,  0.0f},   0.0f,  1.0f}, // SURFACE_ROAD
    {{0.98f, 0.94f, 0.04f},   0.0f, 0.95f}, // SURFACE_SHOULDER_DIRT
    {{0.98f, 0.94f, 0.04f},   0.0f,  0.9f}, // SURFACE_SHOULDER_GRASS
    {{ 1.0f,  1.0f, 0.04f},   0.0f,  1.0f}, // SURFACE_SHOULDER_ROCK
    {{0.67f, 0.62f, 0.15f},   0.0f, 0.85f}, // SURFACE_DIRT
    {{0.67f, 0.62f, 0.15f},   0.0f,  0.8f}, // SURFACE_GRASS
    {{0.98f, 0.96f, 0.15f},   0.0f,  1.0f}, // SURFACE_ROCK
    {{ 1.0f,  1.0f, 0.15f},   0.0f,  1.0f}, // SURFACE_TREES
    {{1.25f, 1.25f,  0.3f}, -0.25f, 0.75f}, // SURFACE_WATER
    {{0.82f, 0.78f, 0.04f},   0.0f, 0.85f}, // SURFACE_DIRT_ROAD
};

// By PICKUP_, in the order of the constants.
u16 g_item_sprites[PICKUP_CHAIN + 1] = {
    0xFFFF, // none
    UI_SPRITE_DOUBLE_DAMAGE,
    UI_SPRITE_QUAD_DAMAGE,
    UI_SPRITE_REPAIR,
    UI_SPRITE_PICKUP_SPIKED_CLUB,
    UI_SPRITE_PICKUP_LEAD_PIPE,
    UI_SPRITE_PICKUP_BASEBALL_BAT,
    UI_SPRITE_PICKUP_BATON,
    UI_SPRITE_PICKUP_HAMMER,
    UI_SPRITE_PICKUP_POOL_CUE,
    UI_SPRITE_PICKUP_PIPE_WRENCH,
    UI_SPRITE_PICKUP_BANANA,
    UI_SPRITE_PICKUP_CATTLE_PROD,
    UI_SPRITE_PICKUP_TAZER,
    UI_SPRITE_PICKUP_MACE_SPRAY,
    UI_SPRITE_PICKUP_NUNCHAKU,
    UI_SPRITE_PICKUP_CHAIN,
};

// Sets a body's force and torque to 0, for the next step to add up anew. Forces and torques act for a whole step,
// impulses all at once.
void RR_bodyClearForces(Body *body) {
    RR_vec3Zero(&body->force);
    RR_vec3Zero(&body->torque);
}

// Sets a body's impulse and ang_impulse to 0, once they have been used or passed on.
void RR_bodyClearImpulses(Body *body) {
    RR_vec3Zero(&body->impulse);
    RR_vec3Zero(&body->ang_impulse);
}

// Limits of a body.
#define BODY_MAX_SPEED 350.0f
#define BODY_MAX_XY 8700.0f
#define BODY_MAX_Z 4350.0f
#define BODY_MAX_SPIN 12.0f         // faster than this it is slowed down
#define BODY_REST_SPEED 0.375f      // slower than both, it is stopped dead
#define BODY_REST_SPIN 0.75f

// Works out where a body will be after this step, without moving it, so that collisions can be looked for in between.
// pos_next = pos + vel * dt + accel * dt^2 / 2 and vel_next = vel + accel * dt, with the acceleration of the last step
// (no forces or impulses of this one). The speed is limited to BODY_MAX_SPEED and the place to BODY_MAX_XY and
// BODY_MAX_Z. Returns 0 if one of them had to be limited, else 1.
s32 RR_bodyPredictLinear(Body *body) {
    s32 ok;

    ok = 1;
    body->pos_next.x = body->pos.x + body->vel.x * g_frame_dt + body->accel.x * 0.5f * g_frame_dt_sq;
    body->pos_next.y = body->pos.y + body->vel.y * g_frame_dt + body->accel.y * 0.5f * g_frame_dt_sq;
    body->pos_next.z = body->pos.z + body->vel.z * g_frame_dt + body->accel.z * 0.5f * g_frame_dt_sq;
    body->vel_next.x = body->vel.x + body->accel.x * g_frame_dt;
    body->vel_next.y = body->vel.y + body->accel.y * g_frame_dt;
    body->vel_next.z = body->vel.z + body->accel.z * g_frame_dt;
    body->speed_next = RR_vec3Length(&body->vel_next);
    if (body->speed_next > BODY_MAX_SPEED) {
        RR_vec3Scale(&body->vel_next, &body->vel_next, BODY_MAX_SPEED / body->speed_next);
        ok = 0;
        body->speed_next = BODY_MAX_SPEED;
    }
    if (body->pos_next.x > BODY_MAX_XY) {
        body->pos_next.x = BODY_MAX_XY;
        ok = 0;
    }
    if (body->pos_next.y > BODY_MAX_XY) {
        body->pos_next.y = BODY_MAX_XY;
        ok = 0;
    }
    if (body->pos_next.z > BODY_MAX_Z) {
        body->pos_next.z = BODY_MAX_Z;
        ok = 0;
    }
    if (body->pos_next.x < -BODY_MAX_XY) {
        body->pos_next.x = -BODY_MAX_XY;
        ok = 0;
    }
    if (body->pos_next.y < -BODY_MAX_XY) {
        body->pos_next.y = -BODY_MAX_XY;
        ok = 0;
    }
    if (body->pos_next.z < -BODY_MAX_Z) {
        body->pos_next.z = -BODY_MAX_Z;
        ok = 0;
    }
    return ok;
}

// Moves a body by one step (pos, vel) under the force and the impulse it collected.
// The force divided by the mass is an acceleration for the whole step, and is kept in accel; the impulse divided by the
// mass changes the speed at once (impulse is overwritten with it, as an acceleration over one step). A body at rest
// feels its impulse only, and wakes up when that makes it faster than BODY_REST_SPEED. Speed and place are limited as
// in RR_bodyPredictLinear; returns 0 if they had to be, else 1. The caller clears force and impulse.
s32 RR_bodyIntegrateLinear(Body *body) {
    Vec3f accel;
    f32 inv_mass;
    s32 ok;

    inv_mass = 1.0f / body->params.mass;
    RR_vec3Scale(&body->impulse, &body->impulse, inv_mass * g_frame_rate);
    RR_vec3Scale(&body->force, &accel, inv_mass);
    ok = 1;
    if (body->flags & BODY_FLAG_AT_REST) {
        body->pos.x += body->impulse.x * 0.5f * g_frame_dt_sq;
        body->pos.y += body->impulse.y * 0.5f * g_frame_dt_sq;
        body->pos.z += body->impulse.z * 0.5f * g_frame_dt_sq;
        RR_vec3Scale(&body->impulse, &body->vel, g_frame_dt);
    } else {
        body->pos.x = body->pos.x + body->vel.x * g_frame_dt + (accel.x * 0.5f + body->impulse.x) * g_frame_dt_sq;
        body->pos.y = body->pos.y + body->vel.y * g_frame_dt + (accel.y * 0.5f + body->impulse.y) * g_frame_dt_sq;
        body->pos.z = body->pos.z + body->vel.z * g_frame_dt + (accel.z * 0.5f + body->impulse.z) * g_frame_dt_sq;
        body->vel.x += (accel.x + body->impulse.x) * g_frame_dt;
        body->vel.y += (accel.y + body->impulse.y) * g_frame_dt;
        body->vel.z += (accel.z + body->impulse.z) * g_frame_dt;
    }
    body->speed = RR_vec3Length(&body->vel);
    if (body->speed > BODY_REST_SPEED) {
        body->flags &= ~BODY_FLAG_AT_REST;
    }
    if (body->speed > BODY_MAX_SPEED) {
        RR_vec3Scale(&body->vel, &body->vel, BODY_MAX_SPEED / body->speed);
        ok = 0;
        body->speed = BODY_MAX_SPEED;
    }
    if (body->pos.x > BODY_MAX_XY) {
        body->pos.x = BODY_MAX_XY;
        ok = 0;
    }
    if (body->pos.y > BODY_MAX_XY) {
        body->pos.y = BODY_MAX_XY;
        ok = 0;
    }
    if (body->pos.z > BODY_MAX_Z) {
        body->pos.z = BODY_MAX_Z;
        ok = 0;
    }
    if (body->pos.x < -BODY_MAX_XY) {
        body->pos.x = -BODY_MAX_XY;
        ok = 0;
    }
    if (body->pos.y < -BODY_MAX_XY) {
        body->pos.y = -BODY_MAX_XY;
        ok = 0;
    }
    if (body->pos.z < -BODY_MAX_Z) {
        body->pos.z = -BODY_MAX_Z;
        ok = 0;
    }
    RR_vec3Copy(&accel, &body->accel);
    return ok;
}

// Turns a body by one step under the torque and the angular impulse it collected, and puts it to rest when it has
// almost stopped.
// Both are added to the angular momentum (at rest the impulse only). The momentum, seen in the body's own axes, times
// inv_inertia is the angular velocity (radians a second). One that is over BODY_MAX_SPIN is cut by a tenth. Slow in
// both speed and spin: both are set to 0 and BODY_FLAG_AT_REST is set, unless BODY_FLAG_NO_REST forbids it. Then
// the spin turns the quaternion (quat += spin * quat * dt / 2, made length 1 again), and the axes and Euler angles
// follow from it.
void RR_bodyIntegrateAngular(Body *body) {
    Vec3f prev_ang_vel;
    Vec4f spin;
    Vec4f dq;
    Vec3f local_ang_mom;
    Vec3f local_ang_vel;
    Vec3f ang_mom_step;
    f32 spin_speed;
    f32 half_dt;

    if (body->flags & BODY_FLAG_AT_REST) {
        RR_vec3Copy(&body->ang_impulse, &ang_mom_step);
    } else {
        ang_mom_step.x = g_frame_dt * (body->torque.x + body->ang_impulse.x * g_frame_rate);
        ang_mom_step.y = g_frame_dt * (body->torque.y + body->ang_impulse.y * g_frame_rate);
        ang_mom_step.z = g_frame_dt * (body->torque.z + body->ang_impulse.z * g_frame_rate);
    }
    RR_vec3Add(&body->ang_mom, &ang_mom_step, &body->ang_mom);
    // UNUSED: prev_ang_vel is set here, never read.
    RR_vec3Copy(&body->ang_vel, &prev_ang_vel);
    local_ang_mom.x = RR_vec3Dot(&body->ang_mom, &body->axis_x);
    local_ang_mom.y = RR_vec3Dot(&body->ang_mom, &body->axis_y);
    local_ang_mom.z = RR_vec3Dot(&body->ang_mom, &body->axis_z);
    local_ang_vel.x = local_ang_mom.x * body->params.inv_inertia.x;
    local_ang_vel.y = local_ang_mom.y * body->params.inv_inertia.y;
    local_ang_vel.z = local_ang_mom.z * body->params.inv_inertia.z;
    body->ang_vel.x =
        local_ang_vel.x * body->axis_x.x + local_ang_vel.y * body->axis_y.x + local_ang_vel.z * body->axis_z.x;
    body->ang_vel.y =
        local_ang_vel.x * body->axis_x.y + local_ang_vel.y * body->axis_y.y + local_ang_vel.z * body->axis_z.y;
    body->ang_vel.z =
        local_ang_vel.x * body->axis_x.z + local_ang_vel.y * body->axis_y.z + local_ang_vel.z * body->axis_z.z;
    spin_speed = RR_vec3Length(&body->ang_vel);
    if (spin_speed > BODY_MAX_SPIN) {
        RR_vec3Scale(&body->ang_vel, &body->ang_vel, 0.9f);
        RR_vec3Scale(&body->ang_mom, &body->ang_mom, 0.9f);
    }
    if (body->speed < BODY_REST_SPEED && spin_speed < BODY_REST_SPIN && !(body->flags & BODY_FLAG_NO_REST)) {
        RR_vec3Zero(&body->vel);
        body->speed = 0.0f;
        RR_vec3Zero(&body->ang_vel);
        RR_vec3Zero(&body->ang_mom);
        body->flags |= BODY_FLAG_AT_REST;
    } else if (spin_speed > BODY_REST_SPIN) {
        body->flags &= ~BODY_FLAG_AT_REST;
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

// Works out how a body will be turned after this step (ang_vel_next, quat_next, axis_x_next ..., euler_next) without
// turning it.
// As RR_bodyIntegrateAngular, but with the torque only, no limit and no rest, and it turns by the mean of the old and
// the new angular velocity.
void RR_bodyPredictAngular(Body *body) {
    Vec4f spin;
    Vec4f dq;
    Vec3f local_ang_mom;
    Vec3f local_ang_vel;
    Vec3f ang_mom_step;
    f32 quarter_dt;

    RR_vec3Scale(&body->torque, &ang_mom_step, g_frame_dt);
    local_ang_mom.x = RR_vec3Dot(&body->ang_mom, &body->axis_x);
    local_ang_mom.y = RR_vec3Dot(&body->ang_mom, &body->axis_y);
    local_ang_mom.z = RR_vec3Dot(&body->ang_mom, &body->axis_z);
    local_ang_mom.x += RR_vec3Dot(&ang_mom_step, &body->axis_x);
    local_ang_mom.y += RR_vec3Dot(&ang_mom_step, &body->axis_y);
    local_ang_mom.z += RR_vec3Dot(&ang_mom_step, &body->axis_z);
    local_ang_vel.x = local_ang_mom.x * body->params.inv_inertia.x;
    local_ang_vel.y = local_ang_mom.y * body->params.inv_inertia.y;
    local_ang_vel.z = local_ang_mom.z * body->params.inv_inertia.z;
    body->ang_vel_next.x =
        local_ang_vel.x * body->axis_x.x + local_ang_vel.y * body->axis_y.x + local_ang_vel.z * body->axis_z.x;
    body->ang_vel_next.y =
        local_ang_vel.x * body->axis_x.y + local_ang_vel.y * body->axis_y.y + local_ang_vel.z * body->axis_z.y;
    body->ang_vel_next.z =
        local_ang_vel.x * body->axis_x.z + local_ang_vel.y * body->axis_y.z + local_ang_vel.z * body->axis_z.z;
    quarter_dt = g_frame_dt * 0.5f * 0.5f;
    spin.x = quarter_dt * (body->ang_vel.x + body->ang_vel_next.x);
    spin.y = quarter_dt * (body->ang_vel.y + body->ang_vel_next.y);
    spin.z = quarter_dt * (body->ang_vel.z + body->ang_vel_next.z);
    spin.w = 0.0f;
    RR_quatMul(&spin, &body->quat, &dq);
    RR_quatAdd(&dq, &body->quat, &body->quat_next);
    RR_quatNormalize(&body->quat_next, &body->quat_next);
    RR_quatToAxes(&body->quat_next, &body->axis_x_next, &body->axis_y_next, &body->axis_z_next);
    RR_axesToEuler(&body->axis_x_next, &body->axis_y_next, &body->axis_z_next, &body->euler_next);
}

// Notes how far the body will move in this step (step = pos_next - pos). Its spheres' places are out of date after
// that: spheres_ready = 0 makes the next collision test work them out again.
void RR_bodyStepDelta(Body *body) {
    RR_vec3Sub(&body->pos_next, &body->pos, &body->step);
    body->spheres_ready = 0;
}

// out = a + b, with the direction of the sum but only the length of the longer one. Used to add up impulses, so that
// several touches of the same thing in one step don't push it several times as hard.
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out) {
    f32 len_a = RR_vec3Length(a);
    f32 len_b = RR_vec3Length(b);

    RR_vec3Add(a, b, out);
    RR_vec3Normalize(out);
    if (len_b < len_a) {
        RR_vec3Scale(out, out, len_a);
    } else {
        RR_vec3Scale(out, out, len_b);
    }
}
