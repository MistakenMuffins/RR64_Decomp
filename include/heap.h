#ifndef HEAP_H
#define HEAP_H

// The heaps' blocks (heap.c).
#include "common.h"

typedef struct HeapBlock {
    s32 size;       // payload bytes after the header and padding
    s16 align;
    u8 used;        // the terminating block is used with size 0
    u8 pad;         // bytes between the header and the aligned payload
} HeapBlock;

#define HEADER_SIZE ((s32)sizeof(HeapBlock))
#define BLOCK_NEXT(b) ((HeapBlock *)((u8 *)(b) + ((b)->size + HEADER_SIZE) + (b)->pad))

extern s32 g_heap_size[16];         // D_800BBD40
extern HeapBlock *g_heap_base[16];  // D_800BBD00

void RR_heapBarDraw(s32 heap);      // profile.c

#endif
