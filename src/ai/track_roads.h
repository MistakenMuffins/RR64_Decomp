#ifndef TRACK_ROADS_H
#define TRACK_ROADS_H

// The road network of the whole track, as it is in the ROM (track_roads.c).
#include "common.h"
#include "ai/path.h"

extern s16 *g_road_ends;    // two per road: its first and last node
extern PathNode *g_road_nodes;

void RR_trackRoadsLoad(void);
void RR_trackRoadsFree(void);
s32 RR_roadOfNode(s32 node);
s32 RR_roadNodeNearest(Vec3f *p, s32 *dir);
f32 RR_roadNodeT(Vec3f *p, s32 node, s32 dir);  // t of the curve's point beside p
f32 RR_pathNodeT(Vec3f *p, s32 node);           // the same for the race's path
s32 RR_junctionNext(Route *r, s32 n, Junction *j);
s32 RR_junctionNextReverse(Route *r, s32 end, Junction *j);
s32 RR_racerFindNode(Racer *r);

#endif
