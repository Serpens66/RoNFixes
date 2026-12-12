#pragma once
#include "core/module.hpp"
#include <cstdint>

namespace rf::multiplayer_group_cache {
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
// Testing seam: the native add_group the wrapper calls (set by the hook manager in production).
void set_original_for_testing(void* original);
int __fastcall add_group(void* package, void* unused, void* group);
}
