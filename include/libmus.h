#ifndef LIBMUS_H
#define LIBMUS_H

// "libmus", the music player that came with Nintendo's N64 SDK (N64 Sound Tools).
// The library plays songs and sound effects ("fx") as streams of commands, one stream a channel, and gives
// each playing channel a voice of the audio library's synthesizer. It was built with its own compiler
// (docs/compiler.md, "libmus").
#include "common.h"
#include "sched.h"

struct Channel;

// The start-up config for func_8007FE9C (musConfig).
typedef struct MusConfig {
    u32 control_flag;
    s32 channels;
    Sched *sched;
    s32 thread_priority;
    u8 *heap;
    s32 heap_length;
    u8 *ptr;
    u8 *wbk;
    void *default_fxbank;
    s32 fifo_length;
    s32 syn_updates;
    s32 syn_output_rate;
    s32 syn_rsp_cmds;
    s32 syn_retraceCount;
    s32 syn_num_dma_bufs;
    s32 syn_dma_buf_size;
    void *diskrom_handle;
} MusConfig;

// ---- The audio library's types the player uses --------------------------------

typedef struct ALWaveTable {
    u8 *base;               // offset in the wave bank, then a ROM address
    s32 len;
    u8 type;                // 0: ADPCM
    u8 flags;               // 1: the pointers below are remapped
    struct ALADPCMLoop *loop;
    struct ALADPCMBook *book;   // ADPCM only
} ALWaveTable;

// A synthesizer voice (0x1C bytes).
typedef struct ALVoice {
    struct ALVoice *next;
    struct ALVoice *prev;
    struct PVoice *pvoice;
    ALWaveTable *table;
    void *client_data;
    s16 state;
    s16 priority;
    s16 fx_bus;
    s16 unity_pitch;
} ALVoice;

typedef struct ALVoiceConfig {
    s16 priority;
    s16 fx_bus;
    u8 unity_pitch;
} ALVoiceConfig;

// Something the synthesizer calls every audio frame; the handler returns the time to the next call.
typedef struct ALPlayer {
    struct ALPlayer *next;
    void *client_data;
    s32 (*handler)(void *);
    s32 call_time;
    s32 samples_left;
} ALPlayer;

typedef char ALVoice_size_check[(sizeof(ALVoice) == 0x1C) ? 1 : -1];

// ---- Song, effect and sample files ----------------------------------------------

// A sample's fine tuning: a signed byte in the file, turned into semitones when the bank is loaded.
typedef union Detune {
    u8 raw;
    f32 semitones;
} Detune;

// The sample ("pointer") bank.
typedef struct PtrBank {
    u8 unk0[0x10];
    u32 flags;              // 0x80000000: remapped
    u8 unk14[0xC];
    s32 count;
    u8 *basenote;           // from here on: offsets, then pointers
    Detune *detune;
    ALWaveTable **wave_list;
} PtrBank;

// A volume envelope, laid out as the arguments of the envelope command (Fdefa): speed, first volume,
// attack speed, highest volume, decay speed, sustain volume, release speed.
typedef u8 Envelope[7];

// What one note of a drum channel plays (6 bytes).
typedef struct Drum {
    u16 wave;
    u16 envelope;
    u8 pan;
    u8 note;
} Drum;

typedef struct SongHeader {
    u32 version;
    s32 num_channels;
    s32 num_waves;
    u8 **data;              // each channel's commands; from here on: offsets, then pointers
    u8 **volume;            // continuous volume streams
    u8 **pitchbend;         // continuous pitch bend streams
    Envelope *envelopes;
    Drum *drums;
    u16 *wave_table;        // song's wave number -> bank's, 0xFFFF: none
    u8 *master_track;
    s32 remapped;
} SongHeader;

typedef struct Effect {
    u8 *data;               // its commands
    s32 priority;
} Effect;

typedef struct FxHeader {
    s32 count;
    s32 num_effects;
    s32 num_waves;
    s32 flags;              // 1: remapped
    PtrBank *ptr_bank;
    u16 *wave_table;
    Effect effects[1];
} FxHeader;

// ---- The player's own data -------------------------------------------------------

// A request to the player's thread (fifo).
typedef struct FifoCommand {
    u8 command;
    s32 data;
} FifoCommand;

// What the library hands MusSched.do_task.
typedef struct MusTask {
    void *data;
    u32 data_size;
    void *ucode;
    void *ucode_data;
} MusTask;

// The scheduler hooks (musSched).
typedef struct MusSched {
    void (*install)(void);
    void (*wait_vsync)(void);
    void (*do_task)(MusTask *task);
} MusSched;

// Channel.flags
#define CH_PAUSED 1
#define CH_MASTER 2         // the song's master track

// Channel.env_phase: 1 attack, 2 decay, 3 sustain, 4 release
typedef struct Channel {
    u32 flags;
    u8 *data;               // next command; NULL: not playing
    ALWaveTable *wave;      // to start, NULL once started
    u32 frame;              // time so far, in 1/256 ticks
    s32 stopping;           // frames left of a fade-out, -1: none
    u32 volume_frame;
    u32 pitchbend_frame;
    u32 stopping_speed;     // length of the fade-out
    f32 vibrato_depth;
    f32 pitchbend_offset;
    f32 old_pitch;
    f32 base_note;
    f32 freq_offset;
    u8 *pitchbend_data;
    u8 *volume_data;
    u32 note_end_frame;
    u32 note_start_frame;
    s32 handle;
    s32 priority;
    f32 port_base;
    f32 last_note;
    u32 release_frame;
    f32 attack_step;
    f32 decay_step;
    f32 release_step;
    s32 env_scale;
    f32 vibrato;
    f32 bend_range;
    f32 last_bend;
    SongHeader *song;       // NULL when it plays an effect
    FxHeader *fx;
    PtrBank *ptr_bank;
    u8 *data_base;
    Drum *drums;
    u8 *pitchbend_base;
    u8 *volume_base;
    f32 distort;
    u32 sweep_frame;
    s16 tempo_scale;        // 0x80: normal
    u16 length;
    u16 tempo;
    s16 volume_scale;       // 0x80: normal
    u16 old_volume;
    u16 volume_repeat;
    u16 pitchbend_repeat;
    u16 fx_number;
    u16 base_tempo;
    u16 count;              // ticks since the note started
    u16 fixed_length;
    u16 wave_number;
    s16 pan_scale;          // 0x80: normal
    u16 cutoff;
    u16 endit;
    u8 vibrato_delay;
    u8 ignore;
    u8 port;
    u8 transpose;
    u8 ignore_transpose;
    u8 velocity;
    u8 volume;
    u8 pan;
    u8 old_pan;
    u8 env_speed;
    u8 env_init_vol;
    u8 env_max_vol;
    u8 env_sustain_vol;
    u8 env_phase;
    u8 env_current;
    u8 env_count;
    u8 attack_speed;
    u8 decay_speed;
    u8 release_speed;
    u8 playing;
    u8 reverb;
    u8 reverb_base;
    u8 old_reverb;
    u8 release_start_vol;
    u8 wobble_on_speed;
    u8 wobble_off_speed;
    u8 wobble_count;
    s8 wobble_current;
    u8 velocity_on;
    u8 default_velocity;
    u8 sweep_speed;
    u8 vibrato_speed;
    u8 env_trigger_off;
    u8 trigger_off;
    u8 wobble_amount;
    u8 sweep_count;
    u8 sweep_dir;
    u8 loop_depth;          // of the for/next stacks below
    f32 vibrato_step;
    u8 *loop_data[4];
    u8 *loop_volume_data[4];
    u8 *loop_pitchbend_data[4];
    u16 loop_volume_repeat[4];
    u16 loop_pitchbend_repeat[4];
    u8 loop_count[4];
    u8 loop_volume[4];
    f32 loop_bend[4];
    s32 unk138;
} Channel;

typedef char Channel_size_check[(sizeof(Channel) == 0x13C) ? 1 : -1];

// A song or effect command: reads its arguments at data, returns the next command.
typedef u8 *(*MusCommand)(Channel *ch, u8 *data);

// ---- Functions ----------------------------------------------------------------------

s32 func_8007FE9C(MusConfig *config);       // MusInitialize
void MusSetMasterVolume(s32 flags, s32 volume);
// The MusStart... functions return a handle, the MusHandle... ones how many channels had it.
s32 MusStartSong(void *song);
s32 MusStartSongFromMarker(void *song, s32 marker);
s32 MusStartEffect(s32 number);
s32 func_80080450(s32 sound, s32 vol, s32 pan, s32 restart, s32 priority);  // MusStartEffect2
s32 func_80080568(s32 flags, s32 speed);    // MusStop
s32 MusAsk(s32 flags);
s32 func_800806B4(s32 handle, s32 speed);   // MusHandleStop
s32 func_80080768(s32 handle);              // MusHandleAsk: still playing?
s32 func_800807C0(s32 handle, s32 vol);     // MusHandleSetVolume
s32 MusHandleSetPan(s32 handle, s32 pan);
s32 func_80080890(s32 handle, f32 freq);    // MusHandleSetFreqOffset
s32 MusHandleSetTempo(s32 handle, s32 tempo);
s32 MusHandleSetReverb(s32 handle, s32 reverb);
void MusPtrBankInitialize(void *bank, void *wbk);
PtrBank *MusPtrBankSetSingle(PtrBank *bank);
void MusPtrBankSetCurrent(PtrBank *bank);
PtrBank *MusPtrBankGetCurrent(void);
PtrBank *MusHandleGetPtrBank(s32 handle);
s32 MusHandlePause(s32 handle);
s32 MusHandleUnPause(s32 handle);
s32 MusSetFxType(s32 type);
s32 MusSetSongFxChange(s32 on);
void MusFxBankInitialize(void *bank);
s32 MusFxBankNumberOfEffects(FxHeader *bank);
void MusFxBankSetCurrent(FxHeader *bank);
void MusFxBankSetSingle(FxHeader *bank);
FxHeader *MusFxBankGetCurrent(void);
void MusFxBankSetPtrBank(FxHeader *bank, PtrBank *ptr_bank);
PtrBank *MusFxBankGetPtrBank(FxHeader *bank);
void func_80080C9C(MusSched *sched);        // MusSetScheduler
s32 MusHandleWaveCount(s32 handle);
u16 *MusHandleWaveAddress(s32 handle);
void MusSetMarkerCallback(void (*callback)(s32 handle, s32 marker));

// The rest of the library (libmus_*.c) and the audio library underneath (src/n_audio).
s32 func_80083DE0(s32 fx_type);
void func_80084290(Sched *sched);
void func_80084440(MusConfig *config, s32 vsyncs_per_second, s32 fx_type);
void func_80084830(u8 *heap, s32 length);
void *__MusIntMemMalloc(s32 size);
s32 func_800848AC(void);
void func_800848FC(void *dst, void *src, s32 size);
void func_80086C70(ALPlayer *player);
s32 func_80086CC0(ALVoice *voice, ALVoiceConfig *config);
void func_80086EB0(ALVoice *voice, u8 mix);
void func_80086F50(ALVoice *voice, u8 pan);
void func_80086FE0(ALVoice *voice, f32 pitch);
void func_80087070(ALVoice *voice, s16 volume, s32 time);
void func_80087120(ALVoice *voice, ALWaveTable *wave);
void func_800871B0(ALVoice *voice);

extern MusSched *D_800A81AC;                // the hooks in use

#endif
