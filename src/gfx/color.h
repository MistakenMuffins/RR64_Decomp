#ifndef COLOR_H
#define COLOR_H

// The env and prim colours (color.c).
#include "common.h"

extern u16 g_geom_lighting;     // the lighting bit of the geometry mode a frame starts with

void RR_envColorSet(u8 *color);
void RR_envColorWhite(void);
void RR_envColorBlack(void);
void RR_primColorClear(void);

#endif
