// Bit interleaving, object setup and grid lookup (0x80014480 - 0x80014A10).
#include "common.h"

// One entry in a grid block's sorted list.
typedef struct GridItem {
    u16 key;
} GridItem;

// List of items in one cell, sorted by key; offsets are from the block start.
typedef struct GridBlock {
    u8 pad0[0xE];
    u16 count;
    u16 offsets[1];
} GridBlock;

typedef struct GridCellData {
    u8 pad0[0x10];
    s32 block_offset;
} GridCellData;

typedef struct GridCell {
    GridCellData *data;
    u8 pad4[8];
    u8 type;
    u8 padD[3];
} GridCell;

typedef struct Obj {
    f32 x;
    f32 y;
    u8 pad8[8];
    u8 cell_x;
    u8 cell_y;
    u8 sub_x;
    u8 sub_y;
    u16 key;
    u16 prev_key;
    u16 unk18;
    u16 unk1A;
    GridBlock *block;
    GridBlock *prev_block;
    GridItem *item;
    GridItem *prev_item;
    GridCellData *cell;
    GridCellData *prev_cell;
    s32 unk34[3];
    s32 unk40[3];
    Vec3f unk4C;
    Vec3f unk58;
    u16 unk64;
    u16 unk66;
    u8 unk68[3];
} Obj;

extern s32 D_800DACD0;          // cell size
extern GridCell *D_800DDEA4;    // cell table, D_800DEA8C x D_800DEA8C
extern s32 D_800DEA88;          // sub-cell shift
extern s32 D_800DEA8C;          // grid width in cells
extern s32 D_800DF080;          // world width

u16 bits_interleave(u8 a, u8 b);

void vec3_zero(Vec3f *v);
void vec3_copy(Vec3f *src, Vec3f *dst);

// Gathers the even bits of x (0, 2, 4 ... 14) into one byte.
u8 bits_even(u16 x) {
    u8 r = 0;
    u16 i;

    for (i = 0; i < 8; i++) {
        r += (x & (1 << (i * 2))) >> i;
    }
    return r;
}

u8 bits_even_of(u16 x) {
    return bits_even(x);
}

u8 bits_odd(u16 x) {
    return bits_even(x >> 1);
}

// Interleaves two bytes: a's bits go to the even positions, b's to the odd.
u16 bits_interleave(u8 a, u8 b) {
    u16 r = 0;
    u16 i;

    for (i = 0; i < 8; i++) {
        r += (a & (1 << i)) << i;
        r += (b & (1 << i)) << (i + 1);
    }
    return r;
}

// Splits x into its even bits (*even) and odd bits (*odd).
void bits_split(u16 x, u8 *even, u8 *odd) {
    u16 i;

    *even = *odd = 0;
    for (i = 0; i < 8; i++) {
        *even += (x & (1 << (i * 2))) >> i;
        *odd += (x & (1 << (i * 2 + 1))) >> (i + 1);
    }
}

void obj_reset(Obj *o) {
    o->prev_key = 0xDEAD;
    o->unk18 = 0;
    o->unk1A = 0;
    o->prev_item = NULL;
    o->prev_block = NULL;
    o->prev_cell = NULL;
    o->unk40[2] = 0;
    o->unk40[1] = 0;
    o->unk40[0] = 0;
    o->unk66 = 5;
    vec3_zero(&o->unk58);
}

void obj_init(Obj *o) {
    o->key = 0xDEAD;
    o->item = NULL;
    o->block = NULL;
    o->cell = NULL;
    o->unk4C.x = 0.0f;
    o->unk4C.y = 0.0f;
    o->unk4C.z = 1.0f;
    o->unk34[2] = 0;
    o->unk34[1] = 0;
    o->unk34[0] = 0;
    o->unk64 = 5;
    o->unk68[2] = 0x80;
    o->unk68[1] = 0x80;
    o->unk68[0] = 0x80;
    obj_reset(o);
}

void obj_copy(Obj *src, Obj *dst) {
    dst->unk40[0] = src->unk34[0];
    dst->unk40[1] = src->unk34[1];
    dst->unk40[2] = src->unk34[2];
    dst->prev_key = src->key;
    dst->prev_item = src->item;
    dst->prev_block = src->block;
    dst->prev_cell = src->cell;
    dst->unk66 = src->unk64;
    vec3_copy(&src->unk4C, &dst->unk58);
}

// Finds the grid cell under the object. Returns 0 if it is outside the grid
// or the cell has no data.
s32 obj_find_cell(Obj *o) {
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
s32 obj_find_item(Obj *o) {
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
    key = bits_interleave(o->sub_x, o->sub_y);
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
