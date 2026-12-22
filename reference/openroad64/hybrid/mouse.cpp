// Mouse support for the hybrid build (an OpenRoad64 addition).
//   - openroad64_input_update(): called with player one's gamepad/keyboard
//     state each read; decides which input is active. Pressing a button or
//     moving a stick makes the gamepad active (cursor hidden, no hover);
//     moving or clicking the mouse makes the mouse active again.
//   - openroad64_mouse_buttons(): left click = A, right click = B (mouse active only);
//     the recomp's controller read ORs these in for player one outside races.
//   - rr64::port::mousePosition(): the pointer over the game picture.

#include <SDL3/SDL.h>

#include <atomic>
#include <cmath>
#include <cstdint>

#include "rr64/port/port.hpp"

namespace {

constexpr uint16_t N64_BUTTON_A = 0x8000;
constexpr uint16_t N64_BUTTON_B = 0x4000;
constexpr float GAME_ASPECT = 4.0f / 3.0f;
constexpr float STICK_ACTIVE = 0.5f;      // stick past this = using the gamepad
constexpr float MOUSE_MOVE_ACTIVE = 3.0f; // pointer moved this many window pixels = using the mouse

std::atomic<bool> s_mouse_active{false};
float s_last_x = -1.0f;
float s_last_y = -1.0f;

}  // namespace

extern "C" void openroad64_input_update(uint16_t pad_buttons, float stick_x, float stick_y) {
    float mx = 0.0f;
    float my = 0.0f;
    const SDL_MouseButtonFlags held = SDL_GetMouseState(&mx, &my);
    const bool moved = s_last_x >= 0.0f &&
                       (std::fabs(mx - s_last_x) >= MOUSE_MOVE_ACTIVE || std::fabs(my - s_last_y) >= MOUSE_MOVE_ACTIVE);
    if (moved || s_last_x < 0.0f) {
        s_last_x = mx;
        s_last_y = my;
    }
    const bool clicked = SDL_GetMouseFocus() != nullptr && (held & (SDL_BUTTON_LMASK | SDL_BUTTON_RMASK)) != 0;
    if (moved || clicked) {
        s_mouse_active = true;
    } else if (pad_buttons != 0 || std::fabs(stick_x) > STICK_ACTIVE || std::fabs(stick_y) > STICK_ACTIVE) {
        s_mouse_active = false;
    }
}

extern "C" bool openroad64_mouse_active() {
    return s_mouse_active;
}

extern "C" uint16_t openroad64_mouse_buttons() {
    if (!s_mouse_active || SDL_GetMouseFocus() == nullptr) {
        return 0;
    }
    const SDL_MouseButtonFlags held = SDL_GetMouseState(nullptr, nullptr);
    uint16_t buttons = 0;
    if (held & SDL_BUTTON_LMASK) {
        buttons |= N64_BUTTON_A;
    }
    if (held & SDL_BUTTON_RMASK) {
        buttons |= N64_BUTTON_B;
    }
    return buttons;
}

namespace rr64::port {

bool mousePosition(f32& x, f32& y) {
    if (!s_mouse_active) {
        return false;
    }
    SDL_Window* window = SDL_GetMouseFocus();
    if (window == nullptr) {
        return false;
    }
    int w = 0;
    int h = 0;
    SDL_GetWindowSize(window, &w, &h);
    if (w <= 0 || h <= 0) {
        return false;
    }
    float mx = 0.0f;
    float my = 0.0f;
    SDL_GetMouseState(&mx, &my);
    // The game picture is 4:3, centred, with bars on the long sides.
    float pw = static_cast<float>(w);
    float ph = static_cast<float>(h);
    if (pw / ph > GAME_ASPECT) {
        pw = ph * GAME_ASPECT;
    } else {
        ph = pw / GAME_ASPECT;
    }
    x = (mx - (static_cast<float>(w) - pw) * 0.5f) / pw;
    y = (my - (static_cast<float>(h) - ph) * 0.5f) / ph;
    return true;
}

}  // namespace rr64::port
