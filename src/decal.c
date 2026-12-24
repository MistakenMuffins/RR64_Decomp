// Decals (0x80079950 - 0x80079D08): their pool and the list of those shown (decal.h).
#include "common.h"
#include "decal.h"

extern u32 g_decal_pool_size;          // how many there are
extern Decal *g_decal_pool;       // all of them
extern s32 g_decal_used;          // in use
extern Decal *g_decal_free;

void *RR_heapAlloc(s32 heap, u32 size);
void RR_heapFree(s32 heap, void *ptr);
void RR_nodeRemoveList(Node *n);

void RR_decalPoolInit(void) {
    s16 i;

    if (g_decal_pool != NULL) {
        RR_heapFree(0, g_decal_pool);
    }
    g_decal_pool = RR_heapAlloc(0, g_decal_pool_size * sizeof(Decal));
    g_decal_free = g_decal_pool;
    for (i = 0; i < g_decal_pool_size - 1; i++) {
        g_decal_pool[i].type = 0;
        g_decal_pool[i].pos.x = g_decal_pool[i].pos.y = g_decal_pool[i].pos.z = 0.0f;
        g_decal_pool[i].rot.x = g_decal_pool[i].rot.y = g_decal_pool[i].rot.z = 0.0f;
        g_decal_pool[i].rot.w = 1.0f;
        g_decal_pool[i].frames_left = -1;
        g_decal_pool[i].model = NULL;
        g_decal_pool[i].unk28 = 0;
        g_decal_pool[i].prev = NULL;
        g_decal_pool[i].next = &g_decal_pool[i + 1];
    }
    g_decal_pool[g_decal_pool_size - 1].type = 0;
    g_decal_pool[g_decal_pool_size - 1].pos.x = g_decal_pool[g_decal_pool_size - 1].pos.y = g_decal_pool[g_decal_pool_size - 1].pos.z = 0.0f;
    g_decal_pool[g_decal_pool_size - 1].rot.x = g_decal_pool[g_decal_pool_size - 1].rot.y = g_decal_pool[g_decal_pool_size - 1].rot.z = 0.0f;
    g_decal_pool[g_decal_pool_size - 1].rot.w = 1.0f;
    g_decal_pool[g_decal_pool_size - 1].frames_left = -1;
    g_decal_pool[g_decal_pool_size - 1].model = NULL;
    g_decal_pool[g_decal_pool_size - 1].unk28 = 0;
    g_decal_pool[g_decal_pool_size - 1].prev = NULL;
    g_decal_pool[g_decal_pool_size - 1].next = NULL;
}

void RR_decalFree(Decal *p) {
    g_decal_used--;
    if (p != NULL && p->type != 0) {
        p->type = 0;
        p->pos.x = p->pos.y = p->pos.z = 0.0f;
        p->rot.x = p->rot.y = p->rot.z = 0.0f;
        p->rot.w = 1.0f;
        p->frames_left = -1;
        RR_nodeRemoveList(p->model);
        p->model = NULL;
        p->unk28 = 0;
        p->prev = NULL;
        p->next = g_decal_free;
        g_decal_free = p;
    }
}

Decal *RR_decalAlloc(void) {
    Decal *p;

    g_decal_used++;
    p = g_decal_free;
    if (p != NULL) {
        g_decal_free = p->next;
        p->next = NULL;
    }
    return p;
}

void RR_decalRemove(Decal **p) {
    Decal *d = *p;
    s32 last = d == g_decal_oldest;
    Decal *prev = NULL;
    Decal *next;

    if (d->prev != NULL) {
        next = d->next;
        prev = d->prev;
        RR_decalFree(d);
        if (next != NULL) {
            next->prev = prev;
        }
        prev->next = next;
    } else {
        next = d->next;
        RR_decalFree(d);
        *p = next;
        if (next != NULL) {
            next->prev = NULL;
        }
    }
    if (last) {
        g_decal_oldest = prev;
    }
}

void RR_decalListFree(Decal *list) {
    while (list->next != NULL) {
        RR_decalRemove(&list->next);
    }
    RR_decalRemove(&list);
}

void RR_decalPush(Decal **list, Decal *p) {
    Decal *old = *list;

    if (old != NULL) {
        *list = p;
        p->prev = NULL;
        (*list)->next = old;
        old->prev = p;
    } else {
        g_decal_oldest = p;
        *list = p;
        p->prev = NULL;
        (*list)->next = NULL;
    }
}
