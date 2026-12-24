// Animation: poses a model's nodes from keyframes (0x80018020 - 0x80019B2C).
// The five pose functions share their arguments and most of their code:
//   node    the model's node list; each NODE_TYPE_GROUP node is one bone, a NODE_TYPE_ENTITY node starts a model
//   anim    which animation
//   flags   ANIM_FLAG_SKIP_BONES_0_6, ANIM_FLAG_SKIP_OTHER_BONES (blend and add only), ANIM_FLAG_MIRRORED (set
//           by t < 0), ANIM_FLAG_T_IS_PART: t is the place in the animation (0 to 1), else each cursor runs by
//           1/600 a call, ANIM_FLAG_WRAP: t wraps instead of stopping at 1
//   t       see the flags
//   unused  every caller passes 0, nothing reads it
// For each bone they look for the two keys around the time, first of the rotation, then of the position, and take
// what is between them. Every caller sets ANIM_FLAG_T_IS_PART, so the cursors' own times are never used.
#include "common.h"
#include "core/quat.h"
#include "core/vec.h"
#include "gfx/anim.h"
#include "gfx/node.h"

#define ANIM_CURSOR_STEP 0.0016666667f  // 1/600: what a cursor moves on by in a call

static f32 s_anim_frame_ms = 0.0f;       // UNUSED: only set: the last frame's time
static f32 s_anim_frame_ms_avg = 0.0f;   // UNUSED: only read to work itself out: its average
s32 g_anim_last = -1;                   // index of the last animation of the current set, -1: none
s32 g_weapon_anim_last = -1;            // the same for the weapons'
static s32 s_mirror_bones[RIDER_BONE_COUNT] = {0, 3, 4, 1, 2, 5, 6, 9, 10, 7, 8};     // each bone's mirror image
s32 g_anim_set = 0;                     // the current set

AnimTrack g_anims[1][85][RIDER_BONE_COUNT];           // by set, animation and bone
AnimTrack g_weapon_anims[64][WEAPON_BONE_COUNT];        // by animation and bone

// Chooses the set of animations that the pose functions read: sets g_anim_set. There is only set 0.
// UNUSED: nothing calls it.
void RR_animSetSelect(s32 set) {
    g_anim_set = set;
}

// Rewinds the animations of the current set when the pools of a race are emptied: sets the key and the time of every
// bone's cursor to 0, for the rotation and the position.
// ORIGINAL BUG: leaves out the last animation, as g_anim_last is its index and not the number of them. No effect: every
// caller of the pose functions gives the time itself, so a cursor is only where the search for the key starts. A loop
// up to and with g_anim_last was meant.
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

// Notes how long the last frame took, in milliseconds, and mixes a tenth of it into the average. Ignores frames of
// 166.7 ms and more.
// UNUSED: nothing calls it.
void RR_animFrameMsSet(f32 ms) {
    if (ms < 166.66666667) {
        s_anim_frame_ms = ms;
        s_anim_frame_ms_avg = s_anim_frame_ms_avg * 0.9f + ms * 0.1f;
    }
}

// Poses a model: gives every bone the rotation and position that the animation has at time t. The main pose function,
// for riders on and off the bike.
// Walks from group to group. An entity node starts the bones at 0 again and brings t into 0 - 1 (below 0: mirrored).
// For each bone it finds the two keys around the time and mixes them by how far the time is between them: the rotation
// with a slerp, the position on a straight line. A bone without keys gets no turn or no move. Mirrored, a bone takes
// the track of the one on the other side, and x and z of the rotation and y of the position change sign.
// See ORIGINAL BUG twice below, the same in all five pose functions. The other parameters: at the top of the file.
// UNUSED: unused (never read; the callers pass 0).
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
                // ORIGINAL BUG: no break where the key starts over at 0 or at the last pair, as the loop for the
                // rotation has. A time past the last key (or before the first) stays so, and the loop never ends. No
                // effect: every caller sets ANIM_FLAG_T_IS_PART, which keeps time between the first key (0 in every
                // file) and the last. The two breaks were left out.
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
                // ORIGINAL BUG: the span is taken from the rotation's keys (rot), not the position's (pos). A bone
                // whose two sets of keys have different times moves by the wrong amount between keys; with more
                // position keys than rotation keys this reads past the rotation's, and with no rotation keys it uses
                // those of the bone before. In the game's files that is 9 of about 900 bones; the others have the same
                // times in both. pos[key + 1].time - pos[key].time was meant.
                key_span = rot[key + 1].time - rot[key].time;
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

// RR_animPose for figures of another size (pedestrians): the same steps, then each bone's position is multiplied by
// scale. The rotations stay as they are.
// See ORIGINAL BUG in RR_animPose.
// UNUSED: unused (never read; the callers pass 0).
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
                // ORIGINAL BUG: the two breaks of the rotation's loop are missing, as in RR_animPose: endless when time
                // is past the last key. No effect: with ANIM_FLAG_T_IS_PART, which every caller sets, it never is.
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
                // ORIGINAL BUG: the rotation's keys instead of the position's, as in RR_animPose. Bones whose rotation
                // and position keys have different times (few) move by the wrong amount. pos was meant.
                key_span = rot[key + 1].time - rot[key].time;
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

// Moves the pose a model already has towards the animation by weight (0: leaves it, 1: the animation alone), to mix
// leaning, braking and the like into the rider's pose.
// Works out each bone's rotation and position as RR_animPose does, but searches from the key found last time, not from
// the first. Then a slerp for the rotation and a straight line for the position, from the bone's own to these. The
// flags can leave out bones 0 to 6 or the ones from 7 on.
// See ORIGINAL BUG in RR_animPose.
// UNUSED: unused (never read; the callers pass 0).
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
                // ORIGINAL BUG: the two breaks of the rotation's loop are missing, as in RR_animPose: endless when time
                // is past the last key. No effect: with ANIM_FLAG_T_IS_PART, which every caller sets, it never is.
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
                // ORIGINAL BUG: the rotation's keys instead of the position's, as in RR_animPose. Bones whose rotation
                // and position keys have different times (few) move by the wrong amount. pos was meant.
                key_span = rot[key + 1].time - rot[key].time;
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

// Adds the animation on top of the pose a model already has: used for the rider's braking.
// Works out each bone's rotation and position as RR_animPoseBlend does, then multiplies the bone's rotation by the one
// and adds the other to its position. The flags can leave out bones 0 to 6 or the ones from 7 on.
// See ORIGINAL BUG in RR_animPose.
// UNUSED: unused (never read; the callers pass 0).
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
                // ORIGINAL BUG: the two breaks of the rotation's loop are missing, as in RR_animPose: endless when time
                // is past the last key. No effect: with ANIM_FLAG_T_IS_PART, which every caller sets, it never is.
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
                // ORIGINAL BUG: the rotation's keys instead of the position's, as in RR_animPose. Bones whose rotation
                // and position keys have different times (few) move by the wrong amount. pos was meant.
                key_span = rot[key + 1].time - rot[key].time;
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

// Poses the weapon in a rider's hand while he strikes. RR_animPose with the tracks in g_weapon_anims, which have up to
// 4 bones. Mirrored only changes the signs: there is no bone for the other side.
// See ORIGINAL BUG in RR_animPose.
// UNUSED: unused (never read; the callers pass 0).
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
                // ORIGINAL BUG: the two breaks of the rotation's loop are missing, as in RR_animPose: endless when time
                // is past the last key. No effect: with ANIM_FLAG_T_IS_PART, which every caller sets, it never is.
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
                // ORIGINAL BUG: the rotation's keys instead of the position's, as in RR_animPose. Bones whose rotation
                // and position keys have different times (few) move by the wrong amount. pos was meant.
                key_span = rot[key + 1].time - rot[key].time;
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
