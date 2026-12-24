// Things on the road that move by themselves (0x80074400 - 0x80077778, one original file): props
// that stand, walk and get knocked over, and the vehicles.
#include "common.h"
#include "road.h"
#include "race.h"
#include "path.h"
#include "sfx.h"

extern f32 D_800A7540[];        // walking speed, by Prop.unk304
extern f32 D_800A7554[];        // animation speed, by Prop.unk304
extern f32 D_800A6458[];        // top speed, by speed class
extern s32 D_800A6418;          // speed class

f32 RR_maxF(f32 a, f32 b);
f32 RR_minF(f32 a, f32 b);
f32 RR_clampF(f32 x, f32 lo, f32 hi);
f32 RR_randF(f32 max);
s32 RR_randI(s32 n);
f32 RR_atan2Fast(f32 y, f32 x);
f32 RR_angleWrap(f32 a);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void func_80012A30(Vec3f *src, Vec2f *dst);
void func_80012A44(Vec2f *src, Vec2f *dst);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void RR_quatSlerp(f32 t, Vec4f *a, Vec4f *b, Vec4f *out);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_objInit(Obj *o);
f32 func_800458F0(f32 x, Vec3f *v, f32 mass);
f32 RR_bodyContactImpulse(Body *b, Vec3f *n, Vec3f *r, f32 k, u16 kind);
s32 RR_bodyIntegrateLinear(Body *b);
void RR_bodyIntegrateAngular(Body *b);
s32 RR_bodyPredictLinear(Body *b);
void RR_bodyPredictAngular(Body *b);
void RR_bodyStepDelta(Body *b);
void RR_bodyClearForces(Body *b);
void RR_bodyClearImpulses(Body *b);
s32 func_80050990(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
s32 func_80050B70(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void func_80067070(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t);
f32 func_8006736C(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
void func_80068C70(RacerInfo *info);

void RR_propContactForces(Prop *p) {
    Body *b = &p->body;
    Vec3f n;
    Vec3f r;
    Vec3f v;
    Vec3f w;
    Vec3f rxv;
    Vec3f c;
    Vec3f push;
    Vec3f drag;
    Vec3f push_torque;
    Vec3f drag_torque;
    f32 mu;
    f32 im;
    f32 rr;
    f32 nr;
    f32 vr;
    f32 den;
    f32 f;
    f32 fric;
    f32 d;

    if (p->unk20C[0] > p->unk20C[1]) {
        RR_vec3Copy(&p->obj[0].normal, &n);
        mu = g_surface_props[p->obj[0].surface].unk0[1] * D_8009F260.unk30[b->params.unk24];
        r.x = p->obj[0].x * 0.25f - b->pos_next.x;
        r.y = p->obj[0].y * 0.25f - b->pos_next.y;
        r.z = p->obj[0].z * 0.25f - b->pos_next.z;
        RR_vec3Copy(&p->body.vel_next, &v);
    } else {
        RR_vec3Copy(&p->obj[1].normal, &n);
        mu = g_surface_props[p->obj[1].surface].unk0[1] * D_8009F260.unk30[b->params.unk24];
        r.x = p->obj[1].x * 0.25f - b->pos_next.x;
        r.y = p->obj[1].y * 0.25f - b->pos_next.y;
        r.z = p->obj[1].z * 0.25f - b->pos_next.z;
        RR_vec3Copy(&p->body.vel_next, &v);
    }
    RR_vec3Cross(&b->ang_vel_next, &r, &c);
    v.x += c.x;
    v.y += c.y;
    v.z += c.z;
    RR_vec3Cross(&b->torque, &r, &w);
    d = RR_vec3Dot(&v, &n);
    v.x -= d * n.x;
    v.y -= d * n.y;
    v.z -= d * n.z;
    RR_vec3Cross(&r, &v, &rxv); // not used, in the ROM too
    im = b->params.mass * b->params.inv_inertia.y;
    rr = im * RR_vec3Dot(&r, &r);
    RR_vec3Normalize(&v);
    nr = RR_vec3Dot(&n, &r);
    vr = RR_vec3Dot(&v, &r);
    den = n.z - mu * v.z + rr * n.z - im * nr * r.z - rr * mu * v.z + im * mu * vr * r.z;
    f = -b->force.z - im * w.z;
    if (den != 0.0f) {
        f /= den;
    }
    if (f < 0.0f) {
        f = 0.0f;
    }
    fric = mu * f;
    push.x = f * n.x;
    push.y = f * n.y;
    push.z = f * n.z;
    b->force.x += push.x;
    b->force.y += push.y;
    b->force.z += push.z;
    RR_vec3Cross(&r, &push, &push_torque);
    b->torque.x += push_torque.x;
    b->torque.y += push_torque.y;
    b->torque.z += push_torque.z;
    drag.x = -fric * v.x;
    drag.y = -fric * v.y;
    drag.z = -fric * v.z;
    b->force.x += drag.x;
    b->force.y += drag.y;
    b->force.z += drag.z;
    RR_vec3Cross(&r, &drag, &drag_torque);
    b->torque.x += drag_torque.x;
    b->torque.y += drag_torque.y;
    b->torque.z += drag_torque.z;
    if (p->unk20C[0] > -0.3f) {
        if (p->unk20C[0] > 0.15f) {
            p->unk20C[0] = 0.15f;
        }
        r.x = p->obj[0].x * 0.25f - p->body.pos_next.x;
        r.y = p->obj[0].y * 0.25f - p->body.pos_next.y;
        r.z = p->obj[0].z * 0.25f - p->body.pos_next.z;
        f = func_800458F0(p->unk20C[0], &p->obj[0].normal, b->params.mass);
        RR_vec3Scale(&p->obj[0].normal, &push, f);
        RR_vec3Cross(&r, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (f > 0.0f) {
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&p->obj[0].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &r, &c);
            v.x += c.x;
            v.y += c.y;
            v.z += c.z;
            d = RR_vec3Dot(&v, &n);
            v.x -= d * n.x;
            v.y -= d * n.y;
            v.z -= d * n.z;
            RR_vec3Normalize(&v);
            fric = g_surface_props[p->obj[0].surface].unk0[1] * D_8009F260.unk30[b->params.unk24] * f;
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&r, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
    if (p->unk20C[1] > -0.3f) {
        if (p->unk20C[1] > 0.15f) {
            p->unk20C[1] = 0.15f;
        }
        r.x = p->obj[1].x * 0.25f - p->body.pos_next.x;
        r.y = p->obj[1].y * 0.25f - p->body.pos_next.y;
        r.z = p->obj[1].z * 0.25f - p->body.pos_next.z;
        f = func_800458F0(p->unk20C[1], &p->obj[1].normal, b->params.mass);
        RR_vec3Scale(&p->obj[1].normal, &push, f);
        RR_vec3Cross(&r, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (f > 0.0f) {
            RR_vec3Copy(&r, &r);
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&p->obj[1].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &r, &c);
            v.x += c.x;
            v.y += c.y;
            v.z += c.z;
            d = RR_vec3Dot(&v, &n);
            v.x -= d * n.x;
            v.y -= d * n.y;
            v.z -= d * n.z;
            RR_vec3Normalize(&v);
            fric = g_surface_props[p->obj[1].surface].unk0[1] * D_8009F260.unk30[b->params.unk24] * f;
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&r, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
}

// Gravity and, for a prop that has been knocked over, drag and the ground's forces.
void RR_propForces(Prop *p) {
    Body *b = &p->body;
    Vec3f v;
    f32 len;
    f32 f;

    if (p->unkC == 4) {
        b->force.z -= p->body.params.mass * D_8009F260.unk0[1];
    } else {
        b->force.z -= p->body.params.mass * D_8009F260.unk0[0];
    }
    if (p->unkC == 1 || p->unkC == 3 || p->unkC == 4) {
        return;
    }
    v.x = b->vel_next.x;
    v.y = b->vel_next.y;
    v.z = b->vel_next.z;
    len = RR_vec3Normalize(&v);
    f = D_8009F260.unk0[2] * len + D_8009F260.unk0[3] * len * len;
    f *= b->params.unk28;
    b->force.x -= f * v.x;
    b->force.y -= f * v.y;
    b->force.z -= f * v.z;
    v.x = b->ang_vel_next.x;
    v.y = b->ang_vel_next.y;
    v.z = b->ang_vel_next.z;
    len = RR_vec3Normalize(&v);
    f = D_8009F260.unk0[2] * len + D_8009F260.unk0[3] * len * len;
    f *= b->params.unk28;
    b->torque.x -= f * v.x;
    b->torque.y -= f * v.y;
    b->torque.z -= f * v.z;
    if (p->unkC != 4) {
        RR_propContactForces(p);
    }
}

// Lifts a prop out of the ground and bounces it off when it is more than 0.15 deep; also finds out
// whether it left the ground (state 4) or came back to it (state 2).
void RR_propKeepOnGround(Prop *p) {
    Body *b = &p->body;
    Vec3f a;
    Vec3f q;
    Vec3f push;
    Vec3f n;
    Vec3f c;
    Vec3f r;
    f32 h0;
    f32 h1;
    f32 depth;
    u16 was = p->unk318;

    p->unk318 = 0;
    RR_vec3Copy(&b->pos, &a);
    a.x += b->axis_z.x * -0.6f;
    a.y += b->axis_z.y * -0.6f;
    a.z += b->axis_z.z * -0.6f;
    p->obj[0].x = a.x * 4.0f;
    p->obj[0].y = a.y * 4.0f;
    p->obj[0].z = (a.z + b->params.unk8) * 4.0f;
    if (RR_objUpdateGround(&p->obj[0])) {
        h0 = p->obj[0].z * 0.25f - (a.z - 0.3f);
    } else {
        p->unk318 = 1;
        h0 = 0.0f - a.z;
    }
    if (p->unkC == 1 || p->unkC == 3) {
        if (p->unk318 != was) {
            b->pos.z += h0;
        } else {
            if (h0 < -0.3f) {
                h0 = 0.0f;
                p->unk10 = 4;
                p->unk320 = 0.0f;
            }
            if (h0 > 0.15f) {
                f32 imp;

                RR_vec3Sub(&a, &b->pos, &r);
                RR_vec3Copy(&p->obj[0].normal, &n);
                imp = RR_bodyContactImpulse(b, &n, &r, 0.85f, 0);
                RR_vec3Scale(&n, &push, imp);
                RR_vec3AddMaxLength(&b->impulse, &push, &b->impulse);
                RR_vec3Cross(&r, &push, &c);
                RR_vec3Scale(&c, &c, 0.25f);
                RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
            }
            b->pos.z += h0;
        }
        return;
    }
    RR_vec3Copy(&b->pos, &q);
    q.x += b->axis_z.x * 0.6f;
    q.y += b->axis_z.y * 0.6f;
    q.z += b->axis_z.z * 0.6f;
    p->obj[1].x = q.x * 4.0f;
    p->obj[1].y = q.y * 4.0f;
    p->obj[1].z = (q.z + b->params.unk8) * 4.0f;
    if (RR_objUpdateGround(&p->obj[1])) {
        h1 = p->obj[1].z * 0.25f - (q.z - 0.3f);
    } else {
        p->unk318 = 1;
        h1 = 0.0f - q.z;
    }
    if (h0 > 0.15f) {
        f32 imp;

        RR_vec3Sub(&a, &b->pos, &r);
        RR_vec3Copy(&p->obj[0].normal, &n);
        imp = RR_bodyContactImpulse(b, &n, &r, 0.85f, 0);
        RR_vec3Scale(&n, &push, imp);
        RR_vec3AddMaxLength(&b->impulse, &push, &b->impulse);
        RR_vec3Cross(&r, &push, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
    }
    if (h1 > 0.15f) {
        f32 imp;

        RR_vec3Sub(&q, &b->pos, &r);
        RR_vec3Copy(&p->obj[1].normal, &n);
        imp = RR_bodyContactImpulse(b, &n, &r, 0.85f, 0);
        RR_vec3Scale(&n, &push, imp);
        RR_vec3AddMaxLength(&b->impulse, &push, &b->impulse);
        RR_vec3Cross(&r, &push, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
    }
    depth = (h0 > h1) ? h0 : h1;
    if (depth < -0.3f) {
        p->unk320 = 0.0f;
        depth = p->unk320;
        p->unk10 = 4;
    } else if (p->unkC == 4 && depth > 0.0f) {
        p->unk10 = 2;
        p->unk320 = 0.0f;
    }
    if (depth < 0.15f) {
        depth *= 0.5f;
        b->pos.z += depth;
    } else {
        depth -= 0.15f;
        b->pos.z += depth;
    }
}

// Finds the ground under both ends of a prop (a standing one: only the lower end).
void RR_propFindGround(Prop *p) {
    Body *b = &p->body;
    Vec3f a;
    Vec3f q;
    s32 i;

    RR_vec3Copy(&p->body.pos_next, &a);
    a.x += b->axis_z_next.x * -0.6f;
    a.y += b->axis_z_next.y * -0.6f;
    a.z += b->axis_z_next.z * -0.6f;
    p->obj[0].x = a.x * 4.0f;
    p->obj[0].y = a.y * 4.0f;
    p->obj[0].z = (a.z + b->params.unk8) * 4.0f;
    RR_objUpdateGround(&p->obj[0]);
    p->unk20C[0] = p->obj[0].z * 0.25f - (a.z - 0.3f);
    if (p->unkC == 1 || p->unkC == 3) {
        p->unk20C[1] = 0.0f;
        RR_objInit(&p->obj[1]);
    } else {
        RR_vec3Copy(&p->body.pos_next, &q);
        q.x += b->axis_z_next.x * 0.6f;
        q.y += b->axis_z_next.y * 0.6f;
        q.z += b->axis_z_next.z * 0.6f;
        p->obj[1].x = q.x * 4.0f;
        p->obj[1].y = q.y * 4.0f;
        p->obj[1].z = (q.z + b->params.unk8) * 4.0f;
        RR_objUpdateGround(&p->obj[1]);
        p->unk20C[1] = p->obj[1].z * 0.25f - (q.z - 0.3f);
    }
    for (i = 0; i < 2; i++) {
        if (fabsf(p->unk20C[i]) > 4.0f) {
            p->unk20C[i] = 0.0f;
            p->obj[i].unk18 = 0;
            p->obj[i].prev_tri[0] = NULL;
        }
    }
}

// A standing or walking prop only gets a small part of a knock.
void RR_propStandUpright(Prop *p) {
    Body *b = &p->body;
    Vec3f a;
    Vec3f v;
    Vec3f c;
    f32 f;
    f32 m;

    if (p->unkC == 1 || p->unkC == 3) {
        RR_vec3Scale(&p->obj[0].normal, &a, RR_vec3Dot(&b->impulse, &p->obj[0].normal));
        RR_vec3Sub(&b->impulse, &a, &v);
        f = RR_vec3Normalize(&v);
        m = p->body.params.mass * 0.25f * p->unk324 * p->unk324 * b->params.inv_inertia.z;
        f = -f * 0.15f / (m + 1.0f);
        RR_vec3Scale(&v, &v, f);
        RR_vec3AddMaxLength(&b->impulse, &v, &b->impulse);
        RR_vec3Cross(&v, &b->axis_z, &c);
        RR_vec3Scale(&c, &c, p->unk324 * 0.5f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
    }
}

// One step of a prop: standing or walking about until it is knocked over, then as a rigid body.
void func_800756B8(Prop *p) {
    Body *b = &p->body;
    Vec3f c;
    f32 d;
    s32 state;

    RR_propForces(p);
    RR_propStandUpright(p);
    if (p->unkC == 3) {
        p->unk308 += g_frame_dt;
        p->unk310 += g_frame_dt * D_800A7554[p->unk304];
        if (p->unk310 > 1.0f) {
            p->unk310 -= 1.0f;
        }
        b->vel.x = b->axis_x.x * D_800A7540[p->unk304];
        b->vel.y = b->axis_x.y * D_800A7540[p->unk304];
        b->vel.z = b->axis_x.z * D_800A7540[p->unk304];
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.5f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.5f);
        b->euler.x *= 0.5f;
        b->euler.y *= 0.5f;
        RR_eulerToQuat(&b->euler, &b->quat);
        if (p->unk308 > p->unk314) {
            RR_vec3Scale(&b->vel, &b->vel, 0.25f);
            p->unk310 = 0.0f;
            p->unk10 = 1;
            p->unk314 = RR_randF(2.0f) + 2.0f;
            b->flags |= 1;
        }
    } else {
        p->unk308 = 0.0f;
    }
    if (p->unkC == 1) {
        p->unk30C += g_frame_dt;
        p->unk310 += g_frame_dt * 0.4f;
        if (p->unk310 > 1.0f) {
            p->unk310 -= 1.0f;
        }
        RR_vec3Scale(&b->vel, &b->vel, 0.5f);
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.5f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.5f);
        if (p->unk30C > p->unk314) {
            if (RR_randI(50) < 3) {
                p->unk304 = 1;
            } else {
                p->unk304 = 2;
            }
            b->flags &= ~1;
            p->unk10 = 3;
            p->unk310 = 0.0f;
            b->euler.x *= 0.5f;
            b->euler.y *= 0.5f;
            if (p->unk14 == 3) {
                p->unk314 = RR_randF(1.0f) + 2.0f;
                b->euler.z = RR_angleWrap(b->euler.z + 3.1415927f);
            } else {
                p->unk314 = RR_randF(2.0f) + 2.0f;
                b->euler.z = RR_randF(6.2831855f);
            }
            RR_eulerToQuat(&b->euler, &b->quat);
        }
    } else {
        p->unk30C = 0.0f;
    }
    RR_bodyIntegrateLinear(b);
    RR_bodyIntegrateAngular(b);
    if (p->unkC != 4) {
        RR_vec3Scale(&b->vel, &b->vel, 0.99f);
    }
    state = p->unkC;
    if (state == 4) {
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.99f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.99f);
        RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, 0.99f);
    } else if (state == 2) {
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.96f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.96f);
        RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, 0.96f);
    }
    RR_bodyClearImpulses(b);
    if (b->flags & 1) {
        RR_vec3Scale(&b->vel, &b->vel, 0.25f);
        RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.25f);
        RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.25f);
    }
    RR_propKeepOnGround(p);
    p->unkC = p->unk10;
    if (p->unkC == 3) {
        b->flags &= ~1;
    } else if (p->unkC == 1) {
        b->flags |= 1;
    }
    RR_bodyPredictLinear(b);
    RR_bodyPredictAngular(b);
    RR_bodyStepDelta(b);
    RR_bodyClearForces(b);
    RR_propFindGround(p);
    if (p->unkC == 2) {
        d = RR_vec3Dot(&p->obj[1].normal, &b->axis_x_next);
        if (d > 0.0f) {
            if (d < 0.985f) {
                b->flags &= ~1;
            }
            RR_vec3Cross(&b->axis_x_next, &p->obj[1].normal, &c);
            RR_vec3Scale(&c, &c, 64.0f);
            RR_vec3Add(&b->torque, &c, &b->torque);
        } else if (d < -0.0f) {
            if (d > -0.985f) {
                b->flags &= ~1;
            }
            RR_vec3Cross(&b->axis_x_next, &p->obj[1].normal, &c);
            RR_vec3Scale(&c, &c, -48.0f);
            RR_vec3Add(&b->torque, &c, &b->torque);
        }
    }
    if (p->unk318) {
        p->unk8 = 0;
    }
}

// Sets up a prop's rigid body, at rest at the origin.
void RR_propBodyInit(Body *b) {
    b->params.mass = 50.0f;
    b->params.unk4 = 0.3f;
    b->params.unk8 = 0.9f;
    b->params.inertia.x = 28.0f;
    b->params.inertia.y = 28.0f;
    b->params.inertia.z = 7.0f;
    b->params.inv_inertia.x = 0.035714287f;
    b->params.inv_inertia.y = 0.035714287f;
    b->params.inv_inertia.z = 0.14285715f;
    b->params.unk24 = 1;
    b->params.unk28 = 0.25f;
    b->params.spheres.count = 3;
    b->params.spheres.p[0].x = 0.0f;
    b->params.spheres.p[0].y = 0.0f;
    b->params.spheres.p[0].z = 0.0f;
    b->params.spheres.r[0] = 0.3f;
    b->params.spheres.p[1].x = 0.0f;
    b->params.spheres.p[1].y = 0.0f;
    b->params.spheres.p[1].z = -0.6f;
    b->params.spheres.r[1] = 0.3f;
    b->params.spheres.p[2].x = 0.0f;
    b->params.spheres.p[2].y = 0.0f;
    b->params.spheres.p[2].z = 0.6f;
    b->params.spheres.r[2] = 0.3f;
    b->flags = 0;
    RR_vec3Zero(&b->pos);
    RR_vec3Zero(&b->vel);
    b->speed = 0.0f;
    RR_vec3Zero(&b->accel);
    RR_vec3Zero(&b->pos_next);
    RR_vec3Zero(&b->vel_next);
    b->speed_next = 0.0f;
    RR_vec3Zero(&b->ang_vel_next);
    RR_vec3Zero(&b->euler_next);
    b->axis_x_next.x = 1.0f;
    b->axis_x_next.y = 0.0f;
    b->axis_x_next.z = 0.0f;
    b->axis_z_next.x = 0.0f;
    b->axis_z_next.y = 0.0f;
    b->axis_z_next.z = 1.0f;
    b->axis_y_next.x = 0.0f;
    b->axis_y_next.y = 1.0f;
    b->axis_y_next.z = 0.0f;
    b->quat_next.x = 0.0f;
    b->quat_next.y = 0.0f;
    b->quat_next.z = 0.0f;
    b->quat_next.w = 1.0f;
    RR_vec3Zero(&b->force);
    RR_vec3Zero(&b->impulse);
    RR_vec3Zero(&b->euler);
    b->axis_x.x = 1.0f;
    b->axis_x.y = 0.0f;
    b->axis_x.z = 0.0f;
    b->axis_z.x = 0.0f;
    b->axis_z.y = 0.0f;
    b->axis_z.z = 1.0f;
    b->axis_y.x = 0.0f;
    b->axis_y.y = 1.0f;
    b->axis_y.z = 0.0f;
    b->quat.x = 0.0f;
    b->quat.y = 0.0f;
    b->quat.z = 0.0f;
    b->quat.w = 1.0f;
    RR_vec3Zero(&b->ang_vel);
    RR_vec3Zero(&b->ang_mom);
    RR_vec3Zero(&b->torque);
    RR_vec3Zero(&b->ang_impulse);
    RR_vec3Zero(&b->step);
    b->unk188 = 0;
}

// Sets up a prop, standing at the origin.
void func_80075DE0(Prop *p, s32 arg1, s32 arg2) {
    p->unk0 = arg2;
    p->unk4 = arg1;
    p->unkC = 1;
    p->unk10 = 1;
    p->unk14 = 1;
    RR_propBodyInit(&p->body);
    p->unk20C[0] = 0.0f;
    p->unk20C[1] = 0.0f;
    RR_objInit(&p->obj[0]);
    RR_objInit(&p->obj[1]);
    RR_vec3Zero(&p->unk2EC);
    RR_vec3Zero(&p->unk2F8);
    p->unk304 = 0;
    p->unk308 = 0.0f;
    p->unk30C = 0.0f;
    p->unk310 = 0.0f;
    p->unk314 = 1.0f;
    p->unk318 = 0;
    p->unk31C = 100.0f;
    p->unk320 = 100.0f;
    p->unk324 = 1.8f;
    p->link[0].type = 3;
    p->link[0].owner = p;
    p->link[0].next = NULL;
    p->link[1].type = 3;
    p->link[1].owner = p;
    p->link[1].next = NULL;
}

// Puts a vehicle on the ground under its front and back and turns it to match.
void RR_trafficFollowGround(Traffic *v) {
    Body *b = &v->body;
    Vec4f rot;
    Vec3f a;
    Vec3f q;
    Vec3f n;
    Vec3f d;                // height of the ground over the front and the back, the greater of the two
    f32 h0;
    f32 h1;
    f32 nz;

    v->unk336 = 0;
    RR_vec3Copy(&v->body.pos_next, &a);
    a.x += v->unk2C * 0.5f * b->axis_x_next.x;
    a.y += v->unk2C * 0.5f * b->axis_x_next.y;
    a.z += v->unk2C * 0.5f * b->axis_x_next.z;
    RR_vec3Copy(&v->body.pos_next, &q);
    q.x += v->unk2C * -0.5f * b->axis_x_next.x;
    q.y += v->unk2C * -0.5f * b->axis_x_next.y;
    q.z += v->unk2C * -0.5f * b->axis_x_next.z;
    v->obj[0].x = a.x * 4.0f;
    v->obj[0].y = a.y * 4.0f;
    v->obj[0].z = (b->pos_next.z + b->params.unk8) * 4.0f;
    if (RR_objUpdateGround(&v->obj[0])) {
        h0 = v->obj[0].z * 0.25f;
        d.x = h0 - a.z;
    } else {
        h0 = 0.0f;
        d.x = h0 - a.z;
        v->unk336 = 1;
    }
    if (v->unk336) {
        v->obj[1].prev_tri[0] = NULL;
    } else {
        v->obj[1].prev_block = v->obj[0].block;
        v->obj[1].prev_cell = v->obj[0].cell;
        v->obj[1].prev_key = v->obj[0].key;
        v->obj[1].prev_item = v->obj[0].item;
        v->obj[1].prev_surface = v->obj[0].surface;
        v->obj[1].prev_tri[0] = v->obj[0].tri[0];
        v->obj[1].prev_tri[1] = v->obj[0].tri[1];
        v->obj[1].prev_tri[2] = v->obj[0].tri[2];
        RR_vec3Copy(&v->obj[0].normal, &v->obj[1].prev_normal);
    }
    v->obj[1].x = q.x * 4.0f;
    v->obj[1].y = q.y * 4.0f;
    v->obj[1].z = (b->pos_next.z + b->params.unk8) * 4.0f;
    if (!v->unk336 && RR_objUpdateGround(&v->obj[1])) {
        h1 = v->obj[1].z * 0.25f;
        d.y = h1 - q.z;
    } else {
        h0 = 0.0f;
        h1 = 0.0f;
        d.y = h1 - q.z;
        d.x = h0 - a.z;
        v->unk336 = 1;
    }
    b->euler_next.y = -RR_angleWrap(RR_atan2Fast(h0 - h1, sqrtf((a.x - q.x) * (a.x - q.x) + (a.y - q.y) * (a.y - q.y))));
    d.z = RR_maxF(d.x, d.y);
    if (d.z < 0.15f) {
        d.z *= 0.5f;
        b->pos_next.z += d.z;
        a.z += d.z;
        q.z += d.z;
    } else {
        d.z -= 0.15f;
        b->pos_next.z += d.z;
        a.z += d.z;
        q.z += d.z;
    }
    n.x = v->obj[0].normal.x + v->obj[1].normal.x;
    n.y = v->obj[0].normal.y + v->obj[1].normal.y;
    n.z = v->obj[0].normal.z + v->obj[1].normal.z;
    RR_vec3Normalize(&n);
    nz = n.z;
    b->euler_next.x = -RR_angleWrap(RR_atan2Fast(RR_vec3Dot(&n, &v->unk31C), nz));
    RR_vec3Copy(&n, &v->unk310);
    RR_eulerToQuat(&b->euler_next, &rot);
    RR_quatSlerp(0.2f, &b->quat, &rot, &b->quat_next);
    RR_quatToAxes(&b->quat_next, &b->axis_x_next, &b->axis_y_next, &b->axis_z_next);
}

// One step of a vehicle: keeps its distance to those ahead of it, drives along the path in its lane
// and turns its body to the road. The police car speeds up to the leader while it is chasing.
void func_80076290(Traffic *v) {
    Body *b = &v->body;
    RacerInfo info;
    Vec3f pos;
    Vec2f point;
    Vec2f tangent;
    Vec2f normal;
    Vec2f p2;
    Vec2f p1;
    Vec2f p0;
    Vec2f out;
    Vec2f side;
    s32 node;
    f32 dist;
    f32 t;
    f32 right;
    f32 left;
    f32 turn = 0.0f;
    f32 brake;
    f32 x;                  // distance to another vehicle, later the new place across the road
    f32 wl;
    f32 wr;
    f32 lane;
    s32 lanes;
    s32 i;
    Traffic *o;
    f32 o_dist;
    s32 lanes_left;
    s32 lanes_right;
    left = -8.0f;
    right = 8.0f;
    if (!v->unk334) {
        return;
    }
    RR_vec3Copy(&v->body.pos_next, &v->body.pos);
    RR_vec3Copy(&v->body.euler_next, &v->body.euler);
    RR_vec3Copy(&v->body.axis_x_next, &v->body.axis_x);
    RR_vec3Copy(&v->body.axis_y_next, &v->body.axis_y);
    RR_vec3Copy(&v->body.axis_z_next, &v->body.axis_z);
    RR_vec4Copy(&v->body.quat_next, &v->body.quat);
    RR_vec3Scale(&v->body.axis_x, &v->body.vel, b->speed);
    RR_vec3Copy(&v->body.vel, &v->body.vel_next);
    b->speed_next = b->speed;
    v->unk3C = v->unk40;
    func_80068C70(&info);
    info.unk0 = v->unk14;
    info.unk8 = v->unk18;
    info.unkC = v->unk1C;
    info.unk20 = v->unk20;
    switch (v->unk3C) {
        case 4:
            v->unk328 = 15.0f;
            break;
        case 2:
            v->unk328 = 50.0f;
            break;
        case 1:
        default:
            v->unk328 = 30.0f;
            break;
    }
    if (v->unk328 > b->speed) {
        brake = v->unk328 * 0.65f * v->unk328 / v->unk32C;
    } else {
        brake = b->speed * 0.65f * b->speed / v->unk32C;
    }
    if (v->unkC > 0.0f) {
        left = -5.5f;
        right = 5.5f;
        for (i = v->unk28 - 1; i >= 0; i--) {
            o = D_800D76E0[i];
            o_dist = o->dist;
            x = o_dist - v->dist;
            if (x < 2.0f * brake + v->unk38 * 0.5f + o->unk38 * 0.5f + 3.0f) {
                if (x < brake + v->unk38 * 0.5f + o->unk38 * 0.5f + 2.0f) {
                    if (v->unk3C == 2 && o->unk3C == 2) {
                        v->unk328 = o->body.speed * 0.5f;
                        if (x < v->unk38 * 0.5f + o->unk38 * 0.5f + 10.0f) {
                            f32 d = v->body.speed - o->unkC * o->body.speed;

                            if (d > 0.0f) {
                                o->body.speed += o->unkC * 0.5f * d;
                                v->body.speed -= d * 0.5f;
                                if (o->body.speed < 0.0f) {
                                    o->body.speed = 0.0f;
                                }
                                if (v->body.speed < 0.0f) {
                                    v->body.speed = 0.0f;
                                }
                            } else {
                                o->body.speed += g_frame_dt * o->unkC * o->unk32C;
                                v->body.speed -= g_frame_dt * v->unk32C;
                                if (o->body.speed < 0.0f) {
                                    o->body.speed = 0.0f;
                                }
                                if (v->body.speed < 0.0f) {
                                    v->body.speed = 0.0f;
                                }
                            }
                        }
                    }
                    if (!(o->unk8 + o->unk34 * 0.5f < v->unk8 - (v->unk34 * 0.5f + 0.5f))
                        && !(o->unk8 - o->unk34 * 0.5f > v->unk8 + (v->unk34 * 0.5f + 0.5f))) {
                        v->unk328 = 0.0f;
                        if (x < v->unk38 * 0.5f + o->unk38 * 0.5f + 1.0f) {
                            f32 d = v->body.speed - o->unkC * o->body.speed;

                            if (d > 0.0f) {
                                o->body.speed += o->unkC * 0.5f * d;
                                v->body.speed -= d * 0.5f;
                                if (o->body.speed < 0.0f) {
                                    o->body.speed = 0.0f;
                                }
                                if (v->body.speed < 0.0f) {
                                    v->body.speed = 0.0f;
                                }
                            } else {
                                o->body.speed += g_frame_dt * o->unkC * o->unk32C;
                                v->body.speed -= g_frame_dt * v->unk32C;
                                if (o->body.speed < 0.0f) {
                                    o->body.speed = 0.0f;
                                }
                                if (v->body.speed < 0.0f) {
                                    v->body.speed = 0.0f;
                                }
                            }
                        }
                    }
                }
                if (v->unk3C == 2 && (o->unk0 != 4 || !(o->unkC > 0.0f))) {
                    o->unk40 = 4;
                }
                if (o->unk8 < v->unk8) {
                    left = RR_maxF(left, o->unk8 + 1.0f + (v->unk34 + o->unk34) * 0.5f);
                }
                if (v->unk8 < o->unk8) {
                    right = RR_minF(right, o->unk8 - ((v->unk34 + o->unk34) * 0.5f + 1.0f));
                }
            }
        }
        if (v->unk0 == 4 && v->unk330 > 0.0f) {
            if (v->dist - 10.0f < D_800D77A0[D_800D7620.unk44].dist) {
                if (v->unk40 != 2) {
                    v->unk40 = 2;
                }
            } else if (D_800D77A0[D_800D7620.unk44].dist < v->dist - 30.0f) {
                v->unk40 = 1;
            }
            if (v->unk40 == 2) {
                v->unk328 = D_800D77A0[D_800D7620.unk44].unk0->rider->body.speed + 5.0f;
                if (v->unk328 > D_800A6458[D_800A6418] + 10.0f) {
                    v->unk328 = D_800A6458[D_800A6418] + 10.0f;
                }
                if (v->unk328 < 30.0f) {
                    v->unk328 = 30.0f;
                }
                v->unk330 -= g_frame_dt;
                if (v->unk330 < 0.0f) {
                    v->unk330 = 0.0f;
                }
            }
        }
    } else {
        for (i = v->unk28 + 1; i <= D_800A6528 - 1; i++) {
            o = D_800D76E0[i];
            o_dist = o->dist;
            x = v->dist - o_dist;
            if (x < brake + v->unk38 * 0.5f + o->unk38 * 0.5f + 2.0f) {
                if (!(o->unk8 + (o->unk34 * 0.5f + 0.5f) < v->unk8 - (v->unk34 * 0.5f + 0.5f))
                    && !(o->unk8 - (o->unk34 * 0.5f + 0.5f) > v->unk8 + (v->unk34 * 0.5f + 0.5f))) {
                    v->unk328 = 0.0f;
                    if (x < v->unk38 * 0.5f + o->unk38 * 0.5f + 1.0f) {
                        f32 d = v->body.speed + o->unkC * o->body.speed;

                        if (d > 0.0f) {
                            o->body.speed -= o->unkC * 0.5f * d;
                            v->body.speed -= d * 0.5f;
                            if (o->body.speed < 0.0f) {
                                o->body.speed = 0.0f;
                            }
                            if (v->body.speed < 0.0f) {
                                v->body.speed = 0.0f;
                            }
                        } else {
                            o->body.speed -= g_frame_dt * o->unkC * o->unk32C;
                            if (o->body.speed < 0.0f) {
                                o->body.speed = 0.0f;
                            }
                            v->body.speed -= g_frame_dt * v->unk32C;
                            if (o->body.speed < 0.0f) {
                                o->body.speed = 0.0f;
                            }
                            if (v->body.speed < 0.0f) {
                                v->body.speed = 0.0f;
                            }
                        }
                    }
                }
            }
        }
    }
    if (v->unkC > 0.0f) {
        if (D_800A6544[info.unk0].type != 1) {
            if (v->unk3C == 2) {
                v->unk328 = 30.0f;
            } else {
                v->unk328 = 0.0f;
            }
        }
    } else {
        if (D_800A6544[info.unk0].type != 1 && D_800A6544[info.unk0 + 2].type != 1) {
            v->unk328 = 0.0f;
        }
    }
    if (info.unk0 < 3) {
        v->unk328 = 0.0f;
    }
    if (info.unk0 >= D_800A6540 - 5) {
        v->unk328 = 0.0f;
        if (info.unk0 >= D_800A6540 - 3) {
            v->unk328 = 0.0f;
            b->speed = 0.0f;
        }
    }
    if (b->speed < v->unk328) {
        b->speed += g_frame_dt * 0.25f * v->unk32C;
        if (b->speed > v->unk328) {
            b->speed = v->unk328;
        }
    } else if (b->speed > v->unk328) {
        b->speed -= g_frame_dt * v->unk32C;
        if (b->speed < v->unk328) {
            b->speed = v->unk328;
        }
    }
    if (b->speed < 0.0f) {
        b->speed = 0.0f;
    }
    if (b->speed > 0.0f) {
        pos.x = v->body.pos.x + g_frame_dt * v->body.vel.x;
        pos.y = v->body.pos.y + g_frame_dt * v->body.vel.y;
        pos.z = v->body.pos.z + g_frame_dt * v->body.vel.z;
        func_80012A30(&v->unk31C, &side);
        if (v->unkC < 0.0f) {
            side.x = -side.x;
            side.y = -side.y;
        }
        node = v->unk14;
        dist = v->unk8;
        t = v->unk18;
        if (v->unkC > 0.0f) {
            if (func_80050990((Vec2f *)&pos, &node, &dist, &t, &out, &side)) {
                func_8006736C(D_800A6544, &info, node, t);
            } else {
                func_80067070(info.unk8 * info.unkC + g_frame_dt * b->speed * v->unkC, D_800A6544, &info, &node, &t);
                dist = v->unk8;
            }
        } else {
            if (func_80050B70((Vec2f *)&pos, &node, &dist, &t, &out, &side)) {
                func_8006736C(D_800A6544, &info, node, t);
            } else {
                func_80067070(info.unk8 * info.unkC + g_frame_dt * b->speed * v->unkC, D_800A6544, &info, &node, &t);
                dist = v->unk8;
            }
        }
        v->unk14 = info.unk0;
        v->unk18 = info.unk8;
        v->unk1C = info.unkC;
        v->unk20 = info.unk20;
        v->dist = v->unk20 + RR_clampF(v->unk18, 0.0f, 1.0f) * v->unk1C;
        RR_vec2Copy(&D_800A6544[node].pos, &p0);
        RR_vec2Copy(&D_800A6544[node + 1].pos, &p1);
        RR_vec2Copy(&D_800A6544[node + 2].pos, &p2);
        RR_bezier2Point(&p0, &p2, &p1, &point, t);
        RR_bezier2Normal(&p0, &p2, &p1, &normal, t);
        lanes_left = (D_800A6544[node].unk1 >> 3) & 7;
        lanes_right = (D_800A6544[node].unk1 & 7) + 2;
        lanes = lanes_left + lanes_right;
        if (D_800A6544[node].unk1 & 0x80) {
            lanes++;
        }
        wl = D_800A6544[node].unk4 * 0.15f;
        wr = D_800A6544[node].unk5 * 0.15f;
        lane = wl + wr;
        lane /= lanes;
        if (v->unk3C == 1) {
            if (v->unkC > 0.0f) {
                v->unk10 = 1.0f;
            } else {
                v->unk10 = -1.0f;
            }
            x = lane * v->unk10;
            if (D_800A6544[node].unk1 & 0x80) {
                x += lane * 0.5f * v->unkC;
            }
            x -= lane * 0.5f * v->unkC;
        } else if (v->unk3C == 2) {
            x = (left + right - 1.5f + (v->unk4 % 3) * 1.5f) * 0.1f + dist * 0.5f;
            if (x > wr - (v->unk34 * 0.5f + 0.5f)) {
                x = wr - (v->unk34 * 0.5f + 0.5f);
            } else if (x < -wl + (v->unk34 * 0.5f + 0.5f)) {
                x = -wl + (v->unk34 * 0.5f + 0.5f);
            }
        } else if (v->unk3C == 3) {
            x = 0.0f;
        } else if (v->unk3C == 4) {
            if (v->unkC > 0.0f) {
                x = wr - (v->unk34 * 0.5f + 0.5f);
            } else {
                x = -wl + (v->unk34 * 0.5f + 0.5f);
            }
        } else {
            x = v->unk8;
        }
        if (x > dist) {
            turn = x - dist;
            if (turn > 0.32f) {
                x = dist + 0.32f;
            }
            if (turn > 0.16f) {
                turn = 0.16f;
            }
        } else if (x < dist) {
            turn = x - dist;
            if (turn < -0.32f) {
                x = dist - 0.32f;
            }
            if (turn < -0.16f) {
                turn = -0.16f;
            }
        } else {
            v->unk8 = x;
        }
        if (v->body.speed > 0.0f) {
            v->unk8 = dist * 0.97f + x * 0.03f;
        } else {
            v->unk8 = dist;
        }
        b->pos_next.x = point.x - v->unk8 * normal.x;
        b->pos_next.y = point.y - v->unk8 * normal.y;
        RR_bezier2Tangent(&p0, &p2, &p1, &tangent, t);
        tangent.x *= v->unkC;
        tangent.y *= v->unkC;
        tangent.x -= normal.x * turn * 0.36f;
        tangent.y -= normal.y * turn * 0.36f;
        b->euler_next.x = 0.0f;
        b->euler_next.y = 0.0f;
        b->euler_next.z = RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x));
    }
    RR_trafficFollowGround(v);
    RR_bodyStepDelta(b);
    RR_bodyClearForces(b);
    RR_vec3Copy(&v->body.axis_y, &v->unk31C);
    v->unk31C.z = 0.0f;
    RR_vec3Normalize(&v->unk31C);
    RR_sfxTraffic(v);
    if (v->unk336) {
        if (v->unk334 && v->unk0 == 4) {
            D_800A652C--;
            if (D_800A652C < 0) {
                D_800A652C = 0;
            }
        }
        v->unk334 = 0;
    }
}

// Sets up a vehicle's rigid body, at rest at the origin.
void RR_trafficBodyInit(Body *b) {
    b->params.mass = 2000.0f;
    b->params.unk4 = 1.0f;
    b->params.unk8 = 4.0f;
    b->params.inertia.x = 1400.0f;
    b->params.inertia.y = 1400.0f;
    b->params.inertia.z = 1400.0f;
    b->params.inv_inertia.x = 0.0007142857f;
    b->params.inv_inertia.y = 0.0007142857f;
    b->params.inv_inertia.z = 0.0007142857f;
    b->params.unk24 = 7;
    b->params.unk28 = 5.0f;
    b->params.spheres.count = 0;
    b->flags = 0;
    RR_vec3Zero(&b->pos);
    RR_vec3Zero(&b->vel);
    b->speed = 0.0f;
    RR_vec3Zero(&b->accel);
    RR_vec3Zero(&b->pos_next);
    RR_vec3Zero(&b->vel_next);
    b->speed_next = 0.0f;
    RR_vec3Zero(&b->ang_vel_next);
    RR_vec3Zero(&b->euler_next);
    b->axis_x_next.x = 1.0f;
    b->axis_x_next.y = 0.0f;
    b->axis_x_next.z = 0.0f;
    b->axis_z_next.x = 0.0f;
    b->axis_z_next.y = 0.0f;
    b->axis_z_next.z = 1.0f;
    b->axis_y_next.x = 0.0f;
    b->axis_y_next.y = 1.0f;
    b->axis_y_next.z = 0.0f;
    b->quat_next.x = 0.0f;
    b->quat_next.y = 0.0f;
    b->quat_next.z = 0.0f;
    b->quat_next.w = 1.0f;
    RR_vec3Zero(&b->force);
    RR_vec3Zero(&b->impulse);
    RR_vec3Zero(&b->euler);
    b->axis_x.x = 1.0f;
    b->axis_x.y = 0.0f;
    b->axis_x.z = 0.0f;
    b->axis_z.x = 0.0f;
    b->axis_z.y = 0.0f;
    b->axis_z.z = 1.0f;
    b->axis_y.x = 0.0f;
    b->axis_y.y = 1.0f;
    b->axis_y.z = 0.0f;
    b->quat.x = 0.0f;
    b->quat.y = 0.0f;
    b->quat.z = 0.0f;
    b->quat.w = 1.0f;
    RR_vec3Zero(&b->ang_vel);
    RR_vec3Zero(&b->ang_mom);
    RR_vec3Zero(&b->torque);
    RR_vec3Zero(&b->ang_impulse);
    RR_vec3Zero(&b->step);
    b->unk188 = 0;
}

// Sets up a vehicle of a kind.
void func_80077498(Traffic *v, s32 arg1, s32 kind) {
    f32 d;

    v->unk0 = kind;
    v->unk4 = arg1;
    v->unk8 = 0.0f;
    v->unkC = 1.0f;
    v->unk10 = 0.0f;
    v->unk14 = 0;
    v->unk18 = 0.0f;
    v->unk1C = 0.0f;
    v->unk20 = 0.0f;
    v->dist = 0.0f;
    v->unk28 = 0;
    v->unk2C = 3.0f;
    v->unk30 = 1.0f;
    v->unk34 = 3.0f;
    v->unk38 = 6.0f;
    v->unk3C = 1;
    v->unk40 = 1;
    RR_trafficBodyInit(&v->body);
    v->unk310.x = 0.0f;
    v->unk310.y = 0.0f;
    v->unk310.z = 1.0f;
    v->unk31C.x = 0.0f;
    v->unk31C.y = 1.0f;
    v->unk31C.z = 0.0f;
    v->unk328 = 0.0f;
    v->unk32C = 0.0f;
    if (kind == 4) {
        v->unk330 = 60.0f;
    } else {
        v->unk330 = 0.0f;
    }
    v->unk336 = 0;
    RR_objInit(&v->obj[0]);
    RR_objInit(&v->obj[1]);
    v->link[0].type = 4;
    v->link[0].owner = v;
    v->link[0].next = NULL;
    v->link[1].type = 4;
    v->link[1].owner = v;
    v->link[1].next = NULL;
    v->unk350 = -1;
    v->unk354 = -1;
    if (RR_randI(100) < 30) {
        d = RR_randF(100.0f);
        v->unk358 = d * d;
    } else {
        v->unk358 = -100.0f;
    }
}

// Puts a vehicle on the road at pos, driving along dir.
void func_800775E8(Traffic *v, Vec2f *pos, Vec2f *dir) {
    Body *b = &v->body;

    v->unk3C = 1;
    v->unk40 = 1;
    b->speed = 30.0f;
    b->speed_next = 30.0f;
    b->vel.x = dir->x * 30.0f;
    b->vel.y = dir->y * 30.0f;
    b->vel.z = 0.0f;
    RR_vec3Copy(&v->body.vel, &v->body.vel_next);
    func_80012A44(pos, (Vec2f *)&v->body.pos);
    b->pos.z = 0.0f;
    func_80012A44(pos, (Vec2f *)&v->body.pos_next);
    b->pos_next.z = 0.0f;
    v->unk10 = v->unkC;
    v->unk8 = v->unkC * 2.75f;
    v->unk31C.x = -dir->y;
    v->unk31C.y = dir->x;
    v->unk31C.z = 0.0f;
    b->axis_x.x = dir->x;
    b->axis_x.y = dir->y;
    b->axis_x.z = 0.0f;
    RR_vec3Copy(&v->unk31C, &v->body.axis_y);
    RR_vec3Copy(&v->unk310, &v->body.axis_z);
    RR_vec3Copy(&v->body.axis_x, &v->body.axis_x_next);
    RR_vec3Copy(&v->body.axis_y, &v->body.axis_y_next);
    RR_vec3Copy(&v->body.axis_z, &v->body.axis_z_next);
    b->euler.x = 0.0f;
    b->euler.y = 0.0f;
    b->euler.z = RR_angleWrap(RR_atan2Fast(dir->y, dir->x));
    RR_vec3Copy(&v->body.euler, &v->body.euler_next);
    RR_eulerToQuat(&v->body.euler, &v->body.quat);
    RR_eulerToQuat(&v->body.euler_next, &v->body.quat_next);
    v->unk32C = D_8009F260.unk0[0];
}
