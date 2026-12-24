// Decals (0x80079950 - 0x80079D08): their pool and the list of those shown (decal.h).
#include "common.h"
#include "core/heap.h"
#include "core/mem_layout.h"
#include "gfx/node.h"
#include "world/decal.h"
#include "world/link.h"

Decal *g_decals = NULL;
Decal *g_decal_drawn = NULL;
static Decal *s_decal_pool = NULL;      // all of them
static s32 s_decal_used = 0;            // in use
static Decal *s_decal_free;
Decal *g_decal_oldest;

Node *g_bike_shadows[MAX_RACERS];
Node *g_rider_shadows[MAX_RACERS];

void RR_decalPoolInit(void) {
    s16 i;

    if (s_decal_pool != NULL) {
        RR_heapFree(HEAP_GENERAL, s_decal_pool);
    }
    s_decal_pool = RR_heapAlloc(HEAP_GENERAL, g_decal_pool_size * sizeof(Decal));
    s_decal_free = s_decal_pool;
    for (i = 0; i < g_decal_pool_size - 1; i++) {
        s_decal_pool[i].type = 0;
        s_decal_pool[i].pos.x = s_decal_pool[i].pos.y = s_decal_pool[i].pos.z = 0.0f;
        s_decal_pool[i].rot.x = s_decal_pool[i].rot.y = s_decal_pool[i].rot.z = 0.0f;
        s_decal_pool[i].rot.w = 1.0f;
        s_decal_pool[i].frames_left = -1;
        s_decal_pool[i].model = NULL;
        s_decal_pool[i].unused = 0;
        s_decal_pool[i].prev = NULL;
        s_decal_pool[i].next = &s_decal_pool[i + 1];
    }
    s_decal_pool[g_decal_pool_size - 1].type = 0;
    s_decal_pool[g_decal_pool_size - 1].pos.x = s_decal_pool[g_decal_pool_size - 1].pos.y = s_decal_pool[g_decal_pool_size - 1].pos.z = 0.0f;
    s_decal_pool[g_decal_pool_size - 1].rot.x = s_decal_pool[g_decal_pool_size - 1].rot.y = s_decal_pool[g_decal_pool_size - 1].rot.z = 0.0f;
    s_decal_pool[g_decal_pool_size - 1].rot.w = 1.0f;
    s_decal_pool[g_decal_pool_size - 1].frames_left = -1;
    s_decal_pool[g_decal_pool_size - 1].model = NULL;
    s_decal_pool[g_decal_pool_size - 1].unused = 0;
    s_decal_pool[g_decal_pool_size - 1].prev = NULL;
    s_decal_pool[g_decal_pool_size - 1].next = NULL;
}

void RR_decalFree(Decal *p) {
    s_decal_used--;
    if (p != NULL && p->type != 0) {
        p->type = 0;
        p->pos.x = p->pos.y = p->pos.z = 0.0f;
        p->rot.x = p->rot.y = p->rot.z = 0.0f;
        p->rot.w = 1.0f;
        p->frames_left = -1;
        RR_nodeRemoveList(p->model);
        p->model = NULL;
        p->unused = 0;
        p->prev = NULL;
        p->next = s_decal_free;
        s_decal_free = p;
    }
}

Decal *RR_decalAlloc(void) {
    Decal *p;

    s_decal_used++;
    p = s_decal_free;
    if (p != NULL) {
        s_decal_free = p->next;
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
