// The track map in the front end (0x800599B0 - 0x8005A358): a row of dots along the race's path,
// every 500 units, that grows by one dot a frame, with the start and finish marked.
#include "common.h"
#include "ai/route.h"
#include "core/atan.h"
#include "core/bezier2.h"
#include "core/game_thread.h"
#include "core/heap.h"
#include "core/quat.h"
#include "core/vec.h"
#include "gfx/sprite.h"
#include "race/track_map.h"
#include "world/obj.h"
#include "world/world.h"

#define DOT_SPACING 500.0f      // between two dots, along the path
#define PROBE_Z (-1000.0f)      // the ground is looked for from here, in ground units (a quarter of a unit)

static s32 s_map_dot_total = 0;             // dots on the whole map
static s32 s_map_dot_count = 0;             // dots so far
f32 (*g_map_dots)[3] = NULL;
static Vec3f s_map_start = {0.0f, 0.0f, 0.0f};
static Vec3f s_map_finish = {0.0f, 0.0f, 0.0f};
static f32 s_map_pos_scale = 0.04f;         // how much of the model's position is added
static f32 s_map_units_xy = 890.0f;         // track units per map unit, x and y
static f32 s_map_units_z = 220.0f;          // and height
static Vec3f s_map_offset = {2.0f, -3.0f, 0.0f};        // offset before turning
static Vec3f s_map_offset_turned = {0.0f, 0.0f, 2.0f};  // offset after turning
f32 g_track_map_angle_goal = 0.0f;
f32 g_track_map_angle = 0.0f;
static RacerInfo s_map_walker;              // walks along the path

// Starts the track map of the race picked in a menu. Builds the race's path, sets a walker (s_map_walker) at its start
// and makes room for a dot every 500 units, of which only the first is worked out here; RR_trackMapDraw does the
// others.
// For the dots, the start and the finish: takes the point on the path, loads the world around it, drops a probe to the
// ground for the height and scales it all down to map units. Also sets the angle the map should turn to
// (g_track_map_angle_goal), from the middle between start and finish.
void RR_trackMapBuild(void) {
    Obj obj;
    Vec2f from;
    Vec2f to;
    Vec2f control;
    Vec2f point;
    Vec2f mid;
    s32 node = 0;
    f32 t;
    s32 i;

    RR_pathNodesBuild();
    RR_racerInfoReset(&s_map_walker);
    RR_racerInfoPlaceAt(0.0f, g_path_nodes, &s_map_walker, &node, &t);
    RR_racerInfoMove(g_path_nodes, &s_map_walker, node, t);
    s_map_dot_total = g_race.path_length / DOT_SPACING;
    if (g_map_dots != NULL) {
        RR_heapFree(HEAP_GENERAL, g_map_dots);
        g_map_dots = NULL;
    }
    g_map_dots = RR_heapAlloc(HEAP_GENERAL, s_map_dot_total * sizeof(Vec3f));
    s_map_dot_count = 1;
    for (i = 0; i < s_map_dot_count; i++) {
        RR_racerInfoPlaceAt(s_map_walker.t * s_map_walker.node_length + DOT_SPACING, g_path_nodes, &s_map_walker, &node,
                            &t);
        RR_racerInfoMove(g_path_nodes, &s_map_walker, node, t);
        RR_vec2Copy(&g_path_nodes[node].pos, &from);
        RR_vec2Copy(&g_path_nodes[node + 1].pos, &control);
        RR_vec2Copy(&g_path_nodes[node + 2].pos, &to);
        RR_bezier2Point(&from, &to, &control, &point, t);
        RR_objInit(&obj);
        obj.x = point.x * 4.0f;
        obj.y = point.y * 4.0f;
        obj.z = PROBE_Z;
        RR_worldLoadAround(0, point.x, point.y, 0, 0);
        RR_objUpdateGround(&obj);
        RR_worldReset(0);
        g_map_dots[i][0] = obj.x / s_map_units_xy;
        g_map_dots[i][1] = obj.y / s_map_units_xy;
        g_map_dots[i][2] = obj.z / s_map_units_z;
    }
    obj.x = g_path_nodes[0].pos.x * 4.0f;
    obj.y = g_path_nodes[0].pos.y * 4.0f;
    obj.z = PROBE_Z;
    RR_worldLoadAround(0, g_path_nodes[0].pos.x, g_path_nodes[0].pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    s_map_start.x = obj.x / s_map_units_xy;
    s_map_start.y = obj.y / s_map_units_xy;
    s_map_start.z = obj.z / s_map_units_z;
    obj.x = g_path_nodes[g_path_node_count - 3].pos.x * 4.0f;
    obj.y = g_path_nodes[g_path_node_count - 3].pos.y * 4.0f;
    obj.z = PROBE_Z;
    RR_worldLoadAround(0, g_path_nodes[g_path_node_count - 3].pos.x, g_path_nodes[g_path_node_count - 3].pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    s_map_finish.x = obj.x / s_map_units_xy;
    s_map_finish.y = obj.y / s_map_units_xy;
    s_map_finish.z = obj.z / s_map_units_z;
    mid.x = (g_path_nodes[g_path_node_count - 3].pos.x + g_path_nodes[0].pos.x) * 0.5f;
    mid.y = (g_path_nodes[g_path_node_count - 3].pos.y + g_path_nodes[0].pos.y) * 0.5f;
    g_track_map_angle_goal = -RR_angleWrap(RR_atan2Fast(mid.y, mid.x));
}

// Draws the track map, and works out one more dot each time until all are there, so that the road grows; the time
// after that it frees the path. A new dot is made as in RR_trackMapBuild, 500 units on from the last.
// Each dot is shifted, turned by rot and shifted again, then moved by a small part of pos, so the map goes with the
// model beside it. The sprite for the start is always there, the one for the finish once all dots are.
void RR_trackMapDraw(Vec3f *pos, Vec4f *rot) {
    Vec3f mark;
    Obj obj;
    Vec2f from;
    Vec2f to;
    Vec2f control;
    Vec2f point;
    s32 node = 0;
    f32 t;
    s32 i;

    if (s_map_dot_count != s_map_dot_total) {
        for (i = s_map_dot_count; i < s_map_dot_count + 1; i++) {
            RR_racerInfoPlaceAt(s_map_walker.t * s_map_walker.node_length + DOT_SPACING, g_path_nodes, &s_map_walker,
                                &node, &t);
            RR_racerInfoMove(g_path_nodes, &s_map_walker, node, t);
            RR_vec2Copy(&g_path_nodes[node].pos, &from);
            RR_vec2Copy(&g_path_nodes[node + 1].pos, &control);
            RR_vec2Copy(&g_path_nodes[node + 2].pos, &to);
            RR_bezier2Point(&from, &to, &control, &point, t);
            RR_objInit(&obj);
            obj.x = point.x * 4.0f;
            obj.y = point.y * 4.0f;
            obj.z = PROBE_Z;
            RR_worldLoadAround(0, point.x, point.y, 0, 0);
            RR_objUpdateGround(&obj);
            RR_worldReset(0);
            g_map_dots[i][0] = obj.x / s_map_units_xy;
            g_map_dots[i][1] = obj.y / s_map_units_xy;
            g_map_dots[i][2] = obj.z / s_map_units_z;
        }
        s_map_dot_count++;
    } else if (g_path_nodes != NULL) {
        RR_heapFree(HEAP_GENERAL, g_path_nodes);
        g_path_nodes = NULL;
    }
    for (i = 0; i < s_map_dot_count; i++) {
        RR_vec3Copy((Vec3f *)g_map_dots[i], &mark);
        RR_vec3Add(&mark, &s_map_offset, &mark);
        RR_quatRotate(rot, &mark, &mark);
        RR_vec3Add(&mark, &s_map_offset_turned, &mark);
        mark.x += s_map_pos_scale * pos->x;
        mark.y += s_map_pos_scale * pos->y;
        mark.z += s_map_pos_scale * pos->z;
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_MAP_DOT, mark.x, mark.y, mark.z, 0, 0, 0.36f, 0.36f, 1.0f, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    }
    RR_vec3Copy(&s_map_start, &mark);
    RR_vec3Add(&mark, &s_map_offset, &mark);
    RR_quatRotate(rot, &mark, &mark);
    RR_vec3Add(&mark, &s_map_offset_turned, &mark);
    mark.z += 0.5f;
    mark.x += s_map_pos_scale * pos->x;
    mark.y += s_map_pos_scale * pos->y;
    mark.z += s_map_pos_scale * pos->z;
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_MAP_START, mark.x, mark.y, mark.z, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  1.0f, 1.0f, 1.0f, SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    if (s_map_dot_count == s_map_dot_total) {
        RR_vec3Copy(&s_map_finish, &mark);
        RR_vec3Add(&mark, &s_map_offset, &mark);
        RR_quatRotate(rot, &mark, &mark);
        RR_vec3Add(&mark, &s_map_offset_turned, &mark);
        mark.z += 0.5f;
        mark.x += s_map_pos_scale * pos->x;
        mark.y += s_map_pos_scale * pos->y;
        mark.z += s_map_pos_scale * pos->z;
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_MAP_FINISH, mark.x, mark.y, mark.z, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      1.0f, 1.0f, 1.0f, 1.0f, SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    }
}
