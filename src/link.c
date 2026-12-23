// Link pool (0x8001C850 - 0x8001CE78): a free list of 0x30-byte links like node.c's pool,
// plus mem_layout_init, which sets the pool sizes and allocates the framebuffers and work
// buffers for low (320x240) or high (640x240) resolution. link_pool_init and link_free don't
// match yet; attempts in nonmatching/link.c.
#include "common.h"
#include "include_asm.h"

typedef struct Link {
    void *unk0;
    void *unk4;
    f32 unk8;
    f32 unkC;
    f32 unk10;
    f32 unk14;
    f32 unk18;
    f32 unk1C;
    f32 unk20;
    s16 unk24;
    s16 unk26;
    struct Link *prev;
    struct Link *next;
} Link;

typedef struct LinkList {
    Link *head;
} LinkList;

extern void *heap_alloc(s32 heap, s32 size);
extern void *heap_alloc_at(s32 heap, s32 size, void *addr);
extern void heap_free(s32 heap, void *ptr);
extern void func_80046030(void);
void link_free(Link *p);

extern Link *D_8009DCA0;           // the pool
extern s32 D_8009DCA4;             // links in use
extern Link *D_800BC990;           // free list
extern u32 D_800BC9A0;
extern u32 D_800BC9A4;             // pool size
extern u32 D_800BC9A8;
extern u32 D_800BC9AC;
extern u32 D_800BC9B0;
extern u32 g_inst_count;
extern u32 D_800BC9B8;
extern u32 D_800BC9BC;
extern u32 D_800BC9C0;
extern u32 D_800BC9C4;
extern u32 D_800BC9C8;
extern u32 D_800BC9CC;
extern void *D_800D6850;
extern void *D_800D6854;
extern u8 *D_800D6858;
extern void *D_800D6860;
extern void *D_800D6868[2];
extern void *D_800AC658[2];
extern void *D_800B6550[2];

// Allocates the pool (D_800BC9A4 links) and chains them all into the free list.
INCLUDE_ASM("asm/nonmatchings/link", link_pool_init);

// Clears a link and puts it back on the free list.
INCLUDE_ASM("asm/nonmatchings/link", link_free);

// Takes a link off the free list.
Link *link_alloc(void) {
    Link *p;

    D_8009DCA4++;
    p = D_800BC990;
    if (p != NULL) {
        D_800BC990 = p->next;
        p->next = NULL;
    }
    return p;
}

// Makes p the list's head, in front of the old head.
void link_push(LinkList *list, Link *p) {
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
void link_remove(LinkList *list) {
    Link *p = list->head;
    Link *prev = p->prev;
    Link *next;

    if (prev != NULL) {
        next = p->next;
        link_free(p);
        if (next != NULL) {
            next->prev = prev;
        }
        prev->next = next;
    } else {
        next = p->next;
        link_free(p);
        list->head = next;
        if (next != NULL) {
            next->prev = NULL;
        }
    }
}

// Screen size, pool sizes, framebuffers and work buffers; hires: 640 wide, buffers at fixed
// addresses in the expansion pak.
void mem_layout_init(u16 hires) {
    if (hires) {
        D_800BC9CC = 240;
        D_800BC9C4 = 640;
        D_800BC9BC = 2500;
        g_inst_count = 125;
        D_800BC9A4 = 128;
        D_800BC9AC = 32;
        D_800BC9C8 = 20;
        D_800BC9B8 = 20;
        D_800BC9C0 = 14;
        D_800D6868[0] = heap_alloc_at(0, 0x4B000, (void *)0x804C0000);
        D_800D6868[1] = heap_alloc_at(0, D_800BC9CC * D_800BC9C4 * 2, (void *)0x80400000);
        D_800D6860 = heap_alloc_at(0, D_800BC9CC * D_800BC9C4 * 2, (void *)0x80300000);
        D_800D6854 = heap_alloc_at(0, 0x400, (void *)0x80280000);
        D_800D6858 = heap_alloc_at(0, 0x10000, (void *)0x80210000);
        D_800D6850 = D_800D6858 + 0x10000;
        D_800BC9A0 = 18000;
        D_800AC658[0] = heap_alloc(0, D_800BC9A0 * 8 + 0x140);
        D_800AC658[1] = heap_alloc(0, D_800BC9A0 * 8 + 0x140);
        D_800BC9B0 = 650;
        D_800B6550[0] = heap_alloc(0, D_800BC9B0 * 64);
        D_800B6550[1] = heap_alloc(0, D_800BC9B0 * 64);
    } else {
        D_800BC9CC = 240;
        D_800BC9C4 = 320;
        g_inst_count = 100;
        D_800BC9BC = 1500;
        D_800BC9A4 = 96;
        D_800BC9A8 = 0;
        D_800BC9AC = 20;
        D_800BC9C8 = 8;
        D_800BC9B8 = 8;
        D_800BC9C0 = 14;
        D_800D6868[0] = heap_alloc(0, 0x25800);
        D_800D6868[1] = heap_alloc(0, D_800BC9CC * D_800BC9C4 * 2);
        D_800D6860 = heap_alloc(0, D_800BC9CC * D_800BC9C4 * 2);
        D_800D6854 = heap_alloc(0, 0x400);
        D_800D6858 = heap_alloc(0, 0x2000);
        D_800D6850 = D_800D6858 + 0x2000;
        D_800BC9A0 = 14000;
        D_800AC658[0] = heap_alloc(0, D_800BC9A0 * 8 + 0x140);
        D_800AC658[1] = heap_alloc(0, D_800BC9A0 * 8 + 0x140);
        D_800BC9B0 = 410;
        D_800B6550[0] = heap_alloc(0, D_800BC9B0 * 64);
        D_800B6550[1] = heap_alloc(0, D_800BC9B0 * 64);
    }
    func_80046030();
}
