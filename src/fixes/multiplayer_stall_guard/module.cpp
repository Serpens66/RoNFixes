#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <atomic>
#include <cstring>

// NetDaemon::process_all (EXE 0x551300) calls NetDaemon::process in a loop, once per received message,
// and each call runs check_pulse first; only after the loop does Crossplay Tick deliver the Party
// messages that arrived meanwhile. After a stall of the game thread (autosave, disk, device reset, an
// unpumped load section) every check_pulse of that loop judges peers by pulse times from before the
// stall and can remove all of them, although their pulses are already queued.
// Old remote pulses can look fresh for up to one send period after this PC's own silence
// exceeds the timeout. Waiting for peers that already removed us was observed on 2026-12-13.
// Compensate only within a continuous interval and preserve fresh pulses and loading grace.
namespace rf::multiplayer_stall_guard {
namespace {
std::uintptr_t net_base;
// A close, construction or setter can occur between checks even at the same address.
std::atomic<std::uint32_t> interval{};
void reset_interval(safetyhook::Context&) { ++interval; }
struct Sample {
    std::uintptr_t system;
    std::uint32_t generation, tick, sent, timeout;
};
thread_local Sample previous{};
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
    const auto sys = context.esi;
    context.eip = net_base + (context.eax ? 0x1a36b : 0x1a88a);
    if (!context.eax) {
        previous = {};
        return;
    }
    const auto generation = interval.load();
    const auto timeout = read_u32(sys + timeout_field);
    const auto before = previous;
    previous = {sys, generation, now, read_u32(sys + last_send_field), timeout};
    const auto gap = now - before.tick;
    if (before.system != sys || before.generation != generation || timeout != before.timeout ||
        !timeout || gap <= stall_ms || gap > INT32_MAX || timeout > INT32_MAX) return;

    // check_pulse already updated the own send tick at 0x1a345. Compare against
    // the old sample. Unsigned subtraction keeps a single tick rollover valid.
    const auto silence = now - before.sent;
    if (silence < gap || silence > INT32_MAX) return;
    // Vanilla uses signed JLE at 0x1a515. A negative count is not eight live slots.
    const auto count = read_u32(sys + 4);
    if (!count || count > 8) return;
    const bool expired = silence > timeout;
    std::uint32_t changed = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto player = read_u32(sys + 8 + 4 * i);
        if (!player) continue;
        const auto pulse = read_u32(player + 0xa0);
        // Includes loopback, a pulse during the gap and the +20 s native grace.
        if (before.tick - pulse > INT32_MAX) continue;
        if (expired && is_local(player)) continue;
        write_u32(player + 0xa0, expired ? now - timeout - 1 : pulse + gap);
        ++changed;
    }
    if (expired) {
        multiplayer_event_log::write(stall_log, "multiplayer_stall_guard",
            "local stall gap_ms=%u; own silence %u ms exceeds the peer timeout %u ms; %u stale peers marked expired",
            gap, silence, timeout, changed);
        return;
    }
    std::uint8_t offline_active;
    std::memcpy(&offline_active, reinterpret_cast<const void*>(sys + 0x340), 1);
    const bool shift_offline = offline_active && before.tick - read_u32(sys + 0x344) <= INT32_MAX;
    if (shift_offline) add_u32(sys + 0x344, gap);
    multiplayer_event_log::write(stall_log, "multiplayer_stall_guard", "local stall gap_ms=%u; moved %u last pulses%s",
                                 gap, changed, shift_offline ? " and the running offline check" : "");
}
}

bool supported(const BuildIdentity& identity) { return is_ee2024_net(identity); }

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    net_base = base;
    ++interval;
    stall_log.reset();
    // test eax,eax ; je 0x1a88a
    return {{"stall_guard_gate", 0x1a363, {0x85, 0xc0, 0x0f, 0x84, 0x1f, 0x05, 0x00, 0x00},
             HookKind::mid_hook, reinterpret_cast<void*>(gate)},
            {"stall_timeout_setting", 0x1bc20, {0x55,0x8b,0xec,0x6a,0xff},
             HookKind::mid_hook, reinterpret_cast<void*>(reset_interval)},
            {"stall_system_close", 0x155f0, {0x55,0x8b,0xec,0x6a,0xff},
             HookKind::mid_hook, reinterpret_cast<void*>(reset_interval)},
            // cache_replay owns the entry. rejoin_window resumes exactly here.
            {"stall_system_init", 0x14fc5, {0xc7,0x87,0x70,0x02,0,0,0,0,0,0},
             HookKind::mid_hook, reinterpret_cast<void*>(reset_interval)}};
}
}
