// libmus's sample streaming: a small cache of buffers, filled by DMA from the cartridge. A buffer not used for
// two frames goes back to the free list.
#include "n_audio.h"

typedef struct DmaBuffer {
    struct DmaBuffer *prev;
    struct DmaBuffer *next;
    s32 frames_left;
    u32 addr;               // where in the cartridge its data came from
    u8 *ptr;
} DmaBuffer;

extern DmaBuffer *D_800DF780;       // in use, by address
extern DmaBuffer *D_800DF784;       // free
extern DmaBuffer *D_800DF788;       // all of them
extern OSIoMesg *D_800DF78C;        // requests, enough for two frames
extern OSMesg *D_800DF790;
extern s32 D_800DF794;              // size of a buffer
extern s32 D_800DF798;              // requests made this frame
extern OSMesgQueue D_800DF7A0;
extern struct OSPiHandle *D_800DF7B8;   // the cartridge
extern u32 D_800DF740;              // MusConfig.control_flag; 1: no samples from the cartridge
extern void *D_800DF7C0;               // MusConfig.diskrom_handle

struct OSPiHandle *osCartRomInit(void);
s32 osEPiStartDma(struct OSPiHandle *handle, OSIoMesg *mb, s32 dir);

ALDMAProc *func_80084084(void **state);
u32 func_80084090(s32 addr, s32 len, void *state);
DmaBuffer *func_800840FC(u32 addr, s32 len);

ALDMANew func_80083E40(s32 count, s32 size) {
    s32 i;

    D_800DF7B8 = osCartRomInit();
    D_800DF78C = __MusIntMemMalloc(count * 2 * sizeof(OSIoMesg));
    D_800DF790 = __MusIntMemMalloc(count * 2 * sizeof(OSMesg));
    D_800DF788 = __MusIntMemMalloc(count * sizeof(DmaBuffer));
    func_800848D0(D_800DF788, 0, count * sizeof(DmaBuffer));
    for (i = 0; i < count - 1; i++) {
        D_800DF788[i].next = &D_800DF788[i] + 1;
        D_800DF788[i + 1].prev = &D_800DF788[i];
        D_800DF788[i].ptr = __MusIntMemMalloc(size);
        D_800DF788[i].addr = -1;
    }
    D_800DF788[i].ptr = __MusIntMemMalloc(size);
    D_800DF788[i].addr = -1;
    D_800DF794 = size;
    D_800DF798 = 0;
    D_800DF780 = NULL;
    D_800DF784 = D_800DF788;
    osCreateMesgQueue(&D_800DF7A0, D_800DF790, count * 2);
    return func_80084084;
}

// Once a frame: takes the finished requests' messages and ages the buffers.
void func_80083FB4(void) {
    OSMesg msg;
    DmaBuffer *buf;
    DmaBuffer *next;

    while (D_800DF798) {
        osRecvMesg(&D_800DF7A0, &msg, 0);
        D_800DF798--;
    }
    buf = D_800DF780;
    while (buf != NULL) {
        if (--buf->frames_left == 0) {
            next = buf->next;
            if (next != NULL) {
                next->prev = buf->prev;
            }
            if (buf->prev != NULL) {
                buf->prev->next = buf->next;
            } else {
                D_800DF780 = buf->next;
            }
            buf->prev = NULL;
            buf->next = D_800DF784;
            D_800DF784 = buf;
            buf = next;
        } else {
            buf = buf->next;
        }
    }
}

ALDMAProc *func_80084084(void **state) {
    return func_80084090;
}

// The synthesizer asks for sample data; returns where it is, or will be, in memory. Addresses that start with
// 0xFF are on a disk.
u32 func_80084090(s32 addr, s32 len, void *state) {
    DmaBuffer *buf = func_800840FC(addr, len);

    if (buf == NULL) {
        return osVirtualToPhysical((void *)addr);
    }
    if ((addr & 0xFF000000) == 0xFF000000) {
        addr &= 0xFFFFFF;
        addr += 0x140000;
    }
    return osVirtualToPhysical(buf->ptr + addr - buf->addr);
}

DmaBuffer *func_800840FC(u32 addr, s32 len) {
    struct OSPiHandle *handle;
    DmaBuffer *node;
    DmaBuffer *prev;
    DmaBuffer *buf;
    OSIoMesg *mb;
    u32 end;

    if ((addr & 0xFF000000) == 0xFF000000) {
        handle = D_800DF7C0;
        addr &= 0xFFFFFF;
        addr += 0x140000;
    } else {
        if (D_800DF740 & 1) {
            return NULL;
        }
        handle = D_800DF7B8;
    }
    end = addr + len;
    prev = NULL;
    for (node = D_800DF780; node != NULL; node = node->next) {
        if (addr < node->addr) {
            break;
        }
        if (node->addr + D_800DF794 >= end) {
            return node;
        }
        prev = node;
    }
    buf = D_800DF784;
    if (buf == NULL) {
        return D_800DF780;
    }
    D_800DF784 = buf->next;
    if (prev != NULL) {
        buf->next = prev->next;
        if (buf->next != NULL) {
            buf->next->prev = buf;
        }
        buf->prev = prev;
        prev->next = buf;
    } else {
        buf->prev = NULL;
        buf->next = D_800DF780;
        if (D_800DF780 != NULL) {
            D_800DF780->prev = buf;
        }
        D_800DF780 = buf;
    }
    buf->addr = addr & ~1;
    buf->frames_left = 2;
    mb = &D_800DF78C[D_800DF798++];
    mb->pri = 0;
    mb->ret_queue = &D_800DF7A0;
    mb->dram_addr = buf->ptr;
    mb->dev_addr = buf->addr;
    mb->size = D_800DF794;
    osEPiStartDma(handle, mb, 0);
    return buf;
}
