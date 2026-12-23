// Bikes (0x80034F60 - 0x80037AB0): setting up a bike's rigid body and its two wheel contacts,
// gravity and drag, the wheel/ground forces, the rider getting on and off, and bike events.
#include "common.h"
#include "bike.h"

extern Racer D_800D8570[];
// Struct fields, not plain globals: RR_bikeEvent reads them after storing through k.
typedef struct BikeTune {
    f32 v;
} BikeTune;
extern BikeTune D_8009F4B8;
extern BikeTune D_8009F4BC;
extern s32 D_800A4FA0[];
extern f32 D_8009CBB0;

void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_bodyClearForces(Body *b);
void RR_bodyClearImpulses(Body *b);
s32 RR_bodyIntegrateLinear(Body *b);
void RR_bodyIntegrateAngular(Body *b);
s32 RR_bodyPredictLinear(Body *b);
void RR_bodyPredictAngular(Body *b);
void RR_bodyStepDelta(Body *b);
s32 RR_randI(s32 n);
void func_80065240(void *p);
void RR_objInit(Obj *o);
void func_80063654(HitInfo *p);
void func_80063668(HitInfo *p);
void func_8006526C(Bike *k);
void RR_bodyLoadParams(Body *b, s32 kind);
void func_80056144(s32 a, Bike *k);
void RR_bikeReset(Bike *k);
void RR_bikeRiderGetOff(Rider *r, Bike *k);
void func_80036218(Bike *k);
void func_80036B78(Bike *k);
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out);
f32 func_800458F0(f32 x, Vec3f *v, f32 mass);
f32 RR_bodyContactImpulse(Body *b, Vec3f *n, Vec3f *r, f32 k, u16 kind);
s32 func_800784B4(struct Inst *inst);
void func_800786A8(Vec3f *p, Vec3f *v, Vec3f *n, u16 surface, u16 a4);
void func_800565BC(Bike *k, f32 hit);

void RR_bikeBodyParams(Body *b, s32 kind) {
    b->params.mass = 40.0f;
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
    if (kind == 0) {
        b->params.spheres.count = 2;
        b->params.spheres.p[0].y = 0.0f;
        b->params.spheres.p[0].z = 0.0f;
        b->params.spheres.r[0] = 0.3f;
        b->params.spheres.p[1].y = 0.0f;
        b->params.spheres.r[1] = 0.25f;
        b->params.spheres.p[0].x = -0.01f;
        b->params.spheres.p[1].x = 0.22f;
        b->params.spheres.p[1].z = 0.32f;
    } else if (kind == 1) {
        b->params.spheres.count = 2;
        b->params.spheres.p[0].y = 0.0f;
        b->params.spheres.r[0] = 0.3f;
        b->params.spheres.p[1].y = 0.0f;
        b->params.spheres.r[1] = 0.25f;
        b->params.spheres.p[0].x = -0.06f;
        b->params.spheres.p[0].z = 0.08f;
        b->params.spheres.p[1].x = 0.11f;
        b->params.spheres.p[1].z = 0.42f;
    }
}

void RR_bikeBodyReset(Body *b, s32 kind) {
    RR_bikeBodyParams(b, kind);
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

void RR_bikeReset(Bike *k) {
    k->unk20 = 3;
    k->unk24 = 3;
    RR_bikeBodyReset(&k->body, k->kind);
    k->unk21C.x = 0.0f;
    k->unk21C.y = 0.0f;
    k->unk21C.z = 1.0f;
    k->unk228[0] = 0.0f;
    k->unk228[1] = 0.0f;
    RR_objInit(&k->wheel[0]);
    RR_objInit(&k->wheel[1]);
    k->unk308 = 0;
    k->unk310 = k->unk30C;
    k->unk314 = NULL;
    k->unk318 = 3.4028235e38f;
    k->unk31C = NULL;
    k->unk320 = 3.4028235e38f;
    RR_vec3Zero(&k->unk53C);
    k->unk548 = 30.0f;
    k->unk54C = 1.0f;
    k->unk550 = 0.0f;
    k->unk554 = 0.0f;
    k->unk558 = 0.0f;
    k->unk55C = 0.0f;
    k->unk568 = &D_800A5584[k->kind][1];
    k->unk56C = 0.2f;
    k->unk570 = 0;
    k->unk572 = 1;
    k->unk574 = 0;
    k->unk576 = 0;
    k->unk57A = 0;
    k->unk578 = 0;
    k->unk57C = 0;
    k->unk57E = 0;
    k->rider = NULL;
    k->unk598 = 2;
    k->unk59C = k;
    k->unk5A0 = 0;
    k->unk5A4 = 2;
    k->unk5A8 = k;
    k->unk5AC = 0;
    k->unk5B4 = 0;
    k->unk5B6 = 0;
    k->unk5B8 = -1;
    k->unk5C4 = 0.0f;
    k->unk5C8 = 0.0f;
    k->unk5CC = 0.0f;
    k->unk5D0 = 0;
    k->unk580 = 0;
    RR_vec3Zero(&k->unk5DC);
    func_80065240(k->unk538);
    k->unk538 = NULL;
}

void RR_bikeInit(Bike *k, s32 model, s32 a2) {
    k->unk0 = a2;
    k->racer = &D_800D8570[model];
    k->unk5D4 = 0;
    k->unk5D8 = 0.0f;
    k->unk5BC = NULL;
    k->unk538 = NULL;
    k->unk30C = 1100.0f;
    RR_bikeReset(k);
}

void func_80035354(Body *b) {
    b->params.spheres.count = 2;
    b->params.spheres.r[0] = 0.35f;
    b->params.spheres.r[1] = 0.35f;
    b->params.spheres.p[0].x = 0.04f;
    b->params.spheres.p[1].x = 0.04f;
}

void RR_bikeWheelContacts(Bike *k) {
    Body *b;
    Vec3f p;
    Vec3f q;
    Vec3f s;
    Vec3f n;
    Vec3f c;
    Vec3f d;
    f32 h0;
    f32 h1;
    f32 hit;
    f32 depth;

    b = &k->body;
    RR_vec3Copy(&k->body.pos, &p);
    p.x += b->axis_z.x * -0.6f;
    p.y += b->axis_z.y * -0.6f;
    p.z += b->axis_z.z * -0.6f;
    k->wheel[0].x = p.x * 4.0f;
    k->wheel[0].y = p.y * 4.0f;
    k->wheel[0].z = (p.z + b->params.unk8) * 4.0f;
    if (RR_objUpdateGround(&k->wheel[0])) {
        h0 = k->wheel[0].z * 0.25f - (p.z - 0.3f);
        k->unk308 = 0;
    } else {
        h0 = 0.0f - (p.z - 0.3f);
        k->unk308 = 1;
    }
    RR_vec3Copy(&b->pos, &q);
    q.x += b->axis_z.x * 0.6f;
    q.y += b->axis_z.y * 0.6f;
    q.z += b->axis_z.z * 0.6f;
    k->wheel[1].x = q.x * 4.0f;
    k->wheel[1].y = q.y * 4.0f;
    k->wheel[1].z = (q.z + b->params.unk8) * 4.0f;
    if (RR_objUpdateGround(&k->wheel[1])) {
        if (k->unk308) {
            h0 = 0.0f;
        }
        h1 = k->wheel[1].z * 0.25f - (q.z - 0.3f);
        k->unk308 = 0;
    } else if (k->unk308) {
        h1 = 0.0f - (q.z - 0.3f);
    } else {
        h1 = 0.0f;
    }
    hit = 0.0f;
    if (h0 > 0.15f) {
        f32 imp;

        RR_vec3Sub(&p, &b->pos, &d);
        RR_vec3Copy(&k->wheel[0].normal, &n);
        imp = RR_bodyContactImpulse(b, &n, &d, 0.85f, 0);
        hit = (hit < imp) ? imp : hit;
        RR_vec3Scale(&n, &s, imp);
        RR_vec3AddMaxLength(&b->impulse, &s, &b->impulse);
        RR_vec3Cross(&d, &s, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
        if (func_800784B4(k->inst)) {
            func_800786A8(&p, &b->vel, &n, k->wheel[0].surface, k->racer->unk26);
        }
    }
    if (h1 > 0.15f) {
        f32 imp;

        RR_vec3Sub(&q, &b->pos, &d);
        RR_vec3Copy(&k->wheel[1].normal, &n);
        imp = RR_bodyContactImpulse(b, &n, &d, 0.85f, 0);
        hit = (hit < imp) ? imp : hit;
        RR_vec3Scale(&n, &s, imp);
        RR_vec3AddMaxLength(&b->impulse, &s, &b->impulse);
        RR_vec3Cross(&d, &s, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
        if (func_800784B4(k->inst)) {
            func_800786A8(&q, &b->vel, &n, k->wheel[1].surface, k->racer->unk26);
        }
        k->unk580 = 1;
        func_80035354(b);
    }
    if (hit > 20.0f) {
        func_800565BC(k, hit);
    }
    if (h0 > 10.0f && h1 < 8.0f) {
        h0 = 0.0f;
    } else if (h1 > 10.0f && h0 < 8.0f) {
        h1 = 0.0f;
    }
    depth = (h0 > h1) ? h0 : h1;
    if (depth < -0.3f) {
        depth = 0.0f;
        k->unk24 = 3;
    } else if (k->unk20 == 3 && depth > 0.0f) {
        k->unk24 = 2;
    }
    if (depth < 0.15f) {
        depth *= 0.5f;
        b->pos.z += depth;
    } else {
        depth -= 0.15f;
        b->pos.z += depth;
    }
}

void RR_bikeWheelHeights(Bike *k) {
    Body *b;
    Vec3f p;
    Vec3f q;

    b = &k->body;
    RR_vec3Copy(&k->body.pos_next, &p);
    p.x += b->axis_z_next.x * -0.6f;
    p.y += b->axis_z_next.y * -0.6f;
    p.z += b->axis_z_next.z * -0.6f;
    k->wheel[0].x = p.x * 4.0f;
    k->wheel[0].y = p.y * 4.0f;
    k->wheel[0].z = (p.z + b->params.unk8) * 4.0f;
    RR_objUpdateGround(&k->wheel[0]);
    RR_vec3Copy(&k->wheel[0].normal, &k->unk21C);
    k->unk228[0] = k->wheel[0].z * 0.25f - (p.z - 0.3f);
    RR_vec3Copy(&k->body.pos_next, &q);
    q.x += b->axis_z_next.x * 0.6f;
    q.y += b->axis_z_next.y * 0.6f;
    q.z += b->axis_z_next.z * 0.6f;
    k->wheel[1].x = q.x * 4.0f;
    k->wheel[1].y = q.y * 4.0f;
    k->wheel[1].z = (q.z + b->params.unk8) * 4.0f;
    RR_objUpdateGround(&k->wheel[1]);
    k->unk228[1] = k->wheel[1].z * 0.25f - (q.z - 0.3f);
    if (k->unk228[0] > 8.0f && k->unk228[1] < 2.0f) {
        k->unk228[1] = k->unk228[0];
        k->wheel[0].unk18 = 0;
        k->wheel[0].prev_tri[0] = NULL;
        k->wheel[1].unk18 = 0;
        k->wheel[1].prev_tri[0] = NULL;
    } else if (k->unk228[1] > 8.0f && k->unk228[0] < 2.0f) {
        k->unk228[0] = k->unk228[1];
        k->wheel[0].unk18 = 0;
        k->wheel[0].prev_tri[0] = NULL;
        k->wheel[1].unk18 = 0;
        k->wheel[1].prev_tri[0] = NULL;
    }
}

// Wheel/ground forces: ground reaction and friction at the deeper contact (cancelling the downward
// force), then a spring force and its friction for each wheel within 0.3 of the ground.
void func_80035AF0(Bike *k) {
    Body *b;
    Vec3f n;
    Vec3f r;
    Vec3f v;
    Vec3f w;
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

    b = &k->body;
    if (k->unk228[0] > k->unk228[1]) {
        RR_vec3Copy(&k->wheel[0].normal, &n);
        r.x = k->wheel[0].x * 0.25f - k->body.pos_next.x;
        r.y = k->wheel[0].y * 0.25f - k->body.pos_next.y;
        r.z = k->wheel[0].z * 0.25f - k->body.pos_next.z;
        mu = D_8009F2B0[k->wheel[0].surface].unk0[1] * D_8009F260.unk30[b->params.unk24];
        RR_vec3Copy(&k->body.vel_next, &v);
    } else {
        RR_vec3Copy(&k->wheel[1].normal, &n);
        r.x = k->wheel[1].x * 0.25f - k->body.pos_next.x;
        r.y = k->wheel[1].y * 0.25f - k->body.pos_next.y;
        r.z = k->wheel[1].z * 0.25f - k->body.pos_next.z;
        mu = D_8009F2B0[k->wheel[1].surface].unk0[1] * D_8009F260.unk30[b->params.unk24];
        RR_vec3Copy(&k->body.vel_next, &v);
    }
    RR_vec3Cross(&b->ang_vel_next, &r, &c);
    RR_vec3Add(&v, &c, &v);
    RR_vec3Cross(&b->torque, &r, &w);
    RR_vec3Reject(&v, &n, &v);
    RR_vec3Normalize(&v);
    im = b->params.mass * b->params.inv_inertia.y;
    rr = im * RR_vec3Dot(&r, &r);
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
    push.x = f * n.x;
    push.y = f * n.y;
    push.z = f * n.z;
    fric = D_8009F260.unk30[b->params.unk24] * f;
    RR_vec3Add(&b->force, &push, &b->force);
    RR_vec3Cross(&r, &push, &push_torque);
    RR_vec3Add(&b->torque, &push_torque, &b->torque);
    drag.x = -fric * v.x;
    drag.y = -fric * v.y;
    drag.z = -fric * v.z;
    RR_vec3Add(&b->force, &drag, &b->force);
    RR_vec3Cross(&r, &drag, &drag_torque);
    RR_vec3Add(&b->torque, &drag_torque, &b->torque);
    if (k->unk228[0] > -0.3f) {
        r.x = k->wheel[0].x * 0.25f - k->body.pos_next.x;
        r.y = k->wheel[0].y * 0.25f - k->body.pos_next.y;
        r.z = k->wheel[0].z * 0.25f - k->body.pos_next.z;
        f = func_800458F0(k->unk228[0], &k->wheel[0].normal, b->params.mass);
        RR_vec3Scale(&k->wheel[0].normal, &push, f);
        RR_vec3Cross(&r, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (f > 0.0f) {
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&k->wheel[0].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &r, &c);
            RR_vec3Add(&v, &c, &v);
            RR_vec3Reject(&v, &n, &v);
            RR_vec3Normalize(&v);
            fric = D_8009F2B0[k->wheel[0].surface].unk0[1] * D_8009F260.unk30[b->params.unk24] * f;
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&r, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
    if (k->unk228[1] > -0.3f) {
        r.x = k->wheel[1].x * 0.25f - k->body.pos_next.x;
        r.y = k->wheel[1].y * 0.25f - k->body.pos_next.y;
        r.z = k->wheel[1].z * 0.25f - k->body.pos_next.z;
        f = func_800458F0(k->unk228[1], &k->wheel[1].normal, b->params.mass);
        RR_vec3Scale(&k->wheel[1].normal, &push, f);
        RR_vec3Cross(&r, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (f > 0.0f) {
            RR_vec3Copy(&r, &r);
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&k->wheel[1].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &r, &c);
            RR_vec3Add(&v, &c, &v);
            RR_vec3Reject(&v, &n, &v);
            RR_vec3Normalize(&v);
            fric = D_8009F2B0[k->wheel[1].surface].unk0[1] * D_8009F260.unk30[b->params.unk24] * f;
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&r, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
}

// Wheel/ground forces with both wheels near the ground: shares the downward force between the two
// contacts so that it is cancelled without pitching the bike, then adds friction, a spring force
// for each wheel within 0.3 of the ground and that force's friction.
void func_80036218(Bike *k) {
    Body *b;
    Vec3f n[2];
    Vec3f r[2];
    Vec3f v[2];
    Vec3f w[2];
    Vec3f arm[2];
    Vec3f c[2];
    Vec3f push[2];
    Vec3f drag[2];
    Vec3f push_torque[2];
    Vec3f drag_torque[2];
    Vec3f side;
    Vec3f up;
    f32 speed[2];
    f32 f[2];
    f32 fric[2];
    f32 rr[2];
    f32 im;
    f32 load;
    f32 a0;
    f32 a1;
    f32 pitch;
    f32 den;
    f32 inv;
    s32 i;
    Obj *wheel;
    f32 *grip;
    f32 *mu;

    b = &k->body;
    if (k->unk228[0] < -0.15f || k->unk228[1] < -0.15f) {
        func_80035AF0(k);
        return;
    }
    RR_vec3Copy(&k->wheel[0].normal, &n[0]);
    r[0].x = k->wheel[0].x * 0.25f - k->body.pos_next.x;
    r[0].y = k->wheel[0].y * 0.25f - k->body.pos_next.y;
    r[0].z = k->wheel[0].z * 0.25f - k->body.pos_next.z;
    RR_vec3Copy(&k->body.vel_next, &v[0]);
    RR_vec3Cross(&k->body.axis_z_next, &n[0], &arm[0]);
    RR_vec3Scale(&arm[0], &arm[0], 0.6f);
    RR_vec3Copy(&k->wheel[1].normal, &n[1]);
    r[1].x = k->wheel[1].x * 0.25f - k->body.pos_next.x;
    r[1].y = k->wheel[1].y * 0.25f - k->body.pos_next.y;
    r[1].z = k->wheel[1].z * 0.25f - k->body.pos_next.z;
    RR_vec3Copy(&k->body.vel_next, &v[1]);
    RR_vec3Cross(&k->body.axis_z_next, &n[0], &arm[1]);
    RR_vec3Scale(&arm[1], &arm[1], -0.6f);
    RR_vec3Add(&n[0], &n[1], &up);
    RR_vec3Normalize(&up);
    RR_vec3Cross(&up, &k->body.axis_z_next, &side);
    RR_vec3Cross(&k->body.ang_vel_next, &r[0], &c[0]);
    RR_vec3Cross(&k->body.ang_vel_next, &r[1], &c[1]);
    RR_vec3Add(&v[0], &c[0], &v[0]);
    RR_vec3Add(&v[1], &c[1], &v[1]);
    RR_vec3Cross(&k->body.torque, &r[0], &w[0]);
    RR_vec3Cross(&k->body.torque, &r[1], &w[1]);
    RR_vec3Reject(&v[0], &n[0], &v[0]);
    RR_vec3Reject(&v[1], &n[1], &v[1]);
    im = b->params.mass * b->params.inv_inertia.y;
    rr[0] = im * RR_vec3Dot(&r[0], &r[0]);
    rr[1] = im * RR_vec3Dot(&r[1], &r[1]);
    speed[0] = RR_vec3Normalize(&v[0]);
    speed[1] = RR_vec3Normalize(&v[1]);
    load = -RR_vec3Dot(&k->body.force, &up);
    a0 = RR_vec3Dot(&arm[0], &side);
    a1 = RR_vec3Dot(&arm[1], &side);
    pitch = -RR_vec3Dot(&k->body.torque, &side);
    den = a1 - a0;
    if (den != 0.0f) {
        inv = 1.0f / den;
        f[0] = (a1 * load - pitch) * inv;
        f[1] = (pitch - a0 * load) * inv;
    } else {
        f[1] = f[0] = load * 0.5f;
    }
    for (i = 0; i < 2; i++) {
        if (f[i] < 0.0f) {
            f[i] = 0.0f;
        }
        fric[i] = D_8009F260.unk30[b->params.unk24] * f[i];
        push[i].x = f[i] * n[i].x;
        push[i].y = f[i] * n[i].y;
        push[i].z = f[i] * n[i].z;
        RR_vec3Add(&b->force, &push[i], &b->force);
        RR_vec3Cross(&r[i], &push[i], &push_torque[i]);
        RR_vec3Add(&b->torque, &push_torque[i], &b->torque);
        drag[i].x = -fric[i] * v[i].x;
        drag[i].y = -fric[i] * v[i].y;
        drag[i].z = -fric[i] * v[i].z;
        RR_vec3Add(&b->force, &drag[i], &b->force);
        RR_vec3Cross(&r[i], &drag[i], &drag_torque[i]);
        RR_vec3Add(&b->torque, &drag_torque[i], &b->torque);
    }
    for (i = 0; i < 2; i++) {
        if (k->unk228[i] > -0.3f) {
            r[i].x = k->wheel[i].x * 0.25f - k->body.pos_next.x;
            r[i].y = k->wheel[i].y * 0.25f - k->body.pos_next.y;
            r[i].z = k->wheel[i].z * 0.25f - k->body.pos_next.z;
            f[i] = func_800458F0(k->unk228[i], &k->wheel[i].normal, b->params.mass);
            RR_vec3Scale(&k->wheel[i].normal, &push[i], f[i]);
            RR_vec3Add(&b->force, &push[i], &b->force);
            RR_vec3Cross(&r[i], &push[i], &push_torque[i]);
            RR_vec3Add(&b->torque, &push_torque[i], &b->torque);
            if (f[i] > 0.0f) {
                wheel = &k->wheel[i];
                grip = &D_8009F2B0[wheel->surface].unk0[1];
                mu = &D_8009F260.unk30[b->params.unk24];
                fric[i] = *grip * *mu * f[i];
                RR_vec3Scale(&v[i], &drag[i], -fric[i]);
                RR_vec3Add(&b->force, &drag[i], &b->force);
                RR_vec3Cross(&r[i], &drag[i], &drag_torque[i]);
                RR_vec3Add(&b->torque, &drag_torque[i], &b->torque);
            }
        }
    }
}

void RR_bikeGravityDrag(Bike *k) {
    Body *b;
    Vec3f v;
    f32 len;
    f32 f;

    b = &k->body;
    if (k->unk57C == 0) {
        if (k->unk20 == 3) {
            b->force.z -= k->body.params.mass * D_8009F260.unk0[1];
        } else {
            b->force.z -= k->body.params.mass * D_8009F260.unk0[0];
            RR_vec3Copy(&k->body.vel_next, &v);
            len = RR_vec3Normalize(&v);
            f = (D_8009F260.unk0[2] * len + D_8009F260.unk0[3] * len * len);
            f *= b->params.unk28;
            b->force.x -= f * v.x;
            b->force.y -= f * v.y;
            b->force.z -= f * v.z;
            RR_vec3Copy(&k->body.ang_vel_next, &v);
            len = RR_vec3Normalize(&v);
            f = (D_8009F260.unk0[2] * len + D_8009F260.unk0[3] * len * len);
            f *= b->params.unk28;
            b->torque.x -= f * v.x;
            b->torque.y -= f * v.y;
            b->torque.z -= f * v.z;
        }
        if (k->unk20 != 3) {
            func_80036218(k);
        }
    }
}

void func_80036AD8(Bike *k, Rider *r) {
    Vec3f d;
    Vec3f c;

    if (r->unk818 == 0) {
        RR_vec3Sub(&k->body.pos_next, &r->body.pos_next, &d);
        RR_vec3Cross(&d, &k->body.impulse, &c);
        RR_vec3AddMaxLength(&k->body.impulse, &r->body.impulse, &r->body.impulse);
        RR_vec3AddMaxLength(&k->body.ang_impulse, &r->body.ang_impulse, &r->body.ang_impulse);
        RR_vec3AddMaxLength(&c, &r->body.ang_impulse, &r->body.ang_impulse);
    }
}

// Bike update for one step. With a rider on: throws him off if his speed and the bike's differ too much
// or unk310 ran out, otherwise the bike copies his body. Without one: integrates the bike's own
// body, wheel contacts and prediction. Then wheel heights, a torque that rights a leaning bike,
// and how it lies (unk5D0).
void func_80036B78(Bike *k) {
    Body *b;
    Rider *r;
    Vec3f lift;
    Vec3f d;
    Vec3f t;
    Vec3f c;
    AttackMove *data;
    f32 half;
    f32 f;
    f32 up;
    f32 pitch;
    f32 roll;

    b = &k->body;
    r = k->rider;
    half = 0.5f;
    if (k->unk57C) {
        RR_vec3Sub(&r->body.vel, &k->body.vel_next, &d);
        RR_vec3Scale(&r->body.axis_z, &t, RR_vec3Dot(&d, &r->body.axis_z) * half);
        RR_vec3Sub(&d, &t, &d);
        if (RR_vec3Normalize(&d) >= D_8009CBB0 * 20.0f) {
            k->unk57E = 1;
            RR_vec3Scale(&d, &d, k->body.params.mass * half * 20.0f);
            RR_vec3Add(&k->body.impulse, &d, &k->body.impulse);
            if (k->rider->unkA8.racer == NULL) {
                k->rider->unkA8.racer = k->racer;
                k->rider->unkA8.unkC = 0;
            }
        }
    }
    if (k->unk310 == 0.0f) {
        k->unk57E = 1;
    }
    if (k->unk57C) {
        if (k->unk57E) {
            RR_bikeRiderGetOff(k->rider, k);
        } else if (k->rider->unk100 != 8 && k->unk5CC <= 0.0f && k->unk5C8 <= 0.0f && k->rider->unk4DC <= 0.0f) {
            func_80063668(&k->rider->unkA8);
            func_80063668(&k->unk10);
        }
    }
    if (k->unk5C8 > 0.0f && k->unk5C4 > k->unk5C8) {
        k->unk5C8 = k->unk5C4 = 0.0f;
    } else if (k->unk5CC > 0.0f && k->unk5C4 > k->unk5CC) {
        k->unk5CC = k->unk5C4 = 0.0f;
    }
    if (k->unk57C && !k->unk57E) {
        RR_vec4Copy(&r->body.quat, &b->quat);
        RR_vec3Copy(&r->body.euler, &b->euler);
        RR_vec3Copy(&r->body.axis_x, &b->axis_x);
        RR_vec3Copy(&r->body.axis_z, &b->axis_z);
        RR_vec3Copy(&r->body.axis_y, &b->axis_y);
        RR_vec3Copy(&r->body.euler_next, &b->euler_next);
        RR_vec3Copy(&r->body.axis_x_next, &b->axis_x_next);
        RR_vec3Copy(&r->body.axis_z_next, &b->axis_z_next);
        RR_vec3Copy(&r->body.axis_y_next, &b->axis_y_next);
        RR_vec3Copy(&r->body.vel, &b->vel);
        RR_vec3Copy(&r->body.vel_next, &b->vel_next);
        RR_vec3Copy(&r->body.ang_vel, &b->ang_vel);
        RR_vec3Copy(&r->body.ang_vel_next, &b->ang_vel_next);
        b->pos.x = r->body.pos.x + half * (r->params.unk3C * r->body.axis_z.x) + r->params.unk34 * r->body.axis_x.x;
        b->pos.y = r->body.pos.y + half * (r->params.unk3C * r->body.axis_z.y) + r->params.unk34 * r->body.axis_x.y;
        b->pos.z = r->body.pos.z + half * (r->params.unk3C * r->body.axis_z.z) + r->params.unk34 * r->body.axis_x.z;
        b->pos_next.x = r->body.pos_next.x + half * (r->params.unk3C * r->body.axis_z_next.x) + r->params.unk34 * r->body.axis_x_next.x;
        b->pos_next.y = r->body.pos_next.y + half * (r->params.unk3C * r->body.axis_z_next.y) + r->params.unk34 * r->body.axis_x_next.y;
        b->pos_next.z = r->body.pos_next.z + half * (r->params.unk3C * r->body.axis_z_next.z) + r->params.unk34 * r->body.axis_x_next.z;
    } else {
        RR_bodyIntegrateLinear(b);
        RR_bodyIntegrateAngular(b);
        if (k->unk20 != 3 && b->speed < 2.0f) {
            f = 0.9f;
            RR_vec3Scale(&b->vel, &b->vel, f);
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, f);
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, f);
        } else {
            RR_vec3Scale(&b->vel, &b->vel, 0.99f);
        }
        if (k->unk20 == 3) {
            f = 0.99f;
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, f);
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, f);
            RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, f);
        } else {
            f = 0.98f;
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, f);
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, f);
            RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, f);
        }
    }
    if (k->unk310 < k->unk30C && k->unk57C) {
        k->unk310 += g_frame_dt * 25.0f;
    }
    if (k->unk5D8 > 0.0f) {
        k->unk5D8 -= g_frame_dt;
        if (k->unk5D8 <= 0.0f) {
            k->unk5D4 = 0;
            k->unk5D8 = 0.0f;
        }
    }
    RR_bodyClearImpulses(b);
    if (!k->unk57C) {
        RR_bikeWheelContacts(k);
        RR_vec3Scale(&b->axis_x, &lift, 0.24f);
        RR_vec3Add(&b->pos, &lift, &k->unk5DC);
        k->unk20 = k->unk24;
        if (k->unk20 == 3) {
            b->flags = 2;
        } else {
            b->flags &= ~2;
        }
        RR_bodyPredictLinear(b);
        RR_bodyPredictAngular(b);
    } else {
        RR_vec3Copy(&b->pos, &k->unk5DC);
    }
    data = k->unk568;
    if (data->unk4A) {
        if (k->unk558 >= data->unk14 - 0.1f) {
            func_8006526C(k);
        }
    } else if (data->unk48) {
        if (k->unk558 >= data->unk44) {
            func_8006526C(k);
        }
    } else if (k->unk570) {
        if (k->unk558 >= data->unk14 - 0.25f) {
            func_8006526C(k);
        }
    }
    RR_bodyStepDelta(b);
    RR_bodyClearForces(b);
    RR_bikeWheelHeights(k);
    if (!k->unk57C) {
        up = RR_vec3Dot(&k->wheel[1].normal, &b->axis_x_next);
        if (up > 0.0f) {
            if (up < 0.985f) {
                b->flags &= ~1;
            }
            if (up > 0.9f) {
                f = (1.0f - up) * 10.0f;
            } else {
                f = 1.0f;
            }
            RR_vec3Cross(&b->axis_x_next, &k->wheel[1].normal, &c);
            RR_vec3Scale(&c, &c, f * 72.0f);
            RR_vec3Add(&b->torque, &c, &b->torque);
        } else if (up < -0.0f) {
            if (up > -0.985f) {
                b->flags &= ~1;
            }
            RR_vec3Cross(&b->axis_x_next, &k->wheel[1].normal, &c);
            RR_vec3Scale(&c, &c, -64.0f);
            RR_vec3Add(&b->torque, &c, &b->torque);
        }
        if (b->flags & 1) {
            if (!k->unk580) {
                k->unk5D0 = 4;
            }
        } else if (b->flags & 2) {
            k->unk5D0 = 0;
        } else if (RR_vec3Dot(&b->axis_x_next, &b->ang_vel_next) > 3.15f) {
            k->unk5D0 = 0;
        } else if (k->unk5D0 < 1 || k->unk5D0 > 3) {
            roll = fabsf(RR_vec3Dot(&b->axis_z_next, &b->ang_vel_next));
            pitch = fabsf(RR_vec3Dot(&b->axis_y_next, &b->ang_vel_next));
            if (k->unk580 || roll < pitch) {
                k->unk5D0 = 3;
                if (!k->unk580) {
                    k->unk580 = 1;
                    func_80035354(b);
                }
            } else {
                k->unk5D0 = RR_randI(2) + 1;
            }
        }
    }
}

void func_800373F0(Rider *r, Bike *k) {
    f32 s;

    s = 1.0f / k->body.params.mass;
    RR_bikeBodyParams(&k->body, k->kind);
    s *= k->body.params.mass;
    k->body.params.spheres.count = 3;
    k->body.params.spheres.p[0].x = 0.0f;
    k->body.params.spheres.r[0] = 0.32f;
    k->body.params.spheres.p[0].y = 0.0f;
    k->body.params.spheres.p[0].z = 0.0f;
    k->body.params.spheres.p[1].x = 0.0f;
    k->body.params.spheres.p[1].z = 0.6f;
    k->body.params.spheres.p[1].y = 0.0f;
    k->body.params.spheres.p[2].x = 0.0f;
    k->body.params.spheres.r[1] = 0.3f;
    k->body.params.spheres.p[2].z = -0.6f;
    k->body.params.spheres.p[2].y = 0.0f;
    k->body.params.spheres.r[2] = 0.28f;
    RR_vec3Scale(&k->body.force, &k->body.force, s);
    RR_vec3Scale(&k->body.impulse, &k->body.impulse, s);
    RR_vec3Scale(&k->body.torque, &k->body.torque, s);
    RR_vec3Scale(&k->body.ang_impulse, &k->body.ang_impulse, s);
    s = 1.0f / r->body.params.mass;
    RR_bodyLoadParams(&r->body, r->unk0);
    s *= r->body.params.mass;
    RR_vec3Scale(&r->body.force, &r->body.force, s);
    RR_vec3Scale(&r->body.impulse, &r->body.impulse, s);
    RR_vec3Scale(&r->body.torque, &r->body.torque, s);
    RR_vec3Scale(&r->body.ang_impulse, &r->body.ang_impulse, s);
}

// The rider gets off: the bike gets its own mass back and the rider's spin. Not matching yet
// (register choice), attempt in nonmatching/bike.c. Its constants:
void RR_bikeRiderGetOff(Rider *r, Bike *k) {
    Vec3f off;
    Vec3f t;
    f32 h;
    f32 a;
    f32 half;
    s32 n;

    func_800373F0(r, k);
    k->rider->unk4F8 -= 19.0f;
    half = 0.5f;
    h = r->params.unk3C * half;
    a = r->params.unk34;
    off.x = h * r->body.axis_z.x + a * r->body.axis_x.x;
    off.y = h * r->body.axis_z.y + a * r->body.axis_x.y;
    off.z = h * r->body.axis_z.z + a * r->body.axis_x.z;
    RR_vec3Cross(&r->body.ang_vel, &off, &t);
    RR_vec3Add(&k->body.vel, &t, &k->body.vel);
    k->body.vel.x += k->body.impulse.x / k->body.params.mass;
    k->body.vel.y += k->body.impulse.y / k->body.params.mass;
    k->body.vel.z += k->body.impulse.z / k->body.params.mass;
    RR_vec3Copy(&k->body.vel, &k->body.vel_next);
    RR_vec3Copy(&r->body.ang_vel, &k->body.ang_vel);
    RR_vec3Copy(&k->body.ang_vel, &k->body.ang_vel_next);
    k->body.ang_mom.x = k->body.params.inertia.x * k->body.ang_vel.x;
    k->body.ang_mom.y = k->body.params.inertia.y * k->body.ang_vel.y;
    k->body.ang_mom.z = k->body.params.inertia.z * k->body.ang_vel.z;
    RR_vec3Add(&k->body.ang_impulse, &k->body.ang_mom, &k->body.ang_mom);
    k->body.ang_vel.x = k->body.ang_vel.x * k->body.params.inv_inertia.x;
    k->body.ang_vel.y = k->body.ang_vel.y * k->body.params.inv_inertia.y;
    k->body.ang_vel.z = k->body.ang_vel.z * k->body.params.inv_inertia.z;
    RR_vec4Copy(&r->body.quat, &k->body.quat);
    RR_vec4Copy(&r->body.quat_next, &k->body.quat_next);
    r->unk7F6 = 1;
    r->unk7F8 = 0;
    k->unk57C = 0;
    RR_bodyClearForces(&k->body);
    RR_bodyClearImpulses(&k->body);
    k->unk570 = 0;
    k->unk572 = 0;
    k->unk576 = 0;
    k->unk558 = 0.0f;
    k->unk55C = 0.0f;
    k->unk20 = 3;
    k->unk24 = 3;
    k->body.flags = 2;
    k->unk310 = 0.0f;
    if (k->racer->unk8 >= 0) {
        n = RR_randI(350) / 100;
        if (n == 0) {
            D_800A4FA0[k->racer->unk8] = 8;
        } else if (n == 1) {
            D_800A4FA0[k->racer->unk8] = 6;
        } else {
            D_800A4FA0[k->racer->unk8] = 7;
        }
    }
}

void RR_bikeRiderMergeMass(Rider *r, Bike *k) {
    f32 m;
    f32 total;

    m = r->body.params.mass;
    total = m + k->body.params.mass;
    r->body.params.mass = total;
    m = total / m;
    RR_vec3Scale(&r->body.params.inertia, &r->body.params.inertia, m);
    RR_vec3Scale(&r->body.params.inv_inertia, &r->body.params.inv_inertia, 1.0f / m);
    k->body.params.mass = r->body.params.mass;
    RR_vec3Copy(&r->body.params.inertia, &k->body.params.inertia);
    RR_vec3Copy(&r->body.params.inv_inertia, &k->body.params.inv_inertia);
}

void RR_bikeRiderGetOn(Rider *r, Bike *k) {
    r->unk7F8 = 1;
    r->bike = k;
    k->unk57C = 1;
    k->rider = r;
    k->unk57E = 0;
    func_80063654(&k->unk10);
    RR_bikeRiderMergeMass(r, k);
    RR_vec3Copy(&r->body.vel, &k->body.vel_next);
    func_80036B78(k);
}

s32 func_80037920(Bike *k, s32 n) {
    Rider *r = k->rider;

    if (r->unk838[n] < 4) {
        r->unk838[n] = r->unk838[n] + 1;
        k->unk5B0 = n;
        return 1;
    }
    return 0;
}

s32 RR_bikeEvent(Bike *k, s32 event) {
    s32 n = 0;
    s32 ok;

    switch (event) {
        case 1:
            k->unk5D4 = 1;
            k->unk5D8 = D_8009F4B8.v;
            break;
        case 2:
            k->unk5D4 = 2;
            k->unk5D8 = D_8009F4BC.v;
            break;
        case 3:
            k->rider->unk4F8 += 38.0f;
            if (k->rider->unk4F8 > k->rider->unk4FC) {
                k->rider->unk4F8 = k->rider->unk4FC;
            }
            break;
        case 11:
            n = 9;
            break;
        case 6:
            n = 4;
            break;
        case 7:
            n = 5;
            break;
        case 12:
            n = 10;
            break;
        case 16:
            n = 14;
            break;
        case 8:
            n = 6;
            break;
        case 5:
            n = 3;
            break;
        case 15:
            n = 13;
            break;
        case 10:
            n = 8;
            break;
        case 9:
            n = 7;
            break;
        case 14:
            n = 12;
            break;
        case 13:
            n = 11;
            break;
        case 4:
            n = 2;
            break;
    }
    if (n != 0) {
        ok = func_80037920(k, n);
    } else {
        ok = 1;
    }
    if (ok) {
        func_80056144(0, k);
    }
    return ok;
}
