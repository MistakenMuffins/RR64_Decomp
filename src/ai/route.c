// The race's way through the road network (0x80066040 - 0x8006A5F4): builds the path
// (g_path_nodes) from the route, measures distances along the network and along the path, puts
// up the objects at the junctions, and keeps track of where each racer is on the way.
#include "common.h"
#include "ultra.h"
#include "ai/cpu.h"
#include "ai/path.h"
#include "ai/racer.h"
#include "ai/route.h"
#include "ai/track_roads.h"
#include "core/atan.h"
#include "core/bezier2.h"
#include "core/heap.h"
#include "core/quat.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "menu/cheat.h"
#include "menu/menu.h"
#include "physics/bike.h"
#include "physics/body.h"
#include "physics/rider.h"
#include "race/race_end.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "world/link.h"
#include "world/obj.h"
#include "world/pool.h"
#include "world/spawn.h"
#include "world/world.h"

#define TURNS_MAX 10        // room for the turns of a route

// RR_turnKind: how far each kind of turn goes.
#define TURN_ANGLE_STRAIGHT 0.2617994f      // 15 degrees
#define TURN_ANGLE_NORMAL 0.9599311f        // 55 degrees
#define TURN_ANGLE_SHARP 1.9198622f         // 110 degrees

Obstacle *g_obstacles = NULL;
static s32 s_obstacle_count = 0;
// UNUSED: s_obstacles_wanted (counted, never read)
static s32 s_obstacles_wanted = 0;
s32 g_pickup_count = 0;
s32 g_pickup_max = 0;
s32 g_pickup_extra = 0;
s32 g_speed_class = 0;
s32 g_level_speed_class[15] = {
    0, 1, 2, 3, 4, 5, 6, 7,     // LEVEL_1 to LEVEL_COP_MODE
    0, 1, 2, 3, 4, 5, 6,        // the arenas
};
f32 g_class_top_speed[8] = {57.0f, 62.0f, 67.0f, 72.0f, 77.0f, 30.0f, 100.0f, 77.0f};
u16 g_can_put_back = 0;
static s32 s_turn_count = 0;                // turns noted
static f32 s_way_angle[4] = {0.0f, 0.0f, 0.0f, 0.0f};   // per view: which way the course goes from the rider's heading
char g_place_names[14][5] = {
    "1st ", "2nd ", "3rd ", "4th ", "5th ", "6th ", "7th ", "8th ", "9th ", "10th", "11th", "12th", "13th", "Last",
};
s32 g_track_index = 0;
s32 g_race_track = 0;
static s32 s_unused_800A64E0 = 0;  // UNUSED
static s32 s_unused_800A64E4 = 0;  // UNUSED
char *g_track_name = "foobarfoobarfoobarfoobar";    // the front end writes the name over these letters
static s32 s_unused_800A64EC = 0;  // UNUSED
static s32 s_unused_800A64F0 = 1;  // UNUSED
static s32 s_unused_800A64F4 = 0;  // UNUSED
// UNUSED: s_route_file_names (nothing reads it; the routes come in one file, g_route_list)
static char *s_route_file_names[10] = {
    "race0.nav", "race1.nav", "race2.nav", "race3.nav", "race4.nav",
    "race5.nav", "race6.nav", "race7.nav", "race8.nav", "race9.nav",
};
static s32 s_route_count = -1;  // UNUSED: set by RR_routesInit (never read)
Route *g_routes = NULL;
s32 g_traffic_count = 0;
s32 g_police_car_count = 0;
static f32 s_put_back_speed_step = 3.5f;
static f32 s_unused_800A6534 = 200.0f;  // UNUSED
static f32 s_put_back_finish_gap = 20.0f;   // stay this far short of the finish
static f32 s_put_back_racer_gap = 10.0f;    // and this far behind the racer ahead
s32 g_path_node_count = 0;
PathNode *g_path_nodes = NULL;

static s32 s_turn_kind[TURNS_MAX];          // per junction: TURN_KIND_...
static f32 s_turn_dist[TURNS_MAX];          // its distance along the route
static f32 s_turn_angle[TURNS_MAX];         // and how far the route turns there
RaceState g_race;
Route g_race_route;
Traffic *g_traffic_order[TRAFFIC_MAX];
ScorePos g_score_order[MAX_RACERS];
TrackPos g_race_order[MAX_RACERS];
RacerInfo g_racer_info[MAX_RACERS];

s32 RR_roadNodeNext(s32 road, s32 node, s32 dir, s32 *step, s32 *road_out, s32 *dir_out);
f32 RR_pathDistance(PathNode *nodes, s32 node, f32 t);

// Builds the path of the race (g_path_nodes) from its route through the road network, while the race loads or the menu
// shows the track's map.
// Finds the first and the last node nearest to the route's start and finish, follows the route once to count the
// curves (coming by the first node again: a circuit), then again to copy each curve's point and control point in
// riding order; on a road ridden against its direction left and right are swapped. One more curve goes straight on
// from the end.
// Sets start, end, finish_t, path_length, lap_length, laps and finish_dist in g_race: path_length to the finish, plus
// the laps after the first in a circuit. g_race.reverse is never set in the game, so its branches never run. See the
// ORIGINAL BUG marks below.
void RR_pathNodesBuild(void) {
    Vec2f straight;         // from the last control point to the end: the path goes on that way
    Vec3f place;            // x, y and in z the heading, as in Route
    s32 dir_first;
    s32 dir_last;
    s32 step;
    s32 road;
    s32 dir;
    s32 last;
    s32 first;
    s32 road_first;
    s32 node;
    s32 curve_count;
    s32 i;
    PathNode *dst;

    // the first and the last node; a route ridden backwards starts at its finish
    g_race.start = 0;
    g_race.start_t = 0;
    g_race.laps = 0;
    if (g_race.reverse) {
        RR_vec2Copy((Vec2f *)&g_race.route->finish, (Vec2f *)&place);
        place.z = RR_angleWrap(g_race.route->finish.z + PI);
        first = RR_roadNodeNearest(&place, &dir_first);
        road_first = RR_roadOfNode(first);
        RR_vec2Copy((Vec2f *)&g_race.route->start, (Vec2f *)&place);
        place.z = RR_angleWrap(g_race.route->start.z + PI);
        last = RR_roadNodeNearest(&place, &dir_last);
    } else {
        first = RR_roadNodeNearest(&g_race.route->start, &dir_first);
        road_first = RR_roadOfNode(first);
        last = RR_roadNodeNearest(&g_race.route->finish, &dir_last);
    }

    // how many curves; coming by the first node again: a circuit
    node = first;
    road = road_first;
    step = 0;
    dir = dir_first;
    for (curve_count = 0;; curve_count++) {
        node = RR_roadNodeNext(road, node, dir, &step, &road, &dir);
        if (curve_count > 0) {
            if (node == first) {
                curve_count++;
                g_race.start = curve_count * 2;
                g_race.end = curve_count * 2;
                break;
            }
            if (node == last) {
                curve_count++;
                g_race.end = curve_count * 2;
                break;
            }
        }
    }
    curve_count++;
    if (g_path_nodes != NULL) {
        RR_heapFree(HEAP_GENERAL, g_path_nodes);
    }
    g_path_node_count = curve_count * 2 + 3;
    g_path_nodes = RR_heapAlloc(HEAP_GENERAL, (curve_count * 2 + 4) * sizeof(PathNode));

    // copies each curve's first point and control point; on a road ridden backwards left and right are swapped
    node = first;
    road = road_first;
    step = 0;
    dir = dir_first;
    for (i = 0; i < curve_count * 2; i += 2) {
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
            dst->flags = g_road_nodes[node].flags & PATH_NODE_FLAGS_NO_SIDE;
            if (g_road_nodes[node].flags & PATH_NODE_FLAG_BLOCKED_LEFT) {
                dst->flags |= PATH_NODE_FLAG_BLOCKED_RIGHT;
            }
            if (g_road_nodes[node].flags & PATH_NODE_FLAG_BLOCKED_RIGHT) {
                dst->flags |= PATH_NODE_FLAG_BLOCKED_LEFT;
            }
            if (g_road_nodes[node].flags & PATH_NODE_FLAG_UNKNOWN_RIGHT) {
                dst->flags |= PATH_NODE_FLAG_UNKNOWN_LEFT;
            }
            if (g_road_nodes[node].flags & PATH_NODE_FLAG_UNKNOWN_LEFT) {
                dst->flags |= PATH_NODE_FLAG_UNKNOWN_RIGHT;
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
            dst->flags = g_road_nodes[node + dir].flags & PATH_NODE_FLAGS_NO_SIDE;
            if (g_road_nodes[node + dir].flags & PATH_NODE_FLAG_BLOCKED_LEFT) {
                dst->flags |= PATH_NODE_FLAG_BLOCKED_RIGHT;
            }
            if (g_road_nodes[node + dir].flags & PATH_NODE_FLAG_BLOCKED_RIGHT) {
                dst->flags |= PATH_NODE_FLAG_BLOCKED_LEFT;
            }
            if (g_road_nodes[node + dir].flags & PATH_NODE_FLAG_UNKNOWN_RIGHT) {
                dst->flags |= PATH_NODE_FLAG_UNKNOWN_LEFT;
            }
            if (g_road_nodes[node + dir].flags & PATH_NODE_FLAG_UNKNOWN_LEFT) {
                dst->flags |= PATH_NODE_FLAG_UNKNOWN_RIGHT;
            }
        }
        RR_vec2Copy(&g_road_nodes[node + dir].pos, &dst->pos);
        node = RR_roadNodeNext(road, node, dir, &step, &road, &dir);
    }

    // the last point, and one more curve straight on.
    // ORIGINAL BUG: in all three nodes the shoulders are stored over the widths, and the nodes' own shoulders are
    // never set (whatever the heap held). The road's edges are wrong there, but these nodes lie beyond the finish, so
    // hardly anybody sees it. left_shoulder and right_shoulder were meant.
    dst = &g_path_nodes[curve_count * 2];
    dst->type = PATH_NODE_POINT;
    dst->left_width = g_path_nodes[curve_count * 2 - 1].left_width;
    dst->right_width = g_path_nodes[curve_count * 2 - 1].right_width;
    dst->left_width = g_path_nodes[curve_count * 2 - 1].left_shoulder;
    dst->right_width = g_path_nodes[curve_count * 2 - 1].right_shoulder;
    dst->flags = g_path_nodes[curve_count * 2 - 1].flags;
    dst->lanes = g_path_nodes[curve_count * 2 - 1].lanes;
    RR_vec2Copy(&g_road_nodes[node].pos, &dst->pos);
    RR_vec2Sub(&g_path_nodes[curve_count * 2].pos, &g_path_nodes[curve_count * 2 - 1].pos, &straight);
    dst = &g_path_nodes[curve_count * 2 + 1];
    dst->type = PATH_NODE_CONTROL;
    dst->left_width = g_path_nodes[curve_count * 2 - 1].left_width;
    dst->right_width = g_path_nodes[curve_count * 2 - 1].right_width;
    dst->left_width = g_path_nodes[curve_count * 2 - 1].left_shoulder;
    dst->right_width = g_path_nodes[curve_count * 2 - 1].right_shoulder;
    dst->flags = g_path_nodes[curve_count * 2 - 1].flags;
    dst->lanes = g_path_nodes[curve_count * 2 - 1].lanes;
    RR_vec2Add(&g_path_nodes[curve_count * 2].pos, &straight, &g_path_nodes[curve_count * 2 + 1].pos);
    dst = &g_path_nodes[curve_count * 2 + 2];
    dst->type = PATH_NODE_ROAD_END;
    dst->left_width = g_path_nodes[curve_count * 2 - 1].left_width;
    dst->right_width = g_path_nodes[curve_count * 2 - 1].right_width;
    dst->left_width = g_path_nodes[curve_count * 2 - 1].left_shoulder;
    dst->right_width = g_path_nodes[curve_count * 2 - 1].right_shoulder;
    dst->flags = g_path_nodes[curve_count * 2 - 1].flags;
    dst->lanes = g_path_nodes[curve_count * 2 - 1].lanes;
    RR_vec2Add(&g_path_nodes[curve_count * 2 + 1].pos, &straight, &g_path_nodes[curve_count * 2 + 2].pos);

    // where on the path start and finish are, and the lengths
    if (g_race.start != 0) {
        if (g_race.reverse) {
            RR_vec2Copy((Vec2f *)&g_race.route->finish, (Vec2f *)&place);
            place.z = RR_angleWrap(g_race.route->finish.z + PI);
            g_race.start_t = RR_pathNodeT(&place, g_race.start);
            RR_vec2Copy((Vec2f *)&g_race.route->start, (Vec2f *)&place);
            place.z = RR_angleWrap(g_race.route->start.z + PI);
            if (last == first) {
                g_race.finish_t = RR_pathNodeT(&place, g_race.start);
            } else {
                g_race.finish_t = g_race.start_t;
            }
        } else {
            // ORIGINAL BUG (likely): start_t is an s32, so t (0 - 1) loses its fraction here. A circuit's lap is as
            // long as it should be all the same; only a finish_t taken from it puts the finish at the start of the
            // curve. An f32, like finish_t, was probably meant.
            g_race.start_t = RR_pathNodeT(&g_race.route->start, g_race.start);
            if (last == first) {
                g_race.finish_t = RR_pathNodeT(&g_race.route->finish, g_race.start);
            } else {
                g_race.finish_t = g_race.start_t;
            }
        }
        g_race.path_length = RR_pathDistance(g_path_nodes, g_race.end, g_race.finish_t);
        g_race.lap_length = RR_pathDistance(g_path_nodes, g_race.start, g_race.start_t);
        g_race.lap_length -= g_race.start_t * RR_bezier2LengthRough(NODE_CURVE(g_path_nodes, 0));
        // laps after the first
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
            RR_vec2Copy((Vec2f *)&g_race.route->start, (Vec2f *)&place);
            place.z = RR_angleWrap(g_race.route->start.z + PI);
            g_race.finish_t = RR_pathNodeT(&place, g_race.end);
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

// How far on a racer that crashed is put back on the road, for RR_racerPutBack: 45 % of the class's top speed times
// the bike's crash_timer (seconds since the crash), 10 % for the first racer or the leading player, 0 after the
// finish.
f32 RR_racerPutBackDist(Racer *racer) {
    if (racer->info->finished) {
        return 0.0f;
    }
    if (racer->info->order == 0 || ((s32)g_player_count >= 2 && racer->info->order == g_race.leader)) {
        return g_class_top_speed[g_speed_class] * 0.1f * racer->bike->crash_timer;
    }
    return g_class_top_speed[g_speed_class] * 0.45f * racer->bike->crash_timer;
}

// How fast a racer is going when it is put back: 3.5 m/s per place behind the first (0 for the first; RR_racerPutBack
// makes it 6.8 at least).
f32 RR_racerPutBackSpeed(Racer *racer) {
    return s_put_back_speed_step * racer->info->order;
}

// The network node one curve after this one along the route, over junctions too: at the end of a road the junction
// node says which road follows (RR_junctionNext).
// road, node, dir: where it is and whether it goes along the road (1) or against it (-1); *step counts the junctions
// passed. Returns the node; *road_out and *dir_out get its road and direction. If a junction leads nowhere, node
// itself.
s32 RR_roadNodeNext(s32 road, s32 node, s32 dir, s32 *step, s32 *road_out, s32 *dir_out) {
    s32 next_road = road;
    s32 next_node = node + dir * 2;

    if (dir > 0 && g_road_nodes[next_node].type == PATH_NODE_ROAD_END) {
        if (g_race.reverse) {
            next_road = RR_junctionNextReverse(g_race.route, next_road + 1, (Junction *)&g_road_nodes[next_node + 1]);
        } else {
            next_road = RR_junctionNext(g_race.route, *step, (Junction *)&g_road_nodes[next_node + 1]);
        }
        if (next_road < 0) {
            next_road = road;
            next_node = node;
        } else {
            (*step)++;
            next_node = g_road_ends[next_road];
        }
    } else if (dir < 0 && g_road_nodes[next_node].type == PATH_NODE_ROAD_START) {
        if (g_race.reverse) {
            next_road = RR_junctionNextReverse(g_race.route, road, (Junction *)&g_road_nodes[next_node - 1]);
        } else {
            next_road = RR_junctionNext(g_race.route, *step, (Junction *)&g_road_nodes[next_node - 1]);
        }
        if (next_road < 0) {
            next_road = road;
            next_node = node;
        } else {
            (*step)++;
            next_node = g_road_ends[next_road];
        }
    }
    if (g_road_nodes[next_node].type == PATH_NODE_ROAD_START) {
        *dir_out = 1;
    } else if (g_road_nodes[next_node].type == PATH_NODE_ROAD_END) {
        *dir_out = -1;
    } else {
        *dir_out = dir;
    }
    *road_out = next_road - (next_road & 1);
    return next_node;
}

// The path node one curve after this one: node + 2. In a circuit the start node is followed by node 2 (node 0 is the
// same place); at the last curve it stays.
s32 RR_pathNodeNext(s32 node) {
    if (node == g_race.start) {
        node = 2;
    } else if (node != g_path_node_count - 3) {
        node += 2;
    }
    return node;
}

// The path node one curve before this one: node - 2. Before node 0 comes the last curve of a circuit; without laps
// that gives -2, so callers stop at 0.
s32 RR_pathNodePrev(s32 node) {
    s32 prev = node;

    if (prev == 0) {
        prev = g_race.start - 2;
    } else {
        prev -= 2;
    }
    return prev;
}

// Moves pos along the route through the road network to (to_road, to_node, t) and returns the distance, for
// RR_routeLength.
// Adds up the rough length of each curve on the way; at the end of a road it goes over the junction to the next one,
// or back the way it came if there is none. All of pos is brought up to date. Loops until it gets there. From the same
// node on it only counts the difference in t.
f32 RR_roadPosMove(Route *route, RoadPos *pos, s32 to_road, s32 to_node, f32 t) {
    s32 nodes_passed = 0;
    f32 dist = 0.0f;
    f32 passed_dist = 0.0f;
    f32 node_length = pos->node_length;
    s32 node = pos->node;
    s32 road = pos->road;
    s32 dir = pos->dir;

    dist -= pos->t * node_length;
    while (road != to_road || node != to_node) {
        dist += node_length;
        passed_dist += node_length;
        // at the end of a road over the junction to the next one; if there is none, back the way it came
        if (dir < 0) {
            node -= 2;
            if (g_road_nodes[node].type == PATH_NODE_ROAD_START) {
                if (g_race.reverse) {
                    road = RR_junctionNextReverse(route, RR_roadOfNode(node), (Junction *)&g_road_nodes[node - 1]);
                } else {
                    road = RR_junctionNext(route, pos->step, (Junction *)&g_road_nodes[node - 1]);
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
                    pos->step++;
                }
            }
        } else {
            node += 2;
            if (g_road_nodes[node].type == PATH_NODE_ROAD_END) {
                if (g_race.reverse) {
                    road = RR_junctionNextReverse(route, RR_roadOfNode(node) + 1, (Junction *)&g_road_nodes[node + 1]);
                } else {
                    road = RR_junctionNext(route, pos->step, (Junction *)&g_road_nodes[node + 1]);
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
                    pos->step++;
                }
            }
        }
        nodes_passed++;
        node_length = RR_bezier2LengthRough(ROAD_CURVE(node, dir));
    }
    dist += t * node_length;
    if (nodes_passed >= 2) {
        pos->long_moves += dist;
    }
    pos->road = road;
    pos->node = node;
    pos->dir = dir;
    pos->t = t;
    pos->node_length = node_length;
    pos->node_dist += passed_dist;
    return dist;
}

// The place on the path dist away from the start of the racer's node (not from the racer himself), into *node and *t.
// Goes on or back curve by curve, adding up rough lengths, until dist is reached; it stops at the path's last curve or
// at node 0, where t can then be above 1 or below 0. For a racer that has finished it is his own place, whatever dist
// is.
void RR_racerInfoPlaceAt(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t) {
    f32 sum = 0.0f;
    s32 i = info->node;
    f32 node_length = info->node_length;

    if (info->finished) {
        *node = i;
        *t = info->t;
        return;
    }
    if (dist >= 0.0f) {
        sum += node_length;
        while (sum < dist) {
            i = RR_pathNodeNext(i);
            node_length = RR_bezier2LengthRough(NODE_CURVE(nodes, i));
            sum += node_length;
            if (i == g_path_node_count - 3) {
                break;
            }
        }
        *node = i;
        *t = 1.0f - (sum - dist) / node_length;
    } else {
        sum = dist;
        while (sum < 0.0f) {
            i = RR_pathNodePrev(i);
            node_length = RR_bezier2LengthRough(NODE_CURVE(nodes, i));
            sum += node_length;
            if (i == 0) {
                break;
            }
        }
        *node = i;
        *t = sum / node_length;
    }
}

// The place on the path dist away from node start, into *node and *t. The same way as RR_racerInfoPlaceAt: curve by
// curve by rough lengths, on or back, no further than the path's ends.
void RR_pathPlaceAt(f32 dist, PathNode *nodes, s32 start, s32 *node, f32 *t) {
    s32 i = start;
    f32 node_length = RR_bezier2LengthRough(NODE_CURVE(nodes, i));
    f32 sum = 0.0f;

    if (dist >= 0.0f) {
        sum += node_length;
        while (sum < dist) {
            i = RR_pathNodeNext(i);
            node_length = RR_bezier2LengthRough(NODE_CURVE(nodes, i));
            sum += node_length;
            if (i == g_path_node_count - 3) {
                break;
            }
        }
        *node = i;
        *t = 1.0f - (sum - dist) / node_length;
    } else {
        sum = dist;
        while (sum < 0.0f) {
            i = RR_pathNodePrev(i);
            node_length = RR_bezier2LengthRough(NODE_CURVE(nodes, i));
            sum += node_length;
            if (i == 0) {
                break;
            }
        }
        *node = i;
        *t = sum / node_length;
    }
}

// Moves a racer's (or vehicle's) standing to a place on the path, forwards or backwards; returns the distance moved.
// Goes curve by curve from info's node to node and adds up their rough lengths; sets node, t, node_length and
// node_dist (the distance of the node's start). Moves over 2 curves or more also count in long_moves.
f32 RR_racerInfoMove(PathNode *nodes, RacerInfo *info, s32 node, f32 t) {
    s32 nodes_passed = 0;
    f32 dist = 0.0f;
    f32 passed_dist = 0.0f;
    f32 node_length = info->node_length;
    s32 i = info->node;

    dist -= info->t * node_length;
    while (i < node) {
        dist += node_length;
        passed_dist += node_length;
        i = RR_pathNodeNext(i);
        node_length = RR_bezier2LengthRough(NODE_CURVE(nodes, i));
        nodes_passed++;
    }
    while (i > node) {
        dist -= node_length;
        i = RR_pathNodePrev(i);
        node_length = RR_bezier2LengthRough(NODE_CURVE(nodes, i));
        nodes_passed++;
        passed_dist -= node_length;
    }
    dist += t * node_length;
    if (nodes_passed >= 2) {
        info->long_moves += dist;
    }
    info->node = i;
    info->t = t;
    info->node_length = node_length;
    info->node_dist += passed_dist;
    return dist;
}

// The same as RR_racerInfoMove, only forwards: each step for a racer in the race.
// On a path without laps a place further back changes nothing but t, which becomes 0, and returns 0. In a circuit it
// goes on, over the start, until it gets to the node.
f32 RR_racerInfoAdvance(PathNode *nodes, RacerInfo *info, s32 node, f32 t) {
    s32 nodes_passed = 0;
    f32 dist = 0.0f;
    f32 passed_dist = 0.0f;
    f32 node_length = info->node_length;
    s32 i = info->node;

    dist -= info->t * node_length;
    if (node < i && g_race.start == 0) {
        info->t = 0.0f;
        return 0.0f;
    }
    if (node == i && t < 0.0f && g_race.start == 0) {
        info->t = 0.0f;
        return 0.0f;
    }
    while (i != node) {
        dist += node_length;
        passed_dist += node_length;
        i = RR_pathNodeNext(i);
        node_length = RR_bezier2LengthRough(NODE_CURVE(nodes, i));
        nodes_passed++;
    }
    dist += t * node_length;
    if (nodes_passed >= 2) {
        info->long_moves += dist;
    }
    info->node = i;
    info->node_length = node_length;
    info->t = t;
    info->node_dist += passed_dist;
    return dist;
}

// Puts a side road marker on either side of a road that the race doesn't take, two thirds along its first curve and
// 2.35 from its middle, facing heading (radians); while the race loads.
// An Obj's coordinates are four times the world's; it is dropped from high up (or below) to find the ground, for which
// the world around it is loaded and dropped again. See ORIGINAL BUG below.
void RR_sideRoadMarkersAdd(s32 node, s32 dir, f32 heading) {
    Obj obj;
    Vec2f road_pos;
    Vec2f normal;
    Vec3f rot;
    Vec3f pos;
    Link *link;

    RR_objInit(&obj);
    // ORIGINAL BUG (likely): the result isn't used. No effect: the markers stand at a fixed t. Perhaps the distance of
    // the markers from the junction was once worked out from it.
    RR_maxF(RR_bezier2LengthRough(ROAD_CURVE(node, dir)) * 0.5f, 25.0f);
    RR_bezier2Point(ROAD_CURVE(node, dir), &road_pos, 0.667f);
    RR_bezier2Normal(ROAD_CURVE(node, dir), &normal, 0.667f);
    RR_vec3SetXy(&road_pos, (Vec2f *)&pos);
    pos.x += normal.x * 2.35f;
    pos.y += normal.y * 2.35f;
    obj.x = pos.x * 4.0f;
    obj.y = pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, pos.x, pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    pos.z = obj.z * 0.25f;
    rot.x = rot.y = 0.0f;
    rot.z = heading;
    link = RR_linkAlloc();
    RR_instAddSign(link, SIGN_KIND_SIDE_ROAD);
    RR_vec3Copy(&pos, &link->pos);
    RR_eulerToQuat(&rot, &link->rot);
    RR_vec3SetXy(&road_pos, (Vec2f *)&pos);
    pos.x -= normal.x * 2.35f;
    pos.y -= normal.y * 2.35f;
    obj.x = pos.x * 4.0f;
    obj.y = pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, pos.x, pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    pos.z = obj.z * 0.25f;
    rot.x = rot.y = 0.0f;
    rot.z = heading;
    link = RR_linkAlloc();
    RR_instAddSign(link, SIGN_KIND_SIDE_ROAD);
    RR_vec3Copy(&pos, &link->pos);
    RR_eulerToQuat(&rot, &link->rot);
}

// Puts a finish marker on either edge of the road at t of the curve from node on in direction dir; while the race
// loads.
// The place is the curve's point plus or minus its normal times the road's width there (that of the nearer end of the
// curve); each marker is set on the ground and turned along the road. See ORIGINAL BUG below.
void RR_finishMarkersAdd(s32 node, s32 dir, f32 t) {
    Obj obj;
    Vec2f normal;
    Vec3f rot;
    Vec3f pos;
    Vec3f offset;
    Link *link;

    RR_bezier2Point(ROAD_CURVE(node, dir), &normal, t);     // not the normal yet: the point on the road
    RR_vec3SetXy(&normal, (Vec2f *)&pos);
    pos.z = 0.0f;
    RR_bezier2Normal(ROAD_CURVE(node, dir), &normal, t);
    rot.x = rot.y = 0.0f;
    rot.z = RR_angleWrap(RR_angleWrap(RR_atan2Fast(normal.y, normal.x)) + PI / 2.0f);
    if (t > 0.5f) {
        // ORIGINAL BUG: normal is only two floats, and RR_vec3Scale reads three, here and in the three other calls. No
        // effect: offset.z is rubbish, but the marker's height is set from the ground afterwards. A Vec3f was meant.
        RR_vec3Scale((Vec3f *)&normal, &offset, g_road_nodes[node + dir * 2].left_width * (f32)dir * 0.15f);
    } else {
        RR_vec3Scale((Vec3f *)&normal, &offset, PATH_WIDTH(g_road_nodes[node].left_width) * (f32)dir);
    }
    link = RR_linkAlloc();
    RR_instAddSign(link, SIGN_KIND_FINISH);
    RR_vec3Add(&pos, &offset, &link->pos);
    RR_objInit(&obj);
    obj.x = link->pos.x * 4.0f;
    obj.y = link->pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, link->pos.x, link->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    link->pos.z = obj.z * 0.25f;
    RR_eulerToQuat(&rot, &link->rot);
    if (t > 0.5f) {
        RR_vec3Scale((Vec3f *)&normal, &offset, g_road_nodes[node + dir * 2].right_width * (f32)dir * 0.15f);
    } else {
        RR_vec3Scale((Vec3f *)&normal, &offset, PATH_WIDTH(g_road_nodes[node].right_width) * (f32)dir);
    }
    link = RR_linkAlloc();
    RR_instAddSign(link, SIGN_KIND_FINISH);
    RR_vec3Sub(&pos, &offset, &link->pos);
    RR_objInit(&obj);
    obj.x = link->pos.x * 4.0f;
    obj.y = link->pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, link->pos.x, link->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    link->pos.z = obj.z * 0.25f;
    RR_eulerToQuat(&rot, &link->rot);
}

// Puts a start marker on either edge of the road at t of the curve from node on in direction dir, the same way as
// RR_finishMarkersAdd. See ORIGINAL BUG below.
void RR_startMarkersAdd(s32 node, s32 dir, f32 t) {
    Obj obj;
    Vec2f normal;
    Vec3f rot;
    Vec3f pos;
    Vec3f offset;
    Link *link;

    RR_bezier2Point(ROAD_CURVE(node, dir), &normal, t);     // not the normal yet: the point on the road
    RR_vec3SetXy(&normal, (Vec2f *)&pos);
    pos.z = 0.0f;
    RR_bezier2Normal(ROAD_CURVE(node, dir), &normal, t);
    rot.x = rot.y = 0.0f;
    rot.z = RR_angleWrap(RR_angleWrap(RR_atan2Fast(normal.y, normal.x)) + PI / 2.0f);
    if (t > 0.5f) {
        // ORIGINAL BUG: the same as in RR_finishMarkersAdd: RR_vec3Scale reads a third float after normal, here and in
        // the three other calls. No effect: the marker's height is set from the ground afterwards.
        RR_vec3Scale((Vec3f *)&normal, &offset, g_road_nodes[node + dir * 2].left_width * 0.15f * (f32)dir);
    } else {
        RR_vec3Scale((Vec3f *)&normal, &offset, PATH_WIDTH(g_road_nodes[node].left_width) * (f32)dir);
    }
    link = RR_linkAlloc();
    RR_instAddSign(link, SIGN_KIND_START);
    RR_eulerToQuat(&rot, &link->rot);
    RR_vec3Add(&pos, &offset, &link->pos);
    RR_objInit(&obj);
    obj.x = link->pos.x * 4.0f;
    obj.y = link->pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, link->pos.x, link->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    link->pos.z = obj.z * 0.25f;
    if (t > 0.5f) {
        RR_vec3Scale((Vec3f *)&normal, &offset, g_road_nodes[node + dir * 2].right_width * 0.15f * (f32)dir);
    } else {
        RR_vec3Scale((Vec3f *)&normal, &offset, PATH_WIDTH(g_road_nodes[node].right_width) * (f32)dir);
    }
    link = RR_linkAlloc();
    RR_instAddSign(link, SIGN_KIND_START);
    RR_vec3Sub(&pos, &offset, &link->pos);
    RR_objInit(&obj);
    obj.x = link->pos.x * 4.0f;
    obj.y = link->pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, link->pos.x, link->pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    link->pos.z = obj.z * 0.25f;
    RR_eulerToQuat(&rot, &link->rot);
}

// The kind of turn (TURN_KIND_...) for an angle in radians (< 0: right): straight up to 15 degrees, then a turn up to
// 55, a sharp one up to 110, and back beyond that. It is also the arrow's sprite.
s32 RR_turnKind(f32 angle) {
    if (fabsf(angle) < TURN_ANGLE_STRAIGHT) {
        return TURN_KIND_STRAIGHT;
    }
    if (angle < 0.0f) {
        if (angle > -TURN_ANGLE_NORMAL) {
            return TURN_KIND_RIGHT;
        }
        if (angle > -TURN_ANGLE_SHARP) {
            return TURN_KIND_RIGHT_SHARP;
        }
        return TURN_KIND_BACK;
    }
    if (angle < TURN_ANGLE_NORMAL) {
        return TURN_KIND_LEFT;
    }
    if (angle < TURN_ANGLE_SHARP) {
        return TURN_KIND_LEFT_SHARP;
    }
    return TURN_KIND_BACK;
}

// Notes a junction of the route in s_turn_dist, s_turn_angle and s_turn_kind: dist along the route, and which way to
// turn from heading from to heading to, given the headings of the side_count roads not taken.
// The kind goes by the angle (RR_turnKind), then by the other roads. With one of them, "back" becomes a sharp turn
// away from it, and "straight" a slight one if it is on the other side; between two of them it is always "straight".
void RR_turnAdd(f32 dist, f32 from, f32 to, s32 side_count, f32 *side_headings) {
    f32 side_min;           // how far the roads not taken turn: the one furthest right and the one furthest left
    f32 side_max;

    s_turn_dist[s_turn_count] = dist;
    s_turn_angle[s_turn_count] = RR_angleDiff(to, from);
    s_turn_kind[s_turn_count] = RR_turnKind(s_turn_angle[s_turn_count]);
    if (side_count == 1) {
        side_min = side_max = RR_angleDiff(side_headings[0], from);
        if (s_turn_angle[s_turn_count] < side_min) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_BACK) {
                s_turn_kind[s_turn_count] = TURN_KIND_RIGHT_SHARP;
            }
        } else if (s_turn_angle[s_turn_count] > side_min) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_BACK) {
                s_turn_kind[s_turn_count] = TURN_KIND_LEFT_SHARP;
            }
        }
        if (s_turn_angle[s_turn_count] < 0.0f && side_min > 0.0f) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_STRAIGHT) {
                s_turn_kind[s_turn_count] = TURN_KIND_RIGHT;
            }
        }
        if (s_turn_angle[s_turn_count] > 0.0f && side_min < 0.0f) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_STRAIGHT) {
                s_turn_kind[s_turn_count] = TURN_KIND_LEFT;
            }
        }
    } else if (side_count == 2) {
        side_min = RR_angleDiff(side_headings[0], from);
        side_max = RR_angleDiff(side_headings[1], from);
        if (side_min > side_max) {
            RR_swapF(&side_min, &side_max);
        }
        if (s_turn_angle[s_turn_count] < side_min) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_BACK) {
                s_turn_kind[s_turn_count] = TURN_KIND_RIGHT_SHARP;
            }
        } else if (s_turn_angle[s_turn_count] > side_max) {
            if (s_turn_kind[s_turn_count] == TURN_KIND_BACK) {
                s_turn_kind[s_turn_count] = TURN_KIND_LEFT_SHARP;
            }
        } else if (s_turn_kind[s_turn_count] != TURN_KIND_STRAIGHT) {
            s_turn_kind[s_turn_count] = TURN_KIND_STRAIGHT;
        }
    }
    s_turn_count++;
}

// Goes through the road network from pos to (to_road, to_node, t), notes the turn at every junction (RR_turnAdd) and
// puts up the signs at the start, the finish and the side roads.
// Follows the route curve by curve like RR_roadPosMove. At a junction it takes the headings at both ends of the first
// curve after it and the headings of the other roads there. A way over a crossing is a road of its own with a junction
// at either end; the second one is skipped (inferred). pos is brought up to date. When start and finish are on the
// same node, as in the circuits, it stops at once: they get no turn signs.
void RR_routeFindTurns(Route *route, RoadPos *pos, s32 to_road, s32 to_node, f32 t) {
    Vec2f tangent;
    s32 nodes_passed = 0;
    f32 side_headings[2] = {-999.0f, -999.0f};
    Vec3f place;
    s32 junction_node;
    s32 skip = 0;
    f32 dist = 0.0f;
    f32 passed_dist = 0.0f;
    s32 node = pos->node;
    s32 road = pos->road;
    f32 node_length = pos->node_length;
    s32 dir = pos->dir;
    f32 heading;
    f32 heading_end;
    Junction *junction;
    s32 side_node;
    s32 side_dir;
    s32 side_road;
    s32 side_count;
    s32 i;

    dist -= pos->t * node_length;
    s_turn_count = 0;
    if (g_race.reverse) {
        RR_vec2Copy((Vec2f *)&route->finish, (Vec2f *)&place);
        place.z = RR_angleWrap(route->finish.z + PI);
    } else {
        RR_vec2Copy((Vec2f *)&route->start, (Vec2f *)&place);
        place.z = route->start.z;
    }
    RR_startMarkersAdd(node, dir, RR_roadNodeT(&place, node, dir));
    while (road != to_road || node != to_node) {
        dist += node_length;
        passed_dist += node_length;
        if (dir < 0) {
            // against the road's direction
            node -= 2;
            junction_node = node;
            if (g_road_nodes[node].type == PATH_NODE_ROAD_START) {
                junction = (Junction *)&g_road_nodes[node - 1];
                if (g_race.reverse) {
                    road = RR_junctionNextReverse(route, RR_roadOfNode(node), junction);
                } else {
                    road = RR_junctionNext(route, pos->step, junction);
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
                    node_length = RR_bezier2LengthRough(ROAD_CURVE(node, dir));
                    pos->step++;
                    if (skip) {
                        skip ^= 1;
                        continue;
                    }
                    RR_bezier2Tangent(ROAD_CURVE(node, dir), &tangent, 0.0f);
                    heading = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x)) + PI / 2.0f);
                    RR_bezier2Tangent(ROAD_CURVE(node, dir), &tangent, 1.0f);
                    heading_end = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x)) + PI / 2.0f);
                    // the other roads of the junction
                    side_count = 0;
                    for (i = 0; i < JUNCTION_ROAD_COUNT; i++) {
                        side_road = junction->road[i];
                        if (side_road == -1) {
                            break;
                        }
                        side_node = g_road_ends[side_road];
                        if (side_node != node && side_node != junction_node) {
                            side_dir = -1;
                            if (!(side_road & 1)) {
                                side_dir = 1;
                            }
                            RR_bezier2Tangent(ROAD_CURVE(side_node, side_dir), &tangent, 1.0f);
                            side_headings[side_count++] =
                                RR_angleWrap(RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x)) + PI / 2.0f);
                            RR_sideRoadMarkersAdd(side_node, side_dir, heading_end);
                        }
                    }
                    RR_turnAdd(dist, heading, heading_end, side_count, side_headings);
                    skip ^= 1;
                }
            } else {
                node_length = RR_bezier2LengthRough(ROAD_CURVE(node, dir));
            }
        } else {
            // the same along the road's direction
            node += 2;
            junction_node = node;
            if (g_road_nodes[node].type == PATH_NODE_ROAD_END) {
                junction = (Junction *)&g_road_nodes[node + 1];
                if (g_race.reverse) {
                    road = RR_junctionNextReverse(route, RR_roadOfNode(node) + 1, junction);
                } else {
                    road = RR_junctionNext(route, pos->step, junction);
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
                    pos->step++;
                    node_length = RR_bezier2LengthRough(ROAD_CURVE(node, dir));
                    if (skip) {
                        skip ^= 1;
                        continue;
                    }
                    RR_bezier2Tangent(ROAD_CURVE(node, dir), &tangent, 0.0f);
                    heading = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x)) + PI / 2.0f);
                    RR_bezier2Tangent(ROAD_CURVE(node, dir), &tangent, 1.0f);
                    heading_end = RR_angleWrap(RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x)) + PI / 2.0f);
                    // the other roads of the junction
                    side_count = 0;
                    for (i = 0; i < JUNCTION_ROAD_COUNT; i++) {
                        side_road = junction->road[i];
                        if (side_road == -1) {
                            break;
                        }
                        side_node = g_road_ends[side_road];
                        if (side_node != node && side_node != junction_node) {
                            side_dir = -1;
                            if (!(side_road & 1)) {
                                side_dir = 1;
                            }
                            RR_bezier2Tangent(ROAD_CURVE(side_node, side_dir), &tangent, 1.0f);
                            side_headings[side_count++] =
                                RR_angleWrap(RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x)) + PI / 2.0f);
                            RR_sideRoadMarkersAdd(side_node, side_dir, heading_end);
                        }
                    }
                    RR_turnAdd(dist, heading, heading_end, side_count, side_headings);
                    skip ^= 1;
                }
            } else {
                node_length = RR_bezier2LengthRough(ROAD_CURVE(node, dir));
            }
        }
        nodes_passed++;
    }
    dist += t * node_length;
    if (nodes_passed >= 2) {
        pos->long_moves += dist;
    }
    pos->road = road;
    pos->node = node;
    pos->dir = dir;
    pos->node_length = node_length;
    pos->t = t;
    pos->node_dist += passed_dist;
    RR_finishMarkersAdd(node, dir, t);
}

// Goes along the whole route to note its junctions and put up the signs, while the race loads.
// Finds the route's start and finish in the network, sets a RoadPos to the start and calls RR_routeFindTurns. race is
// only filled in to hold the finish.
void RR_routeTurnsBuild(Route *route) {
    RaceState race;
    RoadPos pos;
    Vec3f place;
    s32 reverse = g_race.reverse;

    race.route = route;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&race.route->start, (Vec2f *)&place);
        place.z = RR_angleWrap(race.route->start.z + PI);
        race.end = RR_roadNodeNearest(&place, &race.finish_dir);
        race.finish_t = RR_roadNodeT(&place, race.end, race.finish_dir);
    } else {
        race.end = RR_roadNodeNearest(&race.route->finish, &race.finish_dir);
        race.finish_t = RR_roadNodeT(&race.route->finish, race.end, race.finish_dir);
    }
    race.time = 0.0f;
    race.over_time = 0.0f;
    race.is_over = 0;
    race.racers_left = 0;
    race.players_left = 0;
    race.finished = 0;
    race.cops_finished = 0;
    race.path_length = 0.0f;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&race.route->finish, (Vec2f *)&place);
        place.z = RR_angleWrap(race.route->finish.z + PI);
    } else {
        RR_vec2Copy((Vec2f *)&race.route->start, (Vec2f *)&place);
        place.z = race.route->start.z;
    }
    pos.node = RR_roadNodeNearest(&place, &pos.dir);
    pos.road = RR_roadOfNode(pos.node);
    pos.t = 0.0f;
    pos.node_dist = 0.0f;
    pos.long_moves = 0.0f;
    pos.nearest = NULL;
    pos.ahead_gap = 0.0f;
    pos.ahead = NULL;
    pos.behind_gap = 0.0f;
    pos.behind = NULL;
    pos.nearest_gap = FLT_MAX;
    pos.step = 0;
    pos.node_length = RR_bezier2LengthRough(ROAD_CURVE(pos.node, pos.dir));
    RR_routeFindTurns(race.route, &pos, RR_roadOfNode(race.end), race.end, race.finish_t);
}

// Resets a racer's or vehicle's standing to the start of the path: node 0, t 0, lap 0, not finished, wrecked or
// busted, nothing skipped, and nobody near (gaps FLT_MAX).
void RR_racerInfoReset(RacerInfo *info) {
    info->cop_finished = 0;
    info->finished = 0;
    info->wrecked = 0;
    info->busted = 0;
    info->node = 0;
    info->t = 0.0f;
    info->lap = 0;
    info->node_length = RR_bezier2LengthRough(NODE_CURVE(g_path_nodes, 0));
    info->node_dist = 0.0f;
    info->long_moves = 0.0f;
    info->off_track = 0;
    info->off_track_gain = 0.0f;
    info->skipped = 0.0f;
    info->off_track_ridden = -1.0f;
    info->ahead = NULL;
    info->behind = NULL;
    info->nearest = NULL;
    info->ahead_gap = FLT_MAX;
    info->behind_gap = FLT_MAX;
    info->nearest_gap = FLT_MAX;
    info->pose_time = 0.0f;
}

// How far a racer has got in the race, laps included: the distance of its node plus its part of that curve plus lap *
// lap_length; 0 when busted or wrecked.
// Past the finish of the path it steps the lap up and takes the lap's length off node_dist. In a deathmatch that is a
// point instead of a lap, and without a finish laps aren't counted. See ORIGINAL BUG below.
f32 RR_racerInfoDist(RacerInfo *info) {
    RacerInfo unused_info;  // UNUSED: reset below, never read
    f32 dist = info->node_dist + RR_clampF(info->t, 0.0f, 1.0f) * info->node_length;

    if (info->busted || info->wrecked) {
        return 0.0f;
    }
    if (dist > g_race.path_length) {
        // ORIGINAL BUG (likely): this resets a local that nothing reads. No effect, because the lines below do all
        // that a new lap needs. Probably left over from an earlier way to start a lap.
        RR_racerInfoReset(&unused_info);
        info->node_dist -= g_race.lap_length;
        info->lap++;
        if (g_race_setup.mode == GAME_MODE_DEATHMATCH) {
            info->lap = 0;
            info->score++;
        } else if (g_race.has_finish == 0) {
            info->lap = 0;
        }
        dist = info->node_dist + RR_clampF(info->t, 0.0f, 1.0f) * info->node_length;
    }
    return dist + info->lap * g_race.lap_length;
}

// Puts a racer back on the road, dist (+ range) further along the route than it is now: after a crash, or when it has
// fallen far behind.
// Not past the finish, nor past a racer ahead (unless keep; a computer rider may pass others after 6 s), nor close to
// traffic or at a junction, except when it has waited more than 6.5 s; never on nodes that forbid it, unless it is at
// the finish or in a circuit. It then loads the world there if needed and resets rider, bike, path and, for a player,
// the camera. The speed is by its place, at least 6.8 m/s, else no more than sqrt(gravity * radius) for the bend there
// or than the racer ahead.
// One racer a frame (g_can_put_back). Returns 1 if it was done, else 0. See the ORIGINAL BUG marks below.
s32 RR_racerPutBack(Racer *racer, f32 dist, f32 range, u16 keep) {
    Vec3f look_angles;
    Vec3f eye_angles;
    Vec2f out;
    Vec2f pos;
    Vec2f tangent;
    s32 node;
    f32 t;
    PathPos *path = racer->path;
    Bike *bike = racer->bike;
    Rider *rider = racer->rider;
    RacerStatus *status = racer->status;
    RacerInfo *info = racer->info;
    f32 speed = 200.0f;
    f32 put_back_speed = RR_racerPutBackSpeed(racer);
    s32 check = 1;          // look for traffic and nodes that forbid it
    s32 late = 0;           // more than 6 s since the crash: may pass computer riders
    s32 force = 0;          // more than 6.5 s: no matter what is there
    f32 node_start;         // of the racer's node: distance in the race; dist and the others count from there
    f32 min_dist;
    f32 behind_dist;        // short of the racer ahead
    f32 yaw;
    Racer *ahead;
    Traffic *traffic;
    PathNode *from_node;
    PathNode *to_node;
    PathNode *mid_node;
    f32 roll;
    s32 i;

    if (info->busted || info->wrecked) {
        return 0;
    }
    if (!g_can_put_back) {
        return 0;
    }
    node_start = g_race_order[info->order].dist - RR_clampF(info->t, 0.0f, 1.0f) * info->node_length;
    if (bike->crash_timer > 6.0f) {
        late = 1;
        if (bike->crash_timer > 6.5f) {
            force = 1;
        }
    }
    min_dist = RR_clampF(info->t, 0.0f, 1.0f) * info->node_length + range;
    dist += min_dist;
    if (node_start + dist > g_race.finish_dist - s_put_back_finish_gap) {
        dist = g_race.finish_dist - s_put_back_finish_gap - node_start;
        if (dist < min_dist) {
            dist = min_dist;
        }
        check = 0;
    }

    // the next racer ahead that it would pass
    behind_dist = dist;
    if ((s32)g_player_count >= 2) {
        for (i = info->order - 1; i >= 0; i--) {
            ahead = g_race_order[i].racer;
            if (!ahead->is_cpu || racer->is_cpu) {
                if (g_race_order[i].dist - s_put_back_racer_gap < node_start + dist && !ahead->bike->tumbling) {
                    if (fabsf(ahead->status->offset) < 8.0f) {
                        speed = ahead->bike->body.speed;
                    }
                    behind_dist = g_race_order[i].dist - s_put_back_racer_gap - node_start;
                    break;
                }
            }
        }
    } else {
        for (i = info->order - 1; i >= 0; i--) {
            ahead = g_race_order[i].racer;
            if (!ahead->is_cpu || !late) {
                if (g_race_order[i].dist - s_put_back_racer_gap < node_start + dist && !ahead->bike->tumbling) {
                    speed = ahead->bike->body.speed;
                    behind_dist = g_race_order[i].dist - s_put_back_racer_gap - node_start;
                    break;
                }
            }
        }
    }
    if (!keep) {
        dist = behind_dist;
    }
    if (dist < min_dist) {
        dist = min_dist;
    }
    if (!g_race.has_finish) {
        dist = min_dist;
    }

    // is there room?
    // ORIGINAL BUG: order is never that high, so the racer behind isn't looked at, and one can be put down right in
    // front of him. info->order < g_racer_count - 1 was meant.
    if (check && !force) {
        if (info->order > (s32)g_racer_count - 1) {
            if (node_start + dist < g_race_order[info->order + 1].dist +
                                  g_race_order[info->order + 1].racer->bike->body.speed * 0.75f + 4.0f) {
                return 0;
            }
        }
        for (i = g_traffic_count - 1; i >= 0; i--) {
            traffic = g_traffic_order[i];
            if (traffic->dist > node_start + dist + put_back_speed * 0.75f) {
                break;
            }
            if (traffic->drive_mode == DRIVE_MODE_OVERTAKE) {
                if (node_start + dist < traffic->dist + traffic->body.speed * 0.75f
                    && node_start + dist > traffic->dist - 18.0f) {
                    return 0;
                }
            } else if (node_start + dist < traffic->dist + 18.0f && node_start + dist > traffic->dist - 18.0f) {
                return 0;
            }
        }
    }
    RR_racerInfoPlaceAt(dist, g_path_nodes, info, &node, &t);
    if (g_race.is_circuit) {
        check = 0;
    }
    if (check && !force && g_path_nodes[node + 2].type != PATH_NODE_POINT
        && g_path_nodes[node].type != PATH_NODE_POINT) {
        return 0;
    }
    if (check && (g_path_nodes[node + 1].flags & PATH_NODE_FLAG_NO_PLACING)) {
        return 0;
    }
    from_node = &g_path_nodes[node];
    to_node = &g_path_nodes[node + 2];
    mid_node = &g_path_nodes[node + 1];
    RR_bezier2Point(&from_node->pos, &to_node->pos, &mid_node->pos, &pos, t);
    if (racer->view >= 0) {
        if (g_grid_cells[GRID_CELL_AT(pos)].type != LOAD_STATE_LOADED) {
            if (!g_cells_load_ran[racer->view]) {
                RR_worldLoadAround(racer->view, pos.x, pos.y, 1, 1);
            } else {
                g_cells_load_skip[racer->view] = 1;
            }
        }
    }

    // back on the bike, no faster than the bend there allows or the racer ahead goes
    g_can_put_back = 0;
    // ORIGINAL BUG: RR_bezier2Radius gives 0 for a straight, so on one the limit is 0 instead of none: the racer is
    // put back at only 6.8 m/s, whatever its place. Few curves are that straight.
    speed = RR_minF(sqrtf(g_physics.gravity *
                          fabsf(RR_bezier2Radius(&from_node->pos, &to_node->pos, &mid_node->pos,
                                                 RR_bezier2ExtremeT(&from_node->pos, &to_node->pos, &mid_node->pos)))),
                    speed);
    RR_racerInfoAdvance(g_path_nodes, info, node, t);
    g_race_order[info->order].dist = RR_racerInfoDist(info);
    info->off_track = 0;
    info->off_track_ridden = -1.0f;
    info->off_track_gain = 0.0f;
    RR_bezier2Tangent(&from_node->pos, &to_node->pos, &mid_node->pos, &tangent, t);
    RR_riderReset(rider);
    RR_bikeReset(bike);
    yaw = RR_angleWrap(RR_atan2Fast(tangent.y, tangent.x));
    RR_bikePlace(bike, &pos, yaw, RR_maxF(6.8f, RR_minF(put_back_speed, speed)));
    RR_bikeRiderGetOn(bike, rider);
    if (racer->is_cpu) {
        RR_cpuReset(racer);
    }
    RR_racerPathReset(racer);
    status->node = info->node;
    path->seg = RR_pathSegOfNode(racer, info->node);
    RR_pathCross(racer, (Vec2f *)&bike->body.pos, &path->seg, &path->offset, &path->t, &out, &path->normal);
    // a player's camera behind him
    if (racer->view >= 0) {
        eye_angles.x = 0.0f;
        eye_angles.y = bike->terrain_pitch + eye_angles.x;
        roll = eye_angles.x;
        eye_angles.z = RR_angleWrap(yaw + PI);
        RR_eulerToQuat(&eye_angles, &g_camera_eye_rots[racer->view]);
        look_angles.x = roll;
        look_angles.y = bike->terrain_pitch + roll;
        look_angles.z = yaw;
        RR_eulerToQuat(&look_angles, &g_camera_look_rots[racer->view]);
        if (g_attract_camera >= 0) {
            g_camera_mode[racer->view] = g_attract_camera_modes[g_attract_camera];
        } else {
            g_camera_mode[racer->view] = CAMERA_MODE_FOLLOW;
        }
        g_camera_raise[racer->view] = 0.0f;
        g_camera_back_scales[racer->view] = 1.0f;
    }
    return 1;
}

// The length of a route along the roads, for the menus and before a race is loaded; also makes it g_race.route.
// Loads the road network if needed, finds start and finish in it and adds up the way between them (RR_roadPosMove).
// For a circuit, whose start and finish are on the same node, only the bit up to the finish counts. See ORIGINAL BUG
// below.
f32 RR_routeLength(Route *route) {
    RaceState race;
    RoadPos pos;
    Vec3f place;
    s32 reverse = 0;
    s32 loaded = 0;

    race.route = route;
    if (g_road_nodes == NULL) {
        RR_trackRoadsLoad();
    }
    g_race.route = route;
    g_race.reverse = 0;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&race.route->start, (Vec2f *)&place);
        place.z = RR_angleWrap(race.route->start.z + PI);
        race.end = RR_roadNodeNearest(&place, &race.finish_dir);
        race.finish_t = RR_roadNodeT(&place, race.end, race.finish_dir);
    } else {
        race.end = RR_roadNodeNearest(&race.route->finish, &race.finish_dir);
        race.finish_t = RR_roadNodeT(&race.route->finish, race.end, race.finish_dir);
    }
    race.time = 0.0f;
    race.over_time = 0.0f;
    race.is_circuit = 0;
    race.is_over = 0;
    race.has_score = 0;
    race.racers_left = 0;
    race.players_left = 0;
    race.finished = 0;
    race.cops_finished = 0;
    race.path_length = 0.0f;
    if (reverse) {
        RR_vec2Copy((Vec2f *)&race.route->finish, (Vec2f *)&place);
        place.z = RR_angleWrap(race.route->finish.z + PI);
        pos.node = RR_roadNodeNearest(&place, &pos.dir);
    } else {
        pos.node = RR_roadNodeNearest(&race.route->start, &pos.dir);
    }
    pos.road = RR_roadOfNode(pos.node);
    pos.t = 0.0f;
    pos.node_dist = 0.0f;
    pos.long_moves = 0.0f;
    pos.nearest = NULL;
    pos.ahead = NULL;
    pos.behind = NULL;
    pos.step = 0;
    pos.nearest_gap = FLT_MAX;
    pos.ahead_gap = FLT_MAX;
    pos.behind_gap = FLT_MAX;
    pos.node_length = RR_bezier2LengthRough(ROAD_CURVE(pos.node, pos.dir));
    race.path_length = RR_roadPosMove(race.route, &pos, RR_roadOfNode(race.end), race.end, race.finish_t);
    // ORIGINAL BUG: loaded is never set, so the road network loaded above is never freed here. It stays in the texture
    // heap (0x10400 bytes) until a race has been loaded. loaded = 1 after RR_trackRoadsLoad was meant.
    if (loaded) {
        RR_trackRoadsFree();
    }
    return race.path_length;
}

// The distance along the path from its start to a node and t: a fresh RacerInfo is moved there from node 0.
// Inferred: race, from the frame size and a store to its path_length (as in RR_routeLength).
f32 RR_pathDistance(PathNode *nodes, s32 node, f32 t) {
    RaceState race;
    RacerInfo info;

    RR_racerInfoReset(&info);
    info.node = 0;
    info.t = 0.0f;
    info.node_dist = 0.0f;
    info.node_length = RR_bezier2LengthRough(NODE_CURVE(nodes, 0));
    race.path_length = RR_racerInfoMove(nodes, &info, node, t);
    return race.path_length;
}

// Takes the routes from the loaded file, once at start-up: g_routes points at the first, s_route_count gets their
// number.
void RR_routesInit(RouteList *list) {
    s32 *count = &list->count;

    s_route_count = *count;
    g_routes = list->routes;
}

// Takes a random obstacle (never the first) out of a list of n, to make room for a new one: the one after a random
// entry is unlinked and freed. Returns 1 if it did, 0 if not. See ORIGINAL BUG below.
s32 RR_obstacleRemoveRandom(Obstacle *list, s32 n) {
    // ORIGINAL BUG (likely): this can pick the last entry, which has none after it, and then nothing is removed. The
    // second time that happens the pool is empty and RR_obstaclesBuild gives up: the rest of the way has no obstacles
    // for the computer riders to avoid. RR_randI(n - 1) was probably meant.
    s32 skip = RR_randI(n);
    Obstacle *prev = list;
    Obstacle *removed;
    Obstacle *next;
    s32 i;

    if (prev == NULL) {
        return 0;
    }
    for (i = 0; i < skip; i++) {
        prev = prev->next;
    }
    removed = prev->next;
    if (removed != NULL) {
        next = removed->next;
        RR_obstacleFree(removed);
        prev->next = next;
        return 1;
    }
    return 0;
}

// Files a roadside object into the list of obstacles that computer riders avoid, sorted by distance (dist), unless it
// is there already at the same place.
// When the pool is nearly full a random one makes room. Copies place, radius, height and kind. Returns 0 when there is
// no room, else 1.
s32 RR_obstacleAdd(SceneryItem *item, f32 dist) {
    Obstacle *obstacle;
    Obstacle *prev;
    Obstacle *next;

    if (s_obstacle_count >= OBSTACLE_POOL_SIZE - 1) {
        if (RR_obstacleRemoveRandom(g_obstacles, s_obstacle_count)) {
            s_obstacle_count--;
        }
    }
    obstacle = RR_obstacleAlloc();
    s_obstacles_wanted++;
    if (obstacle == NULL) {
        return 0;
    }
    RR_vec3Copy(&item->pos, &obstacle->pos);
    obstacle->radius = item->radius;
    obstacle->height = item->height;
    obstacle->kind = item->kind;
    obstacle->unused_tag = item->unused_tag;
    obstacle->dist = dist;
    s_obstacle_count++;
    if (g_obstacles == NULL) {
        g_obstacles = obstacle;
        obstacle->next = NULL;
        return 1;
    }
    prev = g_obstacles;
    if (dist < prev->dist) {
        g_obstacles = obstacle;
        obstacle->next = prev;
        return 1;
    }
    while (prev->next != NULL) {
        next = prev->next;
        if (obstacle->dist < next->dist) {
            if (obstacle->pos.x == prev->pos.x && obstacle->pos.y == prev->pos.y) {
                RR_obstacleFree(obstacle);
                s_obstacle_count--;
                s_obstacles_wanted--;
                return 1;
            }
            obstacle->next = next;
            prev->next = obstacle;
            return 1;
        }
        if (obstacle->dist == next->dist) {
            if (obstacle->pos.x == next->pos.x && obstacle->pos.y == next->pos.y) {
                RR_obstacleFree(obstacle);
                s_obstacle_count--;
                s_obstacles_wanted--;
                return 1;
            }
            if (obstacle->pos.x == prev->pos.x && obstacle->pos.y == prev->pos.y) {
                RR_obstacleFree(obstacle);
                s_obstacle_count--;
                s_obstacles_wanted--;
                return 1;
            }
            obstacle->next = next;
            prev->next = obstacle;
            return 1;
        }
        prev = next;
    }
    prev->next = obstacle;
    obstacle->next = NULL;
    return 1;
}

// Lists the roadside objects that stand on the road or its edges, in the cells the path goes through, while the race
// loads (g_obstacles, for RR_cpuAvoidTraffic).
// For each new cell along the path it loads the world there and goes through its 8 x 8 lists of objects, but for the
// trucks; one whose edge reaches the road or the inner band of its shoulder is filed by its distance along the path.
// For paths over 10000 the shoulders count half or less, the longer the less. Their outer band is multiplied by 0:
// probably switched off on purpose. Stops when the pool is full.
void RR_obstaclesBuild(void) {
    Vec2f dir;
    Vec2f out;
    RacerInfo info;
    s32 node = 0;
    f32 dist;
    f32 t;
    s32 last_cell = -1;
    s32 cell;
    s32 i;
    s32 sub_x;
    s32 sub_y;
    s32 sub_cell;
    s32 j;
    f32 shoulder_scale;
    SceneryBlock *block;
    SceneryList *list;
    SceneryItem *item;
    u16 *list_offset;
    u16 *item_offset;

    RR_obstaclePoolInit();
    g_obstacles = NULL;
    s_obstacle_count = 0;
    s_obstacles_wanted = 0;
    if (g_race.path_length > 10000.0f) {
        shoulder_scale = 10000.0f / g_race.path_length * 0.5f;
    } else {
        shoulder_scale = 1.0f;
    }
    for (i = 0; i < g_path_node_count - 2; i += 2) {
        cell = GRID_CELL_AT(g_path_nodes[i].pos);
        if (cell != last_cell) {
            last_cell = cell;
            if (g_grid_cells[cell].type != LOAD_STATE_LOADED) {
                RR_worldReset(1);
                RR_worldLoadAround(0, g_path_nodes[i].pos.x, g_path_nodes[i].pos.y, 0, 1);
            }
            // a cell has 8 x 8 lists of objects; what refers to a list or an object is its distance in bytes
            for (sub_x = 0; sub_x < 8; sub_x++) {
                for (sub_y = 0; sub_y < 8; sub_y++) {
                    sub_cell = sub_x * 8 + sub_y;
                    block = g_scenery_cells[cell].data;
                    if (block != NULL) {
                        list_offset = block->lists;
                        list_offset += sub_cell;
                        if (*list_offset != 0) {
                            list = (SceneryList *)((u8 *)list_offset + *list_offset);
                            item_offset = list->items;
                            for (j = 0; j < list->count; j++, item_offset++) {
                                item = (SceneryItem *)((u8 *)item_offset - *item_offset);
                                if (item->kind >= ROAD_OBJECT_TRUCK_FIRST && item->kind <= ROAD_OBJECT_TRUCK_LAST) {
                                    continue;
                                }
                                RR_bezier2Normal(NODE_CURVE(g_path_nodes, i), &dir, 0.0f);
                                if (i > 0) {
                                    node = i - 2;
                                } else {
                                    node = 0;
                                }
                                if (RR_pathNodesCrossFar((Vec2f *)&item->pos, &node, &dist, &t, &out, &dir)) {
                                    if (dist + item->radius
                                            > -(PATH_WIDTH(g_path_nodes[node].left_width)
                                                + shoulder_scale * PATH_INNER_BAND(g_path_nodes[node].left_shoulder)
                                                + PATH_OUTER_BAND(g_path_nodes[node].left_shoulder) * 0.0f)
                                        && dist - item->radius
                                            < PATH_WIDTH(g_path_nodes[node].right_width)
                                                + shoulder_scale * PATH_INNER_BAND(g_path_nodes[node].right_shoulder)
                                                + PATH_OUTER_BAND(g_path_nodes[node].right_shoulder) * 0.0f) {
                                        RR_racerInfoReset(&info);
                                        if (t > 0.0f && t < 1.0f) {
                                            if (!RR_obstacleAdd(item, RR_racerInfoMove(g_path_nodes, &info, node, t))) {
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

// Puts out the things to pick up that lie near the path (within 400), while the race loads, and counts them in
// g_pickup_count and g_pickup_max.
// Leaves out bananas in the Big Game before level 5, and the double and quad damage that a cheat already gives.
void RR_pickupsPlace(void) {
    Vec3f pos;
    Vec2f out;
    Vec2f dir;
    s32 node;
    f32 dist;
    f32 t;
    s32 i;
    s32 j;
    s32 wanted;

    for (i = 0; i < g_spawn_point_count; i++) {
        pos.x = g_spawn_points[i].pos.x;
        pos.y = g_spawn_points[i].pos.y;
        pos.z = g_spawn_points[i].pos.z;
        for (j = 0; j < g_path_node_count - 2; j += 2) {
            RR_bezier2Normal(NODE_CURVE(g_path_nodes, j), &dir, 0.0f);
            if (j > 0) {
                node = j - 2;
            } else {
                node = 0;
            }
            if (RR_pathNodesCrossFar((Vec2f *)&pos, &node, &dist, &t, &out, &dir)) {
                if (fabsf(dist) < 400.0f) {
                    wanted = 1;
                    if (g_spawn_points[i].kind == (f32)PICKUP_BANANA && g_state == GAME_STATE_LEVEL_LOAD) {
                        if (g_cur_level < LEVEL_5) {
                            wanted = 0;
                        }
                    }
                    if (g_cheats[CHEAT_QUAD_DAMAGE]) {
                        if (g_spawn_points[i].kind == (f32)PICKUP_DOUBLE_DAMAGE
                            || g_spawn_points[i].kind == (f32)PICKUP_QUAD_DAMAGE) {
                            wanted = 0;
                        }
                    } else if (g_cheats[CHEAT_DOUBLE_DAMAGE]) {
                        if (g_spawn_points[i].kind == (f32)PICKUP_DOUBLE_DAMAGE) {
                            wanted = 0;
                        }
                    }
                    if (wanted) {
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

// Works out which way a player off the track has to go to get back to it, for the arrow (s_way_angle of his view,
// radians from the rider's heading).
// Aims at the path 70 % of what he has ridden since he left it further on, in a circuit at most a fifth of the lap.
void RR_racerWayBack(Racer *racer) {
    Vec2f pos;
    s32 node;
    f32 t;
    f32 ahead = (racer->bike->odometer - racer->path->off_ridden) * 0.7f;

    if (g_race.is_circuit) {
        f32 max_ahead = g_race.path_length * 0.2f;
        if (ahead > max_ahead) {
            ahead = max_ahead;
        }
    }
    RR_racerInfoPlaceAt(racer->info->t * racer->info->node_length + ahead, g_path_nodes, racer->info, &node, &t);
    RR_bezier2Point(NODE_CURVE(g_path_nodes, node), &pos, t);
    s_way_angle[racer->view] = RR_angleDiff(
        RR_angleWrap(RR_atan2Fast(pos.y - racer->rider->body.pos.y, pos.x - racer->rider->body.pos.x)),
        racer->rider->body.euler.z);
}

// The same as RR_racerWayBack for a point 50 further along the path: which way the course goes from the rider's
// heading, into s_way_angle.
void RR_racerWayAhead(Racer *racer) {
    Vec2f pos;
    s32 node;
    f32 t;

    RR_racerInfoPlaceAt(racer->info->t * racer->info->node_length + 50.0f, g_path_nodes, racer->info, &node, &t);
    RR_bezier2Point(NODE_CURVE(g_path_nodes, node), &pos, t);
    s_way_angle[racer->view] = RR_angleDiff(
        RR_angleWrap(RR_atan2Fast(pos.y - racer->rider->body.pos.y, pos.x - racer->rider->body.pos.x)),
        racer->rider->body.euler.z);
}

// The arrow that the HUD shows a player (TURN_KIND_..., 0: none) and its colour in *r, *g, *b.
// Off the path or the track: the way back (s_way_angle), reddish. On it: the way to turn at the next junction, white
// and blinking twice a second, from 240 before it to 10 past it. None while the bike tumbles.
s32 RR_racerArrow(s32 racer_id, f32 *r, f32 *g, f32 *b) {
    Racer *racer = &g_racers[racer_id];
    RacerInfo *info = racer->info;
    f32 dist = g_race_order[info->order].dist;
    s32 i;

    if (racer->bike->tumbling) {
        return TURN_KIND_NONE;
    }
    if (racer->path->off_since >= 0.0f) {
        *r = 1.0f;
        *g = 0.5f;
        *b = 0.5f;
        return RR_turnKind(s_way_angle[racer->view]);
    }
    if (info->off_track) {
        *r = 1.0f;
        *g = 0.75f;
        *b = 0.75f;
        return RR_turnKind(s_way_angle[racer->view]);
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
    return TURN_KIND_NONE;
}
