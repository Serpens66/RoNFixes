#pragma once
#include "core/module.hpp"
#include <cstdint>

namespace rf::multiplayer_vote_timer {
inline constexpr std::uint32_t vote_ms = 90000;
// Wrap-safe: expired when at least vote_ms passed since start (unsigned difference).
bool expired(std::uint32_t now, std::uint32_t start);
std::uint32_t remaining(std::uint32_t now, std::uint32_t start);
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
