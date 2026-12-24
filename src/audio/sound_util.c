// Helpers for the game's sounds (0x80059010 - 0x800599AC): random picks from lists of sound
// numbers, a sound's volume from its distance to player 1, and the last sounds each racer made
// (g_sfx_slots).
#include "common.h"
#include "bike.h"
#include "road.h"
#include "sfx.h"
#include "sound.h"
#include "state.h"

s32 RR_randI(s32 n);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
f32 RR_clampF(f32 x, f32 min, f32 max);

extern Racer g_racers[];
// Sound numbers.
extern s16 s_busted_sounds[6];
extern s16 s_busted_cop1_sounds[4];
extern s16 s_busted_cop2_sounds[5];
extern s16 s_wrecked_sounds[4];
extern s16 s_blow_sounds[5];
extern s16 s_smack_sounds[15];
extern s16 s_spray_sounds[4];
extern s16 s_zap_sounds[4];
extern s16 s_swing_sounds[4];
extern s16 s_land_sounds[5];
extern s16 s_crash_sounds[7];
extern VoiceSounds *s_voice_sounds[];

s32 RR_sfxPickLand(void) {
    s32 i = RR_randI(5);

    return s_land_sounds[i];
}

s32 RR_sfxPickCrash(void) {
    s32 i = RR_randI(7);

    return s_crash_sounds[i];
}

s32 RR_sfxPickCopShout(s32 voice) {
    VoiceSounds *v = s_voice_sounds[voice];

    if (v->num_shouts > 0) {
        return v->shouts[RR_randI(v->num_shouts)];
    }
    return SOUND_NONE;
}

s32 RR_sfxPickBusted(s32 kind) {
    s32 i;
    s32 v;

    if (kind == COP_PICTURE_NONE) {
        i = RR_randI(6);
        v = s_busted_sounds[i];
    } else if (kind == COP_PICTURE_MALE) {
        i = RR_randI(4);
        v = s_busted_cop1_sounds[i];
    } else {
        i = RR_randI(5);
        v = s_busted_cop2_sounds[i];
    }
    return v;
}

s32 RR_sfxPickWrecked(void) {
    s32 i = RR_randI(4);

    return s_wrecked_sounds[i];
}

s32 RR_sfxPickBlow(void) {
    s32 i = RR_randI(5);

    return s_blow_sounds[i];
}

s32 RR_sfxPickSmack(void) {
    s32 i = RR_randI(15);

    return s_smack_sounds[i];
}

s32 RR_sfxPickSpray(void) {
    s32 i = RR_randI(4);

    return s_spray_sounds[i];
}

s32 RR_sfxPickZap(void) {
    s32 i = RR_randI(4);

    return s_zap_sounds[i];
}

s32 RR_sfxPickSwing(void) {
    s32 i = RR_randI(4);

    return s_swing_sounds[i];
}

s32 RR_sfxPickCryLight(s32 voice) {
    VoiceSounds *v = s_voice_sounds[voice];

    return v->light[RR_randI(v->num_light)];
}

s32 RR_sfxPickCryHard(s32 voice) {
    VoiceSounds *v = s_voice_sounds[voice];

    return v->hard[RR_randI(v->num_hard)];
}

s32 RR_sfxPickCryKo(s32 voice) {
    VoiceSounds *v = s_voice_sounds[voice];

    return v->ko[RR_randI(v->num_ko)];
}

// Volume, pan and priority for a sound. One made by a human player is always at full volume;
// others get quieter with the distance to player 1 (nothing is left at 130).
void RR_riderRiderSoundVolume(Rider *a, Rider *b, f32 *vol, f32 *pan, s32 *priority) {
    if (a->racer->view >= 0 || b->racer->view >= 0) {
        *vol = 140.8f;
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_PLAYER;
    } else {
        *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&g_racers[0].rider->body.pos, (Vec2f *)&a->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_OTHER;
    }
}

void RR_riderBikeSoundVolume(Rider *a, Bike *b, f32 *vol, f32 *pan, s32 *priority) {
    if (a->racer->view >= 0 || b->racer->view >= 0) {
        *vol = 140.8f;
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_PLAYER;
    } else {
        *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&g_racers[0].rider->body.pos, (Vec2f *)&a->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_OTHER;
    }
}

void RR_bikeBikeSoundVolume(Bike *a, Bike *b, f32 *vol, f32 *pan, s32 *priority) {
    if (a->racer->view >= 0 || b->racer->view >= 0) {
        *vol = 140.8f;
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_PLAYER;
    } else {
        *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&g_racers[0].rider->body.pos, (Vec2f *)&a->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_OTHER;
    }
}

void RR_riderSoundVolume(Rider *r, f32 *vol, f32 *pan, s32 *priority) {
    if (r->racer->view >= 0) {
        *vol = 140.8f;
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_PLAYER;
    } else {
        *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&g_racers[0].rider->body.pos, (Vec2f *)&r->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_OTHER;
    }
}

void RR_bikeSoundVolume(Bike *k, f32 *vol, f32 *pan, s32 *priority) {
    if (k->racer->view >= 0) {
        *vol = 140.8f;
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_PLAYER;
    } else {
        *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&g_racers[0].rider->body.pos, (Vec2f *)&k->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
        *pan = 128.0f;
        *priority = SOUND_PRIORITY_OTHER;
    }
}

void RR_trafficSoundVolume(Traffic *v, f32 *vol, f32 *pan, s32 *priority) {
    *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&g_racers[0].rider->body.pos, (Vec2f *)&v->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
    *pan = 128.0f;
    *priority = SOUND_PRIORITY_PLAYER;
}

void RR_bikeSoundsReset(Bike *k) {
    s32 i;
    SfxSlot *s;

    for (i = 0; i < 13; i++) {
        s = &g_sfx_slots[k->racer->id][i];
        s->handle = -1;
        s->id = SOUND_NONE;
        s->time = -1.0f;
        s->frame = g_frame_count;
    }
}

// Once a frame: the bike's lasting sounds; then stops the ones nobody kept going (slots 0 - 4).
void RR_bikeSoundsUpdate(Bike *k) {
    s32 i;
    SfxSlot *s;

    RR_sfxRoll(k);
    RR_sfxSkid(k);
    RR_sfxSiren(k);
    RR_sfxCopShout(k);
    if (k->racer->view >= 0) {
        RR_sfxEngine(k);
    }
    for (i = 0; i < 5; i++) {
        s = &g_sfx_slots[k->racer->id][i];
        if (s->handle != -1 && s->frame < g_frame_count - 1) {
            if (MusHandleAsk(s->handle) > 0) {
                MusHandleStop(s->handle, 0);
            }
            s->handle = -1;
            s->id = SOUND_NONE;
            s->time = -1.0f;
            s->frame = 0;
        }
    }
}

// 1 if the slot's last sound is more than gap seconds old (or g_clock wrapped); stamps it then.
s32 RR_racerSoundReady(s32 racer, s32 slot, f32 gap) {
    SfxSlot *s = &g_sfx_slots[racer][slot];
    f32 dt = g_clock - s->time;

    if (gap < dt || dt < -80000.0f) {
        s->time = g_clock;
        s->frame = g_frame_count;
        return 1;
    }
    return 0;
}
