// Link pool (0x8001C850 - 0x8001CB60): a free list of 0x30-byte links like node.c's pool.
#include "common.h"
#include "core/heap.h"
#include "core/mem_layout.h"
#include "world/link.h"

typedef struct LinkList {
    Link *head;
} LinkList;

static Link *s_link_pool = NULL;
static s32 s_link_used = 0;
static Link *s_link_free;

u64 g_rsp_yield_data[0x180];

// Allocates the pool (g_link_pool_size links) and chains them all into the free list.
void RR_linkPoolInit(void) {
    s16 i;
    Link *p;

    s_link_used = 0;
    if (s_link_pool != NULL) {
        RR_heapFree(HEAP_GENERAL, s_link_pool);
    }
    p = RR_heapAlloc(HEAP_GENERAL, g_link_pool_size * sizeof(Link));
    s_link_pool = p;
    s_link_free = p;
    for (i = 0; i < g_link_pool_size - 1; i++) {
        p[i].unused_1 = NULL;
        p[i].unused_2 = NULL;
        p[i].rot.x = p[i].rot.y = p[i].rot.z = p[i].pos.x = p[i].pos.y = p[i].pos.z = 0.0f;
        p[i].rot.w = 1.0f;
        p[i].unused_3 = -1;
        p[i].unused_4 = 0;
        p[i].prev = NULL;
        p[i].next = &p[i + 1];
    }
    s_link_pool[g_link_pool_size - 1].unused_1 = NULL;
    s_link_pool[g_link_pool_size - 1].unused_2 = NULL;
    s_link_pool[g_link_pool_size - 1].rot.x = s_link_pool[g_link_pool_size - 1].rot.y =
        s_link_pool[g_link_pool_size - 1].rot.z = s_link_pool[g_link_pool_size - 1].pos.x = s_link_pool[g_link_pool_size - 1].pos.y =
        s_link_pool[g_link_pool_size - 1].pos.z = 0.0f;
    s_link_pool[g_link_pool_size - 1].rot.w = 1.0f;
    s_link_pool[g_link_pool_size - 1].unused_3 = -1;
    s_link_pool[g_link_pool_size - 1].unused_4 = 0;
    s_link_pool[g_link_pool_size - 1].prev = NULL;
    s_link_pool[g_link_pool_size - 1].next = NULL;
}

// Clears a link and puts it back on the free list.
void RR_linkFree(Link *p) {
    Link *next;
    f32 zero;
    f32 one;

    s_link_used--;
    if (p != NULL && p->unused_1 != NULL) {
        zero = 0.0f;
        one = 1.0f;
        next = s_link_free;
        p->unused_1 = NULL;
        p->unused_2 = NULL;
        p->unused_3 = -1;
        p->unused_4 = 0;
        p->prev = NULL;
        s_link_free = p;
        p->pos.z = zero;
        p->pos.y = zero;
        p->pos.x = zero;
        p->rot.z = zero;
        p->rot.y = zero;
        p->rot.x = zero;
        p->rot.w = one;
        p->next = next;
    }
}

// Takes a link off the free list.
Link *RR_linkAlloc(void) {
    Link *p;

    s_link_used++;
    p = s_link_free;
    if (p != NULL) {
        s_link_free = p->next;
        p->next = NULL;
    }
    return p;
}

// Makes p the list's head, in front of the old head.
void RR_linkPush(LinkList *list, Link *p) {
    Link *head = list->head;

    list->head = p;
    if (head != NULL) {
        p->prev = NULL;
        list->head->next = head;
        head->prev = p;
    } else {
        p->prev = NULL;
        list->head->next = NULL;
    }
}

// Unlinks the list's head link and frees it.
void RR_linkRemove(LinkList *list) {
    Link *p = list->head;
    Link *prev = p->prev;
    Link *next;

    if (prev != NULL) {
        next = p->next;
        RR_linkFree(p);
        if (next != NULL) {
            next->prev = prev;
        }
        prev->next = next;
    } else {
        next = p->next;
        RR_linkFree(p);
        list->head = next;
        if (next != NULL) {
            next->prev = NULL;
        }
    }
}
