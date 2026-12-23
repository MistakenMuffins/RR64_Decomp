// Attempts for spawn.c's unmatched functions (types and globals: see src/spawn.c).

// func_8004674C: 59 of 247 differ, all one swap: the ROM keeps inst in $s1 and the table index m in $s2, ours the other way round. Declaration order, a u32 index, no local for the index, a pointer walk and a tail per branch made no difference or made it worse.
void func_8004674C(Owner *o, s32 arg1, u32 kind) {
    Inst *inst = NULL;
    s32 m = D_800A174C[kind];
    s32 i;

    if (kind < 12) {
        if (D_800D41F0[m] == NULL) {
            func_8000CD34(&D_800D41F0[m], 0, D_800A148C[m] - D_800A1464[m], D_800A1464[m]);
            func_8000D424(D_800D41F0[m], 0, 0, &D_800D40C0[m]);
        }
        inst = RR_instAlloc();
        inst->type = 1;
        inst->owner = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(D_800D40C0[m].p[i]);
        }
    } else if (kind < 24) {
        if (D_800D3808[m] == NULL) {
            func_8000CD34(&D_800D3808[m], 0, D_800A1548[m] - D_800A151C[m], D_800A151C[m]);
            func_8000D424(D_800D3808[m], 0, 0, &D_800D4340[m]);
        }
        inst = RR_instAlloc();
        inst->type = 1;
        inst->owner = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(D_800D4340[m].p[i]);
        }
    } else if (kind < 27) {
        if (D_800D42E0[m] == NULL) {
            func_8000CD34(&D_800D42E0[m], 0, D_800A1510[m] - D_800A1504[m], D_800A1504[m]);
            func_8000D424(D_800D42E0[m], 0, 0, &D_800D4228[m]);
        }
        inst = RR_instAlloc();
        inst->type = 1;
        inst->owner = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(D_800D4228[m].p[i]);
        }
    } else if (kind < 37) {
        if (D_800D4170[m] == NULL) {
            func_8000CD34(&D_800D4170[m], 0, D_800A14DC[m] - D_800A14B4[m], D_800A14B4[m]);
            func_8000D424(D_800D4170[m], 0, 0, &D_800D4870[m]);
        }
        inst = RR_instAlloc();
        inst->type = 1;
        inst->owner = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(D_800D4870[m].p[i]);
        }
    } else {
        goto end;
    }
    inst->model = inst->lods[0];
    inst->unk40 = arg1;
    RR_instListAppend(&D_800A1450, inst);
end:
    o->inst = inst;
    func_80011988(inst, D_800A1450);
}

// func_80046C24: 169 of 209 differ: the ROM spills inst to the stack (0x10) and keeps the six table pointers in saved registers. Ours shares the branch tails and allocates differently. First attempt only.
void func_80046C24(Owner *o, s32 arg1, s32 a2, u32 kind) {
    Inst *inst;
    SkinRef *ref;
    s32 i;
    s32 idx;
    Node *n;
    void *obj;

    inst = RR_instAlloc();
    inst->type = 2;
    inst->owner = o;
    ref = &D_800A1574[func_80046B28(a2, arg1)];
    for (i = 0; i < 3; i++) {
        if (kind < 12) {
            o->unkC = 0;
            obj = ref->unk0 != 0 ? D_800D41A8[i] : D_800D41A8[3 + i];
        } else if (kind < 24) {
            o->unkC = 1;
            obj = ref->unk0 == 0 ? D_800D41A8[9 + i] : D_800D41A8[6 + i];
        } else if (kind < 27) {
            o->unkC = 0;
            obj = ref->unk0 != 0 ? D_800D41A8[i] : D_800D41A8[3 + i];
        } else if (kind < 28) {
            o->unkC = 1;
            obj = ref->unk0 == 0 ? D_800D41A8[9 + i] : D_800D41A8[6 + i];
        } else if (kind < 30) {
            o->unkC = 0;
            obj = ref->unk0 != 0 ? D_800D41A8[i] : D_800D41A8[3 + i];
        } else if (kind < 31) {
            o->unkC = 1;
            obj = ref->unk0 == 0 ? D_800D41A8[9 + i] : D_800D41A8[6 + i];
        } else {
            o->unkC = 0;
            obj = ref->unk0 != 0 ? D_800D41A8[i] : D_800D41A8[3 + i];
        }
        inst->lods[i] = RR_nodeListBuild(obj);
        for (n = inst->lods[i]; n != NULL; n = RR_nodeFollow(n, n->next)) {
            if (i <= 0) {
                if (n->next == 0) {
                    idx = ref->unk4 * 4 + 1;
                } else {
                    idx = ref->unk4 * 4;
                }
            } else if (i < 3) {
                idx = ref->unk4 * 4 + 2;
            } else {
                idx = ref->unk4 * 4 + 3;
            }
            if (D_800D3840[idx].ptr == NULL) {
                func_8000CD34(&D_800D3840[idx], 0, D_800D3840[idx].size * 8,
                              D_800D3840[idx].off * 32 + (u32)D_B0F6C440);
            }
            n->unk10 = D_800D3840[idx].ptr;
        }
    }
    if (g_controller_buttons[0] & 0x10) {
        inst->model = inst->lods[1];
    } else {
        inst->model = inst->lods[0];
    }
    inst->unk40 = arg1;
    RR_instListAppend(&D_800A1454, inst);
    o->inst = inst;
    func_80011988(inst, D_800A1454);
}

// func_800474CC: 10 of 103 differ: the ROM computes the D_800D3840 index (sll) before the table lui, and loads D_B0F6C440 straight into $s3 (lui $s3 + addiu $s3). Ours goes through a temp ($a0 -> $s3). Same hoisted-address pattern as func_80048254.
void func_800474CC(Owner *o) {
    s32 r;
    Inst *inst;
    Node *n;
    TexEnt *t;

    r = RR_randI(D_800A17F4 - 47) + 47;
    inst = RR_instAlloc();
    inst->type = 3;
    inst->owner = o;
    inst->lods[0] = RR_nodeListBuild(D_800D41A8[12]);
    inst->lods[1] = RR_nodeListBuild(D_800D41A8[14]);
    for (n = inst->lods[0]; n != NULL; n = RR_nodeFollow(n, n->next)) {
        if (D_800D3840[r * 4 | 1].ptr == NULL) {
            func_8000CD34(&D_800D3840[r * 4 | 1], 0, D_800D3840[r * 4 | 1].size * 8, (u32)&D_B0F6C440[D_800D3840[r * 4 | 1].off * 32]);
        }
        n->unk10 = D_800D3840[r * 4 | 1].ptr;
    }
    for (n = inst->lods[1]; n != NULL; n = RR_nodeFollow(n, n->next)) {
        if (D_800D3840[r * 4 | 2].ptr == NULL) {
            func_8000CD34(&D_800D3840[r * 4 | 2], 0, D_800D3840[r * 4 | 2].size * 8, (u32)&D_B0F6C440[D_800D3840[r * 4 | 2].off * 32]);
        }
        n->unk10 = D_800D3840[r * 4 | 2].ptr;
    }
    inst->model = inst->lods[0];
    inst->unk40 = o->unk4;
    RR_instListAppend(&D_800A1458, inst);
    func_80011988(inst, D_800A1458);
}

// func_80047668: only 2 instructions are really wrong (sncmp shows 39 because of the shift). In the id range chain, ours inverts the `id < 238` test (beq over a `j` with `li 2`); the ROM keeps the plain bnez-to-join form throughout. u32/s16/u16 types, `<=` limits, a default-then-override chain and stores in every branch did not fix it.
void func_80047668(Owner *o, s32 arg1) {
    u32 id;
    s32 t;
    Inst *inst;
    DfEnt *d;
    DfSub *s;
    f32 k;
    f32 z;
    s32 idx;

    if (arg1 == 4) {
        id = 245;
    } else {
        id = RR_randI(44);
        if (id == 245) {
            id = 244 - RR_randI(6);
        }
        if (id < 42) {
            id += 216;
        } else {
            id += 251;
        }
    }
    if (id < 226) {
        t = 1;
    } else if (id < 228) {
        t = 2;
    } else if (id < 235) {
        t = 1;
    } else if (id < 238) {
        t = 2;
    } else if (id < 245) {
        t = 1;
    } else if (id < 246) {
        t = 4;
    } else if (id < 247) {
        t = 2;
    } else if (id < 249) {
        t = 5;
        id = 247;
    } else if (id < 251) {
        t = 2;
    } else if (id < 255) {
        t = 1;
    } else if (id < 258) {
        t = 3;
    } else {
        t = 1;
    }
    o->unk0 = t;
    inst = RR_instAlloc();
    inst->type = 4;
    inst->owner = o;
    d = D_800DF210[id];
    s = &d->sub;
    k = 0.01f;
    o->unk30 = s->unkA * k;
    o->unk34 = s->unk8 * k;
    z = s->unk6 * k;
    o->unk38 = z;
    o->unk2C = z * 0.666f;
    idx = func_8007B220(d->unk4, d->unk3);
    if (D_800DACD8[idx].ptr == NULL) {
        func_8000CD34(&D_800DACD8[idx], 5, D_800DACD8[idx].size, D_800DACD8[idx].rom);
    }
    D_800DACD8[idx].time = g_frame_count + 400000000;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((u8 *)D_800DACD8[idx].ptr + D_800DACD8[idx].ptr->unkE * 8);
    inst->unk40 = idx;
    RR_instListAppend(&D_800A145C, inst);
    func_80011988(inst, D_800A145C);
}

// func_800478A4: 6 of 68 differ: the ROM puts `li $a0, 0xBB` in the beq delay slot after the two inst stores; ours schedules it above them. A ternary, a switch and other if layouts were the same or worse.
void func_800478A4(Owner *o, s32 arg1) {
    Inst *inst;
    s32 id;
    DfEnt *d;
    s32 idx;

    inst = RR_instAlloc();
    inst->type = 5;
    inst->owner = o;
    id = 0xBB;
    if (arg1 != 1) {
        id = 0xC2;
        if (arg1 == 2) {
            id = 0xC3;
        }
    }
    d = D_800DF210[id];
    inst->unk40 = id;
    idx = func_8007B220(d->unk4, d->unk3);
    if (D_800DACD8[idx].ptr == NULL) {
        func_8000CD34(&D_800DACD8[idx], 5, D_800DACD8[idx].size, D_800DACD8[idx].rom);
    }
    D_800DACD8[idx].time = g_frame_count + 400000000;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((u8 *)D_800DACD8[idx].ptr + D_800DACD8[idx].ptr->unkE * 8);
    RR_instListAppend(&D_800A1460, inst);
}

// func_80048254: the ROM keeps the header pointer in $v0 and copies it into $a1 for RR_heapFree; ours loads it straight into $a1. Also D_B0F6C440 is loaded straight into $s6 (lui $s6 + addiu $s6) and ours goes through a temp, as in func_800474CC. Loop 1 and loop 2 otherwise match (loop 2 needs the `f` local for the addu operand order).
void func_80048254(void) {
    TexHdr *h;
    s32 n;
    s32 m;
    s32 i;
    s32 size;
    TexHdrEnt *e;
    TexHdrEnt *f;

    h = D_800B1574;
    n = h->unkC;
    D_800D4868 = h;
    D_800A17F4 = n / 4;
    m = h->unkE;
    size = (n + m) * 12 + 16;
    RR_heapFree(0, D_800D4868);
    func_8000CD34(&D_800B1574, 0, size, (u32)D_B0F6C440);
    D_800D4868 = D_800B1574;
    e = D_800B1574->e;
    for (i = 0; i < n; i++) {
        D_800D3840[i].ptr = NULL;
        D_800D3840[i].off = ((u32)((u8 *)&e[i] - (u8 *)D_800D4868) + e[i].a) >> 5;
        D_800D3840[i].size = D_800D4868->e[i].b >> 3;
    }
    for (i = 0; i < m; i++) {
        f = &e[n + i];
        func_8000CD34(&D_800D41A8[i], 0, f->b, (u32)((u8 *)f - (u8 *)D_800D4868) + f->a + (u32)D_B0F6C440);
    }
    RR_heapFree(0, D_800D4868);
}

// func_800470F0: not tried (0x3DC, a texture-slot ring in D_800A17D0 with signed %4 indexing, many saved registers).
