#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_search_recovery {
bool supported(const BuildIdentity&);
// Includes search_failure: install as one transaction, never alongside its separate hook.
std::vector<HookRequest> hooks_at(std::uintptr_t);
}
