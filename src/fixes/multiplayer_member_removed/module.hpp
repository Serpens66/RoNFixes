#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_member_removed {
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
