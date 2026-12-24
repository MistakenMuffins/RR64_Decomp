// The track's road network (0x8005A360 - 0x8005ABF4): loaded from the ROM while a race's path is
// built from it. A road is a run of nodes (g_road_nodes) between two ends (g_road_ends, two per road);
// the node past each end is a junction with the roads that can follow.
#include "common.h"
#include "ultra.h"
#include "ai/racer.h"
#include "ai/route.h"
#include "ai/track_roads.h"
#include "core/bezier2.h"
#include "core/heap.h"
#include "core/load.h"
#include "core/vec.h"

static s32 s_road_end_count = 0;
static s32 s_road_node_count = 0;
static f32 s_unused_800A4F08[3] = {-3402.0f, 1006.0f, -0.78f};    // perhaps a place and a heading

s16 *g_road_ends;
PathNode *g_road_nodes;
extern u8 s_track_roads_rom;    // cartridge address of the road network (scalar u8: see -G1 in tools/egcs_cc.sh)

// Loads the road network.
void RR_trackRoadsLoad(void) {
    TrackRoads *roads;
    s32 *count;             // stepped past each count: only matches that way

    if (g_track_roads == NULL) {
        RR_loadAlloc(&g_track_roads, HEAP_TEXTURES, 0x10400, (u32)&s_track_roads_rom);
    }
    roads = g_track_roads;
    count = &roads->end_count;
    s_road_end_count = *count++;
    g_road_ends = roads->ends;
    count = &roads->node_count;
    s_road_node_count = *count++;
    g_road_nodes = roads->nodes;
}

// Frees the road network.
void RR_trackRoadsFree(void) {
    if (g_track_roads != NULL) {
        RR_heapFree(HEAP_TEXTURES, g_track_roads);
        g_track_roads = NULL;
    }
    s_road_end_count = 0;
    g_road_ends = NULL;
    s_road_node_count = 0;
    g_road_nodes = NULL;
}

// The road a node is on (its first end), or -1.
s32 RR_roadOfNode(s32 node) {
    s32 i;

    for (i = 0; i < s_road_end_count; i += 2) {
        if (node >= g_road_ends[i] - 1 && node <= g_road_ends[i + 1] + 1) {
            return i;
        }
    }
    return -1;
}

// The road node nearest to a place (x, y and in z the heading). dir: 1 if it heads along the road, -1 if against
// it (then the node is the far end of the curve).
s32 RR_roadNodeNearest(Vec3f *place, s32 *dir) {
    Vec2f heading;
    Vec2f tangent;
    s32 found = 0;
    s32 node = 1;
    s32 i;
    f32 best_dist = 0.0f;
    f32 dist;

    heading.x = __cosf(place->z);
    heading.y = __sinf(place->z);
    for (i = 1; i < s_road_node_count; i++) {
        if (g_road_nodes[i].type == PATH_NODE_POINT || g_road_nodes[i].type == PATH_NODE_ROAD_START) {
            dist = RR_bezier2DistanceRough(NODE_CURVE(g_road_nodes, i), (Vec2f *)place);
            if (dist < best_dist || !found) {
                best_dist = dist;
                found = 1;
                RR_bezier2Tangent(NODE_CURVE(g_road_nodes, i), &tangent, 0.5f);
                if (RR_vec2Dot(&tangent, &heading) < 0.0f) {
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

// t (0 - 1) where the line through a place, square to its heading, crosses the road curve from node on
// in direction dir.
f32 RR_roadNodeT(Vec3f *place, s32 node, s32 dir) {
    Vec2f line_end;
    Vec2f out;
    f32 t;
    f32 dist;

    line_end.x = __sinf(place->z);
    line_end.y = -__cosf(place->z);
    RR_vec2Add(&line_end, (Vec2f *)place, &line_end);
    if (!RR_bezier2CrossLine(ROAD_CURVE(node, dir), &t, (Vec2f *)place, &line_end, &out, &dist)) {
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
f32 RR_pathNodeT(Vec3f *place, s32 node) {
    Vec2f line_end;
    Vec2f out;
    f32 t;
    f32 dist;

    line_end.x = __sinf(place->z);
    line_end.y = -__cosf(place->z);
    RR_vec2Add(&line_end, (Vec2f *)place, &line_end);
    if (!RR_bezier2CrossLine(NODE_CURVE(g_path_nodes, node), &t, (Vec2f *)place, &line_end, &out, &dist)) {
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

// 1 if heading points along the road at a node, -1 if against it. Nothing calls it.
// ROM quirk: at a control point road_dir is read without having been set.
s32 RR_roadDirAt(s32 node, Vec3f *heading) {
    Vec3f road_dir;

    if (g_road_nodes[node].type == PATH_NODE_POINT) {
        road_dir.x = g_road_nodes[node + 1].pos.x - g_road_nodes[node - 1].pos.x;
        road_dir.y = g_road_nodes[node + 1].pos.y - g_road_nodes[node - 1].pos.y;
        road_dir.z = 0.0f;
    } else if (g_road_nodes[node].type == PATH_NODE_ROAD_START) {
        return 1;
    } else if (g_road_nodes[node].type == PATH_NODE_ROAD_END) {
        return -1;
    }
    if (RR_vec3Dot(&road_dir, heading) < 0.0f) {
        return -1;
    }
    return 1;
}

// The road to take at a junction: the first one the route still has to pass (from step on), or
// just the first.
s32 RR_junctionNext(Route *route, s32 step, Junction *junction) {
    s32 i;

    for (; step < ROUTE_ROAD_COUNT; step++) {
        if (route->road[step] == ROUTE_ROAD_END) {
            break;
        }
        for (i = 0; i < JUNCTION_ROAD_COUNT; i++) {
            if (route->road[step] == junction->road[i]) {
                return route->road[step];
            }
        }
    }
    return junction->road[0];
}

// The road to take at a junction when the route is ridden backwards, coming from road end `end`:
// the other end of the road before it, or the road the route starts on.
s32 RR_junctionNextReverse(Route *route, s32 end, Junction *junction) {
    s32 dir;
    s32 i;
    s32 road;

    for (i = 1; i < ROUTE_ROAD_COUNT; i++) {
        if (route->road[i] == ROUTE_ROAD_END) {
            break;
        }
        if (route->road[i] == end) {
            road = route->road[i - 1];
            if (road & 1) {
                return road - 1;
            }
            return road + 1;
        }
    }
    road = RR_roadOfNode(RR_roadNodeNearest(&route->start, &dir));
    if (dir > 0) {
        road++;
    }
    for (i = 0; i < JUNCTION_ROAD_COUNT; i++) {
        if (junction->road[i] == road) {
            return road;
        }
    }
    return junction->road[0];
}

// Finds the path node nearest to a racer's rider again, from its last node on, and puts it in
// RacerStatus.node. -1 if there is none within 80 or he faces the other way.
s32 RR_racerFindNode(Racer *racer) {
    Vec3f pos;
    Vec2f path_dir;
    Vec2f offset;
    RacerStatus *status = racer->status;
    s32 start = racer->info->node;
    s32 nearest = -1;
    s32 found = 0;
    s32 i;
    s32 end;
    f32 best_dist = 80.0f;
    f32 dist;

    RR_vec3Copy(&racer->rider->body.pos, &pos);
    i = start;
    if (i < 2) {
        i = 2;
    }
    if (g_race.is_circuit) {
        end = g_race.end;
        if (i + 4 < end) {
            end = i + 4;
        }
    } else {
        end = g_race.end;
    }
    for (; i <= end; i += 2) {
        dist = RR_bezier2DistanceRough(NODE_CURVE(g_path_nodes, i), (Vec2f *)&pos);
        if (dist < best_dist) {
            best_dist = dist;
            nearest = i;
            found = 1;
        }
    }
    if (found) {
        path_dir.x = g_path_nodes[nearest + 1].pos.x - g_path_nodes[nearest - 1].pos.x;
        path_dir.y = g_path_nodes[nearest + 1].pos.y - g_path_nodes[nearest - 1].pos.y;
        offset.x = pos.x - g_path_nodes[nearest].pos.x;
        offset.y = pos.y - g_path_nodes[nearest].pos.y;
        if (RR_vec2Dot(&path_dir, &offset) < 0.0f) {
            nearest -= 2;
        }
        if (nearest < start) {
            nearest = start;
        }
        if (path_dir.x * racer->rider->body.axis_x.x + path_dir.y * racer->rider->body.axis_x.y < -0.15f) {
            return -1;
        }
        status->node = nearest;
        return nearest;
    }
    return -1;
}
