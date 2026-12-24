// The race's frame (0x8006A600 - 0x8006B734): the state hooks that draw the race and move
// everything in it.
#include "common.h"
#include "bike.h"
#include "body.h"
#include "decal.h"
#include "event.h"
#include "font.h"
#include "gfx.h"
#include "model.h"
#include "obj.h"
#include "particle.h"
#include "race.h"
#include "racer.h"
#include "road.h"
#include "sprite.h"
#include "state.h"
#include "text.h"
#include "world.h"

extern s32 D_8009CCB4;          // frames until a new screen size is set
extern u16 D_800A2192;          // paused
extern s32 D_800A4F24;          // view layout (0: one view, 1: two, 2: four)
extern Vec3f D_800A4FDC;        // origin the scene is drawn from
extern u16 D_800A6478;          // a racer may be put back on the road (one a frame)
extern u16 D_800A6550[];
extern u16 D_800A6558[];
extern s32 D_800A6560[3];       // sprites of the countdown, by D_800A6600
extern u16 D_800A659A;          // two steps a frame
extern u16 D_800A65BC;
extern u16 D_800A65BE;
extern u16 D_800A65C4;
extern u16 D_800A65C8[];        // per racer: unk26 of the last step
extern u32 D_800A65E4;          // frame a vehicle was last taken away
extern u32 D_800A65E8;          // and a prop
extern Decal *D_800A76B4;       // the decal being drawn
extern s32 D_800B1A1C;          // triangles drawn
extern Vec3f D_800D69F8;        // looked at
extern Racer D_800D8570[];
extern s32 g_view_count;
extern s32 g_screen_width;
extern s32 g_screen_height;
extern SpriteBank *g_ui_sprites;

void RR_viewSetLayout(s32 layout);
void RR_viewBuildMatrices(void);
void func_80015CFC(s32 i, s32 border, u16 clear);
void RR_cameraUpdateDirs(s32 view);
void RR_cameraUpdate(s32 view);
void RR_instancesToScene(void);
s32 RR_posToScene(Vec3f *pos, Vec3f *out);
void RR_cullSetup(s32 i);
void RR_cullInsts(void);
void RR_ridersAnimate(void);
void RR_wheelsAnimate(void);
void RR_weaponsAnimate(void);
void RR_propsAnimate(void);
void RR_bikeExtrasDraw(void);
void RR_vec4Copy(Vec4f *src, Vec4f *dst);
void RR_instDrawList(Inst *inst, u16 own_mtx);
void RR_instListDraw(Inst *inst);
void RR_instListFreeHead(Inst **list);
void RR_spriteDraw(SpriteBank *bank, u16 id, f32 x, f32 y, f32 z, s16 arg5, s16 arg6, f32 arg7,
                   f32 arg8, f32 arg9, f32 arg10, f32 arg11, f32 arg12, f32 arg13, f32 arg14,
                   f32 arg15, u16 arg16, u16 arg17);
void RR_spriteRenderQueue(void);
void RR_raceHudRender(s32 parts);
void RR_collideAll(void);
void func_8007A038(Racer *r);
void func_8003FD60(Racer *p);
void func_80045960(Bike *k);
void RR_riderGravityDrag(Rider *r);
void RR_racerPlayerControls(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void func_800404BC(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void func_8003F4D4(Bike *k);
void func_8003FE48(Racer *p);
void func_80036B78(Rider *r);
void func_800463D8(Prop *p);
void func_800464B8(Traffic *p);

// Clock hook of the states whose events run on the clock: does what is due.
void RR_raceEventsRun(void) {
    Event *e = D_800A658C;

    D_800A658C = func_800792C4(D_800A1818, e);
}

// Not hidden, until the next culling.
#define SHOW_RACER(r)                                                                              \
    {                                                                                              \
        Inst *inst_ = (r).bike->inst;                                                              \
        inst_->model->flags &= ~1;                                                                 \
        inst_ = (r).rider->inst;                                                                   \
        inst_->model->flags &= ~1;                                                                 \
    }

#define DRAW_DECALS()                                                                              \
    D_800A76B4 = D_800A76B0;                                                                       \
    while (D_800A76B4 != NULL) {                                                                   \
        RR_vec4Copy(&D_800A76B4->rot, &D_800A76B4->model->xform->rot);                             \
        RR_vec3Sub(&D_800A76B4->pos, &D_800D69F8, &D_800A76B4->model->xform->pos);                 \
        RR_vec3Sub(&D_800A76B4->model->xform->pos, &D_800A4FDC, &D_800A76B4->model->xform->pos);   \
        RR_vec3Scale(&D_800A76B4->model->xform->pos, &D_800A76B4->model->xform->pos, 100.0f);      \
        if (RR_vec3Length(&D_800A76B4->model->xform->pos) < 6500.0f) {                             \
            RR_modelDraw(D_800A76B4->model, 0x1000000);                                            \
        }                                                                                          \
        if (--D_800A76B4->unk24 == 0) {                                                            \
            next = D_800A76B4->next;                                                               \
            if (D_800A76B4->prev != NULL) {                                                        \
                func_80079BE4(&D_800A76B4);                                                        \
            } else {                                                                               \
                func_80079BE4(&D_800A76B0);                                                        \
            }                                                                                      \
            D_800A76B4 = next;                                                                     \
        } else {                                                                                   \
            D_800A76B4 = D_800A76B4->next;                                                         \
        }                                                                                          \
    }

#define DRAW_INSTS()                                                                               \
    if (D_8009CCB4 == 0) {                                                                         \
        if (D_800A65C4) {                                                                          \
            RR_instDrawList(D_800A1450, 0);                                                        \
            RR_instDrawList(D_800A1454, 0);                                                        \
            RR_instDrawList(D_800A1458, 0);                                                        \
            RR_instDrawList(D_800A145C, 0);                                                        \
        } else {                                                                                   \
            RR_instListDraw(D_800A1450);                                                           \
            RR_instListDraw(D_800A1454);                                                           \
            RR_instListDraw(D_800A1458);                                                           \
            RR_instListDraw(D_800A145C);                                                           \
        }                                                                                          \
        RR_instListDraw(D_800A1460);                                                               \
    }

// Draws the race: the scene once per view (with one view it is set up in the update hook),
// then the HUD, the countdown and the queued sprites and texts.
void RR_raceRender(void) {
    Racer *racers = D_800D8570;
    Vec3f pos;
    Decal *next;
    PoolF *p;
    u32 view;
    u32 i;

    RR_viewSetLayout(D_800A4F24);
    if (D_800A4F24 != 0) {
        for (view = 0; view < g_view_count; view++) {
            RR_cameraUpdateDirs(view);
            func_80015CFC(view, 0, 0);
            RR_cameraUpdate(view);
            RR_instancesToScene();
            RR_viewBuildMatrices();
            RR_cullSetup(0);
            RR_cullInsts();
            RR_ridersAnimate();
            RR_wheelsAnimate();
            RR_weaponsAnimate();
            RR_propsAnimate();
            if (D_800A6550[view]) {
                D_800A6550[view] = 0;
                D_800A6558[view] = 0;
            } else {
                func_8007B8D4(view);
                D_800A6558[view] = 1;
            }
            if (D_8009CCB4 == 0) {
                func_8007C524(view);
            }
            if (D_800A65BE) {
                RR_bikeExtrasDraw();
            }
            if (D_800A65BC) {
                DRAW_DECALS();
            }
            DRAW_INSTS();
            for (i = 0; i < D_800A656C; i++) {
                SHOW_RACER(racers[i]);
            }
            for (i = 0; i < D_800A656C; i++) {
                if (racers[i].info->unk54 && i != view) {
                    if (RR_posToScene(&racers[i].rider->body.pos, &pos)) {
                        RR_spriteDraw(g_ui_sprites, 0xC5, pos.x, pos.y, pos.z + 10.0f, 0, 0, 2.0f, 2.0f, 0.75f,
                                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x1018,
                                      (u16)(view - 1) + (1 << D_800A4F24));
                    }
                    break;
                }
            }
            for (p = D_800A7570; p != NULL; p = p->next) {
                func_80077C34(p, view);
            }
        }
    } else {
        if (!D_800A65C2) {
            RR_cameraUpdateDirs(0);
            func_80015CFC(0, 2, 0);
            RR_cameraUpdate(0);
            RR_instancesToScene();
            RR_cullSetup(0);
            RR_cullInsts();
        }
        if (D_800A6550[0]) {
            D_800A6550[0] = 0;
            D_800A6558[0] = 0;
        } else {
            func_8007B8D4(0);
            D_800A6558[0] = 1;
        }
        RR_viewBuildMatrices();
        if (D_8009CCB4 == 0) {
            func_8007C524(0);
        }
        if (D_800A65BE) {
            RR_bikeExtrasDraw();
        }
        if (D_800A65BC) {
            DRAW_DECALS();
        }
        DRAW_INSTS();
        for (p = D_800A7570; p != NULL; p = p->next) {
            func_80077C34(p, 0);
        }
        for (i = 0; i < D_800A656C; i++) {
            if (racers[i].info->unk54 && i != 0) {
                if (RR_posToScene(&racers[i].rider->body.pos, &pos)) {
                    RR_spriteDraw(g_ui_sprites, 0xC5, pos.x, pos.y, pos.z + 10.0f, 0, 0, 2.0f, 2.0f, 0.75f,
                                  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0x1018, 0);
                }
                break;
            }
        }
    }
    D_800A65C2 = 0;
    if (g_state == 18 || g_state == 19 || g_state == 23 || g_state == 24 || g_state == 28 || g_state == 29) {
        RR_raceHudRender(0x7F);
    }
    if (!D_800A2192 && (u32)D_800A6600 < 3) {
        RR_spriteDraw(g_ui_sprites, D_800A6560[D_800A6600], g_screen_width >> 1, g_screen_height >> 1, 0.0f, 0, 0,
                      1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0, 0);
    }
    RR_spriteRenderQueue();
    RR_boxQueueFlush();
    gDPSetScissor(g_gfx_head++, 0, 0, g_screen_width, g_screen_height);
    RR_fontLoadSmall();
    RR_textQueueDraw();
    func_8007AE98();
    func_8007B254();
}

// Moves the race on by one frame: collisions, the racers' controls, riders and bikes, the
// props and vehicles (those that are done for and out of sight are taken away), the particles.
void RR_raceUpdate(void) {
    s32 step;
    s32 steps = 1;
    u32 i;
    u16 pressed;
    u16 held;
    f32 throttle;
    f32 brake;
    Vec3f steer;
    Inst *inst;
    Inst *next;
    Inst *other;
    PoolF *p;
    PoolF *p_next;
    Racer *racers = D_800D8570;

    if (D_800A659A) {
        g_frame_dt *= 0.5f;
        steps = 2;
    }
    for (step = 0; step < steps; step++) {
        if (D_800A2192) {
            continue;
        }
        RR_collideAll();
        for (i = 0; i < D_800A656C; i++) {
            if (racers[i].info->unk50) {
                racers[i].info->unk5C += g_frame_dt;
            }
            if (racers[i].unk24) {
                func_8007A038(&racers[i]);
                if (D_800A6578 >= 2 && !racers[i].unk26) {
                    func_8003FD60(&racers[i]);
                }
                func_80045960(racers[i].bike);
                RR_riderGravityDrag(racers[i].rider);
            }
        }
        for (i = 0; i < D_800A656C; i++) {
            if (racers[i].unk24) {
                if (!racers[i].unk26 && D_800A65C8[i]) {
                    racers[i].unk108 = RR_cpuFollowPath;
                }
                racers[i].unk108(&racers[i]);
                if (!racers[i].unk26) {
                    pressed = 0;
                    held = 0;
                    RR_racerPlayerControls(&racers[i], &pressed, &held, &throttle, &brake, &steer);
                    if (racers[i].unk10C != NULL) {
                        racers[i].unk10C(&racers[i], &pressed, &held, &throttle, &brake, &steer);
                    }
                    if (racers[i].rider->unk5C4 != 0.0f) {
                        func_800404BC(&racers[i], &pressed, &held, &throttle, &brake, &steer);
                    }
                    racers[i].unk110(&racers[i], pressed, held, throttle, brake, &steer);
                }
                D_800A65C8[i] = racers[i].unk26;
            }
        }
        D_800A6478 = 1;
        for (i = 0; i < D_800A656C; i++) {
            if (racers[i].unk24) {
                func_8003F4D4(racers[i].bike);
                func_8003FE48(&racers[i]);
                func_80036B78(racers[i].rider);
            }
        }
        for (inst = D_800A1458; inst != NULL; inst = next) {
            next = inst->next;
            func_800756B8(inst->owner.prop);
            if (!inst->owner.prop->unk8 && (inst->model->flags & 1)) {
                if (!inst->shared) {
                    for (other = D_800A1458; other != NULL; other = other->next) {
                        if (other != inst && other->owner.prop->unk8 && other->unk50[0] == inst->unk50[0]) {
                            other->shared = 0;
                            inst->shared = 1;
                            break;
                        }
                    }
                }
                D_800A65E8 = g_frame_count;
                func_800463D8(inst->owner.prop);
                if (inst == D_800A1458) {
                    RR_instListFreeHead(&inst);
                    D_800A1458 = inst;
                } else {
                    RR_instListFreeHead(&inst);
                }
            }
        }
        for (inst = D_800A145C; inst != NULL; inst = next) {
            next = inst->next;
            func_80076290(inst->owner.traffic);
            if (!inst->owner.traffic->unk334 && (inst->model->flags & 1)) {
                if (!inst->shared) {
                    s32 last = 1;

                    for (other = D_800A145C; other != NULL; other = other->next) {
                        if (other != inst && other->owner.traffic->unk334 && other->unk50[0] == inst->unk50[0]) {
                            last = 0;
                            other->shared = 0;
                            inst->shared = 1;
                            break;
                        }
                    }
                    if (last) {
                        D_800DACD8[inst->unk40].time = g_frame_count;
                    }
                }
                D_800A65E4 = g_frame_count;
                if (inst->owner.traffic->unk28 >= 0) {
                    D_800D76E0[inst->owner.traffic->unk28] = NULL;
                    inst->owner.traffic->unk28 = -1;
                }
                func_8006E3D4();
                func_800464B8(inst->owner.traffic);
                if (inst == D_800A145C) {
                    RR_instListFreeHead(&inst);
                    D_800A145C = inst;
                } else {
                    RR_instListFreeHead(&inst);
                }
            }
        }
        for (p = D_800A7570; p != NULL; p = p_next) {
            p_next = p->next;
            func_80077A3C(p);
        }
    }
    if (D_800A659A) {
        g_frame_dt += g_frame_dt;
    }
    D_800B1A1C = 0;
    for (i = 0; i < D_800A656C; i++) {
        if (racers[i].unk24) {
            SHOW_RACER(racers[i]);
        }
    }
    if (D_800A4F24 == 0) {
        if (!D_800A65C2) {
            RR_viewSetLayout(0);
        }
        RR_cameraUpdateDirs(0);
        func_80015CFC(0, 2, 0);
        RR_cameraUpdate(0);
        RR_instancesToScene();
        RR_cullSetup(0);
        RR_cullInsts();
        D_800A65C2 = 1;
    }
    RR_ridersAnimate();
    RR_weaponsAnimate();
    RR_wheelsAnimate();
    RR_propsAnimate();
}

void RR_stateNop(void) {
}
