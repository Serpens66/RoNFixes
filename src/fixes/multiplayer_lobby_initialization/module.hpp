#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_lobby_initialization {
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t);
std::vector<HookRequest> hooks(const BuildIdentity&);
}
