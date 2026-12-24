#ifndef RACER_H
#define RACER_H

// A racer's driving state, the tables a computer rider drives by (Racer.status, profile - cpu) and the
// racers' steps (racer.c).
#include "common.h"
#include "physics/bike.h"

typedef struct RacerStatus {
    s32 node;               // path node
    f32 offset;             // how far to the right of the middle of the road
    f32 side_speed;         // UNUSED: change of PathPos.offset per second (never read)
    s32 bumped;             // a bit per racer: ran into him since it was last put on the road
    s32 attacked;           // took a swing at him
    s32 hit;                // hit him
    s32 knocked_out;        // knocked him out
    s32 ever_bumped;        // the first three over the whole race
    s32 ever_attacked;
    s32 ever_hit;
    u8 knockouts[MAX_RACERS]; // per racer: times knocked out
    u16 gang_attacked;      // the same with a bit per gang
    u16 gang_hit;
    u16 gang_knocked_out;
    u16 gang_ever_attacked;
    u16 gang_ever_hit;
    u8 gang_knockouts[GANG_COUNT]; // per gang: times one of them was knocked out
} RacerStatus;

// g_racer_profiles[] (0x10 bytes).
typedef struct RacerProfile {
    char *name[2];
    u8 type;                // PROFILE_TYPE_...; PROFILE_TYPE_END ends the table
    u8 gang;                // GANG_...
    u8 bike_kind;           // BIKE_KIND_...
    u8 skin;                // the rider's looks, as Racer.skin
    u8 weapon;              // WEAPON_...
    s8 drive_id;            // ids of the three styles
    s8 fight_id;
    s8 pace_id;
} RacerProfile;

// g_drive_styles[] (0x34 bytes).
typedef struct DriveStyle {
    s32 id;
    f32 steer_stiffness;    // how hard it steers back to the wanted offset
    f32 max_error;          // largest offset error steered for
    f32 grip_bonus;         // tyre grip above a player's (0.05: 5%)
    f32 slide_bonus;        // the same for sliding tyres
    f32 corner_grip;        // share of the grip used in bends
    f32 brake_grip;         // and for braking
    f32 front_slip_limit;   // share of the slip a wheel can take before it eases off: front
    f32 rear_slip_limit;    // and rear wheel
    f32 edge_margin;        // stays this far from the road's edges
    f32 dodge_stiffness;    // steer_stiffness times this when something is in the way
    f32 gap_stiffness;      // and this when it is in a gap between things
    s32 ignored_traffic;    // one vehicle in this many isn't avoided
} DriveStyle;

// g_fight_styles[] (0xBC bytes).
typedef struct FightStyle {
    s32 id;
    f32 target_time;        // how long to keep the targets
    f32 decide_delay_min;   // time between decisions about a target: least
    f32 decide_delay_max;   // and most
    f32 attack_delay_min;   // time between attacks: least
    f32 attack_delay_max;   // and most
    f32 main_chance;        // chance to want to hit the main target
    f32 main_range;         // closer than this it rides up to him
    f32 main_side;          // and how far beside him
    f32 near_chance;        // the same three for the nearest racer
    f32 near_range;
    f32 near_side;
    f32 close_range;        // closer than this
    f32 close_in;           // it moves in by this much
    f32 behind_chance;      // factor for the others while the lead player is ahead of it
    f32 usual_chance;       // factor in every other case
    f32 gang_chance[8];     // by g_gang_relation
    f32 player_chance;      // factor if the target is a player
    f32 cpu_chance;         // or a computer rider
    f32 react_delay;        // after a bump or a blow: time to the next decision about that racer
    f32 bumped_grudge;      // from here to gang_knockouts_grudge: added for what the target did before (RacerStatus)
    f32 attacked_grudge;
    f32 hit_grudge;
    f32 knocked_out_grudge;
    f32 ever_bumped_grudge;
    f32 ever_attacked_grudge;
    f32 ever_hit_grudge;
    f32 knockouts_grudge;   // for each time
    f32 gang_attacked_grudge;
    f32 gang_hit_grudge;
    f32 gang_knocked_out_grudge;
    f32 gang_ever_attacked_grudge;
    f32 gang_ever_hit_grudge;
    f32 gang_knockouts_grudge; // for each time
    f32 special_progress;   // past this share of the race it may use the special move
    f32 special_chance;
    f32 win_taunt_chance;   // taunts after knocking somebody out
    f32 taunt_delay;        // and this long after a fight
    f32 taunt_chance;
    f32 taunt_gap;          // not with a racer it wants to hit closer than this
} FightStyle;

// g_pace_styles[] (0x30 bytes).
typedef struct PaceStyle {
    s32 id;
    f32 ahead_throttle;     // throttle factor when ahead of the lead player (top gear only)
    f32 ahead_throttle_range; // over how much distance that is reached
    f32 ahead_throttle_gap; // from this far ahead on
    f32 ahead_speed;        // the same three for its top speed, as a share of the lead player's speed
    f32 ahead_speed_range;
    f32 ahead_speed_gap;
    f32 rubber_band_scale;  // scales the gap at which the rubber band (draft.c) reaches full strength
    f32 throttle;           // 0 - 1: how much of the last quarter of the throttle it uses
    f32 pack_length_min;    // the pack is spread over the lead player's gap to the first, at least this (< 0: no pack)
    f32 pack_length_max;    // and at most this
    f32 *pack_places;       // per computer rider: place in the pack, 0 - 1 from its front (0: none)
} PaceStyle;

// An attack to make (g_cpu_attacks[]).
typedef struct AttackPick {
    s32 move;               // ATTACK_MOVE_...
    u16 is_held;            // 1: hold the buttons down
    u16 buttons;            // RACE_BUTTON_...
} AttackPick;

// s_cpu_states[] (0xBC bytes), one per racer.
typedef struct CpuState {
    f32 steer_stiffness;    // DriveStyle.steer_stiffness, more when dodging
    f32 start_offset;       // offset from the path on the grid
    f32 cruise_offset;      // offset to ride at when nothing else matters
    f32 top_speed;          // of the speed class
    f32 easy_radius;        // bends wider than this can be taken at top speed
    Racer *lead_player;     // the first player still in the race
    f32 unused_time;        // UNUSED: 5 s after the start, a bit later for each racer (never read)
    Racer *main_target;
    Racer *near_target;
    AttackPick *next_attack; // NULL: pick one
    f32 decide_time[MAX_RACERS]; // per racer: when to decide about it again
    u8 wants_hit[MAX_RACERS]; // per racer
    u8 pad6E[2];
    f32 target_time;        // when to look for targets again
    f32 unused_time_2;      // UNUSED: set with target_time (never read)
    f32 unused_time_3;      // UNUSED: the same (never read)
    u8 pad7C[8];
    f32 win_taunt_time;     // when to taunt (< 0: not)
    f32 taunt_time;
    f32 cruise_time;        // when to pick the next cruise_offset
    f32 attack_time;        // not before this
    f32 wanted_offset;      // from the path
    f32 wanted_lean;        // radians
    f32 slip_time;          // how long both wheels have been short of grip; takes that much lean off
    u16 held_buttons;       // last time
    u16 flip_buttons;       // to flip once
    f32 left_edge;          // offsets from the path: the road's left edge, then two bands further out
    f32 left_shoulder;
    f32 left_verge;  // UNUSED: worked out, but never read
    f32 right_edge;         // the same on the right
    f32 right_shoulder;
    f32 right_verge;  // UNUSED: worked out, but never read
} CpuState;

typedef char DriveStyle_size_check[(sizeof(DriveStyle) == 0x34) ? 1 : -1];
typedef char FightStyle_size_check[(sizeof(FightStyle) == 0xBC) ? 1 : -1];
typedef char PaceStyle_size_check[(sizeof(PaceStyle) == 0x30) ? 1 : -1];
typedef char CpuState_size_check[(sizeof(CpuState) == 0xBC) ? 1 : -1];

// The tables, each in a file of its own.
extern RacerProfile g_racer_profiles[];     // PROFILE_TYPE_END ends it
extern DriveStyle g_drive_styles[];
extern FightStyle g_fight_styles[];
extern PaceStyle g_pace_styles[];

void RR_racerRunControls(Racer *racer);     // Racer.update of a computer rider after the finish
void RR_cpuDrive(Racer *racer);
void RR_racerPredictPoint(Racer *racer, Vec3f *in, f32 t, Vec3f *out);
f32 RR_racerForwardSpeed(Racer *racer);
f32 RR_racerGap(Racer *a, Racer *b);    // how far a is ahead of b along the track
f32 RR_racerSideGap(Racer *a, Racer *b); // how far b is to the right of a
f32 RR_vec2Along(Vec2f *a, Vec2f *b);   // how much of b goes along a
void RR_racerSmoothSpeedReset(Racer *racer);
void RR_racerSmoothSpeedUpdate(Racer *racer);
void RR_racerSmoothAccelReset(Racer *racer);

#endif
