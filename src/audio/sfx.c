// Sound effects of the race: what to play when something happens, and the loops that follow a
// racer or a vehicle (0x80056000 - 0x800585F4). The helpers that pick a sound at random, work out
// the volume from the distance and start it are in the next file (0x80058600 on).
#include "common.h"
#include "audio/music_library.h"
#include "ai/racer.h"
#include "audio/sfx.h"
#include "audio/sound.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "race/race_load.h"

static f32 s_player_shout_time = 0.0f;      // when RR_sfxPlayerCopShout last played
static f32 s_engine_start_length = 1.2f;    // how long an engine's starting sound lasts
static f32 s_siren_volume;

void RR_sfxCopShoutStop(Rider *attacker, Rider *rider);

// The sound when a player picks the next weapon (WEAPON_...): one each for bare hands, heavy, electric and chain
// weapons, and one for all others. Always loud and in the middle.
void RR_sfxWeaponSelect(s32 weapon) {
    s32 id;

    switch (weapon) {
        case WEAPON_HANDS:
            id = SOUND_SELECT_HANDS;
            break;
        case WEAPON_HAMMER:
        case WEAPON_PIPE_WRENCH:
        case WEAPON_BANANA:
            id = SOUND_SELECT_HEAVY;
            break;
        case WEAPON_CATTLE_PROD:
        case WEAPON_TAZER:
            id = SOUND_SELECT_ELECTRIC;
            break;
        case WEAPON_NUNCHAKU:
        case WEAPON_CHAIN:
            id = SOUND_SELECT_CHAIN;
            break;
        default:
            id = SOUND_SELECT_CLUB;
            break;
    }
    if (id != 0) {
        RR_soundPlay(id, 128.0f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
    }
}

// A player who is a cop shouts, at most every 3 seconds: a random shout of his voice, 1.3 times as loud as his other
// sounds. Its time also lets his siren be heard for 5 seconds (RR_sfxSiren).
void RR_sfxPlayerCopShout(Rider *rider) {
    f32 vol;
    f32 pan;
    s32 priority;

    if (g_clock - 3.0f < s_player_shout_time) {
        return;
    }
    s_player_shout_time = g_clock;
    RR_riderSoundVolume(rider, &vol, &pan, &priority);
    priority = SOUND_PRIORITY_COP;
    if (vol < SOUND_VOLUME_MIN) {
        return;
    }
    vol *= 1.3;
    RR_soundPlay(RR_sfxPickCopShout(rider->character), vol, pan, 0, priority);
}

// A rider gets a weapon: a sound by how he got it (WEAPON_GET_...: found, stolen), at his volume.
void RR_sfxWeaponGet(s32 kind, Rider *rider) {
    f32 vol;
    f32 pan;
    s32 priority;

    RR_riderSoundVolume(rider, &vol, &pan, &priority);
    switch (kind) {
        case WEAPON_GET_FOUND:
        default:
            kind = SOUND_NOTICE;
            break;
        case WEAPON_GET_UNUSED:
            kind = SOUND_WEAPON_GET_UNUSED;
            break;
        case WEAPON_GET_STOLEN:
            kind = SOUND_WEAPON_STOLEN;
            break;
    }
    RR_soundPlay(kind, vol, pan, 0, priority);
}

// A short notice in the menus: a cheat switched on, controller pak trouble. Loud and in the middle.
void RR_sfxNotice(void) {
    RR_soundPlay(SOUND_NOTICE, 128.0f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
}

// The swing of a rider's attack move, whether it hits or not: by the move, and for a plain weapon by the weapon.
// Punches, kicks and taunts make none; the light weapons are a little quieter than the banana.
void RR_sfxAttackSwing(Rider *rider) {
    AttackMove *move = rider->move;
    s32 id;
    f32 vol;
    f32 pan;
    s32 priority;

    RR_riderSoundVolume(rider, &vol, &pan, &priority);
    id = SOUND_NONE;
    switch (move->id) {
        case ATTACK_MOVE_WEAPON:
        case ATTACK_MOVE_WEAPON_BACK:
            if (rider->weapon == WEAPON_HAMMER || rider->weapon == WEAPON_PIPE_WRENCH) {
                id = SOUND_SWING_HEAVY;
            } else if (rider->weapon == WEAPON_SPIKED_CLUB) {
                id = SOUND_SWING_SPIKED_CLUB;
            } else if (rider->weapon != WEAPON_BANANA) {
                id = RR_sfxPickSwing();
                vol *= 0.9f;
            } else {
                id = RR_sfxPickSwing();
            }
            break;
        case ATTACK_MOVE_NUNCHAKU:
        case ATTACK_MOVE_NUNCHAKU_BACK:
        case ATTACK_MOVE_CHAIN:
        case ATTACK_MOVE_CHAIN_BACK:
            id = SOUND_CHAIN_SWING;
            break;
        case ATTACK_MOVE_CATTLE_PROD:
        case ATTACK_MOVE_CATTLE_PROD_BACK:
        case ATTACK_MOVE_TAZER:
        case ATTACK_MOVE_TAZER_BACK:
            id = RR_sfxPickZap();
            break;
        case ATTACK_MOVE_MACE_SPRAY:
        case ATTACK_MOVE_MACE_SPRAY_BACK:
            id = RR_sfxPickSpray();
            break;
        case ATTACK_MOVE_PUNCH_TAP:
        case ATTACK_MOVE_BACKHAND_TAP:
        case ATTACK_MOVE_PUNCH:
        case ATTACK_MOVE_BACKHAND:
        case ATTACK_MOVE_KICK_TAP:
        case ATTACK_MOVE_KICK:
        case ATTACK_MOVE_WHEEL_JAM:
        case ATTACK_MOVE_TAUNT_1:
        case ATTACK_MOVE_TAUNT_2:
        case ATTACK_MOVE_TAUNT_3:
        case ATTACK_MOVE_TAUNT_4:
            break;
        default:
            id = RR_sfxPickSwing();
            break;
    }
    if (id != SOUND_NONE) {
        RR_soundPlay(id, vol, pan, 0, priority);
    }
}

// rider is hit by attacker: the blow, then a cry a moment later.
// The cry goes by how bad it is: light for a tapped punch or backhand, hard for all other moves, the last one when he
// has no health left. Racers with an odd number cry 3 semitones lower. The hard ones also cut a policeman's shout
// short.
void RR_sfxRiderStruck(Rider *attacker, Rider *rider) {
    AttackMove *move = attacker->move;
    s32 hard;
    f32 pitch;
    f32 vol;
    f32 pan;
    s32 priority;

    RR_riderRiderSoundVolume(attacker, rider, &vol, &pan, &priority);
    if (move->id == ATTACK_MOVE_PUNCH_TAP) {
        RR_soundPlay(RR_sfxPickBlow(), vol, pan, 0, priority);
        hard = 0;
    } else if (move->id == ATTACK_MOVE_BACKHAND_TAP) {
        RR_soundPlay(RR_sfxPickBlow(), vol, pan, 0, priority);
        hard = 0;
    } else {
        RR_soundPlay(RR_sfxPickBlow(), vol, pan, 0, priority);
        hard = 1;
    }
    pitch = 0.0f;
    if (rider->racer->id & 1) {
        pitch = -3.0f;
    }
    if (rider->health <= 0.0f) {
        RR_soundPlayLaterFreq(0.07f, RR_sfxPickCryKo(rider->character), vol, pan, 0, priority, pitch);
        RR_sfxCopShoutStop(attacker, rider);
    } else if (hard == 1) {
        RR_soundPlayLaterFreq(0.07f, RR_sfxPickCryHard(rider->character), vol, pan, 0, priority, pitch);
        RR_sfxCopShoutStop(attacker, rider);
    } else {
        RR_soundPlayLaterFreq(0.04f, RR_sfxPickCryLight(rider->character), vol, pan, 0, priority, pitch);
    }
}

// A blow lands on a prop (a pedestrian): a smack, and a light cry 0.4 s later, at the rider's volume.
// UNUSED: prop (never read).
void RR_sfxPropStruck(Rider *rider, Prop *prop) {
    f32 vol;
    f32 pan;
    s32 priority;

    RR_riderSoundVolume(rider, &vol, &pan, &priority);
    RR_soundPlay(RR_sfxPickSmack(), vol, pan, 0, priority);
    RR_soundPlayLater(0.4f, RR_sfxPickCryLight(SKIN_SPORT_MALE_FIRST), vol, pan, 0, priority);
}

// A rider's blow lands on a bike: a light crash. Always returns 1.
s32 RR_sfxBikeStruck(Rider *rider, Bike *bike) {
    f32 vol;
    f32 pan;
    s32 priority;

    RR_riderBikeSoundVolume(rider, bike, &vol, &pan, &priority);
    RR_soundPlay(SOUND_CRASH_1, vol, pan, 0, priority);
    return 1;
}

// A person hits the ground or something else, by how hard (hit): nothing up to 50, then one of three thuds (from 200
// and 600 on), the middle one with a blow behind it. At most every 0.3 s for each racer. See ORIGINAL BUG below.
void RR_sfxRiderImpact(Rider *rider, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;

    if (hit > 50.0f && RR_racerSoundReady(rider->racer->id, SFX_RIDER, 0.3f)) {
        RR_riderSoundVolume(rider, &vol, &pan, &priority);
        if (hit < 200.0f) {
            // ORIGINAL BUG (likely): hit is below 200 here, so hit * 0.001 is always raised to 0.8 and all light thuds
            // are equally loud. A larger factor (0.005 would reach 1 at 200) was probably meant.
            RR_soundPlay(SOUND_BODY_HIT_LIGHT, vol * RR_clampF(hit * 0.001f, 0.8f, 1.0f), pan, 0, priority);
        } else if (hit < 600.0f) {
            RR_soundPlay(SOUND_BODY_HIT_MEDIUM, vol, pan, 0, priority);
            RR_soundPlayLater(0.07f, RR_sfxPickBlow(), vol, pan, 0, priority);
        } else {
            RR_soundPlay(SOUND_BODY_HIT_HARD, vol, pan, 0, priority);
        }
    }
}

// The wheels come down on the ground, by how hard (hit): nothing up to 300, then louder from 0.65 to full at 1600. A
// landing sound at random, on water a splash of its own, a bigger one from 1600 on. At most every 0.2 s for each
// racer.
void RR_sfxWheelsLand(Bike *bike, f32 hit) {
    u16 surface = bike->obj[BIKE_POINT_BODY].surface;
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;
    f32 hit_vol;

    if (hit > 300.0f && RR_racerSoundReady(bike->racer->id, SFX_LAND, 0.2f)) {
        RR_bikeSoundVolume(bike, &vol, &pan, &priority);
        hit_vol = vol * RR_clampF(hit * 0.000625f, 0.65f, 1.0f);
        if (surface == SURFACE_WATER) {
            if (hit < 1600.0f) {
                id = SOUND_WATER_LAND;
            } else {
                id = SOUND_WATER_CRASH;
            }
        } else {
            id = RR_sfxPickLand();
        }
        RR_soundPlay(id, hit_vol, pan, 0, priority);
    }
}

// The body of the bike hits the ground, by how hard (hit): nothing up to 500, a random crash that gets louder up to
// 1600, then a big one, and a bigger one from 8000 on. On water a splash. At most every 0.2 s for each racer, together
// with RR_sfxWheelsLand.
void RR_sfxBikeHitGround(Bike *bike, f32 hit) {
    u16 surface = bike->obj[BIKE_POINT_BODY].surface;
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;
    f32 hit_vol;

    if (hit > 500.0f && RR_racerSoundReady(bike->racer->id, SFX_LAND, 0.2f)) {
        RR_bikeSoundVolume(bike, &vol, &pan, &priority);
        if (surface == SURFACE_WATER) {
            if (hit < 1600.0f) {
                id = SOUND_WATER_LAND;
                hit_vol = vol * RR_clampF(hit * 0.000625f, 0.65f, 1.0f);
            } else {
                id = SOUND_WATER_CRASH;
                hit_vol = vol;
            }
            RR_soundPlay(id, hit_vol, pan, 0, priority);
        } else if (hit < 1600.0f) {
            hit_vol = vol * RR_clampF(hit * 0.000625f, 0.65f, 1.0f);
            RR_soundPlay(RR_sfxPickCrash(), hit_vol, pan, 0, priority);
        } else {
            if (hit < 8000.0f) {
                RR_soundPlay(SOUND_CRASH_2, vol, pan, 0, priority);
            } else {
                RR_soundPlay(SOUND_CRASH_3, vol, pan, 0, priority);
            }
        }
    }
}

// Two bikes bump into each other, by how hard (hit): nothing up to 200, then a light crash, and heavier ones from 600,
// 2000, 8000 and 15000 on. At most every 0.2 s for a's racer.
void RR_sfxBikesBump(Bike *a, Bike *b, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;
    // UNUSED: id
    s32 id;

    if (hit > 200.0f && RR_racerSoundReady(a->racer->id, SFX_BIKES, 0.2f)) {
        RR_bikeBikeSoundVolume(a, b, &vol, &pan, &priority);
        if (hit < 600.0f) {
            RR_soundPlay(SOUND_CRASH_1, vol * RR_clampF(hit * 0.002f, 0.7f, 1.0f), pan, 0, priority);
        } else {
            if (hit < 2000.0f) {
                RR_soundPlay(RR_sfxPickCrash(), vol, pan, 0, priority);
            } else if (hit < 8000.0f) {
                RR_soundPlay(SOUND_CRASH_2, vol, pan, 0, priority);
            } else if (hit < 15000.0f) {
                RR_soundPlay(SOUND_CRASH_3, vol, pan, 0, priority);
            } else {
                RR_soundPlay(SOUND_CRASH_4, vol, pan, 0, priority);
            }
        }
    }
}

// A bike runs into a cow: one of three moos at random, at the bike's volume. Nothing when hit (how hard) is below 300.
void RR_sfxCowHit(Bike *bike, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    if (hit < 300.0f) {
        return;
    }
    id = RR_randI(100);
    if (id < 33) {
        id = SOUND_COW_1;
    } else if (id < 66) {
        id = SOUND_COW_2;
    } else {
        id = SOUND_COW_3;
    }
    RR_bikeSoundVolume(bike, &vol, &pan, &priority);
    RR_soundPlay(id, vol, pan, 0, priority);
}

// A bike runs into a horse: one of three neighs at random, at the bike's volume. Nothing when hit (how hard) is below
// 300.
void RR_sfxHorseHit(Bike *bike, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    if (hit < 300.0f) {
        return;
    }
    id = RR_randI(100);
    if (id < 33) {
        id = SOUND_HORSE_1;
    } else if (id < 66) {
        id = SOUND_HORSE_2;
    } else {
        id = SOUND_HORSE_3;
    }
    RR_bikeSoundVolume(bike, &vol, &pan, &priority);
    RR_soundPlay(id, vol, pan, 0, priority);
}

// a puts a weapon into b's front wheel: one of two sounds, by even and odd frames, and b's cry 0.1 s later. Always
// returns 1.
s32 RR_sfxWheelJam(Bike *a, Bike *b) {
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    RR_bikeBikeSoundVolume(a, b, &vol, &pan, &priority);
    id = SOUND_WHEEL_JAM_1;
    if (g_frame_count & 1) {
        id = SOUND_WHEEL_JAM_2;
    }
    RR_soundPlay(id, vol, pan, 0, priority);
    RR_soundPlayLater(0.1f, RR_sfxPickCryKo(b->racer->skin), vol, pan, 0, priority);
    return 1;
}

// A bike runs into a prop (a pedestrian): a crash by how hard (hit), and a light cry 0.12 s later. At most every 0.4 s
// for each racer. Returns 1 if there was a sound, else 0.
// UNUSED: prop (never read).
s32 RR_sfxBikeHitProp(Bike *bike, Prop *prop, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;

    if (RR_racerSoundReady(bike->racer->id, SFX_PROP, 0.4f)) {
        RR_sfxCrash(bike, hit);
        RR_bikeSoundVolume(bike, &vol, &pan, &priority);
        RR_soundPlayLater(0.12f, RR_sfxPickCryLight(SKIN_SPORT_MALE_FIRST), vol, pan, 0, priority);
        return 1;
    }
    return 0;
}

// A bike hits something, by how hard (hit): nothing up to 300, then one of four crashes (from 1500, 8000 and 15000
// on), the first two louder the harder it is. At most every 0.4 s for each racer. Returns 1 if there was a sound, else
// 0.
s32 RR_sfxCrash(Bike *bike, f32 hit) {
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    if (hit > 300.0f && RR_racerSoundReady(bike->racer->id, SFX_CRASH, 0.4f)) {
        RR_bikeSoundVolume(bike, &vol, &pan, &priority);
        if (hit < 1500.0f) {
            RR_soundPlay(SOUND_CRASH_1, vol * RR_clampF(hit * 0.00066666666f, 0.7f, 1.0f), pan, 0, priority);
        } else if (hit < 8000.0f) {
            RR_soundPlay(SOUND_CRASH_2, vol * RR_clampF(hit * 0.000125f, 0.7f, 1.0f), pan, 0, priority);
        } else {
            if (hit < 15000.0f) {
                id = SOUND_CRASH_3;
            } else {
                id = SOUND_CRASH_4;
            }
            RR_soundPlay(id, vol, pan, 0, priority);
        }
        return 1;
    }
    return 0;
}

// A bike hits a wall: sounds like any crash (RR_sfxCrash, same result).
s32 RR_sfxCrashWall(Bike *bike, f32 hit) {
    return RR_sfxCrash(bike, hit);
}

// A bike hits something at the roadside: sounds like any crash (RR_sfxCrash, same result).
s32 RR_sfxCrashScenery(Bike *bike, f32 hit) {
    return RR_sfxCrash(bike, hit);
}

// The tyres of a player's rolling bike, or its body sliding when it has fallen, by the surface; each frame
// (RR_bikeSoundsUpdate).
// Riding on the road or on rock makes no sound. It gets louder up to 13.4 m/s (30 mph) and higher up to 35.8 (80 mph).
// The sound in the racer's slot goes on, or is started again when it has ended or the surface has changed. Returns 1
// while it's to be heard, else 0.
s32 RR_sfxRoll(Bike *bike) {
    SfxSlot *slot = &g_sfx_slots[bike->racer->id][SFX_ROLL];
    EngineSfx *engine = g_engine_sfx[bike->kind];
    u16 surface = bike->obj[BIKE_POINT_BODY].surface;
    f32 pitch;
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;
    f32 speed_share;

    if (bike->racer->view < 0) {
        return 0;
    }
    pitch = 0.0f;
    // the sound: a fallen bike on the ground, then a riding one
    if (bike->tumbling != 0 && bike->airborne_timer < 0.12f) {
        switch (surface) {
            case SURFACE_SHOULDER_DIRT:
            case SURFACE_SHOULDER_GRASS:
            case SURFACE_SHOULDER_ROCK:
            case SURFACE_DIRT:
            case SURFACE_GRASS:
            case SURFACE_TREES:
            case SURFACE_DIRT_ROAD:
                id = engine->slide_offroad;
                break;
            case SURFACE_ROCK:
            default:
                pitch = -4.0f;
                id = engine->slide;
                break;
            case SURFACE_WATER:
                id = SOUND_ROLL_WATER;
                break;
        }
    } else if (bike->state == BIKE_STATE_RIDING) {
        switch (surface) {
            case SURFACE_SHOULDER_DIRT:
            case SURFACE_SHOULDER_GRASS:
            case SURFACE_SHOULDER_ROCK:
            case SURFACE_DIRT_ROAD:
                id = SOUND_ROLL_DIRT;
                break;
            case SURFACE_DIRT:
            case SURFACE_GRASS:
            case SURFACE_TREES:
                id = SOUND_ROLL_GRASS;
                break;
            case SURFACE_WATER:
                id = SOUND_ROLL_WATER;
                break;
            case SURFACE_ROCK:
            default:
                return 0;
        }
    } else {
        return 0;
    }
    RR_bikeSoundVolume(bike, &vol, &pan, &priority);
    if (vol < SOUND_VOLUME_MIN) {
        return 0;
    }
    // louder up to 13.4 (30 mph), higher up to 35.8 (80 mph)
    speed_share = RR_clampF(bike->body.speed, 0.0f, 13.4109f) * 0.033333335f;
    vol *= speed_share * 1.4f;
    speed_share = RR_clampF(bike->body.speed, 0.0f, 35.7624f) * 0.0125f;
    if (pitch == 0.0f) {
        pitch = speed_share * 12.0f + -12.0f;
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

// The engine of a player's bike, each frame: the starting sound in the first second of the race, then idling, pulling
// or coasting.
// Pulling while the wanted rpm are above the engine's (less rpm_margin): louder the more is wanted, higher with the
// average rpm. Idling near 1000 rpm if the engine has such a sound, else coasting. The sound in the racer's slot is
// changed when the kind changes and started again when it has ended. Returns 0 while the bike tumbles (it then stops),
// else 1.
s32 RR_sfxEngine(Bike *bike) {
    SfxSlot *slot = &g_sfx_slots[bike->racer->id][SFX_ENGINE];
    EngineSfx *engine = g_engine_sfx[bike->kind];
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;
    f32 pitch;

    if (bike->tumbling != 0) {
        return 0;
    }
    RR_bikeSoundVolume(bike, &vol, &pan, &priority);
    // the engine starts in the first second
    if (slot->handle == -1 && g_state_time < 1.0f) {
        vol *= engine->start_vol;
        slot->handle = RR_soundPlay(engine->start, vol, pan, 0, priority);
        slot->id = engine->start;
        slot->time = g_clock;
        slot->frame = g_frame_count;
    }
    if (slot->id == engine->start) {
        // this one start sound is cut off, the others play to their end
        if (s_engine_start_length < g_clock - slot->time && slot->id == SOUND_ENGINE_1_START) {
            MusHandleStop(slot->handle, 0);
            slot->handle = -1;
        }
        if (slot->handle != -1 && MusHandleAsk(slot->handle)) {
            slot->frame = g_frame_count;
            return 1;
        }
        slot->handle = -1;
    }
    // pulling, idling or coasting
    if (bike->rpm - engine->rpm_margin < bike->desired_rpm && bike->desired_rpm > 1010.0f) {
        vol *= RR_clampF((bike->desired_rpm - bike->avg_rpm)
                             / ((bike->params.max_rpm - 1000.0f) * engine->accel_range), 0.0f, 1.0f)
            * (engine->accel_vol_max - engine->accel_vol_min) + engine->accel_vol_min;
        pitch = engine->accel_pitch_min + (engine->accel_pitch_max - engine->accel_pitch_min)
            * (RR_clampF(bike->avg_rpm - 1000.0f, 0.0f, bike->params.max_rpm) / bike->params.max_rpm);
        id = engine->accel;
    } else if (bike->rpm <= engine->rpm_margin + 1000.0f && engine->idle_vol > 0.0f) {
        vol *= engine->idle_vol;
        pitch = 0.0f;
        id = engine->idle;
    } else {
        vol *= engine->coast_vol;
        pitch = engine->coast_pitch_min + (engine->coast_pitch_max - engine->coast_pitch_min)
            * (RR_clampF(bike->avg_rpm - 1000.0f, 0.0f, bike->params.max_rpm) / bike->params.max_rpm);
        id = engine->coast;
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

// Tyres skidding, each frame: as loud as the worse of the two wheels slides (sliding_fract, 0 - 1). For computer
// riders only when one slides at 0.9 or more, and never while the bike tumbles. Returns 1 while it's to be heard, else
// 0.
s32 RR_sfxSkid(Bike *bike) {
    SfxSlot *slot = &g_sfx_slots[bike->racer->id][SFX_SKID];
    f32 vol;
    f32 pan;
    s32 priority;

    if (bike->racer->view < 0 && bike->wheel[WHEEL_FRONT].sliding_fract < 0.9f
        && bike->wheel[WHEEL_REAR].sliding_fract < 0.9f) {
        return 0;
    }
    if (bike->tumbling != 0) {
        return 0;
    }
    RR_bikeSoundVolume(bike, &vol, &pan, &priority);
    vol *= RR_maxF(bike->wheel[WHEEL_FRONT].sliding_fract, bike->wheel[WHEEL_REAR].sliding_fract) * 0.8f;
    if (vol < SOUND_VOLUME_MIN) {
        return 0;
    }
    slot->frame = g_frame_count;
    if (slot->handle == -1 || !MusHandleAsk(slot->handle)) {
        slot->handle = RR_soundPlay(SOUND_SKID, vol, pan, 0, priority);
        slot->time = g_clock;
    } else {
        MusHandleSetVolume(slot->handle, vol);
    }
    return 1;
}

// A police bike's siren, each frame for every bike; there is one for all of them, in racer 0's slot: the loudest of
// the frame.
// A computer cop's goes by his distance and is silent far away; a player's is only heard for 5 seconds after he has
// shouted, a little quieter.
void RR_sfxSiren(Bike *bike) {
    SfxSlot *slot = &g_sfx_slots[0][SFX_SIREN];
    f32 vol;
    f32 pan;
    s32 priority;

    if (bike->kind >= BIKE_KIND_POLICE_FIRST && bike->kind <= BIKE_KIND_POLICE_LAST) {
        RR_bikeSoundVolume(bike, &vol, &pan, &priority);
        priority = SOUND_PRIORITY_COP;
        if (bike->racer->is_cpu == 0) {
            if (s_player_shout_time < g_clock - 5.0f) {
                return;
            }
            vol *= 0.7f;
        } else {
            vol = (vol - 24.64f) * 1.3f;
        }
        if (vol > SOUND_VOLUME_MIN && (slot->frame != g_frame_count || s_siren_volume < vol)) {
            if (slot->handle == -1 || !MusHandleAsk(slot->handle)) {
                slot->handle = RR_soundPlay(SOUND_POLICE_BIKE_SIREN, vol, pan, 0, priority);
                slot->time = g_clock;
            } else {
                MusHandleSetVolume(slot->handle, vol);
            }
            slot->frame = g_frame_count;
            s_siren_volume = vol;
        }
    }
}

// What a computer policeman shouts when he's within 3 of the racer he's after; for every bike each frame.
// At most every 20 seconds for all of them together, and never the same twice in a row: it picks at random until it is
// another one. 1.3 times as loud as his other sounds.
void RR_sfxCopShout(Bike *bike) {
    SfxSlot *slot = &g_sfx_slots[0][SFX_COP];
    Racer *racer = bike->racer;
    f32 since_last;
    f32 vol;
    f32 pan;
    s32 priority;
    s32 id;

    if (bike->kind >= BIKE_KIND_POLICE_FIRST && bike->kind <= BIKE_KIND_POLICE_LAST) {
        since_last = g_clock - slot->time;
        if (since_last > -80000.0f && since_last < 20.0f) {     // far below 0: g_clock has started again
            return;
        }
        if (racer->cpu->near_target == NULL) {
            return;
        }
        if (RR_vec2Distance((Vec2f *)&racer->cpu->near_target->bike->body.pos, (Vec2f *)&bike->body.pos) > 3.0f) {
            return;
        }
        RR_bikeSoundVolume(bike, &vol, &pan, &priority);
        priority = SOUND_PRIORITY_COP;
        if (vol < SOUND_VOLUME_MIN) {
            return;
        }
        vol *= 1.3;
        do {
            id = RR_sfxPickCopShout(racer->skin);
            if (id == SOUND_NONE) {
                slot->time = g_clock;
                return;
            }
        } while (id == slot->id);
        slot->handle = RR_soundPlay(id, vol, pan, 0, priority);
        slot->id = id;
        slot->time = g_clock;
    }
}

// Cuts a policeman's shout short when a player's hard blow hits him (from RR_sfxRiderStruck).
void RR_sfxCopShoutStop(Rider *attacker, Rider *rider) {
    if (rider->character >= SKIN_COP_FIRST && rider->character <= SKIN_COP_LAST
        && attacker->racer->is_cpu == 0 && g_sfx_slots[0][SFX_COP].handle != -1) {
        MusHandleStop(g_sfx_slots[0][SFX_COP].handle, 0);
    }
}

// The body of a riding bike scraping along the ground, each frame that it touches (physics): the engine kind's scrape
// sound at the bike's volume. Not while it tumbles. Returns 1 while it's to be heard, else 0.
s32 RR_sfxScrape(Bike *bike) {
    SfxSlot *slot = &g_sfx_slots[bike->racer->id][SFX_SCRAPE];
    EngineSfx *engine = g_engine_sfx[bike->kind];
    f32 vol;
    f32 pan;
    s32 priority;

    if (bike->tumbling != 0) {
        return 0;
    }
    RR_bikeSoundVolume(bike, &vol, &pan, &priority);
    if (vol < SOUND_VOLUME_MIN) {
        return 0;
    }
    slot->frame = g_frame_count;
    if (slot->handle == -1 || !MusHandleAsk(slot->handle)) {
        slot->handle = RR_soundPlay(engine->scrape, vol, pan, 0, priority);
        slot->time = g_clock;
    } else {
        MusHandleSetVolume(slot->handle, vol);
    }
    return 1;
}

// A vehicle's engine or siren, each frame, and a second sound when it comes near.
// The volume goes by its distance to the first player and its speed (full from 30 m/s); police cars that chase and one
// ambulance in eight have a siren instead. The pitch moves by -4 semitones * v / 338, v being how fast it moves away:
// a rough Doppler effect by the speed of sound. Within pass_dist_sq it makes a passing sound once, 3 semitones lower
// for every other vehicle. Returns 1 while it's to be heard, else 0.
s32 RR_sfxTraffic(Traffic *traffic) {
    Vec2f vel;
    Vec2f pos;
    f32 vol;
    f32 pan;
    s32 priority;
    f32 pitch;
    s32 id;
    s32 pass;
    s32 freq;

    RR_trafficSoundVolume(traffic, &vol, &pan, &priority);
    if (vol < SOUND_VOLUME_MIN) {
        if (traffic->engine_sound != -1) {
            MusHandleStop(traffic->engine_sound, 0);
            traffic->engine_sound = -1;
        }
        return 0;
    }

    // its engine, or a siren
    id = 0;
    switch (traffic->kind) {
        case TRAFFIC_KIND_CAR:
            switch (traffic->number % 3) {
                case 0:
                    id = SOUND_CAR_ENGINE_1;
                    break;
                case 1:
                    id = SOUND_CAR_ENGINE_2;
                    break;
                case 2:
                default:
                    id = SOUND_CAR_ENGINE_3;
                    break;
            }
            vol = vol * RR_clampF(traffic->body.speed / 30.0f, 0.0f, 1.0f) * 0.85f;
            break;
        case TRAFFIC_KIND_PICKUP:
            vol = vol * RR_clampF(traffic->body.speed / 30.0f, 0.0f, 1.0f) * 0.85f;
            id = SOUND_PICKUP_ENGINE;
            break;
        case TRAFFIC_KIND_TRUCK:
            vol = vol * RR_clampF(traffic->body.speed / 30.0f, 0.0f, 1.0f);
            id = SOUND_TRUCK_ENGINE;
            break;
        case TRAFFIC_KIND_POLICE_CAR:
            if (traffic->drive_mode == DRIVE_MODE_OVERTAKE) {
                vol = (vol - 24.64f) * 1.3f;
                id = SOUND_POLICE_CAR_SIREN;
            } else {
                vol = vol * RR_clampF(traffic->body.speed / 30.0f, 0.0f, 1.0f) * 0.85f;
                id = SOUND_CAR_ENGINE_1;
            }
            break;
        case TRAFFIC_KIND_AMBULANCE:
            id = SOUND_AMBULANCE_SIREN;
            if (traffic->number & 7) {
                vol = vol * RR_clampF(traffic->body.speed / 30.0f, 0.0f, 1.0f);
                id = SOUND_PICKUP_ENGINE;
            }
            break;
    }

    // the pitch, by how fast it comes closer
    RR_vec2Sub((Vec2f *)&traffic->body.vel, (Vec2f *)&g_racers[0].bike->body.vel, &vel);
    RR_vec2Sub((Vec2f *)&traffic->body.pos, (Vec2f *)&g_racers[0].bike->body.pos, &pos);
    pitch = RR_clampF(RR_vec2Along(&pos, &vel) * -4.0f * 0.0029585799f, -11.99f, 11.99f);
    if (vol < SOUND_VOLUME_MIN) {
        if (traffic->engine_sound != -1) {
            MusHandleStop(traffic->engine_sound, 0);
            traffic->engine_sound = -1;
        }
        return 0;
    }

    // coming near: once a sound of its own, for every other vehicle a little lower
    if (pos.x * pos.x + pos.y * pos.y < traffic->pass_dist_sq) {
        switch (traffic->kind) {
            case TRAFFIC_KIND_CAR:
                pass = SOUND_CAR_PASS_1;
                if (g_frame_count & 1) {
                    pass = SOUND_CAR_PASS_2;
                }
                break;
            case TRAFFIC_KIND_PICKUP:
                pass = SOUND_PICKUP_PASS;
                if (g_frame_count & 1) {
                    pass = SOUND_CAR_PASS_1;
                }
                break;
            case TRAFFIC_KIND_TRUCK:
                pass = SOUND_TRUCK_PASS;
                break;
            case TRAFFIC_KIND_POLICE_CAR:
            case TRAFFIC_KIND_AMBULANCE:
            default:
                pass = SOUND_NONE;
                break;
        }
        if (pass != SOUND_NONE) {
            freq = 0;
            if (traffic->number & 1) {
                freq = -3;
            }
            RR_soundPlayFreq(pass, 128.0f, pan, 0, priority, freq);
        }
        traffic->pass_dist_sq = -1.0f;
    }
    if (id != traffic->engine_sound_id) {
        MusHandleStop(traffic->engine_sound, 0);
    }
    if (traffic->engine_sound == -1 || !MusHandleAsk(traffic->engine_sound)) {
        traffic->engine_sound = RR_soundPlay(id, vol, pan, 0, priority);
        traffic->engine_sound_id = id;
    } else {
        MusHandleSetVolume(traffic->engine_sound, vol);
        MusHandleSetFreqOffset(traffic->engine_sound, pitch);
    }
    return 1;
}

// The race is won: a fanfare after a second, louder than the sounds in the race.
void RR_sfxRaceWon(void) {
    RR_soundPlayLater(1.0f, SOUND_RACE_WON, 242, 128, 0, SOUND_PRIORITY_PLAYER);
}

// The race is over and the player has qualified: its sound after a second.
void RR_sfxRaceQualified(void) {
    RR_soundPlayLater(1.0f, SOUND_RACE_QUALIFIED, 242, 128, 0, SOUND_PRIORITY_PLAYER);
}

// The race is over and the player hasn't qualified: one of two sounds after a second, by even and odd frames.
void RR_sfxRaceLost(void) {
    if (g_frame_count & 1) {
        RR_soundPlayLater(1.0f, SOUND_RACE_LOST_1, 242, 128, 0, SOUND_PRIORITY_PLAYER);
    } else {
        RR_soundPlayLater(1.0f, SOUND_RACE_LOST_2, 242, 128, 0, SOUND_PRIORITY_PLAYER);
    }
}

// What the cop says when he has caught the player, after 0.75 s; kind (COP_PICTURE_...) is the cop on the screen.
void RR_sfxBusted(s32 kind) {
    RR_soundPlayLater(0.75f, RR_sfxPickBusted(kind), 242, 128, 0, SOUND_PRIORITY_PLAYER);
}

// The bike is wrecked: one of the sounds for it after 0.75 s.
void RR_sfxWrecked(void) {
    RR_soundPlayLater(0.75f, RR_sfxPickWrecked(), 242, 128, 0, SOUND_PRIORITY_PLAYER);
}

// The game is over: its sound after 0.75 s.
void RR_sfxGameOver(void) {
    RR_soundPlayLater(0.75f, SOUND_GAME_OVER, 242, 128, 0, SOUND_PRIORITY_PLAYER);
}

// The sound of RR_sfxWeaponSelect for bare hands, louder.
// UNUSED: nothing calls it.
void RR_sfxSelectHands(void) {
    RR_soundPlay(SOUND_SELECT_HANDS, 245.0f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
}

// A sound for picking something that nothing else plays (SOUND_SELECT_UNUSED), as loud as the other two.
// UNUSED: nothing calls it.
void RR_sfxSelectUnused(void) {
    RR_soundPlay(SOUND_SELECT_UNUSED, 245.0f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
}

// The sound of RR_sfxWeaponSelect for chain and nunchaku, louder.
// UNUSED: nothing calls it.
void RR_sfxSelectChain(void) {
    RR_soundPlay(SOUND_SELECT_CHAIN, 245.0f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
}

// The statistics after a race have a sound for each line as it appears. "Batteries": a smack and a hard cry 0.2 s
// later, of a woman or a man by even and odd frames.
void RR_sfxStatBatteries(void) {
    s32 voice;

    RR_soundPlay(RR_sfxPickSmack(), 166.4f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
    voice = SKIN_CRUISER_FEMALE_FIRST;
    if (g_frame_count & 1) {
        voice = SKIN_CRUISER_MALE_FIRST;
    }
    RR_soundPlayLater(0.2f, RR_sfxPickCryHard(voice), 166, 128, 0, SOUND_PRIORITY_PLAYER);
}

// "Accidents caused": the cry of a rider going down, of a man or a woman by odd and even frames, and a big crash 0.4 s
// later.
void RR_sfxStatAccidents(void) {
    s32 voice = SKIN_SPORT_MALE_FIRST;

    if (!(g_frame_count & 1)) {
        voice = SKIN_SPORT_FEMALE_FIRST;
    }
    RR_soundPlay(RR_sfxPickCryKo(voice), 166.4f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
    RR_soundPlayLater(0.4f, SOUND_CRASH_4, 166, 128, 0, SOUND_PRIORITY_PLAYER);
}

// "Hit and runs": a crash and a light cry 0.2 s later.
void RR_sfxStatHitAndRuns(void) {
    s32 id = RR_sfxPickCryLight(SKIN_SPORT_MALE_FIRST);

    RR_soundPlay(SOUND_CRASH_2, 166.4f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
    RR_soundPlayLater(0.2f, id, 166, 128, 0, SOUND_PRIORITY_PLAYER);
}

// "Resisted arrest": a cop shouts, one of two sounds by even and odd frames.
void RR_sfxStatResisted(void) {
    s32 id = SOUND_RESISTED_1;

    if (g_frame_count & 1) {
        id = SOUND_RESISTED_2;
    }
    RR_soundPlay(id, 166.4f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
}

// Cops assaulted: the same as for "Batteries", a smack and a cry.
void RR_sfxStatAssaulted(void) {
    RR_sfxStatBatteries();
}

// Most wanted: a cop's shout, cut short after 0.55 s by a smack, and the cry of somebody knocked out. Man or woman,
// and which shout, by odd and even frames.
void RR_sfxStatMostWanted(void) {
    s32 odd = g_frame_count & 1;
    s32 id = SOUND_MOST_WANTED_1;
    s32 voice;

    if (odd) {
        id = SOUND_MOST_WANTED_2;
    }
    RR_soundPlay(id, 166.4f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
    RR_soundPlayLater(0.55f, SOUND_NONE, 166, 128, 0, SOUND_PRIORITY_PLAYER);
    RR_soundPlayLater(0.6f, RR_sfxPickSmack(), 166, 128, 0, SOUND_PRIORITY_PLAYER);
    voice = SKIN_CRUISER_FEMALE_FIRST;
    if (odd) {
        voice = SKIN_CRUISER_MALE_FIRST;
    }
    RR_soundPlayLater(0.8f, RR_sfxPickCryKo(voice), 166, 128, 0, SOUND_PRIORITY_PLAYER);
}

// Punching bag: three smacks, now, after 0.4 and after 0.6 s.
void RR_sfxStatPunchingBag(void) {
    RR_soundPlay(RR_sfxPickSmack(), 166.4f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
    RR_soundPlayLater(0.4f, RR_sfxPickSmack(), 166, 128, 0, SOUND_PRIORITY_PLAYER);
    RR_soundPlayLater(0.6f, RR_sfxPickSmack(), 166, 128, 0, SOUND_PRIORITY_PLAYER);
}

// Weapons stolen or lost: the notice of RR_sfxNotice.
void RR_sfxStatWeapons(void) {
    RR_sfxNotice();
}

// Cage rattler: plays the sound made for that line alone, SOUND_CAGE_RATTLER, a little louder than a player's sounds
// in the race.
void RR_sfxStatCageRattler(void) {
    RR_soundPlay(SOUND_CAGE_RATTLER, 166.4f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
}

// Lightning rod: an electric shock and a hard cry 0.2 s later, of a woman or a man by even and odd frames.
void RR_sfxStatLightningRod(void) {
    s32 voice;

    RR_soundPlay(RR_sfxPickZap(), 166.4f, 128.0f, 0, SOUND_PRIORITY_PLAYER);
    voice = SKIN_CRUISER_FEMALE_FIRST;
    if (g_frame_count & 1) {
        voice = SKIN_CRUISER_MALE_FIRST;
    }
    RR_soundPlayLater(0.2f, RR_sfxPickCryHard(voice), 166, 128, 0, SOUND_PRIORITY_PLAYER);
}

// Stops all sound effects and songs, fading out by speed (0: at once). Always returns 1.
// UNUSED: nothing calls it.
s32 RR_soundStopAll(s32 speed) {
    MusStop(MUS_STOP_EFFECTS | MUS_STOP_SONGS, speed);
    return 1;
}

// Stops all songs, fading out by speed (0: at once). Always returns 1.
// UNUSED: nothing calls it.
s32 RR_soundStopSongs(s32 speed) {
    MusStop(MUS_STOP_SONGS, speed);
    return 1;
}

// Stops all sound effects, fading out by speed (0: at once); at the start and the end of races. Always returns 1.
s32 RR_soundStopEffects(s32 speed) {
    MusStop(MUS_STOP_EFFECTS, speed);
    return 1;
}
