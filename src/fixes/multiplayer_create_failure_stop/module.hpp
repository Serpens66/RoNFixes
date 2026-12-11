#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_create_failure_stop {
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
