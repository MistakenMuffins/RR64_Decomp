// Attempt for inst.c's RR_instPoolInit (0x8001B600, 0x2F4): 133 of 189 instructions differ.
// The ROM loads g_inst_pool once per basic block (as if stores through Inst fields can't change
// it, i.e. type-based aliasing) and hoists it out of the inner loops; our egcs reloads it after
// every store. Re-fetching a local pointer per block (below) gets the block structure right;
// what's left is register choice (a1/a2, v0/v1) and the tail block, which the ROM writes with
// pool[count - 1] for most fields but pool[i] for the RR_vec4Zero argument.
#include "common.h"

typedef struct Model {
    u8 pad0[0xA];
    u16 flags;      // bit 0: no LOD switching
} Model;

typedef struct InstBuf {
    void *a;
    void *b;
} InstBuf;

typedef struct Inst {
    s32 type;
    s32 unk4;
    f32 lod_dist[4];        // 0x08, per view
    Vec4f unk18;
    Model *model;           // 0x28, lods[lod]
    void *lods[3];          // 0x2C, node lists
    struct Inst *prev;      // 0x38
    struct Inst *next;      // 0x3C
    u8 pad40[4];
    u16 lod;                // 0x44
    u16 prev_lod;           // 0x46
    u16 shared;             // 0x48, set: unk50 isn't ours to free
    u16 unk4A[3];
    void *unk50[3];
    InstBuf unk5C[4];
    u8 pad7C[0x148 - 0x7C];
} Inst;

extern Inst *g_inst_pool;
extern u32 g_inst_count;
extern Inst *g_inst_free;

void *RR_heapAlloc(s32 heap, u32 size);
void RR_heapFree(s32 heap, void *ptr);
void RR_vec4Zero(Vec4f *q);

void RR_instPoolInit(void) {
    Inst *p;
    u32 i;
    s32 j;

    if (g_inst_pool != NULL) {
        RR_heapFree(0, g_inst_pool);
    }
    g_inst_pool = RR_heapAlloc(0, g_inst_count * sizeof(Inst));
    g_inst_free = g_inst_pool;
    for (i = 0; i < g_inst_count - 1; i++) {
        p = &g_inst_pool[i];
        p->type = 0;
        p->unk4 = 0;
        RR_vec4Zero(&p->unk18);
        p = &g_inst_pool[i];
        p->model = NULL;
        p->lod = 0;
        p->shared = 0;
        for (j = 0; j < 4; j++) {
            p->unk5C[j].a = NULL;
            p->unk5C[j].b = NULL;
        }
        p = &g_inst_pool[i];
        for (j = 0; j < 3; j++) {
            p->lods[j] = NULL;
            p->unk50[j] = NULL;
            p->unk4A[j] = 0;
        }
        p = &g_inst_pool[i];
        for (j = 0; j < 4; j++) {
            p->lod_dist[j] = 0;
        }
        p = &g_inst_pool[i];
        p->prev = NULL;
        p->next = &g_inst_pool[i + 1];
    }
    p = &g_inst_pool[g_inst_count - 1];
    p->type = 0;
    p->unk4 = 0;
    RR_vec4Zero(&g_inst_pool[i].unk18);
    p = &g_inst_pool[g_inst_count - 1];
    p->model = NULL;
    p->lod = 0;
    p->shared = 0;
    for (j = 0; j < 4; j++) {
        p->unk5C[j].a = NULL;
        p->unk5C[j].b = NULL;
    }
    p = &g_inst_pool[g_inst_count - 1];
    for (j = 0; j < 3; j++) {
        p->lods[j] = NULL;
        p->unk50[j] = NULL;
        p->unk4A[j] = 0;
    }
    p = &g_inst_pool[g_inst_count - 1];
    for (j = 0; j < 4; j++) {
        p->lod_dist[j] = 0;
    }
    p = &g_inst_pool[g_inst_count - 1];
    p->prev = NULL;
    p->next = NULL;
}
