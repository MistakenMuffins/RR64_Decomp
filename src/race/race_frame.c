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

extern s32 g_screen_change_delay;          // frames until a new screen size is set
extern u16 g_paused;
extern s32 g_split_screen;          // view layout
extern Vec3f g_scene_origin;        // origin the scene is drawn from
extern u16 g_can_put_back;          // a racer may be put back on the road (one a frame)
extern u16 g_cells_load_skip[];
extern u16 g_cells_load_ran[];
extern s32 s_countdown_sprites[3];       // sprites of the countdown, by g_countdown
extern u16 g_race_half_steps;          // two steps a frame
extern u16 g_skid_marks_on;
extern u16 s_shadows_on;
extern u16 g_use_inst_lists;
extern u16 s_racer_was_cpu[];        // per racer: is_cpu of the last step
extern u32 s_traffic_freed_frame;          // frame a vehicle was last taken away
extern u32 s_prop_freed_frame;          // and a prop
extern Decal *s_decal_drawn;
extern s32 g_tris_drawn;
extern Vec3f g_camera_at;
extern Racer g_racers[];
extern s32 g_view_count;
extern s32 g_screen_width;
extern s32 g_screen_height;
extern SpriteBank *g_ui_sprites;

void RR_viewSetLayout(s32 layout);
void RR_viewBuildMatrices(void);
void RR_viewSelect(s32 i, s32 border, u16 clear);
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
void RR_shadowsDraw(void);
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
void RR_racerRubberBand(Racer *r);
void RR_racerCatchUp(Racer *p);
void RR_bikeForces(Bike *k);
void RR_riderGravityDrag(Rider *r);
void RR_racerPlayerControls(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void RR_racerControlsRelease(Racer *p, u16 *pressed, u16 *held, f32 *throttle, f32 *brake, Vec3f *steer);
void RR_bikeUpdate(Bike *k);
void RR_racerCheckRespawn(Racer *p);
void RR_riderUpdate(Rider *r);
void RR_propFree(Prop *p);
void RR_trafficFree(Traffic *p);

// Clock hook of the states whose events run on the clock: does what is due.
void RR_raceEventsRun(void) {
    Event *e = g_time_events;

    g_time_events = RR_eventsRun(g_state_time, e);
}

// Not hidden, until the next culling.
#define SHOW_RACER(r)                                                                              \
    {                                                                                              \
        Inst *inst_ = (r).bike->inst;                                                              \
        inst_->model->flags &= ~NODE_FLAG_HIDDEN;                                                  \
        inst_ = (r).rider->inst;                                                                   \
        inst_->model->flags &= ~NODE_FLAG_HIDDEN;                                                  \
    }

#define DRAW_DECALS()                                                                                      \
    s_decal_drawn = g_decals;                                                                              \
    while (s_decal_drawn != NULL) {                                                                        \
        RR_vec4Copy(&s_decal_drawn->rot, &s_decal_drawn->model->xform->rot);                               \
        RR_vec3Sub(&s_decal_drawn->pos, &g_camera_at, &s_decal_drawn->model->xform->pos);                  \
        RR_vec3Sub(&s_decal_drawn->model->xform->pos, &g_scene_origin, &s_decal_drawn->model->xform->pos); \
        RR_vec3Scale(&s_decal_drawn->model->xform->pos, &s_decal_drawn->model->xform->pos, 100.0f);        \
        if (RR_vec3Length(&s_decal_drawn->model->xform->pos) < 6500.0f) {                                  \
            RR_modelDraw(s_decal_drawn->model, TEXTURE_AS_SHADOW);                                         \
        }                                                                                                  \
        if (--s_decal_drawn->frames_left == 0) {                                                           \
            next = s_decal_drawn->next;                                                                    \
            if (s_decal_drawn->prev != NULL) {                                                             \
                RR_decalRemove(&s_decal_drawn);                                                            \
            } else {                                                                                       \
                RR_decalRemove(&g_decals);                                                                 \
            }                                                                                              \
            s_decal_drawn = next;                                                                          \
        } else {                                                                                           \
            s_decal_drawn = s_decal_drawn->next;                                                           \
        }                                                                                                  \
    }

#define DRAW_INSTS()                                                                               \
    if (g_screen_change_delay == 0) {                                                              \
        if (g_use_inst_lists) {                                                                    \
            RR_instDrawList(g_bike_insts, 0);                                                      \
            RR_instDrawList(g_rider_insts, 0);                                                     \
            RR_instDrawList(g_prop_insts, 0);                                                      \
            RR_instDrawList(g_traffic_insts, 0);                                                   \
        } else {                                                                                   \
            RR_instListDraw(g_bike_insts);                                                         \
            RR_instListDraw(g_rider_insts);                                                        \
            RR_instListDraw(g_prop_insts);                                                         \
            RR_instListDraw(g_traffic_insts);                                                      \
        }                                                                                          \
        RR_instListDraw(g_object_insts);                                                           \
    }

// Draws the race: the scene once per view (with one view it is set up in the update hook),
// then the HUD, the countdown and the queued sprites and texts.
void RR_raceRender(void) {
    Racer *racers = g_racers;
    Vec3f pos;
    Decal *next;
    Emitter *p;
    u32 view;
    u32 i;

    RR_viewSetLayout(g_split_screen);
    if (g_split_screen != SPLIT_SCREEN_1_VIEW) {
        for (view = 0; view < g_view_count; view++) {
            RR_cameraUpdateDirs(view);
            RR_viewSelect(view, 0, 0);
            RR_cameraUpdate(view);
            RR_instancesToScene();
            RR_viewBuildMatrices();
            RR_cullSetup(0);
            RR_cullInsts();
            RR_ridersAnimate();
            RR_wheelsAnimate();
            RR_weaponsAnimate();
            RR_propsAnimate();
            if (g_cells_load_skip[view]) {
                g_cells_load_skip[view] = 0;
                g_cells_load_ran[view] = 0;
            } else {
                RR_worldUpdate(view);
                g_cells_load_ran[view] = 1;
            }
            if (g_screen_change_delay == 0) {
                RR_worldDraw(view);
            }
            if (s_shadows_on) {
                RR_shadowsDraw();
            }
            if (g_skid_marks_on) {
                DRAW_DECALS();
            }
            DRAW_INSTS();
            for (i = 0; i < g_racer_count; i++) {
                SHOW_RACER(racers[i]);
            }
            for (i = 0; i < g_racer_count; i++) {
                if (racers[i].info->is_it && i != view) {
                    if (RR_posToScene(&racers[i].rider->body.pos, &pos)) {
                        RR_spriteDraw(g_ui_sprites, UI_SPRITE_ARROW_DOWN, pos.x, pos.y, pos.z + 10.0f, 0, 0, 2.0f, 2.0f,
                                      0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                                      SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH | SPRITE_FLAG_SHRINK,
                                      (u16)(view - 1) + (1 << g_split_screen));
                    }
                    break;
                }
            }
            for (p = g_emitters; p != NULL; p = p->next) {
                RR_emitterDraw(p, view);
            }
        }
    } else {
        if (!g_scene_ready) {
            RR_cameraUpdateDirs(0);
            RR_viewSelect(0, 2, 0);
            RR_cameraUpdate(0);
            RR_instancesToScene();
            RR_cullSetup(0);
            RR_cullInsts();
        }
        if (g_cells_load_skip[0]) {
            g_cells_load_skip[0] = 0;
            g_cells_load_ran[0] = 0;
        } else {
            RR_worldUpdate(0);
            g_cells_load_ran[0] = 1;
        }
        RR_viewBuildMatrices();
        if (g_screen_change_delay == 0) {
            RR_worldDraw(0);
        }
        if (s_shadows_on) {
            RR_shadowsDraw();
        }
        if (g_skid_marks_on) {
            DRAW_DECALS();
        }
        DRAW_INSTS();
        for (p = g_emitters; p != NULL; p = p->next) {
            RR_emitterDraw(p, 0);
        }
        for (i = 0; i < g_racer_count; i++) {
            if (racers[i].info->is_it && i != 0) {
                if (RR_posToScene(&racers[i].rider->body.pos, &pos)) {
                    RR_spriteDraw(g_ui_sprites, UI_SPRITE_ARROW_DOWN, pos.x, pos.y, pos.z + 10.0f, 0, 0, 2.0f, 2.0f,
                                  0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                                  SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH | SPRITE_FLAG_SHRINK, SCREEN_PART_ALL);
                }
                break;
            }
        }
    }
    g_scene_ready = 0;
    if (g_state == GAME_STATE_SINGLE_RACE || g_state == GAME_STATE_SINGLE_COUNTDOWN ||
        g_state == GAME_STATE_LEVEL_RACE || g_state == GAME_STATE_LEVEL_COUNTDOWN ||
        g_state == GAME_STATE_MULTI_RACE || g_state == GAME_STATE_MULTI_COUNTDOWN) {
        RR_raceHudRender(HUD_PART_ALL);
    }
    if (!g_paused && (u32)g_countdown < 3) {
        RR_spriteDraw(g_ui_sprites, s_countdown_sprites[g_countdown], g_screen_width >> 1, g_screen_height >> 1, 0.0f,
                      0, 0, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0, SCREEN_PART_ALL);
    }
    RR_spriteRenderQueue();
    RR_boxQueueFlush();
    gDPSetScissor(g_gfx_head++, 0, 0, g_screen_width, g_screen_height);
    RR_fontLoadSmall();
    RR_textQueueDraw();
    RR_worldTexturesExpire();
    RR_worldModelsExpire();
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
    Emitter *p;
    Emitter *p_next;
    Racer *racers = g_racers;

    if (g_race_half_steps) {
        g_frame_dt *= 0.5f;
        steps = 2;
    }
    for (step = 0; step < steps; step++) {
        if (g_paused) {
            continue;
        }
        RR_collideAll();
        for (i = 0; i < g_racer_count; i++) {
            if (racers[i].info->finished) {
                racers[i].info->pose_time += g_frame_dt;
            }
            if (racers[i].active) {
                RR_racerRubberBand(&racers[i]);
                if (g_player_count >= 2 && !racers[i].is_cpu) {
                    RR_racerCatchUp(&racers[i]);
                }
                RR_bikeForces(racers[i].bike);
                RR_riderGravityDrag(racers[i].rider);
            }
        }
        for (i = 0; i < g_racer_count; i++) {
            if (racers[i].active) {
                if (!racers[i].is_cpu && s_racer_was_cpu[i]) {
                    racers[i].update = RR_racerFollowPath;
                }
                racers[i].update(&racers[i]);
                if (!racers[i].is_cpu) {
                    pressed = 0;
                    held = 0;
                    RR_racerPlayerControls(&racers[i], &pressed, &held, &throttle, &brake, &steer);
                    if (racers[i].filter_controls != NULL) {
                        racers[i].filter_controls(&racers[i], &pressed, &held, &throttle, &brake, &steer);
                    }
                    if (racers[i].rider->daze_timer != 0.0f) {
                        RR_racerControlsRelease(&racers[i], &pressed, &held, &throttle, &brake, &steer);
                    }
                    racers[i].apply_controls(&racers[i], pressed, held, throttle, brake, &steer);
                }
                s_racer_was_cpu[i] = racers[i].is_cpu;
            }
        }
        g_can_put_back = 1;
        for (i = 0; i < g_racer_count; i++) {
            if (racers[i].active) {
                RR_bikeUpdate(racers[i].bike);
                RR_racerCheckRespawn(&racers[i]);
                RR_riderUpdate(racers[i].rider);
            }
        }
        for (inst = g_prop_insts; inst != NULL; inst = next) {
            next = inst->next;
            RR_propUpdate(inst->owner.prop);
            if (!inst->owner.prop->can_be_hit && (inst->model->flags & NODE_FLAG_HIDDEN)) {
                if (!inst->shared) {
                    for (other = g_prop_insts; other != NULL; other = other->next) {
                        if (other != inst && other->owner.prop->can_be_hit && other->list[0] == inst->list[0]) {
                            other->shared = 0;
                            inst->shared = 1;
                            break;
                        }
                    }
                }
                s_prop_freed_frame = g_frame_count;
                RR_propFree(inst->owner.prop);
                if (inst == g_prop_insts) {
                    RR_instListFreeHead(&inst);
                    g_prop_insts = inst;
                } else {
                    RR_instListFreeHead(&inst);
                }
            }
        }
        for (inst = g_traffic_insts; inst != NULL; inst = next) {
            next = inst->next;
            RR_trafficUpdate(inst->owner.traffic);
            if (!inst->owner.traffic->is_driving && (inst->model->flags & NODE_FLAG_HIDDEN)) {
                if (!inst->shared) {
                    s32 last = 1;

                    for (other = g_traffic_insts; other != NULL; other = other->next) {
                        if (other != inst && other->owner.traffic->is_driving && other->list[0] == inst->list[0]) {
                            last = 0;
                            other->shared = 0;
                            inst->shared = 1;
                            break;
                        }
                    }
                    if (last) {
                        g_models[inst->index].time = g_frame_count;
                    }
                }
                s_traffic_freed_frame = g_frame_count;
                if (inst->owner.traffic->index >= 0) {
                    g_traffic_order[inst->owner.traffic->index] = NULL;
                    inst->owner.traffic->index = -1;
                }
                RR_trafficSort();
                RR_trafficFree(inst->owner.traffic);
                if (inst == g_traffic_insts) {
                    RR_instListFreeHead(&inst);
                    g_traffic_insts = inst;
                } else {
                    RR_instListFreeHead(&inst);
                }
            }
        }
        for (p = g_emitters; p != NULL; p = p_next) {
            p_next = p->next;
            RR_emitterUpdate(p);
        }
    }
    if (g_race_half_steps) {
        g_frame_dt += g_frame_dt;
    }
    g_tris_drawn = 0;
    for (i = 0; i < g_racer_count; i++) {
        if (racers[i].active) {
            SHOW_RACER(racers[i]);
        }
    }
    if (g_split_screen == SPLIT_SCREEN_1_VIEW) {
        if (!g_scene_ready) {
            RR_viewSetLayout(SPLIT_SCREEN_1_VIEW);
        }
        RR_cameraUpdateDirs(0);
        RR_viewSelect(0, 2, 0);
        RR_cameraUpdate(0);
        RR_instancesToScene();
        RR_cullSetup(0);
        RR_cullInsts();
        g_scene_ready = 1;
    }
    RR_ridersAnimate();
    RR_weaponsAnimate();
    RR_wheelsAnimate();
    RR_propsAnimate();
}

void RR_stateNop(void) {
}
