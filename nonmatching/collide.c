// Attempts for collide.c's unmatched functions (types and prototypes: see src/collide.c).

// RR_sphereSweepTime: 7 of 82 in sncmp, one real difference. The ROM tests the root count in
// $v0 (`bnez $v0` with the copy to $v1 in the delay slot); egcs copies first and tests $v1.
// Tried a switch, nested ifs, if/else chains, a u16 count (7-22). Same in the 2D versions.
f32 RR_sphereSweepTime(Vec3f *a, Vec3f *b, f32 ra, Vec3f *c, Vec3f *d, f32 rc) {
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

// RR_circleSweepTime: the 2D version, same single difference (7 of 60).
f32 RR_circleSweepTime(Vec2f *a, Vec2f *b, f32 ra, Vec2f *c, Vec2f *d, f32 rc) {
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

// RR_bodyPairImpulse: 20 of 194 differ, float register choice only (the ROM keeps j in $f24 and
// loads 0.9f into $f20). Tried splitting the dot products into variables.
f32 RR_bodyPairImpulse(Body *a, Body *b, Hit *h) {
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
// The do/while + `Hit *hp` shape that fixed func_800499E0 was not tried here yet.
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
        RR_bodySpheresUpdate(a);
    }
    if (b->body.unk188 == 0) {
        RR_bodySpheresUpdate(b);
    }
    h->depth = 0.0f;
    for (i = 0; i < *na; i++) {
        for (j = 0; j < *nb; j++) {
            if (RR_vec3DistanceSq(&pa->p[i], &pb->p[j]) < (CB_RADIUS(a)[i] + CB_RADIUS(b)[j]) * (CB_RADIUS(a)[i] + CB_RADIUS(b)[j])) {
                t = 0.0f;
            } else {
                t = RR_sphereSweepTime(&pa->p[i], &ca->p[i], CB_RADIUS(a)[i], &pb->p[j], &cb->p[j], CB_RADIUS(b)[j]);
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
        RR_bodySpheresUpdate(a);
    }
    if (b->body.unk188 == 0) {
        RR_bodySpheresUpdate(b);
    }
    for (i = 0; i < *na; i++) {
        for (j = 0; j < *nb; j++) {
            d = RR_vec3DistanceSq(&pa->p[i], &pb->p[j]);
            if (d < (CB_RADIUS(a)[i] + CB_RADIUS(b)[j]) * (CB_RADIUS(a)[i] + CB_RADIUS(b)[j])) {
                t = 0.0f;
            } else {
                t = RR_sphereSweepTime(&pa->p[i], &ca->p[i], CB_RADIUS(a)[i], &pb->p[j], &cb->p[j], CB_RADIUS(b)[j]);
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
                imp = RR_bodyPairImpulse(&a->body, &b->body, &h);
                if (max < imp) {
                    max = imp;
                }
            }
        }
    }
    return max;
}

// func_800499E0: 2 of 232 differ: in the loop preheader the ROM spills the hoisted &pa
// before copying the zero register (`mov.s $f28, $f24`); egcs copies first. Getting here took
// `Hit *hp = &h`, the zero in a variable set inside `if (i < *n) { ... do {} while }`, the
// `>=` compare (load order), and the qa/qb statement order. Zero as a literal: 132.
f32 func_800499E0(CBody *a, Prop *p) {
    Body *pb = &p->body;
    s32 *n = &a->body.unk2C;
    SphereSet *prev = &a->prev;
    SphereSet *cur = &a->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f qa, qb, p0, p1;
    Vec2f pq, pa;
    f32 max = 0.0f;
    f32 zero;
    s32 i;
    f32 hgt, r, d, t, imp;

    if (a->body.unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    RR_vec3Copy(&pb->pos, &p0);
    p0.z -= p->unk324 * 0.5f;
    RR_vec3Copy(&pb->pos_next, &p1);
    p1.z -= p->unk324 * 0.5f;
    func_80012A30((Vec2f *)&pb->pos, &pq);
    func_80012A30((Vec2f *)&a->body.pos, &pa);
    r = pb->unk4;
    i = 0;
    hgt = p->unk324;
    if (i < *n) {
        zero = 0.0f;
        do {
            func_80012A30((Vec2f *)&a->prev.p[i], &pa);
            d = RR_vec2Distance(&pa, &pq);
            if (a->prev.p[i].z >= p0.z && a->prev.p[i].z <= p0.z + hgt && d < CB_RADIUS(a)[i] + r) {
                hp->depth = CB_RADIUS(a)[i] + r - d;
                t = 0.0f;
                RR_vec3Copy(&a->prev.p[i], &qa);
                RR_vec3Copy(&p0, &qb);
            } else {
                t = RR_circleSweepTime((Vec2f *)&a->prev.p[i], (Vec2f *)&a->cur.p[i], CB_RADIUS(a)[i], (Vec2f *)&p0, (Vec2f *)&p1, r);
                qa.z = a->prev.p[i].z + t * (cur->p[i].z - a->prev.p[i].z);
                qb.z = p0.z + t * (p1.z - p0.z);
                if (qb.z <= qa.z && qa.z <= qb.z + hgt) {
                    qa.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
                    qa.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
                    qb.x = p0.x + t * (p1.x - p0.x);
                    qb.y = p0.y + t * (p1.y - p0.y);
                } else {
                    t = -77.0f;
                }
                hp->depth = 0.0f;
            }
            if (zero <= t && t < 1.0f) {
                hp->t = t;
                hp->i = i;
                hp->normal.x = qa.x - qb.x;
                hp->normal.y = qa.y - qb.y;
                hp->normal.z = zero;
                RR_vec3Normalize(&hp->normal);
                hp->pos.x = qb.x + hp->normal.x * r;
                hp->pos.y = qb.y + hp->normal.y * r;
                hp->pos.z = qa.z;
                imp = RR_bodyPairImpulse(&a->body, pb, hp);
                if (max < imp) {
                    max = imp;
                }
            }
        } while (++i < *n);
    }
    return max;
}

// RR_circlePointSweepTime: same root-count test as RR_sphereSweepTime (7 of 52).
f32 RR_circlePointSweepTime(Vec2f *a, Vec2f *b, f32 ra, Vec2f *c, f32 rc) {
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

// func_8004A378: 2 of 220 differ, the same preheader swap as func_800499E0.
f32 func_8004A378(CBody *a, Vec3f *p, f32 r, f32 hgt, f32 k) {
    s32 *n = &a->body.unk2C;
    SphereSet *prev = &a->prev;
    SphereSet *cur = &a->cur;
    Hit h;
    Hit *hp = &h;
    Vec2f pp, pa, st;
    Vec3f q;
    f32 max;
    f32 zero;
    s32 i;
    f32 d, t, imp;

    func_80012A30((Vec2f *)&a->body.pos, &pa);
    func_80012A30((Vec2f *)p, &pp);
    func_80012A30((Vec2f *)&a->body.step, &st);
    d = RR_vec2Distance(&pa, &pp);
    max = 0.0f;
    if (r + a->body.unk8 + RR_vec2Length(&st) < d) {
        return max;
    }
    if (a->body.unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    i = 0;
    if (i < *n) {
        zero = max;
        do {
            func_80012A30((Vec2f *)&a->prev.p[i], &pa);
            d = RR_vec2Distance(&pa, &pp);
            if (a->prev.p[i].z >= p->z && a->prev.p[i].z <= p->z + hgt && d < CB_RADIUS(a)[i] + r) {
                hp->depth = CB_RADIUS(a)[i] + r - d;
                t = 0.0f;
                RR_vec3Copy(&a->prev.p[i], &q);
            } else {
                t = RR_circlePointSweepTime((Vec2f *)&a->prev.p[i], (Vec2f *)&a->cur.p[i], CB_RADIUS(a)[i], (Vec2f *)p, r);
                q.z = a->prev.p[i].z + t * (cur->p[i].z - a->prev.p[i].z);
                if (p->z <= q.z && q.z <= p->z + hgt) {
                    q.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
                    q.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
                } else {
                    t = -77.0f;
                }
                hp->depth = 0.0f;
            }
            if (zero <= t && t < 1.0f) {
                hp->t = t;
                hp->i = i;
                hp->normal.x = q.x - p->x;
                hp->normal.y = q.y - p->y;
                hp->normal.z = zero;
                RR_vec3Normalize(&hp->normal);
                hp->pos.x = p->x + hp->normal.x * r;
                hp->pos.y = p->y + hp->normal.y * r;
                hp->pos.z = q.z;
                imp = RR_bodyImpulse(&a->body, hp, k + 0.02f);
                if (max < imp) {
                    max = imp;
                }
            }
        } while (++i < *n);
    }
    return max;
}

// func_8004A6E8: the Rider version of func_8004A378 with the landing impulse; 261 of 300,
// mostly saved-register choice (the ROM has rd in $s3, p in $s7, b in $s6) and the ROM
// hoisting &hp->normal, &b->impulse and 1.0f out of the loop.
f32 func_8004A6E8(Rider *rd, Vec3f *p, f32 r, f32 hgt, f32 k) {
    Body *b = &rd->body;
    CBody *c = (CBody *)b;
    s32 *n = &b->unk2C;
    SphereSet *prev = &c->prev;
    SphereSet *cur = &c->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f iv;
    Vec2f pp, pa, st;
    Vec3f q;
    f32 max;
    f32 zero;
    s32 i;
    f32 d, t, imp, v;

    func_80012A30((Vec2f *)&b->pos, &pa);
    func_80012A30((Vec2f *)p, &pp);
    func_80012A30((Vec2f *)&b->step, &st);
    d = RR_vec2Distance(&pa, &pp);
    max = 0.0f;
    if (r + b->unk8 + RR_vec2Length(&st) < d) {
        return max;
    }
    if (b->unk188 == 0) {
        RR_bodySpheresUpdate(c);
    }
    i = 0;
    if (i < *n) {
        zero = max;
        do {
            func_80012A30((Vec2f *)&c->prev.p[i], &pa);
            d = RR_vec2Distance(&pa, &pp);
            if (c->prev.p[i].z >= p->z && c->prev.p[i].z <= p->z + hgt && d < CB_RADIUS(c)[i] + r) {
                hp->depth = CB_RADIUS(c)[i] + r - d;
                t = 0.0f;
                RR_vec3Copy(&c->prev.p[i], &q);
            } else {
                t = RR_circlePointSweepTime((Vec2f *)&c->prev.p[i], (Vec2f *)&c->cur.p[i], CB_RADIUS(c)[i], (Vec2f *)p, r);
                q.z = c->prev.p[i].z + t * (cur->p[i].z - c->prev.p[i].z);
                if (p->z <= q.z && q.z <= p->z + hgt) {
                    q.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
                    q.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
                } else {
                    t = -77.0f;
                }
                hp->depth = 0.0f;
            }
            if (zero <= t && t < 1.0f) {
                hp->t = t;
                hp->i = i;
                hp->normal.x = q.x - p->x;
                hp->normal.y = q.y - p->y;
                hp->normal.z = zero;
                RR_vec3Normalize(&hp->normal);
                hp->pos.x = p->x + hp->normal.x * r;
                hp->pos.y = p->y + hp->normal.y * r;
                hp->pos.z = q.z;
                if (p->z + hgt < b->pos.z + D_800A2174 && func_80048A1C(rd)) {
                    if (rd->unk818 != 0) {
                        continue;
                    }
                    v = -RR_vec3Dot(&rd->body.vel, &hp->normal);
                    if (v < zero) {
                        v = zero;
                    }
                    imp = (D_800A2170 + D_800A216C * v) * b->mass * ((k + 1.0f) * 0.5f);
                    hp->normal.z = D_800A2168;
                    RR_vec3Normalize(&hp->normal);
                    RR_vec3Scale(&hp->normal, &iv, imp);
                    RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                    rd->unk818 = 1;
                } else {
                    if (i == 0 && func_800784B4(rd->unk8)) {
                        func_80078588(&hp->pos, &b->vel, &hp->normal, rd->racer->unk26);
                    }
                    imp = RR_bodyImpulse(b, hp, k + 0.02f);
                }
                if (max < imp) {
                    max = imp;
                }
            }
        } while (++i < *n);
    }
    return max;
}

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
