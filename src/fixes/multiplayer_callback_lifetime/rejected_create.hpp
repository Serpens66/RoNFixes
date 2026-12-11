#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_callback_lifetime {
std::vector<HookRequest> rejected_create_hooks_at(std::uintptr_t base);
}
