// Instance pool: 0x148-byte entries on a free list, linked lists of them and LOD selection
// (0x8001B600 - 0x8001BCF0).
#include "common.h"
#include "model.h"

extern Inst *s_inst_pool;
extern u32 g_inst_pool_size;
extern Inst *s_inst_free;
extern s32 s_inst_used;
extern Vec4f s_lod_offsets;
extern s32 g_view_camera;
extern s32 g_view_layout;
extern s32 g_view_cols[3];
extern s32 g_view_rows[3];

void *RR_heapAlloc(s32 heap, u32 size);
void RR_heapFree(s32 heap, void *ptr);
void RR_nodeRemoveList(Node *n);
void RR_vec4Zero(Vec4f *q);
void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void RR_vec4Add(Vec4f *a, Vec4f *b, Vec4f *out);

// Clears the pool and chains every entry onto the free list.

void RR_instPoolInit(void) {
    u32 i;
    s32 j;

    if (s_inst_pool != NULL) {
        RR_heapFree(HEAP_GENERAL, s_inst_pool);
    }
    s_inst_pool = RR_heapAlloc(HEAP_GENERAL, g_inst_pool_size * sizeof(Inst));
    s_inst_free = s_inst_pool;
    for (i = 0; i < g_inst_pool_size - 1; i++) {
        s_inst_pool[i].type = INST_TYPE_NONE;
        s_inst_pool[i].owner.link = NULL;
        RR_vec4Zero(&s_inst_pool[i].unk18);
        s_inst_pool[i].model = NULL;
        s_inst_pool[i].lod = 0;
        s_inst_pool[i].shared = 0;
        for (j = 0; j < 4; j++) {
            s_inst_pool[i].mtx_bufs[j].mtx[0] = NULL;
            s_inst_pool[i].mtx_bufs[j].mtx[1] = NULL;
        }
        for (j = 0; j < 3; j++) {
            s_inst_pool[i].lods[j] = NULL;
            s_inst_pool[i].list[j] = NULL;
            s_inst_pool[i].tex_count[j] = 0;
        }
        for (j = 0; j < 4; j++) {
            s_inst_pool[i].lod_dist[j] = 0;
        }
        s_inst_pool[i].prev = NULL;
        s_inst_pool[i].next = &s_inst_pool[i + 1];
    }
    s_inst_pool[g_inst_pool_size - 1].type = INST_TYPE_NONE;
    s_inst_pool[g_inst_pool_size - 1].owner.link = NULL;
    RR_vec4Zero(&s_inst_pool[i].unk18);
    s_inst_pool[g_inst_pool_size - 1].model = NULL;
    s_inst_pool[g_inst_pool_size - 1].lod = 0;
    s_inst_pool[g_inst_pool_size - 1].shared = 0;
    for (j = 0; j < 4; j++) {
        s_inst_pool[g_inst_pool_size - 1].mtx_bufs[j].mtx[0] = NULL;
        s_inst_pool[g_inst_pool_size - 1].mtx_bufs[j].mtx[1] = NULL;
    }
    for (j = 0; j < 3; j++) {
        s_inst_pool[g_inst_pool_size - 1].lods[j] = NULL;
        s_inst_pool[g_inst_pool_size - 1].list[j] = NULL;
        s_inst_pool[g_inst_pool_size - 1].tex_count[j] = 0;
    }
    for (j = 0; j < 4; j++) {
        s_inst_pool[g_inst_pool_size - 1].lod_dist[j] = 0;
    }
    s_inst_pool[g_inst_pool_size - 1].prev = NULL;
    s_inst_pool[g_inst_pool_size - 1].next = NULL;
}

void RR_instFree(Inst *p) {
    Inst *head;
    s32 j;
    s32 i;

    s_inst_used--;
    if (p == NULL || p->type == INST_TYPE_NONE) {
        return;
    }
    p->type = INST_TYPE_NONE;
    p->owner.link = NULL;
    RR_vec4Zero(&p->unk18);
    p->model = NULL;
    p->lod = 0;
    for (i = 0; i < 4; i++) {
        if (p->mtx_bufs[i].mtx[0] != NULL) {
            RR_heapFree(HEAP_CELLS, p->mtx_bufs[i].mtx[0]);
        }
        p->mtx_bufs[i].mtx[0] = NULL;
        if (p->mtx_bufs[i].mtx[1] != NULL) {
            RR_heapFree(HEAP_CELLS, p->mtx_bufs[i].mtx[1]);
        }
        p->mtx_bufs[i].mtx[1] = NULL;
    }
    for (j = 0; j < 3; j++) {
        if (p->lods[j] != NULL) {
            RR_nodeRemoveList(p->lods[j]);
        }
        p->lods[j] = NULL;
        if (!p->shared && p->list[j] != NULL) {
            RR_heapFree(HEAP_CELLS, p->list[j]);
        }
        p->list[j] = NULL;
        p->tex_count[j] = 0;
    }
    p->shared = 0;
    for (j = 0; j < 4; j++) {
        p->lod_dist[j] = 0;
    }
    head = s_inst_free;
    p->prev = NULL;
    s_inst_free = p;
    p->next = head;
}

Inst *RR_instAlloc(void) {
    Inst *p;

    s_inst_used++;
    p = s_inst_free;
    if (p != NULL) {
        s_inst_free = p->next;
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

void RR_instSetLodOffsets(Vec4f *pos) {
    RR_vec4Copy(pos, &s_lod_offsets);
}

void RR_instUpdateLod(Inst *p) {
    Vec4f d;
    s32 lod = 0;
    f32 dist;
    u16 old;
    Node *m;

    if (p->model->flags & NODE_FLAG_HIDDEN) {
        return;
    }
    // Inferred: the same call in both branches. egcs merges them, but no longer derives the second
    // address (.rider) from the first one's register, as in the ROM.
    // The original may have been two f32 [4] arrays, one of them read one past its end (it matches too).
    if (p->type == INST_TYPE_RIDER) {
        RR_vec4Add(&g_lod_dists.base, &s_lod_offsets, &d);
    } else {
        RR_vec4Add(&g_lod_dists.base, &s_lod_offsets, &d);
    }
    if (p->type == INST_TYPE_RIDER) {
        RR_vec4Add(&d, &g_lod_dists.rider, &d);
    }
    dist = p->lod_dist[g_view_camera];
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
