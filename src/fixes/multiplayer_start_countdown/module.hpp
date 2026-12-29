#pragma once
#include "core/module.hpp"
#include <cstdint>

namespace rf::multiplayer_start_countdown {
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
