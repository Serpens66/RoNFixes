#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_event_batch {
bool supported(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
// Quiescent preparation; replaces the pinned update_completion pump, never stacks two entry hooks.
std::vector<HookRequest> composed_hooks_at(std::uintptr_t base,const HookRequest& pump);
}
