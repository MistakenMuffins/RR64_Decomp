#ifndef LINK_H
#define LINK_H

// Links: pool entries with a place, chained into lists (link.c).
#include "common.h"

typedef struct Link {
    void *unused_1;         // always NULL, so RR_linkFree never puts one back
    void *unused_2;         // UNUSED: always NULL, never read
    Vec4f rot;
    Vec3f pos;              // 0x18
    s16 unused_3;           // UNUSED: always -1, never read
    s16 unused_4;           // UNUSED: always 0, never read
    struct Link *prev;
    struct Link *next;
} Link;

void RR_linkPoolInit(void);
Link *RR_linkAlloc(void);

extern u64 g_rsp_yield_data[0x180];     // where the RSP saves a graphics task that yields

#endif
