#include "module.hpp"
#include "../multiplayer_event_log.hpp"
#include <windows.h>
#include <bit>
#include <cstring>

// CrossplayNetLibSys::check_pulse (EE 2024 NetLib, RVA 0x1a2e0) starts a local offline check
// whenever the game waits more than one second for another player. Vanilla ends that check only
// when WinINet InternetGetConnectedState reports a connection. If WinINet reports "offline" while
// the Party connection works (Windows proxy/VPN setups, Wine/Proton without a visible gateway),
// the PC removes its own player 15 s later. This fix also accepts a pulse received from any
// remote player since the check started as proof of connectivity. A real local disconnect stops
// all remote pulses, so the intended self-removal after 15 s is preserved.
namespace rf::multiplayer_offline_check {
namespace {
std::uintptr_t net_base;

constexpr std::uintptr_t player_vtable_rva = 0x77c98; // CrossplayNetLibPlayer vtable
constexpr std::uintptr_t success_rva = 0x1a3d2;       // native "connected" branch
constexpr std::uintptr_t failure_rva = 0x1a3ef;       // native "offline" branch
constexpr unsigned max_players = 8;
multiplayer_event_log::Budget offline_log{32};

std::uint32_t read_u32(std::uintptr_t address) {
    std::uint32_t value;
    std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
    return value;
}

bool is_local(std::uintptr_t player) {
    // Mirrors check_pulse 0x1a547-0x1a55d: devirtualized flag test or virtual slot +4.
    const auto vtable = read_u32(player);
    if (vtable == net_base + player_vtable_rva) return (read_u32(player + 0x20) & 4) != 0;
    using IsLocal = int(__thiscall*)(std::uintptr_t);
    return reinterpret_cast<IsLocal>(read_u32(vtable + 4))(player) != 0;
}

bool remote_pulse_since(std::uintptr_t sys, std::uint32_t now) {
    const auto start = read_u32(sys + 0x344);              // offline check start tick
    const auto count = std::bit_cast<std::int32_t>(read_u32(sys + 4));
    if (count <= 0 || count > static_cast<std::int32_t>(max_players)) return false;
    for (std::int32_t i = 0; i < count; ++i) {
        const auto player = read_u32(sys + 8 + 4 * static_cast<std::uint32_t>(i));
        if (!player || is_local(player)) continue;          // own pulse arrives by loopback
        const auto last = read_u32(player + 0xa0);          // last received pulse tick
        // set_allow_timeout seeds last_pulse in the future as grace; that is not a received pulse.
        if (std::bit_cast<std::int32_t>(last - start) >= 0 && std::bit_cast<std::int32_t>(now - last) >= 0)
            return true;
    }
    return false;
}

void accept_remote_pulse(safetyhook::Context& context) {
    // EAX = InternetGetConnectedState result, ESI = CrossplayNetLibSys, EBX = current tick.
    // Keep EDI = WinINet result so the native log line still reports the real WinINet outcome.
    context.edi = context.eax;
    const bool connected = context.eax != 0 || remote_pulse_since(context.esi, context.ebx);
    if (context.eax == 0 && connected)
        multiplayer_event_log::write(offline_log, "multiplayer_offline_check",
                                     "WinINet reports offline; a remote pulse since the check started %u ms ago ends the offline check",
                                     context.ebx - read_u32(context.esi + 0x344));
    context.eip = net_base + (connected ? success_rva : failure_rva);
}
}

bool supported(const BuildIdentity& identity) {
    return is_ee2024_net(identity);
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    net_base = base;
    offline_log.reset();
    return {
        // mov edi,eax; test edi,edi; je 0x1a3ef
        {"offline_check_remote_pulse", 0x1a3cc,
         {0x8b, 0xf8, 0x85, 0xff, 0x74, 0x1d},
         HookKind::mid_hook, reinterpret_cast<void*>(accept_remote_pulse)}
    };
}
}
