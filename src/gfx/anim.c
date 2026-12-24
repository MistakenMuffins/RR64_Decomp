// Animation: poses a model's nodes from keyframes (0x80018020 - 0x80019B2C).
// The five pose functions share their arguments and most of their code:
//   node    the model's node list; each NODE_TYPE_GROUP node is one bone, a NODE_TYPE_ENTITY node starts a model
//   anim    which animation
//   flags   ANIM_FLAG_SKIP_BONES_0_6, ANIM_FLAG_SKIP_OTHER_BONES (blend and add only), ANIM_FLAG_MIRRORED (set
//           by t < 0), ANIM_FLAG_T_IS_PART: t is the place in the animation (0 to 1), else each cursor runs by
//           1/600 a call, ANIM_FLAG_WRAP: t wraps instead of stopping at 1
//   t       see the flags
//   unused  every caller passes something, nothing reads it
// For each bone they look for the two keys around the time, first of the rotation, then of the position, and take
// what is between them. ROM quirk: how far between them a position is goes by the time from key to key of the rotation.
#include "common.h"
#include "core/quat.h"
#include "core/vec.h"
#include "gfx/anim.h"
#include "gfx/node.h"

#define ANIM_CURSOR_STEP 0.0016666667f  // 1/600: what a cursor moves on by in a call

static f32 s_anim_frame_ms = 0.0f;       // the last frame's time, never used
static f32 s_anim_frame_ms_avg = 0.0f;   // its average
s32 g_anim_last = -1;                   // index of the last animation of the current set, -1: none
s32 g_weapon_anim_last = -1;            // the same for the weapons'
static s32 s_mirror_bones[RIDER_BONE_COUNT] = {0, 3, 4, 1, 2, 5, 6, 9, 10, 7, 8};     // each bone's mirror image
s32 g_anim_set = 0;                     // the current set

AnimTrack g_anims[1][85][RIDER_BONE_COUNT];           // by set, animation and bone
AnimTrack g_weapon_anims[64][WEAPON_BONE_COUNT];        // by animation and bone

// Chooses the set of animations; there is only one.
void RR_animSetSelect(s32 set) {
    g_anim_set = set;
}

// Rewinds the animations of the current set.
// ROM quirk: not the last one: g_anim_last is its index, not the number of them.
void RR_animCursorsReset(void) {
    s32 i;
    s32 j;

    for (i = 0; i < g_anim_last; i++) {
        for (j = 0; j < RIDER_BONE_COUNT; j++) {
            g_anims[g_anim_set][i][j].cur->rot_key = 0;
            g_anims[g_anim_set][i][j].cur->pos_key = 0;
            g_anims[g_anim_set][i][j].cur->rot_time = 0.0f;
            g_anims[g_anim_set][i][j].cur->pos_time = 0.0f;
        }
    }
}

// Notes how long the last frame took, in milliseconds; nothing calls it.
void RR_animFrameMsSet(f32 ms) {
    if (ms < 166.66666667) {
        s_anim_frame_ms = ms;
        s_anim_frame_ms_avg = s_anim_frame_ms_avg * 0.9f + ms * 0.1f;
    }
}

// Poses the model.
void RR_animPose(Node *node, s32 anim, s32 flags, f32 t, f32 unused) {
    AnimTrack *track;
    RotKey *rot = NULL;
    PosKey *pos;
    s32 bone = -1;
    f32 time;
    f32 key_span;
    s32 key;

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
            // Its rotation.
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *key_count = &track->cur->rot_count;
                s32 *cur_key = &track->cur->rot_key;

                *cur_time += ANIM_CURSOR_STEP;
                rot = track->rot;
                if (flags & ANIM_FLAG_T_IS_PART) {
                    time = rot[*key_count - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *cur_key = 0;
                while (time < rot[*cur_key].time || time > rot[*cur_key + 1].time) {
                    if (time > rot[*cur_key + 1].time) {
                        (*cur_key)++;
                        if (*cur_key == *key_count - 1) {
                            *cur_key = 0;
                            *cur_time = 0.0f;
                            break;
                        }
                    } else {
                        (*cur_key)--;
                        if (*cur_key == -1) {
                            *cur_key = *key_count - 2;
                            break;
                        }
                    }
                }
                key = *cur_key;
                key_span = rot[key + 1].time - rot[key].time;
                if (key_span != 0.0f) {
                    RR_quatSlerpPacked((time - rot[key].time) / key_span, &rot[key].rot, &rot[key + 1].rot,
                                       &node->xform->rot);
                } else {
                    RR_vec4cToVec4f(&rot[key].rot, &node->xform->rot);
                }
            } else {
                node->xform->rot.x = node->xform->rot.y = node->xform->rot.z = 0.0f;
                node->xform->rot.w = 1.0f;
            }
            // Its position.
            if (track->cur->pos_count) {
                f32 *cur_time = &track->cur->pos_time;
                s8 *key_count = &track->cur->pos_count;
                s32 *cur_key = &track->cur->pos_key;

                *cur_time += ANIM_CURSOR_STEP;
                pos = track->pos;
                if (flags & ANIM_FLAG_T_IS_PART) {
                    time = pos[*key_count - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *cur_key = 0;
                while (time < pos[*cur_key].time || time > pos[*cur_key + 1].time) {
                    if (time > pos[*cur_key + 1].time) {
                        (*cur_key)++;
                        if (*cur_key == *key_count - 1) {
                            *cur_key = 0;
                            *cur_time = 0.0f;
                        }
                    } else {
                        (*cur_key)--;
                        if (*cur_key == -1) {
                            *cur_key = *key_count - 2;
                        }
                    }
                }
                key = *cur_key;
                key_span = rot[key + 1].time - rot[key].time;      // ROM quirk: the rotation's keys
                if (key_span != 0.0f) {
                    time = (time - pos[key].time) / key_span;
                    RR_vec3sLerp(&pos[key].pos, &pos[key + 1].pos, &node->xform->pos, time);
                } else {
                    RR_vec3sToVec3f(&pos[key].pos, &node->xform->pos);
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
    f32 key_span;
    s32 key;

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
            // Its rotation.
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *key_count = &track->cur->rot_count;
                s32 *cur_key = &track->cur->rot_key;

                *cur_time += ANIM_CURSOR_STEP;
                rot = track->rot;
                if (flags & ANIM_FLAG_T_IS_PART) {
                    time = rot[*key_count - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *cur_key = 0;
                while (time < rot[*cur_key].time || time > rot[*cur_key + 1].time) {
                    if (time > rot[*cur_key + 1].time) {
                        (*cur_key)++;
                        if (*cur_key == *key_count - 1) {
                            *cur_key = 0;
                            *cur_time = 0.0f;
                            break;
                        }
                    } else {
                        (*cur_key)--;
                        if (*cur_key == -1) {
                            *cur_key = *key_count - 2;
                            break;
                        }
                    }
                }
                key = *cur_key;
                key_span = rot[key + 1].time - rot[key].time;
                if (key_span != 0.0f) {
                    RR_quatSlerpPacked((time - rot[key].time) / key_span, &rot[key].rot, &rot[key + 1].rot,
                                       &node->xform->rot);
                } else {
                    RR_vec4cToVec4f(&rot[key].rot, &node->xform->rot);
                }
            } else {
                node->xform->rot.x = node->xform->rot.y = node->xform->rot.z = 0.0f;
                node->xform->rot.w = 1.0f;
            }
            // Its position.
            if (track->cur->pos_count) {
                f32 *cur_time = &track->cur->pos_time;
                s8 *key_count = &track->cur->pos_count;
                s32 *cur_key = &track->cur->pos_key;

                *cur_time += ANIM_CURSOR_STEP;
                pos = track->pos;
                if (flags & ANIM_FLAG_T_IS_PART) {
                    time = pos[*key_count - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *cur_key = 0;
                while (time < pos[*cur_key].time || time > pos[*cur_key + 1].time) {
                    if (time > pos[*cur_key + 1].time) {
                        (*cur_key)++;
                        if (*cur_key == *key_count - 1) {
                            *cur_key = 0;
                            *cur_time = 0.0f;
                        }
                    } else {
                        (*cur_key)--;
                        if (*cur_key == -1) {
                            *cur_key = *key_count - 2;
                        }
                    }
                }
                key = *cur_key;
                key_span = rot[key + 1].time - rot[key].time;      // ROM quirk: the rotation's keys
                if (key_span != 0.0f) {
                    time = (time - pos[key].time) / key_span;
                    RR_vec3sLerp(&pos[key].pos, &pos[key + 1].pos, &node->xform->pos, time);
                } else {
                    RR_vec3sToVec3f(&pos[key].pos, &node->xform->pos);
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
    Vec4f anim_rot;
    Vec3f anim_pos;
    f32 time;
    f32 key_span;
    s32 key;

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
            // Its rotation.
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *key_count = &track->cur->rot_count;
                s32 *cur_key = &track->cur->rot_key;

                *cur_time += ANIM_CURSOR_STEP;
                rot = track->rot;
                if (flags & ANIM_FLAG_T_IS_PART) {
                    time = rot[*key_count - 1].time * t;
                } else {
                    time = *cur_time;
                }
                while (time < rot[*cur_key].time || time > rot[*cur_key + 1].time) {
                    if (time > rot[*cur_key + 1].time) {
                        (*cur_key)++;
                        if (*cur_key == *key_count - 1) {
                            *cur_key = 0;
                            *cur_time = 0.0f;
                            break;
                        }
                    } else {
                        (*cur_key)--;
                        if (*cur_key == -1) {
                            *cur_key = *key_count - 2;
                            break;
                        }
                    }
                }
                key = *cur_key;
                key_span = rot[key + 1].time - rot[key].time;
                if (key_span != 0.0f) {
                    RR_quatSlerpPacked((time - rot[key].time) / key_span, &rot[key].rot, &rot[key + 1].rot, &anim_rot);
                } else {
                    RR_vec4cToVec4f(&rot[key].rot, &anim_rot);
                }
            } else {
                anim_rot.x = anim_rot.y = anim_rot.z = 0.0f;
                anim_rot.w = 1.0f;
            }
            // Its position.
            if (track->cur->pos_count) {
                f32 *cur_time = &track->cur->pos_time;
                s8 *key_count = &track->cur->pos_count;
                s32 *cur_key = &track->cur->pos_key;

                *cur_time += ANIM_CURSOR_STEP;
                pos = track->pos;
                if (flags & ANIM_FLAG_T_IS_PART) {
                    time = pos[*key_count - 1].time * t;
                } else {
                    time = *cur_time;
                }
                while (time < pos[*cur_key].time || time > pos[*cur_key + 1].time) {
                    if (time > pos[*cur_key + 1].time) {
                        (*cur_key)++;
                        if (*cur_key == *key_count - 1) {
                            *cur_key = 0;
                            *cur_time = 0.0f;
                        }
                    } else {
                        (*cur_key)--;
                        if (*cur_key == -1) {
                            *cur_key = *key_count - 2;
                        }
                    }
                }
                key = *cur_key;
                key_span = rot[key + 1].time - rot[key].time;      // ROM quirk: the rotation's keys
                if (key_span != 0.0f) {
                    time = (time - pos[key].time) / key_span;
                    RR_vec3sLerp(&pos[key].pos, &pos[key + 1].pos, &anim_pos, time);
                } else {
                    RR_vec3sToVec3f(&pos[key].pos, &anim_pos);
                }
            } else {
                anim_pos.x = anim_pos.y = anim_pos.z = 0.0f;
            }
            if (flags & ANIM_FLAG_MIRRORED) {
                anim_rot.x = -anim_rot.x;
                anim_rot.z = -anim_rot.z;
                anim_pos.y = -anim_pos.y;
            }
            // Mix it with the pose the bone has.
            if (weight < 0.0f) {
                weight = 0.0f;
            } else if (weight > 1.0f) {
                weight = 1.0f;
            }
            if (bone >= 0 && bone < 7) {
                if (!(flags & ANIM_FLAG_SKIP_BONES_0_6)) {
                    RR_quatSlerp(weight, &node->xform->rot, &anim_rot, &node->xform->rot);
                    RR_vec3Lerp(&node->xform->pos, &anim_pos, &node->xform->pos, weight);
                }
            } else {
                if (!(flags & ANIM_FLAG_SKIP_OTHER_BONES)) {
                    RR_quatSlerp(weight, &node->xform->rot, &anim_rot, &node->xform->rot);
                    RR_vec3Lerp(&node->xform->pos, &anim_pos, &node->xform->pos, weight);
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
    Vec4f anim_rot;
    Vec3f anim_pos;
    f32 time;
    f32 key_span;
    s32 key;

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
            // Its rotation.
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *key_count = &track->cur->rot_count;
                s32 *cur_key = &track->cur->rot_key;

                *cur_time += ANIM_CURSOR_STEP;
                rot = track->rot;
                if (flags & ANIM_FLAG_T_IS_PART) {
                    time = rot[*key_count - 1].time * t;
                } else {
                    time = *cur_time;
                }
                while (time < rot[*cur_key].time || time > rot[*cur_key + 1].time) {
                    if (time > rot[*cur_key + 1].time) {
                        (*cur_key)++;
                        if (*cur_key == *key_count - 1) {
                            *cur_key = 0;
                            *cur_time = 0.0f;
                            break;
                        }
                    } else {
                        (*cur_key)--;
                        if (*cur_key == -1) {
                            *cur_key = *key_count - 2;
                            break;
                        }
                    }
                }
                key = *cur_key;
                key_span = rot[key + 1].time - rot[key].time;
                if (key_span != 0.0f) {
                    RR_quatSlerpPacked((time - rot[key].time) / key_span, &rot[key].rot, &rot[key + 1].rot, &anim_rot);
                } else {
                    RR_vec4cToVec4f(&rot[key].rot, &anim_rot);
                }
            } else {
                anim_rot.x = anim_rot.y = anim_rot.z = 0.0f;
                anim_rot.w = 1.0f;
            }
            // Its position.
            if (track->cur->pos_count) {
                f32 *cur_time = &track->cur->pos_time;
                s8 *key_count = &track->cur->pos_count;
                s32 *cur_key = &track->cur->pos_key;

                *cur_time += ANIM_CURSOR_STEP;
                pos = track->pos;
                if (flags & ANIM_FLAG_T_IS_PART) {
                    time = pos[*key_count - 1].time * t;
                } else {
                    time = *cur_time;
                }
                while (time < pos[*cur_key].time || time > pos[*cur_key + 1].time) {
                    if (time > pos[*cur_key + 1].time) {
                        (*cur_key)++;
                        if (*cur_key == *key_count - 1) {
                            *cur_key = 0;
                            *cur_time = 0.0f;
                        }
                    } else {
                        (*cur_key)--;
                        if (*cur_key == -1) {
                            *cur_key = *key_count - 2;
                        }
                    }
                }
                key = *cur_key;
                key_span = rot[key + 1].time - rot[key].time;      // ROM quirk: the rotation's keys
                if (key_span != 0.0f) {
                    time = (time - pos[key].time) / key_span;
                    RR_vec3sLerp(&pos[key].pos, &pos[key + 1].pos, &anim_pos, time);
                } else {
                    RR_vec3sToVec3f(&pos[key].pos, &anim_pos);
                }
            } else {
                anim_pos.x = anim_pos.y = anim_pos.z = 0.0f;
            }
            if (flags & ANIM_FLAG_MIRRORED) {
                anim_rot.x = -anim_rot.x;
                anim_rot.z = -anim_rot.z;
                anim_pos.y = -anim_pos.y;
            }
            if (bone >= 0 && bone < 7) {
                if (!(flags & ANIM_FLAG_SKIP_BONES_0_6)) {
                    RR_quatMul(&node->xform->rot, &anim_rot, &node->xform->rot);
                    RR_vec3Add(&node->xform->pos, &anim_pos, &node->xform->pos);
                }
            } else {
                if (!(flags & ANIM_FLAG_SKIP_OTHER_BONES)) {
                    RR_quatMul(&node->xform->rot, &anim_rot, &node->xform->rot);
                    RR_vec3Add(&node->xform->pos, &anim_pos, &node->xform->pos);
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
    f32 key_span;
    s32 key;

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
            // Its rotation.
            if (track->cur->rot_count) {
                f32 *cur_time = &track->cur->rot_time;
                s8 *key_count = &track->cur->rot_count;
                s32 *cur_key = &track->cur->rot_key;

                *cur_time += ANIM_CURSOR_STEP;
                rot = track->rot;
                if (flags & ANIM_FLAG_T_IS_PART) {
                    time = rot[*key_count - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *cur_key = 0;
                while (time < rot[*cur_key].time || time > rot[*cur_key + 1].time) {
                    if (time > rot[*cur_key + 1].time) {
                        (*cur_key)++;
                        if (*cur_key == *key_count - 1) {
                            *cur_key = 0;
                            *cur_time = 0.0f;
                            break;
                        }
                    } else {
                        (*cur_key)--;
                        if (*cur_key == -1) {
                            *cur_key = *key_count - 2;
                            break;
                        }
                    }
                }
                key = *cur_key;
                key_span = rot[key + 1].time - rot[key].time;
                if (key_span != 0.0f) {
                    RR_quatSlerpPacked((time - rot[key].time) / key_span, &rot[key].rot, &rot[key + 1].rot,
                                       &node->xform->rot);
                } else {
                    RR_vec4cToVec4f(&rot[key].rot, &node->xform->rot);
                }
            } else {
                node->xform->rot.x = node->xform->rot.y = node->xform->rot.z = 0.0f;
                node->xform->rot.w = 1.0f;
            }
            // Its position.
            if (track->cur->pos_count) {
                f32 *cur_time = &track->cur->pos_time;
                s8 *key_count = &track->cur->pos_count;
                s32 *cur_key = &track->cur->pos_key;

                *cur_time += ANIM_CURSOR_STEP;
                pos = track->pos;
                if (flags & ANIM_FLAG_T_IS_PART) {
                    time = pos[*key_count - 1].time * t;
                } else {
                    time = *cur_time;
                }
                *cur_key = 0;
                while (time < pos[*cur_key].time || time > pos[*cur_key + 1].time) {
                    if (time > pos[*cur_key + 1].time) {
                        (*cur_key)++;
                        if (*cur_key == *key_count - 1) {
                            *cur_key = 0;
                            *cur_time = 0.0f;
                        }
                    } else {
                        (*cur_key)--;
                        if (*cur_key == -1) {
                            *cur_key = *key_count - 2;
                        }
                    }
                }
                key = *cur_key;
                key_span = rot[key + 1].time - rot[key].time;      // ROM quirk: the rotation's keys
                if (key_span != 0.0f) {
                    time = (time - pos[key].time) / key_span;
                    RR_vec3sLerp(&pos[key].pos, &pos[key + 1].pos, &node->xform->pos, time);
                } else {
                    RR_vec3sToVec3f(&pos[key].pos, &node->xform->pos);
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
