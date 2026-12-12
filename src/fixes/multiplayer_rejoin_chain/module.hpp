#pragma once
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include <cstdint>

namespace rf::multiplayer_rejoin_chain {
// A rejoin is running when the flag is set and its loss time is still inside the rejoin window.
bool rejoin_running(std::uint8_t reconnecting, std::int64_t loss_ns, std::int64_t window_ns, std::int64_t now_ns);
bool supported(const BuildIdentity& identity);
std::vector<HookRequest> hooks_at(std::uintptr_t proxy_base);
}
