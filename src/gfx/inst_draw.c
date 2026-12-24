// Display lists for model instances, built once when the instance is made; its matrices and textures
// are put in segments 5 and 7 and up when it's drawn (0x80010640 - 0x80012108).
#include "common.h"
#include "bike.h"
#include "gfx.h"
#include "link.h"
#include "model.h"
#include "road.h"
#include "view.h"

void _bcopy(void *src, void *dst, s32 n);
void *RR_heapAlloc(s32 heap, u32 size);
void RR_heapFree(s32 heap, void *ptr);
Node *RR_nodeFollow(Node *n, s16 link);
void RR_nodeRemove(Node *n);
void RR_quatToMatrix(Vec4f *q, Vec3f *pos, f32 m[4][4]);
void RR_envColorSet(u8 *c);

extern u16 g_untextured_hidden;
extern u32 s_inst_list_size_max;      // size of the longest list
extern u16 s_inst_lists_shared;      // set: instances of the same model share their lists
extern s32 g_view_mtx_buffer;      // matrix buffer
extern s32 g_view_basis_loaded;      // basis whose matrices are loaded
extern Mtx g_ortho_look_mtx;
extern Mtx g_ortho_proj_mtx;
extern s32 s_inst_texture_count;      // textures in the list so far
extern Gfx g_scratch_gfx[];    // scratch list, to measure
extern u16 g_persp_norms[][3][2];
extern s32 g_view_current;

// Loads the texture from segment 7 + slot.
void RR_textureLoadSegment(Texture *tex, s32 slot, Gfx **gfx, s8 masks, s8 maskt) {
    switch (tex->bits) {
        case 16:
        default:
            gDPLoadTextureMask16((*gfx)++, SEG_ADDR(slot + 7), 0, tex->width, tex->height, masks, maskt);
            break;
        case 8:
            if (tex->flags & TEXTURE_FLAG_INTENSITY) {
                gDPLoadTextureMask8((*gfx)++, SEG_ADDR(slot + 7), 4, tex->width, tex->height, masks, maskt);
                gDPSetTextureLUT((*gfx)++, 0);
            } else {
                gDPLoadTextureMask8((*gfx)++, SEG_ADDR(slot + 7), 2, tex->width, tex->height, masks, maskt);
                gDPLoadTLUT((*gfx)++, 256, SEG_ADDR(slot + 7) + tex->palette);
                gDPSetTextureLUT((*gfx)++, 0x8000);
            }
            break;
        case 4:
            if (tex->flags & TEXTURE_FLAG_INTENSITY) {
                gDPLoadTextureMask4((*gfx)++, SEG_ADDR(slot + 7), 4, tex->width, tex->height, masks, maskt);
            } else {
                gDPSetTextureLUT((*gfx)++, 0x8000);
                gDPLoadTLUT((*gfx)++, 16, SEG_ADDR(slot + 7) + tex->palette);
                gDPLoadTextureMask4((*gfx)++, SEG_ADDR(slot + 7), 2, tex->width, tex->height, masks, maskt);
            }
            break;
    }
}

// Sets up the object's texture (or none), counting the ones loaded.
void RR_textureSetMeasure(N64Polyset *obj, u32 flags, Texture *tex, Gfx **gfx, s16 *count) {
    Texture *t = NULL;
    s8 masks;
    s8 maskt;
    u8 *texels;

    if (RR_textureFind(obj, flags, tex, &t)) {
        texels = t->texels;
        RR_textureSetCombine(t, gfx, flags);
        if (texels != g_texture_loaded) {
            (*count)++;
            gDPPipeSync((*gfx)++);
            g_texture_loaded = texels;
            gSPTexture((*gfx)++, 0x8000, 0x8000, 2);
            RR_textureMasks(t, &masks, &maskt);
            RR_textureLoadSegment(t, 0, gfx, masks, maskt);
        }
    } else {
        gSPTexture((*gfx)++, 0, 0, 0);
        if (g_untextured_hidden) {
            if (g_combine_mode != 1) {
                gDPPipeSync((*gfx)++);
                gCmd((*gfx)++, 0xFC5FDFFF, 0xFFFFFE38);
                gCmd((*gfx)++, 0xE200001C, 0xC8107858);
                g_combine_mode = 1;
            }
        } else if (g_combine_mode != 2) {
            gDPPipeSync((*gfx)++);
            gCmd((*gfx)++, 0xFCFFFFFF, 0xFFFE7838);
            gCmd((*gfx)++, 0xE200001C, 0xC8112230);
            g_combine_mode = 2;
        }
    }
}

void RR_polysetMeasureTextured(N64Polyset *obj, u32 flags, Gfx **gfx, s16 *count) {
    RR_textureSetMeasure(obj, flags | TEXTURE_FROM_OBJECT, NULL, gfx, count);
    RR_polysetAddTris(obj, gfx);
}

void RR_polysetMeasure(N64Polyset *obj, u32 flags, Gfx **gfx) {
    RR_polysetAddTris(obj, gfx);
}

// Builds the model's list in the scratch buffer: counts its matrices and textures, returns its size in bytes.
s32 RR_instListSize(Node *node, s32 type, s32 *mtx_count, s16 *tex_count, u32 flags) {
    Gfx *buf = g_scratch_gfx;
    Gfx *gfx = buf;
    N64Polyset *obj;

    *mtx_count = 0;
    *tex_count = 0;
    g_combine_mode = 0;
    g_texture_loaded = NULL;
    while (node != NULL) {
        switch (node->type) {
            case NODE_TYPE_ENTITY:
                (*mtx_count)++;
                gCmd(gfx++, 0xDA380001, 0);
                (*mtx_count)++;
                gCmd(gfx++, 0xDA380001, 0);
                (*mtx_count)++;
                gCmd(gfx++, 0xDA380001, 0);
                break;
            case NODE_TYPE_GROUP:
                (*mtx_count)++;
                gCmd(gfx++, 0xDA380001, 0);
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case NODE_TYPE_SHAPE:
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case NODE_TYPE_POLYSET:
                obj = (N64Polyset *)node->data;
                if (type == INST_TYPE_RIDER || type == INST_TYPE_PROP) {
                    RR_textureSetMeasure(NULL, TEXTURE_FROM_ARGUMENT, node->texture, &gfx, tex_count);
                    RR_polysetMeasure(obj, flags, &gfx);
                    if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                        gSPPopMatrix(gfx++);
                    }
                } else {
                    RR_polysetMeasureTextured(obj, flags, &gfx, tex_count);
                    if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                        gSPPopMatrix(gfx++);
                    }
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
    gSPEndDisplayList(gfx++);
    return (u8 *)gfx - (u8 *)buf;
}

// As RR_textureSetMeasure, putting the texture in list and in the next segment.
void RR_textureSetBuild(N64Polyset *obj, u32 flags, Texture *tex, Gfx **gfx, Texture **list) {
    Texture *t = NULL;
    s8 masks;
    s8 maskt;
    u8 *texels;

    if (RR_textureFind(obj, flags, tex, &t)) {
        texels = t->texels;
        RR_textureSetCombine(t, gfx, flags);
        if (texels != g_texture_loaded) {
            gDPPipeSync((*gfx)++);
            if (!(t->flags & TEXTURE_FLAG_ANIMATED)) {
                g_texture_loaded = texels;
            }
            gSPTexture((*gfx)++, 0x8000, 0x8000, 2);
            RR_textureMasks(t, &masks, &maskt);
            RR_textureLoadSegment(t, s_inst_texture_count, gfx, masks, maskt);
            list[s_inst_texture_count] = t;
            s_inst_texture_count++;
        }
    } else {
        gSPTexture((*gfx)++, 0, 0, 0);
        if (g_untextured_hidden) {
            if (g_combine_mode != 1) {
                gDPPipeSync((*gfx)++);
                gCmd((*gfx)++, 0xFC5FDFFF, 0xFFFFFE38);
                gCmd((*gfx)++, 0xE200001C, 0xC8107858);
                g_combine_mode = 1;
            }
        } else if (g_combine_mode != 2) {
            gDPPipeSync((*gfx)++);
            gCmd((*gfx)++, 0xFCFFFFFF, 0xFFFE7838);
            gCmd((*gfx)++, 0xE200001C, 0xC8112230);
            g_combine_mode = 2;
        }
    }
}

void RR_polysetBuildTextured(N64Polyset *obj, u32 flags, Gfx **gfx, Texture **list) {
    RR_textureSetBuild(obj, flags | TEXTURE_FROM_OBJECT, NULL, gfx, list);
    RR_polysetAddTris(obj, gfx);
}

void RR_polysetBuild(N64Polyset *obj, u32 flags, Gfx **gfx) {
    RR_polysetAddTris(obj, gfx);
}

// Builds the model's list in gfx, with its matrices in segment 5 and its textures (put in list) from segment 7 on.
void RR_instListBuild(Node *node, s32 type, Gfx *gfx, Texture **list, u32 flags) {
    s32 n = 0;
    N64Polyset *obj;

    g_combine_mode = 0;
    g_texture_loaded = NULL;
    s_inst_texture_count = 0;
    while (node != NULL) {
        switch (node->type) {
            case NODE_TYPE_ENTITY:
                gCmd(gfx++, 0xDA380007, SEG_ADDR(5) + n * sizeof(Mtx));
                n++;
                gCmd(gfx++, 0xDA380005, SEG_ADDR(5) + n * sizeof(Mtx));
                n++;
                gCmd(gfx++, 0xDA380003, SEG_ADDR(5) + n * sizeof(Mtx));
                n++;
                break;
            case NODE_TYPE_GROUP:
                gCmd(gfx++, 0xDA380000, SEG_ADDR(5) + n * sizeof(Mtx));
                n++;
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case NODE_TYPE_SHAPE:
                if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                    gSPPopMatrix(gfx++);
                }
                break;
            case NODE_TYPE_POLYSET:
                obj = (N64Polyset *)node->data;
                if (type == INST_TYPE_RIDER || type == INST_TYPE_PROP) {
                    RR_textureSetBuild(NULL, TEXTURE_FROM_ARGUMENT, node->texture, &gfx, list);
                    RR_polysetBuild(obj, flags, &gfx);
                    if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                        gSPPopMatrix(gfx++);
                    }
                } else {
                    RR_polysetBuildTextured(obj, flags, &gfx, list);
                    if (node->flags & NODE_FLAG_LAST_IN_GROUP) {
                        gSPPopMatrix(gfx++);
                    }
                }
                break;
        }
        node = RR_nodeFollow(node, node->next);
    }
    gSPEndDisplayList(gfx++);
}

// Makes the instance's display lists (or shares those of an instance of the same model in list) and matrix
// buffers, then drops the nodes that are only needed for that.
void RR_instBuildLists(Inst *p, Inst *list) {
    s32 count;
    s32 max = 0;
    Inst *match = NULL;
    Node *node;
    Node *next;
    s32 i;
    s32 j;
    u32 size;

    while (s_inst_lists_shared && list != NULL) {
        if (p != list && list->lods[0]->data == p->lods[0]->data) {
            match = list;
            p->shared = 1;
            break;
        }
        list = list->next;
    }
    if (match != NULL) {
        for (i = 0; i < 3; i++) {
            if (p->lods[i] != NULL) {
                size = RR_instListSize(p->lods[i], p->type, &count, &p->tex_count[i], 0);
                p->list[i] = RR_heapAlloc(HEAP_CELLS, size);
                if (max < count) {
                    max = count;
                }
                RR_instListBuild(p->lods[i], p->type, p->list[i], p->textures[i], 0);
                RR_heapFree(HEAP_CELLS, p->list[i]);
                p->list[i] = match->list[i];
                p->list_end[i] = match->list_end[i];
            }
        }
        if (max != 0) {
            for (j = 0; j < 4; j++) {
                p->mtx_bufs[j].mtx[0] = RR_heapAlloc(HEAP_CELLS, max * sizeof(Mtx));
                p->mtx_bufs[j].mtx[1] = RR_heapAlloc(HEAP_CELLS, max * sizeof(Mtx));
            }
        }
    } else {
        for (i = 0; i < 3; i++) {
            if (p->lods[i] != NULL) {
                size = RR_instListSize(p->lods[i], p->type, &count, &p->tex_count[i], 0);
                if (s_inst_list_size_max < size) {
                    s_inst_list_size_max = size;
                }
                p->list[i] = RR_heapAlloc(HEAP_CELLS, size);
                p->list_end[i] = (Gfx *)((u8 *)p->list[i] + size) - 1;
                if (max < count) {
                    max = count;
                }
                RR_instListBuild(p->lods[i], p->type, p->list[i], p->textures[i], 0);
            }
        }
        if (max != 0) {
            for (j = 0; j < 4; j++) {
                p->mtx_bufs[j].mtx[0] = RR_heapAlloc(HEAP_CELLS, max * sizeof(Mtx));
                p->mtx_bufs[j].mtx[1] = RR_heapAlloc(HEAP_CELLS, max * sizeof(Mtx));
            }
        }
    }
    g_combine_mode = 0;
    g_texture_loaded = NULL;
    for (i = 0; i < 3; i++) {
        node = *(p->lods + i);
        while (node != NULL) {
            next = RR_nodeFollow(node, node->next);
            if (node->type != NODE_TYPE_GROUP && node->type != NODE_TYPE_ENTITY) {
                RR_nodeRemove(node);
            }
            node = next;
        }
    }
}

// Draws the shown instances of the list in the current view. own_mtx: with the matrices in g_ortho_proj_mtx
// and g_ortho_look_mtx instead of the view's.
void RR_instDrawList(Inst *inst, u16 own_mtx) {
    f32 mf[4][4];
    s32 buf = g_view_mtx_buffer;
    s32 view = g_view_current;
    Mtx *mtx;
    Node *node;
    N64Entity *obj;
    s32 basis = VIEW_BASIS_NEAR;
    s32 lod;
    s32 i;

    while (inst != NULL) {
        g_combine_mode = 0;
        g_texture_loaded = NULL;
        g_view_basis_loaded = -1;
        if (inst->model->flags & NODE_FLAG_HIDDEN) {
            inst = inst->next;
            continue;
        }
        lod = inst->lod;
        if (inst->list[lod] != NULL) {
            mtx = inst->mtx_bufs[view].mtx[buf];
            for (node = inst->lods[lod]; node != NULL; node = RR_nodeFollow(node, node->next)) {
                if (node->type == NODE_TYPE_ENTITY) {
                    obj = (N64Entity *)node->data;
                    basis = obj->basis;
                    if (own_mtx) {
                        _bcopy(&g_ortho_proj_mtx, mtx, sizeof(Mtx));
                        mtx++;
                        _bcopy(&g_ortho_look_mtx, mtx, sizeof(Mtx));
                        mtx++;
                    } else {
                        _bcopy(&g_view_proj_mtxs[view][basis][buf], mtx, sizeof(Mtx));
                        mtx++;
                        _bcopy(&g_view_look_mtxs[view][basis][buf], mtx, sizeof(Mtx));
                        mtx++;
                    }
                    RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                    if (obj->basis == VIEW_BASIS_TRACK) {
                        mf[2][0] *= 0.5f;
                        mf[2][1] *= 0.5f;
                        mf[2][2] *= 0.5f;
                        mf[2][3] *= 0.5f;
                    }
                    RR_mtxF2L(mf, mtx);
                    mtx++;
                } else if (node->type == NODE_TYPE_GROUP) {
                    RR_quatToMatrix(&node->xform->rot, &node->xform->pos, mf);
                    RR_mtxF2L(mf, mtx);
                    mtx++;
                }
            }
            for (i = 0; i < inst->tex_count[lod]; i++) {
                inst->texels[lod][i] = inst->textures[lod][i]->texels;
                gSPSegment(g_gfx_head++, i + 7, inst->texels[lod][i]);
            }
            gSPSegment(g_gfx_head++, 5, inst->mtx_bufs[view].mtx[buf]);
            gSPSegment(g_gfx_head++, 6, &g_persp_norms[view][basis][buf]);
            if (inst->type == INST_TYPE_BIKE) {
                RR_envColorSet(inst->owner.bike->obj[BIKE_POINT_FRONT_WHEEL].color);
                gSPDisplayList(g_gfx_head++, inst->list[lod]);
            } else if (inst->type == INST_TYPE_RIDER) {
                if (inst->owner.rider->on_bike) {
                    RR_envColorSet(inst->owner.rider->bike->obj[BIKE_POINT_FRONT_WHEEL].color);
                } else {
                    RR_envColorSet(inst->owner.rider->obj[0].color);
                }
                gSPDisplayList(g_gfx_head++, inst->list[lod]);
                if (inst->owner.rider->weapon_node != NULL && (inst->owner.rider->weapon_posed & inst->owner.rider->show_weapon)) {
                    RR_modelDraw(inst->owner.rider->weapon_node, 0);
                }
            } else {
                gSPDisplayList(g_gfx_head++, inst->list[lod]);
            }
        }
        inst = inst->next;
    }
}
