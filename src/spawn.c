// Race scenery instances (0x80046730 - 0x800483F4): loads model and texture data from ROM on
// demand (D_800D3840 texture slots, D_800DACD8 model cache) and spawns instances of types 1-7
// onto the race's instance lists (D_800A1450 ... D_800A1460).
#include "common.h"
#include "bike.h"
#include "link.h"
#include "model.h"
#include "road.h"

typedef struct ModelHdr {
    u8 pad0[0xE];
    u16 unkE;               // offset of the object tree, in 8-byte units
} ModelHdr;

// Model cache entry: pointer, ROM address, size, frame it expires.
typedef struct CacheEnt {
    ModelHdr *ptr;
    u32 rom;
    s32 size;
    s32 time;
} CacheEnt;

// Texture slot: pointer, ROM offset / 32, size / 8.
typedef struct TexEnt {
    void *ptr;
    u16 off;
    u16 size;
} TexEnt;

typedef struct NodeSet {
    void *p[3];
} NodeSet;

typedef struct DfSub {
    u8 pad0[6];
    s16 unk6;
    s16 unk8;
    s16 unkA;
} DfSub;

typedef struct DfEnt {
    u8 pad0[3];
    u8 unk3;
    u8 unk4;
    u8 pad5[3];
    DfSub sub;
} DfEnt;

typedef struct TexHdrEnt {
    s32 a;
    s32 b;
    s32 c;
} TexHdrEnt;

typedef struct TexHdr {
    u8 pad0[0xC];
    u16 unkC;
    u16 unkE;
    TexHdrEnt e[1];
} TexHdr;

// Where something is placed on the track.
typedef struct SpawnPoint {
    Vec3f pos;
    f32 kind;
} SpawnPoint;

typedef struct SpawnList {
    s32 count;
    SpawnPoint points[1];
} SpawnList;

typedef struct SkinRef {
    u16 unk0;
    s32 unk4;
} SkinRef;

void RR_atanTableInit(void);
Inst *RR_instAlloc(void);
void RR_instListAppend(Inst **list, Inst *p);
void RR_instListFree(Inst *list);
Node *RR_nodeListBuild(ModelObj *obj);
Node *RR_nodeListBuildB(ModelObj *obj);
Node *RR_nodeFollow(Node *n, s16 link);
Node *RR_nodeAlloc(void);
void RR_nodeRemoveList(Node *n);
void *RR_heapAlloc(s32 heap, u32 size);
void RR_heapFree(s32 heap, void *ptr);
s32 RR_randI(s32 n);
void RR_hudReset(void);
void func_8000CD34(void *dst, s32 heap, s32 size, u32 rom);
void func_8000D0C0(void *a, s32 b, s32 c);
void func_8000D284(void *a, s32 b, s32 c);
void func_8000D424(void *a, s32 b, s32 c, NodeSet *out);
void func_8000D518(void *a, s32 b, s32 c, void *out, void *e);
void func_80011988(Inst *p, Inst *list);
void func_800465A0(void);
void func_80046670(void);
s32 func_8007B220(s32 a, s32 b);
void func_8007D8D0(void);
u32 func_80046B28(u32 n, s32 slot);
void func_80047E08(void);
void func_80047E94(void);
void func_80048254(void);

extern u8 D_B0F6C440;       // cartridge address of the texture file (scalar u8: see -G1 in tools/egcs_cc.sh)
extern u16 g_controller_buttons[4];
extern u32 g_frame_count;

extern u32 D_800A1464[];
extern u32 D_800A148C[];
extern u32 D_800A14B4[];
extern u32 D_800A14DC[];
extern u32 D_800A1504[];
extern u32 D_800A1510[];
extern u32 D_800A151C[];
extern u32 D_800A1548[];
extern SkinRef D_800A1574[];
extern u16 D_800A16DC[];
extern s32 D_800A1738;
extern s32 D_800A1740;
extern s32 D_800A174C[];
extern s16 D_800A17D0[4][4];
extern s32 D_800A17F0;
extern s32 D_800A17F4;
extern s32 D_800A17F8;
extern s32 D_800A17FC;
extern SpawnPoint *D_800A1800;
extern s32 D_800A1804;
extern u32 D_800A6574;
extern s32 D_800A7570;
extern void *D_800B0AD0;
extern SpawnList *D_800B1308;
extern void *D_800B14D8;
extern void *D_800B14DC;
extern TexHdr *D_800B1574;
extern void *D_800B1958;
extern Node *D_800D3800;
extern void *D_800D3808[];
extern TexEnt D_800D3840[];
extern NodeSet D_800D40C0[];
extern Node *D_800D4168;
extern void *D_800D4170[];
extern void *D_800D41A8[];
extern void *D_800D41F0[];
extern NodeSet D_800D4228[];
extern void *D_800D42D0[];
extern void *D_800D42D8;
extern void *D_800D42E0[];
extern void *D_800D4318[];
extern NodeSet D_800D4340[];
extern void *D_800D43E8[];
extern TexHdr *D_800D4868;
extern NodeSet D_800D4870[];
extern Racer D_800D8570[];
extern Node *D_800DAC50[];
extern Node *D_800DAC88[];
extern CacheEnt D_800DACD8[];
extern DfEnt *D_800DF210[];

void RR_mathInit(void) {
    RR_atanTableInit();
}

void func_8004674C(Rider *o, s32 arg1, u32 kind) {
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
        inst->owner.rider = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(D_800D40C0[m].p[i]);
        }
        inst->model = inst->lods[0];
        inst->unk40 = arg1;
        RR_instListAppend(&D_800A1450, inst);
    } else if (kind < 24) {
        if (D_800D3808[m] == NULL) {
            func_8000CD34(&D_800D3808[m], 0, D_800A1548[m] - D_800A151C[m], D_800A151C[m]);
            func_8000D424(D_800D3808[m], 0, 0, &D_800D4340[m]);
        }
        inst = RR_instAlloc();
        inst->type = 1;
        inst->owner.rider = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(D_800D4340[m].p[i]);
        }
        inst->model = inst->lods[0];
        inst->unk40 = arg1;
        RR_instListAppend(&D_800A1450, inst);
    } else if (kind < 27) {
        if (D_800D42E0[m] == NULL) {
            func_8000CD34(&D_800D42E0[m], 0, D_800A1510[m] - D_800A1504[m], D_800A1504[m]);
            func_8000D424(D_800D42E0[m], 0, 0, &D_800D4228[m]);
        }
        inst = RR_instAlloc();
        inst->type = 1;
        inst->owner.rider = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(D_800D4228[m].p[i]);
        }
        inst->model = inst->lods[0];
        inst->unk40 = arg1;
        RR_instListAppend(&D_800A1450, inst);
    } else if (kind < 37) {
        if (D_800D4170[m] == NULL) {
            func_8000CD34(&D_800D4170[m], 0, D_800A14DC[m] - D_800A14B4[m], D_800A14B4[m]);
            func_8000D424(D_800D4170[m], 0, 0, &D_800D4870[m]);
        }
        inst = RR_instAlloc();
        inst->type = 1;
        inst->owner.rider = o;
        for (i = 0; i < 3; i++) {
            inst->lods[i] = RR_nodeListBuildB(D_800D4870[m].p[i]);
        }
        inst->model = inst->lods[0];
        inst->unk40 = arg1;
        RR_instListAppend(&D_800A1450, inst);
    }
    o->inst = inst;
    func_80011988(inst, D_800A1450);
}

u32 func_80046B28(u32 n, s32 slot) {
    u32 mask = 0;
    u32 i;
    u32 start;

    if (D_800D8570[slot].unk26 == 0) {
        return n;
    }
    for (i = 0; i < D_800A6574; i++) {
        if (D_800D8570[i].unk26 == 0 && D_800D8570[i].unk1C == n) {
            mask |= 1 << n;
        }
    }
    if (mask == 0) {
        return n;
    }
    if (n < 10) {
        start = 0;
    } else if (n < 20) {
        start = 10;
    } else if (n < 30) {
        start = 20;
    } else if (n < 40) {
        start = 30;
    } else {
        return n;
    }
    for (i = start; i < start + 10; i++) {
        if (!(mask & (1 << i))) {
            return i;
        }
    }
    return n;
}

void func_80046C24(Bike *o, s32 arg1, s32 a2, u32 kind) {
    Inst *inst;
    s32 i;
    s32 idx;
    Node *n;
    s32 skin;

    inst = RR_instAlloc();
    inst->type = 2;
    inst->owner.bike = o;
    skin = func_80046B28(a2, arg1);
    for (i = 0; i < 3; i++) {
        if (kind < 12) {
            o->kind = 0;
            if (D_800A1574[skin].unk0 == 0) {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[3 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[i]);
            }
        } else if (kind < 24) {
            o->kind = 1;
            if (D_800A1574[skin].unk0 == 0) {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[9 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[6 + i]);
            }
        } else if (kind < 27) {
            o->kind = 0;
            if (D_800A1574[skin].unk0 == 0) {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[3 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[i]);
            }
        } else if (kind < 28) {
            o->kind = 1;
            if (D_800A1574[skin].unk0 == 0) {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[9 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[6 + i]);
            }
        } else if (kind < 30) {
            o->kind = 0;
            if (D_800A1574[skin].unk0 == 0) {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[3 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[i]);
            }
        } else if (kind < 31) {
            o->kind = 1;
            if (D_800A1574[skin].unk0 == 0) {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[9 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[6 + i]);
            }
        } else {
            o->kind = 0;
            if (D_800A1574[skin].unk0 == 0) {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[3 + i]);
            } else {
                inst->lods[i] = RR_nodeListBuild(D_800D41A8[i]);
            }
        }
        for (n = inst->lods[i]; n != NULL; n = RR_nodeFollow(n, n->next)) {
            if (i <= 0) {
                if (n->next == 0) {
                    idx = D_800A1574[skin].unk4 * 4 + 1;
                } else {
                    idx = D_800A1574[skin].unk4 * 4;
                }
            } else if (i < 3) {
                idx = D_800A1574[skin].unk4 * 4 + 2;
            } else {
                idx = D_800A1574[skin].unk4 * 4 + 3;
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

s32 func_80046F68(Rider *o, s32 arg1, u32 kind) {
    s32 i;
    s32 v;
    s32 idx;
    Inst *inst;

    for (i = 0; i < 36; i++) {
        v = D_800A174C[i];
        if (i < 12) {
        } else if (i < 24) {
            v += 10;
        } else if (i < 27) {
            v += 20;
        } else if (i < 37) {
            v += 23;
        }
        func_8007B220(5, v + 45);
    }
    v = D_800A174C[kind];
    if (kind < 12) {
    } else if (kind < 24) {
        v += 10;
    } else if (kind < 27) {
        v += 20;
    } else if (kind < 37) {
        v += 23;
    }
    idx = func_8007B220(5, v + 45);
    if (D_800DACD8[idx].ptr == NULL) {
        func_8000CD34(&D_800DACD8[idx], 5, D_800DACD8[idx].size, D_800DACD8[idx].rom);
    }
    D_800DACD8[idx].time = g_frame_count + 4;
    inst = RR_instAlloc();
    inst->type = 1;
    inst->owner.rider = o;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)D_800DACD8[idx].ptr + D_800DACD8[idx].ptr->unkE * 8));
    inst->unk40 = kind;
    RR_instListAppend(&D_800A1450, inst);
    return 1;
}

void func_800470F0(Bike *o, s32 arg1, s32 skin, u32 kind) {
    Inst *inst;
    Node *n;
    s32 idx;
    s32 i;
    s32 j;
    s32 off;

    inst = RR_instAlloc();
    off = 0;
    inst->type = 2;
    inst->owner.bike = o;
    if (kind < 12) {
        o->kind = 0;
        off = (D_800A1574[skin].unk0 == 0) * 2;
        if (D_800A16DC[skin] == 0) {
            off++;
        }
    } else if (kind < 24) {
        o->kind = 1;
        if (D_800A1574[skin].unk0 == 0) {
            off = 5;
        } else {
            off = 4;
        }
    } else if (kind < 27) {
        o->kind = 0;
        off = (D_800A1574[skin].unk0 == 0) * 2;
        if (D_800A16DC[skin] == 0) {
            off++;
        }
    } else if (kind < 28) {
        o->kind = 1;
        if (D_800A1574[skin].unk0 == 0) {
            off = 5;
        } else {
            off = 4;
        }
    } else if (kind < 30) {
        o->kind = 0;
        off = (D_800A1574[skin].unk0 == 0) * 2;
        if (D_800A16DC[skin] == 0) {
            off++;
        }
    } else if (kind < 31) {
        o->kind = 1;
        if (D_800A1574[skin].unk0 == 0) {
            off = 5;
        } else {
            off = 4;
        }
    } else if (kind < 32) {
        o->kind = 0;
        off = (D_800A1574[skin].unk0 == 0) * 2;
        if (D_800A16DC[skin] == 0) {
            off++;
        }
    }
    idx = func_8007B220(5, off + 0x49);
    if (D_800DACD8[idx].ptr == NULL) {
        func_8000CD34(&D_800DACD8[idx], 5, D_800DACD8[idx].size, D_800DACD8[idx].rom);
    }
    n = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)D_800DACD8[idx].ptr + D_800DACD8[idx].ptr->unkE * 8));
    for (; n != NULL; n = RR_nodeFollow(n, n->next)) {
        if (n->type == 0x10) {
            if (n->next == 0) {
                idx = D_800A1574[skin].unk4 * 4 + 1;
            } else {
                idx = D_800A1574[skin].unk4 * 4;
            }
            if (D_800D3840[idx].ptr == NULL) {
                func_8000CD34(&D_800D3840[idx], 0, D_800D3840[idx].size * 8,
                              D_800D3840[idx].off * 32 + (u32)&D_B0F6C440);
                D_800A17D0[arg1][D_800A17F0 % 4] = idx;
                for (i = 0; i < 4; i++) {
                    if (i != arg1) {
                        for (j = 0; j < 4; j++) {
                            if (D_800A17D0[arg1][(D_800A17F0 + j) % 4] == D_800A17D0[i][(D_800A17F0 + j) % 4]) {
                                D_800A17D0[arg1][(D_800A17F0 + j) % 4] = -1;
                            }
                        }
                    }
                }
                D_800A17F0++;
                if (D_800A17D0[arg1][D_800A17F0 % 4] != -1) {
                    if (D_800D3840[D_800A17D0[arg1][D_800A17F0 % 4]].ptr != NULL) {
                        RR_heapFree(0, D_800D3840[D_800A17D0[arg1][D_800A17F0 % 4]].ptr);
                        D_800D3840[D_800A17D0[arg1][D_800A17F0 % 4]].ptr = NULL;
                    }
                    D_800A17D0[arg1][D_800A17F0 % 4] = -1;
                }
            }
            n->unk10 = D_800D3840[idx].ptr;
        }
    }
    inst->model = inst->lods[0];
    inst->unk40 = arg1;
    RR_instListAppend(&D_800A1454, inst);
}

void func_800474CC(Prop *o) {
    s32 r;
    Inst *inst;
    Node *n;
    s32 idx;

    r = RR_randI(D_800A17F4 - 47) + 47;
    inst = RR_instAlloc();
    inst->type = 3;
    inst->owner.prop = o;
    inst->lods[0] = RR_nodeListBuild(D_800D41A8[12]);
    inst->lods[1] = RR_nodeListBuild(D_800D41A8[14]);
    for (n = inst->lods[0]; n != NULL; n = RR_nodeFollow(n, n->next)) {
        idx = r * 4 | 1;
        if (D_800D3840[idx].ptr == NULL) {
            func_8000CD34(&D_800D3840[idx], 0, D_800D3840[idx].size * 8,
                          D_800D3840[idx].off * 32 + (u32)&D_B0F6C440);
        }
        n->unk10 = D_800D3840[idx].ptr;
    }
    for (n = inst->lods[1]; n != NULL; n = RR_nodeFollow(n, n->next)) {
        idx = r * 4 | 2;
        if (D_800D3840[idx].ptr == NULL) {
            func_8000CD34(&D_800D3840[idx], 0, D_800D3840[idx].size * 8,
                          D_800D3840[idx].off * 32 + (u32)&D_B0F6C440);
        }
        n->unk10 = D_800D3840[idx].ptr;
    }
    inst->model = inst->lods[0];
    inst->unk40 = o->unk4;
    RR_instListAppend(&D_800A1458, inst);
    func_80011988(inst, D_800A1458);
}

void func_80047668(Traffic *o, s32 arg1) {
    u32 id;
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
        o->unk0 = 1;
    } else if (id < 228) {
        o->unk0 = 2;
    } else if (id < 235) {
        o->unk0 = 1;
    } else if (id < 238) {
        o->unk0 = 2;
    } else if (id < 245) {
        o->unk0 = 1;
    } else if (id < 246) {
        o->unk0 = 4;
    } else if (id < 247) {
        o->unk0 = 2;
    } else if (id < 249) {
        id = 247;
        o->unk0 = 5;
    } else if (id < 251) {
        o->unk0 = 2;
    } else if (id < 255) {
        o->unk0 = 1;
    } else if (id < 258) {
        o->unk0 = 3;
    } else {
        o->unk0 = 1;
    }
    inst = RR_instAlloc();
    inst->type = 4;
    inst->owner.traffic = o;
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
        RR_nodeListBuild((ModelObj *)((u8 *)D_800DACD8[idx].ptr + D_800DACD8[idx].ptr->unkE * 8));
    inst->unk40 = idx;
    RR_instListAppend(&D_800A145C, inst);
    func_80011988(inst, D_800A145C);
}

void func_800478A4(Link *o, s32 arg1) {
    Inst *inst;
    s32 id;
    DfEnt *d;
    s32 idx;

    inst = RR_instAlloc();
    inst->type = 5;
    inst->owner.link = o;
    if (arg1 == 1) {
        id = 0xBB;
    } else if (arg1 == 2) {
        id = 0xC3;
    } else {
        id = 0xC2;
    }
    d = D_800DF210[id];
    inst->unk40 = id;
    idx = func_8007B220(d->unk4, d->unk3);
    if (D_800DACD8[idx].ptr == NULL) {
        func_8000CD34(&D_800DACD8[idx], 5, D_800DACD8[idx].size, D_800DACD8[idx].rom);
    }
    D_800DACD8[idx].time = g_frame_count + 400000000;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)D_800DACD8[idx].ptr + D_800DACD8[idx].ptr->unkE * 8));
    RR_instListAppend(&D_800A1460, inst);
}

void func_800479B4(Link *o, SpawnPoint *p) {
    Inst *inst;
    Node *n;

    inst = RR_instAlloc();
    inst->type = 7;
    inst->owner.link = o;
    inst->unk40 = (u32)p->kind;
    inst->owner.link->pos.x = p->pos.x;
    inst->owner.link->pos.y = p->pos.y;
    inst->owner.link->pos.z = p->pos.z;
    n = RR_nodeAlloc();
    inst->lods[0] = n;
    n->type = 0x13;
    inst->lods[0]->xform = RR_heapAlloc(0, sizeof(Xform));
    inst->model = inst->lods[0];
    RR_instListAppend(&D_800A1460, inst);
}

void func_80047A9C(void) {
    s32 i;
    Inst *inst;
    s32 idx;

    if (D_800A17F8 < 5) {
        D_800A17F8++;
    } else {
        D_800A17F8 = 0;
        for (i = 0; i < 0x300; i++) {
            if (D_800DACD8[i].ptr != NULL) {
                RR_heapFree(5, D_800DACD8[i].ptr);
                D_800DACD8[i].ptr = NULL;
            }
        }
        inst = RR_instAlloc();
        inst->type = 5;
        inst->owner.link = NULL;
        idx = func_8007B220(5, 0x4F);
        if (D_800DACD8[idx].ptr == NULL) {
            func_8000CD34(&D_800DACD8[idx], 5, D_800DACD8[idx].size, D_800DACD8[idx].rom);
        }
        D_800DACD8[idx].time = g_frame_count + 400000000;
        inst->model = inst->lods[0] =
            RR_nodeListBuild((ModelObj *)((u8 *)D_800DACD8[idx].ptr + D_800DACD8[idx].ptr->unkE * 8));
        RR_instListAppend(&D_800A1460, inst);
    }
}

void func_80047BC0(void) {
    Inst *inst;
    s32 idx;

    inst = RR_instAlloc();
    inst->type = 5;
    inst->owner.link = NULL;
    idx = func_8007B220(5, 0x50);
    if (D_800DACD8[idx].ptr == NULL) {
        func_8000CD34(&D_800DACD8[idx], 5, D_800DACD8[idx].size, D_800DACD8[idx].rom);
    }
    D_800DACD8[idx].time = g_frame_count + 400000000;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)D_800DACD8[idx].ptr + D_800DACD8[idx].ptr->unkE * 8));
    RR_instListAppend(&D_800A1460, inst);
}

void func_80047C94(void) {
    Inst *inst;
    s32 idx;

    inst = RR_instAlloc();
    inst->type = 5;
    inst->owner.link = NULL;
    idx = func_8007B220(5, 0x51);
    if (D_800DACD8[idx].ptr == NULL) {
        func_8000CD34(&D_800DACD8[idx], 5, D_800DACD8[idx].size, D_800DACD8[idx].rom);
    }
    D_800DACD8[idx].time = g_frame_count + 400000000;
    inst->model = inst->lods[0] =
        RR_nodeListBuild((ModelObj *)((u8 *)D_800DACD8[idx].ptr + D_800DACD8[idx].ptr->unkE * 8));
    RR_instListAppend(&D_800A1460, inst);
}

s32 func_80047D68(void) {
    s32 idx;
    s32 n;

    idx = func_8007B220(5, 0x4F);
    if (D_800DACD8[idx].ptr != NULL) {
        n = D_800A17FC;
        if (n == 0) {
            RR_heapFree(5, D_800DACD8[idx].ptr);
            D_800DACD8[idx].ptr = NULL;
            if (D_800A1460 != NULL) {
                RR_instListFree(D_800A1460);
                D_800A1460 = NULL;
            }
            n = 10;
            D_800A17FC = n;
        } else {
            D_800A17FC = n - 1;
            return 0;
        }
    }
    return 1;
}

void func_80047E08(void) {
    s32 i;

    for (i = 0; i < 14; i++) {
        D_800DAC50[i] = RR_nodeListBuild(D_800D4318[1]);
    }
    for (i = 0; i < 14; i++) {
        D_800DAC88[i] = RR_nodeListBuild(D_800D4318[2]);
    }
}

void func_80047E94(void) {
    SpawnList *p = D_800B1308;
    s32 *count = &p->count;

    D_800A1804 = *count;
    D_800A1800 = p->points;
}

void func_80047EB8(void) {
    s32 i;

    func_8000D0C0(D_800B14DC, 0, 0);
    func_8000D284(D_800B0AD0, 0, 0);
    for (i = 0; i < 12; i++) {
        D_800D41F0[i] = NULL;
    }
    for (i = 0; i < 12; i++) {
        D_800D3808[i] = NULL;
    }
    for (i = 0; i < 10; i++) {
        D_800D4170[i] = NULL;
    }
    for (i = 0; i < 3; i++) {
        D_800D42E0[i] = NULL;
    }
    func_80048254();
    func_8000D518(D_800D42D8, 0, 0, D_800D4318, &D_800A1738);
    func_80047E08();
    func_8000D518(D_800B1958, 0, 0, D_800D43E8, &D_800A1740);
    func_8000D518(D_800B14D8, 0, 0, D_800D42D0, &D_800A1740);
    D_800D3800 = RR_nodeListBuild(D_800D42D0[0]);
    D_800D4168 = RR_nodeListBuild(D_800D42D0[1]);
    func_8007D8D0();
    func_80047E94();
}

void func_80048034(void) {
    Inst *p;
    s32 i;
    s32 j;

    RR_hudReset();
    if (D_800A1454 != NULL) {
        for (p = D_800A1454; p != NULL; p = p->next) {
            if (p->owner.bike->unk5BC != NULL) {
                RR_nodeRemoveList(p->owner.bike->unk5BC);
                p->owner.bike->unk5BC = NULL;
            }
        }
        RR_instListFree(D_800A1454);
        D_800A1454 = NULL;
    }
    if (D_800A1450 != NULL) {
        RR_instListFree(D_800A1450);
        D_800A1450 = NULL;
    }
    if (D_800A1458 != NULL) {
        RR_instListFree(D_800A1458);
        D_800A1458 = NULL;
    }
    if (D_800A145C != NULL) {
        RR_instListFree(D_800A145C);
        D_800A145C = NULL;
    }
    if (D_800A1460 != NULL) {
        RR_instListFree(D_800A1460);
        D_800A1460 = NULL;
    }
    func_80046670();
    func_800465A0();
    D_800A7570 = 0;
    for (i = 0; i < 14; i++) {
        if (D_800D41F0[i] != NULL) {
            RR_heapFree(0, D_800D41F0[i]);
            D_800D41F0[i] = NULL;
        }
        if (D_800D3808[i] != NULL) {
            RR_heapFree(0, D_800D3808[i]);
            D_800D3808[i] = NULL;
        }
        if (D_800D4170[i] != NULL) {
            RR_heapFree(0, D_800D4170[i]);
            D_800D4170[i] = NULL;
        }
        if (D_800D42E0[i] != NULL) {
            RR_heapFree(0, D_800D42E0[i]);
            D_800D42E0[i] = NULL;
        }
    }
    for (i = 0; i < 0x110; i++) {
        if (D_800D3840[i].ptr != NULL) {
            RR_heapFree(0, D_800D3840[i].ptr);
            D_800D3840[i].ptr = NULL;
        }
    }
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            D_800A17D0[i][j] = -1;
        }
    }
}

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
    func_8000CD34(&D_800B1574, 0, size, (u32)&D_B0F6C440);
    D_800D4868 = D_800B1574;
    e = D_800B1574->e;
    for (i = 0; i < n; i++) {
        D_800D3840[i].ptr = NULL;
        D_800D3840[i].off = ((u32)((u8 *)&e[i] - (u8 *)D_800D4868) + e[i].a) >> 5;
        D_800D3840[i].size = D_800D4868->e[i].b >> 3;
    }
    for (i = 0; i < m; i++) {
        f = &e[n + i];
        func_8000CD34(&D_800D41A8[i], 0, f->b, (u32)((u8 *)f - (u8 *)D_800D4868) + f->a + (u32)&D_B0F6C440);
    }
    RR_heapFree(0, D_800D4868);
}

