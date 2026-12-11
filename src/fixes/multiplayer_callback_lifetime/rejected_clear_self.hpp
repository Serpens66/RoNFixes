#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_callback_lifetime {
std::vector<HookRequest> rejected_clear_self_hooks_at(std::uintptr_t base);
}
