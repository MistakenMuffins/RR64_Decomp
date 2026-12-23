// Object pools (0x80046030 - 0x80046724): seven free lists, each with an init (link every
// entry to the next), an alloc (pop the head) and a free (push back). Four are heap-allocated
// by RR_poolsAlloc with sizes from link.c's RR_memLayoutInit, three are static arrays.
#include "common.h"
#include "bike.h"
#include "road.h"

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

extern void *RR_heapAlloc(s32 heap, u32 size);
extern void _bzero(void *dst, s32 n);

extern u32 D_800BC9B8;          // Prop count
extern u32 D_800BC9C0;          // Rider and Bike count
extern u32 D_800BC9C8;          // Traffic count

extern Rider *D_800D37E8;       // Rider array
extern Bike *D_800D37F4;        // Bike array
extern Prop *D_800D31D8;       // Prop array
extern Traffic *D_800D37EC;       // Traffic array
extern Rider *D_800D1300;
extern Bike *D_800D13C8;

extern Rider *D_800A142C;       // free lists
extern Bike *D_800A1430;
extern Prop *D_800A1434;
extern Traffic *D_800A1438;
extern Obstacle *D_800D37E4;
extern PoolF *D_800D19D0;
extern PoolG *D_800D37F0;

extern s32 D_800A143C;          // entries in use
extern s32 D_800A1440;
extern s32 D_800A1444;
extern s32 D_800A1448;
extern s32 D_800A1428;
extern s32 D_800A1420;
extern s32 D_800A1424;

extern Obstacle D_800D19D8[192];
extern PoolF D_800D14D0[10];
extern PoolG D_800D31E0[35];

void RR_poolsAlloc(void) {
    D_800D37E8 = RR_heapAlloc(0, D_800BC9C0 * sizeof(Rider));
    _bzero(D_800D37E8, D_800BC9C0 * sizeof(Rider));
    D_800D37F4 = RR_heapAlloc(0, D_800BC9C0 * sizeof(Bike));
    _bzero(D_800D37F4, D_800BC9C0 * sizeof(Bike));
    D_800D31D8 = RR_heapAlloc(0, D_800BC9B8 * sizeof(Prop));
    _bzero(D_800D31D8, D_800BC9B8 * sizeof(Prop));
    D_800D37EC = RR_heapAlloc(0, D_800BC9C8 * sizeof(Traffic));
    _bzero(D_800D37EC, D_800BC9C8 * sizeof(Traffic));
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

Rider *func_8004621C(void) {
    Rider *p = D_800A142C;

    if (p != NULL) {
        D_800A142C = p->next;
        D_800A143C++;
    }
    return p;
}

void func_80046248(Rider *p) {
    Rider *old = D_800A142C;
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

Bike *func_800462DC(void) {
    Bike *p = D_800A1430;

    if (p != NULL) {
        D_800A1430 = p->next;
        D_800A1440++;
    }
    return p;
}

void func_80046308(Bike *p) {
    Bike *old = D_800A1430;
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

Prop *func_800463AC(void) {
    Prop *p = D_800A1434;

    if (p != NULL) {
        D_800A1434 = p->next;
        D_800A1444++;
    }
    return p;
}

void func_800463D8(Prop *p) {
    Prop *old = D_800A1434;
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

Traffic *func_80046488(void) {
    Traffic *p = D_800A1438;

    if (p != NULL) {
        Traffic *next = p->next;
        s32 n = D_800A1448;

        p->next = NULL;
        D_800A1438 = next;
        D_800A1448 = n + 1;
    }
    return p;
}

void func_800464B8(Traffic *p) {
    Traffic *old = D_800A1438;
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
        D_800D19D8[i].dist = -1.0f;
        if (i != 191) {
            D_800D19D8[i].next = &D_800D19D8[i + 1];
        } else {
            D_800D19D8[191].next = NULL;
        }
    }
    D_800D37E4 = D_800D19D8;
    D_800A1428 = 0;
}

Obstacle *func_80046550(void) {
    Obstacle *p = D_800D37E4;

    if (p != NULL) {
        D_800D37E4 = p->next;
        D_800A1428++;
    }
    return p;
}

void func_8004657C(Obstacle *p) {
    Obstacle *old = D_800D37E4;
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
