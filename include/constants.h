#ifndef CONSTANTS_H
#define CONSTANTS_H

// Names for the numbers in the game's code, included by common.h. Plain anonymous enums for values that exclude each
// other, #defines for flag bits and single values. Never give a variable or member an enum type: in this
// compiler that is unsigned and can change the code.
// Flags are in hex, a bit each: 0x1, 0x2, 0x4, 0x8, 0x10, 0x20 ... They add up when several are on (0x1 and 0x2: 0x3):
// RACE_BUTTONS_BRAKE 0x4010 is B 0x4000 and R 0x10. Hex numbers in an enum are plain numbers, one at a time.
// Where the ROM has its own names they are quoted; "(inferred)" marks what the code does not show outright.
// Families that stay in their own header: CHEAT_ (cheat.h), SFX_ slots (sfx.h), LOAD_ (load.c), A_ and AL_ (n_audio.h).

// ---------------------------------------------------------------- the game: modes, levels, states

// g_game_mode, RaceSetup.mode, LevelChoice.mode ("MT_NULL", "Thrash", "1 Lap" ...).
enum {
    GAME_MODE_NONE = 0,
    GAME_MODE_THRASH = 1,
    GAME_MODE_1_LAP = 2,
    GAME_MODE_3_LAPS = 3,
    GAME_MODE_7_LAPS = 4,
    GAME_MODE_PED_HUNT = 5,
    GAME_MODE_DEATHMATCH = 6,
    GAME_MODE_TAG = 7,
    GAME_MODE_COP = 8
};

// g_cur_level, RaceSetup.level, LevelChoice.level, PlayerInfo.level. From LEVEL_ARENA_1 on only g_cur_level.
enum {
    LEVEL_1 = 0,
    LEVEL_2 = 1,
    LEVEL_3 = 2,
    LEVEL_4 = 3,
    LEVEL_5 = 4,
    LEVEL_SCOOTER = 5,
    LEVEL_INSANITY = 6,
    LEVEL_COP_MODE = 7,
    LEVEL_ARENA_1 = 8,      // 8 - 14: the arenas, with the speed of levels 0 - 6
    LEVEL_ARENA_LAST = 14,
    LEVEL_COUNT = 15
};

// RacerProfile.type, RaceSetup.type: which computer riders take part.
enum {
    PROFILE_TYPE_LEVEL_1 = 1,
    PROFILE_TYPE_LEVEL_2 = 2,
    PROFILE_TYPE_LEVEL_3 = 3,
    PROFILE_TYPE_LEVEL_4 = 4,
    PROFILE_TYPE_LEVEL_5 = 5,       // cop mode uses these too
    PROFILE_TYPE_SCOOTER = 6,
    PROFILE_TYPE_INSANITY = 7,
    PROFILE_TYPE_PLAYER_1 = 8,      // 8 - 11: the four players
    PROFILE_TYPE_PLAYER_2 = 9,
    PROFILE_TYPE_PLAYER_3 = 10,
    PROFILE_TYPE_PLAYER_4 = 11,
    PROFILE_TYPE_END = 12           // ends g_racer_profiles
};

// g_state, StateLinks members, RR_stateRequest and RR_stateSetNext. 0, 2 - 7, 12 - 16 and 36 - 43 are unused.
// LOAD, COUNTDOWN, RACE, FINISH (after the finish) and STATS (the statistics) come for each kind of race.
enum {
    GAME_STATE_TITLE = 1,
    GAME_STATE_ATTRACT_LOAD = 8,
    GAME_STATE_ATTRACT_RACE = 9,
    GAME_STATE_ATTRACT_COUNTDOWN = 10,
    GAME_STATE_ATTRACT_FINISH = 11,
    GAME_STATE_SINGLE_LOAD = 17,        // SINGLE: one race, "Thrash" in the main menu
    GAME_STATE_SINGLE_RACE = 18,
    GAME_STATE_SINGLE_COUNTDOWN = 19,
    GAME_STATE_SINGLE_FINISH = 20,
    GAME_STATE_SINGLE_STATS = 21,
    GAME_STATE_LEVEL_LOAD = 22,         // LEVEL: a race of the Big Game
    GAME_STATE_LEVEL_RACE = 23,
    GAME_STATE_LEVEL_COUNTDOWN = 24,
    GAME_STATE_LEVEL_FINISH = 25,
    GAME_STATE_LEVEL_STATS = 26,
    GAME_STATE_MULTI_LOAD = 27,         // MULTI: several players
    GAME_STATE_MULTI_RACE = 28,
    GAME_STATE_MULTI_COUNTDOWN = 29,
    GAME_STATE_MULTI_FINISH = 30,
    GAME_STATE_MULTI_STATS = 31,
    GAME_STATE_MAIN_MENU = 32,
    GAME_STATE_RACE_SETUP = 33,
    GAME_STATE_GAME_SELECT = 34,
    GAME_STATE_MULTI_SETUP = 35,
    GAME_STATE_NAME_ENTRY = 44,
    GAME_STATE_GANG_SHOP = 45,
    GAME_STATE_BIKE_SHOP = 46,
    GAME_STATE_RACE_SELECT = 47,
    GAME_STATE_WRECKED_BILL = 48,
    GAME_STATE_WRECKED_CARD = 49,
    GAME_STATE_BUSTED_FINE = 50,
    GAME_STATE_BUSTED_CARD = 51,
    GAME_STATE_NOT_QUALIFIED = 52,
    GAME_STATE_QUALIFIED = 53,
    GAME_STATE_GAME_OVER = 54,
    GAME_STATE_LEVEL_WELCOME = 55,
    GAME_STATE_CODE_REWARD = 56,
    GAME_STATE_TRANSITION = 57,
    GAME_STATE_COUNT = 58               // also ends s_music_state_levels
};

// ---------------------------------------------------------------- input

// Controller bits: g_controller_buttons, g_controller_changed, g_menu_buttons, s_menu_*; held and pressed of the
// control functions, Rider.attack_button, CpuState.held_buttons and flip_buttons, AttackPick.buttons.
#define CONTROLLER_BUTTON_A 0x8000          // race: wheelie
#define CONTROLLER_BUTTON_B 0x4000          // race: brake
#define CONTROLLER_BUTTON_Z 0x2000          // race: throttle
#define CONTROLLER_BUTTON_START 0x1000      // race: pause
#define CONTROLLER_BUTTON_D_UP 0x800        // D-pad
#define CONTROLLER_BUTTON_D_DOWN 0x400      // D-pad
#define CONTROLLER_BUTTON_D_LEFT 0x200      // D-pad
#define CONTROLLER_BUTTON_D_RIGHT 0x100     // D-pad
#define CONTROLLER_BUTTON_L 0x20            // race: taunt
#define CONTROLLER_BUTTON_R 0x10            // race: brake
#define CONTROLLER_BUTTON_C_UP 0x8          // race: next weapon
#define CONTROLLER_BUTTON_C_DOWN 0x4        // race: backhand
#define CONTROLLER_BUTTON_C_LEFT 0x2        // race: kick
#define CONTROLLER_BUTTON_C_RIGHT 0x1       // race: punch; tapped with bare hands: steals a weapon
#define CONTROLLER_BUTTONS_C 0xF            // all four C buttons

// The same bits by what they do in a race (the ROM's control list; the first three also in g_buttons_brake,
// g_buttons_next_weapon and g_buttons_special).
#define RACE_BUTTONS_BRAKE 0x4010           // B, R
#define RACE_BUTTON_NEXT_WEAPON 0x8         // C-up
#define RACE_BUTTONS_WHEEL_JAM 0x5          // C-down and C-right together: the special move
#define RACE_BUTTON_WHEELIE 0x8000          // A
#define RACE_BUTTON_THROTTLE 0x2000         // Z
#define RACE_BUTTON_TAUNT 0x20              // L; a player who is a cop shouts; after a crash: stay down longer
#define RACE_BUTTON_PUNCH 0x1               // C-right
#define RACE_BUTTON_BACKHAND 0x4            // C-down
#define RACE_BUTTON_KICK 0x2                // C-left
#define RACE_BUTTONS_BLOW 0x7               // punch, kick, backhand
#define RACE_BUTTONS_ATTACK 0x27            // punch, kick, backhand, taunt
#define MENU_BUTTONS_CONTINUE 0x9000        // A or Start, in g_menu_buttons

// g_menu_input: what a menu reacts to.
#define MENU_INPUT_START 0x1
#define MENU_INPUT_B 0x2
#define MENU_INPUT_A 0x4
#define MENU_INPUT_UP 0x8                   // D-pad or stick up
#define MENU_INPUT_DOWN 0x10                // D-pad or stick down
#define MENU_INPUT_LEFT 0x20                // D-pad or stick left, C-left
#define MENU_INPUT_RIGHT 0x40               // D-pad or stick right, C-right
#define MENU_INPUT_R 0x80
#define MENU_INPUT_Z 0x100
#define MENU_INPUT_C_UP 0x200
#define MENU_INPUT_C_DOWN 0x400

// g_cheat_codes, s_cheat_buttons: a bit a press.
#define CHEAT_BUTTON_C_UP 0x1
#define CHEAT_BUTTON_C_DOWN 0x2
#define CHEAT_BUTTON_C_LEFT 0x4
#define CHEAT_BUTTON_C_RIGHT 0x8
#define CHEAT_BUTTON_L 0x10
#define CHEAT_BUTTON_R 0x20
#define CHEAT_BUTTON_Z 0x40
#define CHEAT_BUTTON_NONE 0x80              // no press yet
#define CHEAT_BUTTON_END 0xFF               // ends a code

// ---------------------------------------------------------------- racers, gangs, bikes

#define MAX_RACERS 14           // g_racers, g_score_order, CpuState.wants_hit ...
#define MAX_PLAYERS 4           // controllers and views

// Racer.gang, PlayerInfo.gang and first_gang, RacerProfile.gang, g_gang_order, g_gang_relation.
// The shops join GANG_THRASHERS and GANG_RUMBLERS; the _2 ones are treated the same and hold the riders of every other
// bike kind of the range.
enum {
    GANG_THRASHERS = 1,
    GANG_THRASHERS_2 = 2,
    GANG_RUMBLERS = 3,
    GANG_RUMBLERS_2 = 4,
    GANG_SOLO_THRASHER_BIKE = 5,    // in no gang, on a bike of the Thrashers' range
    GANG_SOLO_RUMBLER_BIKE = 6,
    GANG_COPS = 7,
    GANG_NONE = 8,                  // a new game
    GANG_COUNT = 9
};

// Bike.kind, Racer.bike_kind, RacerProfile.bike_kind, PlayerInfo.bike, index in s_bike_names. FIRST and END (one past
// the last) are for the ranges. s_bike_names calls 10, 11 and 22 "Unused", 27 - 31 "Police".
enum {
    BIKE_KIND_SPORT_FIRST = 0,          // the Thrashers' range
    BIKE_KIND_DUMOTO_500 = 0,
    BIKE_KIND_FIRECRACKER_400 = 1,
    BIKE_KIND_FIRECRACKER_650 = 2,
    BIKE_KIND_DUMOTO_600 = 3,
    BIKE_KIND_FIRECRACKER_700 = 4,
    BIKE_KIND_DUMOTO_750 = 5,
    BIKE_KIND_FIRECRACKER_900 = 6,
    BIKE_KIND_DUMOTO_959 = 7,
    BIKE_KIND_FIRECRACKER_1300 = 8,
    BIKE_KIND_DUMOTO_1100 = 9,
    BIKE_KIND_UNUSED_10 = 10,
    BIKE_KIND_UNUSED_11 = 11,
    BIKE_KIND_SPORT_END = 12,
    BIKE_KIND_CRUISER_FIRST = 12,       // the Rumblers' range
    BIKE_KIND_RATTLER_600 = 12,
    BIKE_KIND_RAZORBACK_650 = 13,
    BIKE_KIND_RATTLER_800 = 14,
    BIKE_KIND_RAZORBACK_750 = 15,
    BIKE_KIND_RATTLER_950 = 16,
    BIKE_KIND_RAZORBACK_900 = 17,
    BIKE_KIND_RATTLER_1100 = 18,
    BIKE_KIND_RAZORBACK_1200 = 19,
    BIKE_KIND_RATTLER_1500 = 20,
    BIKE_KIND_RAZORBACK_1600 = 21,
    BIKE_KIND_UNUSED_22 = 22,
    BIKE_KIND_SCOOTSTER_125 = 23,       // the scooter
    BIKE_KIND_CRUISER_END = 24,
    BIKE_KIND_SPECIAL_FIRST = 24,
    BIKE_KIND_DMG_750 = 24,
    BIKE_KIND_EXECUTIONER = 25,
    BIKE_KIND_HAMMERHEAD = 26,
    BIKE_KIND_SPECIAL_END = 27,
    BIKE_KIND_POLICE_FIRST = 27,
    BIKE_KIND_POLICE_LAST = 31,
    BIKE_KIND_COUNT = 32
};

// Rider.kind: how he sits; first index of g_attack_moves, s_rider_anim_ids.
enum {
    RIDER_KIND_SPORT = 0,
    RIDER_KIND_CRUISER = 1
};

// Racer.skin, Rider.character, RacerProfile.skin, index in g_skins: ranges of ten, and the voice that goes with them.
enum {
    SKIN_SPORT_MALE_FIRST = 0,
    SKIN_SPORT_FEMALE_FIRST = 10,
    SKIN_CRUISER_MALE_FIRST = 20,
    SKIN_CRUISER_FEMALE_FIRST = 30,
    SKIN_COP_FIRST = 40,                // 40, 41 male
    SKIN_COP_FEMALE_FIRST = 42,         // 42 - 44 female
    SKIN_COP_LAST = 44,
    SKIN_PEDESTRIAN_FIRST = 47          // from here to g_skin_count
};

// g_cop_picture: whose face the busted screens show; also RR_sfxBusted.
enum {
    COP_PICTURE_NONE = 0,
    COP_PICTURE_MALE = 1,
    COP_PICTURE_FEMALE = 2
};

// ---------------------------------------------------------------- physics

// Bike.state, Bike.new_state.
enum {
    BIKE_STATE_STOPPED = 1,
    BIKE_STATE_RIDING = 2,
    BIKE_STATE_REAR_SLIDE = 3,          // the rear wheel slides
    BIKE_STATE_FRONT_SLIDE = 4,
    BIKE_STATE_SLIDING = 5,             // both wheels slide
    BIKE_STATE_BURNOUT = 6,             // the front wheel stands, the rear one spins
    BIKE_STATE_AIRBORNE = 8,
    BIKE_STATE_WHEELIE = 9,
    BIKE_STATE_STOPPIE = 10,
    BIKE_STATE_WHEELIE_SLIDE = 11,      // a wheelie, the rear wheel slides
    BIKE_STATE_STOPPIE_SLIDE = 12,      // a stoppie, the front wheel slides
    BIKE_STATE_DOWN_BODY = 13,          // fallen: slides on its body
    BIKE_STATE_DOWN_FRONT = 14,         // on its front end
    BIKE_STATE_DOWN_REAR = 15           // on its rear end
};

// BikeWheel.state, BikeWheel.new_state.
enum {
    WHEEL_STATE_STOPPED = 1,
    WHEEL_STATE_ROLLING = 2,
    WHEEL_STATE_SLIDING = 3,
    WHEEL_STATE_AIR = 4
};

// Index in Bike.wheel.
enum {
    WHEEL_FRONT = 0,
    WHEEL_REAR = 1
};

// Index in Bike.obj and the depths of its points in the ground.
enum {
    BIKE_POINT_FRONT_WHEEL = 0,
    BIKE_POINT_REAR_WHEEL = 1,
    BIKE_POINT_BODY = 2,
    BIKE_POINT_FRONT_END = 3,
    BIKE_POINT_REAR_END = 4,
    BIKE_POINT_COUNT = 5
};

// Rider.state, Rider.new_state (off the bike).
enum {
    RIDER_STATE_GROUND = 2,
    RIDER_STATE_AIR = 3
};

// Rider.fall_pose (off the bike). 1 - 3 pick an animation.
enum {
    FALL_POSE_FLYING = 0,               // or rolling
    FALL_POSE_SLIDING_1 = 1,
    FALL_POSE_SLIDING_2 = 2,
    FALL_POSE_SLIDING_3 = 3,
    FALL_POSE_AT_REST = 4
};

// Body.flags.
#define BODY_FLAG_AT_REST 0x1               // slow enough to be stopped dead
#define BODY_FLAG_NO_REST 0x2           // never put to rest: in the air

// CollideNode.type: what owner is.
enum {
    COLLIDE_TYPE_BIKE = 1,
    COLLIDE_TYPE_RIDER = 2,
    COLLIDE_TYPE_PROP = 3,
    COLLIDE_TYPE_TRAFFIC = 4
};

// Obj.surface, index in g_surface_props. From the names of the ground's textures (in brackets the letters they have in
// common), with the particles and sounds each surface makes. 0 is on no triangle.
enum {
    SURFACE_BUILDING = 1,               // (B)
    SURFACE_FENCE_BRICK = 2,            // (FB) also stone and cement
    SURFACE_FENCE_METAL = 3,            // (FM) guard rails
    SURFACE_FENCE_WOOD = 4,             // (FW)
    SURFACE_ROAD = 5,                   // (RD) also pavements; what an Obj starts with
    SURFACE_SHOULDER_DIRT = 6,          // (SD)
    SURFACE_SHOULDER_GRASS = 7,         // (SG)
    SURFACE_SHOULDER_ROCK = 8,          // (SR) rock is inferred from the letter
    SURFACE_DIRT = 9,                   // (TD)
    SURFACE_GRASS = 10,                 // (TG)
    SURFACE_ROCK = 11,                  // (TR) rock is inferred from the letter
    SURFACE_TREES = 12,                 // (TW) a wall of trees
    SURFACE_WATER = 13,                 // (WT)
    SURFACE_DIRT_ROAD = 14              // (DR)
};

// Index in SurfaceInfo.friction.
enum {
    FRICTION_GRIP = 0,
    FRICTION_SLIDE = 1,
    FRICTION_ROLL = 2
};

// ---------------------------------------------------------------- weapons and fights

// Rider.weapon, Rider.weapon_selected, PlayerInfo.weapon, RacerProfile.weapon, index in Bike.weapon_count and the
// s_weapon_ tables. Named by their models' textures and their pictures; in brackets the ROM's hit words.
enum {
    WEAPON_NONE = 0,                    // "WT_NULL"
    WEAPON_HANDS = 1,                   // "Hit"
    WEAPON_SPIKED_CLUB = 2,             // "Nailed"
    WEAPON_LEAD_PIPE = 3,               // "Bonked"
    WEAPON_BASEBALL_BAT = 4,            // "Beaten"
    WEAPON_BATON = 5,                   // "Clubbed", the cops' weapon
    WEAPON_HAMMER = 6,                  // "Pounded"
    WEAPON_POOL_CUE = 7,                // "Racked"
    WEAPON_PIPE_WRENCH = 8,             // "Clocked"
    WEAPON_BANANA = 9,                  // "Embarrassed"; by its picture (the texture is called spanky)
    WEAPON_CATTLE_PROD = 10,            // "Prodded", stuns; by its word and picture
    WEAPON_TAZER = 11,                  // "Zapped", stuns
    WEAPON_MACE_SPRAY = 12,             // "Maced", blinds
    WEAPON_NUNCHAKU = 13,               // "Whacked"
    WEAPON_CHAIN = 14,                  // "Cracked"
    WEAPON_COUNT = 15                   // where the code has 15u: (u32)WEAPON_COUNT
};
#define WEAPON_SWUNG_FIRST 2            // 2 - 9: the ones that can jam a wheel
#define WEAPON_SWUNG_LAST 9
#define WEAPON_MAX_CARRIED 4            // of each kind (Bike.weapon_count)

// RiderAttack.move, AttackMove.id, AttackPick.move, index in g_attack_moves[Rider.kind]. A TAP is what the move
// before it turns into when the button is let go at once; the BACK ones go to the other side.
enum {
    ATTACK_MOVE_NONE = 0,
    ATTACK_MOVE_PUNCH_TAP = 1,          // this and PUNCH take the other's weapon away
    ATTACK_MOVE_BACKHAND_TAP = 2,
    ATTACK_MOVE_PUNCH = 3,
    ATTACK_MOVE_BACKHAND = 4,
    ATTACK_MOVE_KICK_TAP = 5,           // hits the bike, not the rider
    ATTACK_MOVE_KICK = 6,
    ATTACK_MOVE_WEAPON = 7,             // WEAPON_SPIKED_CLUB to WEAPON_BANANA
    ATTACK_MOVE_WEAPON_BACK = 8,
    ATTACK_MOVE_WHEEL_JAM = 9,          // puts the weapon in the other's front wheel
    ATTACK_MOVE_NUNCHAKU = 10,
    ATTACK_MOVE_NUNCHAKU_BACK = 11,
    ATTACK_MOVE_CHAIN = 12,
    ATTACK_MOVE_CHAIN_BACK = 13,
    ATTACK_MOVE_TAUNT_1 = 14,           // 14 - 17: waves the weapon
    ATTACK_MOVE_TAUNT_2 = 15,
    ATTACK_MOVE_TAUNT_3 = 16,
    ATTACK_MOVE_TAUNT_4 = 17,
    ATTACK_MOVE_CATTLE_PROD = 18,
    ATTACK_MOVE_CATTLE_PROD_BACK = 19,
    ATTACK_MOVE_TAZER = 20,
    ATTACK_MOVE_TAZER_BACK = 21,
    ATTACK_MOVE_MACE_SPRAY = 22,
    ATTACK_MOVE_MACE_SPRAY_BACK = 23,
    ATTACK_MOVE_COUNT = 24
};

// SpawnPoint.kind of a pickup (an f32: compare it with (f32)PICKUP_...), Inst.index of an INST_TYPE_PICKUP, index in
// g_item_sprites. From PICKUP_SPIKED_CLUB on the weapon is the kind - PICKUP_WEAPON_OFFSET.
enum {
    PICKUP_DOUBLE_DAMAGE = 1,
    PICKUP_QUAD_DAMAGE = 2,
    PICKUP_REPAIR = 3,
    PICKUP_SPIKED_CLUB = 4,
    PICKUP_LEAD_PIPE = 5,
    PICKUP_BASEBALL_BAT = 6,
    PICKUP_BATON = 7,
    PICKUP_HAMMER = 8,
    PICKUP_POOL_CUE = 9,
    PICKUP_PIPE_WRENCH = 10,
    PICKUP_BANANA = 11,
    PICKUP_CATTLE_PROD = 12,
    PICKUP_TAZER = 13,
    PICKUP_MACE_SPRAY = 14,
    PICKUP_NUNCHAKU = 15,
    PICKUP_CHAIN = 16
};
#define PICKUP_WEAPON_OFFSET 2

// Rider.power_up.
enum {
    POWER_UP_NONE = 0,
    POWER_UP_DOUBLE_DAMAGE = 1,
    POWER_UP_QUAD_DAMAGE = 2
};

// RR_racerEventAdd, RR_eventMessageSet, index in RacerEvents.count and PlayerInfo.events. In quotes the ROM's messages.
enum {
    RACER_EVENT_HIT = 1,                // hit another racer
    RACER_EVENT_WAS_HIT = 2,
    RACER_EVENT_KO = 3,                 // knocked another racer out
    RACER_EVENT_WAS_KO = 4,
    RACER_EVENT_CRASHED_OTHER = 5,      // made another racer crash
    RACER_EVENT_WAS_CRASHED = 6,
    RACER_EVENT_BIT_IT = 7,             // crashed without anyone's help
    RACER_EVENT_TAG_TEAM = 8,           // "tag-teamed"
    RACER_EVENT_CHAIN_KO = 9,           // no message
    RACER_EVENT_CHAIN_CRASH = 10,       // no message
    RACER_EVENT_CASCADE = 11,           // "Cascade!"
    RACER_EVENT_OUCH = 12,              // "says ouch"
    RACER_EVENT_THUD = 13,              // "went thud"
    RACER_EVENT_SLIDE_START = 14,       // "Oh $/*+!"
    RACER_EVENT_SLIDE_SAVED = 15,       // "Whew."
    RACER_EVENT_ROTATION = 16,
    RACER_EVENT_ENDO = 18,
    RACER_EVENT_BARREL_ROLL = 20,
    RACER_EVENT_BUSTED = 22,
    RACER_EVENT_PED_HIT = 23,           // "Splat!", with a blow
    RACER_EVENT_PED_RUN_OVER = 24,      // "Bump."
    RACER_EVENT_JAMMED = 25,            // jammed another racer's wheel
    RACER_EVENT_WAS_JAMMED = 26,        // "Wrenched by"
    RACER_EVENT_HIT_VEHICLE = 27,       // a blow lands on a vehicle, no message
    RACER_EVENT_ROADKILL = 28,
    RACER_EVENT_RODE_OVER_VEHICLE = 29, // no message
    RACER_EVENT_HIT_COP = 30,
    RACER_EVENT_HIT_BY_COP = 31,
    RACER_EVENT_KO_COP = 32,
    RACER_EVENT_CRASHED_COP = 33,
    RACER_EVENT_DOWNED_OWN_GANG = 34,   // knocked out or crashed one of his own gang, no message
    RACER_EVENT_DOWNED_OTHER_GANG = 35, // no message
    RACER_EVENT_STUNNED = 36,
    RACER_EVENT_BLINDED = 37,
    RACER_EVENT_WHEELIE = 38,           // no message
    RACER_EVENT_STOLE_WEAPON = 39,
    RACER_EVENT_LOST_WEAPON = 40,
    RACER_EVENT_SHORTCUT_SMALL = 41,    // skipped 1% of the race
    RACER_EVENT_SHORTCUT_MEDIUM = 42,   // 2.5%
    RACER_EVENT_SHORTCUT_LARGE = 43,    // 5%, "Cheater" in the results
    RACER_EVENT_DRAMATIC_FINISH = 44,
    RACER_EVENT_COUNT = 45
};

// RR_sfxWeaponGet.
enum {
    WEAPON_GET_FOUND = 0,
    WEAPON_GET_UNUSED = 1,              // has its own sound, nothing passes it
    WEAPON_GET_STOLEN = 2
};

// Event.kind (event.c): what RR_eventFire does with target.
enum {
    EVENT_KIND_NONE = 0,
    EVENT_KIND_SET_S32 = 1,
    EVENT_KIND_SET_F32 = 2,
    EVENT_KIND_CALL = 3,
    EVENT_KIND_CALL_S32 = 4,
    EVENT_KIND_CALL_F32 = 5
};

// ---------------------------------------------------------------- the road, vehicles, people

// PathNode.type (g_path_nodes and g_road_nodes), Junction.type.
// A road is a chain of curves: point, control point, point.
enum {
    PATH_NODE_POINT = 1,                // where two curves meet
    PATH_NODE_ROAD_START = 2,           // a road's first point
    PATH_NODE_ROAD_END = 3,             // and its last
    PATH_NODE_CONTROL = 4,              // a curve's control point
    PATH_NODE_JUNCTION = 5              // a Junction
};

// PathNode.flags.
#define PATH_NODE_FLAG_NO_PLACING 0x2       // nobody is put back or placed here
#define PATH_NODE_FLAG_BLOCKED_RIGHT 0x8    // something to ride round at the right shoulder's outer edge
#define PATH_NODE_FLAG_BLOCKED_LEFT 0x10    // the same at the left shoulder's
#define PATH_NODE_FLAG_UNKNOWN_RIGHT 0x20   // swapped with the next when a road is ridden backwards, else never read
#define PATH_NODE_FLAG_UNKNOWN_LEFT 0x40    // (which of the two is the right one is inferred)
#define PATH_NODE_FLAGS_NO_SIDE 0xFF87      // all but those four

// PathNode.lanes, left_shoulder and right_shoulder.
#define PATH_LANES_EXTRA 0x80               // one more lane
#define PATH_LANES_MASK 0x7                 // of lanes (right) and lanes >> PATH_LANES_LEFT_SHIFT
#define PATH_LANES_LEFT_SHIFT 3
#define PATH_SHOULDER_INNER_MASK 0x1F       // the inner band, in units of 0.3
#define PATH_SHOULDER_OUTER_SHIFT 5         // the outer band, in units of 1

// PathSeg.flags.
#define PATH_SEG_FLAG_STRAIGHT 0x1          // nearly
#define PATH_SEG_FLAG_BEND_LEFT 0x2         // in a bend whose chord is on the left (side > 0)
#define PATH_SEG_FLAG_BEND_RIGHT 0x4        // in a bend whose chord is on the right

#define ROUTE_ROAD_END 0xFF                 // ends Route.road

// s_turn_kind, RR_turnKind; the sign is the sprite UI_SPRITE_HUD_BAR_FRAME + kind.
enum {
    TURN_KIND_NONE = 0,
    TURN_KIND_STRAIGHT = 1,
    TURN_KIND_BACK = 2,                 // sharper than 110 degrees
    TURN_KIND_LEFT = 3,                 // up to 55 degrees
    TURN_KIND_LEFT_SHARP = 4,
    TURN_KIND_RIGHT = 5,
    TURN_KIND_RIGHT_SHARP = 6
};

// The kind RR_instAddSign goes by.
enum {
    SIGN_KIND_SIDE_ROAD = 1,
    SIGN_KIND_START = 2,
    SIGN_KIND_FINISH = 3
};

// Index in g_road_object_defs (Obstacle.kind, SceneryItem.kind, RR_instAddSign, RR_instAddTraffic).
enum {
    ROAD_OBJECT_COW = 0x7D,             // spotted
    ROAD_OBJECT_HORSE = 0x82,
    ROAD_OBJECT_COW_2 = 0x83,           // sounds like a cow; its texture has no name
    ROAD_OBJECT_SIDE_ROAD_SIGN = 0xBB,
    ROAD_OBJECT_FINISH_SIGN = 0xC2,
    ROAD_OBJECT_START_SIGN = 0xC3,
    ROAD_OBJECT_VEHICLE_FIRST = 216,    // 216 - 257: the vehicles
    ROAD_OBJECT_POLICE_CAR = 245,
    ROAD_OBJECT_AMBULANCE = 247,
    ROAD_OBJECT_TRUCK_FIRST = 255,      // 255 - 257: the long lorries
    ROAD_OBJECT_TRUCK_LAST = 257
};

// Traffic.kind, from the names of the models' textures.
enum {
    TRAFFIC_KIND_CAR = 1,
    TRAFFIC_KIND_PICKUP = 2,            // pickup trucks and off-roaders
    TRAFFIC_KIND_TRUCK = 3,             // the long lorries
    TRAFFIC_KIND_POLICE_CAR = 4,
    TRAFFIC_KIND_AMBULANCE = 5
};

// Traffic.drive_mode, Traffic.new_drive_mode.
enum {
    DRIVE_MODE_LANE = 1,
    DRIVE_MODE_OVERTAKE = 2,            // the police car: chases, with its siren
    DRIVE_MODE_MIDDLE = 3,
    DRIVE_MODE_EDGE = 4
};

// Prop.state, new_state and start_state.
enum {
    PROP_STATE_STANDING = 1,
    PROP_STATE_DOWN = 2,                // knocked over
    PROP_STATE_WALKING = 3,
    PROP_STATE_AIR = 4
};

// GridCell.type, SharedTexture.state, SceneryCell.state.
enum {
    LOAD_STATE_FREE = 1,                // not loaded, may be
    LOAD_STATE_EMPTY = 2,               // there is nothing to load
    LOAD_STATE_WANTED = 3,
    LOAD_STATE_LOADING = 4,
    LOAD_STATE_LOADED = 5
};

#define OBJ_KEY_NONE 0xDEAD                 // Obj.key, Obj.prev_key: no item found
#define ROAD_OBJECT_TAG_PICKUP 0xDEAD       // DfSub.tag: a pickup, not solid

// ---------------------------------------------------------------- models and pictures

// Inst.type: what owner is.
enum {
    INST_TYPE_NONE = 0,
    INST_TYPE_BIKE = 1,
    INST_TYPE_RIDER = 2,
    INST_TYPE_PROP = 3,
    INST_TYPE_TRAFFIC = 4,
    INST_TYPE_SIGN = 5,                 // or a model in a menu; its owner is a Link
    INST_TYPE_PICKUP = 7                // drawn as a sprite; its owner is a Link
};

// Node.type and the type at the start of the things in the ROM's files (s_op_names: "op_N64Polyset" ...).
enum {
    NODE_TYPE_NONE = 0,
    NODE_TYPE_POLYSET = 0x10,
    NODE_TYPE_SHAPE = 0x11,
    NODE_TYPE_GROUP = 0x12,
    NODE_TYPE_ENTITY = 0x13,
    NODE_TYPE_BONE = 0x19,              // not in s_op_names, as 0x1A and 0x47
    NODE_TYPE_ANIMATION = 0x1A,
    NODE_TYPE_COL_GRID = 0x3B,
    NODE_TYPE_WORLD = 0x3E,
    NODE_TYPE_WORLD_CHUNK = 0x3F,       // a track cell (GridCellData.type)
    NODE_TYPE_OBJECT_BUNDLE = 0x40,
    NODE_TYPE_OBJECT = 0x41,
    NODE_TYPE_LOD_BUNDLE = 0x42,
    NODE_TYPE_LOD = 0x43,
    NODE_TYPE_ANIMATION_BUNDLE = 0x44,
    NODE_TYPE_SPRITE_BUNDLE = 0x45,
    NODE_TYPE_SKINS = 0x47
};

// Node.flags.
#define NODE_FLAG_HIDDEN 0x1                // of a model's first node: not drawn
#define NODE_FLAG_ENTITY 0x1000             // starts a model
#define NODE_FLAG_GROUP 0x2000              // a bone
#define NODE_FLAG_LAST_IN_GROUP 0x4000      // drawn last with its bone's matrix

// Texture.flags.
#define TEXTURE_FLAG_ANIMATED 0x4           // has frames that change with time
#define TEXTURE_FLAG_CUTOUT 0x4000          // see-through parts with hard edges
#define TEXTURE_FLAG_INTENSITY 0x8000       // else it has a palette

// The flags of RR_textureFind, RR_textureSet, RR_modelDraw ...: where the texture is.
#define TEXTURE_FROM_OBJECT 0x20000000      // in the object's own file
#define TEXTURE_FROM_SHARED 0x40000000      // one of g_shared_textures
#define TEXTURE_FROM_ARGUMENT 0x80000000    // the one passed
#define TEXTURE_AS_SHADOW 0x1000000         // combiner for shadows and skid marks

// g_combine_mode: the combiner and render mode set last. SHARED: textures of g_shared_textures.
enum {
    COMBINE_MODE_NONE = 0,
    COMBINE_MODE_HIDDEN = 1,            // no texture, not drawn
    COMBINE_MODE_SHADE = 2,             // no texture
    COMBINE_MODE_OPAQUE = 5,
    COMBINE_MODE_CUTOUT = 6,
    COMBINE_MODE_INTENSITY = 7,
    COMBINE_MODE_SHADOW = 9,
    COMBINE_MODE_COLLISION = 10,        // the ground's triangles, one colour each
    COMBINE_MODE_SHARED_INTENSITY = 11,
    COMBINE_MODE_SHARED = 12,
    COMBINE_MODE_SHARED_CUTOUT = 13
};

// N64Entity.basis, index in g_view_far_scales: the matrices a model is drawn with.
enum {
    VIEW_BASIS_TRACK = 0,
    VIEW_BASIS_NEAR = 1,                // models near by
    VIEW_BASIS_FAR = 2                  // far ones, and sprites
};

// The flags of RR_animPose, RR_animPoseBlend, RR_weaponAnimPose ...
#define ANIM_FLAG_SKIP_BONES_0_6 0x1        // leaves the first seven bones alone
#define ANIM_FLAG_SKIP_OTHER_BONES 0x2      // the bones from 7 on
#define ANIM_FLAG_MIRRORED 0x4              // left and right swapped
#define ANIM_FLAG_T_IS_PART 0x100           // t is the place in the animation, 0 - 1
#define ANIM_FLAG_WRAP 0x800                // t past the end starts again

#define DECAL_TYPE_SKID_MARK 2              // Decal.type

// Group of a roadside model (DfEnt.model_group, RR_modelIndex, g_model_group_sizes).
enum {
    MODEL_GROUP_ANIMALS = 0,
    MODEL_GROUP_TREES = 1,
    MODEL_GROUP_SIGNS = 2,
    MODEL_GROUP_ROADSIDE = 3,
    MODEL_GROUP_LARGE = 4,
    MODEL_GROUP_VEHICLES = 5            // and the models in the menus
};

// Particle.kind, index in s_particle_kinds.
enum {
    PARTICLE_FREE = -1,
    PARTICLE_HIDDEN = 0,
    PARTICLE_CLOD = 1,                  // earth; becomes CLOD_PUFF where it lands
    PARTICLE_CLOD_PUFF = 2,
    PARTICLE_DUST = 3,
    PARTICLE_SMOKE = 4,                 // tyre smoke
    PARTICLE_STONE = 5,                 // nothing makes it
    PARTICLE_WATER = 6,
    PARTICLE_BARK = 7,                  // from SURFACE_TREES (inferred)
    PARTICLE_UNUSED = 8,                // nothing makes it
    PARTICLE_WOOD = 9,                  // from SURFACE_FENCE_WOOD
    PARTICLE_GRASS = 10,
    PARTICLE_SPARK = 11,
    PARTICLE_SPRAY = 12,                // the spray can
    PARTICLE_TAZER = 13
};

// SpriteArgs.flags, SpriteQueued.flags, the flags of RR_spriteDraw and RR_spriteStreamIn.
#define SPRITE_FLAG_SECOND_COLOR 0x4        // also uses colors[4] - [6]
#define SPRITE_FLAG_WORLD_POS 0x8           // x, y, z is a place in the world
#define SPRITE_FLAG_DEPTH 0x10              // hidden by what is nearer
#define SPRITE_FLAG_CORNER 0x20             // x, y is the corner, not the middle
#define SPRITE_FLAG_MIRROR_X 0x40           // left and right swapped
#define SPRITE_FLAG_MIRROR_Y 0x80           // upside down
#define SPRITE_FLAG_OWN_PIXELS 0x100        // pixels, palette and entry are passed
#define SPRITE_FLAG_LOAD_PRIORITY 0x400     // passes 4 to the loader, which never reads it
#define SPRITE_FLAG_FARTHEST 0x800          // behind everything
#define SPRITE_FLAG_SHRINK 0x1000           // smaller with the distance

// SpriteEntry.flags.
#define SPRITE_ENTRY_FLAG_NO_PALETTE 0x1    // its pixels are not palette numbers
#define SPRITE_ENTRY_FLAG_TILED 0x2         // drawn in strips of 32 or 64 rows
#define SPRITE_ENTRY_FLAG_CUTOUT 0x4        // see-through parts with hard edges

// SpriteSlot.flags.
#define SPRITE_SLOT_FLAG_LOADED 0x1         // its pixels are in memory
#define SPRITE_SLOT_FLAG_LOADING 0x2        // on their way from the cartridge

// SpriteArgs.screen_part, SpriteQueued.screen_part: the part of the screen it is cut to.
enum {
    SCREEN_PART_ALL = 0,
    SCREEN_PART_TOP = 1,
    SCREEN_PART_BOTTOM = 2,
    SCREEN_PART_TOP_LEFT = 3,
    SCREEN_PART_TOP_RIGHT = 4,
    SCREEN_PART_BOTTOM_LEFT = 5,
    SCREEN_PART_BOTTOM_RIGHT = 6
};

// The pictures in g_ui_sprites, by what they show.
enum {
    UI_SPRITE_ARENA_FIRST = 0,          // 0 - 4: pictures of the arenas
    UI_SPRITE_TITLE = 9,
    UI_SPRITE_LOGO_NINTENDO = 10,
    UI_SPRITE_LOGO_THQ = 11,
    UI_SPRITE_LOGO_PCPL = 12,           // Pacific Coast Power & Light
    UI_SPRITE_MAIN_MENU = 13,
    UI_SPRITE_MENU_BIG_GAME = 14,       // the main menu's lit up lines
    UI_SPRITE_MENU_MULTIPLAYER = 15,
    UI_SPRITE_MENU_OPTIONS = 16,
    UI_SPRITE_MENU_THRASH = 17,
    UI_SPRITE_THRASH_BACKDROP = 18,
    UI_SPRITE_THRASH_HEADING = 19,      // HEADING: the words at the top of a page
    UI_SPRITE_BUSTED_SMALL = 20,
    UI_SPRITE_WRECKED_SMALL = 21,
    UI_SPRITE_THRASH_PANEL = 22,
    UI_SPRITE_THRASH_RAP_SHEET_HEADING = 23,
    UI_SPRITE_OPTIONS_BACKDROP = 24,
    UI_SPRITE_MULTI_BACKDROP = 25,
    UI_SPRITE_MULTI_2_BACKDROP = 26,    // two players
    UI_SPRITE_MULTI_4_BACKDROP = 27,    // three or four
    UI_SPRITE_THRASHER = 28,            // the face of the gang that speaks
    UI_SPRITE_RUMBLER = 29,
    UI_SPRITE_COP_MALE = 32,
    UI_SPRITE_COP_FEMALE = 33,
    UI_SPRITE_MECHANIC = 34,
    UI_SPRITE_BIG_GAME_BACKDROP = 35,
    UI_SPRITE_BIG_GAME_HEADING = 36,
    UI_SPRITE_SHOP_PANEL = 37,
    UI_SPRITE_BIKE_SHOP_HEADING = 38,
    UI_SPRITE_RAP_SHEET_HEADING = 39,
    UI_SPRITE_WINNER_HEADING = 40,
    UI_SPRITE_LOSER_HEADING = 41,
    UI_SPRITE_BUSTED_HEADING = 42,
    UI_SPRITE_WRECKED_HEADING = 43,
    UI_SPRITE_GAME_OVER_HEADING = 44,
    UI_SPRITE_SKY_FIRST = 45,           // 45 - 60: strips of the sky
    UI_SPRITE_HUD_BAR_FRAME = 61,       // + TURN_KIND_...: the signs below
    UI_SPRITE_TURN_STRAIGHT = 62,
    UI_SPRITE_TURN_BACK = 63,           // "Do not enter"
    UI_SPRITE_TURN_LEFT = 64,
    UI_SPRITE_TURN_LEFT_SHARP = 65,
    UI_SPRITE_TURN_RIGHT = 66,
    UI_SPRITE_TURN_RIGHT_SHARP = 67,
    UI_SPRITE_COUNTDOWN_1 = 68,
    UI_SPRITE_COUNTDOWN_2 = 69,
    UI_SPRITE_COUNTDOWN_3 = 70,
    UI_SPRITE_SPARK = 71,               // also wood and grass
    UI_SPRITE_CLOD_FIRST = 72,          // 72 - 110: particles
    UI_SPRITE_BARK = 80,
    UI_SPRITE_WATER = 87,               // also stones
    UI_SPRITE_SMOKE_FIRST = 95,
    UI_SPRITE_WEAPON_BASE = 163,        // + WEAPON_...: its picture in the HUD
    // The things to pick up (g_item_sprites).
    UI_SPRITE_PICKUP_BASEBALL_BAT = 178,
    UI_SPRITE_PICKUP_BANANA = 179,
    UI_SPRITE_PICKUP_BATON = 180,
    UI_SPRITE_PICKUP_CATTLE_PROD = 181,
    UI_SPRITE_PICKUP_CHAIN = 182,
    UI_SPRITE_PICKUP_HAMMER = 183,
    UI_SPRITE_PICKUP_LEAD_PIPE = 184,
    UI_SPRITE_PICKUP_NUNCHAKU = 185,
    UI_SPRITE_PICKUP_PIPE_WRENCH = 186,
    UI_SPRITE_PICKUP_POOL_CUE = 187,
    UI_SPRITE_PICKUP_MACE_SPRAY = 188,
    UI_SPRITE_PICKUP_TAZER = 189,
    UI_SPRITE_PICKUP_SPIKED_CLUB = 190,
    UI_SPRITE_DOUBLE_DAMAGE = 191,
    UI_SPRITE_QUAD_DAMAGE = 192,
    UI_SPRITE_REPAIR = 193,
    UI_SPRITE_MAP_DOT = 194,
    UI_SPRITE_MAP_FINISH = 195,
    UI_SPRITE_MAP_START = 196,
    UI_SPRITE_ARROW_DOWN = 197,         // over the racer who is "it"
    UI_SPRITE_BUTTON_A = 202,           // 202 - 215: the controller's buttons
    UI_SPRITE_BUTTON_B = 203,
    UI_SPRITE_BUTTON_L = 204,
    UI_SPRITE_BUTTON_R = 205,
    UI_SPRITE_BUTTON_Z = 206,
    UI_SPRITE_BUTTON_START = 207,
    UI_SPRITE_BUTTON_C_DOWN = 208,
    UI_SPRITE_BUTTON_C_UP = 209,
    UI_SPRITE_BUTTON_C_LEFT = 210,
    UI_SPRITE_BUTTON_C_RIGHT = 211,
    UI_SPRITE_BUTTON_D_DOWN = 212,
    UI_SPRITE_BUTTON_D_UP = 213,
    UI_SPRITE_BUTTON_D_LEFT = 214,
    UI_SPRITE_BUTTON_D_RIGHT = 215
};

// The parts of RR_raceHudRender.
#define HUD_PART_BARS 0x1                   // condition bars and weapon
#define HUD_PART_PLACE 0x2                  // place, score, lap
#define HUD_PART_GAP 0x4                    // to the nearest racer
#define HUD_PART_MESSAGES 0x8               // about racer events
#define HUD_PART_SPEED 0x10                 // speedometer
#define HUD_PART_DISTANCE 0x20              // to the finish
#define HUD_PART_POPUPS 0x40                // the arrow that shows the way
#define HUD_PART_ALL 0x7F                   // all seven parts above

// The font of RR_textDraw, RR_textDrawEx, MenuLine.
enum {
    FONT_SMALL = 0,
    FONT_MEDIUM = 1,
    FONT_SMALL_2 = 2,                   // small too
    FONT_LARGE = 3
};

// ---------------------------------------------------------------- cameras and the screen

// g_camera_mode, g_attract_camera_modes, index in s_camera_modes (the ROM's names).
enum {
    CAMERA_MODE_NONE = 0,
    CAMERA_MODE_FOLLOW = 1,
    CAMERA_MODE_AUTO = 2,
    CAMERA_MODE_NEAREST = 3,
    CAMERA_MODE_POINT = 4,
    CAMERA_MODE_ORBIT = 5,
    CAMERA_MODE_ORBIT_SLOW = 6,
    CAMERA_MODE_BIKE_TO_RIDER = 7,
    CAMERA_MODE_RIDER_TO_BIKE = 8,
    CAMERA_MODE_ORBIT_FAST = 9
};

// g_split_screen, g_view_layout, RR_viewSetLayout.
enum {
    SPLIT_SCREEN_1_VIEW = 0,
    SPLIT_SCREEN_2_VIEWS = 1,
    SPLIT_SCREEN_4_VIEWS = 2
};

// g_resolution, g_screen_mode, index in s_screen_setters ("Normal", "Wide", "Letterbox", "High Res").
enum {
    RESOLUTION_NORMAL = 0,              // 320 x 240
    RESOLUTION_WIDE = 1,                // 512 x 150
    RESOLUTION_LETTERBOX = 2,           // 640 x 120
    RESOLUTION_HIGH = 3                 // 512 x 240
};

// ---------------------------------------------------------------- memory and the Controller Pak

// The heap of RR_heapAlloc, RR_heapFree, RR_loadAlloc.
enum {
    HEAP_GENERAL = 0,
    HEAP_CELLS = 1,                     // track cells; the instances' display lists and matrices
    HEAP_CELL_LISTS = 2,
    HEAP_TEXTURES = 3,                  // and the road network
    HEAP_SCENERY = 4,
    HEAP_MODELS = 5
};

// g_pak_error, what the RR_pak functions return: libultra's PFS_ERR_ numbers.
enum {
    PAK_OK = 0,
    PAK_ERROR_NO_PAK = 1,
    PAK_ERROR_NEW_PAK = 2,
    PAK_ERROR_INCONSISTENT = 3,
    PAK_ERROR_CONTROLLER = 4,           // the transfer failed
    PAK_ERROR_INVALID = 5,              // no such file, or the pak has to be detected again
    PAK_ERROR_BAD_DATA = 6,
    PAK_ERROR_FULL = 7,                 // no page left
    PAK_ERROR_DIR_FULL = 8,
    PAK_ERROR_EXISTS = 9,
    PAK_ERROR_ID_BROKEN = 10            // corrupted, can be repaired; or no Controller Pak: try a Rumble Pak
};

// s_save_state, RR_saveSlotInfo.
enum {
    SAVE_SLOT_NO_ROOM = 0,              // no file or page left for it
    SAVE_SLOT_FREE = 1,
    SAVE_SLOT_USED = 2                  // a saved game
};

#define SAVE_VERSION 4                      // PlayerInfo.version

// ---------------------------------------------------------------- sound

// Sound numbers of RR_soundPlay and its like, where the use leaves no doubt.
enum {
    SOUND_NONE = -1,                    // RR_soundPlayLater: stops the effects
    SOUND_WEAPON_STOLEN = 0x14,
    SOUND_WHEEL_JAM_1 = 0x15,
    SOUND_COW_1 = 0x24,
    SOUND_COW_2 = 0x25,
    SOUND_COW_3 = 0x26,
    SOUND_HORSE_1 = 0x27,
    SOUND_HORSE_2 = 0x28,
    SOUND_HORSE_3 = 0x29,
    SOUND_CHAIN_SWING = 0x2E,           // nunchaku and chain
    SOUND_RESISTED_2 = 0x45,            // statistics, resisting arrest: also one of a policeman's shouts
    SOUND_MOST_WANTED_2 = 0x47,         // statistics, most wanted
    SOUND_BODY_HIT_MEDIUM = 0x38,       // a fallen rider, by how hard
    SOUND_BODY_HIT_HARD = 0x39,
    SOUND_BODY_HIT_LIGHT = 0x3A,
    SOUND_POLICE_CAR_SIREN = 0x48,
    SOUND_POLICE_BIKE_SIREN = 0x49,
    SOUND_AMBULANCE_SIREN = 0x4A,       // one ambulance in eight (siren is inferred)
    SOUND_WATER_LAND = 0x5A,
    SOUND_CRASH_4 = 0x5C,               // the hardest
    SOUND_CRASH_3 = 0x5D,
    SOUND_WATER_CRASH = 0x61,
    SOUND_CRASH_2 = 0x63,
    SOUND_CAGE_RATTLER = 0xB1,          // statistics
    SOUND_CAR_PASS_1 = 0xC3,            // PASS: a vehicle comes near; pickup trucks have this one too
    SOUND_CAR_ENGINE_1 = 0xC6,          // the police car has this one too
    SOUND_CAR_ENGINE_2 = 0xC7,
    SOUND_CAR_ENGINE_3 = 0xC8,
    SOUND_ROLL_WATER = 0xC9,
    SOUND_PICKUP_PASS = 0xCB,
    SOUND_CAR_PASS_2 = 0xCC,
    SOUND_WHEEL_JAM_2 = 0xCE,
    SOUND_TRUCK_PASS = 0xD0,
    SOUND_TRUCK_ENGINE = 0xD1,
    SOUND_ROLL_GRASS = 0xDF,
    SOUND_ROLL_DIRT = 0xE1,
    SOUND_RACE_WON = 0xE2,
    SOUND_RACE_LOST_1 = 0xE3,
    SOUND_RACE_LOST_2 = 0xE4,
    SOUND_RACE_QUALIFIED = 0xE5,
    SOUND_NOTICE = 0xE6,                // something found, a cheat taken
    SOUND_WEAPON_GET_UNUSED = 0xE7,
    SOUND_SELECT_HANDS = 0xE8,          // SELECT: the next weapon picked
    SOUND_SELECT_ELECTRIC = 0xE9,       // cattle prod, tazer
    SOUND_SELECT_UNUSED = 0xEA,
    SOUND_SELECT_CLUB = 0xEB,           // and the rest
    SOUND_SELECT_CHAIN = 0xEC,          // nunchaku, chain
    SOUND_SELECT_HEAVY = 0xED,          // hammer, pipe wrench, banana
    SOUND_PICKUP_ENGINE = 0xEE,         // the ambulance has this one too
    SOUND_ENGINE_1_START = 0xF1,        // s_engine_sounds[1].start
    SOUND_GAME_OVER = 0x124,
    SOUND_RESISTED_1 = 0x12B,           // also one of a policewoman's shouts, as the next
    SOUND_MOST_WANTED_1 = 0x132,
    SOUND_SWING_HEAVY = 0x134,          // hammer, pipe wrench
    SOUND_SWING_SPIKED_CLUB = 0x135,
    SOUND_CRASH_1 = 0x136,              // the lightest; a bike struck
    SOUND_SKID = 0x137
};

// The priority of RR_soundPlay.
#define SOUND_PRIORITY_PLAYER (-1)          // what a player hears of himself, menus
#define SOUND_PRIORITY_OTHER 50             // the other racers
#define SOUND_PRIORITY_COP 100              // sirens and shouts

// The flags of MusStop; MusSetMasterVolume takes the same bits.
#define MUS_STOP_EFFECTS 0x1                // sound effects
#define MUS_STOP_SONGS 0x2                  // music

// StateVolume.level, index in Music.levels.
enum {
    MUSIC_LEVEL_RACE = 1,               // the option "In Game"
    MUSIC_LEVEL_MENU = 2,               // the option "Elsewhere", as the next
    MUSIC_LEVEL_INTRO = 3,
    MUSIC_LEVEL_OFF = 4,
    MUSIC_LEVEL_COUNT = 5               // 0 is unused
};

// ---------------------------------------------------------------- menus

// s_options_page.
enum {
    OPTIONS_PAGE_MAIN = 0,              // the main menu itself
    OPTIONS_PAGE_SETTINGS = 1,
    OPTIONS_PAGE_CREDITS = 2,
    OPTIONS_PAGE_CONTROLS = 4
};

// g_multi_page.
enum {
    MULTI_PAGE_GAME = 0,                // the kind of game
    MULTI_PAGE_RACE = 1,
    MULTI_PAGE_BIKES = 2
};

// s_multi_player_state.
enum {
    MULTI_PLAYER_OUT = 0,
    MULTI_PLAYER_PICKING = 1,           // a bike
    MULTI_PLAYER_READY = 2
};

// s_level_menu_page.
enum {
    LEVEL_MENU_PAGE_MAIN = 0,
    LEVEL_MENU_PAGE_SAVE = 1,
    LEVEL_MENU_PAGE_OVERWRITE = 2,
    LEVEL_MENU_PAGE_QUIT = 3
};

// s_shop_page.
enum {
    SHOP_PAGE_BIKES = 0,
    SHOP_PAGE_GANG = 1                  // the gang's words
};

// s_pause_page.
enum {
    PAUSE_PAGE_MAIN = 0,
    PAUSE_PAGE_QUIT = 1,
    PAUSE_PAGE_OPTIONS = 2,
    PAUSE_PAGE_CAMERA = 3
};

// s_setup_page.
enum {
    SETUP_PAGE_OPTIONS = 0,
    SETUP_PAGE_BIKE = 1
};

// s_reward_page.
enum {
    REWARD_PAGE_WORDS = 0,
    REWARD_PAGE_CODE = 1,
    REWARD_PAGE_CREDITS = 2
};

// s_setup_changed.
enum {
    SETUP_CHANGED_NO = 0,
    SETUP_CHANGED_CLAMP = 1,            // the settings stop at their ends
    SETUP_CHANGED_WRAP = 2              // or go round
};

// s_setup_skill, s_multi_skill ("Easiest Opponents" ...).
enum {
    SETUP_SKILL_EASIEST = 0,
    SETUP_SKILL_EASY = 1,
    SETUP_SKILL_AVERAGE = 2,
    SETUP_SKILL_TOUGHER = 3,
    SETUP_SKILL_TOUGHEST = 4
};

// s_setup_opponents ("A Few Opponents" ...).
enum {
    SETUP_OPPONENTS_FEW = 0,
    SETUP_OPPONENTS_SOME = 1,
    SETUP_OPPONENTS_LOTS = 2
};

// s_setup_cops, s_setup_traffic, s_setup_peds, s_multi_cops, s_multi_peds: none, then more and more
// ("No Cops", "A Few Cops", "Some Cops", "Too Many Cops").
enum {
    SETUP_AMOUNT_NONE = 0,
    SETUP_AMOUNT_FEW = 1,
    SETUP_AMOUNT_SOME = 2,
    SETUP_AMOUNT_LOTS = 3
};

// N64Polyset.texture.
#define TEXTURE_NONE 0xFFFF

#endif
