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
    Link *links;

    s_link_used = 0;
    if (s_link_pool != NULL) {
        RR_heapFree(HEAP_GENERAL, s_link_pool);
    }
    links = RR_heapAlloc(HEAP_GENERAL, g_link_pool_size * sizeof(Link));
    s_link_pool = links;
    s_link_free = links;
    for (i = 0; i < g_link_pool_size - 1; i++) {
        links[i].unused_1 = NULL;
        links[i].unused_2 = NULL;
        links[i].rot.x = links[i].rot.y = links[i].rot.z = links[i].pos.x = links[i].pos.y = links[i].pos.z = 0.0f;
        links[i].rot.w = 1.0f;
        links[i].unused_3 = -1;
        links[i].unused_4 = 0;
        links[i].prev = NULL;
        links[i].next = &links[i + 1];
    }
    s_link_pool[g_link_pool_size - 1].unused_1 = NULL;
    s_link_pool[g_link_pool_size - 1].unused_2 = NULL;
    s_link_pool[g_link_pool_size - 1].rot.x = s_link_pool[g_link_pool_size - 1].rot.y =
        s_link_pool[g_link_pool_size - 1].rot.z = s_link_pool[g_link_pool_size - 1].pos.x =
        s_link_pool[g_link_pool_size - 1].pos.y = s_link_pool[g_link_pool_size - 1].pos.z = 0.0f;
    s_link_pool[g_link_pool_size - 1].rot.w = 1.0f;
    s_link_pool[g_link_pool_size - 1].unused_3 = -1;
    s_link_pool[g_link_pool_size - 1].unused_4 = 0;
    s_link_pool[g_link_pool_size - 1].prev = NULL;
    s_link_pool[g_link_pool_size - 1].next = NULL;
}

// Clears a link and puts it back on the free list.
// ROM quirk: only if unused_1 is set, which it never is, so links are never given back.
void RR_linkFree(Link *link) {
    Link *next;
    f32 zero;
    f32 one;

    s_link_used--;
    if (link != NULL && link->unused_1 != NULL) {
        zero = 0.0f;
        one = 1.0f;
        next = s_link_free;
        link->unused_1 = NULL;
        link->unused_2 = NULL;
        link->unused_3 = -1;
        link->unused_4 = 0;
        link->prev = NULL;
        s_link_free = link;
        link->pos.z = zero;
        link->pos.y = zero;
        link->pos.x = zero;
        link->rot.z = zero;
        link->rot.y = zero;
        link->rot.x = zero;
        link->rot.w = one;
        link->next = next;
    }
}

// Takes a link off the free list.
Link *RR_linkAlloc(void) {
    Link *link;

    s_link_used++;
    link = s_link_free;
    if (link != NULL) {
        s_link_free = link->next;
        link->next = NULL;
    }
    return link;
}

// Makes a link the list's head, in front of the old head; nothing calls it.
void RR_linkPush(LinkList *list, Link *link) {
    Link *head = list->head;

    list->head = link;
    if (head != NULL) {
        link->prev = NULL;
        list->head->next = head;
        head->prev = link;
    } else {
        link->prev = NULL;
        list->head->next = NULL;
    }
}

// Unlinks the list's head link and frees it; nothing calls it.
void RR_linkRemove(LinkList *list) {
    Link *link = list->head;
    Link *prev = link->prev;
    Link *next;

    if (prev != NULL) {
        next = link->next;
        RR_linkFree(link);
        if (next != NULL) {
            next->prev = prev;
        }
        prev->next = next;
    } else {
        next = link->next;
        RR_linkFree(link);
        list->head = next;
        if (next != NULL) {
            next->prev = NULL;
        }
    }
}
