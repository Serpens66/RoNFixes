#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_ready_slot_guard {
std::vector<HookRequest> hooks(std::uintptr_t executable);
}
