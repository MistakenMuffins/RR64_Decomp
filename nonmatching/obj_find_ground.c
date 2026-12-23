// func_80014A10 (RR_objFindGround): best attempt so far, 195 of 245 instructions
// off. Logic is right; register use and loop shape are not. The ROM keeps the
// loop counters on the stack, walks the triangle list with two pointers (the u16
// and its low byte), and hoists &n, 0.5f and &o->normal out of both loops.
// The end returns (u16)(above | below) with an odd beql nobody has reproduced.
#include "obj.h"

// Finds the ground under the object among its item's triangles and sets its
// height, normal, surface and colour. Returns nonzero if any was found.
u16 RR_objFindGround(Obj *o) {
    Vec3f e1;
    Vec3f e2;
    Vec3f n;
    u8 color[4];
    f32 h;
    s32 below = 0;
    s32 i;
    s32 above = 0;
    s32 j;
    s32 groups;
    s32 count;
    f32 ox;
    f32 oy;
    f32 z;
    f32 lo = -12000.0f;
    f32 hi = 12000.0f;
    TriGroup *g;
    Vtx *verts;
    Vtx *a;
    Vtx *b;
    Vtx *c;

    ox = o->cell->origin_x;
    oy = o->cell->origin_y;
    o->unkC = 3.402823466e+38f;
    g = (TriGroup *)(o->item + 1);
    groups = o->item->count;
    z = o->z;
    for (i = 0; i < groups; i++) {
        verts = (Vtx *)((u8 *)o->cell + g->vtx_offset);
        count = g->count;
        for (j = 0; j < count; j++) {
            a = &verts[(g->tris[j] >> 10) & 0x1F];
            b = &verts[(g->tris[j] >> 5) & 0x1F];
            c = &verts[g->tris[j] & 0x1F];
            if (!RR_vtxTriangleSample(a, b, c, o->x - ox, o->y - oy, &h, color)) {
                continue;
            }
            h *= 0.5f;
            if (below) {
                if (h > z) {
                    continue;
                }
                if (h < lo) {
                    break;
                }
            } else if (above) {
                if (h > hi) {
                    continue;
                }
            }
            e1.x = a->ob[0] - b->ob[0];
            e1.y = a->ob[1] - b->ob[1];
            e1.z = a->ob[2] - b->ob[2];
            e2.x = c->ob[0] - b->ob[0];
            e2.y = c->ob[1] - b->ob[1];
            e2.z = c->ob[2] - b->ob[2];
            e1.z *= 0.5f;
            e2.z *= 0.5f;
            RR_vec3Cross(&e1, &e2, &n);
            RR_vec3Normalize(&n);
            if (n.z < -0.14f) {
                continue;
            }
            o->surface = g->surface;
            o->color[0] = color[0];
            o->color[1] = color[1];
            o->color[2] = color[2];
            if (h > lo) {
                lo = h;
            }
            if (h < hi) {
                hi = h;
            }
            h += D_8009F2B0[o->surface].height * 4.0f;
            o->z = h;
            if (h >= z) {
                above = 1;
            } else {
                below = 1;
                lo = h;
            }
            o->tri[0] = a;
            o->tri[1] = b;
            o->tri[2] = c;
            RR_vec3Copy(&n, &o->normal);
            if (below) {
                break;
            }
        }
        g = (TriGroup *)&g->tris[count + (count & 1)];
    }
    return above | below;
}
