#ifndef PATH_H
#define PATH_H

// The track path: Bezier segments built from the track nodes (path.c).
#include "common.h"
#include "physics/bike.h"

// One path segment: a quadratic Bezier from a to b with control point c.
typedef struct PathSeg {
    Vec2f a;
    Vec2f c;
    Vec2f b;
    s32 node;               // track node the segment starts at
    f32 t_min;
    f32 t_max;
    f32 bend_t;             // t of the turning point
    f32 radius;             // of the bend there; the sign says which way
    Vec2f mid;              // point at bend_t
    Vec3f normal;           // ground normal there
    f32 slope_cos;          // slope along the path: cosine
    f32 bank_sin;           // slope across it: sine
    f32 bank_cos;           // and cosine
    s32 flags;              // 1: nearly straight, 2, 4: in a bend (which side the chord is on)
} PathSeg;

// A track node (0x10 bytes): widths left and right of the path (4, 5: units of 0.15; 6, 7: two
// outer bands, 5 bits in units of 0.3 and 3 bits in units of 1).
typedef struct PathNode {
    u8 type;                // 1, 4: road; 2, 3: a road's first and last node; 5: junction (Junction)
    u8 lanes;               // lanes beyond the first each way: bits 0 - 2 right, 3 - 5 left; 0x80: one more
    u16 flags;
    u8 left_width;
    u8 right_width;
    u8 left_shoulder;
    u8 right_shoulder;
    Vec2f pos;
} PathNode;

// A type 5 node: the roads that meet at the end of the road next to it.
typedef struct Junction {
    u8 type;
    u8 pad1;                // rubbish in the ROM
    s16 road[4];            // indices in g_road_ends (-1: none)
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
    u8 road[24];            // road ends (g_road_ends) in the order they are ridden to, ended by 0xFF
    Vec3f start;            // x, y and heading
    Vec3f finish;
} Route;

// All the races, as they are in the ROM.
typedef struct RouteList {
    s32 count;
    Route routes[1];
} RouteList;

typedef char PathSeg_size_check[(sizeof(PathSeg) == 0x50) ? 1 : -1];
typedef char PathNode_size_check[(sizeof(PathNode) == 0x10) ? 1 : -1];
typedef char Junction_size_check[(sizeof(Junction) == 0x10) ? 1 : -1];
typedef char Route_size_check[(sizeof(Route) == 0x4C) ? 1 : -1];

extern s32 g_path_seg_count;
extern PathSeg *g_path_segs;

void RR_pathBuild(void);
s32 RR_pathSegOfNode(Racer *r, s32 node);
void RR_racerLeavePath(Racer *r);

// Where the line from a point across the path meets it.
s32 RR_pathCross(Racer *unused, Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
s32 RR_pathNodesCross(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
s32 RR_pathNodesCrossAhead(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
s32 RR_pathNodesCrossBothWays(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);
s32 RR_pathNodesCrossFar(Vec2f *p, s32 *idx, f32 *dist, f32 *t, Vec2f *out, Vec2f *dir);

#endif
