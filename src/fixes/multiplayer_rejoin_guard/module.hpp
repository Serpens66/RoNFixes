#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_rejoin_guard {
std::vector<HookRequest> hooks_at(std::uintptr_t base);
// Enable only with the shared close hooks installed; disable while quiescent.
void connect_shared_observers(bool enabled) noexcept;
bool healthy() noexcept;
}
