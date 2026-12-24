// Heap allocator: up to 16 heaps, each a chain of blocks with 8-byte headers ending in a
// used block of size 0 (0x8001BCF0 - 0x8001C1C0).
#include "common.h"
#include "core/heap.h"

HeapBlock *g_heap_base[HEAP_MAX];       // the first block of each heap
s32 g_heap_size[HEAP_MAX];              // bytes given to RR_heapInit

#define BLOCK_HDR(b) ((u8 *)(b) + ((b)->pad + HEADER_SIZE) - (u8 *)(b))  // header + padding

// The address of a block's payload: behind the header and the padding. An inline function, not a macro: RR_heapFree and
// RR_heapAllocAt only match that way.
static inline u8 *blockData(HeapBlock *b) {
    return (u8 *)b + (b->pad + HEADER_SIZE);
}

// Forgets every heap, at start-up: base and size become 0. The memory itself isn't touched.
void RR_heapResetAll(void) {
    s32 i;

    for (i = 0; i < HEAP_MAX; i++) {
        g_heap_base[i] = 0;
        g_heap_size[i] = 0;
    }
}

// Forgets one heap in the same way.
// UNUSED: nothing calls it
void RR_heapReset(s32 heap) {
    g_heap_size[heap] = 0;
    g_heap_base[heap] = 0;
}

// Makes a heap of the size bytes at base. align (a power of two) is what the addresses that it hands out are divisible
// by. Writes one free block over the whole area, with padding up to the first aligned address, and the end block behind
// it (size 0, in use), at which every search stops.
void RR_heapInit(s32 heap, HeapBlock *base, s32 size, s32 align) {
    HeapBlock *block;
    u32 payload;
    s32 align_mask;

    g_heap_size[heap] = size;
    g_heap_base[heap] = base;
    block = base;
    block->used = 0;
    block->size = size - 16;
    block->align = align;
    align_mask = block->align - 1;
    payload = (u32)block + HEADER_SIZE;
    if (payload & align_mask) {
        block->pad = block->align + (payload & ~align_mask) - payload;
    } else {
        block->pad = 0;
    }
    base->size -= base->pad;
    block = BLOCK_NEXT(base);
    block->used = 1;
    block->size = 0;
    block->align = align;
    block->pad = 0;
}

// Allocates size bytes, rounded up to a multiple of 8, and returns their address. Takes the first free block that is
// large enough. If the rest of it can hold a header, the padding to the next aligned address and some bytes, the rest
// becomes a free block of its own; else the whole block is handed out. Never returns NULL, see ORIGINAL BUG below.
void *RR_heapAlloc(s32 heap, u32 size) {
    HeapBlock *block;
    HeapBlock *rest;
    u32 payload;
    s32 align_mask;
    s32 pad;

    if (size & 7) {
        size = (size & ~7) + 8;
    }
    block = g_heap_base[heap];
    // ORIGINAL BUG: when no block is large enough this loop stays at the end block for ever, and the game hangs.
    // Probably meant to stop there and return NULL, or an error.
    while (block->used || block->size < size) {
        if (block->size != 0) {
            block = BLOCK_NEXT(block);
        }
    }
    block->used = 1;
    if (size + HEADER_SIZE < block->size) {
        rest = (HeapBlock *)((u8 *)block + (size + HEADER_SIZE) + block->pad);
        rest->size = block->size - size - HEADER_SIZE;
        rest->used = 0;
        rest->align = block->align;
        align_mask = rest->align - 1;
        payload = (u32)rest + HEADER_SIZE;
        if (payload & align_mask) {
            rest->pad = block->align + (payload & ~align_mask) - payload;
        } else {
            rest->pad = 0;
        }
        if (rest->pad < rest->size) {
            goto split;
        }
    }
    pad = block->pad;
    return (u8 *)block + (pad + HEADER_SIZE);
split:
    rest->size -= rest->pad;
    block->size = size;
    pad = block->pad;
    return (u8 *)block + (pad + HEADER_SIZE);
}

// Allocates size bytes, rounded up to a multiple of 8, at the address addr: for the frame buffers and the like. Finds
// the block around addr, makes what is before addr a block of its own (or padding, if it is 8 bytes or less), and what
// is behind the new block a free one if it is large enough. Returns addr. It doesn't look whether the block is free, so
// it is only for places where nothing has been allocated yet. See ORIGINAL BUG below.
void *RR_heapAllocAt(s32 heap, u32 size, u8 *addr) {
    HeapBlock *block;
    HeapBlock *rest;
    u8 *end;
    u8 *data;
    u32 payload;
    s32 align_mask;
    s32 align;

    block = g_heap_base[heap];
    if (size & 7) {
        size = (size & ~7) + 8;
    }
    // ORIGINAL BUG: as in RR_heapAlloc, the loop never ends when addr is in no block of this heap or the block is too
    // small, even if size fits exactly (>=). No effect: the addresses in RR_memLayoutInit all fit.
    while (addr < (u8 *)block + HEADER_SIZE || addr >= blockData(block) + block->size
           || size >= (u32)(blockData(block) + block->size - addr)) {
        if (block->size != 0) {
            block = BLOCK_NEXT(block);
        }
    }
    // Cut off what is before addr, unless there is no room for a block of its own.
    end = (u8 *)BLOCK_NEXT(block);
    data = blockData(block);
    if (data + HEADER_SIZE < addr) {
        HeapBlock *h = (HeapBlock *)addr - 1;

        block->size = (u8 *)h - data;
        h->align = block->align;
        h->pad = 0;
        h->used = 1;
        h->size = size;
        block = h;
    } else {
        HeapBlock *h = (HeapBlock *)addr - 1;

        block->pad = (u8 *)h - (u8 *)block;
        block->size = size;
        block->used = 1;
    }
    // Make a free block of what is behind it, unless that is too small.
    align = block->align;
    rest = BLOCK_NEXT(block);
    if ((u32)(end - (u8 *)rest) > align + HEADER_SIZE) {
        rest->align = block->align;
        align_mask = align - 1;
        payload = (u32)rest + HEADER_SIZE;
        rest->used = 0;
        if (payload & align_mask) {
            rest->pad = block->align + (payload & ~align_mask) - payload;
        } else {
            rest->pad = 0;
        }
        rest->size = end - blockData(rest);
    } else {
        block->size = end - blockData(block);
    }
    return blockData(block);
}

// Frees the block that was handed out as ptr. Walks the heap from the start and joins free blocks that follow each
// other on the way; then marks the block as free and joins it with the free block before it and with all free ones
// behind it. See ORIGINAL BUG below.
void RR_heapFree(s32 heap, void *ptr) {
    HeapBlock *block;
    HeapBlock *prev;

    prev = block = g_heap_base[heap];
    // ORIGINAL BUG: the loop stays at the end block for ever when ptr isn't a block in use of this heap: NULL, another
    // heap's, or one that has been freed already. The game then hangs. Probably meant to stop at the end.
    for (;;) {
        if (block->used) {
            if (blockData(block) == ptr) {
                break;
            }
        }
        if (!block->used && !prev->used && block != prev) {
            prev->size += block->size + BLOCK_HDR(block);
            block = prev;
        }
        if (block->size != 0) {
            prev = block;
            block = BLOCK_NEXT(block);
        }
    }
    block->used = 0;
    if (prev != block && !prev->used) {
        prev->size += block->size + BLOCK_HDR(block);
    } else {
        prev = block;
    }
    block = BLOCK_NEXT(block);
    while (!block->used) {
        prev->size += block->size + BLOCK_HDR(block);
        block = BLOCK_NEXT(prev);
    }
}
