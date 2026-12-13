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
// A stall longer than the peer timeout is left to the native code. The peers last heard this PC when it
// sent its last pulse before the stall (this+0x2DC, which check_pulse already overwrote with the new send
// at 0x1A345, so the hook keeps the previous value). If that silence exceeds the timeout, the peers, which
// use the same timeout, have removed this PC. Shifting would then keep them here for good, because
// send_pulse broadcasts to every Party endpoint and the peers keep pulsing a PC they removed (game test
// 2026-12-13: the stalled PC waited for its removed peer until that peer left). The hook then marks every
// remote player as expired, so the native check removes them at once, as in vanilla. Marking is needed:
// the own pulse interval (4 s) makes this silence differ from each peer's own age by up to 4 s, so a peer
// that removed this PC could otherwise still look fresh here. A running offline check is left as it is;
// if it has expired too, the native code also removes the own player, as in vanilla.
namespace rf::multiplayer_stall_guard {
namespace {
std::uintptr_t net_base;
std::uintptr_t last_sys;
std::uint32_t last_call;
std::uint32_t last_sent;   // this+0x2DC as seen by the previous call: the last own pulse before a stall
multiplayer_event_log::Budget stall_log{32};

constexpr std::uintptr_t player_vtable_rva = 0x77c98;   // CrossplayNetLibPlayer vtable
constexpr std::uint32_t timeout_field = 0x26c;          // CrossplayNetLibSys::time_out
constexpr std::uint32_t last_send_field = 0x2dc;        // CrossplayNetLibSys::last_pulse_time (own send)

std::uint32_t read_u32(std::uintptr_t a) { std::uint32_t v; std::memcpy(&v, reinterpret_cast<const void*>(a), 4); return v; }
void write_u32(std::uintptr_t a, std::uint32_t v) { std::memcpy(reinterpret_cast<void*>(a), &v, 4); }
bool is_local(std::uintptr_t player) {
    // Mirrors check_pulse 0x1a547-0x1a55d: devirtualized flag test or virtual slot +4.
    const auto vtable = read_u32(player);
    if (vtable == net_base + player_vtable_rva) return (read_u32(player + 0x20) & 4) != 0;
    using IsLocal = int(__thiscall*)(std::uintptr_t);
    return reinterpret_cast<IsLocal>(read_u32(vtable + 4))(player) != 0;
}
void add_u32(std::uintptr_t a, std::uint32_t delta) { const auto v = read_u32(a) + delta; std::memcpy(reinterpret_cast<void*>(a), &v, 4); }

void gate(safetyhook::Context& context) {
    // EAX = allow_timeout flag (0 skips the checks natively), EBX = current tick, ESI = system.
    const std::uint32_t now = context.ebx;
    const bool seen = last_sys == context.esi;
    const std::uint32_t gap = now - last_call;
    const std::uint32_t sent_before = last_sent;
    last_sys = context.esi;
    last_call = now;
    last_sent = read_u32(context.esi + last_send_field);
    if (context.eax != 0 && seen && gap > stall_ms) {
        const auto sys = context.esi;
        const auto count = static_cast<std::uint32_t>(std::clamp(static_cast<std::int32_t>(read_u32(sys + 4)), 0, 8));
        const auto timeout = read_u32(sys + timeout_field);
        // Signed like the native comparison with multiplayer_tick_wrap.
        const auto silence = static_cast<std::int32_t>(now - sent_before);
        if (silence > static_cast<std::int32_t>(timeout)) {
            // Expired for the native '>' comparison, also with multiplayer_tick_wrap (signed elapsed).
            std::uint32_t expired = 0;
            for (std::uint32_t i = 0; i < count; ++i) {
                const auto player = read_u32(sys + 8 + 4 * i);
                if (!player || is_local(player)) continue;
                write_u32(player + 0xa0, now - timeout - 1);
                ++expired;
            }
            multiplayer_event_log::write(stall_log, "multiplayer_stall_guard",
                "local stall gap_ms=%u; no own pulse for %d ms exceeds the peer timeout %u ms, so peers removed this PC; %u peers expired",
                gap, silence, timeout, expired);
            context.eip = net_base + 0x1a36b;
            return;
        }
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
    last_sent = 0;
    stall_log.reset();
    // test eax,eax ; je 0x1a88a
    return {{"stall_guard_gate", 0x1a363, {0x85, 0xc0, 0x0f, 0x84, 0x1f, 0x05, 0x00, 0x00},
             HookKind::mid_hook, reinterpret_cast<void*>(gate)}};
}
}
