// Rigid body integration (0x80034310 - 0x80034F5C): clearing the force and torque accumulators,
// the linear and angular steps (and their "predict" versions, which write the *_next fields
// without touching the current state) and a vector helper.
#include "common.h"
#include "include_asm.h"

// A rigid body (bikes and riders). The axes come in the order x, z, y.
typedef struct Body {
    f32 mass;
    u8 pad4[0x14];
    Vec3f inv_inertia;      // diagonal, body space
    u8 pad24[0x3C];
    u16 flags;              // bit 0: at rest, bit 1: never put to rest
    u8 pad62[2];
    Vec3f pos;
    Vec3f vel;
    f32 speed;
    Vec3f accel;            // force / mass of the last step
    Vec3f pos_next;
    Vec3f vel_next;
    f32 speed_next;
    Vec3f ang_vel_next;
    Vec3f euler_next;
    Vec3f axis_x_next;
    Vec3f axis_z_next;
    Vec3f axis_y_next;
    Vec4f quat_next;
    Vec3f force;
    Vec3f impulse;
    Vec3f euler;
    Vec3f axis_x;
    Vec3f axis_z;
    Vec3f axis_y;
    Vec4f quat;
    Vec3f ang_vel;
    Vec3f ang_mom;
    Vec3f torque;
    Vec3f ang_impulse;
    Vec3f step;             // pos_next - pos
    u16 unk188;
} Body;

extern f32 g_frame_dt;
extern f32 g_frame_dt_sq;   // g_frame_dt squared
extern f32 g_frame_rate;    // 1 / g_frame_dt

f32 RR_vec3Dot(Vec3f *a, Vec3f *b);
f32 RR_vec3Normalize(Vec3f *v);
f32 RR_vec3Length(Vec3f *v);
void RR_vec3Add(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Sub(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void RR_vec3Scale(Vec3f *v, Vec3f *out, f32 s);
void RR_vec3Zero(Vec3f *v);
f32 RR_quatNormalize(Vec4f *q, Vec4f *out);
void RR_quatAdd(Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatMul(Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatToAxes(Vec4f *q, Vec3f *x, Vec3f *y, Vec3f *z);
void RR_axesToEuler(Vec3f *x, Vec3f *y, Vec3f *z, Vec3f *out);

void RR_bodyClearForces(Body *b) {
    RR_vec3Zero(&b->force);
    RR_vec3Zero(&b->torque);
}

void RR_bodyClearImpulses(Body *b) {
    RR_vec3Zero(&b->impulse);
    RR_vec3Zero(&b->ang_impulse);
}

// One linear step into pos_next/vel_next. Returns 0 if the speed or position was clamped.
// Not matching yet (ROM's load scheduling), attempt in nonmatching/body.c. Its constants:
const f32 D_80004250 = 0.5f;
const f32 D_80004254 = 350.0f;
const f32 D_80004258 = 8700.0f;
const f32 D_8000425C = 4350.0f;
const f32 D_80004260 = -8700.0f;
const f32 D_80004264 = -4350.0f;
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
INCLUDE_ASM("asm/nonmatchings/body", RR_bodyPredictLinear);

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
