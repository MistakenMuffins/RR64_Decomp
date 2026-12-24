// Body collisions (0x800489C0 - 0x8004E828, one original file): swept-sphere tests between
// bodies' collision spheres (up to 4 per body, local offsets and radii in
// Body.spheres), against track triangles and against points, plus the impulse responses.
#include "common.h"
#include "bike.h"
#include "particle.h"
#include "road.h"

static inline f32 *bodyRadii(Body *c) {
    return c->params.spheres.r;
}

extern f32 D_800A2160;
extern f32 D_800A2164;
extern f32 D_800A2168;
extern f32 D_800A216C;
extern f32 D_800A2170;
extern f32 D_800A2174;
extern f32 D_800A2178;
extern f32 D_800A217C;
extern f32 D_800A2180;
extern f32 D_800A2184;
extern f32 D_800A2188;

f32 RR_bodyInertiaAbout(Body *b, Vec3f *n, u16 kind);
void RR_vec3Cross(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
f32 RR_vec3DistanceSq(Vec3f *a, Vec3f *b);
void RR_vec3Lerp(Vec3f *a, Vec3f *b, Vec3f *out, f32 t);
void RR_bodySpheresUpdate(Body *c);
f32 RR_bodyPairImpulse(Body *a, Body *b, struct Hit *h);
void func_80012A30(Vec3f *src, Vec2f *dst);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
f32 RR_vec2Length(Vec2f *v);
s32 RR_riderEvent(Rider *r, s32 event);
void func_80063B50(RacerEvents *e, s32 event, char *name, s32 kind);

f32 RR_circlePointSweepTime(Vec2f *a, Vec2f *b, f32 ra, Vec2f *c, f32 rc);
f32 RR_vec3SegmentDistance(Vec3f *a, Vec3f *b, Vec3f *p);
f32 RR_circleSweepTime(Vec2f *a, Vec2f *b, f32 ra, Vec2f *c, Vec2f *d, f32 rc);
s32 RR_solveQuadratic(f32 a, f32 b, f32 c, f32 *r1, f32 *r2);
void RR_vec3Transform(Vec3f *v, Vec3f *a, Vec3f *b, Vec3f *c, Vec3f *out);

void RR_vec3Reject(Vec3f *a, Vec3f *b, Vec3f *out) {
    Vec3f t;

    RR_vec3Scale(b, &t, RR_vec3Dot(a, b));
    RR_vec3Sub(a, &t, out);
}

s32 func_80048A1C(Bike *k) {
    if (0.0f < k->unk4C8 || k->unk100 == 9 || k->unk100 == 8 || k->unk818 != 0) {
        return 1;
    }
    return 0;
}

f32 RR_sphereSweepTime(Vec3f *a, Vec3f *b, f32 ra, Vec3f *c, Vec3f *d, f32 rc) {
    f32 t0, t1;
    f32 vx, vy, vz, px, py, pz;
    s32 n;
    s32 k;

    px = a->x - c->x;
    vx = (b->x + c->x) - (a->x + d->x);
    py = a->y - c->y;
    vy = (b->y + c->y) - (a->y + d->y);
    pz = a->z - c->z;
    vz = (b->z + c->z) - (a->z + d->z);
    k = RR_solveQuadratic(vx * vx + vy * vy + vz * vz, (px * vx + py * vy + pz * vz) * 2.0f,
                          px * px + py * py + pz * pz - (ra + rc) * (ra + rc), &t0, &t1);
    n = k;
    if (k == 0) {
        return -99.0f;
    }
    if (n == 2 && t1 < t0) {
        t0 = t1;
    }
    return t0;
}

// The 2D version.
f32 RR_circleSweepTime(Vec2f *a, Vec2f *b, f32 ra, Vec2f *c, Vec2f *d, f32 rc) {
    f32 t0, t1;
    f32 vx, vy, px, py;
    s32 n;
    s32 k;

    px = a->x - c->x;
    vx = (b->x + c->x) - (a->x + d->x);
    py = a->y - c->y;
    vy = (b->y + c->y) - (a->y + d->y);
    k = RR_solveQuadratic(vx * vx + vy * vy, (px * vx + py * vy) * 2.0f,
                          px * px + py * py + -(ra + rc) * (ra + rc), &t0, &t1);
    n = k;
    if (k == 0) {
        return -99.0f;
    }
    if (n == 2 && t1 < t0) {
        t0 = t1;
    }
    return t0;
}

// RR_bodyPairImpulse's:

f32 RR_bodyPairImpulse(Body *a, Body *b, Hit *h) {
    Vec3f ra, rb, ca, cb, imp;
    f32 ia, ib, ea, eb, j, lim;
    f32 k = 0.9f;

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
    j *= k;
    j /= (1.0f / a->params.mass + 1.0f / b->params.mass + ea / ia + eb / ib);
    lim = D_800A2160 * 0.5f * (a->params.mass + b->params.mass);
    if (j < lim) {
        j = lim;
    }
    j += D_800A2164 * 0.5f * (a->params.mass + b->params.mass) * h->depth;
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

f32 RR_bodyImpulse(Body *a, Hit *h, f32 s) {
    Vec3f r, c, imp;
    f32 ia, j, e, lim;

    RR_vec3Lerp(&a->pos, &a->pos_next, &r, h->t);
    RR_vec3Sub(&h->pos, &r, &r);
    RR_vec3Cross(&r, &h->normal, &c);
    ia = RR_bodyInertiaAbout(a, &c, 1);
    j = (-RR_vec3Dot(&a->vel_next, &h->normal) - RR_vec3Dot(&a->ang_vel_next, &c)) * s;
    e = RR_vec3Dot(&c, &c);
    j = j / (1.0f / a->params.mass + e / ia);
    lim = D_800A2160 * a->params.mass;
    if (j < lim) {
        j = lim;
    }
    j += D_800A2164 * a->params.mass * h->depth;
    RR_vec3Scale(&h->normal, &imp, j);
    RR_vec3AddMaxLength(&a->impulse, &imp, &a->impulse);
    RR_vec3Scale(&c, &c, j);
    RR_vec3AddMaxLength(&a->ang_impulse, &c, &a->ang_impulse);
    return j;
}

s32 func_80049118(Body *a, Body *b, f32 d) {
    Vec3f v;

    RR_vec3Sub(&a->step, &b->step, &v);
    if (a->params.unk8 + b->params.unk8 + RR_vec3Length(&v) < d) {
        return 0;
    }
    return 1;
}

s32 func_8004918C(Body *a, Body *b, Vec3f *n, f32 d) {
    Vec3f v;
    f32 len, ra, rb;

    RR_vec3Sub(&a->step, &b->step, &v);
    len = RR_vec3Length(&v);
    ra = a->params.unk4 * 1.1f + fabsf(RR_vec3Dot(&a->axis_x, n)) * (a->params.unk8 - a->params.unk4 * 0.9f);
    rb = b->params.unk4 * 1.1f + fabsf(RR_vec3Dot(&b->axis_x, n)) * (b->params.unk8 - b->params.unk4 * 0.9f);
    if (ra + rb + len < d) {
        return 0;
    }
    return 1;
}

s32 func_80049294(Body *a, Body *b, Vec3f *n, f32 d) {
    Vec3f v;
    f32 len;

    RR_vec3Sub(&a->step, &b->step, &v);
    len = RR_vec3Length(&v);
    if (a->params.unk4 * 1.1f + fabsf(RR_vec3Dot(&a->axis_x, n)) * (a->params.unk8 - a->params.unk4 * 0.9f) + b->params.unk8 + len < d) {
        return 0;
    }
    return 1;
}

s32 func_80049358(Body *a, Prop *p, Vec3f *n, f32 d) {
    Body *b = &p->body;
    Vec3f v;
    f32 len;

    RR_vec3Sub(&a->step, &b->step, &v);
    v.z = 0.0f;
    len = RR_vec3Length(&v);
    if (a->params.unk4 + fabsf(RR_vec3Dot(&a->axis_x, n)) * (a->params.unk8 - a->params.unk4) + b->params.unk4 + len < d) {
        return 0;
    }
    return 1;
}

s32 func_8004940C(Body *a, Body *b, Hit *h) {
    s32 *na = &a->params.spheres.count;
    s32 *nb = &b->params.spheres.count;
    SphereSet *pa = &a->prev;
    SphereSet *pb = &b->prev;
    SphereSet *ca = &a->cur;
    SphereSet *cb = &b->cur;
    Vec3f qa, qb;
    f32 best = 1.0f;
    s32 hit = 0;
    s32 i, j;
    f32 t;

    if (a->unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    if (b->unk188 == 0) {
        RR_bodySpheresUpdate(b);
    }
    h->depth = 0.0f;
    for (i = 0; i < *na; i++) {
        for (j = 0; j < *nb; j++) {
            if (RR_vec3DistanceSq(&pa->p[i], &pb->p[j]) < (bodyRadii(a)[i] + bodyRadii(b)[j]) * (bodyRadii(a)[i] + bodyRadii(b)[j])) {
                t = 0.0f;
            } else {
                t = RR_sphereSweepTime(&pa->p[i], &ca->p[i], bodyRadii(a)[i], &pb->p[j], &cb->p[j], bodyRadii(b)[j]);
            }
            if (0.0f <= t && t < best) {
                hit = 1;
                best = t;
                h->i = i;
                h->j = j;
                h->t = t;
                RR_vec3Lerp(&pa->p[i], &ca->p[i], &qa, t);
                RR_vec3Lerp(&pb->p[j], &cb->p[j], &qb, t);
                RR_vec3Lerp(&qa, &qb, &h->pos, bodyRadii(a)[i] / (bodyRadii(a)[i] + bodyRadii(b)[j]));
                RR_vec3Sub(&qa, &qb, &h->normal);
                RR_vec3Normalize(&h->normal);
            }
        }
    }
    return hit;
}

f32 func_800496B0(Body *a, Body *b) {
    s32 *na = &a->params.spheres.count;
    s32 *nb = &b->params.spheres.count;
    SphereSet *pa = &a->prev;
    SphereSet *pb = &b->prev;
    SphereSet *ca = &a->cur;
    SphereSet *cb = &b->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f qa, qb;
    f32 max = 0.0f;
    s32 i, j;
    f32 t, d, imp;

    if (a->unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    if (b->unk188 == 0) {
        RR_bodySpheresUpdate(b);
    }
    for (i = 0; i < *na; i++) {
        for (j = 0; j < *nb; j++) {
            d = RR_vec3DistanceSq(&pa->p[i], &pb->p[j]);
            if (d < (bodyRadii(a)[i] + bodyRadii(b)[j]) * (bodyRadii(a)[i] + bodyRadii(b)[j])) {
                t = 0.0f;
            } else {
                t = RR_sphereSweepTime(&pa->p[i], &ca->p[i], bodyRadii(a)[i], &pb->p[j], &cb->p[j], bodyRadii(b)[j]);
            }
            if (0.0f <= t && t < 1.0f) {
                hp->i = i;
                hp->j = j;
                hp->t = t;
                RR_vec3Lerp(&pa->p[i], &ca->p[i], &qa, t);
                RR_vec3Lerp(&pb->p[j], &cb->p[j], &qb, t);
                RR_vec3Lerp(&qa, &qb, &hp->pos, bodyRadii(a)[i] / (bodyRadii(a)[i] + bodyRadii(b)[j]));
                RR_vec3Sub(&qa, &qb, &hp->normal);
                RR_vec3Normalize(&hp->normal);
                if (hp->t == 0.0f) {
                    d = sqrtf(d);
                    hp->depth = bodyRadii(a)[i] + bodyRadii(b)[j] - d;
                } else {
                    hp->depth = 0.0f;
                }
                imp = RR_bodyPairImpulse(a, b, hp);
                if (max < imp) {
                    max = imp;
                }
            }
        }
    }
    return max;
}

f32 func_800499E0(Body *a, Prop *p) {
    Body *pb = &p->body;
    s32 *n = &a->params.spheres.count;
    SphereSet *prev = &a->prev;
    SphereSet *cur = &a->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f qa, qb, p0, p1;
    Vec2f pq, pa;
    f32 max = 0.0f;
    s32 i;
    f32 hgt, r, d, t, imp;

    if (a->unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    RR_vec3Copy(&pb->pos, &p0);
    p0.z -= p->unk324 * 0.5f;
    RR_vec3Copy(&pb->pos_next, &p1);
    p1.z -= p->unk324 * 0.5f;
    func_80012A30(&pb->pos, &pq);
    func_80012A30(&a->pos, &pa);
    r = pb->params.unk4;
    hgt = p->unk324;
    for (i = 0; i < *n; i++) {
        func_80012A30(&a->prev.p[i], &pa);
        d = RR_vec2Distance(&pa, &pq);
        if (a->prev.p[i].z >= p0.z && a->prev.p[i].z <= p0.z + hgt && d < bodyRadii(a)[i] + r) {
            hp->depth = bodyRadii(a)[i] + r - d;
            t = 0.0f;
            RR_vec3Copy(&a->prev.p[i], &qa);
            RR_vec3Copy(&p0, &qb);
        } else {
            t = RR_circleSweepTime((Vec2f *)&a->prev.p[i], (Vec2f *)&a->cur.p[i], bodyRadii(a)[i], (Vec2f *)&p0, (Vec2f *)&p1, r);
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
        if (0.0f <= t && t < 1.0f) {
            hp->t = t;
            hp->i = i;
            hp->normal.x = qa.x - qb.x;
            hp->normal.y = qa.y - qb.y;
            hp->normal.z = 0.0f;
            RR_vec3Normalize(&hp->normal);
            hp->pos.x = qb.x + hp->normal.x * r;
            hp->pos.y = qb.y + hp->normal.y * r;
            hp->pos.z = qa.z;
            imp = RR_bodyPairImpulse(a, pb, hp);
            if (max < imp) {
                max = imp;
            }
        }
    }
    return max;
}

f32 func_80049D80(Bike *bk, Prop *p) {
    Body *a = &bk->body;
    Body *pb = &p->body;
    s32 *n = &a->params.spheres.count;
    SphereSet *prev = &a->prev;
    SphereSet *cur = &a->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f qa, qb, p0, p1, iv, nn;
    Vec2f pq, pa;
    f32 max = 0.0f;
    s32 i;
    f32 hgt, r, d, t, imp;

    if (a->unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    RR_vec3Copy(&pb->pos, &p0);
    p0.z -= p->unk324 * 0.5f;
    RR_vec3Copy(&pb->pos_next, &p1);
    p1.z -= p->unk324 * 0.5f;
    func_80012A30(&pb->pos, &pq);
    func_80012A30(&a->pos, &pa);
    r = pb->params.unk4;
    hgt = p->unk324;
    for (i = 0; i < *n; i++) {
        if (bk->unk818 != 0) {
            continue;
        }
        func_80012A30(&a->prev.p[i], &pa);
        d = RR_vec2Distance(&pa, &pq);
        if (a->prev.p[i].z >= p0.z && a->prev.p[i].z <= p0.z + hgt && d < bodyRadii(a)[i] + r) {
            hp->depth = bodyRadii(a)[i] + r - d;
            t = 0.0f;
            RR_vec3Copy(&a->prev.p[i], &qa);
            RR_vec3Copy(&p0, &qb);
        } else {
            t = RR_circleSweepTime((Vec2f *)&a->prev.p[i], (Vec2f *)&a->cur.p[i], bodyRadii(a)[i], (Vec2f *)&p0, (Vec2f *)&p1, r);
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
        if (0.0f <= t && t < 1.0f) {
            hp->t = t;
            hp->i = i;
            hp->normal.x = qa.x - qb.x;
            hp->normal.y = qa.y - qb.y;
            hp->normal.z = 0.0f;
            RR_vec3Normalize(&hp->normal);
            hp->pos.x = qb.x + hp->normal.x * r;
            hp->pos.y = qb.y + hp->normal.y * r;
            hp->pos.z = qa.z;
            if (func_80048A1C(bk)) {
                imp = RR_vec3Dot(&pb->vel_next, &hp->normal) - RR_vec3Dot(&a->vel_next, &hp->normal);
                imp /= 1.0f / a->params.mass + 1.0f / pb->params.mass;
                imp += 2.0f;
                imp *= 2.0f * D_800A216C;
                RR_vec3Copy(&hp->normal, &nn);
                nn.z = D_800A2168;
                RR_vec3Normalize(&nn);
                RR_vec3Scale(&nn, &iv, imp);
                RR_vec3AddMaxLength(&a->impulse, &iv, &a->impulse);
                RR_vec3Scale(&hp->normal, &iv, -imp);
                RR_vec3AddMaxLength(&pb->impulse, &iv, &pb->impulse);
                bk->unk818 = 1;
                bk->unk578[1] = 1;
                if (p->unkC == 1 || p->unkC == 3) {
                    bk->unk588 = p->body.pos.z + p->unk324 * 0.5f;
                } else {
                    bk->unk588 = p->body.pos.z + p->body.params.spheres.r[0];
                }
            } else {
                imp = RR_bodyPairImpulse(a, pb, hp);
            }
            if (max < imp) {
                max = imp;
            }
        }
    }
    return max;
}

// A moving circle against a fixed one.
f32 RR_circlePointSweepTime(Vec2f *a, Vec2f *b, f32 ra, Vec2f *c, f32 rc) {
    f32 t0, t1;
    f32 vx, vy, px, py;
    s32 n;
    s32 k;

    vx = b->x - a->x;
    vy = b->y - a->y;
    px = a->x - c->x;
    py = a->y - c->y;
    k = RR_solveQuadratic(vx * vx + vy * vy, (px * vx + py * vy) * 2.0f,
                          px * px + py * py - (ra + rc) * (ra + rc), &t0, &t1);
    n = k;
    if (k == 0) {
        return -99.0f;
    }
    if (n == 2 && t1 < t0) {
        t0 = t1;
    }
    return t0;
}

// func_8004A378's and func_8004A6E8's:

f32 func_8004A378(Body *a, Vec3f *p, f32 r, f32 hgt, f32 k) {
    s32 *n = &a->params.spheres.count;
    SphereSet *prev = &a->prev;
    SphereSet *cur = &a->cur;
    Hit h;
    Hit *hp = &h;
    Vec2f pp, pa, st;
    Vec3f q;
    f32 max;
    s32 i;
    f32 d, t, imp;

    func_80012A30(&a->pos, &pa);
    func_80012A30(p, &pp);
    func_80012A30(&a->step, &st);
    d = RR_vec2Distance(&pa, &pp);
    max = 0.0f;
    if (r + a->params.unk8 + RR_vec2Length(&st) < d) {
        return max;
    }
    if (a->unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    for (i = 0; i < *n; i++) {
        func_80012A30(&a->prev.p[i], &pa);
        d = RR_vec2Distance(&pa, &pp);
        if (a->prev.p[i].z >= p->z && a->prev.p[i].z <= p->z + hgt && d < bodyRadii(a)[i] + r) {
            hp->depth = bodyRadii(a)[i] + r - d;
            t = 0.0f;
            RR_vec3Copy(&a->prev.p[i], &q);
        } else {
            t = RR_circlePointSweepTime((Vec2f *)&a->prev.p[i], (Vec2f *)&a->cur.p[i], bodyRadii(a)[i], (Vec2f *)p, r);
            q.z = a->prev.p[i].z + t * (cur->p[i].z - a->prev.p[i].z);
            if (p->z <= q.z && q.z <= p->z + hgt) {
                q.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
                q.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            } else {
                t = -77.0f;
            }
            hp->depth = 0.0f;
        }
        if (0.0f <= t && t < 1.0f) {
            hp->t = t;
            hp->i = i;
            hp->normal.x = q.x - p->x;
            hp->normal.y = q.y - p->y;
            hp->normal.z = 0.0f;
            RR_vec3Normalize(&hp->normal);
            hp->pos.x = p->x + hp->normal.x * r;
            hp->pos.y = p->y + hp->normal.y * r;
            hp->pos.z = q.z;
            imp = RR_bodyImpulse(a, hp, k + 0.02f);
            if (max < imp) {
                max = imp;
            }
        }
    }
    return max;
}

f32 func_8004A6E8(Bike *bk, Vec3f *p, f32 r, f32 hgt, f32 k) {
    Body *b = &bk->body;
    Body *c = b;
    s32 *n = &b->params.spheres.count;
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
    f32 d, t, imp;

    func_80012A30(&b->pos, &pa);
    func_80012A30(p, &pp);
    func_80012A30(&b->step, &st);
    d = RR_vec2Distance(&pa, &pp);
    max = 0.0f;
    if (r + b->params.unk8 + RR_vec2Length(&st) < d) {
        return max;
    }
    if (b->unk188 == 0) {
        RR_bodySpheresUpdate(c);
    }
    i = 0;
    if (i < *n) {
        zero = max;
        do {
            func_80012A30(&c->prev.p[i], &pa);
            d = RR_vec2Distance(&pa, &pp);
            if (c->prev.p[i].z >= p->z && c->prev.p[i].z <= p->z + hgt && d < bodyRadii(c)[i] + r) {
                hp->depth = bodyRadii(c)[i] + r - d;
                t = 0.0f;
                RR_vec3Copy(&c->prev.p[i], &q);
            } else {
                t = RR_circlePointSweepTime((Vec2f *)&c->prev.p[i], (Vec2f *)&c->cur.p[i], bodyRadii(c)[i], (Vec2f *)p, r);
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
                if (p->z + hgt < b->pos.z + D_800A2174 && func_80048A1C(bk)) {
                    if (bk->unk818 != 0) {
                        continue;
                    }
                    imp = -RR_vec3Dot(&bk->body.vel, &hp->normal);
                    if (imp < zero) {
                        imp = zero;
                    }
                    imp = D_800A2170 + D_800A216C * imp;
                    imp *= b->params.mass;
                    imp *= (k + 1.0f) * 0.5f;
                    hp->normal.z = D_800A2168;
                    RR_vec3Normalize(&hp->normal);
                    RR_vec3Scale(&hp->normal, &iv, imp);
                    RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                    bk->unk818 = 1;
                } else {
                    if (i == 0 && func_800784B4(bk->inst)) {
                        func_80078588(&hp->pos, &b->vel, &hp->normal, bk->racer->unk26);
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

s32 func_8004AB98(Rider *rd, Vec3f *p, f32 r, f32 h, s32 event) {
    Vec2f pp, pk, st;
    Vec3f q;
    f32 d, t;
    s32 i;
    Body *c = &rd->body;
    s32 *n = &rd->body.params.spheres.count;
    SphereSet *cur = &c->cur;

    func_80012A30(&rd->body.pos, &pk);
    func_80012A30(p, &pp);
    func_80012A30(&rd->body.step, &st);
    d = RR_vec2Distance(&pk, &pp);
    if (r + c->params.unk8 + RR_vec2Length(&st) < d) {
        return 0;
    }
    p->z -= 4.0f;
    if (c->unk188 == 0) {
        RR_bodySpheresUpdate(c);
    }
    for (i = 0; i < *n; i++) {
        func_80012A30(&c->prev.p[i], &pk);
        d = RR_vec2Distance(&pk, &pp);
        if (p->z <= c->prev.p[i].z && c->prev.p[i].z <= p->z + h && d < bodyRadii(c)[i] + r) {
            t = 0.0f;
        } else {
            t = RR_circlePointSweepTime((Vec2f *)&c->prev.p[i], (Vec2f *)&c->cur.p[i], bodyRadii(c)[i], (Vec2f *)p, r);
            q.z = c->prev.p[i].z + t * (cur->p[i].z - c->prev.p[i].z);
            if (!(p->z <= q.z && q.z <= p->z + h)) {
                t = -77.0f;
            }
        }
        if (0.0f <= t && t < 1.0f) {
            p->z += 4.0f;
            return RR_riderEvent(rd, event);
        }
    }
    p->z += 4.0f;
    return 0;
}

f32 RR_sphereWallSweepTime(Vec3f *p, Vec3f *a, f32 r, Vec3f *b, Vec3f *c, f32 *out) {
    Vec3f n, e, up, w, d;
    f32 s, dist, vd, t;

    s = 1.0f;
    up.x = up.y = 0.0f;
    up.z = 1.0f;
    RR_vec3Sub(a, p, &d);
    RR_vec3Sub(c, b, &e);
    RR_vec3Cross(&up, &e, &n);
    RR_vec3Normalize(&n);
    RR_vec3Sub(p, b, &w);
    dist = RR_vec3Dot(&w, &n);
    if (dist < 0.0f) {
        s = -1.0f;
    }
    if (r < dist * s) {
        vd = RR_vec3Dot(&d, &n);
        if (vd * s < 0.0f) {
            t = (r * s - dist) / vd;
        } else {
            t = -99.0f;
        }
        *out = 0.0f;
    } else {
        *out = r - dist * s;
        t = 0.0f;
    }
    return t;
}

f32 RR_sphereTriSweepTime(Vec3f *p, Vec3f *a, f32 r, Vec3f *v0, Vec3f *v1, Vec3f *v2, f32 *out) {
    Vec3f n, e1, e2, e3, w, d, q, c;
    f32 sign, dist, vd, t, m, dd;
    s32 inside;

    RR_vec3Sub(a, p, &d);
    sign = 1.0f;
    RR_vec3Sub(v1, v0, &e1);
    RR_vec3Sub(v2, v0, &e2);
    RR_vec3Cross(&e1, &e2, &n);
    RR_vec3Normalize(&n);
    RR_vec3Sub(p, v0, &w);
    dist = RR_vec3Dot(&w, &n);
    if (dist < 0.0f) {
        sign = -1.0f;
    }
    if (r < dist * sign) {
        vd = RR_vec3Dot(&d, &n);
        if (vd * sign < 0.0f) {
            *out = 0.0f;
            t = (r * sign - dist) / vd;
        } else {
            *out = 0.0f;
            t = -99.0f;
        }
    } else {
        *out = r - dist * sign;
        t = 0.0f;
    }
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
    if (inside || m < r) {
        return t;
    }
    return -37.0f;
}

// A body's spheres against an upright wall: bottom edge v0 - v1 (it may slope), height hgt. Applies
// an impulse for each sphere that touches it and returns the largest one.
f32 func_8004B2E4(Body *a, Vec3f *v0, Vec3f *v1, f32 hgt) {
    BodySpheres *bs = &a->params.spheres;
    s32 *n = &bs->count;
    SphereSet *prev = &a->prev;
    SphereSet *cur = &a->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f c, q, up, dir, nrm, w, d;
    f32 depth;
    f32 max = 0.0f;
    f32 s;
    s32 i;
    f32 t, imp, dist, side, slope, inv, u, m, z;

    s = side = 1.0f;
    up.x = up.y = 0.0f;
    up.z = 1.0f;
    RR_vec3Sub(v1, v0, &dir);
    RR_vec3Cross(&up, &dir, &nrm);
    RR_vec3Normalize(&nrm);
    RR_vec3Sub(&a->pos, v0, &w);
    t = RR_vec3Dot(&w, &nrm);
    if (t < 0.0f) {
        s = -1.0f;
    }
    if (a->params.unk8 < t * s && a->params.unk8 < (t + RR_vec3Dot(&a->step, &nrm)) * s) {
        return max;
    }
    if (a->unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    slope = dir.z;
    dir.z = 0.0f;
    inv = 1.0f / RR_vec3Normalize(&dir);
    for (i = 0; i < *n; i++) {
        t = RR_sphereWallSweepTime(&prev->p[i], &cur->p[i], bs->r[i], v0, v1, &depth);
        if (0.0f <= t && t < 1.0f) {
            q.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            q.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            q.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            RR_vec3Sub(&q, v0, &d);
            u = RR_vec3Dot(&d, &dir) * inv;
            m = bs->r[i] * inv;
            if (0.0f - m <= u && u <= m + 1.0f) {
                z = v0->z + slope * u;
                if (z - bs->r[i] <= q.z && q.z <= z + hgt + bs->r[i]) {
                    hp->t = t;
                    RR_vec3Copy(&q, &c);
                    hp->i = i;
                    if (hp->t == 0.0f) {
                        hp->depth = depth;
                    } else {
                        hp->depth = 0.0f;
                    }
                    RR_vec3Sub(&c, v0, &d);
                    dist = RR_vec3Dot(&d, &nrm);
                    side = 1.0f;
                    if (dist < 0.0f) {
                        side = -1.0f;
                    }
                    if (0.0f < s) {
                        RR_vec3Copy(&nrm, &hp->normal);
                    } else {
                        hp->normal.x = -nrm.x;
                        hp->normal.y = -nrm.y;
                        hp->normal.z = 0.0f;
                    }
                    if (s != side) {
                        dist = 0.0f;
                    }
                    hp->pos.x = c.x - hp->normal.x * dist * side;
                    hp->pos.y = c.y - hp->normal.y * dist * side;
                    hp->pos.z = c.z;
                    imp = RR_bodyImpulse(a, hp, 1.02f);
                    if (max < imp) {
                        max = imp;
                    }
                }
            }
        }
    }
    return max;
}

// The bike's version of func_8004B2E4, over five spheres: the body, the two wheels and two
// along the body's x axis. Spheres 1 and 2 see the wall 0.25 lower. A bike in the air or
// on its rear wheel (func_80048A1C) that comes over the top is thrown up and over once (unk818), noting the top's height (unk578, unk584 - unk594).
f32 func_8004B758(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt) {
    Body *b = &bk->body;
    Hit h;
    Hit *hp = &h;
    Vec3f prev[5];
    Vec3f cur[5];
    f32 radii[5];
    Vec3f iv, c, q, up, dir, nrm, w, d, old;
    f32 depth;
    f32 s;
    f32 max = 0.0f;
    s32 i;
    f32 slope, inv, full;
    f32 t, imp, dist, side, u, m, x;

    s = side = 1.0f;
    up.x = up.y = 0.0f;
    up.z = 1.0f;
    RR_vec3Sub(v1, v0, &dir);
    RR_vec3Cross(&up, &dir, &nrm);
    RR_vec3Normalize(&nrm);
    RR_vec3Sub(&bk->body.pos, v0, &w);
    t = RR_vec3Dot(&w, &nrm);
    if (t < 0.0f) {
        s = -1.0f;
    }
    if (b->params.unk8 < t * s && b->params.unk8 < (t + RR_vec3Dot(&bk->body.step, &nrm)) * s) {
        return max;
    }
    RR_vec3Copy(&b->pos, &prev[0]);
    RR_vec3Copy(&b->pos_next, &cur[0]);
    radii[0] = b->params.unk4;
    RR_vec3Copy(&bk->wheel[0].unk40, &prev[1]);
    RR_vec3Copy(&bk->wheel[0].unk4C, &cur[1]);
    radii[1] = bk->wheel[0].unk8;
    RR_vec3Copy(&bk->wheel[1].unk40, &prev[2]);
    RR_vec3Copy(&bk->wheel[1].unk4C, &cur[2]);
    radii[2] = bk->wheel[1].unk8;
    prev[3].x = bk->params.unk30 * 0.5f * b->axis_x.x + bk->params.unk20 * b->axis_z.x;
    prev[3].y = bk->params.unk30 * 0.5f * b->axis_x.y + bk->params.unk20 * b->axis_z.y;
    prev[3].z = bk->params.unk30 * 0.5f * b->axis_x.z + bk->params.unk20 * b->axis_z.z;
    RR_vec3Add(&prev[3], &b->pos, &prev[3]);
    RR_vec3Copy(&bk->unk524, &cur[3]);
    radii[3] = bk->params.unk28;
    x = bk->params.unk30 * -0.5f;
    prev[4].x = x * b->axis_x.x + bk->params.unk24 * b->axis_z.x;
    prev[4].y = x * b->axis_x.y + bk->params.unk24 * b->axis_z.y;
    prev[4].z = x * b->axis_x.z + bk->params.unk24 * b->axis_z.z;
    RR_vec3Add(&prev[4], &b->pos, &prev[4]);
    RR_vec3Copy(&bk->unk530, &cur[4]);
    radii[4] = bk->params.unk2C;
    slope = dir.z;
    dir.z = 0.0f;
    inv = 1.0f / RR_vec3Normalize(&dir);
    full = hgt;
    for (i = 0; i < 5; i++) {
        if (i == 1 || i == 2) {
            hgt = full - 0.25f;
        } else {
            hgt = full;
        }
        t = RR_sphereWallSweepTime(&prev[i], &cur[i], radii[i], v0, v1, &depth);
        if (0.0f <= t && t < 1.0f) {
            q.x = prev[i].x + t * (cur[i].x - prev[i].x);
            q.y = prev[i].y + t * (cur[i].y - prev[i].y);
            q.z = prev[i].z + t * (cur[i].z - prev[i].z);
            RR_vec3Sub(&q, v0, &d);
            u = RR_vec3Dot(&d, &dir) * inv;
            m = radii[i] * inv;
            if (0.0f - m <= u && u <= m + 1.0f) {
                if (v0->z + slope * u - radii[i] <= q.z && q.z <= v0->z + slope * u + hgt + radii[i]) {
                    hp->t = t;
                    RR_vec3Copy(&q, &c);
                    hp->i = i;
                    if (hp->t == 0.0f) {
                        hp->depth = depth;
                    } else {
                        hp->depth = 0.0f;
                    }
                    RR_vec3Sub(&c, v0, &d);
                    dist = RR_vec3Dot(&d, &nrm);
                    side = 1.0f;
                    if (dist < 0.0f) {
                        side = -1.0f;
                    }
                    if (0.0f < s) {
                        RR_vec3Copy(&nrm, &hp->normal);
                    } else {
                        hp->normal.x = -nrm.x;
                        hp->normal.y = -nrm.y;
                        hp->normal.z = 0.0f;
                    }
                    if (s != side) {
                        dist = 0.0f;
                    }
                    hp->pos.x = c.x - hp->normal.x * dist * side;
                    hp->pos.y = c.y - hp->normal.y * dist * side;
                    hp->pos.z = c.z;
                    if (v0->z + slope * u + hgt < b->pos.z + D_800A2174
                        && (RR_vec3Dot(&bk->unkB8, &hp->normal) <= D_800A2188 || v0->z + slope * u + hgt < b->pos.z)
                        && func_80048A1C(bk)) {
                        if (bk->unk818 != 0) {
                            continue;
                        }
                        imp = -RR_vec3Dot(&bk->body.vel, &hp->normal);
                        if (imp < 0.0f) {
                            imp = 0.0f;
                        }
                        imp = D_800A2170 + D_800A216C * imp;
                        imp *= b->params.mass;
                        bk->unk578[0] = 1;
                        bk->unk584 = v0->z + slope * u + hgt;
                        bk->unk578[3] = 1;
                        bk->unk590 = v0->z + slope * u + hgt;
                        bk->unk578[2] = 1;
                        bk->unk58C = v0->z + slope * u + hgt;
                        bk->unk578[1] = 1;
                        bk->unk588 = v0->z + slope * u + hgt;
                        bk->unk578[4] = 1;
                        bk->unk594 = v0->z + slope * u + hgt;
                        hp->normal.z = D_800A2168;
                        RR_vec3Normalize(&hp->normal);
                        RR_vec3Scale(&hp->normal, &iv, imp);
                        RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                        bk->unk818 = 1;
                    } else if (i == 0) {
                        if (func_800784B4(bk->inst)) {
                            func_80078588(&hp->pos, &b->vel, &hp->normal, bk->racer->unk26);
                        }
                        RR_vec3Copy(&b->impulse, &old);
                        imp = RR_bodyImpulse(b, hp, 1.02f);
                        RR_vec3Sub(&b->impulse, &old, &iv);
                        RR_vec3Add(&bk->unkF4, &iv, &bk->unkF4);
                    } else {
                        imp = RR_bodyImpulse(b, hp, 1.02f);
                    }
                    if (max < imp) {
                        max = imp;
                    }
                }
            }
        }
    }
    return max;
}

// A body's spheres against one track triangle (v1 is the corner both edges start from). Applies an
// impulse for each sphere that touches it and returns the largest one.
f32 func_8004BF5C(Body *a, Vec3f *v0, Vec3f *v1, Vec3f *v2) {
    BodySpheres *bs = &a->params.spheres;
    s32 *n = &bs->count;
    SphereSet *prev = &a->prev;
    SphereSet *cur = &a->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f e2, e1, c, q, nrm, w, d;
    f32 depth;
    f32 max;
    f32 s;
    s32 i;
    f32 t, imp, dist, side;

    RR_vec3Sub(v0, v1, &e1);
    RR_vec3Sub(v2, v1, &e2);
    RR_vec3Cross(&e2, &e1, &nrm);
    RR_vec3Normalize(&nrm);
    RR_vec3Sub(&a->pos, v1, &w);
    dist = RR_vec3Dot(&w, &nrm);
    max = 0.0f;
    s = 1.0f;
    if (dist < 0.0f) {
        s = -1.0f;
    }
    if (a->params.unk8 < dist * s && a->params.unk8 < (dist + RR_vec3Dot(&a->step, &nrm)) * s) {
        return max;
    }
    if (a->unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    for (i = 0; i < *n; i++) {
        t = RR_sphereTriSweepTime(&prev->p[i], &cur->p[i], bs->r[i], v0, v1, v2, &depth);
        if (0.0f <= t && t < 1.0f) {
            q.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            q.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            q.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            hp->t = t;
            RR_vec3Copy(&q, &c);
            hp->i = i;
            if (hp->t == 0.0f) {
                hp->depth = depth;
            } else {
                hp->depth = 0.0f;
            }
            RR_vec3Sub(&c, v1, &d);
            dist = RR_vec3Dot(&d, &nrm);
            side = 1.0f;
            if (dist < 0.0f) {
                side = -1.0f;
            }
            if (0.0f < s) {
                RR_vec3Copy(&nrm, &hp->normal);
            } else {
                RR_vec3Scale(&nrm, &hp->normal, -1.0f);
            }
            if (s != side) {
                dist = 0.0f;
            }
            hp->pos.x = c.x - hp->normal.x * dist * side;
            hp->pos.y = c.y - hp->normal.y * dist * side;
            hp->pos.z = c.z - hp->normal.z * dist * side;
            imp = RR_bodyImpulse(a, hp, 1.02f);
            if (max < imp) {
                max = imp;
            }
        }
    }
    return max;
}

// Sweeps a sphere (centre p to a, radius r) against an upright box: front face v0 - v1, thickness k
// behind it, height ignored. Returns the time of the first touch and the touched side's normal in n.
// Already touching: 0, with the overlap in *depth, or -137.314163 if the centre is inside the box.
// Never touching: -99.
f32 func_8004C308(Vec3f *p, Vec3f *a, f32 r, Vec3f *v0, Vec3f *v1, f32 k, Vec3f *n, f32 *depth) {
    Vec3f dir, up, w;
    f32 len, d0, d1, e0, e1, t, u;

    up.x = up.y = 0.0f;
    up.z = 1.0f;
    RR_vec3Sub(v0, v1, &dir);
    len = RR_vec3Normalize(&dir);
    RR_vec3Cross(&up, &dir, n);
    // d: distance in front of the face, e: distance past the v1 end (the v0 end is at -len).
    RR_vec3Sub(p, v1, &w);
    d0 = RR_vec3Dot(&w, n);
    e0 = -RR_vec3Dot(&w, &dir);
    RR_vec3Sub(a, v1, &w);
    d1 = RR_vec3Dot(&w, n);
    e1 = -RR_vec3Dot(&w, &dir);
    *depth = 0.0f;
    if (r < d0) {
        if (r < d1) {
            return -99.0f;
        }
        t = (r - d0) / (d1 - d0);
        if (r < e0) {
            if (r < e1) {
                return -99.0f;
            }
            u = (r - e0) / (e1 - e0);
            if (u < t) {
                return t;
            }
            RR_vec3Cross(&up, n, n);
            return u;
        } else if (e0 < -(len + r)) {
            if (e1 < -(len + r)) {
                return -99.0f;
            }
            u = (-(len + r) - e0) / (e1 - e0);
            if (u < t) {
                return t;
            }
            RR_vec3Cross(n, &up, n);
            return u;
        } else if (r < e1) {
            u = (r - e0) / (e1 - e0);
            if (t < u) {
                return t;
            }
            return -99.0f;
        } else if (e1 < -(len + r)) {
            u = (-(len + r) - e0) / (e1 - e0);
            if (t < u) {
                return t;
            }
            return -99.0f;
        }
        return t;
    } else if (d0 < -(r + k)) {
        if (d1 < -(r + k)) {
            return -99.0f;
        }
        t = (-(r + k) - d0) / (d1 - d0);
        if (r < e0) {
            if (r < e1) {
                return -99.0f;
            }
            u = (r - e0) / (e1 - e0);
            if (u < t) {
                RR_vec3Scale(n, n, -1.0f);
                return t;
            }
            RR_vec3Cross(&up, n, n);
            return u;
        } else if (e0 < -(len + r)) {
            if (e1 < -(len + r)) {
                return -99.0f;
            }
            u = (-(len + r) - e0) / (e1 - e0);
            if (u < t) {
                RR_vec3Scale(n, n, -1.0f);
                return t;
            }
            RR_vec3Cross(n, &up, n);
            return u;
        } else if (r < e1) {
            u = (r - e0) / (e1 - e0);
            if (t < u) {
                RR_vec3Scale(n, n, -1.0f);
                return t;
            }
            return -99.0f;
        } else if (e1 < -(len + r)) {
            u = (-(len + r) - e0) / (e1 - e0);
            if (t < u) {
                RR_vec3Scale(n, n, -1.0f);
                return t;
            }
            return -99.0f;
        }
        RR_vec3Scale(n, n, -1.0f);
        return t;
    }
    // In line with the box's thickness: t is when the sphere leaves that band.
    if (r < d1) {
        t = (r - d0) / (d1 - d0);
    } else if (d1 < -(r + k)) {
        t = (-(r + k) - d0) / (d1 - d0);
    } else {
        t = 99.0f;
    }
    if (r < e0) {
        if (r < e1) {
            return -99.0f;
        }
        u = (r - e0) / (e1 - e0);
        if (u < t) {
            RR_vec3Cross(&up, n, n);
            return u;
        }
        return -99.0f;
    } else if (e0 < -(len + r)) {
        if (e1 < -(len + r)) {
            return -99.0f;
        }
        u = (-(len + r) - e0) / (e1 - e0);
        if (u < t) {
            RR_vec3Cross(n, &up, n);
            return u;
        }
        return -99.0f;
    }
    // Already touching: push out through the nearest side.
    if (0.0f < e0) {
        if (d0 < -k && -(d0 + k) < e0) {
            *depth = d0 + r + k;
            RR_vec3Scale(n, n, -1.0f);
        } else if (0.0f < d0 && d0 < e0) {
            *depth = r - d0;
        } else {
            *depth = r - e0;
            RR_vec3Cross(&up, n, n);
        }
    } else if (e0 < -len) {
        if (d0 < -k && -(d0 + k) < -(e0 + len)) {
            *depth = d0 + r + k;
            RR_vec3Scale(n, n, -1.0f);
        } else if (0.0f < d0 && d0 < -(e0 + len)) {
            *depth = r - d0;
        } else {
            *depth = e0 + r + len;
            RR_vec3Cross(n, &up, n);
        }
    } else if (d0 < -k) {
        *depth = d0 + r + k;
        RR_vec3Scale(n, n, -1.0f);
    } else if (0.0f < d0) {
        *depth = r - d0;
    } else {
        RR_vec3Zero(n);
        *depth = 0.0f;
        return -137.314163f;
    }
    return 0.0f;
}

// A body's spheres against an upright box: face v0 - v1, height hgt, thickness k. Applies an
// impulse for each sphere that touches it and returns the largest one.
f32 func_8004C8F4(Body *a, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k) {
    BodySpheres *bs = &a->params.spheres;
    s32 *n = &bs->count;
    SphereSet *prev = &a->prev;
    SphereSet *cur = &a->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f c, q, nrm, nn;
    f32 depth;
    f32 max = 0.0f;
    s32 i;
    f32 t, imp;

    t = func_8004C308(&a->pos, &a->pos_next, a->params.unk8, v0, v1, k, &nn, &depth);
    if (t < 0.0f || 1.0f < t) {
        return max;
    }
    if (a->unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    for (i = 0; i < *n; i++) {
        t = func_8004C308(&a->prev.p[i], &a->cur.p[i], bs->r[i], v0, v1, k, &nrm, &depth);
        if (0.0f <= t && t < 1.0f) {
            q.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            q.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            q.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            if (v0->z - bs->r[i] <= q.z && q.z <= v0->z + hgt + bs->r[i]) {
                hp->t = t;
                RR_vec3Copy(&q, &c);
                hp->i = i;
                RR_vec3Copy(&nrm, &hp->normal);
                RR_vec3Copy(&nrm, &nn);
                hp->pos.x = c.x - nrm.x * bs->r[i];
                hp->pos.y = c.y - nrm.y * bs->r[i];
                hp->pos.z = c.z;
                if (t == 0.0f) {
                    hp->depth = depth;
                } else {
                    hp->depth = 0.0f;
                }
                RR_vec3Copy(&nn, &hp->normal);
                imp = RR_bodyImpulse(a, hp, 1.02f);
                if (max < imp) {
                    max = imp;
                }
            }
        }
    }
    return max;
}

// The bike's version of func_8004C8F4. Spheres 1 and 2 see the box 0.15 lower. A bike in the
// air or on its rear wheel (func_80048A1C) that comes over the top is thrown up and back once (unk818) instead of just bouncing off.
f32 func_8004CBFC(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k) {
    Body *b = &bk->body;
    s32 *n = &b->params.spheres.count;
    SphereSet *prev = &b->prev;
    SphereSet *cur = &b->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f c, q, nrm, nn, iv, old;
    f32 depth;
    f32 max = 0.0f;
    s32 i;
    f32 t, imp, full;

    t = func_8004C308(&b->pos, &b->pos_next, b->params.unk8, v0, v1, k, &nn, &depth);
    if (t < 0.0f || 1.0f < t) {
        return max;
    }
    if (b->unk188 == 0) {
        RR_bodySpheresUpdate(b);
    }
    full = hgt;
    for (i = 0; i < *n; i++) {
        if (i == 1 || i == 2) {
            hgt = full - 0.15f;
        } else {
            hgt = full;
        }
        t = func_8004C308(&b->prev.p[i], &b->cur.p[i], bodyRadii(b)[i], v0, v1, k, &nrm, &depth);
        if (0.0f <= t && t < 1.0f) {
            q.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            q.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            q.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            if (v0->z - bodyRadii(b)[i] <= q.z && q.z <= v0->z + hgt + bodyRadii(b)[i]) {
                hp->t = t;
                RR_vec3Copy(&q, &c);
                hp->i = i;
                RR_vec3Copy(&nrm, &hp->normal);
                RR_vec3Copy(&nrm, &nn);
                hp->pos.x = c.x - nrm.x * bodyRadii(b)[i];
                hp->pos.y = c.y - nrm.y * bodyRadii(b)[i];
                hp->pos.z = c.z;
                if (t == 0.0f) {
                    hp->depth = depth;
                } else {
                    hp->depth = 0.0f;
                }
                RR_vec3Copy(&nn, &hp->normal);
                if ((RR_vec3Dot(&nn, &bk->unkB8) <= D_800A2188 || v0->z + hgt < b->pos.z || bk->unk818 != 0)
                    && v0->z + hgt < b->pos.z + D_800A2174 && func_80048A1C(bk)) {
                    if (bk->unk818 != 0) {
                        continue;
                    }
                    imp = -RR_vec3Dot(&bk->body.vel, &hp->normal);
                    if (imp < 0.0f) {
                        imp = 0.0f;
                    }
                    imp = D_800A2170 + D_800A216C * imp;
                    imp *= b->params.mass;
                    nn.z = D_800A2168;
                    RR_vec3Normalize(&nn);
                    RR_vec3Scale(&nn, &iv, imp);
                    iv.z -= b->params.mass * b->vel.z;
                    if (iv.z < 0.0f) {
                        imp = 0.0f;
                    } else {
                        imp = RR_vec3Length(&iv);
                    }
                    RR_vec3Scale(&nn, &iv, imp);
                    RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                    bk->unk818 = 1;
                } else if (i == 0) {
                    if (func_800784B4(bk->inst)) {
                        func_80078588(&hp->pos, &b->vel, &hp->normal, bk->racer->unk26);
                    }
                    RR_vec3Copy(&b->impulse, &old);
                    imp = RR_bodyImpulse(b, hp, 1.02f);
                    RR_vec3Sub(&b->impulse, &old, &iv);
                    RR_vec3Add(&bk->unkF4, &iv, &bk->unkF4);
                } else {
                    imp = RR_bodyImpulse(b, hp, 1.02f);
                }
                if (max < imp) {
                    max = imp;
                }
            }
        }
    }
    return max;
}

// func_8004CBFC with one height for all spheres. The sweep's special result -137.314163 counts as
// a touch at t = 0 here, and the top's height is noted for that sphere (unk578, unk584 - unk594).
f32 func_8004D168(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k) {
    Body *b = &bk->body;
    BodySpheres *bs = &b->params.spheres;
    s32 *n = &bs->count;
    SphereSet *prev = &b->prev;
    SphereSet *cur = &b->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f c, q, nrm, nn, iv, old;
    f32 depth;
    f32 max = 0.0f;
    s32 i;
    f32 t, imp;

    t = func_8004C308(&b->pos, &b->pos_next, b->params.unk8, v0, v1, k, &nn, &depth);
    if ((t < 0.0f || 1.0f < t) && t != -137.314163f) {
        return max;
    }
    if (b->unk188 == 0) {
        RR_bodySpheresUpdate(b);
    }
    for (i = 0; i < *n; i++) {
        t = func_8004C308(&prev->p[i], &cur->p[i], bs->r[i], v0, v1, k, &nrm, &depth);
        if (t == -137.314163f) {
            t = 0.0f;
            if (i == 0) {
                bk->unk578[2] = 1;
                bk->unk58C = v0->z + hgt;
            } else if (i == 1) {
                bk->unk578[0] = 1;
                bk->unk578[3] = 1;
                bk->unk584 = v0->z + hgt;
                bk->unk590 = v0->z + hgt;
            } else if (i == 2) {
                bk->unk578[1] = 1;
                bk->unk578[4] = 1;
                bk->unk588 = v0->z + hgt;
                bk->unk594 = v0->z + hgt;
            }
        }
        if (0.0f <= t && t < 1.0f) {
            q.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            q.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            q.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            if (v0->z - bs->r[i] <= q.z && q.z <= v0->z + hgt + bs->r[i]) {
                hp->t = t;
                RR_vec3Copy(&q, &c);
                hp->i = i;
                RR_vec3Copy(&nrm, &hp->normal);
                RR_vec3Copy(&nrm, &nn);
                hp->pos.x = c.x - nrm.x * bs->r[i];
                hp->pos.y = c.y - nrm.y * bs->r[i];
                hp->pos.z = c.z;
                if (t == 0.0f) {
                    hp->depth = depth;
                } else {
                    hp->depth = 0.0f;
                }
                RR_vec3Copy(&nn, &hp->normal);
                if ((RR_vec3Dot(&nn, &bk->unkB8) <= D_800A2188 || v0->z + hgt < b->pos.z || bk->unk818 != 0)
                    && v0->z + hgt < b->pos.z + D_800A2174 && func_80048A1C(bk)) {
                    if (bk->unk818 != 0) {
                        continue;
                    }
                    imp = -RR_vec3Dot(&bk->body.vel, &hp->normal);
                    if (imp < 0.0f) {
                        imp = 0.0f;
                    }
                    imp = D_800A2170 + D_800A216C * imp;
                    imp *= b->params.mass;
                    nn.z = D_800A2168;
                    RR_vec3Normalize(&nn);
                    RR_vec3Scale(&nn, &iv, imp);
                    iv.z -= b->params.mass * b->vel.z;
                    if (iv.z < 0.0f) {
                        imp = 0.0f;
                    } else {
                        imp = RR_vec3Length(&iv);
                    }
                    RR_vec3Scale(&nn, &iv, imp);
                    RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                    bk->unk818 = 1;
                } else if (i == 0) {
                    if (func_800784B4(bk->inst)) {
                        func_80078588(&hp->pos, &b->vel, &hp->normal, bk->racer->unk26);
                    }
                    RR_vec3Copy(&b->impulse, &old);
                    imp = RR_bodyImpulse(b, hp, 1.02f);
                    RR_vec3Sub(&b->impulse, &old, &iv);
                    RR_vec3Add(&bk->unkF4, &iv, &bk->unkF4);
                } else {
                    imp = RR_bodyImpulse(b, hp, 1.02f);
                }
                if (max < imp) {
                    max = imp;
                }
            }
        }
    }
    return max;
}

// func_8004C8F4 against a box on a moving vehicle: the body is put into the vehicle's frame of
// reference (step and velocity taken off) for the test and put back afterwards. Unlike there,
// the impulse is along the normal of the whole body's sweep (nn), not of the sphere's own.
f32 func_8004D75C(Body *a, Traffic *v, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k) {
    BodySpheres *bs = &a->params.spheres;
    s32 *n = &bs->count;
    SphereSet *prev = &a->prev;
    SphereSet *cur = &a->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f c, q, nrm, nn;
    f32 depth;
    f32 max = 0.0f;
    s32 i;
    f32 t, imp;

    RR_vec3Sub(&a->step, &v->body.step, &a->step);
    RR_vec3Sub(&a->pos_next, &v->body.step, &a->pos_next);
    RR_vec3Sub(&a->vel, &v->body.vel, &a->vel);
    RR_vec3Sub(&a->vel_next, &v->body.vel, &a->vel_next);
    t = func_8004C308(&a->pos, &a->pos_next, a->params.unk8, v0, v1, k, &nn, &depth);
    if (t < 0.0f || 1.0f < t) {
        RR_vec3Add(&a->step, &v->body.step, &a->step);
        RR_vec3Add(&a->pos_next, &v->body.step, &a->pos_next);
        RR_vec3Add(&a->vel, &v->body.vel, &a->vel);
        RR_vec3Add(&a->vel_next, &v->body.vel, &a->vel_next);
        return max;
    }
    if (a->unk188 == 0) {
        RR_bodySpheresUpdate(a);
    } else {
        for (i = 0; i < a->params.spheres.count; i++) {
            RR_vec3Sub(&a->cur.p[i], &v->body.step, &a->cur.p[i]);
        }
    }
    for (i = 0; i < *n; i++) {
        t = func_8004C308(&prev->p[i], &cur->p[i], bs->r[i], v0, v1, k, &nrm, &depth);
        if (0.0f <= t && t < 1.0f) {
            q.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            q.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            q.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            if (v0->z - bs->r[i] <= q.z && q.z <= v0->z + hgt + bs->r[i]) {
                hp->t = t;
                RR_vec3Copy(&q, &c);
                hp->i = i;
                RR_vec3Copy(&nrm, &hp->normal);
                hp->pos.x = c.x - nrm.x * bs->r[i];
                hp->pos.y = c.y - nrm.y * bs->r[i];
                hp->pos.z = c.z;
                if (t == 0.0f) {
                    hp->depth = depth;
                } else {
                    hp->depth = 0.0f;
                }
                RR_vec3Copy(&nn, &hp->normal);
                imp = RR_bodyImpulse(a, hp, 1.02f);
                if (max < imp) {
                    max = imp;
                }
            }
        }
    }
    RR_vec3Add(&a->step, &v->body.step, &a->step);
    RR_vec3Add(&a->pos_next, &v->body.step, &a->pos_next);
    RR_vec3Add(&a->vel, &v->body.vel, &a->vel);
    RR_vec3Add(&a->vel_next, &v->body.vel, &a->vel_next);
    for (i = 0; i < a->params.spheres.count; i++) {
        RR_vec3Add(&a->cur.p[i], &v->body.step, &a->cur.p[i]);
    }
    return max;
}

// The bike's version of func_8004D75C (and func_8004D168 against a moving vehicle). Spheres
// already inside the box note the vehicle (unk564). A bike that comes over the vehicle
// (in the air, on its rear wheel or already inside) is thrown along the normal, and the racer's event
// 0x1D is counted.
f32 func_8004DBCC(Bike *bk, Traffic *v, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k) {
    Body *b = &bk->body;
    BodySpheres *bs = &b->params.spheres;
    s32 *n = &bs->count;
    SphereSet *prev = &b->prev;
    SphereSet *cur = &b->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f c, q, nrm, nn, iv, d, old;
    f32 depth;
    f32 max = 0.0f;
    s32 i, inside;
    f32 t, imp;

    RR_vec3Sub(&b->step, &v->body.step, &b->step);
    RR_vec3Sub(&b->pos_next, &v->body.step, &b->pos_next);
    RR_vec3Sub(&b->vel, &v->body.vel, &b->vel);
    RR_vec3Sub(&b->vel_next, &v->body.vel, &b->vel_next);
    t = func_8004C308(&b->pos, &b->pos_next, b->params.unk8, v0, v1, k, &nn, &depth);
    if ((t < 0.0f || 1.0f < t) && t != -137.314163f) {
        RR_vec3Add(&b->step, &v->body.step, &b->step);
        RR_vec3Add(&b->pos_next, &v->body.step, &b->pos_next);
        RR_vec3Add(&b->vel, &v->body.vel, &b->vel);
        RR_vec3Add(&b->vel_next, &v->body.vel, &b->vel_next);
        return max;
    }
    if (b->unk188 == 0) {
        RR_bodySpheresUpdate(b);
    } else {
        for (i = 0; i < b->params.spheres.count; i++) {
            RR_vec3Sub(&b->cur.p[i], &v->body.step, &b->cur.p[i]);
        }
    }
    for (i = 0; i < *n; i++) {
        t = func_8004C308(&prev->p[i], &cur->p[i], bs->r[i], v0, v1, k, &nrm, &depth);
        inside = 0;
        if (t == -137.314163f) {
            t = 0.0f;
            inside = 1;
            if (i == 0) {
                bk->unk564[2] = v;
            } else if (i == 1) {
                bk->unk564[0] = v;
                bk->unk564[3] = v;
            } else if (i == 2) {
                bk->unk564[1] = v;
                bk->unk564[4] = v;
            }
        }
        if (0.0f <= t && t < 1.0f) {
            q.x = prev->p[i].x + t * (cur->p[i].x - prev->p[i].x);
            q.y = prev->p[i].y + t * (cur->p[i].y - prev->p[i].y);
            q.z = prev->p[i].z + t * (cur->p[i].z - prev->p[i].z);
            if (v0->z - bs->r[i] <= q.z && q.z <= v0->z + hgt + bs->r[i]) {
                hp->t = t;
                RR_vec3Copy(&q, &c);
                hp->i = i;
                RR_vec3Copy(&nrm, &hp->normal);
                RR_vec3Copy(&nrm, &nn);
                hp->pos.x = c.x - nrm.x * bs->r[i];
                hp->pos.y = c.y - nrm.y * bs->r[i];
                hp->pos.z = c.z;
                if (t == 0.0f) {
                    hp->depth = depth;
                } else {
                    hp->depth = 0.0f;
                }
                RR_vec3Copy(&nn, &hp->normal);
                if ((RR_vec3Dot(&nn, &bk->body.axis_x) <= 0.0f || bk->unk818 != 0)
                    && (v->unk30 < D_800A2184 || v->body.pos.z + v->unk30 < b->pos.z + D_800A2180)
                    && (func_80048A1C(bk) || inside)) {
                    if (bk->unk818 != 0) {
                        continue;
                    }
                    imp = -RR_vec3Dot(&bk->body.vel, &hp->normal);
                    if (imp < 0.0f) {
                        imp = 0.0f;
                    }
                    imp = D_800A217C + D_800A2178 * imp;
                    imp *= b->params.mass;
                    nn.z = D_800A2168;
                    RR_vec3Normalize(&nn);
                    RR_vec3Scale(&nn, &iv, imp);
                    RR_vec3Scale(&nn, &iv, imp);
                    RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                    bk->unk818 = 1;
                    func_80063B50(&bk->racer->events, 0x1D, bk->racer->name, v->unk0);
                } else if (i == 0) {
                    if (func_800784B4(bk->inst)) {
                        func_80078588(&hp->pos, &b->vel, &hp->normal, bk->racer->unk26);
                    }
                    RR_vec3Copy(&b->impulse, &old);
                    imp = RR_bodyImpulse(b, hp, 1.02f);
                    RR_vec3Sub(&b->impulse, &old, &d);
                    RR_vec3Add(&bk->unkF4, &d, &bk->unkF4);
                } else {
                    imp = RR_bodyImpulse(b, hp, 1.02f);
                }
                if (max < imp) {
                    max = imp;
                }
            }
        }
    }
    RR_vec3Add(&b->step, &v->body.step, &b->step);
    RR_vec3Add(&b->pos_next, &v->body.step, &b->pos_next);
    RR_vec3Add(&b->vel, &v->body.vel, &b->vel);
    RR_vec3Add(&b->vel_next, &v->body.vel, &b->vel_next);
    for (i = 0; i < b->params.spheres.count; i++) {
        RR_vec3Add(&b->cur.p[i], &v->body.step, &b->cur.p[i]);
    }
    return max;
}

f32 func_8004E2D8(Bike *bk, Body *b) {
    Body *a = &bk->body;
    s32 *na = &a->params.spheres.count;
    s32 *nb = &b->params.spheres.count;
    SphereSet *pa = &a->prev;
    SphereSet *pb = &b->prev;
    SphereSet *ca = &a->cur;
    SphereSet *cb = &b->cur;
    Hit h;
    Hit *hp = &h;
    Vec3f qa, qb, iv;
    f32 max = 0.0f;
    s32 i, j;
    f32 t, d, imp;

    if (a->unk188 == 0) {
        RR_bodySpheresUpdate(a);
    }
    if (b->unk188 == 0) {
        RR_bodySpheresUpdate(b);
    }
    for (i = 0; i < *na; i++) {
        for (j = 0; j < *nb; j++) {
            if (bk->unk818 != 0) {
                continue;
            }
            d = RR_vec3DistanceSq(&pa->p[i], &pb->p[j]);
            if (d < (a->params.spheres.r[i] + b->params.spheres.r[j]) * (a->params.spheres.r[i] + b->params.spheres.r[j])) {
                t = 0.0f;
            } else {
                t = RR_sphereSweepTime(&pa->p[i], &ca->p[i], bodyRadii(a)[i], &pb->p[j], &cb->p[j], bodyRadii(b)[j]);
            }
            if (0.0f <= t && t < 1.0f) {
                hp->i = i;
                hp->j = j;
                hp->t = t;
                RR_vec3Lerp(&pa->p[i], &ca->p[i], &qa, t);
                RR_vec3Lerp(&pb->p[j], &cb->p[j], &qb, t);
                RR_vec3Lerp(&qa, &qb, &hp->pos, a->params.spheres.r[i] / (a->params.spheres.r[i] + b->params.spheres.r[j]));
                RR_vec3Sub(&qa, &qb, &hp->normal);
                RR_vec3Normalize(&hp->normal);
                if (hp->t == 0.0f) {
                    d = sqrtf(d);
                    hp->depth = bodyRadii(a)[i] + bodyRadii(b)[j] - d;
                } else {
                    hp->depth = 0.0f;
                }
                if (a->pos.z > b->pos.z && func_80048A1C(bk)) {
                    imp = RR_vec3Dot(&b->vel_next, &hp->normal) - RR_vec3Dot(&a->vel_next, &hp->normal);
                    if (imp < 0.0f) {
                        imp = 0.0f;
                    }
                    imp += 0.125f;
                    imp *= 2.0f * D_800A216C;
                    imp *= a->params.mass;
                    hp->normal.z = D_800A2168;
                    RR_vec3Normalize(&hp->normal);
                    RR_vec3Scale(&hp->normal, &iv, imp);
                    RR_vec3AddMaxLength(&a->impulse, &iv, &a->impulse);
                    RR_vec3Scale(&hp->normal, &iv, -imp);
                    RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                    bk->unk818 = 1;
                } else {
                    imp = RR_bodyPairImpulse(a, b, hp);
                }
                if (max < imp) {
                    max = imp;
                }
            }
        }
    }
    return max;
}

void RR_bodySpheresUpdate(Body *c) {
    s32 i;
    s32 *n = &c->params.spheres.count;

    for (i = 0; i < *n; i++) {
        RR_vec3Transform(&c->params.spheres.p[i], &c->axis_x, &c->axis_y, &c->axis_z, &c->prev.p[i]);
        RR_vec3Transform(&c->params.spheres.p[i], &c->axis_x_next, &c->axis_y_next, &c->axis_z_next, &c->cur.p[i]);
        RR_vec3Add(&c->pos, &c->prev.p[i], &c->prev.p[i]);
        RR_vec3Add(&c->pos_next, &c->cur.p[i], &c->cur.p[i]);
    }
    c->unk188 = 1;
}
