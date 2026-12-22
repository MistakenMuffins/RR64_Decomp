#pragma once

// Hybrid build: OpenRoad64 C++ running inside RoadRash64Recompiled.
// Used only by hybrid/*.cpp.

#include <cstdint>

#include "recomp.h"

namespace rr64::hybrid {

// Makes rdram/ctx current for C++ called from recompiled code; restores the
// previous ones on exit (swapped functions can nest through guest calls).
class Entry {
public:
    Entry(uint8_t* rdram, recomp_context* ctx);
    ~Entry();
    Entry(const Entry&) = delete;
    Entry& operator=(const Entry&) = delete;

private:
    uint8_t* prev_rdram_;
    recomp_context* prev_ctx_;
};

recomp_context* current_ctx();

// Argument i of the swapped function as a raw 32-bit word: 0-3 from a0-a3,
// 4 and up from the caller's stack (sp + 0x10 + 4 * (i - 4)). Narrow types
// are the low bits of the word (what the original's lh/lhu read).
uint32_t arg_word(recomp_context* ctx, int i);

inline int32_t arg_s32(recomp_context* ctx, int i) { return static_cast<int32_t>(arg_word(ctx, i)); }
inline uint32_t arg_u32(recomp_context* ctx, int i) { return arg_word(ctx, i); }
inline int16_t arg_s16(recomp_context* ctx, int i) { return static_cast<int16_t>(arg_word(ctx, i)); }
inline uint16_t arg_u16(recomp_context* ctx, int i) { return static_cast<uint16_t>(arg_word(ctx, i)); }
// A float passed in an integer register or on the stack (not f12/f14).
inline float arg_f32(recomp_context* ctx, int i) {
    const uint32_t w = arg_word(ctx, i);
    float f;
    static_assert(sizeof f == sizeof w);
    __builtin_memcpy(&f, &w, sizeof f);
    return f;
}
inline float arg_f12(recomp_context* ctx) { return ctx->f12.fl; }
inline float arg_f14(recomp_context* ctx) { return ctx->f14.fl; }

// Return values: integers sign-extended into v0, floats in f0.
inline void ret_u32(recomp_context* ctx, uint32_t v) {
    ctx->r2 = static_cast<gpr>(static_cast<int64_t>(static_cast<int32_t>(v)));
}
inline void ret_f32(recomp_context* ctx, float v) { ctx->f0.fl = v; }

} // namespace rr64::hybrid

// One replaced function. The recompiled original's first statement becomes
// a call to this, followed by `return;` (see tools/rr.py test).
#define OPENROAD64_SWAP(addr_hex) \
    extern "C" void openroad64_swap_##addr_hex(uint8_t* rdram, recomp_context* ctx)
