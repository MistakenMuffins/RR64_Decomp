// Bike contact forces (0x800415E0 - 0x8004602C, one original file).
#include "common.h"
#include "bike.h"
#include "obj.h"

f32 RR_bodyInertiaAbout(Body *b, Vec3f *n, u16 kind);
void RR_vec3Cross(Vec3f *a, Vec3f *b, Vec3f *out);
f32 func_800458F0(f32 x, Vec3f *v, f32 mass);
f32 func_80037AC0(Bike *k);
f32 func_8003DE40(Bike *k);
f32 func_8003D4F8(Bike *k, BikeWheel *p, f32 *force, f32 *limit);
void func_800415E0(Bike *k);
void func_80041F9C(Bike *k);
void func_80042BB8(Bike *k);
void func_80042F0C(Bike *k);
void func_80043220(Bike *k);
void func_80043774(Bike *k);
void func_8004377C(Bike *k);
void func_80043D70(Bike *k);
void func_80044358(Bike *k);
void func_80044964(Bike *k);
void func_80044BE0(Bike *k);
void func_80044E5C(Bike *k);
void func_80045188(Bike *k);
void func_80045960(Bike *k);
void func_80040FC0(Bike *k, BikeWheel *p);
void func_80039D48(Bike *k, BikeWheel *p);
void RR_bikeWheelAddForce(Bike *k, BikeWheel *p);
void RR_bikeWheelAddTorque(Bike *k, BikeWheel *p);
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out);
f32 RR_angleDiff(f32 a, f32 b);
f32 sqrtf(f32 x);
f32 RR_rand01(void);
f32 RR_maxF(f32 a, f32 b);
f32 func_8009C760(f32 x);
void func_80063B7C(Racer *r);
void func_8003F0E8(Bike *k);

// Contact forces for a bike down on one point (states 13 - 15: obj[2], obj[3] or obj[4]). Works out the
// normal force at that point and its friction, with some random extra when the surface has just
// changed, then pushes each of the three points that is in the ground back out.
void func_800415E0(Bike *k) {
    SurfaceInfo *surf = g_surface_props;
    Body *b = &k->body;
    Vec3f n, arm, v, tq, vxa, axn, c, push, drag, push_torque, drag_torque;
    f32 mu = 0.0f;
    f32 rough = 0.0f;
    f32 im, i, dn, dd, den, f, fric, d;

    if (k->unk100 == 14) {
        RR_vec3Copy(&k->obj[3].normal, &n);
        mu = surf[k->obj[3].surface].unk0[1] * D_8009F260.unk30[b->params.unk24];
        RR_vec3Copy(&k->unk50C, &arm);
        RR_vec3Copy(&k->body.vel_next, &v);
        if (k->unk5AC[3] != k->obj[3].surface) {
            rough = 0.8f;
        }
    } else if (k->unk100 == 15) {
        RR_vec3Copy(&k->obj[4].normal, &n);
        mu = surf[k->obj[4].surface].unk0[1] * D_8009F260.unk30[b->params.unk24];
        RR_vec3Copy(&k->unk518, &arm);
        RR_vec3Copy(&k->body.vel_next, &v);
        if (k->unk5AC[4] != k->obj[4].surface) {
            rough = 0.8f;
        }
    } else if (k->unk100 == 13) {
        RR_vec3Copy(&k->unkC4, &n);
        arm.x = -b->params.unk4 * k->unkC4.x;
        arm.y = -b->params.unk4 * k->unkC4.y;
        arm.z = -b->params.unk4 * k->unkC4.z;
        mu = surf[k->obj[2].surface].unk0[1] * D_8009F260.unk30[b->params.unk24];
        RR_vec3Copy(&k->body.vel_next, &v);
        if (k->unk5AC[2] != k->obj[2].surface) {
            rough = 0.8f;
        }
    }
    RR_vec3Cross(&b->ang_vel_next, &arm, &c);
    RR_vec3Add(&v, &c, &v);
    RR_vec3Cross(&b->torque, &arm, &tq);
    d = RR_vec3Dot(&v, &n);
    v.x -= d * n.x;
    v.y -= d * n.y;
    v.z -= d * n.z;
    RR_vec3Cross(&arm, &v, &vxa); // not used, in the ROM too
    RR_vec3Cross(&arm, &n, &axn);
    im = b->params.mass / RR_bodyInertiaAbout(b, &axn, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    dn = RR_vec3Dot(&arm, &n);
    dd = RR_vec3Dot(&arm, &arm);
    RR_vec3Normalize(&v);
    den = im * (dd - dn * dn) + 1.0f;
    f = -RR_vec3Dot(&b->force, &k->unkC4) - b->params.mass / i * RR_vec3Dot(&tq, &k->unkC4);
    if (den != 0.0f) {
        f /= den;
    }
    if (f < 0.0f) {
        f = 0.0f;
    }
    fric = mu * f;
    if (b->params.mass * b->speed_next < fabsf(fric * g_frame_dt)) {
        if (0.0f < fric) {
            fric = b->params.mass * b->speed_next * g_frame_rate;
        } else {
            fric = -b->params.mass * b->speed_next * g_frame_rate;
        }
    }
    if (RR_rand01() < rough) {
        if (b->speed < 10.0f) {
            rough *= b->speed * 0.1f;
        }
        fric *= rough * 10.0f;
    }
    RR_vec3Scale(&n, &push, f);
    RR_vec3Add(&b->force, &push, &b->force);
    RR_vec3Cross(&arm, &push, &push_torque);
    RR_vec3Add(&b->torque, &push_torque, &b->torque);
    RR_vec3Scale(&v, &drag, -fric);
    RR_vec3Add(&b->force, &drag, &b->force);
    RR_vec3Cross(&arm, &drag, &drag_torque);
    RR_vec3Add(&b->torque, &drag_torque, &b->torque);
    if (-0.3f < k->unk598[3]) {
        f = k->unk9C * func_800458F0(k->unk598[3], &k->obj[3].normal, b->params.mass);
        RR_vec3Scale(&k->obj[3].normal, &push, f);
        RR_vec3Cross(&k->unk50C, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (0.0f < f) {
            RR_vec3Copy(&k->unk50C, &arm);
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&k->obj[3].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &arm, &c);
            v.x += c.x;
            v.y += c.y;
            v.z += c.z;
            fric = mu * f;
            d = RR_vec3Dot(&v, &n);
            v.x -= d * n.x;
            v.y -= d * n.y;
            v.z -= d * n.z;
            RR_vec3Normalize(&v);
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
    if (-0.3f < k->unk598[4]) {
        f = k->unk9C * func_800458F0(k->unk598[4], &k->obj[4].normal, b->params.mass);
        RR_vec3Scale(&k->obj[4].normal, &push, f);
        RR_vec3Cross(&k->unk518, &push, &push_torque);
        RR_vec3Add(&b->force, &push, &b->force);
        RR_vec3Add(&b->torque, &push_torque, &b->torque);
        if (0.0f < f) {
            RR_vec3Copy(&k->unk518, &arm);
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&k->obj[4].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &arm, &c);
            v.x += c.x;
            v.y += c.y;
            v.z += c.z;
            fric = mu * f;
            d = RR_vec3Dot(&v, &n);
            v.x -= d * n.x;
            v.y -= d * n.y;
            v.z -= d * n.z;
            RR_vec3Normalize(&v);
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
    if (-0.3f < k->unk598[2]) {
        f = k->unk9C * func_800458F0(k->unk598[2], &k->obj[2].normal, b->params.mass);
        RR_vec3Scale(&k->obj[2].normal, &push, f);
        RR_vec3Add(&b->force, &push, &b->force);
        if (0.0f < f) {
            arm.x = -b->params.unk4 * k->unkC4.x;
            arm.y = -b->params.unk4 * k->unkC4.y;
            arm.z = -b->params.unk4 * k->unkC4.z;
            RR_vec3Copy(&b->vel_next, &v);
            RR_vec3Copy(&k->obj[2].normal, &n);
            RR_vec3Cross(&b->ang_vel_next, &arm, &c);
            v.x += c.x;
            v.y += c.y;
            v.z += c.z;
            fric = mu * f;
            d = RR_vec3Dot(&v, &n);
            v.x -= d * n.x;
            v.y -= d * n.y;
            v.z -= d * n.z;
            RR_vec3Normalize(&v);
            RR_vec3Scale(&v, &drag, -fric);
            RR_vec3Add(&b->force, &drag, &b->force);
            RR_vec3Cross(&arm, &drag, &drag_torque);
            RR_vec3Add(&b->torque, &drag_torque, &b->torque);
        }
    }
}

// Contact forces with both wheels gripping. Solves for the normal (unk8C.z) and sideways (unk8C.y)
// forces of both wheels, takes some of the drive off above speed 10, then checks grip: if a wheel
// slides, the normal forces are solved again with its friction in proportion. Forces above 100000
// are thrown away (and func_8003F0E8 called).
void func_80041F9C(Bike *k) {
    Body *b = &k->body;
    Vec3f a, c, d, e, g, h, lift, f0, f1;
    f32 force1, limit1, force0, limit0;
    f32 fx, fy, rhs1, rhs2, rhs3, a1, a2, b1, b2, c2, d2, n1, n2, ba;
    SurfaceInfo *surf = g_surface_props;
    f32 k0, k1, drive, t, brake, grip, f, c1, d1, c3, d3, rhs4, rhs5, p, m, det, inv;

    if (-0.3f < k->unk598[0]) {
        k0 = k->unk9C * func_800458F0(k->unk598[0], &k->wheel[0].unk98, k->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (k0 < 0.0f && 0.0f < k->unk4C8) {
        k0 = 0.0f;
    }
    if (-0.3f < k->unk598[1]) {
        k1 = k->unk9C * func_800458F0(k->unk598[1], &k->wheel[1].unk98, b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Cross(&k->wheel[0].unk64, &k->unkC4, &a);
    RR_vec3Cross(&k->wheel[0].unk64, &k->unkD0, &c);
    RR_vec3Cross(&k->wheel[0].unk64, &k->unkB8, &d);
    RR_vec3Cross(&k->wheel[1].unk64, &k->unkC4, &e);
    RR_vec3Cross(&k->wheel[1].unk64, &k->unkD0, &g);
    RR_vec3Cross(&k->wheel[1].unk64, &k->unkB8, &h);
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&e, &f1, k1);
    drive = func_80037AC0(k) / k->wheel[0].unk4;
    if (10.0f < b->speed) {
        t = (b->speed_next - 10.0f) * 0.01f;
        if (0.8f < t) {
            t = 0.8f;
        }
        t *= drive;
        drive -= t;
    } else {
        t = 0.0f;
    }
    RR_vec3Scale(&k->unkB8, &lift, -t);
    k->wheel[0].unk8C.x -= drive;
    k->wheel[0].unk30 = -drive * k->wheel[0].unk4;
    brake = func_8003DE40(k);
    k->wheel[1].unk8C.x += brake;
    k->wheel[1].unk30 = -brake * k->wheel[1].unk4;
    n1 = -RR_vec3Dot(&k->unkDC, &k->unkC4);
    rhs1 = -RR_vec3Dot(&b->force, &k->unkC4) + k0 + k1;
    n2 = -RR_vec3Dot(&k->unkDC, &k->unkD0);
    rhs4 = -RR_vec3Dot(&b->force, &k->unkD0);
    a1 = RR_vec3Dot(&a, &k->unkD0);
    b1 = RR_vec3Dot(&e, &k->unkD0);
    c1 = RR_vec3Dot(&d, &k->unkD0);
    rhs2 = (-k->wheel[0].unk8C.x * c1 - k->wheel[1].unk8C.x * RR_vec3Dot(&h, &k->unkD0)) * 0.5f - RR_vec3Dot(&b->torque, &k->unkD0) + RR_vec3Dot(&f0, &k->unkD0) + RR_vec3Dot(&f1, &k->unkD0);
    RR_bodyInertiaAbout(b, &k->unkD0, 1);
    a2 = RR_vec3Dot(&a, &k->unkB8);
    b2 = RR_vec3Dot(&e, &k->unkB8);
    c2 = RR_vec3Dot(&c, &k->unkB8);
    d2 = RR_vec3Dot(&g, &k->unkB8);
    rhs3 = -RR_vec3Dot(&b->torque, &k->unkB8) + RR_vec3Dot(&f0, &k->unkB8) + RR_vec3Dot(&f1, &k->unkB8);
    c3 = -a1;
    d3 = -b1;
    rhs5 = (-k->wheel[0].unk8C.x * -a2 - k->wheel[1].unk8C.x * -b2) * 0.5f - RR_vec3Dot(&b->torque, &k->unkC4);
    m = d2 * c3 - d3 * c2;
    p = a2 * b1 - a1 * b2;
    c1 = c3 - d3;
    ba = b1 - a1;
    det = n1 * p * c1 + n2 * m * ba;
    if (det != 0.0f) {
        inv = 1.0f / det;
        k->wheel[0].unk8C.z = (n2 * (rhs1 * b1 - rhs2) * m + n1 * (rhs4 * b1 * m + c1 * (rhs3 * b1 - rhs2 * b2) + b1 * rhs5 * (d2 - c2))) * inv;
        k->wheel[1].unk8C.z = (n2 * (rhs2 - a1 * rhs1) * m + n1 * (a1 * rhs4 * m + c1 * (rhs2 * a2 - a1 * rhs3) + a1 * rhs5 * (c2 - d2))) * inv;
        k->wheel[0].unk8C.y = (n2 * (d3 * rhs1 * p + ba * (rhs5 * d2 - rhs3 * d3) + rhs2 * d3 * (b2 - a2)) + n1 * (rhs5 - d3 * rhs4) * p) * inv;
        k->wheel[1].unk8C.y = (n2 * (a1 * rhs1 * p + ba * (c3 * rhs3 - rhs5 * c2) + rhs2 * c3 * (a2 - b2)) + n1 * (c3 * rhs4 - rhs5) * p) * inv;
    } else {
        k->wheel[1].unk8C.z = k->wheel[0].unk8C.z = rhs1 * 0.5f;
    }
    if (100000.0f < fabsf(k->wheel[0].unk8C.z) || 100000.0f < fabsf(k->wheel[1].unk8C.z)) {
        u16 flag = k->unk7F6;
        Racer *racer = k->racer;

        k->wheel[1].unk8C.z = k->wheel[0].unk8C.z = rhs1 * 0.5f;
        k->wheel[0].unk8C.y = 0.0f;
        k->wheel[1].unk8C.y = 0.0f;
        k->wheel[0].unk8C.x = 0.0f;
        k->wheel[1].unk8C.x = 0.0f;
        if (flag == 0) {
            func_80063B7C(racer);
            func_8003F0E8(k);
        }
    }
    grip = func_8003D4F8(k, &k->wheel[1], &force1, &limit1);
    func_8003D4F8(k, &k->wheel[0], &force0, &limit0);
    if (k->wheel[1].unk8C.z < 0.0f) {
        k->wheel[1].unk8C.x = k->wheel[1].unk8C.y = 0.0f;
    }
    if (k->wheel[0].unk8C.z < 0.0f) {
        k->wheel[0].unk8C.x = k->wheel[0].unk8C.y = 0.0f;
    }
    if (force1 > limit1) {
        fy = grip * k->wheel[1].unk8C.y / force1;
        fx = k->wheel[1].unk1C * surf[k->obj[1].surface].unk0[0] * k->wheel[1].unk8C.x / force1;
        c1 = b1 + RR_vec3Dot(&h, &k->unkD0) * fx;
        rhs4 = -RR_vec3Dot(&b->torque, &k->unkD0) + RR_vec3Dot(&f0, &k->unkD0) + RR_vec3Dot(&f1, &k->unkD0);
        d1 = a1;
        // Reusing drive for the 1.0f coefficients is inferred from the register the ROM uses.
        drive = 1.0f;
        det = c1 * drive - d1 * drive;
        if (det != 0.0f) {
            inv = 1.0f / det;
            k->wheel[0].unk8C.z = (c1 * rhs1 - rhs4) * inv;
            k->wheel[1].unk8C.z = (rhs4 - d1 * rhs1) * inv;
            force0 = fabsf(k->wheel[0].unk8C.y);
            limit0 = k->wheel[0].unk1C * RR_maxF(k->wheel[0].unk8C.z, k->wheel[1].unk8C.z) * surf[k->obj[0].surface].unk0[0];
            if (limit0 < 0.0f) {
                limit0 = 0.0f;
            }
            if (limit0 < force0) {
                k->wheel[0].unk8C.y /= force0;
                k->wheel[0].unk8C.y *= limit0;
            }
            k->wheel[1].unk8C.y = fy * k->wheel[1].unk8C.z;
            k->wheel[1].unk8C.x = fx * k->wheel[1].unk8C.z;
        }
    } else {
        limit0 = RR_maxF(limit0, k->wheel[0].unk1C * surf[k->obj[0].surface].unk0[0] * k->wheel[1].unk8C.z);
        if (limit0 < force0) {
            fy = k->wheel[0].unk1C * surf[k->obj[0].surface].unk0[0] * k->wheel[0].unk8C.y / force0;
            fx = k->wheel[0].unk1C * surf[k->obj[0].surface].unk0[0] * k->wheel[0].unk8C.x / force0;
            d1 = a1 + RR_vec3Dot(&d, &k->unkD0) * fx;
            rhs4 = -RR_vec3Dot(&b->torque, &k->unkD0) + RR_vec3Dot(&f0, &k->unkD0) + RR_vec3Dot(&f1, &k->unkD0);
            c1 = b1;
            drive = 1.0f;
            det = c1 * drive - d1 * drive;
            if (det != 0.0f) {
                inv = 1.0f / det;
                k->wheel[0].unk8C.z = (c1 * rhs1 - rhs4) * inv;
                k->wheel[1].unk8C.z = (rhs4 - d1 * rhs1) * inv;
                k->wheel[0].unk8C.y = fy * k->wheel[0].unk8C.z;
                k->wheel[0].unk8C.x = fx * k->wheel[0].unk8C.z;
            }
        }
    }
    if (100000.0f < RR_vec3Length(&k->wheel[0].unk8C) || 100000.0f < RR_vec3Length(&k->wheel[1].unk8C)) {
        Racer *racer;
        u16 flag;

        RR_vec3Zero(&k->wheel[0].unk8C);
        RR_vec3Zero(&k->wheel[1].unk8C);
        flag = k->unk7F6;
        racer = k->racer;
        if (flag == 0) {
            func_80063B7C(racer);
            func_8003F0E8(k);
        }
    }
    RR_vec3Add(&b->force, &lift, &b->force);
    f = -b->params.mass * RR_vec3Dot(&k->body.vel, &k->unkB8) * func_8009C760(k->unk504);
    b->force.x += f * k->unkDC.x;
    b->force.y += f * k->unkDC.y;
    b->force.z += f * k->unkDC.z;
    k->unkE8.x += f * k->unkDC.x;
    k->unkE8.y += f * k->unkDC.y;
    k->unkE8.z += f * k->unkDC.z;
}

void func_80042BB8(Bike *bk) {
    Body *b = &bk->body;
    Vec3f a, c, d, tc, f, g, m;
    f32 o0, o1;
    f32 k, i, x, dc, dd, dp, y, u, e, v, det, inv, t, q;

    RR_vec3Cross(&b->torque, &bk->wheel[1].unk64, &tc);
    RR_vec3Cross(&bk->wheel[1].unk64, &bk->unkC4, &a);
    RR_vec3Cross(&bk->wheel[1].unk64, &bk->unkD0, &c);
    RR_vec3Cross(&bk->wheel[1].unk64, &bk->unkB8, &d);
    if (-0.3f < bk->unk598[1]) {
        k = bk->unk9C * func_800458F0(bk->unk598[1], &bk->wheel[1].unk98, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &bk->wheel[1].unk64, &g);
    dc = RR_vec3Dot(&bk->wheel[1].unk64, &bk->unkC4);
    dd = RR_vec3Dot(&bk->wheel[1].unk64, &bk->unkD0);
    RR_vec3Dot(&bk->wheel[1].unk64, &bk->unkB8);
    dp = RR_vec3Dot(&bk->wheel[1].unk64, &bk->wheel[1].unk64);
    m.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    m.y = b->params.mass / RR_bodyInertiaAbout(b, &c, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    t = func_8003DE40(bk);
    bk->wheel[1].unk8C.x += t;
    bk->wheel[1].unk30 = -t * bk->wheel[1].unk4;
    x = RR_vec3Dot(&a, &bk->unkB8);
    y = RR_vec3Dot(&c, &bk->unkB8);
    u = -RR_vec3Dot(&b->torque, &bk->unkB8) + RR_vec3Dot(&f, &bk->unkB8);
    e = m.z * (dp - dc * dc) + 1.0f;
    q = -m.y * dc * dd;
    v = -RR_vec3Dot(&b->force, &bk->unkC4) - b->params.mass / i * RR_vec3Dot(&tc, &bk->unkC4) + k + b->params.mass / i * RR_vec3Dot(&g, &bk->unkC4);
    det = x * q - y * e;
    if (det != 0.0f) {
        inv = 1.0f / det;
        bk->wheel[1].unk8C.z = (q * u - y * v) * inv;
        bk->wheel[1].unk8C.y = (x * v - e * u) * inv;
    } else {
        bk->wheel[1].unk8C.z = u;
    }
    func_8003D4F8(bk, &bk->wheel[0], &o0, &o1);
    func_8003D4F8(bk, &bk->wheel[1], &o0, &o1);
}

void func_80042F0C(Bike *bk) {
    Body *b = &bk->body;
    Vec3f a, c, tc, f, g, m;
    f32 k, i, x, dc, dd, dp, y, u, e, v, det, inv, t, q;

    RR_vec3Cross(&b->torque, &bk->wheel[1].unk64, &tc);
    RR_vec3Cross(&bk->wheel[1].unk64, &bk->unkC4, &a);
    RR_vec3Cross(&bk->wheel[1].unk64, &bk->unkD0, &c);
    if (-0.3f < bk->unk598[1]) {
        k = bk->unk9C * func_800458F0(bk->unk598[1], &bk->wheel[1].unk98, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &bk->wheel[1].unk64, &g);
    dc = RR_vec3Dot(&bk->wheel[1].unk64, &bk->unkC4);
    dd = RR_vec3Dot(&bk->wheel[1].unk64, &bk->unkD0);
    RR_vec3Dot(&bk->wheel[1].unk64, &bk->unkB8);
    dp = RR_vec3Dot(&bk->wheel[1].unk64, &bk->wheel[1].unk64);
    m.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    m.y = b->params.mass / RR_bodyInertiaAbout(b, &c, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    t = func_8003DE40(bk);
    bk->wheel[1].unk8C.x += t;
    bk->wheel[1].unk30 = -t * bk->wheel[1].unk4;
    x = RR_vec3Dot(&a, &bk->unkB8);
    y = RR_vec3Dot(&c, &bk->unkB8);
    u = -RR_vec3Dot(&b->torque, &bk->unkB8) + RR_vec3Dot(&f, &bk->unkB8);
    e = m.z * (dp - dc * dc) + 1.0f;
    q = -m.y * dc * dd;
    v = -RR_vec3Dot(&b->force, &bk->unkC4) - b->params.mass / i * RR_vec3Dot(&tc, &bk->unkC4) + k + b->params.mass / i * RR_vec3Dot(&g, &bk->unkC4);
    det = x * q - y * e;
    if (det != 0.0f) {
        inv = 1.0f / det;
        bk->wheel[1].unk8C.z = (q * u - y * v) * inv;
        bk->wheel[1].unk8C.y = (x * v - e * u) * inv;
    } else {
        bk->wheel[1].unk8C.z = u;
    }
}

// Contact forces with only the front wheel gripping. Solves for its normal (unk8C.z), sideways
// (unk8C.y) and forward (unk8C.x) forces with Cramer's rule, then limits the forward force to what
// the drive gives.
void func_80043220(Bike *bk) {
    Body *b = &bk->body;
    Vec3f a, c, d, tc, f, g, m;
    f32 n, sum;
    f32 t, dd, k, i, x1, e, y1, q1, q3, q2, u, v, q4, inv, w, det, dp, db, dc, e2, zero;

    RR_vec3Cross(&b->torque, &bk->wheel[0].unk64, &tc);
    RR_vec3Cross(&bk->wheel[0].unk64, &bk->unkC4, &a);
    RR_vec3Cross(&bk->wheel[0].unk64, &bk->unkD0, &c);
    RR_vec3Cross(&bk->wheel[0].unk64, &bk->unkB8, &d);
    if (-0.3f < bk->unk598[0]) {
        k = bk->unk9C * func_800458F0(bk->unk598[0], &bk->wheel[0].unk98, bk->body.params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &bk->wheel[0].unk64, &g);
    dc = RR_vec3Dot(&bk->wheel[0].unk64, &bk->unkC4);
    dd = RR_vec3Dot(&bk->wheel[0].unk64, &bk->unkD0);
    db = RR_vec3Dot(&bk->wheel[0].unk64, &bk->unkB8);
    dp = RR_vec3Dot(&bk->wheel[0].unk64, &bk->wheel[0].unk64);
    m.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    m.y = b->params.mass / RR_bodyInertiaAbout(b, &c, 1);
    m.x = b->params.mass / RR_bodyInertiaAbout(b, &d, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    t = func_80037AC0(bk) / bk->wheel[0].unk4;
    zero = 0.0f;
    x1 = RR_vec3Dot(&a, &bk->unkB8);
    y1 = RR_vec3Dot(&c, &bk->unkB8);
    u = -RR_vec3Dot(&b->torque, &bk->unkB8) + RR_vec3Dot(&f, &bk->unkB8);
    e = m.z * (dp - dc * dc) + 1.0f;
    q1 = -m.y * dc * dd;
    q2 = -m.x * dc * db;
    v = -RR_vec3Dot(&b->force, &bk->unkC4) - b->params.mass / i * RR_vec3Dot(&tc, &bk->unkC4) + k + b->params.mass / i * RR_vec3Dot(&g, &bk->unkC4);
    q4 = -m.z * db * dc;
    q3 = -m.y * db * dd;
    e2 = m.x * (dp - db * db) + 1.0f;
    w = -RR_vec3Dot(&b->force, &bk->unkB8) - b->params.mass / i * RR_vec3Dot(&tc, &bk->unkB8) + b->params.mass / i * RR_vec3Dot(&g, &bk->unkB8);
    det = x1 * (q3 * q2 - q1 * e2) + e * (y1 * e2 - q3 * zero) + q4 * (q1 * zero - y1 * q2);
    if (det != 0.0f) {
        inv = 1.0f / det;
        sum = u * (q3 * q2 - q1 * e2);
        sum += v * (y1 * e2 - q3 * zero);
        sum += w * (q1 * zero - y1 * q2);
        n = sum;
        n *= inv;
        bk->wheel[0].unk8C.z = n;
        bk->wheel[0].unk8C.y = (u * (e * e2 - q2 * q4) + v * (q4 * zero - x1 * e2) + w * (x1 * q2 - e * zero)) * inv;
        bk->wheel[0].unk8C.x = (u * (q1 * q4 - e * q3) + v * (x1 * q3 - y1 * q4) + w * (e * y1 - x1 * q1)) * inv;
    } else {
        bk->wheel[0].unk8C.z = v;
        bk->wheel[0].unk8C.x = bk->wheel[0].unk8C.y = 0.0f;
    }
    if (t < bk->wheel[0].unk8C.x) {
        bk->wheel[0].unk8C.x = t;
    } else if (bk->wheel[0].unk8C.x < -t) {
        bk->wheel[0].unk8C.x = -t;
    }
    bk->wheel[0].unk30 = bk->wheel[0].unk8C.x * bk->wheel[0].unk4;
}

void func_80043774(Bike *k) {
}

void func_8004377C(Bike *k) {
    Body *b = &k->body;
    Vec3f a, c, q0, q1, u0, u1, f1, f0;
    f32 k0, k1, rhs, e0, e1, x, y, z, w, det, inv, s;

    RR_vec3Cross(&k->wheel[0].unk64, &k->unkC4, &a);
    RR_vec3Cross(&k->wheel[1].unk64, &k->unkC4, &c);
    if (-0.3f < k->unk598[0]) {
        k0 = k->unk9C * func_800458F0(k->unk598[0], &k->wheel[0].unk98, k->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (-0.3f < k->unk598[1]) {
        k1 = k->unk9C * func_800458F0(k->unk598[1], &k->wheel[1].unk98, b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&c, &f1, k1);
    u0.x = k->wheel[0].unk7C.x - k->wheel[0].unk28 * k->unk98 * k->wheel[0].unk4 * k->unkB8.x;
    u0.y = k->wheel[0].unk7C.y - k->wheel[0].unk28 * k->unk98 * k->wheel[0].unk4 * k->unkB8.y;
    u0.z = k->wheel[0].unk7C.z - k->wheel[0].unk28 * k->unk98 * k->wheel[0].unk4 * k->unkB8.z;
    RR_vec3Reject(&u0, &k->unkC4, &u0);
    RR_vec3Normalize(&u0);
    RR_vec3Cross(&k->wheel[0].unk64, &u0, &q0);
    u1.x = k->wheel[1].unk7C.x - k->wheel[1].unk28 * k->unk98 * k->wheel[1].unk4 * k->unkB8.x;
    u1.y = k->wheel[1].unk7C.y - k->wheel[1].unk28 * k->unk98 * k->wheel[1].unk4 * k->unkB8.y;
    u1.z = k->wheel[1].unk7C.z - k->wheel[1].unk28 * k->unk98 * k->wheel[1].unk4 * k->unkB8.z;
    RR_vec3Reject(&u1, &k->unkC4, &u1);
    RR_vec3Normalize(&u1);
    RR_vec3Cross(&k->wheel[1].unk64, &u1, &q1);
    rhs = -RR_vec3Dot(&b->force, &k->unkC4) + k1 + k0;
    e0 = RR_vec3Dot(&a, &k->unkD0) - g_surface_props[k->obj[0].surface].unk0[1] * k->wheel[0].unk18 * RR_vec3Dot(&q0, &k->unkD0);
    e1 = RR_vec3Dot(&c, &k->unkD0) - g_surface_props[k->obj[1].surface].unk0[1] * k->wheel[1].unk18 * RR_vec3Dot(&q1, &k->unkD0);
    x = RR_vec3Dot(&b->torque, &k->unkD0);
    y = RR_vec3Dot(&f1, &k->unkD0);
    z = RR_vec3Dot(&f0, &k->unkD0);
    w = -x + y + z;
    det = e1 - e0;
    if (det != 0.0f) {
        inv = 1.0f / det;
        k->wheel[0].unk8C.z = (e1 * rhs - w) * inv;
        k->wheel[1].unk8C.z = (w - e0 * rhs) * inv;
        if (100000.0f < fabsf(k->wheel[0].unk8C.z)) {
            k->wheel[0].unk8C.z = 100000.0f;
        }
        if (100000.0f < fabsf(k->wheel[1].unk8C.z)) {
            k->wheel[1].unk8C.z = 100000.0f;
        }
        w = g_surface_props[k->obj[0].surface].unk0[1] * k->wheel[0].unk18 * k->wheel[0].unk8C.z;
        if (k->obj[0].surface != k->unk5AC[0]) {
            s = fabsf(RR_vec3Dot(&k->wheel[0].unk7C, &k->unkD0));
            if (0.0f < s) {
                s /= k->wheel[0].unk88;
            }
            if (RR_rand01() < s) {
                if (b->speed < 10.0f) {
                    s *= b->speed * 0.1f;
                }
                w *= s * 10.0f;
            }
        }
        w = -w;
        k->wheel[0].unk8C.x += w * RR_vec3Dot(&u0, &k->unkB8);
        w *= RR_vec3Dot(&u0, &k->unkD0);
        k->wheel[0].unk8C.y += w;
        w = g_surface_props[k->obj[1].surface].unk0[1] * k->wheel[1].unk18 * k->wheel[1].unk8C.z;
        if (k->obj[1].surface != k->unk5AC[1]) {
            s = fabsf(RR_vec3Dot(&k->wheel[1].unk7C, &k->unkD0));
            if (0.0f < s) {
                s /= k->wheel[1].unk88;
            }
            if (RR_rand01() < s) {
                if (b->speed < 10.0f) {
                    s *= b->speed * 0.1f;
                }
                w *= s * 10.0f;
            }
        }
        w = -w;
        k->wheel[1].unk8C.x += w * RR_vec3Dot(&u1, &k->unkB8);
        w *= RR_vec3Dot(&u1, &k->unkD0);
        k->wheel[1].unk8C.y += w;
    } else {
        k->wheel[1].unk8C.z = k->wheel[0].unk8C.z = rhs * 0.5f;
    }
}

void func_80043D70(Bike *k) {
    Body *b = &k->body;
    Vec3f a, c, d, e, q1, u1, f1, f0;
    f32 k0, k1, drive, a1, a2, b1, rhs1, rhs2, b2, c1, c2, rhs3, det, inv, n;

    RR_vec3Cross(&k->wheel[0].unk64, &k->unkC4, &a);
    RR_vec3Cross(&k->wheel[0].unk64, &k->unkD0, &c);
    RR_vec3Cross(&k->wheel[0].unk64, &k->unkB8, &d);
    drive = func_80037AC0(k) / k->wheel[0].unk4;
    k->wheel[0].unk8C.x -= drive;
    k->wheel[0].unk30 = -drive * k->wheel[0].unk4;
    RR_vec3Cross(&k->wheel[1].unk64, &k->unkC4, &e);
    if (-0.3f < k->unk598[0]) {
        k0 = k->unk9C * func_800458F0(k->unk598[0], &k->wheel[0].unk98, k->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (-0.3f < k->unk598[1]) {
        k1 = k->unk9C * func_800458F0(k->unk598[1], &k->wheel[1].unk98, b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&e, &f1, k1);
    u1.x = k->wheel[1].unk7C.x - k->wheel[1].unk28 * k->wheel[1].unk4 * k->unk98 * k->unkB8.x;
    u1.y = k->wheel[1].unk7C.y - k->wheel[1].unk28 * k->wheel[1].unk4 * k->unk98 * k->unkB8.y;
    u1.z = k->wheel[1].unk7C.z - k->wheel[1].unk28 * k->wheel[1].unk4 * k->unk98 * k->unkB8.z;
    RR_vec3Reject(&u1, &k->unkC4, &u1);
    RR_vec3Normalize(&u1);
    RR_vec3Cross(&k->wheel[1].unk64, &u1, &q1);
    rhs1 = -RR_vec3Dot(&b->force, &k->unkC4) + k1 + k0;
    a1 = RR_vec3Dot(&a, &k->unkD0);
    b1 = RR_vec3Dot(&e, &k->unkD0) - g_surface_props[k->obj[1].surface].unk0[1] * k->wheel[1].unk18 * RR_vec3Dot(&q1, &k->unkD0);
    rhs2 = -RR_vec3Dot(&b->torque, &k->unkD0) - k->wheel[0].unk8C.x * RR_vec3Dot(&d, &k->unkD0) + RR_vec3Dot(&f1, &k->unkD0) + RR_vec3Dot(&f0, &k->unkD0);
    a2 = RR_vec3Dot(&a, &k->unkB8);
    b2 = RR_vec3Dot(&e, &k->unkB8) - g_surface_props[k->obj[1].surface].unk0[1] * k->wheel[1].unk18 * RR_vec3Dot(&q1, &k->unkB8);
    c2 = RR_vec3Dot(&c, &k->unkB8);
    rhs3 = -RR_vec3Dot(&b->torque, &k->unkB8) - k->wheel[0].unk8C.x * RR_vec3Dot(&d, &k->unkB8) + RR_vec3Dot(&f1, &k->unkB8) + RR_vec3Dot(&f0, &k->unkB8);
    c1 = 0.0f;
    det = b2 * c1 - b1 * c2 + a1 * c2 - a2 * c1;
    if (det != 0.0f) {
        inv = 1.0f / det;
        k->wheel[0].unk8C.z = (rhs1 * (b2 * c1 - b1 * c2) + rhs2 * c2 - rhs3 * c1) * inv;
        k->wheel[1].unk8C.z = (rhs1 * a1 * c2 - rhs1 * c1 * a2 - rhs2 * c2 + rhs3 * c1) * inv;
        k->wheel[0].unk8C.y = (rhs1 * (b1 * a2 - a1 * b2) + rhs2 * (b2 - a2) + rhs3 * (a1 - b1)) * inv;
        n = g_surface_props[k->obj[1].surface].unk0[1] * k->wheel[1].unk18 * k->wheel[1].unk8C.z;
        k0 = fabsf(RR_vec3Dot(&k->wheel[1].unk7C, &k->unkD0));
        if (0.0f < k0) {
            k0 /= k->wheel[1].unk88;
        }
        if (RR_rand01() < k0) {
            if (b->speed < 10.0f) {
                k0 *= b->speed * 0.1f;
            }
            n *= k0 * 10.0f;
        }
        n = -n;
        k->wheel[1].unk8C.x += n * RR_vec3Dot(&u1, &k->unkB8);
        n *= RR_vec3Dot(&u1, &k->unkD0);
        k->wheel[1].unk8C.y += n;
    } else {
        k->wheel[0].unk8C.y = 0.0f;
        k->wheel[1].unk8C.z = k->wheel[0].unk8C.z = rhs1 * 0.5f;
    }
}

void func_80044358(Bike *k) {
    Body *b = &k->body;
    Vec3f a, c, d, e, q0, u0, f1, f0;
    f32 k0, k1, drive, a1, a2, b1, rhs1, rhs2, b2, c1, c2, rhs3, det, inv, n;

    RR_vec3Cross(&k->wheel[1].unk64, &k->unkC4, &a);
    RR_vec3Cross(&k->wheel[1].unk64, &k->unkD0, &c);
    RR_vec3Cross(&k->wheel[1].unk64, &k->unkB8, &d);
    drive = func_8003DE40(k);
    k->wheel[1].unk8C.x += drive;
    k->wheel[1].unk30 = -drive * k->wheel[1].unk4;
    RR_vec3Cross(&k->wheel[0].unk64, &k->unkC4, &e);
    if (-0.3f < k->unk598[0]) {
        k0 = k->unk9C * func_800458F0(k->unk598[0], &k->wheel[0].unk98, k->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (k0 < 0.0f && 0.0f < k->unk4C8) {
        k0 = 0.0f;
    }
    if (-0.3f < k->unk598[1]) {
        k1 = k->unk9C * func_800458F0(k->unk598[1], &k->wheel[1].unk98, b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&e, &f0, k0);
    RR_vec3Scale(&a, &f1, k1);
    u0.x = k->wheel[0].unk7C.x - k->wheel[0].unk28 * k->unk98 * k->wheel[0].unk4 * k->unkB8.x;
    u0.y = k->wheel[0].unk7C.y - k->wheel[0].unk28 * k->unk98 * k->wheel[0].unk4 * k->unkB8.y;
    u0.z = k->wheel[0].unk7C.z - k->wheel[0].unk28 * k->unk98 * k->wheel[0].unk4 * k->unkB8.z;
    RR_vec3Reject(&u0, &k->unkC4, &u0);
    RR_vec3Normalize(&u0);
    RR_vec3Cross(&k->wheel[0].unk64, &u0, &q0);
    rhs1 = -RR_vec3Dot(&b->force, &k->unkC4) + k1 + k0;
    a1 = RR_vec3Dot(&a, &k->unkD0);
    b1 = RR_vec3Dot(&e, &k->unkD0) - g_surface_props[k->obj[0].surface].unk0[1] * k->wheel[0].unk18 * RR_vec3Dot(&q0, &k->unkD0);
    rhs2 = -RR_vec3Dot(&b->torque, &k->unkD0) - k->wheel[1].unk8C.x * RR_vec3Dot(&d, &k->unkD0) + RR_vec3Dot(&f1, &k->unkD0) + RR_vec3Dot(&f0, &k->unkD0);
    a2 = RR_vec3Dot(&a, &k->unkB8);
    b2 = RR_vec3Dot(&e, &k->unkB8) - g_surface_props[k->obj[0].surface].unk0[1] * k->wheel[0].unk18 * RR_vec3Dot(&q0, &k->unkB8);
    c2 = RR_vec3Dot(&c, &k->unkB8);
    rhs3 = -RR_vec3Dot(&b->torque, &k->unkB8) - k->wheel[1].unk8C.x * RR_vec3Dot(&d, &k->unkB8) + RR_vec3Dot(&f1, &k->unkB8) + RR_vec3Dot(&f0, &k->unkB8);
    c1 = 0.0f;
    det = b2 * c1 - b1 * c2 + a1 * c2 - a2 * c1;
    if (det != 0.0f) {
        inv = 1.0f / det;
        k->wheel[1].unk8C.z = (rhs1 * (b2 * c1 - b1 * c2) + rhs2 * c2 - rhs3 * c1) * inv;
        k->wheel[0].unk8C.z = (rhs1 * a1 * c2 - rhs1 * c1 * a2 - rhs2 * c2 + rhs3 * c1) * inv;
        k->wheel[1].unk8C.y = (rhs1 * (b1 * a2 - a1 * b2) + rhs2 * (b2 - a2) + rhs3 * (a1 - b1)) * inv;
        n = g_surface_props[k->obj[0].surface].unk0[1] * k->wheel[0].unk18 * k->wheel[0].unk8C.z;
        k1 = fabsf(RR_vec3Dot(&k->wheel[0].unk7C, &k->unkD0));
        if (0.0f < k1) {
            k1 /= k->wheel[0].unk88;
        }
        if (RR_rand01() < k1) {
            if (b->speed < 10.0f) {
                k1 *= b->speed * 0.1f;
            }
            n *= k1 * 10.0f;
        }
        n = -n;
        k->wheel[0].unk8C.x += n * RR_vec3Dot(&u0, &k->unkB8);
        n *= RR_vec3Dot(&u0, &k->unkD0);
        k->wheel[0].unk8C.y += n;
    } else {
        k->wheel[0].unk8C.y = 0.0f;
        k->wheel[0].unk8C.z = k->wheel[1].unk8C.z = rhs1 * 0.5f;
    }
}

void func_80044964(Bike *bk) {
    Body *b = &bk->body;
    Vec3f a, c, d, dir, e, f, g;
    f32 k, d0, d1, m, i1, den, v, e0, e1, e2, fr;

    RR_vec3Cross(&b->torque, &bk->wheel[0].unk64, &c);
    RR_vec3Cross(&bk->wheel[0].unk64, &bk->unkC4, &a);
    if (-0.3f < bk->unk598[0]) {
        k = bk->unk9C * func_800458F0(bk->unk598[0], &bk->wheel[0].unk98, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &bk->wheel[0].unk64, &g);
    d0 = RR_vec3Dot(&bk->wheel[0].unk64, &bk->unkC4);
    d1 = RR_vec3Dot(&bk->wheel[0].unk64, &bk->wheel[0].unk64);
    e.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    i1 = RR_bodyInertiaAbout(b, &b->torque, 1);
    den = e.z * (d1 - d0 * d0) + 1.0f;
    e0 = RR_vec3Dot(&b->force, &bk->unkC4);
    e1 = RR_vec3Dot(&c, &bk->unkC4);
    e2 = RR_vec3Dot(&g, &bk->unkC4);
    m = b->params.mass / i1;
    v = -e0 - m * e1 + k + m * e2;
    if (den != 0.0f) {
        bk->wheel[0].unk8C.z = v / den;
    } else {
        bk->wheel[0].unk8C.z = v;
    }
    fr = g_surface_props[bk->obj[0].surface].unk0[1] * bk->wheel[0].unk18 * bk->wheel[0].unk8C.z;
    RR_vec3Cross(&b->ang_vel, &bk->wheel[0].unk58, &d);
    RR_vec3Add(&d, &b->vel_next, &dir);
    RR_vec3Normalize(&dir);
    fr = -fr;
    bk->wheel[0].unk8C.x += fr * RR_vec3Dot(&dir, &bk->unkB8);
    bk->wheel[0].unk8C.y += fr * RR_vec3Dot(&dir, &bk->unkD0);
    bk->wheel[0].unk30 = bk->wheel[0].unk8C.x * bk->wheel[0].unk4;
}

void func_80044BE0(Bike *bk) {
    Body *b = &bk->body;
    Vec3f a, c, d, dir, e, f, g;
    f32 k, d0, d1, m, i1, den, v, e0, e1, e2, fr;

    RR_vec3Cross(&b->torque, &bk->wheel[1].unk64, &c);
    RR_vec3Cross(&bk->wheel[1].unk64, &bk->unkC4, &a);
    if (-0.3f < bk->unk598[1]) {
        k = bk->unk9C * func_800458F0(bk->unk598[1], &bk->wheel[1].unk98, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &bk->wheel[1].unk64, &g);
    d0 = RR_vec3Dot(&bk->wheel[1].unk64, &bk->unkC4);
    d1 = RR_vec3Dot(&bk->wheel[1].unk64, &bk->wheel[1].unk64);
    e.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    i1 = RR_bodyInertiaAbout(b, &b->torque, 1);
    den = e.z * (d1 - d0 * d0) + 1.0f;
    e0 = RR_vec3Dot(&b->force, &bk->unkC4);
    e1 = RR_vec3Dot(&c, &bk->unkC4);
    e2 = RR_vec3Dot(&g, &bk->unkC4);
    m = b->params.mass / i1;
    v = -e0 - m * e1 + k + m * e2;
    if (den != 0.0f) {
        bk->wheel[1].unk8C.z = v / den;
    } else {
        bk->wheel[1].unk8C.z = v;
    }
    fr = g_surface_props[bk->obj[1].surface].unk0[1] * bk->wheel[1].unk18 * bk->wheel[1].unk8C.z;
    RR_vec3Cross(&b->ang_vel, &bk->wheel[1].unk58, &d);
    RR_vec3Add(&d, &b->vel_next, &dir);
    RR_vec3Normalize(&dir);
    fr = -fr;
    bk->wheel[1].unk8C.x += fr * RR_vec3Dot(&dir, &bk->unkB8);
    bk->wheel[1].unk8C.y += fr * RR_vec3Dot(&dir, &bk->unkD0);
    bk->wheel[1].unk30 = bk->wheel[1].unk8C.x * bk->wheel[0].unk4; // wheel[0] in the ROM too
}

void func_80044E5C(Bike *k) {
    Body *b = &k->body;
    Vec3f c0, c1, s;
    f32 fn, d0, d1, dt, den, inv, t0, t1, drive, f, g;

    RR_vec3Scale(&k->unkD0, &s, 100.0f);
    RR_vec3Add(&b->torque, &s, &b->torque);
    RR_vec3Cross(&k->wheel[0].unk64, &k->unkC4, &c0);
    RR_vec3Cross(&k->wheel[1].unk64, &k->unkC4, &c1);
    fn = -RR_vec3Dot(&b->force, &k->unkC4);
    d0 = RR_vec3Dot(&c0, &k->unkD0);
    d1 = RR_vec3Dot(&c1, &k->unkD0);
    dt = -RR_vec3Dot(&b->torque, &k->unkD0);
    den = d1 - d0;
    if (den != 0.0f) {
        inv = 1.0f / den;
        k->wheel[0].unk8C.z = (d1 * fn - dt) * inv;
        k->wheel[1].unk8C.z = (dt - d0 * fn) * inv;
    }
    drive = func_80037AC0(k);
    t0 = drive / k->wheel[0].unk4;
    if (g_surface_props[k->obj[0].surface].unk0[0] * k->wheel[0].unk1C * k->wheel[0].unk8C.z < t0 || k->wheel[0].unkC4) {
        t0 = g_surface_props[k->obj[0].surface].unk0[1] * k->wheel[0].unk1C * k->wheel[0].unk8C.z;
        k->wheel[0].unk24 = 3;
    }
    t1 = func_8003DE40(k);
    f = g_surface_props[k->obj[1].surface].unk0[0] * k->wheel[1].unk1C * k->wheel[1].unk8C.z;
    if (f < t1) {
        t1 = f;
        k->wheel[1].unk24 = 3;
    }
    if (t1 <= t0) {
        k->wheel[0].unk24 = 1;
        k->wheel[1].unk24 = 1;
        RR_vec3Zero(&b->force);
        RR_vec3Zero(&b->torque);
        RR_vec3Zero(&k->wheel[0].unk8C);
        RR_vec3Zero(&k->wheel[1].unk8C);
    } else {
        RR_vec3Zero(&k->wheel[0].unk8C);
        RR_vec3Zero(&k->wheel[1].unk8C);
        g = RR_vec3Dot(&b->force, &k->unkB8) + t1 - t0;
        b->force.x = g * k->unkB8.x;
        b->force.y = g * k->unkB8.y;
        b->force.z = g * k->unkB8.z;
        k->wheel[0].unk24 = 2;
        k->wheel[1].unk24 = 2;
        RR_vec3Scale(&k->unkB8, &b->vel, 1.0f);
        RR_vec3Copy(&b->vel, &b->vel_next);
        RR_vec3Copy(&b->vel, &k->wheel[0].unk70);
        RR_vec3Copy(&b->vel, &k->wheel[0].unk7C);
        RR_vec3Copy(&b->vel, &k->wheel[1].unk70);
        RR_vec3Copy(&b->vel, &k->wheel[1].unk7C);
        b->speed = 1.0f;
        b->speed_next = 1.0f;
        k->wheel[0].unk88 = 1.0f;
        k->wheel[1].unk88 = 1.0f;
        k->body.flags &= ~1;
        k->wheel[0].unk28 = 1.0f / (k->wheel[0].unk4 * k->unk98);
        k->wheel[1].unk28 = 1.0f / (k->wheel[1].unk4 * k->unk98);
    }
}

// Contact forces with both wheels on the ground. Solves for the two normal forces and the front
// wheel's forward and sideways forces, then adds friction. If unk4F4 is 0 the front wheel gets no
// forward force.
void func_80045188(Bike *k) {
    Body *b = &k->body;
    Vec3f tc, a, d, c, q1, h, u1, u0, t0, t1, s, f0, f1;
    f32 k0, k1, pull;

    pull = b->params.mass * D_8009F260.unk0[0];
    pull *= __sinf(b->euler.x);
    RR_vec3Scale(&k->unkD0, &s, pull);
    RR_vec3Add(&b->force, &s, &b->force);
    RR_vec3Cross(&k->wheel[0].unk64, &k->unkC4, &a);
    RR_vec3Cross(&k->wheel[0].unk64, &k->unkB8, &d);
    RR_vec3Cross(&k->wheel[1].unk64, &k->unkC4, &c);
    if (-0.3f < k->unk598[0]) {
        k0 = k->unk9C * func_800458F0(k->unk598[0], &k->wheel[0].unk98, k->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (-0.3f < k->unk598[1]) {
        k1 = k->unk9C * func_800458F0(k->unk598[1], &k->wheel[1].unk98, b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&c, &f1, k1);
    u0.x = k->wheel[0].unk7C.x;
    u0.y = k->wheel[0].unk7C.y;
    u0.z = k->wheel[0].unk7C.z;
    RR_vec3Reject(&u0, &k->unkC4, &u0);
    RR_vec3Normalize(&u0);
    RR_vec3Scale(&u0, &t0, -g_surface_props[k->obj[0].surface].unk0[1] * k->wheel[0].unk18);
    u1.x = k->wheel[1].unk7C.x - k->wheel[1].unk28 * k->wheel[1].unk4 * k->unk98 * k->unkB8.x;
    u1.y = k->wheel[1].unk7C.y - k->wheel[1].unk28 * k->wheel[1].unk4 * k->unk98 * k->unkB8.y;
    u1.z = k->wheel[1].unk7C.z - k->wheel[1].unk28 * k->wheel[1].unk4 * k->unk98 * k->unkB8.z;
    RR_vec3Reject(&u1, &k->unkC4, &u1);
    RR_vec3Normalize(&u1);
    RR_vec3Scale(&u1, &t1, -g_surface_props[k->obj[1].surface].unk0[1] * k->wheel[1].unk18);
    RR_vec3Cross(&k->wheel[1].unk64, &t1, &q1);
    {
        f32 a1, b1, tx, e, c1, rhs1, rhs3;
        f32 w, im, dd, db, g, q, rhs2, rhs4, det, inv;

        rhs1 = -RR_vec3Dot(&b->force, &k->unkC4) + k1 + k0;
        a1 = RR_vec3Dot(&a, &k->unkD0);
        b1 = RR_vec3Dot(&c, &k->unkD0) + RR_vec3Dot(&q1, &k->unkD0);
        c1 = RR_vec3Dot(&d, &k->unkD0);
        rhs2 = -RR_vec3Dot(&b->torque, &k->unkD0) + RR_vec3Dot(&f1, &k->unkD0) + RR_vec3Dot(&f0, &k->unkD0);
        w = RR_vec3Dot(&b->ang_vel, &k->unkC4);
        w *= w;
        tx = RR_vec3Dot(&t1, &k->unkB8);
        rhs3 = -RR_vec3Dot(&b->force, &k->unkB8) + b->params.mass * 0.5f * k->params.unk30 * w + RR_vec3Dot(&f1, &k->unkB8) + RR_vec3Dot(&f0, &k->unkB8);
        RR_vec3Cross(&q1, &k->wheel[0].unk64, &h);
        im = b->params.mass * b->params.inv_inertia.z;
        dd = RR_vec3Dot(&k->wheel[0].unk64, &k->unkD0);
        db = RR_vec3Dot(&k->wheel[0].unk64, &k->unkB8);
        RR_vec3Cross(&b->torque, &k->wheel[0].unk64, &tc);
        g = RR_vec3Dot(&t1, &k->unkD0) * 1.5f + im * RR_vec3Dot(&h, &k->unkD0);
        e = im * (RR_vec3Dot(&k->wheel[0].unk64, &k->wheel[0].unk64) - dd * dd) + 1.0f;
        q = im * dd * db;
        rhs4 = -RR_vec3Dot(&b->force, &k->unkD0) - im * RR_vec3Dot(&tc, &k->unkD0);
        det = c1 * tx + a1 - b1;
        if (det != 0.0f) {
            inv = 1.0f / det;
            k->wheel[0].unk8C.z = (rhs1 * c1 * tx - c1 * rhs3 + rhs2 - rhs1 * b1) * inv;
            k->wheel[1].unk8C.z = (a1 * rhs1 - rhs2 + c1 * rhs3) * inv;
            // The two c1 * rhs3 * g terms cancel; the ROM computes both.
            k->wheel[0].unk8C.y = (a1 * rhs1 * tx * q - a1 * rhs1 * g - rhs2 * tx * q + rhs2 * g + c1 * rhs3 * g - c1 * rhs3 * g - rhs3 * a1 * q - rhs4 * b1 + rhs4 * c1 * tx + rhs4 * a1) / e * inv;
            k->wheel[0].unk8C.x = (rhs2 * tx - rhs3 * b1 + rhs3 * a1 - a1 * rhs1 * tx) * inv;
            k->wheel[0].unk8C.x += k->wheel[0].unk8C.z * RR_vec3Dot(&t0, &k->unkB8);
            k->wheel[0].unk8C.y += k->wheel[0].unk8C.z * RR_vec3Dot(&t0, &k->unkD0);
            if (k->unk4F4 == 0.0f) {
                k->wheel[0].unk8C.x = 0.0f;
                k->wheel[0].unk24 = 2;
            }
            if (100000.0f < fabsf(k->wheel[0].unk8C.z)) {
                k->wheel[0].unk8C.z = 100000.0f;
            }
            if (100000.0f < fabsf(k->wheel[1].unk8C.z)) {
                k->wheel[1].unk8C.z = 100000.0f;
            }
            k->wheel[1].unk8C.x += k->wheel[1].unk8C.z * RR_vec3Dot(&t1, &k->unkB8);
            k->wheel[1].unk8C.y += k->wheel[1].unk8C.z * 1.5f * RR_vec3Dot(&t1, &k->unkD0);
        } else {
            k->wheel[1].unk8C.z = k->wheel[0].unk8C.z = rhs1 * 0.5f;
        }
    }
}

f32 func_800458F0(f32 x, Vec3f *v, f32 mass) {
    f32 k = D_8009F260.unk0[0] * 0.06667f;

    if (0.15f < x) {
        x = 0.15f;
    }
    if (x < -0.6f) {
        x = -0.6f;
    }
    return -(k * mass * g_frame_rate) * (-x / v->z);
}

void func_80045960(Bike *bk) {
    Body *b = &bk->body;
    Vec3f v;
    Vec3f s;
    f32 w = 0.0f;
    f32 len, f, k, c, d, t, a;

    RR_vec3Zero(&bk->unkE8);
    if (bk->unk100 == 8) {
        if (1.0f <= bk->unk4D4) {
            b->force.z -= bk->body.params.mass * bk->unkA0 * D_8009F260.unk0[1];
        } else {
            b->force.z -= bk->body.params.mass * (bk->unk4D4 * bk->unkA0 * D_8009F260.unk0[1] + (1.0f - bk->unk4D4) * D_8009F260.unk0[0]);
        }
    } else {
        b->force.z -= bk->body.params.mass * bk->unk9C * D_8009F260.unk0[0];
        RR_vec3Copy(&bk->body.vel_next, &v);
        len = RR_vec3Normalize(&v);
        f = (D_8009F260.unk0[2] * len + D_8009F260.unk0[3] * len * len);
        f *= b->params.unk28;
        f *= bk->unk508;
        b->force.x -= f * v.x;
        b->force.y -= f * v.y;
        b->force.z -= f * v.z;
        RR_vec3Copy(&bk->body.ang_vel_next, &v);
        len = RR_vec3Normalize(&v);
        f = (D_8009F260.unk0[2] * len + D_8009F260.unk0[3] * len * len);
        f *= b->params.unk28;
        b->torque.x -= f * v.x;
        b->torque.y -= f * v.y;
        b->torque.z -= f * v.z;
    }
    if (bk->unk100 == 9 || bk->unk100 == 2) {
        if (0.0f < bk->unk4C8) {
            k = bk->params.unk68;
            c = 2.0f * sqrtf(k * b->params.inertia.y);
            d = RR_vec3Dot(&b->ang_vel_next, &bk->unkD0);
            if (1.25f < bk->unk4C8) {
                a = 0.185f;
            } else {
                a = RR_angleDiff(b->euler_next.y, bk->unk4AC * 0.5f - bk->params.unk6C);
            }
            t = -k * a - c * d;
            b->torque.x += t * bk->unkD0.x;
            b->torque.y += t * bk->unkD0.y;
            b->torque.z += t * bk->unkD0.z;
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.99f);
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.99f);
            RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, 0.99f);
        } else if (bk->unk100 == 9) {
            k = bk->params.unk68 * 0.25f;
            c = 2.0f * sqrtf(k * b->params.inertia.y);
            d = RR_vec3Dot(&b->ang_vel_next, &bk->unkD0);
            t = -k * RR_angleDiff(b->euler_next.y, bk->unk4AC) - c * d;
            b->torque.x += t * bk->unkD0.x;
            b->torque.y += t * bk->unkD0.y;
            b->torque.z += t * bk->unkD0.z;
        }
    }
    if (bk->unk100 == 10 || bk->unk100 == 2) {
        if (b->euler_next.y > bk->params.unk74) {
            k = bk->params.unk70;
            c = 2.0f * sqrtf(k * b->params.inertia.y);
            d = RR_vec3Dot(&b->ang_vel_next, &bk->unkD0);
            t = -k * RR_angleDiff(b->euler_next.y, bk->params.unk74) - c * d;
            b->torque.x += t * bk->unkD0.x;
            b->torque.y += t * bk->unkD0.y;
            b->torque.z += t * bk->unkD0.z;
        }
    }
    switch (bk->unk100) {
        case 2:
            func_80041F9C(bk);
            break;
        case 9:
            func_80042BB8(bk);
            break;
        case 10:
            func_80043220(bk);
            break;
        case 13:
        case 14:
        case 15:
            func_800415E0(bk);
            break;
        case 5:
            func_8004377C(bk);
            break;
        case 8:
            func_80043774(bk);
            break;
        case 3:
            func_80043D70(bk);
            break;
        case 4:
            func_80044358(bk);
            break;
        case 12:
            func_80044964(bk);
            break;
        case 11:
            func_80044BE0(bk);
            break;
        case 6:
            func_80045188(bk);
            break;
        case 1:
            func_80044E5C(bk);
            break;
    }
    func_80040FC0(bk, &bk->wheel[0]);
    func_80040FC0(bk, &bk->wheel[1]);
    if (0.0f < bk->unk4C8 && bk->wheel[0].unk8C.z < 0.0f) {
        RR_vec3Zero(&bk->wheel[0].unk8C);
    }
    RR_bikeWheelAddForce(bk, &bk->wheel[0]);
    RR_bikeWheelAddForce(bk, &bk->wheel[1]);
    if (bk->unk100 == 2) {
        w = RR_vec3Dot(&b->torque, &bk->unkB8);
    }
    RR_bikeWheelAddTorque(bk, &bk->wheel[0]);
    RR_bikeWheelAddTorque(bk, &bk->wheel[1]);
    if (bk->unk100 == 2) {
        RR_vec3Reject(&b->torque, &bk->unkB8, &b->torque);
        RR_vec3Scale(&bk->unkB8, &s, w);
        RR_vec3Add(&b->torque, &s, &b->torque);
    }
    func_80039D48(bk, &bk->wheel[0]);
    func_80039D48(bk, &bk->wheel[1]);
}

