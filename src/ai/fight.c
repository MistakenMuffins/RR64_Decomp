// Computer riders fighting (0x80053FF0 - 0x80055658). RR_cpuAttack runs after the rider has picked
// a line: it keeps two racers in view (CpuState.main_target, near_target), decides now and
// then whether to hit each (wants_hit, from the rider's character in FightStyle and what the other one
// did before in RacerStatus), picks a move and holds its buttons down while the target is in reach.
// The functions after it record collisions and blows between racers, a bit per racer and per gang.
// RR_bendSide (called by lane.c only) may be a small file of its own: its code and its rodata
// both start 16-aligned.
#include "common.h"
#include "bike.h"
#include "race.h"
#include "racer.h"

extern f32 g_clock;
extern u32 g_frame_count;
extern s32 s_gang_relation[][9];
extern f32 s_target_keep_gap;

f32 RR_rand01(void);
s32 RR_randI(s32 n);
f32 RR_randF(f32 max);
f32 RR_vec2DistanceSq(Vec2f *a, Vec2f *b);
f32 RR_vec3Distance(Vec3f *a, Vec3f *b);
f32 RR_vec3DistanceSq(Vec3f *a, Vec3f *b);
void RR_vec3Transform(Vec3f *v, Vec3f *a, Vec3f *b, Vec3f *c, Vec3f *out);
void RR_racerPredictPoint(Racer *r, Vec3f *in, f32 t, Vec3f *out);
f32 RR_racerGap(Racer *a, Racer *b);
void RR_cpuTaunt(Racer *r, u16 *held);
void RR_cpuWinTaunt(Racer *r, u16 *held);
void RR_attackPoint(Vec3f *out, Racer *r, s32 move);
Racer *RR_cpuMainTarget(Racer *r);
Racer *RR_racerNearest(Racer *r);

// Sets or clears the attack buttons (the low three bits) in *held.
void RR_cpuAttack(Racer *r, u16 *held) {
    f32 now = g_race.time;
    Rider *rd = r->rider;
    FightStyle *fight = r->fight_style;
    CpuState *cpu = r->cpu;
    Vec3f hit;
    Vec3f at;
    RacerStatus *his_status;
    Racer *o;
    Racer *a;
    Racer *b;
    s32 i;
    s32 done;
    s32 bit;
    u16 gang;
    f32 chance;
    f32 sum;
    f32 t;
    f32 d;

    if (g_race.route == NULL) {
        cpu->near_target = NULL;
        cpu->main_target = NULL;
        return;
    }
    if (cpu->target_time < now) {
        if (cpu->main_target == NULL || cpu->wants_hit[cpu->main_target->id] == 0 || fabsf(RR_racerGap(r, cpu->main_target)) > s_target_keep_gap) {
            cpu->main_target = RR_cpuMainTarget(r);
        }
        if (cpu->near_target == NULL || cpu->wants_hit[cpu->near_target->id] == 0 || fabsf(RR_racerGap(r, cpu->near_target)) > s_target_keep_gap) {
            cpu->near_target = RR_racerNearest(r);
        }
        cpu->target_time = now + fight->target_time;
    }
    if ((g_frame_count & 0xF) == (r->id & 0xF)) {
        RR_cpuTaunt(r, held);
        RR_cpuWinTaunt(r, held);
    }
    for (i = 0; i < 2; i++) {
        if (i == 0) {
            o = cpu->main_target;
            chance = fight->main_chance;
        } else {
            o = cpu->near_target;
            chance = fight->near_chance;
        }
        if (o != NULL && cpu->decide_time[o->id] < now) {
            his_status = o->status;
            bit = 1 << r->id;
            gang = 1 << r->gang;
            chance *= fight->gang_chance[s_gang_relation[r->gang][o->gang]];
            chance *= (o->is_cpu != 0) ? fight->cpu_chance : fight->player_chance;
            sum = 0.0f;
            if (his_status->bumped & bit) {
                sum += fight->bumped_grudge;
            }
            if (his_status->attacked & bit) {
                sum += fight->attacked_grudge;
            }
            if (his_status->hit & bit) {
                sum += fight->hit_grudge;
            }
            if (his_status->knocked_out & bit) {
                sum += fight->knocked_out_grudge;
            }
            if (his_status->ever_bumped & bit) {
                sum += fight->ever_bumped_grudge;
            }
            if (his_status->ever_attacked & bit) {
                sum += fight->ever_attacked_grudge;
            }
            if (his_status->ever_hit & bit) {
                sum += fight->ever_hit_grudge;
            }
            sum += his_status->knockouts[r->id] * fight->knockouts_grudge;
            if (his_status->gang_attacked & gang) {
                sum += fight->gang_attacked_grudge;
            }
            if (his_status->gang_hit & gang) {
                sum += fight->gang_hit_grudge;
            }
            if (his_status->gang_knocked_out & gang) {
                sum += fight->gang_knocked_out_grudge;
            }
            if (his_status->gang_ever_attacked & bit) {
                sum += fight->gang_ever_attacked_grudge;
            }
            if (his_status->gang_ever_hit & bit) {
                sum += fight->gang_ever_hit_grudge;
            }
            sum += his_status->gang_knockouts[r->id] * fight->gang_knockouts_grudge;  // counted by gang, but read by racer
            sum *= chance;
            chance += sum;
            if (cpu->lead_player != NULL) {
                if (o != cpu->lead_player && r->info->order > cpu->lead_player->info->order) {
                    cpu->wants_hit[o->id] = RR_rand01() < fight->behind_chance * chance;
                } else {
                    cpu->wants_hit[o->id] = RR_rand01() < fight->usual_chance * chance;
                }
            } else {
                cpu->wants_hit[o->id] = RR_rand01() < chance;
            }
            cpu->decide_time[o->id] = now + RR_randF(fight->decide_delay_max - fight->decide_delay_min) + fight->decide_delay_min;
        }
    }
    if (cpu->next_attack == NULL) {
        if (g_race_order[r->info->order].dist / g_race.finish_dist > fight->special_progress && RR_rand01() < fight->special_chance) {
            cpu->next_attack = &g_cpu_attacks[6];
        } else {
            cpu->next_attack = &g_cpu_attacks[RR_randI(6)];
        }
    }
    if (cpu->held_buttons & (RACE_BUTTON_PUNCH | RACE_BUTTON_KICK | RACE_BUTTON_BACKHAND)) {
        if (cpu->next_attack->is_held != 0) {
            if (rd->attack_timer <= rd->combo_window) {
                *held |= cpu->next_attack->buttons;
                return;
            }
            a = cpu->main_target;
            b = cpu->near_target;
            if (rd->attack_side < 0.0f) {
                if ((a == NULL || r->path->offset > a->path->offset + 0.15f)
                    && (b == NULL || r->path->offset > b->path->offset + 0.15f)) {
                    *held &= ~RACE_BUTTONS_BLOW;
                    return;
                }
            } else {
                if ((a == NULL || r->path->offset < a->path->offset - 0.15f)
                    && (b == NULL || r->path->offset < b->path->offset - 0.15f)) {
                    *held &= ~RACE_BUTTONS_BLOW;
                    return;
                }
            }
            if (b != NULL && cpu->wants_hit[b->id] != 0) {
                *held &= ~RACE_BUTTONS_BLOW;
                cpu->next_attack = NULL;
                return;
            }
            if (rd->move == NULL) {
                t = 0.12f;
            } else {
                t = (rd->move->windup_end - rd->move->hit_start) / rd->move->speed;
            }
            done = 0;
            if (a != NULL && cpu->wants_hit[a->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&a->rider->body.pos, (Vec2f *)&rd->body.pos) < 36.0f) {
                RR_attackPoint(&hit, r, cpu->next_attack->move);
                RR_racerPredictPoint(r, &hit, t, &hit);
                RR_racerPredictPoint(r, &cpu->main_target->rider->body.pos, t, &at);
                if (RR_vec3Distance(&hit, &at) < g_attack_moves[rd->kind][cpu->next_attack->move].radius + cpu->main_target->rider->body.params.max_radius) {
                    *held &= ~RACE_BUTTONS_BLOW;
                    cpu->next_attack = NULL;
                    done = 1;
                }
            }
            if (done) {
                return;
            }
            if (cpu->near_target != NULL && cpu->wants_hit[cpu->near_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&cpu->near_target->rider->body.pos, (Vec2f *)&rd->body.pos) < 36.0f) {
                RR_attackPoint(&hit, r, cpu->next_attack->move);
                RR_racerPredictPoint(r, &hit, t, &hit);
                RR_racerPredictPoint(r, &cpu->near_target->rider->body.pos, t, &at);
                d = RR_vec3Distance(&hit, &at);
                if (d < g_attack_moves[rd->kind][cpu->next_attack->move].radius + cpu->near_target->rider->body.params.max_radius) {
                    *held &= ~RACE_BUTTONS_BLOW;
                    cpu->next_attack = NULL;
                    done = 1;
                } else if (d > 3.5f) {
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
    if (rd->can_attack != 0 && (cpu->attack_time < g_clock || cpu->attack_time > g_clock + 80000.0f)) {
        if (cpu->next_attack->is_held != 0) {
            done = 0;
            if (cpu->main_target != NULL && cpu->wants_hit[cpu->main_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&cpu->main_target->rider->body.pos, (Vec2f *)&rd->body.pos) < 9.0f) {
                *held |= cpu->next_attack->buttons;
                done = 1;
            }
            if (!done && cpu->near_target != NULL && cpu->wants_hit[cpu->near_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&cpu->near_target->rider->body.pos, (Vec2f *)&rd->body.pos) < 9.0f) {
                *held |= cpu->next_attack->buttons;
                done = 1;
            }
        } else {
            if (rd->move == NULL) {
                t = 0.12f;
            } else {
                t = rd->move->hit_start / rd->move->speed;
            }
            done = 0;
            if (cpu->main_target != NULL && cpu->wants_hit[cpu->main_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&cpu->main_target->rider->body.pos, (Vec2f *)&rd->body.pos) < 36.0f) {
                RR_attackPoint(&hit, r, cpu->next_attack->move);
                RR_racerPredictPoint(r, &hit, t, &hit);
                RR_racerPredictPoint(r, &cpu->main_target->rider->body.pos, t, &at);
                if (RR_vec3Distance(&hit, &at) < g_attack_moves[rd->kind][cpu->next_attack->move].radius + cpu->main_target->rider->body.params.max_radius) {
                    *held |= cpu->next_attack->buttons;
                    done = 1;
                }
            }
            if (!done && cpu->near_target != NULL && cpu->wants_hit[cpu->near_target->id] != 0
                && RR_vec2DistanceSq((Vec2f *)&cpu->near_target->rider->body.pos, (Vec2f *)&rd->body.pos) < 36.0f) {
                RR_attackPoint(&hit, r, cpu->next_attack->move);
                RR_racerPredictPoint(r, &hit, 0.12f, &hit);
                RR_racerPredictPoint(r, &cpu->near_target->rider->body.pos, 0.12f, &at);
                if (RR_vec3Distance(&hit, &at) < g_attack_moves[rd->kind][cpu->next_attack->move].radius + cpu->near_target->rider->body.params.max_radius) {
                    *held |= cpu->next_attack->buttons;
                    done = 1;
                }
            }
        }
        if (done) {
            cpu->attack_time = g_clock + fight->attack_delay_min + RR_randF(fight->attack_delay_max - fight->attack_delay_min);
        }
    }
}

// When taunt_time is due: maybe presses the taunt button, unless about to hit the nearest racer or leaning too far.
void RR_cpuTaunt(Racer *r, u16 *held) {
    CpuState *cpu = r->cpu;
    f32 d;

    if (cpu->taunt_time < 0.0f) {
        return;
    }
    d = cpu->taunt_time - g_clock;
    if (d > 0.0f) {
        if (d > 80000.0f) {
            cpu->taunt_time = g_clock;
        }
        return;
    }
    if (RR_rand01() > r->fight_style->taunt_chance) {
        cpu->taunt_time = -1.0f;
        return;
    }
    if (fabsf(r->info->nearest_gap) < r->fight_style->taunt_gap && cpu->near_target != NULL && cpu->wants_hit[cpu->near_target->id] != 0) {
        cpu->taunt_time = -1.0f;
        return;
    }
    if (fabsf(r->bike->body.euler.x) > 0.3926991f) {
        cpu->taunt_time = -1.0f;
        return;
    }
    *held |= RACE_BUTTON_TAUNT;
    cpu->taunt_time = -1.0f;
}

// The same for win_taunt_time, with its own chance; also sets the next taunt_time.
void RR_cpuWinTaunt(Racer *r, u16 *held) {
    CpuState *cpu = r->cpu;
    FightStyle *fight;
    f32 d;

    if (cpu->win_taunt_time < 0.0f) {
        return;
    }
    d = cpu->win_taunt_time - g_clock;
    if (d > 0.0f) {
        if (d > 80000.0f) {
            cpu->win_taunt_time = g_clock;
        }
        return;
    }
    fight = r->fight_style;
    if (RR_rand01() > fight->win_taunt_chance
        || (fabsf(r->info->nearest_gap) < r->fight_style->taunt_gap && cpu->near_target != NULL && cpu->wants_hit[cpu->near_target->id] != 0)
        || fabsf(r->bike->body.euler.x) > 0.3926991f) {
        cpu->win_taunt_time = -1.0f;
        return;
    }
    *held |= RACE_BUTTON_TAUNT;
    cpu->win_taunt_time = -1.0f;
    cpu->taunt_time = g_clock + fight->taunt_delay * 2.0f;
}

// a and b ran into each other (called by RR_collideBikeBike).
// a's own time is tested and set by a's index, b's is tested by b's but set by a's.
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

// Another event between the two, recorded on a's side (called by RR_attackHitRacer).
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

// And the one that is counted too, per racer and per gang.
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
    if (a->rider->next_nearest != NULL && a->rider->next_nearest->is_cpu != 0 && a->rider->next_nearest->cpu->wants_hit[a->id] == 0) {
        a->rider->next_nearest->cpu->decide_time[a->id] = g_race.time + a->rider->next_nearest->fight_style->react_delay;
    }
    a->cpu->win_taunt_time = g_clock + 0.5f;
}

// Which side to hit on: 1 or -1, towards the nearest racer (the second one if the first is in the
// same gang), at random if there is none.
f32 RR_attackSide(Racer *r) {
    Rider *rd = r->rider;
    Racer *near = rd->nearest;
    Racer *next;
    Rider *o;
    Vec3f d;

    if (near != NULL) {
        next = rd->next_nearest;
        if (next != NULL && rd->next_nearest_dist < 3.0f && r->gang == near->gang && r->gang != next->gang) {
            o = next->rider;
        } else {
            o = near->rider;
        }
        if (fabsf(rd->racer->status->offset) < 10.0f
            && r->path->normal.y * r->bike->forward_axis.x - r->path->normal.x * r->bike->forward_axis.y > 0.867f) {
            if (rd->racer->status->offset <= o->racer->status->offset) {
                return -1.0f;
            }
            return 1.0f;
        }
        RR_vec3Sub(&o->body.pos, &rd->body.pos, &d);
        if (RR_vec3Dot(&d, &r->bike->side_axis) < 0.0f) {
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
void RR_attackPoint(Vec3f *out, Racer *r, s32 move) {
    Rider *rd = r->rider;
    Vec3f v;

    RR_vec3Copy(&g_attack_moves[rd->kind][move].reach, &v);
    v.y *= RR_attackSide(r);
    RR_vec3Transform(&v, &rd->body.axis_x, &rd->body.axis_y, &rd->body.axis_z, out);
    RR_vec3Add(&rd->body.pos, out, out);
}

// The main target: the first racer still in the race, else the nearest one if two or more are left.
Racer *RR_cpuMainTarget(Racer *r) {
    RacerInfo *info = r->info;

    if (info->order != g_race.finished && g_race.racers_left > 0) {
        return g_race_order[g_race.finished].racer;
    }
    if (g_race.racers_left >= 2 && info->nearest != NULL && info->nearest->info->finished == 0) {
        return info->nearest;
    }
    return NULL;
}

Racer *RR_racerNearest(Racer *r) {
    return r->info->nearest;
}

// Which way the path bends, from its signed radius: 1 or -1, 0 if it is nearly straight.
f32 RR_bendSide(f32 x) {
    if (x < -500.0f) {
        return 0.0f;
    }
    if (x < 0.0f) {
        return 1.0f;
    }
    if (x < 500.0f) {
        return -1.0f;
    }
    return 0.0f;
}
