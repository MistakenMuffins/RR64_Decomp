// Heap allocator: up to 16 heaps, each a chain of blocks with 8-byte headers ending in a
// used block of size 0 (0x8001BCF0 - 0x8001C1C0).
#include "common.h"

typedef struct HeapBlock {
    s32 size;       // payload bytes after the header and padding
    s16 align;
    u8 used;        // the terminating block is used with size 0
    u8 pad;         // bytes between the header and the aligned payload
} HeapBlock;

#define HEADER_SIZE ((s32)sizeof(HeapBlock))

#define BLOCK_HDR(b) ((u8 *)(b) + ((b)->pad + HEADER_SIZE) - (u8 *)(b))  // header + padding
#define BLOCK_NEXT(b) ((HeapBlock *)((u8 *)(b) + ((b)->size + HEADER_SIZE) + (b)->pad))

// The payload address. An inline function, not a macro: RR_heapFree and RR_heapAllocAt only
// match that way.
static inline u8 *blockData(HeapBlock *b) {
    return (u8 *)b + (b->pad + HEADER_SIZE);
}

extern s32 g_heap_size[16];         // D_800BBD40
extern HeapBlock *g_heap_base[16];  // D_800BBD00

void RR_heapResetAll(void) {
    s32 i;

    for (i = 0; i < 16; i++) {
        g_heap_base[i] = 0;
        g_heap_size[i] = 0;
    }
}

void RR_heapReset(s32 heap) {
    g_heap_size[heap] = 0;
    g_heap_base[heap] = 0;
}

// (heap, base, size, align): one free block over the whole area plus the end block.
void RR_heapInit(s32 heap, HeapBlock *base, s32 size, s32 align) {
    HeapBlock *b;
    u32 p;
    s32 m;

    g_heap_size[heap] = size;
    g_heap_base[heap] = base;
    b = base;
    b->used = 0;
    b->size = size - 16;
    b->align = align;
    m = b->align - 1;
    p = (u32)b + HEADER_SIZE;
    if (p & m) {
        b->pad = b->align + (p & ~m) - p;
    } else {
        b->pad = 0;
    }
    base->size -= base->pad;
    b = BLOCK_NEXT(base);
    b->used = 1;
    b->size = 0;
    b->align = align;
    b->pad = 0;
}

// First fit; splits the block when the rest can hold a header and its padding.
void *RR_heapAlloc(s32 heap, u32 size) {
    HeapBlock *b;
    HeapBlock *n;
    u32 p;
    s32 m;
    s32 pad;

    if (size & 7) {
        size = (size & ~7) + 8;
    }
    b = g_heap_base[heap];
    while (b->used || b->size < size) {
        if (b->size != 0) {
            b = BLOCK_NEXT(b);
        }
    }
    b->used = 1;
    if (size + HEADER_SIZE < b->size) {
        n = (HeapBlock *)((u8 *)b + (size + HEADER_SIZE) + b->pad);
        n->size = b->size - size - HEADER_SIZE;
        n->used = 0;
        n->align = b->align;
        m = n->align - 1;
        p = (u32)n + HEADER_SIZE;
        if (p & m) {
            n->pad = b->align + (p & ~m) - p;
        } else {
            n->pad = 0;
        }
        if (n->pad < n->size) {
            goto split;
        }
    }
    pad = b->pad;
    return (u8 *)b + (pad + HEADER_SIZE);
split:
    n->size -= n->pad;
    b->size = size;
    pad = b->pad;
    return (u8 *)b + (pad + HEADER_SIZE);
}

// Allocates size bytes at a fixed address inside a block.
void *RR_heapAllocAt(s32 heap, u32 size, u8 *addr) {
    HeapBlock *b;
    HeapBlock *n;
    u8 *end;
    u8 *data;
    u32 p;
    s32 m;
    s32 align;

    b = g_heap_base[heap];
    if (size & 7) {
        size = (size & ~7) + 8;
    }
    while (addr < (u8 *)b + HEADER_SIZE || addr >= blockData(b) + b->size
           || size >= (u32)(blockData(b) + b->size - addr)) {
        if (b->size != 0) {
            b = BLOCK_NEXT(b);
        }
    }
    end = (u8 *)BLOCK_NEXT(b);
    data = blockData(b);
    if (data + HEADER_SIZE < addr) {
        HeapBlock *h = (HeapBlock *)addr - 1;

        b->size = (u8 *)h - data;
        h->align = b->align;
        h->pad = 0;
        h->used = 1;
        h->size = size;
        b = h;
    } else {
        HeapBlock *h = (HeapBlock *)addr - 1;

        b->pad = (u8 *)h - (u8 *)b;
        b->size = size;
        b->used = 1;
    }
    align = b->align;
    n = BLOCK_NEXT(b);
    if ((u32)(end - (u8 *)n) > align + HEADER_SIZE) {
        n->align = b->align;
        m = align - 1;
        p = (u32)n + HEADER_SIZE;
        n->used = 0;
        if (p & m) {
            n->pad = b->align + (p & ~m) - p;
        } else {
            n->pad = 0;
        }
        n->size = end - blockData(n);
    } else {
        b->size = end - blockData(b);
    }
    return blockData(b);
}

// Frees the block whose payload is ptr, merging free neighbours on the way.
void RR_heapFree(s32 heap, void *ptr) {
    HeapBlock *b;
    HeapBlock *prev;

    prev = b = g_heap_base[heap];
    for (;;) {
        if (b->used) {
            if (blockData(b) == ptr) {
                break;
            }
        }
        if (!b->used && !prev->used && b != prev) {
            prev->size += b->size + BLOCK_HDR(b);
            b = prev;
        }
        if (b->size != 0) {
            prev = b;
            b = BLOCK_NEXT(b);
        }
    }
    b->used = 0;
    if (prev != b && !prev->used) {
        prev->size += b->size + BLOCK_HDR(b);
    } else {
        prev = b;
    }
    b = BLOCK_NEXT(b);
    while (!b->used) {
        prev->size += b->size + BLOCK_HDR(b);
        b = BLOCK_NEXT(prev);
    }
}
