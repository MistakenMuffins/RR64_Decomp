#ifndef RACE_FRAME_H
#define RACE_FRAME_H

// The race's frame (race_frame.c): who takes part and what is drawn.
#include "common.h"
#include "race/event.h"

extern u32 g_racer_count;
extern u32 g_player_count;
extern u32 g_cop_count;
extern u32 g_noncop_count;
extern s32 g_view_racer[];      // racer shown in each view
extern Event *g_time_events;    // the first one due
extern u16 g_race_half_steps;   // two steps a frame
extern u16 g_menu_up;           // a menu is up (the pause)
extern u16 g_scene_ready;       // the scene is already set up for the view
extern u16 g_skid_marks_on;
extern u16 g_use_inst_lists;    // instances are drawn with their ready-made lists (RR_instDrawList)

#endif
