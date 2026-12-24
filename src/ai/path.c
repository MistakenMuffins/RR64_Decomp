// Track path as a chain of 2D quadratic Bezier segments (0x8004F650 - 0x80051148). The segments
// (0x50 bytes each, g_path_segs) are built from the track nodes (g_path_nodes) by RR_pathBuild;
// the rest find where a line from a point crosses the path, and nudge the control points.
#include "common.h"
#include "ultra.h"
#include "ai/path.h"
#include "ai/route.h"
#include "core/atan.h"
#include "core/bezier2.h"
#include "core/heap.h"
#include "core/util.h"
#include "core/vec.h"
#include "world/obj.h"
#include "world/world.h"

static s32 s_path_start_seg = -1;           // start segment
s32 g_path_seg_count = 0;
PathSeg *g_path_segs = NULL;
static f32 s_path_join_t = 0.24f;           // t where the joins start
static f32 s_path_bend_radius = 500.0f;     // a wider bend counts as straight
static f32 s_path_nudge_max = 4.5f;         // how far to move the control points

f32 RR_vec2SegmentNearest(Vec2f *a, Vec2f *b, Vec2f *pos, Vec2f *out, f32 *side);

// The segment that starts at a node: they have the same numbers, as there are two of each per curve.
// UNUSED: racer (never read).
s32 RR_pathSegOfNode(Racer *racer, s32 node) {
    return node;
}

// Where the line through pos along dir crosses the path's segments: how a racer's place on the path is found, each
// step.
// Tries segment *idx first and goes on to the next while the crossing lies past the segment's t_max, up to 4 further;
// two segments that the line doesn't cross at all end the search. Behind the race's start in a circuit it goes on with
// segment 0. The t found is raised to t_min at least, where the join before it ends.
// Out: segment *idx (unchanged on failure), signed distance *dist from pos to the path, *t, the point *out, and in
// *dir the path's unit normal there. Returns 1, or 0 if nothing was found or it is more than 100 away.
// UNUSED: unused (a racer, never read).
s32 RR_pathCross(Racer *unused, Vec2f *pos, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
    Vec2f line_end;
    s32 pass = 0;
    s32 found;
    s32 seg = *idx;
    s32 tries;

    line_end.x = pos->x + dir->x;
    line_end.y = pos->y + dir->y;
    do {
        found = 0;
        tries = 0;
        do {
            if (!RR_bezier2CrossLineOnCurve(SEG_CURVE(&g_path_segs[seg]), t, pos, &line_end, out, dist)) {
                seg++;
                if (seg == s_path_start_seg) {
                    seg = 0;
                }
                tries++;
                if (tries >= 2) {
                    return 0;
                }
            } else {
                if (*t < -2.0f) {
                    return 0;
                }
                if (g_path_segs[seg].t_max < *t) {
                    seg++;
                    if (seg == s_path_start_seg) {
                        seg = 0;
                    } else {
                        tries++;
                        if (tries >= 5) {
                            return 0;
                        }
                        if (seg >= g_path_seg_count) {
                            return 0;
                        }
                    }
                } else {
                    f32 clamped;

                    found = 1;
                    clamped = RR_clampF(*t, g_path_segs[seg].t_min, 1.0f);
                    *t = clamped;
                    if (clamped != clamped) {       // not a number
                        pass = 1;
                    }
                }
            }
        } while (!found);
        RR_bezier2Normal(SEG_CURVE(&g_path_segs[seg]), dir, *t);
        if (pass) {
            line_end.x = pos->x + dir->x;
            line_end.y = pos->y + dir->y;
        }
        pass++;
    } while (pass <= 0);
    if (fabsf(*dist) > 100.0f) {
        return 0;
    }
    *idx = seg;
    return 1;
}

// Moves a segment sideways by amount, along its normal at the middle (> 0: left). For an even one, a curve, that moves
// the control point; for an odd one, a join, the ends it shares with its neighbours.
void RR_pathNudge(s32 seg, f32 amount) {
    Vec2f normal;

    RR_bezier2Normal(SEG_CURVE(&g_path_segs[seg]), &normal, 0.5f);
    normal.x *= amount;
    normal.y *= amount;
    if (!(seg & 1)) {
        g_path_segs[seg].c.x += normal.x;
        g_path_segs[seg].c.y += normal.y;
    } else {
        g_path_segs[seg - 1].b.x += normal.x;
        g_path_segs[seg - 1].b.y += normal.y;
        if (seg + 1 < g_path_seg_count) {
            g_path_segs[seg + 1].a.x += normal.x;
            g_path_segs[seg + 1].a.y += normal.y;
        }
    }
}

// Makes the path cut corners the way a rider would: nudges control points along it, one run of segments (first to
// last) after the other; once, while the path is built.
// A run that bends the same way moves only if it strays more than twice s_path_nudge_max from its chord: then towards
// the chord, from 0 at its ends to s_path_nudge_max at its sharpest segment. Inside a nearly straight run each segment
// moves by its distance from the chord, at most s_path_nudge_max. Also sets each segment's flags. See the ORIGINAL BUG
// marks below.
void RR_pathCutCorners(void) {
    Vec2f chord_start;
    Vec2f chord_end;
    Vec2f mid;
    Vec2f nearest;
    f32 side;
    s32 first;
    s32 last;
    s32 i;
    s32 sharpest;           // segment of the run with the smallest radius
    f32 min_radius;
    f32 run_side;
    f32 max_dist;
    f32 dist;

    for (first = 0; first < g_path_seg_count; first = last + 1) {
        // ORIGINAL BUG: RR_bezier2Radius gives 0 for a straight, so a really straight segment counts as a left bend,
        // and as the sharpest of its run. Where one lies next to a left bend, the nudge peaks at the straight instead
        // of in the bend. Few segments are that straight.
        if (fabsf(g_path_segs[first].radius) <= s_path_bend_radius) {
            // a bend: the run goes on as long as it bends the same way
            if (g_path_segs[first].radius >= 0.0f) {
                side = 1.0f;
            } else {
                side = -1.0f;
            }
            sharpest = first;
            min_radius = fabsf(g_path_segs[first].radius);
            last = first + 1;
            run_side = side;
            while (last < g_path_seg_count &&
                   (fabsf(g_path_segs[last].radius) < s_path_bend_radius ||
                    ((last & 1) && (g_path_segs[last].radius >= 0.0f ? run_side == 1.0f : run_side == -1.0f))) &&
                   (g_path_segs[last].radius >= 0.0f ? run_side == 1.0f : run_side == -1.0f)) {
                if (fabsf(g_path_segs[last].radius) < min_radius) {
                    sharpest = last;
                    min_radius = fabsf(g_path_segs[last].radius);
                }
                last++;
            }
            last--;
            max_dist = 0.0f;
            RR_vec2Copy(&g_path_segs[first].a, &chord_start);
            RR_vec2Copy(&g_path_segs[last].b, &chord_end);
            for (i = first; i <= last; i++) {
                RR_bezier2Point(SEG_CURVE(&g_path_segs[i]), &mid, 0.5f);
                dist = RR_vec2SegmentNearest(&chord_start, &chord_end, &mid, &nearest, &side);
                if (max_dist < dist) {
                    max_dist = dist;
                }
                if (i != last) {
                    // ORIGINAL BUG (likely): measures the same point again. No effect, because the result is the same.
                    // Another point of the segment (its end) was probably meant.
                    RR_bezier2Point(SEG_CURVE(&g_path_segs[i]), &mid, 0.5f);
                    dist = RR_vec2SegmentNearest(&chord_start, &chord_end, &mid, &nearest, &side);
                    if (max_dist < dist) {
                        max_dist = dist;
                    }
                }
                g_path_segs[i].flags |= side > 0.0f ? PATH_SEG_FLAG_BEND_LEFT : PATH_SEG_FLAG_BEND_RIGHT;
            }
            if (max_dist > 2.0f * s_path_nudge_max) {
                // ramp up to the sharpest segment, then back down
                if (sharpest - first > 0) {
                    f32 amount = 0.0f;
                    f32 step = s_path_nudge_max / (sharpest - first);

                    for (i = first; i <= sharpest; i++) {
                        RR_pathNudge(i, amount * side);
                        amount += step;
                    }
                } else {
                    RR_pathNudge(first, s_path_nudge_max * side);
                }
                if (last - sharpest > 0) {
                    f32 step = s_path_nudge_max / (last - sharpest);
                    f32 amount = s_path_nudge_max;

                    for (i = sharpest + 1; i <= last; i++) {
                        amount -= step;
                        RR_pathNudge(i, amount * side);
                    }
                }
            }
        } else {
            // nearly straight: up to the next bend
            for (last = first; last < g_path_seg_count; last++) {
                if (!(fabsf(g_path_segs[last].radius) > s_path_bend_radius)) {
                    break;
                }
            }
            last--;
            RR_vec2Copy(&g_path_segs[first].a, &chord_start);
            RR_vec2Copy(&g_path_segs[last].b, &chord_end);
            for (i = first + 1; i <= last - 1; i++) {
                RR_bezier2Point(SEG_CURVE(&g_path_segs[i]), &mid, 0.5f);
                dist = RR_vec2SegmentNearest(&chord_start, &chord_end, &mid, &nearest, &side);
                if (dist > s_path_nudge_max) {
                    RR_pathNudge(i, s_path_nudge_max * side);
                } else {
                    RR_pathNudge(i, dist * side);
                }
                g_path_segs[i].flags |= PATH_SEG_FLAG_STRAIGHT;
            }
        }
    }
}

// Smooths the joins between the curves and works out what the riders need to know about each segment; pass 0 before
// the corners are cut, pass 1 after.
// Every odd segment is rebuilt to start and end on its neighbours, s_path_join_t of the way in (less on the longer
// side), with the shared corner as control point; the neighbours' t ranges stop where it takes over. Then the turning
// point and radius of each segment are found and, in pass 1, the ground's normal there, for which the world is loaded
// around it, and from that slope and bank. The last curve counts as level, and one more segment runs straight on from
// the path's end. See ORIGINAL BUG below.
void RR_pathSmoothJoins(s32 pass) {
    Vec2f start;
    Vec2f end;
    Vec3f along;
    Vec3f across;
    Obj obj;
    PathSeg *segs[3];       // the one before the join, the join, the one after it
    s32 debug = 0;
    s32 i;
    s32 j;
    u32 tries;
    f32 prev_t;
    f32 next_t;
    f32 prev_len;
    f32 next_len;
    f32 slope_sin;

    // the joins, and each segment's sharpest point
    g_path_segs[0].t_min = 0.0f;
    for (i = 2; i < g_path_seg_count; i += 2) {
        segs[0] = &g_path_segs[i - 2];
        segs[1] = &g_path_segs[i - 1];
        segs[2] = &g_path_segs[i];
        prev_t = 1.0f - s_path_join_t;
        RR_bezier2Point(SEG_CURVE(segs[0]), &start, prev_t);
        RR_vec2Copy(&start, &segs[1]->a);
        next_t = s_path_join_t;
        RR_bezier2Point(SEG_CURVE(segs[2]), &end, next_t);
        RR_vec2Copy(&end, &segs[1]->b);
        RR_vec2Copy(&segs[0]->b, &segs[1]->c);
        prev_len = RR_vec2Distance(&start, &segs[1]->c);
        next_len = RR_vec2Distance(&end, &segs[1]->c);
        if (next_len < prev_len) {
            prev_t = 1.0f - s_path_join_t * next_len / prev_len;
            RR_bezier2Point(SEG_CURVE(segs[0]), &start, prev_t);
            RR_vec2Copy(&start, &segs[1]->a);
        } else {
            next_t = s_path_join_t * prev_len / next_len;
            RR_bezier2Point(SEG_CURVE(segs[2]), &end, next_t);
            RR_vec2Copy(&end, &segs[1]->b);
        }
        if (debug) {
            osSyncPrintf("(%f, %f) -- ", segs[1]->a.x, segs[1]->a.y);
            osSyncPrintf("(%f, %f) -- ", segs[1]->c.x, segs[1]->c.y);
            osSyncPrintf("(%f, %f)\n", segs[1]->b.x, segs[1]->b.y);
        }
        segs[0]->t_max = prev_t;
        segs[2]->t_min = next_t;
        segs[1]->t_min = 0.0f;
        segs[1]->t_max = 1.0f;
        for (j = 0; j < 2; j++) {
            segs[j]->bend_t = RR_bezier2ExtremeT(SEG_CURVE(segs[j]));
            segs[j]->bend_t = RR_clampF(segs[j]->bend_t, segs[j]->t_min, segs[j]->t_max);
            segs[j]->radius = RR_bezier2Radius(SEG_CURVE(segs[j]), segs[j]->bend_t);
            tries = 0;
            RR_bezier2Point(SEG_CURVE(segs[j]), &segs[j]->mid, segs[j]->bend_t);
            if (pass) {
                RR_objInit(&obj);
                obj.x = segs[j]->mid.x * 4.0f;
                obj.y = segs[j]->mid.y * 4.0f;
                obj.z = -1000.0f;
                while (!RR_objUpdateGround(&obj) && tries < 3) {
                    tries++;
                    RR_worldReset(0);
                    RR_worldLoadAround(0, segs[j]->mid.x, segs[j]->mid.y, 0, 0);
                }
                // ORIGINAL BUG: never true, the loop ends at 3. No effect, because RR_objInit has already set this
                // same normal. tries >= 3 was meant.
                if (tries >= 4) {
                    obj.normal.x = 0.0f;
                    obj.normal.y = 0.0f;
                    obj.normal.z = 1.0f;
                }
                RR_vec3Copy(&obj.normal, &segs[j]->normal);
                RR_bezier2Tangent(SEG_CURVE(segs[j]), (Vec2f *)&along, segs[j]->bend_t);
                along.z = 0.0f;
                across.y = along.x;
                across.x = -along.y;
                across.z = 0.0f;
                slope_sin = RR_vec3Dot(&along, &segs[j]->normal);
                segs[j]->slope_cos = RR_sqrtfSafe(1.0f - slope_sin * slope_sin);
                segs[j]->bank_sin = RR_vec3Dot(&across, &segs[j]->normal);
                segs[j]->bank_cos = RR_sqrtfSafe(1.0f - segs[j]->bank_sin * segs[j]->bank_sin);
                segs[j]->bank_sin = -segs[j]->bank_sin;
            }
        }
    }
    if (pass) {
        RR_worldReset(0);
    }
    // the last segment has no join after it
    segs[0] = &g_path_segs[i - 2];
    segs[0]->t_max = 0.99f;
    segs[0]->bend_t = RR_bezier2ExtremeT(SEG_CURVE(segs[0]));
    segs[0]->bend_t = RR_clampF(segs[0]->bend_t, segs[0]->t_min, segs[0]->t_max);
    segs[0]->radius = RR_bezier2Radius(SEG_CURVE(segs[0]), segs[0]->bend_t);
    RR_bezier2Point(SEG_CURVE(segs[0]), &segs[0]->mid, segs[0]->bend_t);
    segs[0]->normal.x = 0.0f;
    segs[0]->normal.y = 0.0f;
    segs[0]->normal.z = 1.0f;
    segs[0]->slope_cos = 1.0f;
    segs[0]->bank_sin = 0.0f;
    segs[0]->bank_cos = 1.0f;
    // one more segment, straight on from the end; start is now the direction there, end a step along it
    segs[1] = segs[0] + 1;
    RR_vec2Copy(&segs[0]->b, &segs[1]->a);
    RR_vec2Sub(&segs[0]->b, &segs[0]->c, &start);
    RR_vec2Normalize(&start);
    end.x = start.x * 10.0f;
    end.y = start.y * 10.0f;
    RR_vec2Sub(&segs[1]->a, &end, &segs[1]->a);
    end.x = start.x * 200.0f;
    end.y = start.y * 200.0f;
    RR_vec2Add(&segs[1]->a, &end, &segs[1]->c);
    RR_vec2Add(&segs[1]->c, &end, &segs[1]->b);
    segs[1]->t_min = 0.0f;
    segs[1]->t_max = 1.0f;
    segs[1]->bend_t = 0.5f;
    RR_bezier2Point(SEG_CURVE(segs[1]), &segs[1]->mid, segs[1]->bend_t);
    segs[1]->radius = 20000.0f;
    segs[1]->normal.x = 0.0f;
    segs[1]->normal.y = 0.0f;
    segs[1]->normal.z = 1.0f;
    segs[1]->slope_cos = 1.0f;
    segs[1]->bank_sin = 0.0f;
    segs[1]->bank_cos = 1.0f;
    if (pass) {
        RR_worldReset(0);
    }
}

// Builds g_path_segs from the track nodes, while a race loads: two segments for each curve, the curve itself and the
// join to the next.
// Counts the curves up to g_race.end plus two more, allocates room for one more pair than that, copies start, control
// and end point of each curve, then smooths the joins, cuts the corners and smooths again. In a circuit
// s_path_start_seg becomes the segment where the path starts over.
void RR_pathBuild(void) {
    s32 node = 0;
    s32 curve_count = 0;
    s32 end;
    s32 j;
    PathSeg *segment;

    s_path_start_seg = -1;
    end = g_race.end;
    if (end != 0) {
        do {
            node = RR_pathNodeNext(node);
            curve_count++;
        } while (node != end);
    }
    curve_count += 2;
    if (g_path_segs != NULL) {
        RR_heapFree(HEAP_GENERAL, g_path_segs);
    }
    g_path_seg_count = curve_count * 2;
    g_path_segs = RR_heapAlloc(HEAP_GENERAL, (curve_count * 2 + 2) * sizeof(PathSeg));
    node = 0;
    for (j = 0; j < curve_count; j++) {
        segment = &g_path_segs[j * 2];
        RR_vec2Copy(&g_path_nodes[node].pos, &segment->a);
        RR_vec2Copy(&g_path_nodes[node + 1].pos, &segment->c);
        RR_vec2Copy(&g_path_nodes[node + 2].pos, &segment->b);
        segment->node = node;
        if (g_race.start != 0 && node == g_race.start) {
            s_path_start_seg = j * 2;
        }
        node = RR_pathNodeNext(node);
    }
    RR_pathSmoothJoins(0);
    RR_pathCutCorners();
    RR_pathSmoothJoins(1);
}

// Where the line through pos along dir crosses the race path's nodes, the middle of the road (RR_pathCross does the
// same for the riders' path).
// Tries the curve at *node first, then up to 4 further on while t is above 1; a second curve that the line doesn't
// cross at all ends the search, and so does t below -2.
// Out: *node (moved even on failure), signed distance *dist from pos to the curve, *t, the point *out, and in *dir the
// unit normal there. Returns 1 if found, else 0.
s32 RR_pathNodesCross(Vec2f *pos, s32 *node, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
    Vec2f line_end;
    s32 pass = 0;
    s32 found;
    s32 tries;

    line_end.x = pos->x + dir->x;
    line_end.y = pos->y + dir->y;
    do {
        found = 0;
        tries = 0;
        do {
            if (!RR_bezier2CrossLineOnCurve(NODE_CURVE(g_path_nodes, *node), t, pos, &line_end, out, dist)) {
                tries++;
                *node = RR_pathNodeNext(*node);
                if (tries >= 2) {
                    return 0;
                }
            } else if (*t < -2.0f) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                *node = RR_pathNodeNext(*node);
                if (tries >= 5) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(NODE_CURVE(g_path_nodes, *node), dir, RR_clampF(*t, 0.0f, 1.0f));
        if (pass) {
            line_end.x = pos->x + dir->x;
            line_end.y = pos->y + dir->y;
        }
        pass++;
    } while (pass <= 0);
    return 1;
}

// The same as RR_pathNodesCross, but t below 0, before the first curve, fails, and it searches three times: from the
// second repeat on along the normal it found, so that the line ends up square to the road.
s32 RR_pathNodesCrossAhead(Vec2f *pos, s32 *node, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
    Vec2f line_end;
    s32 pass = 0;
    s32 found;
    s32 tries;

    line_end.x = pos->x + dir->x;
    line_end.y = pos->y + dir->y;
    do {
        found = 0;
        tries = 0;
        do {
            if (!RR_bezier2CrossLineOnCurve(NODE_CURVE(g_path_nodes, *node), t, pos, &line_end, out, dist)) {
                tries++;
                *node = RR_pathNodeNext(*node);
                if (tries >= 2) {
                    return 0;
                }
            } else if (*t < 0.0f) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                *node = RR_pathNodeNext(*node);
                if (tries >= 5) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(NODE_CURVE(g_path_nodes, *node), dir, RR_clampF(*t, 0.0f, 1.0f));
        if (pass) {
            line_end.x = pos->x + dir->x;
            line_end.y = pos->y + dir->y;
        }
        pass++;
    } while (pass < 3);
    return 1;
}

// The same as RR_pathNodesCrossAhead, but it also goes backwards, for vehicles that come the other way: to the
// previous node for t below 0 (4 times at most) or when a curve isn't crossed, to the next for t from 1 to 2 (once).
// Returns 0 too when it gets to the start of the path.
s32 RR_pathNodesCrossBothWays(Vec2f *pos, s32 *node, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
    Vec2f line_end;
    s32 pass = 0;
    s32 found;
    s32 tries;
    s32 next;

    line_end.x = pos->x + dir->x;
    line_end.y = pos->y + dir->y;
    do {
        found = 0;
        tries = 0;
        do {
            if (!RR_bezier2CrossLineOnCurve(NODE_CURVE(g_path_nodes, *node), t, pos, &line_end, out, dist)) {
                tries++;
                next = RR_pathNodePrev(*node);
                *node = next;
                if (tries >= 2 || next == 0) {
                    return 0;
                }
            } else if (2.0f < *t) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                next = RR_pathNodeNext(*node);
                *node = next;
                if (tries >= 2 || next == 0) {
                    return 0;
                }
            } else if (*t < 0.0f) {
                tries++;
                next = RR_pathNodePrev(*node);
                *node = next;
                if (tries >= 5 || next == 0) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(NODE_CURVE(g_path_nodes, *node), dir, RR_clampF(*t, 0.0f, 1.0f));
        if (pass) {
            line_end.x = pos->x + dir->x;
            line_end.y = pos->y + dir->y;
        }
        pass++;
    } while (pass < 3);
    return 1;
}

// The same as RR_pathNodesCrossAhead, up to 12 curves on, and t may be as low as -2 (then it is still the first
// curve). For obstacles and things to pick up, which lie further apart.
s32 RR_pathNodesCrossFar(Vec2f *pos, s32 *node, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir) {
    Vec2f line_end;
    s32 pass = 0;
    s32 found;
    s32 tries;

    line_end.x = pos->x + dir->x;
    line_end.y = pos->y + dir->y;
    do {
        found = 0;
        tries = 0;
        do {
            if (!RR_bezier2CrossLineOnCurve(NODE_CURVE(g_path_nodes, *node), t, pos, &line_end, out, dist)) {
                tries++;
                *node = RR_pathNodeNext(*node);
                if (tries >= 2) {
                    return 0;
                }
            } else if (*t < -2.0f) {
                return 0;
            } else if (1.0f < *t) {
                tries++;
                *node = RR_pathNodeNext(*node);
                if (tries >= 13) {
                    return 0;
                }
            } else {
                found++;
            }
        } while (!found);
        RR_bezier2Normal(NODE_CURVE(g_path_nodes, *node), dir, RR_clampF(*t, 0.0f, 1.0f));
        if (pass) {
            line_end.x = pos->x + dir->x;
            line_end.y = pos->y + dir->y;
        }
        pass++;
    } while (pass < 3);
    return 1;
}

// Notes that a racer lost the path: the race time in off_since and how far it had ridden in off_ridden. Nothing if it
// was off it already.
void RR_racerLeavePath(Racer *racer) {
    PathPos *path = racer->path;

    if (path->off_since < 0.0f) {
        path->off_since = g_race.time;
        racer->path->off_ridden = racer->bike->odometer;
    }
}

// Distance from pos to the straight line from a to b; out gets the closest point on it, *side which side pos is on: 1
// right of the way from a to b, -1 left.
// Projects pos on the line and stops at the two ends. The lengths are approximate (RR_approxHypot). See ORIGINAL BUG
// below; when a and b are the same point, out isn't set either.
f32 RR_vec2SegmentNearest(Vec2f *a, Vec2f *b, Vec2f *pos, Vec2f *out, f32 *side) {
    f32 dot;
    f32 len;
    f32 t;
    f32 dist;

    dot = (a->y - pos->y) * (a->y - b->y) - (a->x - pos->x) * (b->x - a->x);
    // ORIGINAL BUG: here and in the two other early returns *side isn't set and keeps the caller's last value.
    // RR_pathCutCorners can then nudge a segment to the wrong side, where its middle lies beyond an end of the chord.
    if (dot < 0.0f) {
        RR_vec2Copy(a, out);
        return RR_approxHypot(a->x - pos->x, a->y - pos->y);
    }
    len = RR_approxHypot(a->x - b->x, a->y - b->y);
    if (len == 0.0f) {
        return RR_approxHypot(b->x - pos->x, b->y - pos->y);
    }
    t = dot / (len * len);
    if (1.0f < t) {
        RR_vec2Copy(b, out);
        return RR_approxHypot(b->x - pos->x, b->y - pos->y);
    }
    out->x = a->x + t * (b->x - a->x);
    out->y = a->y + t * (b->y - a->y);
    dist = ((a->y - pos->y) * (b->x - a->x) - (a->x - pos->x) * (b->y - a->y)) / len;
    if (0.0f < dist) {
        *side = 1.0f;
        return dist;
    }
    *side = -1.0f;
    return -dist;
}
