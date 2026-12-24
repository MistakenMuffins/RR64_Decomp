#ifndef COLOR_H
#define COLOR_H

// The env and prim colours (color.c).
#include "common.h"

void RR_envColorSet(u8 *c);
void RR_envColorWhite(void);
void RR_envColorBlack(void);
void RR_primColorClear(void);

#endif
