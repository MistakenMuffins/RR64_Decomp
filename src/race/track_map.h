#ifndef TRACK_MAP_H
#define TRACK_MAP_H

// The track map in the menus (track_map.c).
#include "common.h"

extern f32 (*g_map_dots)[3];
extern f32 g_track_map_angle_goal;  // heading that turns the middle of the route to a fixed side
extern f32 g_track_map_angle;       // the map's heading now

void RR_trackMapBuild(void);
void RR_trackMapDraw(Vec3f *pos, Vec4f *rot);

#endif
