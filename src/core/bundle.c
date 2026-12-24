// Bundles (0x8000D0C0 - 0x8000D728): node files hold trees of objects that refer to each other by
// offsets. These walk a loaded file, turn the offsets into pointers and note where things are.
// s_op_names has the original names of the object types. In the functions obj is the object to walk,
// parent the one it was reached from and depth how deep that is.
#include "common.h"
#include "gfx/anim.h"
#include "gfx/model.h"

// A bundle: count children. NODE_TYPE_ANIMATION_BUNDLE, NODE_TYPE_SPRITE_BUNDLE.
typedef struct Bundle {
    u32 type;
    u8 pad4[8];
    s32 count;
    ObjRef children[1];     // 0x10
} Bundle;

// An animation (NODE_TYPE_ANIMATION): the bones follow.
typedef struct AnimObj {
    u32 type;
    u8 pad4[8];
    s32 set;                // 0xC, first index in g_anims
    AnimCursor bones[1];    // 0x10
} AnimObj;

// NODE_TYPE_OBJECT_BUNDLE.
typedef struct ObjectBundle {
    u32 type;
    u8 pad4[8];
    s32 count;
    u8 pad10[0x30];
    ObjRef children[1];     // 0x40
} ObjectBundle;

// NODE_TYPE_LOD_BUNDLE.
typedef struct LodBundle {
    u32 type;
    u8 pad4[0x18];
    s32 count;              // 0x1C
    u8 pad20[0x20];
    ObjRef children[1];     // 0x40
} LodBundle;

// NODE_TYPE_OBJECT and NODE_TYPE_LOD: where the model's tree is.
typedef struct BundleItem {
    u32 type;
    u8 pad4[0xA];
    u16 tree;               // 0xE, offset; a NODE_TYPE_OBJECT's in 8-byte units
} BundleItem;

// NODE_TYPE_SKINS: two lists of children, one after the other.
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

static s32 s_anim_load_bone = 0;    // bones so far in the animation being loaded
static s32 s_weapon_anim_load_bone = 0;     // the same for the weapons'

#define OP_NAME_COUNT 98

// The object types' original names; the files in the ROM use the NODE_TYPE_ ones.
static OpName s_op_names[OP_NAME_COUNT] = {
    {NODE_TYPE_NONE, "op_null"},
    {0x02, "op_Polyset"},
    {0x03, "op_Shape"},
    {0x04, "op_Group"},
    {0x05, "op_Entity"},
    {0x06, "op_Group_Anim"},
    {0x07, "op_Entity_Anim"},
    {0x08, "op_Texture"},
    {0x09, "op_Texture_Anim"},
    {0x0A, "op_TextureBundle"},
    {0x0B, "op_MingMesh"},
    {0x0C, "op_PositionInterpolator"},
    {0x0D, "op_OrientationInterpolator"},
    {0x0E, "op_CoordinateInterpolator"},
    {NODE_TYPE_POLYSET, "op_N64Polyset"},
    {NODE_TYPE_SHAPE, "op_N64Shape"},
    {NODE_TYPE_GROUP, "op_N64Group"},
    {NODE_TYPE_ENTITY, "op_N64Entity"},
    {0x14, "op_N64Group_Anim"},
    {0x15, "op_N64Entity_Anim"},
    {0x16, "op_N64Texture"},
    {0x17, "op_N64Texture_Anim"},
    {0x18, "op_N64TextureBundle"},
    {NODE_TYPE_COL_GRID, "op_N64ColGrid"},
    {0x3C, "op_N64Chunk"},
    {0x3D, "op_N64TrackPolyset"},
    {NODE_TYPE_WORLD, "op_N64World"},
    {NODE_TYPE_WORLD_CHUNK, "op_N64WorldChunk"},
    {NODE_TYPE_OBJECT_BUNDLE, "op_N64ObjectBundle"},
    {NODE_TYPE_OBJECT, "op_N64Object"},
    {NODE_TYPE_LOD_BUNDLE, "op_N64LODBundle"},
    {NODE_TYPE_LOD, "op_N64LOD"},
    {NODE_TYPE_ANIMATION_BUNDLE, "op_N64AnimationBundle"},
    {NODE_TYPE_SPRITE_BUNDLE, "op_N64SpriteBundle"},
    {0x46, "op_N64Sprite"},
    {0x4C, "op_vColor"},
    {0x4D, "op_vColorIndex"},
    {0x4E, "op_vColorPerVertex"},
    {0x4F, "op_vCoordinate"},
    {0x50, "op_vIndexedFaceSet"},
    {0x51, "op_vNormal"},
    {0x52, "op_vTextureCoordinate"},
    {0x53, "op_vAppearance"},
    {0x54, "op_vTextureTransform"},
    {0x55, "op_vMaterial"},
    {0x56, "op_vNormalPerVertex"},
    {0x57, "op_vBboxCenter"},
    {0x58, "op_vBboxSize"},
    {0x5A, "op_SFBool"},
    {0x5B, "op_SFColor"},
    {0x5C, "op_SFFloat"},
    {0x5D, "op_SFImage"},
    {0x5E, "op_SFInt32"},
    {0x5F, "op_SFNode"},
    {0x60, "op_SFRotation"},
    {0x61, "op_SFString"},
    {0x62, "op_SFTime"},
    {0x63, "op_SFVec2f"},
    {0x64, "op_SFVec3f"},
    {0x65, "op_MFColor"},
    {0x66, "op_MFFloat"},
    {0x67, "op_MFInt32"},
    {0x68, "op_MFNode"},
    {0x69, "op_MFRotation"},
    {0x6A, "op_MFString"},
    {0x6B, "op_MFVec2f"},
    {0x6C, "op_MFVec3f"},
    {0x6D, "op_vcoordIndex"},
    {0x6E, "op_vtexCoordIndex"},
    {0x6F, "op_vnormalIndex"},
    {0x70, "op_vSFVec3fPosition"},
    {0x71, "op_vSFVec3fTranslation"},
    {0x72, "op_vSFVec3fScale"},
    {0x73, "op_vSFVec3fCenter"},
    {0x74, "op_vSFVec2fTranslation"},
    {0x75, "op_vSFVec2fScale"},
    {0x76, "op_vSFVec2fCenter"},
    {0x78, "op_vfRotation"},
    {0x77, "op_vRotation"},
    {0x79, "op_vScaleOrientation"},
    {0x7A, "op_vUrl"},
    {0x7B, "op_vDiffuseColor"},
    {0x7C, "op_vTransparency"},
    {0x7D, "op_vTimeSensor"},
    {0x7E, "op_vKey"},
    {0x7F, "op_vKeyValueCoordinate"},
    {0x80, "op_vKeyValueRotation"},
    {0x81, "op_vCycleInterval"},
    {0x82, "op_vAxisOfRotation"},
    {0x84, "op_sIndexOffsets"},
    {0x85, "op_sCoordinate"},
    {0x86, "op_sCoordOffset"},
    {0x87, "op_sPsxCoordinate"},
    {0x89, "op_nShapeNode"},
    {0x8A, "op_nFaceNode"},
    {0x8B, "op_nCoordInterpNode"},
    {0x8C, "op_nPositionInterpNode"},
    {0x8D, "op_nOrientationInterpNode"},
};

static s32 s_lod_load_count;        // levels of detail so far

// Puts the animations of the riders' file into g_anims, once at start-up. Calls itself for what is below obj:
// - the bundle: turns each child's offset (counted from its ObjRef) into a pointer and goes on with the child;
// - an animation: takes the next place, ++g_anim_last, and goes on with its first bone;
// - a bone: notes where it and its rotation and position keys are, and goes on with what lies behind the keys if that
//   is a bone too. The bones have no count: another type ends the animation.
// See ORIGINAL BUG below.
// UNUSED: parent (never read) and depth (only passed on).
void RR_animBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth) {
    ObjRef *ref;
    s32 count;
    s32 i;
    AnimCursor *cursor;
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
            cursor = (AnimCursor *)obj;
            // ORIGINAL BUG: no check for more than RIDER_BONE_COUNT (11) bones. Animations 1, 5, 13, 14 and 40 have a
            // twelfth, without keys, which is written over the next animation's first. No effect, because the next
            // animation is loaded right after and writes its own there. Probably meant to be left out.
            g_anims[g_anim_set][g_anim_last][s_anim_load_bone].cur = cursor;
            g_anims[g_anim_set][g_anim_last][s_anim_load_bone].rot = cursor->keys;
            g_anims[g_anim_set][g_anim_last][s_anim_load_bone].pos = (PosKey *)&cursor->keys[cursor->rot_count];
            s_anim_load_bone++;
            next = (ModelObj *)((u8 *)cursor + (sizeof(AnimCursor) + cursor->rot_count * sizeof(RotKey)
                                             + cursor->pos_count * sizeof(PosKey)));
            type = next->type;
            if (type == NODE_TYPE_BONE) {
                RR_animBundleLoad(next, obj, depth + 1);
            }
            break;
    }
}

// RR_animBundleLoad for the weapons' file: the same steps, but it fills g_weapon_anims, which has no sets, and counts
// with g_weapon_anim_last. It also sets g_anim_set, the riders' set; that is 0 in both files.
// UNUSED: parent (never read) and depth (only passed on).
void RR_boneAnimBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth) {
    ObjRef *ref;
    s32 count;
    s32 i;
    AnimCursor *cursor;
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
            g_weapon_anim_last++;
            RR_boneAnimBundleLoad((ModelObj *)((AnimObj *)obj)->bones, obj, depth + 1);
            break;
        case NODE_TYPE_BONE:
            cursor = (AnimCursor *)obj;
            g_weapon_anims[g_weapon_anim_last][s_weapon_anim_load_bone].cur = cursor;
            g_weapon_anims[g_weapon_anim_last][s_weapon_anim_load_bone].rot = cursor->keys;
            g_weapon_anims[g_weapon_anim_last][s_weapon_anim_load_bone].pos =
                (PosKey *)&cursor->keys[cursor->rot_count];
            next = (ModelObj *)((u8 *)cursor + (sizeof(AnimCursor) + cursor->rot_count * sizeof(RotKey)
                                             + cursor->pos_count * sizeof(PosKey)));
            s_weapon_anim_load_bone++;
            type = next->type;
            if (type == NODE_TYPE_BONE) {
                RR_boneAnimBundleLoad(next, obj, depth + 1);
            }
            break;
    }
}

// Finds the models of a bike's file, one per level of detail, and writes their addresses to out (best first). The
// bundle's children are linked as in RR_animBundleLoad; each child (NODE_TYPE_LOD) has the offset of its model, in
// bytes.
// UNUSED: parent (never read) and depth (only passed on).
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

// Finds the models of a file with single objects (decals, weapons, the speedometer): writes their addresses to out and
// their number to *out_count. Links the children as in RR_animBundleLoad; each child (NODE_TYPE_OBJECT) has the offset
// of its model, in units of 8 bytes.
// UNUSED: parent (never read) and depth (only passed on).
void RR_objectBundleLoad(ModelObj *obj, ModelObj *parent, s32 depth, ModelObj **out, s32 *out_count) {
    ObjRef *ref;
    s32 count;
    s32 i;

    switch (obj->type) {
        case NODE_TYPE_OBJECT_BUNDLE:
            *out_count = 0;
            ref = ((ObjectBundle *)obj)->children;
            count = ((ObjectBundle *)obj)->count;
            for (i = 0; i < count; i++) {
                ref[i].ptr = (u8 *)&ref[i] + ref[i].offset;
                RR_objectBundleLoad(ref[i].ptr, obj, depth + 1, out, out_count);
            }
            break;
        case NODE_TYPE_OBJECT:
            out[*out_count] = (ModelObj *)((u8 *)obj + ((BundleItem *)obj)->tree * 8);
            (*out_count)++;
            break;
    }
}

// Writes the addresses of a skin bundle's children to two lists: the first count_a to out_a, the count_b after them to
// out_b. Only works out the addresses; the file isn't changed. Does nothing for another type.
// UNUSED: nothing calls it; parent (never read)
void RR_skinBundleLoad(SkinBundle *bundle, ModelObj *parent, void **out_b, void **out_a) {
    ObjRef *ref = (ObjRef *)bundle;
    s32 count;
    s32 i;

    if (bundle->type == NODE_TYPE_SKINS) {
        ref = bundle->children;
        count = bundle->count_a;
        for (i = 0; i < count; i++) {
            out_a[i] = (u8 *)&ref[i] + ref[i].offset;
        }
        count = bundle->count_b;
        for (i = 0; i < count; i++) {
            out_b[i] = (u8 *)&ref[bundle->count_a + i] + ref[bundle->count_a + i].offset;
        }
    }
}

// Writes the addresses of a sprite bundle's children to out and their number to *out_count. The file isn't changed.
// Does nothing for another type.
// UNUSED: nothing calls it; parent (never read)
void RR_spriteBundleLoad(ModelObj *obj, ModelObj *parent, void **out, s32 *out_count) {
    ObjRef *ref;
    s32 count;
    s32 i;

    if (obj->type == NODE_TYPE_SPRITE_BUNDLE) {
        ref = ((Bundle *)obj)->children;
        count = ((Bundle *)obj)->count;
        *out_count = count;
        for (i = 0; i < count; i++) {
            out[i] = (u8 *)&ref[i] + ref[i].offset;
        }
    }
}

// The original name of an object type, for messages: searches s_op_names from the start. NULL if it isn't there.
// UNUSED: nothing calls it
char *RR_opName(s32 type) {
    s32 i;
    OpName *op;

    for (i = 0, op = s_op_names; i < OP_NAME_COUNT; i++, op++) {
        if (op->type == type) {
            return op->name;
        }
    }
    return NULL;
}
