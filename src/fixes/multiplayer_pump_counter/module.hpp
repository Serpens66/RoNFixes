#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_pump_counter {
// Disabled by default; requires exact EE2024 identity and instruction signature.
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
