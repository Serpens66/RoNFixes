#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_search_failure {
bool supported(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t);
}
