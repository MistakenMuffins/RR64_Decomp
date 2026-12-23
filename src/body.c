// Rigid body integration (0x80034310 - 0x80034F5C): clearing the force and torque accumulators,
// the linear and angular steps (and their "predict" versions, which write the *_next fields
// without touching the current state) and a vector helper.
#include "common.h"
#include "include_asm.h"
#include "body.h"

void RR_bodyClearForces(Body *b) {
    RR_vec3Zero(&b->force);
    RR_vec3Zero(&b->torque);
}

void RR_bodyClearImpulses(Body *b) {
    RR_vec3Zero(&b->impulse);
    RR_vec3Zero(&b->ang_impulse);
}

// One linear step into pos_next/vel_next. Returns 0 if the speed or position was clamped.
#define BODY_MAX_SPEED 350.0f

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

// RR_bodyIntegrateLinear's (defined here: after an INCLUDE_ASM egcs thinks it is still in
// .rodata and leaves them in .text).
const f32 D_80004268 = 1.0f;
const f32 D_8000426C = 0.5f;
const f32 D_80004270 = 0.5f;
const f32 D_80004274 = 0.375f;
const f32 D_80004278 = 350.0f;
const f32 D_8000427C = 8700.0f;
const f32 D_80004280 = 4350.0f;
const f32 D_80004284 = -8700.0f;
const f32 D_80004288 = -4350.0f;

// The linear step: applies force and impulse to pos/vel, puts the body out of rest when it
// moves. Returns 0 if clamped. Not matching yet, attempt in nonmatching/body.c.
INCLUDE_ASM("asm/nonmatchings/body", RR_bodyIntegrateLinear);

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

    if (b->flags & 1) {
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
    w.x = local.x * b->inv_inertia.x;
    w.y = local.y * b->inv_inertia.y;
    w.z = local.z * b->inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (len > 12.0f) {
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.9f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.9f);
    }
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & 2)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= 1;
    } else if (len > 0.75f) {
        b->flags &= ~1;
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
// angular velocity. Not matching yet, attempt in nonmatching/body.c. Its constant:
const f32 D_800042A4 = 0.5f;
INCLUDE_ASM("asm/nonmatchings/body", RR_bodyPredictAngular);

void RR_bodyStepDelta(Body *b) {
    RR_vec3Sub(&b->pos_next, &b->pos, &b->step);
    b->unk188 = 0;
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
