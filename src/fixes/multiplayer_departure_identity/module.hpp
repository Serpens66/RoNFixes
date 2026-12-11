#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_departure_identity {
bool supported(const BuildIdentity& identity);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
