#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_callback_lifetime {
bool supported(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
