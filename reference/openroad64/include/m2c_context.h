/* Type context for m2c (tools/m2c_all.py). Plain C that pycparser can read:
 * no includes, no macros. Keep in step with the C++ headers as types firm up. */

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;
typedef short s16;
typedef int s32;
typedef float f32;
typedef double f64;

/* ---- Game state machine (docs/main-loop.md) ---- */
typedef struct StateDef {
    void (*enter)(void);  /* 0x00 after the state's loader */
    void (*exit)(void);   /* 0x04 */
    void (*tick)(void);   /* 0x08 main thread, after render */
    void (*render)(void); /* 0x0C render thread */
    void (*update)(void); /* 0x10 main thread: game logic */
    void (*post)(void);   /* 0x14 main thread: usually picks the next state */
} StateDef; /* size 0x18 */

extern StateDef g_state_table[58];
extern void (*g_state_loaders[58])(void);
extern s32 g_state;
extern s32 g_state_next;
extern s32 g_state_after_transition;
extern s32 g_state_frames;
extern s32 g_frame_count;
extern f32 g_clock;
extern f32 g_last_input_time;
extern f32 g_frame_dt;
extern f32 g_draw_distance;
extern s16 g_low_memory;
extern u16 g_controller_buttons[4];

void game_state_change(s32 from, s32 to);
void game_state_tick(void);
void game_frame(void);
