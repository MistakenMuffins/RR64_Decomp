// Attempts for spawn.c's unmatched functions (types and globals: see src/spawn.c).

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
                              D_800D3840[idx].off * 32 + (u32)&D_B0F6C440);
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

// func_800470F0: not tried (0x3DC, a texture-slot ring in D_800A17D0 with signed %4 indexing, many saved registers).
