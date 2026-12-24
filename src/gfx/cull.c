// Culling against the current view, seen from above: a triangle from the eye to the far plane's
// two corners (0x80019B30 - 0x8001A1CC).
#include "common.h"
#include "bike.h"
#include "gfx.h"
#include "link.h"
#include "model.h"
#include "road.h"
#include "view.h"

void RR_vec3Copy(Vec3f *src, Vec3f *dst);
void RR_vec3Add(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Sub(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Scale(Vec3f *v, Vec3f *out, f32 s);
f32 RR_vec3Normalize(Vec3f *v);
s32 RR_vec2InTriangleUv(Vec2f *p, Vec2f *o, Vec2f *q, Vec2f *pt);
f32 tanf(f32 x);

extern CullBox s_cull_box;  // the box around the triangle
extern Vec3f s_cull_eye;
extern Vec3f s_cull_far_right;
extern Vec3f s_cull_far_left;
extern Vec3f g_scene_origin;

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
    RR_vec3Copy(&g_view_bases[g_view_camera][i].v[0], &s_cull_eye);
    s_cull_eye.z = 0.0f;
    RR_vec3Sub(&g_view_bases[g_view_camera][i].v[1], &g_view_bases[g_view_camera][i].v[0], &dir);
    dir.z = 0.0f;
    RR_vec3Normalize(&dir);
    side.x = dir.y;
    side.y = -dir.x;
    side.z = 0.0f;
    RR_vec3Scale(&dir, &far_pos, dist);
    RR_vec3Add(&s_cull_eye, &far_pos, &mid);
    width = dist * tanf(g_view_fov * 0.7f * RR_viewGetAspect() * 0.017453292f);
    RR_vec3Scale(&side, &side, width);
    RR_vec3Add(&mid, &side, &s_cull_far_right);
    RR_vec3Sub(&mid, &side, &s_cull_far_left);
    x = MIN(s_cull_eye.x, s_cull_far_right.x);
    min_x = MIN(x, s_cull_far_left.x);
    y = MIN(s_cull_eye.y, s_cull_far_right.y);
    min_y = MIN(y, s_cull_far_left.y);
    x = MAX(s_cull_eye.x, s_cull_far_right.x);
    max_x = MAX(x, s_cull_far_left.x);
    y = MAX(s_cull_eye.y, s_cull_far_right.y);
    max_y = MAX(y, s_cull_far_left.y);
    s_cull_box.min_y = min_y;
    s_cull_box.max_y = max_y;
    s_cull_box.min_x = min_x;
    s_cull_box.max_x = max_x;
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
    if (box->max_x < s_cull_box.min_x) {
        return 0;
    }
    if (box->min_x > s_cull_box.max_x) {
        return 0;
    }
    if (box->max_y < s_cull_box.min_y) {
        return 0;
    }
    if (box->min_y > s_cull_box.max_y) {
        return 0;
    }
    if (RR_cullBoxEdge(box, &s_cull_eye, &s_cull_far_right) && RR_cullBoxEdge(box, &s_cull_far_right, &s_cull_far_left) &&
        RR_cullBoxEdge(box, &s_cull_far_left, &s_cull_eye)) {
        return 1;
    }
    return 0;
}

// 1 if the world position is in view.
s32 RR_cullPointVisible(Vec3f *pos) {
    Vec3f pt;

    pt.x = (pos->x - g_scene_origin.x) * 4.0f;
    pt.y = (pos->y - g_scene_origin.y) * 4.0f;
    return RR_vec2InTriangleUv((Vec2f *)&s_cull_eye, (Vec2f *)&s_cull_far_right, (Vec2f *)&s_cull_far_left, (Vec2f *)&pt);
}

// Hides the shown models of every rider, bike, prop, vehicle and link that is out of view.
void RR_cullInsts(void) {
    Inst *inst;

    for (inst = g_bike_insts; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & NODE_FLAG_HIDDEN)) {
            if (RR_cullPointVisible(&inst->owner.bike->body.pos)) {
                inst->model->flags &= ~NODE_FLAG_HIDDEN;
            } else {
                inst->model->flags |= NODE_FLAG_HIDDEN;
            }
        }
    }
    for (inst = g_rider_insts; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & NODE_FLAG_HIDDEN)) {
            if (RR_cullPointVisible(&inst->owner.rider->body.pos)) {
                inst->model->flags &= ~NODE_FLAG_HIDDEN;
            } else {
                inst->model->flags |= NODE_FLAG_HIDDEN;
            }
        }
    }
    for (inst = g_prop_insts; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & NODE_FLAG_HIDDEN)) {
            if (RR_cullPointVisible(&inst->owner.prop->body.pos)) {
                inst->model->flags &= ~NODE_FLAG_HIDDEN;
            } else {
                inst->model->flags |= NODE_FLAG_HIDDEN;
            }
        }
    }
    for (inst = g_traffic_insts; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & NODE_FLAG_HIDDEN)) {
            if (RR_cullPointVisible(&inst->owner.traffic->body.pos)) {
                inst->model->flags &= ~NODE_FLAG_HIDDEN;
            } else {
                inst->model->flags |= NODE_FLAG_HIDDEN;
            }
        }
    }
    for (inst = g_object_insts; inst != NULL; inst = inst->next) {
        if (!(inst->model->flags & NODE_FLAG_HIDDEN)) {
            if (RR_cullPointVisible(&inst->owner.link->pos)) {
                inst->model->flags &= ~NODE_FLAG_HIDDEN;
            } else {
                inst->model->flags |= NODE_FLAG_HIDDEN;
            }
        }
    }
}
