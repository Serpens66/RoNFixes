#pragma once
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
#include <cstdint>

namespace rf::multiplayer_stall_guard {
// A gap between two check_pulse calls longer than this is treated as a local stall of this PC.
inline constexpr std::uint32_t stall_ms = 3000;
bool supported(const BuildIdentity& identity);
std::vector<HookRequest> hooks_at(std::uintptr_t net_base);
}
