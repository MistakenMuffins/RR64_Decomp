// The in-race HUD (0x80030200 - 0x80034F0C): RR_hudReset and the one big RR_raceHudRender.
// Its rodata (0x4A10 - 0x4E50: "%.3ld", "Lap %ld", "Wrecked", "Catch up!", ... and the HUD's
// float constants) is all RR_raceHudRender's, so it stays a plain rodata piece for now.
#include "common.h"
#include "include_asm.h"

extern f32 g_hud_smooth[4];

void RR_hudReset(void) {
    g_hud_smooth[0] = g_hud_smooth[1] = g_hud_smooth[2] = g_hud_smooth[3] = 0.0f;
}

INCLUDE_ASM("asm/nonmatchings/hud", RR_raceHudRender);
