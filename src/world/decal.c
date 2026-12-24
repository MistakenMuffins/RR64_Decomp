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
static s32 s_decal_used = 0;            // UNUSED: the number in use, only counted, never read
static Decal *s_decal_free;
Decal *g_decal_oldest;

Node *g_bike_shadows[MAX_RACERS];
Node *g_rider_shadows[MAX_RACERS];

// Allocates the pool of decals (g_decal_pool_size of them, for skid marks) and puts all of it on the free list. Called
// once at start-up; an older pool would be freed first.
// Every entry is cleared (type 0: free) and linked to the one after it; the last one ends the list.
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

// Clears a decal, takes its model's nodes away and puts it at the head of the free list. One that is NULL or free
// already (type 0) is left alone. It doesn't unlink the decal from the list it is in: RR_decalRemove does that.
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

// Takes the first decal off the free list and returns it (NULL: none left). What it holds is for the caller to fill in,
// the type too: with type 0 it could not be freed again.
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

// Takes the decal at *decal_ptr out of its list and frees it. One with another before it is unlinked from both
// neighbours; the list's head is replaced in *decal_ptr by the next one. If it was the oldest, g_decal_oldest moves on
// to the one before it.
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

// Frees a whole list: removes the second one until only the head is left, then the head.
// UNUSED: nothing calls it.
void RR_decalListFree(Decal *list) {
    while (list->next != NULL) {
        RR_decalRemove(&list->next);
    }
    RR_decalRemove(&list);
}

// Puts a decal at the head of a list, in front of the old head. The first one in an empty list is also the oldest,
// which is the one to go when the pool runs out (RR_skidMarksAdd).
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
