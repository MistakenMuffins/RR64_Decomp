// C of the 28 libmus_player.c functions that do not match yet, each with the edits left against the ROM.
// Not built. The declarations are those of src/libmus_player.c.
//
// One cause is behind most of them: our cc1 (2.7.2-970404) seems to be a later 2.7.2 than the library's
// (docs/compiler.md, "libmus"). With a plain gcc 2.7.2: set LIBMUS_CC in the Makefile to it, move the C back in
// ROM order (and drop the three `const f64` lines, D_80007D80, D_80007D88 and D_80007E18, of the functions that
// own them), and build.
//
// What stands between the C and the ROM:
// - 8 more bytes of stack, nothing or little else: __MusIntHandleSetFlag 2, __MusIntRemapPtrs 2, MusHandleWaveCount 3,
//   MusAsk 4, func_80080768 4, MusHandleSetPan 4, func_800807C0 4, func_80080890 4, MusHandleSetReverb 5,
//   MusHandleSetTempo 5, func_80080568 5, func_800806B4 5, MusHandleGetPtrBank 7, MusHandleWaveAddress 7, Ftempo 10,
//   MusFxBankInitialize 17, Fstartfx 24.
// - A second li made a move, or a load after a store dropped: MusStartEffect 1, Fnext 9 (and the stack).
// - A value set before a branch instead of after it: __MusIntProcessVibrato 3.
// - A pointer copy joined: Fenvelope 4, __MusIntGetNewNote 29 (and the other causes).
// - Two registers swapped, cause open: func_80080450 8 (also bne for bnel), __MusIntFindChannelAndStart 7. Tried: the
//   order of the loop's clauses and of the declarations, the condition the other way round, a common exit, ?:
//   (135 and 324 forms).
// - The C is probably not the original's yet, besides the stack: func_8007FE9C 21, __MusIntRemapPtrBank 22,
//   __MusIntStartSong 33, MusStartSongFromMarker 39.
#include "libmus.h"

f32 __sinf(f32 angle);

// The files keep signed bytes in unsigned fields.
#define SIGNED_BYTE(c) ((c) & 0x80 ? (c) - 0x100 : (c))

// Takes over an envelope's speeds, volumes and the volume steps they give.
static inline void set_envelope(Channel *ch, Envelope *env) {
    s32 value;
    s32 volume;

    value = env->speed;
    if (value == 0) {
        value = 1;
    }
    ch->env_speed = value;
    ch->env_scale = 1024 / value;
    ch->env_init_vol = env->init_vol;
    value = env->attack_speed;
    ch->attack_speed = value;
    volume = env->max_vol;
    ch->env_max_vol = volume;
    ch->attack_step = 1.0 / (f32)value * (f32)(volume - ch->env_init_vol);
    value = env->decay_speed;
    ch->decay_speed = value;
    volume = env->sustain_vol;
    ch->env_sustain_vol = volume;
    ch->decay_step = 1.0 / (f32)value * (f32)(volume - ch->env_max_vol);
    value = env->release_speed;
    ch->release_speed = value;
    ch->release_step = 1.0 / (f32)value;
}

// Fenvelope: 4 edits, 82 instructions for the ROM's 83
u8 *Fenvelope(Channel *ch, u8 *data) {
    s32 value;

    value = *data++;
    if (value & 0x80) {
        value &= 0x7F;
        value <<= 8;
        value |= *data++;
    }
    set_envelope(ch, &ch->song->envelopes[value]);
    return data;
}

// func_8007FE9C: 21 edits, 159 instructions for the ROM's 162
s32 func_8007FE9C(MusConfig *config) {
    s32 i;
    ALVoiceConfig vc;

    D_800DF7C0 = config->diskrom_handle;
    D_800DF740 = config->control_flag;
    max_channels = config->channels + 4;
    if (osTvType == 0) {
        mus_vsyncs_per_second = 50;
    } else {
        mus_vsyncs_per_second = 60;
    }
    mus_next_frame_time = 1000000 / mus_vsyncs_per_second;
    func_80084830(config->heap, config->heap_length);
    func_80084290(config->sched);
    mus_voices = __MusIntMemMalloc((max_channels - 4) * sizeof(ALVoice));
    mus_channels = __MusIntMemMalloc(max_channels * sizeof(Channel));
    mus_channels2 = &mus_channels[4];
    __MusIntFifoOpen(config->fifo_length);
    mus_init_bank = NULL;
    mus_default_bank = NULL;
    if (config->ptr != NULL && config->wbk != NULL) {
        MusPtrBankInitialize(config->ptr, config->wbk);
    }
    mus_init_fxbank = NULL;
    mus_default_fxbank = NULL;
    if (config->default_fxbank != NULL) {
        MusFxBankInitialize(config->default_fxbank);
    }
    marker_callback = NULL;
    mus_current_fxtype = 2;
    func_80084440(config, mus_vsyncs_per_second, 2);
    MusSetMasterVolume(3, 0x7FFF);
    mus_next_handle = 1;
    mus_random_seed = 0x12345678;
    plr_player.next = NULL;
    plr_player.handler = __MusIntMain;
    plr_player.client_data = &plr_player;
    func_80086C70(&plr_player);
    for (i = 0; i < max_channels; i++) {
        mus_channels[i].playing = 0;
        __MusIntInitialiseChannel(&mus_channels[i]);
        vc.unity_pitch = 0;
        vc.priority = config->thread_priority;
        vc.fx_bus = 0;
        if (i >= 4) {
            func_80086CC0(&mus_voices[i - 4], &vc);
        }
    }
    return func_800848AC();
}

// MusStartSongFromMarker: 39 edits, 150 instructions for the ROM's 148
s32 MusStartSongFromMarker(void *song, s32 marker) {
    s32 handle;
    s32 i;
    Channel *ch;
    u8 command;
    s32 value;

    handle = __MusIntStartSong(song);
    for (i = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle && ch->song == song && ch->data != NULL) {
            while (ch->data != NULL) {
                command = *ch->data;
                if (command >= 0x80) {
                    if (command == 0xAB && ch->data[1] == marker) {
                        break;
                    }
                    ch->data = jumptable[command & 0x7F](ch, ch->data + 1);
                } else {
                    ch->data++;
                    if (ch->velocity_on) {
                        command = NEXT_BYTE(ch->data);
                        ch->velocity = command;
                        if (command >= 0x80) {
                            ch->velocity = command & 0x7F;
                            ch->velocity_on = 0;
                            ch->default_velocity = ch->velocity;
                        }
                    } else {
                        ch->velocity = ch->default_velocity;
                    }
                    if (ch->fixed_length != 0 && ch->ignore == 0) {
                        ch->length = ch->fixed_length;
                    } else {
                        ch->ignore = 0;
                        command = NEXT_BYTE(ch->data);
                        if (command < 0x80) {
                            ch->length = command;
                        } else {
                            ch->length = ((command & 0x7F) << 8) + NEXT_BYTE(ch->data);
                        }
                    }
                    ch->frame += ch->length << 8;
                }
            }
            ch->note_end_frame = ch->frame;
            if (ch->data != NULL) {
                u8 *data = ch->data + 2;
                value = *data++;
                if (value >= 0x80) {
                    value &= 0x7F;
                    value <<= 8;
                    value |= *data++;
                }
                ch->count = 0;
                ch->length = value;
                ch->data = data;
                ch->frame -= value << 8;
            }
            ch->note_start_frame = ch->frame;
            if (ch->volume_data != NULL) {
                __MusIntProcessContinuousVolume(ch);
            }
            if (ch->pitchbend_data != NULL) {
                __MusIntProcessContinuousPitchBend(ch);
            }
        }
    }
    MusHandleUnPause(handle);
    return handle;
}

// MusStartEffect: 1 edits, 32 instructions for the ROM's 32
s32 MusStartEffect(s32 number) {
    FxHeader *fx;
    s32 handle;

    if (mus_init_fxbank == NULL) {
        if (mus_default_fxbank == NULL) {
            mus_init_bank = NULL;
            return 0;
        }
        fx = mus_default_fxbank;
    } else {
        fx = mus_init_fxbank;
        mus_init_fxbank = NULL;
    }
    if (mus_init_bank == NULL) {
        mus_init_bank = fx->ptr_bank;
    }
    handle = __MusIntFindChannelAndStart(fx, number, 0x80, 0x80, -1);
    mus_init_bank = NULL;
    return handle;
}

// func_80080450: 8 edits, 70 instructions for the ROM's 70
s32 func_80080450(s32 number, s32 volume, s32 pan, s32 restart, s32 priority) {
    s32 i;
    Channel *ch;
    FxHeader *fx;
    s32 handle;

    if (mus_init_fxbank != NULL) {
        fx = mus_init_fxbank;
        mus_init_fxbank = NULL;
    } else {
        fx = mus_default_fxbank;
        if (fx == NULL) {
            mus_init_bank = NULL;
            return 0;
        }
    }
    if (mus_init_bank == NULL) {
        mus_init_bank = fx->ptr_bank;
    }
    if (restart) {
        for (i = 4, ch = mus_channels2; i < max_channels; i++, ch++) {
            if (ch->fx_number == number && ch->fx == fx) {
                if (priority == -1) {
                    priority = fx->effects[number].priority;
                }
                handle = __MusIntStartEffect(ch, fx, number, volume, pan, priority);
                mus_init_bank = NULL;
                return handle;
            }
        }
    }
    handle = __MusIntFindChannelAndStart(fx, number, volume, pan, priority);
    mus_init_bank = NULL;
    return handle;
}

// func_80080568: 5 edits, 49 instructions for the ROM's 51
s32 func_80080568(s32 flags, s32 speed) {
    s32 i;
    Channel *ch;
    s32 length;

    length = speed;
    if (length == 0) {
        length = 1;
    }
    for (i = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->fx != NULL) {
            if (!(flags & 1)) {
                continue;
            }
        } else if (!(flags & 2)) {
            continue;
        }
        if (ch->data != NULL && ch->stopping == -1) {
            if (ch->flags & CH_PAUSED) {
                ch->stopping_speed = 1;
                ch->stopping = 0;
                ch->flags &= ~CH_PAUSED;
            } else {
                ch->stopping_speed = length;
                ch->stopping = speed;
            }
        }
    }
}

// MusAsk: 4 edits, 30 instructions for the ROM's 32
s32 MusAsk(s32 flags) {
    s32 i, count;
    Channel *ch;

    for (i = 0, count = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->data != NULL && ((ch->fx != NULL && (flags & 1)) || (ch->fx == NULL && (flags & 2)))) {
            count++;
        }
    }
    return count;
}

// func_800806B4: 5 edits, 43 instructions for the ROM's 45
s32 func_800806B4(s32 handle, s32 speed) {
    s32 i, count, length;
    Channel *ch;

    if (handle == 0) {
        return 0;
    }
    length = speed;
    if (length == 0) {
        length = 1;
    }
    for (i = 0, count = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle && ch->stopping == -1) {
            if (ch->flags & CH_PAUSED) {
                ch->stopping_speed = 1;
                ch->stopping = 0;
                ch->flags &= ~CH_PAUSED;
            } else {
                ch->stopping_speed = length;
                ch->stopping = speed;
            }
            count++;
        }
    }
    return count;
}

// func_80080768: 4 edits, 21 instructions for the ROM's 22
s32 func_80080768(s32 handle) {
    Channel *ch;
    s32 count, i;

    if (handle == 0) {
        return 0;
    }
    for (i = 0, count = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle) {
            count++;
        }
    }
    return count;
}

// func_800807C0: 4 edits, 23 instructions for the ROM's 24
s32 func_800807C0(s32 handle, s32 vol) {
    s32 i, count;
    Channel *ch;

    if (handle == 0) {
        return 0;
    }
    for (i = 0, count = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle) {
            ch->volume_scale = vol;
            count++;
        }
    }
    return count;
}

// MusHandleSetPan: 4 edits, 27 instructions for the ROM's 28
s32 MusHandleSetPan(s32 handle, s32 pan) {
    s32 i, count;
    Channel *ch;

    if (handle == 0) {
        return 0;
    }
    for (i = 0, count = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle) {
            ch->pan_scale = pan;
            ch->old_pan = 0xFF;
            count++;
        }
    }
    return count;
}

// func_80080890: 4 edits, 27 instructions for the ROM's 28
s32 func_80080890(s32 handle, f32 freq) {
    s32 i, count;
    Channel *ch;

    if (handle == 0) {
        return 0;
    }
    for (i = 0, count = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle) {
            ch->freq_offset = freq + ch->distort;
            count++;
        }
    }
    return count;
}

// MusHandleSetTempo: 5 edits, 33 instructions for the ROM's 35
s32 MusHandleSetTempo(s32 handle, s32 tempo) {
    s32 i, count;
    Channel *ch;

    if (handle == 0) {
        return 0;
    }
    if (tempo < 1) {
        tempo = 1;
    } else if (tempo > 0x100) {
        tempo = 0x100;
    }
    for (i = 0, count = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle) {
            ch->tempo_scale = tempo;
            ch->tempo = (ch->base_tempo * tempo) >> 7;
            count++;
        }
    }
    return count;
}

// MusHandleSetReverb: 5 edits, 32 instructions for the ROM's 34
s32 MusHandleSetReverb(s32 handle, s32 reverb) {
    s32 i, count;
    Channel *ch;

    if (handle == 0) {
        return 0;
    }
    if (reverb < 0) {
        reverb = 0;
    } else if (reverb > 0x7F) {
        reverb = 0x7F;
    }
    for (i = 0, count = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle) {
            ch->reverb_base = reverb;
            ch->old_reverb = 0xFF;
            count++;
        }
    }
    return count;
}

// MusHandleGetPtrBank: 7 edits, 22 instructions for the ROM's 23
PtrBank *MusHandleGetPtrBank(s32 handle) {
    s32 i;
    Channel *ch;

    if (handle == 0) {
        return NULL;
    }
    for (i = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle) {
            return ch->ptr_bank;
        }
    }
    return NULL;
}

// MusFxBankInitialize: 17 edits, 31 instructions for the ROM's 33
void MusFxBankInitialize(void *bank) {
    FxHeader *fx = bank;
    s32 i;

    if (fx->flags & 1) {
        return;
    }
    if (mus_default_fxbank == NULL) {
        mus_default_fxbank = fx;
    }
    fx->flags = 1;
    fx->ptr_bank = NULL;
    fx->wave_table = (u16 *)((u32)bank + (u32)fx->wave_table);
    for (i = 0; i < fx->count; i++) {
        fx->effects[i].data = (u8 *)((u32)bank + (u32)fx->effects[i].data);
    }
}

// MusHandleWaveCount: 3 edits, 25 instructions for the ROM's 25
s32 MusHandleWaveCount(s32 handle) {
    s32 i;
    Channel *ch;

    if (handle != 0) {
        for (i = 0, ch = mus_channels; i < max_channels; i++, ch++) {
            if (ch->handle == handle) {
                if (ch->song == NULL) {
                    return ch->fx->num_waves;
                }
                return ch->song->num_waves;
            }
        }
    }
    return 0;
}

// MusHandleWaveAddress: 7 edits, 29 instructions for the ROM's 30
u16 *MusHandleWaveAddress(s32 handle) {
    s32 i;
    Channel *ch;

    if (handle == 0) {
        return NULL;
    }
    for (i = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle) {
            if (ch->song != NULL) {
                return ch->song->wave_table;
            }
            return ch->fx->wave_table;
        }
    }
    return NULL;
}

// __MusIntGetNewNote: 29 edits, 337 instructions for the ROM's 338
void __MusIntGetNewNote(Channel *ch, s32 x) {
    u8 *data;
    u8 command;
    s32 note;
    s32 wave;
    PtrBank *bank;
    u8 transpose;
    u8 reverb;

    data = ch->data;
    while (data != NULL) {
        command = *data;
        if (command < 0x80) {
            break;
        }
        data = jumptable[command & 0x7F](ch, data + 1);
    }
    ch->data = data;
    if (data != NULL) {
        ch->port_base = ch->last_note;
        note = NEXT_BYTE(ch->data);
        if (ch->velocity_on) {
            command = NEXT_BYTE(ch->data);
            ch->velocity = command;
            if (command >= 0x80) {
                ch->velocity = command & 0x7F;
                ch->velocity_on = 0;
                ch->default_velocity = ch->velocity;
            }
        } else {
            ch->velocity = ch->default_velocity;
        }
        if (ch->fixed_length != 0) {
            if (ch->ignore == 0) {
                ch->length = ch->fixed_length;
            } else {
                ch->ignore = 0;
                command = NEXT_BYTE(ch->data);
                if (command < 0x80) {
                    ch->length = command;
                } else {
                    ch->length = ((command & 0x7F) << 8) + NEXT_BYTE(ch->data);
                }
            }
        } else {
            command = NEXT_BYTE(ch->data);
            if (command < 0x80) {
                ch->length = command;
            } else {
                ch->length = ((command & 0x7F) << 8) + NEXT_BYTE(ch->data);
            }
        }
        ch->note_start_frame = ch->note_end_frame;
        ch->note_end_frame += ch->length << 8;
        ch->count = 0;
        ch->wobble_current = 0;
        ch->wobble_count = ch->wobble_off_speed;
        if (ch->song != NULL && ch->drums == NULL && ch->song->wave_table[ch->wave_number] == 0xFFFF) {
            note = 0x60;
        }
        if (note != 0x60) {
            bank = ch->ptr_bank;
            if (ch->drums != NULL) {
                ch->wave_number = ch->drums[note].wave;
                ch->pan = ch->drums[note].pan >> 1;
                set_envelope(ch, &ch->song->envelopes[ch->drums[note].envelope]);
                note = ch->drums[note].note;
            }
            if (!ch->env_trigger_off) {
                __MusIntInitEnvelope(ch);
            }
            if (ch->sweep_speed) {
                __MusIntInitSweep(ch);
            }
            wave = ch->wave_number;
            if (ch->song != NULL) {
                wave = ch->song->wave_table[wave];
            } else {
                wave = ch->fx->wave_table[wave];
            }
            if (!ch->trigger_off) {
                ch->wave = bank->wave_list[wave];
                if (ch->playing && ch->old_volume != 0) {
                    ch->old_volume = 0;
                    func_80087070(&mus_voices[x], 0, mus_next_frame_time);
                } else {
                    __MusIntSetVoice(ch, x);
                }
            }
            ch->base_note = (f32)note + bank->detune[wave].semitones;
            transpose = ch->transpose * (1 - ch->ignore_transpose);
            ch->base_note += (f32)SIGNED_BYTE(transpose);
            reverb = ch->reverb;
            if (reverb != ch->old_reverb) {
                ch->old_reverb = reverb;
                func_80086EB0(&mus_voices[x], ch->reverb_base + (((0x80 - ch->reverb_base) * reverb) >> 7));
            }
        } else if (ch->env_phase < 4) {
            ch->env_phase = 4;
            ch->env_count = 1;
            ch->release_frame = ch->frame;
            ch->release_start_vol = ch->env_current;
        }
    } else if (ch->playing) {
        ch->playing = 0;
        func_80087070(&mus_voices[x], 0, mus_next_frame_time);
        func_800871B0(&mus_voices[x]);
    }
}

// __MusIntProcessVibrato: 3 edits, 23 instructions for the ROM's 25
f32 __MusIntProcessVibrato(Channel *ch) {
    s32 ticks;

    ticks = ch->count - ch->vibrato_delay;
    if (ticks > 0) {
        ch->vibrato = __sinf(ticks * ch->vibrato_step) * ch->vibrato_depth;
        return ch->vibrato;
    }
    return 0.0f;
}

// __MusIntRemapPtrBank: 22 edits, 99 instructions for the ROM's 102
void __MusIntRemapPtrBank(PtrBank *bank, u8 *wbk) {
    s32 i;
    f32 value;
    u8 c;
    Detune *detune;
    ALWaveTable *wave;

    if (bank->flags & 0x80000000) {
        return;
    }
    bank->flags |= 0x80000000;
    __MusIntRemapPtrs(&bank->basenote, bank, 3);
    __MusIntRemapPtrs(bank->wave_list, bank, bank->count);
    for (i = 0; i < bank->count; i++) {
        detune = &bank->detune[i];
        c = detune->raw;
        value = SIGNED_BYTE(c);
        detune->semitones = value / 100.0;
        c = bank->basenote[i] - 48;
        value = SIGNED_BYTE(c);
        detune->semitones += value;
        if (bank->wave_list[i]->flags == 0) {
            if (((u32)bank->wave_list[i]->base & 0xFF000000) != 0xFF000000) {
                bank->wave_list[i]->base += (u32)wbk;
            }
            bank->wave_list[i]->flags = 1;
            if (bank->wave_list[i]->loop != NULL) {
                bank->wave_list[i]->loop = (void *)((u32)bank->wave_list[i]->loop + (u32)bank);
            }
            if (bank->wave_list[i]->type == 0) {
                bank->wave_list[i]->book = (void *)((u32)bank->wave_list[i]->book + (u32)bank);
            }
        }
    }
    osWritebackDCacheAll();
}

// __MusIntRemapPtrs: 2 edits, 12 instructions for the ROM's 14
inline void __MusIntRemapPtrs(void *ptrs, void *base, s32 count) {
    s32 i;
    u32 *list = ptrs;

    for (i = 0; i < count; i++) {
        if (list[i] != 0) {
            list[i] += (u32)base;
        }
    }
}

// __MusIntFindChannelAndStart: 7 edits, 106 instructions for the ROM's 106
s32 __MusIntFindChannelAndStart(FxHeader *fx, s32 number, s32 volume, s32 pan, s32 priority) {
    s32 i;
    Channel *ch;
    Channel *best;
    s32 lowest;

    if (priority == -1) {
        priority = fx->effects[number].priority;
    }
    lowest = priority + 1;
    for (i = 4, ch = mus_channels2; i < max_channels; i++, ch++) {
        if (ch->data == NULL) {
            return __MusIntStartEffect(ch, fx, number, volume, pan, priority);
        }
        if (ch->fx != NULL && ch->priority < lowest) {
            lowest = ch->priority;
            best = ch;
        }
    }
    if (lowest < priority) {
        return __MusIntStartEffect(best, fx, number, volume, pan, priority);
    }
    return 0;
}

// __MusIntStartSong: 33 edits, 150 instructions for the ROM's 155
s32 __MusIntStartSong(void *addr) {
    SongHeader *song = addr;
    s32 i;
    s32 handle;
    s32 channels;
    Channel *ch;

    channels = song->num_channels;
    if (song->remapped == 0) {
        song->remapped = 1;
        __MusIntRemapPtrs(&song->data, addr, 7);
        __MusIntRemapPtrs(song->data, addr, channels);
        __MusIntRemapPtrs(song->volume, addr, channels);
        __MusIntRemapPtrs(song->pitchbend, addr, channels);
    }
    handle = mus_next_handle;
    mus_next_handle = handle + 1;
    ch = &mus_channels[__MusIntFindChannel(song, -1)];
    __MusIntInitialiseChannel(ch);
    ch->velocity_on = 1;
    ch->song = song;
    ch->flags |= CH_PAUSED | CH_MASTER;
    ch->data = ch->data_base = song->master_track;
    ch->handle = handle;
    for (i = 0; i < channels; i++) {
        if (song->data[i] != NULL) {
            ch = &mus_channels[__MusIntFindChannel(song, i)];
            __MusIntInitialiseChannel(ch);
            ch->velocity_on = 1;
            ch->song = song;
            ch->flags |= CH_PAUSED;
            ch->volume_data = ch->volume_base = song->volume[i];
            ch->pitchbend_data = ch->pitchbend_base = song->pitchbend[i];
            ch->data = ch->data_base = song->data[i];
            ch->handle = handle;
        }
    }
    mus_init_bank = NULL;
    return handle;
}

// __MusIntHandleSetFlag: 2 edits, 19 instructions for the ROM's 21
void __MusIntHandleSetFlag(s32 handle, u32 clear, u32 set) {
    s32 i;
    Channel *ch;

    for (i = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle) {
            ch->flags = (ch->flags & clear) | set;
        }
    }
}

// Ftempo: 10 edits, 55 instructions for the ROM's 57
u8 *Ftempo(Channel *ch, u8 *data) {
    s32 i;
    s32 tempo;
    s32 scaled;
    Channel *other;

    tempo = *data++ * 0x6000 / 120 / mus_vsyncs_per_second;
    scaled = (tempo * ch->tempo_scale) >> 7;
    if (ch->fx != NULL) {
        ch->tempo = tempo;
    } else {
        for (i = 0, other = mus_channels; i < max_channels; i++, other++) {
            if (other->song == ch->song) {
                other->base_tempo = tempo;
                other->tempo = scaled;
            }
        }
    }
    return data;
}

// Fnext: 9 edits, 37 instructions for the ROM's 39
u8 *Fnext(Channel *ch, u8 *data) {
    s32 i;

    i = ch->loop_depth - 1;
    if (ch->loop_count[i] != 0xFF) {
        ch->loop_count[i]--;
        if (ch->loop_count[i] == 0) {
            ch->loop_depth = i;
            i = -1;
        }
    }
    if (i >= 0) {
        data = ch->loop_data[i];
        ch->volume_data = ch->loop_volume_data[i];
        ch->pitchbend_data = ch->loop_pitchbend_data[i];
        ch->volume = ch->loop_volume[i];
        ch->last_bend = ch->loop_bend[i];
        ch->volume_repeat = ch->loop_volume_repeat[i];
        ch->pitchbend_repeat = ch->loop_pitchbend_repeat[i];
        ch->pitchbend_offset = ch->last_bend * ch->bend_range;
    }
    return data;
}

// Fstartfx: 24 edits, 52 instructions for the ROM's 52
u8 *Fstartfx(Channel *ch, u8 *data) {
    s32 number;
    s32 handle;
    s32 i;
    Channel *other;

    number = *data++;
    if (number >= 0x80) {
        number = ((number & 0x7F) << 8) + *data++;
    }
    ch->priority++;
    handle = __MusIntFindChannelAndStart(ch->fx, number, ch->volume_scale, ch->pan_scale, ch->priority);
    ch->priority--;
    if (handle != 0) {
        for (i = 0, other = mus_channels; i < max_channels; i++, other++) {
            if (other->handle == handle) {
                other->handle = ch->handle;
                other->ptr_bank = ch->ptr_bank;
            }
        }
    }
    return data;
}
