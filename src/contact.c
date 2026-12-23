// Rider contact forces (0x800415E0 - 0x8004602C, one original file).
#include "common.h"
#include "include_asm.h"
#include "bike.h"
#include "obj.h"

f32 RR_bodyInertiaAbout(Body *b, Vec3f *n, u16 kind);
void RR_vec3Cross(Vec3f *a, Vec3f *b, Vec3f *out);
f32 func_800458F0(f32 x, Vec3f *v, f32 mass);
f32 func_80037AC0(Rider *r);
f32 func_8003DE40(Rider *r);
f32 func_8003D4F8(Rider *r, RiderPoint *p, f32 *force, f32 *limit);
void func_800415E0(Rider *r);
void func_80041F9C(Rider *r);
void func_80042BB8(Rider *r);
void func_80042F0C(Rider *r);
void func_80043220(Rider *r);
void func_80043774(Rider *r);
void func_8004377C(Rider *r);
void func_80043D70(Rider *r);
void func_80044358(Rider *r);
void func_80044964(Rider *r);
void func_80044BE0(Rider *r);
void func_80044E5C(Rider *r);
void func_80045188(Rider *r);
void func_80045960(Rider *r);
void func_80040FC0(Rider *r, RiderPoint *p);
void func_80039D48(Rider *r, RiderPoint *p);
void RR_riderPointAddForce(Rider *r, RiderPoint *p);
void RR_riderPointAddTorque(Rider *r, RiderPoint *p);
void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out);
f32 RR_angleDiff(f32 a, f32 b);
f32 sqrtf(f32 x);
f32 RR_rand01(void);

// Not matching yet (not attempted: the two largest solvers). Their constants
// (rodata migration is off). func_800415E0's:
const f32 D_800049F0 = 0.8f;
const f32 D_800049F4 = 1.0f;
const f32 D_800049F8 = 10.0f;
const f32 D_800049FC = 0.1f;
const f32 D_80004A00 = -0.3f;
const f32 D_80004A04 = -0.3f;
const f32 D_80004A08 = -0.3f;
// func_80041F9C's:
const f32 D_80004A0C = -0.3f;
const f32 D_80004A10 = -0.3f;
const f32 D_80004A14 = 10.0f;
const f32 D_80004A18 = 0.01f;
const f32 D_80004A1C = 0.8f;
const f32 D_80004A20 = 0.5f;
const f32 D_80004A24 = 0.5f;
const f32 D_80004A28 = 1.0f;
const f32 D_80004A2C = 0.5f;
const f32 D_80004A30 = 100000.0f;
const f32 D_80004A34 = 0.5f;
const f32 D_80004A38 = 1.0f;
const f32 D_80004A3C = 1.0f;
const f32 D_80004A40 = 100000.0f;

INCLUDE_ASM("asm/nonmatchings/contact", func_800415E0);

INCLUDE_ASM("asm/nonmatchings/contact", func_80041F9C);

void func_80042BB8(Rider *r) {
    Body *b = &r->body;
    Vec3f a, c, d, tc, f, g, m;
    f32 o0, o1;
    f32 k, i, x, dc, dd, dp, y, u, e, v, det, inv, t, q;

    RR_vec3Cross(&b->torque, &r->point[1].unk64, &tc);
    RR_vec3Cross(&r->point[1].unk64, &r->unkC4, &a);
    RR_vec3Cross(&r->point[1].unk64, &r->unkD0, &c);
    RR_vec3Cross(&r->point[1].unk64, &r->unkB8, &d);
    if (-0.3f < r->unk598[1]) {
        k = r->unk9C * func_800458F0(r->unk598[1], &r->point[1].unk98, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &r->point[1].unk64, &g);
    dc = RR_vec3Dot(&r->point[1].unk64, &r->unkC4);
    dd = RR_vec3Dot(&r->point[1].unk64, &r->unkD0);
    RR_vec3Dot(&r->point[1].unk64, &r->unkB8);
    dp = RR_vec3Dot(&r->point[1].unk64, &r->point[1].unk64);
    m.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    m.y = b->params.mass / RR_bodyInertiaAbout(b, &c, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    t = func_8003DE40(r);
    r->point[1].unk8C.x += t;
    r->point[1].unk30 = -t * r->point[1].unk4;
    x = RR_vec3Dot(&a, &r->unkB8);
    y = RR_vec3Dot(&c, &r->unkB8);
    u = -RR_vec3Dot(&b->torque, &r->unkB8) + RR_vec3Dot(&f, &r->unkB8);
    e = m.z * (dp - dc * dc) + 1.0f;
    q = -m.y * dc * dd;
    v = -RR_vec3Dot(&b->force, &r->unkC4) - b->params.mass / i * RR_vec3Dot(&tc, &r->unkC4) + k + b->params.mass / i * RR_vec3Dot(&g, &r->unkC4);
    det = x * q - y * e;
    if (det != 0.0f) {
        inv = 1.0f / det;
        r->point[1].unk8C.z = (q * u - y * v) * inv;
        r->point[1].unk8C.y = (x * v - e * u) * inv;
    } else {
        r->point[1].unk8C.z = u;
    }
    func_8003D4F8(r, &r->point[0], &o0, &o1);
    func_8003D4F8(r, &r->point[1], &o0, &o1);
}

void func_80042F0C(Rider *r) {
    Body *b = &r->body;
    Vec3f a, c, tc, f, g, m;
    f32 k, i, x, dc, dd, dp, y, u, e, v, det, inv, t, q;

    RR_vec3Cross(&b->torque, &r->point[1].unk64, &tc);
    RR_vec3Cross(&r->point[1].unk64, &r->unkC4, &a);
    RR_vec3Cross(&r->point[1].unk64, &r->unkD0, &c);
    if (-0.3f < r->unk598[1]) {
        k = r->unk9C * func_800458F0(r->unk598[1], &r->point[1].unk98, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &r->point[1].unk64, &g);
    dc = RR_vec3Dot(&r->point[1].unk64, &r->unkC4);
    dd = RR_vec3Dot(&r->point[1].unk64, &r->unkD0);
    RR_vec3Dot(&r->point[1].unk64, &r->unkB8);
    dp = RR_vec3Dot(&r->point[1].unk64, &r->point[1].unk64);
    m.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    m.y = b->params.mass / RR_bodyInertiaAbout(b, &c, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    t = func_8003DE40(r);
    r->point[1].unk8C.x += t;
    r->point[1].unk30 = -t * r->point[1].unk4;
    x = RR_vec3Dot(&a, &r->unkB8);
    y = RR_vec3Dot(&c, &r->unkB8);
    u = -RR_vec3Dot(&b->torque, &r->unkB8) + RR_vec3Dot(&f, &r->unkB8);
    e = m.z * (dp - dc * dc) + 1.0f;
    q = -m.y * dc * dd;
    v = -RR_vec3Dot(&b->force, &r->unkC4) - b->params.mass / i * RR_vec3Dot(&tc, &r->unkC4) + k + b->params.mass / i * RR_vec3Dot(&g, &r->unkC4);
    det = x * q - y * e;
    if (det != 0.0f) {
        inv = 1.0f / det;
        r->point[1].unk8C.z = (q * u - y * v) * inv;
        r->point[1].unk8C.y = (x * v - e * u) * inv;
    } else {
        r->point[1].unk8C.z = u;
    }
}

// Not matching yet (register allocation of the 3x3 solve); constants:
const f32 D_80004A5C = -0.3f;
const f32 D_80004A60 = 1.0f;
const f32 D_80004A64 = 1.0f;
const f32 D_80004A68 = 1.0f;
INCLUDE_ASM("asm/nonmatchings/contact", func_80043220);

void func_80043774(Rider *r) {
}

void func_8004377C(Rider *r) {
    Body *b = &r->body;
    Vec3f a, c, q0, q1, u0, u1, f1, f0;
    f32 k0, k1, rhs, e0, e1, x, y, z, w, det, inv, s;

    RR_vec3Cross(&r->point[0].unk64, &r->unkC4, &a);
    RR_vec3Cross(&r->point[1].unk64, &r->unkC4, &c);
    if (-0.3f < r->unk598[0]) {
        k0 = r->unk9C * func_800458F0(r->unk598[0], &r->point[0].unk98, r->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (-0.3f < r->unk598[1]) {
        k1 = r->unk9C * func_800458F0(r->unk598[1], &r->point[1].unk98, b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&c, &f1, k1);
    u0.x = r->point[0].unk7C.x - r->point[0].unk28 * r->unk98 * r->point[0].unk4 * r->unkB8.x;
    u0.y = r->point[0].unk7C.y - r->point[0].unk28 * r->unk98 * r->point[0].unk4 * r->unkB8.y;
    u0.z = r->point[0].unk7C.z - r->point[0].unk28 * r->unk98 * r->point[0].unk4 * r->unkB8.z;
    RR_vec3Reject(&u0, &r->unkC4, &u0);
    RR_vec3Normalize(&u0);
    RR_vec3Cross(&r->point[0].unk64, &u0, &q0);
    u1.x = r->point[1].unk7C.x - r->point[1].unk28 * r->unk98 * r->point[1].unk4 * r->unkB8.x;
    u1.y = r->point[1].unk7C.y - r->point[1].unk28 * r->unk98 * r->point[1].unk4 * r->unkB8.y;
    u1.z = r->point[1].unk7C.z - r->point[1].unk28 * r->unk98 * r->point[1].unk4 * r->unkB8.z;
    RR_vec3Reject(&u1, &r->unkC4, &u1);
    RR_vec3Normalize(&u1);
    RR_vec3Cross(&r->point[1].unk64, &u1, &q1);
    rhs = -RR_vec3Dot(&b->force, &r->unkC4) + k1 + k0;
    e0 = RR_vec3Dot(&a, &r->unkD0) - D_8009F2B0[r->obj[0].surface].unk0[1] * r->point[0].unk18 * RR_vec3Dot(&q0, &r->unkD0);
    e1 = RR_vec3Dot(&c, &r->unkD0) - D_8009F2B0[r->obj[1].surface].unk0[1] * r->point[1].unk18 * RR_vec3Dot(&q1, &r->unkD0);
    x = RR_vec3Dot(&b->torque, &r->unkD0);
    y = RR_vec3Dot(&f1, &r->unkD0);
    z = RR_vec3Dot(&f0, &r->unkD0);
    w = -x + y + z;
    det = e1 - e0;
    if (det != 0.0f) {
        inv = 1.0f / det;
        r->point[0].unk8C.z = (e1 * rhs - w) * inv;
        r->point[1].unk8C.z = (w - e0 * rhs) * inv;
        if (100000.0f < fabsf(r->point[0].unk8C.z)) {
            r->point[0].unk8C.z = 100000.0f;
        }
        if (100000.0f < fabsf(r->point[1].unk8C.z)) {
            r->point[1].unk8C.z = 100000.0f;
        }
        w = D_8009F2B0[r->obj[0].surface].unk0[1] * r->point[0].unk18 * r->point[0].unk8C.z;
        if (r->obj[0].surface != r->unk5AC) {
            s = fabsf(RR_vec3Dot(&r->point[0].unk7C, &r->unkD0));
            if (0.0f < s) {
                s /= r->point[0].unk88;
            }
            if (RR_rand01() < s) {
                if (b->speed < 10.0f) {
                    s *= b->speed * 0.1f;
                }
                w *= s * 10.0f;
            }
        }
        w = -w;
        r->point[0].unk8C.x += w * RR_vec3Dot(&u0, &r->unkB8);
        w *= RR_vec3Dot(&u0, &r->unkD0);
        r->point[0].unk8C.y += w;
        w = D_8009F2B0[r->obj[1].surface].unk0[1] * r->point[1].unk18 * r->point[1].unk8C.z;
        if (r->obj[1].surface != r->unk5B0) {
            s = fabsf(RR_vec3Dot(&r->point[1].unk7C, &r->unkD0));
            if (0.0f < s) {
                s /= r->point[1].unk88;
            }
            if (RR_rand01() < s) {
                if (b->speed < 10.0f) {
                    s *= b->speed * 0.1f;
                }
                w *= s * 10.0f;
            }
        }
        w = -w;
        r->point[1].unk8C.x += w * RR_vec3Dot(&u1, &r->unkB8);
        w *= RR_vec3Dot(&u1, &r->unkD0);
        r->point[1].unk8C.y += w;
    } else {
        r->point[1].unk8C.z = r->point[0].unk8C.z = rhs * 0.5f;
    }
}

void func_80043D70(Rider *r) {
    Body *b = &r->body;
    Vec3f a, c, d, e, q1, u1, f1, f0;
    f32 k0, k1, drive, a1, a2, b1, rhs1, rhs2, b2, c1, c2, rhs3, det, inv, n;

    RR_vec3Cross(&r->point[0].unk64, &r->unkC4, &a);
    RR_vec3Cross(&r->point[0].unk64, &r->unkD0, &c);
    RR_vec3Cross(&r->point[0].unk64, &r->unkB8, &d);
    drive = func_80037AC0(r) / r->point[0].unk4;
    r->point[0].unk8C.x -= drive;
    r->point[0].unk30 = -drive * r->point[0].unk4;
    RR_vec3Cross(&r->point[1].unk64, &r->unkC4, &e);
    if (-0.3f < r->unk598[0]) {
        k0 = r->unk9C * func_800458F0(r->unk598[0], &r->point[0].unk98, r->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (-0.3f < r->unk598[1]) {
        k1 = r->unk9C * func_800458F0(r->unk598[1], &r->point[1].unk98, b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&e, &f1, k1);
    u1.x = r->point[1].unk7C.x - r->point[1].unk28 * r->point[1].unk4 * r->unk98 * r->unkB8.x;
    u1.y = r->point[1].unk7C.y - r->point[1].unk28 * r->point[1].unk4 * r->unk98 * r->unkB8.y;
    u1.z = r->point[1].unk7C.z - r->point[1].unk28 * r->point[1].unk4 * r->unk98 * r->unkB8.z;
    RR_vec3Reject(&u1, &r->unkC4, &u1);
    RR_vec3Normalize(&u1);
    RR_vec3Cross(&r->point[1].unk64, &u1, &q1);
    rhs1 = -RR_vec3Dot(&b->force, &r->unkC4) + k1 + k0;
    a1 = RR_vec3Dot(&a, &r->unkD0);
    b1 = RR_vec3Dot(&e, &r->unkD0) - D_8009F2B0[r->obj[1].surface].unk0[1] * r->point[1].unk18 * RR_vec3Dot(&q1, &r->unkD0);
    rhs2 = -RR_vec3Dot(&b->torque, &r->unkD0) - r->point[0].unk8C.x * RR_vec3Dot(&d, &r->unkD0) + RR_vec3Dot(&f1, &r->unkD0) + RR_vec3Dot(&f0, &r->unkD0);
    a2 = RR_vec3Dot(&a, &r->unkB8);
    b2 = RR_vec3Dot(&e, &r->unkB8) - D_8009F2B0[r->obj[1].surface].unk0[1] * r->point[1].unk18 * RR_vec3Dot(&q1, &r->unkB8);
    c2 = RR_vec3Dot(&c, &r->unkB8);
    rhs3 = -RR_vec3Dot(&b->torque, &r->unkB8) - r->point[0].unk8C.x * RR_vec3Dot(&d, &r->unkB8) + RR_vec3Dot(&f1, &r->unkB8) + RR_vec3Dot(&f0, &r->unkB8);
    c1 = 0.0f;
    det = b2 * c1 - b1 * c2 + a1 * c2 - a2 * c1;
    if (det != 0.0f) {
        inv = 1.0f / det;
        r->point[0].unk8C.z = (rhs1 * (b2 * c1 - b1 * c2) + rhs2 * c2 - rhs3 * c1) * inv;
        r->point[1].unk8C.z = (rhs1 * a1 * c2 - rhs1 * c1 * a2 - rhs2 * c2 + rhs3 * c1) * inv;
        r->point[0].unk8C.y = (rhs1 * (b1 * a2 - a1 * b2) + rhs2 * (b2 - a2) + rhs3 * (a1 - b1)) * inv;
        n = D_8009F2B0[r->obj[1].surface].unk0[1] * r->point[1].unk18 * r->point[1].unk8C.z;
        k0 = fabsf(RR_vec3Dot(&r->point[1].unk7C, &r->unkD0));
        if (0.0f < k0) {
            k0 /= r->point[1].unk88;
        }
        if (RR_rand01() < k0) {
            if (b->speed < 10.0f) {
                k0 *= b->speed * 0.1f;
            }
            n *= k0 * 10.0f;
        }
        n = -n;
        r->point[1].unk8C.x += n * RR_vec3Dot(&u1, &r->unkB8);
        n *= RR_vec3Dot(&u1, &r->unkD0);
        r->point[1].unk8C.y += n;
    } else {
        r->point[0].unk8C.y = 0.0f;
        r->point[1].unk8C.z = r->point[0].unk8C.z = rhs1 * 0.5f;
    }
}

void func_80044358(Rider *r) {
    Body *b = &r->body;
    Vec3f a, c, d, e, q0, u0, f1, f0;
    f32 k0, k1, drive, a1, a2, b1, rhs1, rhs2, b2, c1, c2, rhs3, det, inv, n;

    RR_vec3Cross(&r->point[1].unk64, &r->unkC4, &a);
    RR_vec3Cross(&r->point[1].unk64, &r->unkD0, &c);
    RR_vec3Cross(&r->point[1].unk64, &r->unkB8, &d);
    drive = func_8003DE40(r);
    r->point[1].unk8C.x += drive;
    r->point[1].unk30 = -drive * r->point[1].unk4;
    RR_vec3Cross(&r->point[0].unk64, &r->unkC4, &e);
    if (-0.3f < r->unk598[0]) {
        k0 = r->unk9C * func_800458F0(r->unk598[0], &r->point[0].unk98, r->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (k0 < 0.0f && 0.0f < r->unk4C8) {
        k0 = 0.0f;
    }
    if (-0.3f < r->unk598[1]) {
        k1 = r->unk9C * func_800458F0(r->unk598[1], &r->point[1].unk98, b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&e, &f0, k0);
    RR_vec3Scale(&a, &f1, k1);
    u0.x = r->point[0].unk7C.x - r->point[0].unk28 * r->unk98 * r->point[0].unk4 * r->unkB8.x;
    u0.y = r->point[0].unk7C.y - r->point[0].unk28 * r->unk98 * r->point[0].unk4 * r->unkB8.y;
    u0.z = r->point[0].unk7C.z - r->point[0].unk28 * r->unk98 * r->point[0].unk4 * r->unkB8.z;
    RR_vec3Reject(&u0, &r->unkC4, &u0);
    RR_vec3Normalize(&u0);
    RR_vec3Cross(&r->point[0].unk64, &u0, &q0);
    rhs1 = -RR_vec3Dot(&b->force, &r->unkC4) + k1 + k0;
    a1 = RR_vec3Dot(&a, &r->unkD0);
    b1 = RR_vec3Dot(&e, &r->unkD0) - D_8009F2B0[r->obj[0].surface].unk0[1] * r->point[0].unk18 * RR_vec3Dot(&q0, &r->unkD0);
    rhs2 = -RR_vec3Dot(&b->torque, &r->unkD0) - r->point[1].unk8C.x * RR_vec3Dot(&d, &r->unkD0) + RR_vec3Dot(&f1, &r->unkD0) + RR_vec3Dot(&f0, &r->unkD0);
    a2 = RR_vec3Dot(&a, &r->unkB8);
    b2 = RR_vec3Dot(&e, &r->unkB8) - D_8009F2B0[r->obj[0].surface].unk0[1] * r->point[0].unk18 * RR_vec3Dot(&q0, &r->unkB8);
    c2 = RR_vec3Dot(&c, &r->unkB8);
    rhs3 = -RR_vec3Dot(&b->torque, &r->unkB8) - r->point[1].unk8C.x * RR_vec3Dot(&d, &r->unkB8) + RR_vec3Dot(&f1, &r->unkB8) + RR_vec3Dot(&f0, &r->unkB8);
    c1 = 0.0f;
    det = b2 * c1 - b1 * c2 + a1 * c2 - a2 * c1;
    if (det != 0.0f) {
        inv = 1.0f / det;
        r->point[1].unk8C.z = (rhs1 * (b2 * c1 - b1 * c2) + rhs2 * c2 - rhs3 * c1) * inv;
        r->point[0].unk8C.z = (rhs1 * a1 * c2 - rhs1 * c1 * a2 - rhs2 * c2 + rhs3 * c1) * inv;
        r->point[1].unk8C.y = (rhs1 * (b1 * a2 - a1 * b2) + rhs2 * (b2 - a2) + rhs3 * (a1 - b1)) * inv;
        n = D_8009F2B0[r->obj[0].surface].unk0[1] * r->point[0].unk18 * r->point[0].unk8C.z;
        k1 = fabsf(RR_vec3Dot(&r->point[0].unk7C, &r->unkD0));
        if (0.0f < k1) {
            k1 /= r->point[0].unk88;
        }
        if (RR_rand01() < k1) {
            if (b->speed < 10.0f) {
                k1 *= b->speed * 0.1f;
            }
            n *= k1 * 10.0f;
        }
        n = -n;
        r->point[0].unk8C.x += n * RR_vec3Dot(&u0, &r->unkB8);
        n *= RR_vec3Dot(&u0, &r->unkD0);
        r->point[0].unk8C.y += n;
    } else {
        r->point[0].unk8C.y = 0.0f;
        r->point[0].unk8C.z = r->point[1].unk8C.z = rhs1 * 0.5f;
    }
}

void func_80044964(Rider *r) {
    Body *b = &r->body;
    Vec3f a, c, d, dir, e, f, g;
    f32 k, d0, d1, m, i1, den, v, e0, e1, e2, fr;

    RR_vec3Cross(&b->torque, &r->point[0].unk64, &c);
    RR_vec3Cross(&r->point[0].unk64, &r->unkC4, &a);
    if (-0.3f < r->unk598[0]) {
        k = r->unk9C * func_800458F0(r->unk598[0], &r->point[0].unk98, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &r->point[0].unk64, &g);
    d0 = RR_vec3Dot(&r->point[0].unk64, &r->unkC4);
    d1 = RR_vec3Dot(&r->point[0].unk64, &r->point[0].unk64);
    e.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    i1 = RR_bodyInertiaAbout(b, &b->torque, 1);
    den = e.z * (d1 - d0 * d0) + 1.0f;
    e0 = RR_vec3Dot(&b->force, &r->unkC4);
    e1 = RR_vec3Dot(&c, &r->unkC4);
    e2 = RR_vec3Dot(&g, &r->unkC4);
    m = b->params.mass / i1;
    v = -e0 - m * e1 + k + m * e2;
    if (den != 0.0f) {
        r->point[0].unk8C.z = v / den;
    } else {
        r->point[0].unk8C.z = v;
    }
    fr = D_8009F2B0[r->obj[0].surface].unk0[1] * r->point[0].unk18 * r->point[0].unk8C.z;
    RR_vec3Cross(&b->ang_vel, &r->point[0].unk58, &d);
    RR_vec3Add(&d, &b->vel_next, &dir);
    RR_vec3Normalize(&dir);
    fr = -fr;
    r->point[0].unk8C.x += fr * RR_vec3Dot(&dir, &r->unkB8);
    r->point[0].unk8C.y += fr * RR_vec3Dot(&dir, &r->unkD0);
    r->point[0].unk30 = r->point[0].unk8C.x * r->point[0].unk4;
}

void func_80044BE0(Rider *r) {
    Body *b = &r->body;
    Vec3f a, c, d, dir, e, f, g;
    f32 k, d0, d1, m, i1, den, v, e0, e1, e2, fr;

    RR_vec3Cross(&b->torque, &r->point[1].unk64, &c);
    RR_vec3Cross(&r->point[1].unk64, &r->unkC4, &a);
    if (-0.3f < r->unk598[1]) {
        k = r->unk9C * func_800458F0(r->unk598[1], &r->point[1].unk98, b->params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &r->point[1].unk64, &g);
    d0 = RR_vec3Dot(&r->point[1].unk64, &r->unkC4);
    d1 = RR_vec3Dot(&r->point[1].unk64, &r->point[1].unk64);
    e.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    i1 = RR_bodyInertiaAbout(b, &b->torque, 1);
    den = e.z * (d1 - d0 * d0) + 1.0f;
    e0 = RR_vec3Dot(&b->force, &r->unkC4);
    e1 = RR_vec3Dot(&c, &r->unkC4);
    e2 = RR_vec3Dot(&g, &r->unkC4);
    m = b->params.mass / i1;
    v = -e0 - m * e1 + k + m * e2;
    if (den != 0.0f) {
        r->point[1].unk8C.z = v / den;
    } else {
        r->point[1].unk8C.z = v;
    }
    fr = D_8009F2B0[r->obj[1].surface].unk0[1] * r->point[1].unk18 * r->point[1].unk8C.z;
    RR_vec3Cross(&b->ang_vel, &r->point[1].unk58, &d);
    RR_vec3Add(&d, &b->vel_next, &dir);
    RR_vec3Normalize(&dir);
    fr = -fr;
    r->point[1].unk8C.x += fr * RR_vec3Dot(&dir, &r->unkB8);
    r->point[1].unk8C.y += fr * RR_vec3Dot(&dir, &r->unkD0);
    r->point[1].unk30 = r->point[1].unk8C.x * r->point[0].unk4; // point[0] in the ROM too
}

void func_80044E5C(Rider *r) {
    Body *b = &r->body;
    Vec3f c0, c1, s;
    f32 fn, d0, d1, dt, den, inv, t0, t1, drive, f, g;

    RR_vec3Scale(&r->unkD0, &s, 100.0f);
    RR_vec3Add(&b->torque, &s, &b->torque);
    RR_vec3Cross(&r->point[0].unk64, &r->unkC4, &c0);
    RR_vec3Cross(&r->point[1].unk64, &r->unkC4, &c1);
    fn = -RR_vec3Dot(&b->force, &r->unkC4);
    d0 = RR_vec3Dot(&c0, &r->unkD0);
    d1 = RR_vec3Dot(&c1, &r->unkD0);
    dt = -RR_vec3Dot(&b->torque, &r->unkD0);
    den = d1 - d0;
    if (den != 0.0f) {
        inv = 1.0f / den;
        r->point[0].unk8C.z = (d1 * fn - dt) * inv;
        r->point[1].unk8C.z = (dt - d0 * fn) * inv;
    }
    drive = func_80037AC0(r);
    t0 = drive / r->point[0].unk4;
    if (D_8009F2B0[r->obj[0].surface].unk0[0] * r->point[0].unk1C * r->point[0].unk8C.z < t0 || r->point[0].unkC4) {
        t0 = D_8009F2B0[r->obj[0].surface].unk0[1] * r->point[0].unk1C * r->point[0].unk8C.z;
        r->point[0].unk24 = 3;
    }
    t1 = func_8003DE40(r);
    f = D_8009F2B0[r->obj[1].surface].unk0[0] * r->point[1].unk1C * r->point[1].unk8C.z;
    if (f < t1) {
        t1 = f;
        r->point[1].unk24 = 3;
    }
    if (t1 <= t0) {
        r->point[0].unk24 = 1;
        r->point[1].unk24 = 1;
        RR_vec3Zero(&b->force);
        RR_vec3Zero(&b->torque);
        RR_vec3Zero(&r->point[0].unk8C);
        RR_vec3Zero(&r->point[1].unk8C);
    } else {
        RR_vec3Zero(&r->point[0].unk8C);
        RR_vec3Zero(&r->point[1].unk8C);
        g = RR_vec3Dot(&b->force, &r->unkB8) + t1 - t0;
        b->force.x = g * r->unkB8.x;
        b->force.y = g * r->unkB8.y;
        b->force.z = g * r->unkB8.z;
        r->point[0].unk24 = 2;
        r->point[1].unk24 = 2;
        RR_vec3Scale(&r->unkB8, &b->vel, 1.0f);
        RR_vec3Copy(&b->vel, &b->vel_next);
        RR_vec3Copy(&b->vel, &r->point[0].unk70);
        RR_vec3Copy(&b->vel, &r->point[0].unk7C);
        RR_vec3Copy(&b->vel, &r->point[1].unk70);
        RR_vec3Copy(&b->vel, &r->point[1].unk7C);
        b->speed = 1.0f;
        b->speed_next = 1.0f;
        r->point[0].unk88 = 1.0f;
        r->point[1].unk88 = 1.0f;
        r->body.flags &= ~1;
        r->point[0].unk28 = 1.0f / (r->point[0].unk4 * r->unk98);
        r->point[1].unk28 = 1.0f / (r->point[1].unk4 * r->unk98);
    }
}

// Contact forces with both points on the ground. Solves for the two normal forces and the first
// point's forward and sideways forces, then adds friction. If unk4F4 is 0 the first point gets no
// forward force.
void func_80045188(Rider *r) {
    Body *b = &r->body;
    Vec3f tc, a, d, c, q1, h, u1, u0, t0, t1, s, f0, f1;
    f32 k0, k1, pull;

    pull = b->params.mass * D_8009F260.unk0[0];
    pull *= __sinf(b->euler.x);
    RR_vec3Scale(&r->unkD0, &s, pull);
    RR_vec3Add(&b->force, &s, &b->force);
    RR_vec3Cross(&r->point[0].unk64, &r->unkC4, &a);
    RR_vec3Cross(&r->point[0].unk64, &r->unkB8, &d);
    RR_vec3Cross(&r->point[1].unk64, &r->unkC4, &c);
    if (-0.3f < r->unk598[0]) {
        k0 = r->unk9C * func_800458F0(r->unk598[0], &r->point[0].unk98, r->body.params.mass);
    } else {
        k0 = 0.0f;
    }
    if (-0.3f < r->unk598[1]) {
        k1 = r->unk9C * func_800458F0(r->unk598[1], &r->point[1].unk98, b->params.mass);
    } else {
        k1 = 0.0f;
    }
    RR_vec3Scale(&a, &f0, k0);
    RR_vec3Scale(&c, &f1, k1);
    u0.x = r->point[0].unk7C.x;
    u0.y = r->point[0].unk7C.y;
    u0.z = r->point[0].unk7C.z;
    RR_vec3Reject(&u0, &r->unkC4, &u0);
    RR_vec3Normalize(&u0);
    RR_vec3Scale(&u0, &t0, -D_8009F2B0[r->obj[0].surface].unk0[1] * r->point[0].unk18);
    u1.x = r->point[1].unk7C.x - r->point[1].unk28 * r->point[1].unk4 * r->unk98 * r->unkB8.x;
    u1.y = r->point[1].unk7C.y - r->point[1].unk28 * r->point[1].unk4 * r->unk98 * r->unkB8.y;
    u1.z = r->point[1].unk7C.z - r->point[1].unk28 * r->point[1].unk4 * r->unk98 * r->unkB8.z;
    RR_vec3Reject(&u1, &r->unkC4, &u1);
    RR_vec3Normalize(&u1);
    RR_vec3Scale(&u1, &t1, -D_8009F2B0[r->obj[1].surface].unk0[1] * r->point[1].unk18);
    RR_vec3Cross(&r->point[1].unk64, &t1, &q1);
    {
        f32 a1, b1, tx, e, c1, rhs1, rhs3;
        f32 w, im, dd, db, g, q, rhs2, rhs4, det, inv;

        rhs1 = -RR_vec3Dot(&b->force, &r->unkC4) + k1 + k0;
        a1 = RR_vec3Dot(&a, &r->unkD0);
        b1 = RR_vec3Dot(&c, &r->unkD0) + RR_vec3Dot(&q1, &r->unkD0);
        c1 = RR_vec3Dot(&d, &r->unkD0);
        rhs2 = -RR_vec3Dot(&b->torque, &r->unkD0) + RR_vec3Dot(&f1, &r->unkD0) + RR_vec3Dot(&f0, &r->unkD0);
        w = RR_vec3Dot(&b->ang_vel, &r->unkC4);
        w *= w;
        tx = RR_vec3Dot(&t1, &r->unkB8);
        rhs3 = -RR_vec3Dot(&b->force, &r->unkB8) + b->params.mass * 0.5f * r->params.unk30 * w + RR_vec3Dot(&f1, &r->unkB8) + RR_vec3Dot(&f0, &r->unkB8);
        RR_vec3Cross(&q1, &r->point[0].unk64, &h);
        im = b->params.mass * b->params.inv_inertia.z;
        dd = RR_vec3Dot(&r->point[0].unk64, &r->unkD0);
        db = RR_vec3Dot(&r->point[0].unk64, &r->unkB8);
        RR_vec3Cross(&b->torque, &r->point[0].unk64, &tc);
        g = RR_vec3Dot(&t1, &r->unkD0) * 1.5f + im * RR_vec3Dot(&h, &r->unkD0);
        e = im * (RR_vec3Dot(&r->point[0].unk64, &r->point[0].unk64) - dd * dd) + 1.0f;
        q = im * dd * db;
        rhs4 = -RR_vec3Dot(&b->force, &r->unkD0) - im * RR_vec3Dot(&tc, &r->unkD0);
        det = c1 * tx + a1 - b1;
        if (det != 0.0f) {
            inv = 1.0f / det;
            r->point[0].unk8C.z = (rhs1 * c1 * tx - c1 * rhs3 + rhs2 - rhs1 * b1) * inv;
            r->point[1].unk8C.z = (a1 * rhs1 - rhs2 + c1 * rhs3) * inv;
            // The two c1 * rhs3 * g terms cancel; the ROM computes both.
            r->point[0].unk8C.y = (a1 * rhs1 * tx * q - a1 * rhs1 * g - rhs2 * tx * q + rhs2 * g + c1 * rhs3 * g - c1 * rhs3 * g - rhs3 * a1 * q - rhs4 * b1 + rhs4 * c1 * tx + rhs4 * a1) / e * inv;
            r->point[0].unk8C.x = (rhs2 * tx - rhs3 * b1 + rhs3 * a1 - a1 * rhs1 * tx) * inv;
            r->point[0].unk8C.x += r->point[0].unk8C.z * RR_vec3Dot(&t0, &r->unkB8);
            r->point[0].unk8C.y += r->point[0].unk8C.z * RR_vec3Dot(&t0, &r->unkD0);
            if (r->unk4F4 == 0.0f) {
                r->point[0].unk8C.x = 0.0f;
                r->point[0].unk24 = 2;
            }
            if (100000.0f < fabsf(r->point[0].unk8C.z)) {
                r->point[0].unk8C.z = 100000.0f;
            }
            if (100000.0f < fabsf(r->point[1].unk8C.z)) {
                r->point[1].unk8C.z = 100000.0f;
            }
            r->point[1].unk8C.x += r->point[1].unk8C.z * RR_vec3Dot(&t1, &r->unkB8);
            r->point[1].unk8C.y += r->point[1].unk8C.z * 1.5f * RR_vec3Dot(&t1, &r->unkD0);
        } else {
            r->point[1].unk8C.z = r->point[0].unk8C.z = rhs1 * 0.5f;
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

void func_80045960(Rider *r) {
    Body *b = &r->body;
    Vec3f v;
    Vec3f s;
    f32 w = 0.0f;
    f32 len, f, k, c, d, t, a;

    RR_vec3Zero(&r->unkE8);
    if (r->unk100 == 8) {
        if (1.0f <= r->unk4D4) {
            b->force.z -= r->body.params.mass * r->unkA0 * D_8009F260.unk0[1];
        } else {
            b->force.z -= r->body.params.mass * (r->unk4D4 * r->unkA0 * D_8009F260.unk0[1] + (1.0f - r->unk4D4) * D_8009F260.unk0[0]);
        }
    } else {
        b->force.z -= r->body.params.mass * r->unk9C * D_8009F260.unk0[0];
        RR_vec3Copy(&r->body.vel_next, &v);
        len = RR_vec3Normalize(&v);
        f = (D_8009F260.unk0[2] * len + D_8009F260.unk0[3] * len * len);
        f *= b->params.unk28;
        f *= r->unk508;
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
    if (r->unk100 == 9 || r->unk100 == 2) {
        if (0.0f < r->unk4C8) {
            k = r->params.unk68;
            c = 2.0f * sqrtf(k * b->params.inertia.y);
            d = RR_vec3Dot(&b->ang_vel_next, &r->unkD0);
            if (1.25f < r->unk4C8) {
                a = 0.185f;
            } else {
                a = RR_angleDiff(b->euler_next.y, r->unk4AC * 0.5f - r->params.unk6C);
            }
            t = -k * a - c * d;
            b->torque.x += t * r->unkD0.x;
            b->torque.y += t * r->unkD0.y;
            b->torque.z += t * r->unkD0.z;
            RR_vec3Scale(&b->ang_mom, &b->ang_mom, 0.99f);
            RR_vec3Scale(&b->ang_vel, &b->ang_vel, 0.99f);
            RR_vec3Scale(&b->ang_vel_next, &b->ang_vel_next, 0.99f);
        } else if (r->unk100 == 9) {
            k = r->params.unk68 * 0.25f;
            c = 2.0f * sqrtf(k * b->params.inertia.y);
            d = RR_vec3Dot(&b->ang_vel_next, &r->unkD0);
            t = -k * RR_angleDiff(b->euler_next.y, r->unk4AC) - c * d;
            b->torque.x += t * r->unkD0.x;
            b->torque.y += t * r->unkD0.y;
            b->torque.z += t * r->unkD0.z;
        }
    }
    if (r->unk100 == 10 || r->unk100 == 2) {
        if (b->euler_next.y > r->params.unk74) {
            k = r->params.unk70;
            c = 2.0f * sqrtf(k * b->params.inertia.y);
            d = RR_vec3Dot(&b->ang_vel_next, &r->unkD0);
            t = -k * RR_angleDiff(b->euler_next.y, r->params.unk74) - c * d;
            b->torque.x += t * r->unkD0.x;
            b->torque.y += t * r->unkD0.y;
            b->torque.z += t * r->unkD0.z;
        }
    }
    switch (r->unk100) {
        case 2:
            func_80041F9C(r);
            break;
        case 9:
            func_80042BB8(r);
            break;
        case 10:
            func_80043220(r);
            break;
        case 13:
        case 14:
        case 15:
            func_800415E0(r);
            break;
        case 5:
            func_8004377C(r);
            break;
        case 8:
            func_80043774(r);
            break;
        case 3:
            func_80043D70(r);
            break;
        case 4:
            func_80044358(r);
            break;
        case 12:
            func_80044964(r);
            break;
        case 11:
            func_80044BE0(r);
            break;
        case 6:
            func_80045188(r);
            break;
        case 1:
            func_80044E5C(r);
            break;
    }
    func_80040FC0(r, &r->point[0]);
    func_80040FC0(r, &r->point[1]);
    if (0.0f < r->unk4C8 && r->point[0].unk8C.z < 0.0f) {
        RR_vec3Zero(&r->point[0].unk8C);
    }
    RR_riderPointAddForce(r, &r->point[0]);
    RR_riderPointAddForce(r, &r->point[1]);
    if (r->unk100 == 2) {
        w = RR_vec3Dot(&b->torque, &r->unkB8);
    }
    RR_riderPointAddTorque(r, &r->point[0]);
    RR_riderPointAddTorque(r, &r->point[1]);
    if (r->unk100 == 2) {
        RR_vec3Reject(&b->torque, &r->unkB8, &b->torque);
        RR_vec3Scale(&r->unkB8, &s, w);
        RR_vec3Add(&b->torque, &s, &b->torque);
    }
    func_80039D48(r, &r->point[0]);
    func_80039D48(r, &r->point[1]);
}

