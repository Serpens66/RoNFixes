#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_name_slot {
bool supported(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t);
}
