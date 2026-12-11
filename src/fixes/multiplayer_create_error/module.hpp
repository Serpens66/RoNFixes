#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_create_error {
std::vector<HookRequest> hooks_at(std::uintptr_t base,safetyhook::MidHookFn observer=nullptr);
}
