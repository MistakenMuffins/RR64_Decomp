// Link pool (0x8001C850 - 0x8001CE78): a free list of 0x30-byte links like node.c's pool,
// plus RR_memLayoutInit, which sets the pool sizes and allocates the framebuffers and work
// buffers for low (320x240) or high (640x240) resolution.
#include "common.h"
#include "link.h"
#include "gfx.h"

typedef struct LinkList {
    Link *head;
} LinkList;

extern void *RR_heapAlloc(s32 heap, u32 size);
extern void *RR_heapAllocAt(s32 heap, u32 size, u8 *addr);
extern void RR_heapFree(s32 heap, void *ptr);
extern void RR_poolsAlloc(void);
void RR_linkFree(Link *p);

extern Link *s_link_pool;
extern s32 s_link_used;
extern Link *s_link_free;
extern u32 g_gfx_list_size;
extern u32 s_link_pool_size;
extern u32 D_800BC9A8;
extern u32 g_decal_pool_size;
extern u32 s_mtx_pool_size;
extern u32 g_inst_pool_size;
extern u32 g_prop_pool_size;
extern u32 g_node_pool_size;
extern u32 g_bike_pool_size;
extern u32 g_screen_width_max;
extern u32 g_traffic_pool_size;
extern u32 g_screen_height_max;
extern void *g_rsp_output_end;
extern void *g_rsp_stack;
extern u8 *g_rsp_output;
extern void *g_z_buffer;
extern void *g_frame_buffers[2];
extern void *g_gfx_lists[2];

// Allocates the pool (s_link_pool_size links) and chains them all into the free list.
void RR_linkPoolInit(void) {
    s16 i;
    Link *p;

    s_link_used = 0;
    if (s_link_pool != NULL) {
        RR_heapFree(HEAP_GENERAL, s_link_pool);
    }
    p = RR_heapAlloc(HEAP_GENERAL, s_link_pool_size * sizeof(Link));
    s_link_pool = p;
    s_link_free = p;
    for (i = 0; i < s_link_pool_size - 1; i++) {
        p[i].unk0 = NULL;
        p[i].unk4 = NULL;
        p[i].rot.x = p[i].rot.y = p[i].rot.z = p[i].pos.x = p[i].pos.y = p[i].pos.z = 0.0f;
        p[i].rot.w = 1.0f;
        p[i].unk24 = -1;
        p[i].unk26 = 0;
        p[i].prev = NULL;
        p[i].next = &p[i + 1];
    }
    s_link_pool[s_link_pool_size - 1].unk0 = NULL;
    s_link_pool[s_link_pool_size - 1].unk4 = NULL;
    s_link_pool[s_link_pool_size - 1].rot.x = s_link_pool[s_link_pool_size - 1].rot.y =
        s_link_pool[s_link_pool_size - 1].rot.z = s_link_pool[s_link_pool_size - 1].pos.x = s_link_pool[s_link_pool_size - 1].pos.y =
        s_link_pool[s_link_pool_size - 1].pos.z = 0.0f;
    s_link_pool[s_link_pool_size - 1].rot.w = 1.0f;
    s_link_pool[s_link_pool_size - 1].unk24 = -1;
    s_link_pool[s_link_pool_size - 1].unk26 = 0;
    s_link_pool[s_link_pool_size - 1].prev = NULL;
    s_link_pool[s_link_pool_size - 1].next = NULL;
}

// Clears a link and puts it back on the free list.
void RR_linkFree(Link *p) {
    Link *next;
    f32 zero;
    f32 one;

    s_link_used--;
    if (p != NULL && p->unk0 != NULL) {
        zero = 0.0f;
        one = 1.0f;
        next = s_link_free;
        p->unk0 = NULL;
        p->unk4 = NULL;
        p->unk24 = -1;
        p->unk26 = 0;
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

// Screen size, pool sizes, framebuffers and work buffers; hires: 640 wide, buffers at fixed
// addresses in the expansion pak.
void RR_memLayoutInit(u16 hires) {
    if (hires) {
        g_screen_height_max = 240;
        g_screen_width_max = 640;
        g_node_pool_size = 2500;
        g_inst_pool_size = 125;
        s_link_pool_size = 128;
        g_decal_pool_size = 32;
        g_traffic_pool_size = 20;
        g_prop_pool_size = 20;
        g_bike_pool_size = 14;
        g_frame_buffers[0] = RR_heapAllocAt(HEAP_GENERAL, 0x4B000, (u8 *)0x804C0000);
        g_frame_buffers[1] = RR_heapAllocAt(HEAP_GENERAL, g_screen_height_max * g_screen_width_max * 2,
                                            (u8 *)0x80400000);
        g_z_buffer = RR_heapAllocAt(HEAP_GENERAL, g_screen_height_max * g_screen_width_max * 2, (u8 *)0x80300000);
        g_rsp_stack = RR_heapAllocAt(HEAP_GENERAL, 0x400, (u8 *)0x80280000);
        g_rsp_output = RR_heapAllocAt(HEAP_GENERAL, 0x10000, (u8 *)0x80210000);
        g_rsp_output_end = g_rsp_output + 0x10000;
        g_gfx_list_size = 18000;
        g_gfx_lists[0] = RR_heapAlloc(HEAP_GENERAL, g_gfx_list_size * 8 + 0x140);
        g_gfx_lists[1] = RR_heapAlloc(HEAP_GENERAL, g_gfx_list_size * 8 + 0x140);
        s_mtx_pool_size = 650;
        g_mtx_pool[0] = RR_heapAlloc(HEAP_GENERAL, s_mtx_pool_size * 64);
        g_mtx_pool[1] = RR_heapAlloc(HEAP_GENERAL, s_mtx_pool_size * 64);
    } else {
        g_screen_height_max = 240;
        g_screen_width_max = 320;
        g_inst_pool_size = 100;
        g_node_pool_size = 1500;
        s_link_pool_size = 96;
        D_800BC9A8 = 0;
        g_decal_pool_size = 20;
        g_traffic_pool_size = 8;
        g_prop_pool_size = 8;
        g_bike_pool_size = 14;
        g_frame_buffers[0] = RR_heapAlloc(HEAP_GENERAL, 0x25800);
        g_frame_buffers[1] = RR_heapAlloc(HEAP_GENERAL, g_screen_height_max * g_screen_width_max * 2);
        g_z_buffer = RR_heapAlloc(HEAP_GENERAL, g_screen_height_max * g_screen_width_max * 2);
        g_rsp_stack = RR_heapAlloc(HEAP_GENERAL, 0x400);
        g_rsp_output = RR_heapAlloc(HEAP_GENERAL, 0x2000);
        g_rsp_output_end = g_rsp_output + 0x2000;
        g_gfx_list_size = 14000;
        g_gfx_lists[0] = RR_heapAlloc(HEAP_GENERAL, g_gfx_list_size * 8 + 0x140);
        g_gfx_lists[1] = RR_heapAlloc(HEAP_GENERAL, g_gfx_list_size * 8 + 0x140);
        s_mtx_pool_size = 410;
        g_mtx_pool[0] = RR_heapAlloc(HEAP_GENERAL, s_mtx_pool_size * 64);
        g_mtx_pool[1] = RR_heapAlloc(HEAP_GENERAL, s_mtx_pool_size * 64);
    }
    RR_poolsAlloc();
}
