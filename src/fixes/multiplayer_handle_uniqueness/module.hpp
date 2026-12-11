#pragma once
#include "core/module.hpp"
namespace rf::multiplayer_handle_uniqueness {
// Candidate only: guard and producer retries must be activated together.
inline constexpr std::uint32_t duplicate_status=0x800700b7u;
bool supported(const BuildIdentity&);
std::vector<HookRequest> hooks_at(std::uintptr_t);
std::vector<HookRequest> producer_hooks_at(std::uintptr_t);
}
