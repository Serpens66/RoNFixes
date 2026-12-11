#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_context_retention {
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
