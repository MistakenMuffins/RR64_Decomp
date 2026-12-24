// Finding the ground: bit interleaving, object setup and grid lookup (0x80014480 - 0x80014DE4).
#include "common.h"
#include "core/vec.h"
#include "physics/body.h"
#include "world/obj.h"
#include "world/world.h"

// Gathers the even bits (0, 2, 4 ... 14) of a key into one byte: bit 2i goes to bit i.
// UNUSED: only RR_bitsEvenOf and RR_bitsOdd call it, and nothing calls those.
u8 RR_bitsEven(u16 bits) {
    u8 result = 0;
    u16 i;

    for (i = 0; i < 8; i++) {
        result += (bits & (1 << (i * 2))) >> i;
    }
    return result;
}

// The first half of an interleaved key: its even bits, the ones that RR_bitsInterleave took from its first argument.
// UNUSED: nothing calls it.
u8 RR_bitsEvenOf(u16 bits) {
    return RR_bitsEven(bits);
}

// The second half of an interleaved key: its odd bits, moved down by one and gathered like the even ones.
// UNUSED: nothing calls it.
u8 RR_bitsOdd(u16 bits) {
    return RR_bitsEven(bits >> 1);
}

// Makes one key from two bytes: bit i of even goes to bit 2i, bit i of odd to bit 2i + 1. The items of a grid cell are
// sorted by such keys, made of the square's x and y (RR_objFindItem).
u16 RR_bitsInterleave(u8 even, u8 odd) {
    u16 result = 0;
    u16 i;

    for (i = 0; i < 8; i++) {
        result += (even & (1 << i)) << i;
        result += (odd & (1 << i)) << (i + 1);
    }
    return result;
}

// Splits a key into its even and its odd bits, the reverse of RR_bitsInterleave; both results go to the out pointers.
// UNUSED: nothing calls it.
void RR_bitsSplit(u16 bits, u8 *even, u8 *odd) {
    u16 i;

    *even = *odd = 0;
    for (i = 0; i < 8; i++) {
        *even += (bits & (1 << (i * 2))) >> i;
        *odd += (bits & (1 << (i * 2 + 1))) >> (i + 1);
    }
}

// Forgets what was found before (the prev_ members), so that the next search doesn't try that first. What is found now
// stays. The old normal becomes 0, 0, 0 and the old surface the road.
void RR_objReset(Obj *obj) {
    obj->prev_key = OBJ_KEY_NONE;
    obj->same_cell = 0;
    obj->unused_flag = 0;
    obj->prev_item = NULL;
    obj->prev_block = NULL;
    obj->prev_cell = NULL;
    obj->prev_tri[2] = NULL;
    obj->prev_tri[1] = NULL;
    obj->prev_tri[0] = NULL;
    obj->prev_surface = SURFACE_ROAD;
    RR_vec3Zero(&obj->prev_normal);
}

// Sets an object up before its first search: no cell, item or triangle found, level ground (normal straight up), road
// surface and grey (0x80) colour. Forgets what was found before too. x, y and z are for the caller to set.
void RR_objInit(Obj *obj) {
    obj->key = OBJ_KEY_NONE;
    obj->item = NULL;
    obj->block = NULL;
    obj->cell = NULL;
    obj->normal.x = 0.0f;
    obj->normal.y = 0.0f;
    obj->normal.z = 1.0f;
    obj->tri[2] = NULL;
    obj->tri[1] = NULL;
    obj->tri[0] = NULL;
    obj->surface = SURFACE_ROAD;
    obj->color[2] = 0x80;
    obj->color[1] = 0x80;
    obj->color[0] = 0x80;
    RR_objReset(obj);
}

// Hands on what src has found (triangle, cell, block, item, key, surface, normal) as the thing that dst tries first: it
// goes into dst's prev_ members. Used for points close to each other, like a bike's wheels, which mostly are on the
// same triangle.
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

// Finds the grid cell under the object, the first step of a search. The cell's column and row are the position, counted
// from the world's corner, divided by the cell size. Sets cell, block, cell_x and cell_y, and same_cell to 1 if it is
// the cell of the last search.
// Returns 0 if the place is outside the grid or if the cell isn't loaded, else 1.
s32 RR_objFindCell(Obj *obj) {
    s32 width = g_grid_width;
    s32 cell_size = g_cell_size;
    f32 half = (width * cell_size) >> 1;
    u8 cx = (s32)((obj->x + half) / cell_size);
    u8 cy = (s32)((obj->y + half) / cell_size);
    GridCell *cell;
    GridCellData *data;

    if (cx >= width) {
        return 0;
    }
    if (cy >= width) {
        return 0;
    }
    cell = &g_grid_cells[cx * width + cy];
    if (cell->type != LOAD_STATE_LOADED) {
        return 0;
    }
    data = cell->data;
    if (data != NULL) {
        if (data == obj->cell && cx == obj->cell_x && cy == obj->cell_y) {
            obj->same_cell = 1;
        } else {
            obj->cell_x = cx;
            obj->cell_y = cy;
            obj->same_cell = 0;
            obj->unused_flag = 0;
            obj->cell = data;
        }
        obj->block = (GridBlock *)((u8 *)data + data->block_offset);
        return 1;
    }
    return 0;
}

// Finds the item (the triangles) for the object's square of its cell, the second step of a search. A cell has 8 x 8
// squares (1 << g_grid_sub_shift each way); the square's x and y are interleaved to a key, and that is looked for in
// the cell's sorted list by halving. A square without an item of its own gets the one before it; the first item of
// every cell has key 0, so there always is one. Sets sub_x, sub_y, key and item. Returns 0 if the cell has no items at
// all.
s32 RR_objFindItem(Obj *obj) {
    GridBlock *block = obj->block;
    s32 x;
    s32 y;
    s32 sub_size;
    u16 key;
    s32 lo;
    s32 hi;
    s32 mid;
    GridItem *item;
    u16 *offsets;

    if ((u16)block->count == 0) {
        return 0;
    }
    x = (s32)(obj->x + (g_world_size >> 1)) % g_cell_size;
    y = (s32)(obj->y + (g_world_size >> 1)) % g_cell_size;
    sub_size = g_cell_size >> g_grid_sub_shift;
    lo = -1;
    hi = (s16)block->count;
    obj->sub_x = x / sub_size;
    obj->sub_y = y / sub_size;
    key = RR_bitsInterleave(obj->sub_x, obj->sub_y);
    // ORIGINAL BUG (likely): the two short cuts here are never taken, because the only caller, RR_objUpdateGround,
    // clears item and same_cell just before. No effect but lost time: it always searches. They were probably meant
    // to be cleared only if the search fails.
    if (obj->same_cell != 0 && key == obj->key && obj->item != NULL) {
        return 1;
    }
    obj->unused_flag = 0;
    if (obj->same_cell != 0 && key == obj->prev_key && obj->prev_item != NULL) {
        obj->key = obj->prev_key;
        obj->item = obj->prev_item;
        return 1;
    }
    offsets = block->offsets;
    while (lo + 1 < hi) {
        mid = (lo + hi) >> 1;
        item = (GridItem *)((u8 *)block + offsets[mid]);
        if (item->key == key) {
            obj->item = item;
            obj->key = item->key;
            return 1;
        }
        if (key < item->key) {
            hi = mid;
        } else {
            lo = mid;
        }
    }
    obj->item = (GridItem *)((u8 *)block + offsets[lo]);
    obj->key = key;
    return 1;
}

// A group's vertices: its offset is counted in bytes from the start of the cell's data.
#define GROUP_VERTICES(cell, g) ((Vtx *)((u8 *)(cell) + (g)->vtx_offset))

// Finds the ground under the object among its item's triangles, the last step of a search. Goes through the triangles
// of each group that x, y is in: in a group, the first one lower than the object ends the search there; of those from
// several groups the highest wins. If none is lower, it takes the lowest one above. Triangles seen from below don't
// count.
// Sets the object's z to the ground's height (plus the surface's own: water lies lower than its triangle), and its
// normal, surface, colour and triangle. Returns nonzero if any was found.
u16 RR_objFindGround(Obj *obj) {
    Vec3f edge_1;
    Vec3f edge_2;
    Vec3f normal;
    u8 color[4];
    f32 height;
    s32 tri_count;
    s32 group_count;
    u16 *tris;
    s32 i;
    s32 j;
    s32 above;              // found one at the object's height or above
    s32 below;              // found one below it
    f32 origin_x;
    f32 origin_y;
    f32 start_z;
    f32 highest = -12000.0f;
    f32 lowest = 12000.0f;
    f32 ground_z;
    s32 found;
    TriGroup *group;
    Vtx *vertices;
    Vtx *a;                 // the triangle's corners
    Vtx *b;
    Vtx *c;

    above = 0;
    below = 0;
    origin_x = obj->cell->origin_x;
    origin_y = obj->cell->origin_y;
    start_z = obj->z;
    obj->unused_max = NO_HEIGHT;
    group = (TriGroup *)(obj->item + 1);
    group_count = obj->item->count;
    for (i = 0; i < group_count; i++) {
        tri_count = group->count;
        vertices = GROUP_VERTICES(obj->cell, group);
        tris = group->tris;
        for (j = 0; j < tri_count; j++) {
            a = &vertices[(tris[j] >> 10) & 0x1F];
            b = &vertices[(tris[j] >> 5) & 0x1F];
            c = &vertices[(u8)tris[j] & 0x1F];
            if (!RR_vtxTriangleSample(a, b, c, obj->x - origin_x, obj->y - origin_y, &height, color)) {
                continue;
            }
            ground_z = height * 0.5f;       // a vertex's z counts half
            if (below) {
                if (ground_z > start_z) {
                    continue;
                }
                if (ground_z < highest) {
                    break;
                }
            } else if (above) {
                if (ground_z > lowest) {
                    continue;
                }
            }
            edge_1.x = a->ob[0] - b->ob[0];
            edge_1.y = a->ob[1] - b->ob[1];
            edge_1.z = a->ob[2] - b->ob[2];
            edge_2.x = c->ob[0] - b->ob[0];
            edge_2.y = c->ob[1] - b->ob[1];
            edge_2.z = c->ob[2] - b->ob[2];
            edge_1.z *= 0.5f;
            edge_2.z *= 0.5f;
            RR_vec3Cross(&edge_1, &edge_2, &normal);
            RR_vec3Normalize(&normal);
            if (normal.z < -0.14f) {        // seen from below
                continue;
            }
            obj->surface = group->surface;
            obj->color[0] = color[0];
            obj->color[1] = color[1];
            obj->color[2] = color[2];
            if (ground_z > highest) {
                highest = ground_z;
            }
            if (ground_z < lowest) {
                lowest = ground_z;
            }
            ground_z += g_surface_props[obj->surface].height * 4.0f;
            obj->z = ground_z;
            if (ground_z >= start_z) {
                above = 1;
            } else {
                below = 1;
                highest = ground_z;
            }
            obj->tri[0] = a;
            obj->tri[1] = b;
            obj->tri[2] = c;
            RR_vec3Copy(&normal, &obj->normal);
            if (below) {
                break;
            }
        }
        group = (TriGroup *)&tris[tri_count + (tri_count & 1)];
    }
    found = above | below;
    if (!(found & 0xFFFF)) {
        // Clearing above is a dead store; it is inferred from the order the ROM zeroes the locals.
        above = found = below;
    }
    return found;
}
