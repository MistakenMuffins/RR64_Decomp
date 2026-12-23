// Attempts for save.c's unmatched functions (0x8001F960 - 0x80020FE0). Types and prototypes:
// see src/save.c (D_800B0AA0 volatile, D_800C07C0 u16 were needed to get close).
// func_8001F9F4 (0xD48): the Controller Pak menu (strings "Repair Failed", "Unused Pages",
//   "A-Button Deletes"...). Not tried.
// RR_pakScan (0x40C): logic right (see below), ours is 239 instructions against 259. The ROM keeps
//   &errs[i], &states[i], &states[i].company_code and &states[i].game_name as loop pointers
//   (two of them spilled), recomputes game_code/ext_name from i << 5, rematerialises every
//   global address and leaves the jal delay slots after func_8000B8BC/RR_pakScan empty; ours
//   keeps only the errs pointer and uses branch-likelies. A PfsState *ps local didn't help.
// RR_saveWrite (0x2E4): same shape and the same kind of differences as RR_pakScan.
// RR_saveRead (0xA8): one branch off: the ROM does `beqz state, end` with -1 in the delay slot
//   and keeps the result in $v0; egcs inverts it into bne + j (tried 7 shapes: early returns,
//   one ret variable, else-if chain). The small-function "result straight into $v0" limitation.

s32 RR_pakScan(void) {
    u8 letter;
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
                    s32 *st;

                    g_pak_our_files++;
                    func_8000C050(g_pak_states[i].ext_name, &letter, 1);
                    slot = letter - 'A';
                    st = &g_save_state[slot];
                    *st = 2;
                    err = func_8000C2AC(0, g_pak_states[i].game_name, g_pak_states[i].ext_name, 0x100,
                                        g_pak_buffer);
                    if (err != 0) {
                        RR_pakSetError(err);
                    } else {
                        SaveSlot *s = &g_save_slots[slot];
                        s32 sum = s->checksum;
                        s32 calc;

                        s->checksum = 0;
                        calc = RR_saveChecksum(s);
                        _bcopy(g_pak_buffer, s, 0xF8);
                        if (s->version != 4 || sum != calc) {
                            err = func_8000C518(0, g_pak_states[i].company_code, g_pak_states[i].game_code,
                                                g_pak_states[i].game_name, g_pak_states[i].ext_name);
                            *st = 1;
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
    u8 ext;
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
            ext = slot + 0x1A;
            for (i = 0; i < g_pak_max_files; i++) {
                if (g_pak_errs[i] == 0 && g_pak_states[i].company_code == 0x3738 &&
                    g_pak_states[i].game_code == 0x4E524F45 && g_pak_states[i].ext_name[0] == ext) {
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
            err = func_8000C3AC(0, game_name, &ext, 0x100, g_pak_buffer);
            D_800C0440 = 0;
            D_800C07C0 = 0;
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
    s32 ret = -1;
    s32 err;

    if (g_save_state[slot] != 0) {
        ret = g_pak_error;
        if (ret == 0) {
            err = RR_pakScan();
            if (err == 0) {
                _bcopy(&g_save_slots[slot], data, 0xF8);
                ret = 1;
            } else {
                RR_pakSetError(err);
                ret = err;
            }
        }
    }
    return ret;
}
