// Two small hooks (0x800743D0 - 0x800743F4), their own file; func_800743EC is state 35's post hook.
#include "common.h"

void RR_stateRequest(s32 state);

void func_800743D0(void) {
    RR_stateRequest(27);
}

void func_800743EC(void) {
}
