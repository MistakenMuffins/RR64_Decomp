#ifndef PATH_H
#define PATH_H

// The track path: Bezier segments built from the track nodes (path.c).
#include "common.h"

// One path segment: a quadratic Bezier from a to b with control point c.
typedef struct PathSeg {
    Vec2f a;
    Vec2f c;
    Vec2f b;
    s32 node;               // track node the segment starts at
    f32 unk1C;              // lowest t
    f32 unk20;              // highest t
    f32 unk24;              // t of the turning point
    f32 unk28;              // curvature
    Vec2f mid;              // point at unk24
    Vec3f normal;           // ground normal there
    f32 unk40;              // slope along the path: cosine
    f32 unk44;              // slope across it: sine
    f32 unk48;              // and cosine
    s32 flags;              // 1: sharp bend, 2/4: gentle run, by side
} PathSeg;

// A track node (0x10 bytes): widths left and right of the path (4, 5: units of 0.15; 6, 7: two
// outer bands, 5 bits in units of 0.3 and 3 bits in units of 1).
typedef struct PathNode {
    u8 type;                // 1, 4: road; 2, 3: a road's first and last node; 5: junction (Junction)
    u8 unk1;
    u16 flags;
    u8 unk4;
    u8 unk5;
    u8 unk6;
    u8 unk7;
    Vec2f pos;
} PathNode;

// A type 5 node: the roads that meet at the end of the road next to it.
typedef struct Junction {
    u8 type;
    u8 unk1;
    s16 road[4];            // indices in D_800D6840 (-1: none)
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
    u8 road[24];            // road ends (D_800D6840) in the order they are ridden to, ended by 0xFF
    Vec3f start;            // x, y and heading
    Vec3f finish;
} Route;

// All the races, as they are in the ROM.
typedef struct RouteList {
    s32 count;
    Route routes[1];
} RouteList;

extern s32 D_800A21C4;      // segment count
extern PathSeg *D_800A21C8;
extern s32 D_800A6540;      // node count
extern PathNode *D_800A6544;
extern s32 D_800A6520;      // route count
extern Route *D_800A6524;
extern RouteList *D_800B12D8;
extern s32 D_800A4F00;      // road end count
extern s32 D_800A4F04;      // road node count
extern s16 *D_800D6840;     // road ends
extern PathNode *D_800D6844;    // road nodes

typedef char PathSeg_size_check[(sizeof(PathSeg) == 0x50) ? 1 : -1];
typedef char PathNode_size_check[(sizeof(PathNode) == 0x10) ? 1 : -1];
typedef char Junction_size_check[(sizeof(Junction) == 0x10) ? 1 : -1];
typedef char Route_size_check[(sizeof(Route) == 0x4C) ? 1 : -1];

#endif
