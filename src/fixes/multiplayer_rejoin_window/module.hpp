#pragma once
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include <cstdint>

// Gives the in-game Party rejoin of CrossplayProxy time to complete. Every player must use the same
// setting: with mixed timeouts a PC that waits longer can keep a player that others already removed.
namespace rf::multiplayer_rejoin_window {
inline constexpr std::uint32_t peer_timeout_ms = 60000;     // vanilla 20000
inline constexpr std::uint32_t offline_window_ms = 55000;   // vanilla 15000, kept below the peer timeout
inline constexpr std::uint32_t cached_packets = 8;          // vanilla 3 command broadcasts per player

bool supported_net(const BuildIdentity& identity);
bool supported_proxy(const BuildIdentity& identity);
// NetLib: timeout writes in the constructor and close, the offline window and its progress value.
std::vector<HookRequest> net_hooks_at(std::uintptr_t net_base);
// NetLib objects created before the hooks were installed keep 20000 ms until their next close.
// Applies the timeout to the current object through the native setter. Returns true if one existed.
bool apply_to_current(std::uintptr_t net_base);
// Proxy: P2PSendToAll keeps this many cached command broadcasts for the rejoin flush.
std::vector<HookRequest> proxy_hooks_at(std::uintptr_t proxy_base);
}
