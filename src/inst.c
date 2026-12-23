// Instance pool: 0x148-byte entries on a free list, linked lists of them and LOD selection
// (0x8001B600 - 0x8001BCF0).
#include "common.h"
#include "include_asm.h"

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

extern Inst *g_inst_pool;       // D_8009DC54
extern u32 g_inst_count;        // D_800BC9B4
extern Inst *g_inst_free;       // D_800BBCF0
extern s32 g_inst_used;         // D_8009DC50
extern Vec4f D_8009DC58;
extern Vec4f D_8009DC68;
extern Vec4f D_8009DC78;
extern s32 D_8009DBA8;
extern s32 g_view_layout;
extern s32 g_view_cols[];
extern s32 g_view_rows[];

void *RR_heapAlloc(s32 heap, u32 size);
void RR_heapFree(s32 heap, void *ptr);
void RR_nodeRemoveList(void *n);
void RR_vec4Zero(Vec4f *q);
void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void RR_vec4Add(Vec4f *a, Vec4f *b, Vec4f *out);

// Clears the pool and chains every entry onto the free list.

void RR_instPoolInit(void) {
    u32 i;
    s32 j;

    if (g_inst_pool != NULL) {
        RR_heapFree(0, g_inst_pool);
    }
    g_inst_pool = RR_heapAlloc(0, g_inst_count * sizeof(Inst));
    g_inst_free = g_inst_pool;
    for (i = 0; i < g_inst_count - 1; i++) {
        g_inst_pool[i].type = 0;
        g_inst_pool[i].unk4 = 0;
        RR_vec4Zero(&g_inst_pool[i].unk18);
        g_inst_pool[i].model = NULL;
        g_inst_pool[i].lod = 0;
        g_inst_pool[i].shared = 0;
        for (j = 0; j < 4; j++) {
            g_inst_pool[i].unk5C[j].a = NULL;
            g_inst_pool[i].unk5C[j].b = NULL;
        }
        for (j = 0; j < 3; j++) {
            g_inst_pool[i].lods[j] = NULL;
            g_inst_pool[i].unk50[j] = NULL;
            g_inst_pool[i].unk4A[j] = 0;
        }
        for (j = 0; j < 4; j++) {
            g_inst_pool[i].lod_dist[j] = 0;
        }
        g_inst_pool[i].prev = NULL;
        g_inst_pool[i].next = &g_inst_pool[i + 1];
    }
    g_inst_pool[g_inst_count - 1].type = 0;
    g_inst_pool[g_inst_count - 1].unk4 = 0;
    RR_vec4Zero(&g_inst_pool[i].unk18);
    g_inst_pool[g_inst_count - 1].model = NULL;
    g_inst_pool[g_inst_count - 1].lod = 0;
    g_inst_pool[g_inst_count - 1].shared = 0;
    for (j = 0; j < 4; j++) {
        g_inst_pool[g_inst_count - 1].unk5C[j].a = NULL;
        g_inst_pool[g_inst_count - 1].unk5C[j].b = NULL;
    }
    for (j = 0; j < 3; j++) {
        g_inst_pool[g_inst_count - 1].lods[j] = NULL;
        g_inst_pool[g_inst_count - 1].unk50[j] = NULL;
        g_inst_pool[g_inst_count - 1].unk4A[j] = 0;
    }
    for (j = 0; j < 4; j++) {
        g_inst_pool[g_inst_count - 1].lod_dist[j] = 0;
    }
    g_inst_pool[g_inst_count - 1].prev = NULL;
    g_inst_pool[g_inst_count - 1].next = NULL;
}

void RR_instFree(Inst *p) {
    Inst *head;
    s32 j;
    s32 i;

    g_inst_used--;
    if (p == NULL || p->type == 0) {
        return;
    }
    p->type = 0;
    p->unk4 = 0;
    RR_vec4Zero(&p->unk18);
    p->model = NULL;
    p->lod = 0;
    for (i = 0; i < 4; i++) {
        if (p->unk5C[i].a != NULL) {
            RR_heapFree(1, p->unk5C[i].a);
        }
        p->unk5C[i].a = NULL;
        if (p->unk5C[i].b != NULL) {
            RR_heapFree(1, p->unk5C[i].b);
        }
        p->unk5C[i].b = NULL;
    }
    for (j = 0; j < 3; j++) {
        if (p->lods[j] != NULL) {
            RR_nodeRemoveList(p->lods[j]);
        }
        p->lods[j] = NULL;
        if (!p->shared && p->unk50[j] != NULL) {
            RR_heapFree(1, p->unk50[j]);
        }
        p->unk50[j] = NULL;
        p->unk4A[j] = 0;
    }
    p->shared = 0;
    for (j = 0; j < 4; j++) {
        p->lod_dist[j] = 0;
    }
    head = g_inst_free;
    p->prev = NULL;
    g_inst_free = p;
    p->next = head;
}

Inst *RR_instAlloc(void) {
    Inst *p;

    g_inst_used++;
    p = g_inst_free;
    if (p != NULL) {
        g_inst_free = p->next;
        p->next = NULL;
    }
    return p;
}

// Frees the head of *list and makes the next one the head.
void RR_instListFreeHead(Inst **list) {
    Inst *p = *list;
    Inst *prev = p->prev;
    Inst *next;

    if (prev != NULL) {
        next = p->next;
        RR_instFree(p);
        if (next != NULL) {
            next->prev = prev;
        }
        prev->next = next;
    } else {
        next = p->next;
        RR_instFree(p);
        *list = next;
        if (next != NULL) {
            next->prev = NULL;
        }
    }
}

void RR_instListFree(Inst *list) {
    while (list != NULL) {
        RR_instListFreeHead(&list);
    }
}

void RR_instListAppend(Inst **list, Inst *p) {
    Inst *q = *list;

    if (q != NULL) {
        while (q->next != NULL) {
            q = q->next;
        }
        q->next = p;
        p->prev = q;
    } else {
        *list = p;
    }
}

void RR_instListPrepend(Inst **list, Inst *p) {
    Inst *q = *list;

    if (q != NULL) {
        *list = p;
        p->next = q;
        q->prev = p;
        return;
    }
    *list = p;
}

void RR_instSetViewPos(Vec4f *pos) {
    RR_vec4Copy(pos, &D_8009DC78);
}

void RR_instUpdateLod(Inst *p) {
    Vec4f d;
    s32 lod = 0;
    f32 dist;
    u16 old;
    Model *m;

    if (p->model->flags & 1) {
        return;
    }
    RR_vec4Add(&D_8009DC58, &D_8009DC78, &d);
    if (p->type == 2) {
        RR_vec4Add(&d, &D_8009DC68, &d);
    }
    dist = p->lod_dist[D_8009DBA8];
    if (!(dist < d.x) && !(dist < d.y)) {
        lod = 1;
        if (!(dist < d.z)) {
            lod = 2;
            if (dist < d.w) {
                lod = 1;
            }
        }
    }
    if (g_view_cols[g_view_layout] * g_view_rows[g_view_layout] >= 2) {
        lod++;
    }
    if (lod >= 3) {
        lod = 2;
    }
    m = p->lods[lod];
    old = p->lod;
    p->lod = lod;
    p->model = m;
    p->prev_lod = old;
}
