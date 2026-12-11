#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_creation_attempt {
// Prepare and install atomically before game callbacks; observer/lifetime binding is separate.
std::vector<HookRequest> lifecycle_hooks_at(std::uintptr_t base);
}
