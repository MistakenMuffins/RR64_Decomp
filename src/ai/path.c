// Track path as a chain of 2D quadratic Bezier segments (0x8004F650 - 0x80051148). The segments
// (0x50 bytes each, g_path_segs) are built from the track nodes (g_path_nodes) by RR_pathBuild;
// the rest find where a line from a point crosses the path, and nudge the control points.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "path.h"
#include "world.h"

extern s32 s_path_start_seg;      // start segment
extern f32 s_path_join_t;      // t where the joins start
extern f32 s_path_bend_radius;      // a wider bend counts as straight
extern f32 s_path_nudge_max;      // how far to move the control points

void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 RR_bezier2ExtremeT(Vec2f *a, Vec2f *b, Vec2f *c);
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
s32 RR_bezier2CrossLineOnCurve(Vec2f *a, Vec2f *b, Vec2f *c, f32 *t, Vec2f *p0, Vec2f *p1, Vec2f *out, f32 *dist);
f32 RR_clampF(f32 x, f32 min, f32 max);
f32 RR_approxHypot(f32 x, f32 y);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_vec2Add(Vec2f *a, Vec2f *b, Vec2f *out);
void RR_vec2Sub(Vec2f *a, Vec2f *b, Vec2f *out);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
f32 RR_vec2Normalize(Vec2f *v);
f32 RR_sqrtfSafe(f32 x);
void RR_objInit(Obj *o);
void osSyncPrintf(const char *fmt, ...);
void RR_heapFree(s32 heap, void *p);
void *RR_heapAlloc(s32 heap, u32 size);
s32 RR_pathNodeNext(s32 node);
s32 RR_pathNodePrev(s32 node);
void RR_pathCutCorners(void);
void RR_pathSmoothJoins(s32 pass);
f32 RR_vec2SegmentNearest(Vec2f *a, Vec2f *b, Vec2f *p, Vec2f *out, f32 *side);

s32 RR_pathSegOfNode(Racer *r, s32 node) {
    return node;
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
            if (!RR_bezier2CrossLineOnCurve(&g_path_segs[i].a, &g_path_segs[i].b, &g_path_segs[i].c, t, p, &q, out, dist)) {
                i++;
                if (i == s_path_start_seg) {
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
                if (g_path_segs[i].t_max < *t) {
                    i++;
                    if (i == s_path_start_seg) {
                        i = 0;
                    } else {
                        tries++;
                        if (tries >= 5) {
                            return 0;
                        }
                        if (i >= g_path_seg_count) {
                            return 0;
                        }
                    }
                } else {
                    f32 v;

                    found = 1;
                    v = RR_clampF(*t, g_path_segs[i].t_min, 1.0f);
                    *t = v;
                    if (v != v) {
                        n = 1;
                    }
                }
            }
        } while (!found);
        RR_bezier2Normal(&g_path_segs[i].a, &g_path_segs[i].b, &g_path_segs[i].c, dir, *t);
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
void RR_pathNudge(s32 i, f32 k) {
    Vec2f n;

    RR_bezier2Normal(&g_path_segs[i].a, &g_path_segs[i].b, &g_path_segs[i].c, &n, 0.5f);
    n.x *= k;
    n.y *= k;
    if (!(i & 1)) {
        g_path_segs[i].c.x += n.x;
        g_path_segs[i].c.y += n.y;
    } else {
        g_path_segs[i - 1].b.x += n.x;
        g_path_segs[i - 1].b.y += n.y;
        if (i + 1 < g_path_seg_count) {
            g_path_segs[i + 1].a.x += n.x;
            g_path_segs[i + 1].a.y += n.y;
        }
    }
}

// Nudges control points along the path. A run of segments that bend the same way moves only if it strays
// more than twice s_path_nudge_max from its chord; inside a nearly straight run each segment moves by its
// distance from the chord, at most s_path_nudge_max.
void RR_pathCutCorners(void) {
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

    for (i = 0; i < g_path_seg_count; i = j + 1) {
        if (fabsf(g_path_segs[i].radius) <= s_path_bend_radius) {
            if (g_path_segs[i].radius >= 0.0f) {
                side = 1.0f;
            } else {
                side = -1.0f;
            }
            best = i;
            low = fabsf(g_path_segs[i].radius);
            j = i + 1;
            dir = side;
            while (j < g_path_seg_count &&
                   (fabsf(g_path_segs[j].radius) < s_path_bend_radius ||
                    ((j & 1) && (g_path_segs[j].radius >= 0.0f ? dir == 1.0f : dir == -1.0f))) &&
                   (g_path_segs[j].radius >= 0.0f ? dir == 1.0f : dir == -1.0f)) {
                if (fabsf(g_path_segs[j].radius) < low) {
                    best = j;
                    low = fabsf(g_path_segs[j].radius);
                }
                j++;
            }
            j--;
            max = 0.0f;
            RR_vec2Copy(&g_path_segs[i].a, &p0);
            RR_vec2Copy(&g_path_segs[j].b, &p1);
            for (n = i; n <= j; n++) {
                RR_bezier2Point(&g_path_segs[n].a, &g_path_segs[n].b, &g_path_segs[n].c, &q, 0.5f);
                d = RR_vec2SegmentNearest(&p0, &p1, &q, &out, &side);
                if (max < d) {
                    max = d;
                }
                if (n != j) {
                    // the same point again
                    RR_bezier2Point(&g_path_segs[n].a, &g_path_segs[n].b, &g_path_segs[n].c, &q, 0.5f);
                    d = RR_vec2SegmentNearest(&p0, &p1, &q, &out, &side);
                    if (max < d) {
                        max = d;
                    }
                }
                g_path_segs[n].flags |= side > 0.0f ? PATH_SEG_FLAG_BEND_LEFT : PATH_SEG_FLAG_BEND_RIGHT;
            }
            if (max > 2.0f * s_path_nudge_max) {
                // ramp up to the sharpest segment, then back down
                if (best - i > 0) {
                    f32 k = 0.0f;
                    f32 step = s_path_nudge_max / (best - i);

                    for (n = i; n <= best; n++) {
                        RR_pathNudge(n, k * side);
                        k += step;
                    }
                } else {
                    RR_pathNudge(i, s_path_nudge_max * side);
                }
                if (j - best > 0) {
                    f32 step = s_path_nudge_max / (j - best);
                    f32 k = s_path_nudge_max;

                    for (n = best + 1; n <= j; n++) {
                        k -= step;
                        RR_pathNudge(n, k * side);
                    }
                }
            }
        } else {
            for (j = i; j < g_path_seg_count; j++) {
                if (!(fabsf(g_path_segs[j].radius) > s_path_bend_radius)) {
                    break;
                }
            }
            j--;
            RR_vec2Copy(&g_path_segs[i].a, &p0);
            RR_vec2Copy(&g_path_segs[j].b, &p1);
            for (n = i + 1; n <= j - 1; n++) {
                RR_bezier2Point(&g_path_segs[n].a, &g_path_segs[n].b, &g_path_segs[n].c, &q, 0.5f);
                d = RR_vec2SegmentNearest(&p0, &p1, &q, &out, &side);
                if (d > s_path_nudge_max) {
                    RR_pathNudge(n, s_path_nudge_max * side);
                } else {
                    RR_pathNudge(n, d * side);
                }
                g_path_segs[n].flags |= PATH_SEG_FLAG_STRAIGHT;
            }
        }
    }
}

// Smooths the joins between segments. Every odd segment is rebuilt to start and end on its neighbours,
// s_path_join_t of the way in (less on the longer side), with the shared corner as control point; the
// neighbours' t ranges stop where it takes over. Then the turning point and radius of each segment are
// found and, in the final pass, the slope of the ground there. The last segment runs straight on.
void RR_pathSmoothJoins(s32 pass) {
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

    g_path_segs[0].t_min = 0.0f;
    for (i = 2; i < g_path_seg_count; i += 2) {
        seg[0] = &g_path_segs[i - 2];
        seg[1] = &g_path_segs[i - 1];
        seg[2] = &g_path_segs[i];
        t0 = 1.0f - s_path_join_t;
        RR_bezier2Point(&seg[0]->a, &seg[0]->b, &seg[0]->c, &p0, t0);
        RR_vec2Copy(&p0, &seg[1]->a);
        t1 = s_path_join_t;
        RR_bezier2Point(&seg[2]->a, &seg[2]->b, &seg[2]->c, &p1, t1);
        RR_vec2Copy(&p1, &seg[1]->b);
        RR_vec2Copy(&seg[0]->b, &seg[1]->c);
        d0 = RR_vec2Distance(&p0, &seg[1]->c);
        d1 = RR_vec2Distance(&p1, &seg[1]->c);
        if (d1 < d0) {
            t0 = 1.0f - s_path_join_t * d1 / d0;
            RR_bezier2Point(&seg[0]->a, &seg[0]->b, &seg[0]->c, &p0, t0);
            RR_vec2Copy(&p0, &seg[1]->a);
        } else {
            t1 = s_path_join_t * d0 / d1;
            RR_bezier2Point(&seg[2]->a, &seg[2]->b, &seg[2]->c, &p1, t1);
            RR_vec2Copy(&p1, &seg[1]->b);
        }
        if (debug) {
            osSyncPrintf("(%f, %f) -- ", seg[1]->a.x, seg[1]->a.y);
            osSyncPrintf("(%f, %f) -- ", seg[1]->c.x, seg[1]->c.y);
            osSyncPrintf("(%f, %f)\n", seg[1]->b.x, seg[1]->b.y);
        }
        seg[0]->t_max = t0;
        seg[2]->t_min = t1;
        seg[1]->t_min = 0.0f;
        seg[1]->t_max = 1.0f;
        for (j = 0; j < 2; j++) {
            seg[j]->bend_t = RR_bezier2ExtremeT(&seg[j]->a, &seg[j]->b, &seg[j]->c);
            seg[j]->bend_t = RR_clampF(seg[j]->bend_t, seg[j]->t_min, seg[j]->t_max);
            seg[j]->radius = RR_bezier2Radius(&seg[j]->a, &seg[j]->b, &seg[j]->c, seg[j]->bend_t);
            n = 0;
            RR_bezier2Point(&seg[j]->a, &seg[j]->b, &seg[j]->c, &seg[j]->mid, seg[j]->bend_t);
            if (pass) {
                RR_objInit(&obj);
                obj.x = seg[j]->mid.x * 4.0f;
                obj.y = seg[j]->mid.y * 4.0f;
                obj.z = -1000.0f;
                while (!RR_objUpdateGround(&obj) && n < 3) {
                    n++;
                    RR_worldReset(0);
                    RR_worldLoadAround(0, seg[j]->mid.x, seg[j]->mid.y, 0, 0);
                }
                if (n >= 4) {
                    obj.normal.x = 0.0f;
                    obj.normal.y = 0.0f;
                    obj.normal.z = 1.0f;
                }
                RR_vec3Copy(&obj.normal, &seg[j]->normal);
                RR_bezier2Tangent(&seg[j]->a, &seg[j]->b, &seg[j]->c, (Vec2f *)&dir, seg[j]->bend_t);
                dir.z = 0.0f;
                side.y = dir.x;
                side.x = -dir.y;
                side.z = 0.0f;
                d = RR_vec3Dot(&dir, &seg[j]->normal);
                seg[j]->slope_cos = RR_sqrtfSafe(1.0f - d * d);
                seg[j]->bank_sin = RR_vec3Dot(&side, &seg[j]->normal);
                seg[j]->bank_cos = RR_sqrtfSafe(1.0f - seg[j]->bank_sin * seg[j]->bank_sin);
                seg[j]->bank_sin = -seg[j]->bank_sin;
            }
        }
    }
    if (pass) {
        RR_worldReset(0);
    }
    seg[0] = &g_path_segs[i - 2];
    seg[0]->t_max = 0.99f;
    seg[0]->bend_t = RR_bezier2ExtremeT(&seg[0]->a, &seg[0]->b, &seg[0]->c);
    seg[0]->bend_t = RR_clampF(seg[0]->bend_t, seg[0]->t_min, seg[0]->t_max);
    seg[0]->radius = RR_bezier2Radius(&seg[0]->a, &seg[0]->b, &seg[0]->c, seg[0]->bend_t);
    RR_bezier2Point(&seg[0]->a, &seg[0]->b, &seg[0]->c, &seg[0]->mid, seg[0]->bend_t);
    seg[0]->normal.x = 0.0f;
    seg[0]->normal.y = 0.0f;
    seg[0]->normal.z = 1.0f;
    seg[0]->slope_cos = 1.0f;
    seg[0]->bank_sin = 0.0f;
    seg[0]->bank_cos = 1.0f;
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
    seg[1]->t_min = 0.0f;
    seg[1]->t_max = 1.0f;
    seg[1]->bend_t = 0.5f;
    RR_bezier2Point(&seg[1]->a, &seg[1]->b, &seg[1]->c, &seg[1]->mid, seg[1]->bend_t);
    seg[1]->radius = 20000.0f;
    seg[1]->normal.x = 0.0f;
    seg[1]->normal.y = 0.0f;
    seg[1]->normal.z = 1.0f;
    seg[1]->slope_cos = 1.0f;
    seg[1]->bank_sin = 0.0f;
    seg[1]->bank_cos = 1.0f;
    if (pass) {
        RR_worldReset(0);
    }
}

// Builds the path segments from the track nodes: two segments per node pair.
void RR_pathBuild(void) {
    s32 i = 0;
    s32 n = 0;
    s32 end;
    s32 j;
    PathSeg *s;

    s_path_start_seg = -1;
    end = g_race.end;
    if (end != 0) {
        do {
            i = RR_pathNodeNext(i);
            n++;
        } while (i != end);
    }
    n += 2;
    if (g_path_segs != NULL) {
        RR_heapFree(HEAP_GENERAL, g_path_segs);
    }
    g_path_seg_count = n * 2;
    g_path_segs = RR_heapAlloc(HEAP_GENERAL, (n * 2 + 2) * sizeof(PathSeg));
    i = 0;
    for (j = 0; j < n; j++) {
        s = &g_path_segs[j * 2];
        RR_vec2Copy(&g_path_nodes[i].pos, &s->a);
        RR_vec2Copy(&g_path_nodes[i + 1].pos, &s->c);
        RR_vec2Copy(&g_path_nodes[i + 2].pos, &s->b);
        s->node = i;
        if (g_race.start != 0 && i == g_race.start) {
            s_path_start_seg = j * 2;
        }
        i = RR_pathNodeNext(i);
    }
    RR_pathSmoothJoins(0);
    RR_pathCutCorners();
    RR_pathSmoothJoins(1);
}

s32 RR_pathNodesCross(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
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
            if (!RR_bezier2CrossLineOnCurve(&g_path_nodes[*idx].pos, &g_path_nodes[*idx + 2].pos, &g_path_nodes[*idx + 1].pos, t,
                               p, &q, out, dist)) {
                tries++;
                *idx = RR_pathNodeNext(*idx);
                if (tries >= 2) {
                    return 0;
                }
            } else if (*t < -2.0f) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                *idx = RR_pathNodeNext(*idx);
                if (tries >= 5) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(&g_path_nodes[*idx].pos, &g_path_nodes[*idx + 2].pos, &g_path_nodes[*idx + 1].pos, dir,
                         RR_clampF(*t, 0.0f, 1.0f));
        if (n) {
            q.x = p->x + dir->x;
            q.y = p->y + dir->y;
        }
        n++;
    } while (n <= 0);
    return 1;
}

s32 RR_pathNodesCrossAhead(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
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
            if (!RR_bezier2CrossLineOnCurve(&g_path_nodes[*idx].pos, &g_path_nodes[*idx + 2].pos, &g_path_nodes[*idx + 1].pos, t,
                               p, &q, out, dist)) {
                tries++;
                *idx = RR_pathNodeNext(*idx);
                if (tries >= 2) {
                    return 0;
                }
            } else if (*t < 0.0f) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                *idx = RR_pathNodeNext(*idx);
                if (tries >= 5) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(&g_path_nodes[*idx].pos, &g_path_nodes[*idx + 2].pos, &g_path_nodes[*idx + 1].pos, dir,
                         RR_clampF(*t, 0.0f, 1.0f));
        if (n) {
            q.x = p->x + dir->x;
            q.y = p->y + dir->y;
        }
        n++;
    } while (n < 3);
    return 1;
}

s32 RR_pathNodesCrossBothWays(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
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
            if (!RR_bezier2CrossLineOnCurve(&g_path_nodes[*idx].pos, &g_path_nodes[*idx + 2].pos, &g_path_nodes[*idx + 1].pos, t,
                               p, &q, out, dist)) {
                tries++;
                k = RR_pathNodePrev(*idx);
                *idx = k;
                if (tries >= 2 || k == 0) {
                    return 0;
                }
            } else if (2.0f < *t) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                k = RR_pathNodeNext(*idx);
                *idx = k;
                if (tries >= 2 || k == 0) {
                    return 0;
                }
            } else if (*t < 0.0f) {
                tries++;
                k = RR_pathNodePrev(*idx);
                *idx = k;
                if (tries >= 5 || k == 0) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(&g_path_nodes[*idx].pos, &g_path_nodes[*idx + 2].pos, &g_path_nodes[*idx + 1].pos, dir,
                         RR_clampF(*t, 0.0f, 1.0f));
        if (n) {
            q.x = p->x + dir->x;
            q.y = p->y + dir->y;
        }
        n++;
    } while (n < 3);
    return 1;
}

s32 RR_pathNodesCrossFar(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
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
            if (!RR_bezier2CrossLineOnCurve(&g_path_nodes[*idx].pos, &g_path_nodes[*idx + 2].pos, &g_path_nodes[*idx + 1].pos, t,
                               p, &q, out, dist)) {
                tries++;
                *idx = RR_pathNodeNext(*idx);
                if (tries >= 2) {
                    return 0;
                }
            } else if (*t < -2.0f) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                *idx = RR_pathNodeNext(*idx);
                if (tries >= 13) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(&g_path_nodes[*idx].pos, &g_path_nodes[*idx + 2].pos, &g_path_nodes[*idx + 1].pos, dir,
                         RR_clampF(*t, 0.0f, 1.0f));
        if (n) {
            q.x = p->x + dir->x;
            q.y = p->y + dir->y;
        }
        n++;
    } while (n < 3);
    return 1;
}

void RR_racerLeavePath(Racer *r) {
    PathPos *path = r->path;

    if (path->off_since < 0.0f) {
        path->off_since = g_race.time;
        r->path->off_ridden = r->bike->odometer;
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
