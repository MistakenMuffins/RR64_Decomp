// Animation of the race's model instances (0x8005AEE0 - 0x8005C00C): the figures on the bikes, what
// they hold, the bikes' wheels (and the marks they leave) and the animated props.
#include "common.h"
#include "core/game.h"
#include "core/pad.h"
#include "core/quat.h"
#include "core/state.h"
#include "core/util.h"
#include "core/vec.h"
#include "gfx/anim.h"
#include "gfx/inst.h"
#include "gfx/node.h"
#include "gfx/video.h"
#include "gfx/view.h"
#include "physics/attack.h"
#include "race/race_anim.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "world/decal.h"
#include "world/spawn.h"

// Animation numbers of a figure, by Rider.kind (0x38 bytes).
typedef struct RiderAnims {
    s32 lean;
    s32 slow;               // below 10: foot down
    s32 brake;
    s32 wheelie;
    s32 airborne;
    s32 pitch;              // by the stick's y
    s32 slide;              // two, + 0 or 1
    s32 blinded;            // hit by a spray
    s32 stunned;
    s32 fall;               // + Rider.fall_pose
    s32 finish;             // four, + RacerInfo's pose 0 - 3
    s32 finish_b;           // two, poses 4 and 5
    s32 finish_last;        // UNUSED: never read; the last of finish again
    s32 start;              // kick-starts the engine
} RiderAnims;

typedef char RiderAnims_size_check[(sizeof(RiderAnims) == 0x38) ? 1 : -1];

static RiderAnims s_rider_anim_ids[2] = {
    // lean, slow, brake, wheelie, airborne, pitch, slide, blinded, stunned, fall, finish, finish_b, finish_last, start
    {0, 1, 2, 3, 4, 5, 13, 26, 27, 28, 33, 38, 36, 1},                    // RIDER_KIND_SPORT
    {41, 42, 43, 44, 45, 46, 65, 67, 68, 69, 74, 79, 77, 81},      // RIDER_KIND_CRUISER
};

// Animations of the pedestrians.
#define PROP_ANIM_WALK 0x52
#define PROP_ANIM_RUN 0x53
#define PROP_ANIM_STAND 0x54

#define SKID_MARK_STEP 0.72f        // from one mark to the next

// Returns the squared distance to the view that is nearest, from an instance's squared distances to each view (at most
// 256000000, that is 16000 units).
static inline f32 nearestView(f32 *dists) {
    s32 i;
    f32 dist = 256000000.0f;

    for (i = 0; i < g_view_count; i++) {
        if (dists[i] < dist) {
            dist = dists[i];
        }
    }
    return dist;
}

// Poses every figure that isn't hidden, unless the game is paused. Called once a frame from RR_raceUpdate and, on a
// split screen, again for each view.
// On the bike: far figures aren't posed at all, nearer ones only every fourth or second frame. Then the first that
// fits: blinded, stunned, attacking, kick-starting, celebrating the finish, sliding, else plain riding. That is the
// lean, which follows the wanted one smoothly (anim_lean), and near by the stick's pitch and one of airborne, wheelie,
// foot down or brake over it; see ORIGINAL BUG below. Off the bike the pose goes by how he fell (fall_pose).
// Also counts up daze_timer, the time he has been blind or stunned, in view 0 only so that it counts once a frame.
void RR_ridersAnimate(void) {
    Inst *inst = g_rider_insts;
    Racer *racers = g_racers;
    Rider *rider;
    Bike *bike;
    Node *node;
    s32 kind;
    f32 dist;
    f32 lean;

    if (g_paused != 0) {
        return;
    }
    while (inst != NULL) {
        rider = inst->owner.rider;
        kind = rider->kind;
        bike = rider->bike;
        if (g_view_current == 0) {
            if (rider->blind_time != 0.0f) {
                rider->daze_timer += g_frame_dt;
            } else if (rider->stun_time != 0.0f) {
                rider->daze_timer += g_frame_dt;
            }
        }
        node = inst->model;
        if (node->flags & NODE_FLAG_HIDDEN) {
            inst = inst->next;
            continue;
        }
        if (bike->tumbling == 0) {
            // On the bike. Far figures aren't posed at all, nearer ones only every fourth or second frame.
            dist = nearestView(inst->lod_dist);
            if (g_lod_dists.base.w < dist) {
                inst = inst->next;
                continue;
            }
            if (inst->lod == inst->prev_lod) {
                if (g_lod_dists.base.z < dist) {
                    if ((inst->index + g_frame_count) & 3) {
                        inst = inst->next;
                        continue;
                    }
                } else if (g_lod_dists.base.y < dist) {
                    if ((inst->index + g_frame_count) & 1) {
                        inst = inst->next;
                        continue;
                    }
                }
            }
            if (rider->blind_time != 0.0f) {
                RR_animPose(node, s_rider_anim_ids[kind].blinded, ANIM_FLAG_T_IS_PART,
                            rider->daze_timer / rider->blind_time, 0.0f);
            } else if (rider->stun_time != 0.0f) {
                RR_animPose(node, s_rider_anim_ids[kind].stunned, ANIM_FLAG_T_IS_PART,
                            rider->daze_timer / rider->stun_time, 0.0f);
            } else if (rider->attack_time != 0.0f) {
                RR_animPose(node, rider->move->anim, ANIM_FLAG_T_IS_PART, rider->attack_side * rider->attack_anim_time,
                            0.0f);
            } else if (bike->start_timer != 0.0f) {
                RR_animPose(node, s_rider_anim_ids[kind].start, ANIM_FLAG_T_IS_PART, bike->start_timer * 0.5f, 0.0f);
            } else if (racers[inst->index].info != NULL && racers[inst->index].info->pose_time != 0.0f) {
                RacerInfo *info = racers[inst->index].info;

                if (info->pose != FINISH_POSE_NONE) {
                    if (info->pose < FINISH_POSE_LAST) {
                        RR_animPose(node, s_rider_anim_ids[kind].finish + info->pose, ANIM_FLAG_T_IS_PART,
                                    info->pose_time * 0.75f, 0.0f);
                    } else {
                        RR_animPose(node, s_rider_anim_ids[kind].finish_b + info->pose - FINISH_POSE_LAST,
                                    ANIM_FLAG_T_IS_PART, info->pose_time, 0.0f);
                    }
                } else if (bike->body.speed < 10.0f) {
                    if (bike->body.speed > 1.5f) {
                        RR_animPoseBlend(node, s_rider_anim_ids[kind].slow, ANIM_FLAG_T_IS_PART,
                                         1.0f - bike->body.speed * 0.1f, 0.0f, 1.0f - bike->body.speed * 0.05f);
                    } else {
                        RR_animPoseBlend(node, s_rider_anim_ids[kind].slow, ANIM_FLAG_T_IS_PART, 1.0f, 0.0f, 1.0f);
                    }
                }
                inst = inst->next;
                continue;
            } else if (bike->slide_timer != 0.0f) {
                RR_animPose(node, s_rider_anim_ids[kind].slide + bike->slide_anim, ANIM_FLAG_T_IS_PART,
                            bike->slide_timer * 2.0f, 0.0f);
            } else {
                // Plain riding: the lean, near by with pitch, wheelie, foot or brake over it.
                bike->anim_lean = bike->anim_lean * 0.6f + bike->desired_roll * 0.4f;
                lean = -bike->anim_lean * 1.193f;
                RR_animPose(node, s_rider_anim_ids[kind].lean, ANIM_FLAG_T_IS_PART, lean, 0.0f);
                if (g_lod_dists.base.z < dist) {
                    inst = inst->next;
                    continue;
                }
                RR_animPoseBlend(node, s_rider_anim_ids[kind].pitch, ANIM_FLAG_T_IS_PART, bike->stick_pitch, 0.0f,
                              (1.0f - fabsf(lean)) * bike->stick_pitch * 0.5f);
                // The same test again, in the ROM too; it can't be true here.
                if (g_lod_dists.base.z < dist) {
                    inst = inst->next;
                    continue;
                }
                if (bike->airborne_timer > 0.0f) {
                    RR_animPoseBlend(node, s_rider_anim_ids[kind].airborne, ANIM_FLAG_T_IS_PART,
                                     bike->airborne_timer * 2.0f, 0.0f, bike->airborne_timer);
                } else if (bike->wheelie_timer > 0.0f) {
                    // ORIGINAL BUG: the weight is airborne_timer, which is 0 here. The wheelie pose is worked out but
                    // never shows. Meant: wheelie_timer.
                    RR_animPoseBlend(node, s_rider_anim_ids[kind].wheelie, ANIM_FLAG_T_IS_PART,
                                     bike->wheelie_timer * 2.0f, 0.0f, bike->airborne_timer);
                } else if (bike->body.speed < 10.0f) {
                    if (bike->body.speed > 1.5f) {
                        RR_animPoseBlend(node, s_rider_anim_ids[kind].slow, ANIM_FLAG_T_IS_PART,
                                         1.0f - bike->body.speed * 0.1f, 0.0f, 1.0f - bike->body.speed * 0.05f);
                    } else {
                        RR_animPoseBlend(node, s_rider_anim_ids[kind].slow, ANIM_FLAG_T_IS_PART, 1.0f, 0.0f, 1.0f);
                    }
                } else if (bike->brake_timer > 0.0f) {
                    RR_animPoseAdd(node, s_rider_anim_ids[kind].brake, ANIM_FLAG_T_IS_PART, bike->brake_timer * 0.5f,
                                   0.0f);
                }
                inst = inst->next;
                continue;
            }
        } else if (rider->fall_pose != FALL_POSE_FLYING) {
            // Off the bike, by the way he fell.
            if (rider->fall_pose < FALL_POSE_AT_REST) {
                RR_animPose(node, s_rider_anim_ids[kind].fall + rider->fall_pose, ANIM_FLAG_T_IS_PART, 0.0f, 0.0f);
                bike->crash_anim_timer = 0.0f;
            } else {
                RR_animPose(node, s_rider_anim_ids[kind].fall + rider->fall_pose - 3, ANIM_FLAG_T_IS_PART,
                            bike->crash_anim_timer * 1.33f, 0.0f);
            }
        } else {
            RR_animPose(node, s_rider_anim_ids[kind].fall, ANIM_FLAG_T_IS_PART | ANIM_FLAG_WRAP, bike->crash_timer,
                        0.0f);
        }
        inst = inst->next;
    }
}

// Shows the model of the weapon each figure attacks with, and poses it. During an attack with a weapon that has a
// model: builds the model if another one or none is there (it takes over the place and turn of the old one) and poses
// it by the attack's animation. If the attack has none, the model is freed. Whoever isn't attacking with a model gets
// weapon_posed 0, which keeps it from being drawn.
void RR_weaponsAnimate(void) {
    Inst *inst;
    Rider *rider;
    s32 model;
    Vec4f rot;
    Vec3f pos;

    for (inst = g_rider_insts; inst != NULL; inst = inst->next) {
        rider = inst->owner.rider;
        if (inst->model->flags & NODE_FLAG_HIDDEN) {
            continue;
        }
        if (rider->attack_time != 0.0f) {
            if (rider->attack.model < 0) {
                rider->weapon_model = rider->attack.model;
                if (rider->weapon_node != NULL) {
                    RR_nodeRemoveList(rider->weapon_node);
                    rider->weapon_node = NULL;
                }
            } else {
                model = g_weapon_model_ids[rider->weapon];
                if (model != -1) {
                    if (model != rider->weapon_model) {
                        rider->weapon_model = model;
                        if (rider->weapon_node != NULL) {
                            RR_vec4Copy(&rider->weapon_node->xform->rot, &rot);
                            RR_vec3Copy(&rider->weapon_node->xform->pos, &pos);
                            RR_nodeRemoveList(rider->weapon_node);
                            rider->weapon_node = RR_nodeListBuild(g_weapon_models[model]);
                            RR_vec4Copy(&rot, &rider->weapon_node->xform->rot);
                            RR_vec3Copy(&pos, &rider->weapon_node->xform->pos);
                        } else {
                            rider->weapon_node = RR_nodeListBuild(g_weapon_models[model]);
                        }
                    }
                    RR_weaponAnimPose(rider->weapon_node, rider->move->weapon_anim, ANIM_FLAG_T_IS_PART,
                                      rider->attack_side * rider->attack_anim_time, 0.0f);
                    continue;
                }
            }
        }
        rider->weapon_posed = 0;
    }
}

// Lays skid marks from from towards to, one every step over the length len, all turned by rot. model: index in
// g_decal_models. They stay for ever (frames_left -1), but when the pool is empty the oldest mark goes for a new one.
void RR_skidMarksAdd(Vec3f *to, Vec3f *from, f32 len, Vec4f *rot, s32 model, f32 step) {
    Vec3f dir;
    Vec3f pos;
    Decal *mark;
    f32 dist;

    RR_vec3Sub(to, from, &dir);
    RR_vec3Normalize(&dir);
    for (dist = 0.0f; dist < len; dist += step) {
        mark = RR_decalAlloc();
        if (mark == NULL) {
            RR_decalRemove(&g_decal_oldest);
            mark = RR_decalAlloc();
        }
        mark->model = RR_nodeListBuild(g_decal_models[model]);
        RR_vec3Copy(&dir, &pos);
        RR_vec3Scale(&pos, &pos, dist);
        RR_vec3Add(from, &pos, &pos);
        RR_vec3Copy(&pos, &mark->pos);
        RR_vec4Copy(rot, &mark->rot);
        mark->frames_left = -1;
        mark->type = DECAL_TYPE_SKID_MARK;
        RR_decalPush(&g_decals, mark);
    }
}

// Returns 1 if a wheel is leaving a mark: it slides, or it is a player's and rolls with some sliding (sliding_fract).
static inline s32 wheelSkids(Bike *bike, BikeWheel *wheel) {
    s32 skid = 0;

    if (bike->racer->is_cpu) {
        skid = wheel->state == WHEEL_STATE_SLIDING;
    } else if (wheel->state == WHEEL_STATE_SLIDING ||
               (wheel->state == WHEEL_STATE_ROLLING && wheel->sliding_fract > 0.0f)) {
        skid = 1;
    }
    return skid;
}

// Turns the bikes' wheels, moves them with the suspension and lays skid marks. Called once a frame from RR_raceUpdate
// and, on a split screen, again for each view (see ORIGINAL BUG in RR_raceRender). Leaves out bikes that are slow,
// hidden, hopping or in the air (see ORIGINAL BUG below).
// For the rear wheel, then the front one: if it skids on ground that is neither water nor a vehicle, marks go from its
// last place to this one, lying flat on the ground along the way it went, and a sliding wheel of a player rumbles his
// controller. Then the wheel's angle goes on by its speed (omega) and its model is set to the suspension's travel; the
// front one also moves along the slant of the fork.
void RR_wheelsAnimate(void) {
    Inst *inst = g_bike_insts;
    Racer *racers = g_racers;
    Bike *bike;
    Node *node;
    BikeWheel *wheel;
    f32 len;
    Vec3f turn;
    Vec4f mark_rot;
    Vec3f euler;
    Vec3f along;
    Vec3f rear_side;
    Vec3f front_side;

    turn.z = turn.x = 0.0f;
    if (g_paused != 0) {
        return;
    }
    while (inst != NULL) {
        bike = inst->owner.bike;
        // ORIGINAL BUG (likely): this test is right for the marks, but it leaves out the turning as well. The wheels
        // stand still below 10 m/s and in the air, and the suspension doesn't move them. Meant: only for the marks.
        if (g_skid_marks_on == 0 || bike->body.speed < 10.0f || (inst->model->flags & NODE_FLAG_HIDDEN) ||
            bike->hop_step || bike->airborne_timer > 0.0f) {
            inst = inst->next;
            continue;
        }
        node = RR_nodeFollow(inst->model, inst->model->next_group);
        if (node == NULL) {
            inst = inst->next;
            continue;
        }
        // The rear wheel, the first part of the model.
        wheel = &bike->wheel[WHEEL_REAR];
        if (bike->obj[BIKE_POINT_REAR_WHEEL].surface != SURFACE_WATER &&
            bike->vehicle_under[BIKE_POINT_REAR_WHEEL] == NULL && bike->on_top[BIKE_POINT_REAR_WHEEL] == 0 &&
            wheelSkids(bike, wheel)) {
            if (wheel->state == WHEEL_STATE_SLIDING) {
                if (racers[inst->index].is_cpu == 0) {
                    g_rumble[racers[inst->index].view] = 1;
                }
            }
            RR_vec3Sub(&wheel->pos, &wheel->prev_pos, &along);
            len = RR_vec3Length(&along);
            RR_vec3Normalize(&along);
            RR_vec3Cross(&wheel->normal_axis, &along, &rear_side);
            RR_vec3Normalize(&rear_side);
            RR_vec3Cross(&rear_side, &wheel->normal_axis, &along);
            RR_vec3Normalize(&along);
            RR_axesToEuler(&along, &rear_side, &wheel->normal_axis, &euler);
            RR_eulerToQuat(&euler, &mark_rot);
            RR_skidMarksAdd(&wheel->prev_pos, &wheel->pos, len, &mark_rot, DECAL_MODEL_REAR_SKID, SKID_MARK_STEP);
        }
        wheel->theta += wheel->omega * g_frame_dt;
        turn.y = wheel->theta;
        RR_eulerToQuat(&turn, &node->xform->rot);
        RR_vec3Copy(&((N64Group *)node->data)->pos, &node->xform->pos);
        node->xform->pos.z += RR_clampF(bike->rear_sus_travel * 100.0f, -5.0f, 8.0f) * 0.75f;
        node = RR_nodeFollow(node, node->next_group);
        if (node == NULL) {
            inst = inst->next;
            continue;
        }
        // The front wheel, the same way.
        wheel = &bike->wheel[WHEEL_FRONT];
        if (bike->obj[BIKE_POINT_FRONT_WHEEL].surface != SURFACE_WATER &&
            bike->vehicle_under[BIKE_POINT_FRONT_WHEEL] == NULL && bike->on_top[BIKE_POINT_FRONT_WHEEL] == 0 &&
            wheelSkids(bike, wheel)) {
            if (wheel->state == WHEEL_STATE_SLIDING) {
                if (racers[inst->index].is_cpu == 0) {
                    g_rumble[racers[inst->index].view] = 1;
                }
            }
            RR_vec3Sub(&wheel->pos, &wheel->prev_pos, &along);
            len = RR_vec3Length(&along);
            RR_vec3Normalize(&along);
            RR_vec3Cross(&wheel->normal_axis, &along, &front_side);
            RR_vec3Normalize(&front_side);
            RR_vec3Cross(&front_side, &wheel->normal_axis, &along);
            RR_vec3Normalize(&along);
            RR_axesToEuler(&along, &front_side, &wheel->normal_axis, &euler);
            RR_eulerToQuat(&euler, &mark_rot);
            RR_skidMarksAdd(&wheel->prev_pos, &wheel->pos, len, &mark_rot, DECAL_MODEL_FRONT_SKID, SKID_MARK_STEP);
        }
        wheel->theta += wheel->omega * g_frame_dt;
        turn.y = wheel->theta;
        RR_eulerToQuat(&turn, &node->xform->rot);
        RR_vec3Copy(&((N64Group *)node->data)->pos, &node->xform->pos);
        node->xform->pos.z += RR_clampF(bike->front_sus_travel * 100.0f - 2.0f, -10.0f, 4.0f) * 0.75f;
        node->xform->pos.x -= RR_clampF(bike->front_sus_travel * 100.0f - 2.0f, -10.0f, 4.0f) * 0.75f * 0.352941f;
        inst = inst->next;
    }
}

// Poses the pedestrians who stand, walk or run, by their own animation time. Beyond 3000 units their movements are
// scaled down to a tenth, beyond 6000 they aren't posed. Other states keep the pose they had.
void RR_propsAnimate(void) {
    Inst *inst = g_prop_insts;
    Prop *prop;
    f32 dist;
    f32 scale;

    while (inst != NULL) {
        scale = 1.0f;
        dist = nearestView(inst->lod_dist);
        if (dist > 36000000.0f) {
            inst = inst->next;
            continue;
        }
        if (dist > 8999000.0f) {
            scale = 0.1f;
        }
        prop = inst->owner.prop;
        if (prop->state == PROP_STATE_WALKING) {
            if (prop->walk_kind == WALK_KIND_RUN) {
                RR_animPoseScaled(inst->model, PROP_ANIM_RUN, ANIM_FLAG_T_IS_PART, prop->anim_time, 0.0f, scale);
            } else {
                RR_animPoseScaled(inst->model, PROP_ANIM_WALK, ANIM_FLAG_T_IS_PART, prop->anim_time, 0.0f, scale);
            }
        } else if (prop->state == PROP_STATE_STANDING) {
            RR_animPoseScaled(inst->model, PROP_ANIM_STAND, ANIM_FLAG_T_IS_PART, prop->anim_time, 0.0f, scale);
        }
        inst = inst->next;
    }
}
