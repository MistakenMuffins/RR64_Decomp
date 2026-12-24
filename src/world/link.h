#ifndef LINK_H
#define LINK_H

// Links: pool entries with a place, chained into lists; and how much memory each pool gets (link.c).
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

// How much RR_memLayoutInit makes room for: entries in the pools, the largest screen.
extern u32 g_bike_pool_size;    // bikes and riders
extern u32 g_prop_pool_size;
extern u32 g_traffic_pool_size;
extern u32 g_inst_pool_size;
extern u32 g_node_pool_size;
extern u32 g_decal_pool_size;
extern u32 g_gfx_list_size;
extern u32 g_screen_width_max;
extern u32 g_screen_height_max;

void RR_memLayoutInit(u16 hires);

#endif
