#pragma once
#include "game/ee2024/build.hpp"
#include "hooks/manager.hpp"
namespace rf::multiplayer_cache_session_reset {
bool supported(const BuildIdentity& identity);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
}
