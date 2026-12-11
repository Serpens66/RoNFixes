#pragma once
#include "observer.hpp"
namespace rf::multiplayer_invitation_completion {
// Candidate, identity-gated and pinned for hook lifetime; not runtime-registered.
std::vector<HookRequest> pump_hooks_at(std::uintptr_t base,Observer* observer);
}
