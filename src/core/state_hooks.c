// The multiplayer set-up: who plays, and two small functions (0x800743D0 - 0x800743F4).
#include "common.h"
#include "core/state.h"
#include "core/state_hooks.h"

s32 g_multi_bikes_shown[4] = {-1, -1, -1, -1};
static s32 s_unused_800A74D0[4] = {0, 0, 0, 0};
s32 g_multi_playing[4] = {1, 0, 0, 0};
char g_player_names[4][12] = {"Player 1", "Player 2", "Player 3", "Player 4"};
u16 g_pad_playing[4] = {0, 0, 0, 0};
static s32 s_unused_800A7528[4] = {15, 120, 155, 185};

void RR_multiLoadRequest(void) {
    RR_stateRequest(GAME_STATE_MULTI_LOAD);
}

// Nothing left to do after a frame of the multiplayer set-up.
void RR_multiSetupPost(void) {
}
