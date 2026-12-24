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

// Allocates the pool and puts all of it on the free list.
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
    s_decal_pool[g_decal_pool_size - 1].pos.x = s_decal_pool[g_decal_pool_size - 1].pos.y =
        s_decal_pool[g_decal_pool_size - 1].pos.z = 0.0f;
    s_decal_pool[g_decal_pool_size - 1].rot.x = s_decal_pool[g_decal_pool_size - 1].rot.y =
        s_decal_pool[g_decal_pool_size - 1].rot.z = 0.0f;
    s_decal_pool[g_decal_pool_size - 1].rot.w = 1.0f;
    s_decal_pool[g_decal_pool_size - 1].frames_left = -1;
    s_decal_pool[g_decal_pool_size - 1].model = NULL;
    s_decal_pool[g_decal_pool_size - 1].unused = 0;
    s_decal_pool[g_decal_pool_size - 1].prev = NULL;
    s_decal_pool[g_decal_pool_size - 1].next = NULL;
}

// Clears a decal with its model and puts it back on the free list.
void RR_decalFree(Decal *decal) {
    s_decal_used--;
    if (decal != NULL && decal->type != 0) {
        decal->type = 0;
        decal->pos.x = decal->pos.y = decal->pos.z = 0.0f;
        decal->rot.x = decal->rot.y = decal->rot.z = 0.0f;
        decal->rot.w = 1.0f;
        decal->frames_left = -1;
        RR_nodeRemoveList(decal->model);
        decal->model = NULL;
        decal->unused = 0;
        decal->prev = NULL;
        decal->next = s_decal_free;
        s_decal_free = decal;
    }
}

// Takes a decal off the free list (NULL: none left).
Decal *RR_decalAlloc(void) {
    Decal *decal;

    s_decal_used++;
    decal = s_decal_free;
    if (decal != NULL) {
        s_decal_free = decal->next;
        decal->next = NULL;
    }
    return decal;
}

// Takes a decal out of its list and frees it. If decal_ptr is the list's head, that then points to the next one.
void RR_decalRemove(Decal **decal_ptr) {
    Decal *decal = *decal_ptr;
    s32 was_oldest = decal == g_decal_oldest;
    Decal *prev = NULL;
    Decal *next;

    if (decal->prev != NULL) {
        next = decal->next;
        prev = decal->prev;
        RR_decalFree(decal);
        if (next != NULL) {
            next->prev = prev;
        }
        prev->next = next;
    } else {
        next = decal->next;
        RR_decalFree(decal);
        *decal_ptr = next;
        if (next != NULL) {
            next->prev = NULL;
        }
    }
    if (was_oldest) {
        g_decal_oldest = prev;
    }
}

// Frees a whole list; nothing calls it.
void RR_decalListFree(Decal *list) {
    while (list->next != NULL) {
        RR_decalRemove(&list->next);
    }
    RR_decalRemove(&list);
}

// Puts a decal at the head of a list.
void RR_decalPush(Decal **list, Decal *decal) {
    Decal *old = *list;

    if (old != NULL) {
        *list = decal;
        decal->prev = NULL;
        (*list)->next = old;
        old->prev = decal;
    } else {
        g_decal_oldest = decal;
        *list = decal;
        decal->prev = NULL;
        (*list)->next = NULL;
    }
}
