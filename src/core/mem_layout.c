// How the memory is shared out (0x8001CB60 - 0x8001CE78): RR_memLayoutInit sets the pool sizes and allocates the
// framebuffers and work buffers for low (320x240) or high (640x240) resolution.
#include "common.h"
#include "core/game_thread.h"
#include "core/heap.h"
#include "core/mem_layout.h"
#include "gfx/video.h"
#include "gfx/view.h"
#include "world/pool.h"

u32 g_gfx_list_size;
u32 g_link_pool_size;
static u32 s_unused_800BC9A8;   // UNUSED: set to 0 for the low resolution, never read
u32 g_decal_pool_size;
static u32 s_mtx_pool_size;     // matrices for a frame
u32 g_inst_pool_size;
u32 g_prop_pool_size;
u32 g_node_pool_size;
u32 g_bike_pool_size;
u32 g_screen_width_max;
u32 g_traffic_pool_size;
u32 g_screen_height_max;

// Shares out the general heap, once at start-up: sets the largest screen size and how many bikes, props, instances and
// so on there can be, then allocates the two frame buffers, the depth buffer, the RSP's work memory, and for each of
// the two frames a display list and matrices. The pools themselves come last (RR_poolsAlloc).
// hires (8 MB): up to 640 x 240, larger pools, the screen buffers at fixed addresses. Else up to 320 x 240, smaller
// pools, everything one after the other.
void RR_memLayoutInit(u16 hires) {
    if (hires) {
        g_screen_height_max = 240;
        g_screen_width_max = 640;
        g_node_pool_size = 2500;
        g_inst_pool_size = 125;
        g_link_pool_size = 128;
        g_decal_pool_size = 32;
        g_traffic_pool_size = 20;
        g_prop_pool_size = 20;
        g_bike_pool_size = 14;
        g_frame_buffers[0] = RR_heapAllocAt(HEAP_GENERAL, 0x4B000, (u8 *)0x804C0000);    // 640 x 240
        g_frame_buffers[1] = RR_heapAllocAt(HEAP_GENERAL, g_screen_height_max * g_screen_width_max * 2,
                                            (u8 *)0x80400000);
        g_z_buffer = RR_heapAllocAt(HEAP_GENERAL, g_screen_height_max * g_screen_width_max * 2, (u8 *)0x80300000);
        g_rsp_stack = RR_heapAllocAt(HEAP_GENERAL, 0x400, (u8 *)0x80280000);
        g_rsp_output = RR_heapAllocAt(HEAP_GENERAL, 0x10000, (u8 *)0x80210000);
        g_rsp_output_end = g_rsp_output + 0x10000;
        g_gfx_list_size = 18000;
        g_gfx_lists[0] = RR_heapAlloc(HEAP_GENERAL, g_gfx_list_size * sizeof(Gfx) + sizeof(ViewportList));
        g_gfx_lists[1] = RR_heapAlloc(HEAP_GENERAL, g_gfx_list_size * sizeof(Gfx) + sizeof(ViewportList));
        s_mtx_pool_size = 650;
        g_mtx_pool[0] = RR_heapAlloc(HEAP_GENERAL, s_mtx_pool_size * sizeof(Mtx));
        g_mtx_pool[1] = RR_heapAlloc(HEAP_GENERAL, s_mtx_pool_size * sizeof(Mtx));
    } else {
        g_screen_height_max = 240;
        g_screen_width_max = 320;
        g_inst_pool_size = 100;
        g_node_pool_size = 1500;
        g_link_pool_size = 96;
        s_unused_800BC9A8 = 0;
        g_decal_pool_size = 20;
        g_traffic_pool_size = 8;
        g_prop_pool_size = 8;
        g_bike_pool_size = 14;
        g_frame_buffers[0] = RR_heapAlloc(HEAP_GENERAL, 0x25800);   // 320 x 240
        g_frame_buffers[1] = RR_heapAlloc(HEAP_GENERAL, g_screen_height_max * g_screen_width_max * 2);
        g_z_buffer = RR_heapAlloc(HEAP_GENERAL, g_screen_height_max * g_screen_width_max * 2);
        g_rsp_stack = RR_heapAlloc(HEAP_GENERAL, 0x400);
        g_rsp_output = RR_heapAlloc(HEAP_GENERAL, 0x2000);
        g_rsp_output_end = g_rsp_output + 0x2000;
        g_gfx_list_size = 14000;
        g_gfx_lists[0] = RR_heapAlloc(HEAP_GENERAL, g_gfx_list_size * sizeof(Gfx) + sizeof(ViewportList));
        g_gfx_lists[1] = RR_heapAlloc(HEAP_GENERAL, g_gfx_list_size * sizeof(Gfx) + sizeof(ViewportList));
        s_mtx_pool_size = 410;
        g_mtx_pool[0] = RR_heapAlloc(HEAP_GENERAL, s_mtx_pool_size * sizeof(Mtx));
        g_mtx_pool[1] = RR_heapAlloc(HEAP_GENERAL, s_mtx_pool_size * sizeof(Mtx));
    }
    RR_poolsAlloc();
}
