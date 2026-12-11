#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_text_codec {
// Candidate: requires tracked receive/cache/DTO hooks and Create/Update recovery.
// Install only against the exact verified Proxy while game execution is quiescent.
std::vector<HookRequest> sender_hooks_at(std::uintptr_t base);
}
