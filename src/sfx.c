// Sound effects of the race: what to play when something happens, and the loops that follow a
// racer or a vehicle (0x80056000 - 0x800585F4). The helpers that pick a sound at random, work out
// the volume from the distance and start it are in the next file (0x80058600 on).
#include "common.h"
#include "bike.h"
#include "racer.h"
#include "road.h"
#include "state.h"
#include "sfx.h"
#include "sound.h"

extern Racer g_racers[];
extern f32 s_player_shout_time;      // when RR_sfxPlayerCopShout last played
extern f32 s_engine_start_length;      // how long an engine's starting sound lasts
extern f32 s_siren_volume;

s32 RR_randI(s32 n);
f32 RR_maxF(f32 a, f32 b);
f32 RR_clampF(f32 x, f32 lo, f32 hi);
f32 RR_vec2Distance(Vec2f *a, Vec2f *b);
void RR_vec2Sub(Vec2f *a, Vec2f *b, Vec2f *out);
f32 RR_vec2Along(Vec2f *a, Vec2f *b);

void RR_sfxCopShoutStop(Rider *a, Rider *r);

void RR_sfxWeaponSelect(s32 event) {
    s32 id;

    switch (event) {
        case 1:
            id = 0xE8;
            break;
        case 6:
        case 8:
        case 9:
            id = 0xED;
            break;
        case 10:
        case 11:
            id = 0xE9;
            break;
        case 13:
        case 14:
            id = 0xEC;
            break;
        default:
            id = 0xEB;
            break;
    }
    if (id != 0) {
        RR_soundPlay(id, 128.0f, 128.0f, 0, -1);
    }
}

// A player who is a cop shouts, at most every 3 seconds.
void RR_sfxPlayerCopShout(Rider *r) {
    f32 vol;
    f32 pan;
    s32 priority;

    if (g_clock - 3.0f < s_player_shout_time) {
        return;
    }
    s_player_shout_time = g_clock;
    RR_riderSoundVolume(r, &vol, &pan, &priority);
    priority = 100;
    if (vol < 18.0f) {
        return;
    }
    vol *= 1.3;
    RR_soundPlay(RR_sfxPickCopShout(r->character), vol, pan, 0, priority);
}

void RR_sfxWeaponGet(s32 kind, Rider *r) {
    f32 vol;
    f32 pan;
    s32 priority;

    RR_riderSoundVolume(r, &vol, &pan, &priority);
    switch (kind) {
        case 0:
        default:
            kind = 0xE6;
            break;
        case 1:
            kind = 0xE7;
            break;
        case 2:
            kind = 0x14;
            break;
    }
    RR_soundPlay(kind, vol, pan, 0, priority);
}

void RR_sfxNotice(void) {
    RR_soundPlay(0xE6, 128.0f, 128.0f, 0, -1);
}

// The swing of an attack move.
void RR_sfxAttackSwing(Rider *r) {
    AttackMove *move = r->move;
    s32 id;
    f32 vol;
    f32 pan;
    s32 priority;

    RR_riderSoundVolume(r, &vol, &pan, &priority);
    id = -1;
    switch (move->id) {
        case 7:
        case 8:
            if (r->weapon == 6 || r->weapon == 8) {
                id = 0x134;
            } else if (r->weapon == 2) {
                id = 0x135;
            } else if (r->weapon != 9) {
                id = RR_sfxPickSwing();
                vol *= 0.9f;
            } else {
                id = RR_sfxPickSwing();
            }
            break;
        case 10:
        case 11:
        case 12:
        case 13:
            id = 0x2E;
            break;
        case 18:
        case 19:
        case 20:
        case 21:
            id = RR_sfxPickZap();
            break;
        case 22:
        case 23:
            id = RR_sfxPickSpray();
            break;
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 9:
        case 14:
        case 15:
        case 16:
        case 17:
            break;
        default:
            id = RR_sfxPickSwing();
            break;
    }
    if (id != -1) {
        RR_soundPlay(id, vol, pan, 0, priority);
    }
}

// r is hit by a.
void RR_sfxRiderStruck(Rider *a, Rider *r) {
    AttackMove *move = a->move;
    s32 hard;
    f32 pitch;
    f32 vol;
    f32 pan;
    s32 priority;

    RR_riderRiderSoundVolume(a, r, &vol, &pan, &priority);
    if (move->id == 1) {
        RR_soundPlay(RR_sfxPickBlow(), vol, pan, 0, priority);
        hard = 0;
    } else if (move->id == 2) {
        RR_soundPlay(RR_sfxPickBlow(), vol, pan, 0, priority);
        hard = 0;
    } else {
        RR_soundPlay(RR_sfxPickBlow(), vol, pan, 0, priority);
        hard = 1;
    }
    pitch = 0.0f;
    if (r->racer->id & 1) {
        pitch = -3.0f;
    }
    if (r->health <= 0.0f) {
        RR_soundPlayLaterFreq(0.07f, RR_sfxPickCryKo(r->character), vol, pan, 0, priority, pitch);
        RR_sfxCopShoutStop(a, r);
    } else if (hard == 1) {
        RR_soundPlayLaterFreq(0.07f, RR_sfxPickCryHard(r->character), vol, pan, 0, priority, pitch);
        RR_sfxCopShoutStop(a, r);
    } else {
        RR_soundPlayLaterFreq(0.04f, RR_sfxPickCryLight(r->character), vol, pan, 0, priority, pitch);
    }
}

void RR_sfxPropStruck(Rider *r, Prop *p) {
    f32 vol;
    f32 pan;
    s32 priority;

    RR_riderSoundVolume(r, &vol, &pan, &priority);
    RR_soundPlay(RR_sfxPickSmack(), vol, pan, 0, priority);
    RR_soundPlayLater(0.4f, RR_sfxPickCryLight(0), vol, pan, 0, priority);
}

s32 RR_sfxBikeStruck(Rider *r, Bike *k) {
    f32 vol;
    f32 pan;
    s32 priority;

    RR_riderBikeSoundVolume(r, k, &vol, &pan, &priority);
    RR_soundPlay(0x136, vol, pan, 0, priority);
    return 1;
}

// A person hits something, by how hard.
void RR_sfxRiderImpact(Rider *r, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;

    if (hit > 50.0f && RR_racerSoundReady(r->racer->id, SFX_RIDER, 0.3f)) {
        RR_riderSoundVolume(r, &vol, &pan, &priority);
        if (hit < 200.0f) {
            RR_soundPlay(0x3A, vol * RR_clampF(hit * 0.001f, 0.8f, 1.0f), pan, 0, priority);
        } else if (hit < 600.0f) {
            RR_soundPlay(0x38, vol, pan, 0, priority);
            RR_soundPlayLater(0.07f, RR_sfxPickBlow(), vol, pan, 0, priority);
        } else {
            RR_soundPlay(0x39, vol, pan, 0, priority);
        }
    }
}

void RR_sfxWheelsLand(Bike *k, f32 hit) {
    u16 surface = k->obj[2].surface;
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;
    f32 v;

    if (hit > 300.0f && RR_racerSoundReady(k->racer->id, SFX_LAND, 0.2f)) {
        RR_bikeSoundVolume(k, &vol, &pan, &priority);
        v = vol * RR_clampF(hit * 0.000625f, 0.65f, 1.0f);
        if (surface == 13) {
            if (hit < 1600.0f) {
                id = 0x5A;
            } else {
                id = 0x61;
            }
        } else {
            id = RR_sfxPickLand();
        }
        RR_soundPlay(id, v, pan, 0, priority);
    }
}

void RR_sfxBikeHitGround(Bike *k, f32 hit) {
    u16 surface = k->obj[2].surface;
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;
    f32 v;

    if (hit > 500.0f && RR_racerSoundReady(k->racer->id, SFX_LAND, 0.2f)) {
        RR_bikeSoundVolume(k, &vol, &pan, &priority);
        if (surface == 13) {
            if (hit < 1600.0f) {
                id = 0x5A;
                v = vol * RR_clampF(hit * 0.000625f, 0.65f, 1.0f);
            } else {
                id = 0x61;
                v = vol;
            }
            RR_soundPlay(id, v, pan, 0, priority);
        } else if (hit < 1600.0f) {
            v = vol * RR_clampF(hit * 0.000625f, 0.65f, 1.0f);
            RR_soundPlay(RR_sfxPickCrash(), v, pan, 0, priority);
        } else {
            if (hit < 8000.0f) {
                RR_soundPlay(0x63, vol, pan, 0, priority);
            } else {
                RR_soundPlay(0x5D, vol, pan, 0, priority);
            }
        }
    }
}

// Two bikes bump into each other.
void RR_sfxBikesBump(Bike *a, Bike *b, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    if (hit > 200.0f && RR_racerSoundReady(a->racer->id, SFX_BIKES, 0.2f)) {
        RR_bikeBikeSoundVolume(a, b, &vol, &pan, &priority);
        if (hit < 600.0f) {
            RR_soundPlay(0x136, vol * RR_clampF(hit * 0.002f, 0.7f, 1.0f), pan, 0, priority);
        } else {
            if (hit < 2000.0f) {
                RR_soundPlay(RR_sfxPickCrash(), vol, pan, 0, priority);
            } else if (hit < 8000.0f) {
                RR_soundPlay(0x63, vol, pan, 0, priority);
            } else if (hit < 15000.0f) {
                RR_soundPlay(0x5D, vol, pan, 0, priority);
            } else {
                RR_soundPlay(0x5C, vol, pan, 0, priority);
            }
        }
    }
}

void RR_sfxCowHit(Bike *k, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    if (hit < 300.0f) {
        return;
    }
    id = RR_randI(100);
    if (id < 33) {
        id = 0x24;
    } else if (id < 66) {
        id = 0x25;
    } else {
        id = 0x26;
    }
    RR_bikeSoundVolume(k, &vol, &pan, &priority);
    RR_soundPlay(id, vol, pan, 0, priority);
}

void RR_sfxHorseHit(Bike *k, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    if (hit < 300.0f) {
        return;
    }
    id = RR_randI(100);
    if (id < 33) {
        id = 0x27;
    } else if (id < 66) {
        id = 0x28;
    } else {
        id = 0x29;
    }
    RR_bikeSoundVolume(k, &vol, &pan, &priority);
    RR_soundPlay(id, vol, pan, 0, priority);
}

s32 RR_sfxWheelJam(Bike *a, Bike *b) {
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    RR_bikeBikeSoundVolume(a, b, &vol, &pan, &priority);
    id = 0x15;
    if (g_frame_count & 1) {
        id = 0xCE;
    }
    RR_soundPlay(id, vol, pan, 0, priority);
    RR_soundPlayLater(0.1f, RR_sfxPickCryKo(b->racer->skin), vol, pan, 0, priority);
    return 1;
}

s32 RR_sfxBikeHitProp(Bike *k, Prop *p, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;

    if (RR_racerSoundReady(k->racer->id, SFX_PROP, 0.4f)) {
        RR_sfxCrash(k, hit);
        RR_bikeSoundVolume(k, &vol, &pan, &priority);
        RR_soundPlayLater(0.12f, RR_sfxPickCryLight(0), vol, pan, 0, priority);
        return 1;
    }
    return 0;
}

// A bike hits something, by how hard. 1 if there was a sound.
s32 RR_sfxCrash(Bike *k, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    if (hit > 300.0f && RR_racerSoundReady(k->racer->id, SFX_CRASH, 0.4f)) {
        RR_bikeSoundVolume(k, &vol, &pan, &priority);
        if (hit < 1500.0f) {
            RR_soundPlay(0x136, vol * RR_clampF(hit * 0.00066666666f, 0.7f, 1.0f), pan, 0, priority);
        } else if (hit < 8000.0f) {
            RR_soundPlay(0x63, vol * RR_clampF(hit * 0.000125f, 0.7f, 1.0f), pan, 0, priority);
        } else {
            if (hit < 15000.0f) {
                id = 0x5D;
            } else {
                id = 0x5C;
            }
            RR_soundPlay(id, vol, pan, 0, priority);
        }
        return 1;
    }
    return 0;
}

s32 RR_sfxCrashWall(Bike *k, f32 hit) {
    return RR_sfxCrash(k, hit);
}

s32 RR_sfxCrashScenery(Bike *k, f32 hit) {
    return RR_sfxCrash(k, hit);
}

// The tyres of a rolling bike, by surface. 1 while it's to be heard.
s32 RR_sfxRoll(Bike *k) {
    SfxSlot *slot = &g_sfx_slots[k->racer->id][SFX_ROLL];
    EngineSfx *e = s_engine_sfx[k->kind];
    u16 surface = k->obj[2].surface;
    f32 pitch;
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;
    f32 t;

    if (k->racer->view < 0) {
        return 0;
    }
    pitch = 0.0f;
    if (k->tumbling != 0 && k->airborne_timer < 0.12f) {
        switch (surface) {
            case 6:
            case 7:
            case 8:
            case 9:
            case 10:
            case 12:
            case 14:
                id = e->slide_offroad;
                break;
            case 11:
            default:
                pitch = -4.0f;
                id = e->slide;
                break;
            case 13:
                id = 0xC9;
                break;
        }
    } else if (k->state == 2) {
        switch (surface) {
            case 6:
            case 7:
            case 8:
            case 14:
                id = 0xE1;
                break;
            case 9:
            case 10:
            case 12:
                id = 0xDF;
                break;
            case 13:
                id = 0xC9;
                break;
            case 11:
            default:
                return 0;
        }
    } else {
        return 0;
    }
    RR_bikeSoundVolume(k, &vol, &pan, &priority);
    if (vol < 18.0f) {
        return 0;
    }
    t = RR_clampF(k->body.speed, 0.0f, 13.4109f) * 0.033333335f;
    vol *= t * 1.4f;
    t = RR_clampF(k->body.speed, 0.0f, 35.7624f) * 0.0125f;
    if (pitch == 0.0f) {
        pitch = t * 12.0f + -12.0f;
    }
    slot->frame = g_frame_count;
    if (id != slot->id) {
        MusHandleStop(slot->handle, 0);
        slot->handle = -1;
    }
    if (slot->handle == -1 || !MusHandleAsk(slot->handle)) {
        slot->handle = RR_soundPlay(id, vol, pan, 0, priority);
        slot->id = id;
        slot->time = g_clock;
    } else {
        MusHandleSetVolume(slot->handle, vol);
        MusHandleSetFreqOffset(slot->handle, pitch);
    }
    return 1;
}

// The engine of a player's bike: the starting sound, then idling, pulling or coasting.
s32 RR_sfxEngine(Bike *k) {
    SfxSlot *slot = &g_sfx_slots[k->racer->id][SFX_ENGINE];
    EngineSfx *e = s_engine_sfx[k->kind];
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;
    f32 pitch;

    if (k->tumbling != 0) {
        return 0;
    }
    RR_bikeSoundVolume(k, &vol, &pan, &priority);
    if (slot->handle == -1 && g_state_time < 1.0f) {
        vol *= e->start_vol;
        slot->handle = RR_soundPlay(e->start, vol, pan, 0, priority);
        slot->id = e->start;
        slot->time = g_clock;
        slot->frame = g_frame_count;
    }
    if (slot->id == e->start) {
        if (s_engine_start_length < g_clock - slot->time && slot->id == 0xF1) {
            MusHandleStop(slot->handle, 0);
            slot->handle = -1;
        }
        if (slot->handle != -1 && MusHandleAsk(slot->handle)) {
            slot->frame = g_frame_count;
            return 1;
        }
        slot->handle = -1;
    }
    if (k->rpm - e->rpm_margin < k->desired_rpm && k->desired_rpm > 1010.0f) {
        vol *= RR_clampF((k->desired_rpm - k->avg_rpm) / ((k->params.max_rpm - 1000.0f) * e->accel_range), 0.0f, 1.0f)
            * (e->accel_vol_max - e->accel_vol_min) + e->accel_vol_min;
        pitch = e->accel_pitch_min + (e->accel_pitch_max - e->accel_pitch_min)
            * (RR_clampF(k->avg_rpm - 1000.0f, 0.0f, k->params.max_rpm) / k->params.max_rpm);
        id = e->accel;
    } else if (k->rpm <= e->rpm_margin + 1000.0f && e->idle_vol > 0.0f) {
        vol *= e->idle_vol;
        pitch = 0.0f;
        id = e->idle;
    } else {
        vol *= e->coast_vol;
        pitch = e->coast_pitch_min + (e->coast_pitch_max - e->coast_pitch_min)
            * (RR_clampF(k->avg_rpm - 1000.0f, 0.0f, k->params.max_rpm) / k->params.max_rpm);
        id = e->coast;
    }
    if (id != slot->id) {
        MusHandleStop(slot->handle, 0);
        slot->handle = -1;
    }
    if (slot->handle == -1 || !MusHandleAsk(slot->handle)) {
        slot->handle = RR_soundPlay(id, vol, pan, 0, priority);
        slot->id = id;
        slot->time = g_clock;
    }
    MusHandleSetVolume(slot->handle, vol);
    MusHandleSetFreqOffset(slot->handle, pitch);
    slot->frame = g_frame_count;
    return 1;
}

// Tyres skidding, by the worse of the two wheels. 1 while it's to be heard.
s32 RR_sfxSkid(Bike *k) {
    SfxSlot *slot = &g_sfx_slots[k->racer->id][SFX_SKID];
    f32 vol;
    f32 pan;
    s32 priority;

    if (k->racer->view < 0 && k->wheel[0].sliding_fract < 0.9f && k->wheel[1].sliding_fract < 0.9f) {
        return 0;
    }
    if (k->tumbling != 0) {
        return 0;
    }
    RR_bikeSoundVolume(k, &vol, &pan, &priority);
    vol *= RR_maxF(k->wheel[0].sliding_fract, k->wheel[1].sliding_fract) * 0.8f;
    if (vol < 18.0f) {
        return 0;
    }
    slot->frame = g_frame_count;
    if (slot->handle == -1 || !MusHandleAsk(slot->handle)) {
        slot->handle = RR_soundPlay(0x137, vol, pan, 0, priority);
        slot->time = g_clock;
    } else {
        MusHandleSetVolume(slot->handle, vol);
    }
    return 1;
}

// A police bike's siren. There is one for all of them: the loudest.
void RR_sfxSiren(Bike *k) {
    SfxSlot *slot = &g_sfx_slots[0][SFX_SIREN];
    f32 vol;
    f32 pan;
    s32 priority;

    if (k->kind >= 0x1B && k->kind <= 0x1F) {
        RR_bikeSoundVolume(k, &vol, &pan, &priority);
        priority = 100;
        if (k->racer->is_cpu == 0) {
            if (s_player_shout_time < g_clock - 5.0f) {
                return;
            }
            vol *= 0.7f;
        } else {
            vol = (vol - 24.64f) * 1.3f;
        }
        if (vol > 18.0f && (slot->frame != g_frame_count || s_siren_volume < vol)) {
            if (slot->handle == -1 || !MusHandleAsk(slot->handle)) {
                slot->handle = RR_soundPlay(0x49, vol, pan, 0, priority);
                slot->time = g_clock;
            } else {
                MusHandleSetVolume(slot->handle, vol);
            }
            slot->frame = g_frame_count;
            s_siren_volume = vol;
        }
    }
}

// What a policeman shouts when he's close to the racer he's after, at most every 20 seconds and
// never the same twice in a row.
void RR_sfxCopShout(Bike *k) {
    SfxSlot *slot = &g_sfx_slots[0][SFX_COP];
    Racer *racer = k->racer;
    f32 dt;
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    if (k->kind >= 0x1B && k->kind <= 0x1F) {
        dt = g_clock - slot->time;
        if (dt > -80000.0f && dt < 20.0f) {
            return;
        }
        if (racer->cpu->near_target == NULL) {
            return;
        }
        if (RR_vec2Distance((Vec2f *)&racer->cpu->near_target->bike->body.pos, (Vec2f *)&k->body.pos) > 3.0f) {
            return;
        }
        RR_bikeSoundVolume(k, &vol, &pan, &priority);
        priority = 100;
        if (vol < 18.0f) {
            return;
        }
        vol *= 1.3;
        do {
            id = RR_sfxPickCopShout(racer->skin);
            if (id == -1) {
                slot->time = g_clock;
                return;
            }
        } while (id == slot->id);
        slot->handle = RR_soundPlay(id, vol, pan, 0, priority);
        slot->id = id;
        slot->time = g_clock;
    }
}

// Cuts a policeman's shout short when he's hit.
void RR_sfxCopShoutStop(Rider *a, Rider *r) {
    if (r->character >= 0x28 && r->character <= 0x2C && a->racer->is_cpu == 0 && g_sfx_slots[0][SFX_COP].handle != -1) {
        MusHandleStop(g_sfx_slots[0][SFX_COP].handle, 0);
    }
}

s32 RR_sfxScrape(Bike *k) {
    SfxSlot *slot = &g_sfx_slots[k->racer->id][SFX_SCRAPE];
    EngineSfx *e = s_engine_sfx[k->kind];
    f32 vol;
    f32 pan;
    s32 priority;

    if (k->tumbling != 0) {
        return 0;
    }
    RR_bikeSoundVolume(k, &vol, &pan, &priority);
    if (vol < 18.0f) {
        return 0;
    }
    slot->frame = g_frame_count;
    if (slot->handle == -1 || !MusHandleAsk(slot->handle)) {
        slot->handle = RR_soundPlay(e->scrape, vol, pan, 0, priority);
        slot->time = g_clock;
    } else {
        MusHandleSetVolume(slot->handle, vol);
    }
    return 1;
}

// A vehicle's engine, with its pitch by how fast it comes closer to the first player, and a
// second sound when it comes near. 1 while it's to be heard.
s32 RR_sfxTraffic(Traffic *v) {
    Vec2f vel;
    Vec2f pos;
    f32 vol;
    f32 pan;
    s32 priority;
    f32 pitch;
    s32 id;
    s32 pass;
    s32 low;

    RR_trafficSoundVolume(v, &vol, &pan, &priority);
    if (vol < 18.0f) {
        if (v->engine_sound != -1) {
            MusHandleStop(v->engine_sound, 0);
            v->engine_sound = -1;
        }
        return 0;
    }
    id = 0;
    switch (v->kind) {
        case 1:
            switch (v->number % 3) {
                case 0:
                    id = 0xC6;
                    break;
                case 1:
                    id = 0xC7;
                    break;
                case 2:
                default:
                    id = 0xC8;
                    break;
            }
            vol = vol * RR_clampF(v->body.speed / 30.0f, 0.0f, 1.0f) * 0.85f;
            break;
        case 2:
            vol = vol * RR_clampF(v->body.speed / 30.0f, 0.0f, 1.0f) * 0.85f;
            id = 0xEE;
            break;
        case 3:
            vol = vol * RR_clampF(v->body.speed / 30.0f, 0.0f, 1.0f);
            id = 0xD1;
            break;
        case 4:
            if (v->drive_mode == 2) {
                vol = (vol - 24.64f) * 1.3f;
                id = 0x48;
            } else {
                vol = vol * RR_clampF(v->body.speed / 30.0f, 0.0f, 1.0f) * 0.85f;
                id = 0xC6;
            }
            break;
        case 5:
            id = 0x4A;
            if (v->number & 7) {
                vol = vol * RR_clampF(v->body.speed / 30.0f, 0.0f, 1.0f);
                id = 0xEE;
            }
            break;
    }
    RR_vec2Sub((Vec2f *)&v->body.vel, (Vec2f *)&g_racers[0].bike->body.vel, &vel);
    RR_vec2Sub((Vec2f *)&v->body.pos, (Vec2f *)&g_racers[0].bike->body.pos, &pos);
    pitch = RR_clampF(RR_vec2Along(&pos, &vel) * -4.0f * 0.0029585799f, -11.99f, 11.99f);
    if (vol < 18.0f) {
        if (v->engine_sound != -1) {
            MusHandleStop(v->engine_sound, 0);
            v->engine_sound = -1;
        }
        return 0;
    }
    if (pos.x * pos.x + pos.y * pos.y < v->pass_dist_sq) {
        switch (v->kind) {
            case 1:
                pass = 0xC3;
                if (g_frame_count & 1) {
                    pass = 0xCC;
                }
                break;
            case 2:
                pass = 0xCB;
                if (g_frame_count & 1) {
                    pass = 0xC3;
                }
                break;
            case 3:
                pass = 0xD0;
                break;
            case 4:
            case 5:
            default:
                pass = -1;
                break;
        }
        if (pass != -1) {
            low = 0;
            if (v->number & 1) {
                low = -3;
            }
            RR_soundPlayFreq(pass, 128.0f, pan, 0, priority, low);
        }
        v->pass_dist_sq = -1.0f;
    }
    if (id != v->engine_sound_id) {
        MusHandleStop(v->engine_sound, 0);
    }
    if (v->engine_sound == -1 || !MusHandleAsk(v->engine_sound)) {
        v->engine_sound = RR_soundPlay(id, vol, pan, 0, priority);
        v->engine_sound_id = id;
    } else {
        MusHandleSetVolume(v->engine_sound, vol);
        MusHandleSetFreqOffset(v->engine_sound, pitch);
    }
    return 1;
}

void RR_sfxRaceWon(void) {
    RR_soundPlayLater(1.0f, 0xE2, 242, 128, 0, -1);
}

void RR_sfxRaceQualified(void) {
    RR_soundPlayLater(1.0f, 0xE5, 242, 128, 0, -1);
}

void RR_sfxRaceLost(void) {
    if (g_frame_count & 1) {
        RR_soundPlayLater(1.0f, 0xE3, 242, 128, 0, -1);
    } else {
        RR_soundPlayLater(1.0f, 0xE4, 242, 128, 0, -1);
    }
}

void RR_sfxBusted(s32 kind) {
    RR_soundPlayLater(0.75f, RR_sfxPickBusted(kind), 242, 128, 0, -1);
}

void RR_sfxWrecked(void) {
    RR_soundPlayLater(0.75f, RR_sfxPickWrecked(), 242, 128, 0, -1);
}

void RR_sfxGameOver(void) {
    RR_soundPlayLater(0.75f, 0x124, 242, 128, 0, -1);
}

void func_800580FC(void) {
    RR_soundPlay(0xE8, 245.0f, 128.0f, 0, -1);
}

void func_8005812C(void) {
    RR_soundPlay(0xEA, 245.0f, 128.0f, 0, -1);
}

void func_8005815C(void) {
    RR_soundPlay(0xEC, 245.0f, 128.0f, 0, -1);
}

void RR_sfxStatBatteries(void) {
    s32 kind;

    RR_soundPlay(RR_sfxPickSmack(), 166.4f, 128.0f, 0, -1);
    kind = 30;
    if (g_frame_count & 1) {
        kind = 20;
    }
    RR_soundPlayLater(0.2f, RR_sfxPickCryHard(kind), 166, 128, 0, -1);
}

void RR_sfxStatAccidents(void) {
    s32 kind = 0;

    if (!(g_frame_count & 1)) {
        kind = 10;
    }
    RR_soundPlay(RR_sfxPickCryKo(kind), 166.4f, 128.0f, 0, -1);
    RR_soundPlayLater(0.4f, 0x5C, 166, 128, 0, -1);
}

void RR_sfxStatHitAndRuns(void) {
    s32 id = RR_sfxPickCryLight(0);

    RR_soundPlay(0x63, 166.4f, 128.0f, 0, -1);
    RR_soundPlayLater(0.2f, id, 166, 128, 0, -1);
}

void RR_sfxStatResisted(void) {
    s32 id = 0x12B;

    if (g_frame_count & 1) {
        id = 0x45;
    }
    RR_soundPlay(id, 166.4f, 128.0f, 0, -1);
}

void RR_sfxStatAssaulted(void) {
    RR_sfxStatBatteries();
}

void RR_sfxStatMostWanted(void) {
    s32 odd = g_frame_count & 1;
    s32 id = 0x132;
    s32 kind;

    if (odd) {
        id = 0x47;
    }
    RR_soundPlay(id, 166.4f, 128.0f, 0, -1);
    RR_soundPlayLater(0.55f, -1, 166, 128, 0, -1);
    RR_soundPlayLater(0.6f, RR_sfxPickSmack(), 166, 128, 0, -1);
    kind = 30;
    if (odd) {
        kind = 20;
    }
    RR_soundPlayLater(0.8f, RR_sfxPickCryKo(kind), 166, 128, 0, -1);
}

void RR_sfxStatPunchingBag(void) {
    RR_soundPlay(RR_sfxPickSmack(), 166.4f, 128.0f, 0, -1);
    RR_soundPlayLater(0.4f, RR_sfxPickSmack(), 166, 128, 0, -1);
    RR_soundPlayLater(0.6f, RR_sfxPickSmack(), 166, 128, 0, -1);
}

void RR_sfxStatWeapons(void) {
    RR_sfxNotice();
}

void RR_sfxStatCageRattler(void) {
    RR_soundPlay(0xB1, 166.4f, 128.0f, 0, -1);
}

void RR_sfxStatLightningRod(void) {
    s32 kind;

    RR_soundPlay(RR_sfxPickZap(), 166.4f, 128.0f, 0, -1);
    kind = 30;
    if (g_frame_count & 1) {
        kind = 20;
    }
    RR_soundPlayLater(0.2f, RR_sfxPickCryHard(kind), 166, 128, 0, -1);
}

s32 RR_soundStopAll(s32 speed) {
    MusStop(3, speed);
    return 1;
}

s32 RR_soundStopSongs(s32 speed) {
    MusStop(2, speed);
    return 1;
}

s32 RR_soundStopEffects(s32 speed) {
    MusStop(1, speed);
    return 1;
}
