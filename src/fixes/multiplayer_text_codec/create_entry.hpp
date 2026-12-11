#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_text_codec {
// Prepare against the verified/pinned EE2024 Proxy while quiescent.
// Runtime opt-in: multiplayer_create_pre_submit (default off).
std::vector<HookRequest> create_entry_hooks_at(std::uintptr_t base);
}
