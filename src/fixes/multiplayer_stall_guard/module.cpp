#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <algorithm>
#include <cstring>

// NetDaemon::process_all (EXE 0x551300) calls NetDaemon::process in a loop, once per received message,
// and each call runs check_pulse first; only after the loop does Crossplay Tick deliver the Party
// messages that arrived meanwhile. After a stall of the game thread (autosave, disk, device reset, an
// unpumped load section) every check_pulse of that loop judges peers by pulse times from before the
// stall and can remove all of them, although their pulses are already queued.
// This hook at the timeout gate of check_pulse (net 0x1a363) treats a gap of more than stall_ms since
// the previous call as a local stall and removes its duration from the clock instead: every player's
// last pulse and the start of a running offline check move forward by the gap. Peers keep the age they
// had before the stall, so peers that really went silent are still removed at their native deadline,
// and a running offline check keeps its progress.
namespace rf::multiplayer_stall_guard {
namespace {
std::uintptr_t net_base;
std::uintptr_t last_sys;
std::uint32_t last_call;
multiplayer_event_log::Budget stall_log{32};

std::uint32_t read_u32(std::uintptr_t a) { std::uint32_t v; std::memcpy(&v, reinterpret_cast<const void*>(a), 4); return v; }
void add_u32(std::uintptr_t a, std::uint32_t delta) { const auto v = read_u32(a) + delta; std::memcpy(reinterpret_cast<void*>(a), &v, 4); }

void gate(safetyhook::Context& context) {
    // EAX = allow_timeout flag (0 skips the checks natively), EBX = current tick, ESI = system.
    const std::uint32_t now = context.ebx;
    const bool seen = last_sys == context.esi;
    const std::uint32_t gap = now - last_call;
    last_sys = context.esi;
    last_call = now;
    if (context.eax != 0 && seen && gap > stall_ms) {
        const auto sys = context.esi;
        const auto count = static_cast<std::uint32_t>(std::clamp(static_cast<std::int32_t>(read_u32(sys + 4)), 0, 8));
        std::uint32_t shifted = 0;
        for (std::uint32_t i = 0; i < count; ++i)
            if (const auto player = read_u32(sys + 8 + 4 * i)) { add_u32(player + 0xa0, gap); ++shifted; }   // last pulse
        std::uint8_t offline_active;
        std::memcpy(&offline_active, reinterpret_cast<const void*>(sys + 0x340), 1);
        if (offline_active) add_u32(sys + 0x344, gap);                                       // offline check start
        multiplayer_event_log::write(stall_log, "multiplayer_stall_guard", "local stall gap_ms=%u; moved %u last pulses%s",
                                     gap, shifted, offline_active ? " and the running offline check" : "");
    }
    context.eip = net_base + (context.eax != 0 ? 0x1a36b : 0x1a88a);
}
}

bool supported(const BuildIdentity& identity) { return is_ee2024_net(identity); }

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    net_base = base;
    last_sys = 0;
    last_call = 0;
    stall_log.reset();
    // test eax,eax ; je 0x1a88a
    return {{"stall_guard_gate", 0x1a363, {0x85, 0xc0, 0x0f, 0x84, 0x1f, 0x05, 0x00, 0x00},
             HookKind::mid_hook, reinterpret_cast<void*>(gate)}};
}
}
