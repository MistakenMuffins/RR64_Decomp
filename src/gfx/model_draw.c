// Draws models straight from their node lists: textures, triangles and matrices (0x8000E640 - 0x80010634).
// Instances normally have ready-made display lists instead (inst_draw.c).
#include "common.h"
#include "ultra.h"
#include "core/game_thread.h"
#include "core/load.h"
#include "core/quat.h"
#include "core/state.h"
#include "gfx/camera.h"
#include "gfx/color.h"
#include "gfx/inst.h"
#include "gfx/model.h"
#include "gfx/node.h"
#include "gfx/sprite.h"
#include "gfx/video.h"
#include "gfx/view.h"
#include "physics/body.h"
#include "race/race_frame.h"
#include "world/decal.h"
#include "world/spawn.h"
#include "world/world.h"

// Something in a list with a model to draw (what it is isn't known: nothing calls RR_modelListDraw).
typedef struct ModelLink {
    u8 pad0[0x1C];
    Node *model;            // 0x1C
    u8 pad20[0x24];
    struct ModelLink *next; // 0x44
} ModelLink;

u16 g_untextured_hidden = 0;            // set: parts without a texture get alpha 0; always 0 (inferred)
static u16 s_unused_8009DB22 = 1;
static s32 s_unused_8009DB24 = 128;
static s32 s_unused_8009DB28 = 128;
u8 *g_texture_loaded = NULL;            // texels loaded last
static f32 s_ortho_near = 200.0f;
static f32 s_ortho_far = -200.0f;
static f32 s_item_glow_red = 0.0f;      // colour of the pickups, always changing
static f32 s_item_glow_green = 0.0f;
static f32 s_item_glow_blue = 0.0f;

Mtx g_ortho_look_mtx;                   // identity
Mtx g_ortho_proj_mtx;
s32 g_tris_drawn;
s32 g_combine_mode;                     // set last (COMBINE_MODE_ number)
static s32 s_unused_800B1A14;
static s32 s_unused_800B1A24;
static s16 s_unused_800B1A2C;

// 1 while that is being done; never read.
static u16 s_in_skin_mtx;
static u16 s_in_model_mtx;
static u16 s_in_bike_shadow_far;
static u16 s_in_rider_shadow_far;
static u16 s_in_bike_shadow;
static u16 s_in_rider_shadow;

// Turns a matrix of floats into the form the RSP wants.
void RR_mtxF2L(f32 mf[4][4], Mtx *m) {
    guMtxF2L(mf, m);
}

// Finds the object's texture: from its own file, a shared one or tex, as flags say (TEXTURE_FROM_...).
// Returns 0 if it has none.
s32 RR_textureFind(N64Polyset *obj, u32 flags, Texture *tex, Texture **out) {
    u16 id;
    u16 slot;

    if (flags & TEXTURE_FROM_SHARED) {
        id = obj->texture_slot;
    } else if (flags & TEXTURE_FROM_ARGUMENT) {
        id = 0;
    } else {
        id = obj->texture;
    }
    if (id != TEXTURE_NONE) {
        if (flags & TEXTURE_FROM_OBJECT) {
            *out = (Texture *)((u8 *)obj - obj->texture * 8);
        } else if (flags & TEXTURE_FROM_SHARED) {
            slot = obj->texture_slot;
            if ((*out = g_shared_textures[slot].ptr) != NULL) {
                g_shared_textures[slot].time = g_frame_count;
                g_shared_textures[slot].state = LOAD_STATE_LOADED;
            } else if (g_shared_textures[slot].state == LOAD_STATE_FREE) {
                RR_loadAlloc(&g_shared_textures[slot], HEAP_TEXTURES, g_shared_textures[slot].size * 8,
                             g_shared_textures[slot].rom);
                g_shared_textures[slot].state = LOAD_STATE_LOADED;
                *out = g_shared_textures[slot].ptr;
            }
        } else if (flags & TEXTURE_FROM_ARGUMENT) {
            *out = tex;
        }
        return 1;
    }
    return 0;
}

// The power of two that the texture's width and height are (for wrapping).
void RR_textureMasks(Texture *tex, s8 *masks, s8 *maskt) {
    switch (tex->width) {
        case 2:
            *masks = 1;
            break;
        case 4:
            *masks = 2;
            break;
        case 8:
            *masks = 3;
            break;
        case 16:
            *masks = 4;
            break;
        case 32:
            *masks = 5;
            break;
        case 64:
            *masks = 6;
            break;
        case 128:
            *masks = 7;
            break;
        default:
            *masks = 8;
            break;
    }
    switch (tex->height) {
        case 2:
            *maskt = 1;
            break;
        case 4:
            *maskt = 2;
            break;
        case 8:
            *maskt = 3;
            break;
        case 16:
            *maskt = 4;
            break;
        case 32:
            *maskt = 5;
            break;
        case 64:
            *maskt = 6;
            break;
        case 128:
            *maskt = 7;
            break;
        default:
            *maskt = 8;
            break;
    }
}

// Sets the combiner and render mode for a texture.
void RR_textureSetCombine(Texture *tex, Gfx **gfx, u32 flags) {
    if (flags & TEXTURE_AS_SHADOW) {
        SET_COMBINE((*gfx)++, COMBINE_MODE_SHADOW, CC_SHADOW, G_RM_ZB_XLU_SURF2);
    } else if (flags & TEXTURE_FROM_SHARED) {
        if (tex->flags & TEXTURE_FLAG_CUTOUT) {
            SET_COMBINE((*gfx)++, COMBINE_MODE_SHARED_CUTOUT, CC_TEXTURE_SHADE, G_RM_AA_ZB_TEX_EDGE2);
        } else if (tex->flags & TEXTURE_FLAG_INTENSITY) {
            SET_COMBINE((*gfx)++, COMBINE_MODE_SHARED_INTENSITY, CC_TEXTURE_SHADE, G_RM_XLU_SURF2);
        } else {
            SET_COMBINE((*gfx)++, COMBINE_MODE_SHARED, CC_TEXTURE_SHADE, G_RM_ZB_OPA_SURF2);
        }
    } else {
        if (tex->flags & TEXTURE_FLAG_CUTOUT) {
            SET_COMBINE((*gfx)++, COMBINE_MODE_CUTOUT, CC_TEXTURE_ENV, G_RM_AA_ZB_TEX_EDGE2);
        } else if (tex->flags & TEXTURE_FLAG_INTENSITY) {
            SET_COMBINE((*gfx)++, COMBINE_MODE_INTENSITY, CC_TEXTURE_ENV, G_RM_ZB_XLU_SURF2);
        } else {
            SET_COMBINE((*gfx)++, COMBINE_MODE_OPAQUE, CC_TEXTURE_ENV, G_RM_ZB_OPA_SURF2);
        }
    }
}

// Loads the texture, whose texels are at texels.
void RR_textureLoad(Texture *tex, u8 *texels, Gfx **gfx, s8 masks, s8 maskt) {
    u8 *palette;

    switch (tex->bits) {
        case 16:
        default:
            gDPLoadTextureMask16((*gfx)++, texels, G_IM_FMT_RGBA, tex->width, tex->height, masks, maskt);
            break;
        case 8:
            if (tex->flags & TEXTURE_FLAG_INTENSITY) {
                gDPLoadTextureMask8((*gfx)++, texels, G_IM_FMT_I, tex->width, tex->height, masks, maskt);
                gDPSetTextureLUT((*gfx)++, G_TT_NONE);
            } else {
                palette = texels + tex->palette;
                gDPLoadTextureMask8((*gfx)++, texels, G_IM_FMT_CI, tex->width, tex->height, masks, maskt);
                gDPLoadTLUT((*gfx)++, 256, palette);
                gDPSetTextureLUT((*gfx)++, G_TT_RGBA16);
            }
            break;
        case 4:
            if (tex->flags & TEXTURE_FLAG_INTENSITY) {
                gDPLoadTextureMask4((*gfx)++, texels, G_IM_FMT_I, tex->width, tex->height, masks, maskt);
            } else {
                gDPSetTextureLUT((*gfx)++, G_TT_RGBA16);
                palette = texels + tex->palette;
                gDPLoadTLUT((*gfx)++, 16, palette);
                gDPLoadTextureMask4((*gfx)++, texels, G_IM_FMT_CI, tex->width, tex->height, masks, maskt);
            }
            break;
    }
}

// Sets up the object's texture (or none) in the display list; an animated one moves on.
void RR_textureSet(N64Polyset *obj, u32 flags, Texture *tex) {
    s8 masks;
    s8 maskt;
    Texture *found;
    Gfx *gfx = g_gfx_head;
    u8 *texels;

    if (RR_textureFind(obj, flags, tex, &found) && found != NULL) {
        texels = found->texels;
        if (found->flags & TEXTURE_FLAG_ANIMATED) {
            found->time += 16.666666f;     // ms
            if (found->time >= found->frame_time) {
                found->frame++;
                found->time -= found->frame_time;
            }
            if (found->frame == found->frame_count) {
                found->frame = 0;
            }
            texels += found->frame * found->frame_size;
        }
        RR_textureSetCombine(found, &gfx, flags);
        if (texels != g_texture_loaded) {
            g_texture_loaded = texels;
            gDPPipeSync(gfx++);
            gSPTexture(gfx++, 0x8000, 0x8000, G_ON);
            RR_textureMasks(found, &masks, &maskt);
            RR_textureLoad(found, texels, &gfx, masks, maskt);
        }
    } else {
        gSPTexture(gfx++, 0, 0, G_OFF);
        SET_COMBINE_UNTEXTURED(gfx++);
    }
    g_gfx_head = gfx;
}

// Adds the commands for the object's vertices and triangles: two triangles a command, an odd one first.
void RR_polysetAddTris(N64Polyset *obj, Gfx **gfx) {
    Mesh *mesh = obj->meshes;
    s32 i;
    s32 tris_left;
    u16 *tri;
    Gfx *end;

    for (i = obj->count; i > 0; i--) {
        tri = (u16 *)((Mesh *)((u8 *)mesh + mesh->vtx_size))->vtx;
        gSPVertex((*gfx)++, mesh->vtx, mesh->vtx_count, 0);
        tris_left = mesh->tri_count;
        g_tris_drawn += tris_left;
        if (tris_left & 1) {
            (*gfx)->w0 = TRI(G_TRI1, *tri);
            tris_left--;
            tri++;
            (*gfx)++;
        }
        end = *gfx + (tris_left >> 1);
        while (*gfx != end) {
            (*gfx)->w0 = TRI(G_TRI2, tri[0]);
            (*gfx)->w1 = TRI(0, tri[1]);
            tri += 2;
            (*gfx)++;
        }
        mesh = (Mesh *)((u8 *)mesh + mesh->size);
    }
}

// Draws a piece of a model with its own texture.
void RR_polysetDrawTextured(N64Polyset *obj, u32 flags) {
    Gfx *gfx;

    RR_textureSet(obj, flags | TEXTURE_FROM_OBJECT, NULL);
    gfx = g_gfx_head;
    RR_polysetAddTris(obj, &gfx);
    g_gfx_head = gfx;
}

// The same with the texture that is already set. flags is not used.
void RR_polysetDraw(N64Polyset *obj, u32 flags) {
    Gfx *gfx = g_gfx_head;

    RR_polysetAddTris(obj, &gfx);
    g_gfx_head = gfx;
}

// Draws a model, each part with the texture from its file. Every group of nodes has its own matrix, which is taken away
// after the last node of the group. flags: TEXTURE_ bits.
void RR_modelDraw(Node *node, u32 flags) {
    f32 mf[4][4];
    Mtx mtx;
    N64Entity *obj;

    while (node != NULL) {
        switch (node->type) {
            case NODE_TYPE_ENTITY:
                obj = (N64Entity *)node->data;
                if (node->flags & NODE_FLAG_HIDDEN) {
                    return;
                }
                RR_viewLoadMatrices(obj->basis);
                RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                if (obj->basis == VIEW_BASIS_TRACK) {
                    mf[2][0] *= 0.5f;
                    mf[2][1] *= 0.5f;
                    mf[2][2] *= 0.5f;
                    mf[2][3] *= 0.5f;
                }
                s_in_model_mtx = 1;
                RR_mtxF2L(mf, &mtx);
                s_in_model_mtx = 0;
                RR_mtxLoad(&mtx);
                break;
            case NODE_TYPE_GROUP:
                RR_mtxMulQuat(&node->xform->rot, &node->xform->pos);
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case NODE_TYPE_SHAPE:
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case NODE_TYPE_POLYSET:
                RR_polysetDrawTextured((N64Polyset *)node->data, flags);
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
}

// Sets up the matrices of the two functions below: a screen of 640 x 480, times scale.
void RR_orthoInit(f32 scale) {
    guOrtho(&g_ortho_proj_mtx, 0.0f, scale * 640.0f, scale * 480.0f, 0.0f, s_ortho_near, s_ortho_far, 1.0f);
    guMtxIdent(&g_ortho_look_mtx);
}

// As RR_modelDraw, flat on the screen.
void RR_modelDrawOrtho(Node *node, u32 flags) {
    f32 mf[4][4];
    Mtx mtx;

    while (node != NULL) {
        switch (node->type) {
            case NODE_TYPE_ENTITY:
                if (node->flags & NODE_FLAG_HIDDEN) {
                    return;
                }
                gSPMatrix(g_gfx_head++, &g_ortho_proj_mtx, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
                gSPMatrix(g_gfx_head++, &g_ortho_look_mtx, G_MTX_PROJECTION | G_MTX_MUL | G_MTX_NOPUSH);
                RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                s_in_model_mtx = 1;
                RR_mtxF2L(mf, &mtx);
                s_in_model_mtx = 0;
                RR_mtxLoad(&mtx);
                break;
            case NODE_TYPE_GROUP:
                RR_mtxMulQuat(&node->xform->rot, &node->xform->pos);
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case NODE_TYPE_SHAPE:
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case NODE_TYPE_POLYSET:
                RR_polysetDrawTextured((N64Polyset *)node->data, flags);
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
}

// As RR_modelDrawSkin, flat on the screen.
void RR_modelDrawOrthoSkin(Node *node, u32 flags) {
    f32 mf[4][4];
    Mtx mtx;
    N64Polyset *obj;

    while (node != NULL) {
        switch (node->type) {
            case NODE_TYPE_ENTITY:
                if (node->flags & NODE_FLAG_HIDDEN) {
                    return;
                }
                gSPMatrix(g_gfx_head++, &g_ortho_proj_mtx, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH);
                gSPMatrix(g_gfx_head++, &g_ortho_look_mtx, G_MTX_PROJECTION | G_MTX_MUL | G_MTX_NOPUSH);
                RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                s_in_model_mtx = 1;
                RR_mtxF2L(mf, &mtx);
                s_in_model_mtx = 0;
                RR_mtxLoad(&mtx);
                break;
            case NODE_TYPE_GROUP:
                RR_mtxMulQuat(&node->xform->rot, &node->xform->pos);
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case NODE_TYPE_SHAPE:
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case NODE_TYPE_POLYSET:
                obj = (N64Polyset *)node->data;
                RR_textureSet(NULL, TEXTURE_FROM_ARGUMENT, node->texture);
                RR_polysetDraw(obj, flags);
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
}

// Draws a model with the textures its nodes were given.
void RR_modelDrawSkin(Node *node, u32 flags) {
    f32 mf[4][4];
    Mtx mtx;
    N64Entity *root;
    N64Polyset *obj;

    while (node != NULL) {
        switch (node->type) {
            case NODE_TYPE_ENTITY:
                root = (N64Entity *)node->data;
                if (node->flags & NODE_FLAG_HIDDEN) {
                    return;
                }
                RR_viewLoadMatrices(root->basis);
                RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                if (root->basis == VIEW_BASIS_TRACK) {
                    mf[2][0] *= 0.5f;
                    mf[2][1] *= 0.5f;
                    mf[2][2] *= 0.5f;
                    mf[2][3] *= 0.5f;
                }
                s_in_skin_mtx = 1;
                RR_mtxF2L(mf, &mtx);
                s_in_skin_mtx = 0;
                RR_mtxLoad(&mtx);
                break;
            case NODE_TYPE_GROUP:
                RR_mtxMulQuat(&node->xform->rot, &node->xform->pos);
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case NODE_TYPE_SHAPE:
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case NODE_TYPE_POLYSET:
                obj = (N64Polyset *)node->data;
                RR_textureSet(NULL, TEXTURE_FROM_ARGUMENT, node->texture);
                RR_polysetDraw(obj, flags);
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
}

// Draws the shown instances of the list. A pickup is a sprite whose colour changes all the time.
void RR_instListDraw(Inst *inst) {
    Vec3f pos;

    s_item_glow_red += 0.05f;
    if (s_item_glow_red > 1.0f) {
        s_item_glow_red = 0.0f;
    }
    s_item_glow_green += 0.01f;
    if (s_item_glow_green > 1.0f) {
        s_item_glow_green = 0.0f;
    }
    s_item_glow_blue += 0.1f;
    if (s_item_glow_blue > 1.0f) {
        s_item_glow_blue = 0.0f;
    }
    while (inst != NULL) {
        if (inst->type == INST_TYPE_PICKUP) {
            if (RR_posToScene(&inst->owner.link->pos, &pos)) {
                RR_spriteDraw(g_ui_sprites, g_item_sprites[inst->index], pos.x, pos.y, pos.z, 0, 0, 4.0f, 4.0f, 1.0f,
                              1.0f, 0.0f, 0.0f, s_item_glow_red, s_item_glow_green, s_item_glow_blue,
                              SPRITE_FLAG_SHRINK | SPRITE_FLAG_DEPTH | SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_SECOND_COLOR,
                              (u16)(g_view_camera - 1) + (1 << g_split_screen));
            }
            inst = inst->next;
            continue;
        }
        if (inst->model->flags & NODE_FLAG_HIDDEN) {
            inst = inst->next;
            continue;
        }
        if (inst->type == INST_TYPE_BIKE) {
            RR_envColorSet(inst->owner.bike->obj[BIKE_POINT_FRONT_WHEEL].color);
            RR_modelDraw(inst->model, 0);
        } else if (inst->type == INST_TYPE_RIDER) {
            if (!g_use_inst_lists) {
                if (inst->owner.rider->on_bike) {
                    RR_envColorSet(inst->owner.rider->bike->obj[BIKE_POINT_FRONT_WHEEL].color);
                } else {
                    RR_envColorSet(inst->owner.rider->obj[0].color);
                }
                RR_modelDrawSkin(inst->model, 0);
                if (inst->owner.rider->weapon_node != NULL &&
                    (inst->owner.rider->weapon_posed & inst->owner.rider->show_weapon)) {
                    RR_modelDraw(inst->owner.rider->weapon_node, 0);
                }
            }
        } else if (inst->type == INST_TYPE_PROP) {
            RR_envColorSet(inst->owner.prop->obj[0].color);
            RR_modelDrawSkin(inst->model, 0);
        } else if (inst->type == INST_TYPE_TRAFFIC) {
            RR_envColorSet(inst->owner.traffic->obj[0].color);
            RR_modelDraw(inst->model, 0);
        } else {
            RR_envColorWhite();
            RR_modelDraw(inst->model, 0);
        }
        inst = inst->next;
    }
}

// Draws every model of a list; nothing calls it.
void RR_modelListDraw(ModelLink *link) {
    RR_envColorWhite();
    for (; link != NULL; link = link->next) {
        RR_modelDraw(link->model, 0);
    }
}

// Draws the shadows of each bike that is near and of its rider, but not on water.
// ROM quirk: the second branch, for bikes with airborne_timer set, can never run: past base.z (400) the distance is
// never below rider.x (25). Perhaps base.w (1600) was meant.
void RR_shadowsDraw(void) {
    Inst *inst = g_bike_insts;
    s32 i;

    RR_envColorWhite();
    for (; inst != NULL; inst = inst->next) {
        if (inst->model->flags & NODE_FLAG_HIDDEN) {
            continue;
        }
        if (inst->lod_dist[g_view_camera] < g_lod_dists.base.z) {
            i = inst->index;
            s_in_bike_shadow = 1;
            if (inst->owner.bike->obj[BIKE_POINT_BODY].surface != SURFACE_WATER) {
                RR_modelDraw(g_bike_shadows[i], TEXTURE_AS_SHADOW);
            }
            s_in_bike_shadow = 0;
            s_in_rider_shadow = 1;
            if (inst->owner.bike->rider_on) {
                if (inst->owner.bike->obj[BIKE_POINT_BODY].surface != SURFACE_WATER) {
                    RR_modelDraw(g_rider_shadows[i], TEXTURE_AS_SHADOW);
                }
            } else if (inst->owner.bike->rider->obj[0].surface != SURFACE_WATER &&
                       inst->owner.bike->rider->body.flags == BODY_FLAG_NO_REST) {
                RR_modelDraw(g_rider_shadows[i], TEXTURE_AS_SHADOW);
            }
            s_in_rider_shadow = 0;
        } else if (inst->lod_dist[g_view_camera] < g_lod_dists.rider.x && inst->owner.bike->airborne_timer > 0.0f) {
            i = inst->index;
            s_in_bike_shadow_far = 1;
            if (inst->owner.bike->obj[BIKE_POINT_BODY].surface != SURFACE_WATER) {
                RR_modelDraw(g_bike_shadows[i], TEXTURE_AS_SHADOW);
            }
            s_in_bike_shadow_far = 0;
            s_in_rider_shadow_far = 1;
            if (inst->owner.bike->rider_on) {
                if (inst->owner.bike->obj[BIKE_POINT_BODY].surface != SURFACE_WATER) {
                    RR_modelDraw(g_rider_shadows[i], TEXTURE_AS_SHADOW);
                }
            } else if (inst->owner.bike->rider->obj[0].surface != SURFACE_WATER) {
                RR_modelDraw(g_rider_shadows[i], TEXTURE_AS_SHADOW);
            }
            s_in_rider_shadow_far = 0;
        }
    }
}
