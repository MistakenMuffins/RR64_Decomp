#ifndef DECAL_H
#define DECAL_H

// Models left standing in the world, like skid marks (pool and list: 0x80079950 on).
#include "common.h"
#include "model.h"

typedef struct Decal {
    s32 type;               // 2: skid mark
    Vec3f pos;
    Vec4f rot;
    Node *model;            // 0x20
    s32 unk24;
    s32 unk28;
    struct Decal *next;     // 0x2C
    struct Decal *prev;
} Decal; // 0x34

typedef char Decal_size_check[(sizeof(Decal) == 0x34) ? 1 : -1];

extern Decal *D_800A76B0;   // the list, newest first
extern Decal *D_800DACC0;   // its oldest entry

Decal *func_80079BB4(void);                     // takes one off the free list (NULL: none left)
void func_80079BE4(Decal **p);                  // unlinks *p and frees it
void func_80079CCC(Decal **list, Decal *p);     // puts p at the list's head

#endif
