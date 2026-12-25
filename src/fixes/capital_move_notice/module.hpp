#pragma once
#include "core/module.hpp"
#include <cstdint>

namespace rf::capital_move_notice {
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
