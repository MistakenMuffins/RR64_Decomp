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

extern f32 s_hit_min_impulse;
extern f32 s_hit_depth_impulse;
extern f32 s_hop_up;
extern f32 s_hop_speed_factor;
extern f32 s_hop_min_speed;
extern f32 s_hop_reach;
extern f32 s_hop_vehicle_speed_factor;
extern f32 s_hop_vehicle_min_speed;
extern f32 s_hop_vehicle_reach;
extern f32 s_hop_vehicle_max_height;
extern f32 s_hop_max_facing;

f32 RR_bodyInertiaAbout(Body *b, Vec3f *n, u16 kind);
void RR_vec3Cross(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3AddMaxLength(Vec3f *a, Vec3f *b, Vec3f *out);
f32 RR_vec3DistanceSq(Vec3f *a, Vec3f *b);
void RR_vec3Lerp(Vec3f *a, Vec3f *b, Vec3f *out, f32 t);
void RR_bodySpheresUpdate(Body *c);
f32 RR_bodyPairImpulse(Body *a, Body *b, struct Hit *h);
void RR_vec3ToVec2(Vec3f *src, Vec2f *dst);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
f32 RR_vec2Length(Vec2f *v);
s32 RR_riderEvent(Rider *r, s32 event);
void RR_racerEventAdd(RacerEvents *e, s32 event, char *name, s32 kind);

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

s32 RR_bikeCanHopOver(Bike *k) {
    if (0.0f < k->wheelie_timer || k->state == BIKE_STATE_WHEELIE || k->state == BIKE_STATE_AIRBORNE ||
        k->hop_step != 0) {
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
    lim = s_hit_min_impulse * 0.5f * (a->params.mass + b->params.mass);
    if (j < lim) {
        j = lim;
    }
    j += s_hit_depth_impulse * 0.5f * (a->params.mass + b->params.mass) * h->depth;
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
    lim = s_hit_min_impulse * a->params.mass;
    if (j < lim) {
        j = lim;
    }
    j += s_hit_depth_impulse * a->params.mass * h->depth;
    RR_vec3Scale(&h->normal, &imp, j);
    RR_vec3AddMaxLength(&a->impulse, &imp, &a->impulse);
    RR_vec3Scale(&c, &c, j);
    RR_vec3AddMaxLength(&a->ang_impulse, &c, &a->ang_impulse);
    return j;
}

s32 RR_bodyNearBody(Body *a, Body *b, f32 d) {
    Vec3f v;

    RR_vec3Sub(&a->step, &b->step, &v);
    if (a->params.max_radius + b->params.max_radius + RR_vec3Length(&v) < d) {
        return 0;
    }
    return 1;
}

s32 RR_bikeNearBike(Body *a, Body *b, Vec3f *n, f32 d) {
    Vec3f v;
    f32 len, ra, rb;

    RR_vec3Sub(&a->step, &b->step, &v);
    len = RR_vec3Length(&v);
    ra = a->params.radius * 1.1f + fabsf(RR_vec3Dot(&a->axis_x, n)) * (a->params.max_radius - a->params.radius * 0.9f);
    rb = b->params.radius * 1.1f + fabsf(RR_vec3Dot(&b->axis_x, n)) * (b->params.max_radius - b->params.radius * 0.9f);
    if (ra + rb + len < d) {
        return 0;
    }
    return 1;
}

s32 RR_bikeNearRider(Body *a, Body *b, Vec3f *n, f32 d) {
    Vec3f v;
    f32 len;

    RR_vec3Sub(&a->step, &b->step, &v);
    len = RR_vec3Length(&v);
    if (a->params.radius * 1.1f + fabsf(RR_vec3Dot(&a->axis_x, n)) * (a->params.max_radius - a->params.radius * 0.9f) + b->params.max_radius + len < d) {
        return 0;
    }
    return 1;
}

s32 RR_bikeNearProp(Body *a, Prop *p, Vec3f *n, f32 d) {
    Body *b = &p->body;
    Vec3f v;
    f32 len;

    RR_vec3Sub(&a->step, &b->step, &v);
    v.z = 0.0f;
    len = RR_vec3Length(&v);
    if (a->params.radius + fabsf(RR_vec3Dot(&a->axis_x, n)) * (a->params.max_radius - a->params.radius) + b->params.radius + len < d) {
        return 0;
    }
    return 1;
}

s32 RR_bodyFindHit(Body *a, Body *b, Hit *h) {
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

    if (a->spheres_ready == 0) {
        RR_bodySpheresUpdate(a);
    }
    if (b->spheres_ready == 0) {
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

f32 RR_bodyHitBody(Body *a, Body *b) {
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

    if (a->spheres_ready == 0) {
        RR_bodySpheresUpdate(a);
    }
    if (b->spheres_ready == 0) {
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

f32 RR_bodyHitProp(Body *a, Prop *p) {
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

    if (a->spheres_ready == 0) {
        RR_bodySpheresUpdate(a);
    }
    RR_vec3Copy(&pb->pos, &p0);
    p0.z -= p->height * 0.5f;
    RR_vec3Copy(&pb->pos_next, &p1);
    p1.z -= p->height * 0.5f;
    RR_vec3ToVec2(&pb->pos, &pq);
    RR_vec3ToVec2(&a->pos, &pa);
    r = pb->params.radius;
    hgt = p->height;
    for (i = 0; i < *n; i++) {
        RR_vec3ToVec2(&a->prev.p[i], &pa);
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

f32 RR_bikeHitProp(Bike *bk, Prop *p) {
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

    if (a->spheres_ready == 0) {
        RR_bodySpheresUpdate(a);
    }
    RR_vec3Copy(&pb->pos, &p0);
    p0.z -= p->height * 0.5f;
    RR_vec3Copy(&pb->pos_next, &p1);
    p1.z -= p->height * 0.5f;
    RR_vec3ToVec2(&pb->pos, &pq);
    RR_vec3ToVec2(&a->pos, &pa);
    r = pb->params.radius;
    hgt = p->height;
    for (i = 0; i < *n; i++) {
        if (bk->hop_step != 0) {
            continue;
        }
        RR_vec3ToVec2(&a->prev.p[i], &pa);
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
            if (RR_bikeCanHopOver(bk)) {
                imp = RR_vec3Dot(&pb->vel_next, &hp->normal) - RR_vec3Dot(&a->vel_next, &hp->normal);
                imp /= 1.0f / a->params.mass + 1.0f / pb->params.mass;
                imp += 2.0f;
                imp *= 2.0f * s_hop_speed_factor;
                RR_vec3Copy(&hp->normal, &nn);
                nn.z = s_hop_up;
                RR_vec3Normalize(&nn);
                RR_vec3Scale(&nn, &iv, imp);
                RR_vec3AddMaxLength(&a->impulse, &iv, &a->impulse);
                RR_vec3Scale(&hp->normal, &iv, -imp);
                RR_vec3AddMaxLength(&pb->impulse, &iv, &pb->impulse);
                bk->hop_step = 1;
                bk->on_top[BIKE_POINT_REAR_WHEEL] = 1;
                if (p->state == PROP_STATE_STANDING || p->state == PROP_STATE_WALKING) {
                    bk->rear_wheel_top = p->body.pos.z + p->height * 0.5f;
                } else {
                    bk->rear_wheel_top = p->body.pos.z + p->body.params.spheres.r[0];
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

// RR_bodyHitPost's and RR_bikeHitPost's:

f32 RR_bodyHitPost(Body *a, Vec3f *p, f32 r, f32 hgt, f32 k) {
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

    RR_vec3ToVec2(&a->pos, &pa);
    RR_vec3ToVec2(p, &pp);
    RR_vec3ToVec2(&a->step, &st);
    d = RR_vec2Distance(&pa, &pp);
    max = 0.0f;
    if (r + a->params.max_radius + RR_vec2Length(&st) < d) {
        return max;
    }
    if (a->spheres_ready == 0) {
        RR_bodySpheresUpdate(a);
    }
    for (i = 0; i < *n; i++) {
        RR_vec3ToVec2(&a->prev.p[i], &pa);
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

f32 RR_bikeHitPost(Bike *bk, Vec3f *p, f32 r, f32 hgt, f32 k) {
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

    RR_vec3ToVec2(&b->pos, &pa);
    RR_vec3ToVec2(p, &pp);
    RR_vec3ToVec2(&b->step, &st);
    d = RR_vec2Distance(&pa, &pp);
    max = 0.0f;
    if (r + b->params.max_radius + RR_vec2Length(&st) < d) {
        return max;
    }
    if (b->spheres_ready == 0) {
        RR_bodySpheresUpdate(c);
    }
    i = 0;
    if (i < *n) {
        zero = max;
        do {
            RR_vec3ToVec2(&c->prev.p[i], &pa);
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
                if (p->z + hgt < b->pos.z + s_hop_reach && RR_bikeCanHopOver(bk)) {
                    if (bk->hop_step != 0) {
                        continue;
                    }
                    imp = -RR_vec3Dot(&bk->body.vel, &hp->normal);
                    if (imp < zero) {
                        imp = zero;
                    }
                    imp = s_hop_min_speed + s_hop_speed_factor * imp;
                    imp *= b->params.mass;
                    imp *= (k + 1.0f) * 0.5f;
                    hp->normal.z = s_hop_up;
                    RR_vec3Normalize(&hp->normal);
                    RR_vec3Scale(&hp->normal, &iv, imp);
                    RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                    bk->hop_step = 1;
                } else {
                    if (i == 0 && RR_instNearView(bk->inst)) {
                        RR_scrapeSparksAdd(&hp->pos, &b->vel, &hp->normal, bk->racer->is_cpu);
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

s32 RR_riderTouchPickup(Rider *rd, Vec3f *p, f32 r, f32 h, s32 event) {
    Vec2f pp, pk, st;
    Vec3f q;
    f32 d, t;
    s32 i;
    Body *c = &rd->body;
    s32 *n = &rd->body.params.spheres.count;
    SphereSet *cur = &c->cur;

    RR_vec3ToVec2(&rd->body.pos, &pk);
    RR_vec3ToVec2(p, &pp);
    RR_vec3ToVec2(&rd->body.step, &st);
    d = RR_vec2Distance(&pk, &pp);
    if (r + c->params.max_radius + RR_vec2Length(&st) < d) {
        return 0;
    }
    p->z -= 4.0f;
    if (c->spheres_ready == 0) {
        RR_bodySpheresUpdate(c);
    }
    for (i = 0; i < *n; i++) {
        RR_vec3ToVec2(&c->prev.p[i], &pk);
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
f32 RR_bodyHitWall(Body *a, Vec3f *v0, Vec3f *v1, f32 hgt) {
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
    if (a->params.max_radius < t * s && a->params.max_radius < (t + RR_vec3Dot(&a->step, &nrm)) * s) {
        return max;
    }
    if (a->spheres_ready == 0) {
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

// The bike's version of RR_bodyHitWall, over five spheres: the body, the two wheels and two
// along the body's x axis. Spheres 1 and 2 see the wall 0.25 lower. A bike in the air or
// on its rear wheel (RR_bikeCanHopOver) that comes over the top is thrown up and over once (hop_step), noting the top's height (on_top, front_wheel_top - rear_top).
f32 RR_bikeHitWall(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt) {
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
    if (b->params.max_radius < t * s && b->params.max_radius < (t + RR_vec3Dot(&bk->body.step, &nrm)) * s) {
        return max;
    }
    RR_vec3Copy(&b->pos, &prev[0]);
    RR_vec3Copy(&b->pos_next, &cur[0]);
    radii[0] = b->params.radius;
    RR_vec3Copy(&bk->wheel[WHEEL_FRONT].pos, &prev[1]);
    RR_vec3Copy(&bk->wheel[WHEEL_FRONT].pos_next, &cur[1]);
    radii[1] = bk->wheel[WHEEL_FRONT].hit_radius;
    RR_vec3Copy(&bk->wheel[WHEEL_REAR].pos, &prev[2]);
    RR_vec3Copy(&bk->wheel[WHEEL_REAR].pos_next, &cur[2]);
    radii[2] = bk->wheel[WHEEL_REAR].hit_radius;
    prev[3].x = bk->params.wheelbase * 0.5f * b->axis_x.x + bk->params.nose_height * b->axis_z.x;
    prev[3].y = bk->params.wheelbase * 0.5f * b->axis_x.y + bk->params.nose_height * b->axis_z.y;
    prev[3].z = bk->params.wheelbase * 0.5f * b->axis_x.z + bk->params.nose_height * b->axis_z.z;
    RR_vec3Add(&prev[3], &b->pos, &prev[3]);
    RR_vec3Copy(&bk->front_pos, &cur[3]);
    radii[3] = bk->params.nose_radius;
    x = bk->params.wheelbase * -0.5f;
    prev[4].x = x * b->axis_x.x + bk->params.tail_height * b->axis_z.x;
    prev[4].y = x * b->axis_x.y + bk->params.tail_height * b->axis_z.y;
    prev[4].z = x * b->axis_x.z + bk->params.tail_height * b->axis_z.z;
    RR_vec3Add(&prev[4], &b->pos, &prev[4]);
    RR_vec3Copy(&bk->rear_pos, &cur[4]);
    radii[4] = bk->params.tail_radius;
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
                    if (v0->z + slope * u + hgt < b->pos.z + s_hop_reach
                        && (RR_vec3Dot(&bk->forward_axis, &hp->normal) <= s_hop_max_facing || v0->z + slope * u + hgt < b->pos.z)
                        && RR_bikeCanHopOver(bk)) {
                        if (bk->hop_step != 0) {
                            continue;
                        }
                        imp = -RR_vec3Dot(&bk->body.vel, &hp->normal);
                        if (imp < 0.0f) {
                            imp = 0.0f;
                        }
                        imp = s_hop_min_speed + s_hop_speed_factor * imp;
                        imp *= b->params.mass;
                        bk->on_top[BIKE_POINT_FRONT_WHEEL] = 1;
                        bk->front_wheel_top = v0->z + slope * u + hgt;
                        bk->on_top[BIKE_POINT_FRONT_END] = 1;
                        bk->front_top = v0->z + slope * u + hgt;
                        bk->on_top[BIKE_POINT_BODY] = 1;
                        bk->body_top = v0->z + slope * u + hgt;
                        bk->on_top[BIKE_POINT_REAR_WHEEL] = 1;
                        bk->rear_wheel_top = v0->z + slope * u + hgt;
                        bk->on_top[BIKE_POINT_REAR_END] = 1;
                        bk->rear_top = v0->z + slope * u + hgt;
                        hp->normal.z = s_hop_up;
                        RR_vec3Normalize(&hp->normal);
                        RR_vec3Scale(&hp->normal, &iv, imp);
                        RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                        bk->hop_step = 1;
                    } else if (i == 0) {
                        if (RR_instNearView(bk->inst)) {
                            RR_scrapeSparksAdd(&hp->pos, &b->vel, &hp->normal, bk->racer->is_cpu);
                        }
                        RR_vec3Copy(&b->impulse, &old);
                        imp = RR_bodyImpulse(b, hp, 1.02f);
                        RR_vec3Sub(&b->impulse, &old, &iv);
                        RR_vec3Add(&bk->hit_impulse, &iv, &bk->hit_impulse);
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
f32 RR_bodyHitTri(Body *a, Vec3f *v0, Vec3f *v1, Vec3f *v2) {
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
    if (a->params.max_radius < dist * s && a->params.max_radius < (dist + RR_vec3Dot(&a->step, &nrm)) * s) {
        return max;
    }
    if (a->spheres_ready == 0) {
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
f32 RR_sphereBoxSweepTime(Vec3f *p, Vec3f *a, f32 r, Vec3f *v0, Vec3f *v1, f32 k, Vec3f *n, f32 *depth) {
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
f32 RR_bodyHitBox(Body *a, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k) {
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

    t = RR_sphereBoxSweepTime(&a->pos, &a->pos_next, a->params.max_radius, v0, v1, k, &nn, &depth);
    if (t < 0.0f || 1.0f < t) {
        return max;
    }
    if (a->spheres_ready == 0) {
        RR_bodySpheresUpdate(a);
    }
    for (i = 0; i < *n; i++) {
        t = RR_sphereBoxSweepTime(&a->prev.p[i], &a->cur.p[i], bs->r[i], v0, v1, k, &nrm, &depth);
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

// The bike's version of RR_bodyHitBox. Spheres 1 and 2 see the box 0.15 lower. A bike in the
// air or on its rear wheel (RR_bikeCanHopOver) that comes over the top is thrown up and back once (hop_step) instead of just bouncing off.
f32 RR_bikeHitWallBox(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k) {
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

    t = RR_sphereBoxSweepTime(&b->pos, &b->pos_next, b->params.max_radius, v0, v1, k, &nn, &depth);
    if (t < 0.0f || 1.0f < t) {
        return max;
    }
    if (b->spheres_ready == 0) {
        RR_bodySpheresUpdate(b);
    }
    full = hgt;
    for (i = 0; i < *n; i++) {
        if (i == 1 || i == 2) {
            hgt = full - 0.15f;
        } else {
            hgt = full;
        }
        t = RR_sphereBoxSweepTime(&b->prev.p[i], &b->cur.p[i], bodyRadii(b)[i], v0, v1, k, &nrm, &depth);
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
                if ((RR_vec3Dot(&nn, &bk->forward_axis) <= s_hop_max_facing || v0->z + hgt < b->pos.z || bk->hop_step != 0)
                    && v0->z + hgt < b->pos.z + s_hop_reach && RR_bikeCanHopOver(bk)) {
                    if (bk->hop_step != 0) {
                        continue;
                    }
                    imp = -RR_vec3Dot(&bk->body.vel, &hp->normal);
                    if (imp < 0.0f) {
                        imp = 0.0f;
                    }
                    imp = s_hop_min_speed + s_hop_speed_factor * imp;
                    imp *= b->params.mass;
                    nn.z = s_hop_up;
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
                    bk->hop_step = 1;
                } else if (i == 0) {
                    if (RR_instNearView(bk->inst)) {
                        RR_scrapeSparksAdd(&hp->pos, &b->vel, &hp->normal, bk->racer->is_cpu);
                    }
                    RR_vec3Copy(&b->impulse, &old);
                    imp = RR_bodyImpulse(b, hp, 1.02f);
                    RR_vec3Sub(&b->impulse, &old, &iv);
                    RR_vec3Add(&bk->hit_impulse, &iv, &bk->hit_impulse);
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

// RR_bikeHitWallBox with one height for all spheres. The sweep's special result -137.314163 counts as
// a touch at t = 0 here, and the top's height is noted for that sphere (on_top, front_wheel_top - rear_top).
f32 RR_bikeHitBox(Bike *bk, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k) {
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

    t = RR_sphereBoxSweepTime(&b->pos, &b->pos_next, b->params.max_radius, v0, v1, k, &nn, &depth);
    if ((t < 0.0f || 1.0f < t) && t != -137.314163f) {
        return max;
    }
    if (b->spheres_ready == 0) {
        RR_bodySpheresUpdate(b);
    }
    for (i = 0; i < *n; i++) {
        t = RR_sphereBoxSweepTime(&prev->p[i], &cur->p[i], bs->r[i], v0, v1, k, &nrm, &depth);
        if (t == -137.314163f) {
            t = 0.0f;
            if (i == 0) {
                bk->on_top[BIKE_POINT_BODY] = 1;
                bk->body_top = v0->z + hgt;
            } else if (i == 1) {
                bk->on_top[BIKE_POINT_FRONT_WHEEL] = 1;
                bk->on_top[BIKE_POINT_FRONT_END] = 1;
                bk->front_wheel_top = v0->z + hgt;
                bk->front_top = v0->z + hgt;
            } else if (i == 2) {
                bk->on_top[BIKE_POINT_REAR_WHEEL] = 1;
                bk->on_top[BIKE_POINT_REAR_END] = 1;
                bk->rear_wheel_top = v0->z + hgt;
                bk->rear_top = v0->z + hgt;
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
                if ((RR_vec3Dot(&nn, &bk->forward_axis) <= s_hop_max_facing || v0->z + hgt < b->pos.z || bk->hop_step != 0)
                    && v0->z + hgt < b->pos.z + s_hop_reach && RR_bikeCanHopOver(bk)) {
                    if (bk->hop_step != 0) {
                        continue;
                    }
                    imp = -RR_vec3Dot(&bk->body.vel, &hp->normal);
                    if (imp < 0.0f) {
                        imp = 0.0f;
                    }
                    imp = s_hop_min_speed + s_hop_speed_factor * imp;
                    imp *= b->params.mass;
                    nn.z = s_hop_up;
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
                    bk->hop_step = 1;
                } else if (i == 0) {
                    if (RR_instNearView(bk->inst)) {
                        RR_scrapeSparksAdd(&hp->pos, &b->vel, &hp->normal, bk->racer->is_cpu);
                    }
                    RR_vec3Copy(&b->impulse, &old);
                    imp = RR_bodyImpulse(b, hp, 1.02f);
                    RR_vec3Sub(&b->impulse, &old, &iv);
                    RR_vec3Add(&bk->hit_impulse, &iv, &bk->hit_impulse);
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

// RR_bodyHitBox against a box on a moving vehicle: the body is put into the vehicle's frame of
// reference (step and velocity taken off) for the test and put back afterwards. Unlike there,
// the impulse is along the normal of the whole body's sweep (nn), not of the sphere's own.
f32 RR_bodyHitVehicle(Body *a, Traffic *v, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k) {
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
    t = RR_sphereBoxSweepTime(&a->pos, &a->pos_next, a->params.max_radius, v0, v1, k, &nn, &depth);
    if (t < 0.0f || 1.0f < t) {
        RR_vec3Add(&a->step, &v->body.step, &a->step);
        RR_vec3Add(&a->pos_next, &v->body.step, &a->pos_next);
        RR_vec3Add(&a->vel, &v->body.vel, &a->vel);
        RR_vec3Add(&a->vel_next, &v->body.vel, &a->vel_next);
        return max;
    }
    if (a->spheres_ready == 0) {
        RR_bodySpheresUpdate(a);
    } else {
        for (i = 0; i < a->params.spheres.count; i++) {
            RR_vec3Sub(&a->cur.p[i], &v->body.step, &a->cur.p[i]);
        }
    }
    for (i = 0; i < *n; i++) {
        t = RR_sphereBoxSweepTime(&prev->p[i], &cur->p[i], bs->r[i], v0, v1, k, &nrm, &depth);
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

// The bike's version of RR_bodyHitVehicle (and RR_bikeHitBox against a moving vehicle). Spheres
// already inside the box note the vehicle (vehicle_under). A bike that comes over the vehicle
// (in the air, on its rear wheel or already inside) is thrown along the normal, and
// RACER_EVENT_RODE_OVER_VEHICLE is counted.
f32 RR_bikeHitVehicle(Bike *bk, Traffic *v, Vec3f *v0, Vec3f *v1, f32 hgt, f32 k) {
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
    t = RR_sphereBoxSweepTime(&b->pos, &b->pos_next, b->params.max_radius, v0, v1, k, &nn, &depth);
    if ((t < 0.0f || 1.0f < t) && t != -137.314163f) {
        RR_vec3Add(&b->step, &v->body.step, &b->step);
        RR_vec3Add(&b->pos_next, &v->body.step, &b->pos_next);
        RR_vec3Add(&b->vel, &v->body.vel, &b->vel);
        RR_vec3Add(&b->vel_next, &v->body.vel, &b->vel_next);
        return max;
    }
    if (b->spheres_ready == 0) {
        RR_bodySpheresUpdate(b);
    } else {
        for (i = 0; i < b->params.spheres.count; i++) {
            RR_vec3Sub(&b->cur.p[i], &v->body.step, &b->cur.p[i]);
        }
    }
    for (i = 0; i < *n; i++) {
        t = RR_sphereBoxSweepTime(&prev->p[i], &cur->p[i], bs->r[i], v0, v1, k, &nrm, &depth);
        inside = 0;
        if (t == -137.314163f) {
            t = 0.0f;
            inside = 1;
            if (i == 0) {
                bk->vehicle_under[BIKE_POINT_BODY] = v;
            } else if (i == 1) {
                bk->vehicle_under[BIKE_POINT_FRONT_WHEEL] = v;
                bk->vehicle_under[BIKE_POINT_FRONT_END] = v;
            } else if (i == 2) {
                bk->vehicle_under[BIKE_POINT_REAR_WHEEL] = v;
                bk->vehicle_under[BIKE_POINT_REAR_END] = v;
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
                if ((RR_vec3Dot(&nn, &bk->body.axis_x) <= 0.0f || bk->hop_step != 0)
                    && (v->height < s_hop_vehicle_max_height || v->body.pos.z + v->height < b->pos.z + s_hop_vehicle_reach)
                    && (RR_bikeCanHopOver(bk) || inside)) {
                    if (bk->hop_step != 0) {
                        continue;
                    }
                    imp = -RR_vec3Dot(&bk->body.vel, &hp->normal);
                    if (imp < 0.0f) {
                        imp = 0.0f;
                    }
                    imp = s_hop_vehicle_min_speed + s_hop_vehicle_speed_factor * imp;
                    imp *= b->params.mass;
                    nn.z = s_hop_up;
                    RR_vec3Normalize(&nn);
                    RR_vec3Scale(&nn, &iv, imp);
                    RR_vec3Scale(&nn, &iv, imp);
                    RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                    bk->hop_step = 1;
                    RR_racerEventAdd(&bk->racer->events, RACER_EVENT_RODE_OVER_VEHICLE, bk->racer->name, v->kind);
                } else if (i == 0) {
                    if (RR_instNearView(bk->inst)) {
                        RR_scrapeSparksAdd(&hp->pos, &b->vel, &hp->normal, bk->racer->is_cpu);
                    }
                    RR_vec3Copy(&b->impulse, &old);
                    imp = RR_bodyImpulse(b, hp, 1.02f);
                    RR_vec3Sub(&b->impulse, &old, &d);
                    RR_vec3Add(&bk->hit_impulse, &d, &bk->hit_impulse);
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

f32 RR_bikeHitBody(Bike *bk, Body *b) {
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

    if (a->spheres_ready == 0) {
        RR_bodySpheresUpdate(a);
    }
    if (b->spheres_ready == 0) {
        RR_bodySpheresUpdate(b);
    }
    for (i = 0; i < *na; i++) {
        for (j = 0; j < *nb; j++) {
            if (bk->hop_step != 0) {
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
                if (a->pos.z > b->pos.z && RR_bikeCanHopOver(bk)) {
                    imp = RR_vec3Dot(&b->vel_next, &hp->normal) - RR_vec3Dot(&a->vel_next, &hp->normal);
                    if (imp < 0.0f) {
                        imp = 0.0f;
                    }
                    imp += 0.125f;
                    imp *= 2.0f * s_hop_speed_factor;
                    imp *= a->params.mass;
                    hp->normal.z = s_hop_up;
                    RR_vec3Normalize(&hp->normal);
                    RR_vec3Scale(&hp->normal, &iv, imp);
                    RR_vec3AddMaxLength(&a->impulse, &iv, &a->impulse);
                    RR_vec3Scale(&hp->normal, &iv, -imp);
                    RR_vec3AddMaxLength(&b->impulse, &iv, &b->impulse);
                    bk->hop_step = 1;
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
    c->spheres_ready = 1;
}
