#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_lock_order {
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
