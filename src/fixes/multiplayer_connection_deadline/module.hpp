#pragma once
#include "hooks/manager.hpp"
#include "fixes/multiplayer_start_attempt/native.hpp"
namespace rf::multiplayer_connection_deadline {
void connect_session_tracking();
std::vector<HookRequest> hooks(std::uintptr_t executable);
#ifdef RONFIXES_TESTING
using SessionProvider=std::optional<multiplayer_start_attempt::Context>(*)(std::uintptr_t) noexcept;
void set_test_session_provider(SessionProvider provider) noexcept;
using RecoveryProvider=bool(*)(void*,bool(*)(void*) noexcept);
void set_test_recovery_provider(RecoveryProvider provider) noexcept;
void set_test_clock(std::uint64_t (*clock)()) noexcept;
#endif
}
