#ifndef ROUTE_H
#define ROUTE_H

// The race's way through the road network: the path nodes, the racers' places along them, and what
// stands beside the road (route.c).
#include "common.h"
#include "race/race.h"
#include "world/road.h"

extern RaceState g_race;
extern Route g_race_route;          // the race's own copy; g_race.route points to it
extern RacerInfo g_racer_info[];    // per racer (Racer.info)
extern s32 g_speed_class;
extern s32 g_level_speed_class[];   // by level
extern f32 g_class_top_speed[];     // by speed class
extern u16 g_can_put_back;          // a racer may be put back on the road (one a frame)
extern char g_place_names[][5];     // "1st" ... "13th" by place, then "Last"

// The races and the track they are on.
extern Route *g_routes;
extern s32 g_track_index;
extern s32 g_race_track;
extern char *g_track_name;          // as the menus show it
extern PathNode *g_path_nodes;
extern s32 g_path_node_count;

// Racers and vehicles by distance, and racers by score.
extern TrackPos g_race_order[];
extern ScorePos g_score_order[MAX_RACERS];  // best first
extern Traffic *g_traffic_order[];
extern s32 g_traffic_count;
extern s32 g_police_car_count;      // how many of them are police cars

// Things on the road.
extern Obstacle *g_obstacles;
extern s32 g_pickup_count;  // things to pick up (RR_instAddPickup): how many are left
extern s32 g_pickup_max;    // most of them on the road at once
extern s32 g_pickup_extra;  // how many may be put up during the race

void RR_routesInit(RouteList *list);
f32 RR_routeLength(Route *route);
void RR_routeTurnsBuild(Route *route);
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

// Back on the road after a crash. range: least distance from where it was; keep: also past a racer ahead.
s32 RR_racerPutBack(Racer *racer, f32 dist, f32 range, u16 keep);
f32 RR_racerPutBackDist(Racer *racer);

// The arrow that shows a racer the way.
void RR_racerWayBack(Racer *racer);
void RR_racerWayAhead(Racer *racer);
s32 RR_racerArrow(s32 racer_id, f32 *r, f32 *g, f32 *b);

// What stands and lies on the road.
void RR_obstaclesBuild(void);
void RR_pickupsPlace(void);

#endif
