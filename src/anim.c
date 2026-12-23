// Animation: poses a model's nodes from keyframes (0x80018020 - 0x80019B2C).
// The five pose functions share their arguments and most of their code:
//   node    the model's node list; each type-0x12 node is one bone, a type-0x13 node starts a model
//   anim    which animation
//   flags   1: don't touch bones 0-6, 2: don't touch the others (blend and add only), 4: mirror (set by
//           t < 0), 0x100: t is the place in the animation (0 to 1), else each cursor runs by 1/600
//           a call, 0x800: t wraps instead of stopping at 1
//   unused  every caller passes something, nothing reads it
#include "common.h"
#include "model.h"

// Where one bone of an animation is in its keys.
typedef struct AnimCursor {
    u8 pad0[0xE];
    s8 rot_count;
    s8 pos_count;
    s32 rot_key;            // 0x10
    f32 rot_time;           // 0x14
    s32 pos_key;            // 0x18
    f32 pos_time;           // 0x1C
} AnimCursor; // 0x20

typedef struct RotKey {
    Vec4c rot;
    s16 time;
    s16 unk6;
} RotKey; // 0x8

typedef struct PosKey {
    Vec3s pos;
    s16 time;
} PosKey; // 0x8

// One bone of an animation.
typedef struct AnimTrack {
    AnimCursor *cur;
    RotKey *rot;
    PosKey *pos;
} AnimTrack; // 0xC

extern s32 D_8009DBF8;
extern s32 D_8009DC00[11];     // each bone's mirror image
extern s32 D_8009DC2C;
extern AnimTrack D_800B74B0[][85][11];
extern AnimTrack D_800BA088[][4];
extern f32 D_8009DBF0;
extern f32 D_8009DBF4;

Node *RR_nodeFollow(Node *n, s16 link);
void RR_vec3Scale(Vec3f *v, Vec3f *out, f32 s);
void RR_vec3Add(Vec3f *a, Vec3f *b, Vec3f *out);
void RR_vec3Lerp(Vec3f *a, Vec3f *b, Vec3f *out, f32 t);
void RR_vec3sLerp(Vec3s *a, Vec3s *b, Vec3f *out, f32 t);
void RR_vec3sToVec3f(Vec3s *in, Vec3f *out);
void RR_vec4cToVec4f(Vec4c *in, Vec4f *out);
void RR_quatMul(Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatSlerp(f32 t, Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatSlerpPacked(f32 t, Vec4c *a, Vec4c *b, Vec4f *out);

void func_80018020(s32 x) {
    D_8009DC2C = x;
}

// Clears four fields of every object in the current set.
void func_8001802C(void) {
    s32 i;
    s32 j;

    for (i = 0; i < D_8009DBF8; i++) {
        for (j = 0; j < 11; j++) {
            D_800B74B0[D_8009DC2C][i][j].cur->rot_key = 0;
            D_800B74B0[D_8009DC2C][i][j].cur->pos_key = 0;
            D_800B74B0[D_8009DC2C][i][j].cur->rot_time = 0.0f;
            D_800B74B0[D_8009DC2C][i][j].cur->pos_time = 0.0f;
        }
    }
}

void func_800180C4(f32 x) {
    if (x < 166.66666667) {
        D_8009DBF0 = x;
        D_8009DBF4 = D_8009DBF4 * 0.9f + x * 0.1f;
    }
}

// Poses the model.
void RR_animPose(Node *node, s32 anim, s32 flags, f32 t, f32 unused) {
    AnimTrack *track;
    RotKey *rot = NULL;
    PosKey *pos;
    s32 bone = -1;
    f32 time;
    f32 d;
    s32 k;

    while (node != NULL) {
        switch (node->type) {
        case 0x13:
            bone = -1;
            if (t < 0.0f) {
                flags |= 4;
                t = -t;
            }
            if (t > 1.0f) {
                if (flags & 0x800) {
                    t -= (s32)t;
                } else {
                    t = 1.0f;
                }
            }
            break;
        case 0x12:
            bone++;
            if (flags & 4) {
                track = &D_800B74B0[D_8009DC2C][anim][D_8009DC00[bone]];
            } else {
                track = &D_800B74B0[D_8009DC2C][anim][bone];
            }
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *n = &track->cur->rot_count;
                s32 *key = &track->cur->rot_key;

                *cur_time += 0.0016666667f;
                rot = track->rot;
                if (flags & 0x100) {
                    time = rot[*n - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *key = 0;
                while (time < rot[*key].time || time > rot[*key + 1].time) {
                    if (time > rot[*key + 1].time) {
                        (*key)++;
                        if (*key == *n - 1) {
                            *key = 0;
                            *cur_time = 0.0f;
                            break;
                        }
                    } else {
                        (*key)--;
                        if (*key == -1) {
                            *key = *n - 2;
                            break;
                        }
                    }
                }
                k = *key;
                d = rot[k + 1].time - rot[k].time;
                if (d != 0.0f) {
                    RR_quatSlerpPacked((time - rot[k].time) / d, &rot[k].rot, &rot[k + 1].rot, &node->xform->rot);
                } else {
                    RR_vec4cToVec4f(&rot[k].rot, &node->xform->rot);
                }
            } else {
                node->xform->rot.x = node->xform->rot.y = node->xform->rot.z = 0.0f;
                node->xform->rot.w = 1.0f;
            }
            if (track->cur->pos_count) {
                f32 *cur_time = &track->cur->pos_time;
                s8 *n = &track->cur->pos_count;
                s32 *key = &track->cur->pos_key;

                *cur_time += 0.0016666667f;
                pos = track->pos;
                if (flags & 0x100) {
                    time = pos[*n - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *key = 0;
                while (time < pos[*key].time || time > pos[*key + 1].time) {
                    if (time > pos[*key + 1].time) {
                        (*key)++;
                        if (*key == *n - 1) {
                            *key = 0;
                            *cur_time = 0.0f;
                        }
                    } else {
                        (*key)--;
                        if (*key == -1) {
                            *key = *n - 2;
                        }
                    }
                }
                k = *key;
                d = rot[k + 1].time - rot[k].time;      // the rotation's keys, as in the ROM
                if (d != 0.0f) {
                    time = (time - pos[k].time) / d;
                    RR_vec3sLerp(&pos[k].pos, &pos[k + 1].pos, &node->xform->pos, time);
                } else {
                    RR_vec3sToVec3f(&pos[k].pos, &node->xform->pos);
                }
            } else {
                node->xform->pos.x = node->xform->pos.y = node->xform->pos.z = 0.0f;
            }
            if (flags & 4) {
                node->xform->rot.x = -node->xform->rot.x;
                node->xform->rot.z = -node->xform->rot.z;
                node->xform->pos.y = -node->xform->pos.y;
            }
            break;
        }
        node = RR_nodeFollow(node, node->unk2);
    }
}

// RR_animPose, with the positions scaled.
void RR_animPoseScaled(Node *node, s32 anim, s32 flags, f32 t, f32 unused, f32 scale) {
    AnimTrack *track;
    RotKey *rot = NULL;
    PosKey *pos;
    s32 bone = -1;
    f32 time;
    f32 d;
    s32 k;

    while (node != NULL) {
        switch (node->type) {
        case 0x13:
            bone = -1;
            if (t < 0.0f) {
                flags |= 4;
                t = -t;
            }
            if (t > 1.0f) {
                if (flags & 0x800) {
                    t -= (s32)t;
                } else {
                    t = 1.0f;
                }
            }
            break;
        case 0x12:
            bone++;
            if (flags & 4) {
                track = &D_800B74B0[D_8009DC2C][anim][D_8009DC00[bone]];
            } else {
                track = &D_800B74B0[D_8009DC2C][anim][bone];
            }
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *n = &track->cur->rot_count;
                s32 *key = &track->cur->rot_key;

                *cur_time += 0.0016666667f;
                rot = track->rot;
                if (flags & 0x100) {
                    time = rot[*n - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *key = 0;
                while (time < rot[*key].time || time > rot[*key + 1].time) {
                    if (time > rot[*key + 1].time) {
                        (*key)++;
                        if (*key == *n - 1) {
                            *key = 0;
                            *cur_time = 0.0f;
                            break;
                        }
                    } else {
                        (*key)--;
                        if (*key == -1) {
                            *key = *n - 2;
                            break;
                        }
                    }
                }
                k = *key;
                d = rot[k + 1].time - rot[k].time;
                if (d != 0.0f) {
                    RR_quatSlerpPacked((time - rot[k].time) / d, &rot[k].rot, &rot[k + 1].rot, &node->xform->rot);
                } else {
                    RR_vec4cToVec4f(&rot[k].rot, &node->xform->rot);
                }
            } else {
                node->xform->rot.x = node->xform->rot.y = node->xform->rot.z = 0.0f;
                node->xform->rot.w = 1.0f;
            }
            if (track->cur->pos_count) {
                f32 *cur_time = &track->cur->pos_time;
                s8 *n = &track->cur->pos_count;
                s32 *key = &track->cur->pos_key;

                *cur_time += 0.0016666667f;
                pos = track->pos;
                if (flags & 0x100) {
                    time = pos[*n - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *key = 0;
                while (time < pos[*key].time || time > pos[*key + 1].time) {
                    if (time > pos[*key + 1].time) {
                        (*key)++;
                        if (*key == *n - 1) {
                            *key = 0;
                            *cur_time = 0.0f;
                        }
                    } else {
                        (*key)--;
                        if (*key == -1) {
                            *key = *n - 2;
                        }
                    }
                }
                k = *key;
                d = rot[k + 1].time - rot[k].time;      // the rotation's keys, as in the ROM
                if (d != 0.0f) {
                    time = (time - pos[k].time) / d;
                    RR_vec3sLerp(&pos[k].pos, &pos[k + 1].pos, &node->xform->pos, time);
                } else {
                    RR_vec3sToVec3f(&pos[k].pos, &node->xform->pos);
                }
                RR_vec3Scale(&node->xform->pos, &node->xform->pos, scale);
            } else {
                node->xform->pos.x = node->xform->pos.y = node->xform->pos.z = 0.0f;
            }
            if (flags & 4) {
                node->xform->rot.x = -node->xform->rot.x;
                node->xform->rot.z = -node->xform->rot.z;
                node->xform->pos.y = -node->xform->pos.y;
            }
            break;
        }
        node = RR_nodeFollow(node, node->unk2);
    }
}

// Moves the current pose towards the animation by weight (0 to 1).
void RR_animPoseBlend(Node *node, s32 anim, s32 flags, f32 t, f32 unused, f32 weight) {
    AnimTrack *track;
    RotKey *rot = NULL;
    PosKey *pos;
    s32 bone = -1;
    Vec4f q;
    Vec3f p;
    f32 time;
    f32 d;
    s32 k;

    while (node != NULL) {
        switch (node->type) {
        case 0x13:
            bone = -1;
            if (t < 0.0f) {
                flags |= 4;
                t = -t;
            }
            if (t > 1.0f) {
                if (flags & 0x800) {
                    t -= (s32)t;
                } else {
                    t = 1.0f;
                }
            }
            break;
        case 0x12:
            bone++;
            if (flags & 4) {
                track = &D_800B74B0[D_8009DC2C][anim][D_8009DC00[bone]];
            } else {
                track = &D_800B74B0[D_8009DC2C][anim][bone];
            }
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *n = &track->cur->rot_count;
                s32 *key = &track->cur->rot_key;

                *cur_time += 0.0016666667f;
                rot = track->rot;
                if (flags & 0x100) {
                    time = rot[*n - 1].time * t;
                } else {
                    time = *cur_time;
                }
                while (time < rot[*key].time || time > rot[*key + 1].time) {
                    if (time > rot[*key + 1].time) {
                        (*key)++;
                        if (*key == *n - 1) {
                            *key = 0;
                            *cur_time = 0.0f;
                            break;
                        }
                    } else {
                        (*key)--;
                        if (*key == -1) {
                            *key = *n - 2;
                            break;
                        }
                    }
                }
                k = *key;
                d = rot[k + 1].time - rot[k].time;
                if (d != 0.0f) {
                    RR_quatSlerpPacked((time - rot[k].time) / d, &rot[k].rot, &rot[k + 1].rot, &q);
                } else {
                    RR_vec4cToVec4f(&rot[k].rot, &q);
                }
            } else {
                q.x = q.y = q.z = 0.0f;
                q.w = 1.0f;
            }
            if (track->cur->pos_count) {
                f32 *cur_time = &track->cur->pos_time;
                s8 *n = &track->cur->pos_count;
                s32 *key = &track->cur->pos_key;

                *cur_time += 0.0016666667f;
                pos = track->pos;
                if (flags & 0x100) {
                    time = pos[*n - 1].time * t;
                } else {
                    time = *cur_time;
                }
                while (time < pos[*key].time || time > pos[*key + 1].time) {
                    if (time > pos[*key + 1].time) {
                        (*key)++;
                        if (*key == *n - 1) {
                            *key = 0;
                            *cur_time = 0.0f;
                        }
                    } else {
                        (*key)--;
                        if (*key == -1) {
                            *key = *n - 2;
                        }
                    }
                }
                k = *key;
                d = rot[k + 1].time - rot[k].time;      // the rotation's keys, as in the ROM
                if (d != 0.0f) {
                    time = (time - pos[k].time) / d;
                    RR_vec3sLerp(&pos[k].pos, &pos[k + 1].pos, &p, time);
                } else {
                    RR_vec3sToVec3f(&pos[k].pos, &p);
                }
            } else {
                p.x = p.y = p.z = 0.0f;
            }
            if (flags & 4) {
                q.x = -q.x;
                q.z = -q.z;
                p.y = -p.y;
            }
            if (weight < 0.0f) {
                weight = 0.0f;
            } else if (weight > 1.0f) {
                weight = 1.0f;
            }
            if (bone >= 0 && bone < 7) {
                if (!(flags & 1)) {
                    RR_quatSlerp(weight, &node->xform->rot, &q, &node->xform->rot);
                    RR_vec3Lerp(&node->xform->pos, &p, &node->xform->pos, weight);
                }
            } else {
                if (!(flags & 2)) {
                    RR_quatSlerp(weight, &node->xform->rot, &q, &node->xform->rot);
                    RR_vec3Lerp(&node->xform->pos, &p, &node->xform->pos, weight);
                }
            }
            break;
        }
        node = RR_nodeFollow(node, node->unk2);
    }
}

// Adds the animation on top of the current pose.
void RR_animPoseAdd(Node *node, s32 anim, s32 flags, f32 t, f32 unused) {
    AnimTrack *track;
    RotKey *rot = NULL;
    PosKey *pos;
    s32 bone = -1;
    Vec4f q;
    Vec3f p;
    f32 time;
    f32 d;
    s32 k;

    while (node != NULL) {
        switch (node->type) {
        case 0x13:
            bone = -1;
            if (t < 0.0f) {
                flags |= 4;
                t = -t;
            }
            if (t > 1.0f) {
                if (flags & 0x800) {
                    t -= (s32)t;
                } else {
                    t = 1.0f;
                }
            }
            break;
        case 0x12:
            bone++;
            if (flags & 4) {
                track = &D_800B74B0[D_8009DC2C][anim][D_8009DC00[bone]];
            } else {
                track = &D_800B74B0[D_8009DC2C][anim][bone];
            }
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *n = &track->cur->rot_count;
                s32 *key = &track->cur->rot_key;

                *cur_time += 0.0016666667f;
                rot = track->rot;
                if (flags & 0x100) {
                    time = rot[*n - 1].time * t;
                } else {
                    time = *cur_time;
                }
                while (time < rot[*key].time || time > rot[*key + 1].time) {
                    if (time > rot[*key + 1].time) {
                        (*key)++;
                        if (*key == *n - 1) {
                            *key = 0;
                            *cur_time = 0.0f;
                            break;
                        }
                    } else {
                        (*key)--;
                        if (*key == -1) {
                            *key = *n - 2;
                            break;
                        }
                    }
                }
                k = *key;
                d = rot[k + 1].time - rot[k].time;
                if (d != 0.0f) {
                    RR_quatSlerpPacked((time - rot[k].time) / d, &rot[k].rot, &rot[k + 1].rot, &q);
                } else {
                    RR_vec4cToVec4f(&rot[k].rot, &q);
                }
            } else {
                q.x = q.y = q.z = 0.0f;
                q.w = 1.0f;
            }
            if (track->cur->pos_count) {
                f32 *cur_time = &track->cur->pos_time;
                s8 *n = &track->cur->pos_count;
                s32 *key = &track->cur->pos_key;

                *cur_time += 0.0016666667f;
                pos = track->pos;
                if (flags & 0x100) {
                    time = pos[*n - 1].time * t;
                } else {
                    time = *cur_time;
                }
                while (time < pos[*key].time || time > pos[*key + 1].time) {
                    if (time > pos[*key + 1].time) {
                        (*key)++;
                        if (*key == *n - 1) {
                            *key = 0;
                            *cur_time = 0.0f;
                        }
                    } else {
                        (*key)--;
                        if (*key == -1) {
                            *key = *n - 2;
                        }
                    }
                }
                k = *key;
                d = rot[k + 1].time - rot[k].time;      // the rotation's keys, as in the ROM
                if (d != 0.0f) {
                    time = (time - pos[k].time) / d;
                    RR_vec3sLerp(&pos[k].pos, &pos[k + 1].pos, &p, time);
                } else {
                    RR_vec3sToVec3f(&pos[k].pos, &p);
                }
            } else {
                p.x = p.y = p.z = 0.0f;
            }
            if (flags & 4) {
                q.x = -q.x;
                q.z = -q.z;
                p.y = -p.y;
            }
            if (bone >= 0 && bone < 7) {
                if (!(flags & 1)) {
                    RR_quatMul(&node->xform->rot, &q, &node->xform->rot);
                    RR_vec3Add(&node->xform->pos, &p, &node->xform->pos);
                }
            } else {
                if (!(flags & 2)) {
                    RR_quatMul(&node->xform->rot, &q, &node->xform->rot);
                    RR_vec3Add(&node->xform->pos, &p, &node->xform->pos);
                }
            }
            break;
        }
        node = RR_nodeFollow(node, node->unk2);
    }
}

// RR_animPose for the animations of up to 4 bones in D_800BA088.
void func_8001964C(Node *node, s32 anim, s32 flags, f32 t, f32 unused) {
    AnimTrack *track;
    RotKey *rot = NULL;
    PosKey *pos;
    s32 bone = 0;
    f32 time;
    f32 d;
    s32 k;

    while (node != NULL) {
        switch (node->type) {
        case 0x13:
            if (t < 0.0f) {
                flags |= 4;
                t = -t;
            }
            if (t > 1.0f) {
                if (flags & 0x800) {
                    t -= (s32)t;
                } else {
                    t = 1.0f;
                }
            }
            bone = 0;
            break;
        case 0x12:
            // Both branches are the same. Inferred: the ROM keeps the traces of a test here.
            if (flags & 4) {
                track = &D_800BA088[anim][bone];
            } else {
                track = &D_800BA088[anim][bone];
            }
            bone++;
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *n = &track->cur->rot_count;
                s32 *key = &track->cur->rot_key;

                *cur_time += 0.0016666667f;
                rot = track->rot;
                if (flags & 0x100) {
                    time = rot[*n - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *key = 0;
                while (time < rot[*key].time || time > rot[*key + 1].time) {
                    if (time > rot[*key + 1].time) {
                        (*key)++;
                        if (*key == *n - 1) {
                            *key = 0;
                            *cur_time = 0.0f;
                            break;
                        }
                    } else {
                        (*key)--;
                        if (*key == -1) {
                            *key = *n - 2;
                            break;
                        }
                    }
                }
                k = *key;
                d = rot[k + 1].time - rot[k].time;
                if (d != 0.0f) {
                    RR_quatSlerpPacked((time - rot[k].time) / d, &rot[k].rot, &rot[k + 1].rot, &node->xform->rot);
                } else {
                    RR_vec4cToVec4f(&rot[k].rot, &node->xform->rot);
                }
            } else {
                node->xform->rot.x = node->xform->rot.y = node->xform->rot.z = 0.0f;
                node->xform->rot.w = 1.0f;
            }
            if (track->cur->pos_count) {
                f32 *cur_time = &track->cur->pos_time;
                s8 *n = &track->cur->pos_count;
                s32 *key = &track->cur->pos_key;

                *cur_time += 0.0016666667f;
                pos = track->pos;
                if (flags & 0x100) {
                    time = pos[*n - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *key = 0;
                while (time < pos[*key].time || time > pos[*key + 1].time) {
                    if (time > pos[*key + 1].time) {
                        (*key)++;
                        if (*key == *n - 1) {
                            *key = 0;
                            *cur_time = 0.0f;
                        }
                    } else {
                        (*key)--;
                        if (*key == -1) {
                            *key = *n - 2;
                        }
                    }
                }
                k = *key;
                d = rot[k + 1].time - rot[k].time;      // the rotation's keys, as in the ROM
                if (d != 0.0f) {
                    time = (time - pos[k].time) / d;
                    RR_vec3sLerp(&pos[k].pos, &pos[k + 1].pos, &node->xform->pos, time);
                } else {
                    RR_vec3sToVec3f(&pos[k].pos, &node->xform->pos);
                }
            } else {
                node->xform->pos.x = node->xform->pos.y = node->xform->pos.z = 0.0f;
            }
            if (flags & 4) {
                node->xform->rot.x = -node->xform->rot.x;
                node->xform->rot.z = -node->xform->rot.z;
                node->xform->pos.y = -node->xform->pos.y;
            }
            break;
        }
        node = RR_nodeFollow(node, node->unk2);
    }
}
