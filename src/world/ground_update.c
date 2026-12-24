// Per-frame ground update for grid objects (0x80014DE4 - 0x80015034).
#include "common.h"
#include "core/vec.h"
#include "physics/body.h"
#include "world/obj.h"

// Keeps the object on the ground: re-tests the triangle it was on, then the
// saved previous one, and only then searches its grid cell. Returns 0 (and
// clears the lookup state) if no ground was found.
s32 RR_objUpdateGround(Obj *obj) {
    u8 color[4];
    f32 height;
    f32 v;                  // x in the cell, later the height
    s32 found;
    Vtx *prev_corner;

    found = RR_objFindCell(obj);
    if (found == 0) {
        goto clear;
    }
    if (obj->same_cell != 0 && obj->tri[0] != NULL) {
        v = obj->x - obj->cell->origin_x;
        if (RR_vtxTriangleSample(obj->tri[0], obj->tri[1], obj->tri[2], v,
                                 obj->y - obj->cell->origin_y, &height, color)) {
            goto found;
        }
    }
    prev_corner = obj->prev_tri[0];
    obj->tri[2] = NULL;
    obj->tri[1] = NULL;
    obj->tri[0] = NULL;
    if (prev_corner != NULL
        && RR_vtxTriangleSample(prev_corner, obj->prev_tri[1], obj->prev_tri[2], obj->x - obj->prev_cell->origin_x,
                               obj->y - obj->prev_cell->origin_y, &height, color)) {
        obj->block = obj->prev_block;
        obj->cell = obj->prev_cell;
        obj->item = obj->prev_item;
        obj->surface = obj->prev_surface;
        obj->tri[0] = obj->prev_tri[0];
        obj->tri[1] = obj->prev_tri[1];
        obj->tri[2] = obj->prev_tri[2];
        RR_vec3Copy(&obj->prev_normal, &obj->normal);
found:
        obj->color[0] = color[0];
        obj->color[1] = color[1];
        obj->color[2] = color[2];
        v = height * 0.5f;
        v += g_surface_props[obj->surface].height * 4.0f;
        obj->z = v;
        return 1;
    }
    obj->prev_tri[2] = NULL;
    obj->prev_tri[1] = NULL;
    obj->prev_tri[0] = NULL;
    obj->item = NULL;
    obj->same_cell = 0;
    found = RR_objFindItem(obj);
    if (found == 0) {
        goto clear;
    }
    found = RR_objFindGround(obj);
    if (found != 0) {
        return found;
    }
    goto fail;

clear:
    obj->tri[2] = NULL;
    obj->tri[1] = NULL;
    obj->tri[0] = NULL;
    obj->prev_tri[2] = NULL;
    obj->prev_tri[1] = NULL;
    obj->prev_tri[0] = NULL;
    obj->same_cell = 0;
    obj->unused_flag = 0;
    obj->block = NULL;
    obj->cell = NULL;
    obj->item = NULL;
    obj->prev_item = NULL;
fail:
    obj->z = 0.0f;
    obj->normal.x = 0.0f;
    obj->normal.y = 0.0f;
    obj->unused_max = NO_HEIGHT;
    obj->normal.z = 1.0f;
    return found;
}

// Same as RR_objUpdateGround; with reset set, forgets the cached triangles first.
s32 RR_objUpdateGroundReset(Obj *obj, u16 reset) {
    if (reset) {
        obj->tri[0] = NULL;
        obj->prev_tri[0] = NULL;
    }
    return RR_objUpdateGround(obj);
}
