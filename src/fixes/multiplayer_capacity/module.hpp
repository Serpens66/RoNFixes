#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_capacity {
bool supported(const BuildIdentity& identity);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
