#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_close_guard {
// Configure/install before callbacks start; proxy must outlive all callback copies.
std::vector<HookRequest> hooks_at(std::uintptr_t base);
bool healthy() noexcept;
using Retirement = void(*)(std::uintptr_t) noexcept;
// Set only while hooks are quiescent. ResetNetwork does not retire a session.
void set_retirement_observer(Retirement observer) noexcept;
// Optional connection-specific observers; they do not replace creation retirement.
struct ConnectionObservers {
    void (*resetting)(std::uintptr_t slot) noexcept{};
    void (*disposing)(std::uintptr_t callback) noexcept{};
    void (*retiring)(std::uintptr_t service) noexcept{};
};
void set_connection_observers(ConnectionObservers observers) noexcept;
}
