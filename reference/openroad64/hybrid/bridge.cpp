// Hybrid build: connects OpenRoad64's game memory, call() and platform layer
// to RoadRash64Recompiled's runtime.

#include "bridge.hpp"

#include <cstdio>
#include <cstdlib>

#include "rr64/call.hpp"
#include "rr64/mem.hpp"
#include "rr64/port/port.hpp"

extern "C" {
void osGetCount_recomp(uint8_t* rdram, recomp_context* ctx);
void osViBlack_recomp(uint8_t* rdram, recomp_context* ctx);
void osSendMesg_recomp(uint8_t* rdram, recomp_context* ctx);
void osRecvMesg_recomp(uint8_t* rdram, recomp_context* ctx);
}

namespace rr64::mem {
u8* ram = nullptr;
}

namespace rr64::hybrid {

namespace {
thread_local recomp_context* t_ctx = nullptr;

gpr sign_extend(u32 v) {
    return static_cast<gpr>(static_cast<int64_t>(static_cast<int32_t>(v)));
}

recomp_context* ctx_or_die() {
    if (t_ctx == nullptr) {
        std::fprintf(stderr, "[OpenRoad64] game code called outside a swapped function\n");
        std::abort();
    }
    return t_ctx;
}

void run(recomp_func_t* fn, GuestCall& c) {
    recomp_context* ctx = ctx_or_die();
    ctx->r4 = sign_extend(c.a[0]);
    ctx->r5 = sign_extend(c.a[1]);
    ctx->r6 = sign_extend(c.a[2]);
    ctx->r7 = sign_extend(c.a[3]);
    ctx->f12.fl = c.f12;
    ctx->f14.fl = c.f14;

    // Outgoing argument area, as the original caller builds it: 16 bytes of
    // home space for a0-a3, then arguments 5 and up. Kept 8-byte aligned.
    const gpr saved_sp = ctx->r29;
    const u32 frame = (0x10u + 4u * static_cast<u32>(c.stack_count) + 7u) & ~7u;
    ctx->r29 = sign_extend(static_cast<u32>(saved_sp) - frame);
    for (int i = 0; i < c.stack_count; ++i) {
        mem::at<u32>(static_cast<u32>(ctx->r29) + 0x10u + 4u * static_cast<u32>(i)) = c.stack[i];
    }

    fn(mem::ram, ctx);

    ctx->r29 = saved_sp;
    c.v0 = static_cast<u32>(ctx->r2);
    c.f0 = ctx->f0.fl;
}
} // namespace

Entry::Entry(uint8_t* rdram, recomp_context* ctx) : prev_rdram_(mem::ram), prev_ctx_(t_ctx) {
    mem::ram = rdram;
    t_ctx = ctx;
}

Entry::~Entry() {
    t_ctx = prev_ctx_;
    if (prev_rdram_ != nullptr) {
        mem::ram = prev_rdram_;
    }
}

recomp_context* current_ctx() {
    return ctx_or_die();
}

uint32_t arg_word(recomp_context* ctx, int i) {
    switch (i) {
    case 0: return static_cast<uint32_t>(ctx->r4);
    case 1: return static_cast<uint32_t>(ctx->r5);
    case 2: return static_cast<uint32_t>(ctx->r6);
    case 3: return static_cast<uint32_t>(ctx->r7);
    default:
        return mem::at<u32>(static_cast<u32>(ctx->r29) + 0x10u + 4u * static_cast<u32>(i - 4));
    }
}

} // namespace rr64::hybrid

extern "C" {
void rr64_hud_label_begin(unsigned char* rdram, unsigned record);
void rr64_hud_label_end(unsigned char* rdram);
void rr64_hud_widgets_clear(unsigned char* rdram);
void rr64_intro_skip(unsigned char* rdram);
}

namespace rr64 {

void call_raw(u32 addr, GuestCall& c) {
    recomp_func_t* fn = get_function(static_cast<int32_t>(addr));
    if (fn == nullptr) {
        std::fprintf(stderr, "[OpenRoad64] no function at 0x%08X\n", addr);
        std::abort();
    }
    hybrid::run(fn, c);
}

namespace port {

u32 cpu_count() {
    GuestCall c;
    hybrid::run(osGetCount_recomp, c);
    return c.v0;
}

void video_set_black(bool black) {
    GuestCall c;
    c.a[0] = black ? 1u : 0u;
    hybrid::run(osViBlack_recomp, c);
}

void render_step() {
    // osSendMesg(&render_queue, 0, OS_MESG_BLOCK); osRecvMesg(&done_queue, NULL, OS_MESG_BLOCK);
    GuestCall send;
    send.a[0] = 0x800B07B8u;
    send.a[1] = 0;
    send.a[2] = 1;
    hybrid::run(osSendMesg_recomp, send);

    GuestCall recv;
    recv.a[0] = 0x800B07F0u;
    recv.a[1] = 0;
    recv.a[2] = 1;
    hybrid::run(osRecvMesg_recomp, recv);
}

void render_wait() {
    GuestCall c;
    c.a[0] = 0x800B07B8u;
    c.a[1] = 0;
    c.a[2] = 1;  // OS_MESG_BLOCK
    hybrid::run(osRecvMesg_recomp, c);
}

void render_done() {
    GuestCall c;
    c.a[0] = 0x800B07F0u;
    c.a[1] = 0;
    c.a[2] = 0;  // OS_MESG_NOBLOCK
    hybrid::run(osSendMesg_recomp, c);
}

void hud_label_begin(u32 label) { rr64_hud_label_begin(mem::ram, label); }
void introPageSkip() { rr64_intro_skip(mem::ram); }
void hud_label_end() { rr64_hud_label_end(mem::ram); }
void hud_labels_clear() { rr64_hud_widgets_clear(mem::ram); }

} // namespace port
} // namespace rr64
