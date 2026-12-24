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
    s32 unk8;
    s32 unkC;
    s32 unk10;
    s32 unk14;
    s32 unk18;              // + Bike.unk4E0
    s32 unk1C;
    s32 unk20;
    s32 fall;               // + Rider.unk5D0
    s32 unk28;              // + RacerInfo.unk60, 0 - 3
    s32 unk2C;              // the same from 4 on
    s32 unk30;
    s32 unk34;
} RiderAnims;

typedef char RiderAnims_size_check[(sizeof(RiderAnims) == 0x38) ? 1 : -1];

extern s32 D_800A63C4[];            // model by weapon, -1: none
extern u16 D_800A2192;
extern u16 D_800A65BC;
extern RiderAnims D_800A4F30[];
extern ModelObj *D_800D4318[];
extern ModelObj *D_800D43E8[];          // weapon models
extern Racer D_800D8570[];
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
void func_8001964C(Node *node, s32 anim, s32 flags, f32 t, f32 unused);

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
    Inst *p = D_800A1454;
    Racer *racers = D_800D8570;
    Rider *r;
    Bike *k;
    Node *n;
    s32 kind;
    f32 dist;
    f32 lean;

    if (D_800A2192 != 0) {
        return;
    }
    while (p != NULL) {
        r = p->owner.rider;
        kind = r->kind;
        k = r->bike;
        if (g_view_current == 0) {
            if (r->unk5C8 != 0.0f) {
                r->unk5C4 += g_frame_dt;
            } else if (r->unk5CC != 0.0f) {
                r->unk5C4 += g_frame_dt;
            }
        }
        n = p->model;
        if (n->flags & 1) {
            p = p->next;
            continue;
        }
        if (k->unk7F6 == 0) {
            dist = nearestView(p->lod_dist);
            if (D_8009DC58.base.w < dist) {
                p = p->next;
                continue;
            }
            if (p->lod == p->prev_lod) {
                if (D_8009DC58.base.z < dist) {
                    if ((p->unk40 + g_frame_count) & 3) {
                        p = p->next;
                        continue;
                    }
                } else if (D_8009DC58.base.y < dist) {
                    if ((p->unk40 + g_frame_count) & 1) {
                        p = p->next;
                        continue;
                    }
                }
            }
            if (r->unk5C8 != 0.0f) {
                RR_animPose(n, D_800A4F30[kind].unk1C, 0x100, r->unk5C4 / r->unk5C8, 0.0f);
            } else if (r->unk5CC != 0.0f) {
                RR_animPose(n, D_800A4F30[kind].unk20, 0x100, r->unk5C4 / r->unk5CC, 0.0f);
            } else if (r->unk558 != 0.0f) {
                RR_animPose(n, r->unk568->unk4, 0x100, r->unk54C * r->unk55C, 0.0f);
            } else if (k->unk85C != 0.0f) {
                RR_animPose(n, D_800A4F30[kind].unk34, 0x100, k->unk85C * 0.5f, 0.0f);
            } else if (racers[p->unk40].info != NULL && racers[p->unk40].info->unk5C != 0.0f) {
                RacerInfo *info = racers[p->unk40].info;

                if (info->unk60 != -1) {
                    if (info->unk60 < 4) {
                        RR_animPose(n, D_800A4F30[kind].unk28 + info->unk60, 0x100, info->unk5C * 0.75f, 0.0f);
                    } else {
                        RR_animPose(n, D_800A4F30[kind].unk2C + info->unk60 - 4, 0x100, info->unk5C, 0.0f);
                    }
                } else if (k->body.speed < 10.0f) {
                    if (k->body.speed > 1.5f) {
                        RR_animPoseBlend(n, D_800A4F30[kind].slow, 0x100, 1.0f - k->body.speed * 0.1f, 0.0f,
                                      1.0f - k->body.speed * 0.05f);
                    } else {
                        RR_animPoseBlend(n, D_800A4F30[kind].slow, 0x100, 1.0f, 0.0f, 1.0f);
                    }
                }
                p = p->next;
                continue;
            } else if (k->unk4DC != 0.0f) {
                RR_animPose(n, D_800A4F30[kind].unk18 + k->unk4E0, 0x100, k->unk4DC * 2.0f, 0.0f);
            } else {
                k->unk4A0 = k->unk4A0 * 0.6f + k->unk49C * 0.4f;
                lean = -k->unk4A0 * 1.193f;
                RR_animPose(n, D_800A4F30[kind].lean, 0x100, lean, 0.0f);
                if (D_8009DC58.base.z < dist) {
                    p = p->next;
                    continue;
                }
                RR_animPoseBlend(n, D_800A4F30[kind].unk14, 0x100, k->unk804, 0.0f,
                              (1.0f - fabsf(lean)) * k->unk804 * 0.5f);
                if (D_8009DC58.base.z < dist) {
                    p = p->next;
                    continue;
                }
                if (k->unk4D4 > 0.0f) {
                    RR_animPoseBlend(n, D_800A4F30[kind].unk10, 0x100, k->unk4D4 * 2.0f, 0.0f, k->unk4D4);
                } else if (k->unk4C8 > 0.0f) {
                    RR_animPoseBlend(n, D_800A4F30[kind].unkC, 0x100, k->unk4C8 * 2.0f, 0.0f, k->unk4D4);
                } else if (k->body.speed < 10.0f) {
                    if (k->body.speed > 1.5f) {
                        RR_animPoseBlend(n, D_800A4F30[kind].slow, 0x100, 1.0f - k->body.speed * 0.1f, 0.0f,
                                      1.0f - k->body.speed * 0.05f);
                    } else {
                        RR_animPoseBlend(n, D_800A4F30[kind].slow, 0x100, 1.0f, 0.0f, 1.0f);
                    }
                } else if (k->unk4F4 > 0.0f) {
                    RR_animPoseAdd(n, D_800A4F30[kind].unk8, 0x100, k->unk4F4 * 0.5f, 0.0f);
                }
                p = p->next;
                continue;
            }
        } else if (r->unk5D0 != 0) {
            if (r->unk5D0 < 4) {
                RR_animPose(n, D_800A4F30[kind].fall + r->unk5D0, 0x100, 0.0f, 0.0f);
                k->unk4D0 = 0.0f;
            } else {
                RR_animPose(n, D_800A4F30[kind].fall + r->unk5D0 - 3, 0x100, k->unk4D0 * 1.33f, 0.0f);
            }
        } else {
            RR_animPose(n, D_800A4F30[kind].fall, 0x900, k->unk4CC, 0.0f);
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

    for (p = D_800A1454; p != NULL; p = p->next) {
        r = p->owner.rider;
        if (p->model->flags & 1) {
            continue;
        }
        if (r->unk558 != 0.0f) {
            if (r->attack.model < 0) {
                r->unk5B8 = r->attack.model;
                if (r->unk5BC != NULL) {
                    RR_nodeRemoveList(r->unk5BC);
                    r->unk5BC = NULL;
                }
            } else {
                id = D_800A63C4[r->unk564];
                if (id != -1) {
                    if (id != r->unk5B8) {
                        r->unk5B8 = id;
                        if (r->unk5BC != NULL) {
                            RR_vec4Copy(&r->unk5BC->xform->rot, &rot);
                            RR_vec3Copy(&r->unk5BC->xform->pos, &pos);
                            RR_nodeRemoveList(r->unk5BC);
                            r->unk5BC = RR_nodeListBuild(D_800D43E8[id]);
                            RR_vec4Copy(&rot, &r->unk5BC->xform->rot);
                            RR_vec3Copy(&pos, &r->unk5BC->xform->pos);
                        } else {
                            r->unk5BC = RR_nodeListBuild(D_800D43E8[id]);
                        }
                    }
                    func_8001964C(r->unk5BC, r->unk568->unk3C, 0x100, r->unk54C * r->unk55C, 0.0f);
                    continue;
                }
            }
        }
        r->unk5B6 = 0;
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
        e = func_80079BB4();
        if (e == NULL) {
            func_80079BE4(&D_800DACC0);
            e = func_80079BB4();
        }
        e->model = RR_nodeListBuild(D_800D4318[model]);
        RR_vec3Copy(&dir, &pos);
        RR_vec3Scale(&pos, &pos, d);
        RR_vec3Add(b, &pos, &pos);
        RR_vec3Copy(&pos, &e->pos);
        RR_vec4Copy(rot, &e->rot);
        e->unk24 = -1;
        e->type = 2;
        func_80079CCC(&D_800A76B0, e);
    }
}

// 1 if a wheel is leaving a mark.
static inline s32 wheelSkids(Bike *k, BikeWheel *pt) {
    s32 skid = 0;

    if (k->racer->unk26) {
        skid = pt->unk20 == 3;
    } else if (pt->unk20 == 3 || (pt->unk20 == 2 && pt->unkB0 > 0.0f)) {
        skid = 1;
    }
    return skid;
}

// Turns the wheels, moves them with the suspension and lays skid marks.
void RR_wheelsAnimate(void) {
    Inst *p = D_800A1450;
    Racer *racers = D_800D8570;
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
    if (D_800A2192 != 0) {
        return;
    }
    while (p != NULL) {
        k = p->owner.bike;
        if (D_800A65BC == 0 || k->body.speed < 10.0f || (p->model->flags & 1) || k->unk818 || k->unk4D4 > 0.0f) {
            p = p->next;
            continue;
        }
        n = RR_nodeFollow(p->model, p->model->unk2);
        if (n == NULL) {
            p = p->next;
            continue;
        }
        pt = &k->wheel[1];
        if (k->obj[1].surface != 13 && k->unk564[1] == NULL && k->unk578[1] == 0 && wheelSkids(k, pt)) {
            if (pt->unk20 == 3) {
                if (racers[p->unk40].unk26 == 0) {
                    D_800B0AA8[racers[p->unk40].unk8] = 1;
                }
            }
            RR_vec3Sub(&pt->unk40, &pt->unk34, &z);
            len = RR_vec3Length(&z);
            RR_vec3Normalize(&z);
            RR_vec3Cross(&pt->unk98, &z, &x);
            RR_vec3Normalize(&x);
            RR_vec3Cross(&x, &pt->unk98, &z);
            RR_vec3Normalize(&z);
            RR_axesToEuler(&z, &x, &pt->unk98, &e);
            RR_eulerToQuat(&e, &q);
            RR_skidMarksAdd(&pt->unk34, &pt->unk40, len, &q, 4, 0.72f);
        }
        pt->unk2C += pt->unk28 * g_frame_dt;
        turn.y = pt->unk2C;
        RR_eulerToQuat(&turn, &n->xform->rot);
        RR_vec3Copy(&((Obj12 *)n->data)->pos, &n->xform->pos);
        n->xform->pos.z += RR_clampF(k->unk560 * 100.0f, -5.0f, 8.0f) * 0.75f;
        n = RR_nodeFollow(n, n->unk2);
        if (n == NULL) {
            p = p->next;
            continue;
        }
        pt = &k->wheel[0];
        if (k->obj[0].surface != 13 && k->unk564[0] == NULL && k->unk578[0] == 0 && wheelSkids(k, pt)) {
            if (pt->unk20 == 3) {
                if (racers[p->unk40].unk26 == 0) {
                    D_800B0AA8[racers[p->unk40].unk8] = 1;
                }
            }
            RR_vec3Sub(&pt->unk40, &pt->unk34, &z);
            len = RR_vec3Length(&z);
            RR_vec3Normalize(&z);
            RR_vec3Cross(&pt->unk98, &z, &x2);
            RR_vec3Normalize(&x2);
            RR_vec3Cross(&x2, &pt->unk98, &z);
            RR_vec3Normalize(&z);
            RR_axesToEuler(&z, &x2, &pt->unk98, &e);
            RR_eulerToQuat(&e, &q);
            RR_skidMarksAdd(&pt->unk34, &pt->unk40, len, &q, 3, 0.72f);
        }
        pt->unk2C += pt->unk28 * g_frame_dt;
        turn.y = pt->unk2C;
        RR_eulerToQuat(&turn, &n->xform->rot);
        RR_vec3Copy(&((Obj12 *)n->data)->pos, &n->xform->pos);
        n->xform->pos.z += RR_clampF(k->unk55C * 100.0f - 2.0f, -10.0f, 4.0f) * 0.75f;
        n->xform->pos.x -= RR_clampF(k->unk55C * 100.0f - 2.0f, -10.0f, 4.0f) * 0.75f * 0.352941f;
        p = p->next;
    }
}

// Poses the props that move (types 1 and 3), up to a distance of 6000.
void RR_propsAnimate(void) {
    Inst *p = D_800A1458;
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
        if (q->unkC == 3) {
            if (q->unk304 == 1) {
                RR_animPoseScaled(p->model, 0x53, 0x100, q->unk310, 0.0f, step);
            } else {
                RR_animPoseScaled(p->model, 0x52, 0x100, q->unk310, 0.0f, step);
            }
        } else if (q->unkC == 1) {
            RR_animPoseScaled(p->model, 0x54, 0x100, q->unk310, 0.0f, step);
        }
        p = p->next;
    }
}
