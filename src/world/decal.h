#ifndef DECAL_H
#define DECAL_H

// Models left standing in the world, like skid marks (pool and list: 0x80079950 on).
#include "common.h"
#include "gfx/model.h"

// Index in g_decal_models.
enum {
    DECAL_MODEL_BIKE_SHADOW = 1,
    DECAL_MODEL_RIDER_SHADOW = 2,
    DECAL_MODEL_FRONT_SKID = 3,         // the marks of the two wheels
    DECAL_MODEL_REAR_SKID = 4
};

typedef struct Decal {
    s32 type;               // DECAL_TYPE_SKID_MARK
    Vec3f pos;
    Vec4f rot;
    Node *model;            // 0x20
    s32 frames_left;        // counted down each time it is drawn, removed at 0; starts at -1: stays for ever
    s32 unused;             // UNUSED: always 0, never read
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
Decal *RR_decalAlloc(void);                     // takes one off the free list (NULL: none left)
void RR_decalPush(Decal **list, Decal *decal);  // puts it at the list's head
void RR_decalRemove(Decal **decal_ptr);         // unlinks *decal_ptr and frees it

#endif
