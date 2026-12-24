// Animation of the race's model instances (0x8005AEE0 - 0x8005C00C): the figures on the bikes, what
// they hold, the bikes' wheels (and the marks they leave) and the animated props.
#include "common.h"
#include "bike.h"
#include "decal.h"
#include "model.h"
#include "pad.h"
#include "race.h"
#include "road.h"
#include "state.h"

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
    s32 unk30;
    s32 start;              // kick-starts the engine
} RiderAnims;

typedef char RiderAnims_size_check[(sizeof(RiderAnims) == 0x38) ? 1 : -1];

extern s32 s_weapon_model_ids[];            // model by weapon, -1: none
extern u16 g_paused;
extern u16 g_skid_marks_on;
extern RiderAnims s_rider_anim_ids[];
extern ModelObj *g_decal_models[];
extern ModelObj *g_weapon_models[];
extern Racer g_racers[];
extern s32 g_view_current;
extern s32 g_view_count;

void RR_vec3Cross(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);
f32 RR_clampF(f32 x, f32 min, f32 max);
Node *RR_nodeFollow(Node *n, s16 link);
void RR_nodeRemoveList(Node *n);
Node *RR_nodeListBuild(ModelObj *obj);
// Pose a model from keyframes (anim.c).
void RR_animPose(Node *node, s32 anim, s32 flags, f32 t, f32 unused);
void RR_animPoseScaled(Node *node, s32 anim, s32 flags, f32 t, f32 unused, f32 scale);
void RR_animPoseBlend(Node *node, s32 anim, s32 flags, f32 t, f32 unused, f32 weight);
void RR_animPoseAdd(Node *node, s32 anim, s32 flags, f32 t, f32 unused);
void RR_weaponAnimPose(Node *node, s32 anim, s32 flags, f32 t, f32 unused);

// The squared distance to the nearest view, from an instance's distances.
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

// Poses every figure: a fall, a mount, an attack, a celebration or the lean of plain riding.
void RR_ridersAnimate(void) {
    Inst *p = g_rider_insts;
    Racer *racers = g_racers;
    Rider *r;
    Bike *k;
    Node *n;
    s32 kind;
    f32 dist;
    f32 lean;

    if (g_paused != 0) {
        return;
    }
    while (p != NULL) {
        r = p->owner.rider;
        kind = r->kind;
        k = r->bike;
        if (g_view_current == 0) {
            if (r->blind_time != 0.0f) {
                r->daze_timer += g_frame_dt;
            } else if (r->stun_time != 0.0f) {
                r->daze_timer += g_frame_dt;
            }
        }
        n = p->model;
        if (n->flags & NODE_FLAG_HIDDEN) {
            p = p->next;
            continue;
        }
        if (k->tumbling == 0) {
            dist = nearestView(p->lod_dist);
            if (g_lod_dists.base.w < dist) {
                p = p->next;
                continue;
            }
            if (p->lod == p->prev_lod) {
                if (g_lod_dists.base.z < dist) {
                    if ((p->index + g_frame_count) & 3) {
                        p = p->next;
                        continue;
                    }
                } else if (g_lod_dists.base.y < dist) {
                    if ((p->index + g_frame_count) & 1) {
                        p = p->next;
                        continue;
                    }
                }
            }
            if (r->blind_time != 0.0f) {
                RR_animPose(n, s_rider_anim_ids[kind].blinded, ANIM_FLAG_T_IS_PART, r->daze_timer / r->blind_time,
                            0.0f);
            } else if (r->stun_time != 0.0f) {
                RR_animPose(n, s_rider_anim_ids[kind].stunned, ANIM_FLAG_T_IS_PART, r->daze_timer / r->stun_time, 0.0f);
            } else if (r->attack_time != 0.0f) {
                RR_animPose(n, r->move->anim, ANIM_FLAG_T_IS_PART, r->attack_side * r->attack_anim_time, 0.0f);
            } else if (k->start_timer != 0.0f) {
                RR_animPose(n, s_rider_anim_ids[kind].start, ANIM_FLAG_T_IS_PART, k->start_timer * 0.5f, 0.0f);
            } else if (racers[p->index].info != NULL && racers[p->index].info->pose_time != 0.0f) {
                RacerInfo *info = racers[p->index].info;

                if (info->pose != -1) {
                    if (info->pose < 4) {
                        RR_animPose(n, s_rider_anim_ids[kind].finish + info->pose, ANIM_FLAG_T_IS_PART,
                                    info->pose_time * 0.75f, 0.0f);
                    } else {
                        RR_animPose(n, s_rider_anim_ids[kind].finish_b + info->pose - 4, ANIM_FLAG_T_IS_PART,
                                    info->pose_time, 0.0f);
                    }
                } else if (k->body.speed < 10.0f) {
                    if (k->body.speed > 1.5f) {
                        RR_animPoseBlend(n, s_rider_anim_ids[kind].slow, ANIM_FLAG_T_IS_PART,
                                         1.0f - k->body.speed * 0.1f, 0.0f, 1.0f - k->body.speed * 0.05f);
                    } else {
                        RR_animPoseBlend(n, s_rider_anim_ids[kind].slow, ANIM_FLAG_T_IS_PART, 1.0f, 0.0f, 1.0f);
                    }
                }
                p = p->next;
                continue;
            } else if (k->slide_timer != 0.0f) {
                RR_animPose(n, s_rider_anim_ids[kind].slide + k->slide_anim, ANIM_FLAG_T_IS_PART, k->slide_timer * 2.0f,
                            0.0f);
            } else {
                k->anim_lean = k->anim_lean * 0.6f + k->desired_roll * 0.4f;
                lean = -k->anim_lean * 1.193f;
                RR_animPose(n, s_rider_anim_ids[kind].lean, ANIM_FLAG_T_IS_PART, lean, 0.0f);
                if (g_lod_dists.base.z < dist) {
                    p = p->next;
                    continue;
                }
                RR_animPoseBlend(n, s_rider_anim_ids[kind].pitch, ANIM_FLAG_T_IS_PART, k->stick_pitch, 0.0f,
                              (1.0f - fabsf(lean)) * k->stick_pitch * 0.5f);
                if (g_lod_dists.base.z < dist) {
                    p = p->next;
                    continue;
                }
                if (k->airborne_timer > 0.0f) {
                    RR_animPoseBlend(n, s_rider_anim_ids[kind].airborne, ANIM_FLAG_T_IS_PART, k->airborne_timer * 2.0f,
                                     0.0f, k->airborne_timer);
                } else if (k->wheelie_timer > 0.0f) {
                    RR_animPoseBlend(n, s_rider_anim_ids[kind].wheelie, ANIM_FLAG_T_IS_PART, k->wheelie_timer * 2.0f,
                                     0.0f, k->airborne_timer);
                } else if (k->body.speed < 10.0f) {
                    if (k->body.speed > 1.5f) {
                        RR_animPoseBlend(n, s_rider_anim_ids[kind].slow, ANIM_FLAG_T_IS_PART,
                                         1.0f - k->body.speed * 0.1f, 0.0f, 1.0f - k->body.speed * 0.05f);
                    } else {
                        RR_animPoseBlend(n, s_rider_anim_ids[kind].slow, ANIM_FLAG_T_IS_PART, 1.0f, 0.0f, 1.0f);
                    }
                } else if (k->brake_timer > 0.0f) {
                    RR_animPoseAdd(n, s_rider_anim_ids[kind].brake, ANIM_FLAG_T_IS_PART, k->brake_timer * 0.5f, 0.0f);
                }
                p = p->next;
                continue;
            }
        } else if (r->fall_pose != FALL_POSE_FLYING) {
            if (r->fall_pose < FALL_POSE_AT_REST) {
                RR_animPose(n, s_rider_anim_ids[kind].fall + r->fall_pose, ANIM_FLAG_T_IS_PART, 0.0f, 0.0f);
                k->crash_anim_timer = 0.0f;
            } else {
                RR_animPose(n, s_rider_anim_ids[kind].fall + r->fall_pose - 3, ANIM_FLAG_T_IS_PART,
                            k->crash_anim_timer * 1.33f, 0.0f);
            }
        } else {
            RR_animPose(n, s_rider_anim_ids[kind].fall, ANIM_FLAG_T_IS_PART | ANIM_FLAG_WRAP, k->crash_timer, 0.0f);
        }
        p = p->next;
    }
}

// Shows the model of the weapon each figure attacks with, and poses it.
void RR_weaponsAnimate(void) {
    Inst *p;
    Rider *r;
    s32 id;
    Vec4f rot;
    Vec3f pos;

    for (p = g_rider_insts; p != NULL; p = p->next) {
        r = p->owner.rider;
        if (p->model->flags & NODE_FLAG_HIDDEN) {
            continue;
        }
        if (r->attack_time != 0.0f) {
            if (r->attack.model < 0) {
                r->weapon_model = r->attack.model;
                if (r->weapon_node != NULL) {
                    RR_nodeRemoveList(r->weapon_node);
                    r->weapon_node = NULL;
                }
            } else {
                id = s_weapon_model_ids[r->weapon];
                if (id != -1) {
                    if (id != r->weapon_model) {
                        r->weapon_model = id;
                        if (r->weapon_node != NULL) {
                            RR_vec4Copy(&r->weapon_node->xform->rot, &rot);
                            RR_vec3Copy(&r->weapon_node->xform->pos, &pos);
                            RR_nodeRemoveList(r->weapon_node);
                            r->weapon_node = RR_nodeListBuild(g_weapon_models[id]);
                            RR_vec4Copy(&rot, &r->weapon_node->xform->rot);
                            RR_vec3Copy(&pos, &r->weapon_node->xform->pos);
                        } else {
                            r->weapon_node = RR_nodeListBuild(g_weapon_models[id]);
                        }
                    }
                    RR_weaponAnimPose(r->weapon_node, r->move->weapon_anim, ANIM_FLAG_T_IS_PART,
                                      r->attack_side * r->attack_anim_time, 0.0f);
                    continue;
                }
            }
        }
        r->weapon_posed = 0;
    }
}

// Lays marks from b towards a, one every step, over len.
void RR_skidMarksAdd(Vec3f *a, Vec3f *b, f32 len, Vec4f *rot, s32 model, f32 step) {
    Vec3f dir;
    Vec3f pos;
    Decal *e;
    f32 d;

    RR_vec3Sub(a, b, &dir);
    RR_vec3Normalize(&dir);
    for (d = 0.0f; d < len; d += step) {
        e = RR_decalAlloc();
        if (e == NULL) {
            RR_decalRemove(&g_decal_oldest);
            e = RR_decalAlloc();
        }
        e->model = RR_nodeListBuild(g_decal_models[model]);
        RR_vec3Copy(&dir, &pos);
        RR_vec3Scale(&pos, &pos, d);
        RR_vec3Add(b, &pos, &pos);
        RR_vec3Copy(&pos, &e->pos);
        RR_vec4Copy(rot, &e->rot);
        e->frames_left = -1;
        e->type = DECAL_TYPE_SKID_MARK;
        RR_decalPush(&g_decals, e);
    }
}

// 1 if a wheel is leaving a mark.
static inline s32 wheelSkids(Bike *k, BikeWheel *pt) {
    s32 skid = 0;

    if (k->racer->is_cpu) {
        skid = pt->state == WHEEL_STATE_SLIDING;
    } else if (pt->state == WHEEL_STATE_SLIDING || (pt->state == WHEEL_STATE_ROLLING && pt->sliding_fract > 0.0f)) {
        skid = 1;
    }
    return skid;
}

// Turns the wheels, moves them with the suspension and lays skid marks.
void RR_wheelsAnimate(void) {
    Inst *p = g_bike_insts;
    Racer *racers = g_racers;
    Bike *k;
    Node *n;
    BikeWheel *pt;
    f32 len;
    Vec3f turn;
    Vec4f q;
    Vec3f e;
    Vec3f z;
    Vec3f x;
    Vec3f x2;

    turn.z = turn.x = 0.0f;
    if (g_paused != 0) {
        return;
    }
    while (p != NULL) {
        k = p->owner.bike;
        if (g_skid_marks_on == 0 || k->body.speed < 10.0f || (p->model->flags & NODE_FLAG_HIDDEN) || k->hop_step ||
            k->airborne_timer > 0.0f) {
            p = p->next;
            continue;
        }
        n = RR_nodeFollow(p->model, p->model->next_group);
        if (n == NULL) {
            p = p->next;
            continue;
        }
        pt = &k->wheel[WHEEL_REAR];
        if (k->obj[BIKE_POINT_REAR_WHEEL].surface != SURFACE_WATER && k->vehicle_under[BIKE_POINT_REAR_WHEEL] == NULL &&
            k->on_top[BIKE_POINT_REAR_WHEEL] == 0 && wheelSkids(k, pt)) {
            if (pt->state == WHEEL_STATE_SLIDING) {
                if (racers[p->index].is_cpu == 0) {
                    g_rumble[racers[p->index].view] = 1;
                }
            }
            RR_vec3Sub(&pt->pos, &pt->prev_pos, &z);
            len = RR_vec3Length(&z);
            RR_vec3Normalize(&z);
            RR_vec3Cross(&pt->normal_axis, &z, &x);
            RR_vec3Normalize(&x);
            RR_vec3Cross(&x, &pt->normal_axis, &z);
            RR_vec3Normalize(&z);
            RR_axesToEuler(&z, &x, &pt->normal_axis, &e);
            RR_eulerToQuat(&e, &q);
            RR_skidMarksAdd(&pt->prev_pos, &pt->pos, len, &q, 4, 0.72f);
        }
        pt->theta += pt->omega * g_frame_dt;
        turn.y = pt->theta;
        RR_eulerToQuat(&turn, &n->xform->rot);
        RR_vec3Copy(&((N64Group *)n->data)->pos, &n->xform->pos);
        n->xform->pos.z += RR_clampF(k->rear_sus_travel * 100.0f, -5.0f, 8.0f) * 0.75f;
        n = RR_nodeFollow(n, n->next_group);
        if (n == NULL) {
            p = p->next;
            continue;
        }
        pt = &k->wheel[WHEEL_FRONT];
        if (k->obj[BIKE_POINT_FRONT_WHEEL].surface != SURFACE_WATER &&
            k->vehicle_under[BIKE_POINT_FRONT_WHEEL] == NULL && k->on_top[BIKE_POINT_FRONT_WHEEL] == 0 &&
            wheelSkids(k, pt)) {
            if (pt->state == WHEEL_STATE_SLIDING) {
                if (racers[p->index].is_cpu == 0) {
                    g_rumble[racers[p->index].view] = 1;
                }
            }
            RR_vec3Sub(&pt->pos, &pt->prev_pos, &z);
            len = RR_vec3Length(&z);
            RR_vec3Normalize(&z);
            RR_vec3Cross(&pt->normal_axis, &z, &x2);
            RR_vec3Normalize(&x2);
            RR_vec3Cross(&x2, &pt->normal_axis, &z);
            RR_vec3Normalize(&z);
            RR_axesToEuler(&z, &x2, &pt->normal_axis, &e);
            RR_eulerToQuat(&e, &q);
            RR_skidMarksAdd(&pt->prev_pos, &pt->pos, len, &q, 3, 0.72f);
        }
        pt->theta += pt->omega * g_frame_dt;
        turn.y = pt->theta;
        RR_eulerToQuat(&turn, &n->xform->rot);
        RR_vec3Copy(&((N64Group *)n->data)->pos, &n->xform->pos);
        n->xform->pos.z += RR_clampF(k->front_sus_travel * 100.0f - 2.0f, -10.0f, 4.0f) * 0.75f;
        n->xform->pos.x -= RR_clampF(k->front_sus_travel * 100.0f - 2.0f, -10.0f, 4.0f) * 0.75f * 0.352941f;
        p = p->next;
    }
}

// Poses the props that move (standing and walking), up to a distance of 6000.
void RR_propsAnimate(void) {
    Inst *p = g_prop_insts;
    Prop *q;
    f32 dist;
    f32 step;

    while (p != NULL) {
        step = 1.0f;
        dist = nearestView(p->lod_dist);
        if (dist > 36000000.0f) {
            p = p->next;
            continue;
        }
        if (dist > 8999000.0f) {
            step = 0.1f;
        }
        q = p->owner.prop;
        if (q->state == PROP_STATE_WALKING) {
            if (q->walk_kind == 1) {
                RR_animPoseScaled(p->model, 0x53, ANIM_FLAG_T_IS_PART, q->anim_time, 0.0f, step);
            } else {
                RR_animPoseScaled(p->model, 0x52, ANIM_FLAG_T_IS_PART, q->anim_time, 0.0f, step);
            }
        } else if (q->state == PROP_STATE_STANDING) {
            RR_animPoseScaled(p->model, 0x54, ANIM_FLAG_T_IS_PART, q->anim_time, 0.0f, step);
        }
        p = p->next;
    }
}
