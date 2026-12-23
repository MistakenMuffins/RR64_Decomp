// UPDATE 2026-12-23: tools/egcs_cc.sh now uses -fstructure-noalias, which fixes the load-ordering
// limitation described below. All five match and are in src/; counts for the rest are out of date.
// Attempts for pool.c's unmatched functions (types and globals: see src/pool.c).

// func_800461B0: 3 of 27 differ: the ROM loads D_800D37E8 after the blez (hoisted out of the loop, the known limitation); a local copy loads it in the delay slot.
void func_800461B0(void) {
    s32 i;
    s32 n = D_800BC9C0;
    PoolA *pool = D_800D37E8;

    for (i = 0; i < n; i++) {
        pool[i].unk100 = 0;
        if (i != n - 1) {
            pool[i].next = &pool[i + 1];
        } else {
            pool[i].next = NULL;
        }
    }
    D_800A143C = 0;
    D_800A142C = D_800D37E8;
}

// func_80046270: 3 of 27 differ: same as func_800461B0.
void func_80046270(void) {
    s32 i;
    s32 n = D_800BC9C0;
    PoolB *pool = D_800D37F4;

    for (i = 0; i < n; i++) {
        pool[i].unk20 = 0;
        if (i != n - 1) {
            pool[i].next = &pool[i + 1];
        } else {
            pool[i].next = NULL;
        }
    }
    D_800A1440 = 0;
    D_800A1430 = D_800D37F4;
}

// func_80046330: 5 of 31 differ: same as func_800461B0.
void func_80046330(void) {
    s32 i;
    s32 n = D_800BC9B8;
    PoolC *pool = D_800D31D8;

    for (i = 0; i < n; i++) {
        pool[i].unkC = 0;
        pool[i].unk4 = -1;
        if (i != n - 1) {
            pool[i].next = &pool[i + 1];
        } else {
            pool[i].next = NULL;
        }
    }
    D_800A1444 = 0;
    D_800A1434 = D_800D31D8;
}

// func_80046400: 5 of 34 differ: same as func_800461B0.
void func_80046400(void) {
    s32 i;
    s32 n = D_800BC9C8;
    PoolD *pool = D_800D37EC;

    for (i = 0; i < n; i++) {
        pool[i].unk3C = 0;
        pool[i].unk334 = 0;
        pool[i].unk4 = -1;
        if (i != n - 1) {
            pool[i].next = &pool[i + 1];
        } else {
            pool[i].next = NULL;
        }
    }
    D_800A1448 = 0;
    D_800A1438 = D_800D37EC;
}

// func_800464B8: 2 of 12 differ: the ROM stores 0x3C then 0x28, after the head store; egcs moves the 0x3C store above the head store when it comes first in the source.
void func_800464B8(PoolD *p) {
    PoolD *old = D_800A1438;
    s32 n = D_800A1448;

    D_800A1438 = p;
    p->unk28 = -1;
    p->unk3C = 0;
    p->next = old;
    D_800A1448 = n - 1;
}
