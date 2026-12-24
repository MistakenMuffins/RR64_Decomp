// Animation: poses a model's nodes from keyframes (0x80018020 - 0x80019B2C).
// The five pose functions share their arguments and most of their code:
//   node    the model's node list; each NODE_TYPE_GROUP node is one bone, a NODE_TYPE_ENTITY node starts a model
//   anim    which animation
//   flags   1: don't touch bones 0-6, 2: don't touch the others (blend and add only), ANIM_FLAG_MIRRORED (set
//           by t < 0), ANIM_FLAG_T_IS_PART: t is the place in the animation (0 to 1), else each cursor runs by
//           1/600 a call, ANIM_FLAG_WRAP: t wraps instead of stopping at 1
//   unused  every caller passes something, nothing reads it
#include "common.h"
#include "model.h"
#include "anim.h"

extern s32 g_anim_last;
extern s32 s_mirror_bones[11];     // each bone's mirror image
extern s32 g_anim_set;
extern AnimTrack g_anims[][85][11];
extern AnimTrack g_weapon_anims[][4];
extern f32 s_anim_frame_ms;
extern f32 s_anim_frame_ms_avg;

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

void RR_animSetSelect(s32 x) {
    g_anim_set = x;
}

// Rewinds every animation of the current set.
void RR_animCursorsReset(void) {
    s32 i;
    s32 j;

    for (i = 0; i < g_anim_last; i++) {
        for (j = 0; j < 11; j++) {
            g_anims[g_anim_set][i][j].cur->rot_key = 0;
            g_anims[g_anim_set][i][j].cur->pos_key = 0;
            g_anims[g_anim_set][i][j].cur->rot_time = 0.0f;
            g_anims[g_anim_set][i][j].cur->pos_time = 0.0f;
        }
    }
}

void RR_animFrameMsSet(f32 x) {
    if (x < 166.66666667) {
        s_anim_frame_ms = x;
        s_anim_frame_ms_avg = s_anim_frame_ms_avg * 0.9f + x * 0.1f;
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
        case NODE_TYPE_ENTITY:
            bone = -1;
            if (t < 0.0f) {
                flags |= ANIM_FLAG_MIRRORED;
                t = -t;
            }
            if (t > 1.0f) {
                if (flags & ANIM_FLAG_WRAP) {
                    t -= (s32)t;
                } else {
                    t = 1.0f;
                }
            }
            break;
        case NODE_TYPE_GROUP:
            bone++;
            if (flags & ANIM_FLAG_MIRRORED) {
                track = &g_anims[g_anim_set][anim][s_mirror_bones[bone]];
            } else {
                track = &g_anims[g_anim_set][anim][bone];
            }
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *n = &track->cur->rot_count;
                s32 *key = &track->cur->rot_key;

                *cur_time += 0.0016666667f;
                rot = track->rot;
                if (flags & ANIM_FLAG_T_IS_PART) {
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
                if (flags & ANIM_FLAG_T_IS_PART) {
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
            if (flags & ANIM_FLAG_MIRRORED) {
                node->xform->rot.x = -node->xform->rot.x;
                node->xform->rot.z = -node->xform->rot.z;
                node->xform->pos.y = -node->xform->pos.y;
            }
            break;
        }
        node = RR_nodeFollow(node, node->next_group);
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
        case NODE_TYPE_ENTITY:
            bone = -1;
            if (t < 0.0f) {
                flags |= ANIM_FLAG_MIRRORED;
                t = -t;
            }
            if (t > 1.0f) {
                if (flags & ANIM_FLAG_WRAP) {
                    t -= (s32)t;
                } else {
                    t = 1.0f;
                }
            }
            break;
        case NODE_TYPE_GROUP:
            bone++;
            if (flags & ANIM_FLAG_MIRRORED) {
                track = &g_anims[g_anim_set][anim][s_mirror_bones[bone]];
            } else {
                track = &g_anims[g_anim_set][anim][bone];
            }
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *n = &track->cur->rot_count;
                s32 *key = &track->cur->rot_key;

                *cur_time += 0.0016666667f;
                rot = track->rot;
                if (flags & ANIM_FLAG_T_IS_PART) {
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
                if (flags & ANIM_FLAG_T_IS_PART) {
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
            if (flags & ANIM_FLAG_MIRRORED) {
                node->xform->rot.x = -node->xform->rot.x;
                node->xform->rot.z = -node->xform->rot.z;
                node->xform->pos.y = -node->xform->pos.y;
            }
            break;
        }
        node = RR_nodeFollow(node, node->next_group);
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
        case NODE_TYPE_ENTITY:
            bone = -1;
            if (t < 0.0f) {
                flags |= ANIM_FLAG_MIRRORED;
                t = -t;
            }
            if (t > 1.0f) {
                if (flags & ANIM_FLAG_WRAP) {
                    t -= (s32)t;
                } else {
                    t = 1.0f;
                }
            }
            break;
        case NODE_TYPE_GROUP:
            bone++;
            if (flags & ANIM_FLAG_MIRRORED) {
                track = &g_anims[g_anim_set][anim][s_mirror_bones[bone]];
            } else {
                track = &g_anims[g_anim_set][anim][bone];
            }
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *n = &track->cur->rot_count;
                s32 *key = &track->cur->rot_key;

                *cur_time += 0.0016666667f;
                rot = track->rot;
                if (flags & ANIM_FLAG_T_IS_PART) {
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
                if (flags & ANIM_FLAG_T_IS_PART) {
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
            if (flags & ANIM_FLAG_MIRRORED) {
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
                if (!(flags & ANIM_FLAG_SKIP_BONES_0_6)) {
                    RR_quatSlerp(weight, &node->xform->rot, &q, &node->xform->rot);
                    RR_vec3Lerp(&node->xform->pos, &p, &node->xform->pos, weight);
                }
            } else {
                if (!(flags & ANIM_FLAG_SKIP_OTHER_BONES)) {
                    RR_quatSlerp(weight, &node->xform->rot, &q, &node->xform->rot);
                    RR_vec3Lerp(&node->xform->pos, &p, &node->xform->pos, weight);
                }
            }
            break;
        }
        node = RR_nodeFollow(node, node->next_group);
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
        case NODE_TYPE_ENTITY:
            bone = -1;
            if (t < 0.0f) {
                flags |= ANIM_FLAG_MIRRORED;
                t = -t;
            }
            if (t > 1.0f) {
                if (flags & ANIM_FLAG_WRAP) {
                    t -= (s32)t;
                } else {
                    t = 1.0f;
                }
            }
            break;
        case NODE_TYPE_GROUP:
            bone++;
            if (flags & ANIM_FLAG_MIRRORED) {
                track = &g_anims[g_anim_set][anim][s_mirror_bones[bone]];
            } else {
                track = &g_anims[g_anim_set][anim][bone];
            }
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *n = &track->cur->rot_count;
                s32 *key = &track->cur->rot_key;

                *cur_time += 0.0016666667f;
                rot = track->rot;
                if (flags & ANIM_FLAG_T_IS_PART) {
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
                if (flags & ANIM_FLAG_T_IS_PART) {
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
            if (flags & ANIM_FLAG_MIRRORED) {
                q.x = -q.x;
                q.z = -q.z;
                p.y = -p.y;
            }
            if (bone >= 0 && bone < 7) {
                if (!(flags & ANIM_FLAG_SKIP_BONES_0_6)) {
                    RR_quatMul(&node->xform->rot, &q, &node->xform->rot);
                    RR_vec3Add(&node->xform->pos, &p, &node->xform->pos);
                }
            } else {
                if (!(flags & ANIM_FLAG_SKIP_OTHER_BONES)) {
                    RR_quatMul(&node->xform->rot, &q, &node->xform->rot);
                    RR_vec3Add(&node->xform->pos, &p, &node->xform->pos);
                }
            }
            break;
        }
        node = RR_nodeFollow(node, node->next_group);
    }
}

// RR_animPose for the animations of up to 4 bones in g_weapon_anims.
void RR_weaponAnimPose(Node *node, s32 anim, s32 flags, f32 t, f32 unused) {
    AnimTrack *track;
    RotKey *rot = NULL;
    PosKey *pos;
    s32 bone = 0;
    f32 time;
    f32 d;
    s32 k;

    while (node != NULL) {
        switch (node->type) {
        case NODE_TYPE_ENTITY:
            if (t < 0.0f) {
                flags |= ANIM_FLAG_MIRRORED;
                t = -t;
            }
            if (t > 1.0f) {
                if (flags & ANIM_FLAG_WRAP) {
                    t -= (s32)t;
                } else {
                    t = 1.0f;
                }
            }
            bone = 0;
            break;
        case NODE_TYPE_GROUP:
            // Both branches are the same. Inferred: the ROM keeps the traces of a test here.
            if (flags & ANIM_FLAG_MIRRORED) {
                track = &g_weapon_anims[anim][bone];
            } else {
                track = &g_weapon_anims[anim][bone];
            }
            bone++;
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *n = &track->cur->rot_count;
                s32 *key = &track->cur->rot_key;

                *cur_time += 0.0016666667f;
                rot = track->rot;
                if (flags & ANIM_FLAG_T_IS_PART) {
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
                if (flags & ANIM_FLAG_T_IS_PART) {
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
            if (flags & ANIM_FLAG_MIRRORED) {
                node->xform->rot.x = -node->xform->rot.x;
                node->xform->rot.z = -node->xform->rot.z;
                node->xform->pos.y = -node->xform->pos.y;
            }
            break;
        }
        node = RR_nodeFollow(node, node->next_group);
    }
}
