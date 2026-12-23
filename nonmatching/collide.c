// Attempts for collide.c's unmatched functions (types and prototypes: see src/collide.c).

// RR_sphereTriSweepTime: 76 of 205 differ, saved-register choice for the stack parameters (the ROM
// puts v0 in $s5, out in $s2) and the float zero/sign registers swapped.
f32 RR_sphereTriSweepTime(Vec3f *p, Vec3f *a, f32 r, Vec3f *v0, Vec3f *v1, Vec3f *v2, f32 *out) {
    Vec3f n, e1, e2, e3, w, d, q, c;
    f32 s, dist, vd, t, m, dd;
    s32 inside;
    f32 zero;

    RR_vec3Sub(a, p, &d);
    s = 1.0f;
    RR_vec3Sub(v1, v0, &e1);
    RR_vec3Sub(v2, v0, &e2);
    RR_vec3Cross(&e1, &e2, &n);
    RR_vec3Normalize(&n);
    RR_vec3Sub(p, v0, &w);
    dist = RR_vec3Dot(&w, &n);
    zero = 0.0f;
    if (dist < zero) {
        s = -1.0f;
    }
    if (r < dist * s) {
        vd = RR_vec3Dot(&d, &n);
        if (vd * s < zero) {
            s = (r * s - dist) / vd;
        } else {
            s = -99.0f;
        }
        *out = zero;
    } else {
        *out = r - dist * s;
        s = zero;
    }
    t = s;
    if (1.0f < t) {
        return t;
    }
    m = 0.0f;
    if (t < m) {
        return t;
    }
    RR_vec3Lerp(p, a, &q, t);
    inside = 1;
    RR_vec3Sub(&q, v0, &w);
    RR_vec3Cross(&e1, &w, &c);
    if (RR_vec3Dot(&c, &n) < 0.0f) {
        inside = 0;
        dd = RR_vec3SegmentDistance(v0, v1, &q);
        if (m < dd) {
            m = dd;
        }
    }
    RR_vec3Cross(&w, &e2, &c);
    if (RR_vec3Dot(&c, &n) < 0.0f) {
        inside = 0;
        dd = RR_vec3SegmentDistance(v0, v2, &q);
        if (m < dd) {
            m = dd;
        }
    }
    RR_vec3Sub(v2, v1, &e3);
    RR_vec3Sub(&q, v1, &w);
    RR_vec3Cross(&e3, &w, &c);
    if (RR_vec3Dot(&c, &n) < 0.0f) {
        inside = 0;
        dd = RR_vec3SegmentDistance(v1, v2, &q);
        if (m < dd) {
            m = dd;
        }
    }
    if (inside) {
        return t;
    }
    if (m < r) {
        return t;
    }
    return -37.0f;
}
