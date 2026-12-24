// libmus's memory: everything it allocates comes from the one heap in MusConfig, and is never freed.
#include "n_audio.h"

extern ALHeap D_800DFA00;

void func_80084830(u8 *heap, s32 length) {
    func_800848D0(heap, 0, length);
    alHeapInit(&D_800DFA00, heap, length);
}

void *__MusIntMemMalloc(s32 size) {
    return alHeapAlloc(&D_800DFA00, 1, size);
}

s32 func_800848AC(void) {
    return D_800DFA00.cur - D_800DFA00.base;
}

ALHeap *func_800848C4(void) {
    return &D_800DFA00;
}

void func_800848D0(void *dst, s32 value, s32 size) {
    u8 *p = dst;
    while (--size != -1) {
        *p++ = value;
    }
}

void func_800848FC(void *dst, void *src, s32 size) {
    u8 *d = dst;
    u8 *s = src;
    if (src < dst) {
        d += size;
        s += size;
        while (--size != -1) {
            *--d = *--s;
        }
    } else {
        while (--size != -1) {
            *d++ = *s++;
        }
    }
}
