#ifndef HEAP_H
#define HEAP_H

// The heaps: chains of blocks (heap.c).
#include "common.h"

typedef struct HeapBlock {
    s32 size;       // payload bytes after the header and padding
    s16 align;
    u8 used;        // the terminating block is used with size 0
    u8 pad;         // bytes between the header and the aligned payload
} HeapBlock;

#define HEAP_MAX 16     // heaps there is room for (HEAP_ numbers)
#define HEADER_SIZE ((s32)sizeof(HeapBlock))
#define BLOCK_NEXT(b) ((HeapBlock *)((u8 *)(b) + ((b)->size + HEADER_SIZE) + (b)->pad))

extern HeapBlock *g_heap_base[HEAP_MAX];
extern s32 g_heap_size[HEAP_MAX];

// heap: HEAP_ number. Allocating never fails: when nothing is large enough it doesn't return.
void RR_heapResetAll(void);
void RR_heapInit(s32 heap, HeapBlock *base, s32 size, s32 align);
void *RR_heapAlloc(s32 heap, u32 size);
void *RR_heapAllocAt(s32 heap, u32 size, u8 *addr);     // at a fixed address
void RR_heapFree(s32 heap, void *ptr);

#endif
