// Heap allocator: up to 16 heaps, each a chain of blocks with 8-byte headers ending in a
// used block of size 0 (0x8001BCF0 - 0x8001C1C0). heap_init, heap_alloc, heap_alloc_at and
// heap_free don't match yet; attempts in nonmatching/heap.c.
#include "common.h"
#include "include_asm.h"

typedef struct HeapBlock {
    s32 size;       // payload bytes after the header and padding
    s16 align;
    u8 used;        // the terminating block is used with size 0
    u8 pad;         // bytes between the header and the aligned payload
} HeapBlock;

#define BLOCK_DATA(b) ((u8 *)(b) + ((b)->pad + 8))
#define BLOCK_HDR(b) ((u8 *)BLOCK_DATA(b) - (u8 *)(b))  // header + padding
#define BLOCK_NEXT(b) ((HeapBlock *)((u8 *)(b) + ((b)->size + 8) + (b)->pad))

extern s32 g_heap_size[16];         // D_800BBD40
extern HeapBlock *g_heap_base[16];  // D_800BBD00

void heap_reset_all(void) {
    s32 i;

    for (i = 0; i < 16; i++) {
        g_heap_base[i] = 0;
        g_heap_size[i] = 0;
    }
}

void heap_reset(s32 heap) {
    g_heap_size[heap] = 0;
    g_heap_base[heap] = 0;
}

// (heap, base, size, align): one free block over the whole area plus the end block.
INCLUDE_ASM("asm/nonmatchings/heap", heap_init);

// First fit; splits the block when the rest can hold a header and its padding.
INCLUDE_ASM("asm/nonmatchings/heap", heap_alloc);

// Allocates size bytes at a fixed address inside a block.
INCLUDE_ASM("asm/nonmatchings/heap", heap_alloc_at);

// Frees the block whose payload is ptr, merging free neighbours on the way.
INCLUDE_ASM("asm/nonmatchings/heap", heap_free);
