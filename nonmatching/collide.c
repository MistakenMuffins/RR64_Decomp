// Attempts for collide.c's unmatched functions (types and prototypes: see src/collide.c).

// func_80048A64: 7 of 82 in sncmp, one real difference. The ROM tests the root count in $v0 (`bnez $v0` with the
// copy to $v1 in the delay slot); egcs copies first and tests $v1. Tried a switch, nested ifs,
// if/else chains, a u16 count (7-22). Same in the two 2D versions below.
f32 func_80048A64(Vec3f *a, Vec3f *b, f32 ra, Vec3f *c, Vec3f *d, f32 rc) {
    f32 t0, t1;
    f32 vx, vy, vz, px, py, pz;
    s32 n;

    px = a->x - c->x;
    vx = (b->x + c->x) - (a->x + d->x);
    py = a->y - c->y;
    vy = (b->y + c->y) - (a->y + d->y);
    pz = a->z - c->z;
    vz = (b->z + c->z) - (a->z + d->z);
    n = RR_solveQuadratic(vx * vx + vy * vy + vz * vz, (px * vx + py * vy + pz * vz) * 2.0f,
                          px * px + py * py + pz * pz - (ra + rc) * (ra + rc), &t0, &t1);
    if (n == 0) {
        return -99.0f;
    }
    if (n == 2 && t1 < t0) {
        t0 = t1;
    }
    return t0;
}

// func_80048BAC: the 2D version, same single difference (7 of 60 in sncmp's count).
f32 func_80048BAC(Vec2f *a, Vec2f *b, f32 ra, Vec2f *c, Vec2f *d, f32 rc) {
    f32 t0, t1;
    f32 vx, vy, px, py;
    s32 n;

    px = a->x - c->x;
    vx = (b->x + c->x) - (a->x + d->x);
    py = a->y - c->y;
    vy = (b->y + c->y) - (a->y + d->y);
    n = RR_solveQuadratic(vx * vx + vy * vy, (px * vx + py * vy) * 2.0f,
                          px * px + py * py + -(ra + rc) * (ra + rc), &t0, &t1);
    if (n == 0) {
        return -99.0f;
    }
    if (n == 2 && t1 < t0) {
        t0 = t1;
    }
    return t0;
}

// func_80048C9C: 20 of 194 differ, float register choice only (the ROM keeps j in $f24 and
// loads 0.9f into $f20). Tried splitting the dot products into variables.
f32 func_80048C9C(Body *a, Body *b, Hit *h) {
    Vec3f ra, rb, ca, cb, imp;
    f32 ia, ib, rel, ea, eb, j, lim;

    ra.x = a->pos.x + h->t * (a->pos_next.x - a->pos.x);
    ra.y = a->pos.y + h->t * (a->pos_next.y - a->pos.y);
    ra.z = a->pos.z + h->t * (a->pos_next.z - a->pos.z);
    rb.x = b->pos.x + h->t * (b->pos_next.x - b->pos.x);
    rb.y = b->pos.y + h->t * (b->pos_next.y - b->pos.y);
    rb.z = b->pos.z + h->t * (b->pos_next.z - b->pos.z);
    RR_vec3Sub(&h->pos, &ra, &ra);
    RR_vec3Cross(&ra, &h->normal, &ca);
    ia = RR_bodyInertiaAbout(a, &ca, 1);
    RR_vec3Sub(&h->pos, &rb, &rb);
    RR_vec3Cross(&rb, &h->normal, &cb);
    ib = RR_bodyInertiaAbout(b, &cb, 1);
    j = RR_vec3Dot(&b->vel_next, &h->normal) + RR_vec3Dot(&b->ang_vel_next, &cb)
        - RR_vec3Dot(&a->vel_next, &h->normal) - RR_vec3Dot(&a->ang_vel_next, &ca);
    ea = RR_vec3Dot(&ca, &ca);
    eb = RR_vec3Dot(&cb, &cb);
    j = j * 0.9f / (1.0f / a->mass + 1.0f / b->mass + ea / ia + eb / ib);
    lim = D_800A2160 * 0.5f * (a->mass + b->mass);
    if (j < lim) {
        j = lim;
    }
    j += D_800A2164 * 0.5f * (a->mass + b->mass) * h->depth;
    RR_vec3Scale(&h->normal, &imp, j);
    RR_vec3AddMaxLength(&a->impulse, &imp, &a->impulse);
    RR_vec3Scale(&h->normal, &imp, -j);
    RR_vec3AddMaxLength(&b->impulse, &imp, &b->impulse);
    RR_vec3Scale(&ca, &ca, j);
    RR_vec3AddMaxLength(&a->ang_impulse, &ca, &a->ang_impulse);
    RR_vec3Scale(&cb, &cb, -j);
    RR_vec3AddMaxLength(&b->ang_impulse, &cb, &b->ang_impulse);
    return j;
}

// func_8004940C: 71 of 169 differ: the ROM keeps more loop pointers on the stack (radius
// pointers, &h->normal); tried radius pointer locals and an &h->normal local (78-139).
s32 func_8004940C(CBody *a, CBody *b, Hit *h) {
    s32 *na = &a->body.unk2C;
    s32 *nb = &b->body.unk2C;
    SphereSet *pa = &a->prev;
    SphereSet *pb = &b->prev;
    SphereSet *ca = &a->cur;
    SphereSet *cb = &b->cur;
    Vec3f qa, qb;
    f32 best = 1.0f;
    s32 hit = 0;
    s32 i, j;
    f32 t;

    if (a->body.unk188 == 0) {
        func_8004E754(a);
    }
    if (b->body.unk188 == 0) {
        func_8004E754(b);
    }
    h->depth = 0.0f;
    for (i = 0; i < *na; i++) {
        for (j = 0; j < *nb; j++) {
            if (RR_vec3DistanceSq(&pa->p[i], &pb->p[j]) < (CB_RADIUS(a)[i] + CB_RADIUS(b)[j]) * (CB_RADIUS(a)[i] + CB_RADIUS(b)[j])) {
                t = 0.0f;
            } else {
                t = func_80048A64(&pa->p[i], &ca->p[i], CB_RADIUS(a)[i], &pb->p[j], &cb->p[j], CB_RADIUS(b)[j]);
            }
            if (0.0f <= t && t < best) {
                hit = 1;
                best = t;
                h->i = i;
                h->j = j;
                h->t = t;
                RR_vec3Lerp(&pa->p[i], &ca->p[i], &qa, t);
                RR_vec3Lerp(&pb->p[j], &cb->p[j], &qb, t);
                RR_vec3Lerp(&qa, &qb, &h->pos, CB_RADIUS(a)[i] / (CB_RADIUS(a)[i] + CB_RADIUS(b)[j]));
                RR_vec3Sub(&qa, &qb, &h->normal);
                RR_vec3Normalize(&h->normal);
            }
        }
    }
    return hit;
}

// func_800496B0: same loop shape as func_8004940C, not tuned (166 of 204).
f32 func_800496B0(CBody *a, CBody *b) {
    s32 *na = &a->body.unk2C;
    s32 *nb = &b->body.unk2C;
    SphereSet *pa = &a->prev;
    SphereSet *pb = &b->prev;
    SphereSet *ca = &a->cur;
    SphereSet *cb = &b->cur;
    Hit h;
    Vec3f qa, qb;
    f32 max = 0.0f;
    s32 i, j;
    f32 t, d, imp;

    if (a->body.unk188 == 0) {
        func_8004E754(a);
    }
    if (b->body.unk188 == 0) {
        func_8004E754(b);
    }
    for (i = 0; i < *na; i++) {
        for (j = 0; j < *nb; j++) {
            d = RR_vec3DistanceSq(&pa->p[i], &pb->p[j]);
            if (d < (CB_RADIUS(a)[i] + CB_RADIUS(b)[j]) * (CB_RADIUS(a)[i] + CB_RADIUS(b)[j])) {
                t = 0.0f;
            } else {
                t = func_80048A64(&pa->p[i], &ca->p[i], CB_RADIUS(a)[i], &pb->p[j], &cb->p[j], CB_RADIUS(b)[j]);
            }
            if (0.0f <= t && t < 1.0f) {
                h.j = j;
                h.t = t;
                h.i = i;
                RR_vec3Lerp(&pa->p[i], &ca->p[i], &qa, t);
                RR_vec3Lerp(&pb->p[j], &cb->p[j], &qb, t);
                RR_vec3Lerp(&qa, &qb, &h.pos, CB_RADIUS(a)[i] / (CB_RADIUS(a)[i] + CB_RADIUS(b)[j]));
                RR_vec3Sub(&qa, &qb, &h.normal);
                RR_vec3Normalize(&h.normal);
                if (h.t == 0.0f) {
                    h.depth = CB_RADIUS(a)[i] + CB_RADIUS(b)[j] - sqrtf(d);
                } else {
                    h.depth = 0.0f;
                }
                imp = func_80048C9C(&a->body, &b->body, &h);
                if (max < imp) {
                    max = imp;
                }
            }
        }
    }
    return max;
}

// func_8004A2A8: same root-count test as func_80048A64 (7 of 52).
f32 func_8004A2A8(Vec2f *a, Vec2f *b, f32 ra, Vec2f *c, f32 rc) {
    f32 t0, t1;
    f32 vx, vy, px, py;
    s32 n;

    vx = b->x - a->x;
    vy = b->y - a->y;
    px = a->x - c->x;
    py = a->y - c->y;
    n = RR_solveQuadratic(vx * vx + vy * vy, (px * vx + py * vy) * 2.0f,
                          px * px + py * py - (ra + rc) * (ra + rc), &t0, &t1);
    if (n == 0) {
        return -99.0f;
    } else if (n == 2) {
        if (t1 < t0) {
            t0 = t1;
        }
    }
    return t0;
}

// func_8004AFB0: 76 of 205 differ, saved-register choice for the stack parameters (the ROM
// puts v0 in $s5, out in $s2) and the float zero/sign registers swapped.
f32 func_8004AFB0(Vec3f *p, Vec3f *a, f32 r, Vec3f *v0, Vec3f *v1, Vec3f *v2, f32 *out) {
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
