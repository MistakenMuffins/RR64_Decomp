// Attempts for heap.c's unmatched functions (0x8001BD50 - 0x8001C1C0).
// RR_heapInit (0xA8): 5 of 42 differ. The ROM computes &g_heap_base[heap] before the store to
//   g_heap_size[heap]; ours stores first. Everything else matches, including the $t0 copy of
//   base (which needs the separate b/base variables below).
// RR_heapAlloc (0x108): 3 of 66 differ. In the split path the ROM loads b->pad above the store
//   to b->size (same type-based-aliasing scheduling as RR_instPoolInit); ours keeps source order.
// RR_heapAllocAt (0x184): 60 of 97 differ. The search loop matches exactly; after it the ROM
//   reuses the loop's size/pad registers for end/data and hoists the align load above stores,
//   ours picks fresh registers and the whole tail is register-shifted.
// RR_heapFree (0x13C): 15 of 79 differ. Same code, different loop layout: the ROM puts the
//   DATA(b) == ptr test at the bottom of the loop and enters through it (as if from
//   `while (!b->used || DATA(b) != ptr)` with the test copied to the top); ours tests at the top.
//   The while form itself compiles worse here.
#include "common.h"

typedef struct HeapBlock {
    s32 size;       // payload bytes after the header and padding
    s16 align;
    u8 used;        // the terminating block is used with size 0
    u8 pad;         // bytes between the header and the aligned payload
} HeapBlock;

#define BLOCK_DATA(b) ((u8 *)(b) + ((b)->pad + 8))
#define BLOCK_HDR(b) ((u8 *)BLOCK_DATA(b) - (u8 *)(b))  // header + padding
#define BLOCK_NEXT(b) ((HeapBlock *)((u8 *)(b) + ((b)->size + 8) + (b)->pad))

extern s32 g_heap_size[16];
extern HeapBlock *g_heap_base[16];

void RR_heapInit(s32 heap, HeapBlock *base, s32 size, s32 align) {
    HeapBlock *b;
    u32 p;
    s32 m;

    g_heap_size[heap] = size;
    g_heap_base[heap] = base;
    b = base;
    size -= 16;
    b->used = 0;
    b->size = size;
    b->align = align;
    m = b->align - 1;
    p = (u32)b + 8;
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

void *RR_heapAlloc(s32 heap, u32 size) {
    HeapBlock *b;
    HeapBlock *n;
    u32 p;
    s32 m;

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
    if (size + 8 < b->size) {
        n = (HeapBlock *)((u8 *)b + (size + 8) + b->pad);
        n->size = b->size - size - 8;
        n->used = 0;
        n->align = b->align;
        m = n->align - 1;
        p = (u32)n + 8;
        if (p & m) {
            n->pad = b->align + (p & ~m) - p;
        } else {
            n->pad = 0;
        }
        if (n->pad >= n->size) {
            return BLOCK_DATA(b);
        }
        n->size -= n->pad;
        b->size = size;
    }
    return BLOCK_DATA(b);
}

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
    while (addr < (u8 *)b + 8 || addr >= BLOCK_DATA(b) + b->size || size >= (u32)(BLOCK_DATA(b) + b->size - addr)) {
        if (b->size != 0) {
            b = BLOCK_NEXT(b);
        }
    }
    end = (u8 *)BLOCK_NEXT(b);
    data = BLOCK_DATA(b);
    if (data + 8 < addr) {
        n = (HeapBlock *)addr - 1;
        align = b->align;
        b->size = (u8 *)n - data;
        b = n;
        b->pad = 0;
        b->used = 1;
        b->align = align;
        b->size = size;
    } else {
        b->pad = (u8 *)((HeapBlock *)addr - 1) - (u8 *)b;
        b->size = size;
        b->used = 1;
    }
    align = b->align;
    n = BLOCK_NEXT(b);
    if ((u32)(end - (u8 *)n) > align + 8) {
        n->align = b->align;
        m = align - 1;
        p = (u32)n + 8;
        n->used = 0;
        if (p & m) {
            n->pad = b->align + (p & ~m) - p;
        } else {
            n->pad = 0;
        }
        n->size = end - BLOCK_DATA(n);
    } else {
        b->size = end - BLOCK_DATA(b);
    }
    return BLOCK_DATA(b);
}

void RR_heapFree(s32 heap, void *ptr) {
    HeapBlock *b;
    HeapBlock *prev;

    prev = b = g_heap_base[heap];
    for (;;) {
        if (b->used) {
            if (BLOCK_DATA(b) == ptr) {
                break;
            }
        } else if (!prev->used && b != prev) {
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
