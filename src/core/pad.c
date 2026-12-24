// Controllers, rumble and the Controller Pak (0x8000B2D0 - 0x8000C720). One message queue
// (s_si_queue) guards the serial interface: each function takes the "read done" message, talks to
// the hardware, and ends by starting the next controller read.
// RR_padUpdate runs once a frame: buttons, sticks and which buttons changed. RR_rumbleUpdate starts
// and stops the rumble motors. The rest wraps libultra's osPfs calls for save.c.
#include "common.h"
#include "ultra.h"
#include "core/game.h"
#include "core/pad.h"
#include "core/state.h"
#include "menu/save.h"

// libultra's names.
#define OS_EVENT_SI 5           // the serial interface is done
#define CONT_JOYPORT 0x4        // OSContStatus.type: it has a slot for a pak
#define CONT_CARD_ON 0x1        // OSContStatus.status: with a pak in it
#define PFS_READ 0
#define PFS_WRITE 1

u16 g_controller_buttons[MAX_PLAYERS] = {0, 0, 0, 0};       // held now
u16 g_controller_changed[MAX_PLAYERS] = {0, 0, 0, 0};       // changed since the last frame
s8 g_stick_x[MAX_PLAYERS] = {0, 0, 0, 0};
s8 g_stick_y[MAX_PLAYERS] = {0, 0, 0, 0};
u16 g_menu_buttons[MAX_PLAYERS] = {0, 0, 0, 0};             // changed and held: just pressed
static u16 s_controller_released[MAX_PLAYERS] = {0, 0, 0, 0}; // changed and not held: just released
static u16 s_controller_last[MAX_PLAYERS] = {0, 0, 0, 0};   // held at the last read
static u8 s_pak_font_to_ascii[96] = {
    32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 48, 49, 50, 51, 52, 53, 54, 55,
    56, 57, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86,
    87, 88, 89, 90, 33, 34, 35, 39, 42, 43, 44, 45, 46, 47, 58, 61, 63, 64, 32, 32, 32, 32, 32, 32,
    32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32,
}; // Controller Pak font code to ASCII
static u8 s_ascii_to_pak_font[96] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    15, 52, 53, 54, 0, 0, 0, 55, 0, 0, 56, 57, 58, 59, 60, 61, 16, 17, 18, 19, 20, 21, 22, 23, 24,
    25, 62, 0, 0, 63, 0, 64, 65, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41,
    42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 0, 0, 0, 0, 0,
}; // ASCII to Controller Pak font code
static char *s_pak_other_game_text = "Other Game";
u8 g_cont_pattern = 3;                                      // osContInit's bit pattern (bit n: controller n+1 present)
static OSPfs s_pfs[MAX_PLAYERS];
static OSMesgQueue s_si_queue;                              // serial interface: one message when a read is done
static OSMesg s_si_msgs[8];
static OSContStatus s_cont_status[MAX_PLAYERS];
static s16 s_motor_on[MAX_PLAYERS];                         // 1: motor running
u16 g_has_controller_pak[MAX_PLAYERS];                      // 1: Controller Pak in the slot
s16 g_rumble[MAX_PLAYERS];                                  // frames left to rumble
static OSContPad s_cont_pads[MAX_PLAYERS];
static s16 s_has_rumble_pak[MAX_PLAYERS];                   // 1: Rumble Pak in the slot

// Splits the changed buttons of the controllers in mask into just pressed and just released.
#define SPLIT_CHANGED(mask)                                                             \
    {                                                                                   \
        s32 i;                                                                          \
        for (i = 0; i < MAX_PLAYERS; i++) {                                             \
            if ((1 << i) & (mask)) {                                                    \
                g_menu_buttons[i] = g_controller_changed[i] & g_controller_buttons[i];  \
                s_controller_released[i] = g_controller_changed[i] ^ g_menu_buttons[i]; \
            }                                                                           \
        }                                                                               \
    }

// Stops every motor: at a reset, and now and then outside races.
void RR_rumbleStopAll(void) {
    s16 *rumble = g_rumble;
    s32 i;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    osContGetReadData(s_cont_pads);
    SPLIT_CHANGED(0xF)
    for (i = 0; i < MAX_PLAYERS; i++) {
        osMotorInit(&s_si_queue, &s_pfs[i], i);
        osMotorStop(&s_pfs[i]);
        rumble[i] = 0;
    }
    RR_rumbleUpdate();
}

// The same without setting the motors up again; nothing calls it.
void RR_rumbleStop(void) {
    s16 *rumble = g_rumble;
    s32 i;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    osContGetReadData(s_cont_pads);
    SPLIT_CHANGED(0xF)
    for (i = 0; i < MAX_PLAYERS; i++) {
        osMotorStop(&s_pfs[i]);
        rumble[i] = 0;
    }
    RR_rumbleUpdate();
}

// Starts and stops the motors, looks for new Rumble Paks once a second and starts the next read.
void RR_rumbleUpdate(void) {
    s32 i;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (g_state == GAME_STATE_ATTRACT_RACE) {
            g_rumble[i] = 0;
        }
        if (s_has_rumble_pak[i] != 0 && g_rumble[i] != s_motor_on[i]) {
            if (g_rumble[i] < s_motor_on[i]) {
                if (s_motor_on[i] != 0) {
                    if (osMotorStop(&s_pfs[i]) == 0) {
                        s_motor_on[i]--;
                    }
                }
            } else {
                if (s_motor_on[i] == 0) {
                    if (osMotorStart(&s_pfs[i]) == 0) {
                        s_motor_on[i]++;
                    }
                }
            }
        }
        if (g_frame_count % 30 == 0 && (g_state == GAME_STATE_TITLE || g_paused != 0)
            && g_has_controller_pak[i] == 0 && g_rumble[i] == 0) {
            if (osPfsInitPak(&s_si_queue, &s_pfs[i], i) == PAK_ERROR_ID_BROKEN) {
                osMotorInit(&s_si_queue, &s_pfs[i], i);
                osMotorStop(&s_pfs[i]);
                osMotorInit(&s_si_queue, &s_pfs[i], i);
                osMotorStop(&s_pfs[i]);
            }
        }
        if (g_rumble[i] != 0) {
            g_rumble[i]--;
        }
    }
    osContStartReadData(&s_si_queue);
}

// Start-up: finds the controllers and what is in their pak slots.
void RR_padInit(void) {
    s32 i;
    s32 err;

    osCreateMesgQueue(&s_si_queue, s_si_msgs, 8);
    osSetEventMesg(OS_EVENT_SI, &s_si_queue, s_si_msgs[0]);
    osContInit(&s_si_queue, &g_cont_pattern, s_cont_status);
    for (i = 0; i < MAX_PLAYERS; i++) {
        s_motor_on[i] = 0;
        g_rumble[i] = 0;
        s_has_rumble_pak[i] = 0;
        g_has_controller_pak[i] = 0;
        if (g_cont_pattern & (1 << i)) {
            if ((s_cont_status[i].type & CONT_JOYPORT) && (s_cont_status[i].status & CONT_CARD_ON)) {
                err = osPfsInitPak(&s_si_queue, &s_pfs[i], i);
                g_pak_error[i] = err;
                if (err == PAK_ERROR_ID_BROKEN) {
                    if (osMotorInit(&s_si_queue, &s_pfs[i], i) == 0) {
                        s_has_rumble_pak[i] = 1;
                        g_pak_error[i] = PAK_ERROR_NO_PAK;
                    } else {
                        g_pak_error[i] = err;
                    }
                } else if (err == PAK_OK) {
                    g_has_controller_pak[i] = 1;
                }
            } else {
                g_pak_error[i] = PAK_ERROR_NO_PAK;
            }
        }
    }
    RR_rumbleUpdate();
}

// Looks at the first controller's pak slot again.
void RR_pakDetect(void) {
    s32 i;

    RR_pakStateReset();
    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    osContGetReadData(s_cont_pads);
    SPLIT_CHANGED(0xF)
    for (i = 0; i < 1; i++) {
        s_motor_on[i] = 0;
        g_rumble[i] = 0;
        s_has_rumble_pak[i] = 0;
        if ((g_cont_pattern & (1 << i)) && (s_cont_status[i].type & CONT_JOYPORT)) {
            g_pak_error[i] = osPfsInitPak(&s_si_queue, &s_pfs[i], i);
            if (g_pak_error[i] == PAK_ERROR_NEW_PAK && g_has_controller_pak[i] == 0) {
                g_pak_error[i] = osPfsInitPak(&s_si_queue, &s_pfs[i], i);
            }
            if (g_pak_error[i] == PAK_ERROR_ID_BROKEN) {
                g_has_controller_pak[i] = 0;
                if (osMotorInit(&s_si_queue, &s_pfs[i], i) != 0) {
                    g_pak_error[i] = PAK_ERROR_ID_BROKEN;
                } else {
                    g_pak_error[i] = PAK_ERROR_NO_PAK;
                }
            } else if (g_pak_error[i] == PAK_OK || g_pak_error[i] == PAK_ERROR_NEW_PAK) {
                if (g_has_controller_pak[i] == 0) {
                    g_pak_error[i] = PAK_OK;
                }
                g_has_controller_pak[i] = 1;
            }
        }
    }
    RR_rumbleUpdate();
}

// Looks for Rumble Paks in every slot.
void RR_rumbleDetect(void) {
    s32 i;

    RR_pakStateReset();
    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    osContGetReadData(s_cont_pads);
    SPLIT_CHANGED(0xF)
    for (i = 0; i < MAX_PLAYERS; i++) {
        s_motor_on[i] = 0;
        g_rumble[i] = 0;
        s_has_rumble_pak[i] = 0;
        g_has_controller_pak[i] = 0;
        if ((g_cont_pattern & (1 << i)) && (s_cont_status[i].type & CONT_JOYPORT)) {
            g_pak_error[i] = osPfsInitPak(&s_si_queue, &s_pfs[i], i);
            if (g_pak_error[i] == PAK_ERROR_ID_BROKEN) {
                if (osMotorInit(&s_si_queue, &s_pfs[i], i) == 0) {
                    s_has_rumble_pak[i] = 1;
                    g_has_controller_pak[i] = 0;
                }
            }
        }
    }
    RR_rumbleUpdate();
}

// Reads the buttons of the controllers in mask: changed since the last read, and held.
void RR_padReadButtons(u16 *changed, u16 *held, u32 mask) {
    s32 i;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    osContGetReadData(s_cont_pads);
    for (i = 0; i < MAX_PLAYERS; i++) {
        if ((1 << i) & mask) {
            changed[i] = s_cont_pads[i].button ^ s_controller_last[i];
            held[i] = s_cont_pads[i].button;
            s_controller_last[i] = s_cont_pads[i].button;
        }
    }
}

// Reads buttons and sticks, and keeps g_cont_pattern up to date. Without controller 1 the others
// count as unplugged too.
void RR_padRead(u16 *changed, u16 *held, s8 *stick_x, s8 *stick_y, u32 mask) {
    s32 i;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    osContGetReadData(s_cont_pads);
    if (g_cont_pattern & 1) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (s_cont_pads[i].errno == 0) {
                g_cont_pattern |= 1 << i;
                changed[i] = s_cont_pads[i].button ^ s_controller_last[i];
                held[i] = s_cont_pads[i].button;
                s_controller_last[i] = s_cont_pads[i].button;
                stick_x[i] = s_cont_pads[i].stick_x;
                stick_y[i] = s_cont_pads[i].stick_y;
            } else {
                g_cont_pattern &= ~(1 << i);
                s_cont_pads[i].button = 0;
                changed[i] = s_cont_pads[i].button ^ s_controller_last[i];
                held[i] = s_cont_pads[i].button;
                s_controller_last[i] = s_cont_pads[i].button;
                s_cont_pads[i].stick_x = 0;
                stick_x[i] = s_cont_pads[i].stick_x;
                s_cont_pads[i].stick_y = 0;
                stick_y[i] = s_cont_pads[i].stick_y;
            }
        }
    } else {
        for (i = 0; i < MAX_PLAYERS; i++) {
            g_cont_pattern &= ~(1 << i);
            s_cont_pads[i].button = 0;
            changed[i] = s_cont_pads[i].button ^ s_controller_last[i];
            held[i] = s_cont_pads[i].button;
            s_controller_last[i] = s_cont_pads[i].button;
            s_cont_pads[i].stick_x = 0;
            stick_x[i] = s_cont_pads[i].stick_x;
            s_cont_pads[i].stick_y = 0;
            stick_y[i] = s_cont_pads[i].stick_y;
        }
    }
}

// Once a frame: the controllers in mask, then the motors and the next read.
void RR_padUpdate(u32 mask) {
    s32 i;

    RR_padRead(g_controller_changed, g_controller_buttons, g_stick_x, g_stick_y, mask);
    SPLIT_CHANGED(mask)
    RR_rumbleUpdate();
}

// Turns a Controller Pak name into ASCII; "Other Game" if it has characters we can't show.
void RR_pakNameToAscii(u8 *src, u8 *dst, s32 n) {
    s32 i;

    for (i = 0; i < n; i++) {
        if (src[i] >= 0x42) {     // past the last character of the font
            sprintf(dst, "%s", s_pak_other_game_text);
            return;
        }
        dst[i] = s_pak_font_to_ascii[src[i]];
    }
}

// Turns ASCII into a Controller Pak name of 16 characters.
void RR_pakNameFromAscii(u8 *src, u8 *dst, s32 n) {
    s32 i;

    for (i = 0; i < 16; i++) {
        dst[i] = 0;
    }
    for (i = 0; i < n; i++) {
        dst[i] = s_ascii_to_pak_font[src[i]];
    }
}

// How many files the pak can hold and how many it has. Tries again if the pak was changed.
s32 RR_pakNumFiles(s32 chan, s32 *max_files, s32 *files_used) {
    s32 err;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    err = osPfsNumFiles(&s_pfs[chan], max_files, files_used);
    osContStartReadData(&s_si_queue);
    if (err == PAK_ERROR_INVALID) {
        RR_pakDetect();
        if (g_pak_error[0] != PAK_OK) {
            return g_pak_error[0];
        }
        osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
        err = osPfsNumFiles(&s_pfs[chan], max_files, files_used);
        osContStartReadData(&s_si_queue);
    }
    return err;
}

// How many bytes are free on the pak. As all the Pak functions it returns an error code, PAK_OK if it worked.
s32 RR_pakFreeBytes(s32 chan, s32 *free_bytes) {
    s32 err;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    err = osPfsFreeBlocks(&s_pfs[chan], free_bytes);
    osContStartReadData(&s_si_queue);
    return err;
}

// Reads one of our files. Sizes are whole 32-byte blocks.
s32 RR_pakFileRead(s32 chan, u8 *game_name, u8 *ext_name, s32 size, void *buf) {
    s32 file;
    s32 err;

    if (size & 0x1F) {
        size += 0x20;
        size &= ~0x1F;
    }
    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    err = osPfsFindFile(&s_pfs[chan], COMPANY_CODE, GAME_CODE, game_name, ext_name, &file);
    if (err == PAK_OK) {
        err = osPfsReadWriteFile(&s_pfs[chan], file, PFS_READ, 0, size, buf);
    }
    osContStartReadData(&s_si_queue);
    return err;
}

// Writes one of our files, making it first if it isn't there.
s32 RR_pakFileWrite(s32 chan, u8 *game_name, u8 *ext_name, s32 size, void *buf) {
    s32 file;
    s32 err;

    if (size & 0x1F) {
        size += 0x20;
        size &= ~0x1F;
    }
    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    err = osPfsFindFile(&s_pfs[chan], COMPANY_CODE, GAME_CODE, game_name, ext_name, &file);
    if (err == PAK_ERROR_INVALID) {
        if (size < 0x100) {
            size = 0x100;
        }
        err = osPfsAllocateFile(&s_pfs[chan], COMPANY_CODE, GAME_CODE, game_name, ext_name, size, &file);
    }
    if (err == PAK_OK) {
        err = osPfsReadWriteFile(&s_pfs[chan], file, PFS_WRITE, 0, size, buf);
    }
    osContStartReadData(&s_si_queue);
    return err;
}

// Deletes a file, also another game's.
s32 RR_pakFileDelete(s32 chan, u16 company, u32 game, u8 *game_name, u8 *ext_name) {
    s32 err;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    err = osPfsDeleteFile(&s_pfs[chan], company, game, game_name, ext_name);
    osContStartReadData(&s_si_queue);
    return err;
}

// The state of every file on the pak, with one error code per file.
s32 RR_pakFileStates(s32 chan, PfsState *states, s32 *errs, s32 count) {
    s32 i;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    for (i = 0; i < count; i++) {
        errs[i] = osPfsFileState(&s_pfs[chan], i, &states[i]);
    }
    osContStartReadData(&s_si_queue);
    return PAK_OK;
}

// Tries to repair a pak whose header is damaged.
s32 RR_pakRepairId(s32 chan) {
    s32 err;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    err = osPfsRepairId(&s_pfs[chan]);
    osContStartReadData(&s_si_queue);
    return err;
}
