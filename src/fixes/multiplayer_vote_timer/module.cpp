#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include "../exe_operand.hpp"
#include <windows.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")
#include <cstring>

// DropControl's 90 s vote timeout (EE 2024 EXE) compares "now > start + 90000" and
// "start + 90000 - now == 0" with timeGetTime values. A vote started less than 90 s before the 32-bit
// rollover (every 49.7 days of uptime) therefore expires at once and forces an early majority decision.
// A start tick of 0 also doubles as "no vote running". These hooks use the unsigned elapsed time at the
// three comparison sites and store a start tick of 0 as 0xffffffff. Local: only this PC's timer decisions
// change. The countdown shown in MPDropWin (0x55b0b6, 0x55a5ef) still uses the native formula; near the
// rollover only its display can be missing.
namespace rf::multiplayer_vote_timer {
namespace {
constexpr std::uint32_t vote_start_rva = 0xaae3d4;   // drop_control.vote_start_time (VA 0xeae3d4)
std::uintptr_t image_base;
multiplayer_event_log::Budget timer_log{16};

std::uint32_t start_tick() {
    std::uint32_t v;
    std::memcpy(&v, reinterpret_cast<const void*>(image_base + vote_start_rva), 4);
    return v;
}
std::uint32_t now_tick() { return static_cast<std::uint32_t>(timeGetTime()); }

// Logs only when the native comparisons ("now > start + 90000" or "start + 90000 - now == 0", both in
// 32-bit arithmetic) would decide otherwise, which happens only around the timeGetTime rollover. Native
// code reads timeGetTime once per comparison; one reading here can differ only at the exact millisecond.
bool decide(const char* site, std::uint32_t now, std::uint32_t start) {
    const bool fixed = expired(now, start);
    const std::uint32_t end = start + vote_ms;
    const bool native = now > end || end - now == 0;
    if (start != 0 && fixed != native)
        multiplayer_event_log::write(timer_log, "multiplayer_vote_timer", "%s: wrap-safe result %s differs from native (now=%u start=%u)",
                                     site, fixed ? "expired" : "running", now, start);
    return fixed;
}
void check_vote_time_out(safetyhook::Context& context) {
    // Replaces mov esi,[timeGetTime]; call esi and both comparisons (0x558a4b-0x558a73).
    context.eip = image_base + (decide("check_vote_time_out", now_tick(), start_tick()) ? 0x558a79 : 0x558b37);
}
void is_vote_timed_out(safetyhook::Context& context) {
    context.eip = image_base + (decide("is_vote_timed_out", now_tick(), start_tick()) ? 0x558c09 : 0x558c12);
}
void get_vote_time_remaining(safetyhook::Context& context) {
    const auto now = now_tick(), start = start_tick();
    if (expired(now, start)) { context.eip = image_base + 0x558b99; return; }   // xor eax,eax ; ret
    context.eax = remaining(now, start);
    context.eip = image_base + 0x558bc6;                                         // ret
}
void store_start(safetyhook::Context& context) {
    // 0 means "no vote". Store 0xffffffff instead: the timer then runs at most 1 ms longer and, unlike
    // 1, cannot look already expired while timeGetTime still returns 0. The native store follows.
    if (context.eax == 0) {
        context.eax = 0xffffffffu;
        multiplayer_event_log::write(timer_log, "multiplayer_vote_timer", "vote start tick 0 stored as 0xffffffff");
    }
}
}

bool expired(std::uint32_t now, std::uint32_t start) { return now - start >= vote_ms; }
std::uint32_t remaining(std::uint32_t now, std::uint32_t start) {
    return expired(now, start) ? 0 : vote_ms - (now - start);
}

ModuleCheck check(const BuildIdentity& identity) {
    return is_ee2024(identity) ? ModuleCheck{Status::ok, "Wrap-safe drop vote timeout"}
                              : ModuleCheck{Status::unsupported_build, "Unsupported drop vote build"};
}
std::vector<HookRequest> hooks(const BuildIdentity&) {
    return hooks_at(reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)));
}
std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    image_base = base;
    timer_log.reset();
    // The operands are the timeGetTime import slot (VA 0xac5460) and vote_start_time (VA 0xeae3d4),
    // both relocated with the EXE.
    constexpr std::uint32_t time_import = 0xac5460, vote_start = 0xeae3d4;
    return {
        {"vote_timer_check", 0x558a4b, exe_operand::with_address({0x8b, 0x35, 0, 0, 0, 0, 0xff, 0xd6}, 2, base, time_import), HookKind::mid_hook,
         reinterpret_cast<void*>(check_vote_time_out)},
        {"vote_timer_is_timed_out", 0x558bdd, exe_operand::with_address({0xff, 0x15, 0, 0, 0, 0}, 2, base, time_import), HookKind::mid_hook,
         reinterpret_cast<void*>(is_vote_timed_out)},
        {"vote_timer_remaining", 0x558b9c, exe_operand::with_address({0xff, 0x15, 0, 0, 0, 0}, 2, base, time_import), HookKind::mid_hook,
         reinterpret_cast<void*>(get_vote_time_remaining)},
        {"vote_timer_start", 0x558ca2, exe_operand::with_address({0xa3, 0, 0, 0, 0}, 1, base, vote_start), HookKind::mid_hook,
         reinterpret_cast<void*>(store_start)},
    };
}
}
