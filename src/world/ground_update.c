// Per-frame ground update for grid objects (0x80014DE4 - 0x80015034).
#include "common.h"
#include "core/vec.h"
#include "physics/body.h"
#include "world/obj.h"

// Keeps the object on the ground: re-tests the triangle it was on, then the
// saved previous one, and only then searches its grid cell. Returns 0 (and
// clears the lookup state) if no ground was found.
s32 RR_objUpdateGround(Obj *o) {
    u8 color[4];
    f32 h;
    f32 v;
    s32 r;
    Vtx *t;

    r = RR_objFindCell(o);
    if (r == 0) {
        goto clear;
    }
    if (o->same_cell != 0 && o->tri[0] != NULL) {
        v = o->x - o->cell->origin_x;
        if (RR_vtxTriangleSample(o->tri[0], o->tri[1], o->tri[2], v,
                                 o->y - o->cell->origin_y, &h, color)) {
            goto found;
        }
    }
    t = o->prev_tri[0];
    o->tri[2] = NULL;
    o->tri[1] = NULL;
    o->tri[0] = NULL;
    if (t != NULL
        && RR_vtxTriangleSample(t, o->prev_tri[1], o->prev_tri[2], o->x - o->prev_cell->origin_x,
                               o->y - o->prev_cell->origin_y, &h, color)) {
        o->block = o->prev_block;
        o->cell = o->prev_cell;
        o->item = o->prev_item;
        o->surface = o->prev_surface;
        o->tri[0] = o->prev_tri[0];
        o->tri[1] = o->prev_tri[1];
        o->tri[2] = o->prev_tri[2];
        RR_vec3Copy(&o->prev_normal, &o->normal);
found:
        o->color[0] = color[0];
        o->color[1] = color[1];
        o->color[2] = color[2];
        v = h * 0.5f;
        v += g_surface_props[o->surface].height * 4.0f;
        o->z = v;
        return 1;
    }
    o->prev_tri[2] = NULL;
    o->prev_tri[1] = NULL;
    o->prev_tri[0] = NULL;
    o->item = NULL;
    o->same_cell = 0;
    r = RR_objFindItem(o);
    if (r == 0) {
        goto clear;
    }
    r = RR_objFindGround(o);
    if (r != 0) {
        return r;
    }
    goto fail;

clear:
    o->tri[2] = NULL;
    o->tri[1] = NULL;
    o->tri[0] = NULL;
    o->prev_tri[2] = NULL;
    o->prev_tri[1] = NULL;
    o->prev_tri[0] = NULL;
    o->same_cell = 0;
    o->unused_flag = 0;
    o->block = NULL;
    o->cell = NULL;
    o->item = NULL;
    o->prev_item = NULL;
fail:
    o->z = 0.0f;
    o->normal.x = 0.0f;
    o->normal.y = 0.0f;
    o->unused_max = 3.402823466e+38f;
    o->normal.z = 1.0f;
    return r;
}

// Same as RR_objUpdateGround; with reset set, forgets the cached triangles first.
s32 RR_objUpdateGroundReset(Obj *o, u16 reset) {
    if (reset) {
        o->tri[0] = NULL;
        o->prev_tri[0] = NULL;
    }
    return RR_objUpdateGround(o);
}
