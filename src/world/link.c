// Link pool (0x8001C850 - 0x8001CB60): a free list of 0x30-byte links like node.c's pool.
#include "common.h"
#include "core/heap.h"
#include "core/mem_layout.h"
#include "world/link.h"

typedef struct LinkList {
    Link *head;
} LinkList;

static Link *s_link_pool = NULL;
static s32 s_link_used = 0;         // UNUSED: the number in use, only counted, never read
static Link *s_link_free;

u64 g_rsp_yield_data[0x180];

// Allocates the pool (g_link_pool_size links) and chains all of them into the free list, cleared: at the origin, not
// turned. Links hold the place of signs and pickups. Called each time a new state empties the pools; the old pool is
// freed first, which takes back all links that were in use.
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

// Clears a link and puts it at the head of the free list. It never does, see ORIGINAL BUG below.
// UNUSED: only RR_linkRemove calls it, and nothing calls that.
void RR_linkFree(Link *link) {
    Link *next;
    f32 zero;
    f32 one;

    s_link_used--;
    // ORIGINAL BUG: unused_1 is NULL in every link, so none is ever given back. No effect, because nothing frees single
    // links: RR_linkPoolInit takes back all of them. Probably meant: leave links alone that are free already.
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

// Takes the first link off the free list and returns it, for a sign or a pickup (NULL: none left).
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

// Puts a link at the head of a list, in front of the old head, and links the two both ways.
// UNUSED: nothing calls it.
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

// Unlinks a list's head and frees it; the next one becomes the head. A head that has a link before it is taken out of
// the middle instead, and the list's head stays as it was.
// UNUSED: nothing calls it.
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
