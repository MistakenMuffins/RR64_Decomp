#ifndef LINK_H
#define LINK_H

// Links (link.c): pool entries with a place, chained into lists.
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

#endif
