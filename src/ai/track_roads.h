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
// place: x, y and in z the heading.
s32 RR_roadNodeNearest(Vec3f *place, s32 *dir);
f32 RR_roadNodeT(Vec3f *place, s32 node, s32 dir);  // t of the curve's point beside place
f32 RR_pathNodeT(Vec3f *place, s32 node);           // the same for the race's path

// The road to take at a junction, by the race's route.
s32 RR_junctionNext(Route *route, s32 step, Junction *junction);
s32 RR_junctionNextReverse(Route *route, s32 end, Junction *junction);

s32 RR_racerFindNode(Racer *racer);     // the path node nearest to a racer, -1: none

#endif
