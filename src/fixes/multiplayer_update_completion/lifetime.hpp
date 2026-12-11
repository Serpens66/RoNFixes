#pragma once
#include "observer.hpp"
namespace rf::multiplayer_update_completion {
void prepare_lifetime(Observer* observer);
bool reset_lifetime_preparation(Observer* observer) noexcept;
std::vector<HookRequest> lifetime_hooks();
}
