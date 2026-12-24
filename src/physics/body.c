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
    // grip_friction and slide_friction. Of the kinds, 1 is riders and props, 2 - 6 are tires (better ones at higher
    // levels, s_tire_kind in bike.c), 7 is bikes, vehicles and weapons.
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

void RR_bodyClearForces(Body *b) {
    RR_vec3Zero(&b->force);
    RR_vec3Zero(&b->torque);
}

void RR_bodyClearImpulses(Body *b) {
    RR_vec3Zero(&b->impulse);
    RR_vec3Zero(&b->ang_impulse);
}

#define BODY_MAX_SPEED 350.0f

// One linear step into pos_next/vel_next. Returns 0 if the speed or position was clamped.
s32 RR_bodyPredictLinear(Body *b) {
    s32 ok;

    ok = 1;
    b->pos_next.x = b->pos.x + b->vel.x * g_frame_dt + b->accel.x * 0.5f * g_frame_dt_sq;
    b->pos_next.y = b->pos.y + b->vel.y * g_frame_dt + b->accel.y * 0.5f * g_frame_dt_sq;
    b->pos_next.z = b->pos.z + b->vel.z * g_frame_dt + b->accel.z * 0.5f * g_frame_dt_sq;
    b->vel_next.x = b->vel.x + b->accel.x * g_frame_dt;
    b->vel_next.y = b->vel.y + b->accel.y * g_frame_dt;
    b->vel_next.z = b->vel.z + b->accel.z * g_frame_dt;
    b->speed_next = RR_vec3Length(&b->vel_next);
    if (b->speed_next > BODY_MAX_SPEED) {
        RR_vec3Scale(&b->vel_next, &b->vel_next, BODY_MAX_SPEED / b->speed_next);
        ok = 0;
        b->speed_next = BODY_MAX_SPEED;
    }
    if (b->pos_next.x > 8700.0f) {
        b->pos_next.x = 8700.0f;
        ok = 0;
    }
    if (b->pos_next.y > 8700.0f) {
        b->pos_next.y = 8700.0f;
        ok = 0;
    }
    if (b->pos_next.z > 4350.0f) {
        b->pos_next.z = 4350.0f;
        ok = 0;
    }
    if (b->pos_next.x < -8700.0f) {
        b->pos_next.x = -8700.0f;
        ok = 0;
    }
    if (b->pos_next.y < -8700.0f) {
        b->pos_next.y = -8700.0f;
        ok = 0;
    }
    if (b->pos_next.z < -4350.0f) {
        b->pos_next.z = -4350.0f;
        ok = 0;
    }
    return ok;
}

// The linear step: applies force and impulse to pos/vel, puts the body out of rest when it
// moves. Returns 0 if clamped.
s32 RR_bodyIntegrateLinear(Body *b) {
    Vec3f accel;
    f32 inv_mass;
    s32 ok;

    inv_mass = 1.0f / b->params.mass;
    RR_vec3Scale(&b->impulse, &b->impulse, inv_mass * g_frame_rate);
    RR_vec3Scale(&b->force, &accel, inv_mass);
    ok = 1;
    if (b->flags & BODY_FLAG_AT_REST) {
        b->pos.x += b->impulse.x * 0.5f * g_frame_dt_sq;
        b->pos.y += b->impulse.y * 0.5f * g_frame_dt_sq;
        b->pos.z += b->impulse.z * 0.5f * g_frame_dt_sq;
        RR_vec3Scale(&b->impulse, &b->vel, g_frame_dt);
    } else {
        b->pos.x = b->pos.x + b->vel.x * g_frame_dt + (accel.x * 0.5f + b->impulse.x) * g_frame_dt_sq;
        b->pos.y = b->pos.y + b->vel.y * g_frame_dt + (accel.y * 0.5f + b->impulse.y) * g_frame_dt_sq;
        b->pos.z = b->pos.z + b->vel.z * g_frame_dt + (accel.z * 0.5f + b->impulse.z) * g_frame_dt_sq;
        b->vel.x += (accel.x + b->impulse.x) * g_frame_dt;
        b->vel.y += (accel.y + b->impulse.y) * g_frame_dt;
        b->vel.z += (accel.z + b->impulse.z) * g_frame_dt;
    }
    b->speed = RR_vec3Length(&b->vel);
    if (b->speed > 0.375f) {
        b->flags &= ~BODY_FLAG_AT_REST;
    }
    if (b->speed > BODY_MAX_SPEED) {
        RR_vec3Scale(&b->vel, &b->vel, BODY_MAX_SPEED / b->speed);
        ok = 0;
        b->speed = BODY_MAX_SPEED;
    }
    if (b->pos.x > 8700.0f) {
        b->pos.x = 8700.0f;
        ok = 0;
    }
    if (b->pos.y > 8700.0f) {
        b->pos.y = 8700.0f;
        ok = 0;
    }
    if (b->pos.z > 4350.0f) {
        b->pos.z = 4350.0f;
        ok = 0;
    }
    if (b->pos.x < -8700.0f) {
        b->pos.x = -8700.0f;
        ok = 0;
    }
    if (b->pos.y < -8700.0f) {
        b->pos.y = -8700.0f;
        ok = 0;
    }
    if (b->pos.z < -4350.0f) {
        b->pos.z = -4350.0f;
        ok = 0;
    }
    RR_vec3Copy(&accel, &b->accel);
    return ok;
}

// The angular step: torque and angular impulse into the angular momentum, then the
// orientation. Puts the body to rest when it has almost stopped.
void RR_bodyIntegrateAngular(Body *b) {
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
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & BODY_FLAG_NO_REST)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= BODY_FLAG_AT_REST;
    } else if (len > 0.75f) {
        b->flags &= ~BODY_FLAG_AT_REST;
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

// One angular step into the *_next fields (torque only), using the mean of the old and new
// angular velocity.

void RR_bodyPredictAngular(Body *b) {
    Vec4f spin;
    Vec4f dq;
    Vec3f local;
    Vec3f w;
    Vec3f dmom;
    f32 h;

    RR_vec3Scale(&b->torque, &dmom, g_frame_dt);
    local.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    local.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    local.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    local.x += RR_vec3Dot(&dmom, &b->axis_x);
    local.y += RR_vec3Dot(&dmom, &b->axis_y);
    local.z += RR_vec3Dot(&dmom, &b->axis_z);
    w.x = local.x * b->params.inv_inertia.x;
    w.y = local.y * b->params.inv_inertia.y;
    w.z = local.z * b->params.inv_inertia.z;
    b->ang_vel_next.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel_next.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel_next.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    h = g_frame_dt * 0.5f * 0.5f;
    spin.x = h * (b->ang_vel.x + b->ang_vel_next.x);
    spin.y = h * (b->ang_vel.y + b->ang_vel_next.y);
    spin.z = h * (b->ang_vel.z + b->ang_vel_next.z);
    spin.w = 0.0f;
    RR_quatMul(&spin, &b->quat, &dq);
    RR_quatAdd(&dq, &b->quat, &b->quat_next);
    RR_quatNormalize(&b->quat_next, &b->quat_next);
    RR_quatToAxes(&b->quat_next, &b->axis_x_next, &b->axis_y_next, &b->axis_z_next);
    RR_axesToEuler(&b->axis_x_next, &b->axis_y_next, &b->axis_z_next, &b->euler_next);
}

void RR_bodyStepDelta(Body *b) {
    RR_vec3Sub(&b->pos_next, &b->pos, &b->step);
    b->spheres_ready = 0;
}

// out = a + b, with the direction of the sum and the length of the longer one.
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out) {
    f32 la = RR_vec3Length(a);
    f32 lb = RR_vec3Length(b);

    RR_vec3Add(a, b, out);
    RR_vec3Normalize(out);
    if (lb < la) {
        RR_vec3Scale(out, out, la);
    } else {
        RR_vec3Scale(out, out, lb);
    }
}
