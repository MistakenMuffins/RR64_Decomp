#ifndef MEM_LAYOUT_H
#define MEM_LAYOUT_H

// How much memory each pool gets, and the buffers for the screen (mem_layout.c).
#include "common.h"

// How much RR_memLayoutInit makes room for: entries in the pools, the largest screen.
extern u32 g_bike_pool_size;    // bikes and riders
extern u32 g_prop_pool_size;
extern u32 g_traffic_pool_size;
extern u32 g_inst_pool_size;
extern u32 g_node_pool_size;
extern u32 g_decal_pool_size;
extern u32 g_link_pool_size;
extern u32 g_gfx_list_size;     // display list commands for a frame
extern u32 g_screen_width_max;
extern u32 g_screen_height_max;

void RR_memLayoutInit(u16 hires);

#endif
