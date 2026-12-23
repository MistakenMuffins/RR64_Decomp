// Rider physics (0x80037AC0 - 0x8003AD80, the first part of the original file that runs to
// 0x800415D4): engine torque, the rider's frame and contact points, the angular steps, the
// wheel spin states, the drive train and the rider's pitch/lean.
#include "common.h"
#include "include_asm.h"
#include "bike.h"

f32 RR_angleWrap(f32 a);
f32 RR_angleDiff(f32 a, f32 b);
f32 RR_atan2Fast(f32 y, f32 x);
f32 RR_minF(f32 a, f32 b);
f32 RR_clampF(f32 x, f32 min, f32 max);
s32 RR_randI(s32 n);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
f32 func_8003DEC4(Body *b, Vec3f *n, u16 kind);
f32 func_80037B24(Rider *r);
void func_80037C54(Rider *r, RiderPoint *p);
void func_800383A0(f32 *p, f32 lo, f32 lo_step, f32 hi, f32 hi_step);
void func_80039DFC(Rider *r, RiderPoint *p);
void func_8003A5F8(Rider *r);
void func_8003A6E8(Rider *r, f32 k);

f32 func_80037AC0(Rider *r) {
    f32 ret = 0.0f;
    f32 v = r->unk4F4;

    if (ret < v) {
        f32 max = r->unk24;
        if (max < v) {
            r->unk4F4 = max;
            v = max;
        }
        return r->unk20 * v / max;
    }
    if (r->point[0].unkC4) {
        ret = r->unk20 * 12.0f;
    }
    return ret;
}

// Not matching yet (two float registers swapped), attempts for these three in nonmatching/rider.c.
// Their constants:
const f32 D_80004474 = 1.0f;
const f32 D_80004478 = 1000.0f;
const f32 D_8000447C = 1.0f;
const f32 D_80004480 = -0.28f;
const f32 D_80004484 = 1.15f;
// func_80037C90's:
const f32 D_80004488 = 0.5f;
const f32 D_8000448C = -0.5f;
const f32 D_80004490 = -0.5f;
const f32 D_80004494 = 2.0f;
const f32 D_80004498 = 1.0f;
const f32 D_8000449C = 1.0f;
// func_800383A0's:
const f32 D_800044A0 = 0.5f;
const f32 D_800044A4 = 0.5f;
INCLUDE_ASM("asm/nonmatchings/rider", func_80037B24);

void func_80037C54(Rider *r, RiderPoint *p) {
    RR_vec3Cross(&p->unk98, &r->unkB8, &p->unkA4);
    RR_vec3Normalize(&p->unkA4);
}

// Rebuilds the rider's frame and contact points from the body. Not matching yet (scheduling of one
// move), attempt in nonmatching/rider.c.
INCLUDE_ASM("asm/nonmatchings/rider", func_80037C90);

// Moves *p into [lo, hi] by at most the two step sizes. Not matching yet (float register choice),
// attempt in nonmatching/rider.c.
INCLUDE_ASM("asm/nonmatchings/rider", func_800383A0);

// The rider version of RR_bodyIntegrateAngular (no "moving again" test, and some states never rest).
void RR_riderIntegrateAngular(Rider *r) {
    Body *b = &r->body;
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
    if (r->unk100 != 3 && r->unk100 != 6 && r->unk100 != 10 && r->unk100 != 9 &&
        b->speed < 0.375f && len < 0.75f && !(b->flags & 2)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= 1;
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

void func_80038994(Rider *r) {
    Body *b = &r->body;
    Vec4f spin;
    Vec4f dq;
    Vec3f w;
    Vec3f m;
    Vec3f c;
    f32 dt;
    f32 k;
    f32 n;
    f32 lim;
    f32 s;
    f32 len;
    f32 h;

    dt = g_frame_dt;
    b->ang_mom.x += dt * b->torque.x + b->ang_impulse.x;
    b->ang_mom.y += dt * b->torque.y + b->ang_impulse.y;
    b->ang_mom.z += dt * b->torque.z + b->ang_impulse.z;
    m.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    m.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    m.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = m.x * b->inv_inertia.x;
    w.y = m.y * b->inv_inertia.y;
    w.z = m.z * b->inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    RR_vec3Cross(&r->unkB8, &r->unkDC, &c);
    s = RR_vec3Dot(&b->ang_vel, &c);
    b->ang_vel.x -= s * c.x;
    b->ang_vel.y -= s * c.y;
    b->ang_vel.z -= s * c.z;
    k = RR_vec3Dot(&r->unkE8, &r->unkDC) / r->body.mass;
    n = RR_vec3Dot(&b->vel, &r->unkB8);
    lim = n * n * 0.125f;
    if (0.0f < k) {
        if (lim < k) {
            k = lim;
        }
    } else {
        lim = -lim;
        if (k < lim) {
            k = lim;
        }
    }
    if (1.0f < n) {
        s = k / n;
    } else {
        s = 0.0f;
        if (n < -0.375f) {
            r->point[1].unk24 = 3;
        }
    }
    b->ang_vel.x += s * c.x;
    b->ang_vel.y += s * c.y;
    b->ang_vel.z += s * c.z;
    w.x = RR_vec3Dot(&b->ang_vel, &b->axis_x);
    w.y = RR_vec3Dot(&b->ang_vel, &b->axis_y);
    w.z = RR_vec3Dot(&b->ang_vel, &b->axis_z);
    m.x = w.x * b->inertia.x;
    m.y = w.y * b->inertia.y;
    m.z = w.z * b->inertia.z;
    b->ang_mom.x = m.x * b->axis_x.x + m.y * b->axis_y.x + m.z * b->axis_z.x;
    b->ang_mom.y = m.x * b->axis_x.y + m.y * b->axis_y.y + m.z * b->axis_z.y;
    b->ang_mom.z = m.x * b->axis_x.z + m.y * b->axis_y.z + m.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & 2)) {
        RR_vec3Zero(&b->vel);
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= 1;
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

void func_80038E48(Rider *r) {
    Body *b = &r->body;
    Vec4f spin;
    Vec4f dq;
    Vec3f w;
    Vec3f m;
    Vec3f c;
    f32 k;
    f32 n;
    f32 lim;
    f32 s;
    f32 len;
    f32 h;
    f32 dt;

    RR_vec3Cross(&r->unkB8, &r->unkDC, &c);
    s = RR_vec3Dot(&b->ang_vel, &c);
    b->ang_vel.x -= s * c.x;
    b->ang_vel.y -= s * c.y;
    b->ang_vel.z -= s * c.z;
    k = RR_vec3Dot(&r->unkE8, &r->unkDC) / r->body.mass;
    n = RR_vec3Dot(&b->vel, &r->unkB8);
    lim = n * n * 0.125f;
    if (0.0f < k) {
        if (lim < k) {
            k = lim;
        }
    } else {
        lim = -lim;
        if (k < lim) {
            k = lim;
        }
    }
    if (1.0f < n) {
        s = k / n;
    } else {
        s = 0.0f;
        if (n < -0.375f) {
            r->point[1].unk24 = 3;
        }
    }
    b->ang_vel.x += s * c.x;
    b->ang_vel.y += s * c.y;
    b->ang_vel.z += s * c.z;
    w.x = RR_vec3Dot(&b->ang_vel, &b->axis_x);
    w.y = RR_vec3Dot(&b->ang_vel, &b->axis_y);
    w.z = RR_vec3Dot(&b->ang_vel, &b->axis_z);
    m.x = w.x * b->inertia.x;
    m.y = w.y * b->inertia.y;
    m.z = w.z * b->inertia.z;
    dt = g_frame_dt;
    b->ang_mom.x = m.x * b->axis_x.x + m.y * b->axis_y.x + m.z * b->axis_z.x;
    b->ang_mom.y = m.x * b->axis_x.y + m.y * b->axis_y.y + m.z * b->axis_z.y;
    b->ang_mom.z = m.x * b->axis_x.z + m.y * b->axis_y.z + m.z * b->axis_z.z;
    b->ang_mom.x += dt * b->torque.x + b->ang_impulse.x;
    b->ang_mom.y += dt * b->torque.y + b->ang_impulse.y;
    b->ang_mom.z += dt * b->torque.z + b->ang_impulse.z;
    m.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    m.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    m.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = m.x * b->inv_inertia.x;
    w.y = m.y * b->inv_inertia.y;
    w.z = m.z * b->inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & 2)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= 1;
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

void func_80039324(Rider *r) {
    Body *b = &r->body;
    Vec3f prev_ang_vel;
    Vec4f spin;
    Vec4f dq;
    Vec3f w;
    Vec3f m;
    Vec3f c;
    f32 dt;
    f32 k;
    f32 n;
    f32 lim;
    f32 len;
    f32 h;

    dt = g_frame_dt;
    b->ang_mom.x += dt * b->torque.x + b->ang_impulse.x;
    b->ang_mom.y += dt * b->torque.y + b->ang_impulse.y;
    b->ang_mom.z += dt * b->torque.z + b->ang_impulse.z;
    RR_vec3Copy(&b->ang_vel, &prev_ang_vel);
    m.x = RR_vec3Dot(&b->ang_mom, &b->axis_x);
    m.y = RR_vec3Dot(&b->ang_mom, &b->axis_y);
    m.z = RR_vec3Dot(&b->ang_mom, &b->axis_z);
    w.x = m.x * b->inv_inertia.x;
    w.y = m.y * b->inv_inertia.y;
    w.z = m.z * b->inv_inertia.z;
    b->ang_vel.x = w.x * b->axis_x.x + w.y * b->axis_y.x + w.z * b->axis_z.x;
    b->ang_vel.y = w.x * b->axis_x.y + w.y * b->axis_y.y + w.z * b->axis_z.y;
    b->ang_vel.z = w.x * b->axis_x.z + w.y * b->axis_y.z + w.z * b->axis_z.z;
    RR_vec3Cross(&r->unkB8, &r->unkDC, &c);
    k = RR_vec3Dot(&b->ang_vel, &c);
    b->ang_vel.x -= k * c.x;
    b->ang_vel.y -= k * c.y;
    b->ang_vel.z -= k * c.z;
    k = RR_vec3Dot(&r->unkE8, &r->unkDC) / r->body.mass;
    n = RR_vec3Dot(&b->vel, &r->unkB8);
    lim = n * n * 0.125f;
    if (0.0f < k) {
        if (lim < k) {
            k = lim;
        }
    } else {
        lim = -lim;
        if (k < lim) {
            k = lim;
        }
    }
    if (1.0f < n) {
        k = k / n;
    } else {
        k = 0.0f;
        if (n < -0.375f) {
            r->point[1].unk24 = 3;
        }
    }
    RR_clampF(k, 0.0f, 62.831856f);
    b->ang_vel.x += k * c.x;
    b->ang_vel.y += k * c.y;
    b->ang_vel.z += k * c.z;
    w.x = RR_vec3Dot(&b->ang_vel, &b->axis_x);
    w.y = RR_vec3Dot(&b->ang_vel, &b->axis_y);
    w.z = RR_vec3Dot(&b->ang_vel, &b->axis_z);
    m.x = w.x * b->inertia.x;
    m.y = w.y * b->inertia.y;
    m.z = w.z * b->inertia.z;
    b->ang_mom.x = m.x * b->axis_x.x + m.y * b->axis_y.x + m.z * b->axis_z.x;
    b->ang_mom.y = m.x * b->axis_x.y + m.y * b->axis_y.y + m.z * b->axis_z.y;
    b->ang_mom.z = m.x * b->axis_x.z + m.y * b->axis_y.z + m.z * b->axis_z.z;
    len = RR_vec3Length(&b->ang_vel);
    if (b->speed < 0.375f && len < 0.75f && !(b->flags & 2)) {
        RR_vec3Zero(&b->vel);
        b->speed = 0.0f;
        RR_vec3Zero(&b->ang_vel);
        RR_vec3Zero(&b->ang_mom);
        b->flags |= 1;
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

// Adds a contact point's force (unk8C, in its own axes) to the rider's accumulators.
void RR_riderPointAddForce(Rider *r, RiderPoint *p) {
    Body *b = &r->body;

    r->unkE8.x += r->unkB8.x * p->unk8C.x + p->unkA4.x * p->unk8C.y + p->unk98.x * p->unk8C.z;
    r->unkE8.y += r->unkB8.y * p->unk8C.x + p->unkA4.y * p->unk8C.y + p->unk98.y * p->unk8C.z;
    r->unkE8.z += r->unkB8.z * p->unk8C.x + p->unkA4.z * p->unk8C.y + p->unk98.z * p->unk8C.z;
    b->force.x += r->unkB8.x * p->unk8C.x + p->unkA4.x * p->unk8C.y + p->unk98.x * p->unk8C.z;
    b->force.y += r->unkB8.y * p->unk8C.x + p->unkA4.y * p->unk8C.y + p->unk98.y * p->unk8C.z;
    b->force.z += r->unkB8.z * p->unk8C.x + p->unkA4.z * p->unk8C.y + p->unk98.z * p->unk8C.z;
}

void RR_riderPointAddTorque(Rider *r, RiderPoint *p) {
    Body *b = &r->body;
    Vec3f t;

    RR_vec3Cross(&p->unk64, &p->unk98, &t);
    b->torque.x += p->unk8C.z * t.x;
    b->torque.y += p->unk8C.z * t.y;
    b->torque.z += p->unk8C.z * t.z;
    RR_vec3Cross(&p->unk64, &p->unkA4, &t);
    b->torque.x += p->unk8C.y * t.x;
    b->torque.y += p->unk8C.y * t.y;
    b->torque.z += p->unk8C.y * t.z;
    RR_vec3Cross(&p->unk64, &r->unkB8, &t);
    b->torque.x += p->unk8C.x * t.x;
    b->torque.y += p->unk8C.x * t.y;
    b->torque.z += p->unk8C.x * t.z;
}

void func_80039AAC(Rider *r, RiderPoint *p) {
    f32 target;
    f32 rate;
    f32 t;
    f32 ratio;

    if (p->unk0 == 1) {
        rate = func_80037AC0(r);
        target = 0.0f;
    } else {
        t = func_80037B24(r);
        ratio = r->unk4C * r->unk58[r->unk48C];
        target = r->unk494 * 0.10471976f / ratio;
        rate = ratio * fabsf(t);
        if (r->unk7F6) {
            rate = target = 0.0f;
        }
    }
    func_800383A0(&p->unk28, target, rate * g_frame_dt / p->unkC, 0.0f, 0.0f);
    p->unk30 = 0.0f;
}

void func_80039B84(Rider *r, RiderPoint *p) {
    p->unk28 = RR_vec3Dot(&r->body.vel_next, &r->unkB8) / (p->unk4 * r->unk98);
    p->unk30 = 0.0f;
}

void func_80039BD4(Rider *r, RiderPoint *p) {
    p->unk28 = RR_vec3Dot(&r->body.vel_next, &r->unkB8) / (p->unk4 * r->unk98);
    p->unk30 = 0.0f;
}

void func_80039C24(Rider *r, RiderPoint *p) {
    f32 target;
    f32 rate;
    f32 t;
    f32 ratio;
    f32 cur;

    p->unk30 = -p->unk8C.x * p->unk4 * 1.1f;
    cur = RR_vec3Dot(&r->body.vel_next, &r->unkB8) / (p->unk4 * r->unk98);
    if (p->unk0 == 1) {
        rate = func_80037AC0(r);
        target = 0.0f;
    } else {
        t = func_80037B24(r);
        ratio = r->unk4C * r->unk58[r->unk48C];
        target = r->unk494 * 0.10471976f / ratio;
        rate = ratio * fabsf(t);
        if (r->unk7F6) {
            rate = target = 0.0f;
        }
    }
    func_800383A0(&p->unk28, target, rate * g_frame_dt / p->unkC, cur, fabsf(p->unk30) * g_frame_dt / p->unkC);
    p->unk30 = 0.0f;
}

void func_80039D48(Rider *r, RiderPoint *p) {
    switch (p->unk20) {
        case 1:
            func_80039BD4(r, p);
            break;
        case 2:
            func_80039B84(r, p);
            break;
        case 4:
            func_80039AAC(r, p);
            break;
        case 3:
            func_80039C24(r, p);
            break;
    }
    if (p->unk28 < 0.0f) {
        p->unk28 = 0.0f;
    }
}

void func_80039DFC(Rider *r, RiderPoint *p) {
    f32 ratio;

    if (p->unkC4) {
        p->unkC0 += g_frame_dt;
    }
    RR_vec3Dot(&r->body.vel_next, &r->unkB8);
    ratio = p->unk4 * r->unk98;
    switch (p->unk24) {
        case 2:
            if (p->unk28 * ratio < 1.0f && 0.0f < r->unk4F4) {
                if (RR_vec3Length(&r->body.impulse) == 0.0f) {
                    p->unk28 = 0.0f;
                    p->unk24 = 1;
                }
            }
            break;
        case 1:
            if (p->unkC4 && 3.0f < p->unkC0) {
                p->unkC4 = 0;
                p->unkC0 = 0.0f;
            }
            if (0.375f < p->unk28 * (p->unk4 * r->unk98)) {
                p->unk24 = 2;
            }
            break;
        case 3:
            if (p->unk88 < 3.0f && p->unk28 * ratio < 1.5f) {
                if (0.0f < r->unk4F4) {
                    p->unk24 = 1;
                    p->unk28 = 0.0f;
                } else {
                    p->unk24 = 2;
                }
            }
            break;
    }
    p->unk20 = p->unk24;
    if (p->unk24 == 3) {
        p->unkB0 = 1.0f;
    } else if (p->unk24 != 2) {
        p->unkB0 = 0.0f;
    }
}

void func_80039FE8(RiderPoint *p) {
    p->unk24 = 3;
    p->unkB0 = 1.0f;
}

// Engine speed, the stall/restart timer, the drive state from the two points. Not matching yet
// (one jump threaded differently), attempt in nonmatching/rider.c. Its constants:
const f32 D_8000452C = 2.0f;
const f32 D_80004530 = 0.1f;
const f32 D_80004534 = 9.549296f;
const f32 D_80004538 = 0.05f;
const f32 D_8000453C = 1.0f;
const f32 D_80004540 = 1000.0f;
const f32 D_80004544 = 1.0f;
const f32 D_80004548 = 1000.0f;
const f32 D_8000454C = 1.0f;
const f32 D_80004550 = 1.0f;
const f32 D_80004554 = 0.2f;
const f32 D_80004558 = 1.0f;
INCLUDE_ASM("asm/nonmatchings/rider", func_8003A000);

void func_8003A550(Rider *r) {
    Body *b = &r->body;

    b->euler.y = r->unk4AC * 0.5f + b->euler.y * 0.5f;
}

void func_8003A578(Rider *r) {
    Body *b = &r->body;

    b->euler.y = r->unk4AC * 0.5f + b->euler.y * 0.5f;
    b->euler.z = RR_angleWrap(b->euler.z + RR_angleDiff(RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)), b->euler.z) * 0.2f);
}

void func_8003A5F8(Rider *r) {
    Body *b = &r->body;
    f32 h = r->unk4AC;
    f32 k = 0.5f;
    f32 t = 1.0f;
    f32 y = h * k - r->unk78;

    if (1.25f < r->unk4C8) {
        if (!(2.25f < r->unk4C8)) {
            t = r->unk4C8 - 1.25f;
        }
        y = RR_minF(b->euler.y - t * 0.05f, y);
    }
    b->euler.y = k * y + (1.0f - k) * b->euler.y;
    b->euler.z = RR_angleWrap(b->euler.z + RR_angleDiff(RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)), b->euler.z) * 0.2f);
}

void func_8003A6E8(Rider *r, f32 k) {
    Body *b = &r->body;

    b->euler.z = RR_angleWrap(b->euler.z + k * 0.25f * RR_angleDiff(RR_angleWrap(RR_atan2Fast(b->vel.y, b->vel.x)), b->euler.z));
}

void func_8003A758(Rider *r, f32 a, f32 b, f32 c) {
    Body *bd = &r->body;
    Vec3f va;
    Vec3f vb;
    Vec3f vc;
    f32 d;

    if (a < c && b < c) {
        if (c <= 0.15f) {
            c *= 0.5f;
        } else {
            c = c + 0.075f - 0.15f;
        }
        RR_vec3Scale(&r->unkC4, &vc, c / r->unkC4.z);
        RR_vec3Add(&r->point[0].unk40, &vc, &r->point[0].unk40);
        RR_vec3Add(&r->point[1].unk40, &vc, &r->point[1].unk40);
        RR_vec3Add(&r->unk53C, &vc, &r->unk53C);
        RR_vec3Add(&bd->pos, &vc, &bd->pos);
        return;
    }
    if (a <= 0.15f) {
        a *= 0.5f;
    } else {
        a = a + 0.075f - 0.15f;
    }
    if (b <= 0.15f) {
        b *= 0.5f;
    } else {
        b = b + 0.075f - 0.15f;
    }
    if (0.0f <= b && 0.0f <= a) {
        if (a < b) {
            a += (b - a) * 0.5f;
        } else if (b < a) {
            b += (a - b) * 0.5f;
        }
    }
    RR_vec3Scale(&r->unkC4, &va, a / r->unkC4.z);
    RR_vec3Scale(&r->unkC4, &vb, b / r->unkC4.z);
    RR_vec3Scale(&bd->axis_z, &vc, r->unk28);
    RR_vec3Add(&r->point[0].unk40, &va, &r->point[0].unk40);
    RR_vec3Add(&r->point[1].unk40, &vb, &r->point[1].unk40);
    RR_vec3Add(&r->unk53C, &vb, &r->unk53C);
    bd->pos.x = (r->point[0].unk40.x + r->unk53C.x) * 0.5f;
    bd->pos.y = (r->point[0].unk40.y + r->unk53C.y) * 0.5f;
    bd->pos.z = (r->point[0].unk40.z + r->unk53C.z) * 0.5f;
    RR_vec3Add(&bd->pos, &vc, &bd->pos);
    if (bd->axis_z.z != 0.0f) {
        r->unk55C = a / bd->axis_z.z;
        r->unk560 = b / bd->axis_z.z;
    } else {
        r->unk55C = 0.15f;
        r->unk560 = 0.15f;
    }
    if (0.0f < r->unk4C8 || (r->unk100 == 9 && r->body.euler.y < -r->unk78)) {
        func_8003A5F8(r);
        return;
    }
    if (r->point[0].unk20 == 4 || r->point[1].unk20 == 4) {
        return;
    }
    bd->euler.z = RR_angleWrap(RR_atan2Fast(r->point[0].unk40.y - r->point[1].unk40.y,
                                            r->point[0].unk40.x - r->point[1].unk40.x));
    d = sqrtf((r->point[0].unk40.x - r->point[1].unk40.x) * (r->point[0].unk40.x - r->point[1].unk40.x) +
              (r->point[0].unk40.y - r->point[1].unk40.y) * (r->point[0].unk40.y - r->point[1].unk40.y));
    bd->euler.y = -RR_angleWrap(RR_atan2Fast(r->point[0].unk40.z - r->point[1].unk40.z, d));
    if (r->unk100 == 2) {
        if (!r->unk81A && r->point[1].unkB4 < r->unk94 && r->point[0].unkB4 < r->unk94 &&
            r->point[1].unkB0 == 0.0f && r->point[0].unkB0 == 0.0f) {
            func_8003A6E8(r, 1.0f);
        }
        if (r->unk100 == 2) {
            bd->euler.x = RR_clampF(bd->euler.x, -1.4660766f, 1.4660766f);
        }
    }
}

void func_8003ABF8(Rider *r) {
    Body *b = &r->body;

    if (1.4660766f < b->euler_next.x) {
        b->euler_next.x = 1.4660766f;
    } else if (b->euler_next.x < -1.4660766f) {
        b->euler_next.x = -1.4660766f;
    } else {
        return;
    }
    RR_eulerToQuat(&b->euler_next, &b->quat_next);
    RR_quatToAxes(&b->quat_next, &b->axis_x_next, &b->axis_y_next, &b->axis_z_next);
}

void func_8003AC7C(Body *b, Vec3f *v, Vec3f *n, u16 kind) {
    f32 lv = RR_vec3Length(v);
    f32 ln = RR_vec3Length(n);
    f32 ke = b->mass * 0.5f * b->speed * b->speed;
    f32 e = lv * 0.5f * ln * lv * ln / func_8003DEC4(b, n, kind);

    if (ke < e) {
        RR_vec3Scale(v, v, sqrtf(ke / e));
    }
}
