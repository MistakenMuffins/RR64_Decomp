// Link pool (0x8001C850 - 0x8001CE78): a free list of 0x30-byte links like node.c's pool,
// plus RR_memLayoutInit, which sets the pool sizes and allocates the framebuffers and work
// buffers for low (320x240) or high (640x240) resolution.
#include "common.h"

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

extern void *RR_heapAlloc(s32 heap, s32 size);
extern void *RR_heapAllocAt(s32 heap, s32 size, void *addr);
extern void RR_heapFree(s32 heap, void *ptr);
extern void RR_poolsAlloc(void);
void RR_linkFree(Link *p);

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
void RR_linkPoolInit(void) {
    s16 i;
    Link *p;

    D_8009DCA4 = 0;
    if (D_8009DCA0 != NULL) {
        RR_heapFree(0, D_8009DCA0);
    }
    p = RR_heapAlloc(0, D_800BC9A4 * sizeof(Link));
    D_8009DCA0 = p;
    D_800BC990 = p;
    for (i = 0; i < D_800BC9A4 - 1; i++) {
        p[i].unk0 = NULL;
        p[i].unk4 = NULL;
        p[i].unk8 = p[i].unkC = p[i].unk10 = p[i].unk18 = p[i].unk1C = p[i].unk20 = 0.0f;
        p[i].unk14 = 1.0f;
        p[i].unk24 = -1;
        p[i].unk26 = 0;
        p[i].prev = NULL;
        p[i].next = &p[i + 1];
    }
    D_8009DCA0[D_800BC9A4 - 1].unk0 = NULL;
    D_8009DCA0[D_800BC9A4 - 1].unk4 = NULL;
    D_8009DCA0[D_800BC9A4 - 1].unk8 = D_8009DCA0[D_800BC9A4 - 1].unkC =
        D_8009DCA0[D_800BC9A4 - 1].unk10 = D_8009DCA0[D_800BC9A4 - 1].unk18 = D_8009DCA0[D_800BC9A4 - 1].unk1C =
        D_8009DCA0[D_800BC9A4 - 1].unk20 = 0.0f;
    D_8009DCA0[D_800BC9A4 - 1].unk14 = 1.0f;
    D_8009DCA0[D_800BC9A4 - 1].unk24 = -1;
    D_8009DCA0[D_800BC9A4 - 1].unk26 = 0;
    D_8009DCA0[D_800BC9A4 - 1].prev = NULL;
    D_8009DCA0[D_800BC9A4 - 1].next = NULL;
}

// Clears a link and puts it back on the free list.
void RR_linkFree(Link *p) {
    Link *next;
    f32 zero;
    f32 one;

    D_8009DCA4--;
    if (p != NULL && p->unk0 != NULL) {
        zero = 0.0f;
        one = 1.0f;
        next = D_800BC990;
        p->unk0 = NULL;
        p->unk4 = NULL;
        p->unk24 = -1;
        p->unk26 = 0;
        p->prev = NULL;
        D_800BC990 = p;
        p->unk20 = zero;
        p->unk1C = zero;
        p->unk18 = zero;
        p->unk10 = zero;
        p->unkC = zero;
        p->unk8 = zero;
        p->unk14 = one;
        p->next = next;
    }
}

// Takes a link off the free list.
Link *RR_linkAlloc(void) {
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
        D_800BC9CC = 240;
        D_800BC9C4 = 640;
        D_800BC9BC = 2500;
        g_inst_count = 125;
        D_800BC9A4 = 128;
        D_800BC9AC = 32;
        D_800BC9C8 = 20;
        D_800BC9B8 = 20;
        D_800BC9C0 = 14;
        D_800D6868[0] = RR_heapAllocAt(0, 0x4B000, (void *)0x804C0000);
        D_800D6868[1] = RR_heapAllocAt(0, D_800BC9CC * D_800BC9C4 * 2, (void *)0x80400000);
        D_800D6860 = RR_heapAllocAt(0, D_800BC9CC * D_800BC9C4 * 2, (void *)0x80300000);
        D_800D6854 = RR_heapAllocAt(0, 0x400, (void *)0x80280000);
        D_800D6858 = RR_heapAllocAt(0, 0x10000, (void *)0x80210000);
        D_800D6850 = D_800D6858 + 0x10000;
        D_800BC9A0 = 18000;
        D_800AC658[0] = RR_heapAlloc(0, D_800BC9A0 * 8 + 0x140);
        D_800AC658[1] = RR_heapAlloc(0, D_800BC9A0 * 8 + 0x140);
        D_800BC9B0 = 650;
        D_800B6550[0] = RR_heapAlloc(0, D_800BC9B0 * 64);
        D_800B6550[1] = RR_heapAlloc(0, D_800BC9B0 * 64);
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
        D_800D6868[0] = RR_heapAlloc(0, 0x25800);
        D_800D6868[1] = RR_heapAlloc(0, D_800BC9CC * D_800BC9C4 * 2);
        D_800D6860 = RR_heapAlloc(0, D_800BC9CC * D_800BC9C4 * 2);
        D_800D6854 = RR_heapAlloc(0, 0x400);
        D_800D6858 = RR_heapAlloc(0, 0x2000);
        D_800D6850 = D_800D6858 + 0x2000;
        D_800BC9A0 = 14000;
        D_800AC658[0] = RR_heapAlloc(0, D_800BC9A0 * 8 + 0x140);
        D_800AC658[1] = RR_heapAlloc(0, D_800BC9A0 * 8 + 0x140);
        D_800BC9B0 = 410;
        D_800B6550[0] = RR_heapAlloc(0, D_800BC9B0 * 64);
        D_800B6550[1] = RR_heapAlloc(0, D_800BC9B0 * 64);
    }
    RR_poolsAlloc();
}
