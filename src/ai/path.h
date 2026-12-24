#ifndef PATH_H
#define PATH_H

// The track path: Bezier segments built from the track nodes (path.c).
#include "common.h"
#include "physics/bike.h"

#define ROUTE_ROAD_COUNT 24         // Route.road
#define JUNCTION_ROAD_COUNT 4       // Junction.road

// One path segment: a quadratic Bezier from a to b with control point c.
typedef struct PathSeg {
    Vec2f a;
    Vec2f c;
    Vec2f b;
    s32 node;               // UNUSED: track node the segment starts at (never read)
    f32 t_min;
    f32 t_max;
    f32 bend_t;             // t of the turning point
    f32 radius;             // of the bend there; the sign says which way
    Vec2f mid;              // point at bend_t
    Vec3f normal;           // ground normal there
    f32 slope_cos;          // slope along the path: cosine
    f32 bank_sin;           // slope across it: sine
    f32 bank_cos;           // UNUSED: and cosine (never read)
    s32 flags;              // UNUSED: PATH_SEG_FLAG_... (set, but never tested)
} PathSeg;

// A track node (0x10 bytes). The road's widths left and right of the path are in units of 0.15; each shoulder is
// two bands (PATH_SHOULDER_...), the inner one in units of 0.3 and the outer one in units of 1.
typedef struct PathNode {
    u8 type;                // PATH_NODE_...
    u8 lanes;               // lanes beyond the first each way (PATH_LANES_...)
    u16 flags;              // PATH_NODE_FLAG_...
    u8 left_width;
    u8 right_width;
    u8 left_shoulder;
    u8 right_shoulder;
    Vec2f pos;
} PathNode;

// A PATH_NODE_JUNCTION node: the roads that meet at the end of the road next to it.
typedef struct Junction {
    u8 type;  // the same byte as PathNode.type, and read as that
    u8 pad1;                // rubbish in the ROM
    s16 road[JUNCTION_ROAD_COUNT]; // indices in g_road_ends (-1: none)
    u8 padA[6];
} Junction;

// The road network of the whole track, as it is in the ROM (track_roads.c).
typedef struct TrackRoads {
    s32 end_count;
    s16 ends[512];          // two per road: its first and last node
    s32 node_count;
    PathNode nodes[1];
} TrackRoads;

// A race: its name and its way through the road network.
typedef struct Route {
    char name[0x18];
    u8 pad18[4];
    u8 road[ROUTE_ROAD_COUNT]; // road ends (g_road_ends) in the order they are ridden to, ended by ROUTE_ROAD_END
    Vec3f start;            // x, y and heading
    Vec3f finish;
} Route;

// All the races, as they are in the ROM.
typedef struct RouteList {
    s32 count;
    Route routes[1];
} RouteList;

// PathNode's widths in the game's units: the road's (left_width, right_width) and the two bands of a shoulder.
#define PATH_WIDTH(width) ((width) * 0.15f)
#define PATH_INNER_BAND(shoulder) (((shoulder) & PATH_SHOULDER_INNER_MASK) * 0.3f)
#define PATH_OUTER_BAND(shoulder) ((shoulder) >> PATH_SHOULDER_OUTER_SHIFT)

// A curve as the RR_bezier2 functions take it: start, end, control point.
#define NODE_CURVE(nodes, i) &(nodes)[i].pos, &(nodes)[(i) + 2].pos, &(nodes)[(i) + 1].pos
#define ROAD_CURVE(node, dir) \
    &g_road_nodes[node].pos, &g_road_nodes[(node) + (dir) * 2].pos, &g_road_nodes[(node) + (dir)].pos
#define SEG_CURVE(seg) &(seg)->a, &(seg)->b, &(seg)->c

typedef char PathSeg_size_check[(sizeof(PathSeg) == 0x50) ? 1 : -1];
typedef char PathNode_size_check[(sizeof(PathNode) == 0x10) ? 1 : -1];
typedef char Junction_size_check[(sizeof(Junction) == 0x10) ? 1 : -1];
typedef char Route_size_check[(sizeof(Route) == 0x4C) ? 1 : -1];

extern s32 g_path_seg_count;
extern PathSeg *g_path_segs;

void RR_pathBuild(void);
s32 RR_pathSegOfNode(Racer *racer, s32 node);
void RR_racerLeavePath(Racer *racer);

// Where the line through pos along dir crosses the path, looked for from *idx (or *node) on. Out: that segment (or
// node), the signed distance from pos to the path, t, the point (out) and the path's normal there (dir). They return
// 0 if there is no such place near by. The first works on the segments, the others on the nodes: CrossAhead not
// before the first curve, CrossBothWays also backwards, CrossFar over more curves (12 instead of 4).
s32 RR_pathCross(Racer *unused, Vec2f *pos, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
s32 RR_pathNodesCross(Vec2f *pos, s32 *node, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
s32 RR_pathNodesCrossAhead(Vec2f *pos, s32 *node, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
s32 RR_pathNodesCrossBothWays(Vec2f *pos, s32 *node, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
s32 RR_pathNodesCrossFar(Vec2f *pos, s32 *node, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);

#endif
