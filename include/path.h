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
    u16 unk0;
    u16 flags;
    u8 unk4;
    u8 unk5;
    u8 unk6;
    u8 unk7;
    Vec2f pos;
} PathNode;

extern s32 D_800A21C4;      // segment count
extern PathSeg *D_800A21C8;
extern PathNode *D_800A6544;

typedef char PathSeg_size_check[(sizeof(PathSeg) == 0x50) ? 1 : -1];

#endif
