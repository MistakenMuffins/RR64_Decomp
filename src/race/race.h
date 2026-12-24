#ifndef RACE_H
#define RACE_H

// The race's types: the racers' standings, how a race is set up and the player's progress.
#include "common.h"
#include "ai/path.h"

// RacerInfo.pose: what the figure does after the finish. 0 to 3 are s_rider_anim_ids' finish + pose, 4 and 5 finish_b.
enum {
    FINISH_POSE_NONE = -1,  // rides on, foot down when slow
    FINISH_POSE_FRONT = 1,  // 1, 2: for the first two
    FINISH_POSE_LAST = 4       // 4, 5: for the last ones
};

// A racer's standing (Racer.info).
typedef struct RacerInfo {
    s32 node;               // path node
    s32 lap;
    f32 t;                  // from that node
    f32 node_length;        // length of the node's curve
    f32 long_moves;         // UNUSED: never read; sum of the moves that passed two or more nodes
    f32 off_track_gain;     // distance covered along the track while off it
    f32 skipped;            // distance skipped by leaving the track (shortcuts)
    f32 off_track_ridden;   // Bike.odometer when it left the track (-1: on it)
    f32 node_dist;          // distance from the start of the path to the node
    u16 off_track;          // more than 8 past the road and its bands
    u8 pad26[2];
    Racer *nearest;         // the closer of ahead and behind (NULL: none)
    Racer *ahead;
    Racer *behind;
    f32 nearest_gap;        // ahead_gap or behind_gap, whichever goes with nearest
    f32 ahead_gap;
    f32 behind_gap;         // negative
    s32 order;              // index in g_race_order
    s32 place;              // from 0
    u16 racing;             // still in the race (never a cop)
    u16 is_cop;
    u16 busted;             // out: caught by a cop
    u16 wrecked;            // out: bike beyond repair
    u16 finished;
    u16 cop_finished;       // a cop at the finish line
    u16 is_it;              // tag mode
    u8 pad56[2];
    s32 score;
    f32 pose_time;          // animation time of that pose (0: none)
    s32 pose;               // FINISH_POSE_...
} RacerInfo;

typedef char RacerInfo_size_check[(sizeof(RacerInfo) == 0x64) ? 1 : -1];

typedef struct TrackPos {
    Racer *racer;
    f32 dist;
} TrackPos;

// A racer and its score.
typedef struct ScorePos {
    Racer *racer;
    s32 score;
} ScorePos;

typedef struct RaceState {
    Route *route;           // the way through the road network (NULL: none)
    s32 finish_dir;         // riding direction along the road at the finish (1 or -1)
    s32 end;                // last path node
    f32 path_length;        // from the start of the path to the finish, once round
    f32 lap_length;         // length of each further lap (0: no laps)
    f32 finish_dist;        // laps included
    f32 finish_t;           // t of the finish on its node's curve
    s32 start;              // node the start segment begins at (0: none)
    s32 start_t;            // t of the start there, cut to a whole number
    s32 laps;               // after the first
    s32 players_left;       // players still in the race
    s32 racers_left;        // racers still in the race, not counting cops (cop mode: the perps)
    s32 cops;               // not counted in the places shown
    s32 busted;
    s32 wrecked;
    s32 finished;
    s32 cops_finished;      // UNUSED: only counted, never read
    s32 front;              // first racer still in the race, computer riders too (index in g_race_order): police cars
                            // chase it
    s32 leader;             // first player still in the race (index in g_race_order)
    f32 mean_player;        // average index in g_race_order of the players still in the race
    f32 time;               // seconds since the start
    f32 over_time;          // seconds since it was over
    u16 is_over;
    u16 is_circuit;         // laps, deathmatch and tag modes
    u16 has_score;          // ped hunt, deathmatch, tag and cop modes
    u16 shows_place;        // all but tag mode
    u16 has_finish;         // 0: round and round until somebody has the score (deathmatch, tag)
    u16 reverse;            // the route is ridden backwards
    s32 unused_1;           // UNUSED: always 0, never read
    s32 unused_2;           // UNUSED: always 0, never read
    u8 pad6C[4];
} RaceState;

typedef char RaceState_size_check[(sizeof(RaceState) == 0x70) ? 1 : -1];

// A place in the road network, moved along by RR_roadPosMove.
// The tail is inferred: only 0x00 - 0x37 is ever used.
typedef struct RoadPos {
    s32 road;               // road end (g_road_ends), always the road's first one
    s32 node;
    s32 dir;                // 1 or -1
    s32 step;               // how far along the route (Route.road)
    f32 t;                  // from that node
    f32 node_length;        // length of the node's curve
    f32 long_moves;         // UNUSED: never read; as in RacerInfo
    f32 node_dist;          // UNUSED: never read; distance from the start to the node
    // 20 - 34: as in RacerInfo (inferred)
    Racer *nearest;         // UNUSED: never read
    Racer *ahead;           // UNUSED: never read
    Racer *behind;          // UNUSED: never read
    f32 nearest_gap;        // UNUSED: never read
    f32 ahead_gap;          // UNUSED: never read
    f32 behind_gap;         // UNUSED: never read
    u8 pad38[0x18];
} RoadPos;

typedef struct {
    s32 price;
    s32 bike;
} BikeForSale;

#define RACE_PRIZES 8       // places in RaceSetup.prize
#define RACE_GROUPS 8       // gangs in RaceSetup.count
#define RACE_GROUP_COPS 6   // the cops' place there, whatever the player's gang

// How the race about to start is set up (0x48 bytes, g_race_setup; g_level_races has the levels' races).
typedef struct RaceSetup {
    s32 level;              // LEVEL_ number, up to LEVEL_COP_MODE
    u32 mode;               // GAME_MODE_ number
    s16 track;              // index in g_routes
    u8 padA[2];
    s16 prize[RACE_PRIZES]; // money by place
    u8 pad1C[0xC];
    s32 type;               // PROFILE_TYPE_ number the computer riders come from
    s16 count[RACE_GROUPS]; // racers per group, in the order of g_gang_order's row
    f32 cops_per_km;        // how many the race puts on the road
    f32 traffic_per_km;
    f32 peds_per_km;
} RaceSetup;

// PlayerInfo.wins: how often each race of a level was ended in a qualifying place, 4 bits a race (15 at most).
#define WINS_BITS 4
#define WINS_MASK 15
#define QUALIFY_PLACES 3            // the first three qualify

#define CONSOLATION_PRIZE_COUNT 21

// The player's progress, as it is saved on the Controller Pak (0xF8 bytes; save.c).
typedef struct PlayerInfo {
    s32 version;            // SAVE_VERSION
    s32 checksum;           // sum of the saved words with this one 0
    char name[12];
    u32 bike;
    s32 skin;               // the rider's outfit, picked in the bike shops
    u32 gang;               // GANG_ number (the two SOLO ones by the bike's range)
    s32 first_gang;         // the first gang joined (0: none yet); picks the cheat code RR_codeRewardRender shows
    s32 weapon;             // the one in hand, index in weapons
    s32 races_finished;     // UNUSED: counted and saved, never read
    s32 times_busted;       // UNUSED: counted and saved, never read; each one costs a fine
    s32 times_wrecked;      // UNUSED: counted and saved, never read; each one costs a repair bill
    s32 race_time;          // UNUSED: added up and saved, never read; all races, in 1/100 s
    s32 money;
    s32 level;
    s32 wins[5];            // per level: see WINS_BITS
    s16 weapon_count[WEAPON_COUNT]; // by weapon, a new level adds up to 4
    u16 consolation_prizes[CONSOLATION_PRIZE_COUNT];    // UNUSED: counted and saved, never read; how often each was won
    u16 events[RACER_EVENT_COUNT];  // UNUSED: set to 0 and saved, never read; event counts (RacerEvents.count)
    u8 padF6[2];
} PlayerInfo;

typedef char RaceSetup_size_check[(sizeof(RaceSetup) == 0x48) ? 1 : -1];
typedef char PlayerInfo_size_check[(sizeof(PlayerInfo) == 0xF8) ? 1 : -1];

#endif
