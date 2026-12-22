#pragma once
// OpenRoad64 addition: the main menu's words, drawn as text on panels.
//
// The original menu words are painted into the background art (with a painted
// yellow version over the selected one). mainMenuLabels() covers each painted
// word with a panel and draws the word on top in the game font, so every row
// (including the recomp's ONLINE / BIG GAME CO-OP) looks the same, the text can
// be any size, and the words can be translated.

#include "rr64/mem.hpp"
#include "rr64/types.hpp"

namespace rr64 {

inline constexpr Var<s32, 0x8009E128> g_main_menu_row{};    // selected row (0 THRASH .. 5 BIG GAME CO-OP)
inline constexpr Var<f32, 0x8009E1DC> g_main_menu_pulse{};  // 0..1, fades the selection in and out

// Draw all rows. scratch: 64 bytes of game memory to pass strings through.
void mainMenuLabels(u32 scratch);

}  // namespace rr64
