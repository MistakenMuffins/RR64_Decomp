// Entry points for OpenRoad64 code that RoadRash64Recompiled calls from its own
// hooks (not function swaps). Declared extern "C" at file scope so the recomp's
// sources can call them.

#include "bridge.hpp"
#include "rr64/game/main_menu.hpp"

// Called from the main menu's draw (orig 0x80023860), where the recomp draws its
// ONLINE / BIG GAME CO-OP rows: draws every row instead.
extern "C" void openroad64_main_menu_draw(uint8_t* rdram, recomp_context* ctx) {
    rr64::hybrid::Entry entry(rdram, ctx);
    // Strings go through the game's stack, below the current frame (unused here).
    const uint32_t scratch = static_cast<uint32_t>(ctx->r29) - 0x100;
    rr64::mainMenuLabels(scratch);
}
