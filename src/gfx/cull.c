// Culling against the current view, seen from above: a triangle from the eye to the far plane's
// two corners (0x80019B30 - 0x8001A1CC).
#include "common.h"
#include "ultra.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "gfx/cull.h"
#include "gfx/view.h"
#include "world/spawn.h"

static CullBox s_cull_box;              // the box around the triangle
static Vec3f s_cull_eye;                // its corner at the eye
static Vec3f s_cull_far_right;
static Vec3f s_cull_far_left;

// Works out what the current view can see, before anything is culled: a triangle on the ground and the box around it.
// basis: the VIEW_BASIS_ number whose scale the tests use. The triangle goes from the eye along the direction looked
// in, flat, to the far distance; there it is as wide to both sides as the tangent of 0.7 times the field of view times
// the aspect ratio (0.5 would be exact, so there is some margin).
void RR_cullSetup(s32 basis) {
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

    dist = RR_viewGetFarScaled(basis);
    RR_vec3Copy(&g_view_bases[g_view_camera][basis].v[0], &s_cull_eye);
    s_cull_eye.z = 0.0f;
    RR_vec3Sub(&g_view_bases[g_view_camera][basis].v[1], &g_view_bases[g_view_camera][basis].v[0], &dir);
    dir.z = 0.0f;
    RR_vec3Normalize(&dir);
    side.x = dir.y;
    side.y = -dir.x;
    side.z = 0.0f;
    RR_vec3Scale(&dir, &far_pos, dist);
    RR_vec3Add(&s_cull_eye, &far_pos, &mid);
    width = dist * tanf(g_view_fov * 0.7f * RR_viewGetAspect() * 0.017453292f);     // PI / 180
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

// One edge of the triangle test: 1 if any corner of the box is on the inner side of the line a-b. Takes the line's
// normal, which points out of the triangle, and looks at the sign of its product with a - corner for the four corners.
s32 RR_cullBoxEdge(CullBox *box, Vec3f *a, Vec3f *b) {
    Vec3f dir;
    Vec3f normal;
    f32 x;

    RR_vec3Sub(b, a, &dir);
    RR_vec3Normalize(&dir);
    normal.x = dir.y;
    normal.y = -dir.x;
    normal.z = 0.0f;
    x = normal.x * (a->x - box->max_x);
    if (x + normal.y * (a->y - box->min_y) >= 0.0f) {
        return 1;
    }
    if (x + normal.y * (a->y - box->max_y) >= 0.0f) {
        return 1;
    }
    x = normal.x * (a->x - box->min_x);
    if (x + normal.y * (a->y - box->min_y) >= 0.0f) {
        return 1;
    }
    if (x + normal.y * (a->y - box->max_y) >= 0.0f) {
        return 1;
    }
    return 0;
}

// 1 if a box on the ground (a track cell) may be in view. First compares it with the box around the triangle, then each
// edge of the triangle must have a corner of the box on its inner side. A box near a corner of the triangle can pass
// without being in view, which only costs time.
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
    if (RR_cullBoxEdge(box, &s_cull_eye, &s_cull_far_right) &&
        RR_cullBoxEdge(box, &s_cull_far_right, &s_cull_far_left) &&
        RR_cullBoxEdge(box, &s_cull_far_left, &s_cull_eye)) {
        return 1;
    }
    return 0;
}

// 1 if a position on the track is in view: takes it from the scene's origin, times 4 as in VIEW_BASIS_TRACK, and tests
// whether it is in the triangle. RR_cullSetup must have been called with that basis.
s32 RR_cullPointVisible(Vec3f *pos) {
    Vec3f pt;

    pt.x = (pos->x - g_scene_origin.x) * 4.0f;
    pt.y = (pos->y - g_scene_origin.y) * 4.0f;
    return RR_vec2InTriangleUv((Vec2f *)&s_cull_eye, (Vec2f *)&s_cull_far_right, (Vec2f *)&s_cull_far_left,
                               (Vec2f *)&pt);
}

// Hides what is out of view, once the camera is set: goes through the bikes, riders, props, vehicles and placed objects
// and sets NODE_FLAG_HIDDEN of the model shown where RR_cullPointVisible says no to its position. It never shows one
// that is hidden already: that is done before, by the ...ToScene functions of camera.c and SHOW_RACER in race_frame.c.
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
