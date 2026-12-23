// Saved games on the Controller Pak (0x8001F960 - 0x80020FE0): six slots (files with
// extension 'A'..'F' of game "ROAD RASH 64"), each 0xF8 bytes with a checksum, the pak
// menu, and the last pak error.
// RR_pakScan reads every file of ours into g_save_slots and works out which slots are free;
// RR_saveWrite and RR_saveRead use it. func_8000C0C8..func_8000C6A8 wrap the osPfs calls.
#include "common.h"
#include "include_asm.h"

typedef struct SaveData {
    char name[0x30];
    s32 unk30;
    s32 unk34;
    u8 unk38[0xF0 - 0x38];
} SaveData; // 0xF0

typedef struct SaveSlot {
    s32 version;        // 4
    s32 checksum;       // sum of the slot's words with this one 0
    SaveData data;
} SaveSlot; // 0xF8

typedef struct PfsState {
    u32 file_size;
    u32 game_code;
    u16 company_code;
    u8 ext_name[4];
    u8 game_name[16];
} PfsState; // 0x20

extern void func_8000B8BC(void);
extern void func_8000C050(u8 *src, u8 *dst, s32 n);
extern void func_8000C0C8(char *src, u8 *dst, s32 n);
extern s32 func_8000C124(s32 chan, s32 *max_files, void *pfs);
extern s32 func_8000C224(s32 chan, s32 *free_bytes);
extern s32 func_8000C2AC(s32 chan, u8 *game_name, u8 *ext_name, s32 size, void *buf);
extern s32 func_8000C3AC(s32 chan, u8 *game_name, u8 *ext_name, s32 size, void *buf);
extern s32 func_8000C518(s32 chan, u16 company, u32 game, u8 *game_name, u8 *ext_name);
extern s32 func_8000C5D0(s32 chan, PfsState *states, s32 *errs, s32 count);
extern s32 func_8000C6A8(s32 chan);
extern void _bcopy(void *src, void *dst, s32 n);
extern void _bzero(void *dst, s32 n);
extern s32 sprintf(char *dst, const char *fmt, ...);

extern volatile u16 D_800B0AA0;
extern s32 g_save_state[6];     // 0: free, 1: can be saved to, 2: saved game on the pak
extern s32 D_800C0440;
extern s32 D_800C0444;
extern s16 D_800C0448;
extern s32 g_pak_error;
extern s32 D_800C0460;
extern s32 g_pak_max_files;
extern s32 D_800C0468;
extern u8 g_pak_buffer[0x100];
extern s32 g_pak_errs[16];
extern u8 D_800C05B0[];
extern s32 g_pak_free;
extern s32 g_pak_our_files;
extern PfsState g_pak_states[16];
extern u16 D_800C07C0;
extern s32 D_800C07C4;
extern SaveSlot g_save_slots[6];
extern char D_800011B4[];       // "ROAD RASH 64"

s32 RR_saveChecksum(SaveSlot *s) {
    s32 *p = (s32 *)s;
    s32 sum = 0;

    while (p < (s32 *)(s + 1)) {
        sum += *p++;
    }
    return sum;
}

void RR_pakSetError(s32 err) {
    func_8000B8BC();
    g_pak_error = err;
}

void RR_pakStateReset(void) {
    D_800C07C0 = 0;
    D_800C0440 = 0;
    D_800C0444 = 0;
    D_800C0460 = 0;
    D_800C0468 = 1;
    D_800C07C4 = 0;
}

INCLUDE_ASM("asm/nonmatchings/save", func_8001F9F4);

s32 RR_saveSlotInfo(s32 slot, char *name, s32 *a, s32 *b) {
    if (g_save_state[slot] == 2) {
        sprintf(name, g_save_slots[slot].data.name);
        *a = g_save_slots[slot].data.unk34;
        *b = g_save_slots[slot].data.unk30;
    }
    return g_save_state[slot];
}

s32 RR_pakScan(void) {
    u8 letter[0x20];
    s32 others = 0;
    s32 err;
    s32 i;

    if (D_800B0AA0 == 0) {
        func_8000B8BC();
        if (D_800B0AA0 == 0) {
            return g_pak_error;
        }
    }
    if (g_pak_error != 0) {
        return g_pak_error;
    }
    if (D_800C07C0 != 0) {
        return 0;
    }
    g_save_state[0] = g_save_state[1] = g_save_state[2] = g_save_state[3] = g_save_state[4] =
        g_save_state[5] = 0;
    err = func_8000C124(0, &g_pak_max_files, D_800C05B0);
    if (err != 0) {
        RR_pakSetError(err);
    } else {
        err = func_8000C224(0, &g_pak_free);
        if (err == 7 || g_pak_free == 0) {
            D_800C0448 = 1;
            err = 0;
        } else {
            D_800C0448 = 0;
        }
        if (err == 0) {
            err = func_8000C5D0(0, g_pak_states, g_pak_errs, g_pak_max_files);
        }
        if (err != 0) {
            RR_pakSetError(err);
        } else {
            D_800C07C0 = 1;
            others = 0;
            g_pak_our_files = 0;
            for (i = 0; i < g_pak_max_files; i++) {
                if (g_pak_errs[i] == 0 && g_pak_states[i].company_code == 0x3738 &&
                    g_pak_states[i].game_code == 0x4E524F45) {
                    s32 slot;

                    g_pak_our_files++;
                    func_8000C050(g_pak_states[i].ext_name, letter, 1);
                    slot = letter[0] - 'A';
                    g_save_state[slot] = 2;
                    err = func_8000C2AC(0, g_pak_states[i].game_name, g_pak_states[i].ext_name, 0x100,
                                        g_pak_buffer);
                    if (err != 0) {
                        RR_pakSetError(err);
                    } else {
                        s32 sum = g_save_slots[slot].checksum;
                        s32 calc;

                        g_save_slots[slot].checksum = 0;
                        calc = RR_saveChecksum(&g_save_slots[slot]);
                        _bcopy(g_pak_buffer, &g_save_slots[slot], 0xF8);
                        if (g_save_slots[slot].version != 4) {
                            err = func_8000C518(0, g_pak_states[i].company_code, g_pak_states[i].game_code,
                                                g_pak_states[i].game_name, g_pak_states[i].ext_name);
                            g_save_state[slot] = 1;
                            if (err != 0) {
                                RR_pakSetError(err);
                                return err;
                            }
                        } else if (sum != calc) {
                            err = func_8000C518(0, g_pak_states[i].company_code, g_pak_states[i].game_code,
                                                g_pak_states[i].game_name, g_pak_states[i].ext_name);
                            g_save_state[slot] = 1;
                            if (err != 0) {
                                RR_pakSetError(err);
                                return err;
                            }
                        }
                    }
                } else if (g_pak_errs[i] != 0) {
                    others++;
                }
            }
        }
    }
    g_pak_free >>= 8;
    for (i = 0; i < 6; i++) {
        if (g_save_state[i] != 2) {
            if (others != 0 && g_pak_free != 0) {
                others--;
                g_save_state[i] = 1;
                g_pak_free--;
            } else {
                g_save_state[i] = 0;
            }
        }
    }
    return 0;
}

s32 RR_saveWrite(s32 slot, SaveSlot *data) {
    u8 game_name[0x20];
    u8 ext[8];
    s32 err;
    s32 i;

    if (g_save_state[slot] == 0) {
        return -1;
    }
    func_8000B8BC();
    if (g_pak_error != 0) {
        return g_pak_error;
    }
    err = RR_pakScan();
    if (err == 0 && (err = func_8000C124(0, &g_pak_max_files, D_800C05B0)) == 0) {
        err = func_8000C224(0, &g_pak_free);
        if (err == 7 || g_pak_free == 0) {
            D_800C0448 = 1;
            err = 0;
        }
        if (err == 0) {
            err = func_8000C5D0(0, g_pak_states, g_pak_errs, g_pak_max_files);
        }
        if (err != 0) {
            RR_pakSetError(err);
        } else {
            D_800C07C0 = 1;
            g_pak_our_files = 0;
            func_8000C0C8(D_800011B4, game_name, 0xD);
            ext[0] = slot + 0x1A;
            for (i = 0; i < g_pak_max_files; i++) {
                if (g_pak_errs[i] == 0 && g_pak_states[i].company_code == 0x3738 &&
                    g_pak_states[i].game_code == 0x4E524F45 && g_pak_states[i].ext_name[0] == ext[0]) {
                    err = func_8000C518(0, g_pak_states[i].company_code, 0x4E524F45,
                                        g_pak_states[i].game_name, g_pak_states[i].ext_name);
                    g_save_state[slot] = 1;
                    if (err != 0) {
                        goto fail;
                    }
                }
            }
            _bzero(g_pak_buffer, 0x100);
            data->version = 4;
            data->checksum = 0;
            data->checksum = RR_saveChecksum(data);
            _bcopy(data, g_pak_buffer, 0xF8);
            err = func_8000C3AC(0, game_name, ext, 0x100, g_pak_buffer);
            D_800C07C0 = 0;
            D_800C0440 = 0;
            D_800C0444 = 0;
            D_800C0460 = 0;
            g_pak_error = 0;
        }
        if (err == 0) {
            return 1;
        }
    }
fail:
    RR_pakSetError(err);
    return err;
}

s32 RR_saveRead(s32 slot, SaveSlot *data) {
    s32 err;
    s32 ret;

    if (g_save_state[slot] == 0) {
        return -1;
    }
    ret = g_pak_error;
    if (ret != 0) {
        return ret;
    }
    err = RR_pakScan();
    if (err != 0) {
        RR_pakSetError(err);
        return err;
    }
    _bcopy(&g_save_slots[slot], data, 0xF8);
    return 1;
}

void RR_pakReinit(void) {
    s32 err = func_8000C6A8(0);

    if (err != 0) {
        RR_pakSetError(err);
        func_8000B8BC();
        return;
    }
    D_800B0AA0 = 1;
    g_pak_error = 0;
    D_800C07C0 = 0;
    D_800C0444 = 0;
    D_800C0460 = 0;
    D_800C0440 = 0;
}
