// Decals (0x80079950 - 0x80079D08): their pool and the list of those shown (decal.h).
#include "common.h"
#include "decal.h"

extern u32 D_800BC9AC;          // how many there are
extern Decal *D_800A76B8;       // all of them
extern s32 D_800A76BC;          // in use
extern Decal *D_800DACC4;       // free list

void *RR_heapAlloc(s32 heap, u32 size);
void RR_heapFree(s32 heap, void *ptr);
void RR_nodeRemoveList(Node *n);

void func_80079950(void) {
    s16 i;

    if (D_800A76B8 != NULL) {
        RR_heapFree(0, D_800A76B8);
    }
    D_800A76B8 = RR_heapAlloc(0, D_800BC9AC * sizeof(Decal));
    D_800DACC4 = D_800A76B8;
    for (i = 0; i < D_800BC9AC - 1; i++) {
        D_800A76B8[i].type = 0;
        D_800A76B8[i].pos.x = D_800A76B8[i].pos.y = D_800A76B8[i].pos.z = 0.0f;
        D_800A76B8[i].rot.x = D_800A76B8[i].rot.y = D_800A76B8[i].rot.z = 0.0f;
        D_800A76B8[i].rot.w = 1.0f;
        D_800A76B8[i].unk24 = -1;
        D_800A76B8[i].model = NULL;
        D_800A76B8[i].unk28 = 0;
        D_800A76B8[i].prev = NULL;
        D_800A76B8[i].next = &D_800A76B8[i + 1];
    }
    D_800A76B8[D_800BC9AC - 1].type = 0;
    D_800A76B8[D_800BC9AC - 1].pos.x = D_800A76B8[D_800BC9AC - 1].pos.y = D_800A76B8[D_800BC9AC - 1].pos.z = 0.0f;
    D_800A76B8[D_800BC9AC - 1].rot.x = D_800A76B8[D_800BC9AC - 1].rot.y = D_800A76B8[D_800BC9AC - 1].rot.z = 0.0f;
    D_800A76B8[D_800BC9AC - 1].rot.w = 1.0f;
    D_800A76B8[D_800BC9AC - 1].unk24 = -1;
    D_800A76B8[D_800BC9AC - 1].model = NULL;
    D_800A76B8[D_800BC9AC - 1].unk28 = 0;
    D_800A76B8[D_800BC9AC - 1].prev = NULL;
    D_800A76B8[D_800BC9AC - 1].next = NULL;
}

void RR_decalFree(Decal *p) {
    D_800A76BC--;
    if (p != NULL && p->type != 0) {
        p->type = 0;
        p->pos.x = p->pos.y = p->pos.z = 0.0f;
        p->rot.x = p->rot.y = p->rot.z = 0.0f;
        p->rot.w = 1.0f;
        p->unk24 = -1;
        RR_nodeRemoveList(p->model);
        p->model = NULL;
        p->unk28 = 0;
        p->prev = NULL;
        p->next = D_800DACC4;
        D_800DACC4 = p;
    }
}

Decal *func_80079BB4(void) {
    Decal *p;

    D_800A76BC++;
    p = D_800DACC4;
    if (p != NULL) {
        D_800DACC4 = p->next;
        p->next = NULL;
    }
    return p;
}

void func_80079BE4(Decal **p) {
    Decal *d = *p;
    s32 last = d == D_800DACC0;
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
        D_800DACC0 = prev;
    }
}

void RR_decalListFree(Decal *list) {
    while (list->next != NULL) {
        func_80079BE4(&list->next);
    }
    func_80079BE4(&list);
}

void func_80079CCC(Decal **list, Decal *p) {
    Decal *old = *list;

    if (old != NULL) {
        *list = p;
        p->prev = NULL;
        (*list)->next = old;
        old->prev = p;
    } else {
        D_800DACC0 = p;
        *list = p;
        p->prev = NULL;
        (*list)->next = NULL;
    }
}
