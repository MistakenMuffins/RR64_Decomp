#pragma once

// Boot intro: publisher/developer logos, legal text, Expansion Pak notice,
// then the title screen. Drawn by state 1's render hook.

#include "rr64/game/draw.hpp"
#include "rr64/mem.hpp"
#include "rr64/types.hpp"

namespace rr64 {

// ---- Data ------------------------------------------------------------------

inline constexpr Var<u32, 0x800D6870> g_ui_sprites{};       // sprite bank (game address)
inline constexpr Var<u16, 0x8009F250> g_intro_skip{};       // set when Start skips the intro
inline constexpr Var<s32, 0x8009E2C0> g_title_frames{};     // frames spent on the title page
inline constexpr Var<u16, 0x800A4F28> g_low_memory{};       // 1 = no Expansion Pak (4 MB)
inline constexpr Var<s32, 0x800B0808> g_screen_width{};
inline constexpr Var<s32, 0x800B080C> g_screen_height{};
inline constexpr Array<u32, 0x8009E268, 17> g_legal_text{}; // char* lines, 0-terminated

// Game addresses of colours and strings, passed to the draw calls.
inline constexpr u32 INTRO_LEGAL_BG_COLOR = 0x8009E12C;  // f32 RGBA: black
inline constexpr u32 INTRO_TEXT_COLOR = 0x8009E1FC;     // u8 RGBA: white
inline constexpr u32 STR_PAK_SUPPORTED = 0x80001638;   // "Expansion Pak Supported"
inline constexpr u32 STR_PAK_NOT_DETECTED = 0x80001650; // "Expansion Pak Not Detected"
inline constexpr u32 STR_PAK_ENHANCED = 0x8000166C;    // "Expansion Pak Enhanced"

// ---- Translated ----------------------------------------------------------------

void intro_render();
void state_advance();

} // namespace rr64
