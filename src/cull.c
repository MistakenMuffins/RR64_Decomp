// Culling against the current view, seen from above: a triangle from the eye to the far plane's
// two corners (0x80019B30 - 0x8001A1CC).
#include "common.h"
#include "bike.h"
#include "gfx.h"
#include "link.h"
#include "model.h"
#include "road.h"
#include "view.h"

// A box on the ground.
typedef struct CullBox {
    f32 max_x;
    f32 min_y;
    f32 min_x;
    f32 max_y;
} CullBox; // 0x10

void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void RR_vec3Add(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Sub(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Scale(Vec3f *v, Vec3f *out, f32 s);
f32 RR_vec3Normalize(Vec3f *v);
s32 RR_vec2InTriangleUv(Vec2f *p, Vec2f *o, Vec2f *q, Vec2f *pt);
f32 func_8009C760(f32 x);

extern CullBox D_800BAC90;  // the box around the triangle
extern Vec3f D_800BACA0;    // the eye
extern Vec3f D_800BACB0;    // the far corners
extern Vec3f D_800BACC0;
extern Vec3f D_800A4FDC;

// Works out the triangle (and the box around it) for basis i of the current view.
void RR_cullSetup(s32 i) {
    Vec3f far_pos;
    Vec3f dir;
    Vec3f mid;
    Vec3f side;
    f32 dist;
    f32 width;
    f32 x;
    f32 y;
    f32 min_x;
    f32 min_y;
    f32 max_x;
    f32 max_y;

    dist = RR_viewGetFarScaled(i);
    RR_vec3Copy(&g_view_bases[D_8009DBA8][i].v[0], &D_800BACA0);
    D_800BACA0.z = 0.0f;
    RR_vec3Sub(&g_view_bases[D_8009DBA8][i].v[1], &g_view_bases[D_8009DBA8][i].v[0], &dir);
    dir.z = 0.0f;
    RR_vec3Normalize(&dir);
    side.x = dir.y;
    side.y = -dir.x;
    side.z = 0.0f;
    RR_vec3Scale(&dir, &far_pos, dist);
    RR_vec3Add(&D_800BACA0, &far_pos, &mid);
    width = dist * func_8009C760(g_view_fov * 0.7f * RR_viewGetAspect() * 0.017453292f);
    RR_vec3Scale(&side, &side, width);
    RR_vec3Add(&mid, &side, &D_800BACB0);
    RR_vec3Sub(&mid, &side, &D_800BACC0);
    x = MIN(D_800BACA0.x, D_800BACB0.x);
    min_x = MIN(x, D_800BACC0.x);
    y = MIN(D_800BACA0.y, D_800BACB0.y);
    min_y = MIN(y, D_800BACC0.y);
    x = MAX(D_800BACA0.x, D_800BACB0.x);
    max_x = MAX(x, D_800BACC0.x);
    y = MAX(D_800BACA0.y, D_800BACB0.y);
    max_y = MAX(y, D_800BACC0.y);
    D_800BAC90.min_y = min_y;
    D_800BAC90.max_y = max_y;
    D_800BAC90.min_x = min_x;
    D_800BAC90.max_x = max_x;
}

// 1 if any corner of the box is on the inner side of the line a-b.
s32 RR_cullBoxEdge(CullBox *box, Vec3f *a, Vec3f *b) {
    Vec3f dir;
    Vec3f n;
    f32 x;

    RR_vec3Sub(b, a, &dir);
    RR_vec3Normalize(&dir);
    n.x = dir.y;
    n.y = -dir.x;
    n.z = 0.0f;
    x = n.x * (a->x - box->max_x);
    if (x + n.y * (a->y - box->min_y) >= 0.0f) {
        return 1;
    }
    if (x + n.y * (a->y - box->max_y) >= 0.0f) {
        return 1;
    }
    x = n.x * (a->x - box->min_x);
    if (x + n.y * (a->y - box->min_y) >= 0.0f) {
        return 1;
    }
    if (x + n.y * (a->y - box->max_y) >= 0.0f) {
        return 1;
    }
    return 0;
}

// 1 if the box may be in view.
s32 RR_cullBoxVisible(CullBox *box) {
    if (box->max_x < D_800BAC90.min_x) {
        return 0;
    }
    if (box->min_x > D_800BAC90.max_x) {
        return 0;
    }
    if (box->max_y < D_800BAC90.min_y) {
        return 0;
    }
    if (box->min_y > D_800BAC90.max_y) {
        return 0;
    }
    if (RR_cullBoxEdge(box, &D_800BACA0, &D_800BACB0) && RR_cullBoxEdge(box, &D_800BACB0, &D_800BACC0) &&
        RR_cullBoxEdge(box, &D_800BACC0, &D_800BACA0)) {
        return 1;
    }
    return 0;
}

// 1 if the world position is in view.
s32 RR_cullPointVisible(Vec3f *pos) {
    Vec3f pt;

    pt.x = (pos->x - D_800A4FDC.x) * 4.0f;
    pt.y = (pos->y - D_800A4FDC.y) * 4.0f;
    return RR_vec2InTriangleUv((Vec2f *)&D_800BACA0, (Vec2f *)&D_800BACB0, (Vec2f *)&D_800BACC0, (Vec2f *)&pt);
}

// Hides (flag 1) the shown models of every rider, bike, prop, vehicle and link that is out of view.
void RR_cullInsts(void) {
    Inst *inst;

    for (inst = D_800A1450; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & 1)) {
            if (RR_cullPointVisible(&inst->owner.rider->body.pos)) {
                inst->model->flags &= ~1;
            } else {
                inst->model->flags |= 1;
            }
        }
    }
    for (inst = D_800A1454; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & 1)) {
            if (RR_cullPointVisible(&inst->owner.bike->body.pos)) {
                inst->model->flags &= ~1;
            } else {
                inst->model->flags |= 1;
            }
        }
    }
    for (inst = D_800A1458; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & 1)) {
            if (RR_cullPointVisible(&inst->owner.prop->body.pos)) {
                inst->model->flags &= ~1;
            } else {
                inst->model->flags |= 1;
            }
        }
    }
    for (inst = D_800A145C; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & 1)) {
            if (RR_cullPointVisible(&inst->owner.traffic->body.pos)) {
                inst->model->flags &= ~1;
            } else {
                inst->model->flags |= 1;
            }
        }
    }
    for (inst = D_800A1460; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & 1)) {
            if (RR_cullPointVisible(&inst->owner.link->pos)) {
                inst->model->flags &= ~1;
            } else {
                inst->model->flags |= 1;
            }
        }
    }
}
