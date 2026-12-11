#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_log_capacity {
bool supported(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t);
}
