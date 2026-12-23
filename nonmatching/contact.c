// Attempts for the parked functions of src/contact.c (Rider and RiderPoint in include/bike.h).
// func_800415E0, func_80041F9C and func_80045188 (the largest solvers) were not attempted.

// 178 of 341 differ: the logic (a 3x3 Cramer's-rule solve, one coefficient a 0.0f variable)
// is believed right, but the ROM keeps different values on the stack (frame 8 bytes bigger,
// e at 0x94) and computes dc * dc first. Moving e's statement first: 159.
void func_80043220(Rider *r) {
    Body *b = &r->body;
    Vec3f a, c, d, tc, f, g, m;
    f32 t, dd, k, i, x1, e, y1, q1, q3, q2, u, dc, db, dp, v, q4, e2, w, zero, det, inv;

    RR_vec3Cross(&b->torque, &r->point[0].unk64, &tc);
    RR_vec3Cross(&r->point[0].unk64, &r->unkC4, &a);
    RR_vec3Cross(&r->point[0].unk64, &r->unkD0, &c);
    RR_vec3Cross(&r->point[0].unk64, &r->unkB8, &d);
    if (-0.3f < r->unk598[0]) {
        k = r->unk9C * func_800458F0(r->unk598[0], &r->point[0].unk98, r->body.mass);
    } else {
        k = 0.0f;
    }
    RR_vec3Scale(&a, &f, k);
    RR_vec3Cross(&f, &r->point[0].unk64, &g);
    dc = RR_vec3Dot(&r->point[0].unk64, &r->unkC4);
    dd = RR_vec3Dot(&r->point[0].unk64, &r->unkD0);
    db = RR_vec3Dot(&r->point[0].unk64, &r->unkB8);
    dp = RR_vec3Dot(&r->point[0].unk64, &r->point[0].unk64);
    m.z = b->mass / RR_bodyInertiaAbout(b, &a, 1);
    m.y = b->mass / RR_bodyInertiaAbout(b, &c, 1);
    m.x = b->mass / RR_bodyInertiaAbout(b, &d, 1);
    i = RR_bodyInertiaAbout(b, &b->torque, 1);
    t = func_80037AC0(r) / r->point[0].unk4;
    x1 = RR_vec3Dot(&a, &r->unkB8);
    y1 = RR_vec3Dot(&c, &r->unkB8);
    u = -RR_vec3Dot(&b->torque, &r->unkB8) + RR_vec3Dot(&f, &r->unkB8);
    q1 = -m.y * dc * dd;
    q2 = -m.x * dc * db;
    e = m.z * (dp - dc * dc) + 1.0f;
    v = -RR_vec3Dot(&b->force, &r->unkC4) - b->mass / i * RR_vec3Dot(&tc, &r->unkC4) + k + b->mass / i * RR_vec3Dot(&g, &r->unkC4);
    q4 = -m.z * db * dc;
    q3 = -m.y * db * dd;
    e2 = m.x * (dp - db * db) + 1.0f;
    w = -RR_vec3Dot(&b->force, &r->unkB8) - b->mass / i * RR_vec3Dot(&tc, &r->unkB8) + b->mass / i * RR_vec3Dot(&g, &r->unkB8);
    zero = 0.0f;
    det = x1 * (q3 * q2 - q1 * e2) + e * (y1 * e2 - q3 * zero) + q4 * (q1 * zero - y1 * q2);
    if (det != 0.0f) {
        inv = 1.0f / det;
        r->point[0].unk8C.z = (u * (q3 * q2 - q1 * e2) + v * (y1 * e2 - q3 * zero) + w * (q1 * zero - y1 * q2)) * inv;
        r->point[0].unk8C.y = (u * (e * e2 - q2 * q4) + v * (q4 * zero - x1 * e2) + w * (x1 * q2 - e * zero)) * inv;
        r->point[0].unk8C.x = (u * (q1 * q4 - e * q3) + v * (x1 * q3 - y1 * q4) + w * (e * y1 - x1 * q1)) * inv;
    } else {
        r->point[0].unk8C.z = v;
        r->point[0].unk8C.y = zero;
        r->point[0].unk8C.x = zero;
    }
    if (t < r->point[0].unk8C.x) {
        r->point[0].unk8C.x = t;
    } else if (r->point[0].unk8C.x < -t) {
        r->point[0].unk8C.x = -t;
    }
    r->point[0].unk30 = r->point[0].unk8C.x * r->point[0].unk4;
}
