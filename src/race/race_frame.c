// The race's frame (0x8006A600 - 0x8006B734): the state hooks that draw the race and move
// everything in it.
#include "common.h"
#include "ai/cpu.h"
#include "ai/draft.h"
#include "ai/route.h"
#include "core/game.h"
#include "core/game_thread.h"
#include "core/state.h"
#include "core/vec.h"
#include "gfx/camera.h"
#include "gfx/cull.h"
#include "gfx/inst.h"
#include "gfx/inst_draw.h"
#include "gfx/model.h"
#include "gfx/sprite.h"
#include "gfx/video.h"
#include "gfx/view.h"
#include "menu/font.h"
#include "menu/menu.h"
#include "menu/text.h"
#include "physics/bike.h"
#include "physics/collide_game.h"
#include "physics/contact.h"
#include "physics/rider.h"
#include "race/event.h"
#include "race/hud.h"
#include "race/race_anim.h"
#include "race/race_frame.h"
#include "race/race_load.h"
#include "race/race_setup.h"
#include "world/decal.h"
#include "world/particle.h"
#include "world/pool.h"
#include "world/road.h"
#include "world/spawn.h"
#include "world/world.h"

u16 g_cells_load_skip[MAX_PLAYERS] = {0, 0, 0, 0};
u16 g_cells_load_ran[MAX_PLAYERS] = {0, 0, 0, 0};
// By g_countdown.
static s32 s_countdown_sprites[3] = {UI_SPRITE_COUNTDOWN_3, UI_SPRITE_COUNTDOWN_2, UI_SPRITE_COUNTDOWN_1};
u32 g_racer_count = 0;
u32 g_cop_count = 0;
u32 g_noncop_count = 11;
u32 g_player_count = 0;
s32 g_view_racer[MAX_PLAYERS] = {0, 1, 2, 3};
Event *g_time_events = NULL;
static s32 s_unused_800A6590 = 1;   // UNUSED: never read
u16 g_press_start_shown = 1;
static u16 s_unused_800A6596 = 0;   // UNUSED: never read
static u16 s_unused_800A6598 = 0;   // UNUSED: never read
u16 g_race_half_steps = 0;
static s32 s_unused_800A659C = 1;   // UNUSED: never read
static s32 s_unused_800A65A0 = 0;   // UNUSED: never read
static s32 s_unused_800A65A4 = 0;   // UNUSED: never read
u16 g_menu_up = 0;
static s32 s_unused_800A65AC[4] = {0, 0, 0, 0};   // UNUSED: never read
u16 g_skid_marks_on = 1;
static u16 s_shadows_on = 1;
static u16 s_unused_800A65C0 = 0;   // UNUSED: never read
u16 g_scene_ready = 0;
u16 g_use_inst_lists = 1;
static u16 s_racer_was_cpu[MAX_RACERS] = {0};       // per racer: is_cpu of the last step
static u32 s_traffic_freed_frame = 0;       // UNUSED: never read; frame a vehicle was last taken away
static u32 s_prop_freed_frame = 0;          // UNUSED: never read; frame a prop was last taken away

// Does the events that are due by the state's clock and frees them. Tick hook of the states after the finish, where
// RR_raceTick doesn't run.
void RR_raceEventsRun(void) {
    Event *events = g_time_events;

    g_time_events = RR_eventsRun(g_state_time, events);
}

// Not hidden, until the next culling.
#define SHOW_RACER(r)                             \
    {                                             \
        Inst *inst_ = (r).bike->inst;             \
        inst_->model->flags &= ~NODE_FLAG_HIDDEN; \
        inst_ = (r).rider->inst;                  \
        inst_->model->flags &= ~NODE_FLAG_HIDDEN; \
    }

// Draws the skid marks that are near enough and takes away those whose time is up.
#define DRAW_DECALS()                                                                                      \
    g_decal_drawn = g_decals;                                                                              \
    while (g_decal_drawn != NULL) {                                                                        \
        RR_vec4Copy(&g_decal_drawn->rot, &g_decal_drawn->model->xform->rot);                               \
        RR_vec3Sub(&g_decal_drawn->pos, &g_camera_at, &g_decal_drawn->model->xform->pos);                  \
        RR_vec3Sub(&g_decal_drawn->model->xform->pos, &g_scene_origin, &g_decal_drawn->model->xform->pos); \
        RR_vec3Scale(&g_decal_drawn->model->xform->pos, &g_decal_drawn->model->xform->pos, 100.0f);        \
        if (RR_vec3Length(&g_decal_drawn->model->xform->pos) < 6500.0f) {                                  \
            RR_modelDraw(g_decal_drawn->model, TEXTURE_AS_SHADOW);                                         \
        }                                                                                                  \
        if (--g_decal_drawn->frames_left == 0) {                                                           \
            next = g_decal_drawn->next;                                                                    \
            if (g_decal_drawn->prev != NULL) {                                                             \
                RR_decalRemove(&g_decal_drawn);                                                            \
            } else {                                                                                       \
                RR_decalRemove(&g_decals);                                                                 \
            }                                                                                              \
            g_decal_drawn = next;                                                                          \
        } else {                                                                                           \
            g_decal_drawn = g_decal_drawn->next;                                                           \
        }                                                                                                  \
    }

// Draws the racers, props and vehicles, then the signs and things to pick up.
#define DRAW_INSTS()                             \
    if (g_screen_change_delay == 0) {            \
        if (g_use_inst_lists) {                  \
            RR_instDrawList(g_bike_insts, 0);    \
            RR_instDrawList(g_rider_insts, 0);   \
            RR_instDrawList(g_prop_insts, 0);    \
            RR_instDrawList(g_traffic_insts, 0); \
        } else {                                 \
            RR_instListDraw(g_bike_insts);       \
            RR_instListDraw(g_rider_insts);      \
            RR_instListDraw(g_prop_insts);       \
            RR_instListDraw(g_traffic_insts);    \
        }                                        \
        RR_instListDraw(g_object_insts);         \
    }

// Draws the race; render hook of all race states. For each view: camera, which instances are seen, the world, shadows,
// skid marks, racers, props, vehicles, in tag mode an arrow over the one who is "it", and particles.
// With several views each is set up, culled and posed here, and track cells near its camera are loaded; the racers
// hidden by one view's culling are shown again for the next. With one view RR_raceUpdate has done the set-up
// (g_scene_ready). Then what lies over the scene: the HUD (not in the attract mode or after the finish), the
// countdown, and the queued sprites, boxes and texts. Last, old textures and models are thrown out.
void RR_raceRender(void) {
    Racer *racers = g_racers;
    Vec3f pos;
    Decal *next;
    Emitter *emitter;
    u32 view;
    u32 i;

    RR_viewSetLayout(g_split_screen);
    if (g_split_screen != SPLIT_SCREEN_1_VIEW) {
        // Several views: each is set up, culled and posed on its own.
        for (view = 0; view < g_view_count; view++) {
            RR_cameraUpdateDirs(view);
            RR_viewSelect(view, 0, 0);
            RR_cameraUpdate(view);
            RR_instancesToScene();
            RR_viewBuildMatrices();
            RR_cullSetup(0);
            RR_cullInsts();
            RR_ridersAnimate();
            // ORIGINAL BUG: RR_raceUpdate has already done this for the frame, and here it's done again for each view.
            // On a split screen the wheels of bikes in sight turn two to five times too fast, and the same skid marks
            // are laid again, which uses up the pool and makes the trails shorter. Meant: once a frame.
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
            // Tag mode: an arrow over the racer who is "it", but not in his own view.
            // ORIGINAL BUG: compares the racer with the view instead of the racer it shows (g_view_racer). Players have
            // the view of their own number, so it only matters with three players and no other racers: the fourth view
            // shows one of them, and the arrow is over him there too.
            for (i = 0; i < g_racer_count; i++) {
                if (racers[i].info->is_it && i != view) {
                    if (RR_posToScene(&racers[i].rider->body.pos, &pos)) {
                        RR_spriteDraw(g_ui_sprites, UI_SPRITE_ARROW_DOWN, pos.x, pos.y, pos.z + 10.0f, 0, 0, 2.0f, 2.0f,
                                      0.75f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                                      SPRITE_FLAG_WORLD_POS | SPRITE_FLAG_DEPTH | SPRITE_FLAG_SHRINK,
                                      // this view's SCREEN_PART_: from TOP or TOP_LEFT on
                                      (u16)(view - 1) + (1 << g_split_screen));
                    }
                    break;
                }
            }
            for (emitter = g_emitters; emitter != NULL; emitter = emitter->next) {
                RR_emitterDraw(emitter, view);
            }
        }
    } else {
        // One view.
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
        for (emitter = g_emitters; emitter != NULL; emitter = emitter->next) {
            RR_emitterDraw(emitter, 0);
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
    // What lies over the scene: HUD, countdown, queued sprites, boxes and texts.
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

// Moves the race on by one frame; update hook of all race states. In a step, unless paused: collisions; for each racer
// the help for those behind and the forces; the racers' controls; bikes and riders move, and those who need it are put
// back on the road; props, vehicles and particles. g_race_half_steps makes it two steps of half the time.
// A computer rider's update does his controls itself; a player's are read, may be changed by filter_controls or let go
// when he is dazed, and are then applied. Props and vehicles that are done for and out of sight are freed; if others
// use the same display list, one of them becomes its owner first.
// Afterwards, with one view, sets up the camera and the scene for RR_raceRender, and poses everything.
void RR_raceUpdate(void) {
    s32 step;
    s32 steps = 1;
    u32 i;
    u16 changed;
    u16 held;
    f32 throttle;
    f32 turn;
    Vec3f steer;
    Inst *inst;
    Inst *next;
    Inst *other;
    Emitter *emitter;
    Emitter *next_emitter;
    Racer *racers = g_racers;

    if (g_race_half_steps) {
        g_frame_dt *= 0.5f;
        steps = 2;
    }
    for (step = 0; step < steps; step++) {
        if (g_paused) {
            continue;
        }
        // Collisions and the forces that don't depend on the controls.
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
        // The racers' controls: a computer rider gives his in update, a player's come from the controller.
        for (i = 0; i < g_racer_count; i++) {
            if (racers[i].active) {
                if (!racers[i].is_cpu && s_racer_was_cpu[i]) {
                    racers[i].update = RR_racerFollowPath;
                }
                racers[i].update(&racers[i]);
                if (!racers[i].is_cpu) {
                    changed = 0;
                    held = 0;
                    RR_racerPlayerControls(&racers[i], &changed, &held, &throttle, &turn, &steer);
                    if (racers[i].filter_controls != NULL) {
                        racers[i].filter_controls(&racers[i], &changed, &held, &throttle, &turn, &steer);
                    }
                    if (racers[i].rider->daze_timer != 0.0f) {
                        RR_racerControlsRelease(&racers[i], &changed, &held, &throttle, &turn, &steer);
                    }
                    racers[i].apply_controls(&racers[i], changed, held, throttle, turn, &steer);
                }
                s_racer_was_cpu[i] = racers[i].is_cpu;
            }
        }
        // Bikes and riders move.
        g_can_put_back = 1;
        for (i = 0; i < g_racer_count; i++) {
            if (racers[i].active) {
                RR_bikeUpdate(racers[i].bike);
                RR_racerCheckRespawn(&racers[i]);
                RR_riderUpdate(racers[i].rider);
            }
        }
        // Props. A display list that others share is handed on to one of them before its owner is freed.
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
        // Vehicles, the same way; the last one of its model lets the model be forgotten.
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
        for (emitter = g_emitters; emitter != NULL; emitter = next_emitter) {
            next_emitter = emitter->next;
            RR_emitterUpdate(emitter);
        }
    }
    if (g_race_half_steps) {
        g_frame_dt += g_frame_dt;
    }
    // With one view the scene is set up here, for RR_raceRender.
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

// Does nothing: for the states that have nothing to do in a hook of the state table.
void RR_stateNop(void) {
}
