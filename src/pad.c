// Controllers, rumble and the Controller Pak (0x8000B2D0 - 0x8000C720). One message queue
// (D_800B0A50) guards the serial interface: each function takes the "read done" message, talks to
// the hardware, and ends by starting the next controller read.
// func_8000BF8C runs once a frame: buttons, sticks and which buttons changed. func_8000B4E0 starts
// and stops the rumble motors. The rest wraps libultra's osPfs calls for save.c.
#include "common.h"
#include "pad.h"
#include "sched.h"

#define COMPANY_CODE 0x3738         // "78"
#define GAME_CODE 0x4E524F45        // "NROE"

extern OSPfs D_800B08B0[4];
extern OSMesgQueue D_800B0A50;      // serial interface: one message when a read is done
extern OSMesg D_800B0A68[8];
extern OSContStatus D_800B0A88[4];
extern s16 D_800B0A98[4];           // 1: motor running
extern u16 D_800B0AA0[4];           // 1: Controller Pak in the slot
extern s16 D_800B0AA8[4];           // frames left to rumble
extern OSContPad D_800B0AB0[4];
extern s16 D_800B0AC8[4];           // 1: Rumble Pak in the slot
extern s32 g_pak_error[4];
extern u8 g_cont_pattern;
extern u16 g_controller_buttons[4]; // held now
extern u16 g_controller_pressed[4]; // changed since the last frame
extern s8 g_stick_x[4];
extern s8 g_stick_y[4];
extern u16 g_menu_buttons[4];       // changed and held: just pressed
extern u16 D_8009CDB0[4];           // changed and not held: just released
extern u16 D_8009CDB8[4];           // held at the last read
extern u8 D_8009CDC0[];             // Controller Pak font code to ASCII
extern u8 D_8009CE20[];             // ASCII to Controller Pak font code
extern char *D_8009CE80;            // "Other Game"
extern s32 g_state;
extern u32 g_frame_count;
extern u16 D_800A2192;

void osSetEventMesg(s32 event, OSMesgQueue *mq, OSMesg msg);
s32 osContInit(OSMesgQueue *mq, u8 *pattern, OSContStatus *status);
s32 osContStartReadData(OSMesgQueue *mq);
void osContGetReadData(OSContPad *pad);
s32 osMotorInit(OSMesgQueue *mq, OSPfs *pfs, s32 chan);
s32 osMotorStart(OSPfs *pfs);
s32 osMotorStop(OSPfs *pfs);
s32 osPfsInitPak(OSMesgQueue *mq, OSPfs *pfs, s32 chan);
s32 osPfsNumFiles(OSPfs *pfs, s32 *max_files, s32 *files_used);
s32 osPfsFreeBlocks(OSPfs *pfs, s32 *bytes);
s32 osPfsFindFile(OSPfs *pfs, u16 company, u32 game, u8 *game_name, u8 *ext_name, s32 *file);
s32 osPfsReadWriteFile(OSPfs *pfs, s32 file, u8 flag, s32 offset, s32 size, u8 *buf);
s32 osPfsAllocateFile(OSPfs *pfs, u16 company, u32 game, u8 *game_name, u8 *ext_name, s32 size, s32 *file);
s32 osPfsDeleteFile(OSPfs *pfs, u16 company, u32 game, u8 *game_name, u8 *ext_name);
s32 osPfsFileState(OSPfs *pfs, s32 file, PfsState *state);
s32 osPfsRepairId(OSPfs *pfs);
s32 sprintf(char *buf, const char *fmt, ...);
void RR_pakStateReset(void);
void func_8000B4E0(void);

// Splits the changed buttons of the controllers in mask into just pressed and just released.
#define SPLIT_CHANGED(mask)                                                          \
    {                                                                                \
        s32 i;                                                                       \
        for (i = 0; i < 4; i++) {                                                    \
            if ((1 << i) & (mask)) {                                                 \
                g_menu_buttons[i] = g_controller_pressed[i] & g_controller_buttons[i]; \
                D_8009CDB0[i] = g_controller_pressed[i] ^ g_menu_buttons[i];         \
            }                                                                        \
        }                                                                            \
    }

// Stops every motor: the console is about to reset.
void func_8000B2D0(void) {
    s16 *rumble = D_800B0AA8;
    s32 i;

    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    osContGetReadData(D_800B0AB0);
    SPLIT_CHANGED(0xF)
    for (i = 0; i < 4; i++) {
        osMotorInit(&D_800B0A50, &D_800B08B0[i], i);
        osMotorStop(&D_800B08B0[i]);
        rumble[i] = 0;
    }
    func_8000B4E0();
}

void func_8000B3E4(void) {
    s16 *rumble = D_800B0AA8;
    s32 i;

    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    osContGetReadData(D_800B0AB0);
    SPLIT_CHANGED(0xF)
    for (i = 0; i < 4; i++) {
        osMotorStop(&D_800B08B0[i]);
        rumble[i] = 0;
    }
    func_8000B4E0();
}

// Starts and stops the motors, looks for new Rumble Paks once a second and starts the next read.
void func_8000B4E0(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (g_state == 9) {
            D_800B0AA8[i] = 0;
        }
        if (D_800B0AC8[i] != 0 && D_800B0AA8[i] != D_800B0A98[i]) {
            if (D_800B0AA8[i] < D_800B0A98[i]) {
                if (D_800B0A98[i] != 0) {
                    if (osMotorStop(&D_800B08B0[i]) == 0) {
                        D_800B0A98[i]--;
                    }
                }
            } else {
                if (D_800B0A98[i] == 0) {
                    if (osMotorStart(&D_800B08B0[i]) == 0) {
                        D_800B0A98[i]++;
                    }
                }
            }
        }
        if (g_frame_count % 30 == 0 && (g_state == 1 || D_800A2192 != 0) && D_800B0AA0[i] == 0 && D_800B0AA8[i] == 0) {
            if (osPfsInitPak(&D_800B0A50, &D_800B08B0[i], i) == 10) {
                osMotorInit(&D_800B0A50, &D_800B08B0[i], i);
                osMotorStop(&D_800B08B0[i]);
                osMotorInit(&D_800B0A50, &D_800B08B0[i], i);
                osMotorStop(&D_800B08B0[i]);
            }
        }
        if (D_800B0AA8[i] != 0) {
            D_800B0AA8[i]--;
        }
    }
    osContStartReadData(&D_800B0A50);
}

// Start-up: finds the controllers and what is in their pak slots.
void func_8000B6FC(void) {
    s32 i;
    s32 err;

    osCreateMesgQueue(&D_800B0A50, D_800B0A68, 8);
    osSetEventMesg(5, &D_800B0A50, D_800B0A68[0]);
    osContInit(&D_800B0A50, &g_cont_pattern, D_800B0A88);
    for (i = 0; i < 4; i++) {
        D_800B0A98[i] = 0;
        D_800B0AA8[i] = 0;
        D_800B0AC8[i] = 0;
        D_800B0AA0[i] = 0;
        if (g_cont_pattern & (1 << i)) {
            if ((D_800B0A88[i].type & 4) && (D_800B0A88[i].status & 1)) {
                err = osPfsInitPak(&D_800B0A50, &D_800B08B0[i], i);
                g_pak_error[i] = err;
                if (err == 10) {
                    if (osMotorInit(&D_800B0A50, &D_800B08B0[i], i) == 0) {
                        D_800B0AC8[i] = 1;
                        g_pak_error[i] = 1;
                    } else {
                        g_pak_error[i] = err;
                    }
                } else if (err == 0) {
                    D_800B0AA0[i] = 1;
                }
            } else {
                g_pak_error[i] = 1;
            }
        }
    }
    func_8000B4E0();
}

// Looks at the first controller's pak slot again.
void func_8000B8BC(void) {
    s32 i;

    RR_pakStateReset();
    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    osContGetReadData(D_800B0AB0);
    SPLIT_CHANGED(0xF)
    for (i = 0; i < 1; i++) {
        D_800B0A98[i] = 0;
        D_800B0AA8[i] = 0;
        D_800B0AC8[i] = 0;
        if ((g_cont_pattern & (1 << i)) && (D_800B0A88[i].type & 4)) {
            g_pak_error[i] = osPfsInitPak(&D_800B0A50, &D_800B08B0[i], i);
            if (g_pak_error[i] == 2 && D_800B0AA0[i] == 0) {
                g_pak_error[i] = osPfsInitPak(&D_800B0A50, &D_800B08B0[i], i);
            }
            if (g_pak_error[i] == 10) {
                D_800B0AA0[i] = 0;
                if (osMotorInit(&D_800B0A50, &D_800B08B0[i], i) != 0) {
                    g_pak_error[i] = 10;
                } else {
                    g_pak_error[i] = 1;
                }
            } else if (g_pak_error[i] == 0 || g_pak_error[i] == 2) {
                if (D_800B0AA0[i] == 0) {
                    g_pak_error[i] = 0;
                }
                D_800B0AA0[i] = 1;
            }
        }
    }
    func_8000B4E0();
}

// Looks for Rumble Paks in every slot.
void func_8000BAE0(void) {
    s32 i;

    RR_pakStateReset();
    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    osContGetReadData(D_800B0AB0);
    SPLIT_CHANGED(0xF)
    for (i = 0; i < 4; i++) {
        D_800B0A98[i] = 0;
        D_800B0AA8[i] = 0;
        D_800B0AC8[i] = 0;
        D_800B0AA0[i] = 0;
        if ((g_cont_pattern & (1 << i)) && (D_800B0A88[i].type & 4)) {
            g_pak_error[i] = osPfsInitPak(&D_800B0A50, &D_800B08B0[i], i);
            if (g_pak_error[i] == 10) {
                if (osMotorInit(&D_800B0A50, &D_800B08B0[i], i) == 0) {
                    D_800B0AC8[i] = 1;
                    D_800B0AA0[i] = 0;
                }
            }
        }
    }
    func_8000B4E0();
}

// Reads the buttons of the controllers in mask: changed since the last read, and held.
void func_8000BCB4(u16 *changed, u16 *held, u32 mask) {
    s32 i;

    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    osContGetReadData(D_800B0AB0);
    for (i = 0; i < 4; i++) {
        if ((1 << i) & mask) {
            changed[i] = D_800B0AB0[i].button ^ D_8009CDB8[i];
            held[i] = D_800B0AB0[i].button;
            D_8009CDB8[i] = D_800B0AB0[i].button;
        }
    }
}

// Reads buttons and sticks, and keeps g_cont_pattern up to date. Without controller 1 the others
// count as unplugged too.
void func_8000BD78(u16 *changed, u16 *held, s8 *stick_x, s8 *stick_y, u32 mask) {
    s32 i;

    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    osContGetReadData(D_800B0AB0);
    if (g_cont_pattern & 1) {
        for (i = 0; i < 4; i++) {
            if (D_800B0AB0[i].errno == 0) {
                g_cont_pattern |= 1 << i;
                changed[i] = D_800B0AB0[i].button ^ D_8009CDB8[i];
                held[i] = D_800B0AB0[i].button;
                D_8009CDB8[i] = D_800B0AB0[i].button;
                stick_x[i] = D_800B0AB0[i].stick_x;
                stick_y[i] = D_800B0AB0[i].stick_y;
            } else {
                g_cont_pattern &= ~(1 << i);
                D_800B0AB0[i].button = 0;
                changed[i] = D_800B0AB0[i].button ^ D_8009CDB8[i];
                held[i] = D_800B0AB0[i].button;
                D_8009CDB8[i] = D_800B0AB0[i].button;
                D_800B0AB0[i].stick_x = 0;
                stick_x[i] = D_800B0AB0[i].stick_x;
                D_800B0AB0[i].stick_y = 0;
                stick_y[i] = D_800B0AB0[i].stick_y;
            }
        }
    } else {
        for (i = 0; i < 4; i++) {
            g_cont_pattern &= ~(1 << i);
            D_800B0AB0[i].button = 0;
            changed[i] = D_800B0AB0[i].button ^ D_8009CDB8[i];
            held[i] = D_800B0AB0[i].button;
            D_8009CDB8[i] = D_800B0AB0[i].button;
            D_800B0AB0[i].stick_x = 0;
            stick_x[i] = D_800B0AB0[i].stick_x;
            D_800B0AB0[i].stick_y = 0;
            stick_y[i] = D_800B0AB0[i].stick_y;
        }
    }
}

// Once a frame: the controllers in mask, then the motors and the next read.
void func_8000BF8C(u32 mask) {
    s32 i;

    func_8000BD78(g_controller_pressed, g_controller_buttons, g_stick_x, g_stick_y, mask);
    SPLIT_CHANGED(mask)
    func_8000B4E0();
}

// Turns a Controller Pak name into ASCII; "Other Game" if it has characters we can't show.
void func_8000C050(u8 *src, u8 *dst, s32 n) {
    s32 i;

    for (i = 0; i < n; i++) {
        if (src[i] >= 0x42) {
            sprintf(dst, "%s", D_8009CE80);
            return;
        }
        dst[i] = D_8009CDC0[src[i]];
    }
}

// Turns ASCII into a Controller Pak name of 16 characters.
void func_8000C0C8(u8 *src, u8 *dst, s32 n) {
    s32 i;

    for (i = 0; i < 16; i++) {
        dst[i] = 0;
    }
    for (i = 0; i < n; i++) {
        dst[i] = D_8009CE20[src[i]];
    }
}

// How many files the pak can hold and how many it has. Tries again if the pak was changed.
s32 func_8000C124(s32 chan, s32 *max_files, s32 *files_used) {
    s32 err;

    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    err = osPfsNumFiles(&D_800B08B0[chan], max_files, files_used);
    osContStartReadData(&D_800B0A50);
    if (err == 5) {
        func_8000B8BC();
        if (g_pak_error[0] != 0) {
            return g_pak_error[0];
        }
        osRecvMesg(&D_800B0A50, D_800B0A68, 1);
        err = osPfsNumFiles(&D_800B08B0[chan], max_files, files_used);
        osContStartReadData(&D_800B0A50);
    }
    return err;
}

s32 func_8000C224(s32 chan, s32 *free_bytes) {
    s32 err;

    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    err = osPfsFreeBlocks(&D_800B08B0[chan], free_bytes);
    osContStartReadData(&D_800B0A50);
    return err;
}

// Reads one of our files. Sizes are whole 32-byte blocks.
s32 func_8000C2AC(s32 chan, u8 *game_name, u8 *ext_name, s32 size, void *buf) {
    s32 file;
    s32 err;

    if (size & 0x1F) {
        size += 0x20;
        size &= ~0x1F;
    }
    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    err = osPfsFindFile(&D_800B08B0[chan], COMPANY_CODE, GAME_CODE, game_name, ext_name, &file);
    if (err == 0) {
        err = osPfsReadWriteFile(&D_800B08B0[chan], file, 0, 0, size, buf);
    }
    osContStartReadData(&D_800B0A50);
    return err;
}

// Writes one of our files, making it first if it isn't there.
s32 func_8000C3AC(s32 chan, u8 *game_name, u8 *ext_name, s32 size, void *buf) {
    s32 file;
    s32 err;

    if (size & 0x1F) {
        size += 0x20;
        size &= ~0x1F;
    }
    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    err = osPfsFindFile(&D_800B08B0[chan], COMPANY_CODE, GAME_CODE, game_name, ext_name, &file);
    if (err == 5) {
        if (size < 0x100) {
            size = 0x100;
        }
        err = osPfsAllocateFile(&D_800B08B0[chan], COMPANY_CODE, GAME_CODE, game_name, ext_name, size, &file);
    }
    if (err == 0) {
        err = osPfsReadWriteFile(&D_800B08B0[chan], file, 1, 0, size, buf);
    }
    osContStartReadData(&D_800B0A50);
    return err;
}

s32 func_8000C518(s32 chan, u16 company, u32 game, u8 *game_name, u8 *ext_name) {
    s32 err;

    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    err = osPfsDeleteFile(&D_800B08B0[chan], company, game, game_name, ext_name);
    osContStartReadData(&D_800B0A50);
    return err;
}

// The state of every file on the pak, with one error code per file.
s32 func_8000C5D0(s32 chan, PfsState *states, s32 *errs, s32 count) {
    s32 i;

    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    for (i = 0; i < count; i++) {
        errs[i] = osPfsFileState(&D_800B08B0[chan], i, &states[i]);
    }
    osContStartReadData(&D_800B0A50);
    return 0;
}

s32 func_8000C6A8(s32 chan) {
    s32 err;

    osRecvMesg(&D_800B0A50, D_800B0A68, 1);
    err = osPfsRepairId(&D_800B08B0[chan]);
    osContStartReadData(&D_800B0A50);
    return err;
}
