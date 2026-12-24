#ifndef HUD_H
#define HUD_H

// What is drawn over the race (hud.c).
#include "common.h"

void RR_hudReset(void);
void RR_raceHudRender(s32 parts);   // parts: HUD_PART_ bits

#endif
