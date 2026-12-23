// Attempts for cpu.c's unmatched functions (types and globals: see src/cpu.c).

// func_800512C8 (0x160): 18 instructions off, all the known "global load moved above a store"
// difference: the ROM reads D_800A54E2 before storing D_800D5AA0[r->unk0], and D_800A6418
// before storing q->unk0. Reading both into locals first changes nothing.
void func_800512C8(Racer *r) {
    RacerF8 *g = r->unkF8;
    Racer104 *q = r->unk104;

    D_800D5AA0[r->unk0] = D_800A6400;
    D_800A24C6 = D_800A54E2;
    func_80051150(r);
    func_80051428(r);
    q->unk8 = func_80053F58(r);
    q->unk8C = g_clock + 15.0f + RR_randF(10.0f);
    q->unk0 = g->unk4;
    q->unkC = D_800A6458[D_800A6418];
    q->unk10 = func_80052668(r) * 1.1f;
    q->unk14 = NULL;
    q->unk18 = g_clock + 5.0f + r->unk0 * 0.065f;
    q->unk9C = 0;
    q->unkA0 = 0;
    q->unkA2 = 0;
    if (D_800D8570[0].unk26 == 0) {
        q->unk14 = &D_800D8570[0];
    }
    r->unkF0->unk24 = 0;
    func_8004F478(r);
    func_8004F55C(r);
    func_800597A0(r->rider);
}


// func_800516B8 (0x76C, constants D_80004E84 - D_80004E98): parked for its size.

// func_80051E24 (0xDC): 33 instructions off. The ROM's three search loops look unoptimised
// (no strength reduction: &tbl[i] is recomputed with shifts every pass, and the s8 id is
// reloaded with lb each pass) but r->unkF4 and the table address are hoisted. A for loop gets
// strength-reduced (48 off); goto loops get closest. Best so far:
// Looks up the racer's three tables by the ids in its D_800A3460 entry, and its D_800D4A00 slot.
void func_80051E24(Racer *r) {
    s32 i;
    RacerF8 *g;
    RacerFC *c;
    Racer100 *h;
    RacerF8 *gt;
    RacerFC *ct;
    Racer100 *ht;

    gt = D_800A3D80;
    i = 0;
loop_f8:
    g = &gt[i++];
    if (g->id != r->unkF4->unkD) {
        goto loop_f8;
    }
    r->unkF8 = g;
    ct = D_800A24F0;
    i = 0;
loop_fc:
    c = &ct[i++];
    if (c->id != r->unkF4->unkE) {
        goto loop_fc;
    }
    r->unkFC = c;
    ht = D_800A4310;
    i = 0;
loop_100:
    h = &ht[i++];
    if (h->id != r->unkF4->unkF) {
        goto loop_100;
    }
    r->unk100 = h;
    r->unk104 = &D_800D4A00[r->unk0];
}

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

// func_80052668 (0x74): 3 instructions off, the known min-into-$v0 limitation: the ROM does
// `bc1f; mov.s $f0,$f2 (delay); mov.s $f0,$f4`, egcs uses bc1tl/bc1fl whichever way it's written.
f32 func_80052668(Racer *r) {
    Rider *rd = r->rider;
    f32 k = rd->unk9C * 0.95f + 0.05f;
    f32 m;
    f32 v;
    f32 b = rd->point[1].unk1C;
    f32 a = rd->point[0].unk1C;

    m = (a <= b) ? a : b;
    v = D_800A6458[D_800A6418];
    return v * v / (m * k * D_8009F260[0]);
}
