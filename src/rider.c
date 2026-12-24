// Riders (0x80034F60 - 0x80037AB0): setting up a rider's rigid body and the ground under his feet and
// head, gravity and drag, the ground forces, getting on and off the bike, and rider events.
#include "common.h"
#include "bike.h"
#include "particle.h"

extern Racer D_800D8570[];
// Struct fields, not plain globals: RR_riderEvent reads them after storing through r.
typedef struct RiderTune {
    f32 v;
} RiderTune;
extern RiderTune D_8009F4B8;
extern RiderTune D_8009F4BC;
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
void func_80065240(PoolF *p);
void RR_objInit(Obj *o);
void func_80063654(HitInfo *p);
void func_80063668(HitInfo *p);
void func_8006526C(Rider *r);
void RR_bodyLoadParams(Body *b, s32 kind);
void func_80056144(s32 a, Rider *r);
void RR_riderReset(Rider *r);
void RR_bikeRiderGetOff(Bike *k, Rider *r);
void func_80036218(Rider *r);
void func_80036B78(Rider *r);
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out);
f32 func_800458F0(f32 x, Vec3f *v, f32 mass);
f32 RR_bodyContactImpulse(Body *b, Vec3f *n, Vec3f *r, f32 k, u16 kind);
void func_800565BC(Rider *r, f32 hit);

void RR_riderBodyParams(Body *b, s32 kind) {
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

void RR_riderBodyReset(Body *b, s32 kind) {
    RR_riderBodyParams(b, kind);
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

void RR_riderReset(Rider *r) {
    r->unk20 = 3;
    r->unk24 = 3;
    RR_riderBodyReset(&r->body, r->kind);
    r->unk21C.x = 0.0f;
    r->unk21C.y = 0.0f;
    r->unk21C.z = 1.0f;
    r->unk228[0] = 0.0f;
    r->unk228[1] = 0.0f;
    RR_objInit(&r->obj[0]);
    RR_objInit(&r->obj[1]);
    r->unk308 = 0;
    r->unk310 = r->unk30C;
    r->unk314 = NULL;
    r->unk318 = 3.4028235e38f;
    r->unk31C = NULL;
    r->unk320 = 3.4028235e38f;
    RR_vec3Zero(&r->unk53C);
    r->unk548 = 30.0f;
    r->unk54C = 1.0f;
    r->unk550 = 0.0f;
    r->unk554 = 0.0f;
    r->unk558 = 0.0f;
    r->unk55C = 0.0f;
    r->unk568 = &D_800A5584[r->kind][1];
    r->unk56C = 0.2f;
    r->unk570 = 0;
    r->unk572 = 1;
    r->unk574 = 0;
    r->unk576 = 0;
    r->unk57A = 0;
    r->unk578 = 0;
    r->unk57C = 0;
    r->unk57E = 0;
    r->bike = NULL;
    r->link[0].type = 2;
    r->link[0].owner = r;
    r->link[0].next = 0;
    r->link[1].type = 2;
    r->link[1].owner = r;
    r->link[1].next = 0;
    r->unk5B4 = 0;
    r->unk5B6 = 0;
    r->unk5B8 = -1;
    r->unk5C4 = 0.0f;
    r->unk5C8 = 0.0f;
    r->unk5CC = 0.0f;
    r->unk5D0 = 0;
    r->unk580 = 0;
    RR_vec3Zero(&r->unk5DC);
    func_80065240(r->unk538);
    r->unk538 = NULL;
}

void RR_riderInit(Rider *r, s32 model, s32 a2) {
    r->unk0 = a2;
    r->racer = &D_800D8570[model];
    r->unk5D4 = 0;
    r->unk5D8 = 0.0f;
    r->unk5BC = NULL;
    r->unk538 = NULL;
    r->unk30C = 1100.0f;
    RR_riderReset(r);
}

void func_80035354(Body *b) {
    b->params.spheres.count = 2;
    b->params.spheres.r[0] = 0.35f;
    b->params.spheres.r[1] = 0.35f;
    b->params.spheres.p[0].x = 0.04f;
    b->params.spheres.p[1].x = 0.04f;
}

void RR_riderGroundContacts(Rider *r) {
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

    b = &r->body;
    RR_vec3Copy(&r->body.pos, &p);
    p.x += b->axis_z.x * -0.6f;
    p.y += b->axis_z.y * -0.6f;
    p.z += b->axis_z.z * -0.6f;
    r->obj[0].x = p.x * 4.0f;
    r->obj[0].y = p.y * 4.0f;
    r->obj[0].z = (p.z + b->params.unk8) * 4.0f;
    if (RR_objUpdateGround(&r->obj[0])) {
        h0 = r->obj[0].z * 0.25f - (p.z - 0.3f);
        r->unk308 = 0;
    } else {
        h0 = 0.0f - (p.z - 0.3f);
        r->unk308 = 1;
    }
    RR_vec3Copy(&b->pos, &q);
    q.x += b->axis_z.x * 0.6f;
    q.y += b->axis_z.y * 0.6f;
    q.z += b->axis_z.z * 0.6f;
    r->obj[1].x = q.x * 4.0f;
    r->obj[1].y = q.y * 4.0f;
    r->obj[1].z = (q.z + b->params.unk8) * 4.0f;
    if (RR_objUpdateGround(&r->obj[1])) {
        if (r->unk308) {
            h0 = 0.0f;
        }
        h1 = r->obj[1].z * 0.25f - (q.z - 0.3f);
        r->unk308 = 0;
    } else if (r->unk308) {
        h1 = 0.0f - (q.z - 0.3f);
    } else {
        h1 = 0.0f;
    }
    hit = 0.0f;
    if (h0 > 0.15f) {
        f32 imp;

        RR_vec3Sub(&p, &b->pos, &d);
        RR_vec3Copy(&r->obj[0].normal, &n);
        imp = RR_bodyContactImpulse(b, &n, &d, 0.85f, 0);
        hit = (hit < imp) ? imp : hit;
        RR_vec3Scale(&n, &s, imp);
        RR_vec3AddMaxLength(&b->impulse, &s, &b->impulse);
        RR_vec3Cross(&d, &s, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
        if (func_800784B4(r->inst)) {
            func_800786A8(&p, &b->vel, &n, r->obj[0].surface, r->racer->unk26);
        }
    }
    if (h1 > 0.15f) {
        f32 imp;

        RR_vec3Sub(&q, &b->pos, &d);
        RR_vec3Copy(&r->obj[1].normal, &n);
        imp = RR_bodyContactImpulse(b, &n, &d, 0.85f, 0);
        hit = (hit < imp) ? imp : hit;
        RR_vec3Scale(&n, &s, imp);
        RR_vec3AddMaxLength(&b->impulse, &s, &b->impulse);
        RR_vec3Cross(&d, &s, &c);
        RR_vec3Scale(&c, &c, 0.25f);
        RR_vec3AddMaxLength(&b->ang_impulse, &c, &b->ang_impulse);
        if (func_800784B4(r->inst)) {
            func_800786A8(&q, &b->vel, &n, r->obj[1].surface, r->racer->unk26);
        }
        r->unk580 = 1;
        func_80035354(b);
    }
    if (hit > 20.0f) {
        func_800565BC(r, hit);
    }
    if (h0 > 10.0f && h1 < 8.0f) {
        h0 = 0.0f;
    } else if (h1 > 10.0f && h0 < 8.0f) {
        h1 = 0.0f;
    }
    depth = (h0 > h1) ? h0 : h1;
    if (depth < -0.3f) {
        depth = 0.0f;
        r->unk24 = 3;
    } else if (r->unk20 == 3 && depth > 0.0f) {
        r->unk24 = 2;
    }
    if (depth < 0.15f) {
        depth *= 0.5f;
        b->pos.z += depth;
    } else {
        depth -= 0.15f;
        b->pos.z += depth;
    }
}

void RR_riderGroundHeights(Rider *r) {
    Body *b;
    Vec3f p;
    Vec3f q;

    b = &r->body;
    RR_vec3Copy(&r->body.pos_next, &p);
    p.x += b->axis_z_next.x * -0.6f;
    p.y += b->axis_z_next.y * -0.6f;
    p.z += b->axis_z_next.z * -0.6f;
    r->obj[0].x = p.x * 4.0f;
    r->obj[0].y = p.y * 4.0f;
    r->obj[0].z = (p.z + b->params.unk8) * 4.0f;
    RR_objUpdateGround(&r->obj[0]);
    RR_vec3Copy(&r->obj[0].normal, &r->unk21C);
    r->unk228[0] = r->obj[0].z * 0.25f - (p.z - 0.3f);
    RR_vec3Copy(&r->body.pos_next, &q);
    q.x += b->axis_z_next.x * 0.6f;
    q.y += b->axis_z_next.y * 0.6f;
    q.z += b->axis_z_next.z * 0.6f;
    r->obj[1].x = q.x * 4.0f;
    r->obj[1].y = q.y * 4.0f;
    r->obj[1].z = (q.z + b->params.unk8) * 4.0f;
    RR_objUpdateGround(&r->obj[1]);
    r->unk228[1] = r->obj[1].z * 0.25f - (q.z - 0.3f);
    if (r->unk228[0] > 8.0f && r->unk228[1] < 2.0f) {
        r->unk228[1] = r->unk228[0];
        r->obj[0].unk18 = 0;
        r->obj[0].prev_tri[0] = NULL;
        r->obj[1].unk18 = 0;
        r->obj[1].prev_tri[0] = NULL;
    } else if (r->unk228[1] > 8.0f && r->unk228[0] < 2.0f) {
        r->unk228[0] = r->unk228[1];
        r->obj[0].unk18 = 0;
        r->obj[0].prev_tri[0] = NULL;
        r->obj[1].unk18 = 0;
        r->obj[1].prev_tri[0] = NULL;
    }
}

// Ground forces on a rider who is off the bike: ground reaction and friction at his deeper end
// (cancelling the downward force), then a spring force and its friction for each end (feet, head)
// within 0.3 of the ground.
void func_80035AF0(Rider *rd) {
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

    b = &rd->body;
    if (rd->unk228[0] > rd->unk228[1]) {
        RR_vec3Copy(&rd->obj[0].normal, &n);
        r.x = rd->obj[0].x * 0.25f - rd->body.pos_next.x;
        r.y = rd->obj[0].y * 0.25f - rd->body.pos_next.y;
        r.z = rd->obj[0].z * 0.25f - rd->body.pos_next.z;
        mu = g_surface_props[rd->obj[0].surface].unk0[1] * D_8009F260.unk30[b->params.unk24];
        RR_vec3Copy(&rd->body.vel_next, &v);
    } else {
        RR_vec3Copy(&rd->obj[1].normal, &n);
        r.x = rd->obj[1].x * 0.25f - rd->body.pos_next.x;
        r.y = rd->obj[1].y * 0.25f - rd->body.pos_next.y;
        r.z = rd->obj[1].z * 0.25f - rd->body.pos_next.z;
        mu = g_surface_props[rd->obj[1].surface].unk0[1] * D_8009F260.unk30[b->params.unk24];
        RR_vec3Copy(&rd->body.vel_next, &v);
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
    if (rd->unk228[0] > -0.3f) {
        r.x = rd->obj[0].x * 0.25f - rd->body.pos_next.x;
        r.y = rd->obj[0].y * 0.25f - rd->body.pos_next.y;
        r.z = rd->obj[0].z * 0.25f - rd->body.pos_next.z;
        f = func_800458F0(rd->unk228[0], &rd->obj[0].normal, b->params.mass);
        RR_vec3Scale(&rd->obj[0].normal, &push, f);
        RR_vec3Cross(&r, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (f > 0.0f) {
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&rd->obj[0].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &r, &c);
            RR_vec3Add(&v, &c, &v);
            RR_vec3Reject(&v, &n, &v);
            RR_vec3Normalize(&v);
            fric = g_surface_props[rd->obj[0].surface].unk0[1] * D_8009F260.unk30[b->params.unk24] * f;
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&r, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
    if (rd->unk228[1] > -0.3f) {
        r.x = rd->obj[1].x * 0.25f - rd->body.pos_next.x;
        r.y = rd->obj[1].y * 0.25f - rd->body.pos_next.y;
        r.z = rd->obj[1].z * 0.25f - rd->body.pos_next.z;
        f = func_800458F0(rd->unk228[1], &rd->obj[1].normal, b->params.mass);
        RR_vec3Scale(&rd->obj[1].normal, &push, f);
        RR_vec3Cross(&r, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (f > 0.0f) {
            RR_vec3Copy(&r, &r);
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&rd->obj[1].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &r, &c);
            RR_vec3Add(&v, &c, &v);
            RR_vec3Reject(&v, &n, &v);
            RR_vec3Normalize(&v);
            fric = g_surface_props[rd->obj[1].surface].unk0[1] * D_8009F260.unk30[b->params.unk24] * f;
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&r, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
}

// The same with feet and head both near the ground: shares the downward force between the two ends
// so that it is cancelled without pitching the body, then adds friction, a spring force for each
// end within 0.3 of the ground and that force's friction.
void func_80036218(Rider *rd) {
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

    b = &rd->body;
    if (rd->unk228[0] < -0.15f || rd->unk228[1] < -0.15f) {
        func_80035AF0(rd);
        return;
    }
    RR_vec3Copy(&rd->obj[0].normal, &n[0]);
    r[0].x = rd->obj[0].x * 0.25f - rd->body.pos_next.x;
    r[0].y = rd->obj[0].y * 0.25f - rd->body.pos_next.y;
    r[0].z = rd->obj[0].z * 0.25f - rd->body.pos_next.z;
    RR_vec3Copy(&rd->body.vel_next, &v[0]);
    RR_vec3Cross(&rd->body.axis_z_next, &n[0], &arm[0]);
    RR_vec3Scale(&arm[0], &arm[0], 0.6f);
    RR_vec3Copy(&rd->obj[1].normal, &n[1]);
    r[1].x = rd->obj[1].x * 0.25f - rd->body.pos_next.x;
    r[1].y = rd->obj[1].y * 0.25f - rd->body.pos_next.y;
    r[1].z = rd->obj[1].z * 0.25f - rd->body.pos_next.z;
    RR_vec3Copy(&rd->body.vel_next, &v[1]);
    RR_vec3Cross(&rd->body.axis_z_next, &n[0], &arm[1]);
    RR_vec3Scale(&arm[1], &arm[1], -0.6f);
    RR_vec3Add(&n[0], &n[1], &up);
    RR_vec3Normalize(&up);
    RR_vec3Cross(&up, &rd->body.axis_z_next, &side);
    RR_vec3Cross(&rd->body.ang_vel_next, &r[0], &c[0]);
    RR_vec3Cross(&rd->body.ang_vel_next, &r[1], &c[1]);
    RR_vec3Add(&v[0], &c[0], &v[0]);
    RR_vec3Add(&v[1], &c[1], &v[1]);
    RR_vec3Cross(&rd->body.torque, &r[0], &w[0]);
    RR_vec3Cross(&rd->body.torque, &r[1], &w[1]);
    RR_vec3Reject(&v[0], &n[0], &v[0]);
    RR_vec3Reject(&v[1], &n[1], &v[1]);
    im = b->params.mass * b->params.inv_inertia.y;
    rr[0] = im * RR_vec3Dot(&r[0], &r[0]);
    rr[1] = im * RR_vec3Dot(&r[1], &r[1]);
    speed[0] = RR_vec3Normalize(&v[0]);
    speed[1] = RR_vec3Normalize(&v[1]);
    load = -RR_vec3Dot(&rd->body.force, &up);
    a0 = RR_vec3Dot(&arm[0], &side);
    a1 = RR_vec3Dot(&arm[1], &side);
    pitch = -RR_vec3Dot(&rd->body.torque, &side);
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
        if (rd->unk228[i] > -0.3f) {
            r[i].x = rd->obj[i].x * 0.25f - rd->body.pos_next.x;
            r[i].y = rd->obj[i].y * 0.25f - rd->body.pos_next.y;
            r[i].z = rd->obj[i].z * 0.25f - rd->body.pos_next.z;
            f[i] = func_800458F0(rd->unk228[i], &rd->obj[i].normal, b->params.mass);
            RR_vec3Scale(&rd->obj[i].normal, &push[i], f[i]);
            RR_vec3Add(&b->force, &push[i], &b->force);
            RR_vec3Cross(&r[i], &push[i], &push_torque[i]);
            RR_vec3Add(&b->torque, &push_torque[i], &b->torque);
            if (f[i] > 0.0f) {
                wheel = &rd->obj[i];
                grip = &g_surface_props[wheel->surface].unk0[1];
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

void RR_riderGravityDrag(Rider *r) {
    Body *b;
    Vec3f v;
    f32 len;
    f32 f;

    b = &r->body;
    if (r->unk57C == 0) {
        if (r->unk20 == 3) {
            b->force.z -= r->body.params.mass * D_8009F260.unk0[1];
        } else {
            b->force.z -= r->body.params.mass * D_8009F260.unk0[0];
            RR_vec3Copy(&r->body.vel_next, &v);
            len = RR_vec3Normalize(&v);
            f = (D_8009F260.unk0[2] * len + D_8009F260.unk0[3] * len * len);
            f *= b->params.unk28;
            b->force.x -= f * v.x;
            b->force.y -= f * v.y;
            b->force.z -= f * v.z;
            RR_vec3Copy(&r->body.ang_vel_next, &v);
            len = RR_vec3Normalize(&v);
            f = (D_8009F260.unk0[2] * len + D_8009F260.unk0[3] * len * len);
            f *= b->params.unk28;
            b->torque.x -= f * v.x;
            b->torque.y -= f * v.y;
            b->torque.z -= f * v.z;
        }
        if (r->unk20 != 3) {
            func_80036218(r);
        }
    }
}

void func_80036AD8(Rider *r, Bike *k) {
    Vec3f d;
    Vec3f c;

    if (k->unk818 == 0) {
        RR_vec3Sub(&r->body.pos_next, &k->body.pos_next, &d);
        RR_vec3Cross(&d, &r->body.impulse, &c);
        RR_vec3AddMaxLength(&r->body.impulse, &k->body.impulse, &k->body.impulse);
        RR_vec3AddMaxLength(&r->body.ang_impulse, &k->body.ang_impulse, &k->body.ang_impulse);
        RR_vec3AddMaxLength(&c, &k->body.ang_impulse, &k->body.ang_impulse);
    }
}

// Rider update for one step. On the bike: throws him off if his speed and the bike's differ too much
// or unk310 ran out, otherwise he copies the bike's body. Off it: integrates his own body, ground
// contacts and prediction. Then the heights of his feet and head, a torque that turns him flat on
// his back or front, and how he falls or lies (unk5D0).
void func_80036B78(Rider *r) {
    Body *b;
    Bike *k;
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

    b = &r->body;
    k = r->bike;
    half = 0.5f;
    if (r->unk57C) {
        RR_vec3Sub(&k->body.vel, &r->body.vel_next, &d);
        RR_vec3Scale(&k->body.axis_z, &t, RR_vec3Dot(&d, &k->body.axis_z) * half);
        RR_vec3Sub(&d, &t, &d);
        if (RR_vec3Normalize(&d) >= D_8009CBB0 * 20.0f) {
            r->unk57E = 1;
            RR_vec3Scale(&d, &d, r->body.params.mass * half * 20.0f);
            RR_vec3Add(&r->body.impulse, &d, &r->body.impulse);
            if (r->bike->unkA8.racer == NULL) {
                r->bike->unkA8.racer = r->racer;
                r->bike->unkA8.unkC = 0;
            }
        }
    }
    if (r->unk310 == 0.0f) {
        r->unk57E = 1;
    }
    if (r->unk57C) {
        if (r->unk57E) {
            RR_bikeRiderGetOff(r->bike, r);
        } else if (r->bike->unk100 != 8 && r->unk5CC <= 0.0f && r->unk5C8 <= 0.0f && r->bike->unk4DC <= 0.0f) {
            func_80063668(&r->bike->unkA8);
            func_80063668(&r->unk10);
        }
    }
    if (r->unk5C8 > 0.0f && r->unk5C4 > r->unk5C8) {
        r->unk5C8 = r->unk5C4 = 0.0f;
    } else if (r->unk5CC > 0.0f && r->unk5C4 > r->unk5CC) {
        r->unk5CC = r->unk5C4 = 0.0f;
    }
    if (r->unk57C && !r->unk57E) {
        RR_vec4Copy(&k->body.quat, &b->quat);
        RR_vec3Copy(&k->body.euler, &b->euler);
        RR_vec3Copy(&k->body.axis_x, &b->axis_x);
        RR_vec3Copy(&k->body.axis_z, &b->axis_z);
        RR_vec3Copy(&k->body.axis_y, &b->axis_y);
        RR_vec3Copy(&k->body.euler_next, &b->euler_next);
        RR_vec3Copy(&k->body.axis_x_next, &b->axis_x_next);
        RR_vec3Copy(&k->body.axis_z_next, &b->axis_z_next);
        RR_vec3Copy(&k->body.axis_y_next, &b->axis_y_next);
        RR_vec3Copy(&k->body.vel, &b->vel);
        RR_vec3Copy(&k->body.vel_next, &b->vel_next);
        RR_vec3Copy(&k->body.ang_vel, &b->ang_vel);
        RR_vec3Copy(&k->body.ang_vel_next, &b->ang_vel_next);
        b->pos.x = k->body.pos.x + half * (k->params.unk3C * k->body.axis_z.x) + k->params.unk34 * k->body.axis_x.x;
        b->pos.y = k->body.pos.y + half * (k->params.unk3C * k->body.axis_z.y) + k->params.unk34 * k->body.axis_x.y;
        b->pos.z = k->body.pos.z + half * (k->params.unk3C * k->body.axis_z.z) + k->params.unk34 * k->body.axis_x.z;
        b->pos_next.x = k->body.pos_next.x + half * (k->params.unk3C * k->body.axis_z_next.x) + k->params.unk34 * k->body.axis_x_next.x;
        b->pos_next.y = k->body.pos_next.y + half * (k->params.unk3C * k->body.axis_z_next.y) + k->params.unk34 * k->body.axis_x_next.y;
        b->pos_next.z = k->body.pos_next.z + half * (k->params.unk3C * k->body.axis_z_next.z) + k->params.unk34 * k->body.axis_x_next.z;
    } else {
        RR_bodyIntegrateLinear(b);
        RR_bodyIntegrateAngular(b);
        if (r->unk20 != 3 && b->speed < 2.0f) {
            f = 0.9f;
            RR_vec3Scale(&b->vel, &b->vel, f);
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, f);
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, f);
        } else {
            RR_vec3Scale(&b->vel, &b->vel, 0.99f);
        }
        if (r->unk20 == 3) {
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
    if (r->unk310 < r->unk30C && r->unk57C) {
        r->unk310 += g_frame_dt * 25.0f;
    }
    if (r->unk5D8 > 0.0f) {
        r->unk5D8 -= g_frame_dt;
        if (r->unk5D8 <= 0.0f) {
            r->unk5D4 = 0;
            r->unk5D8 = 0.0f;
        }
    }
    RR_bodyClearImpulses(b);
    if (!r->unk57C) {
        RR_riderGroundContacts(r);
        RR_vec3Scale(&b->axis_x, &lift, 0.24f);
        RR_vec3Add(&b->pos, &lift, &r->unk5DC);
        r->unk20 = r->unk24;
        if (r->unk20 == 3) {
            b->flags = 2;
        } else {
            b->flags &= ~2;
        }
        RR_bodyPredictLinear(b);
        RR_bodyPredictAngular(b);
    } else {
        RR_vec3Copy(&b->pos, &r->unk5DC);
    }
    data = r->unk568;
    if (data->unk4A) {
        if (r->unk558 >= data->unk14 - 0.1f) {
            func_8006526C(r);
        }
    } else if (data->unk48) {
        if (r->unk558 >= data->unk44) {
            func_8006526C(r);
        }
    } else if (r->unk570) {
        if (r->unk558 >= data->unk14 - 0.25f) {
            func_8006526C(r);
        }
    }
    RR_bodyStepDelta(b);
    RR_bodyClearForces(b);
    RR_riderGroundHeights(r);
    if (!r->unk57C) {
        up = RR_vec3Dot(&r->obj[1].normal, &b->axis_x_next);
        if (up > 0.0f) {
            if (up < 0.985f) {
                b->flags &= ~1;
            }
            if (up > 0.9f) {
                f = (1.0f - up) * 10.0f;
            } else {
                f = 1.0f;
            }
            RR_vec3Cross(&b->axis_x_next, &r->obj[1].normal, &c);
            RR_vec3Scale(&c, &c, f * 72.0f);
            RR_vec3Add(&b->torque, &c, &b->torque);
        } else if (up < -0.0f) {
            if (up > -0.985f) {
                b->flags &= ~1;
            }
            RR_vec3Cross(&b->axis_x_next, &r->obj[1].normal, &c);
            RR_vec3Scale(&c, &c, -64.0f);
            RR_vec3Add(&b->torque, &c, &b->torque);
        }
        if (b->flags & 1) {
            if (!r->unk580) {
                r->unk5D0 = 4;
            }
        } else if (b->flags & 2) {
            r->unk5D0 = 0;
        } else if (RR_vec3Dot(&b->axis_x_next, &b->ang_vel_next) > 3.15f) {
            r->unk5D0 = 0;
        } else if (r->unk5D0 < 1 || r->unk5D0 > 3) {
            roll = fabsf(RR_vec3Dot(&b->axis_z_next, &b->ang_vel_next));
            pitch = fabsf(RR_vec3Dot(&b->axis_y_next, &b->ang_vel_next));
            if (r->unk580 || roll < pitch) {
                r->unk5D0 = 3;
                if (!r->unk580) {
                    r->unk580 = 1;
                    func_80035354(b);
                }
            } else {
                r->unk5D0 = RR_randI(2) + 1;
            }
        }
    }
}

void func_800373F0(Bike *k, Rider *r) {
    f32 s;

    s = 1.0f / r->body.params.mass;
    RR_riderBodyParams(&r->body, r->kind);
    s *= r->body.params.mass;
    r->body.params.spheres.count = 3;
    r->body.params.spheres.p[0].x = 0.0f;
    r->body.params.spheres.r[0] = 0.32f;
    r->body.params.spheres.p[0].y = 0.0f;
    r->body.params.spheres.p[0].z = 0.0f;
    r->body.params.spheres.p[1].x = 0.0f;
    r->body.params.spheres.p[1].z = 0.6f;
    r->body.params.spheres.p[1].y = 0.0f;
    r->body.params.spheres.p[2].x = 0.0f;
    r->body.params.spheres.r[1] = 0.3f;
    r->body.params.spheres.p[2].z = -0.6f;
    r->body.params.spheres.p[2].y = 0.0f;
    r->body.params.spheres.r[2] = 0.28f;
    RR_vec3Scale(&r->body.force, &r->body.force, s);
    RR_vec3Scale(&r->body.impulse, &r->body.impulse, s);
    RR_vec3Scale(&r->body.torque, &r->body.torque, s);
    RR_vec3Scale(&r->body.ang_impulse, &r->body.ang_impulse, s);
    s = 1.0f / k->body.params.mass;
    RR_bodyLoadParams(&k->body, k->unk0);
    s *= k->body.params.mass;
    RR_vec3Scale(&k->body.force, &k->body.force, s);
    RR_vec3Scale(&k->body.impulse, &k->body.impulse, s);
    RR_vec3Scale(&k->body.torque, &k->body.torque, s);
    RR_vec3Scale(&k->body.ang_impulse, &k->body.ang_impulse, s);
}

// The rider comes off: each gets its own mass back, and the rider gets the bike's spin.
void RR_bikeRiderGetOff(Bike *k, Rider *r) {
    Vec3f off;
    Vec3f t;
    f32 h;
    f32 a;
    f32 half;
    s32 n;

    func_800373F0(k, r);
    r->bike->unk4F8 -= 19.0f;
    half = 0.5f;
    h = k->params.unk3C * half;
    a = k->params.unk34;
    off.x = h * k->body.axis_z.x + a * k->body.axis_x.x;
    off.y = h * k->body.axis_z.y + a * k->body.axis_x.y;
    off.z = h * k->body.axis_z.z + a * k->body.axis_x.z;
    RR_vec3Cross(&k->body.ang_vel, &off, &t);
    RR_vec3Add(&r->body.vel, &t, &r->body.vel);
    r->body.vel.x += r->body.impulse.x / r->body.params.mass;
    r->body.vel.y += r->body.impulse.y / r->body.params.mass;
    r->body.vel.z += r->body.impulse.z / r->body.params.mass;
    RR_vec3Copy(&r->body.vel, &r->body.vel_next);
    RR_vec3Copy(&k->body.ang_vel, &r->body.ang_vel);
    RR_vec3Copy(&r->body.ang_vel, &r->body.ang_vel_next);
    r->body.ang_mom.x = r->body.params.inertia.x * r->body.ang_vel.x;
    r->body.ang_mom.y = r->body.params.inertia.y * r->body.ang_vel.y;
    r->body.ang_mom.z = r->body.params.inertia.z * r->body.ang_vel.z;
    RR_vec3Add(&r->body.ang_impulse, &r->body.ang_mom, &r->body.ang_mom);
    r->body.ang_vel.x = r->body.ang_vel.x * r->body.params.inv_inertia.x;
    r->body.ang_vel.y = r->body.ang_vel.y * r->body.params.inv_inertia.y;
    r->body.ang_vel.z = r->body.ang_vel.z * r->body.params.inv_inertia.z;
    RR_vec4Copy(&k->body.quat, &r->body.quat);
    RR_vec4Copy(&k->body.quat_next, &r->body.quat_next);
    k->unk7F6 = 1;
    k->unk7F8 = 0;
    r->unk57C = 0;
    RR_bodyClearForces(&r->body);
    RR_bodyClearImpulses(&r->body);
    r->unk570 = 0;
    r->unk572 = 0;
    r->unk576 = 0;
    r->unk558 = 0.0f;
    r->unk55C = 0.0f;
    r->unk20 = 3;
    r->unk24 = 3;
    r->body.flags = 2;
    r->unk310 = 0.0f;
    if (r->racer->unk8 >= 0) {
        n = RR_randI(350) / 100;
        if (n == 0) {
            D_800A4FA0[r->racer->unk8] = 8;
        } else if (n == 1) {
            D_800A4FA0[r->racer->unk8] = 6;
        } else {
            D_800A4FA0[r->racer->unk8] = 7;
        }
    }
}

void RR_bikeRiderMergeMass(Bike *k, Rider *r) {
    f32 m;
    f32 total;

    m = k->body.params.mass;
    total = m + r->body.params.mass;
    k->body.params.mass = total;
    m = total / m;
    RR_vec3Scale(&k->body.params.inertia, &k->body.params.inertia, m);
    RR_vec3Scale(&k->body.params.inv_inertia, &k->body.params.inv_inertia, 1.0f / m);
    r->body.params.mass = k->body.params.mass;
    RR_vec3Copy(&k->body.params.inertia, &r->body.params.inertia);
    RR_vec3Copy(&k->body.params.inv_inertia, &r->body.params.inv_inertia);
}

void RR_bikeRiderGetOn(Bike *k, Rider *r) {
    k->unk7F8 = 1;
    k->rider = r;
    r->unk57C = 1;
    r->bike = k;
    r->unk57E = 0;
    func_80063654(&r->unk10);
    RR_bikeRiderMergeMass(k, r);
    RR_vec3Copy(&k->body.vel, &r->body.vel_next);
    func_80036B78(r);
}

s32 func_80037920(Rider *r, s32 n) {
    Bike *k = r->bike;

    if (k->unk838[n] < 4) {
        k->unk838[n] = k->unk838[n] + 1;
        r->unk5B0 = n;
        return 1;
    }
    return 0;
}

s32 RR_riderEvent(Rider *r, s32 event) {
    s32 n = 0;
    s32 ok;

    switch (event) {
        case 1:
            r->unk5D4 = 1;
            r->unk5D8 = D_8009F4B8.v;
            break;
        case 2:
            r->unk5D4 = 2;
            r->unk5D8 = D_8009F4BC.v;
            break;
        case 3:
            r->bike->unk4F8 += 38.0f;
            if (r->bike->unk4F8 > r->bike->unk4FC) {
                r->bike->unk4F8 = r->bike->unk4FC;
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
        ok = func_80037920(r, n);
    } else {
        ok = 1;
    }
    if (ok) {
        func_80056144(0, r);
    }
    return ok;
}
