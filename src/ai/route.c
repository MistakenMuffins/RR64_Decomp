// The race's way through the road network (0x80066040 - 0x8006A5F4): builds the path
// (g_path_nodes) from the route, measures distances along the network and along the path, puts
// up the objects at the junctions, and keeps track of where each racer is on the way.
#include "common.h"
#include "bike.h"
#include "body.h"
#include "obj.h"
#include "race.h"
#include "racer.h"
#include "path.h"
#include "link.h"
#include "road.h"
#include "load.h"
#include "menu.h"
#include "scenery.h"
#include "state.h"
#include "world.h"

extern s32 g_speed_class;
extern f32 g_class_top_speed[];
extern f32 s_put_back_speed_step;
extern s32 g_game_mode;
extern s32 s_turn_count;      // turns noted
extern f32 s_turn_dist[];    // per junction: distance along the route
extern f32 s_turn_angle[];    // how far the route turns there
extern s32 s_turn_kind[];    // and which kind of turn that is
extern u16 g_can_put_back;      // a racer may be put back on the road (one a frame)
extern f32 s_put_back_finish_gap;      // stay this far short of the finish
extern f32 s_put_back_racer_gap;      // and this far behind the racer ahead
extern u16 g_cells_load_skip[];
extern u16 g_cells_load_ran[];
extern s32 g_camera_mode[];    // camera mode per view (index in s_camera_modes)
extern s32 g_attract_camera;
extern s32 g_attract_camera_modes[];
extern Vec4f g_camera_eye_rots[];
extern Vec4f g_camera_look_rots[];
extern f32 g_camera_raise[4];   // per view: raised to clear the ground
extern f32 g_camera_back_scales[4];   // per view: pulled in to clear the ground (1: not)
extern Racer g_racers[];
extern s32 s_obstacle_count;
extern s32 s_obstacles_wanted;
extern s32 g_pickup_max;      // most pickups on the road at once (g_pickup_count)
extern f32 s_way_angle[];    // per view: which way the course goes from the rider's heading

f32 RR_bezier2LengthRough(Vec2f *a, Vec2f *b, Vec2f *c);
s32 RR_roadOfNode(s32 node);
s32 RR_junctionNext(Route *r, s32 n, Junction *j);
s32 RR_junctionNextReverse(Route *r, s32 end, Junction *j);
s32 RR_roadNodeNearest(Vec3f *p, s32 *dir);
f32 RR_roadNodeT(Vec3f *p, s32 node, s32 dir);
f32 RR_pathNodeT(Vec3f *p, s32 node);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Tangent(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
void RR_bezier2Normal(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 RR_angleWrap(f32 a);
f32 RR_angleDiff(f32 a, f32 b);
f32 RR_atan2Fast(f32 y, f32 x);
void RR_swapF(f32 *a, f32 *b);
f32 RR_maxF(f32 a, f32 b);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_vec3SetXy(Vec2f *src, Vec2f *dst);
void RR_vec2Add(Vec2f *a, Vec2f *b, Vec2f *out);
void RR_vec2Sub(Vec2f *a, Vec2f *b, Vec2f *out);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
void RR_objInit(Obj *o);
Link *RR_linkAlloc(void);
void RR_instAddSign(Link *o, s32 arg1);
void *RR_heapAlloc(s32 heap, u32 size);
void RR_heapFree(s32 heap, void *p);
f32 RR_racerPutBackDist(Racer *p);
f32 RR_racerPutBackSpeed(Racer *p);
s32 RR_roadNodeNext(s32 road, s32 node, s32 dir, s32 *step, s32 *road_out, s32 *dir_out);
s32 RR_pathNodeNext(s32 node);
s32 RR_pathNodePrev(s32 node);
f32 RR_racerInfoMove(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
f32 RR_racerInfoAdvance(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
f32 RR_pathDistance(PathNode *nodes, s32 node, f32 t);
void RR_sideRoadMarkersAdd(s32 node, s32 dir, f32 heading);
void RR_finishMarkersAdd(s32 node, s32 dir, f32 t);
void RR_startMarkersAdd(s32 node, s32 dir, f32 t);
s32 RR_turnKind(f32 a);
void RR_turnAdd(f32 dist, f32 from, f32 to, s32 n, f32 *side);
void RR_routeFindTurns(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t);
s32 RR_randI(s32 n);
s32 RR_pathNodesCrossFar(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void RR_obstaclePoolInit(void);
Obstacle *RR_obstacleAlloc(void);
void RR_obstacleFree(Obstacle *p);
void RR_instAddPickup(Link *o, SpawnPoint *p);
void RR_trackRoadsLoad(void);
void RR_trackRoadsFree(void);
f32 RR_minF(f32 a, f32 b);
f32 RR_bezier2ExtremeT(Vec2f *a, Vec2f *b, Vec2f *c);
f32 RR_bezier2Radius(Vec2f *a, Vec2f *b, Vec2f *c, f32 t);
void RR_riderReset(Rider *r);
void RR_bikeRiderGetOn(Bike *k, Rider *r);
void RR_bikeReset(Bike *k);
void RR_bikePlace(Bike *k, Vec2f *pos, f32 yaw, f32 speed);
s32 RR_pathSegOfNode(Racer *r, s32 seg);
s32 RR_pathCross(Racer *unused, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
void RR_racerPathReset(Racer *r);
void RR_cpuReset(Racer *r);
f32 RR_clampF(f32 x, f32 min, f32 max);
f32 RR_roadPosMove(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t);
void RR_racerInfoPlaceAt(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t);
void RR_racerInfoReset(RacerInfo *info);
f32 RR_racerInfoDist(RacerInfo *info);
s32 RR_racerPutBack(Racer *p, f32 dist, f32 range, u16 keep);

// Builds the path of the race from its route: counts the nodes, copies them in riding order
// and measures the race (one way, or a circuit with laps).
void RR_pathNodesBuild(void) {
    Vec2f d;
    Vec3f v;
    s32 dir_first;
    s32 dir_last;
    s32 step;
    s32 road;
    s32 dir;
    s32 last;
    s32 first;
    s32 road_first;
    s32 node;
    s32 n;
    s32 i;
    PathNode *dst;

    g_race.start = 0;
    g_race.start_t = 0;
    g_race.laps = 0;
    if (g_race.reverse) {
        RR_vec2Copy((Vec2f *)&g_race.route->finish, (Vec2f *)&v);
        v.z = RR_angleWrap(g_race.route->finish.z + PI);
        first = RR_roadNodeNearest(&v, &dir_first);
        road_first = RR_roadOfNode(first);
        RR_vec2Copy((Vec2f *)&g_race.route->start, (Vec2f *)&v);
        v.z = RR_angleWrap(g_race.route->start.z + PI);
        last = RR_roadNodeNearest(&v, &dir_last);
    } else {
        first = RR_roadNodeNearest(&g_race.route->start, &dir_first);
        road_first = RR_roadOfNode(first);
        last = RR_roadNodeNearest(&g_race.route->finish, &dir_last);
    }
    node = first;
    road = road_first;
    step = 0;
    dir = dir_first;
    for (n = 0;; n++) {
        node = RR_roadNodeNext(road, node, dir, &step, &road, &dir);
        if (n > 0) {
            if (node == first) {
                n++;
                g_race.start = n * 2;
                g_race.end = n * 2;
                break;
            }
            if (node == last) {
                n++;
                g_race.end = n * 2;
                break;
            }
        }
    }
    n++;
    if (g_path_nodes != NULL) {
        RR_heapFree(HEAP_GENERAL, g_path_nodes);
    }
    g_path_node_count = n * 2 + 3;
    g_path_nodes = RR_heapAlloc(HEAP_GENERAL, (n * 2 + 4) * sizeof(PathNode));
    node = first;
    road = road_first;
    step = 0;
    dir = dir_first;
    for (i = 0; i < n * 2; i += 2) {
        dst = &g_path_nodes[i];
        dst->type = g_road_nodes[node].type;
        if (dir > 0) {
            dst->lanes = g_road_nodes[node].lanes;
            dst->left_width = g_road_nodes[node].left_width;
            dst->right_width = g_road_nodes[node].right_width;
            dst->left_shoulder = g_road_nodes[node].left_shoulder;
            dst->right_shoulder = g_road_nodes[node].right_shoulder;
            dst->flags = g_road_nodes[node].flags;
        } else {
            dst->lanes = g_road_nodes[node].lanes & PATH_LANES_EXTRA;
            dst->lanes |= (g_road_nodes[node].lanes & PATH_LANES_MASK) << PATH_LANES_LEFT_SHIFT;
            dst->lanes |= (g_road_nodes[node].lanes >> PATH_LANES_LEFT_SHIFT) & PATH_LANES_MASK;
            dst->left_width = g_road_nodes[node].right_width;
            dst->right_width = g_road_nodes[node].left_width;
            dst->left_shoulder = g_road_nodes[node].right_shoulder;
            dst->right_shoulder = g_road_nodes[node].left_shoulder;
            dst->flags = g_road_nodes[node].flags & 0xFF87;
            if (g_road_nodes[node].flags & PATH_NODE_FLAG_BLOCKED_LEFT) {
                dst->flags |= PATH_NODE_FLAG_BLOCKED_RIGHT;
            }
            if (g_road_nodes[node].flags & PATH_NODE_FLAG_BLOCKED_RIGHT) {
                dst->flags |= PATH_NODE_FLAG_BLOCKED_LEFT;
            }
            if (g_road_nodes[node].flags & 0x20) {
                dst->flags |= 0x40;
            }
            if (g_road_nodes[node].flags & 0x40) {
                dst->flags |= 0x20;
            }
        }
        RR_vec2Copy(&g_road_nodes[node].pos, &dst->pos);
        dst = &g_path_nodes[i + 1];
        dst->type = PATH_NODE_CONTROL;
        if (dir > 0) {
            dst->lanes = g_road_nodes[node + dir].lanes;
            dst->left_width = g_road_nodes[node + dir].left_width;
            dst->right_width = g_road_nodes[node + dir].right_width;
            dst->left_shoulder = g_road_nodes[node + dir].left_shoulder;
            dst->right_shoulder = g_road_nodes[node + dir].right_shoulder;
            dst->flags = g_road_nodes[node + dir].flags;
        } else {
            dst->lanes = g_road_nodes[node + dir].lanes & PATH_LANES_EXTRA;
            dst->lanes |= (g_road_nodes[node + dir].lanes & PATH_LANES_MASK) << PATH_LANES_LEFT_SHIFT;
            dst->lanes |= (g_road_nodes[node + dir].lanes >> PATH_LANES_LEFT_SHIFT) & PATH_LANES_MASK;
            dst->left_width = g_road_nodes[node + dir].right_width;
            dst->right_width = g_road_nodes[node + dir].left_width;
            dst->left_shoulder = g_road_nodes[node + dir].right_shoulder;
            dst->right_shoulder = g_road_nodes[node + dir].left_shoulder;
            dst->flags = g_road_nodes[node + dir].flags & 0xFF87;
            if (g_road_nodes[node + dir].flags & PATH_NODE_FLAG_BLOCKED_LEFT) {
                dst->flags |= PATH_NODE_FLAG_BLOCKED_RIGHT;
            }
            if (g_road_nodes[node + dir].flags & PATH_NODE_FLAG_BLOCKED_RIGHT) {
                dst->flags |= PATH_NODE_FLAG_BLOCKED_LEFT;
            }
            if (g_road_nodes[node + dir].flags & 0x20) {
                dst->flags |= 0x40;
            }
            if (g_road_nodes[node + dir].flags & 0x40) {
                dst->flags |= 0x20;
            }
        }
        RR_vec2Copy(&g_road_nodes[node + dir].pos, &dst->pos);
        node = RR_roadNodeNext(road, node, dir, &step, &road, &dir);
    }
    dst = &g_path_nodes[n * 2];
    dst->type = PATH_NODE_POINT;
    dst->left_width = g_path_nodes[n * 2 - 1].left_width;
    dst->right_width = g_path_nodes[n * 2 - 1].right_width;
    dst->left_width = g_path_nodes[n * 2 - 1].left_shoulder;
    dst->right_width = g_path_nodes[n * 2 - 1].right_shoulder;
    dst->flags = g_path_nodes[n * 2 - 1].flags;
    dst->lanes = g_path_nodes[n * 2 - 1].lanes;
    RR_vec2Copy(&g_road_nodes[node].pos, &dst->pos);
    RR_vec2Sub(&g_path_nodes[n * 2].pos, &g_path_nodes[n * 2 - 1].pos, &d);
    dst = &g_path_nodes[n * 2 + 1];
    dst->type = PATH_NODE_CONTROL;
    dst->left_width = g_path_nodes[n * 2 - 1].left_width;
    dst->right_width = g_path_nodes[n * 2 - 1].right_width;
    dst->left_width = g_path_nodes[n * 2 - 1].left_shoulder;
    dst->right_width = g_path_nodes[n * 2 - 1].right_shoulder;
    dst->flags = g_path_nodes[n * 2 - 1].flags;
    dst->lanes = g_path_nodes[n * 2 - 1].lanes;
    RR_vec2Add(&g_path_nodes[n * 2].pos, &d, &g_path_nodes[n * 2 + 1].pos);
    dst = &g_path_nodes[n * 2 + 2];
    dst->type = PATH_NODE_ROAD_END;
    dst->left_width = g_path_nodes[n * 2 - 1].left_width;
    dst->right_width = g_path_nodes[n * 2 - 1].right_width;
    dst->left_width = g_path_nodes[n * 2 - 1].left_shoulder;
    dst->right_width = g_path_nodes[n * 2 - 1].right_shoulder;
    dst->flags = g_path_nodes[n * 2 - 1].flags;
    dst->lanes = g_path_nodes[n * 2 - 1].lanes;
    RR_vec2Add(&g_path_nodes[n * 2 + 1].pos, &d, &g_path_nodes[n * 2 + 2].pos);
    if (g_race.start != 0) {
        if (g_race.reverse) {
            RR_vec2Copy((Vec2f *)&g_race.route->finish, (Vec2f *)&v);
            v.z = RR_angleWrap(g_race.route->finish.z + PI);
            g_race.start_t = RR_pathNodeT(&v, g_race.start);
            RR_vec2Copy((Vec2f *)&g_race.route->start, (Vec2f *)&v);
            v.z = RR_angleWrap(g_race.route->start.z + PI);
            if (last == first) {
                g_race.finish_t = RR_pathNodeT(&v, g_race.start);
            } else {
                g_race.finish_t = g_race.start_t;
            }
        } else {
            g_race.start_t = RR_pathNodeT(&g_race.route->start, g_race.start);
            if (last == first) {
                g_race.finish_t = RR_pathNodeT(&g_race.route->finish, g_race.start);
            } else {
                g_race.finish_t = g_race.start_t;
            }
        }
        g_race.path_length = RR_pathDistance(g_path_nodes, g_race.end, g_race.finish_t);
        g_race.lap_length = RR_pathDistance(g_path_nodes, g_race.start, g_race.start_t);
        g_race.lap_length -= g_race.start_t * RR_bezier2LengthRough(&g_path_nodes[0].pos, &g_path_nodes[2].pos, &g_path_nodes[1].pos);
        if (g_game_mode == GAME_MODE_7_LAPS) {
            g_race.laps = 6;
        } else if (g_game_mode == GAME_MODE_3_LAPS) {
            g_race.laps = 2;
        } else {
            g_race.laps = 0;
        }
        g_race.finish_dist = g_race.path_length + g_race.laps * g_race.lap_length;
    } else {
        if (g_race.reverse) {
            RR_vec2Copy((Vec2f *)&g_race.route->start, (Vec2f *)&v);
            v.z = RR_angleWrap(g_race.route->start.z + PI);
            g_race.finish_t = RR_pathNodeT(&v, g_race.end);
            g_race.path_length = RR_pathDistance(g_path_nodes, g_race.end, g_race.finish_t);
        } else {
            g_race.finish_t = RR_pathNodeT(&g_race.route->finish, g_race.end);
            g_race.path_length = RR_pathDistance(g_path_nodes, g_race.end, g_race.finish_t);
        }
        g_race.lap_length = 0.0f;
        g_race.laps = 0;
        g_race.finish_dist = g_race.path_length;
    }
}

// How far on a racer is put back: by the speed class and the bike's crash_timer, much less for the first.
f32 RR_racerPutBackDist(Racer *p) {
    if (p->info->finished) {
        return 0.0f;
    }
    if (p->info->order == 0 || ((s32)g_player_count >= 2 && p->info->order == g_race.leader)) {
        return g_class_top_speed[g_speed_class] * 0.1f * p->bike->crash_timer;
    }
    return g_class_top_speed[g_speed_class] * 0.45f * p->bike->crash_timer;
}

// Grows with the place in the race (0: first).
f32 RR_racerPutBackSpeed(Racer *p) {
    return s_put_back_speed_step * p->info->order;
}

// The network node after this one along the route, over junctions too.
s32 RR_roadNodeNext(s32 road, s32 node, s32 dir, s32 *step, s32 *road_out, s32 *dir_out) {
    s32 next = road;
    s32 n = node + dir * 2;

    if (dir > 0 && g_road_nodes[n].type == PATH_NODE_ROAD_END) {
        if (g_race.reverse) {
            next = RR_junctionNextReverse(g_race.route, next + 1, (Junction *)&g_road_nodes[n + 1]);
        } else {
            next = RR_junctionNext(g_race.route, *step, (Junction *)&g_road_nodes[n + 1]);
        }
        if (next < 0) {
            next = road;
            n = node;
        } else {
            (*step)++;
            n = g_road_ends[next];
        }
    } else if (dir < 0 && g_road_nodes[n].type == PATH_NODE_ROAD_START) {
        if (g_race.reverse) {
            next = RR_junctionNextReverse(g_race.route, road, (Junction *)&g_road_nodes[n - 1]);
        } else {
            next = RR_junctionNext(g_race.route, *step, (Junction *)&g_road_nodes[n - 1]);
        }
        if (next < 0) {
            next = road;
            n = node;
        } else {
            (*step)++;
            n = g_road_ends[next];
        }
    }
    if (g_road_nodes[n].type == PATH_NODE_ROAD_START) {
        *dir_out = 1;
    } else if (g_road_nodes[n].type == PATH_NODE_ROAD_END) {
        *dir_out = -1;
    } else {
        *dir_out = dir;
    }
    *road_out = next - (next & 1);
    return n;
}

// The path node after this one.
s32 RR_pathNodeNext(s32 node) {
    if (node == g_race.start) {
        node = 2;
    } else if (node != g_path_node_count - 3) {
        node += 2;
    }
    return node;
}

// The path node before this one.
s32 RR_pathNodePrev(s32 node) {
    s32 i = node;

    if (i == 0) {
        i = g_race.start - 2;
    } else {
        i -= 2;
    }
    return i;
}

// Moves p along the route to a place in the network; returns the distance.
f32 RR_roadPosMove(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t) {
    s32 n = 0;
    f32 dist = 0.0f;
    f32 sum = 0.0f;
    f32 len = p->node_length;
    s32 node = p->node;
    s32 road = p->road;
    s32 dir = p->dir;

    dist -= p->t * len;
    while (road != to_road || node != to_node) {
        dist += len;
        sum += len;
        if (dir < 0) {
            node -= 2;
            if (g_road_nodes[node].type == PATH_NODE_ROAD_START) {
                if (g_race.reverse) {
                    road = RR_junctionNextReverse(r, RR_roadOfNode(node), (Junction *)&g_road_nodes[node - 1]);
                } else {
                    road = RR_junctionNext(r, p->step, (Junction *)&g_road_nodes[node - 1]);
                }
                if (road < 0) {
                    road = RR_roadOfNode(node);
                    dir = -dir;
                } else {
                    node = g_road_ends[road];
                    if (!(road & 1)) {
                        dir = 1;
                    } else {
                        road--;
                        dir = -1;
                    }
                    p->step++;
                }
            }
        } else {
            node += 2;
            if (g_road_nodes[node].type == PATH_NODE_ROAD_END) {
                if (g_race.reverse) {
                    road = RR_junctionNextReverse(r, RR_roadOfNode(node) + 1, (Junction *)&g_road_nodes[node + 1]);
                } else {
                    road = RR_junctionNext(r, p->step, (Junction *)&g_road_nodes[node + 1]);
                }
                if (road < 0) {
                    road = RR_roadOfNode(node);
                    dir = -dir;
                } else {
                    node = g_road_ends[road];
                    if (!(road & 1)) {
                        dir = 1;
                    } else {
                        road--;
                        dir = -1;
                    }
                    p->step++;
                }
            }
        }
        n++;
        len = RR_bezier2LengthRough(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos, &g_road_nodes[node + dir].pos);
    }
    dist += t * len;
    if (n >= 2) {
        p->unk18 += dist;
    }
    p->road = road;
    p->node = node;
    p->dir = dir;
    p->t = t;
    p->node_length = len;
    p->node_dist += sum;
    return dist;
}

// The place on the path dist away from a racer.
void RR_racerInfoPlaceAt(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t) {
    f32 sum = 0.0f;
    s32 i = info->node;
    f32 len = info->node_length;

    if (info->finished) {
        *node = i;
        *t = info->t;
        return;
    }
    if (dist >= 0.0f) {
        sum += len;
        while (sum < dist) {
            i = RR_pathNodeNext(i);
            len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
            sum += len;
            if (i == g_path_node_count - 3) {
                break;
            }
        }
        *node = i;
        *t = 1.0f - (sum - dist) / len;
    } else {
        sum = dist;
        while (sum < 0.0f) {
            i = RR_pathNodePrev(i);
            len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
            sum += len;
            if (i == 0) {
                break;
            }
        }
        *node = i;
        *t = sum / len;
    }
}

// The place on the path dist away from a node.
void RR_pathPlaceAt(f32 dist, PathNode *nodes, s32 start, s32 *node, f32 *t) {
    s32 i = start;
    f32 len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
    f32 sum = 0.0f;

    if (dist >= 0.0f) {
        sum += len;
        while (sum < dist) {
            i = RR_pathNodeNext(i);
            len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
            sum += len;
            if (i == g_path_node_count - 3) {
                break;
            }
        }
        *node = i;
        *t = 1.0f - (sum - dist) / len;
    } else {
        sum = dist;
        while (sum < 0.0f) {
            i = RR_pathNodePrev(i);
            len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
            sum += len;
            if (i == 0) {
                break;
            }
        }
        *node = i;
        *t = sum / len;
    }
}

// Moves a racer's standing to a place on the path, either way; returns the distance.
f32 RR_racerInfoMove(PathNode *nodes, RacerInfo *info, s32 node, f32 t) {
    s32 n = 0;
    f32 dist = 0.0f;
    f32 sum = 0.0f;
    f32 len = info->node_length;
    s32 i = info->node;

    dist -= info->t * len;
    while (i < node) {
        dist += len;
        sum += len;
        i = RR_pathNodeNext(i);
        len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
        n++;
    }
    while (i > node) {
        dist -= len;
        i = RR_pathNodePrev(i);
        len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
        n++;
        sum -= len;
    }
    dist += t * len;
    if (n >= 2) {
        info->unk10 += dist;
    }
    info->node = i;
    info->t = t;
    info->node_length = len;
    info->node_dist += sum;
    return dist;
}

// The same, only forwards: on a path without laps it doesn't go back.
f32 RR_racerInfoAdvance(PathNode *nodes, RacerInfo *info, s32 node, f32 t) {
    s32 n = 0;
    f32 dist = 0.0f;
    f32 sum = 0.0f;
    f32 len = info->node_length;
    s32 i = info->node;

    dist -= info->t * len;
    if (node < i && g_race.start == 0) {
        info->t = 0.0f;
        return 0.0f;
    }
    if (node == i && t < 0.0f && g_race.start == 0) {
        info->t = 0.0f;
        return 0.0f;
    }
    while (i != node) {
        dist += len;
        sum += len;
        i = RR_pathNodeNext(i);
        len = RR_bezier2LengthRough(&nodes[i].pos, &nodes[i + 2].pos, &nodes[i + 1].pos);
        n++;
    }
    dist += t * len;
    if (n >= 2) {
        info->unk10 += dist;
    }
    info->node = i;
    info->node_length = len;
    info->t = t;
    info->node_dist += sum;
    return dist;
}

// Puts a side road marker on either side of a road, facing heading.
void RR_sideRoadMarkersAdd(s32 node, s32 dir, f32 heading) {
    Obj obj;
    Vec2f p;
    Vec2f n;
    Vec3f rot;
    Vec3f pos;
    Link *l;

    RR_objInit(&obj);
    RR_maxF(RR_bezier2LengthRough(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos, &g_road_nodes[node + dir].pos) * 0.5f,
            25.0f);
    RR_bezier2Point(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos, &g_road_nodes[node + dir].pos, &p, 0.667f);
    RR_bezier2Normal(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos, &g_road_nodes[node + dir].pos, &n, 0.667f);
    RR_vec3SetXy(&p, (Vec2f *)&pos);
    pos.x += n.x * 2.35f;
    pos.y += n.y * 2.35f;
    obj.x = pos.x * 4.0f;
    obj.y = pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, pos.x, pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    pos.z = obj.z * 0.25f;
    rot.x = rot.y = 0.0f;
    rot.z = heading;
    l = RR_linkAlloc();
    RR_instAddSign(l, SIGN_KIND_SIDE_ROAD);
    RR_vec3Copy(&pos, &l->pos);
    RR_eulerToQuat(&rot, &l->rot);
    RR_vec3SetXy(&p, (Vec2f *)&pos);
    pos.x -= n.x * 2.35f;
    pos.y -= n.y * 2.35f;
    obj.x = pos.x * 4.0f;
    obj.y = pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, pos.x, pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    pos.z = obj.z * 0.25f;
    rot.x = rot.y = 0.0f;
    rot.z = heading;
    l = RR_linkAlloc();
    RR_instAddSign(l, SIGN_KIND_SIDE_ROAD);
    RR_vec3Copy(&pos, &l->pos);
    RR_eulerToQuat(&rot, &l->rot);
}

// Puts a finish marker on either edge of the road at t.
// ROM quirk: n is only two floats, and RR_vec3Scale reads three.
void RR_finishMarkersAdd(s32 node, s32 dir, f32 t) {
    Obj obj;
    Vec2f n;
    Vec3f rot;
    Vec3f pos;
    Vec3f off;
    Link *l;

    RR_bezier2Point(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos, &g_road_nodes[node + dir].pos, &n, t);
    RR_vec3SetXy(&n, (Vec2f *)&pos);
    pos.z = 0.0f;
    RR_bezier2Normal(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos, &g_road_nodes[node + dir].pos, &n, t);
    rot.x = rot.y = 0.0f;
    rot.z = RR_angleWrap(RR_angleWrap(RR_atan2Fast(n.y, n.x)) + 1.5707964f);
    if (t > 0.5f) {
        RR_vec3Scale((Vec3f *)&n, &off, g_road_nodes[node + dir * 2].left_width * (f32)dir * 0.15f);
    } else {
        RR_vec3Scale((Vec3f *)&n, &off, g_road_nodes[node].left_width * 0.15f * (f32)dir);
    }
    l = RR_linkAlloc();
    RR_instAddSign(l, SIGN_KIND_FINISH);
    RR_vec3Add(&pos, &off, &l->pos);
    RR_objInit(&obj);
    obj.x = l->pos.x * 4.0f;
    obj.y = l->pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, l->pos.x, l->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    l->pos.z = obj.z * 0.25f;
    RR_eulerToQuat(&rot, &l->rot);
    if (t > 0.5f) {
        RR_vec3Scale((Vec3f *)&n, &off, g_road_nodes[node + dir * 2].right_width * (f32)dir * 0.15f);
    } else {
        RR_vec3Scale((Vec3f *)&n, &off, g_road_nodes[node].right_width * 0.15f * (f32)dir);
    }
    l = RR_linkAlloc();
    RR_instAddSign(l, SIGN_KIND_FINISH);
    RR_vec3Sub(&pos, &off, &l->pos);
    RR_objInit(&obj);
    obj.x = l->pos.x * 4.0f;
    obj.y = l->pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, l->pos.x, l->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    l->pos.z = obj.z * 0.25f;
    RR_eulerToQuat(&rot, &l->rot);
}

// The same with start markers.
void RR_startMarkersAdd(s32 node, s32 dir, f32 t) {
    Obj obj;
    Vec2f n;
    Vec3f rot;
    Vec3f pos;
    Vec3f off;
    Link *l;

    RR_bezier2Point(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos, &g_road_nodes[node + dir].pos, &n, t);
    RR_vec3SetXy(&n, (Vec2f *)&pos);
    pos.z = 0.0f;
    RR_bezier2Normal(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos, &g_road_nodes[node + dir].pos, &n, t);
    rot.x = rot.y = 0.0f;
    rot.z = RR_angleWrap(RR_angleWrap(RR_atan2Fast(n.y, n.x)) + 1.5707964f);
    if (t > 0.5f) {
        RR_vec3Scale((Vec3f *)&n, &off, g_road_nodes[node + dir * 2].left_width * 0.15f * (f32)dir);
    } else {
        RR_vec3Scale((Vec3f *)&n, &off, g_road_nodes[node].left_width * 0.15f * (f32)dir);
    }
    l = RR_linkAlloc();
    RR_instAddSign(l, SIGN_KIND_START);
    RR_eulerToQuat(&rot, &l->rot);
    RR_vec3Add(&pos, &off, &l->pos);
    RR_objInit(&obj);
    obj.x = l->pos.x * 4.0f;
    obj.y = l->pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, l->pos.x, l->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    l->pos.z = obj.z * 0.25f;
    if (t > 0.5f) {
        RR_vec3Scale((Vec3f *)&n, &off, g_road_nodes[node + dir * 2].right_width * 0.15f * (f32)dir);
    } else {
        RR_vec3Scale((Vec3f *)&n, &off, g_road_nodes[node].right_width * 0.15f * (f32)dir);
    }
    l = RR_linkAlloc();
    RR_instAddSign(l, SIGN_KIND_START);
    RR_vec3Sub(&pos, &off, &l->pos);
    RR_objInit(&obj);
    obj.x = l->pos.x * 4.0f;
    obj.y = l->pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, l->pos.x, l->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    l->pos.z = obj.z * 0.25f;
    RR_eulerToQuat(&rot, &l->rot);
}

// The kind of turn (TURN_KIND_...) for an angle.
s32 RR_turnKind(f32 a) {
    if (fabsf(a) < 0.2617994f) {
        return TURN_KIND_STRAIGHT;
    }
    if (a < 0.0f) {
        if (a > -0.9599311f) {
            return TURN_KIND_RIGHT;
        }
        if (a > -1.9198622f) {
            return TURN_KIND_RIGHT_SHARP;
        }
        return TURN_KIND_BACK;
    }
    if (a < 0.9599311f) {
        return TURN_KIND_LEFT;
    }
    if (a < 1.9198622f) {
        return TURN_KIND_LEFT_SHARP;
    }
    return TURN_KIND_BACK;
}

// Notes a junction of the route: where it is and which way to turn, given the headings of
// the n roads not taken.
void RR_turnAdd(f32 dist, f32 from, f32 to, s32 n, f32 *side) {
    f32 lo;
    f32 hi;

    s_turn_dist[s_turn_count] = dist;
    s_turn_angle[s_turn_count] = RR_angleDiff(to, from);
    s_turn_kind[s_turn_count] = RR_turnKind(s_turn_angle[s_turn_count]);
    if (n == 1) {
        lo = hi = RR_angleDiff(side[0], from);
        if (s_turn_angle[s_turn_count] < lo) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_BACK) {
                s_turn_kind[s_turn_count] = TURN_KIND_RIGHT_SHARP;
            }
        } else if (s_turn_angle[s_turn_count] > lo) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_BACK) {
                s_turn_kind[s_turn_count] = TURN_KIND_LEFT_SHARP;
            }
        }
        if (s_turn_angle[s_turn_count] < 0.0f && lo > 0.0f) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_STRAIGHT) {
                s_turn_kind[s_turn_count] = TURN_KIND_RIGHT;
            }
        }
        if (s_turn_angle[s_turn_count] > 0.0f && lo < 0.0f) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_STRAIGHT) {
                s_turn_kind[s_turn_count] = TURN_KIND_LEFT;
            }
        }
    } else if (n == 2) {
        lo = RR_angleDiff(side[0], from);
        hi = RR_angleDiff(side[1], from);
        if (lo > hi) {
            RR_swapF(&lo, &hi);
        }
        if (s_turn_angle[s_turn_count] < lo) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_BACK) {
                s_turn_kind[s_turn_count] = TURN_KIND_RIGHT_SHARP;
            }
        } else if (s_turn_angle[s_turn_count] > hi) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_BACK) {
                s_turn_kind[s_turn_count] = TURN_KIND_LEFT_SHARP;
            }
        } else if (s_turn_kind[s_turn_count] != TURN_KIND_STRAIGHT) {
            s_turn_kind[s_turn_count] = TURN_KIND_STRAIGHT;
        }
    }
    s_turn_count++;
}

// Goes through the road network from p to (to_road, to_node), notes the turn at every junction
// (RR_turnAdd) and places the links at the side roads (RR_sideRoadMarkersAdd).
void RR_routeFindTurns(Route *r, RoadPos *p, s32 to_road, s32 to_node, f32 t) {
    Vec2f tan;
    s32 n = 0;
    f32 side[2] = {-999.0f, -999.0f};
    Vec3f pos;
    s32 from;
    s32 skip = 0;
    f32 dist = 0.0f;
    f32 sum = 0.0f;
    s32 node = p->node;
    s32 road = p->road;
    f32 len = p->node_length;
    s32 dir = p->dir;
    f32 head;
    f32 head_end;
    Junction *j;
    s32 other;
    s32 other_dir;
    s32 id;
    s32 k;
    s32 i;

    dist -= p->t * len;
    s_turn_count = 0;
    if (g_race.reverse) {
        RR_vec2Copy((Vec2f *)&r->finish, (Vec2f *)&pos);
        pos.z = RR_angleWrap(r->finish.z + PI);
    } else {
        RR_vec2Copy((Vec2f *)&r->start, (Vec2f *)&pos);
        pos.z = r->start.z;
    }
    RR_startMarkersAdd(node, dir, RR_roadNodeT(&pos, node, dir));
    while (road != to_road || node != to_node) {
        dist += len;
        sum += len;
        if (dir < 0) {
            node -= 2;
            from = node;
            if (g_road_nodes[node].type == PATH_NODE_ROAD_START) {
                j = (Junction *)&g_road_nodes[node - 1];
                if (g_race.reverse) {
                    road = RR_junctionNextReverse(r, RR_roadOfNode(node), j);
                } else {
                    road = RR_junctionNext(r, p->step, j);
                }
                if (road < 0) {
                    road = RR_roadOfNode(node);
                    dir = -dir;
                } else {
                    node = g_road_ends[road];
                    if (!(road & 1)) {
                        dir = 1;
                    } else {
                        road--;
                        dir = -1;
                    }
                    len = RR_bezier2LengthRough(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos,
                                                &g_road_nodes[node + dir].pos);
                    p->step++;
                    if (skip) {
                        skip ^= 1;
                        continue;
                    }
                    RR_bezier2Tangent(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos,
                                      &g_road_nodes[node + dir].pos, &tan, 0.0f);
                    head = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                    RR_bezier2Tangent(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos,
                                      &g_road_nodes[node + dir].pos, &tan, 1.0f);
                    head_end = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                    k = 0;
                    for (i = 0; i < 4; i++) {
                        id = j->road[i];
                        if (id == -1) {
                            break;
                        }
                        other = g_road_ends[id];
                        if (other != node && other != from) {
                            other_dir = -1;
                            if (!(id & 1)) {
                                other_dir = 1;
                            }
                            RR_bezier2Tangent(&g_road_nodes[other].pos, &g_road_nodes[other + other_dir * 2].pos,
                                              &g_road_nodes[other + other_dir].pos, &tan, 1.0f);
                            side[k++] = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                            RR_sideRoadMarkersAdd(other, other_dir, head_end);
                        }
                    }
                    RR_turnAdd(dist, head, head_end, k, side);
                    skip ^= 1;
                }
            } else {
                len = RR_bezier2LengthRough(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos,
                                            &g_road_nodes[node + dir].pos);
            }
        } else {
            node += 2;
            from = node;
            if (g_road_nodes[node].type == PATH_NODE_ROAD_END) {
                j = (Junction *)&g_road_nodes[node + 1];
                if (g_race.reverse) {
                    road = RR_junctionNextReverse(r, RR_roadOfNode(node) + 1, j);
                } else {
                    road = RR_junctionNext(r, p->step, j);
                }
                if (road < 0) {
                    road = RR_roadOfNode(node);
                    dir = -dir;
                } else {
                    node = g_road_ends[road];
                    if (!(road & 1)) {
                        dir = 1;
                    } else {
                        road--;
                        dir = -1;
                    }
                    p->step++;
                    len = RR_bezier2LengthRough(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos,
                                                &g_road_nodes[node + dir].pos);
                    if (skip) {
                        skip ^= 1;
                        continue;
                    }
                    RR_bezier2Tangent(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos,
                                      &g_road_nodes[node + dir].pos, &tan, 0.0f);
                    head = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                    RR_bezier2Tangent(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos,
                                      &g_road_nodes[node + dir].pos, &tan, 1.0f);
                    head_end = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                    k = 0;
                    for (i = 0; i < 4; i++) {
                        id = j->road[i];
                        if (id == -1) {
                            break;
                        }
                        other = g_road_ends[id];
                        if (other != node && other != from) {
                            other_dir = -1;
                            if (!(id & 1)) {
                                other_dir = 1;
                            }
                            RR_bezier2Tangent(&g_road_nodes[other].pos, &g_road_nodes[other + other_dir * 2].pos,
                                              &g_road_nodes[other + other_dir].pos, &tan, 1.0f);
                            side[k++] = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tan.y, tan.x)) + 1.5707964f);
                            RR_sideRoadMarkersAdd(other, other_dir, head_end);
                        }
                    }
                    RR_turnAdd(dist, head, head_end, k, side);
                    skip ^= 1;
                }
            } else {
                len = RR_bezier2LengthRough(&g_road_nodes[node].pos, &g_road_nodes[node + dir * 2].pos,
                                            &g_road_nodes[node + dir].pos);
            }
        }
        n++;
    }
    dist += t * len;
    if (n >= 2) {
        p->unk18 += dist;
    }
    p->road = road;
    p->node = node;
    p->dir = dir;
    p->node_length = len;
    p->t = t;
    p->node_dist += sum;
    RR_finishMarkersAdd(node, dir, t);
}

// Goes along the whole route to note its junctions.
void RR_routeTurnsBuild(Route *r) {
    RaceState st;
    RoadPos p;
    Vec3f v;
    s32 reverse = g_race.reverse;

    st.route = r;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&st.route->start, (Vec2f *)&v);
        v.z = RR_angleWrap(st.route->start.z + PI);
        st.end = RR_roadNodeNearest(&v, &st.finish_dir);
        st.finish_t = RR_roadNodeT(&v, st.end, st.finish_dir);
    } else {
        st.end = RR_roadNodeNearest(&st.route->finish, &st.finish_dir);
        st.finish_t = RR_roadNodeT(&st.route->finish, st.end, st.finish_dir);
    }
    st.time = 0.0f;
    st.over_time = 0.0f;
    st.is_over = 0;
    st.racers_left = 0;
    st.players_left = 0;
    st.finished = 0;
    st.cops_finished = 0;
    st.path_length = 0.0f;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&st.route->finish, (Vec2f *)&v);
        v.z = RR_angleWrap(st.route->finish.z + PI);
    } else {
        RR_vec2Copy((Vec2f *)&st.route->start, (Vec2f *)&v);
        v.z = st.route->start.z;
    }
    p.node = RR_roadNodeNearest(&v, &p.dir);
    p.road = RR_roadOfNode(p.node);
    p.t = 0.0f;
    p.node_dist = 0.0f;
    p.unk18 = 0.0f;
    p.nearest = NULL;
    p.ahead_gap = 0.0f;
    p.ahead = NULL;
    p.behind_gap = 0.0f;
    p.behind = NULL;
    p.nearest_gap = 3.4028235e38f;
    p.step = 0;
    p.node_length = RR_bezier2LengthRough(&g_road_nodes[p.node].pos, &g_road_nodes[p.node + p.dir * 2].pos, &g_road_nodes[p.node + p.dir].pos);
    RR_routeFindTurns(st.route, &p, RR_roadOfNode(st.end), st.end, st.finish_t);
}

// Resets a racer's standing to the start of the path.
void RR_racerInfoReset(RacerInfo *info) {
    info->cop_finished = 0;
    info->finished = 0;
    info->wrecked = 0;
    info->busted = 0;
    info->node = 0;
    info->t = 0.0f;
    info->lap = 0;
    info->node_length = RR_bezier2LengthRough(&g_path_nodes[0].pos, &g_path_nodes[2].pos, &g_path_nodes[1].pos);
    info->node_dist = 0.0f;
    info->unk10 = 0.0f;
    info->off_track = 0;
    info->off_track_gain = 0.0f;
    info->skipped = 0.0f;
    info->off_track_ridden = -1.0f;
    info->ahead = NULL;
    info->behind = NULL;
    info->nearest = NULL;
    info->ahead_gap = 3.4028235e38f;
    info->behind_gap = 3.4028235e38f;
    info->nearest_gap = 3.4028235e38f;
    info->pose_time = 0.0f;
}

// How far a racer has got in the race, laps included; steps the lap up past the finish.
// ROM quirk: the reset goes to a local that isn't used.
f32 RR_racerInfoDist(RacerInfo *info) {
    RacerInfo tmp;
    f32 d = info->node_dist + RR_clampF(info->t, 0.0f, 1.0f) * info->node_length;

    if (info->busted || info->wrecked) {
        return 0.0f;
    }
    if (d > g_race.path_length) {
        RR_racerInfoReset(&tmp);
        info->node_dist -= g_race.lap_length;
        info->lap++;
        if (g_race_setup.mode == GAME_MODE_DEATHMATCH) {
            info->lap = 0;
            info->score++;
        } else if (g_race.has_finish == 0) {
            info->lap = 0;
        }
        d = info->node_dist + RR_clampF(info->t, 0.0f, 1.0f) * info->node_length;
    }
    return d + info->lap * g_race.lap_length;
}

// Puts a racer back on the road, dist (+ range) further along the route. Not past the
// finish or a racer ahead (unless keep), nor, except when it has waited too long, close
// to traffic, the racer behind, or on nodes that forbid it. One racer a frame; returns
// whether it was done.
s32 RR_racerPutBack(Racer *p, f32 dist, f32 range, u16 keep) {
    Vec3f to;
    Vec3f from;
    Vec2f out;
    Vec2f pos;
    Vec2f tan;
    s32 node;
    f32 t;
    PathPos *path = p->path;
    Bike *k = p->bike;
    Rider *rider = p->rider;
    RacerStatus *status = p->status;
    RacerInfo *info = p->info;
    f32 speed = 200.0f;
    f32 top = RR_racerPutBackSpeed(p);
    s32 safe = 1;
    s32 late = 0;
    s32 force = 0;
    f32 base;
    f32 least;
    f32 d;
    f32 yaw;
    Racer *o;
    Traffic *car;
    PathNode *from_node;
    PathNode *to_node;
    PathNode *mid_node;
    f32 x;
    s32 i;

    if (info->busted || info->wrecked) {
        return 0;
    }
    if (!g_can_put_back) {
        return 0;
    }
    base = g_race_order[info->order].dist - RR_clampF(info->t, 0.0f, 1.0f) * info->node_length;
    if (k->crash_timer > 6.0f) {
        late = 1;
        if (k->crash_timer > 6.5f) {
            force = 1;
        }
    }
    least = RR_clampF(info->t, 0.0f, 1.0f) * info->node_length + range;
    dist += least;
    if (base + dist > g_race.finish_dist - s_put_back_finish_gap) {
        dist = g_race.finish_dist - s_put_back_finish_gap - base;
        if (dist < least) {
            dist = least;
        }
        safe = 0;
    }
    d = dist;
    if ((s32)g_player_count >= 2) {
        for (i = info->order - 1; i >= 0; i--) {
            o = g_race_order[i].racer;
            if (!o->is_cpu || p->is_cpu) {
                if (g_race_order[i].dist - s_put_back_racer_gap < base + dist && !o->bike->tumbling) {
                    if (fabsf(o->status->offset) < 8.0f) {
                        speed = o->bike->body.speed;
                    }
                    d = g_race_order[i].dist - s_put_back_racer_gap - base;
                    break;
                }
            }
        }
    } else {
        for (i = info->order - 1; i >= 0; i--) {
            o = g_race_order[i].racer;
            if (!o->is_cpu || !late) {
                if (g_race_order[i].dist - s_put_back_racer_gap < base + dist && !o->bike->tumbling) {
                    speed = o->bike->body.speed;
                    d = g_race_order[i].dist - s_put_back_racer_gap - base;
                    break;
                }
            }
        }
    }
    if (!keep) {
        dist = d;
    }
    if (dist < least) {
        dist = least;
    }
    if (!g_race.has_finish) {
        dist = least;
    }
    if (safe && !force) {
        if (info->order > (s32)g_racer_count - 1) {
            if (base + dist < g_race_order[info->order + 1].dist +
                                  g_race_order[info->order + 1].racer->bike->body.speed * 0.75f + 4.0f) {
                return 0;
            }
        }
        for (i = g_traffic_count - 1; i >= 0; i--) {
            car = g_traffic_order[i];
            if (car->dist > base + dist + top * 0.75f) {
                break;
            }
            if (car->drive_mode == DRIVE_MODE_OVERTAKE) {
                if (base + dist < car->dist + car->body.speed * 0.75f && base + dist > car->dist - 18.0f) {
                    return 0;
                }
            } else if (base + dist < car->dist + 18.0f && base + dist > car->dist - 18.0f) {
                return 0;
            }
        }
    }
    RR_racerInfoPlaceAt(dist, g_path_nodes, info, &node, &t);
    if (g_race.is_circuit) {
        safe = 0;
    }
    if (safe && !force && g_path_nodes[node + 2].type != PATH_NODE_POINT
        && g_path_nodes[node].type != PATH_NODE_POINT) {
        return 0;
    }
    if (safe && (g_path_nodes[node + 1].flags & PATH_NODE_FLAG_NO_PLACING)) {
        return 0;
    }
    from_node = &g_path_nodes[node];
    to_node = &g_path_nodes[node + 2];
    mid_node = &g_path_nodes[node + 1];
    RR_bezier2Point(&from_node->pos, &to_node->pos, &mid_node->pos, &pos, t);
    if (p->view >= 0) {
        if (g_grid_cells[(s32)((pos.x * 4.0f + (g_grid_width * g_cell_size >> 1)) / g_cell_size) * g_grid_width +
                       (s32)((pos.y * 4.0f + (g_grid_width * g_cell_size >> 1)) / g_cell_size)].type != LOAD_STATE_LOADED) {
            if (!g_cells_load_ran[p->view]) {
                RR_worldLoadAround(p->view, pos.x, pos.y, 1, 1);
            } else {
                g_cells_load_skip[p->view] = 1;
            }
        }
    }
    g_can_put_back = 0;
    speed = RR_minF(sqrtf(g_physics.gravity *
                          fabsf(RR_bezier2Radius(&from_node->pos, &to_node->pos, &mid_node->pos,
                                                 RR_bezier2ExtremeT(&from_node->pos, &to_node->pos, &mid_node->pos)))),
                    speed);
    RR_racerInfoAdvance(g_path_nodes, info, node, t);
    g_race_order[info->order].dist = RR_racerInfoDist(info);
    info->off_track = 0;
    info->off_track_ridden = -1.0f;
    info->off_track_gain = 0.0f;
    RR_bezier2Tangent(&from_node->pos, &to_node->pos, &mid_node->pos, &tan, t);
    RR_riderReset(rider);
    RR_bikeReset(k);
    yaw = RR_angleWrap(RR_atan2Fast(tan.y, tan.x));
    RR_bikePlace(k, &pos, yaw, RR_maxF(6.8f, RR_minF(top, speed)));
    RR_bikeRiderGetOn(k, rider);
    if (p->is_cpu) {
        RR_cpuReset(p);
    }
    RR_racerPathReset(p);
    status->node = info->node;
    path->seg = RR_pathSegOfNode(p, info->node);
    RR_pathCross(p, (Vec2f *)&k->body.pos, &path->seg, &path->offset, &path->t, &out, &path->normal);
    if (p->view >= 0) {
        from.x = 0.0f;
        from.y = k->terrain_pitch + from.x;
        x = from.x;
        from.z = RR_angleWrap(yaw + PI);
        RR_eulerToQuat(&from, &g_camera_eye_rots[p->view]);
        to.x = x;
        to.y = k->terrain_pitch + x;
        to.z = yaw;
        RR_eulerToQuat(&to, &g_camera_look_rots[p->view]);
        if (g_attract_camera >= 0) {
            g_camera_mode[p->view] = g_attract_camera_modes[g_attract_camera];
        } else {
            g_camera_mode[p->view] = CAMERA_MODE_FOLLOW;
        }
        g_camera_raise[p->view] = 0.0f;
        g_camera_back_scales[p->view] = 1.0f;
    }
    return 1;
}

// The length of a route.
// ROM quirk: reverse and loaded stay 0, so the road network loaded here is never freed.
f32 RR_routeLength(Route *r) {
    RaceState st;
    RoadPos p;
    Vec3f v;
    s32 reverse = 0;
    s32 loaded = 0;

    st.route = r;
    if (g_road_nodes == NULL) {
        RR_trackRoadsLoad();
    }
    g_race.route = r;
    g_race.reverse = 0;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&st.route->start, (Vec2f *)&v);
        v.z = RR_angleWrap(st.route->start.z + PI);
        st.end = RR_roadNodeNearest(&v, &st.finish_dir);
        st.finish_t = RR_roadNodeT(&v, st.end, st.finish_dir);
    } else {
        st.end = RR_roadNodeNearest(&st.route->finish, &st.finish_dir);
        st.finish_t = RR_roadNodeT(&st.route->finish, st.end, st.finish_dir);
    }
    st.time = 0.0f;
    st.over_time = 0.0f;
    st.is_circuit = 0;
    st.is_over = 0;
    st.has_score = 0;
    st.racers_left = 0;
    st.players_left = 0;
    st.finished = 0;
    st.cops_finished = 0;
    st.path_length = 0.0f;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&st.route->finish, (Vec2f *)&v);
        v.z = RR_angleWrap(st.route->finish.z + PI);
        p.node = RR_roadNodeNearest(&v, &p.dir);
    } else {
        p.node = RR_roadNodeNearest(&st.route->start, &p.dir);
    }
    p.road = RR_roadOfNode(p.node);
    p.t = 0.0f;
    p.node_dist = 0.0f;
    p.unk18 = 0.0f;
    p.nearest = NULL;
    p.ahead = NULL;
    p.behind = NULL;
    p.step = 0;
    p.nearest_gap = 3.4028235e38f;
    p.ahead_gap = 3.4028235e38f;
    p.behind_gap = 3.4028235e38f;
    p.node_length = RR_bezier2LengthRough(&g_road_nodes[p.node].pos, &g_road_nodes[p.node + p.dir * 2].pos, &g_road_nodes[p.node + p.dir].pos);
    st.path_length = RR_roadPosMove(st.route, &p, RR_roadOfNode(st.end), st.end, st.finish_t);
    if (loaded) {
        RR_trackRoadsFree();
    }
    return st.path_length;
}

// The distance along the path from its start to a node and t.
// Inferred: st, from the frame and a store to its path_length that is never read (as in RR_routeLength).
f32 RR_pathDistance(PathNode *nodes, s32 node, f32 t) {
    RaceState st;
    RacerInfo info;

    RR_racerInfoReset(&info);
    info.node = 0;
    info.t = 0.0f;
    info.node_dist = 0.0f;
    info.node_length = RR_bezier2LengthRough(&nodes[0].pos, &nodes[2].pos, &nodes[1].pos);
    st.path_length = RR_racerInfoMove(nodes, &info, node, t);
    return st.path_length;
}

// Takes the routes from the loaded file.
void RR_routesInit(RouteList *p) {
    s32 *count = &p->count;

    s_route_count = *count;
    g_routes = p->routes;
}

// Takes a random obstacle (never the first) out of a list of n; returns whether it did.
s32 RR_obstacleRemoveRandom(Obstacle *head, s32 n) {
    s32 k = RR_randI(n);
    Obstacle *p = head;
    Obstacle *o;
    Obstacle *next;
    s32 i;

    if (p == NULL) {
        return 0;
    }
    for (i = 0; i < k; i++) {
        p = p->next;
    }
    o = p->next;
    if (o != NULL) {
        next = o->next;
        RR_obstacleFree(o);
        p->next = next;
        return 1;
    }
    return 0;
}

// Files a roadside object into the list of obstacles, sorted by distance, unless it is there
// already. Returns 0 when there is no room.
s32 RR_obstacleAdd(SceneryItem *item, f32 dist) {
    Obstacle *p;
    Obstacle *o;
    Obstacle *next;

    if (s_obstacle_count >= 191) {
        if (RR_obstacleRemoveRandom(g_obstacles, s_obstacle_count)) {
            s_obstacle_count--;
        }
    }
    p = RR_obstacleAlloc();
    s_obstacles_wanted++;
    if (p == NULL) {
        return 0;
    }
    RR_vec3Copy(&item->pos, &p->pos);
    p->radius = item->radius;
    p->height = item->height;
    p->kind = item->kind;
    p->unk16 = item->unk2A;
    p->dist = dist;
    s_obstacle_count++;
    if (g_obstacles == NULL) {
        g_obstacles = p;
        p->next = NULL;
        return 1;
    }
    o = g_obstacles;
    if (dist < o->dist) {
        g_obstacles = p;
        p->next = o;
        return 1;
    }
    while (o->next != NULL) {
        next = o->next;
        if (p->dist < next->dist) {
            if (p->pos.x == o->pos.x && p->pos.y == o->pos.y) {
                RR_obstacleFree(p);
                s_obstacle_count--;
                s_obstacles_wanted--;
                return 1;
            }
            p->next = next;
            o->next = p;
            return 1;
        }
        if (p->dist == next->dist) {
            if (p->pos.x == next->pos.x && p->pos.y == next->pos.y) {
                RR_obstacleFree(p);
                s_obstacle_count--;
                s_obstacles_wanted--;
                return 1;
            }
            if (p->pos.x == o->pos.x && p->pos.y == o->pos.y) {
                RR_obstacleFree(p);
                s_obstacle_count--;
                s_obstacles_wanted--;
                return 1;
            }
            p->next = next;
            o->next = p;
            return 1;
        }
        o = next;
    }
    o->next = p;
    p->next = NULL;
    return 1;
}

// Lists the roadside objects that stand on the road or its edges, in the cells the path goes through.
// The longer the race, the narrower the edges looked at. ROM quirk: the outermost band counts 0.
void RR_obstaclesBuild(void) {
    Vec2f dir;
    Vec2f out;
    RacerInfo info;
    s32 idx = 0;
    f32 dist;
    f32 t;
    s32 last = -1;
    s32 cell;
    s32 i;
    s32 x;
    s32 y;
    s32 sub;
    s32 j;
    f32 k;
    SceneryBlock *block;
    SceneryList *list;
    SceneryItem *item;
    u16 *e;
    u16 *q;

    RR_obstaclePoolInit();
    g_obstacles = NULL;
    s_obstacle_count = 0;
    s_obstacles_wanted = 0;
    if (g_race.path_length > 10000.0f) {
        k = 10000.0f / g_race.path_length * 0.5f;
    } else {
        k = 1.0f;
    }
    for (i = 0; i < g_path_node_count - 2; i += 2) {
        cell = (s32)((g_path_nodes[i].pos.x * 4.0f + (g_grid_width * g_cell_size >> 1)) / g_cell_size) * g_grid_width +
            (s32)((g_path_nodes[i].pos.y * 4.0f + (g_grid_width * g_cell_size >> 1)) / g_cell_size);
        if (cell != last) {
            last = cell;
            if (g_grid_cells[cell].type != LOAD_STATE_LOADED) {
                RR_worldReset(1);
                RR_worldLoadAround(0, g_path_nodes[i].pos.x, g_path_nodes[i].pos.y, 0, 1);
            }
            for (x = 0; x < 8; x++) {
                for (y = 0; y < 8; y++) {
                    sub = x * 8 + y;
                    block = g_scenery_cells[cell].data;
                    if (block != NULL) {
                        e = block->lists;
                        e += sub;
                        if (*e != 0) {
                            list = (SceneryList *)((u8 *)e + *e);
                            q = list->items;
                            for (j = 0; j < list->count; j++, q++) {
                                item = (SceneryItem *)((u8 *)q - *q);
                                if (item->kind >= ROAD_OBJECT_TRUCK_FIRST && item->kind <= ROAD_OBJECT_TRUCK_LAST) {
                                    continue;
                                }
                                RR_bezier2Normal(&g_path_nodes[i].pos, &g_path_nodes[i + 2].pos, &g_path_nodes[i + 1].pos, &dir, 0.0f);
                                if (i > 0) {
                                    idx = i - 2;
                                } else {
                                    idx = 0;
                                }
                                if (RR_pathNodesCrossFar((Vec2f *)&item->pos, &idx, &dist, &t, &out, &dir)) {
                                    if (dist + item->radius > -(g_path_nodes[idx].left_width * 0.15f +
                                                                k * ((g_path_nodes[idx].left_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f) +
                                                                (g_path_nodes[idx].left_shoulder >> PATH_SHOULDER_OUTER_SHIFT) * 0.0f) &&
                                        dist - item->radius < g_path_nodes[idx].right_width * 0.15f +
                                                                k * ((g_path_nodes[idx].right_shoulder & PATH_SHOULDER_INNER_MASK) * 0.3f) +
                                                                (g_path_nodes[idx].right_shoulder >> PATH_SHOULDER_OUTER_SHIFT) * 0.0f) {
                                        RR_racerInfoReset(&info);
                                        if (t > 0.0f && t < 1.0f) {
                                            if (!RR_obstacleAdd(item, RR_racerInfoMove(g_path_nodes, &info, idx, t))) {
                                                return;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

// Puts out the things to pick up that lie near the path, except what the level or a cheat
// leaves out, and counts them.
void RR_pickupsPlace(void) {
    Vec3f pos;
    Vec2f out;
    Vec2f dir;
    s32 idx;
    f32 dist;
    f32 t;
    s32 i;
    s32 j;
    s32 ok;

    for (i = 0; i < g_spawn_point_count; i++) {
        pos.x = g_spawn_points[i].pos.x;
        pos.y = g_spawn_points[i].pos.y;
        pos.z = g_spawn_points[i].pos.z;
        for (j = 0; j < g_path_node_count - 2; j += 2) {
            RR_bezier2Normal(&g_path_nodes[j].pos, &g_path_nodes[j + 2].pos, &g_path_nodes[j + 1].pos, &dir, 0.0f);
            if (j > 0) {
                idx = j - 2;
            } else {
                idx = 0;
            }
            if (RR_pathNodesCrossFar((Vec2f *)&pos, &idx, &dist, &t, &out, &dir)) {
                if (fabsf(dist) < 400.0f) {
                    ok = 1;
                    if (g_spawn_points[i].kind == (f32)PICKUP_BANANA && g_state == GAME_STATE_LEVEL_LOAD) {
                        if (g_cur_level < LEVEL_5) {
                            ok = 0;
                        }
                    }
                    if (g_cheats[CHEAT_QUAD_DAMAGE]) {
                        if (g_spawn_points[i].kind == (f32)PICKUP_DOUBLE_DAMAGE
                            || g_spawn_points[i].kind == (f32)PICKUP_QUAD_DAMAGE) {
                            ok = 0;
                        }
                    } else if (g_cheats[CHEAT_DOUBLE_DAMAGE]) {
                        if (g_spawn_points[i].kind == (f32)PICKUP_DOUBLE_DAMAGE) {
                            ok = 0;
                        }
                    }
                    if (ok) {
                        RR_instAddPickup(RR_linkAlloc(), &g_spawn_points[i]);
                        g_pickup_count++;
                        break;
                    }
                }
            }
        }
    }
    g_pickup_max = g_pickup_count;
}

// Works out which way a racer off the track has to go to get back to it, further along the
// longer it has been off.
void RR_racerWayBack(Racer *p) {
    Vec2f pos;
    s32 node;
    f32 t;
    f32 d = (p->bike->odometer - p->path->off_ridden) * 0.7f;

    if (g_race.is_circuit) {
        f32 max = g_race.path_length * 0.2f;
        if (d > max) {
            d = max;
        }
    }
    RR_racerInfoPlaceAt(p->info->t * p->info->node_length + d, g_path_nodes, p->info, &node, &t);
    RR_bezier2Point(&g_path_nodes[node].pos, &g_path_nodes[node + 2].pos, &g_path_nodes[node + 1].pos, &pos, t);
    s_way_angle[p->view] = RR_angleDiff(RR_angleWrap(RR_atan2Fast(pos.y - p->rider->body.pos.y, pos.x - p->rider->body.pos.x)),
                                       p->rider->body.euler.z);
}

// The same for a point 50 further along the path.
void RR_racerWayAhead(Racer *p) {
    Vec2f pos;
    s32 node;
    f32 t;

    RR_racerInfoPlaceAt(p->info->t * p->info->node_length + 50.0f, g_path_nodes, p->info, &node, &t);
    RR_bezier2Point(&g_path_nodes[node].pos, &g_path_nodes[node + 2].pos, &g_path_nodes[node + 1].pos, &pos, t);
    s_way_angle[p->view] = RR_angleDiff(RR_angleWrap(RR_atan2Fast(pos.y - p->rider->body.pos.y, pos.x - p->rider->body.pos.x)),
                                       p->rider->body.euler.z);
}

// The arrow to show a racer and its colour: the way back to the track, or the way to turn at
// the next junction (blinking). 0: none.
s32 RR_racerArrow(s32 racer, f32 *r, f32 *g, f32 *b) {
    Racer *p = &g_racers[racer];
    RacerInfo *info = p->info;
    f32 dist = g_race_order[info->order].dist;
    s32 i;

    if (p->bike->tumbling) {
        return 0;
    }
    if (p->path->off_since >= 0.0f) {
        *r = 1.0f;
        *g = 0.5f;
        *b = 0.5f;
        return RR_turnKind(s_way_angle[p->view]);
    }
    if (info->off_track) {
        *r = 1.0f;
        *g = 0.75f;
        *b = 0.75f;
        return RR_turnKind(s_way_angle[p->view]);
    }
    *r = 1.0f;
    *g = 1.0f;
    *b = 1.0f;
    if ((s32)(g_clock * 4.0f) & 1) {
        for (i = 0; i < s_turn_count; i++) {
            if (s_turn_dist[i] > dist - 10.0f && s_turn_dist[i] - dist < 240.0f) {
                return s_turn_kind[i];
            }
        }
    }
    return 0;
}
