// Attempts for cpu.c's unmatched functions (types and globals: see src/cpu.c).

// func_800516B8 (0x76C, constants D_80004E84 - D_80004E98): parked for its size.

// func_80051F00 (0x138): same three search loops as func_80051E24 after a first search of
// D_800A3460 by type; the same problem. Attempt (60 off):
// Picks the racer's D_800A3460 entry: the r->unk0'th one of this type (the table wraps at type 12).
void func_80051F00(Racer *r, s32 type) {
    s32 n = 0;
    s32 i = 0;
    RacerF4 *p;
    RacerF8 *g;
    RacerFC *c;
    Racer100 *h;
    s32 k;

    r->unkF4 = NULL;
    k = r->unk0;
loop_f4:
    if (D_800A3460[i].type == 12) {
        i = 0;
    }
    if (D_800A3460[i].type != type) {
        i++;
        goto loop_f4;
    }
    if (n != k) {
        n++;
        i++;
        goto loop_f4;
    }
    p = &D_800A3460[i];
    r->unkF4 = p;
    i = 0;
loop_f8:
    g = &D_800A3D80[i++];
    if (g->id != p->unkD) {
        goto loop_f8;
    }
    r->unkF8 = g;
    i = 0;
loop_fc:
    c = &D_800A24F0[i++];
    if (c->id != r->unkF4->unkE) {
        goto loop_fc;
    }
    r->unkFC = c;
    i = 0;
loop_100:
    h = &D_800A4310[i++];
    if (h->id != r->unkF4->unkF) {
        goto loop_100;
    }
    r->unk100 = h;
    r->unk104 = &D_800D4A00[r->unk0];
}

// func_80052038 (0x494, constants D_80004E9C - D_80004EC4): parked for its size.
