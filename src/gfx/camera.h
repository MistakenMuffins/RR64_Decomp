#ifndef CAMERA_H
#define CAMERA_H

// The race cameras, one per view, and the instances placed relative to them (camera.c).
#include "common.h"
#include "gfx/model.h"

extern s32 g_camera_mode[MAX_PLAYERS];    // per view: CAMERA_MODE_ number
extern s32 g_attract_camera;    // index in g_attract_camera_modes
extern s32 g_attract_camera_modes[2];
extern Vec3f g_pack_center;     // middle of the racers
extern f32 g_pack_center_weight;    // weight of g_pack_center so far
extern Vec3f g_scene_origin;    // origin the scene is drawn from
extern f32 g_draw_distance;
extern f32 g_draw_distance_min;
extern void (*g_state_camera_setups[GAME_STATE_COUNT])(void);   // sets up the cameras when a state starts

// The chase camera, mostly per view: where it is and where it looks.
extern Vec3f g_camera_at;               // looked at
extern Vec3f g_camera_eye_dirs[MAX_PLAYERS];      // direction to the eye
extern Vec3f g_camera_look_dirs[MAX_PLAYERS];     // direction looked in
extern Vec4f g_camera_eye_rots[MAX_PLAYERS];
extern Vec4f g_camera_look_rots[MAX_PLAYERS];
extern Vec3f g_camera_turn;
extern f32 g_camera_follow_rates[MAX_PLAYERS];    // how fast it follows (0 - 1)
extern f32 g_camera_yaw_per_lean;
extern f32 g_camera_pitch_per_slope;

// How far behind the bike it is and how far ahead it looks: normally, and now.
extern f32 g_camera_back_normal[MAX_PLAYERS];
extern f32 g_camera_back[MAX_PLAYERS];
extern f32 g_camera_ahead_normal[MAX_PLAYERS];
extern f32 g_camera_ahead[MAX_PLAYERS];
extern f32 g_camera_raise[MAX_PLAYERS];           // raised to clear the ground
extern f32 g_camera_back_scales[MAX_PLAYERS];     // pulled in to clear the ground (1: not)

// Set with the C buttons.
extern f32 g_camera_pitches[MAX_PLAYERS];
extern u16 g_camera_adjusted[MAX_PLAYERS];

void RR_cameraUpdateDirs(s32 view);     // first, once a frame: the directions
void RR_cameraUpdate(s32 view);         // then the place
void RR_cameraButtons(void);            // in the pause menu
void RR_cameraResetZoom(s32 racer);
void RR_cameraResetModes(void);

// From the track to the scene. They leave out what is too far away. basis: VIEW_BASIS_ number.
s32 RR_posToScene(Vec3f *pos, Vec3f *out);
void RR_nodeToScene(Node *node, Vec3f *pos, Vec4f *rot, s32 basis);
void RR_nodeToSceneFacing(Node *node, Vec3f *pos, Vec4f *rot, s32 basis);  // turned towards the eye
void RR_instancesToScene(void);

#endif
