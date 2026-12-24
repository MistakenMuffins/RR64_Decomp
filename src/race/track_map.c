// The track map in the front end (0x800599B0 - 0x8005A358): a row of dots along the race's path,
// every 500 units, that grows by one dot a frame, with the start and finish marked.
#include "common.h"
#include "body.h"
#include "obj.h"
#include "race.h"
#include "path.h"
#include "sprite.h"
#include "world.h"

extern s32 s_map_dot_total;      // dots on the whole map
extern s32 s_map_dot_count;
extern f32 (*g_map_dots)[3];
extern Vec3f s_map_start;
extern Vec3f s_map_finish;
extern f32 s_map_pos_scale;      // how much of the model's position is added
extern f32 s_map_units_xy;      // track units per map unit, x and y
extern f32 s_map_units_z;      // and height
extern Vec3f s_map_offset;    // offset before turning
extern Vec3f s_map_offset_turned;    // offset after turning
extern f32 g_track_map_angle_goal;      // heading that turns the middle of the route to a fixed side
extern RacerInfo s_map_walker;    // walks along the path
extern SpriteBank *g_ui_sprites;

extern void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void RR_pathNodesBuild(void);
void RR_racerInfoPlaceAt(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t);
f32 RR_racerInfoMove(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
void RR_racerInfoReset(RacerInfo *info);
void RR_objInit(Obj *o);
void RR_heapFree(s32 heap, void *p);
void *RR_heapAlloc(s32 heap, u32 size);
void RR_vec2Copy(Vec2f *src, Vec2f *dst);
void RR_bezier2Point(Vec2f *a, Vec2f *b, Vec2f *c, Vec2f *out, f32 t);
f32 RR_atan2Fast(f32 y, f32 x);
f32 RR_angleWrap(f32 a);
void RR_quatRotate(Vec4f *q, Vec3f *v, Vec3f *out);

// Builds the race's path and starts the map: the first dot, start and finish.
void RR_trackMapBuild(void) {
    Obj obj;
    Vec2f a;
    Vec2f b;
    Vec2f c;
    Vec2f p;
    Vec2f mid;
    s32 node = 0;
    f32 t;
    s32 i;

    RR_pathNodesBuild();
    RR_racerInfoReset(&s_map_walker);
    RR_racerInfoPlaceAt(0.0f, g_path_nodes, &s_map_walker, &node, &t);
    RR_racerInfoMove(g_path_nodes, &s_map_walker, node, t);
    s_map_dot_total = g_race.path_length / 500.0f;
    if (g_map_dots != NULL) {
        RR_heapFree(HEAP_GENERAL, g_map_dots);
        g_map_dots = NULL;
    }
    g_map_dots = RR_heapAlloc(HEAP_GENERAL, s_map_dot_total * sizeof(Vec3f));
    s_map_dot_count = 1;
    for (i = 0; i < s_map_dot_count; i++) {
        RR_racerInfoPlaceAt(s_map_walker.t * s_map_walker.node_length + 500.0f, g_path_nodes, &s_map_walker, &node, &t);
        RR_racerInfoMove(g_path_nodes, &s_map_walker, node, t);
        RR_vec2Copy(&g_path_nodes[node].pos, &a);
        RR_vec2Copy(&g_path_nodes[node + 1].pos, &c);
        RR_vec2Copy(&g_path_nodes[node + 2].pos, &b);
        RR_bezier2Point(&a, &b, &c, &p, t);
        RR_objInit(&obj);
        obj.x = p.x * 4.0f;
        obj.y = p.y * 4.0f;
        obj.z = -1000.0f;
        RR_worldLoadAround(0, p.x, p.y, 0, 0);
        RR_objUpdateGround(&obj);
        RR_worldReset(0);
        g_map_dots[i][0] = obj.x / s_map_units_xy;
        g_map_dots[i][1] = obj.y / s_map_units_xy;
        g_map_dots[i][2] = obj.z / s_map_units_z;
    }
    obj.x = g_path_nodes[0].pos.x * 4.0f;
    obj.y = g_path_nodes[0].pos.y * 4.0f;
    obj.z = -1000.0f;
    RR_worldLoadAround(0, g_path_nodes[0].pos.x, g_path_nodes[0].pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    RR_worldReset(0);
    s_map_start.x = obj.x / s_map_units_xy;
    s_map_start.y = obj.y / s_map_units_xy;
    s_map_start.z = obj.z / s_map_units_z;
    obj.x = g_path_nodes[g_path_node_count - 3].pos.x * 4.0f;
    obj.y = g_path_nodes[g_path_node_count - 3].pos.y * 4.0f;
    obj.z = -1000.0f;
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

// Adds the next dot (frees the path after the last one), then draws the map turned like the
// model beside it (pos, q).
void RR_trackMapDraw(Vec3f *pos, Vec4f *q) {
    Vec3f v;
    Obj obj;
    Vec2f a;
    Vec2f b;
    Vec2f c;
    Vec2f p;
    s32 node = 0;
    f32 t;
    s32 i;

    if (s_map_dot_count != s_map_dot_total) {
        for (i = s_map_dot_count; i < s_map_dot_count + 1; i++) {
            RR_racerInfoPlaceAt(s_map_walker.t * s_map_walker.node_length + 500.0f, g_path_nodes, &s_map_walker, &node,
                                &t);
            RR_racerInfoMove(g_path_nodes, &s_map_walker, node, t);
            RR_vec2Copy(&g_path_nodes[node].pos, &a);
            RR_vec2Copy(&g_path_nodes[node + 1].pos, &c);
            RR_vec2Copy(&g_path_nodes[node + 2].pos, &b);
            RR_bezier2Point(&a, &b, &c, &p, t);
            RR_objInit(&obj);
            obj.x = p.x * 4.0f;
            obj.y = p.y * 4.0f;
            obj.z = -1000.0f;
            RR_worldLoadAround(0, p.x, p.y, 0, 0);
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
        RR_vec3Copy((Vec3f *)g_map_dots[i], &v);
        RR_vec3Add(&v, &s_map_offset, &v);
        RR_quatRotate(q, &v, &v);
        RR_vec3Add(&v, &s_map_offset_turned, &v);
        v.x += s_map_pos_scale * pos->x;
        v.y += s_map_pos_scale * pos->y;
        v.z += s_map_pos_scale * pos->z;
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_MAP_DOT, v.x, v.y, v.z, 0, 0, 0.36f, 0.36f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      1.0f, 1.0f, SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    }
    RR_vec3Copy(&s_map_start, &v);
    RR_vec3Add(&v, &s_map_offset, &v);
    RR_quatRotate(q, &v, &v);
    RR_vec3Add(&v, &s_map_offset_turned, &v);
    v.z += 0.5f;
    v.x += s_map_pos_scale * pos->x;
    v.y += s_map_pos_scale * pos->y;
    v.z += s_map_pos_scale * pos->z;
    RR_spriteDraw(g_ui_sprites, UI_SPRITE_MAP_START, v.x, v.y, v.z, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  1.0f, 1.0f, SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    if (s_map_dot_count == s_map_dot_total) {
        RR_vec3Copy(&s_map_finish, &v);
        RR_vec3Add(&v, &s_map_offset, &v);
        RR_quatRotate(q, &v, &v);
        RR_vec3Add(&v, &s_map_offset_turned, &v);
        v.z += 0.5f;
        v.x += s_map_pos_scale * pos->x;
        v.y += s_map_pos_scale * pos->y;
        v.z += s_map_pos_scale * pos->z;
        RR_spriteDraw(g_ui_sprites, UI_SPRITE_MAP_FINISH, v.x, v.y, v.z, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      1.0f, 1.0f, SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH, SCREEN_PART_ALL);
    }
}
