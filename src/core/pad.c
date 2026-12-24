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
static u16 s_controller_released[MAX_PLAYERS] = {0, 0, 0, 0}; // UNUSED: just released (changed, not held), never read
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

// Splits the changed buttons of the controllers in mask into just pressed (g_menu_buttons) and just released.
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

// Stops the rumble motors of all four controllers: at a reset, when the game is paused, after a race, and now and then
// wherever no player is racing. Waits for the read that is under way, sets each motor up again and stops it, and sets
// the time left to rumble to 0; RR_rumbleUpdate then starts the next read. The new reading isn't used: g_menu_buttons
// is worked out again from the last one.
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

// RR_rumbleStopAll without setting the motors up again.
// UNUSED: nothing calls it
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

// Once a frame, after the controllers have been read: brings each motor in line with g_rumble, the frames it has left
// to run, and counts that down. A motor is started when it stands and has frames left, stopped when it runs and has
// none; in the attract mode nothing rumbles. On the title screen and in the pause it looks every 30 frames for a Rumble
// Pak in the slots without a Controller Pak, and stops its motor; such a pak is only used after the next
// RR_rumbleDetect. Ends by starting the next controller read.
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

// Start-up: finds the controllers (g_cont_pattern) and what is in their pak slots. A pak that answers as a Controller
// Pak is noted in g_has_controller_pak; one that seems broken may be a Rumble Pak, so its motor is tried and
// s_has_rumble_pak set if that works. g_pak_error gets the result, "no pak" for a Rumble Pak. Then starts the first
// read.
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

// Looks at the first controller's pak slot again, for the menus that save and load. Forgets the last scan of the pak
// (RR_pakStateReset) and tries to set up the Controller Pak. g_pak_error[0] is then PAK_OK, "new pak" if it was changed
// for another one, "no pak" for a Rumble Pak, or what is wrong. A Rumble Pak isn't noted here: controller 1 doesn't
// rumble until RR_rumbleDetect.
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

// Looks for Rumble Paks in every slot, when a race starts: a pak that isn't a good Controller Pak and whose motor can
// be set up is one (s_has_rumble_pak). g_has_controller_pak becomes 0 for all, so that the save menu looks for the pak
// again.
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

// Reads only the buttons of the controllers in mask (a bit each): changed gets those that differ from the last read,
// held those that are down.
// UNUSED: nothing calls it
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

// Takes the reading of all four controllers: the buttons that changed since the last one, those held, and the sticks. A
// controller that doesn't answer counts as untouched, and its bit in g_cont_pattern goes off until it answers again.
// Without controller 1 the others count as unplugged too, see ORIGINAL BUG below.
// UNUSED: mask (never read; g_controller_mask is always all four)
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
        // ORIGINAL BUG (likely): nothing here looks whether controller 1 answers again, so its bit stays off. Once it
        // has been unplugged for a moment, no controller works until the power is switched off. The title screen does
        // ask for that ("Please Power Off and Attach Controller"), but a race just goes on.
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

// Once a frame: takes the reading of the controllers, works out which buttons were just pressed (only for those in
// mask), then does the rumble motors and starts the next read.
void RR_padUpdate(u32 mask) {
    s32 i;      // UNUSED: SPLIT_CHANGED has its own

    RR_padRead(g_controller_changed, g_controller_buttons, g_stick_x, g_stick_y, mask);
    SPLIT_CHANGED(mask)
    RR_rumbleUpdate();
}

// Turns n characters of a name on a Controller Pak into ASCII with a table; codes without a character become spaces.
// With a code past the pak's font (a Japanese name, for example) dst becomes "Other Game". Only then does dst get a 0
// at the end.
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

// Turns n characters of ASCII (at most 16) into a name for the Controller Pak with a table, and fills it up to 16 with
// 0. Characters that the pak doesn't have become 0. See ORIGINAL BUG below.
void RR_pakNameFromAscii(u8 *src, u8 *dst, s32 n) {
    s32 i;

    for (i = 0; i < 16; i++) {
        dst[i] = 0;
    }
    // ORIGINAL BUG: small letters and all else from 0x60 on read past the end of the table (96 entries). No effect, the
    // game only passes capitals. Probably meant to check for that.
    for (i = 0; i < n; i++) {
        dst[i] = s_ascii_to_pak_font[src[i]];
    }
}

// How many files the pak of controller chan can hold and how many it has. If the pak was changed, it is detected again
// (only controller 1's, the only one the game uses) and asked once more. Returns an error code, PAK_OK if it worked.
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

// How many bytes are free on the pak of controller chan. As all these functions it waits for the controller read under
// way, talks to the pak, and starts the next read. Returns an error code, PAK_OK if it worked.
s32 RR_pakFreeBytes(s32 chan, s32 *free_bytes) {
    s32 err;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    err = osPfsFreeBlocks(&s_pfs[chan], free_bytes);
    osContStartReadData(&s_si_queue);
    return err;
}

// Reads the first size bytes (rounded up to whole blocks of 32) of one of this game's files into buf: finds the file by
// its name and extension, then reads it. Returns an error code, PAK_OK if it worked.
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

// Writes size bytes (rounded up to whole blocks of 32) from buf to one of this game's files. If there is no such file
// it is made first, at least 256 bytes (a page) long. Returns an error code, PAK_OK if it worked.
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

// Deletes the file with these codes and names from the pak of controller chan, also another game's. Returns an error
// code, PAK_OK if it worked.
s32 RR_pakFileDelete(s32 chan, u16 company, u32 game, u8 *game_name, u8 *ext_name) {
    s32 err;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    err = osPfsDeleteFile(&s_pfs[chan], company, game, game_name, ext_name);
    osContStartReadData(&s_si_queue);
    return err;
}

// Asks for name, size and codes of the first count files on the pak, for the list in the pak menu. Every file has its
// own error code in errs (an empty place gives an error). Always returns PAK_OK.
s32 RR_pakFileStates(s32 chan, PfsState *states, s32 *errs, s32 count) {
    s32 i;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    for (i = 0; i < count; i++) {
        errs[i] = osPfsFileState(&s_pfs[chan], i, &states[i]);
    }
    osContStartReadData(&s_si_queue);
    return PAK_OK;
}

// Tries to repair a pak whose header (ID) is damaged; files may be lost. Returns an error code, PAK_OK if it worked.
s32 RR_pakRepairId(s32 chan) {
    s32 err;

    osRecvMesg(&s_si_queue, s_si_msgs, OS_MESG_BLOCK);
    err = osPfsRepairId(&s_pfs[chan]);
    osContStartReadData(&s_si_queue);
    return err;
}
