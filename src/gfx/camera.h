#ifndef CAMERA_H
#define CAMERA_H

// The race cameras, one per view, and the instances placed relative to them (camera.c).
#include "common.h"
#include "gfx/model.h"

extern s32 g_camera_mode[];     // per view: CAMERA_MODE_ number
extern s32 g_attract_camera;    // index in g_attract_camera_modes
extern s32 g_attract_camera_modes[];
extern Vec3f g_pack_center;     // middle of the racers
extern Vec3f g_scene_origin;    // origin the scene is drawn from
extern f32 g_draw_distance;
extern f32 g_draw_distance_min;

// The chase camera, mostly per view: where it is and where it looks.
extern Vec3f g_camera_at;               // looked at
extern Vec3f g_camera_eye_dirs[];       // direction to the eye
extern Vec3f g_camera_look_dirs[];      // direction looked in
extern Vec4f g_camera_eye_rots[];
extern Vec4f g_camera_look_rots[];
extern Vec3f g_camera_turn;
extern f32 g_camera_follow_rates[];     // how fast it follows (0 - 1)
extern f32 g_camera_yaw_per_lean;
extern f32 g_camera_pitch_per_slope;

// How far behind the bike it is and how far ahead it looks: normally, and now.
extern f32 g_camera_back_normal[4];
extern f32 g_camera_back[4];
extern f32 g_camera_ahead_normal[4];
extern f32 g_camera_ahead[4];
extern f32 g_camera_raise[4];           // raised to clear the ground
extern f32 g_camera_back_scales[4];     // pulled in to clear the ground (1: not)

// Set with the C buttons.
extern f32 g_camera_pitches[];
extern u16 g_camera_adjusted[];

void RR_cameraUpdate(s32 view);
void RR_cameraUpdateDirs(s32 view);
void RR_cameraButtons(void);
void RR_cameraResetZoom(s32 i);
void RR_cameraResetModes(void);

// From the track to the scene. They leave out what is too far away.
s32 RR_posToScene(Vec3f *pos, Vec3f *out);
void RR_nodeToScene(Node *n, Vec3f *pos, Vec4f *rot, s32 scale);
void RR_nodeToSceneFacing(Node *n, Vec3f *pos, Vec4f *rot, s32 scale);  // turned towards the eye
void RR_instancesToScene(void);

#endif
