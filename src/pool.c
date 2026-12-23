// Object pools (0x80046030 - 0x80046724): seven free lists, each with an init (link every
// entry to the next), an alloc (pop the head) and a free (push back). Four are heap-allocated
// by RR_poolsAlloc with sizes from link.c's RR_memLayoutInit, three are static arrays.
#include "common.h"
#include "include_asm.h"

typedef struct PoolA {          // 0x868 bytes
    u8 pad0[0x100];
    s32 unk100;
    u8 pad104[0x860 - 0x104];
    struct PoolA *next;
    s32 unk864;
} PoolA;

typedef struct PoolB {          // 0x5F0 bytes
    u8 pad0[0x20];
    s32 unk20;
    u8 pad24[0x5C0 - 0x24];
    struct PoolB *next;
    u8 pad5C4[0x5F0 - 0x5C4];
} PoolB;

typedef struct PoolC {          // 0x348 bytes
    s32 unk0;
    s32 unk4;
    s32 unk8;
    s32 unkC;
    u8 pad10[0x340 - 0x10];
    struct PoolC *next;
    s32 unk344;
} PoolC;

typedef struct PoolD {          // 0x360 bytes
    s32 unk0;
    s32 unk4;
    u8 pad8[0x28 - 0x8];
    s32 unk28;
    u8 pad2C[0x3C - 0x2C];
    s32 unk3C;
    u8 pad40[0x334 - 0x40];
    s16 unk334;
    u8 pad336[0x35C - 0x336];
    struct PoolD *next;
} PoolD;

typedef struct PoolE {          // 0x20 bytes
    u8 pad0[0x18];
    struct PoolE *next;
    f32 unk1C;
} PoolE;

typedef struct PoolF {          // 0x80 bytes
    s32 unk0;
    s32 unk4;
    u8 pad8[0x7C - 0x8];
    struct PoolF *next;
} PoolF;

typedef struct PoolG {          // 0x2C bytes
    s32 unk0;
    u8 pad4[0x28 - 0x4];
    struct PoolG *next;
} PoolG;

extern void *RR_heapAlloc(s32 heap, s32 size);
extern void _bzero(void *dst, s32 n);

extern s32 D_800BC9B8;          // PoolC count
extern s32 D_800BC9C0;          // PoolA and PoolB count
extern s32 D_800BC9C8;          // PoolD count

extern PoolA *D_800D37E8;       // PoolA array
extern PoolB *D_800D37F4;       // PoolB array
extern PoolC *D_800D31D8;       // PoolC array
extern PoolD *D_800D37EC;       // PoolD array
extern PoolA *D_800D1300;
extern PoolB *D_800D13C8;

extern PoolA *D_800A142C;       // free lists
extern PoolB *D_800A1430;
extern PoolC *D_800A1434;
extern PoolD *D_800A1438;
extern PoolE *D_800D37E4;
extern PoolF *D_800D19D0;
extern PoolG *D_800D37F0;

extern s32 D_800A143C;          // entries in use
extern s32 D_800A1440;
extern s32 D_800A1444;
extern s32 D_800A1448;
extern s32 D_800A1428;
extern s32 D_800A1420;
extern s32 D_800A1424;

extern PoolE D_800D19D8[192];
extern PoolF D_800D14D0[10];
extern PoolG D_800D31E0[35];

void RR_poolsAlloc(void) {
    D_800D37E8 = RR_heapAlloc(0, D_800BC9C0 * sizeof(PoolA));
    _bzero(D_800D37E8, D_800BC9C0 * sizeof(PoolA));
    D_800D37F4 = RR_heapAlloc(0, D_800BC9C0 * sizeof(PoolB));
    _bzero(D_800D37F4, D_800BC9C0 * sizeof(PoolB));
    D_800D31D8 = RR_heapAlloc(0, D_800BC9B8 * sizeof(PoolC));
    _bzero(D_800D31D8, D_800BC9B8 * sizeof(PoolC));
    D_800D37EC = RR_heapAlloc(0, D_800BC9C8 * sizeof(PoolD));
    _bzero(D_800D37EC, D_800BC9C8 * sizeof(PoolD));
    D_800D1300 = D_800D37E8;
    D_800D13C8 = D_800D37F4;
}

void func_800461B0(void) {
    s32 i;
    s32 n = D_800BC9C0;

    for (i = 0; i < n; i++) {
        D_800D37E8[i].unk100 = 0;
        if (i != n - 1) {
            D_800D37E8[i].next = &D_800D37E8[i + 1];
        } else {
            D_800D37E8[i].next = NULL;
        }
    }
    D_800A143C = 0;
    D_800A142C = D_800D37E8;
}

PoolA *func_8004621C(void) {
    PoolA *p = D_800A142C;

    if (p != NULL) {
        D_800A142C = p->next;
        D_800A143C++;
    }
    return p;
}

void func_80046248(PoolA *p) {
    PoolA *old = D_800A142C;
    s32 n = D_800A143C;

    D_800A142C = p;
    p->unk100 = 0;
    p->next = old;
    D_800A143C = n - 1;
}

void func_80046270(void) {
    s32 i;
    s32 n = D_800BC9C0;

    for (i = 0; i < n; i++) {
        D_800D37F4[i].unk20 = 0;
        if (i != n - 1) {
            D_800D37F4[i].next = &D_800D37F4[i + 1];
        } else {
            D_800D37F4[i].next = NULL;
        }
    }
    D_800A1440 = 0;
    D_800A1430 = D_800D37F4;
}

PoolB *func_800462DC(void) {
    PoolB *p = D_800A1430;

    if (p != NULL) {
        D_800A1430 = p->next;
        D_800A1440++;
    }
    return p;
}

void func_80046308(PoolB *p) {
    PoolB *old = D_800A1430;
    s32 n = D_800A1440;

    D_800A1430 = p;
    p->unk20 = 0;
    p->next = old;
    D_800A1440 = n - 1;
}

void func_80046330(void) {
    s32 i;
    s32 n = D_800BC9B8;

    for (i = 0; i < n; i++) {
        D_800D31D8[i].unkC = 0;
        D_800D31D8[i].unk4 = -1;
        if (i != n - 1) {
            D_800D31D8[i].next = &D_800D31D8[i + 1];
        } else {
            D_800D31D8[i].next = NULL;
        }
    }
    D_800A1444 = 0;
    D_800A1434 = D_800D31D8;
}

PoolC *func_800463AC(void) {
    PoolC *p = D_800A1434;

    if (p != NULL) {
        D_800A1434 = p->next;
        D_800A1444++;
    }
    return p;
}

void func_800463D8(PoolC *p) {
    PoolC *old = D_800A1434;
    s32 n = D_800A1444;

    D_800A1434 = p;
    p->unkC = 0;
    p->next = old;
    D_800A1444 = n - 1;
}

void func_80046400(void) {
    s32 i;
    s32 n = D_800BC9C8;

    for (i = 0; i < n; i++) {
        D_800D37EC[i].unk3C = 0;
        D_800D37EC[i].unk334 = 0;
        D_800D37EC[i].unk4 = -1;
        if (i != n - 1) {
            D_800D37EC[i].next = &D_800D37EC[i + 1];
        } else {
            D_800D37EC[i].next = NULL;
        }
    }
    D_800A1448 = 0;
    D_800A1438 = D_800D37EC;
}

PoolD *func_80046488(void) {
    PoolD *p = D_800A1438;

    if (p != NULL) {
        PoolD *next = p->next;
        s32 n = D_800A1448;

        p->next = NULL;
        D_800A1438 = next;
        D_800A1448 = n + 1;
    }
    return p;
}

void func_800464B8(PoolD *p) {
    PoolD *old = D_800A1438;
    s32 n = D_800A1448;
    D_800A1438 = p;
    p->unk3C = 0;
    p->unk28 = -1;
    p->next = old;
    D_800A1448 = n - 1;
}

void func_800464E8(void) {
    s32 i;

    for (i = 0; i < 192; i++) {
        D_800D19D8[i].unk1C = -1.0f;
        if (i != 191) {
            D_800D19D8[i].next = &D_800D19D8[i + 1];
        } else {
            D_800D19D8[191].next = NULL;
        }
    }
    D_800D37E4 = D_800D19D8;
    D_800A1428 = 0;
}

PoolE *func_80046550(void) {
    PoolE *p = D_800D37E4;

    if (p != NULL) {
        D_800D37E4 = p->next;
        D_800A1428++;
    }
    return p;
}

void func_8004657C(PoolE *p) {
    PoolE *old = D_800D37E4;
    s32 n = D_800A1428;

    D_800D37E4 = p;
    p->next = old;
    D_800A1428 = n - 1;
}

void func_800465A0(void) {
    s32 i;

    for (i = 0; i < 10; i++) {
        D_800D14D0[i].unk0 = -1;
        D_800D14D0[i].unk4 = -1;
        if (i != 9) {
            D_800D14D0[i].next = &D_800D14D0[i + 1];
        } else {
            D_800D14D0[9].next = NULL;
        }
    }
    D_800D19D0 = D_800D14D0;
    D_800A1420 = 0;
}

PoolF *func_80046610(void) {
    PoolF *p = D_800D19D0;

    if (p != NULL) {
        D_800D19D0 = p->next;
        D_800A1420++;
        return p;
    }
    return NULL;
}

void func_80046640(PoolF *p) {
    PoolF *old = D_800D19D0;
    s32 n = D_800A1420;

    D_800D19D0 = p;
    p->unk0 = -1;
    p->unk4 = -1;
    p->next = old;
    D_800A1420 = n - 1;
}

void func_80046670(void) {
    s32 i;

    for (i = 0; i < 35; i++) {
        D_800D31E0[i].unk0 = 0;
        if (i != 34) {
            D_800D31E0[i].next = &D_800D31E0[i + 1];
        } else {
            D_800D31E0[34].next = NULL;
        }
    }
    D_800D37F0 = D_800D31E0;
    D_800A1424 = 0;
}

PoolG *func_800466D0(void) {
    PoolG *p = D_800D37F0;

    if (p != NULL) {
        D_800D37F0 = p->next;
        D_800A1424++;
    }
    return p;
}

void func_800466FC(PoolG *p) {
    PoolG *old = D_800D37F0;
    s32 n = D_800A1424;

    D_800D37F0 = p;
    p->unk0 = 0;
    p->next = old;
    D_800A1424 = n - 1;
}
