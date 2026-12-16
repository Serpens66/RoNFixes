#pragma once
#include "core/module.hpp"
#include <RoNFixes/hook_groups.h>
#include <cstdint>
#include <optional>

namespace rf::multiplayer_group_cache {
ModuleCheck check(const BuildIdentity&);
std::vector<HookRequest> hooks(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t base);
// No value means the host or this additive service is absent; only then use legacy hooks.
std::optional<std::uint32_t> request_shared(const RoNFixesPluginHostV1& host, RONModBaseHookConflictV1* conflict);
// Explicit provider for the resolver fixture; zero and a missing export retain the legacy path.
std::optional<std::uint32_t> request_shared_from_host(void* host, RONModBaseHookConflictV1* conflict);
// Testing seam: the native add_group the wrapper calls (set by the hook manager in production).
void set_original_for_testing(void* original);
int __fastcall add_group(void* package, void* unused, void* group);
}
