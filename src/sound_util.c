// Helpers for the game's sounds (0x80059010 - 0x800599AC): random picks from lists of sound
// numbers, a sound's volume from its distance to player 1, and the last sounds each racer made
// (D_800D5C70).
#include "common.h"
#include "bike.h"
#include "road.h"
#include "sound.h"
#include "state.h"

s32 RR_randI(s32 n);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
f32 RR_clampF(f32 x, f32 min, f32 max);
void func_80056F48(Rider *r);
s32 func_800571DC(Rider *r);
void func_80057578(Rider *r);
void func_800576D4(Rider *r);
void func_80057860(Rider *r);

extern Racer D_800D8570[];
// Sound numbers.
extern s16 D_800A4CB0[6];
extern s16 D_800A4CBC[4];
extern s16 D_800A4CC4[5];
extern s16 D_800A4CD0[4];
extern s16 D_800A4E4C[5];
extern s16 D_800A4E58[15];
extern s16 D_800A4E78[4];
extern s16 D_800A4E80[4];
extern s16 D_800A4E88[4];
extern s16 D_800A4E90[5];
extern s16 D_800A4E9C[7];
extern VoiceSounds *D_800A4D98[];

s32 func_80059010(void) {
    s32 i = RR_randI(5);

    return D_800A4E90[i];
}

s32 func_80059040(void) {
    s32 i = RR_randI(7);

    return D_800A4E9C[i];
}

s32 func_80059070(s32 voice) {
    VoiceSounds *v = D_800A4D98[voice];

    if (v->count3 > 0) {
        return v->sounds3[RR_randI(v->count3)];
    }
    return -1;
}

s32 func_800590C4(s32 kind) {
    s32 i;
    s32 v;

    if (kind == 0) {
        i = RR_randI(6);
        v = D_800A4CB0[i];
    } else if (kind == 1) {
        i = RR_randI(4);
        v = D_800A4CBC[i];
    } else {
        i = RR_randI(5);
        v = D_800A4CC4[i];
    }
    return v;
}

s32 func_8005912C(void) {
    s32 i = RR_randI(4);

    return D_800A4CD0[i];
}

s32 func_8005915C(void) {
    s32 i = RR_randI(5);

    return D_800A4E4C[i];
}

s32 func_8005918C(void) {
    s32 i = RR_randI(15);

    return D_800A4E58[i];
}

s32 func_800591BC(void) {
    s32 i = RR_randI(4);

    return D_800A4E78[i];
}

s32 func_800591EC(void) {
    s32 i = RR_randI(4);

    return D_800A4E80[i];
}

s32 func_8005921C(void) {
    s32 i = RR_randI(4);

    return D_800A4E88[i];
}

s32 func_8005924C(s32 voice) {
    VoiceSounds *v = D_800A4D98[voice];

    return v->sounds0[RR_randI(v->count0)];
}

s32 func_80059294(s32 voice) {
    VoiceSounds *v = D_800A4D98[voice];

    return v->sounds1[RR_randI(v->count1)];
}

s32 func_800592DC(s32 voice) {
    VoiceSounds *v = D_800A4D98[voice];

    return v->sounds2[RR_randI(v->count2)];
}

// Volume, pan and priority for a sound. One made by a human player is always at full volume;
// others get quieter with the distance to player 1 (nothing is left at 130).
void func_80059324(Bike *a, Bike *b, f32 *vol, f32 *pan, s32 *priority) {
    if (a->racer->unk8 >= 0 || b->racer->unk8 >= 0) {
        *vol = 140.8f;
        *pan = 128.0f;
        *priority = -1;
    } else {
        *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&D_800D8570[0].bike->body.pos, (Vec2f *)&a->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
        *pan = 128.0f;
        *priority = 50;
    }
}

void func_800593F0(Bike *a, Rider *b, f32 *vol, f32 *pan, s32 *priority) {
    if (a->racer->unk8 >= 0 || b->racer->unk8 >= 0) {
        *vol = 140.8f;
        *pan = 128.0f;
        *priority = -1;
    } else {
        *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&D_800D8570[0].bike->body.pos, (Vec2f *)&a->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
        *pan = 128.0f;
        *priority = 50;
    }
}

void func_800594BC(Rider *a, Rider *b, f32 *vol, f32 *pan, s32 *priority) {
    if (a->racer->unk8 >= 0 || b->racer->unk8 >= 0) {
        *vol = 140.8f;
        *pan = 128.0f;
        *priority = -1;
    } else {
        *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&D_800D8570[0].bike->body.pos, (Vec2f *)&a->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
        *pan = 128.0f;
        *priority = 50;
    }
}

void RR_bikeSoundVolume(Bike *k, f32 *vol, f32 *pan, s32 *priority) {
    if (k->racer->unk8 >= 0) {
        *vol = 140.8f;
        *pan = 128.0f;
        *priority = -1;
    } else {
        *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&D_800D8570[0].bike->body.pos, (Vec2f *)&k->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
        *pan = 128.0f;
        *priority = 50;
    }
}

void RR_riderSoundVolume(Rider *r, f32 *vol, f32 *pan, s32 *priority) {
    if (r->racer->unk8 >= 0) {
        *vol = 140.8f;
        *pan = 128.0f;
        *priority = -1;
    } else {
        *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&D_800D8570[0].bike->body.pos, (Vec2f *)&r->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
        *pan = 128.0f;
        *priority = 50;
    }
}

void RR_trafficSoundVolume(Traffic *v, f32 *vol, f32 *pan, s32 *priority) {
    *vol = RR_clampF((1.0f - RR_vec2Distance((Vec2f *)&D_800D8570[0].bike->body.pos, (Vec2f *)&v->body.pos) * (1.0f / 130.0f)) * 98.56f, 0.0f, 255.0f);
    *pan = 128.0f;
    *priority = -1;
}

void RR_riderSoundsReset(Rider *r) {
    s32 i;
    SfxSlot *s;

    for (i = 0; i < 13; i++) {
        s = &D_800D5C70[r->racer->unk0][i];
        s->handle = -1;
        s->id = -1;
        s->time = -1.0f;
        s->frame = g_frame_count;
    }
}

// Once a frame: the rider's lasting sounds; then stops the ones nobody kept going (slots 0 - 4).
void RR_riderSoundsUpdate(Rider *r) {
    s32 i;
    SfxSlot *s;

    func_80056F48(r);
    func_80057578(r);
    func_800576D4(r);
    func_80057860(r);
    if (r->racer->unk8 >= 0) {
        func_800571DC(r);
    }
    for (i = 0; i < 5; i++) {
        s = &D_800D5C70[r->racer->unk0][i];
        if (s->handle != -1 && s->frame < g_frame_count - 1) {
            if (func_80080768(s->handle) > 0) {
                func_800806B4(s->handle, 0);
            }
            s->handle = -1;
            s->id = -1;
            s->time = -1.0f;
            s->frame = 0;
        }
    }
}

// 1 if the slot's last sound is more than gap seconds old (or g_clock wrapped); stamps it then.
s32 RR_racerSoundReady(s32 racer, s32 slot, f32 gap) {
    SfxSlot *s = &D_800D5C70[racer][slot];
    f32 dt = g_clock - s->time;

    if (gap < dt || dt < -80000.0f) {
        s->time = g_clock;
        s->frame = g_frame_count;
        return 1;
    }
    return 0;
}
