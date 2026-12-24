#ifndef ROUTE_H
#define ROUTE_H

// The race's way through the road network: the path nodes, the racers' places along them, and what
// stands beside the road (route.c).
#include "common.h"
#include "race/race.h"
#include "world/road.h"

extern RaceState g_race;
extern s32 g_speed_class;
extern f32 g_class_top_speed[];     // by speed class
extern u16 g_can_put_back;          // a racer may be put back on the road (one a frame)
extern char g_place_names[][5];     // "1st" ... "13th" by place, then "Last"

// The races and the track they are on.
extern Route *g_routes;
extern s32 g_track_index;
extern s32 g_race_track;
extern PathNode *g_path_nodes;
extern s32 g_path_node_count;

// Racers and vehicles by distance, and racers by score.
extern TrackPos g_race_order[];
extern ScorePos g_score_order[14];  // best first
extern Traffic *g_traffic_order[];
extern s32 g_traffic_count;
extern s32 g_police_car_count;      // how many of them are police cars (kind 4)

// Things on the road.
extern Obstacle *g_obstacles;
extern s32 g_pickup_count;  // things to pick up (RR_instAddPickup): how many are left
extern s32 g_pickup_max;    // most of them on the road at once
extern s32 g_pickup_extra;  // how many may be put up during the race

// Per view: loading track cells when a racer is put back on the road.
extern u16 g_cells_load_skip[];     // leave out the next RR_worldUpdate
extern u16 g_cells_load_ran[];      // the last one wasn't left out

void RR_routesInit(RouteList *p);
f32 RR_routeLength(Route *r);
void RR_routeTurnsBuild(Route *r);
void RR_pathNodesBuild(void);
s32 RR_pathNodeNext(s32 node);
s32 RR_pathNodePrev(s32 node);
void RR_pathPlaceAt(f32 dist, PathNode *nodes, s32 start, s32 *node, f32 *t);

// A racer's or vehicle's standing on the path.
void RR_racerInfoReset(RacerInfo *info);
void RR_racerInfoPlaceAt(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t);
f32 RR_racerInfoMove(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
f32 RR_racerInfoAdvance(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
f32 RR_racerInfoDist(RacerInfo *info);

// Back on the road after a crash.
s32 RR_racerPutBack(Racer *p, f32 dist, f32 range, u16 keep);
f32 RR_racerPutBackDist(Racer *p);

// The arrow that shows a racer the way.
void RR_racerWayBack(Racer *p);
void RR_racerWayAhead(Racer *p);
s32 RR_racerArrow(s32 racer, f32 *r, f32 *g, f32 *b);

// What stands and lies on the road.
void RR_obstaclesBuild(void);
void RR_pickupsPlace(void);

#endif
