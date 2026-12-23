// Attempts for the parked functions of src/contact.c (Rider and RiderPoint in include/bike.h).
// func_800415E0 and func_80041F9C (the largest solvers) were not attempted.

// 7 off (342 instructions, the ROM has 341): a 3x3 Cramer's-rule solve, one coefficient a 0.0f
// variable that has to be set before x1. Every register and stack slot agrees; what is left is
// the order of the three products of unk8C.z after the test: the ROM does v's, w's, then u's
// (whose two values come off the stack), this does u's first. Starting with v's puts the u
// coefficient in a register instead of on the stack (60 off). Adding the terms as (w + u) + v
// gets 3 off, but the ROM adds (u + v) + w, so that rounds differently and is not the answer.
// Tried: orders of the terms, factors, det and the three results, named products and
// coefficients, 1.0f / det before or after.
// Second session (about 4,600 variants, still 7 off): the solve in a nested block changes nothing;
// the results must be in the order z, y, x and zero set before w. With single-use
// products computed as tw, tv, tu, then (tu + tv + tw) * inv, the z products come out as w, v, u:
// u's last, as in the ROM, but w and v swapped and other float registers (26 off). The ROM has the u product and its sum
// in $f12, det in $f4 and v's coefficient in $f14; that version has $f8, $f14 and $f12. tv, tw, tu is 53 off or worse. As soon as
// the sum is one variable set several times it gets $f12 and the rest falls into place, but
// egcs's first scheduling pass then moves the u product back to the front (this attempt).
void func_80043220(Rider *r) {
    Body *b = &r->body;
    Vec3f a, c, d, tc, f, g, m;
    f32 n, tv, tw;
    f32 t, dd, k, i, x1, e, y1, q1, q3, q2, u, v, q4, inv, w, det, dp, db, dc, e2, zero;

    RR_vec3Cross(&b->torque, &r->point[0].unk64, &tc);
    RR_vec3Cross(&r->point[0].unk64, &r->unkC4, &a);
    RR_vec3Cross(&r->point[0].unk64, &r->unkD0, &c);
    RR_vec3Cross(&r->point[0].unk64, &r->unkB8, &d);
    if (-0.3f < r->unk598[0]) {
        k = r->unk9C * func_800458F0(r->unk598[0], &r->point[0].unk98, r->body.params.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &r->point[0].unk64, &g);
    dc = RR_vec3Dot(&r->point[0].unk64, &r->unkC4);
    dd = RR_vec3Dot(&r->point[0].unk64, &r->unkD0);
    db = RR_vec3Dot(&r->point[0].unk64, &r->unkB8);
    dp = RR_vec3Dot(&r->point[0].unk64, &r->point[0].unk64);
    m.z = b->params.mass / RR_bodyInertiaAbout(b, &a, 1);
    m.y = b->params.mass / RR_bodyInertiaAbout(b, &c, 1);
    m.x = b->params.mass / RR_bodyInertiaAbout(b, &d, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    t = func_80037AC0(r) / r->point[0].unk4;
    zero = 0.0f;
    x1 = RR_vec3Dot(&a, &r->unkB8);
    y1 = RR_vec3Dot(&c, &r->unkB8);
    u = -RR_vec3Dot(&b->torque, &r->unkB8) + RR_vec3Dot(&f, &r->unkB8);
    e = m.z * (dp - dc * dc) + 1.0f;
    q1 = -m.y * dc * dd;
    q2 = -m.x * dc * db;
    v = -RR_vec3Dot(&b->force, &r->unkC4) - b->params.mass / i * RR_vec3Dot(&tc, &r->unkC4) + k + b->params.mass / i * RR_vec3Dot(&g, &r->unkC4);
    q4 = -m.z * db * dc;
    q3 = -m.y * db * dd;
    e2 = m.x * (dp - db * db) + 1.0f;
    w = -RR_vec3Dot(&b->force, &r->unkB8) - b->params.mass / i * RR_vec3Dot(&tc, &r->unkB8) + b->params.mass / i * RR_vec3Dot(&g, &r->unkB8);
    det = x1 * (q3 * q2 - q1 * e2) + e * (y1 * e2 - q3 * zero) + q4 * (q1 * zero - y1 * q2);
    if (det != 0.0f) {
        tw = w * (q1 * zero - y1 * q2);
        tv = v * (y1 * e2 - q3 * zero);
        n = u * (q3 * q2 - q1 * e2);
        n = n + tv;
        n = n + tw;
        inv = 1.0f / det;
        r->point[0].unk8C.z = n * inv;
        r->point[0].unk8C.y = (u * (e * e2 - q2 * q4) + v * (q4 * zero - x1 * e2) + w * (x1 * q2 - e * zero)) * inv;
        r->point[0].unk8C.x = (u * (q1 * q4 - e * q3) + v * (x1 * q3 - y1 * q4) + w * (e * y1 - x1 * q1)) * inv;
    } else {
        r->point[0].unk8C.z = v;
        r->point[0].unk8C.x = r->point[0].unk8C.y = 0.0f;
    }
    if (t < r->point[0].unk8C.x) {
        r->point[0].unk8C.x = t;
    } else if (r->point[0].unk8C.x < -t) {
        r->point[0].unk8C.x = -t;
    }
    r->point[0].unk30 = r->point[0].unk8C.x * r->point[0].unk4;
}
