// Bit interleaving and object setup (0x80014480 - 0x800146C8).
#include "common.h"

typedef struct Obj {
    u8 pad0[0x14];
    u16 unk14;
    u16 unk16;
    s16 unk18;
    s16 unk1A;
    s32 unk1C;
    s32 unk20;
    s32 unk24;
    s32 unk28;
    s32 unk2C;
    s32 unk30;
    s32 unk34[3];
    s32 unk40[3];
    Vec3f unk4C;
    Vec3f unk58;
    u16 unk64;
    u16 unk66;
    u8 unk68[3];
} Obj;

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
    o->unk16 = 0xDEAD;
    o->unk18 = 0;
    o->unk1A = 0;
    o->unk28 = 0;
    o->unk20 = 0;
    o->unk30 = 0;
    o->unk40[2] = 0;
    o->unk40[1] = 0;
    o->unk40[0] = 0;
    o->unk66 = 5;
    vec3_zero(&o->unk58);
}

void obj_init(Obj *o) {
    o->unk14 = 0xDEAD;
    o->unk24 = 0;
    o->unk1C = 0;
    o->unk2C = 0;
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
    dst->unk16 = src->unk14;
    dst->unk28 = src->unk24;
    dst->unk20 = src->unk1C;
    dst->unk30 = src->unk2C;
    dst->unk66 = src->unk64;
    vec3_copy(&src->unk4C, &dst->unk58);
}
