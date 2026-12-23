// The track's road network (0x8005A360 - 0x8005ABF4): loaded from the ROM while a race's path is
// built from it. A road is a run of nodes (D_800D6844) between two ends (D_800D6840, two per road);
// the node past each end is a junction with the roads that can follow.
#include "common.h"
#include "bike.h"
#include "body.h"
#include "race.h"
#include "racer.h"
#include "path.h"

extern TrackRoads *D_800B12E0;
extern u8 D_B00AA4C0;       // cartridge address of the road network (scalar u8: see -G1 in tools/egcs_cc.sh)

void func_8000CD34(void *dst, s32 heap, s32 size, u32 rom);
void RR_heapFree(s32 heap, void *p);
f32 RR_bezier2DistanceRough(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *p);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
s32 RR_bezier2CrossLine(Vec2f *a, Vec2f *b, Vec2f *c, f32 *t, Vec2f *p0, Vec2f *p1, Vec2f *out, f32 *s);
f32 RR_vec2Dot(Vec2f *a, Vec2f *b);
void RR_vec2Add(Vec2f *a, Vec2f *b, Vec2f *out);

// Loads the road network.
void RR_trackRoadsLoad(void) {
    TrackRoads *r;
    s32 *count;             // stepped past each count: only matches that way

    if (D_800B12E0 == NULL) {
        func_8000CD34(&D_800B12E0, 3, 0x10400, (u32)&D_B00AA4C0);
    }
    r = D_800B12E0;
    count = &r->end_count;
    D_800A4F00 = *count++;
    D_800D6840 = r->ends;
    count = &r->node_count;
    D_800A4F04 = *count++;
    D_800D6844 = r->nodes;
}

// Frees the road network.
void RR_trackRoadsFree(void) {
    if (D_800B12E0 != NULL) {
        RR_heapFree(3, D_800B12E0);
        D_800B12E0 = NULL;
    }
    D_800A4F00 = 0;
    D_800D6840 = NULL;
    D_800A4F04 = 0;
    D_800D6844 = NULL;
}

// The road a node is on (its first end), or -1.
s32 RR_roadOfNode(s32 node) {
    s32 i;

    for (i = 0; i < D_800A4F00; i += 2) {
        if (node >= D_800D6840[i] - 1 && node <= D_800D6840[i + 1] + 1) {
            return i;
        }
    }
    return -1;
}

// The road node nearest to p (x, y and heading). dir: 1 if p heads along the road, -1 if against
// it (then the node is the far end of the curve).
s32 RR_roadNodeNearest(Vec3f *p, s32 *dir) {
    Vec2f head;
    Vec2f tan;
    s32 found = 0;
    s32 node = 1;
    s32 i;
    f32 best = 0.0f;
    f32 d;

    head.x = __cosf(p->z);
    head.y = __sinf(p->z);
    for (i = 1; i < D_800A4F04; i++) {
        if (D_800D6844[i].type == 1 || D_800D6844[i].type == 2) {
            d = RR_bezier2DistanceRough(&D_800D6844[i].pos, &D_800D6844[i + 2].pos, &D_800D6844[i + 1].pos,
                                        (Vec2f *)p);
            if (d < best || !found) {
                best = d;
                found = 1;
                RR_bezier2Tangent(&D_800D6844[i].pos, &D_800D6844[i + 2].pos, &D_800D6844[i + 1].pos, &tan, 0.5f);
                if (RR_vec2Dot(&tan, &head) < 0.0f) {
                    *dir = -1;
                    node = i + 2;
                } else {
                    *dir = 1;
                    node = i;
                }
            }
        }
    }
    return node;
}

// t (0 - 1) where the line through p, square to its heading, crosses the road curve from node on
// in direction dir.
f32 RR_roadNodeT(Vec3f *p, s32 node, s32 dir) {
    Vec2f q;
    Vec2f out;
    f32 t;
    f32 dist;

    q.x = __sinf(p->z);
    q.y = -__cosf(p->z);
    RR_vec2Add(&q, (Vec2f *)p, &q);
    if (!RR_bezier2CrossLine(&D_800D6844[node].pos, &D_800D6844[node + dir * 2].pos, &D_800D6844[node + dir].pos,
                             &t, (Vec2f *)p, &q, &out, &dist)) {
        return 1.0f;
    }
    if (t > 1.0f) {
        return 1.0f;
    }
    if (t < 0.0f) {
        return 0.0f;
    }
    return t;
}

// The same for the race path's nodes.
f32 RR_pathNodeT(Vec3f *p, s32 node) {
    Vec2f q;
    Vec2f out;
    f32 t;
    f32 dist;

    q.x = __sinf(p->z);
    q.y = -__cosf(p->z);
    RR_vec2Add(&q, (Vec2f *)p, &q);
    if (!RR_bezier2CrossLine(&D_800A6544[node].pos, &D_800A6544[node + 2].pos, &D_800A6544[node + 1].pos, &t,
                             (Vec2f *)p, &q, &out, &dist)) {
        return 1.0f;
    }
    if (t > 1.0f) {
        return 1.0f;
    }
    if (t < 0.0f) {
        return 0.0f;
    }
    return t;
}

// 1 if v points along the road at a node, -1 if against it.
s32 RR_roadDirAt(s32 node, Vec3f *v) {
    Vec3f d;

    PathNode *n = &D_800D6844[node];

    if (D_800D6844[node].type == 1) {
        d.x = D_800D6844[node + 1].pos.x - D_800D6844[node - 1].pos.x;
        d.y = D_800D6844[node + 1].pos.y - D_800D6844[node - 1].pos.y;
        d.z = 0.0f;
    } else if (D_800D6844[node].type == 2) {
        return 1;
    } else if (D_800D6844[node].type == 3) {
        return -1;
    }
    if (RR_vec3Dot(&d, v) < 0.0f) {
        return -1;
    }
    return 1;
}

// The road to take at a junction: the first one the route still has to pass (from step n on), or
// just the first.
s32 RR_junctionNext(Route *r, s32 n, Junction *j) {
    s32 i;

    for (; n < 24; n++) {
        if (r->road[n] == 0xFF) {
            break;
        }
        for (i = 0; i < 4; i++) {
            if (r->road[n] == j->road[i]) {
                return r->road[n];
            }
        }
    }
    return j->road[0];
}

// The road to take at a junction when the route is ridden backwards, coming from road end `end`:
// the other end of the road before it, or the road the route starts on.
s32 RR_junctionNextReverse(Route *r, s32 end, Junction *j) {
    s32 dir;
    s32 i;
    s32 road;

    for (i = 1; i < 24; i++) {
        if (r->road[i] == 0xFF) {
            break;
        }
        if (r->road[i] == end) {
            road = r->road[i - 1];
            if (road & 1) {
                return road - 1;
            }
            return road + 1;
        }
    }
    road = RR_roadOfNode(RR_roadNodeNearest(&r->unk34, &dir));
    if (dir > 0) {
        road++;
    }
    for (i = 0; i < 4; i++) {
        if (j->road[i] == road) {
            return road;
        }
    }
    return j->road[0];
}

// Finds the path node nearest to a racer's bike again, from its last node on, and puts it in
// RacerEC.unk0. -1 if there is none within 80 or the bike faces the other way.
s32 RR_racerFindNode(Racer *r) {
    Vec3f pos;
    Vec2f dir;
    Vec2f off;
    RacerEC *ec = r->unkEC;
    s32 start = r->info->unk0;
    s32 near = -1;
    s32 found = 0;
    s32 i;
    s32 end;
    f32 best = 80.0f;
    f32 d;

    RR_vec3Copy(&r->bike->body.pos, &pos);
    i = start;
    if (i < 2) {
        i = 2;
    }
    if (D_800D7620.unk5A) {
        end = D_800D7620.end;
        if (i + 4 < end) {
            end = i + 4;
        }
    } else {
        end = D_800D7620.end;
    }
    for (; i <= end; i += 2) {
        d = RR_bezier2DistanceRough(&D_800A6544[i].pos, &D_800A6544[i + 2].pos, &D_800A6544[i + 1].pos,
                                    (Vec2f *)&pos);
        if (d < best) {
            best = d;
            near = i;
            found = 1;
        }
    }
    if (found) {
        dir.x = D_800A6544[near + 1].pos.x - D_800A6544[near - 1].pos.x;
        dir.y = D_800A6544[near + 1].pos.y - D_800A6544[near - 1].pos.y;
        off.x = pos.x - D_800A6544[near].pos.x;
        off.y = pos.y - D_800A6544[near].pos.y;
        if (RR_vec2Dot(&dir, &off) < 0.0f) {
            near -= 2;
        }
        if (near < start) {
            near = start;
        }
        if (dir.x * r->bike->body.axis_x.x + dir.y * r->bike->body.axis_x.y < -0.15f) {
            return -1;
        }
        ec->unk0 = near;
        return near;
    }
    return -1;
}
