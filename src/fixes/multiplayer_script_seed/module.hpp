#pragma once
#include "core/module.hpp"
#include <cstdint>

namespace rf::multiplayer_script_seed {
// Deterministic replacement for timeGetTime in a multiplayer rand_seed(<0) call.
std::uint32_t next_seed(std::uint32_t current_seed);
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
