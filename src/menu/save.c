// Saved games on the Controller Pak (0x8001F960 - 0x80020FE0): six slots (files with
// extension 'A'..'F' of game "ROAD RASH 64"), each 0xF8 bytes with a checksum, the pak
// menu, and the last pak error.
// RR_pakScan reads every file of ours into s_save_slots and works out which slots are free;
// RR_saveWrite and RR_saveRead use it. The RR_pak functions of core/pad.c wrap the osPfs calls.
#include "common.h"
#include "ultra.h"
#include "core/pad.h"
#include "gfx/video.h"
#include "menu/menu.h"
#include "menu/save.h"
#include "menu/text.h"

static char s_str_pak_erase_note[] = "Erase Game Note";
static char s_str_pak_note_name[] = "Game Note Name";
static char s_str_pak_not_found[] = "No Controller Pak Found";
static char s_str_pak_insert[] = "Please insert Controller Pak";
static char s_str_pak_a_retry[] = "A-Button to Retry";
static char s_str_pak_b_continue[] = "B-Button to continue";
static char s_str_pak_new_found[] = "New Controller Pak Found";
static char s_str_pak_a_refresh[] = "A-Button to Refresh";           // UNUSED: never shown
static char s_str_pak_erase_error[] = "Error Erasing Game Note";     // UNUSED: never shown
static char s_str_pak_is_corrupted[] = "Controller Pak is Corrupted";
static char s_str_pak_a_repair[] = "A-Button to Repair";
static char s_str_pak_a_continue[] = "A-Button to continue";         // UNUSED: never shown

#define SAVE_FILE_SIZE 0x100        // PlayerInfo filled up to a whole page
#define PAK_MAX_FILES 16
#define PAK_LINES_SHOWN 11

// s_pak_menu_deleting.
#define PAK_DELETE_ASKED 0x1
#define PAK_DELETE_A_HELD 0x8000    // A is still held from asking

static s32 s_pak_repair_timer = 0;  // frames left to show the repair's result
static s32 s_save_state[SAVE_SLOT_COUNT] = {
    SAVE_SLOT_FREE, SAVE_SLOT_FREE, SAVE_SLOT_FREE, SAVE_SLOT_FREE, SAVE_SLOT_FREE, SAVE_SLOT_FREE,
};

static s32 s_pak_menu_cursor;
static s32 s_pak_menu_deleting;     // PAK_DELETE_ bits; 0: not deleting
u16 g_pak_pages_full;
s32 g_pak_error[4];
static s32 s_pak_menu_top;          // first line shown
static s32 s_pak_max_files;
static s32 s_pak_menu_wait;         // 1 until the menu has seen a frame without input
static u8 s_pak_buffer[SAVE_FILE_SIZE];
static s32 s_pak_errs[PAK_MAX_FILES];   // per place for a file (a note): PAK_OK, or an error when it is empty
static s32 s_pak_file_count;        // files on the pak
static s32 s_pak_free;              // free bytes; after RR_pakScan: pages left over by the slots
static s32 s_pak_our_files;         // UNUSED: only written; how many files on the pak are ours
static PfsState s_pak_states[PAK_MAX_FILES];
static u16 s_pak_scanned;           // 1 once the pak's files have been read
static s32 s_pak_missing_timer;     // frames left to show "No Controller Pak Found" after a retry
static PlayerInfo s_save_slots[SAVE_SLOT_COUNT];

// Returns the checksum of a saved game: the sum of its words. The checksum in the data has to be 0 for this.
s32 RR_saveChecksum(PlayerInfo *data) {
    s32 *word = (s32 *)data;
    s32 sum = 0;

    while (word < (s32 *)(data + 1)) {
        sum += *word++;
    }
    return sum;
}

// Notes an error: looks at the pak again (which sets g_pak_error[0] itself and resets the scan and the menu), then
// puts err in g_pak_error[0].
void RR_pakSetError(s32 err) {
    RR_pakDetect();
    g_pak_error[0] = err;
}

// Forgets what is known of the pak's files and puts the pak menu back to its start; the next RR_pakScan or pak menu
// reads the pak again. The save slots and the error stay as they are.
void RR_pakStateReset(void) {
    s_pak_scanned = 0;
    s_pak_menu_cursor = 0;
    s_pak_menu_deleting = 0;
    s_pak_menu_top = 0;
    s_pak_menu_wait = 1;
    s_pak_missing_timer = 0;
}

// Pressed this frame and still held.
#define PAD_HIT(b) ((g_controller_changed[0] & (b)) && (g_controller_buttons[0] & (b)))
#define PAK_LINE_Y(n) (((n) - s_pak_menu_top) * 12 + 52)

// The boot-time Controller Pak menu: the "no pak", "new pak" and "corrupted, repair?" messages,
// or the list of the pak's files, where A (twice) deletes one and Start continues.
void RR_pakMenuRender(void) {
    u8 color[4];
    f32 black[4];
    char buf[0x20];
    s32 selected;
    s32 err;
    s32 i;
    s32 file_count;

    color[0] = 192;
    color[1] = 192;
    color[2] = 192;
    color[3] = 255;
    black[0] = black[1] = black[2] = 0.0f;
    black[3] = 1.0f;
    RR_boxQueue(0.0f, 0.0f, g_screen_width / 320.0f * 320.0f, g_screen_height / 240.0f * 240.0f, black);
    selected = -1;
    // An error: its message and what to do about it.
    if (g_pak_error[0] != PAK_OK) {
        switch (g_pak_error[0]) {
        case PAK_ERROR_NO_PAK:
            RR_textDraw(s_str_pak_not_found, 50.0f, 80.0f, color, FONT_LARGE, 1.0f);
            RR_textDraw(s_str_pak_a_retry, 50.0f, 110.0f, color, FONT_LARGE, 1.0f);
            RR_textDraw(s_str_pak_b_continue, 50.0f, 130.0f, color, FONT_LARGE, 1.0f);
            if (PAD_HIT(CONTROLLER_BUTTON_A)) {
                RR_pakDetect();
                s_pak_scanned = 0;
                s_pak_menu_deleting = 0;
                s_pak_menu_top = 0;
                s_pak_menu_cursor = 0;
            } else if (PAD_HIT(CONTROLLER_BUTTON_B)) {
                g_intro_skip = 0;
                g_pak_error[0] = PAK_OK;
            }
            return;
        case PAK_ERROR_NEW_PAK:
            RR_textDraw(s_str_pak_new_found, 50.0f, 90.0f, color, FONT_LARGE, 1.0f);
            RR_textDraw(s_str_pak_a_retry, 50.0f, 110.0f, color, FONT_LARGE, 1.0f);
            RR_textDraw(s_str_pak_b_continue, 50.0f, 130.0f, color, FONT_LARGE, 1.0f);
            if (PAD_HIT(CONTROLLER_BUTTON_A)) {
                RR_pakDetect();
                s_pak_scanned = 0;
                s_pak_menu_deleting = 0;
                s_pak_menu_top = 0;
                s_pak_menu_cursor = 0;
            } else if (PAD_HIT(CONTROLLER_BUTTON_B)) {
                g_intro_skip = 0;
                g_pak_error[0] = PAK_OK;
            }
            return;
        case PAK_ERROR_INVALID:
        case PAK_ERROR_ID_BROKEN:
            RR_textDraw(s_str_pak_is_corrupted, 50.0f, 50.0f, color, FONT_LARGE, 1.0f);
            RR_textDraw(s_str_pak_a_repair, 50.0f, 80.0f, color, FONT_LARGE, 1.0f);
            RR_textDraw("(Data May Be Lost!)", 50.0f, 100.0f, color, FONT_LARGE, 1.0f);
            RR_textDraw("B-Button to Continue", 50.0f, 130.0f, color, FONT_LARGE, 1.0f);
            RR_textDraw("Without Saving", 50.0f, 150.0f, color, FONT_LARGE, 1.0f);
            if (PAD_HIT(CONTROLLER_BUTTON_A)) {
                err = RR_pakRepairId(0);
                if (err != PAK_OK) {
                    RR_pakSetError(err);
                } else {
                    g_has_controller_pak[0] = 1;
                    g_pak_error[0] = PAK_OK;
                    s_pak_scanned = 0;
                    s_pak_menu_deleting = 0;
                    s_pak_menu_top = 0;
                    s_pak_menu_cursor = 0;
                }
                s_pak_repair_timer = 90;
            } else if (PAD_HIT(CONTROLLER_BUTTON_B)) {
                g_intro_skip = 0;
                s_pak_scanned = 0;
                s_pak_menu_deleting = 0;
                s_pak_menu_top = 0;
                s_pak_menu_cursor = 0;
            }
            if (s_pak_repair_timer != 0) {
                s_pak_repair_timer--;
                if (s_pak_repair_timer < 0) {
                    s_pak_repair_timer = 0;
                }
                if (g_pak_error[0] != PAK_OK) {
                    RR_textDraw("Repair Failed", 50.0f, 170.0f, color, FONT_LARGE, 1.0f);
                } else {
                    // ORIGINAL BUG: with the error gone the next frame doesn't get here, so this shows for one frame
                    // only. The 90 frames of s_pak_repair_timer were meant, as for "Repair Failed".
                    RR_textDraw("Repair Successful", 50.0f, 170.0f, color, FONT_LARGE, 1.0f);
                }
            }
            return;
        }
    }
    s_pak_repair_timer = 0;
    // No pak at all.
    if (g_has_controller_pak[0] == 0) {
        RR_textDraw(s_str_pak_not_found, 50.0f, 70.0f, color, FONT_LARGE, 1.0f);
        RR_textDraw(s_str_pak_insert, 50.0f, 90.0f, color, FONT_LARGE, 1.0f);
        RR_textDraw(s_str_pak_a_retry, 50.0f, 110.0f, color, FONT_LARGE, 1.0f);
        RR_textDraw(s_str_pak_b_continue, 50.0f, 130.0f, color, FONT_LARGE, 1.0f);
        if (PAD_HIT(CONTROLLER_BUTTON_A)) {
            RR_pakDetect();
            if (g_has_controller_pak[0] == 0) {
                s_pak_missing_timer = 90;
            }
            s_pak_scanned = 0;
            s_pak_menu_deleting = 0;
            s_pak_menu_top = 0;
            s_pak_menu_cursor = 0;
        } else if (PAD_HIT(CONTROLLER_BUTTON_B)) {
            g_intro_skip = 0;
        }
        if (s_pak_missing_timer != 0) {
            s_pak_missing_timer--;
            if (s_pak_missing_timer < 0) {
                s_pak_missing_timer = 0;
            }
            RR_textDraw(s_str_pak_not_found, 50.0f, 150.0f, color, FONT_LARGE, 1.0f);
        }
        return;
    }
    // Reads the list of files.
    if (s_pak_scanned == 0) {
        err = RR_pakNumFiles(0, &s_pak_max_files, &s_pak_file_count);
        if (err == PAK_OK) {
            err = RR_pakFreeBytes(0, &s_pak_free);
            if (err == PAK_ERROR_FULL || s_pak_free == 0) {
                g_pak_pages_full = 1;
                err = PAK_OK;
            }
            if (err == PAK_OK) {
                err = RR_pakFileStates(0, s_pak_states, s_pak_errs, s_pak_max_files);
            }
        }
        if (err != PAK_OK) {
            RR_pakSetError(err);
        } else {
            s_pak_scanned = 1;
        }
    }
    // The list: number, name, extension and size in pages; the file under the cursor in yellow.
    RR_textDraw(s_str_pak_erase_note, 40.0f, 22.0f, color, FONT_LARGE, 0.8f);
    RR_textDraw(s_str_pak_note_name, 40.0f, 38.0f, color, FONT_LARGE, 0.6f);
    RR_textDraw("Ext", 176.0f, 38.0f, color, FONT_LARGE, 0.6f);
    RR_textDraw("Size", 220.0f, 38.0f, color, FONT_LARGE, 0.6f);
    if (s_pak_scanned != 0) {
        file_count = 0;
        for (i = 0; i < s_pak_max_files; i++) {
            if (file_count == s_pak_menu_cursor) {
                selected = i;
                color[0] = 255;
                color[1] = 255;
                color[2] = 0;
            } else {
                color[0] = 127;
                color[1] = 127;
                color[2] = 255;
            }
            if (s_pak_errs[i] == PAK_OK) {
                if (file_count >= s_pak_menu_top && file_count - s_pak_menu_top < PAK_LINES_SHOWN) {
                    sprintf(buf, "%ld", i + 1);
                    RR_textDraw(buf, 46.0f, PAK_LINE_Y(file_count), color, FONT_LARGE, 0.6f);
                    // ORIGINAL BUG: buf[16] isn't set to 0, and the 16 characters never hold one (0 becomes
                    // a space). What was in buf before can show behind the name. buf[16] = '\0' was meant.
                    RR_pakNameToAscii(s_pak_states[i].game_name, (u8 *)buf, 16);
                    RR_textDraw(buf, 60.0f, PAK_LINE_Y(file_count), color, FONT_LARGE, 0.6f);
                    RR_pakNameToAscii(s_pak_states[i].ext_name, (u8 *)buf, 1);
                    buf[1] = '\0';
                    RR_textDraw(buf, 180.0f, PAK_LINE_Y(file_count), color, FONT_LARGE, 0.6f);
                    sprintf(buf, "%d", (s_pak_states[i].file_size >> 8) & 0xFFFF);
                    RR_textDraw(buf, 224.0f, PAK_LINE_Y(file_count), color, FONT_LARGE, 0.6f);
                }
                file_count++;
            }
        }
        color[0] = 127;
        color[1] = 127;
        color[2] = 255;
        // A asks, then deletes; B cancels; Start leaves; up and down move the cursor and scroll the list.
        if (PAD_HIT(CONTROLLER_BUTTON_A)) {
            if (s_pak_menu_deleting == 0 && selected >= 0 && s_pak_errs[selected] == PAK_OK) {
                s_pak_menu_deleting = PAK_DELETE_ASKED | PAK_DELETE_A_HELD;
            } else if (s_pak_menu_deleting != 0 && !(s_pak_menu_deleting & PAK_DELETE_A_HELD)) {
                err = RR_pakFileDelete(0, s_pak_states[selected].company_code, s_pak_states[selected].game_code,
                                       s_pak_states[selected].game_name, s_pak_states[selected].ext_name);
                if (err != PAK_OK) {
                    RR_pakSetError(err);
                } else {
                    s_pak_scanned = 0;
                    s_pak_menu_deleting = 0;
                    s_pak_menu_top = 0;
                    s_pak_menu_cursor = 0;
                }
            } else {
                RR_pakDetect();
            }
        } else if (PAD_HIT(CONTROLLER_BUTTON_START) && s_pak_menu_wait == 0) {
            if (s_pak_menu_deleting == 0) {
                g_intro_skip = 0;
            }
        } else if (PAD_HIT(CONTROLLER_BUTTON_B)) {
            if (s_pak_menu_deleting != 0) {
                s_pak_menu_deleting = 0;
            }
        } else if (s_pak_menu_deleting == 0 && PAD_HIT(CONTROLLER_BUTTON_D_UP)) {
            if (s_pak_menu_cursor != 0) {
                s_pak_menu_cursor--;
                if (s_pak_menu_top != 0 && s_pak_menu_top == s_pak_menu_cursor) {
                    s_pak_menu_top = s_pak_menu_cursor - 1;
                }
            }
        } else if (s_pak_menu_deleting == 0 && PAD_HIT(CONTROLLER_BUTTON_D_DOWN)) {
            if (s_pak_menu_cursor < file_count - 1) {
                s_pak_menu_cursor++;
                if (s_pak_menu_top + 10 == s_pak_menu_cursor) {
                    s_pak_menu_top++;
                }
            }
        } else {
            s_pak_menu_wait = 0;
            s_pak_menu_deleting &= 0x7FFF;      // no longer PAK_DELETE_A_HELD
        }
    }
    // The bottom: free pages, and what the buttons do.
    RR_textDraw("Unused Pages", 180.0f, 210.0f, color, FONT_LARGE, 0.6f);
    sprintf(buf, "%3d", (s_pak_free >> 8) & 0xFFFF);
    RR_textDraw(buf, 250.0f, 210.0f, color, FONT_LARGE, 0.6f);
    if (s_pak_menu_deleting != 0) {
        RR_textDraw("A-Button Confirms", 40.0f, 190.0f, color, FONT_LARGE, 0.6f);
        RR_textDraw("B-Button Cancels", 40.0f, 210.0f, color, FONT_LARGE, 0.6f);
    } else {
        RR_textDraw("A-Button Deletes", 40.0f, 190.0f, color, FONT_LARGE, 0.6f);
        RR_textDraw("Start Continues", 40.0f, 210.0f, color, FONT_LARGE, 0.6f);
    }
}

// Forgets the last scan, the menu's cursor and the pak error.
// UNUSED: nothing calls it.
void RR_pakStateClear(void) {
    s_pak_scanned = 0;
    s_pak_menu_cursor = 0;
    s_pak_menu_deleting = 0;
    s_pak_menu_top = 0;
    g_pak_error[0] = PAK_OK;
}

// Tells what a save slot holds, for the lists of saved games. Returns its SAVE_SLOT_ state from the last RR_pakScan;
// only for SAVE_SLOT_USED are name, level and money set.
s32 RR_saveSlotInfo(s32 slot, char *name, s32 *level, s32 *money) {
    if (s_save_state[slot] == SAVE_SLOT_USED) {
        sprintf(name, s_save_slots[slot].name);
        *level = s_save_slots[slot].level;
        *money = s_save_slots[slot].money;
    }
    return s_save_state[slot];
}

// Reads the Controller Pak: our saved games go into s_save_slots, and s_save_state says for each slot whether it is
// used, free or has no room. Looks for a pak first if none is known, and does nothing if there is an error already
// or the pak has been read since the last change. A saved game of another version or with a wrong checksum is
// deleted from the pak. A slot without a file is free as long as the pak has a note and a page for it, counted from
// slot A on. Returns PAK_OK or a PAK_ERROR_; most errors while reading are only left in g_pak_error[0], with PAK_OK
// returned. See ORIGINAL BUG below.
s32 RR_pakScan(void) {
    u8 letter[0x20];
    s32 free_notes = 0;
    s32 err;
    s32 i;

    if (g_has_controller_pak[0] == 0) {
        RR_pakDetect();
        if (g_has_controller_pak[0] == 0) {
            return g_pak_error[0];
        }
    }
    if (g_pak_error[0] != PAK_OK) {
        return g_pak_error[0];
    }
    if (s_pak_scanned != 0) {
        return PAK_OK;
    }
    s_save_state[0] = s_save_state[1] = s_save_state[2] = s_save_state[3] = s_save_state[4] =
        s_save_state[5] = SAVE_SLOT_NO_ROOM;
    // How many files, how much room, and what is in each file's place.
    err = RR_pakNumFiles(0, &s_pak_max_files, &s_pak_file_count);
    if (err != PAK_OK) {
        RR_pakSetError(err);
    } else {
        err = RR_pakFreeBytes(0, &s_pak_free);
        if (err == PAK_ERROR_FULL || s_pak_free == 0) {
            g_pak_pages_full = 1;
            err = PAK_OK;
        } else {
            g_pak_pages_full = 0;
        }
        if (err == PAK_OK) {
            err = RR_pakFileStates(0, s_pak_states, s_pak_errs, s_pak_max_files);
        }
        if (err != PAK_OK) {
            RR_pakSetError(err);
        } else {
            s_pak_scanned = 1;
            free_notes = 0;
            s_pak_our_files = 0;
            // Reads our files into their slots; the extension's letter is the slot.
            for (i = 0; i < s_pak_max_files; i++) {
                if (s_pak_errs[i] == PAK_OK && s_pak_states[i].company_code == COMPANY_CODE &&
                    s_pak_states[i].game_code == GAME_CODE) {
                    s32 slot;

                    s_pak_our_files++;
                    RR_pakNameToAscii(s_pak_states[i].ext_name, letter, 1);
                    slot = letter[0] - 'A';
                    s_save_state[slot] = SAVE_SLOT_USED;
                    err = RR_pakFileRead(0, s_pak_states[i].game_name, s_pak_states[i].ext_name, SAVE_FILE_SIZE,
                                         s_pak_buffer);
                    if (err != PAK_OK) {
                        RR_pakSetError(err);
                    } else {
                        // ORIGINAL BUG: this checks what the slot held before, not the file just read (it is copied
                        // in below). A damaged file can be loaded, and only the next scan notices and deletes it. Even
                        // a good game saved over it is deleted by the scan after that, for the damaged one's sake.
                        // The copy was meant to come first.
                        s32 checksum = s_save_slots[slot].checksum;
                        s32 right_checksum;

                        s_save_slots[slot].checksum = 0;
                        right_checksum = RR_saveChecksum(&s_save_slots[slot]);
                        _bcopy(s_pak_buffer, &s_save_slots[slot], sizeof(PlayerInfo));
                        if (s_save_slots[slot].version != SAVE_VERSION) {
                            err = RR_pakFileDelete(0, s_pak_states[i].company_code, s_pak_states[i].game_code,
                                                   s_pak_states[i].game_name, s_pak_states[i].ext_name);
                            s_save_state[slot] = SAVE_SLOT_FREE;
                            if (err != PAK_OK) {
                                RR_pakSetError(err);
                                return err;
                            }
                        } else if (checksum != right_checksum) {
                            err = RR_pakFileDelete(0, s_pak_states[i].company_code, s_pak_states[i].game_code,
                                                   s_pak_states[i].game_name, s_pak_states[i].ext_name);
                            s_save_state[slot] = SAVE_SLOT_FREE;
                            if (err != PAK_OK) {
                                RR_pakSetError(err);
                                return err;
                            }
                        }
                    }
                } else if (s_pak_errs[i] != PAK_OK) {
                    free_notes++;
                }
            }
        }
    }
    // The other slots are free as long as there are places for files, and pages: one of each for a slot.
    s_pak_free >>= 8;
    for (i = 0; i < SAVE_SLOT_COUNT; i++) {
        if (s_save_state[i] != SAVE_SLOT_USED) {
            if (free_notes != 0 && s_pak_free != 0) {
                free_notes--;
                s_save_state[i] = SAVE_SLOT_FREE;
                s_pak_free--;
            } else {
                s_save_state[i] = SAVE_SLOT_NO_ROOM;
            }
        }
    }
    return PAK_OK;
}

// Saves a game (data) into a slot of the Controller Pak. Looks at the pak again and scans it, deletes the slot's
// old file, puts the version and the checksum into data, and writes it as one page under the name "ROAD RASH 64"
// with the slot's letter as extension. The next RR_pakScan reads the pak anew.
// Returns 1 when saved, -1 if the slot has no room, or a PAK_ERROR_ (also in g_pak_error[0]).
s32 RR_saveWrite(s32 slot, PlayerInfo *data) {
    u8 game_name[0x20];         // this and ext in the pak's own characters
    u8 ext[8];
    s32 err;
    s32 i;

    if (s_save_state[slot] == SAVE_SLOT_NO_ROOM) {
        return -1;
    }
    RR_pakDetect();
    if (g_pak_error[0] != PAK_OK) {
        return g_pak_error[0];
    }
    err = RR_pakScan();
    if (err == PAK_OK && (err = RR_pakNumFiles(0, &s_pak_max_files, &s_pak_file_count)) == PAK_OK) {
        err = RR_pakFreeBytes(0, &s_pak_free);
        if (err == PAK_ERROR_FULL || s_pak_free == 0) {
            g_pak_pages_full = 1;
            err = PAK_OK;
        }
        if (err == PAK_OK) {
            err = RR_pakFileStates(0, s_pak_states, s_pak_errs, s_pak_max_files);
        }
        if (err != PAK_OK) {
            RR_pakSetError(err);
        } else {
            s_pak_scanned = 1;
            s_pak_our_files = 0;
            RR_pakNameFromAscii((u8 *)"ROAD RASH 64", game_name, 0xD);
            // ORIGINAL BUG: only the first of the four characters of the extension is set; the others are whatever
            // was on the stack and are written to the pak. No effect here, as only the first is ever looked at.
            ext[0] = slot + 0x1A;           // 'A' + slot, in the pak's own characters
            // The slot's old file goes first.
            for (i = 0; i < s_pak_max_files; i++) {
                if (s_pak_errs[i] == PAK_OK && s_pak_states[i].company_code == COMPANY_CODE &&
                    s_pak_states[i].game_code == GAME_CODE && s_pak_states[i].ext_name[0] == ext[0]) {
                    err = RR_pakFileDelete(0, s_pak_states[i].company_code, GAME_CODE,
                                           s_pak_states[i].game_name, s_pak_states[i].ext_name);
                    s_save_state[slot] = SAVE_SLOT_FREE;
                    if (err != PAK_OK) {
                        goto fail;
                    }
                }
            }
            _bzero(s_pak_buffer, SAVE_FILE_SIZE);
            data->version = SAVE_VERSION;
            data->checksum = 0;
            data->checksum = RR_saveChecksum(data);
            _bcopy(data, s_pak_buffer, sizeof(PlayerInfo));
            err = RR_pakFileWrite(0, game_name, ext, SAVE_FILE_SIZE, s_pak_buffer);
            s_pak_scanned = 0;
            s_pak_menu_cursor = 0;
            s_pak_menu_deleting = 0;
            s_pak_menu_top = 0;
            g_pak_error[0] = PAK_OK;
        }
        if (err == PAK_OK) {
            return 1;
        }
    }
fail:
    RR_pakSetError(err);
    return err;
}

// Loads the saved game of a slot into data, from memory: the pak itself is only read if RR_pakScan still has to.
// Returns 1, -1 if the slot has no room, or a PAK_ERROR_. It doesn't check that the slot is in use.
s32 RR_saveRead(s32 slot, PlayerInfo *data) {
    s32 err;
    s32 ret;

    if (s_save_state[slot] == SAVE_SLOT_NO_ROOM) {
        return -1;
    }
    ret = g_pak_error[0];
    if (ret != PAK_OK) {
        return ret;
    }
    err = RR_pakScan();
    if (err != PAK_OK) {
        RR_pakSetError(err);
        return err;
    }
    _bcopy(&s_save_slots[slot], data, sizeof(PlayerInfo));
    return 1;
}

// Repairs a corrupted pak (the player said yes in the menu). If that works the pak counts as present, without an
// error, and is read again by the next scan; if not, the pak is looked at again, which sets the error anew.
void RR_pakReinit(void) {
    s32 err = RR_pakRepairId(0);

    if (err != PAK_OK) {
        RR_pakSetError(err);
        RR_pakDetect();
        return;
    }
    g_has_controller_pak[0] = 1;
    g_pak_error[0] = PAK_OK;
    s_pak_scanned = 0;
    s_pak_menu_deleting = 0;
    s_pak_menu_top = 0;
    s_pak_menu_cursor = 0;
}
