// Per-frame ground update for grid objects (0x80014DE4 - 0x80015034).
// Not in the build yet. obj_update_ground is 19 instructions off, all in the
// "found" block: the ROM loads h and the colour bytes in a different order and
// registers (tried: h into a local first, add operand order, 3-byte struct copy,
// local order). obj_update_ground_reset matches.
#include "obj.h"

// Keeps the object on the ground: re-tests the triangle it was on, then the
// saved previous one, and only then searches its grid cell. Returns 0 (and
// clears the lookup state) if no ground was found.
s32 obj_update_ground(Obj *o) {
    u8 color[4];
    f32 h;
    s32 r;
    Vtx *t;

    r = obj_find_cell(o);
    if (r == 0) {
        goto clear;
    }
    if (o->unk18 != 0 && o->tri[0] != NULL
        && vtx_triangle_sample(o->tri[0], o->tri[1], o->tri[2], o->x - o->cell->origin_x,
                               o->y - o->cell->origin_y, &h, color)) {
        goto found;
    }
    t = o->prev_tri[0];
    o->tri[2] = NULL;
    o->tri[1] = NULL;
    o->tri[0] = NULL;
    if (t != NULL
        && vtx_triangle_sample(t, o->prev_tri[1], o->prev_tri[2], o->x - o->prev_cell->origin_x,
                               o->y - o->prev_cell->origin_y, &h, color)) {
        o->block = o->prev_block;
        o->cell = o->prev_cell;
        o->item = o->prev_item;
        o->surface = o->prev_surface;
        o->tri[0] = o->prev_tri[0];
        o->tri[1] = o->prev_tri[1];
        o->tri[2] = o->prev_tri[2];
        vec3_copy(&o->prev_normal, &o->normal);
found:
        o->color[0] = color[0];
        o->color[1] = color[1];
        o->color[2] = color[2];
        o->z = h * 0.5f + D_8009F2B0[o->surface].height * 4.0f;
        return 1;
    }
    o->prev_tri[2] = NULL;
    o->prev_tri[1] = NULL;
    o->prev_tri[0] = NULL;
    o->item = NULL;
    o->unk18 = 0;
    r = obj_find_item(o);
    if (r == 0) {
        goto clear;
    }
    r = obj_find_ground(o);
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
    o->unk18 = 0;
    o->unk1A = 0;
    o->block = NULL;
    o->cell = NULL;
    o->item = NULL;
    o->prev_item = NULL;
fail:
    o->z = 0.0f;
    o->normal.x = 0.0f;
    o->normal.y = 0.0f;
    o->unkC = 3.402823466e+38f;
    o->normal.z = 1.0f;
    return r;
}

// Same as obj_update_ground; with reset set, forgets the cached triangles first.
void obj_update_ground_reset(Obj *o, u16 reset) {
    if (reset) {
        o->tri[0] = NULL;
        o->prev_tri[0] = NULL;
    }
    obj_update_ground(o);
}
