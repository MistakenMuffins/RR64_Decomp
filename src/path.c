// Track path as a chain of 2D quadratic Bezier segments (0x8004F650 - 0x80051148). The segments
// (0x50 bytes each, D_800A21C8) are built from the track nodes (D_800A6544) by RR_pathBuild;
// the rest find where a line from a point crosses the path, and nudge the control points.
// func_8004FF40 doesn't match yet (notes in nonmatching/path.c).
#include "common.h"
#include "include_asm.h"
#include "bike.h"
#include "race.h"
#include "path.h"

extern s32 D_800A21C0;      // start segment
extern f32 D_800A21D0;      // curvature limit
extern f32 D_800A21D4;      // how far to move the control points

void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
s32 func_80017888(Vec2f *a, Vec2f *b, Vec2f *c, f32 *t, Vec2f *p0, Vec2f *p1, Vec2f *out, f32 *dist);
f32 RR_clampF(f32 x, f32 min, f32 max);
f32 RR_approxHypot(f32 x, f32 y);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_heapFree(s32 heap, void *p);
void *RR_heapAlloc(s32 heap, u32 size);
s32 func_80066D70(s32 node);
s32 func_80066DA0(s32 node);
void func_8004F9C0(void);
void func_8004FF40(s32 pass);
f32 RR_vec2SegmentNearest(Vec2f *a, Vec2f *b, Vec2f *p, Vec2f *out, f32 *side);

s32 func_8004F650(s32 a, s32 b) {
    return b;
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

const char D_80004D68[] = "(%f, %f) -- ";
const char D_80004D78[] = "(%f, %f)\n";
const f32 D_80004D84 = 1.0f;
const f32 D_80004D88 = 4.0f;
const f32 D_80004D8C = -1000.0f;
const f32 D_80004D90 = 0.99f;
const f32 D_80004D94 = 1.0f;
const f32 D_80004D98 = 10.0f;
const f32 D_80004D9C = 200.0f;
const f32 D_80004DA0 = 0.5f;
const f32 D_80004DA4 = 20000.0f;

INCLUDE_ASM("asm/nonmatchings/path", func_8004FF40);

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
