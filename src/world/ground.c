// Finding the ground: bit interleaving, object setup and grid lookup (0x80014480 - 0x80014DE4).
#include "common.h"
#include "core/vec.h"
#include "physics/body.h"
#include "world/obj.h"
#include "world/world.h"

// Gathers the even bits of x (0, 2, 4 ... 14) into one byte.
u8 RR_bitsEven(u16 x) {
    u8 r = 0;
    u16 i;

    for (i = 0; i < 8; i++) {
        r += (x & (1 << (i * 2))) >> i;
    }
    return r;
}

u8 RR_bitsEvenOf(u16 x) {
    return RR_bitsEven(x);
}

u8 RR_bitsOdd(u16 x) {
    return RR_bitsEven(x >> 1);
}

// Interleaves two bytes: a's bits go to the even positions, b's to the odd.
u16 RR_bitsInterleave(u8 a, u8 b) {
    u16 r = 0;
    u16 i;

    for (i = 0; i < 8; i++) {
        r += (a & (1 << i)) << i;
        r += (b & (1 << i)) << (i + 1);
    }
    return r;
}

// Splits x into its even bits (*even) and odd bits (*odd).
void RR_bitsSplit(u16 x, u8 *even, u8 *odd) {
    u16 i;

    *even = *odd = 0;
    for (i = 0; i < 8; i++) {
        *even += (x & (1 << (i * 2))) >> i;
        *odd += (x & (1 << (i * 2 + 1))) >> (i + 1);
    }
}

void RR_objReset(Obj *o) {
    o->prev_key = OBJ_KEY_NONE;
    o->same_cell = 0;
    o->unused_flag = 0;
    o->prev_item = NULL;
    o->prev_block = NULL;
    o->prev_cell = NULL;
    o->prev_tri[2] = NULL;
    o->prev_tri[1] = NULL;
    o->prev_tri[0] = NULL;
    o->prev_surface = SURFACE_ROAD;
    RR_vec3Zero(&o->prev_normal);
}

void RR_objInit(Obj *o) {
    o->key = OBJ_KEY_NONE;
    o->item = NULL;
    o->block = NULL;
    o->cell = NULL;
    o->normal.x = 0.0f;
    o->normal.y = 0.0f;
    o->normal.z = 1.0f;
    o->tri[2] = NULL;
    o->tri[1] = NULL;
    o->tri[0] = NULL;
    o->surface = SURFACE_ROAD;
    o->color[2] = 0x80;
    o->color[1] = 0x80;
    o->color[0] = 0x80;
    RR_objReset(o);
}

void RR_objCopy(Obj *src, Obj *dst) {
    dst->prev_tri[0] = src->tri[0];
    dst->prev_tri[1] = src->tri[1];
    dst->prev_tri[2] = src->tri[2];
    dst->prev_key = src->key;
    dst->prev_item = src->item;
    dst->prev_block = src->block;
    dst->prev_cell = src->cell;
    dst->prev_surface = src->surface;
    RR_vec3Copy(&src->normal, &dst->prev_normal);
}

// Finds the grid cell under the object. Returns 0 if it is outside the grid
// or the cell has no data.
s32 RR_objFindCell(Obj *o) {
    s32 width = g_grid_width;
    s32 size = g_cell_size;
    f32 half = (width * size) >> 1;
    u8 cx = (s32)((o->x + half) / size);
    u8 cy = (s32)((o->y + half) / size);
    GridCell *c;
    GridCellData *data;

    if (cx >= width) {
        return 0;
    }
    if (cy >= width) {
        return 0;
    }
    c = &g_grid_cells[cx * width + cy];
    if (c->type != LOAD_STATE_LOADED) {
        return 0;
    }
    data = c->data;
    if (data != NULL) {
        if (data == o->cell && cx == o->cell_x && cy == o->cell_y) {
            o->same_cell = 1;
        } else {
            o->cell_x = cx;
            o->cell_y = cy;
            o->same_cell = 0;
            o->unused_flag = 0;
            o->cell = data;
        }
        o->block = (GridBlock *)((u8 *)data + data->block_offset);
        return 1;
    }
    return 0;
}

// Finds the item for the object's sub-cell in its cell's sorted list.
s32 RR_objFindItem(Obj *o) {
    GridBlock *b = o->block;
    s32 x;
    s32 y;
    s32 sub;
    u16 key;
    s32 lo;
    s32 hi;
    s32 mid;
    GridItem *it;
    u16 *offs;

    if ((u16)b->count == 0) {
        return 0;
    }
    x = (s32)(o->x + (g_world_size >> 1)) % g_cell_size;
    y = (s32)(o->y + (g_world_size >> 1)) % g_cell_size;
    sub = g_cell_size >> g_grid_sub_shift;
    lo = -1;
    hi = (s16)b->count;
    o->sub_x = x / sub;
    o->sub_y = y / sub;
    key = RR_bitsInterleave(o->sub_x, o->sub_y);
    if (o->same_cell != 0 && key == o->key && o->item != NULL) {
        return 1;
    }
    o->unused_flag = 0;
    if (o->same_cell != 0 && key == o->prev_key && o->prev_item != NULL) {
        o->key = o->prev_key;
        o->item = o->prev_item;
        return 1;
    }
    offs = b->offsets;
    while (lo + 1 < hi) {
        mid = (lo + hi) >> 1;
        it = (GridItem *)((u8 *)b + offs[mid]);
        if (it->key == key) {
            o->item = it;
            o->key = it->key;
            return 1;
        }
        if (key < it->key) {
            hi = mid;
        } else {
            lo = mid;
        }
    }
    o->item = (GridItem *)((u8 *)b + offs[lo]);
    o->key = key;
    return 1;
}

// A group's vertices: its offset is counted in bytes from the start of the cell's data.
#define GROUP_VERTICES(cell, g) ((Vtx *)((u8 *)(cell) + (g)->vtx_offset))

// Finds the ground under the object among its item's triangles and sets its
// height, normal, surface and colour. Returns nonzero if any was found.
u16 RR_objFindGround(Obj *o) {
    Vec3f e1;
    Vec3f e2;
    Vec3f n;
    u8 color[4];
    f32 h;
    s32 count;
    s32 groups;
    u16 *tris;
    s32 i;
    s32 j;
    s32 above;
    s32 below;
    f32 ox;
    f32 oy;
    f32 z;
    f32 lo = -12000.0f;
    f32 hi = 12000.0f;
    f32 v;
    s32 found;
    TriGroup *g;
    Vtx *verts;
    Vtx *a;
    Vtx *b;
    Vtx *c;

    above = 0;
    below = 0;
    ox = o->cell->origin_x;
    oy = o->cell->origin_y;
    z = o->z;
    o->unused_max = 3.402823466e+38f;
    g = (TriGroup *)(o->item + 1);
    groups = o->item->count;
    for (i = 0; i < groups; i++) {
        count = g->count;
        verts = GROUP_VERTICES(o->cell, g);
        tris = g->tris;
        for (j = 0; j < count; j++) {
            a = &verts[(tris[j] >> 10) & 0x1F];
            b = &verts[(tris[j] >> 5) & 0x1F];
            c = &verts[(u8)tris[j] & 0x1F];
            if (!RR_vtxTriangleSample(a, b, c, o->x - ox, o->y - oy, &h, color)) {
                continue;
            }
            v = h * 0.5f;
            if (below) {
                if (v > z) {
                    continue;
                }
                if (v < lo) {
                    break;
                }
            } else if (above) {
                if (v > hi) {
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
            if (v > lo) {
                lo = v;
            }
            if (v < hi) {
                hi = v;
            }
            v += g_surface_props[o->surface].height * 4.0f;
            o->z = v;
            if (v >= z) {
                above = 1;
            } else {
                below = 1;
                lo = v;
            }
            o->tri[0] = a;
            o->tri[1] = b;
            o->tri[2] = c;
            RR_vec3Copy(&n, &o->normal);
            if (below) {
                break;
            }
        }
        g = (TriGroup *)&tris[count + (count & 1)];
    }
    found = above | below;
    if (!(found & 0xFFFF)) {
        // Clearing above is a dead store; it is inferred from the order the ROM zeroes the locals.
        above = found = below;
    }
    return found;
}
