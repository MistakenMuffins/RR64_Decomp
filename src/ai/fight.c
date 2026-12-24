// Computer riders fighting (0x80053FF0 - 0x80055658). RR_cpuAttack runs after the rider has picked
// a line: it keeps two racers in view (CpuState.main_target, near_target), decides now and
// then whether to hit each (wants_hit, from the rider's character in FightStyle and what the other one
// did before in RacerStatus), picks a move and holds its buttons down while the target is in reach.
// The functions after it record collisions and blows between racers, a bit per racer and per gang.
// RR_bendSide (called by lane.c only) may be a small file of its own: its code and its rodata
// both start 16-aligned.
#include "common.h"
#include "ai/gang.h"
#include "ai/fight.h"
#include "ai/racer.h"
#include "ai/route.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "physics/attack.h"

static f32 s_target_keep_gap = 3.0f;

#define TAUNT_LEAN_MAX 0.3926991f           // 22.5 degrees: no taunts when leaning further

void RR_cpuTaunt(Racer *racer, u16 *held);
void RR_cpuWinTaunt(Racer *racer, u16 *held);
void RR_attackPoint(Vec3f *out, Racer *racer, s32 move);
Racer *RR_cpuMainTarget(Racer *racer);
Racer *RR_racerNearest(Racer *racer);

// Sets or clears the attack buttons (RACE_BUTTONS_BLOW) in *held.
void RR_cpuAttack(Racer *racer, u16 *held) {
    f32 now = g_race.time;
    Rider *rider = racer->rider;
    FightStyle *fight = racer->fight_style;
    CpuState *cpu = racer->cpu;
    Vec3f blow_pos;         // where the blow lands and where the target is, both when the move gets there
    Vec3f target_pos;
    RacerStatus *his_status;
    Racer *target;
    Racer *main_target;
    Racer *near_target;
    s32 i;
    s32 done;               // the buttons are settled
    s32 bit;
    u16 gang;
    f32 chance;
    f32 grudge;
    f32 time;
    f32 dist;

    if (g_race.route == NULL) {
        cpu->near_target = NULL;
        cpu->main_target = NULL;
        return;
    }

    // the two targets, now and then
    if (cpu->target_time < now) {
        if (cpu->main_target == NULL || cpu->wants_hit[cpu->main_target->id] == 0
            || fabsf(RR_racerGap(racer, cpu->main_target)) > s_target_keep_gap) {
            cpu->main_target = RR_cpuMainTarget(racer);
        }
        if (cpu->near_target == NULL || cpu->wants_hit[cpu->near_target->id] == 0
            || fabsf(RR_racerGap(racer, cpu->near_target)) > s_target_keep_gap) {
            cpu->near_target = RR_racerNearest(racer);
        }
        cpu->target_time = now + fight->target_time;
    }
    if ((g_frame_count & 0xF) == (racer->id & 0xF)) {
        RR_cpuTaunt(racer, held);
        RR_cpuWinTaunt(racer, held);
    }

    // whether to hit each of them: a chance by character, gangs and grudges
    for (i = 0; i < 2; i++) {
        if (i == 0) {
            target = cpu->main_target;
            chance = fight->main_chance;
        } else {
            target = cpu->near_target;
            chance = fight->near_chance;
        }
        if (target != NULL && cpu->decide_time[target->id] < now) {
            his_status = target->status;
            bit = 1 << racer->id;
            gang = 1 << racer->gang;
            chance *= fight->gang_chance[g_gang_relation[racer->gang][target->gang]];
            chance *= (target->is_cpu != 0) ? fight->cpu_chance : fight->player_chance;
            grudge = 0.0f;
            if (his_status->bumped & bit) {
                grudge += fight->bumped_grudge;
            }
            if (his_status->attacked & bit) {
                grudge += fight->attacked_grudge;
            }
            if (his_status->hit & bit) {
                grudge += fight->hit_grudge;
            }
            if (his_status->knocked_out & bit) {
                grudge += fight->knocked_out_grudge;
            }
            if (his_status->ever_bumped & bit) {
                grudge += fight->ever_bumped_grudge;
            }
            if (his_status->ever_attacked & bit) {
                grudge += fight->ever_attacked_grudge;
            }
            if (his_status->ever_hit & bit) {
                grudge += fight->ever_hit_grudge;
            }
            grudge += his_status->knockouts[racer->id] * fight->knockouts_grudge;
            if (his_status->gang_attacked & gang) {
                grudge += fight->gang_attacked_grudge;
            }
            if (his_status->gang_hit & gang) {
                grudge += fight->gang_hit_grudge;
            }
            if (his_status->gang_knocked_out & gang) {
                grudge += fight->gang_knocked_out_grudge;
            }
            // ROM quirk: the last three are kept by gang, but read by racer
            if (his_status->gang_ever_attacked & bit) {
                grudge += fight->gang_ever_attacked_grudge;
            }
            if (his_status->gang_ever_hit & bit) {
                grudge += fight->gang_ever_hit_grudge;
            }
            grudge += his_status->gang_knockouts[racer->id] * fight->gang_knockouts_grudge;
            grudge *= chance;
            chance += grudge;
            if (cpu->lead_player != NULL) {
                if (target != cpu->lead_player && racer->info->order > cpu->lead_player->info->order) {
                    cpu->wants_hit[target->id] = RR_rand01() < fight->behind_chance * chance;
                } else {
                    cpu->wants_hit[target->id] = RR_rand01() < fight->usual_chance * chance;
                }
            } else {
                cpu->wants_hit[target->id] = RR_rand01() < chance;
            }
            cpu->decide_time[target->id] =
                now + RR_randF(fight->decide_delay_max - fight->decide_delay_min) + fight->decide_delay_min;
        }
    }

    // the next move
    if (cpu->next_attack == NULL) {
        if (g_race_order[racer->info->order].dist / g_race.finish_dist > fight->special_progress
            && RR_rand01() < fight->special_chance) {
            cpu->next_attack = &g_cpu_attacks[CPU_ATTACK_SPECIAL];
        } else {
            cpu->next_attack = &g_cpu_attacks[RR_randI(CPU_ATTACK_SPECIAL)];
        }
    }

    // a button is down: a move that has to be held is let go when the blow would land, or when the targets are gone
    if (cpu->held_buttons & (RACE_BUTTONS_BLOW)) {
        if (cpu->next_attack->is_held != 0) {
            if (rider->attack_timer <= rider->combo_window) {
                *held |= cpu->next_attack->buttons;
                return;
            }
            main_target = cpu->main_target;
            near_target = cpu->near_target;
            if (rider->attack_side < 0.0f) {
                if ((main_target == NULL || racer->path->offset > main_target->path->offset + 0.15f)
                    && (near_target == NULL || racer->path->offset > near_target->path->offset + 0.15f)) {
                    *held &= ~RACE_BUTTONS_BLOW;
                    return;
                }
            } else {
                if ((main_target == NULL || racer->path->offset < main_target->path->offset - 0.15f)
                    && (near_target == NULL || racer->path->offset < near_target->path->offset - 0.15f)) {
                    *held &= ~RACE_BUTTONS_BLOW;
                    return;
                }
            }
            if (near_target != NULL && cpu->wants_hit[near_target->id] != 0) {
                *held &= ~RACE_BUTTONS_BLOW;
                cpu->next_attack = NULL;
                return;
            }
            if (rider->move == NULL) {
                time = 0.12f;
            } else {
                time = (rider->move->windup_end - rider->move->hit_start) / rider->move->speed;
            }
            done = 0;
            if (main_target != NULL && cpu->wants_hit[main_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&main_target->rider->body.pos, (Vec2f *)&rider->body.pos) < 36.0f) {
                RR_attackPoint(&blow_pos, racer, cpu->next_attack->move);
                RR_racerPredictPoint(racer, &blow_pos, time, &blow_pos);
                RR_racerPredictPoint(racer, &cpu->main_target->rider->body.pos, time, &target_pos);
                if (RR_vec3Distance(&blow_pos, &target_pos)
                    < g_attack_moves[rider->kind][cpu->next_attack->move].radius
                        + cpu->main_target->rider->body.params.max_radius) {
                    *held &= ~RACE_BUTTONS_BLOW;
                    cpu->next_attack = NULL;
                    done = 1;
                }
            }
            if (done) {
                return;
            }
            if (cpu->near_target != NULL && cpu->wants_hit[cpu->near_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&cpu->near_target->rider->body.pos, (Vec2f *)&rider->body.pos) < 36.0f) {
                RR_attackPoint(&blow_pos, racer, cpu->next_attack->move);
                RR_racerPredictPoint(racer, &blow_pos, time, &blow_pos);
                RR_racerPredictPoint(racer, &cpu->near_target->rider->body.pos, time, &target_pos);
                dist = RR_vec3Distance(&blow_pos, &target_pos);
                if (dist < g_attack_moves[rider->kind][cpu->next_attack->move].radius
                               + cpu->near_target->rider->body.params.max_radius) {
                    *held &= ~RACE_BUTTONS_BLOW;
                    cpu->next_attack = NULL;
                    done = 1;
                } else if (dist > 3.5f) {
                    *held &= ~RACE_BUTTONS_BLOW;
                    done = 1;
                }
            }
            if (!done) {
                *held |= cpu->next_attack->buttons;
            }
            return;
        }
        *held &= ~RACE_BUTTONS_BLOW;
        cpu->next_attack = NULL;
        return;
    }

    // no button is down: press one when a target is within 3 (moves that are held), or when the blow would land
    if (rider->can_attack != 0 && (cpu->attack_time < g_clock || cpu->attack_time > g_clock + 80000.0f)) {
        if (cpu->next_attack->is_held != 0) {
            done = 0;
            if (cpu->main_target != NULL && cpu->wants_hit[cpu->main_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&cpu->main_target->rider->body.pos, (Vec2f *)&rider->body.pos) < 9.0f) {
                *held |= cpu->next_attack->buttons;
                done = 1;
            }
            if (!done && cpu->near_target != NULL && cpu->wants_hit[cpu->near_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&cpu->near_target->rider->body.pos, (Vec2f *)&rider->body.pos) < 9.0f) {
                *held |= cpu->next_attack->buttons;
                done = 1;
            }
        } else {
            if (rider->move == NULL) {
                time = 0.12f;
            } else {
                time = rider->move->hit_start / rider->move->speed;
            }
            done = 0;
            if (cpu->main_target != NULL && cpu->wants_hit[cpu->main_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&cpu->main_target->rider->body.pos, (Vec2f *)&rider->body.pos) < 36.0f) {
                RR_attackPoint(&blow_pos, racer, cpu->next_attack->move);
                RR_racerPredictPoint(racer, &blow_pos, time, &blow_pos);
                RR_racerPredictPoint(racer, &cpu->main_target->rider->body.pos, time, &target_pos);
                if (RR_vec3Distance(&blow_pos, &target_pos)
                    < g_attack_moves[rider->kind][cpu->next_attack->move].radius
                        + cpu->main_target->rider->body.params.max_radius) {
                    *held |= cpu->next_attack->buttons;
                    done = 1;
                }
            }
            if (!done && cpu->near_target != NULL && cpu->wants_hit[cpu->near_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&cpu->near_target->rider->body.pos, (Vec2f *)&rider->body.pos) < 36.0f) {
                RR_attackPoint(&blow_pos, racer, cpu->next_attack->move);
                // ROM quirk: always 0.12 s here, not time
                RR_racerPredictPoint(racer, &blow_pos, 0.12f, &blow_pos);
                RR_racerPredictPoint(racer, &cpu->near_target->rider->body.pos, 0.12f, &target_pos);
                if (RR_vec3Distance(&blow_pos, &target_pos)
                    < g_attack_moves[rider->kind][cpu->next_attack->move].radius
                        + cpu->near_target->rider->body.params.max_radius) {
                    *held |= cpu->next_attack->buttons;
                    done = 1;
                }
            }
        }
        if (done) {
            cpu->attack_time =
                g_clock + fight->attack_delay_min + RR_randF(fight->attack_delay_max - fight->attack_delay_min);
        }
    }
}

// When taunt_time is due: maybe presses the taunt button, unless about to hit the nearest racer or leaning too far.
// (More than 80000 s to wait: g_clock has started again from 0.)
void RR_cpuTaunt(Racer *racer, u16 *held) {
    CpuState *cpu = racer->cpu;
    f32 wait;

    if (cpu->taunt_time < 0.0f) {
        return;
    }
    wait = cpu->taunt_time - g_clock;
    if (wait > 0.0f) {
        if (wait > 80000.0f) {
            cpu->taunt_time = g_clock;
        }
        return;
    }
    if (RR_rand01() > racer->fight_style->taunt_chance) {
        cpu->taunt_time = -1.0f;
        return;
    }
    if (fabsf(racer->info->nearest_gap) < racer->fight_style->taunt_gap && cpu->near_target != NULL
        && cpu->wants_hit[cpu->near_target->id] != 0) {
        cpu->taunt_time = -1.0f;
        return;
    }
    if (fabsf(racer->bike->body.euler.x) > TAUNT_LEAN_MAX) {
        cpu->taunt_time = -1.0f;
        return;
    }
    *held |= RACE_BUTTON_TAUNT;
    cpu->taunt_time = -1.0f;
}

// The same for win_taunt_time, with its own chance; also sets the next taunt_time.
void RR_cpuWinTaunt(Racer *racer, u16 *held) {
    CpuState *cpu = racer->cpu;
    FightStyle *fight;
    f32 wait;

    if (cpu->win_taunt_time < 0.0f) {
        return;
    }
    wait = cpu->win_taunt_time - g_clock;
    if (wait > 0.0f) {
        if (wait > 80000.0f) {
            cpu->win_taunt_time = g_clock;
        }
        return;
    }
    fight = racer->fight_style;
    if (RR_rand01() > fight->win_taunt_chance
        || (fabsf(racer->info->nearest_gap) < racer->fight_style->taunt_gap && cpu->near_target != NULL
            && cpu->wants_hit[cpu->near_target->id] != 0)
        || fabsf(racer->bike->body.euler.x) > TAUNT_LEAN_MAX) {
        cpu->win_taunt_time = -1.0f;
        return;
    }
    *held |= RACE_BUTTON_TAUNT;
    cpu->win_taunt_time = -1.0f;
    cpu->taunt_time = g_clock + fight->taunt_delay * 2.0f;
}

// a and b ran into each other (called by RR_collideBikeBike).
// ROM quirk: decide_time goes by the other racer, but a's is tested and set by a's own index here, and b's is
// tested by b's own and set by a's.
void RR_grudgeBump(Racer *a, Racer *b) {
    RacerStatus *status;
    s32 bit;

    if (a != NULL && b != NULL) {
        bit = 1 << b->id;
        status = a->status;
        status->bumped |= bit;
        status->ever_bumped |= bit;
        bit = 1 << a->id;
        status = b->status;
        status->bumped |= bit;
        status->ever_bumped |= bit;
        if (a->is_cpu != 0 && a->cpu->wants_hit[b->id] == 0
            && a->cpu->decide_time[a->id] - g_race.time > a->fight_style->react_delay) {
            a->cpu->decide_time[a->id] = g_race.time + a->fight_style->react_delay;
        }
        if (b->is_cpu != 0 && b->cpu->wants_hit[a->id] == 0
            && b->cpu->decide_time[b->id] - g_race.time > b->fight_style->react_delay) {
            b->cpu->decide_time[a->id] = g_race.time + b->fight_style->react_delay;
        }
        a->cpu->taunt_time = g_clock + a->fight_style->taunt_delay;
        b->cpu->taunt_time = g_clock + b->fight_style->taunt_delay;
    }
}

// Like RR_grudgeBump, only on a's side and only when the two are close (called by RR_riderAttackControls).
void RR_grudgeAttack(Racer *a, Racer *b) {
    RacerStatus *status;
    s32 bit;
    s32 gang;

    if (b == NULL) {
        return;
    }
    if (RR_vec3DistanceSq(&a->bike->body.pos, &b->bike->body.pos) > 5.0f) {
        return;
    }
    bit = 1 << b->id;
    gang = 1 << b->gang;
    status = a->status;
    status->attacked |= bit;
    status->ever_attacked |= bit;
    status->gang_attacked |= gang;
    status->gang_ever_attacked |= gang;
    if (b->is_cpu != 0 && b->cpu->wants_hit[a->id] == 0) {
        b->cpu->decide_time[b->id] = g_race.time + b->fight_style->react_delay;
    }
    a->cpu->taunt_time = g_clock + a->fight_style->taunt_delay;
    b->cpu->taunt_time = g_clock + b->fight_style->taunt_delay;
}

// a hit b: recorded on a's side; b decides anew soon, if it didn't want to hit (called by RR_attackHitRacer).
void RR_grudgeHit(Racer *a, Racer *b) {
    RacerStatus *status = a->status;
    s32 bit;
    s32 gang;

    if (b == NULL) {
        return;
    }
    bit = 1 << b->id;
    gang = 1 << b->gang;
    status->hit |= bit;
    status->ever_hit |= bit;
    status->gang_hit |= gang;
    status->gang_ever_hit |= gang;
    if (b->is_cpu != 0 && b->cpu->wants_hit[a->id] == 0) {
        b->cpu->decide_time[b->id] = g_race.time + b->fight_style->react_delay;
    }
}

// a knocked b out: recorded and counted on a's side, per racer and per gang. The two racers nearest to a decide anew
// about him soon, and a computer rider may taunt.
void RR_grudgeKnockout(Racer *a, Racer *b) {
    RacerStatus *status = a->status;
    s32 bit = 1 << b->id;
    s32 gang = 1 << b->gang;

    status->knocked_out |= bit;
    status->knockouts[b->id]++;
    status->gang_knocked_out |= gang;
    status->gang_knockouts[b->gang]++;
    if (a->rider->nearest != NULL && a->rider->nearest->is_cpu != 0 && a->rider->nearest->cpu->wants_hit[a->id] == 0) {
        a->rider->nearest->cpu->decide_time[a->id] = g_race.time + a->rider->nearest->fight_style->react_delay;
    }
    if (a->rider->next_nearest != NULL && a->rider->next_nearest->is_cpu != 0
        && a->rider->next_nearest->cpu->wants_hit[a->id] == 0) {
        a->rider->next_nearest->cpu->decide_time[a->id] =
            g_race.time + a->rider->next_nearest->fight_style->react_delay;
    }
    a->cpu->win_taunt_time = g_clock + 0.5f;
}

// Which side to hit on: 1 or -1, towards the nearest racer (the second one if the first is in the
// same gang), at random if there is none.
f32 RR_attackSide(Racer *racer) {
    Rider *rider = racer->rider;
    Racer *nearest = rider->nearest;
    Racer *next_nearest;
    Rider *target;
    Vec3f to_target;

    if (nearest != NULL) {
        next_nearest = rider->next_nearest;
        if (next_nearest != NULL && rider->next_nearest_dist < 3.0f && racer->gang == nearest->gang
            && racer->gang != next_nearest->gang) {
            target = next_nearest->rider;
        } else {
            target = nearest->rider;
        }
        // on the road and within 30 degrees of its direction: by the offsets, else by where the target is
        if (fabsf(rider->racer->status->offset) < 10.0f
            && racer->path->normal.y * racer->bike->forward_axis.x
                    - racer->path->normal.x * racer->bike->forward_axis.y > 0.867f) {
            if (rider->racer->status->offset <= target->racer->status->offset) {
                return -1.0f;
            }
            return 1.0f;
        }
        RR_vec3Sub(&target->body.pos, &rider->body.pos, &to_target);
        if (RR_vec3Dot(&to_target, &racer->bike->side_axis) < 0.0f) {
            return -1.0f;
        }
        return 1.0f;
    }
    if (RR_rand01() < 0.5f) {
        return 1.0f;
    }
    return -1.0f;
}

// Where the blow of a move lands.
void RR_attackPoint(Vec3f *out, Racer *racer, s32 move) {
    Rider *rider = racer->rider;
    Vec3f reach;

    RR_vec3Copy(&g_attack_moves[rider->kind][move].reach, &reach);
    reach.y *= RR_attackSide(racer);
    RR_vec3Transform(&reach, &rider->body.axis_x, &rider->body.axis_y, &rider->body.axis_z, out);
    RR_vec3Add(&rider->body.pos, out, out);
}

// The main target: the first racer still in the race, else the nearest one if two or more are left.
Racer *RR_cpuMainTarget(Racer *racer) {
    RacerInfo *info = racer->info;

    if (info->order != g_race.finished && g_race.racers_left > 0) {
        return g_race_order[g_race.finished].racer;
    }
    if (g_race.racers_left >= 2 && info->nearest != NULL && info->nearest->info->finished == 0) {
        return info->nearest;
    }
    return NULL;
}

Racer *RR_racerNearest(Racer *racer) {
    return racer->info->nearest;
}

// Which way the path bends, from its signed radius: 1 or -1, 0 if it is nearly straight.
f32 RR_bendSide(f32 radius) {
    if (radius < -500.0f) {
        return 0.0f;
    }
    if (radius < 0.0f) {
        return 1.0f;
    }
    if (radius < 500.0f) {
        return -1.0f;
    }
    return 0.0f;
}
