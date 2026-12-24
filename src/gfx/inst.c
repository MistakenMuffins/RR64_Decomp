// Instance pool: 0x148-byte entries on a free list, linked lists of them and LOD selection
// (0x8001B600 - 0x8001BCF0).
#include "common.h"
#include "core/heap.h"
#include "core/mem_layout.h"
#include "core/vec.h"
#include "gfx/inst.h"
#include "gfx/node.h"
#include "gfx/view.h"
#include "world/link.h"

static s32 s_inst_used = 0;             // UNUSED: only counted: instances handed out
static Inst *s_inst_pool = NULL;
LodDists g_lod_dists = {
    {25.0f, 225.0f, 400.0f, 1600.0f},   // 5, 15, 20 and 40, squared
    {25.0f, -36.0f, 0.0f, -225.0f},     // riders
};
static Vec4f s_lod_offsets = {0.0f, 0.0f, 0.0f, 0.0f};      // added to g_lod_dists

static Inst *s_inst_free;

// Makes the pool of instances at the start of the game: frees an old one, allocates g_inst_pool_size of them, clears
// each and chains it to the next as the free list. The last one is done after the loop, as it has no next.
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
        RR_vec4Zero(&s_inst_pool[i].unused);
        s_inst_pool[i].model = NULL;
        s_inst_pool[i].lod = 0;
        s_inst_pool[i].shared = 0;
        for (j = 0; j < MAX_PLAYERS; j++) {
            s_inst_pool[i].mtx_bufs[j].mtx[0] = NULL;
            s_inst_pool[i].mtx_bufs[j].mtx[1] = NULL;
        }
        for (j = 0; j < LOD_COUNT; j++) {
            s_inst_pool[i].lods[j] = NULL;
            s_inst_pool[i].list[j] = NULL;
            s_inst_pool[i].tex_count[j] = 0;
        }
        for (j = 0; j < MAX_PLAYERS; j++) {
            s_inst_pool[i].lod_dist[j] = 0;
        }
        s_inst_pool[i].prev = NULL;
        s_inst_pool[i].next = &s_inst_pool[i + 1];
    }
    s_inst_pool[g_inst_pool_size - 1].type = INST_TYPE_NONE;
    s_inst_pool[g_inst_pool_size - 1].owner.link = NULL;
    RR_vec4Zero(&s_inst_pool[i].unused);
    s_inst_pool[g_inst_pool_size - 1].model = NULL;
    s_inst_pool[g_inst_pool_size - 1].lod = 0;
    s_inst_pool[g_inst_pool_size - 1].shared = 0;
    for (j = 0; j < MAX_PLAYERS; j++) {
        s_inst_pool[g_inst_pool_size - 1].mtx_bufs[j].mtx[0] = NULL;
        s_inst_pool[g_inst_pool_size - 1].mtx_bufs[j].mtx[1] = NULL;
    }
    for (j = 0; j < LOD_COUNT; j++) {
        s_inst_pool[g_inst_pool_size - 1].lods[j] = NULL;
        s_inst_pool[g_inst_pool_size - 1].list[j] = NULL;
        s_inst_pool[g_inst_pool_size - 1].tex_count[j] = 0;
    }
    for (j = 0; j < MAX_PLAYERS; j++) {
        s_inst_pool[g_inst_pool_size - 1].lod_dist[j] = 0;
    }
    s_inst_pool[g_inst_pool_size - 1].prev = NULL;
    s_inst_pool[g_inst_pool_size - 1].next = NULL;
}

// Gives an instance back when a thing goes: frees its matrices, its nodes and (unless shared) its display lists, clears
// it and puts it at the head of the free list. Ignores NULL and one that is free already. Doesn't take it out of the
// list it is in: RR_instListFreeHead does.
void RR_instFree(Inst *inst) {
    Inst *head;
    s32 j;
    s32 i;

    s_inst_used--;
    if (inst == NULL || inst->type == INST_TYPE_NONE) {
        return;
    }
    inst->type = INST_TYPE_NONE;
    inst->owner.link = NULL;
    RR_vec4Zero(&inst->unused);
    inst->model = NULL;
    inst->lod = 0;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (inst->mtx_bufs[i].mtx[0] != NULL) {
            RR_heapFree(HEAP_CELLS, inst->mtx_bufs[i].mtx[0]);
        }
        inst->mtx_bufs[i].mtx[0] = NULL;
        if (inst->mtx_bufs[i].mtx[1] != NULL) {
            RR_heapFree(HEAP_CELLS, inst->mtx_bufs[i].mtx[1]);
        }
        inst->mtx_bufs[i].mtx[1] = NULL;
    }
    for (j = 0; j < LOD_COUNT; j++) {
        if (inst->lods[j] != NULL) {
            RR_nodeRemoveList(inst->lods[j]);
        }
        inst->lods[j] = NULL;
        if (!inst->shared && inst->list[j] != NULL) {
            RR_heapFree(HEAP_CELLS, inst->list[j]);
        }
        inst->list[j] = NULL;
        inst->tex_count[j] = 0;
    }
    inst->shared = 0;
    for (j = 0; j < MAX_PLAYERS; j++) {
        inst->lod_dist[j] = 0;
    }
    head = s_inst_free;
    inst->prev = NULL;
    s_inst_free = inst;
    inst->next = head;
}

// Takes an instance from the head of the free list; NULL if there is none left. The caller fills it in and adds it to a
// list.
Inst *RR_instAlloc(void) {
    Inst *inst;

    s_inst_used++;
    inst = s_inst_free;
    if (inst != NULL) {
        s_inst_free = inst->next;
        inst->next = NULL;
    }
    return inst;
}

// Frees the instance *list and closes the gap. With one before it (*list is then a place inside a list) the neighbours
// are linked to each other and *list is left as it was; without, *list becomes the next one.
void RR_instListFreeHead(Inst **list) {
    Inst *head = *list;
    Inst *prev = head->prev;
    Inst *next;

    if (prev != NULL) {
        next = head->next;
        RR_instFree(head);
        if (next != NULL) {
            next->prev = prev;
        }
        prev->next = next;
    } else {
        next = head->next;
        RR_instFree(head);
        *list = next;
        if (next != NULL) {
            next->prev = NULL;
        }
    }
}

// Frees all instances of the list, one after the other from its head. The caller has to clear its own pointer to the
// list.
void RR_instListFree(Inst *list) {
    while (list != NULL) {
        RR_instListFreeHead(&list);
    }
}

// Adds inst at the end of *list: walks to the last one and links the two. An empty list becomes inst alone.
void RR_instListAppend(Inst **list, Inst *inst) {
    Inst *last = *list;

    if (last != NULL) {
        while (last->next != NULL) {
            last = last->next;
        }
        last->next = inst;
        inst->prev = last;
    } else {
        *list = inst;
    }
}

// Adds inst at the start of *list and links the old head to it.
// UNUSED: nothing calls it.
void RR_instListPrepend(Inst **list, Inst *inst) {
    Inst *head = *list;

    if (head != NULL) {
        *list = inst;
        inst->next = head;
        head->prev = inst;
        return;
    }
    *list = inst;
}

// Moves the distances at which the level of detail changes, by copying offsets to s_lod_offsets: metres squared, added
// to g_lod_dists.base. 0 while racing, 5 for the nearest two after the finish.
void RR_instSetLodOffsets(Vec4f *offsets) {
    RR_vec4Copy(offsets, &s_lod_offsets);
}

// Picks which of its three models an instance shows (0: the best) by lod_dist, the squared distance from the current
// view's camera: 0 up to the second distance of g_lod_dists.base, 1 up to the fourth, then 2. s_lod_offsets is added to
// the distances, and .rider for riders. With a split screen it is one level worse. Keeps the old level in prev_lod.
// Does nothing for hidden instances.
void RR_instUpdateLod(Inst *inst) {
    Vec4f max_dists;
    s32 lod = 0;
    f32 dist;
    u16 old_lod;
    Node *model;

    if (inst->model->flags & NODE_FLAG_HIDDEN) {
        return;
    }
    // Inferred: the same call in both branches. egcs merges them, but no longer derives the second
    // address (.rider) from the first one's register, as in the ROM.
    // The original may have been two f32 [4] arrays, one of them read one past its end (it matches too).
    if (inst->type == INST_TYPE_RIDER) {
        RR_vec4Add(&g_lod_dists.base, &s_lod_offsets, &max_dists);
    } else {
        RR_vec4Add(&g_lod_dists.base, &s_lod_offsets, &max_dists);
    }
    if (inst->type == INST_TYPE_RIDER) {
        RR_vec4Add(&max_dists, &g_lod_dists.rider, &max_dists);
    }
    dist = inst->lod_dist[g_view_camera];
    if (!(dist < max_dists.x) && !(dist < max_dists.y)) {
        lod = 1;
        if (!(dist < max_dists.z)) {
            lod = 2;
            if (dist < max_dists.w) {
                lod = 1;
            }
        }
    }
    if (g_view_cols[g_view_layout] * g_view_rows[g_view_layout] >= 2) {
        lod++;
    }
    if (lod >= LOD_COUNT) {
        lod = LOD_COUNT - 1;
    }
    model = inst->lods[lod];
    old_lod = inst->lod;
    inst->lod = lod;
    inst->model = model;
    inst->prev_lod = old_lod;
}
