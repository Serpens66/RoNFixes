#include "module.hpp"
#include <windows.h>
#include <bit>
#include <cstring>

namespace rf::multiplayer_tick_wrap {
namespace {
std::uintptr_t net_base;

std::uint32_t read_tick(std::uintptr_t address) {
    std::uint32_t value;
    std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
    return value;
}

void check_send_interval(safetyhook::Context& context) {
    const std::uint32_t now = context.eax;
    const auto elapsed = now - read_tick(context.esi + 0x2dc);
    // Keep the native tick in EBX and its frame slot for the send and timeout paths.
    context.ebx = now;
    std::memcpy(reinterpret_cast<void*>(context.ebp - 0x14), &now, sizeof(now));
    context.ecx = elapsed;
    context.eip = net_base + (elapsed > 4000 ? 0x1a33e : 0x1a34b);
}

void check_peer_timeout(safetyhook::Context& context) {
    // set_allow_timeout can seed last_pulse in the future. A signed delta preserves that grace.
    const std::uint32_t elapsed = context.ebx - read_tick(context.ecx + 0xa0);
    const auto timeout = read_tick(context.esi + 0x26c);
    const bool expired = std::bit_cast<std::int32_t>(elapsed) > std::bit_cast<std::int32_t>(timeout);
    // Rejoin the native BL assignment, before EAX, EDX and flags are replaced.
    context.eip = net_base + (expired ? 0x1a541 : 0x1a545);
}
}

bool supported(const BuildIdentity& identity) {
    return identity.machine == IMAGE_FILE_MACHINE_I386
        && identity.sha256 == "d716caafa565fbe9a914ae912b981573d14e7fa19efb73d500bbd5016de6ab60"
        && identity.guid == "51c234a4-72ac-40a1-9c6e-752f236961d7" && identity.age == 1;
}

std::vector<HookRequest> hooks_at(std::uintptr_t base) {
    net_base = base;
    return {
        {"wrap_safe_pulse_interval", 0x1a329,
         {0x8b, 0x8e, 0xdc, 0x02, 0x00, 0x00, 0x8b, 0xd8, 0x81, 0xc1, 0xa0,
          0x0f, 0x00, 0x00, 0x89, 0x5d, 0xec, 0x3b, 0xd9, 0x76, 0x0d},
         HookKind::mid_hook, reinterpret_cast<void*>(check_send_interval)},
        {"wrap_safe_peer_timeout", 0x1a52b,
         {0x8b, 0x91, 0xa0, 0x00, 0x00, 0x00, 0x3b, 0xda, 0x76, 0x10,
          0x8b, 0x86, 0x6c, 0x02, 0x00, 0x00, 0x03, 0xc2, 0x3b, 0xd8, 0x76, 0x04},
         HookKind::mid_hook, reinterpret_cast<void*>(check_peer_timeout)}
    };
}
}
