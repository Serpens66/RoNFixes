#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_lobby_admission {
// Quiescent preparation only; one shared native site must notify both consumers.
void compose_join_return_hooks(std::vector<HookRequest>&);
}
