#include "module.hpp"
#include <cstring>

// In vanilla a player whose connection drops for a few seconds is lost although CrossplayProxy has a
// Party rejoin for running games (only with a locked lobby and no countdown). The rejoin starts 10 s
// after Party reports the loss, but the NetLib removes silent peers after 20 s and the local offline
// check removes the own player after 15 s. This module raises both limits and keeps more command
// broadcasts for the flush that both sides run when the endpoint returns. Lockstep stalls with the
// native waiting bar meanwhile; quitting or resigning players are handled immediately as before.
namespace rf::multiplayer_rejoin_window {
namespace {
std::uintptr_t net_base;
std::uintptr_t proxy_base;

constexpr std::uint32_t timeout_field = 0x26c;          // CrossplayNetLibSys::time_out
constexpr std::uint32_t current_sys_rva = 0x11edf8;     // set by get_netsys_object_ptr (0x14b6d)
constexpr std::uint32_t set_time_out_rva = 0x149b0;     // native setter, __thiscall(sys, ms)

void write_u32(std::uintptr_t address, std::uint32_t value) {
    std::memcpy(reinterpret_cast<void*>(address), &value, sizeof(value));
}
std::uint32_t read_u32(std::uintptr_t address) {
    std::uint32_t value;
    std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
    return value;
}

void constructor_timeout(safetyhook::Context& context) {
    write_u32(context.edi + timeout_field, peer_timeout_ms);   // replaces mov [edi+0x26c],20000
    context.eip = net_base + 0x14fc5;
}

void close_timeout(safetyhook::Context& context) {
    write_u32(context.esi + timeout_field, peer_timeout_ms);   // replaces mov [esi+0x26c],20000
    context.eip = net_base + 0x1588e;
}

void offline_window(safetyhook::Context& context) {
    // EAX = now - offline check start (unsigned), as compared against 15000 natively.
    context.eip = net_base + (context.eax > offline_window_ms ? 0x1a481 : 0x1a48a);
}

void offline_progress(safetyhook::Context& context) {
    // Native value is elapsed / 15000.0f for the "disconnecting" bar; keep it within 0..1.
    const auto elapsed = static_cast<std::uint32_t>(context.ebx - read_u32(context.esi + 0x344));
    const float progress = static_cast<float>(elapsed) / static_cast<float>(offline_window_ms);
    std::memcpy(reinterpret_cast<void*>(context.esi + 0x34), &progress, sizeof(progress));
    context.eip = net_base + 0x1a4c6;
}

void cache_enter(safetyhook::Context& context) {
    // After the push the native code trims while the cache holds more than 3 entries.
    const auto size = read_u32(context.edi + 0x29c);
    context.eip = proxy_base + (size > cached_packets ? 0x1dee0 : 0x1df61);
}

void cache_loop(safetyhook::Context& context) {
    context.eip = proxy_base + (context.eax > cached_packets ? 0x1dee0 : 0x1df61);
}
}

bool supported_net(const BuildIdentity& identity) { return is_ee2024_net(identity); }
bool supported_proxy(const BuildIdentity& identity) { return is_ee2024_proxy(identity); }

std::vector<HookRequest> net_hooks_at(std::uintptr_t base) {
    net_base = base;
    return {
        {"rejoin_timeout_constructor", 0x14fbb, {0xc7, 0x87, 0x6c, 0x02, 0x00, 0x00, 0x20, 0x4e, 0x00, 0x00},
         HookKind::mid_hook, reinterpret_cast<void*>(constructor_timeout)},
        {"rejoin_timeout_close", 0x15884, {0xc7, 0x86, 0x6c, 0x02, 0x00, 0x00, 0x20, 0x4e, 0x00, 0x00},
         HookKind::mid_hook, reinterpret_cast<void*>(close_timeout)},
        {"rejoin_offline_window", 0x1a47a, {0x3d, 0x98, 0x3a, 0x00, 0x00, 0x76, 0x09},
         HookKind::mid_hook, reinterpret_cast<void*>(offline_window)},
        {"rejoin_offline_progress", 0x1a4c1, {0xf3, 0x0f, 0x11, 0x46, 0x34},
         HookKind::mid_hook, reinterpret_cast<void*>(offline_progress)},
    };
}

bool apply_to_current(std::uintptr_t base) {
    const auto sys = read_u32(base + current_sys_rva);
    if (!sys) return false;
    using SetTimeOut = void(__thiscall*)(std::uintptr_t, std::uint32_t);
    reinterpret_cast<SetTimeOut>(base + set_time_out_rva)(sys, peer_timeout_ms);
    return true;
}

std::vector<HookRequest> proxy_hooks_at(std::uintptr_t base) {
    proxy_base = base;
    return {
        // cmp dword ptr [edi+0x29c],3 ; jbe 0x1df61
        {"rejoin_cache_enter", 0x1dec9, {0x83, 0xbf, 0x9c, 0x02, 0x00, 0x00, 0x03, 0x0f, 0x86, 0x8b, 0x00, 0x00, 0x00},
         HookKind::mid_hook, reinterpret_cast<void*>(cache_enter)},
        // cmp eax,3 ; ja 0x1dee0
        {"rejoin_cache_loop", 0x1df50, {0x83, 0xf8, 0x03, 0x77, 0x8b},
         HookKind::mid_hook, reinterpret_cast<void*>(cache_loop)},
    };
}
}
