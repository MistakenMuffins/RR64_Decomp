#ifndef DECAL_H
#define DECAL_H

// Models left standing in the world, like skid marks (pool and list: 0x80079950 on).
#include "common.h"
#include "gfx/model.h"

typedef struct Decal {
    s32 type;               // 2: skid mark
    Vec3f pos;
    Vec4f rot;
    Node *model;            // 0x20
    s32 frames_left;        // removed when it gets to 0; always -1: for ever
    s32 unused;             // always 0, never read
    struct Decal *next;     // 0x2C
    struct Decal *prev;
} Decal; // 0x34

typedef char Decal_size_check[(sizeof(Decal) == 0x34) ? 1 : -1];

extern Decal *g_decals;         // the list, newest first
extern Decal *g_decal_oldest;   // its oldest entry
extern Decal *g_decal_drawn;    // the one being drawn
extern Node *g_bike_shadows[];  // per racer
extern Node *g_rider_shadows[];

void RR_decalPoolInit(void);
Decal *RR_decalAlloc(void);                 // takes one off the free list (NULL: none left)
void RR_decalPush(Decal **list, Decal *p);  // puts p at the list's head
void RR_decalRemove(Decal **p);             // unlinks *p and frees it

#endif
