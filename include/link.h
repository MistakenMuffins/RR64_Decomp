#ifndef LINK_H
#define LINK_H

// Links (link.c): pool entries with a place, chained into lists.
#include "common.h"

typedef struct Link {
    void *unk0;
    void *unk4;
    Vec4f rot;
    Vec3f pos;              // 0x18
    s16 unk24;
    s16 unk26;
    struct Link *prev;
    struct Link *next;
} Link;

#endif
