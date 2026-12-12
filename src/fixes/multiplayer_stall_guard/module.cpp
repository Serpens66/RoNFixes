#include "module.hpp"
#include <cstring>

// NetDaemon::process_all (EXE 0x551300) runs the NetLib process loop, and with it check_pulse, before
// Crossplay Tick delivers the Party messages that arrived meanwhile. After a stall of the game thread
// (autosave, disk, device reset, an unpumped load section) check_pulse therefore judges peers by pulse
// times from before the stall and can remove all of them, although their pulses are already queued.
// This hook at the timeout gate of check_pulse (net 0x1a363) skips the peer and offline checks for the
// first call after a gap longer than stall_ms; Tick delivers the queued pulses right after it. A
// running offline check restarts, because a local stall says nothing about the connection. Peers that
// really went silent are still removed one call later.
namespace rf::multiplayer_stall_guard {
namespace {
std::uintptr_t net_base;
std::uintptr_t last_sys;
std::uint32_t last_call;

void gate(safetyhook::Context& context) {
    // EAX = allow_timeout flag (0 skips the checks natively), EBX = current tick, ESI = system.
    const std::uint32_t now = context.ebx;
    const bool seen = last_sys == context.esi;
    const std::uint32_t gap = now - last_call;
    last_sys = context.esi;
    last_call = now;
    if (context.eax != 0 && seen && gap > stall_ms) {
        std::uint8_t active;
        std::memcpy(&active, reinterpret_cast<const void*>(context.esi + 0x340), sizeof active);
        if (active) std::memcpy(reinterpret_cast<void*>(context.esi + 0x344), &now, sizeof now);
        context.eip = net_base + 0x1a88a;   // native "timeouts disabled" exit
        return;
    }
    context.eip = net_base + (context.eax != 0 ? 0x1a36b : 0x1a88a);
}
}

bool supported(const BuildIdentity& identity) { return is_ee2024_net(identity); }

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    net_base = base;
    last_sys = 0;
    last_call = 0;
    // test eax,eax ; je 0x1a88a
    return {{"stall_guard_gate", 0x1a363, {0x85, 0xc0, 0x0f, 0x84, 0x1f, 0x05, 0x00, 0x00},
             HookKind::mid_hook, reinterpret_cast<void*>(gate)}};
}
}
