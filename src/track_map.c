// The track map in the front end (0x800599B0 - 0x8005A358): a row of dots along the race's path,
// every 500 units, that grows by one dot a frame, with the start and finish marked.
#include "common.h"
#include "body.h"
#include "obj.h"
#include "race.h"
#include "path.h"
#include "sprite.h"

extern s32 D_800A4EB0;      // dots on the whole map
extern s32 D_800A4EB4;      // dots so far
extern f32 (*D_800A4EB8)[3];    // the dots
extern Vec3f D_800A4EBC;    // start
extern Vec3f D_800A4EC8;    // finish
extern f32 D_800A4ED4;      // how much of the model's position is added
extern f32 D_800A4ED8;      // track units per map unit, x and y
extern f32 D_800A4EDC;      // and height
extern Vec3f D_800A4EE0;    // offset before turning
extern Vec3f D_800A4EEC;    // offset after turning
extern f32 D_800A4EF8;      // heading that turns the middle of the route to a fixed side
extern RacerInfo D_800D67D0;    // walks along the path
extern SpriteBank *g_ui_sprites;

extern void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void func_80066040(void);
void func_80067070(f32 dist, PathNode *nodes, RacerInfo *info, s32 *node, f32 *t);
f32 func_8006736C(PathNode *nodes, RacerInfo *info, s32 node, f32 t);
void func_80068C70(RacerInfo *info);
void func_8007AB74(s32 arg0);
void func_8007C0F8(s32 a, f32 x, f32 y, u16 b, s32 c);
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

    func_80066040();
    func_80068C70(&D_800D67D0);
    func_80067070(0.0f, D_800A6544, &D_800D67D0, &node, &t);
    func_8006736C(D_800A6544, &D_800D67D0, node, t);
    D_800A4EB0 = D_800D7620.unkC / 500.0f;
    if (D_800A4EB8 != NULL) {
        RR_heapFree(0, D_800A4EB8);
        D_800A4EB8 = NULL;
    }
    D_800A4EB8 = RR_heapAlloc(0, D_800A4EB0 * sizeof(Vec3f));
    D_800A4EB4 = 1;
    for (i = 0; i < D_800A4EB4; i++) {
        func_80067070(D_800D67D0.unk8 * D_800D67D0.unkC + 500.0f, D_800A6544, &D_800D67D0, &node, &t);
        func_8006736C(D_800A6544, &D_800D67D0, node, t);
        RR_vec2Copy(&D_800A6544[node].pos, &a);
        RR_vec2Copy(&D_800A6544[node + 1].pos, &c);
        RR_vec2Copy(&D_800A6544[node + 2].pos, &b);
        RR_bezier2Point(&a, &b, &c, &p, t);
        RR_objInit(&obj);
        obj.x = p.x * 4.0f;
        obj.y = p.y * 4.0f;
        obj.z = -1000.0f;
        func_8007C0F8(0, p.x, p.y, 0, 0);
        RR_objUpdateGround(&obj);
        func_8007AB74(0);
        D_800A4EB8[i][0] = obj.x / D_800A4ED8;
        D_800A4EB8[i][1] = obj.y / D_800A4ED8;
        D_800A4EB8[i][2] = obj.z / D_800A4EDC;
    }
    obj.x = D_800A6544[0].pos.x * 4.0f;
    obj.y = D_800A6544[0].pos.y * 4.0f;
    obj.z = -1000.0f;
    func_8007C0F8(0, D_800A6544[0].pos.x, D_800A6544[0].pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    func_8007AB74(0);
    D_800A4EBC.x = obj.x / D_800A4ED8;
    D_800A4EBC.y = obj.y / D_800A4ED8;
    D_800A4EBC.z = obj.z / D_800A4EDC;
    obj.x = D_800A6544[D_800A6540 - 3].pos.x * 4.0f;
    obj.y = D_800A6544[D_800A6540 - 3].pos.y * 4.0f;
    obj.z = -1000.0f;
    func_8007C0F8(0, D_800A6544[D_800A6540 - 3].pos.x, D_800A6544[D_800A6540 - 3].pos.y, 0, 0);
    RR_objUpdateGround(&obj);
    func_8007AB74(0);
    D_800A4EC8.x = obj.x / D_800A4ED8;
    D_800A4EC8.y = obj.y / D_800A4ED8;
    D_800A4EC8.z = obj.z / D_800A4EDC;
    mid.x = (D_800A6544[D_800A6540 - 3].pos.x + D_800A6544[0].pos.x) * 0.5f;
    mid.y = (D_800A6544[D_800A6540 - 3].pos.y + D_800A6544[0].pos.y) * 0.5f;
    D_800A4EF8 = -RR_angleWrap(RR_atan2Fast(mid.y, mid.x));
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

    if (D_800A4EB4 != D_800A4EB0) {
        for (i = D_800A4EB4; i < D_800A4EB4 + 1; i++) {
            func_80067070(D_800D67D0.unk8 * D_800D67D0.unkC + 500.0f, D_800A6544, &D_800D67D0, &node, &t);
            func_8006736C(D_800A6544, &D_800D67D0, node, t);
            RR_vec2Copy(&D_800A6544[node].pos, &a);
            RR_vec2Copy(&D_800A6544[node + 1].pos, &c);
            RR_vec2Copy(&D_800A6544[node + 2].pos, &b);
            RR_bezier2Point(&a, &b, &c, &p, t);
            RR_objInit(&obj);
            obj.x = p.x * 4.0f;
            obj.y = p.y * 4.0f;
            obj.z = -1000.0f;
            func_8007C0F8(0, p.x, p.y, 0, 0);
            RR_objUpdateGround(&obj);
            func_8007AB74(0);
            D_800A4EB8[i][0] = obj.x / D_800A4ED8;
            D_800A4EB8[i][1] = obj.y / D_800A4ED8;
            D_800A4EB8[i][2] = obj.z / D_800A4EDC;
        }
        D_800A4EB4++;
    } else if (D_800A6544 != NULL) {
        RR_heapFree(0, D_800A6544);
        D_800A6544 = NULL;
    }
    for (i = 0; i < D_800A4EB4; i++) {
        RR_vec3Copy((Vec3f *)D_800A4EB8[i], &v);
        RR_vec3Add(&v, &D_800A4EE0, &v);
        RR_quatRotate(q, &v, &v);
        RR_vec3Add(&v, &D_800A4EEC, &v);
        v.x += D_800A4ED4 * pos->x;
        v.y += D_800A4ED4 * pos->y;
        v.z += D_800A4ED4 * pos->z;
        RR_spriteDraw(g_ui_sprites, 0xC2, v.x, v.y, v.z, 0, 0, 0.36f, 0.36f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      1.0f, 0x18, 0);
    }
    RR_vec3Copy(&D_800A4EBC, &v);
    RR_vec3Add(&v, &D_800A4EE0, &v);
    RR_quatRotate(q, &v, &v);
    RR_vec3Add(&v, &D_800A4EEC, &v);
    v.z += 0.5f;
    v.x += D_800A4ED4 * pos->x;
    v.y += D_800A4ED4 * pos->y;
    v.z += D_800A4ED4 * pos->z;
    RR_spriteDraw(g_ui_sprites, 0xC4, v.x, v.y, v.z, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                  0x18, 0);
    if (D_800A4EB4 == D_800A4EB0) {
        RR_vec3Copy(&D_800A4EC8, &v);
        RR_vec3Add(&v, &D_800A4EE0, &v);
        RR_quatRotate(q, &v, &v);
        RR_vec3Add(&v, &D_800A4EEC, &v);
        v.z += 0.5f;
        v.x += D_800A4ED4 * pos->x;
        v.y += D_800A4ED4 * pos->y;
        v.z += D_800A4ED4 * pos->z;
        RR_spriteDraw(g_ui_sprites, 0xC3, v.x, v.y, v.z, 0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                      1.0f, 0x18, 0);
    }
}
