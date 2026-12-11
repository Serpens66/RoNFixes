#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_invitation_completion {
std::vector<HookRequest> intent_hooks_at(std::uintptr_t base);
}
