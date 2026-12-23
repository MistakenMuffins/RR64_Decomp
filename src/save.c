// Saved games on the Controller Pak (0x8001F960 - 0x80020FE0): six slots (files with
// extension 'A'..'F' of game "ROAD RASH 64"), each 0xF8 bytes with a checksum, the pak
// menu, and the last pak error.
// RR_pakScan reads every file of ours into g_save_slots and works out which slots are free;
// RR_saveWrite and RR_saveRead use it. func_8000C0C8..func_8000C6A8 wrap the osPfs calls.
#include "common.h"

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

void RR_boxQueue(f32 x, f32 y, f32 w, f32 h, f32 *rgba);
void RR_textDraw(char *str, f32 x, f32 y, u8 *rgba, s32 mode, f32 scale);

extern s32 g_screen_width;
extern s32 g_screen_height;
extern u16 g_controller_buttons[4];
extern u16 g_controller_pressed[4];
extern u16 g_intro_skip;
extern char D_8009DCF0[];       // "Erase Game Note"
extern char D_8009DD00[];       // "Game Note Name"
extern char D_8009DD10[];       // "No Controller Pak Found"
extern char D_8009DD28[];       // "Please insert Controller Pak"
extern char D_8009DD48[];       // "A-Button to Retry"
extern char D_8009DD5C[];       // "B-Button to continue"
extern char D_8009DD74[];       // "New Controller Pak Found"
extern char D_8009DDBC[];       // "Controller Pak is Corrupted"
extern char D_8009DDD8[];       // "A-Button to Repair"
extern s32 D_8009DE04;          // frames left to show the repair's result
extern volatile u16 D_800B0AA0;
extern s32 g_save_state[6];     // 0: free, 1: can be saved to, 2: saved game on the pak
extern s32 D_800C0440;          // pak menu: selected line
extern s32 D_800C0444;          // delete prompt open (0x8000: A still held from opening it)
extern s16 D_800C0448;
extern s32 g_pak_error;
extern s32 D_800C0460;          // first line shown
extern s32 g_pak_max_files;
extern s32 D_800C0468;          // 1 until the menu has seen a frame without input
extern u8 g_pak_buffer[0x100];
extern s32 g_pak_errs[16];
extern u8 D_800C05B0[];
extern s32 g_pak_free;
extern s32 g_pak_our_files;
extern PfsState g_pak_states[16];
extern u16 D_800C07C0;          // 1 once the pak's files have been read
extern s32 D_800C07C4;          // frames left to show "No Controller Pak Found" after a retry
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

// Pressed this frame and still held.
#define PAD_HIT(b) ((g_controller_pressed[0] & (b)) && (g_controller_buttons[0] & (b)))
#define PAK_LINE_Y(n) (((n) - D_800C0460) * 12 + 52)

// The boot-time Controller Pak menu: the "no pak", "new pak" and "corrupted, repair?" messages,
// or the list of the pak's files, where A (twice) deletes one and Start continues.
void func_8001F9F4(void) {
    u8 rgba[4];
    f32 box[4];
    char buf[0x20];
    s32 sel;
    s32 err;
    s32 i;
    s32 n;

    rgba[0] = 192;
    rgba[1] = 192;
    rgba[2] = 192;
    rgba[3] = 255;
    box[0] = box[1] = box[2] = 0.0f;
    box[3] = 1.0f;
    RR_boxQueue(0.0f, 0.0f, g_screen_width / 320.0f * 320.0f, g_screen_height / 240.0f * 240.0f, box);
    sel = -1;
    if (g_pak_error != 0) {
        switch (g_pak_error) {
        case 1:
            RR_textDraw(D_8009DD10, 50.0f, 80.0f, rgba, 3, 1.0f);
            RR_textDraw(D_8009DD48, 50.0f, 110.0f, rgba, 3, 1.0f);
            RR_textDraw(D_8009DD5C, 50.0f, 130.0f, rgba, 3, 1.0f);
            if (PAD_HIT(0x8000)) {
                func_8000B8BC();
                D_800C07C0 = 0;
                D_800C0444 = 0;
                D_800C0460 = 0;
                D_800C0440 = 0;
            } else if (PAD_HIT(0x4000)) {
                g_intro_skip = 0;
                g_pak_error = 0;
            }
            return;
        case 2:
            RR_textDraw(D_8009DD74, 50.0f, 90.0f, rgba, 3, 1.0f);
            RR_textDraw(D_8009DD48, 50.0f, 110.0f, rgba, 3, 1.0f);
            RR_textDraw(D_8009DD5C, 50.0f, 130.0f, rgba, 3, 1.0f);
            if (PAD_HIT(0x8000)) {
                func_8000B8BC();
                D_800C07C0 = 0;
                D_800C0444 = 0;
                D_800C0460 = 0;
                D_800C0440 = 0;
            } else if (PAD_HIT(0x4000)) {
                g_intro_skip = 0;
                g_pak_error = 0;
            }
            return;
        case 5:
        case 10:
            RR_textDraw(D_8009DDBC, 50.0f, 50.0f, rgba, 3, 1.0f);
            RR_textDraw(D_8009DDD8, 50.0f, 80.0f, rgba, 3, 1.0f);
            RR_textDraw("(Data May Be Lost!)", 50.0f, 100.0f, rgba, 3, 1.0f);
            RR_textDraw("B-Button to Continue", 50.0f, 130.0f, rgba, 3, 1.0f);
            RR_textDraw("Without Saving", 50.0f, 150.0f, rgba, 3, 1.0f);
            if (PAD_HIT(0x8000)) {
                err = func_8000C6A8(0);
                if (err != 0) {
                    RR_pakSetError(err);
                } else {
                    D_800B0AA0 = 1;
                    g_pak_error = 0;
                    D_800C07C0 = 0;
                    D_800C0444 = 0;
                    D_800C0460 = 0;
                    D_800C0440 = 0;
                }
                D_8009DE04 = 90;
            } else if (PAD_HIT(0x4000)) {
                g_intro_skip = 0;
                D_800C07C0 = 0;
                D_800C0444 = 0;
                D_800C0460 = 0;
                D_800C0440 = 0;
            }
            if (D_8009DE04 != 0) {
                D_8009DE04--;
                if (D_8009DE04 < 0) {
                    D_8009DE04 = 0;
                }
                if (g_pak_error != 0) {
                    RR_textDraw("Repair Failed", 50.0f, 170.0f, rgba, 3, 1.0f);
                } else {
                    RR_textDraw("Repair Successful", 50.0f, 170.0f, rgba, 3, 1.0f);
                }
            }
            return;
        }
    }
    D_8009DE04 = 0;
    if (D_800B0AA0 == 0) {
        RR_textDraw(D_8009DD10, 50.0f, 70.0f, rgba, 3, 1.0f);
        RR_textDraw(D_8009DD28, 50.0f, 90.0f, rgba, 3, 1.0f);
        RR_textDraw(D_8009DD48, 50.0f, 110.0f, rgba, 3, 1.0f);
        RR_textDraw(D_8009DD5C, 50.0f, 130.0f, rgba, 3, 1.0f);
        if (PAD_HIT(0x8000)) {
            func_8000B8BC();
            if (D_800B0AA0 == 0) {
                D_800C07C4 = 90;
            }
            D_800C07C0 = 0;
            D_800C0444 = 0;
            D_800C0460 = 0;
            D_800C0440 = 0;
        } else if (PAD_HIT(0x4000)) {
            g_intro_skip = 0;
        }
        if (D_800C07C4 != 0) {
            D_800C07C4--;
            if (D_800C07C4 < 0) {
                D_800C07C4 = 0;
            }
            RR_textDraw(D_8009DD10, 50.0f, 150.0f, rgba, 3, 1.0f);
        }
        return;
    }
    if (D_800C07C0 == 0) {
        err = func_8000C124(0, &g_pak_max_files, D_800C05B0);
        if (err == 0) {
            err = func_8000C224(0, &g_pak_free);
            if (err == 7 || g_pak_free == 0) {
                D_800C0448 = 1;
                err = 0;
            }
            if (err == 0) {
                err = func_8000C5D0(0, g_pak_states, g_pak_errs, g_pak_max_files);
            }
        }
        if (err != 0) {
            RR_pakSetError(err);
        } else {
            D_800C07C0 = 1;
        }
    }
    RR_textDraw(D_8009DCF0, 40.0f, 22.0f, rgba, 3, 0.8f);
    RR_textDraw(D_8009DD00, 40.0f, 38.0f, rgba, 3, 0.6f);
    RR_textDraw("Ext", 176.0f, 38.0f, rgba, 3, 0.6f);
    RR_textDraw("Size", 220.0f, 38.0f, rgba, 3, 0.6f);
    if (D_800C07C0 != 0) {
        n = 0;
        for (i = 0; i < g_pak_max_files; i++) {
            if (n == D_800C0440) {
                sel = i;
                rgba[0] = 255;
                rgba[1] = 255;
                rgba[2] = 0;
            } else {
                rgba[0] = 127;
                rgba[1] = 127;
                rgba[2] = 255;
            }
            if (g_pak_errs[i] == 0) {
                if (n >= D_800C0460 && n - D_800C0460 < 11) {
                    sprintf(buf, "%ld", i + 1);
                    RR_textDraw(buf, 46.0f, PAK_LINE_Y(n), rgba, 3, 0.6f);
                    func_8000C050(g_pak_states[i].game_name, (u8 *)buf, 16);
                    RR_textDraw(buf, 60.0f, PAK_LINE_Y(n), rgba, 3, 0.6f);
                    func_8000C050(g_pak_states[i].ext_name, (u8 *)buf, 1);
                    buf[1] = '\0';
                    RR_textDraw(buf, 180.0f, PAK_LINE_Y(n), rgba, 3, 0.6f);
                    sprintf(buf, "%d", (g_pak_states[i].file_size >> 8) & 0xFFFF);
                    RR_textDraw(buf, 224.0f, PAK_LINE_Y(n), rgba, 3, 0.6f);
                }
                n++;
            }
        }
        rgba[0] = 127;
        rgba[1] = 127;
        rgba[2] = 255;
        if (PAD_HIT(0x8000)) {
            if (D_800C0444 == 0 && sel >= 0 && g_pak_errs[sel] == 0) {
                D_800C0444 = 0x8001;
            } else if (D_800C0444 != 0 && !(D_800C0444 & 0x8000)) {
                err = func_8000C518(0, g_pak_states[sel].company_code, g_pak_states[sel].game_code,
                                    g_pak_states[sel].game_name, g_pak_states[sel].ext_name);
                if (err != 0) {
                    RR_pakSetError(err);
                } else {
                    D_800C07C0 = 0;
                    D_800C0444 = 0;
                    D_800C0460 = 0;
                    D_800C0440 = 0;
                }
            } else {
                func_8000B8BC();
            }
        } else if (PAD_HIT(0x1000) && D_800C0468 == 0) {
            if (D_800C0444 == 0) {
                g_intro_skip = 0;
            }
        } else if (PAD_HIT(0x4000)) {
            if (D_800C0444 != 0) {
                D_800C0444 = 0;
            }
        } else if (D_800C0444 == 0 && PAD_HIT(0x800)) {
            if (D_800C0440 != 0) {
                D_800C0440--;
                if (D_800C0460 != 0 && D_800C0460 == D_800C0440) {
                    D_800C0460 = D_800C0440 - 1;
                }
            }
        } else if (D_800C0444 == 0 && PAD_HIT(0x400)) {
            if (D_800C0440 < n - 1) {
                D_800C0440++;
                if (D_800C0460 + 10 == D_800C0440) {
                    D_800C0460++;
                }
            }
        } else {
            D_800C0468 = 0;
            D_800C0444 &= 0x7FFF;
        }
    }
    RR_textDraw("Unused Pages", 180.0f, 210.0f, rgba, 3, 0.6f);
    sprintf(buf, "%3d", (g_pak_free >> 8) & 0xFFFF);
    RR_textDraw(buf, 250.0f, 210.0f, rgba, 3, 0.6f);
    if (D_800C0444 != 0) {
        RR_textDraw("A-Button Confirms", 40.0f, 190.0f, rgba, 3, 0.6f);
        RR_textDraw("B-Button Cancels", 40.0f, 210.0f, rgba, 3, 0.6f);
    } else {
        RR_textDraw("A-Button Deletes", 40.0f, 190.0f, rgba, 3, 0.6f);
        RR_textDraw("Start Continues", 40.0f, 210.0f, rgba, 3, 0.6f);
    }
}

// Forgets the last scan, the menu state and the pak error.
void func_80020710(void) {
    D_800C07C0 = 0;
    D_800C0440 = 0;
    D_800C0444 = 0;
    D_800C0460 = 0;
    g_pak_error = 0;
}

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
