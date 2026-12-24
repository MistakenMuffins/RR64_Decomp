// Draws models straight from their node lists: textures, triangles and matrices (0x8000E640 - 0x80010634).
// Instances normally have ready-made display lists instead (inst_draw.c).
#include "common.h"
#include "bike.h"
#include "gfx.h"
#include "link.h"
#include "model.h"
#include "road.h"
#include "sprite.h"
#include "view.h"

// Something in a list with a model to draw (what it is isn't known: nothing calls RR_modelListDraw).
typedef struct ModelLink {
    u8 pad0[0x1C];
    Node *model;            // 0x1C
    u8 pad20[0x24];
    struct ModelLink *next; // 0x44
} ModelLink;

void RR_loadAlloc(void *dst, s32 heap, s32 size, u32 rom);
void guMtxF2L(f32 mf[4][4], Mtx *m);
void guMtxIdent(Mtx *m);
void guOrtho(Mtx *m, f32 l, f32 r, f32 b, f32 t, f32 n, f32 f, f32 scale);
Node *RR_nodeFollow(Node *n, s16 link);
s32 RR_posToScene(Vec3f *pos, Vec3f *out);
void RR_quatToMatrix(Vec4f *q, Vec3f *pos, f32 m[4][4]);
void RR_envColorSet(u8 *c);
void RR_envColorWhite(void);
void RR_viewLoadMatrices(s32 i);
void RR_mtxLoad(Mtx *m);
void RR_mtxMulQuat(Vec4f *q, Vec3f *pos);
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);

extern u32 g_frame_count;
extern SpriteBank *g_ui_sprites;
extern u16 g_untextured_hidden;
extern f32 g_ortho_near;
extern f32 g_ortho_far;
extern f32 g_item_glow_red;          // colour of the type 7 sprites
extern f32 g_item_glow_green;
extern f32 g_item_glow_blue;
extern u16 g_item_sprites[];        // by item
extern s32 g_split_screen;          // view layout (0: one view, 1: two, 2: four)
extern u16 g_use_inst_lists;          // set: they are drawn with their ready-made lists (RR_instDrawList)
extern Mtx g_ortho_look_mtx;
extern Mtx g_ortho_proj_mtx;
extern u16 g_in_skin_mtx;
extern s32 g_tris_drawn;
extern u16 g_in_model_mtx;

void RR_mtxF2L(f32 mf[4][4], Mtx *m) {
    guMtxF2L(mf, m);
}

// Finds the object's texture: from its own file, a shared one (flag 0x40000000) or tex (0x80000000).
// Returns 0 if it has none.
s32 RR_textureFind(N64Polyset *obj, u32 flags, Texture *tex, Texture **out) {
    u16 id;
    u16 slot;

    if (flags & 0x40000000) {
        id = obj->texture_slot;
    } else if (flags & 0x80000000) {
        id = 0;
    } else {
        id = obj->texture;
    }
    if (id != 0xFFFF) {
        if (flags & 0x20000000) {
            *out = (Texture *)((u8 *)obj - obj->texture * 8);
        } else if (flags & 0x40000000) {
            slot = obj->texture_slot;
            if ((*out = g_shared_textures[slot].ptr) != NULL) {
                g_shared_textures[slot].time = g_frame_count;
                g_shared_textures[slot].state = 5;
            } else if (g_shared_textures[slot].state == 1) {
                RR_loadAlloc(&g_shared_textures[slot], 3, g_shared_textures[slot].size * 8,
                              g_shared_textures[slot].rom);
                g_shared_textures[slot].state = 5;
                *out = g_shared_textures[slot].ptr;
            }
        } else if (flags & 0x80000000) {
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

#define SET_COMBINE(gfx, mode, a, b, render)    \
    if (g_combine_mode != (mode)) {             \
        gDPPipeSync((*gfx)++);                  \
        gCmd((*gfx)++, a, b);                   \
        gCmd((*gfx)++, 0xE200001C, render);     \
        g_combine_mode = (mode);                \
    }

// Sets the combiner and render mode for a texture.
void RR_textureSetCombine(Texture *tex, Gfx **gfx, u32 flags) {
    if (flags & 0x1000000) {
        SET_COMBINE(gfx, 9, 0xFCF1FFFF, 0xFFFFF238, 0xC8104A50);
    } else if (flags & 0x40000000) {
        if (tex->flags & 0x4000) {
            SET_COMBINE(gfx, 13, 0xFC127FFF, 0xFFFDF238, 0xC8113078);
        } else if (tex->flags & 0x8000) {
            SET_COMBINE(gfx, 11, 0xFC127FFF, 0xFFFDF238, 0xC8104240);
        } else {
            SET_COMBINE(gfx, 12, 0xFC127FFF, 0xFFFDF238, 0xC8112230);
        }
    } else {
        if (tex->flags & 0x4000) {
            SET_COMBINE(gfx, 6, 0xFC129BFF, 0xFFFDF638, 0xC8113078);
        } else if (tex->flags & 0x8000) {
            SET_COMBINE(gfx, 7, 0xFC129BFF, 0xFFFDF638, 0xC8104A50);
        } else {
            SET_COMBINE(gfx, 5, 0xFC129BFF, 0xFFFDF638, 0xC8112230);
        }
    }
}

// Loads the texture, whose texels are at texels.
void RR_textureLoad(Texture *tex, u8 *texels, Gfx **gfx, s8 masks, s8 maskt) {
    u8 *palette;

    switch (tex->bits) {
        case 16:
        default:
            gDPLoadTextureMask16((*gfx)++, texels, 0, tex->width, tex->height, masks, maskt);
            break;
        case 8:
            if (tex->flags & 0x8000) {
                gDPLoadTextureMask8((*gfx)++, texels, 4, tex->width, tex->height, masks, maskt);
                gDPSetTextureLUT((*gfx)++, 0);
            } else {
                palette = texels + tex->palette;
                gDPLoadTextureMask8((*gfx)++, texels, 2, tex->width, tex->height, masks, maskt);
                gDPLoadTLUT((*gfx)++, 256, palette);
                gDPSetTextureLUT((*gfx)++, 0x8000);
            }
            break;
        case 4:
            if (tex->flags & 0x8000) {
                gDPLoadTextureMask4((*gfx)++, texels, 4, tex->width, tex->height, masks, maskt);
            } else {
                gDPSetTextureLUT((*gfx)++, 0x8000);
                palette = texels + tex->palette;
                gDPLoadTLUT((*gfx)++, 16, palette);
                gDPLoadTextureMask4((*gfx)++, texels, 2, tex->width, tex->height, masks, maskt);
            }
            break;
    }
}

// Sets up the object's texture (or none) in the display list; an animated one moves on.
void RR_textureSet(N64Polyset *obj, u32 flags, Texture *tex) {
    s8 masks;
    s8 maskt;
    Texture *t;
    Gfx *gfx = g_gfx_head;
    u8 *texels;

    if (RR_textureFind(obj, flags, tex, &t) && t != NULL) {
        texels = t->texels;
        if (t->flags & 4) {
            t->time += 16.666666f;
            if (t->time >= t->frame_time) {
                t->frame++;
                t->time -= t->frame_time;
            }
            if (t->frame == t->frame_count) {
                t->frame = 0;
            }
            texels += t->frame * t->frame_size;
        }
        RR_textureSetCombine(t, &gfx, flags);
        if (texels != g_texture_loaded) {
            g_texture_loaded = texels;
            gDPPipeSync(gfx++);
            gSPTexture(gfx++, 0x8000, 0x8000, 2);
            RR_textureMasks(t, &masks, &maskt);
            RR_textureLoad(t, texels, &gfx, masks, maskt);
        }
    } else {
        gSPTexture(gfx++, 0, 0, 0);
        if (g_untextured_hidden) {
            if (g_combine_mode != 1) {
                gDPPipeSync(gfx++);
                gCmd(gfx++, 0xFC5FDFFF, 0xFFFFFE38);
                gCmd(gfx++, 0xE200001C, 0xC8107858);
                g_combine_mode = 1;
            }
        } else if (g_combine_mode != 2) {
            gDPPipeSync(gfx++);
            gCmd(gfx++, 0xFCFFFFFF, 0xFFFE7838);
            gCmd(gfx++, 0xE200001C, 0xC8112230);
            g_combine_mode = 2;
        }
    }
    g_gfx_head = gfx;
}

// Adds the commands for the object's vertices and triangles.
void RR_polysetAddTris(N64Polyset *obj, Gfx **gfx) {
    Mesh *mesh = obj->meshes;
    s32 i;
    s32 n;
    u16 *tri;
    Gfx *end;

    for (i = obj->count; i > 0; i--) {
        tri = (u16 *)((Mesh *)((u8 *)mesh + mesh->vtx_size))->vtx;
        gSPVertex((*gfx)++, mesh->vtx, mesh->vtx_count, 0);
        n = mesh->tri_count;
        g_tris_drawn += n;
        if (n & 1) {
            (*gfx)->w0 = TRI(0x05000000, *tri);
            n--;
            tri++;
            (*gfx)++;
        }
        end = *gfx + (n >> 1);
        while (*gfx != end) {
            (*gfx)->w0 = TRI(0x06000000, tri[0]);
            (*gfx)->w1 = TRI(0, tri[1]);
            tri += 2;
            (*gfx)++;
        }
        mesh = (Mesh *)((u8 *)mesh + mesh->size);
    }
}

void RR_polysetDrawTextured(N64Polyset *obj, u32 flags) {
    Gfx *gfx;

    RR_textureSet(obj, flags | 0x20000000, NULL);
    gfx = g_gfx_head;
    RR_polysetAddTris(obj, &gfx);
    g_gfx_head = gfx;
}

void RR_polysetDraw(N64Polyset *obj, u32 flags) {
    Gfx *gfx = g_gfx_head;

    RR_polysetAddTris(obj, &gfx);
    g_gfx_head = gfx;
}

// Draws a model, each part with the texture from its file.
void RR_modelDraw(Node *node, u32 flags) {
    f32 mf[4][4];
    Mtx mtx;
    N64Entity *obj;

    while (node != NULL) {
        switch (node->type) {
            case 0x13:
                obj = (N64Entity *)node->data;
                if (node->flags & 1) {
                    return;
                }
                RR_viewLoadMatrices(obj->basis);
                RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                if (obj->basis == 0) {
                    mf[2][0] *= 0.5f;
                    mf[2][1] *= 0.5f;
                    mf[2][2] *= 0.5f;
                    mf[2][3] *= 0.5f;
                }
                g_in_model_mtx = 1;
                RR_mtxF2L(mf, &mtx);
                g_in_model_mtx = 0;
                RR_mtxLoad(&mtx);
                break;
            case 0x12:
                RR_mtxMulQuat(&node->xform->rot, &node->xform->pos);
                if (node->flags & 0x4000) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case 0x11:
                if (node->flags & 0x4000) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case 0x10:
                RR_polysetDrawTextured((N64Polyset *)node->data, flags);
                if (node->flags & 0x4000) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
}

// Sets up the matrices of the two functions below: a screen of 640 x 480, times scale.
void RR_orthoInit(f32 scale) {
    guOrtho(&g_ortho_proj_mtx, 0.0f, scale * 640.0f, scale * 480.0f, 0.0f, g_ortho_near, g_ortho_far, 1.0f);
    guMtxIdent(&g_ortho_look_mtx);
}

// As RR_modelDraw, flat on the screen.
void RR_modelDrawOrtho(Node *node, u32 flags) {
    f32 mf[4][4];
    Mtx mtx;

    while (node != NULL) {
        switch (node->type) {
            case 0x13:
                if (node->flags & 1) {
                    return;
                }
                gSPMatrix(g_gfx_head++, &g_ortho_proj_mtx, 7);
                gSPMatrix(g_gfx_head++, &g_ortho_look_mtx, 5);
                RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                g_in_model_mtx = 1;
                RR_mtxF2L(mf, &mtx);
                g_in_model_mtx = 0;
                RR_mtxLoad(&mtx);
                break;
            case 0x12:
                RR_mtxMulQuat(&node->xform->rot, &node->xform->pos);
                if (node->flags & 0x4000) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case 0x11:
                if (node->flags & 0x4000) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case 0x10:
                RR_polysetDrawTextured((N64Polyset *)node->data, flags);
                if (node->flags & 0x4000) {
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
            case 0x13:
                if (node->flags & 1) {
                    return;
                }
                gSPMatrix(g_gfx_head++, &g_ortho_proj_mtx, 7);
                gSPMatrix(g_gfx_head++, &g_ortho_look_mtx, 5);
                RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                g_in_model_mtx = 1;
                RR_mtxF2L(mf, &mtx);
                g_in_model_mtx = 0;
                RR_mtxLoad(&mtx);
                break;
            case 0x12:
                RR_mtxMulQuat(&node->xform->rot, &node->xform->pos);
                if (node->flags & 0x4000) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case 0x11:
                if (node->flags & 0x4000) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case 0x10:
                obj = (N64Polyset *)node->data;
                RR_textureSet(NULL, 0x80000000, node->texture);
                RR_polysetDraw(obj, flags);
                if (node->flags & 0x4000) {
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
            case 0x13:
                root = (N64Entity *)node->data;
                if (node->flags & 1) {
                    return;
                }
                RR_viewLoadMatrices(root->basis);
                RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                if (root->basis == 0) {
                    mf[2][0] *= 0.5f;
                    mf[2][1] *= 0.5f;
                    mf[2][2] *= 0.5f;
                    mf[2][3] *= 0.5f;
                }
                g_in_skin_mtx = 1;
                RR_mtxF2L(mf, &mtx);
                g_in_skin_mtx = 0;
                RR_mtxLoad(&mtx);
                break;
            case 0x12:
                RR_mtxMulQuat(&node->xform->rot, &node->xform->pos);
                if (node->flags & 0x4000) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case 0x11:
                if (node->flags & 0x4000) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
            case 0x10:
                obj = (N64Polyset *)node->data;
                RR_textureSet(NULL, 0x80000000, node->texture);
                RR_polysetDraw(obj, flags);
                if (node->flags & 0x4000) {
                    gSPPopMatrix(g_gfx_head++);
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
}

// Draws the shown instances of the list. Type 7 is a sprite whose colour changes all the time.
void RR_instListDraw(Inst *inst) {
    Vec3f pos;

    g_item_glow_red += 0.05f;
    if (g_item_glow_red > 1.0f) {
        g_item_glow_red = 0.0f;
    }
    g_item_glow_green += 0.01f;
    if (g_item_glow_green > 1.0f) {
        g_item_glow_green = 0.0f;
    }
    g_item_glow_blue += 0.1f;
    if (g_item_glow_blue > 1.0f) {
        g_item_glow_blue = 0.0f;
    }
    while (inst != NULL) {
        if (inst->type == 7) {
            if (RR_posToScene(&inst->owner.link->pos, &pos)) {
                RR_spriteDraw(g_ui_sprites, g_item_sprites[inst->index], pos.x, pos.y, pos.z, 0, 0, 4.0f, 4.0f, 1.0f,
                              1.0f, 0.0f, 0.0f, g_item_glow_red, g_item_glow_green, g_item_glow_blue, 0x101C,
                              (u16)(g_view_camera - 1) + (1 << g_split_screen));
            }
            inst = inst->next;
            continue;
        }
        if (inst->model->flags & 1) {
            inst = inst->next;
            continue;
        }
        if (inst->type == 1) {
            RR_envColorSet(inst->owner.bike->obj[0].color);
            RR_modelDraw(inst->model, 0);
        } else if (inst->type == 2) {
            if (!g_use_inst_lists) {
                if (inst->owner.rider->on_bike) {
                    RR_envColorSet(inst->owner.rider->bike->obj[0].color);
                } else {
                    RR_envColorSet(inst->owner.rider->obj[0].color);
                }
                RR_modelDrawSkin(inst->model, 0);
                if (inst->owner.rider->weapon_node != NULL &&
                    (inst->owner.rider->weapon_posed & inst->owner.rider->show_weapon)) {
                    RR_modelDraw(inst->owner.rider->weapon_node, 0);
                }
            }
        } else if (inst->type == 3) {
            RR_envColorSet(inst->owner.prop->obj[0].color);
            RR_modelDrawSkin(inst->model, 0);
        } else if (inst->type == 4) {
            RR_envColorSet(inst->owner.traffic->obj[0].color);
            RR_modelDraw(inst->model, 0);
        } else {
            RR_envColorWhite();
            RR_modelDraw(inst->model, 0);
        }
        inst = inst->next;
    }
}

void RR_modelListDraw(ModelLink *p) {
    RR_envColorWhite();
    for (; p != NULL; p = p->next) {
        RR_modelDraw(p->model, 0);
    }
}

#define SURFACE_NONE 13     // Obj.surface: nothing to cast a shadow on

extern u16 g_in_bike_shadow_far;
extern u16 g_in_rider_shadow_far;
extern u16 g_in_bike_shadow;
extern u16 g_in_rider_shadow;
extern Node *g_bike_shadows[];
extern Node *g_rider_shadows[];

// Draws the shadows of each bike that is near and of its rider. The second branch, for bikes with airborne_timer set, can never run: past base.z (400), the distance
// is never below rider.x (25). Perhaps base.w (1600) was meant.
void RR_shadowsDraw(void) {
    Inst *inst = g_bike_insts;
    s32 i;

    RR_envColorWhite();
    for (; inst != NULL; inst = inst->next) {
        if (inst->model->flags & 1) {
            continue;
        }
        if (inst->lod_dist[g_view_camera] < g_lod_dists.base.z) {
            i = inst->index;
            g_in_bike_shadow = 1;
            if (inst->owner.bike->obj[2].surface != SURFACE_NONE) {
                RR_modelDraw(g_bike_shadows[i], 0x1000000);
            }
            g_in_bike_shadow = 0;
            g_in_rider_shadow = 1;
            if (inst->owner.bike->rider_on) {
                if (inst->owner.bike->obj[2].surface != SURFACE_NONE) {
                    RR_modelDraw(g_rider_shadows[i], 0x1000000);
                }
            } else if (inst->owner.bike->rider->obj[0].surface != SURFACE_NONE &&
                       inst->owner.bike->rider->body.flags == 2) {
                RR_modelDraw(g_rider_shadows[i], 0x1000000);
            }
            g_in_rider_shadow = 0;
        } else if (inst->lod_dist[g_view_camera] < g_lod_dists.rider.x && inst->owner.bike->airborne_timer > 0.0f) {
            i = inst->index;
            g_in_bike_shadow_far = 1;
            if (inst->owner.bike->obj[2].surface != SURFACE_NONE) {
                RR_modelDraw(g_bike_shadows[i], 0x1000000);
            }
            g_in_bike_shadow_far = 0;
            g_in_rider_shadow_far = 1;
            if (inst->owner.bike->rider_on) {
                if (inst->owner.bike->obj[2].surface != SURFACE_NONE) {
                    RR_modelDraw(g_rider_shadows[i], 0x1000000);
                }
            } else if (inst->owner.bike->rider->obj[0].surface != SURFACE_NONE) {
                RR_modelDraw(g_rider_shadows[i], 0x1000000);
            }
            g_in_rider_shadow_far = 0;
        }
    }
}
