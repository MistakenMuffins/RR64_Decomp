// libmus: the song and effect player of Nintendo's N64 Sound Tools (0x8007FD50 - 0x800835F0). Every frame
// __MusIntMain reads each channel's commands up to the present (the F... functions, by jumptable), moves
// its envelope, bends and sweeps on, and tells the synthesizer what changed. The game's side is in
// sound_event.c and audio.c.
//
// Built with its own compiler, not the game's (docs/compiler.md, "libmus").
#include "include_asm.h"
#include "libmus.h"

u8 *Fenvelope(Channel *ch, u8 *data);

void __MusIntFifoOpen(s32 commands);
void __MusIntFifoProcessCommand(FifoCommand *command);
s32 __MusIntFifoAddCommand(FifoCommand *command);
s32 __MusIntMain(void *node);
void __MusIntGetNewNote(Channel *ch, s32 x);
void __MusIntSetVoice(Channel *ch, s32 x);
void __MusIntSetVolumeAndPan(Channel *ch, s32 x);
void __MusIntSetPitch(Channel *ch, s32 x, f32 offset);
void __MusIntInitEnvelope(Channel *ch);
void __MusIntProcessEnvelope(Channel *ch);
void __MusIntInitSweep(Channel *ch);
void __MusIntProcessSweep(Channel *ch);
f32 __MusIntProcessWobble(Channel *ch);
f32 __MusIntProcessVibrato(Channel *ch);
void __MusIntProcessContinuousVolume(Channel *ch);
void __MusIntProcessContinuousPitchBend(Channel *ch);
f32 __MusIntPowerOf2(f32 x);
void __MusIntRemapPtrBank(void *bank, u8 *wbk);
s32 __MusIntRandom(s32 range);
void __MusIntInitialiseChannel(Channel *ch);
s32 __MusIntFindChannel(SongHeader *song, s32 channel);
void __MusIntRemapPtrs(void *ptrs, void *base, s32 count);
s32 __MusIntStartEffect(Channel *ch, FxHeader *fx, s32 number, s32 volume, s32 pan, s32 priority);
s32 __MusIntFindChannelAndStart(FxHeader *fx, s32 number, s32 volume, s32 pan, s32 priority);
s32 __MusIntStartSong(void *addr);
void __MusIntHandleSetFlag(s32 handle, u32 clear, u32 set);

extern MusCommand jumptable[];

extern ALPlayer plr_player;
extern s32 max_channels;
extern ALVoice *mus_voices;
extern Channel *mus_channels;
extern Channel *mus_channels2;
extern s32 mus_vsyncs_per_second;
extern s32 mus_next_frame_time;
extern u16 mus_master_volume_effects;
extern u16 mus_master_volume_songs;
extern s32 mus_next_handle;
extern s32 mus_random_seed;
extern PtrBank *mus_init_bank;
extern PtrBank *mus_default_bank;
extern s32 mus_songfxchange_flag;
extern s32 mus_current_fxtype;
extern FxHeader *mus_default_fxbank;
extern FxHeader *mus_init_fxbank;
extern void (*marker_callback)(s32 handle, s32 marker);
extern s32 fifo_start;
extern s32 fifo_current;
extern s32 fifo_limit;
extern FifoCommand *fifo_addr;
extern u32 D_800DF740;
extern void *D_800DF7C0;

// The files keep signed bytes in unsigned fields.
#define SIGNED_BYTE(c) ((c) & 0x80 ? (c) - 0x100 : (c))

// Takes over the envelope at data (its 7 bytes in order) and works out the volume steps they give.
static inline void set_envelope(Channel *ch, u8 *data) {
    s32 value;
    s32 volume;

    value = *data++;
    if (value == 0) {
        value = 1;
    }
    ch->env_speed = value;
    ch->env_scale = 1024 / value;
    ch->env_init_vol = *data++;
    value = *data++;
    ch->attack_speed = value;
    volume = *data++;
    ch->env_max_vol = volume;
    ch->attack_step = 1.0 / (f32)value * (f32)(volume - ch->env_init_vol);
    value = *data++;
    ch->decay_speed = value;
    volume = *data++;
    ch->env_sustain_vol = volume;
    ch->decay_step = 1.0 / (f32)value * (f32)(volume - ch->env_max_vol);
    value = *data++;
    ch->release_speed = value;
    ch->release_step = 1.0 / (f32)value;
}

u8 *Fenvelope(Channel *ch, u8 *data) {
    s32 value;

    value = *data++;
    if (value & 0x80) {
        value &= 0x7F;
        value <<= 8;
        value |= *data++;
    }
    set_envelope(ch, ch->song->envelopes[value]);
    return data;
}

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

void MusSetMasterVolume(s32 flags, s32 volume) {
    if (flags & 1) {
        mus_master_volume_effects = volume;
    }
    if (flags & 2) {
        mus_master_volume_songs = volume;
    }
}

s32 MusStartSong(void *song) {
    s32 handle;

    handle = __MusIntStartSong(song);
    MusHandleUnPause(handle);
    return handle;
}

s32 MusStartSongFromMarker(void *song, s32 marker) {
    s32 handle;
    s32 i;
    Channel *ch;
    u8 command;
    s32 value;

    handle = __MusIntStartSong(song);
    for (i = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle && ch->song == song && ch->data != NULL) {
            // goto, not a loop: the ROM shows gcc did not treat it as one (no jumptable address in a register).
        next_command:
            command = *ch->data;
            if (command >= 0x80) {
                if (command == 0xAB && ch->data[1] == marker) {
                    goto found;
                }
                ch->data = jumptable[command & 0x7F](ch, ch->data + 1);
            } else {
                ch->data++;
                if (ch->velocity_on) {
                    ch->velocity = *ch->data++;
                    if (ch->velocity >= 0x80) {
                        ch->velocity &= 0x7F;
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
                    command = *ch->data++;
                    if (command < 0x80) {
                        ch->length = command;
                    } else {
                        ch->length = ((command & 0x7F) << 8) + *ch->data++;
                    }
                }
                ch->frame += ch->length << 8;
            }
            if (ch->data != NULL) {
                goto next_command;
            }
        found:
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

s32 func_80080568(s32 flags, s32 speed) {
    s32 i;
    Channel *ch;
    s32 length;

    length = speed;
    if (length == 0) {
        length = 1;
    }
    for (i = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if ((ch->fx != NULL && (flags & 1)) || (ch->fx == NULL && (flags & 2))) {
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
}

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

void MusPtrBankInitialize(void *bank, void *wbk) {
    __MusIntRemapPtrBank(bank, wbk);
    if (mus_default_bank == NULL) {
        mus_default_bank = bank;
    }
}

PtrBank *MusPtrBankSetSingle(PtrBank *bank) {
    if (bank != NULL && (bank->flags & 0x80000000)) {
        mus_init_bank = bank;
    }
    return mus_init_bank;
}

void MusPtrBankSetCurrent(PtrBank *bank) {
    if (bank != NULL && (bank->flags & 0x80000000)) {
        mus_default_bank = bank;
    }
}

PtrBank *MusPtrBankGetCurrent(void) {
    return mus_default_bank;
}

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

// The three requests below go to the player's thread through the fifo.
s32 MusHandlePause(s32 handle) {
    FifoCommand command;

    command.command = 0;
    command.data = handle;
    return __MusIntFifoAddCommand(&command);
}

s32 MusHandleUnPause(s32 handle) {
    FifoCommand command;

    command.command = 1;
    command.data = handle;
    return __MusIntFifoAddCommand(&command);
}

inline s32 MusSetFxType(s32 type) {
    FifoCommand command;

    command.command = 2;
    command.data = type;
    mus_current_fxtype = type;
    return __MusIntFifoAddCommand(&command);
}

// Whether songs may change the reverb type (Fchangefx); off: back to the type last set.
s32 MusSetSongFxChange(s32 on) {
    s32 result;

    result = 1;
    if (on == 0) {
        result = MusSetFxType(mus_current_fxtype);
    }
    if (result != 0) {
        mus_songfxchange_flag = on;
    }
    return result;
}

void MusFxBankInitialize(void *bank) {
    s32 i;
    FxHeader *fx;
    u8 *base;

    fx = bank;
    base = bank;
    if (fx->flags & 1) {
        return;
    }
    if (mus_default_fxbank == NULL) {
        mus_default_fxbank = fx;
    }
    fx->flags = 1;
    fx->ptr_bank = NULL;
    fx->wave_table = (u16 *)((u32)base + (u32)fx->wave_table);
    for (i = 0; i < fx->count; i++) {
        fx->effects[i].data = (u8 *)((u32)base + (u32)fx->effects[i].data);
    }
}

s32 MusFxBankNumberOfEffects(FxHeader *bank) {
    return bank->num_effects;
}

void MusFxBankSetCurrent(FxHeader *bank) {
    mus_default_fxbank = bank;
}

void MusFxBankSetSingle(FxHeader *bank) {
    mus_init_fxbank = bank;
}

FxHeader *MusFxBankGetCurrent(void) {
    return mus_default_fxbank;
}

void MusFxBankSetPtrBank(FxHeader *bank, PtrBank *ptr_bank) {
    bank->ptr_bank = ptr_bank;
}

PtrBank *MusFxBankGetPtrBank(FxHeader *bank) {
    return bank->ptr_bank;
}

void func_80080C9C(MusSched *sched) {
    D_800A81AC = sched;
}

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

void MusSetMarkerCallback(void (*callback)(s32 handle, s32 marker)) {
    marker_callback = callback;
}

void __MusIntFifoOpen(s32 commands) {
    if (commands < 0x40) {
        commands = 0x40;
    } else if (commands > 0x400) {
        commands = 0x400;
    }
    fifo_addr = __MusIntMemMalloc(commands * sizeof(FifoCommand));
    fifo_limit = commands;
    fifo_current = 0;
    fifo_start = 0;
}

void __MusIntFifoProcessCommand(FifoCommand *command) {
    switch (command->command) {
        case 0:
            __MusIntHandleSetFlag(command->data, ~CH_PAUSED, CH_PAUSED);
            break;
        case 1:
            __MusIntHandleSetFlag(command->data, ~CH_PAUSED, 0);
            break;
        case 2:
            func_80083DE0(command->data);
            break;
    }
}

s32 __MusIntFifoAddCommand(FifoCommand *command) {
    s32 next;

    next = (fifo_current + 1) % fifo_limit;
    if (next == fifo_start) {
        return 0;
    }
    func_800848FC(&fifo_addr[fifo_current], command, sizeof(FifoCommand));
    fifo_current = next;
    return 1;
}

// Called by the synthesizer once a frame: runs every channel, returns the time to the next call.
s32 __MusIntMain(void *node) {
    s32 i;
    Channel *ch;
    f32 offset;

    while (fifo_start != fifo_current) {
        __MusIntFifoProcessCommand(&fifo_addr[fifo_start]);
        fifo_start++;
        if (fifo_start == fifo_limit) {
            fifo_start = 0;
        }
    }
    for (i = -4, ch = mus_channels; i < max_channels - 4; i++, ch++) {
        if (ch->data == NULL || (ch->flags & CH_PAUSED)) {
            continue;
        }
        if (ch->wave != NULL) {
            __MusIntSetVoice(ch, i);
        }
        ch->frame += ch->tempo;
        if (ch->length != 0x7FFF) {
            while ((s32)(ch->note_end_frame - ch->frame) < 0) {
                if (ch->data == NULL) {
                    break;
                }
                __MusIntGetNewNote(ch, i);
            }
            if (ch->data == NULL) {
                continue;
            }
        }
        if (ch->volume_data != NULL && (s32)(ch->volume_frame - ch->frame) < 0) {
            __MusIntProcessContinuousVolume(ch);
        }
        if (ch->pitchbend_data != NULL && (s32)(ch->pitchbend_frame - ch->frame) < 0) {
            __MusIntProcessContinuousPitchBend(ch);
        }
        if (ch->stopping != -1) {
            ch->stopping--;
            if (ch->stopping == -1) {
                ch->volume_data = NULL;
                ch->pitchbend_data = NULL;
                ch->song = NULL;
                ch->fx = NULL;
                ch->handle = 0;
                ch->wave = NULL;
                ch->data = NULL;
                if (ch->playing) {
                    ch->playing = 0;
                    func_800871B0(&mus_voices[i]);
                }
            }
        }
        if (ch->playing) {
            if (ch->env_phase) {
                __MusIntProcessEnvelope(ch);
            }
            if (ch->sweep_speed && (s32)(ch->sweep_frame - ch->frame) < 0) {
                __MusIntProcessSweep(ch);
            }
            offset = ch->freq_offset;
            if (ch->vibrato_speed) {
                offset += __MusIntProcessVibrato(ch);
            }
            if (ch->wobble_on_speed) {
                offset += __MusIntProcessWobble(ch);
            }
            if (ch->wave == NULL) {
                __MusIntSetPitch(ch, i, offset);
                __MusIntSetVolumeAndPan(ch, i);
            }
        }
        ch->count = (ch->frame - ch->note_start_frame) >> 8;
    }
    return mus_next_frame_time;
}

void __MusIntGetNewNote(Channel *ch, s32 x) {
    u8 *data;
    u8 command;
    s32 note;
    s32 wave;
    PtrBank *bank;
    u8 reverb;

    data = ch->data;
    if (data != NULL) {
    next_command:
        command = *data;
        if (command >= 0x80) {
            data = jumptable[command & 0x7F](ch, data + 1);
            if (data != NULL) {
                goto next_command;
            }
        }
    }
    ch->data = data;
    if (data != NULL) {
        ch->port_base = ch->last_note;
        note = *ch->data++;
        if (ch->velocity_on) {
            ch->velocity = *ch->data++;
            if (ch->velocity >= 0x80) {
                ch->velocity &= 0x7F;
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
                command = *ch->data++;
                if (command < 0x80) {
                    ch->length = command;
                } else {
                    ch->length = ((command & 0x7F) << 8) + *ch->data++;
                }
            }
        } else {
            command = *ch->data++;
            if (command < 0x80) {
                ch->length = command;
            } else {
                ch->length = ((command & 0x7F) << 8) + *ch->data++;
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
                set_envelope(ch, ch->song->envelopes[ch->drums[note].envelope]);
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
command = ch->transpose * (1 - ch->ignore_transpose); ch->base_note += (f32)SIGNED_BYTE(command);            reverb = ch->reverb;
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

void __MusIntSetVoice(Channel *ch, s32 x) {
    if (ch->playing) {
        func_800871B0(&mus_voices[x]);
    }
    ch->playing = 1;
    func_80087120(&mus_voices[x], ch->wave);
    ch->wave = NULL;
}

// Only what changed goes to the synthesizer.
void __MusIntSetVolumeAndPan(Channel *ch, s32 x) {
    u32 value;

    value = (u32)(ch->volume * ch->env_current * ch->velocity * ch->volume_scale) >> 13;
    if (value > 0x7FFF) {
        value = 0x7FFF;
    }
    if (ch->fx == NULL) {
        value *= mus_master_volume_songs;
    } else {
        value *= mus_master_volume_effects;
    }
    value >>= 15;
    if (ch->stopping != -1) {
        value = value * ch->stopping / ch->stopping_speed;
    }
    if (value != ch->old_volume) {
        ch->old_volume = value;
        func_80087070(&mus_voices[x], value, mus_next_frame_time);
    }
    value = ((ch->pan * ch->pan_scale) >> 7) & 0x7F;
    if (value != ch->old_pan) {
        ch->old_pan = value;
        func_80086F50(&mus_voices[x], value);
    }
}

// Portamento, bend and the offsets of vibrato and wobble, as a playing rate (2.0 at most).
void __MusIntSetPitch(Channel *ch, s32 x, f32 offset) {
    f32 pitch;
    u8 port;
    u16 count;

    pitch = ch->base_note;
    port = ch->port;
    if (port != 0) {
        count = ch->count;
        if (count <= port) {
            pitch = ch->port_base + (pitch - ch->port_base) / port * count;
        }
        ch->last_note = pitch;
    }
    pitch += offset + ch->pitchbend_offset;
    if (pitch != ch->old_pitch) {
        ch->old_pitch = pitch;
        pitch = __MusIntPowerOf2(pitch * (1.0 / 12.0));
        if (pitch > 2.0) {
            pitch = 2.0f;
            ch->velocity = 0;
        }
        func_80086FE0(&mus_voices[x], pitch);
    }
}

void __MusIntInitEnvelope(Channel *ch) {
    s32 cutoff;

    if (ch->length != 0x7FFF) {
        cutoff = ch->cutoff;
        if (cutoff != 0) {
            cutoff <<= 8;
            ch->release_frame = ch->note_start_frame + cutoff;
        } else {
            ch->release_frame = ch->note_end_frame - (ch->endit << 8);
        }
    } else {
        ch->release_frame = ch->note_start_frame + 0x7FFFFFFF;
    }
    ch->env_phase = 1;
    ch->env_current = ch->env_init_vol;
    ch->env_count = ch->env_speed;
}

void __MusIntProcessEnvelope(Channel *ch) {
    u32 step;
    u8 phase;

    if ((s32)(ch->release_frame - ch->frame) < 0 && ch->env_phase < 4) {
        ch->env_phase = 4;
        ch->env_count = 1;
        ch->release_start_vol = ch->env_current;
    }
    ch->env_count--;
    if (ch->env_count != 0) {
        return;
    }
    ch->env_count = ch->env_speed;
    phase = ch->env_phase;
    switch (phase) {
        case 1:
            step = (((ch->frame - ch->note_start_frame) >> 8) * ch->env_scale) >> 10;
            if ((s32)step < ch->attack_speed) {
                ch->env_current = ch->env_init_vol + (s32)(ch->attack_step * (s32)step);
            } else {
                ch->env_current = ch->env_max_vol;
                ch->env_phase = phase + 1;
            }
            break;
        case 2:
            step = ((((ch->frame - ch->note_start_frame) >> 8) - ch->attack_speed) * ch->env_scale) >> 10;
            if ((s32)step < ch->decay_speed) {
                ch->env_current = ch->env_max_vol + (s32)(ch->decay_step * (s32)step);
            } else {
                ch->env_current = ch->env_sustain_vol;
                ch->env_phase = phase + 1;
            }
            break;
        case 3:
            break;
        case 4:
            step = (((ch->frame - ch->release_frame) >> 8) * ch->env_scale) >> 10;
            if ((s32)step < ch->release_speed) {
                ch->env_current = ch->release_start_vol - (s32)(ch->release_step * (s32)step * ch->release_start_vol);
            } else {
                ch->env_phase = phase + 1;
                ch->env_current = 0;
            }
            break;
    }
}

void __MusIntInitSweep(Channel *ch) {
    ch->sweep_frame = ch->note_start_frame;
    ch->sweep_count = 0;
    ch->sweep_dir = ch->pan & 0x40;
}

void __MusIntProcessSweep(Channel *ch) {
    u32 count;
    u8 pan;

    do {
        ch->sweep_frame += 256;
        count = ch->sweep_count + ch->sweep_speed;
        if (count < 0x40) {
            ch->sweep_count = count;
        } else {
            ch->sweep_count = count & 0x3F;
            count >>= 6;
            if (ch->sweep_dir == 0) {
                ch->pan += count;
                if (ch->pan > 0x7F) {
                    ch->pan = 0x7F;
                    ch->sweep_dir = 1;
                }
            } else {
                pan = ch->pan - count;
                ch->pan = pan;
                if (ch->pan > 0x7F || pan == 0) {
                    ch->pan = 0;
                    ch->sweep_dir = 0;
                }
            }
        }
    } while ((s32)(ch->sweep_frame - ch->frame) < 0);
}

f32 __MusIntProcessWobble(Channel *ch) {
    ch->wobble_count--;
    if (ch->wobble_count == 0) {
        if (ch->wobble_current == 0) {
            ch->wobble_current = ch->wobble_amount;
            ch->wobble_count = ch->wobble_on_speed;
        } else {
            ch->wobble_current = 0;
            ch->wobble_count = ch->wobble_off_speed;
        }
    }
    return ch->wobble_current;
}

f32 __MusIntProcessVibrato(Channel *ch) {
    s32 ticks;

    ticks = ch->count - ch->vibrato_delay;
    if (ticks > 0) {
        ch->vibrato = __sinf(ticks * ch->vibrato_step) * ch->vibrato_depth;
        return ch->vibrato;
    }
    return 0.0f;
}
// The volume stream: a volume below 0x80 lasts one tick; with 0x80 set, a length follows (one or two bytes).
void __MusIntProcessContinuousVolume(Channel *ch) {
    u8 value;

    do {
        ch->volume_frame += 256;
        if (--ch->volume_repeat == 0) {
            value = *ch->volume_data++;
            if (value >= 0x80) {
                ch->volume = value & 0x7F;
                value = *ch->volume_data++;
                if (value >= 0x80) {
                    ch->volume_repeat = (value & 0x7F) << 8;
                    ch->volume_repeat += *ch->volume_data++ + 2;
                } else {
                    ch->volume_repeat = value + 2;
                }
            } else {
                ch->volume = value;
                ch->volume_repeat = 1;
            }
        }
    } while ((s32)(ch->volume_frame - ch->frame) < 0);
}

// The pitch bend stream, stored the same way.
void __MusIntProcessContinuousPitchBend(Channel *ch) {
    u8 value;

    do {
        ch->pitchbend_frame += 256;
        if (--ch->pitchbend_repeat == 0) {
            value = *ch->pitchbend_data++;
            if (value >= 0x80) {
                ch->last_bend = (f32)(value & 0x7F) - 64.0;
                ch->pitchbend_offset = ch->last_bend * ch->bend_range;
                value = *ch->pitchbend_data++;
                if (value >= 0x80) {
                    ch->pitchbend_repeat = (value & 0x7F) << 8;
                    ch->pitchbend_repeat += *ch->pitchbend_data++ + 2;
                } else {
                    ch->pitchbend_repeat = value + 2;
                }
            } else {
                ch->last_bend = (f32)value - 64.0;
                ch->pitchbend_offset = ch->last_bend * ch->bend_range;
                ch->pitchbend_repeat = 1;
            }
        }
    } while ((s32)(ch->pitchbend_frame - ch->frame) < 0);
}

// 2 to the power x, by its series.
f32 __MusIntPowerOf2(f32 x) {
    f32 x2;

    if (x == 0.0f) {
        return 1.0f;
    }
    if (x > 0.0f) {
        x2 = x * x;
        return 1.0 + x * 0.693147180559945 + x2 * 0.240226506959101 + x2 * x * 0.0555041086648216 +
               x2 * x2 * 0.00961812910762848 + x2 * x2 * x * 0.00133335581464284 +
               x2 * x2 * x2 * 0.000154035303933816;
    }
    x = -x;
    x2 = x * x;
    return 1.0 / (1.0 + x * 0.693147180559945 + x2 * 0.240226506959101 + x2 * x * 0.0555041086648216 +
                  x2 * x2 * 0.00961812910762848 + x2 * x2 * x * 0.00133335581464284 +
                  x2 * x2 * x2 * 0.000154035303933816);
}

void __MusIntRemapPtrBank(void *addr, u8 *wbk) {
    s32 i;
    PtrBank *bank = addr;
    f32 value;
    u8 c;
    Detune *detune;
    ALWaveTable *wave;

    if (bank->flags & 0x80000000) {
        return;
    }
    bank->flags |= 0x80000000;
    __MusIntRemapPtrs(&bank->basenote, addr, 3);
    __MusIntRemapPtrs(bank->wave_list, addr, bank->count);
    for (i = 0; i < bank->count; i++) {
        detune = &bank->detune[i];
        c = detune->raw;
        value = SIGNED_BYTE(c);
        detune->semitones = value / 100.0;
        c = bank->basenote[i] - 48;
        value = SIGNED_BYTE(c);
        detune->semitones += value;
        if (bank->wave_list[i]->flags == 0) {
            u32 start = (u32)bank->wave_list[i]->base;
            if ((start & 0xFF000000) != 0xFF000000) {
                start += (u32)wbk; bank->wave_list[i]->base = (u8 *)start;
            }
            bank->wave_list[i]->flags = 1;
            if (bank->wave_list[i]->loop != NULL) {
                bank->wave_list[i]->loop = (void *)((u32)bank->wave_list[i]->loop + (u32)addr);
            }
            if (bank->wave_list[i]->type == 0) {
                bank->wave_list[i]->book = (void *)((u32)bank->wave_list[i]->book + (u32)addr);
            }
        }
    }
    osWritebackDCacheAll();
}

// 0 to range, from a shift register.
s32 __MusIntRandom(s32 range) {
    s32 i;
    s32 seed;
    f32 scale;

    for (i = 0; i < 8; i++) {
        seed = mus_random_seed & 0x48000000;
        mus_random_seed <<= 1;
        if (seed == 0x48000000 || seed == 0x08000000) {
            mus_random_seed |= 1;
        }
    }
    scale = 65536.0f;
    return (f32)range * ((f32)mus_random_seed / scale / scale);
}

void __MusIntInitialiseChannel(Channel *ch) {
    u8 *p;
    u32 i;
    u8 playing;

    playing = ch->playing;
    p = (u8 *)ch;
    ch->data = NULL;
    for (i = 0; i < sizeof(Channel); i++) {
        *p++ = 0;
    }
    ch->old_reverb = 0xFF;
    ch->old_pan = 0xFF;
    ch->tempo = ch->base_tempo = 0x6000 / mus_vsyncs_per_second;
    ch->default_velocity = 0x7F;
    ch->volume = 0x7F;
    ch->pan = 0x40;
    ch->env_speed = 1;
    ch->env_max_vol = 0x7F;
    ch->decay_speed = 0xFF;
    ch->attack_speed = 1;
    ch->env_sustain_vol = 0x7F;
    ch->release_speed = 15;
    ch->old_volume = 0xFFFF;
    ch->length = 1;
    ch->volume_repeat = 1;
    ch->pitchbend_repeat = 1;
    ch->stopping = -1;
    ch->volume_scale = 0x80;
    ch->pan_scale = 0x80;
    ch->tempo_scale = 0x80;
    ch->old_pitch = 99.9f;
    ch->bend_range = 1.0f / 32.0f;
    ch->attack_step = 1.0f;
    ch->decay_step = 1.0f / 255.0f;
    ch->release_step = 1.0f / 15.0f;
    ch->ptr_bank = mus_init_bank != NULL ? mus_init_bank : mus_default_bank;
    ch->playing = playing;
}

// A channel for part number channel of song, or for an effect or master track (-1): a free one, the least
// important effect, another song's, then the song's own. The fourth loop never moves ch on (the library's slip).
s32 __MusIntFindChannel(SongHeader *song, s32 channel) {
    s32 i;
    Channel *ch;
    s32 oldest;
    s32 best;

    if (channel < 0) {
        for (i = 0, ch = mus_channels; i < 4; i++, ch++) {
            if (ch->data == NULL) {
                return i;
            }
        }
    }
    for (i = 4, ch = mus_channels2; i < max_channels; i++, ch++) {
        if (ch->data == NULL) {
            return i;
        }
    }
    for (i = 4, ch = mus_channels2, oldest = 0x7FFFFFFF, best = 3; i < max_channels; i++, ch++) {
        if (ch->fx != NULL && ch->priority <= oldest) {
            oldest = ch->priority;
            best = i;
        }
    }
    if (best >= 4) {
        return best;
    }
    for (i = 4, ch = mus_channels2; i < max_channels; i++) {
        if (ch->fx == NULL && ch->song != song) {
            return i;
        }
    }
    for (i = 4, ch = mus_channels2; i < max_channels; i++, ch++) {
        if (ch->song == song && song->data[channel] == ch->data_base) {
            return i;
        }
    }
    return channel % (max_channels - 4) + 4;
}

inline void __MusIntRemapPtrs(void *ptrs, void *base, s32 count) {
    s32 i;
    u32 *list = ptrs;
    u32 offset = (u32)base;

    for (i = 0; i < count; i++) {
        if (list[i] != 0) {
            list[i] += offset;
        }
    }
}

// Sets up a channel to play an effect; returns its new handle.
inline s32 __MusIntStartEffect(Channel *ch, FxHeader *fx, s32 number, s32 volume, s32 pan, s32 priority) {
    __MusIntInitialiseChannel(ch);
    ch->fx_number = number;
    ch->fx = fx;
    ch->volume_scale = volume;
    ch->pan_scale = pan;
    ch->handle = mus_next_handle;
    mus_next_handle++;
    ch->priority = priority;
    if (fx->ptr_bank != NULL) {
        ch->ptr_bank = fx->ptr_bank;
    }
    ch->data = ch->data_base = fx->effects[number].data;
    return ch->handle;
}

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
    handle = mus_next_handle++;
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

void __MusIntHandleSetFlag(s32 handle, u32 clear, u32 set) {
    s32 i;
    Channel *ch;

    for (i = 0, ch = mus_channels; i < max_channels; i++, ch++) {
        if (ch->handle == handle) {
            ch->flags = (ch->flags & clear) | set;
        }
    }
}

// ---- The commands (jumptable) -------------------------------------------------

u8 *Fstop(Channel *ch, u8 *data) {
    ch->volume_data = NULL;
    ch->pitchbend_data = NULL;
    ch->song = NULL;
    ch->fx = NULL;
    ch->handle = 0;
    ch->wave = NULL;
    return NULL;
}

u8 *Fwave(Channel *ch, u8 *data) {
    s32 value;

    value = *data++;
    if (value & 0x80) {
        value = *data++ | ((value & 0x7F) << 8);
    }
    ch->wave_number = value;
    return data;
}

u8 *Fport(Channel *ch, u8 *data) {
    ch->port = *data++;
    if (ch->port != 0) {
        ch->last_note = ch->base_note;
    }
    return data;
}

u8 *Fportoff(Channel *ch, u8 *data) {
    ch->port = 0;
    return data;
}

u8 *Fdefa(Channel *ch, u8 *data) {
    s32 value;
    s32 volume;

    value = *data++;
    if (value == 0) {
        value = 1;
    }
    ch->env_speed = value;
    ch->env_scale = 1024 / value;
    ch->env_init_vol = *data++;
    value = *data++;
    ch->attack_speed = value;
    volume = *data++;
    ch->env_max_vol = volume;
    ch->attack_step = 1.0 / (f32)value * (f32)(volume - ch->env_init_vol);
    value = *data++;
    ch->decay_speed = value;
    volume = *data++;
    ch->env_sustain_vol = volume;
    ch->decay_step = 1.0 / (f32)value * (f32)(volume - ch->env_max_vol);
    value = *data++;
    ch->release_speed = value;
    ch->release_step = 1.0 / (f32)value;
    return data;
}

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

u8 *Fendit(Channel *ch, u8 *data) {
    ch->endit = *data++;
    ch->cutoff = 0;
    return data;
}

u8 *Fcutoff(Channel *ch, u8 *data) {
    u16 value;

    value = *data++ << 8;
    value |= *data++;
    ch->endit = 0;
    ch->cutoff = value;
    return data;
}

u8 *Fvibup(Channel *ch, u8 *data) {
    ch->vibrato_delay = *data++;
    ch->vibrato_speed = *data++;
    ch->vibrato_depth = (f32)*data++ / 50.0;
    ch->vibrato_step = 6.2831852 / (f32)ch->vibrato_speed;
    return data;
}

u8 *Fvibdown(Channel *ch, u8 *data) {
    ch->vibrato_delay = *data++;
    ch->vibrato_speed = *data++;
    ch->vibrato_depth = -(f32)*data++ / 50.0;
    ch->vibrato_step = 6.2831852 / (f32)ch->vibrato_speed;
    return data;
}

u8 *Fviboff(Channel *ch, u8 *data) {
    ch->vibrato_speed = 0;
    ch->vibrato = 0;
    return data;
}

u8 *Flength(Channel *ch, u8 *data) {
    s32 value;

    value = *data++;
    if (value >= 0x80) {
        value &= 0x7F;
        value <<= 8;
        value |= *data++;
    }
    ch->fixed_length = value;
    return data;
}

u8 *Fignore(Channel *ch, u8 *data) {
    ch->ignore = 1;
    return data;
}

u8 *Ftrans(Channel *ch, u8 *data) {
    ch->transpose = *data++;
    return data;
}

u8 *Fignore_trans(Channel *ch, u8 *data) {
    ch->ignore_transpose = 1;
    return data;
}

u8 *Fdistort(Channel *ch, u8 *data) {
    s32 value;
    f32 distort;

    value = *data++;
    if (value & 0x80) {
        value |= ~0xFF;
    }
    distort = (f32)value / 100.0;
    ch->freq_offset = ch->freq_offset - ch->distort + distort;
    ch->distort = distort;
    return data;
}

u8 *Fenvoff(Channel *ch, u8 *data) {
    ch->env_trigger_off = 1;
    return data;
}

u8 *Fenvon(Channel *ch, u8 *data) {
    ch->env_trigger_off = 0;
    return data;
}

u8 *Ftroff(Channel *ch, u8 *data) {
    ch->trigger_off = 1;
    return data;
}

u8 *Ftron(Channel *ch, u8 *data) {
    ch->trigger_off = 0;
    return data;
}

u8 *Ffor(Channel *ch, u8 *data) {
    s32 i;

    i = ch->loop_depth;
    ch->loop_count[i] = *data++;
    ch->loop_data[i] = data;
    ch->loop_volume_data[i] = ch->volume_data;
    ch->loop_pitchbend_data[i] = ch->pitchbend_data;
    ch->loop_volume[i] = ch->volume;
    ch->loop_bend[i] = ch->last_bend;
    ch->loop_volume_repeat[i] = ch->volume_repeat;
    ch->loop_pitchbend_repeat[i] = ch->pitchbend_repeat;
    ch->loop_depth++;
    return data;
}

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

u8 *Fwobble(Channel *ch, u8 *data) {
    ch->wobble_amount = *data++;
    ch->wobble_on_speed = *data++;
    ch->wobble_off_speed = *data++;
    return data;
}

u8 *Fwobbleoff(Channel *ch, u8 *data) {
    ch->wobble_on_speed = 0;
    return data;
}

u8 *Fvelon(Channel *ch, u8 *data) {
    ch->velocity_on = 1;
    return data;
}

u8 *Fveloff(Channel *ch, u8 *data) {
    ch->velocity_on = 0;
    return data;
}

u8 *Fvelocity(Channel *ch, u8 *data) {
    ch->default_velocity = *data++;
    ch->velocity_on = 0;
    return data;
}

u8 *Fpan(Channel *ch, u8 *data) {
    ch->pan = *data++ >> 1;
    return data;
}

u8 *Fstereo(Channel *ch, u8 *data) {
    data += 2;
    return data;
}

u8 *Fdrums(Channel *ch, u8 *data) {
    s32 value;

    value = *data++;
    if (value >= 0x80) {
        value &= 0x7F;
        value <<= 8;
        value |= *data++;
    }
    ch->drums = &ch->song->drums[value];
    return data;
}

u8 *Fdrumsoff(Channel *ch, u8 *data) {
    ch->drums = NULL;
    return data;
}

u8 *Fprint(Channel *ch, u8 *data) {
    data++;
    return data;
}

u8 *Fgoto(Channel *ch, u8 *data) {
    s32 offset;
    s32 value;

    offset = *data++ << 8;
    offset += *data++;
    value = *data++ << 8;
    value += *data++;
    ch->volume_data = ch->volume_base + value;
    ch->volume_repeat = 1;
    value = *data++ << 8;
    value += *data++;
    ch->pitchbend_data = ch->pitchbend_base + value;
    ch->pitchbend_repeat = 1;
    return ch->data_base + offset;
}

u8 *Freverb(Channel *ch, u8 *data) {
    ch->reverb = *data++;
    return data;
}

u8 *FrandNote(Channel *ch, u8 *data) {
    ch->transpose = __MusIntRandom(*data++);
    ch->transpose += *data++;
    return data;
}

u8 *FrandVolume(Channel *ch, u8 *data) {
    ch->volume = __MusIntRandom(*data++);
    ch->volume += *data++;
    return data;
}

u8 *FrandPan(Channel *ch, u8 *data) {
    ch->pan = __MusIntRandom(*data++);
    ch->pan += *data++;
    return data;
}

u8 *Fvolume(Channel *ch, u8 *data) {
    ch->volume = *data++;
    return data;
}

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

u8 *Fbendrange(Channel *ch, u8 *data) {
    ch->bend_range = (f32)*data++ * (1.0 / 64.0);
    ch->pitchbend_offset = ch->last_bend * ch->bend_range;
    return data;
}

u8 *Fsweep(Channel *ch, u8 *data) {
    ch->sweep_speed = *data++;
    return data;
}

u8 *Fchangefx(Channel *ch, u8 *data) {
    s32 type;

    type = *data++;
    if (mus_songfxchange_flag == 1) {
        func_80083DE0(type);
    }
    return data;
}

u8 *Fmarker(Channel *ch, u8 *data) {
    s32 marker;
    s32 value;

    marker = *data++;
    value = *data++;
    if (value & 0x80) {
        value = ((value & 0x7F) << 8) + *data++;
    }
    if ((ch->flags & (CH_PAUSED | CH_MASTER)) == CH_MASTER && marker_callback != NULL) {
        marker_callback(ch->handle, marker);
    }
    return data;
}

u8 *Flength0(Channel *ch, u8 *data) {
    ch->fixed_length = 0;
    return data;
}
