// Track path as a chain of 2D quadratic Bezier segments (0x8004F650 - 0x80051148). The segments
// (0x50 bytes each, D_800A21C8) are built from the track nodes (D_800A6544) by RR_pathBuild;
// the rest find where a line from a point crosses the path, and nudge the control points.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "path.h"

extern s32 D_800A21C0;      // start segment
extern f32 D_800A21CC;      // t where the joins start
extern f32 D_800A21D0;      // curvature limit
extern f32 D_800A21D4;      // how far to move the control points

void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 RR_bezier2ExtremeT(Vec2f *a, Vec2f *b, Vec2f *c);
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
s32 func_80017888(Vec2f *a, Vec2f *b, Vec2f *c, f32 *t, Vec2f *p0, Vec2f *p1, Vec2f *out, f32 *dist);
f32 RR_clampF(f32 x, f32 min, f32 max);
f32 RR_approxHypot(f32 x, f32 y);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_vec2Add(Vec2f *a, Vec2f *b, Vec2f *out);
void RR_vec2Sub(Vec2f *a, Vec2f *b, Vec2f *out);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
f32 RR_vec2Normalize(Vec2f *v);
f32 RR_sqrtfSafe(f32 x);
void RR_objInit(Obj *o);
void func_8007AB74(s32 arg0);
void func_8007C0F8(s32 a, f32 x, f32 y, u16 b, s32 c);
void osSyncPrintf(const char *fmt, ...);
void RR_heapFree(s32 heap, void *p);
void *RR_heapAlloc(s32 heap, u32 size);
s32 func_80066D70(s32 node);
s32 func_80066DA0(s32 node);
void func_8004F9C0(void);
void func_8004FF40(s32 pass);
f32 RR_vec2SegmentNearest(Vec2f *a, Vec2f *b, Vec2f *p, Vec2f *out, f32 *side);

s32 func_8004F650(Racer *r, s32 seg) {
    return seg;
}

s32 RR_pathCross(Racer *unused, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
    Vec2f q;
    s32 n = 0;
    s32 found;
    s32 i = *idx;
    s32 tries;

    q.x = p->x + dir->x;
    q.y = p->y + dir->y;
    do {
        found = 0;
        tries = 0;
        do {
            if (!func_80017888(&D_800A21C8[i].a, &D_800A21C8[i].b, &D_800A21C8[i].c, t, p, &q, out, dist)) {
                i++;
                if (i == D_800A21C0) {
                    i = 0;
                }
                tries++;
                if (tries >= 2) {
                    return 0;
                }
            } else {
                if (*t < -2.0f) {
                    return 0;
                }
                if (D_800A21C8[i].unk20 < *t) {
                    i++;
                    if (i == D_800A21C0) {
                        i = 0;
                    } else {
                        tries++;
                        if (tries >= 5) {
                            return 0;
                        }
                        if (i >= D_800A21C4) {
                            return 0;
                        }
                    }
                } else {
                    f32 v;

                    found = 1;
                    v = RR_clampF(*t, D_800A21C8[i].unk1C, 1.0f);
                    *t = v;
                    if (v != v) {
                        n = 1;
                    }
                }
            }
        } while (!found);
        RR_bezier2Normal(&D_800A21C8[i].a, &D_800A21C8[i].b, &D_800A21C8[i].c, dir, *t);
        if (n) {
            q.x = p->x + dir->x;
            q.y = p->y + dir->y;
        }
        n++;
    } while (n <= 0);
    if (fabsf(*dist) > 100.0f) {
        return 0;
    }
    *idx = i;
    return 1;
}

// Moves segment i's control point (or, for odd i, the shared end points) along its normal.
void func_8004F8A8(s32 i, f32 k) {
    Vec2f n;

    RR_bezier2Normal(&D_800A21C8[i].a, &D_800A21C8[i].b, &D_800A21C8[i].c, &n, 0.5f);
    n.x *= k;
    n.y *= k;
    if (!(i & 1)) {
        D_800A21C8[i].c.x += n.x;
        D_800A21C8[i].c.y += n.y;
    } else {
        D_800A21C8[i - 1].b.x += n.x;
        D_800A21C8[i - 1].b.y += n.y;
        if (i + 1 < D_800A21C4) {
            D_800A21C8[i + 1].a.x += n.x;
            D_800A21C8[i + 1].a.y += n.y;
        }
    }
}

// Nudges control points along the path. A run of gentle segments bending the same way moves only if it
// strays more than twice D_800A21D4 from its chord; inside a sharp run each segment moves by its
// distance from the chord, at most D_800A21D4.
void func_8004F9C0(void) {
    Vec2f p0;
    Vec2f p1;
    Vec2f q;
    Vec2f out;
    f32 side;
    s32 i;
    s32 j;
    s32 n;
    s32 best;               // straightest segment of the run
    f32 low;
    f32 dir;
    f32 max;
    f32 d;

    for (i = 0; i < D_800A21C4; i = j + 1) {
        if (fabsf(D_800A21C8[i].unk28) <= D_800A21D0) {
            if (D_800A21C8[i].unk28 >= 0.0f) {
                side = 1.0f;
            } else {
                side = -1.0f;
            }
            best = i;
            low = fabsf(D_800A21C8[i].unk28);
            j = i + 1;
            dir = side;
            while (j < D_800A21C4 &&
                   (fabsf(D_800A21C8[j].unk28) < D_800A21D0 ||
                    ((j & 1) && (D_800A21C8[j].unk28 >= 0.0f ? dir == 1.0f : dir == -1.0f))) &&
                   (D_800A21C8[j].unk28 >= 0.0f ? dir == 1.0f : dir == -1.0f)) {
                if (fabsf(D_800A21C8[j].unk28) < low) {
                    best = j;
                    low = fabsf(D_800A21C8[j].unk28);
                }
                j++;
            }
            j--;
            max = 0.0f;
            RR_vec2Copy(&D_800A21C8[i].a, &p0);
            RR_vec2Copy(&D_800A21C8[j].b, &p1);
            for (n = i; n <= j; n++) {
                RR_bezier2Point(&D_800A21C8[n].a, &D_800A21C8[n].b, &D_800A21C8[n].c, &q, 0.5f);
                d = RR_vec2SegmentNearest(&p0, &p1, &q, &out, &side);
                if (max < d) {
                    max = d;
                }
                if (n != j) {
                    // the same point again
                    RR_bezier2Point(&D_800A21C8[n].a, &D_800A21C8[n].b, &D_800A21C8[n].c, &q, 0.5f);
                    d = RR_vec2SegmentNearest(&p0, &p1, &q, &out, &side);
                    if (max < d) {
                        max = d;
                    }
                }
                D_800A21C8[n].flags |= side > 0.0f ? 2 : 4;
            }
            if (max > 2.0f * D_800A21D4) {
                // ramp up to the straightest segment, then back down
                if (best - i > 0) {
                    f32 k = 0.0f;
                    f32 step = D_800A21D4 / (best - i);

                    for (n = i; n <= best; n++) {
                        func_8004F8A8(n, k * side);
                        k += step;
                    }
                } else {
                    func_8004F8A8(i, D_800A21D4 * side);
                }
                if (j - best > 0) {
                    f32 step = D_800A21D4 / (j - best);
                    f32 k = D_800A21D4;

                    for (n = best + 1; n <= j; n++) {
                        k -= step;
                        func_8004F8A8(n, k * side);
                    }
                }
            }
        } else {
            for (j = i; j < D_800A21C4; j++) {
                if (!(fabsf(D_800A21C8[j].unk28) > D_800A21D0)) {
                    break;
                }
            }
            j--;
            RR_vec2Copy(&D_800A21C8[i].a, &p0);
            RR_vec2Copy(&D_800A21C8[j].b, &p1);
            for (n = i + 1; n <= j - 1; n++) {
                RR_bezier2Point(&D_800A21C8[n].a, &D_800A21C8[n].b, &D_800A21C8[n].c, &q, 0.5f);
                d = RR_vec2SegmentNearest(&p0, &p1, &q, &out, &side);
                if (d > D_800A21D4) {
                    func_8004F8A8(n, D_800A21D4 * side);
                } else {
                    func_8004F8A8(n, d * side);
                }
                D_800A21C8[n].flags |= 1;
            }
        }
    }
}

// Smooths the joins between segments. Every odd segment is rebuilt to start and end on its neighbours,
// D_800A21CC of the way in (less on the longer side), with the shared corner as control point; the
// neighbours' t ranges stop where it takes over. Then the turning point and radius of each segment are
// found and, in the final pass, the slope of the ground there. The last segment runs straight on.
void func_8004FF40(s32 pass) {
    Vec2f p0;
    Vec2f p1;
    Vec3f dir;
    Vec3f side;
    Obj obj;
    PathSeg *seg[3];
    s32 debug = 0;
    s32 i;
    s32 j;
    u32 n;
    f32 t0;
    f32 t1;
    f32 d0;
    f32 d1;
    f32 d;

    D_800A21C8[0].unk1C = 0.0f;
    for (i = 2; i < D_800A21C4; i += 2) {
        seg[0] = &D_800A21C8[i - 2];
        seg[1] = &D_800A21C8[i - 1];
        seg[2] = &D_800A21C8[i];
        t0 = 1.0f - D_800A21CC;
        RR_bezier2Point(&seg[0]->a, &seg[0]->b, &seg[0]->c, &p0, t0);
        RR_vec2Copy(&p0, &seg[1]->a);
        t1 = D_800A21CC;
        RR_bezier2Point(&seg[2]->a, &seg[2]->b, &seg[2]->c, &p1, t1);
        RR_vec2Copy(&p1, &seg[1]->b);
        RR_vec2Copy(&seg[0]->b, &seg[1]->c);
        d0 = RR_vec2Distance(&p0, &seg[1]->c);
        d1 = RR_vec2Distance(&p1, &seg[1]->c);
        if (d1 < d0) {
            t0 = 1.0f - D_800A21CC * d1 / d0;
            RR_bezier2Point(&seg[0]->a, &seg[0]->b, &seg[0]->c, &p0, t0);
            RR_vec2Copy(&p0, &seg[1]->a);
        } else {
            t1 = D_800A21CC * d0 / d1;
            RR_bezier2Point(&seg[2]->a, &seg[2]->b, &seg[2]->c, &p1, t1);
            RR_vec2Copy(&p1, &seg[1]->b);
        }
        if (debug) {
            osSyncPrintf("(%f, %f) -- ", seg[1]->a.x, seg[1]->a.y);
            osSyncPrintf("(%f, %f) -- ", seg[1]->c.x, seg[1]->c.y);
            osSyncPrintf("(%f, %f)\n", seg[1]->b.x, seg[1]->b.y);
        }
        seg[0]->unk20 = t0;
        seg[2]->unk1C = t1;
        seg[1]->unk1C = 0.0f;
        seg[1]->unk20 = 1.0f;
        for (j = 0; j < 2; j++) {
            seg[j]->unk24 = RR_bezier2ExtremeT(&seg[j]->a, &seg[j]->b, &seg[j]->c);
            seg[j]->unk24 = RR_clampF(seg[j]->unk24, seg[j]->unk1C, seg[j]->unk20);
            seg[j]->unk28 = RR_bezier2Radius(&seg[j]->a, &seg[j]->b, &seg[j]->c, seg[j]->unk24);
            n = 0;
            RR_bezier2Point(&seg[j]->a, &seg[j]->b, &seg[j]->c, &seg[j]->mid, seg[j]->unk24);
            if (pass) {
                RR_objInit(&obj);
                obj.x = seg[j]->mid.x * 4.0f;
                obj.y = seg[j]->mid.y * 4.0f;
                obj.z = -1000.0f;
                while (!RR_objUpdateGround(&obj) && n < 3) {
                    n++;
                    func_8007AB74(0);
                    func_8007C0F8(0, seg[j]->mid.x, seg[j]->mid.y, 0, 0);
                }
                if (n >= 4) {
                    obj.normal.x = 0.0f;
                    obj.normal.y = 0.0f;
                    obj.normal.z = 1.0f;
                }
                RR_vec3Copy(&obj.normal, &seg[j]->normal);
                RR_bezier2Tangent(&seg[j]->a, &seg[j]->b, &seg[j]->c, (Vec2f *)&dir, seg[j]->unk24);
                dir.z = 0.0f;
                side.y = dir.x;
                side.x = -dir.y;
                side.z = 0.0f;
                d = RR_vec3Dot(&dir, &seg[j]->normal);
                seg[j]->unk40 = RR_sqrtfSafe(1.0f - d * d);
                seg[j]->unk44 = RR_vec3Dot(&side, &seg[j]->normal);
                seg[j]->unk48 = RR_sqrtfSafe(1.0f - seg[j]->unk44 * seg[j]->unk44);
                seg[j]->unk44 = -seg[j]->unk44;
            }
        }
    }
    if (pass) {
        func_8007AB74(0);
    }
    seg[0] = &D_800A21C8[i - 2];
    seg[0]->unk20 = 0.99f;
    seg[0]->unk24 = RR_bezier2ExtremeT(&seg[0]->a, &seg[0]->b, &seg[0]->c);
    seg[0]->unk24 = RR_clampF(seg[0]->unk24, seg[0]->unk1C, seg[0]->unk20);
    seg[0]->unk28 = RR_bezier2Radius(&seg[0]->a, &seg[0]->b, &seg[0]->c, seg[0]->unk24);
    RR_bezier2Point(&seg[0]->a, &seg[0]->b, &seg[0]->c, &seg[0]->mid, seg[0]->unk24);
    seg[0]->normal.x = 0.0f;
    seg[0]->normal.y = 0.0f;
    seg[0]->normal.z = 1.0f;
    seg[0]->unk40 = 1.0f;
    seg[0]->unk44 = 0.0f;
    seg[0]->unk48 = 1.0f;
    // one more segment, straight on from the end
    seg[1] = seg[0] + 1;
    RR_vec2Copy(&seg[0]->b, &seg[1]->a);
    RR_vec2Sub(&seg[0]->b, &seg[0]->c, &p0);
    RR_vec2Normalize(&p0);
    p1.x = p0.x * 10.0f;
    p1.y = p0.y * 10.0f;
    RR_vec2Sub(&seg[1]->a, &p1, &seg[1]->a);
    p1.x = p0.x * 200.0f;
    p1.y = p0.y * 200.0f;
    RR_vec2Add(&seg[1]->a, &p1, &seg[1]->c);
    RR_vec2Add(&seg[1]->c, &p1, &seg[1]->b);
    seg[1]->unk1C = 0.0f;
    seg[1]->unk20 = 1.0f;
    seg[1]->unk24 = 0.5f;
    RR_bezier2Point(&seg[1]->a, &seg[1]->b, &seg[1]->c, &seg[1]->mid, seg[1]->unk24);
    seg[1]->unk28 = 20000.0f;
    seg[1]->normal.x = 0.0f;
    seg[1]->normal.y = 0.0f;
    seg[1]->normal.z = 1.0f;
    seg[1]->unk40 = 1.0f;
    seg[1]->unk44 = 0.0f;
    seg[1]->unk48 = 1.0f;
    if (pass) {
        func_8007AB74(0);
    }
}

// Builds the path segments from the track nodes: two segments per node pair.
void RR_pathBuild(void) {
    s32 i = 0;
    s32 n = 0;
    s32 end;
    s32 j;
    PathSeg *s;

    D_800A21C0 = -1;
    end = D_800D7620.end;
    if (end != 0) {
        do {
            i = func_80066D70(i);
            n++;
        } while (i != end);
    }
    n += 2;
    if (D_800A21C8 != NULL) {
        RR_heapFree(0, D_800A21C8);
    }
    D_800A21C4 = n * 2;
    D_800A21C8 = RR_heapAlloc(0, (n * 2 + 2) * sizeof(PathSeg));
    i = 0;
    for (j = 0; j < n; j++) {
        s = &D_800A21C8[j * 2];
        RR_vec2Copy(&D_800A6544[i].pos, &s->a);
        RR_vec2Copy(&D_800A6544[i + 1].pos, &s->c);
        RR_vec2Copy(&D_800A6544[i + 2].pos, &s->b);
        s->node = i;
        if (D_800D7620.start != 0 && i == D_800D7620.start) {
            D_800A21C0 = j * 2;
        }
        i = func_80066D70(i);
    }
    func_8004FF40(0);
    func_8004F9C0();
    func_8004FF40(1);
}

s32 func_800507B0(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
    Vec2f q;
    s32 n = 0;
    s32 found;
    s32 tries;

    q.x = p->x + dir->x;
    q.y = p->y + dir->y;
    do {
        found = 0;
        tries = 0;
        do {
            if (!func_80017888(&D_800A6544[*idx].pos, &D_800A6544[*idx + 2].pos, &D_800A6544[*idx + 1].pos, t,
                               p, &q, out, dist)) {
                tries++;
                *idx = func_80066D70(*idx);
                if (tries >= 2) {
                    return 0;
                }
            } else if (*t < -2.0f) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                *idx = func_80066D70(*idx);
                if (tries >= 5) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(&D_800A6544[*idx].pos, &D_800A6544[*idx + 2].pos, &D_800A6544[*idx + 1].pos, dir,
                         RR_clampF(*t, 0.0f, 1.0f));
        if (n) {
            q.x = p->x + dir->x;
            q.y = p->y + dir->y;
        }
        n++;
    } while (n <= 0);
    return 1;
}

s32 func_80050990(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
    Vec2f q;
    s32 n = 0;
    s32 found;
    s32 tries;

    q.x = p->x + dir->x;
    q.y = p->y + dir->y;
    do {
        found = 0;
        tries = 0;
        do {
            if (!func_80017888(&D_800A6544[*idx].pos, &D_800A6544[*idx + 2].pos, &D_800A6544[*idx + 1].pos, t,
                               p, &q, out, dist)) {
                tries++;
                *idx = func_80066D70(*idx);
                if (tries >= 2) {
                    return 0;
                }
            } else if (*t < 0.0f) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                *idx = func_80066D70(*idx);
                if (tries >= 5) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(&D_800A6544[*idx].pos, &D_800A6544[*idx + 2].pos, &D_800A6544[*idx + 1].pos, dir,
                         RR_clampF(*t, 0.0f, 1.0f));
        if (n) {
            q.x = p->x + dir->x;
            q.y = p->y + dir->y;
        }
        n++;
    } while (n < 3);
    return 1;
}

s32 func_80050B70(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
    Vec2f q;
    s32 n = 0;
    s32 found;
    s32 tries;
    s32 k;

    q.x = p->x + dir->x;
    q.y = p->y + dir->y;
    do {
        found = 0;
        tries = 0;
        do {
            if (!func_80017888(&D_800A6544[*idx].pos, &D_800A6544[*idx + 2].pos, &D_800A6544[*idx + 1].pos, t,
                               p, &q, out, dist)) {
                tries++;
                k = func_80066DA0(*idx);
                *idx = k;
                if (tries >= 2 || k == 0) {
                    return 0;
                }
            } else if (2.0f < *t) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                k = func_80066D70(*idx);
                *idx = k;
                if (tries >= 2 || k == 0) {
                    return 0;
                }
            } else if (*t < 0.0f) {
                tries++;
                k = func_80066DA0(*idx);
                *idx = k;
                if (tries >= 5 || k == 0) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(&D_800A6544[*idx].pos, &D_800A6544[*idx + 2].pos, &D_800A6544[*idx + 1].pos, dir,
                         RR_clampF(*t, 0.0f, 1.0f));
        if (n) {
            q.x = p->x + dir->x;
            q.y = p->y + dir->y;
        }
        n++;
    } while (n < 3);
    return 1;
}

s32 func_80050D80(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
    Vec2f q;
    s32 n = 0;
    s32 found;
    s32 tries;

    q.x = p->x + dir->x;
    q.y = p->y + dir->y;
    do {
        found = 0;
        tries = 0;
        do {
            if (!func_80017888(&D_800A6544[*idx].pos, &D_800A6544[*idx + 2].pos, &D_800A6544[*idx + 1].pos, t,
                               p, &q, out, dist)) {
                tries++;
                *idx = func_80066D70(*idx);
                if (tries >= 2) {
                    return 0;
                }
            } else if (*t < -2.0f) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                *idx = func_80066D70(*idx);
                if (tries >= 13) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(&D_800A6544[*idx].pos, &D_800A6544[*idx + 2].pos, &D_800A6544[*idx + 1].pos, dir,
                         RR_clampF(*t, 0.0f, 1.0f));
        if (n) {
            q.x = p->x + dir->x;
            q.y = p->y + dir->y;
        }
        n++;
    } while (n < 3);
    return 1;
}

void func_80050F64(Racer *r) {
    RacerF0 *v = r->unkF0;

    if (v->unk0 < 0.0f) {
        v->unk0 = D_800D7620.unk50;
        r->unkF0->unk4 = r->rider->unk7EC;
    }
}

// Distance from p to the segment a-b; out gets the closest point, side +1 or -1 (which side p is on).
f32 RR_vec2SegmentNearest(Vec2f *a, Vec2f *b, Vec2f *p, Vec2f *out, f32 *side) {
    f32 d;
    f32 len;
    f32 u;
    f32 c;

    d = (a->y - p->y) * (a->y - b->y) - (a->x - p->x) * (b->x - a->x);
    if (d < 0.0f) {
        RR_vec2Copy(a, out);
        return RR_approxHypot(a->x - p->x, a->y - p->y);
    }
    len = RR_approxHypot(a->x - b->x, a->y - b->y);
    if (len == 0.0f) {
        return RR_approxHypot(b->x - p->x, b->y - p->y);
    }
    u = d / (len * len);
    if (1.0f < u) {
        RR_vec2Copy(b, out);
        return RR_approxHypot(b->x - p->x, b->y - p->y);
    }
    out->x = a->x + u * (b->x - a->x);
    out->y = a->y + u * (b->y - a->y);
    c = ((a->y - p->y) * (b->x - a->x) - (a->x - p->x) * (b->y - a->y)) / len;
    if (0.0f < c) {
        *side = 1.0f;
        return c;
    }
    *side = -1.0f;
    return -c;
}
