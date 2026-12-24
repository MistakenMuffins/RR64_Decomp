// Bundles (0x8000D0C0 - 0x8000D728): node files hold trees of objects that refer to each other by
// offsets. These walk a loaded file, turn the offsets into pointers and note where things are.
// s_op_names has the original names of the object types (0x44 is "op_N64AnimationBundle").
#include "common.h"
#include "model.h"
#include "anim.h"

// A bundle: count children. 0x44 animations, 0x45 sprites.
typedef struct Bundle {
    u32 type;
    u8 pad4[8];
    s32 count;
    ObjRef children[1];     // 0x10
} Bundle;

// An animation (type 0x1A): the bones follow.
typedef struct AnimObj {
    u32 type;
    u8 pad4[8];
    s32 set;                // 0xC, first index in g_anims
    AnimCursor bones[1];    // 0x10
} AnimObj;

// 0x40 op_N64ObjectBundle
typedef struct ObjectBundle {
    u32 type;
    u8 pad4[8];
    s32 count;
    u8 pad10[0x30];
    ObjRef children[1];     // 0x40
} ObjectBundle;

// 0x42 op_N64LODBundle
typedef struct LodBundle {
    u32 type;
    u8 pad4[0x18];
    s32 count;              // 0x1C
    u8 pad20[0x20];
    ObjRef children[1];     // 0x40
} LodBundle;

// 0x41 op_N64Object and 0x43 op_N64LOD: where the model's tree is.
typedef struct BundleItem {
    u32 type;
    u8 pad4[0xA];
    u16 tree;               // 0xE, offset; an op_N64Object's in 8-byte units
} BundleItem;

// 0x47, not in s_op_names: two lists of children, one after the other.
typedef struct SkinBundle {
    u32 type;
    u8 pad4[8];
    u16 count_a;
    u16 count_b;
    ObjRef children[1];     // 0x10
} SkinBundle;

typedef struct OpName {
    s32 type;
    char *name;
} OpName;

extern s32 s_anim_load_bone;          // bones so far in the animation being loaded
extern s32 s_weapon_anim_load_bone;
extern OpName s_op_names[98];
extern s32 g_anim_last;          // animations of the current set
extern s32 s_weapon_anim_last;
extern s32 g_anim_set;          // current set
extern s32 s_lod_load_count;          // levels of detail so far
extern AnimTrack g_anims[][85][11];
extern AnimTrack g_weapon_anims[][4];

void RR_animBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth) {
    ObjRef *ref;
    s32 count;
    s32 i;
    AnimCursor *cur;
    ModelObj *next;
    u32 type;

    type = obj->type;
    switch (type) {
        case NODE_TYPE_ANIMATION_BUNDLE:
            next = (ModelObj *)((Bundle *)obj)->children;
            ref = (ObjRef *)next;
            count = ((Bundle *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_animBundleLoad(ref[i].ptr, obj, depth + 1);
            }
            break;
        case NODE_TYPE_ANIMATION:
            s_anim_load_bone = 0;
            g_anim_set = ((AnimObj *)obj)->set;
            g_anim_last++;
            RR_animBundleLoad((ModelObj *)((AnimObj *)obj)->bones, obj, depth + 1);
            break;
        case NODE_TYPE_BONE:
            cur = (AnimCursor *)obj;
            g_anims[g_anim_set][g_anim_last][s_anim_load_bone].cur = cur;
            g_anims[g_anim_set][g_anim_last][s_anim_load_bone].rot = cur->keys;
            g_anims[g_anim_set][g_anim_last][s_anim_load_bone].pos = (PosKey *)&cur->keys[cur->rot_count];
            s_anim_load_bone++;
            next = (ModelObj *)((u8 *)cur + (sizeof(AnimCursor) + cur->rot_count * sizeof(RotKey)
                                             + cur->pos_count * sizeof(PosKey)));
            type = next->type;
            if (type == NODE_TYPE_BONE) {
                RR_animBundleLoad(next, obj, depth + 1);
            }
            break;
    }
}

void RR_boneAnimBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth) {
    ObjRef *ref;
    s32 count;
    s32 i;
    AnimCursor *cur;
    ModelObj *next;
    u32 type;

    type = obj->type;
    switch (type) {
        case NODE_TYPE_ANIMATION_BUNDLE:
            next = (ModelObj *)((Bundle *)obj)->children;
            ref = (ObjRef *)next;
            count = ((Bundle *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_boneAnimBundleLoad(ref[i].ptr, obj, depth + 1);
            }
            break;
        case NODE_TYPE_ANIMATION:
            s_weapon_anim_load_bone = 0;
            g_anim_set = ((AnimObj *)obj)->set;
            s_weapon_anim_last++;
            RR_boneAnimBundleLoad((ModelObj *)((AnimObj *)obj)->bones, obj, depth + 1);
            break;
        case NODE_TYPE_BONE:
            cur = (AnimCursor *)obj;
            g_weapon_anims[s_weapon_anim_last][s_weapon_anim_load_bone].cur = cur;
            g_weapon_anims[s_weapon_anim_last][s_weapon_anim_load_bone].rot = cur->keys;
            g_weapon_anims[s_weapon_anim_last][s_weapon_anim_load_bone].pos = (PosKey *)&cur->keys[cur->rot_count];
            next = (ModelObj *)((u8 *)cur + (sizeof(AnimCursor) + cur->rot_count * sizeof(RotKey)
                                             + cur->pos_count * sizeof(PosKey)));
            s_weapon_anim_load_bone++;
            type = next->type;
            if (type == NODE_TYPE_BONE) {
                RR_boneAnimBundleLoad(next, obj, depth + 1);
            }
            break;
    }
}

void RR_lodBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth, ModelObj **out) {
    ObjRef *ref;
    s32 count;
    s32 i;

    switch (obj->type) {
        case NODE_TYPE_LOD_BUNDLE:
            s_lod_load_count = 0;
            ref = ((LodBundle *)obj)->children;
            count = ((LodBundle *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_lodBundleLoad(ref[i].ptr, obj, depth + 1, out);
            }
            break;
        case NODE_TYPE_LOD:
            out[s_lod_load_count] = (ModelObj *)((u8 *)obj + ((BundleItem *)obj)->tree);
            s_lod_load_count++;
            break;
    }
}

void RR_objectBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth, ModelObj **out, s32 *n) {
    ObjRef *ref;
    s32 count;
    s32 i;

    switch (obj->type) {
        case NODE_TYPE_OBJECT_BUNDLE:
            *n = 0;
            ref = ((ObjectBundle *)obj)->children;
            count = ((ObjectBundle *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_objectBundleLoad(ref[i].ptr, obj, depth + 1, out, n);
            }
            break;
        case NODE_TYPE_OBJECT:
            out[*n] = (ModelObj *)((u8 *)obj + ((BundleItem *)obj)->tree * 8);
            (*n)++;
            break;
    }
}

void RR_skinBundleLoad(SkinBundle *obj, ModelObj *parent, void **b, void **a) {
    ObjRef *ref = (ObjRef *)obj;
    s32 count;
    s32 i;

    if (obj->type == NODE_TYPE_SKINS) {
        ref = obj->children;
        count = obj->count_a;
        for (i = 0; i < count; i++) {
            a[i] = (u8 *)&ref[i] + ref[i].offset;
        }
        count = obj->count_b;
        for (i = 0; i < count; i++) {
            b[i] = (u8 *)&ref[obj->count_a + i] + ref[obj->count_a + i].offset;
        }
    }
}

void RR_spriteBundleLoad(ModelObj *obj, ModelObj *parent, void **out, s32 *n) {
    ObjRef *ref;
    s32 count;
    s32 i;

    if (obj->type == NODE_TYPE_SPRITE_BUNDLE) {
        ref = ((Bundle *)obj)->children;
        count = ((Bundle *)obj)->count;
        *n = count;
        for (i = 0; i < count; i++) {
            out[i] = (u8 *)&ref[i] + ref[i].offset;
        }
    }
}

char *RR_opName(s32 type) {
    s32 i;
    OpName *p;

    for (i = 0, p = s_op_names; i < 98; i++, p++) {
        if (p->type == type) {
            return p->name;
        }
    }
    return NULL;
}
