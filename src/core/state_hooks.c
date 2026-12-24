// Two small functions (0x800743D0 - 0x800743F4), their own file.
#include "common.h"

void RR_stateRequest(s32 state);

void RR_multiLoadRequest(void) {
    RR_stateRequest(GAME_STATE_MULTI_LOAD);
}

void RR_multiSetupPost(void) {
}
