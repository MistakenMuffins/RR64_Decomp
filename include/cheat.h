#ifndef CHEAT_H
#define CHEAT_H

// The button codes (cheat.c).
#include "common.h"
#include "menu.h"

extern u8 D_800A7750[CHEAT_COUNT][8];   // the codes, a bit a press

void func_8007D8D0(void);
void func_8007D970(void);
void func_8007DB5C(u8 *code, u8 *text);

#endif
