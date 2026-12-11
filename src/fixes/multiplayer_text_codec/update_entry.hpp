#pragma once
#include "hooks/manager.hpp"
namespace rf::multiplayer_text_codec {
// Runtime opt-in through multiplayer_text_transport. Call only with an
// identity-verified, pinned EE2024 proxy, during quiescent hook preparation.
// Optional observer runs after local submission tracking, before native replay.
// It must not throw, reenter the game or retain borrowed callback storage.
using RegistrationTap=void(*)(std::uintptr_t dispatcher,std::uintptr_t token) noexcept;
// Token is already freed on this notification: compare identity only, never dereference.
using CancellationTap=void(*)(std::uintptr_t dispatcher,std::uintptr_t token,std::int32_t result) noexcept;
std::vector<HookRequest> update_entry_hooks_at(std::uintptr_t base,RegistrationTap tap=nullptr,CancellationTap cancelled=nullptr);
}
