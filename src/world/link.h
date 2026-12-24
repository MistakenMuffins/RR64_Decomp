#ifndef LINK_H
#define LINK_H

// Links: pool entries with a place, chained into lists (link.c).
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

void RR_linkPoolInit(void);
Link *RR_linkAlloc(void);

extern u64 g_rsp_yield_data[0x180];     // where the RSP saves a graphics task that yields

#endif
