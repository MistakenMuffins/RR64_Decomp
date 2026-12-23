// Bit interleaving, object setup and grid lookup (0x80014480 - 0x80014DE4).
#include "obj.h"
#include "include_asm.h"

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
    o->prev_key = 0xDEAD;
    o->unk18 = 0;
    o->unk1A = 0;
    o->prev_item = NULL;
    o->prev_block = NULL;
    o->prev_cell = NULL;
    o->prev_tri[2] = NULL;
    o->prev_tri[1] = NULL;
    o->prev_tri[0] = NULL;
    o->prev_surface = 5;
    RR_vec3Zero(&o->prev_normal);
}

void RR_objInit(Obj *o) {
    o->key = 0xDEAD;
    o->item = NULL;
    o->block = NULL;
    o->cell = NULL;
    o->normal.x = 0.0f;
    o->normal.y = 0.0f;
    o->normal.z = 1.0f;
    o->tri[2] = NULL;
    o->tri[1] = NULL;
    o->tri[0] = NULL;
    o->surface = 5;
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
    s32 width = D_800DEA8C;
    s32 size = D_800DACD0;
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
    c = &D_800DDEA4[cx * width + cy];
    if (c->type != 5) {
        return 0;
    }
    data = c->data;
    if (data != NULL) {
        if (data == o->cell && cx == o->cell_x && cy == o->cell_y) {
            o->unk18 = 1;
        } else {
            o->cell_x = cx;
            o->cell_y = cy;
            o->unk18 = 0;
            o->unk1A = 0;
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

    if (b->count == 0) {
        return 0;
    }
    x = (s32)(o->x + (D_800DF080 >> 1)) % D_800DACD0;
    y = (s32)(o->y + (D_800DF080 >> 1)) % D_800DACD0;
    sub = D_800DACD0 >> D_800DEA88;
    lo = -1;
    hi = (s16)b->count;
    o->sub_x = x / sub;
    o->sub_y = y / sub;
    key = RR_bitsInterleave(o->sub_x, o->sub_y);
    if (o->unk18 != 0 && key == o->key && o->item != NULL) {
        return 1;
    }
    o->unk1A = 0;
    if (o->unk18 != 0 && key == o->prev_key && o->prev_item != NULL) {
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

// Not matched yet; see nonmatching/RR_objFindGround.c for the best attempt.
INCLUDE_ASM("asm/nonmatchings/code_15080", RR_objFindGround);
