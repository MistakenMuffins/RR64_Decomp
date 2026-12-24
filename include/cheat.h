#ifndef CHEAT_H
#define CHEAT_H

// The button codes (cheat.c).
#include "common.h"
#include "menu.h"

extern u8 g_cheat_codes[CHEAT_COUNT][8];   // the codes, a bit a press

void RR_roadObjectDefsLoad(void);
void RR_cheatInput(void);
void RR_cheatCodeToText(u8 *code, u8 *text);

#endif
