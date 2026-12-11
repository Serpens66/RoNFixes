#pragma once
#include "core/module.hpp"

namespace rf::farther_zoom {
ModuleCheck check(const BuildIdentity& identity);
std::vector<HookRequest> hooks(const BuildIdentity& identity);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
